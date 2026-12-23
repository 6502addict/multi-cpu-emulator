/* mc6840.c : the MC6840 programmable timer module (PTM), three 16-bit timers
 *
 * The registers (RS2 RS1 RS0 = the 3 low address bits) :
 *
 *     0   write : control register 1 or 3 (CR1 when bit 0 of CR2 is 1, else CR3)
 *     1   write : control register 2           read : status register
 *     2   write : MSB buffer                   read : counter 1 (MSB, the LSB is kept)
 *     3   write : latch 1 (MSB buffer + LSB)   read : LSB kept by the last read
 *     4,5 the same for the timer 2             6,7 the same for the timer 3
 *
 * The control register of a timer :
 *     bit 0  1 = timer held in reset      bit 1  clock : 1 = E clock, 0 = external input
 *     bit 2  1 = two 8 bit counters       bits 5-3 the mode (only the continuous mode is done)
 *     bit 6  interrupt enable             bit 7  output enable
 *
 * The counters go down one by one at the clock of the timer and start again from the latch
 * after zero (so a latch N counts N + 1).  The time comes from the clocks of the processor,
 * the E clock is one clock of the processor.  The external clock of the timers is a parameter,
 * the number of processor clocks for one count (the default is 16667, the 60 Hz of the mains
 * at 1 MHz : the FLEX of the SWTPC measures that clock to find its frequency, 50 or 60 Hz).
 *
 *     device.attach("devices/mc6840.so", 0xE090, 0xE097, "16667");
 *
 * Not done : the other modes (single shot, frequency and pulse measurements), the gate
 * inputs, the outputs, and the interrupt request of the processor.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "machine.h"

#define TIMER_COUNT      3
#define DEFAULT_PERIOD   16667     /* 60 Hz at 1 MHz */

#define CONTROL_RESET    0x01
#define CONTROL_E_CLOCK  0x02
#define CONTROL_INT      0x40

        Device       *DeviceInit();
static int            ptm_attach (Machine *, uint32_t, uint32_t, const char *);
static int            ptm_detach (Machine *);
static void           ptm_reset  (Machine *);
static unsigned char  ptm_read   (Machine *, uint32_t);
static void           ptm_write  (Machine *, uint32_t, uint8_t);

Device device = {
  "MC6840",
  ptm_attach,
  ptm_detach,
  ptm_reset,
  ptm_read,
  ptm_write,
  8
};

typedef struct {
  uint16_t  latch;
  uint32_t  counter;       /* the value now */
  uint64_t  fraction;      /* the clocks of the processor not used yet */
  uint8_t   control;
} Timer;

static Timer     timers[TIMER_COUNT];
static uint64_t  last_clock;
static uint32_t  external_period = DEFAULT_PERIOD;
static uint8_t   status;           /* bits 0-2 : the timers that reached zero */
static uint8_t   msb_buffer;
static uint8_t   lsb_buffer;
static uint8_t   status_read;      /* the timeout flags are cleared by a status read then a counter access */

Device *
DeviceInit() {
  return &device;
}

static uint32_t
period_of(Timer *timer) {
  return (timer->control & CONTROL_E_CLOCK) ? 1 : external_period;
}

/* Brings the counters to the clock of the processor. */
static void
catch_up(uint64_t now) {
  uint64_t elapsed = now - last_clock;
  int      number;

  last_clock = now;
  for (number = 0; number < TIMER_COUNT; number++) {
    Timer    *timer = &timers[number];
    uint64_t  steps, cycle;

    if (timer->control & CONTROL_RESET)
      continue;
    timer->fraction += elapsed;
    steps            = timer->fraction / period_of(timer);
    timer->fraction %= period_of(timer);
    cycle            = (uint64_t) timer->latch + 1;
    if (steps > timer->counter) {                  /* zero reached, and again from the latch */
      status       |= 1 << number;
      steps        -= timer->counter + 1;
      timer->counter = timer->latch;
      steps        %= cycle;
    }
    timer->counter -= steps;
  }
}

static int
ptm_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  if (param != NULL && atoi(param) > 0)
    external_period = atoi(param);
  return 0;
}

static int
ptm_detach(Machine *machine) {
  return 0;
}

static void
ptm_reset(Machine *machine) {
  int number;

  for (number = 0; number < TIMER_COUNT; number++) {
    timers[number].control  = CONTROL_RESET;
    timers[number].latch    = 0xFFFF;
    timers[number].counter  = 0xFFFF;
    timers[number].fraction = 0;
  }
  status     = 0;
  last_clock = machine->clocks;
}

static unsigned char
ptm_read(Machine *machine, uint32_t addr) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x07;
  int      number;

  catch_up(machine->clocks);
  switch (index) {
  case 1: {                                        /* status : bit 7 is the composite interrupt flag */
    uint8_t value = status;

    for (number = 0; number < TIMER_COUNT; number++)
      if ((status & (1 << number)) && (timers[number].control & CONTROL_INT))
        value |= 0x80;
    status_read = 1;
    return value;
  }
  case 2: case 4: case 6:                          /* counter MSB, the LSB waits in the buffer */
    number = (index - 2) / 2;
    if (status_read)
      status &= ~(1 << number);
    lsb_buffer = timers[number].counter & 0xFF;
    return timers[number].counter >> 8;
  case 3: case 5: case 7:
    return lsb_buffer;
  default:
    return 0;
  }
}

static void
ptm_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x07;
  int      number;

  catch_up(machine->clocks);
  switch (index) {
  case 0:                                          /* CR1, or CR3 */
    number = (timers[1].control & 0x01) ? 0 : 2;
    timers[number].control = value;
    if (value & CONTROL_RESET) {
      timers[number].counter  = timers[number].latch;
      timers[number].fraction = 0;
    }
    break;
  case 1:                                          /* CR2 */
    timers[1].control = value;
    if (value & CONTROL_RESET) {
      timers[1].counter  = timers[1].latch;
      timers[1].fraction = 0;
    }
    break;
  case 2: case 4: case 6:
    msb_buffer = value;
    break;
  case 3: case 5: case 7:                          /* the latch, and the counter starts again from it */
    number = (index - 3) / 2;
    timers[number].latch    = (msb_buffer << 8) | value;
    timers[number].counter  = timers[number].latch;
    timers[number].fraction = 0;
    status &= ~(1 << number);
    break;
  }
}
