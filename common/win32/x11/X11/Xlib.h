/* X11/Xlib.h for Windows : only what std_console.c and dnd.h use, over Win32 (see x11_win32.c).
 * std_console.c is the same source on Linux and Windows. */
#ifndef EM_WIN32_XLIB_H
#define EM_WIN32_XLIB_H

#include <stddef.h>

typedef struct W32Display Display;
typedef struct W32Surface Surface;              /* a window or a bitmap */
typedef Surface          *Window;
typedef Surface          *Pixmap;
typedef struct W32GC     *GC;
typedef struct W32Image   XImage;
typedef unsigned long     KeySym;
typedef unsigned long     Cursor;
typedef unsigned long     Colormap;

typedef struct { unsigned long foreground, background; } XGCValues;
typedef struct { unsigned long pixel; }                  XColor;

/* events */
#define KeyPress       2
#define KeyRelease     3
#define ButtonPress    4
#define ButtonRelease  5
#define MotionNotify   6
#define Expose        12
#define SelectionNotify 31
#define ClientMessage 33

typedef int Bool;

#define ShiftMask      0x01
#define LockMask       0x02
#define ControlMask    0x04
#define Mod1Mask       0x08                     /* Alt   */
#define Mod5Mask       0x80                     /* AltGr */

#define Button1 1
#define Button4 4
#define Button5 5

/* XSelectInput() : all the events are always sent */
#define KeyPressMask      0
#define KeyReleaseMask    0
#define ButtonPressMask   0
#define ButtonReleaseMask 0
#define ButtonMotionMask  0
#define EnterWindowMask   0
#define LeaveWindowMask   0
#define ExposureMask      0

#define ZPixmap 2

typedef struct {
  int          type;
  unsigned int state;
  unsigned int keycode;                         /* as X : scan code + 8 */
  KeySym       keysym;
  char         text;                            /* the ASCII character of the key, 0 : none */
} XKeyEvent;

typedef struct {
  int          type;
  unsigned int button;
  int          x, y;
} XButtonEvent;

typedef struct {
  int          type;
  int          x, y;
} XMotionEvent;

typedef struct {
  int          type;
  char        *path;                            /* a dropped file */
} XDropEvent;

typedef struct {
  int          type;
  char        *text;                            /* a pasted text */
} XPasteEvent;

typedef union {
  int          type;
  XKeyEvent    xkey;
  XButtonEvent xbutton;
  XMotionEvent xmotion;
  XDropEvent   xdrop;
  XPasteEvent  xpaste;
} XEvent;

#define DefaultScreen(display)            0
#define RootWindow(display, screen)       ((Window) 0)
#define DefaultColormap(display, screen)  0
#define BlackPixel(display, screen)       0x000000UL
#define WhitePixel(display, screen)       0xFFFFFFUL

Display      *XOpenDisplay(const char *name);
const char   *XDisplayName(const char *name);
int           XCloseDisplay(Display *);

Window        XCreateSimpleWindow(Display *, Window parent, int x, int y, unsigned width, unsigned height,
                                  unsigned border_width, unsigned long border, unsigned long background);
int           XMapWindow(Display *, Window);
int           XSelectInput(Display *, Window, long mask);
int           XStoreName(Display *, Window, const char *name);
int           XFlush(Display *);
int           XBell(Display *, int percent);

GC            XCreateGC(Display *, Surface *, unsigned long mask, XGCValues *);
int           XFreeGC(Display *, GC);
int           XSetForeground(Display *, GC, unsigned long color);
int           XSetBackground(Display *, GC, unsigned long color);
int           XParseColor(Display *, Colormap, const char *name, XColor *);
int           XAllocColor(Display *, Colormap, XColor *);
Cursor        XCreateFontCursor(Display *, unsigned shape);

Pixmap        XCreatePixmap(Display *, Surface *, unsigned width, unsigned height, unsigned depth);
Pixmap        XCreateBitmapFromData(Display *, Surface *, const char *bits, unsigned width, unsigned height);
int           XFreePixmap(Display *, Pixmap);

int           XFillRectangle(Display *, Surface *, GC, int x, int y, unsigned width, unsigned height);
int           XDrawRectangle(Display *, Surface *, GC, int x, int y, unsigned width, unsigned height);
int           XCopyPlane(Display *, Surface *source, Surface *destination, GC, int sx, int sy,
                         unsigned width, unsigned height, int dx, int dy, unsigned long plane);

XImage       *XGetImage(Display *, Surface *, int x, int y, unsigned width, unsigned height,
                        unsigned long planes, int format);
unsigned long XGetPixel(XImage *, int x, int y);
int           XDestroyImage(XImage *);

int           XPending(Display *);
int           XNextEvent(Display *, XEvent *);
int           XLookupString(XKeyEvent *, char *buffer, int size, KeySym *, void *status);
KeySym        XLookupKeysym(XKeyEvent *, int index);
Bool          XQueryPointer(Display *, Window, Window *root, Window *child, int *root_x, int *root_y,
                            int *x, int *y, unsigned int *mask);

#endif
