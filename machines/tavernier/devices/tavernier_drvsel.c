/* tavernier_drvsel.c : the drive select register of the Tavernier floppy board
 *
 * The register is at $E080 (the controller is at $E000-$E003).  What the FLEX driver of the
 * Tavernier writes there :
 *
 *     bits 0-3   the drive 0-3, a bit at 0 selects it ($FE : drive 0, $FD : drive 1 ...)
 *     bit 5      the density : 1 single density (FM, 10 sectors by side), 0 double density (MFM)
 *     bits 4, 6, 7   always 1 in the driver, the purpose is not known (shown when trace=1)
 *
 * The chip does not know the drive : this device tells the controller with DeviceControl, the
 * controller is found by its name when a value is written, so the order of the attach lines does
 * not matter.
 *
 *     device.attach("wd1795.so",           0xE000, 0xE003, "tavdos.dsk");
 *     device.attach("tavernier_drvsel.so", 0xE080, 0xE082, null);
 *
 * The parameter is a list of options separated by commas :
 *
 *     controller=<name>   the name of the controller device (default "wd1795")
 *     trace=1             shows the values written
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "machine.h"

        Device       *DeviceInit();
static int            drvsel_attach (Machine *, uint32_t, uint32_t, const char *);
static int            drvsel_detach (Machine *);
static void           drvsel_reset  (Machine *);
static unsigned char  drvsel_read   (Machine *, uint32_t);
static void           drvsel_write  (Machine *, uint32_t, uint8_t);

Device device = {
  "tavernier_drvsel",
  drvsel_attach,
  drvsel_detach,
  drvsel_reset,
  drvsel_read,
  drvsel_write,
  3
};

static char     controller[32];
static int      trace;
static uint8_t  select_register;

Device *
DeviceInit() {
  return &device;
}

static int
drvsel_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char  list[256], *option, *next;

  snprintf(controller, sizeof controller, "wd1795");
  trace = 0;
  if (param != NULL) {
    snprintf(list, sizeof list, "%s", param);
    for (option = list; option != NULL; option = next) {
      next = strchr(option, ',');
      if (next != NULL)
	*next++ = '\0';
      if (strncmp(option, "controller=", 11) == 0)
	snprintf(controller, sizeof controller, "%s", option + 11);
      else if (strcmp(option, "trace=1") == 0)
	trace = 1;
    }
  }
  return 0;
}

static int
drvsel_detach(Machine *machine) {
  return 0;
}

static void
drvsel_reset(Machine *machine) {
  select_register = 0xFF;
}

static unsigned char
drvsel_read(Machine *machine, uint32_t addr) {
  if ((addr & 0x03) == 0)
    return select_register;
  return 0xFF;
}

/* The drive is the first one whose bit is 0, -1 when no drive is selected */
static int
selected_drive(uint8_t value) {
  int drive;

  for (drive = 0; drive < 4; drive++)
    if ((value & (1 << drive)) == 0)
      return drive;
  return -1;
}

static void
drvsel_write(Machine *machine, uint32_t addr, uint8_t value) {
  int drive;

  if ((addr & 0x03) != 0) {
    if (trace)
      printf("tavernier_drvsel: write %02X at +%d, not known\n", value, (int) (addr & 0x03));
    return;
  }
  drive = selected_drive(value);
  if (trace)
    printf("tavernier_drvsel: %02X : drive %d, %s density, bits 4,6,7 = %d%d%d\n", value, drive,
	   (value & 0x20) ? "single" : "double", (value >> 4) & 1, (value >> 6) & 1, (value >> 7) & 1);
  select_register = value;
  if (drive >= 0)
    DeviceControl(machine, controller, "drive", drive);
  DeviceControl(machine, controller, "density", (value & 0x20) ? 1 : 0);
}
