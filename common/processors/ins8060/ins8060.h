/*
 * ins8060.h : National Semiconductor INS8060 (SC/MP II) core for em
 *
 * Reference : SC/MP Programming and Assembler Manual (pub. 4200094B) and
 *             SC/MP Technical Description (pub. 4200079A).
 */
#ifndef INS8060_H
#define INS8060_H

#include <stdint.h>

#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04

/* Status register */
#define SR_F0          0x01          /* flag outputs                        */
#define SR_F1          0x02
#define SR_F2          0x04
#define SR_IE          0x08          /* interrupt enable                    */
#define SR_SA          0x10          /* sense A input  (read only)          */
#define SR_SB          0x20          /* sense B input  (read only)          */
#define SR_OV          0x40          /* overflow                            */
#define SR_CY          0x80          /* carry / link                        */

typedef struct s_cpuins8060 {
  uint8_t   A;                       /* accumulator                         */
  uint8_t   E;                       /* extension register                  */
  uint8_t   SR;                      /* stored bits (SA and SB are inputs)  */
  uint16_t  P[4];                    /* P0 = program counter, P1..P3        */
  uint8_t   halted;                  /* HALT executed                       */
  uint8_t   ie_hold;                 /* IE just set : no interrupt until the next instruction ends */
  uint8_t   sa, sb, sin;             /* input pins, when no callback is installed */
  uint64_t  cycles;                  /* elapsed microcycles                 */
  uint64_t  wake;                    /* time of the next tick callback, 0 = none */
  const struct s_ins8060pins *pins;
} CPUINS8060;

/*
 * The pins that leave the chip.  A device (a teletype bit banged by F0 and SB
 * for instance) installs its callbacks with ins8060_pins().  Every callback may
 * be NULL, then the level stored by setreg("SA" | "SB" | "SIN") is used.
 * ins8060_cycles() gives the time in microcycles, so a device can follow the
 * bit timing of a program that generates its serial line by software.
 */
typedef struct s_ins8060pins {
  int   (*sense_a)(Machine *);
  int   (*sense_b)(Machine *);
  int   (*sin)(Machine *);
  void  (*flags)(Machine *, uint8_t flags);       /* F0-F2 changed (CAS)    */
  void  (*sout)(Machine *, int bit);              /* SOUT driven (SIO)      */
  void  (*tick)(Machine *, uint64_t now);         /* the time set by ins8060_wake() has come */
} Ins8060Pins;

void      ins8060_pins   (Machine *machine, const Ins8060Pins *pins);
uint64_t  ins8060_cycles (Machine *machine);

/* Ask for one tick() call at the first instruction boundary at or after the
   microcycle 'when' (0 cancels).  The call may ask for the next one. */
void      ins8060_wake   (Machine *machine, uint64_t when);

#endif
