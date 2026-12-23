/*
 * mc6850.c : a Motorola 6850 ACIA on the console of em (device)
 *
 * Two registers, selected by the lowest address bit :
 *
 *   even   read : status             write : control
 *   odd    read : received character write : character to send
 *
 *   status  bit 0  RDRF   a character waits
 *           bit 1  TDRE   ready to send (always, the console takes it at once)
 *           bit 7  IRQ    an interrupt is asked (only with irq=1)
 *   control bits 1-0 = 11 : master reset      bit 7 : receive interrupt enable
 *           bits 6-5 = 01 : transmit interrupt enable (the other bits of the
 *           word format and of the divider have no meaning here)
 *
 * It is what the PL/M console.inc of Bonsai 1 and of the SC/MP (scmp6850) expect :
 *
 *   device.attach("devices/mc6850.so", 0xFF00, 0xFF01, "");        // SC/MP
 *   device.attach("devices/mc6850.so", 0x0FF0, 0x0FF1, "");        // any other
 *
 * Parameter : irq=1  the interrupt output drives the interrupt input of the
 * processor with setreg("SA", level) : SC/MP only.  Without it, no interrupt.
 *
 * The characters come from a channel (see channel.c) and go to it, the console of the machine by
 * default.  The parameter is a list of key=value :
 *
 *   attach=<channel>   console, net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 *   irq=1              as above
 *
 *   device.attach("mc6850.so", 0x0FF0, 0x0FF1, "attach=net:8000");
 *
 * Each attach is its own ACIA : two of them can have two channels.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "machine.h"

#define S_RDRF   0x01
#define S_TDRE   0x02
#define S_IRQ    0x80

#define C_RESET  0x03
#define C_RIE    0x80
#define C_TXMASK 0x60
#define C_TIE    0x20

        Device       *DeviceInit();
static int            mc6850_attach (Machine *, uint32_t, uint32_t, const char *);
static int            mc6850_detach (Machine *);
static void           mc6850_reset  (Machine *);
static uint8_t        mc6850_read   (Machine *, uint32_t);
static void           mc6850_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "MC6850",
  mc6850_attach,
  mc6850_detach,
  mc6850_reset,
  mc6850_read,
  mc6850_write,
  2
};

static uint8_t control;
static uint8_t data_in;
static int     rdrf;
static int     use_irq;
static int     irq_level;
static Channel *line;            /* where the characters go to and come from */

Device *
DeviceInit() {
  return &device;
}

/* the interrupt output : receive full and enabled, or ready to send and enabled */
static int
irq_asked() {
  return ((control & C_RIE) && rdrf) || ((control & C_TXMASK) == C_TIE);
}

static void
irq_update(Machine *machine) {
  int level = irq_asked();

  if (use_irq && level != irq_level)
    ProcessorSetReg(machine, "SA", (uint16_t) level);
  irq_level = level;
}

/* take a character from the console when the receiver is free */
static void
receive(Machine *machine) {
  unsigned char c;

  if (!rdrf && line != NULL && line->Get(line, &c)) {
    data_in = c;
    rdrf    = 1;
    irq_update(machine);
  }
}

static int
mc6850_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];

  use_irq = (param != NULL && strstr(param, "irq=1") != NULL);
  if (!ChannelOption(param, "attach", spec, sizeof(spec)))
    snprintf(spec, sizeof(spec), "console");
  line = ChannelOpen(machine, spec);
  return (line == NULL) ? -1 : 0;
}

static int
mc6850_detach(Machine *machine) {
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
mc6850_reset(Machine *machine) {
  control   = 0;
  data_in   = 0;
  rdrf      = 0;
  irq_level = 0;
}

static uint8_t
mc6850_read(Machine *machine, uint32_t addr) {
  uint8_t status;

  receive(machine);
  if ((addr & 1) == 0) {
    status = S_TDRE | (rdrf ? S_RDRF : 0) | (irq_asked() ? S_IRQ : 0);
    return status;
  }
  if (rdrf) {
    rdrf = 0;
    irq_update(machine);
  }
  return data_in;
}

static void
mc6850_write(Machine *machine, uint32_t addr, uint8_t value) {
  if ((addr & 1) == 0) {
    if ((value & 0x03) == C_RESET) {        /* master reset */
      rdrf = 0;
      control = 0;
    } else {
      control = value;
    }
    irq_update(machine);
  } else {
    if (line != NULL)
      line->Put(line, value);
  }
}
