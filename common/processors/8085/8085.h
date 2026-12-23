#ifndef CPU_8085_H
#define CPU_8085_H

/*
 * Intel 8085 processor plugin.
 *
 * The 8085 is an 8080 with two more instructions (RIM, SIM), five interrupt
 * inputs (TRAP, RST 7.5, RST 6.5, RST 5.5, INTR) and two serial pins
 * (SID, SOD).  The registers of the 8080 are the first member of CPU8085, so
 * every part of the 8080 code that uses a CPU8080 pointer also works here.
 */

#include "../8080/8080.h"

/*
 * Interrupt lines, as bits of machine->pending (see machine.h).
 *
 *   I_IRQ    = INTR    (vector RST 7, 0038H, as in the 8080 plugin)
 *   I_NMI    = TRAP    (vector 0024H, not maskable)
 *   I_RST75  = RST 7.5 (vector 003CH, edge latch, reset by SIM bit 4)
 *   I_RST65  = RST 6.5 (vector 0034H)
 *   I_RST55  = RST 5.5 (vector 002CH)
 *
 * A device raises RST 5.5, 6.5 or 7.5 with:   machine->pending |= I_RST75;
 * The bit is cleared when the interrupt is accepted.
 */
#define I_RST55        0x08
#define I_RST65        0x10
#define I_RST75        0x20

/* Interrupt vectors */
#define VECTOR_TRAP    0x0024
#define VECTOR_RST55   0x002C
#define VECTOR_RST65   0x0034
#define VECTOR_RST75   0x003C
#define VECTOR_INTR    0x0038

/* Bits of the accumulator after RIM */
#define RIM_SID        0x80
#define RIM_I75        0x40
#define RIM_I65        0x20
#define RIM_I55        0x10
#define RIM_IE         0x08
#define RIM_M75        0x04
#define RIM_M65        0x02
#define RIM_M55        0x01

/* Bits of the accumulator before SIM */
#define SIM_SOD        0x80
#define SIM_SOE        0x40
#define SIM_R75        0x10
#define SIM_MSE        0x08
#define SIM_M75        0x04
#define SIM_M65        0x02
#define SIM_M55        0x01

typedef struct s_cpu8085 {
  CPU8080  core;            /* must stay the first member */
  uint8_t  sid;             /* Serial Input Data pin, set by a device */
  uint8_t  sod;             /* Serial Output Data latch, set by SIM, read by a device */
  uint8_t  mask55;          /* 1 = RST 5.5 masked */
  uint8_t  mask65;          /* 1 = RST 6.5 masked */
  uint8_t  mask75;          /* 1 = RST 7.5 masked */
  uint8_t  ei_delay;        /* EI executed : interrupts are enabled after the next instruction */
  uint8_t  trap_ie_valid;   /* a TRAP was accepted and no RIM has read IE since */
  uint8_t  trap_ie_value;   /* the value of IE before that TRAP */
} CPU8085;

extern Instruction instructiontable8085[];

#endif /* CPU_8085_H */
