/*
 * scmp_tty.c : the serial console of the SC/MP, made by software (device for em)
 *
 * The SC/MP has no UART.  NIBL, SCMON and the run time of plm8 send a character
 * by driving the flag F0 and receive one by reading the sense input SB, both
 * timed by delay loops (DLY).  This device sits on those two pins of the
 * ins8060 core (see ins8060_pins) and decodes / generates the bits.
 *
 * The time of the bits is the time of the SC/MP, the number of microcycles
 * counted by the core, never the time of the host.  The host may be 240 times
 * faster than a real SC/MP and not regular at all : the program still sees a
 * line that is exact, and the characters are exact too.
 *
 * Line (as in tools/scmp_sim of the SC/MP project) :
 *
 *   output  F0 = 1 sends the start bit and every 0 data bit  (inverted sense)
 *   input   SB = 1 is mark (idle), start bit = 0, 8 data bits LSB first,
 *           the stop bits are 1
 *
 * Attach, in the JS configuration (the window is only a placeholder, one byte
 * that reads FF and ignores writes, put it where nothing else lives) :
 *
 *   device.attach("devices/scmp_tty.so", 0xFFFF, 0xFFFF, "baud=110,clock=500000");
 *
 * Parameters (comma separated, all optional) :
 *
 *   baud=N     bits per second                  (110)
 *   clock=N    microcycles per second           (500000 : a 1 MHz crystal)
 *   stop=N     stop bits sent to the program    (2)
 *   cr=0|1     1 : CR is sent to the console as a LF alone, the LF that follows is
 *              dropped.  0 : CR and LF go to the console as they are (0) : NIBL sends
 *              CR LF, like SWTBUG, and the console of em does the new line
 *   lf=0|1     1 : a LF typed on the keyboard reaches the program as a CR (1).  NIBL
 *              ends a line with CR (0DH) and never wants a LF
 *   upper=0|1  1 : the letters typed on the keyboard reach the program in upper case (0).  NIBL
 *              only understands upper case
 *   wait=N     reads of SB, close together, that mean "the program is waiting
 *              for a character"                 (4)
 *   poll=N     "close together" : less than N microcycles between two reads
 *              (48).  The wait loop of NIBL is CSA / ANI / JNZ, about 20.  Beware :
 *              plm8 uses CSA to compare, so a program that is NOT listening reads
 *              SB too, but never so fast.
 *
 *   attach=<channel>   where the characters go to and come from (see channel.c) :
 *              console (default), net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 *
 * The characters come from, and go to, a channel, the console of the machine by default.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>

#include "machine.h"
#include "processors/ins8060/ins8060.h"

        Device       *DeviceInit();
static int            tty_attach (Machine *, uint32_t, uint32_t, const char *);
static int            tty_detach (Machine *);
static void           tty_reset  (Machine *);
static uint8_t        tty_read   (Machine *, uint32_t);
static void           tty_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "SCMP-TTY",
  tty_attach,
  tty_detach,
  tty_reset,
  tty_read,
  tty_write,
  0
};

static void      (*cpu_pins)  (Machine *, const Ins8060Pins *);
static uint64_t  (*cpu_cycles)(Machine *);
static void      (*cpu_wake)  (Machine *, uint64_t);

#define F0                0x01
#define DATA_BITS         8

static uint64_t baud        = 110;
static uint64_t clock_hz    = 500000;
static int      stop_bits   = 2;
static int      cr_newline  = 0;
static int      lf_to_cr    = 1;
static int      upper_case  = 0;
static int      wait_polls  = 4;
static uint64_t poll_cycles = 48;          /* two reads of SB closer than this are "close together" */
static uint64_t bit_cycles;                /* microcycles in one bit */

/* -------- the line from the program (F0) -------- */

static struct {
  int       level;                         /* F0 now                               */
  int       previous;                      /* F0 before the last change            */
  uint64_t  changed;                       /* when it changed                      */
  int       active;                        /* a frame is being received            */
  uint64_t  next;                          /* time of the next sample              */
  int       count;                         /* data bits already sampled            */
  uint8_t   ch;
} tx;

/* -------- the line to the program (SB) -------- */

static struct {
  int       active;                        /* a frame is being sent                */
  uint64_t  start;
  uint8_t   ch;
  uint64_t  last_poll;
  int       polls;                         /* reads of SB close together           */
} rx;

static int last_was_cr;
static Channel *line;                      /* where the characters go to and come from */

static void
emit(Machine *machine, uint8_t ch) {
  ch &= 0x7F;
  if (ch == 0 || ch == 0x7F)
    return;
  if (ch == 0x0D && cr_newline) {
    line->Put(line, 0x0A);
    last_was_cr = 1;
    return;
  }
  if (ch == 0x0A && cr_newline && last_was_cr) {
    last_was_cr = 0;                       /* the CR has made the new line */
    return;
  }
  last_was_cr = 0;
  line->Put(line, ch);
}

/* F0 at the time t (t may be older than the last change, never older than the one before) */
static int
f0_at(uint64_t t) {
  return (t < tx.changed) ? tx.previous : tx.level;
}

static void
tx_flags(Machine *machine, uint8_t flags) {
  int f0 = (flags & F0) != 0;
  uint64_t now = cpu_cycles(machine);

  if (f0 == tx.level)
    return;
  tx.previous = tx.level;
  tx.level    = f0;
  tx.changed  = now;
  if (f0 && !tx.active) {                  /* the start bit : sample at the middle of each bit */
    tx.active = 1;
    tx.count  = 0;
    tx.ch     = 0;
    tx.next   = now + bit_cycles + bit_cycles / 2;
    cpu_wake(machine, tx.next);
  }
}

/* the time asked by cpu_wake() has come : sample the data bit */
static void
tx_tick(Machine *machine, uint64_t now) {
  while (tx.active && tx.next <= now) {
    if (f0_at(tx.next) == 0)               /* the output is inverted */
      tx.ch |= (uint8_t) (1 << tx.count);
    tx.count++;
    tx.next += bit_cycles;
    if (tx.count == DATA_BITS) {
      tx.active = 0;
      emit(machine, tx.ch);
    }
  }
  if (tx.active)
    cpu_wake(machine, tx.next);
}

/*
 * SB at this moment.  NIBL reads SB with CSA, but it also uses CSA to change
 * the flags, so one read does not mean that the program is listening.  A new
 * character starts only when the program is in its wait loop : several reads
 * of SB close together.  Time is the time of the core, so the wait loop of a
 * fast host and of a slow one give the same answer.
 */
static int
rx_sense_b(Machine *machine) {
  uint64_t now = cpu_cycles(machine);
  uint64_t bit;
  uint8_t  c;

  if (rx.active) {
    bit = (now - rx.start) / bit_cycles;
    if (bit == 0)
      return 0;                            /* start bit */
    if (bit <= DATA_BITS)
      return (rx.ch >> (bit - 1)) & 1;
    if (bit < (uint64_t) (1 + DATA_BITS + stop_bits))
      return 1;                            /* stop bits */
    rx.active = 0;
  }

  if (now - rx.last_poll < poll_cycles)
    rx.polls++;
  else
    rx.polls = 1;
  rx.last_poll = now;

  if (rx.polls >= wait_polls && line->Get(line, &c)) {
    if (c == 0x0A && lf_to_cr)
      c = 0x0D;
    if (upper_case && c >= 'a' && c <= 'z')
      c = (uint8_t) (c - 'a' + 'A');
    rx.ch     = c & 0x7F;
    rx.start  = now;
    rx.active = 1;
    return 0;                              /* the start bit begins now */
  }
  return 1;
}

static const Ins8060Pins pins = { NULL, rx_sense_b, NULL, tx_flags, NULL, tx_tick };

Device *
DeviceInit() {
  return &device;
}

static void
parse(const char *param) {
  char *copy, *p, *item, *save = NULL;

  if (param == NULL)
    return;
  copy = strdup(param);
  for (p = copy; (item = strtok_r(p, ", ", &save)) != NULL; p = NULL) {
    if      (!strncmp(item, "baud=",  5)) baud       = strtoull(item + 5, NULL, 0);
    else if (!strncmp(item, "clock=", 6)) clock_hz   = strtoull(item + 6, NULL, 0);
    else if (!strncmp(item, "stop=",  5)) stop_bits  = atoi(item + 5);
    else if (!strncmp(item, "cr=",    3)) cr_newline = atoi(item + 3);
    else if (!strncmp(item, "lf=",    3)) lf_to_cr   = atoi(item + 3);
    else if (!strncmp(item, "upper=", 6)) upper_case = atoi(item + 6);
    else if (!strncmp(item, "wait=",  5)) wait_polls = atoi(item + 5);
    else if (!strncmp(item, "poll=",  5)) poll_cycles = strtoull(item + 5, NULL, 0);
    else if (!strncmp(item, "attach=", 7)) ;                  /* the channel : read by tty_attach */
    else
      printf("scmp_tty: unknown parameter %s\n", item);
  }
  free(copy);
}

static int
tty_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  void *library;

  if (machine->processor == NULL || (library = machine->processor->library) == NULL) {
    printf("scmp_tty: the processor must be attached first\n");
    return -1;
  }
  cpu_pins   = dlsym(library, "ins8060_pins");
  cpu_cycles = dlsym(library, "ins8060_cycles");
  cpu_wake   = dlsym(library, "ins8060_wake");
  if (cpu_pins == NULL || cpu_cycles == NULL || cpu_wake == NULL) {
    printf("scmp_tty: this processor is not an ins8060 (or too old : ins8060_wake is missing)\n");
    return -1;
  }
  parse(param);
  if (baud == 0 || clock_hz == 0 || stop_bits < 1) {
    printf("scmp_tty: bad baud, clock or stop\n");
    return -1;
  }
  bit_cycles = clock_hz / baud;
  if (bit_cycles == 0)
    bit_cycles = 1;
  {
    char spec[256];

    if (!ChannelOption(param, "attach", spec, sizeof(spec)))
      snprintf(spec, sizeof(spec), "console");
    line = ChannelOpen(machine, spec);
    if (line == NULL)
      return -1;
  }
  cpu_pins(machine, &pins);
  return 0;
}

static int
tty_detach(Machine *machine) {
  if (cpu_pins != NULL)
    cpu_pins(machine, NULL);
  if (cpu_wake != NULL)
    cpu_wake(machine, 0);
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
tty_reset(Machine *machine) {
  memset(&tx, 0, sizeof(tx));
  memset(&rx, 0, sizeof(rx));
  last_was_cr = 0;
}

static uint8_t
tty_read(Machine *machine, uint32_t addr) {
  return 0xFF;
}

static void
tty_write(Machine *machine, uint32_t addr, uint8_t value) {
}
