#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <string.h>
#include <unistd.h>
#include <assert.h>
#include <ctype.h>

#include "../../machine.h"
#include "../../sysdep.h"
#include "../../monitor.h"
#include "6800.h"

#define ADJUST_C(r)        (cpu->CC.f.C = (((r) & 0x100) != 0))      /* carry or borrow */
#define ADJUST_V(x,m,r)    (cpu->CC.f.V = ((((x)^(m)^(r)^((r)>>1))&0x80)>>7))
#define ADJUST_H(x,m,r)    (cpu->CC.f.H = (((x)^(m)^(r))&0x10)>>4)
#define ADJUST_N(r)        (cpu->CC.f.N = (((r) & 0x80) != 0))       /* bit 7 */
#define ADJUST_Z(r)        (cpu->CC.f.Z = ((uint8_t) (r) == 0))

#define ADJUST16_V(x,m,r)  (cpu->CC.f.V = ((((x)^(m)^(r)^((r)>>1))&0x80)>>7))
#define ADJUST16_N(r)      (cpu->CC.f.N = (((r) & 0x8000) != 0))     /* bit 15 */
#define ADJUST16_Z(r)      (cpu->CC.f.Z = ((uint16_t) (r) == 0))

Opcode optable[] = {
  // 00 - 0F
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x00 */
  { "NOP",  2, 1, ' ', 0, A_INH, }, /* 0x01 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x02 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x03 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x04 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x05 */
  { "TAP",  2, 1, ' ', 0, A_INH, }, /* 0x06 */
  { "TPA",  2, 1, ' ', 0, A_INH, }, /* 0x07 */
  { "INX",  2, 1, ' ', 0, A_INH, }, /* 0x08 */
  { "DEX",  2, 1, ' ', 0, A_INH, }, /* 0x09 */
  { "CLV",  2, 1, ' ', 0, A_INH, }, /* 0x0a */
  { "SEV",  2, 1, ' ', 0, A_INH, }, /* 0x0b */
  { "CLC",  2, 1, ' ', 0, A_INH, }, /* 0x0c */
  { "SEC",  2, 1, ' ', 0, A_INH, }, /* 0x0d */
  { "CLI",  2, 1, ' ', 0, A_INH, }, /* 0x0e */
  { "SEI",  2, 1, ' ', 0, A_INH, }, /* 0x0f */
  
  // 10 - 1F
  { "SBA",  2, 1, ' ', 0, A_INH, }, /* 0x10 */
  { "CBA",  2, 1, ' ', 0, A_INH, }, /* 0x11 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x12 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x13 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x14 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x15 */
  { "TAB",  2, 1, ' ', 0, A_INH, }, /* 0x16 */
  { "TBA",  2, 1, ' ', 0, A_INH, }, /* 0x17 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x18 */
  { "DAA",  2, 1, ' ', 0, A_INH, }, /* 0x19 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x1a */
  { "ABA",  2, 1, ' ', 0, A_INH, }, /* 0x1b */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x1c */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x1d */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x1e */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x1f */
  
  // 20 - 2F
  { "BRA",  4, 2, ' ', 0, A_REL, }, /* 0x20 */
  { "???",  1, 2, ' ', 0, A_ILL, }, /* 0x21 */
  { "BHI",  4, 2, ' ', 0, A_REL, }, /* 0x22 */
  { "BLS",  4, 2, ' ', 0, A_REL, }, /* 0x23 */
  { "BCC",  4, 2, ' ', 0, A_REL, }, /* 0x24 */
  { "BCS",  4, 2, ' ', 0, A_REL, }, /* 0x25 */
  { "BNE",  4, 2, ' ', 0, A_REL, }, /* 0x26 */
  { "BEQ",  4, 2, ' ', 0, A_REL, }, /* 0x27 */
  { "BVC",  4, 2, ' ', 0, A_REL, }, /* 0x28 */
  { "BVS",  4, 2, ' ', 0, A_REL, }, /* 0x29 */
  { "BPL",  4, 2, ' ', 0, A_REL, }, /* 0x2a */
  { "BMI",  4, 2, ' ', 0, A_REL, }, /* 0x2b */
  { "BGE",  4, 2, ' ', 0, A_REL, }, /* 0x2c */
  { "BLT",  4, 2, ' ', 0, A_REL, }, /* 0x2d */
  { "BGT",  4, 2, ' ', 0, A_REL, }, /* 0x2e */
  { "BLE",  4, 2, ' ', 0, A_REL, }, /* 0x2f */
  
  // 30 - 3F
  { "TSX",  4, 1, ' ', 0, A_INH, }, /* 0x30 */
  { "INS",  4, 1, ' ', 0, A_INH, }, /* 0x31 */
  { "PUL",  4, 1, 'A', 0, A_INH, }, /* 0x32 */
  { "PUL",  4, 1, 'B', 0, A_INH, }, /* 0x33 */
  { "DES",  4, 1, ' ', 0, A_INH, }, /* 0x34 */
  { "TXS",  4, 1, ' ', 0, A_INH, }, /* 0x35 */
  { "PSH",  4, 1, 'A', 0, A_INH, }, /* 0x36 */
  { "PSH",  4, 1, 'B', 0, A_INH, }, /* 0x37 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x38 */
  { "RTS",  5, 1, ' ', 0, A_INH, }, /* 0x39 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x3a */
  { "RTI", 10, 1, ' ', 0, A_INH, }, /* 0x3b */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x3c */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x3d */
  { "WAI",  9, 1, ' ', 0, A_INH, }, /* 0x3e */
  { "SWI", 12, 1, ' ', 0, A_INH, }, /* 0x3f */

  // 40 - 4F
  { "NEG",  2, 1, 'A', 0, A_ACC, }, /* 0x40 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x41 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x42 */
  { "COM",  2, 1, 'A', 0, A_ACC, }, /* 0x43 */
  { "LSR",  2, 1, 'A', 0, A_ACC, }, /* 0x44 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x45 */
  { "ROR",  2, 1, 'A', 0, A_ACC, }, /* 0x46 */
  { "ASR",  0, 1, 'A', 0, A_ACC, }, /* 0x47 */
  { "ASL",  2, 1, 'A', 0, A_ACC, }, /* 0x48 */
  { "ROL",  2, 1, 'A', 0, A_ACC, }, /* 0x49 */
  { "DEC",  2, 1, 'A', 0, A_ACC, }, /* 0x4a */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x4b */
  { "INC",  2, 1, 'A', 0, A_ACC, }, /* 0x4c */
  { "TST",  2, 1, 'A', 0, A_ACC, }, /* 0x4d */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x4e */
  { "CLR",  2, 1, 'A', 0, A_ACC, }, /* 0x4f */
  
  // 50 - 5F
  { "NEG",  2, 1, 'B', 0, A_ACC, }, /* 0x50 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x51 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x52 */
  { "COM",  2, 1, 'B', 0, A_ACC, }, /* 0x53 */
  { "LSR",  2, 1, 'B', 0, A_ACC, }, /* 0x54 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x55 */
  { "ROR",  2, 1, 'B', 0, A_ACC, }, /* 0x56 */
  { "ASR",  2, 1, 'B', 0, A_ACC, }, /* 0x57 */
  { "ASL",  2, 1, 'B', 0, A_ACC, }, /* 0x58 */
  { "ROL",  2, 1, 'B', 0, A_ACC, }, /* 0x59 */
  { "DEC",  2, 1, 'B', 0, A_ACC, }, /* 0x5a */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x5b */
  { "INC",  2, 1, 'B', 0, A_ACC, }, /* 0x5c */
  { "TST",  2, 1, 'B', 0, A_ACC, }, /* 0x5d */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x5e */
  { "CLR",  2, 1, 'B', 0, A_ACC, }, /* 0x5f */

  // 60 - 6F
  { "NEG",  7, 2, ' ', 0, A_IND, }, /* 0x60 */
  { "???",  0, 2, ' ', 0, A_ILL, }, /* 0x61 */
  { "???",  0, 2, ' ', 0, A_ILL, }, /* 0x62 */
  { "COM",  7, 2, ' ', 0, A_IND, }, /* 0x63 */
  { "LSR",  7, 2, ' ', 0, A_IND, }, /* 0x64 */
  { "???",  0, 2, ' ', 0, A_ILL, }, /* 0x65 */
  { "ROR",  7, 2, ' ', 0, A_IND, }, /* 0x66 */
  { "ASR",  7, 2, ' ', 0, A_IND, }, /* 0x67 */
  { "ASL",  7, 2, ' ', 0, A_IND, }, /* 0x68 */
  { "ROL",  7, 2, ' ', 0, A_IND, }, /* 0x69 */
  { "DEC",  7, 2, ' ', 0, A_IND, }, /* 0x6a */
  { "???",  0, 2, ' ', 0, A_ILL, }, /* 0x6b */
  { "INC",  7, 2, ' ', 0, A_IND, }, /* 0x6c */
  { "TST",  7, 2, ' ', 0, A_IND, }, /* 0x6d */
  { "JMP",  4, 2, ' ', 0, A_IND, }, /* 0x6e */
  { "CLR",  7, 2, ' ', 0, A_IND, }, /* 0x6f */
  
  // 70 - 7F
  { "NEG",  6, 3, ' ', 0, A_EXT, }, /* 0x70 */
  { "???",  6, 1, ' ', 0, A_ILL, }, /* 0x71 */
  { "???",  0, 3, ' ', 0, A_ILL, }, /* 0x72 */
  { "COM",  6, 3, ' ', 0, A_EXT, }, /* 0x73 */
  { "LSR",  6, 3, ' ', 0, A_EXT, }, /* 0x74 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x75 */
  { "ROR",  6, 3, ' ', 0, A_EXT, }, /* 0x76 */
  { "ASR",  6, 3, ' ', 0, A_EXT, }, /* 0x77 */
  { "ASL",  6, 3, ' ', 0, A_EXT, }, /* 0x78 */
  { "ROL",  6, 3, ' ', 0, A_EXT, }, /* 0x79 */
  { "DEC",  6, 3, ' ', 0, A_EXT, }, /* 0x7a */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x7b */
  { "INC",  6, 3, ' ', 0, A_EXT, }, /* 0x7c */
  { "TST",  6, 3, ' ', 0, A_EXT, }, /* 0x7d */
  { "JMP",  3, 3, ' ', 0, A_EXT, }, /* 0x7e */
  { "CLR",  6, 3, ' ', 0, A_EXT, }, /* 0x7f */

  // 80 - 8F
  { "SUB",  2, 2, 'A', 0, A_IMM, }, /* 0x80 */
  { "CMP",  2, 2, 'A', 0, A_IMM, }, /* 0x81 */
  { "SBC",  2, 2, 'A', 0, A_IMM, }, /* 0x82 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x83 */
  { "AND",  2, 2, 'A', 0, A_IMM, }, /* 0x84 */
  { "BIT",  2, 2, 'A', 0, A_IMM, }, /* 0x85 */
  { "LDA",  2, 2, 'A', 0, A_IMM, }, /* 0x86 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x87 */
  { "EOR",  2, 2, 'A', 0, A_IMM, }, /* 0x88 */
  { "ADC",  2, 2, 'A', 0, A_IMM, }, /* 0x89 */
  { "ORA",  2, 2, 'A', 0, A_IMM, }, /* 0x8a */
  { "ADD",  2, 2, 'A', 0, A_IMM, }, /* 0x8b */
  { "CPX",  2, 2, ' ', 0, A_IMM, }, /* 0x8c */
  { "BSR",  8, 2, ' ', 0, A_REL, }, /* 0x8d */
  { "LDS",  3, 3, ' ', 1, A_IMM, }, /* 0x8e */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x8f */
  
  // 90 - 9F
  { "SUB",  3, 2, 'A', 0, A_DIR, }, /* 0x90 */
  { "CMP",  3, 2, 'A', 0, A_DIR, }, /* 0x91 */
  { "SBC",  3, 1, 'A', 0, A_DIR, }, /* 0x92 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x93 */
  { "AND",  3, 2, 'A', 0, A_DIR, }, /* 0x94 */
  { "BIT",  3, 2, 'A', 0, A_DIR, }, /* 0x95 */
  { "LDA",  3, 2, 'A', 0, A_DIR, }, /* 0x96 */
  { "STA",  4, 2, 'A', 0, A_DIR, }, /* 0x97 */
  { "EOR",  3, 2, 'A', 0, A_DIR, }, /* 0x98 */
  { "ADC",  3, 2, 'A', 0, A_DIR, }, /* 0x99 */
  { "ORA",  3, 2, 'A', 0, A_DIR, }, /* 0x9a */
  { "ADD",  3, 2, 'A', 0, A_DIR, }, /* 0x9b */
  { "CPX",  3, 2, ' ', 1, A_DIR, }, /* 0x9c */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0x9d */
  { "LDS",  4, 2, ' ', 1, A_DIR, }, /* 0x9e */
  { "STS",  5, 2, ' ', 1, A_DIR, }, /* 0x9f */
  
  // A0 - AF
  { "SUB",  5, 2, 'A', 0, A_IND, }, /* 0xa0 */
  { "CMP",  5, 2, 'A', 0, A_IND, }, /* 0xa1 */
  { "SBC",  5, 2, 'A', 0, A_IND, }, /* 0xa2 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xa3 */
  { "AND",  5, 2, 'A', 0, A_IND, }, /* 0xa4 */
  { "BIT",  5, 2, 'A', 0, A_IND, }, /* 0xa5 */
  { "LDA",  5, 2, 'A', 0, A_IND, }, /* 0xa6 */
  { "STA",  6, 2, 'A', 0, A_IND, }, /* 0xa7 */
  { "EOR",  5, 2, 'A', 0, A_IND, }, /* 0xa8 */
  { "ADC",  5, 2, 'A', 0, A_IND, }, /* 0xa9 */
  { "ORA",  5, 2, 'A', 0, A_IND, }, /* 0xaa */
  { "ADD",  5, 2, 'A', 0, A_IND, }, /* 0xab */
  { "CPX",  5, 2, ' ', 0, A_IND, }, /* 0xac */
  { "JSR",  8, 2, ' ', 0, A_IND, }, /* 0xad */
  { "LDS",  4, 2, ' ', 1, A_IND, }, /* 0xae */
  { "STS",  5, 2, ' ', 1, A_IND, }, /* 0xaf */
  
  // B0 - BF
  { "SUB",  4, 3, 'A', 0, A_EXT, }, /* 0xb0 */
  { "CMP",  4, 3, 'A', 0, A_EXT, }, /* 0xb1 */
  { "SBC",  4, 3, 'A', 0, A_EXT, }, /* 0xb2 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xb3 */
  { "AND",  4, 3, 'A', 0, A_EXT, }, /* 0xb4 */
  { "BIT",  4, 3, 'A', 0, A_EXT, }, /* 0xb5 */
  { "LDA",  4, 3, 'A', 0, A_EXT, }, /* 0xb6 */
  { "STA",  5, 3, 'A', 0, A_EXT, }, /* 0xb7 */
  { "EOR",  4, 3, 'A', 0, A_EXT, }, /* 0xb8 */
  { "ADC",  4, 3, 'A', 0, A_EXT, }, /* 0xb9 */
  { "ORA",  4, 3, 'A', 0, A_EXT, }, /* 0xba */
  { "ADD",  4, 3, 'A', 0, A_EXT, }, /* 0xbb */
  { "CPX",  4, 3, ' ', 0, A_EXT, }, /* 0xbc */
  { "JSR",  9, 3, ' ', 0, A_EXT, }, /* 0xbd */
  { "LDS",  5, 3, ' ', 1, A_EXT, }, /* 0xbe */
  { "STS",  6, 3, ' ', 1, A_EXT, }, /* 0xbf */

  // C0 - CF
  { "SUB",  2, 2, 'B', 0, A_IMM, }, /* 0xc0 */
  { "CMP",  2, 2, 'B', 0, A_IMM, }, /* 0xc1 */
  { "SBC",  2, 1, 'B', 0, A_IMM, }, /* 0xc2 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xc3 */
  { "AND",  2, 2, 'B', 0, A_IMM, }, /* 0xc4 */
  { "BIT",  2, 2, 'B', 0, A_IMM, }, /* 0xc5 */
  { "LDA",  2, 2, 'B', 0, A_IMM, }, /* 0xc6 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xc7 */
  { "EOR",  2, 1, 'B', 0, A_IMM, }, /* 0xc8 */
  { "ADC",  2, 2, 'B', 0, A_IMM, }, /* 0xc9 */
  { "ORA",  2, 1, 'B', 0, A_IMM, }, /* 0xca */
  { "ADD",  2, 1, 'B', 0, A_IMM, }, /* 0xcb */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xcc */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xcd */
  { "LDX",  3, 3, ' ', 1, A_IMM, }, /* 0xce */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xcf */
  
  // D0 - DF
  { "SUB",  3, 2, 'B', 0, A_DIR, }, /* 0xd0 */
  { "CMP",  3, 2, 'B', 0, A_DIR, }, /* 0xd1 */
  { "SBC",  3, 2, 'B', 0, A_DIR, }, /* 0xd2 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xd3 */
  { "AND",  3, 2, 'B', 0, A_DIR, }, /* 0xd4 */
  { "BIT",  3, 2, 'B', 0, A_DIR, }, /* 0xd5 */
  { "LDA",  3, 2, 'B', 0, A_DIR, }, /* 0xd6 */
  { "STA",  4, 2, 'B', 0, A_DIR, }, /* 0xd7 */
  { "EOR",  3, 2, 'B', 0, A_DIR, }, /* 0xd8 */
  { "ADC",  3, 2, 'B', 0, A_DIR, }, /* 0xd9 */
  { "ORA",  3, 2, 'B', 0, A_DIR, }, /* 0xda */
  { "ADD",  3, 2, 'B', 0, A_DIR, }, /* 0xdb */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xdc */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xdd */
  { "LDX",  4, 2, ' ', 1, A_DIR, }, /* 0xde */
  { "STX",  5, 2, ' ', 1, A_DIR, }, /* 0xdf */

  // EO - EF
  { "SUB",  5, 2, 'B', 0, A_IND, }, /* 0xe0 */
  { "CMP",  5, 2, 'B', 0, A_IND, }, /* 0xe1 */
  { "SBC",  5, 2, 'B', 0, A_IND, }, /* 0xe2 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xe3 */
  { "AND",  5, 2, 'B', 0, A_IND, }, /* 0xe4 */
  { "BIT",  5, 2, 'B', 0, A_IND, }, /* 0xe5 */
  { "LDA",  5, 2, 'B', 0, A_IND, }, /* 0xe6 */
  { "STA",  6, 2, 'B', 0, A_IND, }, /* 0xe7 */
  { "EOR",  5, 2, 'B', 0, A_IND, }, /* 0xe8 */
  { "ADC",  5, 2, 'B', 0, A_IND, }, /* 0xe9 */
  { "ORA",  5, 2, 'B', 0, A_IND, }, /* 0xea */
  { "ADD",  5, 2, 'B', 0, A_IND, }, /* 0xeb */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xec */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xed */
  { "LDX",  6, 3, ' ', 1, A_IND, }, /* 0xee */
  { "STX",  7, 1, ' ', 1, A_IND, }, /* 0xef */

  // F0 - FF
  { "SUB",  4, 3, 'B', 0, A_EXT, }, /* 0xf0 */
  { "CMP",  4, 3, 'B', 0, A_EXT, }, /* 0xf1 */
  { "SBC",  4, 3, 'B', 0, A_EXT, }, /* 0xf2 */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xf3 */
  { "AND",  4, 3, 'B', 0, A_EXT, }, /* 0xf4 */
  { "BIT",  4, 3, 'B', 0, A_EXT, }, /* 0xf5 */
  { "LDA",  4, 3, 'B', 0, A_EXT, }, /* 0xf6 */
  { "STA",  5, 3, 'B', 0, A_EXT, }, /* 0xf7 */
  { "EOR",  4, 3, 'B', 0, A_EXT, }, /* 0xf8 */
  { "ADC",  4, 3, 'B', 0, A_EXT, }, /* 0xf9 */
  { "ORA",  4, 3, 'B', 0, A_EXT, }, /* 0xfa */
  { "ADD",  4, 3, 'B', 0, A_EXT, }, /* 0xfb */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xfc */
  { "???",  0, 1, ' ', 0, A_ILL, }, /* 0xfd */
  { "LDX",  5, 3, ' ', 1, A_EXT, }, /* 0xfe */
  { "STX",  6, 1, ' ', 1, A_EXT, }, /* 0xff */
};

Instruction instructiontable[] = {
  { "ABA:I",  0x1b }, { "ADCA:D", 0x99 }, { "ADCA:E", 0xb9 }, { "ADCA:M", 0x89 },
  { "ADCA:X", 0xa9 }, { "ADCB:D", 0xd9 }, { "ADCB:E", 0xf9 }, { "ADCB:M", 0xc9 },
  { "ADCB:X", 0xe9 }, { "ADDA:D", 0x9b }, { "ADDA:E", 0xbb }, { "ADDA:M", 0x8b },
  { "ADDA:X", 0xab }, { "ADDB:D", 0xdb }, { "ADDB:E", 0xfb }, { "ADDB:M", 0xcb },
  { "ADDB:X", 0xeb }, { "ANDA:D", 0x94 }, { "ANDA:E", 0xb4 }, { "ANDA:M", 0x84 },
  { "ANDA:X", 0xa4 }, { "ANDB:D", 0xd4 }, { "ANDB:E", 0xf4 }, { "ANDB:M", 0xc4 },
  { "ANDB:X", 0xe4 }, { "ASLA:I", 0x48 }, { "ASLB:I", 0x58 }, { "ASL:E",  0x78 },
  { "ASL:X",  0x68 }, { "ASRA:I", 0x47 }, { "ASRB:I", 0x57 }, { "ASR:E",  0x77 },
  { "ASR:X",  0x67 }, { "BCC:R",  0x24 }, { "BCS:R",  0x25 }, { "BEQ:R",  0x27 },
  { "BGE:R",  0x2c }, { "BGT:R",  0x2e }, { "BHI:R",  0x22 }, { "BITA:D", 0x95 },
  { "BITA:E", 0xb5 }, { "BITA:M", 0x85 }, { "BITA:X", 0xa5 }, { "BITB:D", 0xd5 },
  { "BITB:E", 0xf5 }, { "BITB:M", 0xc5 }, { "BITB:X", 0xe5 }, { "BLE:R",  0x2f },
  { "BLS:R",  0x23 }, { "BLT:R",  0x2d }, { "BMI:R",  0x2b }, { "BNE:R",  0x26 },
  { "BPL:R",  0x2a }, { "BRA:R",  0x20 }, { "BSR:R",  0x8d }, { "BVC:R",  0x28 },
  { "BVS:R",  0x29 }, { "CBA:I",  0x11 }, { "CLC:I",  0x0c }, { "CLI:I",  0x0e },
  { "CLRA:I", 0x4f }, { "CLRB:I", 0x5f }, { "CLR:E",  0x7f }, { "CLR:X",  0x6f },
  { "CLV:I",  0x0a }, { "CMPA:D", 0x91 }, { "CMPA:E", 0xb1 }, { "CMPA:M", 0x81 },
  { "CMPA:X", 0xa1 }, { "CMPB:D", 0xd1 }, { "CMPB:E", 0xf1 }, { "CMPB:M", 0xc1 },
  { "CMPB:X", 0xe1 }, { "COMA:I", 0x43 }, { "COMB:I", 0x53 }, { "COM:E",  0x73 },
  { "COM:X",  0x63 }, { "CPX:D",  0x9c }, { "CPX:E",  0xbc }, { "CPX:N",  0x8c },
  { "CPX:X",  0xac }, { "DAA:I",  0x19 }, { "DECA:I", 0x4a }, { "DECB:I", 0x5a },
  { "DEC:E",  0x7a }, { "DEC:X",  0x6a }, { "DES:I",  0x34 }, { "DEX:I",  0x09 },
  { "EORA:D", 0x98 }, { "EORA:X", 0xa8 }, { "EORB:D", 0xd8 }, { "EORB:M", 0x88 },
  { "EORB:X", 0xe8 }, { "INCA:I", 0x4c }, { "INCB:I", 0x5c }, { "INC:E",  0x7c },
  { "INC:X",  0x6c }, { "INS:I",  0x31 }, { "INX:I",  0x08 }, { "JMP:E",  0x7e },
  { "JMP:X",  0x6e }, { "JSR:I",  0xad }, { "JSR:X",  0xbd }, { "LDAA:D", 0x96 },
  { "LDAA:E", 0xb6 }, { "LDAA:M", 0x86 }, { "LDAA:X", 0xa6 }, { "LDAB:D", 0xd6 },
  { "LDAB:E", 0xf6 }, { "LDAB:M", 0xc6 }, { "LDAB:X", 0xe6 }, { "LDS:D",  0x9e },
  { "LDS:E",  0xbe }, { "LDS:N",  0x8e }, { "LDS:X",  0xae }, { "LDX:D",  0xde },
  { "LDX:E",  0xfe }, { "LDX:N",  0xce }, { "LDX:X",  0xee }, { "LSRA:I", 0x44 },
  { "LSRB:I", 0x54 }, { "LSR:E",  0x74 }, { "LSR:X",  0x40 }, { "NEGB:I", 0x50 },
  { "NEG:E",  0x70 }, { "NEG:X",  0x60 }, { "NOP:I",  0x01 }, { "ORAA:D", 0x9a },
  { "ORAA:E", 0xba }, { "ORAA:M", 0x8a }, { "ORAA:X", 0xaa }, { "ORAB:D", 0xda },
  { "ORAB:E", 0xfa }, { "ORAB:M", 0xca }, { "ORAB:X", 0xea }, { "PSHA:I", 0x36 },
  { "PSHB:I", 0x37 }, { "PULA:I", 0x32 }, { "PULB:I", 0x33 }, { "ROLA:I", 0x49 },
  { "ROLB:I", 0x59 }, { "ROL:E",  0x79 }, { "ROL:X",  0x69 }, { "RORA:I", 0x46 },
  { "RORB:I", 0x56 }, { "ROR:E",  0x76 }, { "ROR:X",  0x66 }, { "RTI:I",  0x3b },
  { "RTS:I",  0x39 }, { "SBA:I",  0x10 }, { "SBCA:D", 0x92 }, { "SBCA:E", 0xb2 },
  { "SBCA:M", 0x82 }, { "SBCA:X", 0xa2 }, { "SBCB:D", 0xd2 }, { "SBCB:E", 0xf2 },
  { "SBCB:M", 0xc2 }, { "SBCB:X", 0xe2 }, { "SEC:I",  0x0d }, { "SEI:I",  0x0f },
  { "SEV:I",  0x0b }, { "STAA:D", 0x97 }, { "STAA:E", 0xb7 }, { "STAA:X", 0xa7 },
  { "STAB:D", 0xd7 }, { "STAB:E", 0xf7 }, { "STAB:X", 0xe7 }, { "STS:D",  0x9f },
  { "STS:E",  0xbf }, { "STS:X",  0xaf }, { "STX:D",  0xdf }, { "STX:E",  0xff },
  { "STX:X",  0xef }, { "SUBA:D", 0x90 }, { "SUBA:E", 0xb0 }, { "SUBA:M", 0x80 },
  { "SUBA:X", 0xa0 }, { "SUBB:D", 0xd0 }, { "SUBB:E", 0xf0 }, { "SUBB:M", 0xc0 },
  { "SUBB:X", 0xe0 }, { "SWI:I",  0x3f }, { "TAB:I",  0x16 }, { "TAP:I",  0x06 },
  { "TBA:I",  0x17 }, { "TPA:I",  0x07 }, { "TSTA:I", 0x4d }, { "TSTB:I", 0x5d },
  { "TST:E",  0x7d }, { "TST:X",  0x6d }, { "TSX:I",  0x30 }, { "TXS:I",  0x35 },
  { "WAI:I",  0x3e }, { "",       0x00 }
};

char *reltable[] = {
       "BSR", "BRA", "BHI", "BLS", "BCC", "BCS", "BNE", "BEQ",
       "BVC", "BVS", "BPL", "BMI", "BGE", "BLT", "BGT", "BLE"
};

       Processor  *ProcessorInit();
static int         attach  (Machine *);
static int         detach  (Machine *);
static void        reset   (Machine *);
static void        irq     (Machine *);
static void        nmi     (Machine *);
static void        exec    (Machine *);
static void        assm    (Machine *, uint16_t);
static uint16_t    dasm    (Machine *, uint16_t, uint8_t);
static void        regs    (Machine *);
static uint16_t    getreg  (Machine *, const char *);
static void        setreg  (Machine *, const char *, const uint16_t);
static void        listop  (Machine *);
static void        service (Machine *);

Processor cpu6800 = {
  "6800",
  NULL,
  attach,
  detach,
  reset,
  irq,
  nmi,
  exec,   
  assm,
  dasm,
  regs,
  getreg,
  setreg,
  listop,
  service
};

Processor *
ProcessorInit() {
  return &cpu6800;
}

static int 
attach(Machine *machine) {
  CPU6800 *cpu;

  machine->cpu = calloc(1, sizeof(CPU6800));
  assert(machine->cpu != NULL);
  cpu = (CPU6800 *) machine->cpu;
  cpu->machine = machine;
  cpu->CC.u8  = 0xC0;
  return 0;
}

static int
detach(Machine *machine) {
  return 0;
}

static uint16_t
getreg(Machine *machine, const char *name) {
  CPU6800 *cpu = machine->cpu;
  if (strcasecmp(name, "PC") == 0) 
    return cpu->PC;
  else if (strcasecmp(name, "CC") == 0) 
    return cpu->CC.u8 | 0xC0;
  else if (strcasecmp(name, "SP") == 0) 
    return cpu->SP;
  else if (strcasecmp(name, "A") == 0) 
    return cpu->A;
  else if (strcasecmp(name, "X") == 0) 
    return cpu->X;
  else
    abort();
}

static void
setreg(Machine *machine, const char *name, const uint16_t value) {
  CPU6800 *cpu = machine->cpu;
  if (strcasecmp(name, "PC") == 0) 
    cpu->PC = value;
  else if (strcasecmp(name, "CC") == 0) 
    cpu->CC.u8  = value | 0xC0;
  else if (strcasecmp(name, "SP") == 0) 
    cpu->SP  = value;
  else if (strcasecmp(name, "A") == 0) 
    cpu->A = value;
  else if (strcasecmp(name, "X") == 0) 
    cpu->X = value;
}

int AssmGetEntry(char *op) {
  int i;
  
  for (i=0;i<193;i++) 
    if (strcmp(op, instructiontable[i].name) == 0) 
      return instructiontable[i].opcode;
  for (i=0;i<193;i++) 
    if (strncmp(op, instructiontable[i].name, 3) == 0) 
      return -1;
  return -2;
}

int AssmOpIsRelative(char *op) {
  int i;
  
  for (i=0;i<16;i++) 
    if (strcmp(op, reltable[i]) == 0) 
      return 1;
  return 0;
}

int AssmParse(char *cmdline, size_t cmdsize, char *op, size_t opsize, uint16_t start, uint16_t *value) {
  int iflag, hflag, cflag, nflag, rflag, sflag, xflag;
  int cmdpos;
  int i, l;
  char param[64];
    
  iflag = hflag = cflag = nflag = rflag = sflag = xflag = 0;
  strupper(cmdline);
  cmdpos = 0;
  op[0] = '\0';
  GetString(cmdline, sizeof(cmdline), &cmdpos, op);
  if (strlen(ltrim(op)) == 0) 
    return 0;
  rflag = AssmOpIsRelative(op);
  param[0] = '\0';
  GetString(cmdline, sizeof(cmdline), &cmdpos, param);
  for (i=0, l = strlen(param); i < l; i++) {
    int digit;
    int c;

    c = param[i];
    if (c == '#') {
      iflag = 1;
    } else if (c == '$') {
      i++;
      digit =  GetHexa(param, sizeof(param), &i, value);  
      if ((digit <= 0) || (digit > 4)) {
	printf("illegal hexa number %x %d\n", *value, digit);	    
	return -4;
      } else
	hflag = (digit <= 2) ? 1 : 2;
    } else if (((c == 'x') || (c == 'X')) && (((hflag > 0) || (nflag > 0)) && (cflag == 1))) {
      xflag = 1;
    } else if ((c == ',') && ((hflag > 0) || (nflag > 0))) {
      cflag = 1;
    } else if ((c == '-') && !sflag) {
      sflag = -1;
      i++;
      if (GetNumber(param, sizeof(param), &i, value) > 0) 
	nflag = (*value < 256) ? 1 : 2;
    } else if ((c == '+') && !sflag) {
      sflag = 1;
      i++;
      if (GetNumber(param, sizeof(param), &i, value) > 0) 
	nflag = (*value < 256) ? 1 : 2;
    } else if (isdigit(c)) {
      if (GetNumber(param, sizeof(param), &i, value) > 0) 
	nflag = (*value < 256) ? 1 : 2;
      else {
	printf("illegal number\n");
	return -3;
      }
    }
  }
  if (iflag && ((hflag == 1) || (nflag == 1)) && !rflag && !xflag && !cflag) {
    strcat(op, ":M");
    if (sflag < 0)
      *value = 256 - *value;
  } else if (iflag && (hflag == 2) && !nflag && !rflag && !xflag && !cflag) {
    strcat(op, ":N");    
  } else if  (!iflag && !hflag && !rflag && !cflag && !nflag && !sflag && !xflag && !sflag)
    strcat(op, ":I");    
  else if (!iflag && (hflag == 1) && !rflag && !cflag && !nflag && !sflag && !xflag)
    strcat(op, ":D");
  else if (!iflag && (hflag == 2) && !rflag && !cflag && !nflag && !sflag && !xflag)
    strcat(op, ":E");
  else if (!iflag && ((hflag == 1) || nflag) && !rflag && cflag && !sflag && xflag)
    strcat(op, ":X");
  else if (!iflag && (hflag == 2) && rflag && !cflag && !nflag && !xflag) 
    strcat(op, ":R");
  else if (!iflag && !hflag && rflag && !cflag && (nflag == 1) && !xflag) {  
    strcat(op, ":R");
    printf("value = %x\n", *value);
    *value = (sflag < 0) ? start - *value : start + *value;
    printf("start = %x, value = %x\n", start, *value);
  }
  cmdline[0] = '\0';
  return 0;
}

int AssmGen(Machine *machine, uint16_t start, char *op, uint16_t value) {
  char *colon;
  int   opcode, offset, count;

  count = 0;
  printf("op = '%s'\n", op);
  switch(opcode = AssmGetEntry(op)) {
  default:
    MMUWrite(machine, start + count++, opcode);
    break;
  case -1:
    printf("illegal addressing mode\n");
    return -1;
  case -2:
    printf("illegal opcode\n");
    return -2;
  }
  colon = strchr(op, ':');
  colon++;
  switch(*colon) {
  case 'I': // inh / acc
    break;

  case 'D': // dir   $XX
  case 'X': // ind   #$NN,X
  case 'M': // imm   #$XX
    MMUWrite(machine, start + count++, value);
    break;

  case 'N': // imm 16  #$XXXX
  case 'E': // extended  $XXXX
    MMUWrite(machine, start + count++, value/256);
    MMUWrite(machine, start + count++, value%256);
    break;

  case 'R': // rel   $XXXX
    printf("value = %x\n", value);
    if (value < start + 1) {
      offset = start + 1 - value;
      if (offset > 127) {
	printf("backward branch too far\n");
	return -7;
      } else 
	MMUWrite(machine, start + count++, 255 - offset);
    } else {
      offset = value - start - 1;
      if (offset > 127) {
	printf("forward branch too far\n");
	return -8;
      } else 
	MMUWrite(machine, start + count++, offset - 1);            
    }
    break;
  }
  return count;
}


static void
assm(Machine *machine, uint16_t start) {
  char cmdline[512]; 
  char op[32];
  uint16_t value;
  int count;
  
  cmdline[0] = '\0';
  for (;;) {
    printf("%04X: ", start);
    fflush(stdout);
    fgets(cmdline, sizeof(cmdline), stdin);
    if (feof(stdin))
      exit(0);
    if (strlen(ltrim(cmdline)) == 0)
      return;
    if (AssmParse(cmdline, sizeof(cmdline), op, sizeof(op), start, &value) != 0)
      return;
    if (strlen(ltrim(op)) == 0)
      return;
    if ((count = AssmGen(machine, start, op, value)) < 0)
      return;
    else
      start += count;
  }
}

static uint16_t
dasm(Machine *machine, uint16_t addr, uint8_t trace) {
  char tmp[12];
  CPU6800 *cpu = machine->cpu;
  uint8_t code;
  uint8_t byte1;
  uint8_t byte2;
  uint16_t offset;
  uint16_t disp;

  printf("%04X:%c ", addr, machine->breakpoints[addr] ? '*' : ' ');
  code = MMURead(machine, addr);
  switch(optable[code].adrmode) {
  case A_ILL:
    printf("%02X        %s           ", code, optable[code].name);
    break;
    
  case A_INH:
    printf("%02X        %s%c          ", code, optable[code].name, optable[code].acc);
    break;

  case A_REL:
    offset = MMURead(machine, addr + 1);
    if (offset < 127)
      disp = addr + 2 + offset;
    else
      disp = addr + 2 - (256 - offset);
    printf("%02X %02X     %s   $%04X   ", code, offset, optable[code].name, disp);
    break;

  case A_ACC:
    printf("%02X        %s%c          ", code, optable[code].name, optable[code].acc);
    break;
    
  case A_IMM:
    if (optable[code].word) {
      byte1 = MMURead(machine, addr + 1);
      byte2 = MMURead(machine, addr + 2);
      offset = byte1 * 256 + byte2;
      printf("%02X %02X %02X  %s%c  #$%04X  ", code, byte1, byte2, optable[code].name, optable[code].acc, offset);
    } else {
      offset = MMURead(machine, addr + 1);
      printf("%02X %02X     %s%c  #$%02X    ", code, offset,  optable[code].name, optable[code].acc, offset);
    }
    break;

  case A_DIR:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s%c  $%02X    ", code, offset, optable[code].name, optable[code].acc, offset);
    break;

  case A_EXT:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = byte1 * 256 + byte2;
    printf("%02X %02X %02X  %s%c  $%04X   ", code, byte1, byte2, optable[code].name, optable[code].acc, offset);
    break;

  case A_IND:
    byte1 = MMURead(machine, addr + 1);
    offset = byte1;
    printf("%02X %02X     %s%c  $%02X,X   ", code, byte1, optable[code].name, optable[code].acc, offset);
    break;
  }
  if (trace) {
    tmp[0] = (cpu->CC.u8 & 0x80) ? '*' : '-';
    tmp[1] = (cpu->CC.u8 & 0x40) ? '*' : '-';
    tmp[2] = (cpu->CC.f.H)       ? 'H' : '-';
    tmp[3] = (cpu->CC.f.I)       ? 'I' : '-';
    tmp[4] = (cpu->CC.f.N)       ? 'N' : '-';
    tmp[5] = (cpu->CC.f.Z)       ? 'Z' : '-';
    tmp[6] = (cpu->CC.f.V)       ? 'V' : '-';
    tmp[7] = (cpu->CC.f.C)       ? 'C' : '-';
    tmp[8] = '\0';
    printf("PC=%04X%c A=%02X X=%04X SP=%04X CC=%s %1d %llu", 
	   cpu->PC, 
	   machine->breakpoints[cpu->PC] ? '*' : ' ',
	   cpu->A,
	   cpu->X,
	   cpu->SP,
	   tmp,
	   machine->ticks,
	   (unsigned long long) machine->clocks
	   );
  }
  printf("\n");
  return optable[code].bytes;
}

static void
regs(Machine *machine) {
  char tmp[12];
  CPU6800 *cpu = machine->cpu;
  
  tmp[0] = (cpu->CC.u8 & 0x80) ? '*' : '-';
  tmp[1] = (cpu->CC.u8 & 0x40) ? '*' : '-';
  tmp[2] = (cpu->CC.f.H)       ? 'H' : '-';
  tmp[3] = (cpu->CC.f.I)       ? 'I' : '-';
  tmp[4] = (cpu->CC.f.N)       ? 'N' : '-';
  tmp[5] = (cpu->CC.f.Z)       ? 'Z' : '-';
  tmp[6] = (cpu->CC.f.V)       ? 'V' : '-';
  tmp[7] = (cpu->CC.f.C)       ? 'C' : '-';
  tmp[8] = '\0';
  printf(" PC   A  X    SP   **HINZVC\n");
  printf("%04X%c %02X %04X %04X %s %d %llu\n", 
	 cpu->PC, 
	 machine->breakpoints[cpu->PC] ? '*' : ' ',
	 cpu->A,
	 cpu->X,
	 cpu->SP,
	 tmp,
	 machine->ticks,
	 (unsigned long long) machine->clocks
	 );
}

//---------- tools ----------------------
//---------------------------------------

static inline void do_clock(Machine *machine) {
  machine->ticks++;
}

static inline uint8_t  do_readbyte(Machine *machine, uint16_t addr) {
  uint8_t r;
  
  do_clock(machine);
  r = MMURead(machine, addr);
  return r;
}

static inline void do_writebyte(Machine *machine, uint16_t addr, uint8_t v) {
  do_clock(machine);
  MMUWrite(machine, addr, v);
}

static inline uint16_t do_readword(Machine *machine, uint16_t addr) {
  return do_readbyte(machine, addr) * 256 + do_readbyte(machine, addr + 1);
}

static inline void do_writeword(Machine *machine, uint16_t addr, uint16_t v) {
  do_writebyte(machine, addr++, v/256);
  do_writebyte(machine, addr, v%256);
}

static inline uint8_t do_pull_byte(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  return do_readbyte(machine, ++cpu->SP);
}

static inline uint16_t do_pull_word(Machine *machine) {
  uint16_t high, low;

  high = do_pull_byte(machine);       /* two statements : the order matters */
  low  = do_pull_byte(machine);
  return high * 256 + low;
}

static inline void do_push_byte(Machine *machine, uint8_t r) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  do_writebyte(machine, cpu->SP--, r);
}

static inline void do_push_word(Machine *machine, uint16_t r) {
  do_push_byte(machine, r%256);
  do_push_byte(machine, r/256);
}

static inline uint16_t lea_immediat(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;
  uint16_t r;

  r = cpu->PC++;  
  return r;
}

static inline uint16_t lea_immediat16(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;
  uint16_t r;

  r = cpu->PC;  
  cpu->PC += 2;
  return r;
}

static inline uint16_t lea_extended(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;
  uint16_t addr;

  addr = do_readword(machine, cpu->PC);
  cpu->PC += 2;
  return addr;
}

static inline uint16_t lea_direct(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;
  
  return  do_readbyte(machine, cpu->PC++);
}

static inline uint16_t lea_indexed(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  return do_readbyte(machine, cpu->PC++) + cpu->X;
}

static inline uint16_t load_vector(Machine *machine, uint16_t vector) {
  return do_readword(machine, vector);
}

static inline void do_reset(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  cpu->A  = 0;  
  cpu->B  = 0;  
  cpu->X  = 0;  
  cpu->SP = 0;
  cpu->CC.u8 =  0xc0;
  cpu->PC = load_vector(machine, 0xfffe);
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
}

static inline void do_nmi(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  machine->pending &= ~I_NMI;
  if (machine->pending & I_WAI) {
    machine->pending &= I_WAI; 
    do_push_word(machine, cpu->PC);
    do_push_word(machine, cpu->X);
    do_push_byte(machine, cpu->A);
    do_push_byte(machine, cpu->B);
    do_push_byte(machine, cpu->CC.u8);
  }
  cpu->CC.f.I = 1;
  cpu->PC = load_vector(machine, 0xfffc);
}

static inline void do_swi(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  do_push_word(machine, cpu->PC);
  do_push_word(machine, cpu->X);
  do_push_byte(machine, cpu->A);
  do_push_byte(machine, cpu->B);
  do_push_byte(machine, cpu->CC.u8);
  cpu->CC.f.I = 1;
  cpu->PC = load_vector(machine, 0xfffa);
}

static inline void do_irq(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  machine->pending &= ~I_IRQ;
  if (machine->pending & I_WAI) {
    machine->pending &= I_WAI; 
    do_push_word(machine, cpu->PC);
    do_push_word(machine, cpu->X);
    do_push_byte(machine, cpu->A);
    do_push_byte(machine, cpu->B);
    do_push_byte(machine, cpu->CC.u8);
  }
  cpu->CC.f.I = 1;
  cpu->PC = load_vector(machine, 0xfff8);
}

static inline void do_wai(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;

  do_push_word(machine, cpu->PC);
  do_push_word(machine, cpu->X);
  do_push_byte(machine, cpu->A);
  do_push_byte(machine, cpu->B);
  do_push_byte(machine, cpu->CC.u8);
  machine->pending |= I_WAI; 
}

//---------------------------------------
//---------------------------------------
// opcodes

static inline void op_nop(CPU6800 *cpu) {
}

static inline void op_tap(CPU6800 *cpu) {
  cpu->CC.u8 = cpu->A | 0xc0;
}

static inline void op_tpa(CPU6800 *cpu) {
  cpu->A = cpu->CC.u8 | 0xC0;
}

static inline void op_inx(CPU6800 *cpu) {
  cpu->X++;
  ADJUST16_Z(cpu->X);
} 

static inline void op_dex(CPU6800 *cpu) {
  cpu->X--;
  ADJUST16_Z(cpu->X);
} 

static inline void op_clv(CPU6800 *cpu) {
  cpu->CC.f.V = 0;
}

static inline void op_sev(CPU6800 *cpu) {
  cpu->CC.f.V = 1;
}

static inline void op_clc(CPU6800 *cpu) {
  cpu->CC.f.C = 0;
}

static inline void op_sec(CPU6800 *cpu) {
  cpu->CC.f.C = 1;
}

static inline void op_cli(CPU6800 *cpu) {
  cpu->CC.f.I = 0;
}

static inline void op_sei(CPU6800 *cpu) {
  cpu->CC.f.I = 1;
}

static inline void op_sba(CPU6800 *cpu) {
  uint16_t r;
  
  r = cpu->A - cpu->B;
  ADJUST_N(r);
  ADJUST_Z(r);
  ADJUST_V(cpu->A, cpu->B, r);
  ADJUST_C(r);
  cpu->A = (uint8_t) r;
}

static inline void op_cba(CPU6800 *cpu) {
  uint16_t r;

  r = cpu->A - cpu->B;
  ADJUST_N(r);
  ADJUST_Z(r);
  ADJUST_V(cpu->A, cpu->B, r);
  ADJUST_C(r);
} 

static inline void op_tab(CPU6800 *cpu) {
  uint16_t r;

  r = cpu->B = cpu->A;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = 0;
}

static inline void op_tba(CPU6800 *cpu) {
  cpu->A = cpu->B;
  ADJUST_N(cpu->A);
  ADJUST_Z(cpu->A);
  cpu->CC.f.V = 0;
}

static inline void op_daa(CPU6800 *cpu) {
  uint8_t  high, low, correction;

  high = cpu->A >> 4;
  low  = cpu->A & 0x0F;
  correction = 0;
  if (cpu->CC.f.H || low > 9)
    correction |= 0x06;
  if (cpu->CC.f.C || high > 9 || (high == 9 && low > 9)) {
    correction |= 0x60;
    cpu->CC.f.C = 1;                   /* DAA never clears the carry */
  }
  cpu->A += correction;
  ADJUST_N(cpu->A);
  ADJUST_Z(cpu->A);
}

static inline void op_aba(CPU6800 *cpu) {
  uint16_t r;

  r = cpu->A + cpu->B;
  ADJUST_N(r);
  ADJUST_Z(r);
  ADJUST_H(cpu->A, cpu->B, r);
  ADJUST_V(cpu->A, cpu->B, r);
  ADJUST_C(r);
  cpu->A = r;
} 

static inline void op_bra(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (int8_t) m;
}

static inline void op_bhi(CPU6800 *cpu, uint8_t m) {
  cpu->PC += ((cpu->CC.f.Z == 0) && (cpu->CC.f.C == 0)) ? (int8_t) m : 0;
}

static inline void op_bls(CPU6800 *cpu, uint8_t m) {
  cpu->PC += ((cpu->CC.f.Z == 1) || (cpu->CC.f.C == 1)) ? (int8_t) m : 0;
}

static inline void op_bcc(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.C == 0) ? (int8_t) m : 0;
}

static inline void op_bcs(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.C == 1) ? (int8_t) m : 0;
}

static inline void op_bne(CPU6800 *cpu, uint8_t m) {
  cpu->PC += !cpu->CC.f.Z ? (int8_t) m : 0;
}

static inline void op_beq(CPU6800 *cpu, uint8_t m) {
  cpu->PC += cpu->CC.f.Z  ? (int8_t) m : 0;
}

static inline void op_bvc(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.V == 0) ? (int8_t) m : 0;
}

static inline void op_bvs(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.V == 1) ? (int8_t) m : 0;
}

static inline void op_bpl(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.N == 0) ? (int8_t) m : 0;
}

static inline void op_bmi(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.N == 1) ? (int8_t) m : 0;
}

static inline void op_bge(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (((cpu->CC.f.N == 1) && (cpu->CC.f.V == 1)) || 
	      ((cpu->CC.f.N == 0) && (cpu->CC.f.V == 0))) ? (int8_t) m : 0;
}

static inline void op_blt(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (((cpu->CC.f.N == 1) && (cpu->CC.f.V == 0)) || 
	      ((cpu->CC.f.N == 0) && (cpu->CC.f.V == 1))) ? (int8_t) m : 0;
}

static inline void op_bgt(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (!cpu->CC.f.Z && cpu->CC.f.N == cpu->CC.f.V) ? (int8_t) m : 0;
}

static inline void op_ble(CPU6800 *cpu, uint8_t m) {
  cpu->PC += (cpu->CC.f.Z || cpu->CC.f.N != cpu->CC.f.V) ? (int8_t) m : 0;
}

static inline void op_tsx(CPU6800 *cpu) {
  cpu->X = cpu->SP + 1;
}

static inline void op_ins(CPU6800 *cpu) {
  cpu->SP++;
} 

static inline uint8_t op_pul(CPU6800 *cpu) {
  return do_pull_byte(cpu->machine);
}

static inline void op_des(CPU6800 *cpu) {
  cpu->SP--;
} 

static inline void op_txs(CPU6800 *cpu) {
  cpu->SP = cpu->X - 1;
}

static inline void op_psh(CPU6800 *cpu, uint8_t r) {
  do_push_byte(cpu->machine, r);
}

static inline void op_rts(CPU6800 *cpu) {
  cpu->PC = do_pull_word(cpu->machine);
}

static inline void op_rti(CPU6800 *cpu) {
  cpu->CC.u8  = do_pull_byte(cpu->machine);  
  cpu->B      = do_pull_byte(cpu->machine);
  cpu->A      = do_pull_byte(cpu->machine);
  cpu->X      = do_pull_word(cpu->machine);
  cpu->PC     = do_pull_word(cpu->machine);
}

static inline void op_wai(CPU6800 *cpu) {
  do_wai(cpu->machine);
}

static inline void op_swi(CPU6800 *cpu) {
  do_swi(cpu->machine);
}

static inline uint8_t op_neg(CPU6800 *cpu, uint8_t x) {
  uint8_t r;

  r = 0 - x;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = (r == 0x80);
  cpu->CC.f.C = (r != 0);
  return r;
}

static inline uint8_t op_com(CPU6800 *cpu, uint8_t x) {
  uint16_t r;
  
  r = 0xFF - x;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = 0;
  cpu->CC.f.C = 1;
  return r;
}

static inline uint8_t op_lsr(CPU6800 *cpu, uint8_t x) {
  uint16_t r;
    
  cpu->CC.f.C = x & 1;
  r = x >> 1;
  cpu->CC.f.N = 0;  
  ADJUST_Z(r);
  cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;  
  return r;
}

static inline uint8_t op_ror(CPU6800 *cpu, uint8_t x) {
  uint16_t r;

  r = (x >> 1) | ((cpu->CC.f.C) ? 0x80 : 0x00);
  cpu->CC.f.C = x & 1;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;  
  return (uint16_t) r;
}

static inline uint8_t op_asr(CPU6800 *cpu, uint8_t x) {
  uint16_t r;

  r = (x >> 1) | (x & 0x80);
  cpu->CC.f.C = x & 1;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;  
  return (uint8_t) r;
}

static inline uint8_t op_asl(CPU6800 *cpu, uint8_t x) {
  uint16_t r;
  
  r = x << 1;
  cpu->CC.f.C = (x & 0x80) ? 1 : 0;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;  
  return (uint8_t) r;
}

static inline uint8_t op_rol(CPU6800 *cpu, uint8_t x) {
  uint16_t r;

  r = (x << 1) | cpu->CC.f.C;       /* the old carry enters bit 0 */
  cpu->CC.f.C = (x & 0x80) ? 1 : 0;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = cpu->CC.f.N ^ cpu->CC.f.C;  
  return (uint8_t) r;
}

static inline uint8_t op_dec(CPU6800 *cpu, uint8_t x) {
  uint8_t r;

  r = x - 1;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = (x == 0x80);           /* the carry does not change */
  return r;
}

static inline uint8_t op_inc(CPU6800 *cpu, uint8_t x) {
  uint8_t r;

  r = x + 1;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = (x == 0x7F);           /* the carry does not change */
  return r;
}

static inline void op_tst(CPU6800 *cpu, uint8_t x) {
  uint16_t r;

  r = x - 0;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = 0;
  cpu->CC.f.C = 0;
} 

static inline uint8_t op_clr(CPU6800 *cpu) {
  cpu->CC.f.N = 0;  
  cpu->CC.f.Z = 1;
  cpu->CC.f.V = 0;
  cpu->CC.f.C = 0;
  return 0;
} 

static inline void op_jmp(CPU6800 *cpu, uint16_t addr) {
  cpu->PC = addr;
}

static inline void op_jsr(CPU6800 *cpu, uint16_t addr) {
  do_push_word(cpu->machine, cpu->PC);
  cpu->PC = addr;
}

static inline uint8_t op_sub(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x - m;
  ADJUST_N(r);
  ADJUST_Z(r); 
  ADJUST_V(x, m, r);
  ADJUST_C(r);
  return (uint8_t) r;
}

static inline void op_cmp(CPU6800 *cpu, uint8_t x, uint8_t m) { 
  uint16_t r;

  r = (int16_t) x - (int16_t) m;
  ADJUST_N(r);
  ADJUST_Z(r); 
  ADJUST_V(x,m,r);
  ADJUST_C(r);
} 

static inline uint8_t op_sbc(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x - m - cpu->CC.f.C;
  ADJUST_N(r);
  ADJUST_Z(r); 
  ADJUST_V(x, m, r);
  ADJUST_C(r);
  return (uint8_t) r;
}

static inline uint8_t op_and(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x & m;
  ADJUST_N(r);
  ADJUST_Z(r); 
  cpu->CC.f.V = 0;
  return (uint8_t) r;
}

static inline void op_bit(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x & m;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = 0;
}

static inline uint8_t op_eor(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x ^ m;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = 0;
  return (uint8_t) r;
} 

static inline uint8_t op_adc(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x + m + cpu->CC.f.C;
  ADJUST_N(r);
  ADJUST_Z(r); 
  ADJUST_H(x, m, r);
  ADJUST_V(x, m, r);
  ADJUST_C(r);
  return (uint8_t) r;
} 

static inline uint8_t op_ora(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;

  r = x | m;
  ADJUST_N(r);
  ADJUST_Z(r);
  cpu->CC.f.V = 0;
  return (uint8_t) r;
} 

static inline uint8_t op_add(CPU6800 *cpu, uint8_t x, uint8_t m) {
  uint16_t r;
  
  r = x + m;
  ADJUST_N(r);
  ADJUST_Z(r);
  ADJUST_H(x, m, r);
  ADJUST_V(x, m, r);
  ADJUST_C(r);
  return (uint8_t) r;
} 

static inline void op_cpx(CPU6800 *cpu, uint16_t m) {
  uint8_t xh, mh, r;

  /* 6800 : Z is for the 16 bits, N and V come from the high bytes only,
     the carry does not change */
  xh = cpu->X >> 8;
  mh = m >> 8;
  r  = xh - mh;
  cpu->CC.f.Z = (cpu->X == m);
  cpu->CC.f.N = ((r & 0x80) != 0);
  cpu->CC.f.V = ((((xh ^ mh) & (xh ^ r)) & 0x80) != 0);
}

static inline void op_bsr(CPU6800 *cpu, uint8_t m) { 
  do_push_word(cpu->machine, cpu->PC);
  cpu->PC += (int8_t) m;
} 

static inline uint8_t op_lda(CPU6800 *cpu, uint8_t m) {
  ADJUST_N(m);
  ADJUST_Z(m); 
  cpu->CC.f.V = 0;
  return m;
}

static inline uint16_t op_ldx(CPU6800 *cpu, uint16_t w) {
  ADJUST16_N(w);
  ADJUST16_Z(w);
  cpu->CC.f.V = 0;
  return w;
}

static inline uint16_t op_lds(CPU6800 *cpu, uint16_t w) {
  ADJUST16_N(w);
  ADJUST16_Z(w);
  cpu->CC.f.V = 0;
  return w;
}

static inline void op_sta(CPU6800 *cpu, uint16_t addr, uint8_t a) {
  do_writebyte(cpu->machine, addr, a);
  ADJUST_N(a);
  ADJUST_Z(a);
  cpu->CC.f.V = 0;
}
  
static inline void op_stx(CPU6800 *cpu, uint16_t addr) {
  do_writeword(cpu->machine, addr, cpu->X);
  ADJUST16_N(cpu->X);
  ADJUST16_Z(cpu->X);
  cpu->CC.f.V = 0;
}

static inline void op_sts(CPU6800 *cpu, uint16_t addr) {
  do_writeword(cpu->machine, addr, cpu->SP);
  ADJUST16_N(cpu->SP);
  ADJUST16_Z(cpu->SP);
  cpu->CC.f.V = 0;
}

//---------------------------------------
//---------------------------------------

static void
exec(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;  
  uint16_t addr;
  uint8_t  op;
  
  machine->clocks += machine->ticks;
  machine->ticks = 0;
  if (machine->pending & I_NMI) 
    do_nmi(machine);
  if (machine->pending & I_SERVICE) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }
  if (!(cpu->CC.f.I) && (machine->pending & I_IRQ)) 
    do_irq(machine);
  if (machine->pending & I_WAI)
    return;
  op = do_readbyte(machine, cpu->PC++);
  machine->opcode_stats[op]++;
  machine->opcode_count++;
  switch (op) {
    // 00-0F
  case 0x01: // NOP
    op_nop(cpu);
    break;
    
  case 0x06: // TAP
    op_tap(cpu);
    break;
    
  case 0x07: // TPA
    op_tpa(cpu);
    break;

  case 0x08: // INX
    op_inx(cpu);
    break;
    
  case 0x09: // DEX
    op_dex(cpu);    
    break;

  case 0x0A: // CLV
    op_clv(cpu);
    break;
    
  case 0x0B: // SEV
    op_sev(cpu);
    break;

  case 0x0C: // CLC
    op_clc(cpu);
    break;
    
  case 0x0D: // SEC
    op_sec(cpu);
    break;
    
  case 0x0E: // CLI
    op_cli(cpu);
    break;
    
  case 0x0F: // SEI
    op_sei(cpu);    
    break;

    
    // 10-1F
  case 0x10: // SBA
    op_sba(cpu);    
    break;
    
  case 0x11: // CBA         
    op_cba(cpu);    
    break;
    
  case 0x16: // TAB         
    op_tab(cpu);    
    break;

  case 0x17: // TBA         
    op_tba(cpu);    
    break;

  case 0x19: // DAA         
    op_daa(cpu);    
    break;

  case 0x1B: // ABA         
    op_aba(cpu);    
    break;


    // 20-2F 
  case 0x20: // BRA         
    op_bra(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x22: // BHI         
    op_bhi(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x23: // BLS         
    op_bls(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x24: // BCC         
    op_bcc(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x25: // BCS         
    op_bcs(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x26: // BNE         
    op_bne(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x27: // BEQ         
    op_beq(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x28: // BVC         
    op_bvc(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x29: // BVS         
    op_bvs(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x2A: // BPL         
    op_bpl(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x2B: // BMI         
    op_bmi(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x2C: // BGE         
    op_bge(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x2D: // BLT         
    op_blt(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x2E: // BGT         
    op_bgt(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x2F: // BLE             
    op_ble(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;


    // 30-3F 
  case 0x30: // TSX         
    op_tsx(cpu);
    break;

  case 0x31: // INS         
    op_ins(cpu);
    break;

  case 0x32: // PUL A       
    cpu->A = op_pul(cpu);
    break;

  case 0x33: // PUL B       
    cpu->B = op_pul(cpu);
    break;

  case 0x34: // DES         
    op_des(cpu);
    break;

  case 0x35: // TXS         
    op_txs(cpu);
    break;

  case 0x36: // PSH A       
    op_psh(cpu, cpu->A);
    break;

  case 0x37: // PSH B       
    op_psh(cpu, cpu->B);
    break;

  case 0x39: // RTS         
    op_rts(cpu);
    break;

  case 0x3B: // RTI         
    op_rti(cpu);
    break;

  case 0x3E: // WAI         
    op_wai(cpu);
    break;

  case 0x3F: // SWI             
    op_swi(cpu);
    break;

    // 40-4F 
  case 0x40: // NEG A       
    cpu->A = op_neg(cpu, cpu->A);
    break;

  case 0x43: // COM A       
    cpu->A = op_com(cpu, cpu->A);
    break;

  case 0x44: // LSR A       
    cpu->A = op_lsr(cpu, cpu->A);
    break;

  case 0x46: // ROR A       
    cpu->A = op_ror(cpu, cpu->A);
    break;

  case 0x47: // ASR A       
    cpu->A = op_asr(cpu, cpu->A);
    break;

  case 0x48: // ASL A       
    cpu->A = op_asl(cpu, cpu->A);
    break;

  case 0x49: // ROL A       
    cpu->A = op_rol(cpu, cpu->A);
    break;

  case 0x4A: // DEC A       
    cpu->A = op_dec(cpu, cpu->A);
    break;

  case 0x4C: // INC A       
    cpu->A = op_inc(cpu, cpu->A);
    break;

  case 0x4D: // TST A       
    op_tst(cpu, cpu->A);
    break;

  case 0x4F: // CLR A           
    cpu->A = op_clr(cpu);
    break;


    // 50-5F 
  case 0x50: // NEG B       
    cpu->B = op_neg(cpu, cpu->B);
    break;

  case 0x53: // COM B       
    cpu->B = op_com(cpu, cpu->B);
    break;

  case 0x54: // LSR B
    cpu->B = op_lsr(cpu, cpu->B);
    break;

  case 0x56: // ROR B       
    cpu->B = op_ror(cpu, cpu->B);
    break;

  case 0x57: // ASR B       
    cpu->B = op_asr(cpu, cpu->B);
    break;

  case 0x58: // ASL B       
    cpu->B = op_asl(cpu, cpu->B);
    break;

  case 0x59: // ROL B       
    cpu->B = op_rol(cpu, cpu->B);
    break;

  case 0x5A: // DEC B       
    cpu->B = op_dec(cpu, cpu->B);
    break;

  case 0x5C: // INC B       
    cpu->B = op_inc(cpu, cpu->B);
    break;

  case 0x5D: // TST B       
    op_tst(cpu, cpu->B);
    break;

  case 0x5F: // CLR B           
    cpu->B = op_clr(cpu);
    break;

    // 60-6F 
  case 0x60: // NEG IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_neg(cpu, do_readbyte(machine, addr)));
    break;

  case 0x63: // COM IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_com(cpu, do_readbyte(machine, addr)));
    break;

  case 0x64: // LSR IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_lsr(cpu, do_readbyte(machine, addr)));
    break;

  case 0x66: // ROR IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_ror(cpu, do_readbyte(machine, addr)));
    break;

  case 0x67: // ASR IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_asr(cpu, do_readbyte(machine, addr)));
    break;

  case 0x68: // ASL IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_asl(cpu, do_readbyte(machine, addr)));
    break;

  case 0x69: // ROL IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_rol(cpu, do_readbyte(machine, addr)));
    break;

  case 0x6A: // DEC IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_dec(cpu, do_readbyte(machine, addr)));
    break;

  case 0x6C: // INC IND     
    addr = lea_indexed(machine);
    do_writebyte(machine, addr, op_inc(cpu, do_readbyte(machine, addr)));
    break;

  case 0x6D: // TST IND     
    op_tst(cpu, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0x6E: // JMP IND     
    op_jmp(cpu, lea_indexed(machine));
    break;
    
  case 0x6F: // CLR IND         
    do_writebyte(machine, lea_indexed(machine), op_clr(cpu));
    break;

    
    // 70-7F 
  case 0x70: // NEG EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_neg(cpu, do_readbyte(machine, addr)));
    break;

  case 0x73: // COM EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_com(cpu, do_readbyte(machine, addr)));
    break;

  case 0x74: // LSR EST     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_lsr(cpu, do_readbyte(machine, addr)));
    break;

  case 0x76: // ROR EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_ror(cpu, do_readbyte(machine, addr)));
    break;

  case 0x77: // ASR EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_asr(cpu, do_readbyte(machine, addr)));
    break;

  case 0x78: // ASL EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_asl(cpu, do_readbyte(machine, addr)));
    break;

  case 0x79: // ROL EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_rol(cpu, do_readbyte(machine, addr)));
    break;

  case 0x7A: // DEC EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_dec(cpu, do_readbyte(machine, addr)));
    break;

  case 0x7C: // INC EXT     
    addr = lea_extended(machine);
    do_writebyte(machine, addr, op_inc(cpu, do_readbyte(machine, addr)));
    break;

  case 0x7D: // TST EXT     
    op_tst(cpu, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0x7E: // JMP EXT     
    op_jmp(cpu, lea_extended(machine));
    break;
    
  case 0x7F: // CLR EXT         
    do_writebyte(machine, lea_extended(machine), op_clr(cpu));
    break;


    // 80-8F 
  case 0x80: // SUB IMM A   
    cpu->A = op_sub(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x81: // CMP IMM A   
    op_cmp(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x82: // SBC IMM A   
    cpu->A = op_sbc(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x84: // AND IMM A   
    cpu->A = op_and(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x85: // BIT IMM A   
    op_bit(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x86: // LDA IMM A   
    cpu->A = op_lda(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x88: // EOR IMM A   
    cpu->A = op_eor(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x89: // ADC IMM A   
    cpu->A = op_adc(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x8A: // ORA IMM A   
    cpu->A = op_ora(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x8B: // ADD IMM A   
    cpu->A = op_add(cpu, cpu->A, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x8C: // CPX IMM    
    op_cpx(cpu, do_readword(machine, lea_immediat16(machine)));
    break;

  case 0x8D: // BSR REL     
    op_bsr(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0x8E: // LDS IMM    
    cpu->SP = op_lds(cpu, do_readword(machine, lea_immediat16(machine)));
    break;

    
    // 90-9F
  case 0x90: // SUB DIR A
    cpu->A = op_sub(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x91: // CMP DIR A
    op_cmp(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x92: // SBC DIR A
    cpu->A = op_sbc(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x94: // AND DIR A
    cpu->A = op_and(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x95: // BIT DIR A
    op_bit(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x96: // LDA DIR A
    cpu->A = op_lda(cpu, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x97: // STA DIR A
    op_sta(cpu, lea_direct(machine), cpu->A);
    break;

  case 0x98: // EOR DIR A
    cpu->A = op_eor(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x99: // ADC DIR A
    cpu->A = op_adc(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0x9A: // ORA DIR A
    cpu->A = op_ora(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;
    
  case 0x9B: // ADD DIR A
    cpu->A = op_add(cpu, cpu->A, do_readbyte(machine, lea_direct(machine)));
    break;
    
  case 0x9C: // CPX DIR
    op_cpx(cpu, do_readword(machine, lea_direct(machine)));
    break;

  case 0x9E: // LDS DIR
    cpu->SP = op_lds(cpu, do_readword(machine, lea_direct(machine)));
    break;

  case 0x9F: // STS DIR
    op_sts(cpu, lea_direct(machine));
    break;


    // A0-AF
  case 0xA0: // SUB IND A
    cpu->A = op_sub(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA1: // CMP IND A
    op_cmp(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA2: // SBC IND A
    cpu->A = op_sbc(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA4: // AND IND A
    cpu->A = op_and(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA5: // BIT IND A
    op_bit(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA6: // LDA IND A
    cpu->A = op_lda(cpu, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA7: // STA IND A
    op_sta(cpu, lea_indexed(machine), cpu->A);
    break;

  case 0xA8: // EOR IND A
    cpu->A = op_eor(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xA9: // ADC IND A
    cpu->A = op_adc(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xAA: // ORA IND A
    cpu->A = op_ora(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;
    
  case 0xAB: // ADD IND A
    cpu->A = op_add(cpu, cpu->A, do_readbyte(machine, lea_indexed(machine)));
    break;
    
  case 0xAC: // CPX IND
    op_cpx(cpu, do_readword(machine, lea_indexed(machine)));
    break;

  case 0xAD: // JSR IND
    op_jsr(cpu, lea_indexed(machine));
    break;

  case 0xAE: // LDS IND
    cpu->SP = op_lds(cpu, do_readword(machine, lea_indexed(machine)));
    break;

  case 0xAF: // STS IND
    op_sts(cpu, lea_indexed(machine));
    break;


    // B0-BF
  case 0xB0: // SUB EXT A
    cpu->A = op_sub(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB1: // CMP EXT A
    op_cmp(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB2: // SBC EXT A
    cpu->A = op_sbc(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB4: // AND EXT A
    cpu->A = op_and(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB5: // BIT EXT A
    op_bit(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB6: // LDA EXT A
    cpu->A = op_lda(cpu, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB7: // STA EXT A
    op_sta(cpu, lea_extended(machine), cpu->A);
    break;

  case 0xB8: // EOR EXT A
    cpu->A = op_eor(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xB9: // ADC EXT A
    cpu->A = op_adc(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xBA: // ORA EXT A
    cpu->A = op_ora(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;
    
  case 0xBB: // ADD EXT A
    cpu->A = op_add(cpu, cpu->A, do_readbyte(machine, lea_extended(machine)));
    break;
    
  case 0xBC: // CPX EXT
    op_cpx(cpu, do_readword(machine, lea_extended(machine)));
    break;

  case 0xBD: // JSR EXT
    op_jsr(cpu, lea_extended(machine));
    break;

  case 0xBE: // LDS EXT
    cpu->SP = op_lds(cpu, do_readword(machine, lea_extended(machine)));
    break;

  case 0xBF: // STS EXT
    op_sts(cpu, lea_extended(machine));
    break;


    // C0-CF
  case 0xC0: // SUB IMM B   
    cpu->B = op_sub(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC1: // CMP IMM B   
    op_cmp(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC2: // SBC IMM B   
    cpu->B = op_sbc(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC4: // AND IMM B   
    cpu->B = op_and(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC5: // BIT IMM B   
    op_bit(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC6: // LDA IMM B   
    cpu->B = op_lda(cpu, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC8: // EOR IMM B   
    cpu->B = op_eor(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xC9: // ADC IMM B   
    cpu->B = op_adc(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xCA: // ORA IMM B   
    cpu->B = op_ora(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xCB: // ADD IMM B   
    cpu->B = op_add(cpu, cpu->B, do_readbyte(machine, lea_immediat(machine)));
    break;

  case 0xCE: // LDX IMM     
    cpu->X = op_ldx(cpu, do_readword(machine, lea_immediat16(machine)));
    break;


    // D0-DF
  case 0xD0: // SUB DIR B
    cpu->B = op_sub(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD1: // CMP DIR B
    op_cmp(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD2: // SBC DIR B
    cpu->B = op_sbc(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD4: // AND DIR B
    cpu->B = op_and(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD5: // BIT DIR B
    op_bit(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD6: // LDA DIR B
    cpu->B = op_lda(cpu, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD7: // STA DIR B
    op_sta(cpu, lea_direct(machine), cpu->B);
    break;

  case 0xD8: // EOR DIR B
    cpu->B = op_eor(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xD9: // ADC DIR B
    cpu->B = op_adc(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;

  case 0xDA: // ORA DIR B
    cpu->B = op_ora(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;
    
  case 0xDB: // ADD DIR B
    cpu->B = op_add(cpu, cpu->B, do_readbyte(machine, lea_direct(machine)));
    break;
    
  case 0xDE: // LDX DIR
    cpu->X = op_ldx(cpu, do_readword(machine, lea_direct(machine)));
    break;

  case 0xDF: // LDX DIR
    op_stx(cpu, lea_direct(machine));
    break;

    // E0-EF
  case 0xE0: // SUB IND B
    cpu->B = op_sub(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE1: // CMP IND B
    op_cmp(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE2: // SBC IND B
    cpu->B = op_sbc(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE4: // AND IND B
    cpu->B = op_and(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE5: // BIT IND B
    op_bit(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE6: // LDA IND B
    cpu->B = op_lda(cpu, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE7: // STA IND B
    op_sta(cpu, lea_indexed(machine), cpu->B);
    break;

  case 0xE8: // EOR IND B
    cpu->B = op_eor(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xE9: // ADC IND A
    cpu->B = op_adc(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;

  case 0xEA: // ORA IND B
    cpu->B = op_ora(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;
    
  case 0xEB: // ADD IND B
    cpu->B = op_add(cpu, cpu->B, do_readbyte(machine, lea_indexed(machine)));
    break;
    
  case 0xEE: // LDS IND
    cpu->X = op_ldx(cpu, do_readword(machine, lea_indexed(machine)));
    break;

  case 0xEF: // STS IND
    op_stx(cpu, lea_indexed(machine));
    break;

    
    // F0-BF
  case 0xF0: // SUB EXT B
    cpu->B = op_sub(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF1: // CMP EXT B
    op_cmp(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF2: // SBC EXT B
    cpu->B = op_sbc(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF4: // AND EXT B
    cpu->B = op_and(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF5: // BIT EXT B
    op_bit(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF6: // LDA EXT B
    cpu->B = op_lda(cpu, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF7: // STA EXT B
    op_sta(cpu, lea_extended(machine), cpu->B);
    break;

  case 0xF8: // EOR EXT B
    cpu->B = op_eor(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xF9: // ADC EXT B
    cpu->B = op_adc(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;

  case 0xFA: // ORA EXT B
    cpu->B = op_ora(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;
    
  case 0xFB: // ADD EXT B
    cpu->B = op_add(cpu, cpu->B, do_readbyte(machine, lea_extended(machine)));
    break;
    
  case 0xFE: // LDX EXT
    cpu->X = op_ldx(cpu, do_readword(machine, lea_extended(machine)));
    break;

  case 0xFF: // STS EXT
    op_stx(cpu, lea_extended(machine));
    break;

  default: // illegal
    machine->break_flag = 1;
    break;
  }
}

static void
listop(Machine *machine) {
  int i;
  
  printf("OP NAME   COUNT\n"); 
  for (i = 0; i < 256; i++) {
    if (machine->opcode_stats[i] > 0) {
      double opcount, totopcount;
      totopcount =(double) machine->opcode_count;
      opcount =(double) machine->opcode_stats[i];	  
      printf("%02X  %-3s %10lld %5.2f\n", 
	     i,
	     optable[i].name,
	     machine->opcode_stats[i],
	     opcount * (double) 100 / totopcount);
    }
  }
}  

void service(Machine *machine) {
  machine->pending |= I_SERVICE;
}

void irq(Machine *machine) {
  CPU6800 *cpu = (CPU6800 *) machine->cpu;
  
  if (!(cpu->CC.f.I)) 
    machine->pending |= I_IRQ;
}

void nmi(Machine *machine) {
  machine->pending |= I_NMI;
}

void reset(Machine *machine) {
  do_reset(machine);
}

