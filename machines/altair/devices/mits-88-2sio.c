/* 88-2sio.c : the MITS 88-2SIO dual serial board (I/O device)
 *
 * The board is two MC6850 ACIA, each one has two I/O ports, a status/control port and a data port :
 *
 *   base+0   channel A   read : status        write : control
 *   base+1   channel A   read : received char write : character to send
 *   base+2   channel B   read : status        write : control
 *   base+3   channel B   read : received char write : character to send
 *
 * The usual wiring is the ports $10-$11 for the channel A (the console) and $12-$13 for the channel B :
 *
 *   device.attach_io("mits-88-2sio.so", 0x10, 0x13, null);
 *
 * Status (as the MC6850) :  bit 0  RDRF  a character waits       bit 1  TDRE  ready to send
 *                           the other bits are 0 (no error flag, no interrupt, DCD and CTS ignored)
 * Control :                 bits 1-0 = 11 : master reset.  The rest (word format, divider, interrupt
 *                           enables) has no meaning here : a character is taken at once.
 *
 * Where the characters go is chosen with the parameter, a list of key=value (see channel.c) :
 *
 *   attach_a=<channel>      the channel A, console by default (also written attach=<channel>)
 *   attach_b=<channel>      the channel B, null by default (nothing is received, what is sent is lost)
 *
 *   device.attach_io("mits-88-2sio.so", 0x10, 0x13, "attach_b=net:8000");
 *   device.attach_io("mits-88-2sio.so", 0x10, 0x13, "attach_a=net:8001,attach_b=/dev/ttyS3:9600");
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "machine.h"

#define STATUS_RDRF      0x01
#define STATUS_TDRE      0x02
#define CONTROL_RESET    0x03

#define CHANNEL_COUNT    2

typedef struct {
  Channel *line;             /* where the characters go to and come from */
  uint8_t  data_in;          /* the received character */
  int      data_waiting;     /* RDRF */
} SioChannel;

        Device       *DeviceInit();
static int            sio_attach (Machine *, uint32_t, uint32_t, const char *);
static int            sio_detach (Machine *);
static void           sio_reset  (Machine *);
static uint8_t        sio_read   (Machine *, uint32_t);
static void           sio_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "mits-88-2sio",
  sio_attach,
  sio_detach,
  sio_reset,
  sio_read,
  sio_write,
  4
};

static SioChannel channels[CHANNEL_COUNT];
static uint32_t   base;            /* the first port of the board */

Device *
DeviceInit() {
  return &device;
}

/* take a character from the line of the channel when the receiver is free */
static void
receive(Machine *machine, int number) {
  SioChannel   *channel = &channels[number];
  unsigned char c;

  if (channel->data_waiting || channel->line == NULL)
    return;
  if (channel->line->Get(channel->line, &c)) {
    channel->data_in      = c;
    channel->data_waiting = 1;
  }
}

/* the channel of the parameter : attach_a (or attach) and attach_b, else the default */
static Channel *
open_channel(Machine *machine, const char *param, int number) {
  char  spec[256];
  char  key[16];

  snprintf(key, sizeof(key), "attach_%c", 'a' + number);
  if (!ChannelOption(param, key, spec, sizeof(spec))) {
    if (number == 0 && ChannelOption(param, "attach", spec, sizeof(spec)))
      ;
    else
      snprintf(spec, sizeof(spec), "%s", number == 0 ? "console" : "null");
  }
  return ChannelOpen(machine, spec);
}

static int
sio_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  int number;

  base = start;
  for (number = 0; number < CHANNEL_COUNT; number++) {
    channels[number].line = open_channel(machine, param, number);
    if (channels[number].line == NULL) {
      sio_detach(machine);
      return -1;
    }
  }
  return 0;
}

static int
sio_detach(Machine *machine) {
  int number;

  for (number = 0; number < CHANNEL_COUNT; number++) {
    ChannelClose(channels[number].line);
    channels[number].line = NULL;
  }
  return 0;
}

static void
reset_channel(SioChannel *channel) {
  channel->data_in      = 0;
  channel->data_waiting = 0;
}

static void
sio_reset(Machine *machine) {
  int number;

  for (number = 0; number < CHANNEL_COUNT; number++)
    reset_channel(&channels[number]);
}

static uint8_t
sio_read(Machine *machine, uint32_t port) {
  int         number  = ((port - base) >> 1) & 1;
  SioChannel *channel = &channels[number];

  receive(machine, number);
  if (((port - base) & 1) == 0)
    return STATUS_TDRE | (channel->data_waiting ? STATUS_RDRF : 0);
  channel->data_waiting = 0;
  return channel->data_in;
}

static void
sio_write(Machine *machine, uint32_t port, uint8_t value) {
  int         number  = ((port - base) >> 1) & 1;
  SioChannel *channel = &channels[number];

  if (((port - base) & 1) == 0) {
    if ((value & CONTROL_RESET) == CONTROL_RESET)       /* master reset */
      reset_channel(channel);
    return;
  }
  if (channel->line != NULL)
    channel->line->Put(channel->line, value);
}
