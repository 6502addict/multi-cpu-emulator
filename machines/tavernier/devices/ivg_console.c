/*
 * The screen and the keyboard of the video board IVG09.
 *
 * This device does not decode any address.  It takes the console of the machine (the window of
 * std_console, a text screen) and makes it the screen of the board : at each service of the console it
 * reads what the board holds (the RAM ivg_ram, the 6845, the PIA) and draws it.
 *
 *    - the screen is R6 rows of R1 characters (80 x 20 or 80 x 24 for TAVBUG), the first one is at the
 *      start address of the 6845 (R12, R13), the RAM has 4096 words and the addresses wrap around
 *    - the attributes kept with each character : PA1 blink, PA2 inverse video (PA3, half tone, is
 *      shown as a normal character for now)
 *    - the cursor is the cursor of the 6845 (R14, R15), drawn by the cursor of the console
 *    - the bell of the board (CB2 of the PIA) rings the bell of the console
 *    - the keys of the window go to the PIA of the board (PB, strobe CB1), the serial line has none
 *
 * Not done : the graphic mode (PA0 = 0, 128 x 256 points), the real characters of the board (the
 * generator is a PROM that is not available, the font of the console is used), the control codes
 * shown as characters.
 *
 * Usage : console.attach("std_console.so", { cols: 80, rows: 24, term: "tvi950", ... });   // before
 *         device.attach("ivg_console.so", 0, 0, null);                                       // after the board
 *
 * The console must have the sequences of the tvi950 (term: "tvi950") : the cursor is moved with ESC = .
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>

#include "machine.h"
#include "console.h"

#define WORDS          4096
#define BLINK_PERIOD   25                  /* services of the console for half a period */

#define ATTRIBUTE_BLINK    0x02
#define ATTRIBUTE_INVERSE  0x04

#define REG_COLUMNS    1
#define REG_ROWS       6
#define REG_START_H    12
#define REG_START_L    13
#define REG_CURSOR_H   14
#define REG_CURSOR_L   15

        Device       *DeviceInit();
static int            ivg_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            ivg_detach  (Machine *);
static void           ivg_reset   (Machine *);
static uint8_t        ivg_read    (Machine *, uint32_t);
static void           ivg_write   (Machine *, uint32_t, uint8_t);

Device device = {
  "ivg_console",
  ivg_attach,
  ivg_detach,
  ivg_reset,
  ivg_read,
  ivg_write,
  0
};

static Machine  *owner;
static Console  *inner;            /* the console of the script */
static Console   wrapper;          /* what the machine uses now */
static void    (*set_inverse)(int);

static int       ticks;
static int       phase_on = 1;     /* blinking characters are visible */
static int       last_ram_writes  = -1;
static int       last_crtc_writes = -1;
static int       last_beeps;
static int       last_cursor      = -1;

Device *
DeviceInit() {
  return &device;
}

/* ---------------- the keyboard ---------------- */

/* the codes of the keys of the console that are not ASCII */
static int
ascii_of_key(unsigned char key) {
  switch (key) {
  case K_BS:
    return BS;
  case K_ESC:
    return ESC;
  case K_DEL:
    return 0x7F;
  default:
    return key < 0x80 ? key : -1;
  }
}

/* the keys of the window go to the board, the serial line gets none */
static void
move_keys(void) {
  unsigned char key;
  int           ascii;

  while (inner->KeyCount() > 0) {
    inner->GetKey(0, &key);
    ascii = ascii_of_key(key);
    if (ascii >= 0)
      DeviceControl(owner, "ivg_pia", "key", (uint32_t) ascii);
  }
}

static int
wrapper_key_count(void) {
  return 0;
}

static int
wrapper_get_key(unsigned char row, unsigned char *key) {
  *key = 0;
  return 0;
}

/* ---------------- the screen ---------------- */

static int
register_of(int number) {
  int value = DeviceControl(owner, "mc6845", "reg", (uint32_t) number);

  return value < 0 ? 0 : value;
}

/* The character shown for a word of the RAM (the code, and its 4 bits of attribute) */
static unsigned char
character_of(int cell) {
  unsigned char code      = cell & 0x7F;
  int           attribute = (cell >> 8) & 0x0F;

  if (code < 0x20)
    code = ' ';
  if ((attribute & ATTRIBUTE_BLINK) && !phase_on)
    return ' ';
  if (attribute & ATTRIBUTE_INVERSE)
    code |= 0x80;
  return code;
}

static void
draw_screen(void) {
  int columns = register_of(REG_COLUMNS);
  int rows    = register_of(REG_ROWS);
  int start   = ((register_of(REG_START_H) << 8) | register_of(REG_START_L)) % WORDS;
  int row, column, cell;

  for (row = 0; row < rows && row < inner->Lines; row++) {
    for (column = 0; column < columns && column < inner->Columns; column++) {
      cell = DeviceControl(owner, "ivg_ram", "cell", (uint32_t) ((start + row * columns + column) % WORDS));
      inner->DrawChar(character_of(cell < 0 ? ' ' : cell), row, column);
    }
  }
}

/* The cursor of the console goes where the cursor of the 6845 is (ESC = row column of the tvi950) */
static void
move_cursor(void) {
  int columns = register_of(REG_COLUMNS);
  int rows    = register_of(REG_ROWS);
  int start   = ((register_of(REG_START_H) << 8) | register_of(REG_START_L)) % WORDS;
  int cursor  = ((register_of(REG_CURSOR_H) << 8) | register_of(REG_CURSOR_L)) % WORDS;
  int offset  = (cursor - start + WORDS) % WORDS;

  if (columns == 0 || offset >= rows * columns || offset == last_cursor)
    return;
  last_cursor = offset;
  inner->Put(ESC);
  inner->Put('=');
  inner->Put((unsigned char) (0x20 + offset / columns));
  inner->Put((unsigned char) (0x20 + offset % columns));
}

static int
wrapper_service(void) {
  int ram_writes, crtc_writes, beeps;
  int changed = 0;

  move_keys();
  ticks++;
  if (ticks >= BLINK_PERIOD) {
    ticks    = 0;
    phase_on = !phase_on;
    changed  = 1;
  }
  ram_writes  = DeviceControl(owner, "ivg_ram", "count", 0);
  crtc_writes = DeviceControl(owner, "mc6845", "count", 0);
  if (ram_writes != last_ram_writes || crtc_writes != last_crtc_writes)
    changed = 1;
  if (changed) {
    last_ram_writes  = ram_writes;
    last_crtc_writes = crtc_writes;
    draw_screen();
  }
  move_cursor();
  beeps = DeviceControl(owner, "ivg_pia", "beeps", 0);
  if (beeps > last_beeps)
    inner->RingBell();
  last_beeps = beeps;
  return inner->Service();
}

/* ---------------- the device ---------------- */

static int
ivg_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  if (machine->console == NULL || machine->console->library == NULL || machine->console->Service == NULL) {
    printf("ivg_console: no console, attach it first (console.attach(\"std_console.so\", ...))\n");
    return -1;
  }
  if (machine->console == &wrapper)
    return 0;
  owner   = machine;
  inner   = machine->console;
  wrapper = *inner;
  wrapper.name     = "IVG09";
  wrapper.Service  = wrapper_service;
  wrapper.KeyCount = wrapper_key_count;
  wrapper.GetKey   = wrapper_get_key;
  set_inverse = (void (*)(int)) dlsym(inner->library, "console_inverse");
  if (set_inverse != NULL)
    (*set_inverse)(1);
  else
    printf("ivg_console: this console has no inverse video\n");
  last_ram_writes = last_crtc_writes = -1;
  machine->console = &wrapper;
  return 0;
}

/* the console of the script comes back */
static int
ivg_detach(Machine *machine) {
  if (machine->console == &wrapper) {
    if (set_inverse != NULL)
      (*set_inverse)(0);
    machine->console = inner;
  }
  return 0;
}

static void
ivg_reset(Machine *machine) {
}

static uint8_t
ivg_read(Machine *machine, uint32_t addr) {
  return 0xFF;
}

static void
ivg_write(Machine *machine, uint32_t addr, uint8_t value) {
}
