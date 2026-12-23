/*
 * terminal.h : the terminals of the consoles (option "term" of console.attach)
 *
 * A console is two parts.  The screen (window, font, cells, cursor, scroll back) knows
 * how to write a character, move the cursor, erase, scroll.  The terminal knows which
 * bytes mean what : it reads the bytes that the machine sends, and calls the screen.
 *
 *   tty, ansi   the characters, the ANSI sequences ESC [ ... H f A B C D J K m.
 *               CR makes a new line and LF is ignored : the machines of em send
 *               CR, or CR LF (this is how the console has always worked)
 *   vt100       ANSI with the usual rules (CR = column 0, LF = down) and more
 *               sequences : insert / delete line and character, save / restore
 *               the cursor, index, reverse index, reset
 *   tvi950      the Televideo 950, the terminal of the SWTPC : ESC = r c, ESC *,
 *               ESC t, ESC y, ESC E, ESC R, ESC W, ESC Q and the control characters
 *               ^H ^K ^L ^V ^^.  Video attributes (ESC G) are read and ignored.
 *
 * Usage :
 *
 *   Terminal *t = TerminalOpen("tvi950", &screen_ops);     NULL : unknown name
 *   TerminalChar(t, c);                                    for every byte of the machine
 *   TerminalClose(t);
 */
#ifndef TERMINAL_H
#define TERMINAL_H

// what the terminal needs from the screen.  Lines and columns start at 0.
typedef struct {
  void  (*Size)       (int *lines, int *columns);
  void  (*Where)      (int *line, int *column);
  void  (*MoveTo)     (int line, int column);              // the screen keeps the cursor inside
  void  (*Glyph)      (unsigned char ascii);               // write at the cursor and advance (wrap, scroll)
  void  (*LineFeed)   (void);                              // one line down, the screen scrolls at the bottom
  void  (*ReverseFeed)(void);                              // one line up, the screen scrolls down at the top
  void  (*Erase)      (int line1, int column1, int line2, int column2);   // in screen order, included
  void  (*InsertLines)(int n);                             // at the cursor line, the lines below go down
  void  (*DeleteLines)(int n);                             // at the cursor line, the lines below go up
  void  (*InsertChars)(int n);                             // at the cursor, the end of the line goes right
  void  (*DeleteChars)(int n);                             // at the cursor, the end of the line goes left
  void  (*Bell)       (void);
} ScreenOps;

typedef struct s_terminal Terminal;

Terminal *TerminalOpen(const char *name, const ScreenOps *screen);
void      TerminalChar(Terminal *, unsigned char c);
void      TerminalClose(Terminal *);

#endif
