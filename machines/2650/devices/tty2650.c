/*
 * tty2650.c : the serial console of the 2650 made by software (device for em)
 *
 * The 2650 has no UART.  PIPBUG (Signetics application memo M20) sends a character
 * by driving the FLAG output and receives one by reading the SENSE input (bit 7 of
 * the PSU), both timed by delay loops (DLAY).  This device sits on those two pins of
 * the 2650 core (see cpu2650_pins) and decodes / generates the bits.
 *
 * The time of the bits is the time of the 2650, the clock periods counted by the
 * core, never the time of the host : the host may be much faster than a 1 MHz
 * 2650 and not regular at all, the program still sees a line that is exact.
 *
 * Line (the routines COUT and CHIN of PIPBUG, 110 bauds with a 1 MHz clock) :
 *
 *   FLAG = 1 and SENSE = 1 are the idle level (mark).  A character is the start bit
 *   (0), 8 data bits LSB first (a data bit 1 is the level 1), then the stop bits (1).
 *
 * Attach, in the JS configuration (the window is only a placeholder, one byte
 * that reads FF and ignores writes, put it where nothing else lives) :
 *
 *   device.attach("devices/tty2650.so", 0x7FFF, 0x7FFF, "baud=110,clock=1000000");
 *
 * Parameters (comma separated, all optional) :
 *
 *   baud=N     bits per second                  (110)
 *   clock=N    clock periods per second of the 2650 (1000000)
 *   stop=N     stop bits sent to the program    (2)
 *   cr=0|1     1 : CR is sent to the console as a LF alone, the LF that follows is
 *              dropped.  0 : CR and LF go to the console as they are (0) : PIPBUG sends
 *              CR LF and the console of em does the new line
 *   bs=0|1     1 : the backspace key reaches the program as DEL (7F), the character that
 *              PIPBUG uses to delete the previous one (1)
 *   upper=0|1  1 : the letters typed on the keyboard reach the program in upper case (1) :
 *              PIPBUG only knows the upper case commands
 *   wait=N     reads of SENSE, close together, that mean "the program is waiting
 *              for a character"                 (4)
 *   poll=N     "close together" : less than N clock periods between two reads (100).  The
 *              wait loop of PIPBUG (CHIN) reads SENSE every 48 clock periods.
 *
 *   attach=<channel>   where the characters go to and come from (see channel.c) :
 *              console (default), net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <dlfcn.h>

#include "machine.h"
#include "processors/2650/2650.h"

        Device       *DeviceInit();
static int            tty_attach (Machine *, uint32_t, uint32_t, const char *);
static int            tty_detach (Machine *);
static void           tty_reset  (Machine *);
static uint8_t        tty_read   (Machine *, uint32_t);
static void           tty_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "2650-TTY",
  tty_attach,
  tty_detach,
  tty_reset,
  tty_read,
  tty_write,
  0
};

static void      (*cpu_pins)  (Machine *, const Pins2650 *);
static uint64_t  (*cpu_cycles)(Machine *);
static void      (*cpu_wake)  (Machine *, uint64_t);

#define DATA_BITS         8

static uint64_t baud        = 110;
static uint64_t clock_hz    = 1000000;
static int      stop_bits   = 2;
static int      cr_newline  = 0;
static int      bs_to_del   = 1;
static int      upper_case  = 1;
static int      wait_polls  = 4;
static uint64_t poll_clocks = 100;         /* two reads of SENSE closer than this are "close together" */
static uint64_t bit_clocks;                /* clock periods in one bit */

/* -------- the line from the program (FLAG) -------- */

static struct {
  int       level;                         /* FLAG now                             */
  int       previous;                      /* FLAG before the last change          */
  uint64_t  changed;                       /* when it changed                      */
  int       active;                        /* a frame is being received            */
  uint64_t  next;                          /* time of the next sample              */
  int       count;                         /* data bits already sampled, -1 : the start bit */
  uint8_t   ch;
} tx;

/* -------- the line to the program (SENSE) -------- */

static struct {
  int       active;                        /* a frame is being sent                */
  uint64_t  start;
  uint8_t   ch;
  uint64_t  last_poll;
  int       polls;                         /* reads of SENSE close together        */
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

/* FLAG at the time t (t may be older than the last change, never older than the one before) */
static int
flag_at(uint64_t t) {
  return (t < tx.changed) ? tx.previous : tx.level;
}

static void
tx_flag(Machine *machine, int level) {
  uint64_t now = cpu_cycles(machine);

  if (level == tx.level)
    return;
  tx.previous = tx.level;
  tx.level    = level;
  tx.changed  = now;
  if (!level && !tx.active) {              /* maybe the start bit : look at its middle, then at the middle of each bit */
    tx.active = 1;
    tx.count  = -1;
    tx.ch     = 0;
    tx.next   = now + bit_clocks / 2;
    cpu_wake(machine, tx.next);
  }
}

/* the time asked by cpu_wake() has come : sample the data bit */
static void
tx_tick(Machine *machine, uint64_t now) {
  while (tx.active && tx.next <= now) {
    if (tx.count < 0) {                    /* the middle of the start bit : a glitch is not a start bit */
      if (flag_at(tx.next))
        tx.active = 0;
      tx.count = 0;
      tx.next += bit_clocks;
      continue;
    }
    if (flag_at(tx.next))
      tx.ch |= (uint8_t) (1 << tx.count);
    tx.count++;
    tx.next += bit_clocks;
    if (tx.count == DATA_BITS) {
      tx.active = 0;
      emit(machine, tx.ch);
    }
  }
  if (tx.active)
    cpu_wake(machine, tx.next);
}

/*
 * SENSE at this moment.  A program also reads SENSE for other reasons (a switch), so one
 * read does not mean that it is listening.  A new character starts only when the program
 * is in its wait loop : several reads of SENSE close together.  Time is the time of the
 * core, so the wait loop of a fast host and of a slow one give the same answer.
 */
static int
rx_sense(Machine *machine) {
  uint64_t now = cpu_cycles(machine);
  uint64_t bit;
  uint8_t  c;

  if (rx.active) {
    bit = (now - rx.start) / bit_clocks;
    if (bit == 0)
      return 0;                            /* start bit */
    if (bit <= DATA_BITS)
      return (rx.ch >> (bit - 1)) & 1;
    if (bit < (uint64_t) (1 + DATA_BITS + stop_bits))
      return 1;                            /* stop bits */
    rx.active = 0;
  }

  if (now - rx.last_poll < poll_clocks)
    rx.polls++;
  else
    rx.polls = 1;
  rx.last_poll = now;

  if (rx.polls >= wait_polls && line->Get(line, &c)) {
    if (bs_to_del && c == 0x08)
      c = 0x7F;
    if (upper_case && c >= 'a' && c <= 'z')
      c = (uint8_t) (c - 'a' + 'A');
    rx.ch     = c;
    rx.start  = now;
    rx.active = 1;
    return 0;                              /* the start bit begins now */
  }
  return 1;
}

static const Pins2650 pins = { rx_sense, tx_flag, NULL, NULL, NULL, tx_tick };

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
    if      (!strncmp(item, "baud=",  5)) baud        = strtoull(item + 5, NULL, 0);
    else if (!strncmp(item, "clock=", 6)) clock_hz    = strtoull(item + 6, NULL, 0);
    else if (!strncmp(item, "stop=",  5)) stop_bits   = atoi(item + 5);
    else if (!strncmp(item, "cr=",    3)) cr_newline  = atoi(item + 3);
    else if (!strncmp(item, "bs=",    3)) bs_to_del   = atoi(item + 3);
    else if (!strncmp(item, "upper=", 6)) upper_case  = atoi(item + 6);
    else if (!strncmp(item, "wait=",  5)) wait_polls  = atoi(item + 5);
    else if (!strncmp(item, "poll=",  5)) poll_clocks = strtoull(item + 5, NULL, 0);
    else if (!strncmp(item, "attach=", 7)) ;                  /* the channel : read by tty_attach */
    else
      printf("tty2650: unknown parameter %s\n", item);
  }
  free(copy);
}

static int
tty_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  void *library;

  if (machine->processor == NULL || (library = machine->processor->library) == NULL) {
    printf("tty2650: the processor must be attached first\n");
    return -1;
  }
  cpu_pins   = dlsym(library, "cpu2650_pins");
  cpu_cycles = dlsym(library, "cpu2650_cycles");
  cpu_wake   = dlsym(library, "cpu2650_wake");
  if (cpu_pins == NULL || cpu_cycles == NULL || cpu_wake == NULL) {
    printf("tty2650: this processor is not a 2650\n");
    return -1;
  }
  parse(param);
  if (baud == 0 || clock_hz == 0 || stop_bits < 1) {
    printf("tty2650: bad baud, clock or stop\n");
    return -1;
  }
  bit_clocks = clock_hz / baud;
  if (bit_clocks == 0)
    bit_clocks = 1;
  {
    char spec[256];

    if (!ChannelOption(param, "attach", spec, sizeof(spec)))
      snprintf(spec, sizeof(spec), "console");
    line = ChannelOpen(machine, spec);
    if (line == NULL)
      return -1;
  }
  tx.level = 1;                            /* the line idles high */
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
  tx.level = 1;
  last_was_cr = 0;
}

static uint8_t
tty_read(Machine *machine, uint32_t addr) {
  return 0xFF;
}

static void
tty_write(Machine *machine, uint32_t addr, uint8_t value) {
}
