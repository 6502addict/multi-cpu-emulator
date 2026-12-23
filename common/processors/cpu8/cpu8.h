/*
 * cpu8.h : the cpu8 (8 bit accumulator, 12 bit address, 16 bit instructions)
 */
#ifndef CPU8_H
#define CPU8_H

#include <stdint.h>

#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04

typedef struct s_cpu8 {
  uint8_t   A;                       /* accumulator                           */
  uint8_t   C;                       /* carry, 0 or 1                         */
  uint16_t  PC;                      /* 12 bits, advances by 2                */
  uint8_t   halted;                  /* HLT executed                          */
} CPU8;

#endif
