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
#include <time.h>
#include <setjmp.h>
#include <errno.h>
#include <ctype.h>
#include <linux/limits.h>
#ifdef _WIN32
#define clock_gettime(clock, time)                   WinMonotonic(time)
#define clock_nanosleep(clock, flags, time, rest)    (WinSleepUntil(time), 0)
#define SERVICE_TIMER_POLL()                         WinTimerPoll()
#else
#define SERVICE_TIMER_POLL()                         // the timer is a signal
#endif

#include "machine.h"
#include "sysdep.h"
#include "monitor.h"
#include "empath.h"

#ifndef O_BINARY
#define O_BINARY 0
#endif

static void do_memory(Machine *, char *, size_t, int *);
static void do_device_map(Machine *, char *, size_t, int *);
static void do_load(Machine *, char *, size_t, int *);
static void do_save(Machine *, char *, size_t, int *);
static void do_help(Machine *, char *, size_t, int *);
static void do_fill(Machine *, char *, size_t, int *);
static void do_go(Machine *, char *, size_t, int *);
static void do_trace(Machine *, char *, size_t, int *);
static void do_profile(Machine *, char *, size_t, int *);
static void do_dasm(Machine *, char *, size_t, int *);
static void do_list_devices(Machine *, char *, size_t, int *);
static void do_list_op(Machine *, char *, size_t, int *);
static void do_edit(Machine *, char *, size_t, int *);
static void do_assm(Machine *, char *, size_t, int *);
static void do_setreg(Machine *, char *, size_t, int *);
static void do_regs(Machine *, char *, size_t, int *);
static void do_quit(Machine *, char *, size_t, int *);
static void do_execute(Machine *, char *, size_t, int *);
static void do_breakpoint_list(Machine *, char *, size_t, int *);
static void do_reset(Machine *, char *, size_t, int *);
static void do_irq(Machine *, char *, size_t, int *);
static void do_nmi(Machine *, char *, size_t, int *);
static void do_breakpoint_set(Machine *, char *, size_t, int *);
static void do_mmu_dump(Machine *, char *, size_t, int *);
static void do_speed(Machine *, char *, size_t, int *);
static void do_machine(Machine *, char *, size_t, int *);
static void do_list_configs(Machine *, char *, size_t, int *);
  
// the command line as typed, cmdline itself is converted to upper case
static char raw_cmdline[512];

CMD cmdtable[] = {
		  { "?",      do_help            },	 
		  { "a",      do_assm            },
		  { "b",      do_breakpoint_set  },
		  { "d",      do_dasm            },
		  { ":",      do_edit            },
		  { "g",      do_go              },
		  { "l",      do_load            },
		  { "m",      do_memory          },
		  { "r",      do_regs            },
		  { "rs",     do_setreg          },
		  { "s",      do_save            },
		  { "f",      do_fill            },
		  { "p",      do_profile         },
		  { "e",      do_execute         },
		  { "t",      do_trace           },
		  { "ld",     do_list_devices    },
		  { "dm",     do_device_map      },
		  { "md",     do_mmu_dump        },
		  { "lop",    do_list_op         },
		  { "bl",     do_breakpoint_list },
		  { "reset",  do_reset           },
		  { "irq",    do_irq             },
		  { "nmi",    do_nmi             },
		  { "speed",  do_speed           },
		  { "machine", do_machine        },
		  { "list",   do_list_configs    },
		  { "x",      do_quit            },
		  { NULL,     NULL               },
};

char *
GetString(char *cmdline, size_t cmdlen, int *cmdpos, char *d) {
  int j, c;
  
  d[0] = '\0';
  for(j=0; *cmdpos < cmdlen; (*cmdpos)++) {
    c = cmdline[*cmdpos];
    switch(c) {
    case ' ':
    case '\t':
    case '\n':
      if (j == 0) 
	continue;
      else {
	d[j] = '\0';
	return d;
      }
    case '\0':
      if (j == 0)
	return NULL;
      d[j] = '\0';
      return (j > 0) ? d : NULL;
    default:
      d[j++] = c;
      break;
    }
  }
  return NULL;
}

uint8_t GetHexa(char *cmdline, size_t cmdlen, int *cmdpos, uint16_t *value) {
  uint8_t  c, digit;
  
  for(digit = *value = 0; *cmdpos < cmdlen; (*cmdpos)++) {
    c = cmdline[*cmdpos];
    c = islower(c) ? toupper(c) : c;
    if ((c == ' ') || (c == '\t') || (c == '\n')) {
      if (digit > 0)
	return digit;
      else
	continue;
    } else if (c == '\0') 
      return digit;
    else if (isdigit(c)) {
      *value <<= 4;
      *value |= c - '0';
      digit++;
    } else if (isxdigit(c)) {
      *value <<= 4;
      *value |= c - 'A' + 10;
      digit++;
    } else
      return 0;
  }
  return 0;
}  

uint8_t GetNumber(char *cmdline, size_t cmdlen, int *cmdpos, uint16_t *value) {
  uint8_t  c, digit;
  
  for(digit = *value = 0; *cmdpos < cmdlen; (*cmdpos)++) {
    c = cmdline[*cmdpos];
    switch(c) {
    case ' ':
    case '\t':
    case '\n':
      if (digit == 0)
	continue;
      return digit;

    case '\0':
      if (digit == 0)
	return 0;
      return digit;

    case '0':
    case '1':
    case '2':
    case '3':
    case '4':
    case '5':
    case '6':
    case '7':
    case '8':
    case '9':
      *value *= 10;
      *value += c - '0';
      digit++;
      break;

    default:
      return 0;
    }
  }
  return 0;
}

void GetStartStop(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos, uint16_t *start, uint16_t *stop) {
  if (GetHexa(cmdline, cmdlen, cmdpos, start) <= 0) 
    *start = ProcessorGetReg(machine, "PC");	
  if (GetHexa(cmdline, cmdlen, cmdpos, stop) <= 0) 
    *stop = *start + 79;
}

void 
MonitorMemory(Machine *machine, uint16_t start, uint16_t stop) {
  uint16_t i, a, size, lsize;
  int c;
  
  size = stop - start + 1;
  a = start;
  for (;;) { 
    printf("%04X%c: ", a, machine->breakpoints[ProcessorGetReg(machine, "PC")] ? '*' : ' ');
    if (size >= 8)
      lsize = 8;
    else 
      lsize = size;
    for (i=0;i<lsize;i++) 
      printf("%02X ", MMURead(machine, a + i));
    for (i=lsize;i<8;i++) 
      printf("   ");
    printf("  |");      
    for (i=0;i<lsize;i++) {
      c = MMURead(machine, a+i);  
      if ((c < 0x20) || (c > 126)) 
        c = '.';
      printf("%c", c);
    }
    for (i=size;i<8;i++) 
      printf(" ");
    a += lsize;
    size -= lsize;
    printf("|\n\r");
    if (size <= 0)
      return;
  }
}

void 
MonitorDeviceMap(Machine *machine, uint16_t start, uint16_t stop) {
  uint16_t i, a, size, lsize;
  
  size = stop - start + 1;
  a = start;
  for (;;) { 
    printf("%04X: ", a);
    if (size >= 8)
      lsize = 8;
    else 
      lsize = size;
    for (i=0;i<lsize;i++) 
      printf("%02X ", machine->device[a + i]);
    for (i=lsize;i<8;i++) 
      printf("   ");
    a += lsize;
    size -= lsize;
    printf("\n\r");
    if (size <= 0)
      return;
  }
}

uint16_t
MonitorLoad(Machine *machine, const char *filename, int set_pc) {
  int fd;
  struct stat stat_buf;
  unsigned short start;
  int i;
  unsigned char v;

  fd = open(filename, O_RDONLY, S_IREAD | S_IWRITE);
  if (fd < 0) {
    printf("file not found %s\n", filename);
    return 0;
  }
  if (fstat(fd, &stat_buf) != 0) {
    printf("I/O error\n");
    return 0;
  }
  lseek(fd, 0l, SEEK_SET);
  read(fd, &start, sizeof(unsigned short));
  lseek(fd, 2l, SEEK_SET);
  for (i = 0; i < stat_buf.st_size; i++) {
    read(fd, &v, sizeof(unsigned char));
    MMUWrite(machine, start+i, v); 
  }
  close(fd);
  if (set_pc)
    ProcessorSetReg(machine, "PC", start);
  return start;
}

void 
MonitorSave(Machine *machine, uint16_t start, uint16_t stop, const char *filename) {
  unsigned short size;
  int fd;
  int i;
  unsigned char v;
  
  size = stop - start + 1;
  fd = open(filename, O_CREAT | O_BINARY | O_TRUNC |  O_WRONLY, S_IREAD | S_IWRITE);
  lseek(fd, 0l, SEEK_SET);
  write(fd, &start, sizeof(start));
  lseek(fd, 2l, SEEK_SET);
  for (i = 0; i < size; i++) {
    v = MMURead(machine, start + i);
    write(fd, &v, sizeof(unsigned char));
  }
  close(fd);
}

void 
MonitorHelp() {
  printf("?                      Display this help\n");
  printf("A  [SSSS]              Assemble\n");
  printf("B  [SSSS]              set/clear Breakpoint\n");
  printf("BL                     list Breakpoints\n");
  printf(":  SSSS XX XX ...      Enter bytes in memory\n");
  printf("R                      Display the Registers\n");
  printf("RS reg value           Change Register Content\n");
  printf("G  [SSSS]              Go (run until Ctrl-C, ignores breakpoints)\n");
  printf("E  [SSSS]              Execute (run until breakpoint or Ctrl-C)\n");
  printf("T  [SSSS]              Trace\n");
  printf("P  [SSSS]              Profile (speed in MHz)\n");
  printf("F  SSSS EEEE XX        Fill Memory\n");
  printf("L  filename            Load (.s19 .srec .mot = S-records, .hex .ihx = Intel HEX, else binary)\n");
  printf("S  SSSS EEEE filename  Save\n");
  printf("M  SSSS EEEE           Display Memory\n");
  printf("D  SSSS EEEE           Disassemble\n");
  printf("LD                     List Devices\n");
  printf("DM SSSS EEEE           Device Map\n");
  printf("MD                     MMU Dump\n");
  printf("LOP                    List opcode statistics\n");
  printf("RESET                  Reset the processor\n");
  printf("IRQ / NMI              Raise an interrupt\n");
  printf("SPEED [MHz]            Clock of the processor in MHz (0 = no limit)\n");
  printf("LIST [machine]         List the configurations\n");
  printf("MACHINE [-opt] [-D n=v] config   Run another machine (the monitor session goes on)\n");
  printf("X                      eXit\n");
}

void 
MonitorFill(Machine *machine, uint16_t start, uint16_t stop, uint8_t value) {
  unsigned i;
  
  for (i = start; i < stop + 1 ; i++)
    MMUWrite(machine, i, value);
}

// 1 when em is run with --mon: the machine does not start by itself
int start_in_monitor = 0;

// em config file.hex : the file is loaded once, before the machine runs (or before the monitor
// is entered). The PC is left alone, except with em --go and a file that gives a start address.
const char *startup_file    = NULL;
int         startup_file_go = 0;

void
MonitorLoadStartupFile(Machine *machine) {
  const char *name = startup_file;

  if (name == NULL)
    return;
  startup_file = NULL;                  // only once
  MonitorLoadFileEx(machine, name, startup_file_go);
}

// The speed limit.  speed_mhz is the clock of the processor in MHz, 0 means no limit.
// The processor runs by slices of 1 ms of its own time (speed_mhz * 1000 clocks) and waits for the
// real clock when it is ahead of it (CLOCK_MONOTONIC, an absolute time: no drift, and a wait that a
// signal interrupts goes on).  A computer too slow for the speed asked just runs as fast as it can:
// the delay is not caught up later.
#define THROTTLE_MAX_LATE_US  100000.0

static double          speed_mhz = 0.0;
static uint64_t        throttle_clocks;          // machine->clocks at the start of the reference
static struct timespec throttle_time;            // the real time at the start of the reference
static uint64_t        throttle_slice;           // clocks of the processor in 1 ms

// The reference is taken again each time the processor starts to run (G, E).
static void
ThrottleStart(Machine *machine) {
  throttle_clocks = machine->clocks;
  clock_gettime(CLOCK_MONOTONIC, &throttle_time);
  throttle_slice = (uint64_t) (speed_mhz * 1000.0);
  if (throttle_slice == 0)
    throttle_slice = 1;
}

// Called after each instruction : a comparison, and a look at the real clock once by slice.
static inline void
Throttle(Machine *machine) {
  struct timespec now, target;
  double          emulated_us, real_us;
  uint64_t        done;
  long long       ns;                            // long is 32 bits on Windows

  if (speed_mhz <= 0.0)
    return;
  done = machine->clocks - throttle_clocks;
  if (machine->clocks < throttle_clocks) {       // the clock was set to 0 (P command, reset)
    ThrottleStart(machine);
    return;
  }
  if (done < throttle_slice)
    return;
  clock_gettime(CLOCK_MONOTONIC, &now);
  emulated_us = (double) done / speed_mhz;       // what the processor would have taken
  real_us     = (now.tv_sec - throttle_time.tv_sec) * 1000000.0 + (now.tv_nsec - throttle_time.tv_nsec) / 1000.0;
  if (real_us > emulated_us + THROTTLE_MAX_LATE_US) {    // too slow : do not try to catch up
    ThrottleStart(machine);
    return;
  }
  if (emulated_us > real_us) {
    ns = (long long) (emulated_us * 1000.0);     // the target, from the start of the reference
    target.tv_sec  = throttle_time.tv_sec + ns / 1000000000LL;
    target.tv_nsec = throttle_time.tv_nsec + ns % 1000000000LL;
    if (target.tv_nsec >= 1000000000L) {
      target.tv_nsec -= 1000000000L;
      target.tv_sec++;
    }
    while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &target, NULL) == EINTR)
      ;
  }
}

// 0 : no limit
void
MonitorSetSpeed(Machine *machine, double mhz) {
  speed_mhz = (mhz > 0.0) ? mhz : 0.0;
  ThrottleStart(machine);
}

double
MonitorGetSpeed() {
  return speed_mhz;
}

void
MonitorGO(Machine *machine, uint16_t addr) {
  ProcessorSetReg(machine, "PC", addr);
  machine->break_flag = 0;
  start_service_timer();
  ThrottleStart(machine);
  while(machine->break_flag == 0) {
    ProcessorExec(machine);
    Throttle(machine);
    SERVICE_TIMER_POLL();
  }
  stop_service_timer();
  machine->break_flag = 0;          // new: leave the flag clean for the next command
  ProcessorRegs(machine);
}

// Start of a script (monitor.start()): with --mon the monitor is entered at once, otherwise
// the machine runs from the current PC (the reset vector, after processor.reset()) and the
// monitor is entered when the run is interrupted with Ctrl-C.
void
MonitorStart(Machine *machine) {
  MonitorLoadStartupFile(machine);
  if (!start_in_monitor)
    MonitorGO(machine, ProcessorGetReg(machine, "PC"));
  Monitor(machine);
}

void
MonitorExecute(Machine *machine, uint16_t addr) {
  ProcessorSetReg(machine, "PC", addr);
  start_service_timer();
  ThrottleStart(machine);
 again:
  ProcessorExec(machine);
  Throttle(machine);
  SERVICE_TIMER_POLL();
  if (machine->breakpoints[ProcessorGetReg(machine, "PC")]) {
    ProcessorDASM(machine, ProcessorGetReg(machine, "PC"), 1);
    goto stop;
  }  
  if (!machine->break_flag)
    goto again;
 stop:    
  stop_service_timer();
  machine->break_flag = 0;
}

void
MonitorTrace(Machine *machine, int count) {
  start_service_timer();
  do {
    ProcessorDASM(machine, ProcessorGetReg(machine, "PC"), 1);
    ProcessorExec(machine);
    SERVICE_TIMER_POLL();
    --count;
  } while (!machine->break_flag && !machine->breakpoints[ProcessorGetReg(machine, "PC")] && (count != 0));
  stop_service_timer();
  machine->break_flag = 0;
}

void
MonitorProfile(Machine *machine, uint16_t addr) {
  struct timezone tz0, tz1;
  struct timeval t0, t1;
  long long elapsed;

  ProcessorSetReg(machine, "PC", addr);
  gettimeofday(&t0, &tz0);
  start_service_timer();
  while(! machine->break_flag && !machine->breakpoints[ProcessorGetReg(machine, "PC")]) {
    ProcessorExec(machine);
    SERVICE_TIMER_POLL();
    if (machine->clocks > 1000000) {
      gettimeofday(&t1, &tz1);
      elapsed = (t1.tv_sec - t0.tv_sec) * 1000000;
      elapsed += (t1.tv_usec - t0.tv_usec);
      printf("speed: %.2f Mhz\n",  (double) 1000000 / (double) elapsed);
      machine->clocks = 0;
      gettimeofday(&t0, &tz0);      
    }
  }
  stop_service_timer();
  machine->break_flag = 0;
  ProcessorRegs(machine);
}

void
MonitorBreakPoint(Machine *machine, uint16_t addr) {
  machine->breakpoints[addr] = machine->breakpoints[addr] ? 0 : 1;  
}

void
MonitorBreakPointList(Machine *machine) {
  unsigned addr;

  for (addr = 0; addr <= 0xffff; addr++)
    if (machine->breakpoints[addr])
      printf("%04X\n", addr);
}

static void
do_memory(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start, stop;
  
  GetStartStop(machine, cmdline, cmdlen, cmdpos, &start, &stop);
  MonitorMemory(machine, start, stop);
}

static void
do_device_map(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start, stop;
  
  GetStartStop(machine, cmdline, cmdlen, cmdpos, &start, &stop);
  MonitorDeviceMap(machine, start, stop);
}

// true if the file name ends with the given extension (case insensitive)
static int HasExtension(const char *filename, const char *extension) {
  const char *dot = strrchr(filename, '.');

  return (dot != NULL) && (strcasecmp(dot, extension) == 0);
}

static int IsSRecordFile(const char *filename) {
  return HasExtension(filename, ".s19") || HasExtension(filename, ".srec") || HasExtension(filename, ".mot");
}

static int IsIntelHexFile(const char *filename) {
  return HasExtension(filename, ".hex") || HasExtension(filename, ".ihx");
}

// A path pasted from Windows is accepted: "C:\\Users\\didier\\nibl.hex" (with or without
// the quotes that "Copy as path" adds) becomes /mnt/c/Users/didier/nibl.hex (WSL).
// em.exe (a real Windows program) keeps the drive letter : C:/Users/didier/nibl.hex
// Any other name is copied as it is.
static void NormalizePath(const char *name, char *path, size_t size) {
  size_t n = 0;
  size_t length = strlen(name);

  if ((length >= 2) && (name[0] == '"') && (name[length - 1] == '"')) {
    name++;
    length -= 2;
  }
#ifndef _WIN32
  if ((length >= 3) && isalpha((unsigned char) name[0]) && (name[1] == ':') &&
      ((name[2] == '\\') || (name[2] == '/'))) {
    n += snprintf(path, size, "/mnt/%c/", tolower((unsigned char) name[0]));
    name   += 3;
    length -= 3;
  }
#endif
  while ((length-- > 0) && (n < size - 1)) {
    path[n++] = (*name == '\\') ? '/' : *name;
    name++;
  }
  path[n] = '\0';
}

// A name without any "/" is looked for in machines/<target>/softwares/ and then in common/softwares/.
// If the file is not there, the name is left as it is (a file of the current directory).
static void ResolveSoftware(Machine *machine, char *filename, size_t size) {
  char path[PATH_MAX];

  if (strchr(filename, '/') != NULL)
    return;
  if (machine->target[0] == '\0' && em_target()[0] == '\0')
    return;
  if (em_software_path(machine->target, filename, path, sizeof(path)) == NULL)
    return;
  if (access(path, R_OK) == 0)
    snprintf(filename, size, "%s", path);
}

// A text file for the WozMon of the Apple 1 (tools bintomon, hextomon, s19tomon) :
//   0300: A9 00 8D 12 D0      bytes stored from address 0300
//   : 60 EA                   the bytes that follow
//   0300R                     the address of the program
// Returns 0, or -1 when the file cannot be read or has a line that is not understood.
static int
WozLoad(Machine *machine, const char *filename, int *has_start, uint16_t *start) {
  FILE         *file;
  char          line[256];
  unsigned      address = 0;
  unsigned      count = 0;
  int           number = 0;

  if ((file = fopen(filename, "r")) == NULL) {
    printf("file not found %s\n", filename);
    return -1;
  }
  while (fgets(line, sizeof(line), file) != NULL) {
    char    *p = line;
    char    *end;
    unsigned value;

    number++;
    while (isspace((unsigned char) *p))
      p++;
    if (*p == '\0')
      continue;
    value = (unsigned) strtoul(p, &end, 16);
    if (end != p)
      address = value;
    if (toupper((unsigned char) *end) == 'R' && end != p) {
      *start     = (uint16_t) address;
      *has_start = 1;
      continue;
    }
    if (*end != ':') {
      printf("%s: line %d is not a WozMon line\n", filename, number);
      fclose(file);
      return -1;
    }
    for (p = end + 1; ; p = end) {
      value = (unsigned) strtoul(p, &end, 16);
      if (end == p)
        break;
      MMUWrite(machine, (uint16_t) address, (unsigned char) value);
      address++;
      count++;
    }
  }
  fclose(file);
  printf("%u bytes loaded from %s\n", count, filename);
  return 0;
}

// Load a file chosen by its extension (S-records, Intel HEX, WozMon, else binary).
// Used by the monitor, the JS "load" function and the console drag and drop.
// The PC is set if set_pc is not 0 and the file gives a start address.
// Returns the start address, 0 if there is none (or on error).
uint16_t MonitorLoadFileEx(Machine *machine, const char *name, int set_pc) {
  char     filename[PATH_MAX];
  int      has_start = 0;
  uint16_t start = 0;
  int      status;

  NormalizePath(name, filename, sizeof(filename));
  ResolveSoftware(machine, filename, sizeof(filename));
  if (IsSRecordFile(filename))
    status = S19Load(machine, filename, &has_start, &start);
  else if (IsIntelHexFile(filename))
    status = IHexLoad(machine, filename, &has_start, &start);
  else if (HasExtension(filename, ".mon"))
    status = WozLoad(machine, filename, &has_start, &start);
  else
    return MonitorLoad(machine, filename, set_pc);
  if ((status == 0) && has_start) {
    if (set_pc)
      ProcessorSetReg(machine, "PC", start);
    return start;
  }
  return 0;
}

// the behaviour of L, of the JS load() and of the drag and drop (the PC follows the file)
uint16_t MonitorLoadFile(Machine *machine, const char *name) {
  return MonitorLoadFileEx(machine, name, 1);
}

static void
do_load(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  char     filename[PATH_MAX];

  // the file name is taken from raw_cmdline: cmdline has been converted to upper case
  // (and no start/stop is parsed here: a file name like FIB16.BIN would lose its F)
  if (GetString(raw_cmdline, cmdlen, cmdpos, filename) == NULL) {
    printf("usage: L filename\n");
    return;
  }
  MonitorLoadFile(machine, filename);
}

static void 
do_save(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start, stop;
  char filename[PATH_MAX];

  GetStartStop(machine, cmdline, cmdlen, cmdpos, &start, &stop);
  GetString(raw_cmdline, strlen(raw_cmdline), cmdpos, filename);
  MonitorSave(machine, start, stop, filename);
}

static void 
do_help(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  MonitorHelp();
}

static void 
do_fill(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start, stop, value;
  unsigned i;
  
  GetStartStop(machine, cmdline, cmdlen, cmdpos, &start, &stop);
  if (GetHexa(cmdline, cmdlen, cmdpos, &value) > 0)
    for (i = start; i < stop + 1 ; i++)
      MMUWrite(machine, i, value);
  else
    printf("illegal argument\n");
}

static void 
do_go(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start;
  
  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");	
  MonitorGO(machine, start);
}	

static void 
do_trace(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start;
  
  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");	
  MonitorTrace(machine, start);
}

static void 
do_profile(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start;
  
  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");	
  MonitorProfile(machine, start);
}  

static void
do_dasm(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start, stop;
  unsigned i;
  
  GetStartStop(machine, cmdline, cmdlen, cmdpos, &start, &stop);
  for (i = start; i <= stop; ) 
    i += ProcessorDASM(machine, i, 0);
}  

static void
do_list_devices(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  int i;
  
  printf("POS NAME       START    STOP    PARAM\n"); 
  for (i = 0; i < machine->lastdevice; i++) {
    printf("%02d  %-10s %06x   %06x  %s\n", 
	   i,
	   machine->devicetable[i].name,
	   machine->devicetable[i].start,
	   machine->devicetable[i].stop,
	   (machine->devicetable[i].param != NULL) ? machine->devicetable[i].param : ""  );
  }
}

static void
do_list_op(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  ProcessorListOp(machine);
}

static void
do_edit(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start, tmp;
  
  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");
  for (;;) 
    if (GetHexa(cmdline, cmdlen, cmdpos, &tmp) <= 0) 
      return;
    else 
      MMUWrite(machine, start++, tmp & 0xff);
}

static void
do_assm(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start;
   
  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");
  ProcessorASM(machine, start);
}
  
static void
do_setreg(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  char str[128];
  uint16_t tmp;
  
  GetString(cmdline, cmdlen, cmdpos, str);
  if (GetHexa(cmdline, cmdlen, cmdpos, &tmp) <= 0)
    printf("illegal value\n");
  else 
    ProcessorSetReg(machine, str, tmp);
}

// speed [MHz] : the clock of the processor, a number such as 1, 2, 0.5 or 3.58 (0 : no limit).
// Without argument the speed in use is shown.
static void
do_speed(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  char   text[64], *end;
  double mhz;

  if (GetString(cmdline, cmdlen, cmdpos, text) == NULL) {
    if (speed_mhz > 0.0)
      printf("speed: %g MHz\n", speed_mhz);
    else
      printf("speed: no limit\n");
    return;
  }
  mhz = strtod(text, &end);
  if (end == text || *end != '\0' || mhz < 0.0) {
    printf("usage: SPEED [MHz]   (0 = no limit)\n");
    return;
  }
  MonitorSetSpeed(machine, mhz);
}

// machine [-name] [-D name=value] config : em is started again with this configuration.  The options
// that choose the mode of em (-net, -monitor) are kept, so that the monitor stays where it is.
static void
do_machine(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  em_switch_machine(raw_cmdline + *cmdpos);
}

static void
do_list_configs(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  char name[128];

  em_list_configs(stdout, GetString(raw_cmdline, strlen(raw_cmdline), cmdpos, name));
}

static void
do_regs(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  ProcessorRegs(machine);
}

static void
do_quit(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  exit(0);
}

static void
do_execute(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start;  

  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");	
  MonitorExecute(machine, start);
}  

static void
do_breakpoint_list(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  MonitorBreakPointList(machine);
}

static void
do_reset(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  ProcessorReset(machine);
}

static void
do_irq(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  ProcessorIRQ(machine);
}

static void
do_nmi(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  ProcessorNMI(machine);
}

static void
do_breakpoint_set(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  uint16_t start;  

  if (GetHexa(cmdline, cmdlen, cmdpos, &start) <= 0)
    start = ProcessorGetReg(machine, "PC");	
  MonitorBreakPoint(machine, start);
}

static void
do_mmu_dump(Machine *machine, char *cmdline, size_t cmdlen, int *cmdpos) {
  int i, n;
  uint8_t *data;
  
  n = MMUDump(machine, &data);
  for (i = 0; i < n; i++)
    printf("%2X ",  data[i]);
  printf("\n");
}

void
Monitor(Machine *machine) {
  char cmdline[512]; 
  int  cmdpos, cmdlen;
  char cmd[128];
  int kk;
  
  if (em_no_machine)
    printf("no machine : MACHINE config  (LIST shows the configurations, ? is the help)\n");
  else {
    MonitorLoadStartupFile(machine);
    ProcessorRegs(machine);
  }
  for (;;) {
    printf(">");
    fflush(stdout);
    cmdlen = sizeof(cmdline);
    cmdline[0] = '\0';
    fgets(cmdline, cmdlen, stdin);
#ifdef _WIN32
    if ((feof(stdin) || cmdline[0] == '\0') && WinCtrlCPressed()) {   // Ctrl-C ends the read : not the end
      clearerr(stdin);
      printf("\n");
      continue;
    }
#endif
    if (feof(stdin))
      exit(0);
    strcpy(raw_cmdline, cmdline);
    strupper(cmdline);
    cmdpos = 0;
    GetString(cmdline, cmdlen, &cmdpos, cmd);
    if (em_no_machine && strcasecmp(cmd, "machine") != 0 && strcasecmp(cmd, "list") != 0 &&
        strcasecmp(cmd, "?") != 0 && strcasecmp(cmd, "x") != 0) {
      if (cmd[0] != '\0')
        printf("no machine : MACHINE config\n");
      continue;
    }
    for (kk = 0; cmdtable[kk].name != NULL; kk++) {
      if (strcasecmp(cmd, cmdtable[kk].name) == 0) {
	(*cmdtable[kk].func)(machine, cmdline, cmdlen, &cmdpos);
	continue;
      }
    }
  }
}

void
MonitorProtect(Machine *machine, uint8_t flag) {
  machine->protected = flag;
}
