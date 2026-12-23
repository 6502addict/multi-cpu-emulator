/*
 * pci2651.c : a Signetics 2651 PCI (Programmable Communications Interface) on a channel of em (device)
 *
 * Four registers, selected by the two lowest address bits (A1:A0 of the chip) :
 *
 *   address  read                       write
 *   0        RHR  received character    THR  character to send
 *   1        SR   status                SYN1, SYN2, DLE (synchronous mode : ignored)
 *   2        MR1 then MR2               MR1 then MR2
 *   3        CR   command               CR
 *
 * (Signetics 2651 data sheet, table 4.)  The mode registers share one address : a pointer goes
 * MR1 -> MR2 -> MR1 at each access and is set to MR1 by reset and by a read of the command
 * register.
 *
 *   status  bit 0  TxRDY   the transmitter takes a character (always, with TxEN : the channel takes it at once)
 *           bit 1  RxRDY   a character waits
 *           bit 2  TxEMT   same as TxRDY here
 *           bit 3  PE      never (no parity on a channel)
 *           bit 4  OE      never (a character stays in the channel until the receiver is free)
 *           bit 5  FE      never
 *           bit 6  DCD     1 (the line is "present")
 *           bit 7  DSR     1
 *   command bit 0  TxEN    transmitter enable : with 0, THR is ignored and TxRDY is 0
 *           bit 2  RxEN    receiver enable : with 0, nothing is received and RxRDY is 0
 *           bit 4          reset error flags (nothing to reset here, it reads back as 0)
 *           the other bits (DTR, RTS, break, echo, loop back) are stored only.
 *
 * Same behaviour as the VHDL pci2651.vhd (asynchronous part of the chip only) : the mode registers
 * are stored and read back but have no effect, the baud rate is the one of the channel.  Like the
 * chip, the registers are zero after a reset : the program writes MR1, MR2 and CR first (4E 3E 27).
 *
 * The characters come from a channel (see channel.c) and go to it, the console of the machine by
 * default :
 *
 *   attach=<channel>   console, net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 *
 *   device.attach("pci2651.so", 0x7FFC, 0x7FFF, "attach=net:8000");   // top of the 2650 address space
 *
 * Each attach is its own PCI : two of them can have two channels.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "machine.h"

#define S_TXRDY  0x01
#define S_RXRDY  0x02
#define S_TXEMT  0x04
#define S_DCD    0x40
#define S_DSR    0x80

#define C_TXEN   0x01
#define C_RXEN   0x04
#define C_RESET_ERROR 0x10

        Device       *DeviceInit();
static int            pci2651_attach (Machine *, uint32_t, uint32_t, const char *);
static int            pci2651_detach (Machine *);
static void           pci2651_reset  (Machine *);
static uint8_t        pci2651_read   (Machine *, uint32_t);
static void           pci2651_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "PCI2651",
  pci2651_attach,
  pci2651_detach,
  pci2651_reset,
  pci2651_read,
  pci2651_write,
  4
};

static uint8_t mode1;
static uint8_t mode2;
static uint8_t command;
static int     mode_pointer;      /* 0 : MR1 is next, 1 : MR2 is next */
static uint8_t data_in;
static int     rxrdy;
static Channel *line;             /* where the characters go to and come from */

Device *
DeviceInit() {
  return &device;
}

/* take a character from the channel when the receiver is enabled and free */
static void
receive() {
  unsigned char c;

  if (!(command & C_RXEN)) {
    rxrdy = 0;
    return;
  }
  if (!rxrdy && line != NULL && line->Get(line, &c)) {
    data_in = c;
    rxrdy   = 1;
  }
}

static uint8_t
status_register() {
  uint8_t status = S_DCD | S_DSR;

  receive();
  if (command & C_TXEN)
    status |= S_TXRDY;
  status |= S_TXEMT;
  if (rxrdy)
    status |= S_RXRDY;
  return status;
}

static int
pci2651_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];

  if (!ChannelOption(param, "attach", spec, sizeof(spec)))
    snprintf(spec, sizeof(spec), "console");
  line = ChannelOpen(machine, spec);
  return (line == NULL) ? -1 : 0;
}

static int
pci2651_detach(Machine *machine) {
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
pci2651_reset(Machine *machine) {
  mode1        = 0;
  mode2        = 0;
  command      = 0;
  mode_pointer = 0;
  data_in      = 0;
  rxrdy        = 0;
}

static uint8_t
pci2651_read(Machine *machine, uint32_t addr) {
  uint8_t value;

  switch (addr & 3) {
    case 0:                                   /* RHR */
      receive();
      value = data_in;
      rxrdy = 0;
      return value;

    case 1:                                   /* SR */
      return status_register();

    case 2:                                   /* MR1, then MR2 */
      value = (mode_pointer == 0) ? mode1 : mode2;
      mode_pointer = !mode_pointer;
      return value;

    default:                                  /* CR : the pointer goes back to MR1 */
      mode_pointer = 0;
      return command;
  }
}

static void
pci2651_write(Machine *machine, uint32_t addr, uint8_t value) {
  switch (addr & 3) {
    case 0:                                   /* THR */
      if ((command & C_TXEN) && line != NULL)
        line->Put(line, value);
      break;

    case 1:                                   /* SYN1, SYN2, DLE : ignored */
      break;

    case 2:                                   /* MR1, then MR2 */
      if (mode_pointer == 0)
        mode1 = value;
      else
        mode2 = value;
      mode_pointer = !mode_pointer;
      break;

    default:                                  /* CR : CR4 resets itself */
      command = value & ~C_RESET_ERROR;
      if (!(command & C_RXEN))
        rxrdy = 0;
      break;
  }
}
