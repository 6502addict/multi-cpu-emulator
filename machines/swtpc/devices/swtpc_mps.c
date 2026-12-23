/* swtpc_mps.c : the SWTPC MP-S serial board (a MC6850 ACIA) as a device of em
 *
 *   device.attach("swtpc_mps.so", 0x8004, 0x8007, null);                  SWTPC 6800 : slot 1, 4 addresses per slot
 *   device.attach("swtpc_mps.so", 0xE004, 0xE007, "attach=net:8000");     SWTPC 6809 : slot 1, 16 addresses per slot
 *
 * The first two addresses of the board are the ACIA : the control/status register and the data
 * register.  The next two addresses give the last values read, without side effect.
 *
 * Where the characters go is chosen with the parameter (see channel.c), the console by default :
 *
 *   attach=<channel>   console, net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 *
 * Status : bit 0 RDRF (a character waits), bit 1 TDRE (ready to send), the other bits are as the
 * 6850 gives them after the reset ($D2 : no DCD, CTS ...).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#include "machine.h"

#define ACIA_CTRL     0
#define ACIA_STATUS   0
#define ACIA_DATA     1

        Device       *DeviceInit();
static int            swtpc_mps_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            swtpc_mps_detach  (Machine *);
static void           swtpc_mps_reset   (Machine *);
static unsigned char  swtpc_mps_read    (Machine *, uint32_t);
static void           swtpc_mps_write   (Machine *, uint32_t, uint8_t);

Device device = {
  "SWTPC-MPS",
  swtpc_mps_attach,
  swtpc_mps_detach,
  swtpc_mps_reset,
  swtpc_mps_read,   
  swtpc_mps_write,
  0
};

static Channel *line;           /* where the characters go to and come from */

static uint8_t STATUS;
static uint8_t CTRL;
static uint8_t DATA_IN;
static uint8_t DATA_OUT;
static uint8_t LSTATUS;
static uint8_t LDATA_IN;
static uint8_t st_read;

Device *
DeviceInit() {
  return &device;
}

static int 
swtpc_mps_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];

  if (!ChannelOption(param, "attach", spec, sizeof(spec)))
    snprintf(spec, sizeof(spec), "console");
  line = ChannelOpen(machine, spec);
  return (line == NULL) ? -1 : 0;
}

static int
swtpc_mps_detach(Machine *machine) {
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
swtpc_mps_reset(Machine *machine) {
  STATUS   = 0xD2;
  CTRL     = 0x00;
  DATA_IN  = 0x00;
  DATA_OUT = 0x00;
  LSTATUS  = STATUS;
  LDATA_IN = DATA_IN;
  st_read  = 0;
}

static uint8_t 
swtpc_mps_read(Machine *machine, uint32_t addr) {
  uint16_t index;
  uint8_t c;
  
  index = (addr - machine->devicetable[machine->device[addr]].start) & 0x01;
  if (addr - machine->devicetable[machine->device[addr]].start < 2) {
    /* the receiver is free : take a character of the line */
    if (!(STATUS & 0x01) && line != NULL && line->Get(line, &c)) {
      DATA_IN = c;
      STATUS |= 0x01;
    }
    switch(index) {
    case ACIA_STATUS:   /* ACIA STATUS PORT */
      st_read = 1;
      LSTATUS = STATUS;
      return STATUS;
      
    case ACIA_DATA:
      if ((STATUS & 0x01) && (st_read == 1)) {
	LDATA_IN = DATA_IN;
	STATUS &= 0xFE;
	st_read = 0;
	return DATA_IN;
      } else
	return LDATA_IN;
      
    default:
      abort();
    }
  } else {
    switch(index) {
    case ACIA_STATUS:   /* ACIA STATUS PORT */
      return LSTATUS;
    case ACIA_DATA:
      return LDATA_IN;
    default:
      abort();
    }
  }
}

static void
swtpc_mps_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint16_t index;

  index = (addr - machine->devicetable[machine->device[addr]].start) & 0x01;
  switch(index) {
  case ACIA_CTRL:   /* ACIA CONTROL PORT */
    CTRL = value;
    break;

  case ACIA_DATA :  /* ACIA DATA PORT */
    STATUS &=  0xFD;
    DATA_OUT = value;
    break;
  }
  if ((STATUS & 2) == 0) {
    if (line != NULL)
      line->Put(line, DATA_OUT);
    STATUS |= 0x02;
  }
}
