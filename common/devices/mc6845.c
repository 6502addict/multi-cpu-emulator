/*
 * MC6845 (CRTC) : the video controller of many machines (IVG09 of the Tavernier, CBM 8296, SuperPET ...).
 *
 * The chip only has 2 addresses : the address register (write only, the number of a register) and the
 * data register (the register selected).  There are 18 registers :
 *
 *    R0   horizontal total - 1         R9   scan lines per character row - 1
 *    R1   horizontal displayed         R10  cursor start line, and blink mode (bits 6-5)
 *    R2   horizontal sync position     R11  cursor end line
 *    R3   sync widths                  R12  start address (high)     R13  start address (low)
 *    R4   vertical total - 1           R14  cursor address (high)    R15  cursor address (low)
 *    R5   vertical total adjust        R16  light pen (high)         R17  light pen (low)
 *    R6   vertical displayed           (read only)
 *    R7   vertical sync position
 *    R8   mode (interlace)
 *
 * The chip draws nothing : the board (the console) asks what it has been programmed with :
 *
 *    DeviceControl(machine, "mc6845", "reg", n)   the value of the register n (0 to 17)
 *    DeviceControl(machine, "mc6845", "count", 0) how many times a register was written (to see a change)
 *
 * R14 and R15 can be read by the CPU, the other registers cannot (0 is returned).
 *
 * Usage : device.attach("mc6845.so", 0x2080, 0x2081, "trace=1");
 *         trace=1 prints the registers that are written.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "machine.h"

#define REGISTERS    18
#define REG_CURSOR_H 14
#define REG_CURSOR_L 15

        Device       *DeviceInit();
static int            crtc_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            crtc_detach  (Machine *);
static void           crtc_reset   (Machine *);
static uint8_t        crtc_read    (Machine *, uint32_t);
static void           crtc_write   (Machine *, uint32_t, uint8_t);
static int            crtc_control (Machine *, const char *, uint32_t);

Device device = {
  "mc6845",
  crtc_attach,
  crtc_detach,
  crtc_reset,
  crtc_read,
  crtc_write,
  2,
  crtc_control
};

/* the bits that exist in each register (the others are not connected) */
static const uint8_t register_mask[REGISTERS] = {
  0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0x1F, 0x7F, 0x7F, 0xFF,
  0x1F, 0x7F, 0x1F, 0x3F, 0xFF, 0x3F, 0xFF, 0x3F, 0xFF
};

static uint8_t  registers[REGISTERS];
static uint8_t  selected;            /* the register selected by the address register */
static int      trace;
static int      writes;              /* how many registers were written */

Device *
DeviceInit() {
  return &device;
}

static int
crtc_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  trace = (param != NULL && strstr(param, "trace=1") != NULL);
  return 0;
}

static int
crtc_detach(Machine *machine) {
  return 0;
}

/* the reset of the chip does not clear the registers : the program has to initialise them,
 * only the address register and the counters are cleared */
static void
crtc_reset(Machine *machine) {
  selected = 0;
}

static uint8_t
crtc_read(Machine *machine, uint32_t addr) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x01;

  if (index == 0)
    return 0;                                  /* the address register cannot be read */
  if (selected == REG_CURSOR_H || selected == REG_CURSOR_L)
    return registers[selected];
  return 0;
}

static void
crtc_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x01;

  if (index == 0) {
    selected = value & 0x1F;
    return;
  }
  if (selected >= REGISTERS || selected >= 16)       /* R16 and R17 are read only */
    return;
  registers[selected] = value & register_mask[selected];
  writes++;
  if (trace)
    printf("mc6845: R%d = %02X\n", selected, registers[selected]);
}

static int
crtc_control(Machine *machine, const char *command, uint32_t value) {
  if (strcmp(command, "reg") == 0)
    return value < REGISTERS ? registers[value] : -1;
  if (strcmp(command, "count") == 0)
    return writes;
  return -1;
}
