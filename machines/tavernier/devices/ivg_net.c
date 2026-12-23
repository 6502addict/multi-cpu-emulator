/*
 * The screen and the keyboard of the video board IVG09 on a serial line (net:, tty: ...).
 *
 * The same job as ivg_console, but the screen is a terminal at the other end of a channel (a telnet,
 * ZOC set as a TVI950) : em keeps a copy of what the terminal shows (the shadow), and at each service
 * of the console it compares it with what the board displays (RAM, 6845).  Only the differences are
 * sent, as short sequences.  The whole screen is sent again when somebody connects, when the
 * geometry of the 6845 changes, and when Ctrl-R is typed.
 *
 *    - the sequences of the terminal "tvi950" : ESC = row column (+$20) for the cursor, ESC * to clear,
 *      ESC G n for the video attributes (4 reverse, 2 blink) and ESC G 0 to end them.  With
 *      term=ansi : ESC [ row ; column H, ESC [ 2 J, ESC [ 7 m (reverse), 5 (blink), 2 (half tone), 0.
 *    - the cursor is the cursor of the 6845 (R14, R15), the bell of the board sends BEL
 *    - what the terminal sends goes to the PIA of the board (PB, strobe CB1), Ctrl-R is not sent
 *      (it repaints the screen)
 *    - the cell in the last column of the last line is not drawn : writing there makes many
 *      terminals scroll
 *
 * Not done : the graphic mode, the half tone with the tvi950 (its code is not the same on all the
 * models), the real characters of the board.
 *
 * Usage : device.attach("ivg_net.so", 0, 0, "attach=net:8001:any:nohold,term=tvi950");
 *         attach the board (ivg_ram, ivg_pia, mc6845) before.  The console of the machine is not needed.
 *
 * Source of the sequences of the TVI950 : Shuford, televideo.terminfo.txt (cup, clear, smso = ESC G 4,
 * rmso = ESC G 0), and televideo_codes_news.txt (ESC G sets the attributes with flags : 6 is reverse blink).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#include "machine.h"
#include "console.h"

#define WORDS          4096
#define MAX_ROWS       32
#define MAX_COLUMNS    80
#define CTRL_R         0x12

#define ATTRIBUTE_BLINK    0x02
#define ATTRIBUTE_INVERSE  0x04
#define ATTRIBUTE_HALF     0x08

#define REG_COLUMNS    1
#define REG_ROWS       6
#define REG_START_H    12
#define REG_START_L    13
#define REG_CURSOR_H   14
#define REG_CURSOR_L   15

        Device       *DeviceInit();
static int            net_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            net_detach_ (Machine *);
static void           net_reset   (Machine *);
static uint8_t        net_read    (Machine *, uint32_t);
static void           net_write   (Machine *, uint32_t, uint8_t);

Device device = {
  "ivg_net",
  net_attach,
  net_detach_,
  net_reset,
  net_read,
  net_write,
  0
};

static Machine  *owner;
static Console  *inner;                /* the console of the script, or the null console */
static Console   wrapper;
static Channel  *line;                 /* the terminal */
static int     (*is_connected)(Channel *);
static int       ansi;                 /* term=ansi, else the tvi950 */

/* the shadow : what the terminal shows, -1 = unknown */
static int       shadow[MAX_ROWS][MAX_COLUMNS];
static int       shadow_rows, shadow_columns;
static int       cursor_row = -1, cursor_column = -1;
static int       attributes_sent;      /* the attributes the terminal has now (inverse, blink, half) */
static int       was_connected;
static int       repaint = 1;
static int       last_ram_writes  = -1;
static int       last_crtc_writes = -1;
static int       last_beeps;

Device *
DeviceInit() {
  return &device;
}

/* ---------------- what is sent to the terminal ---------------- */

static void
send_text(const char *text) {
  for (; *text != '\0'; text++)
    line->Put(line, (unsigned char) *text);
}

static void
send_number(int value) {
  char text[16];

  snprintf(text, sizeof(text), "%d", value);
  send_text(text);
}

static void
move_to(int row, int column) {
  if (ansi) {
    send_text("\033[");
    send_number(row + 1);
    send_text(";");
    send_number(column + 1);
    send_text("H");
  } else {
    send_text("\033=");
    line->Put(line, (unsigned char) (0x20 + row));
    line->Put(line, (unsigned char) (0x20 + column));
  }
}

static void
clear_screen(void) {
  send_text(ansi ? "\033[2J" : "\033*");
  attributes_sent = 0;
}

/* The attributes of the next characters : reverse (4), blink (2) and for the ansi the half tone. */
static void
set_attributes(int attributes) {
  int code;

  if (attributes == attributes_sent)
    return;
  if (ansi) {
    send_text("\033[0");
    if (attributes & ATTRIBUTE_INVERSE)
      send_text(";7");
    if (attributes & ATTRIBUTE_BLINK)
      send_text(";5");
    if (attributes & ATTRIBUTE_HALF)
      send_text(";2");
    send_text("m");
  } else {
    code = ((attributes & ATTRIBUTE_BLINK) ? 2 : 0) | ((attributes & ATTRIBUTE_INVERSE) ? 4 : 0);
    send_text("\033G");
    line->Put(line, (unsigned char) ('0' + code));
  }
  attributes_sent = attributes;
}

/* ---------------- the screen of the board ---------------- */

static int
register_of(int number) {
  int value = DeviceControl(owner, "mc6845", "reg", (uint32_t) number);

  return value < 0 ? 0 : value;
}

/* a word of the RAM as the cell of the shadow : the attributes in the bits 8-10, the code in the bits 0-6 */
static int
cell_of(int word) {
  int cell = DeviceControl(owner, "ivg_ram", "cell", (uint32_t) word);
  int code, attributes;

  if (cell < 0)
    return ' ';
  code       = cell & 0x7F;
  attributes = (cell >> 8) & (ATTRIBUTE_BLINK | ATTRIBUTE_INVERSE | ATTRIBUTE_HALF);
  if (code < 0x20)
    code = ' ';
  return (attributes << 8) | code;
}

static void
forget_shadow(void) {
  int row, column;

  for (row = 0; row < MAX_ROWS; row++)
    for (column = 0; column < MAX_COLUMNS; column++)
      shadow[row][column] = -1;
  cursor_row = cursor_column = -1;
}

/* Sends the cells that are different from the shadow : a run of cells of one line with the same
 * attributes is one move of the cursor and the characters. */
static void
send_differences(int rows, int columns, int start) {
  int row, column, first, cell, attributes;

  for (row = 0; row < rows; row++) {
    column = 0;
    while (column < columns) {
      cell = cell_of((start + row * columns + column) % WORDS);
      if (cell == shadow[row][column] || (row == rows - 1 && column == columns - 1)) {
        column++;
        continue;
      }
      first      = column;
      attributes = cell >> 8;
      move_to(row, first);
      cursor_row = cursor_column = -1;
      set_attributes(attributes);
      while (column < columns && !(row == rows - 1 && column == columns - 1)) {
        cell = cell_of((start + row * columns + column) % WORDS);
        if ((cell >> 8) != attributes)
          break;
        if (cell == shadow[row][column] && column > first + 3)   /* a long run that did not change : stop */
          break;
        line->Put(line, (unsigned char) (cell & 0x7F));
        shadow[row][column] = cell;
        column++;
      }
      set_attributes(0);
    }
  }
}

static void
send_cursor(int rows, int columns, int start) {
  int cursor = ((register_of(REG_CURSOR_H) << 8) | register_of(REG_CURSOR_L)) % WORDS;
  int offset = (cursor - start + WORDS) % WORDS;
  int row, column;

  if (columns == 0 || offset >= rows * columns)
    return;
  row    = offset / columns;
  column = offset % columns;
  if (row != cursor_row || column != cursor_column) {
    move_to(row, column);
    cursor_row    = row;
    cursor_column = column;
  }
}

/* ---------------- the keyboard ---------------- */

static void
read_keys(void) {
  unsigned char key;

  while (line->Count(line) > 0 && line->Get(line, &key)) {
    if (key == CTRL_R)
      repaint = 1;
    else
      DeviceControl(owner, "ivg_pia", "key", key);
  }
}

/* ---------------- the service of the console ---------------- */

static int
wrapper_service(void) {
  int columns, rows, start, ram_writes, crtc_writes, beeps, connected;

  connected = (is_connected != NULL) ? (*is_connected)(line) : 1;
  if (connected && !was_connected)
    repaint = 1;
  was_connected = connected;
  if (connected) {
    read_keys();
    columns     = register_of(REG_COLUMNS);
    rows        = register_of(REG_ROWS);
    if (columns > MAX_COLUMNS)
      columns = MAX_COLUMNS;
    if (rows > MAX_ROWS)
      rows = MAX_ROWS;
    start       = ((register_of(REG_START_H) << 8) | register_of(REG_START_L)) % WORDS;
    ram_writes  = DeviceControl(owner, "ivg_ram", "count", 0);
    crtc_writes = DeviceControl(owner, "mc6845", "count", 0);
    if (rows != shadow_rows || columns != shadow_columns) {
      shadow_rows    = rows;
      shadow_columns = columns;
      repaint        = 1;
    }
    if (repaint) {
      clear_screen();
      forget_shadow();
      repaint = 0;
    }
    if (ram_writes != last_ram_writes || crtc_writes != last_crtc_writes || cursor_row < 0) {
      last_ram_writes  = ram_writes;
      last_crtc_writes = crtc_writes;
      send_differences(rows, columns, start);
      send_cursor(rows, columns, start);
    }
    beeps = DeviceControl(owner, "ivg_pia", "beeps", 0);
    if (beeps > last_beeps)
      line->Put(line, 0x07);
    last_beeps = beeps;
  }
  return inner->Service();
}

/* ---------------- the device ---------------- */

static int
net_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];
  char term[16];

  if (!ChannelOption(param, "attach", spec, sizeof(spec))) {
    printf("ivg_net: the option attach= (net:8001:any ...) is needed\n");
    return -1;
  }
  ansi = (ChannelOption(param, "term", term, sizeof(term)) && strcmp(term, "ansi") == 0);
  if ((line = ChannelOpen(machine, spec)) == NULL)
    return -1;
  is_connected = (line->library != NULL) ? (int (*)(Channel *)) dlsym(line->library, "net_is_connected") : NULL;
  owner   = machine;
  inner   = machine->console;
  wrapper = *inner;
  wrapper.name    = "IVG09 net";
  wrapper.Service = wrapper_service;
  forget_shadow();
  repaint = 1;
  last_ram_writes = last_crtc_writes = -1;
  last_beeps = DeviceControl(machine, "ivg_pia", "beeps", 0);
  if (last_beeps < 0)
    last_beeps = 0;
  machine->console = &wrapper;
  return 0;
}

static int
net_detach_(Machine *machine) {
  if (machine->console == &wrapper)
    machine->console = inner;
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
net_reset(Machine *machine) {
}

static uint8_t
net_read(Machine *machine, uint32_t addr) {
  return 0xFF;
}

static void
net_write(Machine *machine, uint32_t addr, uint8_t value) {
}
