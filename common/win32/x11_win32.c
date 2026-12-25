/* x11_win32.c : the functions of win32/x11/X11/ and of dnd.h over Win32 (Windows build of std_console).
 *
 * The window has its own thread, so it stays alive (no "not responding") while the machine is
 * stopped in the monitor.  The thread of em draws in a bitmap in memory, XFlush() asks the
 * window to show it, and the keyboard and the mouse come back in a queue of X events.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include "../consoles/dnd.h"

struct W32Surface {
  int       width, height;
  uint32_t *pixels;                 /* 0x00RRGGBB in the window, 0 or 1 in a bitmap */
  int       is_window;
};

struct W32GC      { uint32_t foreground, background; };
struct W32Image   { int width, height; uint32_t *pixels; };
struct W32Display { int unused; };

#define QUEUE_SIZE  256
#define WM_EM_CLOSE (WM_APP + 1)

static struct W32Display display_object;
static struct W32Surface window_surface;
static HWND              window;
static HDC               memory_dc;           /* the bitmap of the window */
static char              window_title[128];
static HANDLE            window_ready;
static CRITICAL_SECTION  queue_lock;
static XEvent            queue[QUEUE_SIZE];
static int               queue_head, queue_count;
static volatile int      dirty;               /* drawn since the last XFlush() */
static void            (*load_file)(const char *) = NULL;
void ConsoleTypeText(const char *text);      /* std_console.c */

/* ------------------------------------------------------------------------------------------
 * the queue of events : written by the thread of the window, read by the thread of em
 * ------------------------------------------------------------------------------------------ */

static void
PushEvent(const XEvent *event) {
  EnterCriticalSection(&queue_lock);
  if (queue_count < QUEUE_SIZE) {
    queue[(queue_head + queue_count) % QUEUE_SIZE] = *event;
    queue_count++;
  }
  LeaveCriticalSection(&queue_lock);
}

static int
PopEvent(XEvent *event) {
  int found = 0;

  EnterCriticalSection(&queue_lock);
  if (queue_count > 0) {
    *event     = queue[queue_head];
    queue_head = (queue_head + 1) % QUEUE_SIZE;
    queue_count--;
    found = 1;
  }
  LeaveCriticalSection(&queue_lock);
  return found;
}

/* ------------------------------------------------------------------------------------------
 * the keyboard
 * ------------------------------------------------------------------------------------------ */

static int
IsDown(int key) {
  return (GetKeyState(key) & 0x8000) != 0;
}

static unsigned
KeyState(void) {
  unsigned state = 0;

  if (IsDown(VK_SHIFT))
    state |= ShiftMask;
  if (GetKeyState(VK_CAPITAL) & 1)
    state |= LockMask;
  if (IsDown(VK_RMENU) && IsDown(VK_CONTROL))       /* AltGr is Control + right Alt for Windows */
    return state | Mod5Mask;
  if (IsDown(VK_CONTROL))
    state |= ControlMask;
  if (IsDown(VK_MENU))
    state |= Mod1Mask;
  return state;
}

/* the key codes of X are the scan codes + 8 (the table of the keymap "azerty" uses them) */
static unsigned
KeyCode(LPARAM lparam) {
  unsigned scan = (lparam >> 16) & 0xFF;

  if ((lparam >> 24) & 1) {                         /* extended keys */
    if (scan == 0x1C)
      return 108;                                   /* Enter of the numeric pad */
    if (scan == 0x35)
      return 112;                                   /* / of the numeric pad */
    return 0;
  }
  return scan + 8;
}

/* the character of the key, with the layout of Windows.  A dead key gives no character, as with X :
 * the keysym says which one it is, and the dead state is emptied. */
static void
Translate(WPARAM key, LPARAM lparam, XKeyEvent *event) {
  BYTE    keyboard[256];
  WCHAR   text[8];
  UINT    scan = (lparam >> 16) & 0xFF;
  int     length;

  if (!GetKeyboardState(keyboard))
    return;
  length = ToUnicode((UINT) key, scan, keyboard, text, 8, 0);
  if (length > 0 && text[length - 1] < 128) {
    event->text = (char) text[length - 1];
  } else if (length < 0) {
    switch (text[0]) {
    case '^':               event->keysym = XK_dead_circumflex; break;
    case '`':               event->keysym = XK_dead_grave;      break;
    case '~':               event->keysym = XK_dead_tilde;      break;
    case '\'': case 0x00B4: event->keysym = XK_dead_acute;      break;
    case '"':  case 0x00A8: event->keysym = XK_dead_diaeresis;  break;
    }
    memset(keyboard, 0, sizeof(keyboard));
    ToUnicode(VK_SPACE, MapVirtualKeyW(VK_SPACE, MAPVK_VK_TO_VSC), keyboard, text, 8, 0);
  }
}

static void
KeyEvent(int type, WPARAM key, LPARAM lparam) {
  XEvent event;

  memset(&event, 0, sizeof(event));
  event.xkey.type    = type;
  event.xkey.state   = KeyState();
  event.xkey.keycode = KeyCode(lparam);
  switch (key) {
  case VK_PRIOR: event.xkey.keysym = XK_Prior; break;
  case VK_NEXT:  event.xkey.keysym = XK_Next;  break;
  case VK_HOME:  event.xkey.keysym = XK_Home;  break;
  case VK_END:   event.xkey.keysym = XK_End;   break;
  }
  if (type == KeyPress)
    Translate(key, lparam, &event.xkey);
  PushEvent(&event);
}

/* right click or Shift + Insert : the text of the clipboard is typed, as in a command window */
static void
Paste(HWND handle) {
  HANDLE      data;
  const char *text;

  if (!OpenClipboard(handle))
    return;
  data = GetClipboardData(CF_TEXT);
  text = (data != NULL) ? GlobalLock(data) : NULL;
  if (text != NULL) {
    XEvent event;

    memset(&event, 0, sizeof(event));
    event.xpaste.type = SelectionNotify;
    event.xpaste.text = strdup(text);
    PushEvent(&event);
    GlobalUnlock(data);
  }
  CloseClipboard();
}

/* ------------------------------------------------------------------------------------------
 * the window (its thread)
 * ------------------------------------------------------------------------------------------ */

static void
MouseEvent(int type, unsigned button, LPARAM lparam) {
  XEvent event;
  int    x = (short) LOWORD(lparam);
  int    y = (short) HIWORD(lparam);

  memset(&event, 0, sizeof(event));
  if (type == MotionNotify) {
    event.xmotion.type = type;
    event.xmotion.x    = x;
    event.xmotion.y    = y;
  } else {
    event.xbutton.type   = type;
    event.xbutton.button = button;
    event.xbutton.x      = x;
    event.xbutton.y      = y;
  }
  PushEvent(&event);
}

static void
DroppedFiles(HDROP drop) {
  UINT count = DragQueryFileA(drop, 0xFFFFFFFF, NULL, 0);
  UINT i;

  for (i = 0; i < count; i++) {
    char   path[MAX_PATH];
    XEvent event;

    if (DragQueryFileA(drop, i, path, sizeof(path)) == 0)
      continue;
    memset(&event, 0, sizeof(event));
    event.xdrop.type = ClientMessage;
    event.xdrop.path = strdup(path);
    PushEvent(&event);
  }
  DragFinish(drop);
}

static LRESULT CALLBACK
WindowProcedure(HWND handle, UINT message, WPARAM wparam, LPARAM lparam) {
  static int wheel = 0;

  switch (message) {
  case WM_PAINT: {
    PAINTSTRUCT paint;
    HDC         dc = BeginPaint(handle, &paint);

    BitBlt(dc, 0, 0, window_surface.width, window_surface.height, memory_dc, 0, 0, SRCCOPY);
    EndPaint(handle, &paint);
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_SYSKEYDOWN:
    if (wparam == VK_F4)                              /* Alt + F4 closes the window */
      break;
    /* fall through */
  case WM_KEYDOWN:
    if (wparam == VK_INSERT && (GetKeyState(VK_SHIFT) & 0x8000)) {
      Paste(handle);
      return 0;
    }
    KeyEvent(KeyPress, wparam, lparam);
    return 0;
  case WM_SYSKEYUP:
  case WM_KEYUP:
    KeyEvent(KeyRelease, wparam, lparam);
    return 0;
  case WM_RBUTTONDOWN:
    Paste(handle);
    return 0;
  case WM_LBUTTONDOWN:
    SetCapture(handle);
    MouseEvent(ButtonPress, Button1, lparam);
    return 0;
  case WM_LBUTTONUP:
    ReleaseCapture();
    MouseEvent(ButtonRelease, Button1, lparam);
    return 0;
  case WM_MOUSEMOVE:
    if (wparam & MK_LBUTTON)
      MouseEvent(MotionNotify, 0, lparam);
    return 0;
  case WM_MOUSEWHEEL:
    for (wheel += GET_WHEEL_DELTA_WPARAM(wparam); wheel >= WHEEL_DELTA; wheel -= WHEEL_DELTA)
      MouseEvent(ButtonPress, Button4, 0);
    for (; wheel <= -WHEEL_DELTA; wheel += WHEEL_DELTA)
      MouseEvent(ButtonPress, Button5, 0);
    return 0;
  case WM_DROPFILES:
    DroppedFiles((HDROP) wparam);
    return 0;
  case WM_CLOSE:
    /* closing the window ends em, as under X.  Not exit() : the thread of em may be waiting in
     * a read of the monitor, which holds the lock of stdin */
    fflush(stdout);
    ExitProcess(0);
  case WM_EM_CLOSE:
    DestroyWindow(handle);
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcA(handle, message, wparam, lparam);
}

/* creates the window, then runs its messages */
static DWORD WINAPI
WindowThread(void *unused) {
  const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;   /* fixed size */
  WNDCLASSA   class;
  BITMAPINFO  info;
  RECT        rectangle = { 0, 0, window_surface.width, window_surface.height };
  MSG         message;
  HBITMAP     bitmap;
  void       *pixels = NULL;
  HDC         screen;
  RECT        area;
  int         width, height, x, y;

  (void) unused;
  memset(&class, 0, sizeof(class));
  class.lpfnWndProc   = WindowProcedure;
  class.hInstance     = GetModuleHandleA(NULL);
  class.hCursor       = LoadCursorA(NULL, (LPCSTR) IDC_ARROW);
  class.hIcon         = LoadIconA(NULL, (LPCSTR) IDI_APPLICATION);
  class.lpszClassName = "em_console";
  RegisterClassA(&class);

  /* a 32 bits bitmap, the lines from the top */
  memset(&info, 0, sizeof(info));
  info.bmiHeader.biSize        = sizeof(info.bmiHeader);
  info.bmiHeader.biWidth       = window_surface.width;
  info.bmiHeader.biHeight      = -window_surface.height;
  info.bmiHeader.biPlanes      = 1;
  info.bmiHeader.biBitCount    = 32;
  info.bmiHeader.biCompression = BI_RGB;
  screen    = GetDC(NULL);
  memory_dc = CreateCompatibleDC(screen);
  bitmap    = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &pixels, NULL, 0);
  ReleaseDC(NULL, screen);
  if (bitmap != NULL) {
    SelectObject(memory_dc, bitmap);
    window_surface.pixels = pixels;
    AdjustWindowRect(&rectangle, style, FALSE);
    width  = rectangle.right - rectangle.left;
    height = rectangle.bottom - rectangle.top;
    /* in the middle of the screen, a tall window (50 lines) keeps its title bar on the screen */
    SystemParametersInfoA(SPI_GETWORKAREA, 0, &area, 0);
    x = area.left + (area.right - area.left - width) / 2;
    y = area.top + (area.bottom - area.top - height) / 2;
    window = CreateWindowExA(0, "em_console", window_title, style, (x < area.left) ? area.left : x,
                             (y < area.top) ? area.top : y, width, height, NULL, NULL, class.hInstance, NULL);
  }
  SetEvent(window_ready);
  if (window == NULL)
    return 1;
  while (GetMessageA(&message, NULL, 0, 0) > 0)
    DispatchMessageA(&message);              /* no TranslateMessage() : see Translate() */
  return 0;
}

/* ------------------------------------------------------------------------------------------
 * Xlib
 * ------------------------------------------------------------------------------------------ */

Display *
XOpenDisplay(const char *name) {
  (void) name;
  SetProcessDPIAware();                      /* no blur when Windows enlarges the applications */
  InitializeCriticalSection(&queue_lock);
  queue_head = queue_count = 0;
  return &display_object;
}

const char *
XDisplayName(const char *name) {
  (void) name;
  return "Windows";
}

int
XCloseDisplay(Display *display) {
  (void) display;
  if (window != NULL)
    SendMessageA(window, WM_EM_CLOSE, 0, 0);
  window = NULL;
  return 0;
}

Window
XCreateSimpleWindow(Display *display, Window parent, int x, int y, unsigned width, unsigned height,
                    unsigned border_width, unsigned long border, unsigned long background) {
  (void) display; (void) parent; (void) x; (void) y; (void) border_width; (void) border; (void) background;
  window_surface.width     = (int) width;
  window_surface.height    = (int) height;
  window_surface.is_window = 1;
  window_ready = CreateEventA(NULL, TRUE, FALSE, NULL);
  CreateThread(NULL, 0, WindowThread, NULL, 0, NULL);
  WaitForSingleObject(window_ready, INFINITE);
  CloseHandle(window_ready);
  if (window == NULL) {
    fprintf(stderr, "console: cannot create the window (Windows error %lu)\n", GetLastError());
    exit(1);
  }
  return &window_surface;
}

int
XMapWindow(Display *display, Window w) {
  XEvent event;

  (void) display; (void) w;
  ShowWindow(window, SW_SHOWNORMAL);
  SetForegroundWindow(window);
  memset(&event, 0, sizeof(event));
  event.type = Expose;
  PushEvent(&event);
  return 0;
}

int
XSelectInput(Display *display, Window w, long mask) {
  (void) display; (void) w; (void) mask;
  return 0;
}

int
XStoreName(Display *display, Window w, const char *name) {
  (void) display; (void) w;
  snprintf(window_title, sizeof(window_title), "%s", name);
  if (window != NULL)
    SetWindowTextA(window, window_title);
  return 0;
}

int
XSetStandardProperties(Display *display, Window w, const char *window_name, const char *icon_name,
                       Pixmap icon, char **argv, int argc, XSizeHints *hints) {
  (void) icon_name; (void) icon; (void) argv; (void) argc; (void) hints;
  return XStoreName(display, w, window_name);
}

int
XFlush(Display *display) {
  (void) display;
  if (dirty && window != NULL) {
    dirty = 0;
    InvalidateRect(window, NULL, FALSE);
  }
  return 0;
}

int
XBell(Display *display, int percent) {
  (void) display; (void) percent;
  MessageBeep(MB_OK);
  return 0;
}

GC
XCreateGC(Display *display, Surface *surface, unsigned long mask, XGCValues *values) {
  (void) display; (void) surface; (void) mask; (void) values;
  return calloc(1, sizeof(struct W32GC));
}

int
XFreeGC(Display *display, GC gc) {
  (void) display;
  free(gc);
  return 0;
}

int
XSetForeground(Display *display, GC gc, unsigned long color) {
  (void) display;
  gc->foreground = (uint32_t) color;
  return 0;
}

int
XSetBackground(Display *display, GC gc, unsigned long color) {
  (void) display;
  gc->background = (uint32_t) color;
  return 0;
}

int
XParseColor(Display *display, Colormap colormap, const char *name, XColor *color) {
  static const struct { const char *name; unsigned long pixel; } colors[] = {
    { "black", 0x000000 }, { "white", 0xFFFFFF }, { "green", 0x00FF00 }, { "amber", 0xFFBF00 }
  };
  size_t i;

  (void) display; (void) colormap;
  for (i = 0; i < sizeof(colors) / sizeof(colors[0]); i++)
    if (_stricmp(name, colors[i].name) == 0) {
      color->pixel = colors[i].pixel;
      return 1;
    }
  return 0;
}

int
XAllocColor(Display *display, Colormap colormap, XColor *color) {
  (void) display; (void) colormap; (void) color;
  return 1;
}

Cursor
XCreateFontCursor(Display *display, unsigned shape) {
  (void) display; (void) shape;
  return 0;
}

Pixmap
XCreatePixmap(Display *display, Surface *surface, unsigned width, unsigned height, unsigned depth) {
  Surface *bitmap = calloc(1, sizeof(Surface));

  (void) display; (void) surface; (void) depth;
  if (bitmap == NULL)
    return NULL;
  bitmap->width  = (int) width;
  bitmap->height = (int) height;
  bitmap->pixels = calloc((size_t) width * height + 1, sizeof(uint32_t));
  if (bitmap->pixels == NULL) {
    free(bitmap);
    return NULL;
  }
  return bitmap;
}

/* the XBM format : the lines are rounded to bytes, the bit 0 is on the left */
Pixmap
XCreateBitmapFromData(Display *display, Surface *surface, const char *bits, unsigned width, unsigned height) {
  Pixmap   bitmap = XCreatePixmap(display, surface, width, height, 1);
  unsigned x, y;
  unsigned stride = (width + 7) / 8;

  if (bitmap == NULL)
    return NULL;
  for (y = 0; y < height; y++)
    for (x = 0; x < width; x++)
      bitmap->pixels[y * width + x] = ((unsigned char) bits[y * stride + x / 8] >> (x % 8)) & 1;
  return bitmap;
}

int
XFreePixmap(Display *display, Pixmap bitmap) {
  (void) display;
  if (bitmap != NULL) {
    free(bitmap->pixels);
    free(bitmap);
  }
  return 0;
}

int
XFillRectangle(Display *display, Surface *surface, GC gc, int x, int y, unsigned width, unsigned height) {
  int line, column;

  (void) display;
  for (line = (y < 0) ? 0 : y; line < y + (int) height && line < surface->height; line++)
    for (column = (x < 0) ? 0 : x; column < x + (int) width && column < surface->width; column++)
      surface->pixels[line * surface->width + column] = gc->foreground;
  if (surface->is_window)
    dirty = 1;
  return 0;
}

/* the outline goes from x to x + width, included */
int
XDrawRectangle(Display *display, Surface *surface, GC gc, int x, int y, unsigned width, unsigned height) {
  XFillRectangle(display, surface, gc, x, y, width + 1, 1);
  XFillRectangle(display, surface, gc, x, y + (int) height, width + 1, 1);
  XFillRectangle(display, surface, gc, x, y, 1, height + 1);
  XFillRectangle(display, surface, gc, x + (int) width, y, 1, height + 1);
  return 0;
}

/* the bits of a bitmap in the two colors of the gc */
int
XCopyPlane(Display *display, Surface *source, Surface *destination, GC gc, int sx, int sy,
           unsigned width, unsigned height, int dx, int dy, unsigned long plane) {
  int line, column;

  (void) display; (void) plane;
  if (source == NULL)
    return 0;
  for (line = 0; line < (int) height; line++) {
    if (sy + line >= source->height || dy + line < 0 || dy + line >= destination->height)
      continue;
    for (column = 0; column < (int) width; column++) {
      if (sx + column >= source->width || dx + column < 0 || dx + column >= destination->width)
        continue;
      destination->pixels[(dy + line) * destination->width + dx + column] =
        source->pixels[(sy + line) * source->width + sx + column] ? gc->foreground : gc->background;
    }
  }
  if (destination->is_window)
    dirty = 1;
  return 0;
}

Bool
XQueryPointer(Display *display, Window w, Window *root, Window *child, int *root_x, int *root_y,
              int *x, int *y, unsigned int *mask) {
  (void) display; (void) w;
  *root   = *child = NULL;
  *root_x = *root_y = *x = *y = 0;
  *mask   = (GetAsyncKeyState(VK_SHIFT) & 0x8000) ? ShiftMask : 0;
  return 1;
}

/* std_console only reads a whole bitmap */
XImage *
XGetImage(Display *display, Surface *surface, int x, int y, unsigned width, unsigned height,
          unsigned long planes, int format) {
  XImage *image = calloc(1, sizeof(XImage));

  (void) display; (void) x; (void) y; (void) width; (void) height; (void) planes; (void) format;
  if (image == NULL)
    return NULL;
  image->width  = surface->width;
  image->height = surface->height;
  image->pixels = surface->pixels;
  return image;
}

unsigned long
XGetPixel(XImage *image, int x, int y) {
  if (x < 0 || y < 0 || x >= image->width || y >= image->height)
    return 0;
  return image->pixels[y * image->width + x];
}

int
XDestroyImage(XImage *image) {
  free(image);
  return 0;
}

int
XPending(Display *display) {
  int count;

  (void) display;
  EnterCriticalSection(&queue_lock);
  count = queue_count;
  LeaveCriticalSection(&queue_lock);
  return count;
}

int
XNextEvent(Display *display, XEvent *event) {
  (void) display;
  while (!PopEvent(event))
    Sleep(10);
  return 0;
}

int
XLookupString(XKeyEvent *event, char *buffer, int size, KeySym *keysym, void *status) {
  (void) status;
  if (keysym != NULL)
    *keysym = event->keysym;
  if (event->text == 0 || size < 1)
    return 0;
  buffer[0] = event->text;
  return 1;
}

KeySym
XLookupKeysym(XKeyEvent *event, int index) {
  (void) index;
  return event->keysym;
}

/* ------------------------------------------------------------------------------------------
 * drag and drop (dnd.h) : dnd.c is the X version
 * ------------------------------------------------------------------------------------------ */

void
DndInit(Display *display, Window w, void (*load)(const char *)) {
  (void) display; (void) w;
  load_file = load;
  DragAcceptFiles(window, TRUE);
}

int
DndEvent(Display *display, XEvent *event) {
  (void) display;
  if (event->type == SelectionNotify) {          /* a paste */
    if (event->xpaste.text != NULL)
      ConsoleTypeText(event->xpaste.text);
    free(event->xpaste.text);
    return 1;
  }
  if (event->type != ClientMessage)
    return 0;
  if (event->xdrop.path != NULL) {
    if (load_file != NULL)
      load_file(event->xdrop.path);
    free(event->xdrop.path);
  }
  return 1;
}
