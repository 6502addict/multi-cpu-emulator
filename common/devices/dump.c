/* dump.c : a device that does nothing but log the accesses to an empty place
 *
 * Put it on the addresses of a slot where there is no card, to see who touches them
 * (4 addresses for a slot of a 6800, 16 addresses for a slot of a 6809) :
 *
 *     device.attach("devices/dump.so", 0xE090, 0xE09F, null);          log to stderr
 *     device.attach("devices/dump.so", 0xE090, 0xE09F, "slot9.log");   log to a file
 *
 * One line for each access :
 *
 *     R E091 = E0  PC=C4DD
 *     W E091 <- 01 PC=C4DD
 *
 * A polling loop would fill the log, so an access identical to the one before (same kind,
 * same address, same value) is only counted, and the count is written when something else
 * happens :
 *
 *     R E018 = 03  PC=DE6F  (x 4000)
 *
 * The PC is the one of the processor when the access is made, it can be a few bytes after
 * the instruction that makes it.  A read gives the high byte of the address, like the
 * void device (that is what the bus shows when nothing drives it).
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "machine.h"

        Device       *DeviceInit();
static int            dump_attach (Machine *, uint32_t, uint32_t, const char *);
static int            dump_detach (Machine *);
static void           dump_reset  (Machine *);
static uint8_t        dump_read   (Machine *, uint32_t);
static void           dump_write  (Machine *, uint32_t, uint8_t);

Device device = {
  "dump",
  dump_attach,
  dump_detach,
  dump_reset,
  dump_read,
  dump_write,
  0
};

static FILE      *log_file;
static int        own_file;            /* 1 when the log is a file opened here */

/* the last access, to count the repetitions */
static int        last_valid;
static char       last_kind;           /* 'R' or 'W' */
static uint32_t   last_addr;
static uint8_t    last_value;
static unsigned long  repeat;

Device *
DeviceInit() {
  return &device;
}

static int
dump_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  log_file   = stderr;
  own_file   = 0;
  last_valid = 0;
  repeat     = 0;
  if (param != NULL && param[0] != '\0') {
    log_file = fopen(param, "w");
    if (log_file == NULL) {
      fprintf(stderr, "dump: cannot open '%s', log on stderr\n", param);
      log_file = stderr;
    } else {
      own_file = 1;
    }
  }
  fprintf(log_file, "dump: watching $%04X-$%04X\n", start, stop);
  return 0;
}

/* Write the count of the repetitions of the last access, if there are some. */
static void
flush_repeat() {
  if (repeat > 1)
    fprintf(log_file, "  (x %lu)\n", repeat);
  else if (last_valid)
    fprintf(log_file, "\n");
  repeat = 0;
}

static int
dump_detach(Machine *machine) {
  flush_repeat();
  if (own_file)
    fclose(log_file);
  log_file = NULL;
  own_file = 0;
  return 0;
}

static void
dump_reset(Machine *machine) {
}

static void
log_access(Machine *machine, char kind, uint32_t addr, uint8_t value) {
  uint16_t pc = machine->processor != NULL ? machine->processor->getreg(machine, "PC") : 0;

  if (log_file == NULL)
    return;
  if (last_valid && kind == last_kind && addr == last_addr && value == last_value) {
    repeat++;
    return;
  }
  /* the line of the previous access is not finished: the count of its repetitions, then the end of line */
  if (last_valid)
    flush_repeat();
  if (kind == 'R')
    fprintf(log_file, "R %04X = %02X  PC=%04X", addr & 0xFFFF, value, pc);
  else
    fprintf(log_file, "W %04X <- %02X PC=%04X", addr & 0xFFFF, value, pc);
  last_valid = 1;
  last_kind  = kind;
  last_addr  = addr;
  last_value = value;
  repeat     = 1;
  fflush(log_file);
}

static uint8_t
dump_read(Machine *machine, uint32_t addr) {
  uint8_t value = (uint8_t) ((addr & 0xFFFF) / 256);

  log_access(machine, 'R', addr, value);
  return value;
}

static void
dump_write(Machine *machine, uint32_t addr, uint8_t value) {
  log_access(machine, 'W', addr, value);
}
