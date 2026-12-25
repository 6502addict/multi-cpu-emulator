#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xos.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <assert.h>

#include <X11/bitmaps/woman>
#include "../console.h"
#include "../machine.h"
#include "font.h"
#include "cursor.h"
#include "terminal.h"
#include "dnd.h"

// the font of this console (a .fnt file, read at start) and its zoom (0 : automatic, 8 x 8 pixels
// become 16 x 16 and a wide font like the tvi950 stays as it is)
#define FONT_FILE "swtpc.fnt"
#define FONT_ZOOM 0

// the options of console.attach() : default values, set again each time the console is opened
static char         base_title[64];            // window title
static char         font_file[256];            // .fnt file
static CursorStyle  cursor_style;
static double       requested_scale;           // option "scale", 0 : not given
static int          requested_scan;            // option "scan", 2 : "double", every line of the font twice
static int          keymap_azerty;             // "keymap" or EMKEYMAP : 0 "system", 1 "azerty"
static unsigned char charmap[128];             // ASCII code -> glyph of the font, 0xFF : not shown


#define BITMAPDEPTH       1
#define MAXCOLORS         2
#define MAXINPUTKEYS      50
#define FOREGROUND_COLOR  0
#define BACKGROUND_COLOR  1

#define KBD_MODE_STANDARD 0
#define KBD_MODE_SHIFT    1
#define KBD_MODE_ALT      2
#define KBD_MODE_CTRL     3


static int  Init(void *);
static int  Exit();
static int  ClearScreen();
static int  ScrollUp(int);
static int  ScrollDown(int);
static int  CursorOn();
static int  CursorOff();
static int  DrawChar(unsigned char, int, int);
static int  RingBell();
static int  MakeBitmap(char *, void **, int, int);
static int  DestroyBitmap(void *);
static int  Event();
static int  GetKey(unsigned char, unsigned char *);
static int  Put(unsigned char);
static int  KeyCount();
static int  Service();
static int  RealDrawChar(unsigned char, int, int);
static void BuildScaledChars();
static void ScrollBack(int);
static void StopTyping();
static void TypeNext();
static void DropFile(const char *);


extern int trace_mode;

typedef struct s_key {
  unsigned long keycode;
  struct s_key *next;
  struct s_key *prev;
} Key;

typedef struct s_queue {
    long obj_type;
    Key *first;
    Key *last;
} Queue;


static Console console  = {
  "SWTPCConsole",
  25, // 24
  80, // 41
  Init,
  Exit,
  ClearScreen,
  ScrollUp,
  ScrollDown,
  CursorOn,
  CursorOff,
  DrawChar,
  RingBell,
  MakeBitmap,
  DestroyBitmap,
  Event,
  GetKey,
  Put,
  KeyCount,
  Service
};

unsigned char screencodes[128] = {
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,   /* 00 */
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,   
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,   /* 10 */
  0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,   
  0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27,   /* 20 */
  0x28, 0x29, 0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F,   
  0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37,   /* 30 */
  0x38, 0x39, 0x3A, 0x3B, 0x3C, 0x3D, 0x3E, 0x3F,   

  0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,   /* 40 */
  0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,   
  0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,   /* 50 */
  0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F,   
  0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,   /* 60 */
  0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,   
  0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,   /* 70 */
  0x18, 0x19, 0x1A, 0x1B, 0x21, 0x3F, 0x3F, 0x3F   
};

static  int            line;
static  int            column;
static  int            cursor_line;
static  int            cursor_column;
static  FontBuilder   *fontbuilder;
static  Display       *display;
static  int            screen;
static  Window         win;
static  GC             gc;
static	unsigned long  color[MAXCOLORS];
static  Cursor         cursor;
static  Pixmap         icon;
static  XEvent         event;
#define MAX_LINES    50
#define MAX_COLUMNS  132

static  unsigned char  screen_data[MAX_LINES][MAX_COLUMNS];
static  unsigned char  real_screen_data[MAX_LINES][MAX_COLUMNS];

// zoom: every pixel of the font is drawn scale x scale pixels (1 to 4).
// Default 1 (the size of the font); SWTPC_CONSOLE_SCALE=1..4 in the environment changes it.
#define MAX_SCALE    4
static  double         scale = 1.0;
static  int            line_repeat = 1;       // 2 with the scan "double" : each line of the font is drawn twice
static  int            cell_width;            // size of a character on the screen
static  int            cell_height;
static  Pixmap         scaled_char[128];      // font characters enlarged by "scale"

// scroll back: the lines that scrolled off the top of the screen
#define HISTORY_LINES  10000
#define WHEEL_LINES    3                      // lines for one notch of the mouse wheel

static  unsigned char  history[HISTORY_LINES][MAX_COLUMNS];
static  int            history_count = 0;     // lines kept, at most HISTORY_LINES
static  int            history_head = 0;      // where the next line will be stored
static  int            view_offset = 0;       // lines the view is scrolled back, 0 = live screen

// scroll bar on the right of the text: a track and a thumb, the thumb is at the bottom
// when the live screen is shown and goes up when the view goes back in the history
#define SCROLLBAR_WIDTH  16                   // before the zoom
#define THUMB_MIN        12                   // smallest thumb, in pixels

static  int            scrollbar_width;       // SCROLLBAR_WIDTH * scale
static  int            drawn_offset = -1;     // view_offset and history_count as drawn (-1: redraw)
static  int            drawn_count = -1;
static  int            dragging = 0;          // the thumb is being dragged with the mouse
static  int            drag_grab = 0;         // where the thumb was taken, from its top

// where the cursor is drawn on the window now (-1 = not drawn), and in which blink phase
static  int            shown_line = -1;
static  int            shown_column = -1;
static  int            shown_phase = -1;

// the terminal that reads the bytes of the machine (option "term")
static  Terminal     *terminal = NULL;
static const ScreenOps screen_ops;
static  int            fnt = 0;
static  unsigned long  keyseq[4][256];
static  int            phase = 0;
static  int            tick = 0;
static  Queue         *kbdqueue = NULL;

// A file dropped on the window (or a text pasted) is typed on the keyboard, one character at a
// time : the program that runs in the machine reads it as if it were typed by hand.  A whole line
// waits in the queue of the keyboard, the program takes the characters at its own speed.
#define TYPE_LINE_PAUSE  5                    // calls of Service() after a Return (50 per second) : 100 ms
#define TYPE_MAX         128                  // characters given at once, for very long lines

static  char          *typed_text = NULL;     // NULL : nothing to type
static  size_t         typed_next = 0;
static  int            typed_pause = 0;
static	char *	       colorname[MAXCOLORS] = {
  "green",
  "black"
};

void handle_reset();
void handle_load(const char *);     // load a file into the memory (em.c)

static Queue *QueueAlloc() {
    Queue *queue;

    queue = calloc(1, sizeof (Queue));
    assert(queue != (Queue *) 0);
    return queue;
}

static Key *KeyAlloc() {
    Key *key;

    key = calloc(1, sizeof (Key));
    assert(key != (Key *) 0);
    return key;
}

static void KeyFree(Key *key) {
    if (key)
        free(key);
}

static int QueueFree(Queue *queue) {
    Key *key;

    if (queue == (Queue *) 0)
        return 0;
    key = queue->first;
    while (key) {
        Key *tmp;
        tmp = key;
        key = key->next;
        KeyFree(tmp);
    }
    free(queue);
    return 0;
}

static int KeyDelete(Queue *queue, Key *key) {
  Key *p;
  
  assert(queue != (Queue *) 0);
  assert(key != (Key *) 0);
  p = key;
  if ((queue->first == key) && (queue->last == key)) {
    queue->first = (Key *) 0;
    queue->last = (Key *) 0;
  } else if (queue->first == key) {
    assert(key->next != (Key *) 0);
    queue->first = key->next;
    key->next->prev = (Key *) 0;
  } else if (queue->last == key) {
    queue->last = key->prev;
    key->prev->next = (Key *) 0;
  } else {
    key->prev->next = key->next;
    key->next->prev = key->prev;
  }
  KeyFree(p);
  return 0;
}


static int EnQueue(Queue *queue, unsigned value) {
  Key *key;
  
  assert(queue != (Queue *) 0);
  key = KeyAlloc();
  key->keycode = value;
  if (queue->first == NULL) {
    queue->first = key;
    queue->last = key;
  } else {
    key->prev = queue->last;
    queue->last->next = key;
    queue->last = key;
  }
  return 0;
}

static int QueueSize(Queue *queue) {
  Key *p;
  int i;
  
  i = 0;
  p = queue->first;
  while(p) {
    i++;
    p = p->next;
  }
  return i;
}

static int DeQueue(Queue *queue, unsigned long *result) {
  Key *p;
  
  *result = 0;
  if ((p = queue->first)) {
    *result = p->keycode;
    KeyDelete(queue, p);
    return 0;
  }
  return 1;
}



static int 
initkeymaps() {
  //  esc
  keyseq[KBD_MODE_STANDARD][9] = 0x1B;
  keyseq[KBD_MODE_SHIFT][9]    = 0x1B;  
  // & 1
  keyseq[KBD_MODE_STANDARD][10] = '&';  
  keyseq[KBD_MODE_SHIFT][10]    = '1';  
  // eacute 2
  keyseq[KBD_MODE_STANDARD][11] = 0x00; // DEAD KEY  
  keyseq[KBD_MODE_SHIFT][11]    = '2';  
  // "  3
  keyseq[KBD_MODE_STANDARD][12] = '"'; 
  keyseq[KBD_MODE_SHIFT][12]    = '3';  
  keyseq[KBD_MODE_ALT][12]      = '#';
  // ' 4
  keyseq[KBD_MODE_STANDARD][13] = '\'';  
  keyseq[KBD_MODE_SHIFT][13]    = '4';  
  // ( 5 
  keyseq[KBD_MODE_STANDARD][14] = '(';  
  keyseq[KBD_MODE_SHIFT][14]    = '5';  
  keyseq[KBD_MODE_ALT][14]      = '[';
  // # 6 
  keyseq[KBD_MODE_STANDARD][15] = '-'; 
  keyseq[KBD_MODE_SHIFT][15]    = '6';  
  // egrave 7
  keyseq[KBD_MODE_STANDARD][16] = 0x00; // DEAD KEY  
  keyseq[KBD_MODE_SHIFT][16]    = '7';  
  // ! 8
  keyseq[KBD_MODE_STANDARD][17] = '_';  
  keyseq[KBD_MODE_SHIFT][17]    = '8';  
  keyseq[KBD_MODE_ALT][17]      = '\\';
  // cedilla 9
  keyseq[KBD_MODE_STANDARD][18] = 0x00; // DEAD KEY  
  keyseq[KBD_MODE_SHIFT][18]    = '9';  
  keyseq[KBD_MODE_ALT][18]      = '^';  
  // agrave 0
  keyseq[KBD_MODE_STANDARD][19] = 0x00; // DEAD KEY 
  keyseq[KBD_MODE_SHIFT][19]    = '0';  
  keyseq[KBD_MODE_ALT][19]      = '@';  
  // )   ####
  keyseq[KBD_MODE_STANDARD][20] = ')';  
  keyseq[KBD_MODE_SHIFT][20]    = 0x00;  
  keyseq[KBD_MODE_ALT][20]      = ']';  
  // = +  PC
  keyseq[KBD_MODE_STANDARD][21] = '=';
  keyseq[KBD_MODE_SHIFT][21]    = '+';  
  // backspace  ####
  keyseq[KBD_MODE_STANDARD][22] = 0x08;  
  keyseq[KBD_MODE_SHIFT][22]    = 0x08;  
  // tab
  keyseq[KBD_MODE_STANDARD][23] = 0x09;  
  keyseq[KBD_MODE_SHIFT][23]    = 0x09;  
  // a
  keyseq[KBD_MODE_STANDARD][24] = 'A';  
  keyseq[KBD_MODE_SHIFT][24]    = 'A';  
  // z
  keyseq[KBD_MODE_STANDARD][25] = 'Z';  
  keyseq[KBD_MODE_SHIFT][25]    = 'Z';  
  // e
  keyseq[KBD_MODE_STANDARD][26] = 'E';  
  keyseq[KBD_MODE_SHIFT][26]    = 'E';  
  // r
  keyseq[KBD_MODE_STANDARD][27] = 'R';  
  keyseq[KBD_MODE_SHIFT][27]    = 'R';  
  // t
  keyseq[KBD_MODE_STANDARD][28] = 'T';  
  keyseq[KBD_MODE_SHIFT][28]    = 'T';  
  // y
  keyseq[KBD_MODE_STANDARD][29] = 'Y';  
  keyseq[KBD_MODE_SHIFT][29]    = 'Y';  
  // u
  keyseq[KBD_MODE_STANDARD][30] = 'U';  
  keyseq[KBD_MODE_SHIFT][30]    = 'U';  
  // i
  keyseq[KBD_MODE_STANDARD][31] = 'I';  
  keyseq[KBD_MODE_SHIFT][31]    = 'I';  
  // o O
  keyseq[KBD_MODE_STANDARD][32] = 'O';  
  keyseq[KBD_MODE_SHIFT][32]    = 'O';  
  // p
  keyseq[KBD_MODE_STANDARD][33]  = 'P';  
  keyseq[KBD_MODE_SHIFT][33]     = 'P';  
  // ^  
  keyseq[KBD_MODE_STANDARD][34] = 0x00;  
  keyseq[KBD_MODE_SHIFT][34]    = 0x00;  
  // $ *
  keyseq[KBD_MODE_STANDARD][35] = '$';  
  keyseq[KBD_MODE_SHIFT][35]    = 0x00;  
  // enter     
  keyseq[KBD_MODE_STANDARD][36] = 0x0d;  
  keyseq[KBD_MODE_SHIFT][36]    = 0x0d;  
  // 37
  // q
  keyseq[KBD_MODE_STANDARD][38] = 'Q';  
  keyseq[KBD_MODE_SHIFT][38]    = 'Q';  
  // s
  keyseq[KBD_MODE_STANDARD][39] = 'S';  
  keyseq[KBD_MODE_SHIFT][39]    = 'S';  
  // d
  keyseq[KBD_MODE_STANDARD][40] = 'D';  
  keyseq[KBD_MODE_SHIFT][40]    = 'D';  
  // f
  keyseq[KBD_MODE_STANDARD][41] = 'F';  
  keyseq[KBD_MODE_SHIFT][41]    = 'F'; 
  // g
  keyseq[KBD_MODE_STANDARD][42] = 'G';  
  keyseq[KBD_MODE_SHIFT][42]    = 'G';  
  // h
  keyseq[KBD_MODE_STANDARD][43] = 'H';  
  keyseq[KBD_MODE_SHIFT][43]    = 'H';  
  // j
  keyseq[KBD_MODE_STANDARD][44] = 'J';  
  keyseq[KBD_MODE_SHIFT][44]    = 'J';  
  // k
  keyseq[KBD_MODE_STANDARD][45] = 'K';  
  keyseq[KBD_MODE_SHIFT][45]    = 'K';  
  // l
  keyseq[KBD_MODE_STANDARD][46] = 'L';  
  keyseq[KBD_MODE_SHIFT][46]    = 'L';  
  // m
  keyseq[KBD_MODE_STANDARD][47] = 'M';  
  keyseq[KBD_MODE_SHIFT][47]    = 'M';  
  //  %   
  keyseq[KBD_MODE_STANDARD][48] = 0x00;  
  keyseq[KBD_MODE_SHIFT][48]    = '%';  
  // @ # 
  keyseq[KBD_MODE_STANDARD][49] = '@';  
  keyseq[KBD_MODE_SHIFT][49]    = '#';  
  // 50
  //  *  ########
  keyseq[KBD_MODE_STANDARD][51] = 0x00;  //DEAD  
  keyseq[KBD_MODE_SHIFT][51]    = '*';  
  // w
  keyseq[KBD_MODE_STANDARD][52] = 'W';  
  keyseq[KBD_MODE_SHIFT][52]    = 'W';  
  // x
  keyseq[KBD_MODE_STANDARD][53] = 'X';  
  keyseq[KBD_MODE_SHIFT][53]    = 'X';  
  // c
  keyseq[KBD_MODE_STANDARD][54] = 'C';
  keyseq[KBD_MODE_SHIFT][54]    = 'C';
  // v
  keyseq[KBD_MODE_STANDARD][55] = 'V';
  keyseq[KBD_MODE_SHIFT][55]    = 'V';
  // b
  keyseq[KBD_MODE_STANDARD][56] = 'B';
  keyseq[KBD_MODE_SHIFT][56]    = 'B';
  // n 
  keyseq[KBD_MODE_STANDARD][57] = 'N';
  keyseq[KBD_MODE_SHIFT][57]    = 'N';
  //  , ? 
  keyseq[KBD_MODE_STANDARD][58] = ',';
  keyseq[KBD_MODE_SHIFT][58]    = '?';
  //  ; .
  keyseq[KBD_MODE_STANDARD][59] = ';';
  keyseq[KBD_MODE_SHIFT][59]    = '.';
  //  : /
  keyseq[KBD_MODE_STANDARD][60] = ':';
  keyseq[KBD_MODE_SHIFT][60]    = '/';
  //  ! §
  keyseq[KBD_MODE_STANDARD][61] = '!';
  keyseq[KBD_MODE_SHIFT][61]    = 0x00;
  //  num_*
  keyseq[KBD_MODE_STANDARD][63] = '*';
  keyseq[KBD_MODE_SHIFT][63]    = '*';  
  //  space
  keyseq[KBD_MODE_STANDARD][65] = ' ';
  keyseq[KBD_MODE_SHIFT][65]    = ' ';  
  //  F1
  keyseq[KBD_MODE_STANDARD][67] = 0x00;
  keyseq[KBD_MODE_SHIFT][67]    = 0x00;  
  //  F2
  keyseq[KBD_MODE_STANDARD][68] = 0x00;
  keyseq[KBD_MODE_SHIFT][68]    = 0x00;  
  //  F3
  keyseq[KBD_MODE_STANDARD][69] = 0x00;
  keyseq[KBD_MODE_SHIFT][69]    = 0x00;  
  //  F4
  keyseq[KBD_MODE_STANDARD][70] = 0x00;
  keyseq[KBD_MODE_SHIFT][70]    = 0x00;  
  //  F5
  keyseq[KBD_MODE_STANDARD][71] = 0x00;
  keyseq[KBD_MODE_SHIFT][71]    = 0x00;  
  //  F6
  keyseq[KBD_MODE_STANDARD][72] = 0x00;
  keyseq[KBD_MODE_SHIFT][72]    = 0x00;  
  //  F7
  keyseq[KBD_MODE_STANDARD][73] = 0x00;
  keyseq[KBD_MODE_SHIFT][73]    = 0x00;  
  //  F8
  keyseq[KBD_MODE_STANDARD][74] = 0x00;
  keyseq[KBD_MODE_SHIFT][74]    = 0x00;  
  //  F9
  keyseq[KBD_MODE_STANDARD][75] = 0x00;
  keyseq[KBD_MODE_SHIFT][75]    = 0x00;  
  //  num_7
  keyseq[KBD_MODE_STANDARD][79] = '7';
  keyseq[KBD_MODE_SHIFT][79]    = '7';  
  //  num_8
  keyseq[KBD_MODE_STANDARD][80] = '8';
  keyseq[KBD_MODE_SHIFT][80]    = '8';  
  //  num_9
  keyseq[KBD_MODE_STANDARD][81] = '9';
  keyseq[KBD_MODE_SHIFT][81]    = '9';  
  //  num_-
  keyseq[KBD_MODE_STANDARD][82] = '-';
  keyseq[KBD_MODE_SHIFT][82]    = '-';  
  //  num_4
  keyseq[KBD_MODE_STANDARD][83] = '4';
  keyseq[KBD_MODE_SHIFT][83]    = '4';  
  //  num_5
  keyseq[KBD_MODE_STANDARD][84] = '5';
  keyseq[KBD_MODE_SHIFT][84]    = '5';  
  //  num_6
  keyseq[KBD_MODE_STANDARD][85] = '6';
  keyseq[KBD_MODE_SHIFT][85]    = '6';  
  //  num_+
  keyseq[KBD_MODE_STANDARD][86] = '+';
  keyseq[KBD_MODE_SHIFT][86]    = '+';  
  //  num_1
  keyseq[KBD_MODE_STANDARD][87] = '1';
  keyseq[KBD_MODE_SHIFT][87]    = '1';  
  //  num_2
  keyseq[KBD_MODE_STANDARD][88] = '2';
  keyseq[KBD_MODE_SHIFT][88]    = '2';  
  //  num_3
  keyseq[KBD_MODE_STANDARD][89] = '3';
  keyseq[KBD_MODE_SHIFT][89]    = '3';  
  //  num_0
  keyseq[KBD_MODE_STANDARD][90] = '0';
  keyseq[KBD_MODE_SHIFT][90]    = '0';  
  //  num_.
  keyseq[KBD_MODE_STANDARD][91] = '.';
  keyseq[KBD_MODE_SHIFT][91]    = '.';  
  //  < >
  keyseq[KBD_MODE_STANDARD][94] = '<';
  keyseq[KBD_MODE_SHIFT][94]    = '>';  
  //  num_=
  keyseq[KBD_MODE_STANDARD][97] = '=';
  keyseq[KBD_MODE_SHIFT][97]    = '=';  
  //  csr up
  keyseq[KBD_MODE_STANDARD][98] = 0x00;
  keyseq[KBD_MODE_SHIFT][98]    = 0x00;  
  //  page_up
  keyseq[KBD_MODE_STANDARD][99] = 0x00;
  keyseq[KBD_MODE_SHIFT][99]    = 0x00;  
  //  csr left
  keyseq[KBD_MODE_STANDARD][100] = 0x00;
  keyseq[KBD_MODE_SHIFT][100]    = 0x00;  
  //  csr right
  keyseq[KBD_MODE_STANDARD][102] = 0x00;
  keyseq[KBD_MODE_SHIFT][102]    = 0x00;  
  //  home   [HOME][CLEAR]
  keyseq[KBD_MODE_STANDARD][103] = 0x00;
  keyseq[KBD_MODE_SHIFT][103]    = 0x00;  
  //  csr right
  keyseq[KBD_MODE_STANDARD][104] = 0x00;
  keyseq[KBD_MODE_SHIFT][104]    = 0x00;  
  //  page_down
  keyseq[KBD_MODE_STANDARD][105] = 0x00;
  keyseq[KBD_MODE_SHIFT][105]    = 0x00;  
  //  suppr  [DEL]/[INST]
  keyseq[KBD_MODE_STANDARD][107] = 0x00;
  keyseq[KBD_MODE_SHIFT][107]    = 0x00;  
  //  num_enter
  keyseq[KBD_MODE_STANDARD][108] = 0x0d;
  keyseq[KBD_MODE_SHIFT][108]    = 0x0d;  
  //  num_/
  keyseq[KBD_MODE_STANDARD][112] = '/';
  keyseq[KBD_MODE_SHIFT][112]    = '/';  
  return 0;
}



static void
StopTyping() {
  free(typed_text);
  typed_text = NULL;
}

// types a text on the keyboard of the machine, TypeNext() sends it
void
ConsoleTypeText(const char *text) {
  StopTyping();
  typed_text  = strdup(text);
  typed_next  = 0;
  typed_pause = 0;
}

static void
TypeFile(const char *path) {
  FILE  *file;
  long   size;
  char  *text;
  size_t length;

  if ((file = fopen(path, "rb")) == NULL) {
    printf("file not found %s\n", path);
    return;
  }
  fseek(file, 0, SEEK_END);
  size = ftell(file);
  fseek(file, 0, SEEK_SET);
  if (size < 0 || (text = malloc(size + 1)) == NULL) {
    fclose(file);
    return;
  }
  length = fread(text, 1, size, file);
  text[length] = '\0';
  fclose(file);
  ConsoleTypeText(text);
  free(text);
}

// Called by Service() : the next line of the text, only when the machine has read the previous
// one.  Letters are sent in upper case as from the keyboard, a new line is a Return.
static void
TypeNext() {
  unsigned char code;
  int           count = 0;

  if (typed_text == NULL || QueueSize(kbdqueue) > 0)
    return;
  if (typed_pause > 0) {
    typed_pause--;
    return;
  }
  while (count < TYPE_MAX) {
    code = (unsigned char) typed_text[typed_next++];
    if (code == '\0') {
      StopTyping();
      return;
    }
    if (code == '\r' && typed_text[typed_next] == '\n')   // CR LF : one Return, for the LF
      continue;
    if (code == '\n')
      code = '\r';
    if (code >= 0x7f)                                     // ASCII only
      continue;
    if (code >= 'a' && code <= 'z')
      code = code - 'a' + 'A';
    EnQueue(kbdqueue, code);
    count++;
    if (code == '\r') {
      typed_pause = TYPE_LINE_PAUSE;                      // the machine works on the line
      return;
    }
  }
}

// the files that go straight to the memory, all the others are typed
static int
IsMemoryImage(const char *path) {
  static const char *extensions[] = { ".hex", ".ihx", ".s19", ".srec", ".mot", ".bin" };
  const char *dot = strrchr(path, '.');
  size_t i;

  if (dot == NULL)
    return 0;
  for (i = 0; i < sizeof(extensions) / sizeof(extensions[0]); i++)
    if (strcasecmp(dot, extensions[i]) == 0)
      return 1;
  return 0;
}

// a file dropped on the window.  With Shift held down it is typed, whatever its name.
static void
DropFile(const char *path) {
  Window       root, child;
  int          root_x, root_y, x, y;
  unsigned int mask = 0;

  XQueryPointer(display, win, &root, &child, &root_x, &root_y, &x, &y, &mask);
  if (!(mask & ShiftMask) && IsMemoryImage(path))
    handle_load(path);
  else
    TypeFile(path);
}

// The keyboard with the keymap "system" : X translates the key with the layout of the machine
// (qwerty, azerty, qwertz ...), with Shift, AltGr and Control.  As with the table "azerty", the
// letters are sent in upper case, the old monitors expect them.
static void
SystemKey(XKeyEvent *keyevent) {
  char   buffer[8];
  KeySym keysym;
  int    length;
  unsigned char code;

  length = XLookupString(keyevent, buffer, sizeof(buffer), &keysym, NULL);
  code = 0x00;
  if (length == 1)
    code = (unsigned char) buffer[0];
  else {
    // a dead key gives no character : send the sign printed on the key
    switch (keysym) {
    case XK_dead_circumflex:  code = '^';   break;
    case XK_dead_grave:       code = '`';   break;
    case XK_dead_tilde:       code = '~';   break;
    case XK_dead_acute:       code = '\'';  break;
    case XK_dead_diaeresis:   code = '"';   break;
    }
  }
  // only ASCII goes to the machine, and no DEL
  if (code == 0x00 || code >= 0x7f)
    return;
  if (code >= 'a' && code <= 'z')
    code = code - 'a' + 'A';
  // a key typed by hand stops a file being typed
  StopTyping();
  // typing goes back to the live screen
  ScrollBack(-view_offset);
  EnQueue(kbdqueue, code);
}

// ASCII code -> glyph of the font.  A font in the order of the screen codes (64 characters,
// upper case only) goes through the table screencodes[], a font in ASCII order (line
// "M: ascii", tvi950 for example) is used as it is, lower case letters included.
static void
BuildCharmap(int ascii_font) {
  int c;

  for (c = 0; c < 128; c++) {
    if (!ascii_font)
      charmap[c] = screencodes[c];
    else
      charmap[c] = (c >= 0x20 && c < 0x7f) ? (unsigned char) c : 0xFF;
  }
}
Console *
SWTPCConsoleInit() {
  line = 0;
  column = 0;
  cursor_line = 0;
  cursor_column = 0;
  FontBuilder *fb = FontBuilderOpen(font_file, FONT_ZOOM);

  if (fb == NULL)
    return NULL;
  BuildCharmap(FontIsAscii(fb));
  console.Init(fb);
  fontbuilder->Load(&console, NULL);
  BuildScaledChars();
  ClearScreen();
  return &console;
}

// entry point used by ConsoleAttach() when the library is loaded from the script,
// the options that are not given keep the default of this console
__attribute__((visibility("default")))
Console *
console_open(const ConsoleOptions *options) {
  const char *keymap;

  snprintf(base_title, sizeof(base_title), "%s", (options->title != NULL) ? options->title : "SWTPC");
  snprintf(font_file, sizeof(font_file), "%s", (options->font != NULL) ? options->font : FONT_FILE);
  requested_scale = options->scale;
  requested_scan  = options->scan;
  if (requested_scale > (double) MAX_SCALE) {
    printf("swtpc console: scale must be 1 to %d\n", MAX_SCALE);
    return NULL;
  }
  // the keymap of the configuration wins, else the environment variable EMKEYMAP, else "system"
  keymap = options->keymap;
  if (keymap == NULL)
    keymap = getenv("EMKEYMAP");
  keymap_azerty = 0;
  if (keymap != NULL && keymap[0] != '\0') {
    if (!strcasecmp(keymap, "azerty"))
      keymap_azerty = 1;
    else if (strcasecmp(keymap, "system") && strcasecmp(keymap, "qwerty")) {
      printf("swtpc console: unknown keymap '%s' (system, qwerty, azerty)\n", keymap);
      return NULL;
    }
  }
  CursorParse("@", &cursor_style);
  if ((options->cursor != NULL) && (CursorParse(options->cursor, &cursor_style) != 0)) {
    printf("swtpc console: bad cursor '%s' (block, underline, none or one character)\n", options->cursor);
    return NULL;
  }
  // "ansi" is the terminal that this console has always had
  TerminalClose(terminal);
  if ((terminal = TerminalOpen((options->term != NULL) ? options->term : "ansi", &screen_ops)) == NULL) {
    printf("swtpc console: unknown term '%s' (tty, ansi, vt100, tvi950)\n", options->term);
    return NULL;
  }
  // 0 keeps the default size (80 x 25)
  if ((options->columns > 0) && (options->columns <= MAX_COLUMNS))
    console.Columns = options->columns;
  if ((options->lines > 0) && (options->lines <= MAX_LINES))
    console.Lines = options->lines;
  return SWTPCConsoleInit();
}

// the first entry point, only the size
__attribute__((visibility("default")))
Console *
console_init(int columns, int lines) {
  ConsoleOptions options = { columns, lines, NULL, NULL, NULL, NULL };

  return console_open(&options);
}

// window title, with the scroll back position when the view is not the live screen
static void
UpdateTitle() {
  char title[128];

  if (view_offset == 0)
    snprintf(title, sizeof(title), "%s", base_title);
  else
    snprintf(title, sizeof(title), "%s - history -%d / %d lines", base_title, view_offset, history_count);
  XStoreName(display, win, title);
}

// the zoom comes from the option "scale", else from the environment, else it is 1
static double
ChooseScale() {
  char *env;

  if ((requested_scale >= 1.0) && (requested_scale <= (double) MAX_SCALE))
    return requested_scale;
  env = getenv("SWTPC_CONSOLE_SCALE");
  if ((env != NULL) && (atof(env) >= 1.0) && (atof(env) <= (double) MAX_SCALE))
    return atof(env);
  return 1.0;
}

// The place in the enlarged bitmap of the left (or top) edge of the pixel n of the font.
// With a zoom of 1.5 the pixels of the font are drawn 2, 1, 2, 1 ... pixels wide, so the
// character is 1.5 times bigger on the average.  With a whole zoom this is n * scale.
static int
ScaledEdge(int n) {
  return (int) (n * scale + 0.5);
}

// The same for the vertical edges, with the scan "double" each line of the font is drawn twice : on a
// screen of pixels that are not square the characters look squashed, like on the real tubes.
static int
VerticalEdge(int n) {
  return ScaledEdge(n) * line_repeat;
}

// The font bitmaps have the size of the font. For a zoom above 1 each of them is
// copied once into a bigger bitmap (every pixel becomes a scale x scale square), so
// that drawing a character is still one XCopyPlane.
static void
BuildScaledChars() {
  int       chr, x, y, x0;
  Pixmap   *source;
  Pixmap    target;
  XImage   *image;
  GC        bitmap_gc;
  XGCValues values;

  if (scale == 1.0 && line_repeat == 1)
    return;
  for (chr = 0; chr < 128; chr++) {
    scaled_char[chr] = 0;
    source = (Pixmap *) fontbuilder->Char(chr, fnt);
    if ((source == NULL) || (*source == 0))     // this character is not in the font
      continue;
    image  = XGetImage(display, *source, 0, 0, fontbuilder->width, fontbuilder->height, ~0UL, ZPixmap);
    target = XCreatePixmap(display, win, cell_width, cell_height, 1);
    bitmap_gc = XCreateGC(display, target, 0, &values);
    XSetForeground(display, bitmap_gc, 0);
    XFillRectangle(display, target, bitmap_gc, 0, 0, cell_width, cell_height);
    XSetForeground(display, bitmap_gc, 1);
    for (y = 0; y < fontbuilder->height; y++) {
      for (x = 0; x < fontbuilder->width; x++) {
        if (XGetPixel(image, x, y) == 0)
          continue;
        // a run of set pixels on one line is drawn with one rectangle
        x0 = x;
        while ((x + 1 < fontbuilder->width) && (XGetPixel(image, x + 1, y) != 0))
          x++;
        XFillRectangle(display, target, bitmap_gc, ScaledEdge(x0), VerticalEdge(y), ScaledEdge(x + 1) - ScaledEdge(x0), VerticalEdge(y + 1) - VerticalEdge(y));
      }
    }
    XFreeGC(display, bitmap_gc);
    XDestroyImage(image);
    scaled_char[chr] = target;
  }
}

// Scroll the view back in the history by delta lines (negative: forward), within the limits
static void
ScrollBack(int delta) {
  int offset;

  offset = view_offset + delta;
  if (offset > history_count)
    offset = history_count;
  if (offset < 0)
    offset = 0;
  if (offset != view_offset) {
    view_offset = offset;
    UpdateTitle();
  }
}

// A line has scrolled off the top of the screen: keep it in the history
static void
PushHistory(const unsigned char *row) {
  memcpy(history[history_head], row, MAX_COLUMNS);
  history_head = (history_head + 1) % HISTORY_LINES;
  if (history_count < HISTORY_LINES)
    history_count++;
  // when the view is scrolled back, keep the same text on the screen
  if ((view_offset > 0) && (view_offset < history_count)) {
    view_offset++;
    UpdateTitle();
  }
}

// What is shown at (l, c) of the window: the live screen, or the screen scrolled back
// in the history. Line l - view_offset of the live screen is shown on line l, when it
// is negative the line comes from the history (-1 is the last line that scrolled off).
static unsigned char
ViewChar(int l, int c) {
  int index;

  if (view_offset == 0)
    return screen_data[l][c];
  index = l - view_offset;
  if (index >= 0)
    return screen_data[index][c];
  index = ((history_head + index) % HISTORY_LINES + HISTORY_LINES) % HISTORY_LINES;
  return history[index][c];
}

// Position and size in pixels of the thumb. Its size is the part of the whole text
// (history + screen) that is on the screen. Its top goes from 0, the oldest lines, to
// track - size, the live screen.
static void
ThumbGeometry(int *top, int *size) {
  int track = cell_height * console.Lines;
  int total = history_count + console.Lines;

  *size = track * console.Lines / total;
  if (*size < THUMB_MIN)
    *size = THUMB_MIN;
  if (*size > track)
    *size = track;
  if (history_count == 0)
    *top = track - *size;
  else
    *top = (track - *size) * (history_count - view_offset) / history_count;
}

static void
DrawScrollbar() {
  int x = cell_width * console.Columns;
  int height = cell_height * console.Lines;
  int top, size;

  ThumbGeometry(&top, &size);
  XSetForeground(display, gc, color[BACKGROUND_COLOR]);
  XFillRectangle(display, win, gc, x, 0, scrollbar_width, height);
  XSetForeground(display, gc, color[FOREGROUND_COLOR]);
  XDrawRectangle(display, win, gc, x, 0, scrollbar_width - 1, height - 1);
  XFillRectangle(display, win, gc, x + ScaledEdge(3), top + 2, scrollbar_width - 2 * ScaledEdge(3), size - 4);
  drawn_offset = view_offset;
  drawn_count  = history_count;
}

// the thumb is dragged: its top is now at top pixels, scroll the view to that place
static void
DragThumb(int top) {
  int thumb_top, size, range, offset;

  ThumbGeometry(&thumb_top, &size);
  range = cell_height * console.Lines - size;
  if (range <= 0)
    return;
  if (top < 0)
    top = 0;
  if (top > range)
    top = range;
  offset = history_count - (top * history_count + range / 2) / range;
  ScrollBack(offset - view_offset);
}

static int
Init(void *param) {
  unsigned int width, height;
  int x=0, y=0;
  unsigned int border_width = 4;
  //  unsigned int display_width, display_height;
  char *window_name = base_title;
  char *icon_name = base_title;
  XGCValues values;
  XSizeHints size_hints;
  char *display_name = NULL;
  XColor	 rgb;
  Colormap       colormap;
  int i,k;
  FontBuilder *fb;

  fb = (FontBuilder *) param;
  for (i = 0; i < MAX_LINES; i++) {
    for (k = 0; k < MAX_COLUMNS; k++) {   
      screen_data[i][k] = ' ';
      real_screen_data[i][k] = ' ';
    }
  }  
  for (k= 0; k < 4; k++) 
    for (i = 0; i < 256; i++) 
	keyseq[k][i] = 0x00;
  kbdqueue = QueueAlloc();
  initkeymaps();
  if ((display = XOpenDisplay(display_name)) == NULL) {
    fprintf(stderr, "cannot connect to X server %s\n",
	    XDisplayName(display_name));
    exit(-1);
  }
  fontbuilder = fb;
  screen = DefaultScreen(display);
  //  display_width = DisplayWidth(display, screen);
  //display_height = DisplayHeight(display, screen);
  scale = ChooseScale();
  line_repeat = (requested_scan == 2) ? 2 : 1;
  cell_width  = ScaledEdge(fontbuilder->width);
  cell_height = VerticalEdge(fontbuilder->height);
  scrollbar_width = ScaledEdge(SCROLLBAR_WIDTH);
  width  = cell_width  * console.Columns + scrollbar_width;
  height = cell_height * console.Lines;
  win = XCreateSimpleWindow(display, RootWindow(display, screen),
			    x, y, width, height, border_width,
			    BlackPixel(display, screen),
			    WhitePixel(display, screen));
  icon = XCreateBitmapFromData(display, win, sorceress_bits,
			       sorceress_width, sorceress_height);
  // the window has one size only (minimum = maximum): it can not be resized
  size_hints.flags      = PPosition | PSize | PMinSize | PMaxSize;
  size_hints.x          = x;
  size_hints.y          = y;
  size_hints.width      = width;
  size_hints.height     = height;
  size_hints.min_width  = width;
  size_hints.min_height = height;
  size_hints.max_width  = width;
  size_hints.max_height = height;
  XSetStandardProperties(display, win, window_name, icon_name,
			 icon, NULL, 0, &size_hints);
  XSelectInput(display, win, ExposureMask | 
	                     KeyPressMask | KeyReleaseMask | 
	                     ButtonPressMask | ButtonReleaseMask | ButtonMotionMask | 
	                     EnterWindowMask | LeaveWindowMask);
  DndInit(display, win, DropFile);           // files can be dropped on the window
  gc = XCreateGC(display, win, 0, &values);
  colormap = DefaultColormap(display, screen);
  for(i=0;i<MAXCOLORS;i++) {
    if(!XParseColor(display, colormap, colorname[i], &rgb) ||
       !XAllocColor(display, colormap, &rgb ))
      break;
    else	
      color[i] = rgb.pixel;
  }
  XSetForeground(display, gc, color[FOREGROUND_COLOR]);
  XSetBackground(display, gc, color[BACKGROUND_COLOR]);
  cursor = XCreateFontCursor(display, XC_X_cursor);
  XMapWindow(display, win);
  while (1) {
    XNextEvent(display, &event);
    printf("event: %d\n", event.type);
    if (event.type == Expose)
      return 0;
  }
}

static int
Exit()
{
  XFlush(display);
  XFreeGC(display, gc);
  XCloseDisplay(display);
  if (kbdqueue)
    QueueFree(kbdqueue);
  TerminalClose(terminal);
  terminal = NULL;
  return 0;
}

static int
ClearScreen() {
  int l, c;

  XSetBackground(display, gc, color[FOREGROUND_COLOR]);
  XSetForeground(display, gc, color[BACKGROUND_COLOR]);
  XFillRectangle(display, win, gc, 0, 0, cell_width * console.Columns, cell_height * console.Lines);
  // the window is blank: the text and what is believed to be drawn are blank too
  for (l = 0; l < MAX_LINES; l++)
    for (c = 0; c < MAX_COLUMNS; c++)
      screen_data[l][c] = real_screen_data[l][c] = ' ';
  shown_line = -1;
  XFlush(display);
  return 0;
}

static int
ScrollUp(int n) {
  //  XCopyArea(display, win, win, gc, 
  //	     0, fontbuilder->height * n, 
  //	     fontbuilder->width * console.Columns, fontbuilder->height * (console.Lines - n),
  //	     0,  0);
  //  XFillRectangle(display, win, gc, 
  //		 0, (console.Lines - n) * fontbuilder->height, 
  //		 fontbuilder->width * console.Columns, fontbuilder->height * n);
  //  XFlush(display);
  return 0;
}

static int
ScrollDown(int n) {
  //  XCopyArea(display, win, win, gc, 
  //	     0,  0,
  //	     fontbuilder->width * console.Columns, fontbuilder->height * (console.Lines - n),
  //	     0, fontbuilder->height * n);
  //  XFillRectangle(display, win, gc, 
  //  		 0, 0, 
  //		 fontbuilder->width * console.Columns, fontbuilder->height * n);
  //  XFlush(display);
  return 0;
}

static int
CursorOn()
{
  //  XDefineCursor(display, win, cursor);
  //  XFlush(display);
  return 0;
}

static int
CursorOff()
{
  //  XUndefineCursor(display, win);
  //  XFlush(display);
  return 0;
}

// a character in the colors given (the indexes in color[])
static void
DrawCharColors(unsigned char chr, int line, int column, int foreground, int background) {
  Pixmap pixmap;

  if (scale == 1.0 && line_repeat == 1)
    pixmap = *(Pixmap *) fontbuilder->Char((int) chr & 0x7f, fnt);
  else
    pixmap = scaled_char[chr & 0x7f];
  XSetBackground(display, gc, color[background]);
  XSetForeground(display, gc, color[foreground]);
  XCopyPlane(display, pixmap, win, gc, 
	     0, 0, 
	     cell_width, cell_height,
	     column * cell_width, line * cell_height, 1);
}

// A console can be asked to show the characters with the bit 7 set in inverse video (the screen of the
// video board IVG09 uses it, see ivg_console.c).  Without that request the bit 7 is not used, as always.
static int inverse_enabled = 0;

__attribute__((visibility("default")))
void
console_inverse(int on) {
  inverse_enabled = on;
  memset(real_screen_data, 0xFF, sizeof(real_screen_data));    // everything is drawn again
}

static int
RealDrawChar(unsigned char chr, int line, int column) {
  if (inverse_enabled && (chr & 0x80))
    DrawCharColors(chr, line, column, BACKGROUND_COLOR, FOREGROUND_COLOR);
  else
    DrawCharColors(chr, line, column, FOREGROUND_COLOR, BACKGROUND_COLOR);
  return 0;
}

// the cursor in its cell, "on" is the visible half of the blink
static void
DrawCursor(int line, int column, int on) {
  unsigned char under = ViewChar(line, column);
  int thickness;

  switch (cursor_style.kind) {
  case CURSOR_CHAR:
    RealDrawChar(on ? charmap[cursor_style.code] : 0x20, line, column);
    break;
  case CURSOR_BLOCK:
    if (on)
      DrawCharColors(under, line, column, BACKGROUND_COLOR, FOREGROUND_COLOR);
    else
      RealDrawChar(under, line, column);
    break;
  case CURSOR_UNDERLINE:
    RealDrawChar(under, line, column);
    if (on) {
      thickness = (cell_height >= 8) ? cell_height / 8 : 1;
      XFillRectangle(display, win, gc, column * cell_width, (line + 1) * cell_height - thickness,
		     cell_width, thickness);
    }
    break;
  case CURSOR_NONE:
    RealDrawChar(under, line, column);
    break;
  }
}

static int
DrawChar(unsigned char chr, int line, int column) {
  screen_data[line][column] = chr;
  return 0;
}

static int
RingBell()
{
  XBell(display, 100);
  return 0;
}

static int
MakeBitmap(char *bits, void **ptr, int width, int height) {
  *ptr = (void *) XCreateBitmapFromData(display, win, bits, width, height);
  return 0;
}

static int
DestroyBitmap(void *ptr) {
  XFreePixmap(display, (Pixmap) ptr);
  return 0;
}

static int
Service() {
  int l, c;
  int cursor_visible;
  
  tick++;
  if (tick >= 23) {
    tick = 0;
    if (phase == 0)
      phase = 1;
    else
      phase = 0;
  }
  Event();
  TypeNext();
  // The cursor is drawn over the character below it. When it moves, blinks or is
  // hidden (phase 2, a character has just been written) that cell is believed to
  // be unknown, so the loop below draws its character again.
  cursor_visible = (view_offset == 0) && (phase != 2);
  if ((shown_line >= 0) &&
      (!cursor_visible || (shown_line != line) || (shown_column != column) || (shown_phase != phase))) {
    real_screen_data[shown_line][shown_column] = 0xFF;
    shown_line = -1;
  }
  for (l = 0; l < console.Lines; l++) {
    for (c = 0; c < console.Columns; c++) {
      if (ViewChar(l, c) != real_screen_data[l][c]) {
      	RealDrawChar(ViewChar(l, c), l, c);
      	real_screen_data[l][c] = ViewChar(l, c);
	// a character has been drawn over the cursor
	if ((l == shown_line) && (c == shown_column))
	  shown_line = -1;
      }
    } 
  }
  if ((drawn_offset != view_offset) || (drawn_count != history_count))
    DrawScrollbar();
  if (cursor_visible && (shown_line < 0)) {
    DrawCursor(line, column, phase != 0);
    shown_line   = line;
    shown_column = column;
    shown_phase  = phase;
  }
  XFlush(display);
  return 0;
}

static int
Event() {
  XKeyEvent *keyevent;
  XButtonEvent *buttonevent;
  int thumb_top, thumb_size;
  int mode;
  int l, c;

  while (XPending(display)) {
    XNextEvent(display, &event);
    if (DndEvent(display, &event))
      continue;
    switch(event.type) {
    case KeyPress:
      // Shift + Page Up / Page Down scroll the history by a page, Shift + Home goes to
      // the oldest line and Shift + End back to the live screen.  The keysym is used,
      // not the keycode, because the keycodes depend on the X server.
      keyevent = (XKeyEvent *) &event;
      if (keyevent->state & ShiftMask) {
	switch(XLookupKeysym(keyevent, 0)) {
	case XK_Prior:
	case XK_KP_Prior:
	  ScrollBack(console.Lines - 1);
	  break;
	case XK_Next:
	case XK_KP_Next:
	  ScrollBack(-(console.Lines - 1));
	  break;
	case XK_Home:
	case XK_KP_Home:
	  ScrollBack(history_count);
	  break;
	case XK_End:
	case XK_KP_End:
	  ScrollBack(-view_offset);
	  break;
	}
      }
      if (!keymap_azerty)
	SystemKey(keyevent);
      break;

    case ButtonPress:
      // mouse wheel: button 4 is up (towards the older lines), button 5 is down
      buttonevent = (XButtonEvent *) &event;
      if (buttonevent->button == Button4)
	ScrollBack(WHEEL_LINES);
      else if (buttonevent->button == Button5)
	ScrollBack(-WHEEL_LINES);
      else if ((buttonevent->button == Button1) && (buttonevent->x >= cell_width * console.Columns)) {
	// scroll bar: a click on the thumb starts to drag it, a click on the track
	// above or below it scrolls by a page
	ThumbGeometry(&thumb_top, &thumb_size);
	if (buttonevent->y < thumb_top)
	  ScrollBack(console.Lines - 1);
	else if (buttonevent->y >= thumb_top + thumb_size)
	  ScrollBack(-(console.Lines - 1));
	else {
	  dragging = 1;
	  drag_grab = buttonevent->y - thumb_top;
	}
      }
      break;

    case MotionNotify:
      if (dragging)
	DragThumb(((XMotionEvent *) &event)->y - drag_grab);
      break;

    case ButtonRelease:
      if (((XButtonEvent *) &event)->button == Button1)
	dragging = 0;
      break;

    case KeyRelease:
      if (!keymap_azerty)             // the key has been taken when it was pressed
	break;
      mode = KBD_MODE_STANDARD;	
      keyevent = (XKeyEvent *) &event;
      if ((keyevent->state & 0x8c) == 0) { 
	mode = KBD_MODE_STANDARD;	
	if  (keyevent->state & 1)
	  mode = KBD_MODE_SHIFT;
      }
      if (keyevent->state & 0x80)      
	mode = KBD_MODE_ALT;
      if (keyevent->state & 0x04)     
	mode = KBD_MODE_CTRL;
      //      printf("keystate: %2x  keycode: %d, mode=%d\n", keyevent->state, keyevent->keycode, mode);
      if (keyseq[mode][keyevent->keycode] > 0x0l) {
	if (keyseq[mode][keyevent->keycode] == 0x100) {
	  int l, c;
	  
	  for (l = 0; l < console.Lines; l++)
	    for (c = 0; c < console.Columns; c++)	    
	      screen_data[l][c] = ' ';
	  line = cursor_line = 0;
	  column = cursor_column = 0;
	}
	else if (keyseq[mode][keyevent->keycode] == 0x101)
	  handle_reset();
	else {
	  // typing goes back to the live screen
	  ScrollBack(-view_offset);
	  EnQueue(kbdqueue, keyseq[mode][keyevent->keycode]);
	}
      }
      break;

      //    case Expose:
      //      exposeevent = (XExposeEvent *) &event;
      //      printf("x = %d, y = %d, widh = %d, heigh = %d\n", exposeevent->x, exposeevent->y, exposeevent->width, exposeevent->height);
      //      break;
    case Expose:
      // part of the window has been uncovered: forget what is believed to be on
      // the screen so Service() draws every character again
      for (l = 0; l < console.Lines; l++)
	for (c = 0; c < console.Columns; c++)
	  real_screen_data[l][c] = 0xFF;
      drawn_offset = -1;                // the scroll bar too
      break;
      
    }
  }
  return 0;
}

static int 
GetKey(unsigned char rowcode, unsigned char *keycode) {
  unsigned long code;
  *keycode = 0x00;   // default value, no key pressed
  if (kbdqueue != NULL) {
    DeQueue(kbdqueue, &code);
    *keycode = ((unsigned char) code);
  }
  return 0;
}

static int
KeyCount() {
  if (kbdqueue != NULL) 
    return QueueSize(kbdqueue);
  return 0;
}


// the screen goes up by one line, the first one goes to the history
static void ScrollScreenUp() {
  int l, c;

  PushHistory(screen_data[0]);
  for (l = 1; l < console.Lines; l++)
    for (c = 0; c < console.Columns; c++)
      screen_data[l-1][c] = screen_data[l][c];
  for (c = 0; c < console.Columns; c++)
    screen_data[console.Lines - 1][c] = ' ';
  line = console.Lines - 1;     // the line just completed has moved up by one
}

static void Move(int code) {
  
  switch(code) {
  case 0:
    line = 0;
    column = 0;
    break;
  case 1:
    column++;
    if (column < console.Columns)
      break;
  case 2:
    line++;
    column = 0;
    if (line < console.Lines)
      break;
  case 3:
    ScrollScreenUp();
    column = 0;
    break;
  }
}

/* ---- the screen, as the terminal sees it (see terminal.h) ---- */

static void
ScreenSize(int *lines, int *columns) {
  *lines   = console.Lines;
  *columns = console.Columns;
}

static void
ScreenWhere(int *l, int *c) {
  *l = line;
  *c = column;
}

static void
ScreenMoveTo(int l, int c) {
  line   = (l < 0) ? 0 : (l >= console.Lines) ? console.Lines - 1 : l;
  column = (c < 0) ? 0 : (c >= console.Columns) ? console.Columns - 1 : c;
}

// writes a character at the cursor, the cursor moves on (new line at the end of the line)
static void
ScreenGlyph(unsigned char ascii) {
  ascii &= 0x7f;
  if (charmap[ascii] < 0x80) {
    screen_data[line][column] = charmap[ascii];
    Move(1);
  }
}

static void
ScreenLineFeed() {
  if (line < console.Lines - 1)
    line++;
  else
    ScrollScreenUp();
}

// the screen goes down by one line (nothing goes to the history)
static void
ScreenReverseFeed() {
  int l, c;

  if (line > 0) {
    line--;
    return;
  }
  for (l = console.Lines - 1; l > 0; l--)
    for (c = 0; c < console.Columns; c++)
      screen_data[l][c] = screen_data[l-1][c];
  for (c = 0; c < console.Columns; c++)
    screen_data[0][c] = ' ';
}

// erase screen_data from (l1, c1) to (l2, c2) included, in screen order
static void
ScreenErase(int l1, int c1, int l2, int c2) {
  int l, c;

  for (l = l1; l <= l2; l++)
    for (c = (l == l1) ? c1 : 0; c <= ((l == l2) ? c2 : console.Columns - 1); c++)
      screen_data[l][c] = ' ';
}

// n lines inserted at the cursor line : the lines below go down, the last ones are lost
static void
ScreenInsertLines(int n) {
  int l, c;

  if (n > console.Lines - line)
    n = console.Lines - line;
  for (l = console.Lines - 1; l >= line + n; l--)
    for (c = 0; c < console.Columns; c++)
      screen_data[l][c] = screen_data[l-n][c];
  ScreenErase(line, 0, line + n - 1, console.Columns - 1);
}

// n lines deleted at the cursor line : the lines below go up, blank lines come at the bottom
static void
ScreenDeleteLines(int n) {
  int l, c;

  if (n > console.Lines - line)
    n = console.Lines - line;
  for (l = line; l < console.Lines - n; l++)
    for (c = 0; c < console.Columns; c++)
      screen_data[l][c] = screen_data[l+n][c];
  ScreenErase(console.Lines - n, 0, console.Lines - 1, console.Columns - 1);
}

// n blank characters inserted at the cursor : the end of the line goes right
static void
ScreenInsertChars(int n) {
  int c;

  if (n > console.Columns - column)
    n = console.Columns - column;
  for (c = console.Columns - 1; c >= column + n; c--)
    screen_data[line][c] = screen_data[line][c-n];
  ScreenErase(line, column, line, column + n - 1);
}

// n characters deleted at the cursor : the end of the line goes left
static void
ScreenDeleteChars(int n) {
  int c;

  if (n > console.Columns - column)
    n = console.Columns - column;
  for (c = column; c < console.Columns - n; c++)
    screen_data[line][c] = screen_data[line][c+n];
  ScreenErase(line, console.Columns - n, line, console.Columns - 1);
}

static void
ScreenBell() {
  RingBell();
}

static const ScreenOps screen_ops = {
  ScreenSize,
  ScreenWhere,
  ScreenMoveTo,
  ScreenGlyph,
  ScreenLineFeed,
  ScreenReverseFeed,
  ScreenErase,
  ScreenInsertLines,
  ScreenDeleteLines,
  ScreenInsertChars,
  ScreenDeleteChars,
  ScreenBell
};

// the bytes of the machine go to the terminal
static int
Put(unsigned char c) {
  phase = 2;                           // hide the cursor, Service() draws it again
  if (terminal != NULL)
    TerminalChar(terminal, c & 0x7f);
  return 0;
}

