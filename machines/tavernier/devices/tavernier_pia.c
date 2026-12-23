/* tavernier_pia.c : the MC6821 PIA of the CPU board of the TAVERNIER (6809)
 *
 * The four registers (RS1 RS0 = the 2 low address bits) :
 *
 *     0   data register A, or direction register A when bit 2 of CRA is 0
 *     1   control register A
 *     2   data register B, or direction register B when bit 2 of CRB is 0
 *     3   control register B
 *
 * The control register :
 *     bit 7  interrupt flag 1 (read only)     bit 6  interrupt flag 2 (read only)
 *     bits 5-3  control of CA2 / CB2          bit 2  1 = data register, 0 = direction register
 *     bits 1-0  control of CA1 / CB1
 *
 * What the board connects (schematic "Schema 3C - Carte CPU", U9) :
 *
 *     PA0, PA1   the memory page 0 to 3 of the 4 pages of $0000-$DFFF
 *                (page 0 = video and I/O, page 1 = the RAM of FLEX, pages 2 and 3 free)
 *     PA2-PA4    connector J3B
 *     PA5, PA6   two switches : 0 when the switch is closed.  TAVBUG reads them to choose the
 *                speed of the serial port ($00 110 bauds, $20 300, $40 1200, $60 the IVG video board)
 *     PA7        output to the tape (CA1 is the input from the tape)
 *     PB0-PB7    the data of the parallel printer, CB1 = ACK, CB2 = STB
 *
 * TAVBUG sets the direction register A to $9F : PA5 and PA6 are the only inputs.
 *
 * Parameter : speed=110 | 300 | 1200 | ivg    the position of the two switches (default 1200)
 *             trace=1                         prints every change of the memory page
 *
 *     device.attach("devices/tavernier_pia.so", 0xEB00, 0xEB03, "speed=1200");
 *
 * The memory page (PA1 and PA0, an output only when its direction bit is 1, so page 0 at the reset)
 * is given to the mmu "tavernier" (common/mmu/tavernier_mmu.c) which maps the 4 pages.  With another
 * mmu (flat) the page is only kept.
 *
 * Not done : the interrupt requests (IRQA, IRQB), the printer handshake, the tape.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#include "machine.h"

#define REG_A          0
#define REG_CRA        1
#define REG_B          2
#define REG_CRB        3

#define CONTROL_DATA   0x04        /* bit 2 : data register selected, else the direction register */
#define CONTROL_WRITE  0x3F        /* the bits 7 and 6 (the flags) cannot be written */

#define SWITCH_MASK    0x60        /* PA6 and PA5 */
#define PAGE_MASK      0x03        /* PA1 and PA0 */

        Device       *DeviceInit();
static int            pia_attach (Machine *, uint32_t, uint32_t, const char *);
static int            pia_detach (Machine *);
static void           pia_reset  (Machine *);
static unsigned char  pia_read   (Machine *, uint32_t);
static void           pia_write  (Machine *, uint32_t, uint8_t);

Device device = {
  "tavernier_pia",
  pia_attach,
  pia_detach,
  pia_reset,
  pia_read,
  pia_write,
  4
};

static uint8_t  output_a;          /* data register A */
static uint8_t  direction_a;       /* 1 = output */
static uint8_t  control_a;
static uint8_t  output_b;
static uint8_t  direction_b;
static uint8_t  control_b;

static uint8_t  switches = 0x40;   /* the levels of PA6 and PA5 : 1200 bauds */
static int      trace;
static int      page_of_memory;    /* the page asked by PA1 and PA0 */
static void   (*mmu_set_page)(int);   /* tavernier_set_page() of the mmu, NULL if it is not the tavernier mmu */

Device *
DeviceInit() {
  return &device;
}

/* The value of the speed= parameter as the levels of PA6 and PA5 (an open switch is 1). */
static int
switches_of(const char *speed) {
  if (strcmp(speed, "110") == 0)
    return 0x00;
  if (strcmp(speed, "300") == 0)
    return 0x20;
  if (strcmp(speed, "1200") == 0)
    return 0x40;
  if (strcmp(speed, "ivg") == 0)
    return 0x60;
  return -1;
}

// the page asked by PA1 and PA0 : a line is an output when its direction bit is 1, else it is 0
static void
update_page(void) {
  int page = output_a & direction_a & PAGE_MASK;

  if (trace && page != page_of_memory)
    printf("tavernier_pia: memory page %d\n", page);
  page_of_memory = page;
  if (mmu_set_page != NULL)
    (*mmu_set_page)(page);
}

static int
pia_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  const char *found;
  char        speed[16];
  int         value;

  mmu_set_page = NULL;                 // only the mmu "tavernier" has pages
  if (machine->mmu != NULL && machine->mmu->library != NULL)
    mmu_set_page = (void (*)(int)) dlsym(machine->mmu->library, "tavernier_set_page");
  if (param == NULL)
    return 0;
  if ((found = strstr(param, "speed=")) != NULL) {
    if (sscanf(found + 6, "%15[a-z0-9]", speed) == 1 && (value = switches_of(speed)) >= 0) {
      switches = value;
    } else {
      printf("tavernier_pia: speed must be 110, 300, 1200 or ivg\n");
      return -1;
    }
  }
  trace = strstr(param, "trace=1") != NULL;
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
  update_page();
}

/* What is on the pins of the port A : the outputs, the switches, and 1 for the open inputs. */
static uint8_t
pins_of_port_a() {
  uint8_t inputs = 0xFF;

  inputs = (inputs & ~SWITCH_MASK) | switches;
  return (output_a & direction_a) | (inputs & ~direction_a);
}

static uint8_t
pins_of_port_b() {
  return (output_b & direction_b) | (0xFF & ~direction_b);
}

static unsigned char
pia_read(Machine *machine, uint32_t addr) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x03;

  switch (index) {
  case REG_A:
    if (control_a & CONTROL_DATA) {
      control_a &= 0x3F;                       /* reading the data clears the flags */
      return pins_of_port_a();
    }
    return direction_a;
  case REG_CRA:
    return control_a;
  case REG_B:
    if (control_b & CONTROL_DATA) {
      control_b &= 0x3F;
      return pins_of_port_b();
    }
    return direction_b;
  default:
    return control_b;
  }
}

static void
pia_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x03;

  switch (index) {
  case REG_A:
    if (control_a & CONTROL_DATA) {
      output_a = value;
    } else {
      direction_a = value;
    }
    update_page();
    break;
  case REG_CRA:
    control_a = (control_a & ~CONTROL_WRITE) | (value & CONTROL_WRITE);
    break;
  case REG_B:
    if (control_b & CONTROL_DATA) {
      output_b = value;                        /* the printer is not there */
    } else {
      direction_b = value;
    }
    break;
  default:
    control_b = (control_b & ~CONTROL_WRITE) | (value & CONTROL_WRITE);
    break;
  }
}
