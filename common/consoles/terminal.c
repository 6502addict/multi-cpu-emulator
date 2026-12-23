/*
 * terminal.c : the terminals tty, ansi, vt100 and tvi950, see terminal.h
 *
 * The sequences of the tvi950 are those of its terminfo entry (Shuford's
 * televideo.terminfo.txt) : clear=ESC *, cup=ESC = r c (+0x20), home=^^, cuu1=^K,
 * cud1=LF, cub1=^H, cuf1=^L, el=ESC t, ed=ESC y, il1=ESC E, dl1=ESC R, dch1=ESC W,
 * smso=ESC G4, rmso=ESC G0, smul=ESC G8.  Down is also ^V (kcud1) and insert
 * character is ESC Q.
 */
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "terminal.h"

#define ESC          0x1B
#define MAX_PARAMS   8
#define TAB_SIZE     8

typedef enum {
  KIND_ANSI,                      // tty and ansi
  KIND_VT100,
  KIND_TVI950
} Kind;

typedef enum {
  STATE_NORMAL,
  STATE_ESC,                      // ESC received
  STATE_CSI,                      // ESC [ received, parameters expected
  STATE_SKIP,                     // ESC ( or ESC ) : one more character to ignore
  STATE_TVI_ROW,                  // ESC = received, the row follows
  STATE_TVI_COLUMN,               // ESC = row received, the column follows
  STATE_TVI_ATTRIBUTE             // ESC G received, the attribute follows
} State;

struct s_terminal {
  Kind             kind;
  const ScreenOps *screen;
  State            state;
  int              params[MAX_PARAMS];
  int              count;                       // parameters started
  int              private_mode;                // ESC [ ?
  int              row;                         // tvi950 : the row, waiting for the column
  int              saved_line;
  int              saved_column;
};

Terminal *
TerminalOpen(const char *name, const ScreenOps *screen) {
  Terminal *t;
  Kind kind;

  if (name == NULL || !strcmp(name, "tty") || !strcmp(name, "ansi"))
    kind = KIND_ANSI;
  else if (!strcmp(name, "vt100"))
    kind = KIND_VT100;
  else if (!strcmp(name, "tvi950"))
    kind = KIND_TVI950;
  else
    return NULL;
  if ((t = calloc(1, sizeof(Terminal))) == NULL)
    return NULL;
  t->kind   = kind;
  t->screen = screen;
  return t;
}

void
TerminalClose(Terminal *t) {
  free(t);
}

/* ---------------- helpers ---------------- */

static void
EraseToEndOfLine(Terminal *t) {
  int lines, columns, line, column;

  t->screen->Size(&lines, &columns);
  t->screen->Where(&line, &column);
  t->screen->Erase(line, column, line, columns - 1);
}

static void
EraseToEndOfScreen(Terminal *t) {
  int lines, columns, line, column;

  t->screen->Size(&lines, &columns);
  t->screen->Where(&line, &column);
  t->screen->Erase(line, column, lines - 1, columns - 1);
}

static void
EraseScreen(Terminal *t) {
  int lines, columns;

  t->screen->Size(&lines, &columns);
  t->screen->Erase(0, 0, lines - 1, columns - 1);
}

static void
Move(Terminal *t, int delta_line, int delta_column) {
  int line, column;

  t->screen->Where(&line, &column);
  t->screen->MoveTo(line + delta_line, column + delta_column);
}

static void
Tab(Terminal *t) {
  int line, column;

  t->screen->Where(&line, &column);
  t->screen->MoveTo(line, (column / TAB_SIZE + 1) * TAB_SIZE);
}

// the parameter n of a CSI sequence, with the default value when it is missing or 0
static int
Param(Terminal *t, int n, int default_value) {
  if (n >= t->count || t->params[n] == 0)
    return default_value;
  return t->params[n];
}

// the parameter n, 0 when missing (for J and K, where 0 is a real value)
static int
Mode(Terminal *t, int n) {
  return (n < t->count) ? t->params[n] : 0;
}

/* ---------------- control characters ---------------- */

// the control characters that all the terminals know (CR of the tty is done by the caller),
// return 1 when c is one of them
static int
Control(Terminal *t, unsigned char c) {
  int line, column;

  switch (c) {
  case 0x07:
    t->screen->Bell();
    return 1;
  case 0x08:
    t->screen->Where(&line, &column);
    if (column > 0)
      t->screen->MoveTo(line, column - 1);
    return 1;
  case 0x0D:
    t->screen->Where(&line, &column);
    t->screen->MoveTo(line, 0);
    return 1;
  case 0x0A:
    if (t->kind != KIND_ANSI)
      t->screen->LineFeed();
    return 1;
  case 0x09:
    if (t->kind != KIND_ANSI)
      Tab(t);
    return 1;
  }
  return 0;
}

/* ---------------- ANSI and VT100 ---------------- */

static void
CsiExecute(Terminal *t, int final) {
  int line, column;

  if (t->private_mode)                          // ESC [ ? ... : modes, nothing to do here
    return;
  switch (final) {
  case 'H':
  case 'f':
    t->screen->MoveTo(Param(t, 0, 1) - 1, Param(t, 1, 1) - 1);
    break;
  case 'A':
    Move(t, -Param(t, 0, 1), 0);
    break;
  case 'B':
    Move(t, Param(t, 0, 1), 0);
    break;
  case 'C':
    Move(t, 0, Param(t, 0, 1));
    break;
  case 'D':
    Move(t, 0, -Param(t, 0, 1));
    break;
  case 'J':
    switch (Mode(t, 0)) {
    case 0:
      EraseToEndOfScreen(t);
      break;
    case 1:
      t->screen->Where(&line, &column);
      t->screen->Erase(0, 0, line, column);
      break;
    case 2:
      EraseScreen(t);
      break;
    }
    break;
  case 'K':
    t->screen->Where(&line, &column);
    switch (Mode(t, 0)) {
    case 0:
      EraseToEndOfLine(t);
      break;
    case 1:
      t->screen->Erase(line, 0, line, column);
      break;
    case 2: {
      int lines, columns;

      t->screen->Size(&lines, &columns);
      t->screen->Erase(line, 0, line, columns - 1);
      break;
    }
    }
    break;
  case 'L':
    if (t->kind == KIND_VT100)
      t->screen->InsertLines(Param(t, 0, 1));
    break;
  case 'M':
    if (t->kind == KIND_VT100)
      t->screen->DeleteLines(Param(t, 0, 1));
    break;
  case '@':
    if (t->kind == KIND_VT100)
      t->screen->InsertChars(Param(t, 0, 1));
    break;
  case 'P':
    if (t->kind == KIND_VT100)
      t->screen->DeleteChars(Param(t, 0, 1));
    break;
  case 's':
    if (t->kind == KIND_VT100)
      t->screen->Where(&t->saved_line, &t->saved_column);
    break;
  case 'u':
    if (t->kind == KIND_VT100)
      t->screen->MoveTo(t->saved_line, t->saved_column);
    break;
  case 'm':                                     // video attributes : ignored for now
  default:
    break;
  }
}

static void
CsiChar(Terminal *t, unsigned char c) {
  if (c >= '0' && c <= '9') {
    if (t->count == 0)
      t->count = 1;
    if (t->count <= MAX_PARAMS)
      t->params[t->count - 1] = t->params[t->count - 1] * 10 + (c - '0');
  } else if (c == ';') {
    if (t->count == 0)
      t->count = 1;
    if (t->count < MAX_PARAMS)
      t->count++;
  } else if (c == '?') {
    t->private_mode = 1;
  } else if (c >= 0x40 && c <= 0x7E) {
    CsiExecute(t, c);
    t->state = STATE_NORMAL;
  } else if (c >= 0x20) {
    t->state = STATE_NORMAL;                    // an intermediate or illegal character : give up
  }
}

static void
AnsiEscChar(Terminal *t, unsigned char c) {
  int line, column;

  t->state = STATE_NORMAL;
  if (c == '[') {
    t->state        = STATE_CSI;
    t->count        = 0;
    t->private_mode = 0;
    memset(t->params, 0, sizeof(t->params));
    return;
  }
  if (t->kind != KIND_VT100)
    return;                                     // not a sequence we know : forget it
  switch (c) {
  case 'D':                                     // index
    t->screen->LineFeed();
    break;
  case 'E':                                     // next line
    t->screen->Where(&line, &column);
    t->screen->MoveTo(line, 0);
    t->screen->LineFeed();
    break;
  case 'M':                                     // reverse index
    t->screen->ReverseFeed();
    break;
  case '7':                                     // save the cursor
    t->screen->Where(&t->saved_line, &t->saved_column);
    break;
  case '8':                                     // restore the cursor
    t->screen->MoveTo(t->saved_line, t->saved_column);
    break;
  case 'c':                                     // reset
    EraseScreen(t);
    t->screen->MoveTo(0, 0);
    break;
  case '(':
  case ')':                                     // character sets : one more character, ignored
    t->state = STATE_SKIP;
    break;
  }
}

/* ---------------- TVI950 ---------------- */

static void
TviEscChar(Terminal *t, unsigned char c) {
  t->state = STATE_NORMAL;
  switch (c) {
  case '=':
    t->state = STATE_TVI_ROW;
    break;
  case 'G':
    t->state = STATE_TVI_ATTRIBUTE;
    break;
  case '*':
  case ':':
  case '+':                                     // clear the screen, the cursor goes home
    EraseScreen(t);
    t->screen->MoveTo(0, 0);
    break;
  case 't':
  case 'T':
    EraseToEndOfLine(t);
    break;
  case 'y':
  case 'Y':
    EraseToEndOfScreen(t);
    break;
  case 'E':
    t->screen->InsertLines(1);
    break;
  case 'R':
    t->screen->DeleteLines(1);
    break;
  case 'Q':
    t->screen->InsertChars(1);
    break;
  case 'W':
    t->screen->DeleteChars(1);
    break;
  default:                                      // unknown : forget it
    break;
  }
}

static int
TviControl(Terminal *t, unsigned char c) {
  switch (c) {
  case 0x0B:                                    // ^K up
    Move(t, -1, 0);
    return 1;
  case 0x16:                                    // ^V down
    Move(t, 1, 0);
    return 1;
  case 0x0C:                                    // ^L right
    Move(t, 0, 1);
    return 1;
  case 0x1E:                                    // ^^ home
    t->screen->MoveTo(0, 0);
    return 1;
  }
  return 0;
}

/* ---------------- the entry point ---------------- */

void
TerminalChar(Terminal *t, unsigned char c) {
  int line, column;

  switch (t->state) {
  case STATE_ESC:
    if (t->kind == KIND_TVI950)
      TviEscChar(t, c);
    else
      AnsiEscChar(t, c);
    return;
  case STATE_CSI:
    CsiChar(t, c);
    return;
  case STATE_SKIP:
  case STATE_TVI_ATTRIBUTE:
    t->state = STATE_NORMAL;
    return;
  case STATE_TVI_ROW:
    t->row   = (c >= 0x20) ? c - 0x20 : 0;
    t->state = STATE_TVI_COLUMN;
    return;
  case STATE_TVI_COLUMN:
    t->screen->MoveTo(t->row, (c >= 0x20) ? c - 0x20 : 0);
    t->state = STATE_NORMAL;
    return;
  case STATE_NORMAL:
    break;
  }
  if (c == ESC) {
    t->state = STATE_ESC;
    return;
  }
  if (t->kind == KIND_TVI950 && TviControl(t, c))
    return;
  if (c == 0x0D && t->kind == KIND_ANSI) {      // the new line of the tty
    t->screen->Where(&line, &column);
    t->screen->MoveTo(line, 0);
    t->screen->LineFeed();
    return;
  }
  if (Control(t, c))
    return;
  if (c >= 0x20)
    t->screen->Glyph(c);
}
