/*
 * mc8251.c : an Intel 8251 USART (asynchronous mode only) on a channel of em (device)
 *
 * Two registers, but unlike the 6850 they are not at two neighbouring addresses : the C/D input
 * of the chip is wired to whatever address line the board designer chose.  On the Alcyane A6E the
 * data register is at port 90H and the command / status register at port D0H.  So the device is
 * attached on a range that holds both ports and the ports are given as parameters :
 *
 *   data port     read : received character     write : character to send
 *   control port  read : status                 write : mode, command (or sync characters)
 *
 *   status  bit 0  TxRDY    the transmitter buffer is empty (always, the channel takes it at once)
 *           bit 1  RxRDY    a character waits
 *           bit 2  TxEMPTY  the transmitter is empty (always)
 *           bit 3  PE       parity error  (never)
 *           bit 4  OE       overrun error (never, a character is taken from the channel only when
 *                           the receiver is free)
 *           bit 5  FE       framing error (never)
 *           bit 6  SYNDET   (never)
 *           bit 7  DSR      (0)
 *
 *   mode byte (async)  bits 1-0 = 01, 10, 11 : the baud rate factor, bits 7-2 : the character format.
 *                      All of it is ignored, there is no real line.  Bits 1-0 = 00 is the
 *                      synchronous mode : the device then swallows the sync characters (one if
 *                      bit 7 of the mode is 1, two if it is 0) and goes on as in asynchronous mode.
 *
 *   command byte       bit 0  TxEN   transmitter enable : a character written while it is 0 is lost
 *                      bit 2  RxE    receiver enable    : nothing is received while it is 0
 *                      bit 4  ER     error reset        : nothing to clear here
 *                      bit 6  IR     internal reset     : the next control write is a mode byte
 *                      (DTR, SBRK, RTS and EH have no meaning here)
 *
 * After a reset the first control write is a mode byte, then the next ones are command bytes.  This
 * is why the software begins with 03H, 03H, 50H : whatever the state of the chip was (waiting for
 * a mode, for a sync character or for a command), the 50H reset puts it back in the state "mode".
 *
 * The interrupt outputs (TxRDY, RxRDY pins) are not emulated : the A6E does not wire them.
 *
 * The characters come from a channel (see channel.c) and go to it, the console of the machine by
 * default.  The parameters are a list of key=value :
 *
 *   ctrl=<port>        the control port, default : the data port + 1
 *   attach=<channel>   console, net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 *   trace=1            every read and write is printed on stderr (to see what the program does)
 *
 * The data port is the first address of the range, the range must include the control port and
 * the device must be built with the size of the range (see SPAN below) :
 *
 *   device.attach_io("alcyane_v24.so", 0x90, 0xD0, "ctrl=0xD0,attach=net:8001");   // Alcyane A6E, -DSPAN=65
 *   device.attach_io("mc8251.so", 0x80, 0x81, "");                                 // neighbouring ports
 *
 * Any other address of the range is ignored : a read gives FF.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#include "machine.h"

#define S_TXRDY   0x01
#define S_RXRDY   0x02
#define S_TXEMPTY 0x04

#define CMD_TXEN  0x01
#define CMD_RXE   0x04
#define CMD_IR    0x40

#define MODE_SYNC_MASK   0x03      /* bits 1-0 of the mode byte : 00 = synchronous mode */
#define MODE_SYNC_SINGLE 0x80      /* bit 7 of the mode byte in synchronous mode : one sync character */

/* The size of a device is the number of ports of the range it is attached on (4 for the 88-2sio on
 * 10-13).  The default is 2 : two neighbouring ports.  When the data and control ports are far
 * from each other the range holds both and the device must be built with this size :
 *
 *   cc -DSPAN=65 ... -o alcyane_v24.so mc8251.c       range 90-D0 of the Alcyane A6E
 */
#ifndef SPAN
#define SPAN 2
#endif

/* the register selected by an address */
#define REG_NONE      0
#define REG_DATA      1
#define REG_CTRL      2

/* what the next control write is */
#define NEXT_MODE     0
#define NEXT_SYNC     1
#define NEXT_COMMAND  2

        Device       *DeviceInit();
static int            mc8251_attach (Machine *, uint32_t, uint32_t, const char *);
static int            mc8251_detach (Machine *);
static void           mc8251_reset  (Machine *);
static uint8_t        mc8251_read   (Machine *, uint32_t);
static void           mc8251_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "MC8251",
  mc8251_attach,
  mc8251_detach,
  mc8251_reset,
  mc8251_read,
  mc8251_write,
  SPAN
};

static int      trace;             /* 1 : every access goes to stderr */
static uint32_t data_port;
static uint32_t ctrl_port;
static int      next;              /* NEXT_MODE, NEXT_SYNC or NEXT_COMMAND */
static int      sync_left;         /* sync characters still to come in the synchronous mode */
static uint8_t  command;           /* the last command byte */
static uint8_t  data_in;
static int      rxrdy;
static Channel *line;              /* where the characters go to and come from */

Device *
DeviceInit() {
  return &device;
}

/* take a character from the channel when the receiver is enabled and free */
static void
receive() {
  unsigned char c;

  if ((command & CMD_RXE) && !rxrdy && line != NULL && line->Get(line, &c)) {
    data_in = c;
    rxrdy   = 1;
  }
}

static int
mc8251_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];
  char number[32];

  trace     = (param != NULL && strstr(param, "trace=1") != NULL);
  data_port = start;
  ctrl_port = start + 1;
  if (ChannelOption(param, "ctrl", number, sizeof(number)))
    ctrl_port = (uint32_t) strtoul(number, NULL, 0);

  if (!ChannelOption(param, "attach", spec, sizeof(spec)))
    snprintf(spec, sizeof(spec), "console");
  line = ChannelOpen(machine, spec);
  return (line == NULL) ? -1 : 0;
}

static int
mc8251_detach(Machine *machine) {
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
mc8251_reset(Machine *machine) {
  next      = NEXT_MODE;
  sync_left = 0;
  command   = 0;
  data_in   = 0;
  rxrdy     = 0;
}

/* which register an address selects : the address may be the port itself or, if the core of em
 * gives the offset in the attached range, the offset of the port in this range */
static int
which_register(uint32_t addr) {
  if (addr == data_port || addr == 0)
    return REG_DATA;
  if (addr == ctrl_port || addr == ctrl_port - data_port)
    return REG_CTRL;
  return REG_NONE;
}

static uint8_t
mc8251_read(Machine *machine, uint32_t addr) {
  int     reg;
  uint8_t value;

  receive();
  reg   = which_register(addr);
  value = 0xFF;
  if (reg == REG_CTRL) {
    value = S_TXRDY | S_TXEMPTY | (rxrdy ? S_RXRDY : 0);
  } else if (reg == REG_DATA) {
    rxrdy = 0;
    value = data_in;
  }
  if (trace)
    fprintf(stderr, "8251: read  addr=%02X reg=%d -> %02X\n", (unsigned) addr, reg, value);
  return value;
}

/* a byte written at the control port : a mode, a sync character or a command */
static void
control_write(uint8_t value) {
  if (next == NEXT_MODE) {
    if ((value & MODE_SYNC_MASK) == 0) {
      next      = NEXT_SYNC;
      sync_left = (value & MODE_SYNC_SINGLE) ? 1 : 2;
    } else {
      next = NEXT_COMMAND;
    }
  } else if (next == NEXT_SYNC) {
    sync_left--;
    if (sync_left == 0)
      next = NEXT_COMMAND;
  } else {
    command = value;
    if (value & CMD_IR) {                   /* internal reset : back to the state "mode" */
      next  = NEXT_MODE;
      rxrdy = 0;
    }
  }
}

static void
mc8251_write(Machine *machine, uint32_t addr, uint8_t value) {
  int reg;

  reg = which_register(addr);
  if (trace)
    fprintf(stderr, "8251: write addr=%02X reg=%d <- %02X\n", (unsigned) addr, reg, value);
  if (reg == REG_CTRL) {
    control_write(value);
  } else if (reg == REG_DATA) {
    if ((command & CMD_TXEN) && line != NULL)
      line->Put(line, value);
  }
}
