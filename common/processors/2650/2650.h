/*
 * 2650.h : Signetics 2650A processor core for em
 *
 * Reference : Signetics 2650 Microprocessor User Manual (and the PIPBUG
 *             application memo M20, April 1979).
 */
#ifndef SIGNETICS_2650_H
#define SIGNETICS_2650_H

#include <stdint.h>

#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04

/* Program status upper (PSU) */
#define PSU_S          0x80          /* sense input, read only              */
#define PSU_F          0x40          /* flag output                         */
#define PSU_II         0x20          /* interrupt inhibit                   */
#define PSU_SP         0x07          /* return address stack pointer        */
#define PSU_MASK       0x67          /* the stored bits                     */

/* Program status lower (PSL) */
#define PSL_CC         0xC0          /* condition code, CC1 = bit 7, CC0 = bit 6 */
#define PSL_IDC        0x20          /* inter-digit carry                   */
#define PSL_RS         0x10          /* register bank select                */
#define PSL_WC         0x08          /* with carry                          */
#define PSL_OVF        0x04          /* overflow                            */
#define PSL_COM        0x02          /* logical compare                     */
#define PSL_C          0x01          /* carry / borrow                      */

/* Instruction kinds for the extended / non extended I/O callbacks */
#define IO_DATA        0             /* REDD / WRTD                         */
#define IO_CONTROL     1             /* REDC / WRTC                         */
#define IO_EXTENDED    2             /* REDE / WRTE, with a device address  */

typedef struct s_cpu2650 {
  uint8_t   r0;                      /* register zero                       */
  uint8_t   rb[2][3];                /* R1-R3 of the bank 0 and of the bank 1 */
  uint16_t  iar;                     /* instruction address register, 15 bits */
  uint16_t  ras[8];                  /* return address stack                */
  uint8_t   psu;                     /* F, II and SP (S is a pin)           */
  uint8_t   psl;
  uint8_t   halted;
  uint8_t   sense;                   /* the sense pin, when no callback is installed */
  uint8_t   intreq;                  /* the interrupt request line (level)  */
  uint8_t   vector;                  /* the vector, when no callback is installed */
  uint64_t  cycles;                  /* elapsed clock periods (3 per machine cycle) */
  uint64_t  wake;                    /* time of the next tick callback, 0 = none */
  uint32_t  warned[8];               /* undefined opcodes already reported  */
  const struct s_pins2650 *pins;
} CPU2650;

/*
 * The pins that leave the chip.  A device (a teletype bit banged by FLAG and
 * SENSE, as PIPBUG does) installs its callbacks with cpu2650_pins().  Every
 * callback may be NULL.  Time is counted in CLOCK PERIODS of the 2650
 * (one machine cycle = 3 clock periods), so a device can follow the bit timing
 * of a program that generates its serial line by software.
 */
typedef struct s_pins2650 {
  int      (*sense)(Machine *);                                   /* the SENSE input                */
  void     (*flag)(Machine *, int level);                         /* FLAG changed                   */
  uint8_t  (*io_read)(Machine *, int kind, uint8_t address);      /* REDD, REDC, REDE               */
  void     (*io_write)(Machine *, int kind, uint8_t address, uint8_t value);   /* WRTD, WRTC, WRTE  */
  uint8_t  (*vector)(Machine *);                                  /* the byte put on the bus by an interrupt acknowledge */
  void     (*tick)(Machine *, uint64_t now);                      /* the time set by cpu2650_wake() has come */
} Pins2650;

void      cpu2650_pins   (Machine *machine, const Pins2650 *pins);
uint64_t  cpu2650_cycles (Machine *machine);
void      cpu2650_wake   (Machine *machine, uint64_t when);

#endif
