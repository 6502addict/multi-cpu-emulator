/*
 * PIA of the video board IVG09 (a MC6821, at $2000 in the page 0 of the Tavernier).
 *
 *   Port A (all outputs) : the attribute of the characters, and the mode
 *                PA0 = 1 alphanumeric (0 graphic), PA1 blink, PA2 inverse video, PA3 half tone.
 *                The RAM of the board (ivg_ram) keeps these 4 bits with each byte written, they are
 *                what the program has put in the port A just before.
 *   Port B (all inputs) : the ASCII code of the key (7 bits, bit 7 not used).
 *   CB1  : the strobe of the keyboard, a falling edge sets the flag (bit 7) of the register CRB.
 *          Reading the port B clears the flag.
 *   CB2  : the beeper (a 555), 1 = sound, when CRB bits 5-3 are 111 (CRB = $3C), 0 with $34.
 *
 * TAVBUG (IVGINI) programs it : DDRA = $FF, DDRB = $00, CRA = $04, CRB = $34.
 *
 * What the console (or a test) can ask or tell with DeviceControl(machine, "ivg_pia", command, value) :
 *
 *    "attr"     the 4 bits PA3..PA0 (used by ivg_ram when a byte is written)
 *    "pa"       the 8 bits of the port A as the pins
 *    "key"      a key is typed : value = ASCII code, queued (16 keys at most)
 *    "beep"     1 while the beeper sounds
 *    "beeps"    how many times the beeper started
 *
 * Usage : device.attach("ivg_pia.so", 0x2000, 0x2003, "trace=1");
 *         type=<text> types the text on the keyboard when the machine starts (\r is the Return key),
 *         it is a way to test without the window : "type=D 0 1F\r".  delay=<clocks> waits before the first
 *         key (TAVBUG reads the keyboard while it prints its help, and the first keys would be lost).
 *
 * Source : "Carte video IVG09", Ordinateur Individuel n.1685 (Oct. 1982) p.126-133, and TAVBUG 1.3
 * (IVGINI, CIDTAG, GBEIVG).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "machine.h"

#define REG_A          0
#define REG_CRA        1
#define REG_B          2
#define REG_CRB        3

#define CONTROL_DATA   0x04        /* bit 2 : data register selected, else the direction register */
#define CONTROL_WRITE  0x3F        /* the bits 7 and 6 (the flags) cannot be written */
#define FLAG_CB1       0x80
#define CB2_MODE       0x38        /* bits 5-3 of CRB */
#define CB2_HIGH       0x38        /* 111 : CB2 is set to 1 */

#define KEY_QUEUE      16

        Device       *DeviceInit();
static int            pia_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            pia_detach  (Machine *);
static void           pia_reset   (Machine *);
static uint8_t        pia_read    (Machine *, uint32_t);
static void           pia_write   (Machine *, uint32_t, uint8_t);
static int            pia_control (Machine *, const char *, uint32_t);

Device device = {
  "ivg_pia",
  pia_attach,
  pia_detach,
  pia_reset,
  pia_read,
  pia_write,
  4,
  pia_control
};

static uint8_t  output_a;
static uint8_t  direction_a;
static uint8_t  control_a;
static uint8_t  output_b;
static uint8_t  direction_b;
static uint8_t  control_b;

static uint8_t  key_value;         /* what is on the pins PB7..PB0 */
static uint8_t  keys[KEY_QUEUE];   /* the keys typed and not yet given to the program */
static int      key_count;

static int      beeping;
static int      beeps;
static int      trace;
static uint64_t type_delay;        /* the typed text (type=) waits for this number of clocks */
static Machine *owner;

Device *
DeviceInit() {
  return &device;
}

static int
pia_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  const char *found;

  trace = (param != NULL && strstr(param, "trace=1") != NULL);
  owner = machine;
  type_delay = 0;
  if (param != NULL && (found = strstr(param, "delay=")) != NULL)
    type_delay = strtoull(found + 6, NULL, 10);
  key_count = 0;
  if (param != NULL && (found = strstr(param, "type=")) != NULL) {
    for (found += 5; *found != '\0' && *found != ',' && key_count < KEY_QUEUE; found++) {
      if (found[0] == '\\' && found[1] == 'r') {
        keys[key_count++] = '\r';
        found++;
      } else {
        keys[key_count++] = (uint8_t) *found;
      }
    }
  }
  return 0;
}

static int
pia_detach(Machine *machine) {
  return 0;
}

static void
pia_reset(Machine *machine) {
  output_a    = 0;
  direction_a = 0;
  control_a   = 0;
  output_b    = 0;
  direction_b = 0;
  control_b   = 0;
  beeping     = 0;
}

/* The next key of the queue goes on the pins of the port B and the strobe CB1 sets the flag, but only
 * when the program has read the previous key (the flag is clear).  The edge of the strobe does not
 * matter here : the keyboard gives its strobe when a key is pressed, and the flag is set by the edge
 * that CRB bit 1 selects. */
static void
present_next_key(void) {
  int i;

  if ((control_b & FLAG_CB1) || key_count == 0)
    return;
  if (owner != NULL && owner->clocks < type_delay)
    return;
  key_value = keys[0];
  if (trace)
    printf("ivg_pia: key %02X\n", key_value);
  for (i = 1; i < key_count; i++)
    keys[i - 1] = keys[i];
  key_count--;
  control_b |= FLAG_CB1;
}

/* the level of the pins of the port A : the outputs, 1 for the open inputs */
static uint8_t
pins_of_port_a(void) {
  return (output_a & direction_a) | ~direction_a;
}

static uint8_t
pia_read(Machine *machine, uint32_t addr) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x03;
  uint8_t  value;

  switch (index) {
  case REG_A:
    if (control_a & CONTROL_DATA)
      return pins_of_port_a();
    return direction_a;
  case REG_CRA:
    return control_a;
  case REG_B:
    if (control_b & CONTROL_DATA) {
      value = (key_value & ~direction_b) | (output_b & direction_b);
      control_b &= ~FLAG_CB1;                  /* reading the port B clears the flag */
      return value;
    }
    return direction_b;
  default:
    present_next_key();
    return control_b;
  }
}

static void
set_beeper(int on) {
  if (on && !beeping) {
    beeps++;
    if (trace)
      printf("ivg_pia: beep\n");
  }
  beeping = on;
}

static void
pia_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x03;

  switch (index) {
  case REG_A:
    if (control_a & CONTROL_DATA) {
      output_a = value;
      if (trace)
        printf("ivg_pia: attribute %X%s\n", pins_of_port_a() & 0x0F, (pins_of_port_a() & 1) ? "" : " (graphic)");
    } else {
      direction_a = value;
    }
    break;
  case REG_CRA:
    control_a = (control_a & ~CONTROL_WRITE) | (value & CONTROL_WRITE);
    break;
  case REG_B:
    if (control_b & CONTROL_DATA)
      output_b = value;
    else
      direction_b = value;
    break;
  default:
    control_b = (control_b & ~CONTROL_WRITE) | (value & CONTROL_WRITE);
    set_beeper((control_b & CB2_MODE) == CB2_HIGH);
    break;
  }
}

static int
pia_control(Machine *machine, const char *command, uint32_t value) {
  if (strcmp(command, "attr") == 0)
    return pins_of_port_a() & 0x0F;
  if (strcmp(command, "pa") == 0)
    return pins_of_port_a();
  if (strcmp(command, "beep") == 0)
    return beeping;
  if (strcmp(command, "beeps") == 0)
    return beeps;
  if (strcmp(command, "key") == 0) {
    if (key_count >= KEY_QUEUE)
      return -1;
    keys[key_count++] = (uint8_t) value;
    present_next_key();
    return 0;
  }
  return -1;
}
