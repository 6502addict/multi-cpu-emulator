/*
 * font.c : common loader of the text fonts (.fnt), see font.h
 *
 * Format of a .fnt file (text) :
 *
 *   S: 64          number of glyphs        (informative)
 *   W: 5           visible width           (informative)
 *   H: 8           height of a glyph       (else the highest row found + 1)
 *   M: ascii       order of the glyphs : "ascii" is the glyph of the ASCII code, as in the
 *                  ROM of a terminal (tvi950).  "screen", or no M: line, is the code of a
 *                  video board of 64 characters (@ A-Z [ \ ] ^ _ then space, digits...),
 *                  which is the case of replica1.fnt and swtpc.fnt
 *
 *   P:31           position of the glyph (decimal, or hexadecimal when one
 *                  of the P: lines of the file has a letter A-F)
 *   C:76543210     header of the columns : its length is the width of the cell
 *   0:XXX ***      one line per row, the tag is the row number in hexadecimal
 *   1:...          (0-9, a-f, lower case); a '*' is a pixel, anything else is not
 *   Z:             end of the font (optional)
 *
 * A row found twice : the last one wins.  A row missing : empty.  A glyph missing :
 * blank.  This is what the former fontcompile did, so the glyphs are the same.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ctype.h>
#include <strings.h>
#include <limits.h>

#include "../machine.h"
#include "../empath.h"
#include "font.h"

#define GLYPHS      256
#define MAX_ROWS    16
#define MAX_COLUMNS 32
#define DEFAULT_COLUMNS 8

static FontBuilder  builder;
static char         builder_name[] = "FontBuilder";
static int          cell_columns;                  // columns of the font
static int          cell_rows;                     // rows of the font
static int          zoom_factor;
static uint32_t     rows[GLYPHS][MAX_ROWS];        // bit x = pixel x (0 = left)
static void        *glyphs[GLYPHS];                // bitmaps made by Console->MakeBitmap
static int          made;
static int          ascii_order;                   // M: ascii
static uint32_t     seen[GLYPHS];                  // rows found in the file, one bit per row

static int   FontLoad(Console *, const char *);
static void *FontChar(int, int);

static int
row_tag(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  return -1;
}

// the text after "tag:" up to the end of the line, without the line end
static char *
line_text(char *line) {
  size_t l;

  line += 2;
  l = strlen(line);
  while (l > 0 && (line[l - 1] == '\n' || line[l - 1] == '\r'))
    line[--l] = '\0';
  return line;
}

static char *
read_file(const char *path) {
  FILE  *fp;
  long   size;
  char  *data;

  if ((fp = fopen(path, "rb")) == NULL)
    return NULL;
  fseek(fp, 0, SEEK_END);
  size = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (size < 0 || (data = malloc(size + 1)) == NULL) {
    fclose(fp);
    return NULL;
  }
  if (fread(data, 1, size, fp) != (size_t) size) {
    free(data);
    fclose(fp);
    return NULL;
  }
  data[size] = '\0';
  fclose(fp);
  return data;
}

// the P: values are hexadecimal when one of them has a letter
static int
positions_are_hex(const char *data) {
  const char *p = data;

  while (*p) {
    if (p[0] == 'P' && p[1] == ':') {
      const char *q;

      for (q = p + 2; *q && *q != '\n'; q++)
        if (toupper((unsigned char) *q) >= 'A' && toupper((unsigned char) *q) <= 'F')
          return 1;
    }
    while (*p && *p != '\n')
      p++;
    if (*p)
      p++;
  }
  return 0;
}

static int
parse(char *data, const char *path) {
  char    *save = NULL, *line;
  int      base = positions_are_hex(data) ? 16 : 10;
  int      position = -1;
  int      header_height = 0;
  int      highest_row = -1;
  int      columns = 0;
  int      incomplete, first = 0;

  memset(rows, 0, sizeof(rows));
  memset(seen, 0, sizeof(seen));
  ascii_order = 0;
  for (line = strtok_r(data, "\n", &save); line != NULL; line = strtok_r(NULL, "\n", &save)) {
    int tag;

    if (line[0] == '\0' || line[1] != ':')
      continue;
    tag = line[0];
    if (tag == 'Z')
      break;
    if (tag == 'S' || tag == 'W')
      continue;
    if (tag == 'M') {                           // M: ascii | screen
      char *text = line + 2;

      while (*text == ' ')
        text++;
      ascii_order = (strncasecmp(text, "ascii", 5) == 0);
      continue;
    }
    if (tag == 'H') {
      header_height = atoi(line + 2);
      continue;
    }
    if (tag == 'P') {
      position = (int) strtol(line + 2, NULL, base);
      continue;
    }
    if (tag == 'C') {
      char *text = line_text(line);
      size_t l = strlen(text);

      while (l > 0 && text[l - 1] == ' ')
        text[--l] = '\0';
      if (columns == 0 && l > 0)
        columns = (int) l;
      continue;
    }
    if ((tag = row_tag(tag)) >= 0 && position >= 0 && position < GLYPHS) {
      char    *text = line_text(line);
      uint32_t bits = 0;
      int      x;

      for (x = 0; text[x] && x < MAX_COLUMNS; x++)
        if (text[x] == '*')
          bits |= (uint32_t) 1 << x;
      if (seen[position] & (1u << tag))
        printf("font: %s: glyph %d, row %x defined twice (the last one is used)\n", path, position, tag);
      seen[position] |= 1u << tag;
      rows[position][tag] = bits;
      if (tag > highest_row)
        highest_row = tag;
    }
  }
  if (highest_row < 0)
    return -1;
  cell_columns = (columns > 0) ? columns : DEFAULT_COLUMNS;
  if (cell_columns > MAX_COLUMNS)
    cell_columns = MAX_COLUMNS;
  cell_rows = (header_height > highest_row + 1) ? header_height : highest_row + 1;
  if (cell_rows > MAX_ROWS)
    cell_rows = MAX_ROWS;
  incomplete = 0;
  for (position = 0; position < GLYPHS; position++)
    if (seen[position] != 0 && seen[position] != (1u << cell_rows) - 1) {
      if (incomplete++ == 0)
        first = position;
    }
  if (incomplete > 0)
    printf("font: %s: %d glyphs have missing rows (they stay empty), the first is %d\n", path, incomplete, first);
  return 0;
}

FontBuilder *
FontBuilderOpen(const char *name, int zoom) {
  char *data;
  char  path[PATH_MAX];

  if (em_lib_path("consoles/fonts", ".fnt", name, path, sizeof(path)) == NULL)
    return NULL;
  if ((data = read_file(path)) == NULL) {
    printf("font: cannot read %s\n", path);
    return NULL;
  }
  if (parse(data, path) != 0) {
    printf("font: no glyph in %s\n", path);
    free(data);
    return NULL;
  }
  free(data);
  if (zoom < 1)                                 // automatic : the small fonts (8 columns) are doubled
    zoom = (cell_columns <= 8) ? 2 : 1;
  zoom_factor    = zoom;
  builder.name   = builder_name;
  builder.width  = cell_columns * zoom;
  builder.height = cell_rows * zoom;
  builder.Load   = FontLoad;
  builder.Char   = FontChar;
  made = 0;
  memset(glyphs, 0, sizeof(glyphs));
  return &builder;
}

void
FontBuilderClose(FontBuilder *fb) {
  // the bitmaps belong to the console (DestroyBitmap), nothing else is allocated
  (void) fb;
}

int
FontIsAscii(FontBuilder *fb) {
  (void) fb;
  return ascii_order;
}

int
FontPixel(FontBuilder *fb, int glyph, int x, int y) {
  if (glyph < 0 || glyph >= GLYPHS || x < 0 || x >= cell_columns || y < 0 || y >= cell_rows)
    return 0;
  return (rows[glyph][y] >> x) & 1;
}

// builds the bitmaps (X bitmap format : 8 pixels per byte, the left pixel is bit 0)
static int
FontLoad(Console *console, const char *path) {
  int      glyph, x, y, i, j;
  int      stride = (builder.width + 7) / 8;
  char    *buffer;

  (void) path;                      // the file is read by FontBuilderOpen()
  if ((buffer = malloc((size_t) stride * builder.height)) == NULL)
    return 1;
  for (glyph = 0; glyph < GLYPHS; glyph++) {
    memset(buffer, 0, (size_t) stride * builder.height);
    for (y = 0; y < cell_rows; y++)
      for (x = 0; x < cell_columns; x++) {
        if (((rows[glyph][y] >> x) & 1) == 0)
          continue;
        for (j = 0; j < zoom_factor; j++)
          for (i = 0; i < zoom_factor; i++) {
            int px = x * zoom_factor + i;
            int py = y * zoom_factor + j;

            buffer[py * stride + px / 8] |= (char) (1 << (px % 8));
          }
      }
    console->MakeBitmap(buffer, &glyphs[glyph], builder.width, builder.height);
  }
  free(buffer);
  made = 1;
  return 0;
}

static void *
FontChar(int chr, int fnt) {
  return &glyphs[(fnt * 128 + chr) & (GLYPHS - 1)];
}
