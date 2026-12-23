/*
 * cursor.h : the style of the cursor of a console (option "cursor" of console.attach)
 *
 *   "block"       the character under the cursor in reverse video
 *   "underline"   a line under the character
 *   "none"        no cursor
 *   "@" (or any other printable character)
 *                 the character itself is the cursor, it replaces the one under it
 *                 (the cursor of the Apple 1 is "@")
 *
 * In every style the cursor blinks.  Header only, included by the consoles.
 */
#ifndef CURSOR_H
#define CURSOR_H

#include <string.h>

typedef enum {
  CURSOR_CHAR,
  CURSOR_BLOCK,
  CURSOR_UNDERLINE,
  CURSOR_NONE
} CursorKind;

typedef struct {
  CursorKind     kind;
  unsigned char  code;                     // CURSOR_CHAR : the ASCII code of the character
} CursorStyle;

/*
 * Translates the text of the option.  Returns 0, or -1 when the text is not a cursor
 * style.  The console converts the ASCII character to the glyph of its font when it draws.
 */
static int
CursorParse(const char *text, CursorStyle *style) {
  style->code = 0;
  if (!strcmp(text, "block"))
    style->kind = CURSOR_BLOCK;
  else if (!strcmp(text, "underline"))
    style->kind = CURSOR_UNDERLINE;
  else if (!strcmp(text, "none"))
    style->kind = CURSOR_NONE;
  else if (strlen(text) == 1 && (unsigned char) text[0] >= 0x20 && (unsigned char) text[0] < 0x7f) {
    style->kind = CURSOR_CHAR;
    style->code = (unsigned char) text[0];
  } else
    return -1;
  return 0;
}

#endif
