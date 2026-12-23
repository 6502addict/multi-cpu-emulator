#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include <string.h>
#include <sys/time.h>
#include <setjmp.h>
#include <ctype.h>
#include <linux/limits.h>

#include "../machine.h"
#include "../monitor.h"
#include "../empath.h"
#include "js.h"

static int       JSMonitor        (duk_context *);
static int       JSMemory         (duk_context *);
static int       JSExecute        (duk_context *);
static int       JSGo             (duk_context *);
static int       JSStart          (duk_context *);
static int       JSTrace          (duk_context *);
static int       JSProfile        (duk_context *);
static int       JSLoad           (duk_context *);
static int       JSSave           (duk_context *);
static int       JSBreakPointList (duk_context *);
static int       JSBreakPoint     (duk_context *);
static int       JSDeviceMap      (duk_context *);
static int       JSFill           (duk_context *);
static int       JSDeposit        (duk_context *);
static int       JSProtect        (duk_context *);
static int       JSTarget         (duk_context *);
static int       JSSetSpeed       (duk_context *);
static int       JSAttach         (duk_context *);

static duk_function_list_entry device_funcs[] = {
  { "monitor",         JSMonitor,        0 },
  { "memory",          JSMemory,         2 },
  { "execute",         JSExecute,        1 },
  { "go",              JSGo,             DUK_VARARGS },
  { "start",           JSStart,          0 },
  { "trace",           JSTrace,          1 },
  { "profile",         JSProfile,        1 },
  { "load",            JSLoad,           1 },
  { "save",            JSSave,           3 },
  { "breakpoint",      JSBreakPoint,     1 },
  { "breakpointlist",  JSBreakPointList, 0 },
  { "devicemap",       JSDeviceMap,      2 },
  { "fill",            JSFill,           3 },
  { "deposit",         JSDeposit,        DUK_VARARGS },
  { "rom_protect",     JSProtect,        1 },
  { "target",          JSTarget,         1 },
  { "set_speed",       JSSetSpeed,       1 },
  { "attach",          JSAttach,         1 },
  { NULL,              NULL,             0 }
};

static duk_number_list_entry device_consts[] = {
  { NULL, 0.0 }
};

static duk_function_list_entry js_device_prototype[] = {
  { NULL,            NULL,         0 }  
};

static Machine *getMachine(duk_context *ctx) {
  Machine *machine;

  duk_get_global_string(ctx, "machine");
  machine = (Machine *) duk_get_pointer(ctx, -1);
  return machine;
}

static int JSMonitor(duk_context *ctx) {
  Machine *machine;

  machine = getMachine(ctx);
  Monitor(machine);
  return 0;
}

static int JSMemory(duk_context *ctx) {
  Machine *machine;
  uint16_t start;
  uint16_t stop;

  machine = getMachine(ctx);
  start = (uint16_t) duk_require_int(ctx, 0);				
  stop  = (uint16_t) duk_require_int(ctx, 1);				
  MonitorMemory(machine, start, stop);
  return 0;
}

static int JSExecute(duk_context *ctx) {
  Machine *machine;
  uint16_t start;

  machine = getMachine(ctx);
  start = (uint16_t) duk_require_int(ctx, 0);				
  MonitorExecute(machine, start);
  return 0;
}

// monitor.go() runs from the current PC, monitor.go(address) from this address;
// it returns when the run is interrupted with Ctrl-C
static int JSGo(duk_context *ctx) {
  Machine *machine;
  uint16_t start;
  int      has_address;

  // the argument is looked at before getMachine(), which pushes a value on the stack
  has_address = (duk_get_top(ctx) > 0) && !duk_is_undefined(ctx, 0);
  if (has_address)
    start = (uint16_t) duk_require_int(ctx, 0);
  machine = getMachine(ctx);
  if (!has_address)
    start = ProcessorGetReg(machine, "PC");
  MonitorGO(machine, start);
  return 0;
}

// monitor.start(): the monitor with em --mon script.js, else the machine runs
static int JSStart(duk_context *ctx) {
  MonitorStart(getMachine(ctx));
  return 0;
}

static int JSTrace(duk_context *ctx) {
  Machine *machine;
  int count;

  machine = getMachine(ctx);
  count = duk_require_int(ctx, 0);				
  MonitorTrace(machine, count);
  return 0;
}

static int JSProfile(duk_context *ctx) {
  Machine *machine;
  uint16_t start;

  machine = getMachine(ctx);
  start = (uint16_t) duk_require_int(ctx, 0);				
  MonitorProfile(machine, start);
  return 0;
}

static int JSLoad(duk_context *ctx) {
  Machine *machine;
  const char *filename;

  machine = getMachine(ctx);
  filename = duk_require_string(ctx, 0);				
  duk_push_int(ctx, MonitorLoadFile(machine, filename));
  return 1;
}

static int JSSave(duk_context *ctx) {
  Machine *machine;
  uint16_t start;
  uint16_t stop;
  const char *filename;

  machine = getMachine(ctx);
  start = (uint16_t) duk_require_int(ctx, 0);				
  stop  = (uint16_t) duk_require_int(ctx, 1);				
  filename = duk_require_string(ctx, 2);				
  MonitorSave(machine, start, stop, filename);
  return 0;
}
  
static int JSBreakPoint(duk_context *ctx) {
  Machine *machine;
  uint16_t addr;

  machine = getMachine(ctx);
  addr = (uint16_t) duk_require_int(ctx, 0);				
  MonitorBreakPoint(machine, addr);
  return 0;
}

static int JSBreakPointList(duk_context *ctx) {
  Machine *machine;

  machine = getMachine(ctx);
  MonitorBreakPointList(machine);
  return 0;
}

static int JSDeviceMap(duk_context *ctx) {
  Machine *machine;
  uint16_t start, stop;

  machine = getMachine(ctx);
  start  = (uint16_t) duk_require_int(ctx, 0);				
  stop   = (uint16_t) duk_require_int(ctx, 1);				
  MonitorDeviceMap(machine, start, stop);
  return 0;
}

/* monitor.deposit(address, [byte, byte ...])  or  monitor.deposit(address, byte, byte ...)
 * Writes the bytes from the address, one after the other, as the DEPOSIT of a front panel does.
 * Returns the count of bytes written. */
static int JSDeposit(duk_context *ctx) {
  Machine *machine;
  uint16_t address;
  int      argument_count, index, count;

  argument_count = duk_get_top(ctx);       /* before getMachine(), which pushes a value on the stack */
  machine = getMachine(ctx);
  address = (uint16_t) duk_require_int(ctx, 0);
  count = 0;
  if (argument_count == 2 && duk_is_array(ctx, 1)) {
    duk_size_t length = duk_get_length(ctx, 1);
    duk_size_t item;

    for (item = 0; item < length; item++) {
      duk_get_prop_index(ctx, 1, (duk_uarridx_t) item);
      MMUWrite(machine, (uint16_t) (address + count), (uint8_t) duk_require_int(ctx, -1));
      duk_pop(ctx);
      count++;
    }
  } else {
    for (index = 1; index < argument_count; index++) {
      MMUWrite(machine, (uint16_t) (address + count), (uint8_t) duk_require_int(ctx, index));
      count++;
    }
  }
  duk_push_int(ctx, count);
  return 1;
}

static int JSFill(duk_context *ctx) {
  Machine *machine;
  uint16_t start, stop, value;

  machine = getMachine(ctx);
  start  = (uint16_t) duk_require_int(ctx, 0);				
  stop   = (uint16_t) duk_require_int(ctx, 1);				
  value  = (uint16_t) duk_require_int(ctx, 2);				
  MonitorFill(machine, start, stop, value);
  return 0;
}

// monitor.attach("net:8000:any") : the monitor is used through a channel (telnet ...) instead of the
// terminal of em.  monitor.attach("console") leaves it on the terminal.
static int JSAttach(duk_context *ctx) {
  Machine    *machine = getMachine(ctx);
  const char *spec    = duk_require_string(ctx, 0);

  if (MonitorAttach(machine, spec) != 0)
    return duk_error(ctx, DUK_ERR_ERROR, "monitor.attach(\"%s\") failed", spec);
  return 0;
}

int JSMonitorRegister(duk_context *ctx) {
  duk_push_global_object(ctx);
  duk_push_object(ctx);
  duk_put_function_list(ctx, -1, device_funcs);
  duk_put_number_list(ctx, -1, device_consts);
  duk_put_prop_string(ctx, -2, "monitor");
  duk_pop(ctx);
  return 0;
}

static int JSProtect(duk_context *ctx) {
  Machine *machine;
  uint8_t  flag;
  
  machine = getMachine(ctx);
  flag  = (uint8_t) duk_require_int(ctx, 0);				
  MonitorProtect(machine, flag); 
  return 0;
}

// monitor.target("altair"): the machine that is emulated.  The target is normally given by the
// script that is run (em altair/dcdd runs machines/altair/config/dcdd.js, the target is altair),
// so this call is not needed any more; it checks that the machines/<name>/ directory exists and
// sets the target.  A resource given without any "/" (device, ROM, disk image, program) is looked
// for in machines/<target>/ and then in common/.
// Returns 0, or -1 if the directory does not exist (the target is not changed).
static int JSTarget(duk_context *ctx) {
  Machine    *machine;
  const char *name;
  char        path[PATH_MAX];
  struct      stat st;

  // the argument is read before getMachine(), which pushes a value on the stack
  name = duk_require_string(ctx, 0);
  machine = getMachine(ctx);
  if (name[0] == '\0' || strchr(name, '/') != NULL || strlen(name) >= sizeof(machine->target)) {
    printf("monitor.target: bad name '%s' (a directory name of machines/, 31 characters at most)\n", name);
    duk_push_int(ctx, -1);
    return 1;
  }
  snprintf(path, sizeof(path), "%s/machines/%s", em_root(), name);
  if (stat(path, &st) != 0 || !S_ISDIR(st.st_mode)) {
    printf("monitor.target: no directory '%s'\n", path);
    duk_push_int(ctx, -1);
    return 1;
  }
  snprintf(machine->target, sizeof(machine->target), "%s", name);
  em_set_target(name);
  duk_push_int(ctx, 0);
  return 1;
}


static int JSSetSpeed(duk_context *ctx) {
  Machine *machine;
  uint8_t speed;
  
  machine = getMachine(ctx);
  speed   = (uint8_t) duk_require_int(ctx, 0);				
  MonitorSetSpeed(machine, speed); 
  return 0;
}
