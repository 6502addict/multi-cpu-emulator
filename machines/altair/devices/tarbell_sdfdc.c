/* tarbell_sdfdc.c : the Tarbell single density floppy disk interface (S-100, I/O device)
 *
 * The board is a WD1771 and a few latches.  Eight I/O ports are used, the upper five address bits are
 * set by a dip switch (the usual value is $F8) :
 *
 *   base+0 .. base+3   the four registers of the controller (command/status, track, sector, data)
 *   base+4   read      WAIT : the processor is held until a data request (DRQ) or an interrupt
 *                      request (INTRQ) of the controller.  Bit 7 of what is read tells which :
 *                      1 for a data request, 0 for the end of the command.
 *            write     extended command : the 3 low bits tell what to do
 *                        000   reset pulse of the controller
 *                        001   SO strobe (the direction of the step, not needed here)
 *                        010   the bits 4-7 go to the drive select latch : the bits 4 and 5 are the
 *                              drive number, inverted (the driver sends ((not n) and 3) * 16 + 2)
 *
 * (Tarbell Floppy Disk Interface manual, theory of operation pages 2-3 and 2-4, driver routines page
 * 6-2-2 and the bootstrap page 6-1-2.)
 *
 * The controller is the generic wd1795.so, attached on the four first ports.  This board only
 * decodes its own ports and tells the controller which drive is selected :
 *
 *   device.attach_io("wd1795.so",        0xF8, 0xFB, "CPM22-48K-SSSD.dsk");
 *   device.attach_io("tarbell_sdfdc.so", 0xFC, 0xFC, null);
 *
 * The transfers of wd1795.so are instantaneous, so the WAIT never has to hold the processor : the
 * answer comes at once.  The boot PROM of the board is not emulated, a bootstrap is run from
 * another place (the manual gives one for ROM at $FF00, page 6-1-4).
 *
 * Options (parameter) : controller=<name of the controller device> (default wd1795), trace=1
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "machine.h"

#define WAIT_DRQ            0x80     /* bit 7 of the WAIT port : a data request, else the end of the command */

#define EXTENDED_RESET      0x00
#define EXTENDED_STEP_OUT   0x01
#define EXTENDED_LATCH      0x02
#define EXTENDED_MASK       0x07

        Device       *DeviceInit();
static int            tarbell_attach (Machine *, uint32_t, uint32_t, const char *);
static int            tarbell_detach (Machine *);
static void           tarbell_reset  (Machine *);
static uint8_t        tarbell_read   (Machine *, uint32_t);
static void           tarbell_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "tarbell_sdfdc",
  tarbell_attach,
  tarbell_detach,
  tarbell_reset,
  tarbell_read,
  tarbell_write,
  1
};

static char     controller[64] = "wd1795";
static int      trace;
static uint8_t  latch;           /* the last value of the select latch */

Device *
DeviceInit() {
  return &device;
}

static int
tarbell_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char  options[256], *option, *next;

  if (param == NULL)
    return 0;
  snprintf(options, sizeof options, "%s", param);
  for (option = options; option != NULL; option = next) {
    next = strchr(option, ',');
    if (next != NULL)
      *next++ = '\0';
    if (strncmp(option, "controller=", 11) == 0)
      snprintf(controller, sizeof controller, "%s", option + 11);
    else if (strncmp(option, "trace=", 6) == 0)
      trace = atoi(option + 6);
  }
  return 0;
}

static int
tarbell_detach(Machine *machine) {
  return 0;
}

static void
tarbell_reset(Machine *machine) {
  latch = 0;
  DeviceControl(machine, controller, "drive", 0);
}

/* The WAIT port.  The controller answers at once, so the processor never waits. */
static uint8_t
tarbell_read(Machine *machine, uint32_t port) {
  int request = DeviceControl(machine, controller, "drq", 0);

  return request > 0 ? WAIT_DRQ : 0x00;
}

static void
tarbell_write(Machine *machine, uint32_t port, uint8_t value) {
  int drive;

  switch (value & EXTENDED_MASK) {
  case EXTENDED_LATCH:
    latch = value;
    drive = (~value >> 4) & 0x03;
    DeviceControl(machine, controller, "drive", drive);
    if (trace)
      printf("tarbell_sdfdc: latch $%02X, drive %d\n", value, drive);
    break;
  case EXTENDED_RESET:
    if (trace)
      printf("tarbell_sdfdc: reset pulse\n");
    break;
  case EXTENDED_STEP_OUT:
  default:
    break;
  }
}
