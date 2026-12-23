/* mits-88-sio.c : the MITS 88-SIO serial board (I/O device)
 *
 * Two I/O ports, the first one is the status port and the second one the data port :
 *
 *   port +0   read : status        write : control (the interrupt enables, no meaning here)
 *   port +1   read : the received character      write : the character to send
 *
 *   status  bit 0  0 : a received character waits     1 : none     (negative logic)
 *           bit 7  0 : ready to send                  1 : not ready (negative logic)
 *           the other bits are 0 (the error flags of the UART are not emulated)
 *
 * The bits are the ones of the 88-SIO used as the cassette interface, on the ports 6 and 7 (see "88-SIO
 * Replacement Boards" on deramp.com).  The ports of a board depend on its wiring : give the ones of
 * your machine.  The processor reaches the board with IN and OUT, so it is attached on the I/O ports :
 *
 *   device.attach_io("mits-88-sio.so", 0x00, 0x01, null);
 *
 * Where the characters go is chosen with the parameter (see channel.c), the console by default :
 *
 *   device.attach_io("mits-88-sio.so", 0x00, 0x01, "attach=net:8000");
 *
 * A character is taken at once, the transmitter is always ready.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "machine.h"

#define STATUS_NO_DATA     0x01      /* bit 0 : 1 when no character waits */

        Device       *DeviceInit();
static int            sio_attach (Machine *, uint32_t, uint32_t, const char *);
static int            sio_detach (Machine *);
static void           sio_reset  (Machine *);
static uint8_t        sio_read   (Machine *, uint32_t);
static void           sio_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "mits-88-sio",
  sio_attach,
  sio_detach,
  sio_reset,
  sio_read,
  sio_write,
  2
};

static Channel *line;           /* where the characters go to and come from */
static uint8_t  data_in;
static int      data_waiting;

Device *
DeviceInit() {
  return &device;
}

/* take a character from the line when the receiver is free */
static void
receive(Machine *machine) {
  unsigned char c;

  if (!data_waiting && line != NULL && line->Get(line, &c)) {
    data_in      = c;
    data_waiting = 1;
  }
}

static int
sio_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];

  if (!ChannelOption(param, "attach", spec, sizeof(spec)))
    snprintf(spec, sizeof(spec), "console");
  line = ChannelOpen(machine, spec);
  return (line == NULL) ? -1 : 0;
}

static int
sio_detach(Machine *machine) {
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
sio_reset(Machine *machine) {
  data_in      = 0;
  data_waiting = 0;
}

static uint8_t
sio_read(Machine *machine, uint32_t port) {
  receive(machine);
  if ((port & 1) == 0)
    return data_waiting ? 0 : STATUS_NO_DATA;     /* the transmitter is always ready : bit 7 is 0 */
  data_waiting = 0;
  return data_in;
}

static void
sio_write(Machine *machine, uint32_t port, uint8_t value) {
  if ((port & 1) == 1 && line != NULL)
    line->Put(line, value);
}
