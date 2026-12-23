/*
 * font.h : common loader of the text fonts (.fnt) for the consoles
 *
 * One loader for all the consoles.  It reads the .fnt file directly, at run time
 * (no more .fon files, no more *_fontbuilder.c).
 *
 *   FontBuilder *fb = FontBuilderOpen("consoles/fonts/swtpc.fnt", 2);
 *   if (fb == NULL) ...                 the file is read, fb->width / fb->height are known
 *   console.Init(fb);                   the window can be sized from the cell size
 *   fb->Load(&console, NULL);           the bitmaps are made (the window exists now)
 *   pixmap = *(Pixmap *) fb->Char(chr, 0);
 *
 * zoom : every pixel of the font becomes zoom x zoom pixels (2 gives the 16 x 16
 * cells of the former fontbuilders for the 8 x 8 fonts).  0 is automatic : 2 for a font
 * of 8 columns or less, else 1.
 * Char(chr, fnt) returns the bitmap of the glyph  fnt * 128 + chr  (256 glyphs).
 * FontIsAscii() : the glyphs are in ASCII order (line "M: ascii" of the file), else they are
 * in the order of the screen codes of the console (64 characters : @ A-Z [ \ ] ^ _ ...).
 */
#ifndef FONT_H
#define FONT_H

/* needs machine.h (FontBuilder), included before by the console */

FontBuilder *FontBuilderOpen(const char *path, int zoom);
void         FontBuilderClose(FontBuilder *);

/* the raw pixels of a glyph, for tests : row y, bit x (0 = left) of the unzoomed font */
int          FontIsAscii(FontBuilder *);
int          FontPixel(FontBuilder *, int glyph, int x, int y);

#endif
