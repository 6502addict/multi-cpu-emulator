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

#include "../../machine.h"
#include "../../monitor.h"
#include "../../sysdep.h"
#include "65c02.h"

Opcode optable[] = {
  // 00 - 0F
  { "BRK", 7, 1, A_IMP, }, /* 0x00 */
  { "ORA", 6, 2, A_IDX, }, /* 0x01 */
  { "NOP", 2, 2, A_IMM, }, /* 0x02 */
  { "NOP", 1, 1, A_IMP, }, /* 0x03 */
  { "TSB", 5, 2, A_ZPE, }, /* 0x04 */
  { "ORA", 3, 2, A_ZPE, }, /* 0x05 */
  { "ASL", 5, 2, A_ZPE, }, /* 0x06 */
#ifdef C65_BITOPS
  { "RMB0", 5, 2, A_ZPE, }, /* 0x07 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x07 */
#endif
  { "PHP", 3, 1, A_IMP, }, /* 0x08 */
  { "ORA", 2, 2, A_IMM, }, /* 0x09 */
  { "ASL", 2, 1, A_ACC, }, /* 0x0a */
  { "NOP", 1, 1, A_IMP, }, /* 0x0b */
  { "TSB", 6, 3, A_ABS, }, /* 0x0c */
  { "ORA", 4, 3, A_ABS, }, /* 0x0d */
  { "ASL", 6, 3, A_ABS, }, /* 0x0e */
#ifdef C65_BITOPS
  { "BBR0", 5, 3, A_ZPR, }, /* 0x0f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x0f */
#endif
  // 10 - 1F
  { "BPL", 2, 2, A_REL, }, /* 0x10 */
  { "ORA", 5, 2, A_IDY, }, /* 0x11 */
  { "ORA", 5, 2, A_ZPI, }, /* 0x12 */
  { "NOP", 1, 1, A_IMP, }, /* 0x13 */
  { "TRB", 5, 2, A_ZPE, }, /* 0x14 */
  { "ORA", 4, 2, A_ZPX, }, /* 0x15 */
  { "ASL", 6, 2, A_ZPX, }, /* 0x16 */
#ifdef C65_BITOPS
  { "RMB1", 5, 2, A_ZPE, }, /* 0x17 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x17 */
#endif
  { "CLC", 2, 1, A_IMP, }, /* 0x18 */
  { "ORA", 4, 3, A_ABY, }, /* 0x19 */
  { "INC", 2, 1, A_ACC, }, /* 0x1a */
  { "NOP", 1, 1, A_IMP, }, /* 0x1b */
  { "TRB", 6, 3, A_ABS, }, /* 0x1c */
  { "ORA", 4, 3, A_ABX, }, /* 0x1d */
  { "ASL", 6, 3, A_ABX, }, /* 0x1e */
#ifdef C65_BITOPS
  { "BBR1", 5, 3, A_ZPR, }, /* 0x1f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x1f */
#endif
  // 20 - 2F
  { "JSR", 6, 3, A_ABS, }, /* 0x20 */
  { "AND", 6, 2, A_IDX, }, /* 0x21 */
  { "NOP", 2, 2, A_IMM, }, /* 0x22 */
  { "NOP", 1, 1, A_IMP, }, /* 0x23 */
  { "BIT", 3, 2, A_ZPE, }, /* 0x24 */
  { "AND", 3, 2, A_ZPE, }, /* 0x25 */
  { "ROL", 5, 2, A_ZPE, }, /* 0x26 */
#ifdef C65_BITOPS
  { "RMB2", 5, 2, A_ZPE, }, /* 0x27 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x27 */
#endif
  { "PLP", 4, 1, A_IMP, }, /* 0x28 */
  { "AND", 2, 2, A_IMM, }, /* 0x29 */
  { "ROL", 2, 1, A_ACC, }, /* 0x2a */
  { "NOP", 1, 1, A_IMP, }, /* 0x2b */
  { "BIT", 4, 3, A_ABS, }, /* 0x2c */
  { "AND", 4, 3, A_ABS, }, /* 0x2d */
  { "ROL", 6, 3, A_ABS, }, /* 0x2e */
#ifdef C65_BITOPS
  { "BBR2", 5, 3, A_ZPR, }, /* 0x2f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x2f */
#endif
  // 30 - 3F
  { "BMI", 2, 2, A_REL, }, /* 0x30 */
  { "AND", 5, 2, A_IDY, }, /* 0x31 */
  { "AND", 5, 2, A_ZPI, }, /* 0x32 */
  { "NOP", 1, 1, A_IMP, }, /* 0x33 */
  { "BIT", 4, 2, A_ZPX, }, /* 0x34 */
  { "AND", 4, 2, A_ZPX, }, /* 0x35 */
  { "ROL", 6, 2, A_ZPX, }, /* 0x36 */
#ifdef C65_BITOPS
  { "RMB3", 5, 2, A_ZPE, }, /* 0x37 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x37 */
#endif
  { "SEC", 2, 1, A_IMP, }, /* 0x38 */
  { "AND", 4, 3, A_ABY, }, /* 0x39 */
  { "DEC", 2, 1, A_ACC, }, /* 0x3a */
  { "NOP", 1, 1, A_IMP, }, /* 0x3b */
  { "BIT", 4, 3, A_ABX, }, /* 0x3c */
  { "AND", 4, 3, A_ABX, }, /* 0x3d */
  { "ROL", 6, 3, A_ABX, }, /* 0x3e */
#ifdef C65_BITOPS
  { "BBR3", 5, 3, A_ZPR, }, /* 0x3f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x3f */
#endif
  // 40 - 4F
  { "RTI", 6, 1, A_IMP, }, /* 0x40 */
  { "EOR", 6, 2, A_IDX, }, /* 0x41 */
  { "NOP", 2, 2, A_IMM, }, /* 0x42 */
  { "NOP", 1, 1, A_IMP, }, /* 0x43 */
  { "NOP", 3, 2, A_ZPE, }, /* 0x44 */
  { "EOR", 3, 2, A_ZPE, }, /* 0x45 */
  { "LSR", 5, 2, A_ZPE, }, /* 0x46 */
#ifdef C65_BITOPS
  { "RMB4", 5, 2, A_ZPE, }, /* 0x47 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x47 */
#endif
  { "PHA", 3, 1, A_IMP, }, /* 0x48 */
  { "EOR", 2, 2, A_IMM, }, /* 0x49 */
  { "LSR", 2, 1, A_ACC, }, /* 0x4a */
  { "NOP", 1, 1, A_IMP, }, /* 0x4b */
  { "JMP", 3, 3, A_ABS, }, /* 0x4c */
  { "EOR", 4, 3, A_ABS, }, /* 0x4d */
  { "LSR", 6, 3, A_ABS, }, /* 0x4e */
#ifdef C65_BITOPS
  { "BBR4", 5, 3, A_ZPR, }, /* 0x4f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x4f */
#endif
  // 50 - 5F
  { "BVC", 2, 2, A_REL, }, /* 0x50 */
  { "EOR", 5, 2, A_IDY, }, /* 0x51 */
  { "EOR", 5, 2, A_ZPI, }, /* 0x52 */
  { "NOP", 1, 1, A_IMP, }, /* 0x53 */
  { "NOP", 4, 2, A_ZPX, }, /* 0x54 */
  { "EOR", 4, 2, A_ZPX, }, /* 0x55 */
  { "LSR", 6, 2, A_ZPX, }, /* 0x56 */
#ifdef C65_BITOPS
  { "RMB5", 5, 2, A_ZPE, }, /* 0x57 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x57 */
#endif
  { "CLI", 2, 1, A_IMP, }, /* 0x58 */
  { "EOR", 4, 3, A_ABY, }, /* 0x59 */
  { "PHY", 3, 1, A_IMP, }, /* 0x5a */
  { "NOP", 1, 1, A_IMP, }, /* 0x5b */
  { "NOP", 8, 3, A_ABS, }, /* 0x5c */
  { "EOR", 4, 3, A_ABX, }, /* 0x5d */
  { "LSR", 6, 3, A_ABX, }, /* 0x5e */
#ifdef C65_BITOPS
  { "BBR5", 5, 3, A_ZPR, }, /* 0x5f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x5f */
#endif
  // 60 - 6F
  { "RTS", 6, 1, A_IMP, }, /* 0x60 */
  { "ADC", 6, 2, A_IDX, }, /* 0x61 */
  { "NOP", 2, 2, A_IMM, }, /* 0x62 */
  { "NOP", 1, 1, A_IMP, }, /* 0x63 */
  { "STZ", 3, 2, A_ZPE, }, /* 0x64 */
  { "ADC", 3, 2, A_ZPE, }, /* 0x65 */
  { "ROR", 5, 2, A_ZPE, }, /* 0x66 */
#ifdef C65_BITOPS
  { "RMB6", 5, 2, A_ZPE, }, /* 0x67 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x67 */
#endif
  { "PLA", 4, 1, A_IMP, }, /* 0x68 */
  { "ADC", 2, 2, A_IMM, }, /* 0x69 */
  { "ROR", 2, 1, A_ACC, }, /* 0x6a */
  { "NOP", 1, 1, A_IMP, }, /* 0x6b */
  { "JMP", 6, 3, A_IND, }, /* 0x6c */
  { "ADC", 4, 3, A_ABS, }, /* 0x6d */
  { "ROR", 6, 3, A_ABS, }, /* 0x6e */
#ifdef C65_BITOPS
  { "BBR6", 5, 3, A_ZPR, }, /* 0x6f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x6f */
#endif
  // 70 - 7F
  { "BVS", 2, 2, A_REL, }, /* 0x70 */
  { "ADC", 5, 2, A_IDY, }, /* 0x71 */
  { "ADC", 5, 2, A_ZPI, }, /* 0x72 */
  { "NOP", 1, 1, A_IMP, }, /* 0x73 */
  { "STZ", 4, 2, A_ZPX, }, /* 0x74 */
  { "ADC", 4, 2, A_ZPX, }, /* 0x75 */
  { "ROR", 6, 2, A_ZPX, }, /* 0x76 */
#ifdef C65_BITOPS
  { "RMB7", 5, 2, A_ZPE, }, /* 0x77 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x77 */
#endif
  { "SEI", 2, 1, A_IMP, }, /* 0x78 */
  { "ADC", 4, 3, A_ABY, }, /* 0x79 */
  { "PLY", 4, 1, A_IMP, }, /* 0x7a */
  { "NOP", 1, 1, A_IMP, }, /* 0x7b */
  { "JMP", 6, 3, A_AIX, }, /* 0x7c */
  { "ADC", 4, 3, A_ABX, }, /* 0x7d */
  { "ROR", 6, 3, A_ABX, }, /* 0x7e */
#ifdef C65_BITOPS
  { "BBR7", 5, 3, A_ZPR, }, /* 0x7f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x7f */
#endif
  // 80 - 8F
  { "BRA", 3, 2, A_REL, }, /* 0x80 */
  { "STA", 6, 2, A_IDX, }, /* 0x81 */
  { "NOP", 2, 2, A_IMM, }, /* 0x82 */
  { "NOP", 1, 1, A_IMP, }, /* 0x83 */
  { "STY", 3, 2, A_ZPE, }, /* 0x84 */
  { "STA", 3, 2, A_ZPE, }, /* 0x85 */
  { "STX", 3, 2, A_ZPE, }, /* 0x86 */
#ifdef C65_BITOPS
  { "SMB0", 5, 2, A_ZPE, }, /* 0x87 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x87 */
#endif
  { "DEY", 2, 1, A_IMP, }, /* 0x88 */
  { "BIT", 2, 2, A_IMM, }, /* 0x89 */
  { "TXA", 2, 1, A_IMP, }, /* 0x8a */
  { "NOP", 1, 1, A_IMP, }, /* 0x8b */
  { "STY", 4, 3, A_ABS, }, /* 0x8c */
  { "STA", 4, 3, A_ABS, }, /* 0x8d */
  { "STX", 4, 3, A_ABS, }, /* 0x8e */
#ifdef C65_BITOPS
  { "BBS0", 5, 3, A_ZPR, }, /* 0x8f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x8f */
#endif
  // 90 - 9F
  { "BCC", 2, 2, A_REL, }, /* 0x90 */
  { "STA", 6, 2, A_IDY, }, /* 0x91 */
  { "STA", 5, 2, A_ZPI, }, /* 0x92 */
  { "NOP", 1, 1, A_IMP, }, /* 0x93 */
  { "STY", 4, 2, A_ZPX, }, /* 0x94 */
  { "STA", 4, 2, A_ZPX, }, /* 0x95 */
  { "STX", 4, 2, A_ZPY, }, /* 0x96 */
#ifdef C65_BITOPS
  { "SMB1", 5, 2, A_ZPE, }, /* 0x97 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x97 */
#endif
  { "TYA", 2, 1, A_IMP, }, /* 0x98 */
  { "STA", 5, 3, A_ABY, }, /* 0x99 */
  { "TXS", 2, 1, A_IMP, }, /* 0x9a */
  { "NOP", 1, 1, A_IMP, }, /* 0x9b */
  { "STZ", 4, 3, A_ABS, }, /* 0x9c */
  { "STA", 5, 3, A_ABX, }, /* 0x9d */
  { "STZ", 5, 3, A_ABX, }, /* 0x9e */
#ifdef C65_BITOPS
  { "BBS1", 5, 3, A_ZPR, }, /* 0x9f */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0x9f */
#endif
  // A0 - AF
  { "LDY", 2, 2, A_IMM, }, /* 0xa0 */
  { "LDA", 6, 2, A_IDX, }, /* 0xa1 */
  { "LDX", 2, 2, A_IMM, }, /* 0xa2 */
  { "NOP", 1, 1, A_IMP, }, /* 0xa3 */
  { "LDY", 3, 2, A_ZPE, }, /* 0xa4 */
  { "LDA", 3, 2, A_ZPE, }, /* 0xa5 */
  { "LDX", 3, 2, A_ZPE, }, /* 0xa6 */
#ifdef C65_BITOPS
  { "SMB2", 5, 2, A_ZPE, }, /* 0xa7 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xa7 */
#endif
  { "TAY", 2, 1, A_IMP, }, /* 0xa8 */
  { "LDA", 2, 2, A_IMM, }, /* 0xa9 */
  { "TAX", 2, 1, A_IMP, }, /* 0xaa */
  { "NOP", 1, 1, A_IMP, }, /* 0xab */
  { "LDY", 4, 3, A_ABS, }, /* 0xac */
  { "LDA", 4, 3, A_ABS, }, /* 0xad */
  { "LDX", 4, 3, A_ABS, }, /* 0xae */
#ifdef C65_BITOPS
  { "BBS2", 5, 3, A_ZPR, }, /* 0xaf */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xaf */
#endif
  // B0 - BF
  { "BCS", 2, 2, A_REL, }, /* 0xb0 */
  { "LDA", 5, 2, A_IDY, }, /* 0xb1 */
  { "LDA", 5, 2, A_ZPI, }, /* 0xb2 */
  { "NOP", 1, 1, A_IMP, }, /* 0xb3 */
  { "LDY", 4, 2, A_ZPX, }, /* 0xb4 */
  { "LDA", 4, 2, A_ZPX, }, /* 0xb5 */
  { "LDX", 4, 2, A_ZPY, }, /* 0xb6 */
#ifdef C65_BITOPS
  { "SMB3", 5, 2, A_ZPE, }, /* 0xb7 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xb7 */
#endif
  { "CLV", 2, 1, A_IMP, }, /* 0xb8 */
  { "LDA", 4, 3, A_ABY, }, /* 0xb9 */
  { "TSX", 2, 1, A_IMP, }, /* 0xba */
  { "NOP", 1, 1, A_IMP, }, /* 0xbb */
  { "LDY", 4, 3, A_ABX, }, /* 0xbc */
  { "LDA", 4, 3, A_ABX, }, /* 0xbd */
  { "LDX", 4, 3, A_ABY, }, /* 0xbe */
#ifdef C65_BITOPS
  { "BBS3", 5, 3, A_ZPR, }, /* 0xbf */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xbf */
#endif
  // C0 - CF
  { "CPY", 2, 2, A_IMM, }, /* 0xc0 */
  { "CMP", 6, 2, A_IDX, }, /* 0xc1 */
  { "NOP", 2, 2, A_IMM, }, /* 0xc2 */
  { "NOP", 1, 1, A_IMP, }, /* 0xc3 */
  { "CPY", 3, 2, A_ZPE, }, /* 0xc4 */
  { "CMP", 3, 2, A_ZPE, }, /* 0xc5 */
  { "DEC", 5, 2, A_ZPE, }, /* 0xc6 */
#ifdef C65_BITOPS
  { "SMB4", 5, 2, A_ZPE, }, /* 0xc7 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xc7 */
#endif
  { "INY", 2, 1, A_IMP, }, /* 0xc8 */
  { "CMP", 2, 2, A_IMM, }, /* 0xc9 */
  { "DEX", 2, 1, A_IMP, }, /* 0xca */
#ifdef C65_WAITSTOP
  { "WAI", 3, 1, A_IMP, }, /* 0xcb */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xcb */
#endif
  { "CPY", 4, 3, A_ABS, }, /* 0xcc */
  { "CMP", 4, 3, A_ABS, }, /* 0xcd */
  { "DEC", 6, 3, A_ABS, }, /* 0xce */
#ifdef C65_BITOPS
  { "BBS4", 5, 3, A_ZPR, }, /* 0xcf */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xcf */
#endif
  // D0 - DF
  { "BNE", 2, 2, A_REL, }, /* 0xd0 */
  { "CMP", 5, 2, A_IDY, }, /* 0xd1 */
  { "CMP", 5, 2, A_ZPI, }, /* 0xd2 */
  { "NOP", 1, 1, A_IMP, }, /* 0xd3 */
  { "NOP", 4, 2, A_ZPX, }, /* 0xd4 */
  { "CMP", 4, 2, A_ZPX, }, /* 0xd5 */
  { "DEC", 6, 2, A_ZPX, }, /* 0xd6 */
#ifdef C65_BITOPS
  { "SMB5", 5, 2, A_ZPE, }, /* 0xd7 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xd7 */
#endif
  { "CLD", 2, 1, A_IMP, }, /* 0xd8 */
  { "CMP", 4, 3, A_ABY, }, /* 0xd9 */
  { "PHX", 3, 1, A_IMP, }, /* 0xda */
#ifdef C65_WAITSTOP
  { "STP", 3, 1, A_IMP, }, /* 0xdb */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xdb */
#endif
  { "NOP", 4, 3, A_ABS, }, /* 0xdc */
  { "CMP", 4, 3, A_ABX, }, /* 0xdd */
  { "DEC", 7, 3, A_ABX, }, /* 0xde */
#ifdef C65_BITOPS
  { "BBS5", 5, 3, A_ZPR, }, /* 0xdf */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xdf */
#endif
  // E0 - EF
  { "CPX", 2, 2, A_IMM, }, /* 0xe0 */
  { "SBC", 6, 2, A_IDX, }, /* 0xe1 */
  { "NOP", 2, 2, A_IMM, }, /* 0xe2 */
  { "NOP", 1, 1, A_IMP, }, /* 0xe3 */
  { "CPX", 3, 2, A_ZPE, }, /* 0xe4 */
  { "SBC", 3, 2, A_ZPE, }, /* 0xe5 */
  { "INC", 5, 2, A_ZPE, }, /* 0xe6 */
#ifdef C65_BITOPS
  { "SMB6", 5, 2, A_ZPE, }, /* 0xe7 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xe7 */
#endif
  { "INX", 2, 1, A_IMP, }, /* 0xe8 */
  { "SBC", 2, 2, A_IMM, }, /* 0xe9 */
  { "NOP", 2, 1, A_IMP, }, /* 0xea */
  { "NOP", 1, 1, A_IMP, }, /* 0xeb */
  { "CPX", 4, 3, A_ABS, }, /* 0xec */
  { "SBC", 4, 3, A_ABS, }, /* 0xed */
  { "INC", 6, 3, A_ABS, }, /* 0xee */
#ifdef C65_BITOPS
  { "BBS6", 5, 3, A_ZPR, }, /* 0xef */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xef */
#endif
  // F0 - FF
  { "BEQ", 2, 2, A_REL, }, /* 0xf0 */
  { "SBC", 5, 2, A_IDY, }, /* 0xf1 */
  { "SBC", 5, 2, A_ZPI, }, /* 0xf2 */
  { "NOP", 1, 1, A_IMP, }, /* 0xf3 */
  { "NOP", 4, 2, A_ZPX, }, /* 0xf4 */
  { "SBC", 4, 2, A_ZPX, }, /* 0xf5 */
  { "INC", 6, 2, A_ZPX, }, /* 0xf6 */
#ifdef C65_BITOPS
  { "SMB7", 5, 2, A_ZPE, }, /* 0xf7 */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xf7 */
#endif
  { "SED", 2, 1, A_IMP, }, /* 0xf8 */
  { "SBC", 4, 3, A_ABY, }, /* 0xf9 */
  { "PLX", 4, 1, A_IMP, }, /* 0xfa */
  { "NOP", 1, 1, A_IMP, }, /* 0xfb */
  { "NOP", 4, 3, A_ABS, }, /* 0xfc */
  { "SBC", 4, 3, A_ABX, }, /* 0xfd */
  { "INC", 7, 3, A_ABX, }, /* 0xfe */
#ifdef C65_BITOPS
  { "BBS7", 5, 3, A_ZPR, }, /* 0xff */
#else
  { "NOP", 1, 1, A_IMP, }, /* 0xff */
#endif
};

Instruction instructiontable[] = {
  { "ADC:A",  0x6d }, { "ADC:AX", 0x7d }, { "ADC:AY", 0x79 }, { "ADC:I",  0x69 }, 
  { "ADC:IX", 0x61 }, { "ADC:IY", 0x71 }, { "ADC:Z",  0x65 }, { "ADC:ZX", 0x75 },
  { "AND:A",  0x2d }, { "AND:AX", 0x3d }, { "AND:AY", 0x39 }, { "AND:I",  0x29 },
  { "AND:IX", 0x21 }, { "AND:IY", 0x31 }, { "AND:Z",  0x25 }, { "AND:ZX", 0x35 }, 
  { "ASL:A",  0x0e }, { "ASL:K",  0x0a }, { "ASL:AX", 0x1e }, { "ASL:Z",  0x06 }, 
  { "ASL:ZX", 0x16 }, { "BCC:R",  0x90 }, { "BCS:R",  0xb0 }, { "BEQ:R",  0xf0 }, 
  { "BIT:A",  0x2c }, { "BIT:Z",  0x24 }, { "BMI:R",  0x30 }, { "BNE:R",  0xd0 }, 
  { "BPL:R",  0x10 }, { "BRK:P",  0x00 }, { "BVC:R",  0x50 }, { "BVS:R",  0x70 }, 
  { "CLC:P",  0x18 }, { "CLD:P",  0xd8 }, { "CLI:P",  0x58 }, { "CLV:P",  0xb8 },
  { "CMP:A",  0xcd }, { "CMP:AX", 0xdd }, { "CMP:AY", 0xd9 }, { "CMP:I",  0xc9 }, 
  { "CMP:IX", 0xc1 }, { "CMP:IY", 0xd1 }, { "CMP:Z",  0xc5 }, { "CMP:ZX", 0xd5 }, 
  { "CPX:A",  0xec }, { "CPX:I",  0xe0 }, { "CPX:Z",  0xe4 }, { "CPY:A",  0xcc }, 
  { "CPY:I",  0xc0 }, { "CPY:Z",  0xc4 }, { "DEC:A",  0xce }, { "DEC:ZX", 0xd6 }, 
  { "DEC:AX", 0xde }, { "DEC:Z",  0xc6 }, { "DEX:P",  0xca }, { "DEY:P",  0x88 }, 
  { "EOR:A",  0x4d }, { "EOR:AX", 0x5d }, { "EOR:AY", 0x59 }, { "EOR:I",  0x49 },
  { "EOR:IX", 0x41 }, { "EOR:IY", 0x51 }, { "EOR:Z",  0x45 }, { "EOR:ZX", 0x55 }, 
  { "INC:A",  0xee }, { "INC:AX", 0xfe }, { "INC:Z",  0xe6 }, { "INC:ZX", 0xf6 }, 
  { "INX:P",  0xe8 }, { "INY:P",  0xc8 }, { "JMP:A",  0x4c }, { "JMP:V",  0x6c }, 
  { "JSR:A",  0x20 }, { "LDA:A",  0xad }, { "LDA:AX", 0xbd }, { "LDA:AY", 0xb9 }, 
  { "LDA:I",  0xa9 }, { "LDA:IX", 0xa1 }, { "LDA:IY", 0xb1 }, { "LDA:Z",  0xa5 }, 
  { "LDA:ZX", 0xb5 }, { "LDX:A",  0xae }, { "LDX:AY", 0xbe }, { "LDX:I",  0xa2 }, 
  { "LDX:Z",  0xa6 }, { "LDX:ZY", 0xb6 }, { "LDY:A",  0xac }, { "LDY:AX", 0xbc }, 
  { "LDY:I",  0xa0 }, { "LDY:Z",  0xa4 }, { "LDY:ZX", 0xb4 }, { "LSR:A",  0x4e }, 
  { "LSR:K",  0x4a }, { "LSR:AX", 0x5e }, { "LSR:Z",  0x46 }, { "LSR:ZX", 0x56 },
  { "NOP:P",  0xea }, { "ORA:A",  0x0d }, { "ORA:AX", 0x1d }, { "ORA:AY", 0x19 }, 
  { "ORA:I",  0x09 }, { "ORA:IX", 0x01 }, { "ORA:IY", 0x11 }, { "ORA:Z",  0x05 }, 
  { "ORA:ZX", 0x15 }, { "PHP:P",  0x08 }, { "PHA:P",  0x48 }, { "PLA:P",  0x68 }, 
  { "PLP:P",  0x28 }, { "ROL:A",  0x2e }, { "ROL:K",  0x2a }, { "ROL:AX", 0x3e }, 
  { "ROL:Z",  0x26 }, { "ROL:ZX", 0x36 }, { "ROR:A",  0x6e }, { "ROR:K",  0x6a }, 
  { "ROR:AX", 0x7e }, { "ROR:Z",  0x66 }, { "ROR:ZX", 0x76 }, { "RTI:P",  0x40 }, 
  { "RTS:P",  0x60 }, { "SBC:A",  0xed }, { "SBC:AX", 0xfd }, { "SBC:AY", 0xf9 }, 
  { "SBC:I",  0xe9 }, { "SBC:IX", 0xe1 }, { "SBC:IY", 0xf1 }, { "SBC:Z",  0xe5 }, 
  { "SBC:ZX", 0xf5 }, { "SEC:P",  0x38 }, { "SED:P",  0xf8 }, { "SEI:P",  0x78 },
  { "STA:A",  0x8d }, { "STA:AX", 0x9d }, { "STA:AY", 0x99 }, { "STA:IX", 0x81 }, 
  { "STA:IY", 0x91 }, { "STA:Z",  0x85 }, { "STA:ZX", 0x95 }, { "STX:A",  0x8e }, 
  { "STX:Z",  0x86 }, { "STX:ZY", 0x96 }, { "STY:A",  0x8c }, { "STY:Z",  0x84 }, 
  { "STY:ZX", 0x94 }, { "TAX:P",  0xaa }, { "TAY:P",  0xa8 }, { "TSX:P",  0xba }, 
  { "TXA:P",  0x8a }, { "TXS:P",  0x9a }, { "TYA:P",  0x98 },
  { "BRA:R",  0x80 }, { "TSB:Z",  0x04 }, { "TSB:A",  0x0c }, { "TRB:Z",  0x14 }, { "TRB:A",  0x1c },
  { "ORA:N",  0x12 }, { "AND:N",  0x32 }, { "EOR:N",  0x52 }, { "ADC:N",  0x72 },
  { "STA:N",  0x92 }, { "LDA:N",  0xb2 }, { "CMP:N",  0xd2 }, { "SBC:N",  0xf2 },
  { "INC:K",  0x1a }, { "DEC:K",  0x3a }, { "BIT:ZX", 0x34 }, { "BIT:AX", 0x3c }, { "BIT:I",  0x89 },
  { "PHY:P",  0x5a }, { "PLY:P",  0x7a }, { "PHX:P",  0xda }, { "PLX:P",  0xfa },
  { "STZ:Z",  0x64 }, { "STZ:ZX", 0x74 }, { "STZ:A",  0x9c }, { "STZ:AX", 0x9e }, { "JMP:WX", 0x7c },
#ifdef C65_WAITSTOP
  { "WAI:P",  0xcb }, { "STP:P",  0xdb },
#endif
  { "",       0x00 }
};

char *reltable[] = {
  "BEQ", "BNE", "BVC", "BVS", "BCC", "BCS", "BMI", "BPL", "BRA"
};

       Processor     *ProcessorInit();
static int            attach  (Machine *);
static int            detach  (Machine *);
static void           reset   (Machine *);
static void           irq     (Machine *);
static void           nmi     (Machine *);
static void           exec    (Machine *);
static void           assm    (Machine *, uint16_t);
static uint16_t       dasm    (Machine *, uint16_t, uint8_t);
static void           regs    (Machine *);
static uint16_t       getreg  (Machine *, const char *);
static void           setreg  (Machine *, const char *, const uint16_t);
static void           listop  (Machine *);
static void           service (Machine *);

Processor cpu65c02 = {
  C65_NAME,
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
  return &cpu65c02;
}

static int 
attach(Machine *machine) {
  CPU65C02 *cpu;

  machine->cpu = calloc(1, sizeof(CPU65C02));
  assert(machine->cpu != NULL);
  cpu = (CPU65C02 *) machine->cpu;
  cpu->P  = P_UNKNOWN | P_INTERRUPT;
  return 0;
}

static int
detach(Machine *machine) {
  return 0;
}

static uint16_t
getreg(Machine *machine, const char *name) {
  CPU65C02 *cpu = machine->cpu;
  if (strcasecmp(name, "PC") == 0) 
    return cpu->PC;
  else if (strcasecmp(name, "P") == 0) 
    return cpu->P | P_UNKNOWN;
  else if (strcasecmp(name, "S") == 0) 
    return cpu->S;
  else if (strcasecmp(name, "A") == 0) 
    return cpu->A;
  else if (strcasecmp(name, "X") == 0) 
    return cpu->X;
  else if (strcasecmp(name, "Y") == 0) 
    return cpu->Y;
  else
    abort();
}

static void
setreg(Machine *machine, const char *name, const uint16_t value) {
  CPU65C02 *cpu = machine->cpu;
  if (strcasecmp(name, "PC") == 0) 
    cpu->PC = value;
  else if (strcasecmp(name, "P") == 0) 
    cpu->P  = value | P_UNKNOWN;
  else if (strcasecmp(name, "S") == 0) 
    cpu->S  = value;
  else if (strcasecmp(name, "A") == 0) 
    cpu->A = value;
  else if (strcasecmp(name, "X") == 0) 
    cpu->X = value;
  else if (strcasecmp(name, "Y") == 0) 
    cpu->Y = value;
  else
    abort();
}

static void
assm(Machine *machine, uint16_t start) {
  int i, value, comflag, parflag, offset, relflag, done;
  char cmdline[512]; 
  int  cmdpos;
  char op[32];
  char param[64];
  char idx[16];

  cmdline[0] = '\0';
  for (;;) {
    printf("%04X: ", start);
    fflush(stdout);
    fgets(cmdline, sizeof(cmdline), stdin);
    if (feof(stdin))
      exit(0);
    if (cmdline[0] == '\0')
      return;
    strupper(cmdline);
    cmdpos = 0;
    op[0] = '\0';
    GetString(cmdline, sizeof(cmdline), &cmdpos, op);
    param[0] = '\0';
    GetString(cmdline, sizeof(cmdline), &cmdpos, param);
    switch(param[0]) {
    case '#' :
      strcat(op, ":I");    
      sscanf(&param[2], "%x", &value);
      break;
    case 'A' :
      strcat(op, ":K");
      break;
    case '$' :      
      relflag = 0;
      comflag = 0;
      parflag = 0;
      for (i=0;i<9;i++) {
        if (strcmp(op, reltable[i]) == 0) {
          relflag = 1;
        }
      }
      if (relflag) {
        sscanf(&param[1], "%x", &value);
        strcat(op, ":R");
      } else {
        if (param[3] == ',') 
          comflag = 3;
        if (param[4] == ',') 
          comflag = 4;
        if (param[5] == ',') 
          comflag = 5;
        if (comflag) {
          idx[0] = param[comflag+1];
          idx[1] = '\0';
          param[comflag+1] = '\0';
        }    
        sscanf(&param[1], "%x", &value);
        if (value < 256) 
        strcat(op, ":Z");
        else
          strcat(op, ":A");
        if (comflag)
          strcat(op, idx);
      }
      break;        
    case '(' :
      comflag = 0;
      if (param[4] == ',')
        comflag = 4;
      if (param[5] == ',')
        comflag = 5;
      if (param[6] == ',')
        comflag = 6;
      if (param[7] == ',')
        comflag = 7;
      if (param[5] == ',')
        comflag = 5;
      if (param[6] == ',')
        comflag = 6;
      if (param[7] == ',')
        comflag = 7;
      if (param[8] == ',')
        comflag = 8;
      idx[0] = param[comflag+1];
      idx[1] = '\0';
      param[comflag] = '\0';
      param[parflag] = '\0';
      sscanf(&param[2], "%x", &value);
      if (!comflag) {
        strcat(op, (value < 256 && strcmp(op, "JMP") != 0) ? ":N" : ":V");   /* ($zp) or JMP ($abs) */
        break;
      }
      strcat(op, (value > 255) ? ":W" : ":I");                                  /* JMP ($abs,X) or ($zp,X) */
      strcat(op, idx);
      break;
    default:
      strcat(op, ":P");
      break;
    }
    cmdline[0] = '\0';
    done = 0;
    for (i=0;instructiontable[i].name[0];i++) {
      if (strcmp(op, instructiontable[i].name) == 0) {
        done = 1;
	MMUWrite(machine, start++, instructiontable[i].opcode);
        switch(op[4]) {
        case 'A' :
        case 'V' :
        case 'W' :
	  MMUWrite(machine, start++, value % 256);
	  MMUWrite(machine, start++, value / 256);
          break;
        case 'I' :
        case 'Z' :
        case 'N' :
          MMUWrite(machine, start++, value);
          break;
        case 'R' :          
          if (value < start) {
            offset = start - value;
            if (offset > 127) {
              printf("Branch too far\n");
              start--;
            } else {
              MMUWrite(machine, start++, 255 - offset);
            }
          } else {
            offset = value - start;
            if (offset > 127) {
              printf("Branch too far\n");
              start--;      
            } else {
              MMUWrite(machine, start++, offset - 1);            
            }
          }
          break;
        case 'K' :
        case 'P' :
          break;
        }
        break;
      }               
    }
    if (!done) 
      return;
  }
}

static uint16_t
dasm(Machine *machine, uint16_t addr, uint8_t trace) {
  char tmp[12];
  CPU65C02 *cpu = machine->cpu;
  uint8_t code;
  uint8_t byte1;
  uint8_t byte2;
  uint16_t offset;
  uint16_t disp;

  printf("%04X:%c ", addr, machine->breakpoints[addr] ? '*' : ' ');
  code = MMURead(machine, addr);
  switch(optable[code].adrmode) {
  case A_ILL:
    printf("%02X        %s          ", code, optable[code].name);
    break;
    
  case A_ACC:
    printf("%02X        %s   A         ", code, optable[code].name);
    break;
    
  case A_IMM:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   #$%02X      ", code, offset,  optable[code].name, offset);
    break;
    
  case A_IMP:
    printf("%02X        %s             ", code, optable[code].name);
    break;
    
  case A_REL:
    offset = MMURead(machine, addr + 1);
    disp = addr + 2 + (int8_t) offset;
    printf("%02X %02X     %s   $%04X     ", code, offset, optable[code].name, disp);
    break;
    
  case A_ABS:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = byte2 * 256 + byte1;
    printf("%02X %02X %02X  %s   $%04X     ", code, byte1, byte2, optable[code].name, offset);
    break;
    
  case A_ABX:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = byte2 * 256 + byte1;
    printf("%02X %02X %02X  %s   $%04X,X   ", code, byte1, byte2, optable[code].name, offset);
    break;
    
  case A_ABY:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = byte2 * 256 + byte1;
    printf("%02X %02X %02X  %s   $%04X,Y   ", code, byte1, byte2, optable[code].name, offset);
    break;
    
  case A_ZPE:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   $%02X       ", code, offset, optable[code].name, offset);
    break;
    
  case A_ZPX:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   $%02X,X     ", code, offset, optable[code].name, offset);
    break;
    
  case A_ZPY:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   $%02X,Y     ", code, offset, optable[code].name, offset);
    break;
    
  case A_IND:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = byte2 * 256 + byte1;
    printf("%02X %02X %02X  %s   ($%04X)   ", code, byte1, byte2, optable[code].name, offset);
    break;
    
  case A_IDX:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   ($%02X,X)   ", code, offset, optable[code].name, offset);
    break;
    
  case A_IDY:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   ($%02X),Y   ", code, offset, optable[code].name, offset);
    break;

  case A_ZPI:
    offset = MMURead(machine, addr + 1);
    printf("%02X %02X     %s   ($%02X)     ", code, offset, optable[code].name, offset);
    break;

  case A_AIX:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = byte2 * 256 + byte1;
    printf("%02X %02X %02X  %s   ($%04X,X) ", code, byte1, byte2, optable[code].name, offset);
    break;

  case A_ZPR:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    disp = addr + 3 + (int8_t) byte2;
    printf("%02X %02X %02X  %s %02X,$%04X  ", code, byte1, byte2, optable[code].name, byte1, disp);
    break;
  }
  if (trace) {
    tmp[0] = (cpu->P & P_NEGATIVE)  ? 'N' : '-';
    tmp[1] = (cpu->P & P_OVERFLOW)  ? 'V' : '-';
    tmp[2] = (cpu->P & P_UNKNOWN)   ? '-' : '-';
    tmp[3] = (cpu->P & P_BREAK)     ? 'B' : '-';
    tmp[4] = (cpu->P & P_DECIMAL)   ? 'D' : '-';
    tmp[5] = (cpu->P & P_INTERRUPT) ? 'I' : '-';
    tmp[6] = (cpu->P & P_ZERO)      ? 'Z' : '-';
    tmp[7] = (cpu->P & P_CARRY)     ? 'C' : '-';
    tmp[8] = '\0';
    printf("PC=%04X%c AC=%02X XR=%02X YR=%02X SP=01%02X P=%2X %s %d %llu", 
	   cpu->PC, 
	   machine->breakpoints[cpu->PC] ? '*' : ' ',
	   cpu->A,
	   cpu->X,
	   cpu->Y,
	   cpu->S,
	   cpu->P,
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
  CPU65C02 *cpu = machine->cpu;
  
  tmp[0] = (cpu->P & P_NEGATIVE)  ? '1' : '0';
  tmp[1] = (cpu->P & P_OVERFLOW)  ? '1' : '0';
  tmp[2] = (cpu->P & P_UNKNOWN)   ? '1' : '0';
  tmp[3] = (cpu->P & P_BREAK)     ? '1' : '0';
  tmp[4] = (cpu->P & P_DECIMAL)   ? '1' : '0';
  tmp[5] = (cpu->P & P_INTERRUPT) ? '1' : '0';
  tmp[6] = (cpu->P & P_ZERO)      ? '1' : '0';
  tmp[7] = (cpu->P & P_CARRY)     ? '1' : '0';
  tmp[8] = '\0';
  printf(" PC   AC XR YR  SP  NV-BDIZC\n");
  printf("%04X%c %02X %02X %02X 01%02X %s %d %llu\n", 
	 cpu->PC, 
	 machine->breakpoints[cpu->PC] ? '*' : ' ',
	 cpu->A,
	 cpu->X,
	 cpu->Y,
	 cpu->S,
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

static inline uint8_t do_readbyte(Machine *machine, uint16_t addr) {
  do_clock(machine);
  return MMURead(machine, addr);
}

static inline void do_writebyte(Machine *machine, uint16_t addr, uint8_t v) {
  do_clock(machine);
  MMUWrite(machine, addr, v);
}

static inline uint8_t do_pull(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  return do_readbyte(machine, ++cpu->S | 0x100);
}

static inline void do_push(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_writebyte(machine, cpu->S-- | 0x100, rx);
}

static inline uint16_t lea_immediat(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = cpu->PC++;
  return addr;
}

static inline uint16_t lea_zp(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = do_readbyte(machine, cpu->PC++);
  return addr;
}

static inline uint16_t lea_zp_x(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = (do_readbyte(machine, cpu->PC++) + cpu->X) & 0xff;   /* zero page wraps */
  return addr;
}

static inline uint16_t lea_zp_y(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = (do_readbyte(machine, cpu->PC++) + cpu->Y) & 0xff;   /* zero page wraps */
  return addr;
}

static inline uint16_t lea_abs(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = do_readbyte(machine, cpu->PC++);
  addr |= do_readbyte(machine, cpu->PC++) << 8;
  return addr;
}

static inline uint16_t lea_abs_x(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = do_readbyte(machine, cpu->PC++);
  addr |= do_readbyte(machine, cpu->PC++) << 8;
  addr += cpu->X;
  return addr;
}

static inline uint16_t lea_abs_y(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;

  addr = do_readbyte(machine, cpu->PC++);
  addr |= do_readbyte(machine, cpu->PC++) << 8;
  addr += cpu->Y;
  return addr;
}

static inline uint16_t lea_ind(Machine *machine, uint16_t addr) {
  register uint16_t addr1;

  addr1 = do_readbyte(machine, addr);
  addr1 |= do_readbyte(machine, (uint16_t)(addr + 1)) << 8;
  return addr1;
}

static inline uint16_t lea_ind_x(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr1, addr2;

  addr1 = (do_readbyte(machine, cpu->PC++) + cpu->X) & 0xff;
  addr2 = do_readbyte(machine, addr1);
  addr2 |= do_readbyte(machine, (addr1 + 1) & 0xff) << 8;   /* pointer wraps in page 0 */
  return addr2;
}

static inline uint16_t lea_ind_y(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr1, addr2;

  addr1 = do_readbyte(machine, cpu->PC++);
  addr2 = do_readbyte(machine, addr1);
  addr2 |= do_readbyte(machine, (addr1 + 1) & 0xff) << 8;   /* pointer wraps in page 0 */
  addr2 += cpu->Y;
  return addr2;
}

static inline uint16_t lea_zp_ind(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr1, addr2;

  addr1 = do_readbyte(machine, cpu->PC++);
  addr2 = do_readbyte(machine, addr1);
  addr2 |= do_readbyte(machine, (addr1 + 1) & 0xff) << 8;   /* pointer wraps in page 0 */
  return addr2;
}

static inline void do_adjust(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~(P_NEGATIVE | P_ZERO);
  if (rx == 0)
    cpu->P |= P_ZERO;
  if (rx & 0x80)
    cpu->P |= P_NEGATIVE;
}

static inline void do_compare(Machine *machine, uint8_t rx1, uint8_t rx2) { 
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register signed short t;
  
  t = (signed short) rx1 - (signed short) rx2;
  do_adjust(machine, (uint8_t) t & 0xff);
  if (t & 0x100)
    cpu->P &= ~P_CARRY; 
  else
    cpu->P |= P_CARRY;
} 

static inline void do_branch(Machine *machine, int cond) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  signed char offset;
  
  offset = (signed char) do_readbyte(machine, cpu->PC++);
  if (cond)
    cpu->PC += offset;
}

static inline uint8_t do_decrement(Machine *machine, uint8_t rx) {
  rx--;
  do_adjust(machine, rx);
  return rx;
} 

static inline uint8_t do_increment(Machine *machine, uint8_t rx) {
  rx++;
  do_adjust(machine, rx);
  return rx;
} 

static void
do_nmi(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  machine->pending &= ~I_NMI;
  do_push(machine, cpu->PC >> 8);
  do_push(machine, cpu->PC & 0xff);
  do_push(machine, (cpu->P | P_UNKNOWN) & ~P_BREAK);
  cpu->P |= P_INTERRUPT;
  cpu->P &= ~P_DECIMAL;      /* 65C02: D is cleared on every interrupt */
  cpu->waiting = 0;
  cpu->PC = lea_ind(machine, 0xfffa);
}

static inline void
do_irq(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  machine->pending &= ~I_IRQ;
  do_push(machine, cpu->PC >> 8);
  do_push(machine, cpu->PC & 0xff);
  do_push(machine, (cpu->P | P_UNKNOWN) & ~P_BREAK);
  cpu->P |= P_INTERRUPT;
  cpu->P &= ~P_DECIMAL;      /* 65C02: D is cleared on every interrupt */
  cpu->waiting = 0;
  cpu->PC = lea_ind(machine, 0xfffe);
}

//---------------------------------------
//---------------------------------------
// opcodes

static inline void op_adc(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  unsigned t, carry = cpu->P & P_CARRY;
  unsigned al, ah;
  uint8_t a = cpu->A;

  t = (unsigned) rx + a + carry;
  if (cpu->P & P_DECIMAL) {
    /* 65C02 (Bruce Clark): V from the intermediate result, N and Z from the final result */
    al = (a & 0x0F) + (rx & 0x0F) + carry;
    if (al >= 0x0A)
      al = ((al + 6) & 0x0F) + 0x10;
    ah = (a & 0xF0) + (rx & 0xF0) + al;
    cpu->P &= ~(P_NEGATIVE | P_OVERFLOW | P_ZERO | P_CARRY);
    if (~(a ^ rx) & (a ^ ah) & 0x80)
      cpu->P |= P_OVERFLOW;
    if (ah >= 0xA0)
      ah += 0x60;
    if (ah >= 0x100)
      cpu->P |= P_CARRY;
    cpu->A = ah & 0xFF;
    do_adjust(machine, cpu->A);
    do_clock(machine);                   /* decimal mode costs one more cycle */
  } else {
    cpu->P &= ~(P_NEGATIVE | P_OVERFLOW | P_ZERO | P_CARRY);
    if (~(a ^ rx) & (a ^ t) & 0x80)
      cpu->P |= P_OVERFLOW;
    if (t & 0x100)
      cpu->P |= P_CARRY;
    cpu->A = t & 0xFF;
    do_adjust(machine, cpu->A);
  }
}

static inline void op_and(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  cpu->A &= rx;
  do_adjust(machine, cpu->A);
}

static inline uint8_t op_asl(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~P_CARRY;
  if (rx & 0x80)
    cpu->P |= P_CARRY;
  rx <<= 1;
  do_adjust(machine, rx);
  return rx;
}

static inline void op_bcc(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, !(cpu->P & P_CARRY));
}

static inline void op_bcs(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, (cpu->P & P_CARRY));
}

static inline void op_beq(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, (cpu->P & P_ZERO));
}

static inline void op_bit(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~(P_NEGATIVE | P_OVERFLOW | P_ZERO);
  cpu->P |= rx & (P_NEGATIVE | P_OVERFLOW);
  if (!(cpu->A & rx))
    cpu->P |= P_ZERO;
}

static inline void op_bmi(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, (cpu->P & P_NEGATIVE));
}

static inline void op_bne(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, !(cpu->P & P_ZERO));
}

static inline void op_bpl(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, !(cpu->P & P_NEGATIVE));
}
	  
static inline void op_brk(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  cpu->PC++;
  do_push(machine, cpu->PC >> 8);
  do_push(machine, cpu->PC & 0xff);
  do_push(machine, cpu->P | P_BREAK | P_UNKNOWN);
  cpu->P |= P_INTERRUPT;
  cpu->P &= ~P_DECIMAL;      /* 65C02: BRK clears D too */
  cpu->PC = lea_ind(machine, 0xfffe);
}

static inline void op_bvc(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, !(cpu->P & P_OVERFLOW));
}

static inline void op_bvs(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_branch(machine, (cpu->P & P_OVERFLOW));
}

static inline void op_clc(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~P_CARRY;
}

static inline void op_cld(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~P_DECIMAL;
}

static inline void op_cli(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~P_INTERRUPT;
}

static inline void op_clv(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~P_OVERFLOW;
}

static inline void op_cmp(Machine *machine, uint8_t rx) { 
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_compare(machine, cpu->A, rx);
} 

static inline void op_cpx(Machine *machine, uint8_t rx) { 
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_compare(machine, cpu->X, rx);
} 

static inline void op_cpy(Machine *machine, uint8_t rx) { 
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_compare(machine, cpu->Y, rx);
} 

static inline uint8_t op_dec(Machine *machine, uint8_t rx) {
  return do_decrement(machine, rx);
} 

static inline void op_dex(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->X = do_decrement(machine, cpu->X);
} 

static inline void op_dey(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->Y = do_decrement(machine, cpu->Y);
} 

static inline void op_eor(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->A ^= rx;
  do_adjust(machine, cpu->A);
} 

static inline uint8_t op_inc(Machine *machine, uint8_t rx) {

  return do_increment(machine, rx);
} 

static inline void op_inx(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->X = do_increment(machine, cpu->X);
} 
	  
static inline void op_iny(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  cpu->Y = do_increment(machine, cpu->Y);
} 

static inline void op_jmp(Machine *machine, uint16_t addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->PC = addr;
}

static inline void op_jsr(Machine *machine, uint16_t addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_push(machine, cpu->PC >> 8);
  do_push(machine, cpu->PC & 0xff);
  cpu->PC = addr;
}

static inline void op_lda(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->A = rx;
  do_adjust(machine, rx);
}

static inline void op_ldx(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->X = rx;
  do_adjust(machine, rx);
}

static inline void op_ldy(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->Y = rx;
  do_adjust(machine, rx);
}

static inline uint8_t op_lsr(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P &= ~P_CARRY;
  if (rx & 0x01)
    cpu->P |= P_CARRY;
  rx >>= 1;
  do_adjust(machine, rx);
  return rx;
}

static inline void op_nop(Machine *machine) {
}

static inline void op_ora(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->A |= rx;
  do_adjust(machine, cpu->A);
} 

static inline void op_pha(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_push(machine, cpu->A);
}

static inline void op_php(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_push(machine, cpu->P | P_BREAK | P_UNKNOWN);
}

static inline void op_pla(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->A = do_pull(machine);
  do_adjust(machine, cpu->A);
}

static inline void op_plp(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P = do_pull(machine) | P_UNKNOWN;
}

static inline uint8_t op_rol(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  uint8_t t;
  
  t = cpu->P & P_CARRY; 
  cpu->P &= ~P_CARRY;
  if (rx & 0x80)
    cpu->P |= P_CARRY;
  rx = (rx << 1) | t;
  do_adjust(machine, rx);
  return rx;
}

static inline uint8_t op_ror(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  uint8_t t;
  
  t = cpu->P & P_CARRY;
  cpu->P &= ~P_CARRY;
  if (rx & 0x01)
    cpu->P |= P_CARRY;
  rx = (rx >> 1) | (t << 7);
  do_adjust(machine, rx);
  return rx;
}
    
static inline void op_rti(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  cpu->P  = do_pull(machine) | P_UNKNOWN;
  cpu->PC = do_pull(machine);
  cpu->PC |= do_pull(machine) << 8;
}

static inline void op_rts(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  cpu->PC = do_pull(machine);
  cpu->PC |= do_pull(machine) << 8;
  cpu->PC++;
}

static inline void op_sbc(Machine *machine, uint8_t rx) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  unsigned borrow = ~cpu->P & P_CARRY;   /* read BEFORE touching P */
  uint8_t a = cpu->A;
  unsigned t = (unsigned) a - rx - borrow;
  int al, r;

  cpu->P &= ~(P_NEGATIVE | P_OVERFLOW | P_ZERO | P_CARRY);
  if ((a ^ rx) & (a ^ t) & 0x80)
    cpu->P |= P_OVERFLOW;
  if (!(t & 0x100))
    cpu->P |= P_CARRY;
  if (cpu->P & P_DECIMAL) {
    al = (a & 0x0F) - (rx & 0x0F) - (int) borrow;
    if (al < 0)
      al = ((al - 6) & 0x0F) - 0x10;
    r = (a & 0xF0) - (rx & 0xF0) + al;
    if (r < 0)
      r -= 0x60;
    cpu->A = r & 0xFF;
    do_adjust(machine, cpu->A);          /* 65C02: N and Z describe the decimal result */
    do_clock(machine);                   /* decimal mode costs one more cycle */
  } else {
    cpu->A = t & 0xFF;
    do_adjust(machine, cpu->A);
  }
}

static inline void op_tsb(Machine *machine, uint16_t addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  uint8_t rx = do_readbyte(machine, addr);

  cpu->P &= ~P_ZERO;
  if (!(cpu->A & rx))
    cpu->P |= P_ZERO;
  do_writebyte(machine, addr, rx | cpu->A);
}

static inline void op_trb(Machine *machine, uint16_t addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  uint8_t rx = do_readbyte(machine, addr);

  cpu->P &= ~P_ZERO;
  if (!(cpu->A & rx))
    cpu->P |= P_ZERO;
  do_writebyte(machine, addr, rx & ~cpu->A);
}

static inline void op_sec(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P |= P_CARRY;
}

static inline void op_sed(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P |= P_DECIMAL;
}

static inline void op_sei(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->P |= P_INTERRUPT;
}

static inline void op_sta(Machine *machine, unsigned addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_writebyte(machine, addr, cpu->A);
}
  
static inline void op_stx(Machine *machine, unsigned addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  do_writebyte(machine, addr, cpu->X);
}
 
static inline void op_sty(Machine *machine, unsigned addr) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  do_writebyte(machine, addr, cpu->Y);
}

static inline void op_tax(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->X = cpu->A;
  do_adjust(machine, cpu->X);
}

static inline void op_tay(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->Y = cpu->A;
  do_adjust(machine, cpu->Y);
}

static inline void op_tsx(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->X = cpu->S;
  do_adjust(machine, cpu->X);
}

static inline void op_tya(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->A = cpu->Y;
  do_adjust(machine, cpu->A);
}

static inline void op_txs(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;

  cpu->S = cpu->X;
}

static inline void op_txa(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  cpu->A = cpu->X;
  do_adjust(machine, cpu->A);
}

//---------------------------------------
//---------------------------------------

static 
void exec(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  register uint16_t addr;
  register uint16_t taddr;
  register uint8_t  rx;
  register uint8_t  op;
  
  machine->clocks += machine->ticks;
  machine->ticks = 0;
  if (cpu->stopped) {                      /* STP: nothing but reset gets out */
    do_clock(machine);
    return;
  }
  if (machine->pending & I_NMI) 
    do_nmi(machine);
  if (machine->pending & I_SERVICE) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }
  if (!(cpu->P & P_INTERRUPT) && (machine->pending & I_IRQ)) {
    do_irq(machine);
  }
  if (cpu->waiting) {                      /* WAI: sleep until an interrupt arrives */
    do_clock(machine);
    return;
  }
  op = do_readbyte(machine, cpu->PC++);
  machine->opcode_stats[op]++;
  machine->opcode_count++;
  switch (op) {
  case 0x00: // BRK
    op_brk(machine);
    break;
    
  case 0x01: // ORA ($AA,X)
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x05: /* ORA $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x06: /* ASL $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    rx = op_asl(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x08: /* PHP         */
    op_php(machine);
    break;
    
  case 0x09: /* ORA  #$VV   */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x0A: /* ASL  A      */
    cpu->A = op_asl(machine, cpu->A);
    break;
    
  case 0x0D: /* ORA $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x0E: /* ASL $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    rx = op_asl(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x10: /* BPL $AAAA   */
    op_bpl(machine);
    break;
    
  case 0x11: /* ORA ($AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x15: /* ORA $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x16: /* ASL $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_asl(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x18: /* CLC         */
    op_clc(machine);
    break;
    
  case 0x19: /* ORA $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x1D: /* ORA $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_ora(machine, rx);
    break;
    
  case 0x1E: /* ASL $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_asl(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x20: /* JSR $AAAA   */
    addr = lea_immediat(machine);
    addr = do_readbyte(machine, addr) + do_readbyte(machine, addr + 1) * 256;
    op_jsr(machine, addr);
    break;
    
  case 0x21: /* AND ($AA,X) */
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x24: /* BIT $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_bit(machine, rx);
    break;
    
  case 0x25: /* AND $AA    */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x26: /* ROL $AA    */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    rx = op_rol(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x28: /* PLP         */
    op_plp(machine);
    break;
    
  case 0x29: /* AND #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x2A: /* ROL A       */
    cpu->A = op_rol(machine, cpu->A);
    break;
    
  case 0x2C: /* BIT $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_bit(machine, rx);
    break;
    
  case 0x2D: /* AND $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x2E: /* ROL $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    rx = op_rol(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x30: /* BMI $AAAA   */
    op_bmi(machine);
    break;
    
  case 0x31: /* AND ($AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x35: /* AND $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x36: /* ROL $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_rol(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x38: /* SEC         */
    op_sec(machine);
    break;
    
  case 0x39: /* AND $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x3D: /* AND $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_and(machine, rx);
    break;
    
  case 0x3E: /* ROL $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_rol(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x40: /* RTI         */
    op_rti(machine);
    break;
    
  case 0x41: /* EOR ($AA,X) */
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x45: /* EOR $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x46: /* LSR $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    rx = op_lsr(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x48: /* PHA         */
    op_pha(machine);
    break;
    
  case 0x49: /* EOR #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x4A: /* LSR A       */
    cpu->A = op_lsr(machine, cpu->A);
    break;
    
  case 0x4C: /* JMP $AAAA   */
    addr = lea_immediat(machine);
    addr = do_readbyte(machine, addr) + do_readbyte(machine, addr + 1) * 256;
    op_jmp(machine, addr);
    break;
    
  case 0x4D: /* EOR $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x4E: /* LSR $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    rx = op_lsr(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x50: /* BVC $AAAA   */
    op_bvc(machine);
    break;
    
  case 0x51: /* EOR ($AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x55: /* EOR $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x56: /* LSR $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_lsr(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x58: // CLI
    op_cli(machine);
    break;
    
  case 0x59: /* EOR $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x5D: /* EOR $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_eor(machine, rx);
    break;
    
  case 0x5E: /* LSR $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_lsr(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x60: /* RTS         */
    op_rts(machine);
    break;
    
  case 0x61: /* ADC ($AA,X) */
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;
    
  case 0x65: /* ADC $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;
    
  case 0x66: /* ROR $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    rx = op_ror(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x68: /* PLA         */
    op_pla(machine);
    break;
    
  case 0x69: /* ADC #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;
    
  case 0x6A: /* ROR A       */
    cpu->A = op_ror(machine, cpu->A);
    break;
    
  case 0x6C: /* JMP ($AAAA) : the NMOS page-wrap bug is fixed on the 65C02 */
    addr  = lea_abs(machine);
    taddr = do_readbyte(machine, addr);
    taddr |= do_readbyte(machine, (uint16_t)(addr + 1)) << 8;
    op_jmp(machine, taddr);
    break;
    
  case 0x6D: /* ADC $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;
    
  case 0x6E: /* ROR $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    rx = op_ror(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x70: /* BVS $AAAA   */
    op_bvs(machine);
    break;

  case 0x71: /* ADC $(AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;

  case 0x75: /* ADC $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;

  case 0x76: /* ROR $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_ror(machine, rx);
    do_writebyte(machine, addr, rx);
    break;
    
  case 0x78: /* SEI         */
    op_sei(machine);
    break;

  case 0x79: /* ADC $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;

  case 0x7D: /* ADC $AAAA,X   */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_adc(machine, rx);
    break;

  case 0x7E: /* ROR $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_ror(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0x81: /* STA ($AA,X) */
    addr = lea_ind_x(machine);
    op_sta(machine, addr);
    break;

  case 0x84: /* STY $AA     */
    addr = lea_zp(machine);
    op_sty(machine, addr);
    break;

  case 0x85: /* STA $AA     */
    addr = lea_zp(machine);
    op_sta(machine, addr);
    break;

  case 0x86: /* STX $AA     */
    addr = lea_zp(machine);
    op_stx(machine, addr);
    break;

  case 0x88: /* DEY         */
    op_dey(machine);
    break;
    
  case 0x8A: /* TXA         */
    op_txa(machine);
    break;

  case 0x8C: /* STY $AAAA   */
    addr = lea_abs(machine);
    op_sty(machine, addr);
    break;
    
  case 0x8D: /* STA $AAAA   */
    addr = lea_abs(machine);
    op_sta(machine, addr);
    break;

  case 0x8E: /* STX $AAAA   */
    addr = lea_abs(machine);
    op_stx(machine, addr);
    break;

  case 0x90: /* BCC $AAAA   */
    op_bcc(machine);
    break;

  case 0x91: /* STA ($AA),Y */
    addr = lea_ind_y(machine);
    op_sta(machine, addr);
    break;
    
  case 0x94: /* STY $AA,X   */
    addr = lea_zp_x(machine);
    op_sty(machine, addr);
    break;

  case 0x95: /* STA $AA,X   */
    addr = lea_zp_x(machine);
    op_sta(machine, addr);
    break;

  case 0x96: /* STX $AA,Y   */
    addr = lea_zp_y(machine);
    op_stx(machine, addr);
    break;

  case 0x98: /* TYA         */
    op_tya(machine);
    break;

  case 0x99: /* STA $AAAA,Y */
    addr = lea_abs_y(machine);
    op_sta(machine, addr);
    break;

  case 0x9A: /* TXS         */
    op_txs(machine);
    break;
			
  case 0x9D: /* STA $AAAA,X */
    addr = lea_abs_x(machine);
    op_sta(machine, addr);
    break;

  case 0xA0: /* LDY #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_ldy(machine, rx);
    break;
    
  case 0xA1: /* LDA ($AA,X) */
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xA2: /* LDX #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_ldx(machine, rx);
    break;
    
  case 0xA4: /* LDY $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_ldy(machine, rx);
    break;

  case 0xA5: /* LDA $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xA6: /* LDX $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_ldx(machine, rx);
    break;

  case 0xA8: /* TAY         */
    op_tay(machine);
    break;

  case 0xA9: /* LDA #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xAA: /* TAX         */
    op_tax(machine);
    break;

  case 0xAC: /* LDY $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_ldy(machine, rx);
    break;

  case 0xAD: /* LDA $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xAE: /* LDX $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_ldx(machine, rx);
    break;

  case 0xB0: /* BCS $AAAA   */
    op_bcs(machine);
    break;

  case 0xB1: /* LDA ($AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xB4: /* LDY $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_ldy(machine, rx);
    break;

  case 0xB5: /* LDA $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xB6: /* LDX $AA,Y   */
    addr = lea_zp_y(machine);
    rx = do_readbyte(machine, addr);
    op_ldx(machine, rx);
    break;
    
  case 0xB8: /* CLV         */
    op_clv(machine);
    break;

  case 0xB9: /* LDA $AAAA,Y  */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;
    
  case 0xBA: /* TSX         */
    op_tsx(machine);
    break;
			
  case 0xBC: /* LDY $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_ldy(machine, rx);
    break;
		    
		    case 0xBD: /* LDA $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_lda(machine, rx);
    break;

  case 0xBE: /* LDX $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_ldx(machine, rx);
    break;
 
  case 0xC0: /* CPY #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_cpy(machine, rx);
    break;

  case 0xC1: /* CMP ($AA,X) */
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xC4: /* CPY $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_cpy(machine, rx);
    break;
    
  case 0xC5: /* CMP $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xC6: /* DEC $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    rx = op_dec(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xC8: /* INY         */
    op_iny(machine);
    break;

  case 0xC9: /* CMP $#VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xCA: /* DEX         */
    op_dex(machine);
    break;

  case 0xCC: /* CPY $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_cpy(machine, rx);
    break;
    
  case 0xCD: /* CMP $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xCE: /* DEC $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    rx = op_dec(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xD0: /* BNE $AAAA   */
    op_bne(machine);
    break;

  case 0xD1: /* CMP ($AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xD5: /* CMP $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xD6: /* DEC $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_dec(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xD8: // CLD
    op_cld(machine);
    break;
    
  case 0xD9: /* CMP $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xDD: /* CMP $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_cmp(machine, rx);
    break;

  case 0xDE: /* DEC $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_dec(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xE0: /* CPX #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_cpx(machine, rx);
    break;

  case 0xE1: /* SBC ($AA,X) */
    addr = lea_ind_x(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

  case 0xE4: /* CPX $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_cpx(machine, rx);
    break;

  case 0xE5: /* SBC $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

  case 0xE6: /* INC $AA     */
    addr = lea_zp(machine);
    rx = do_readbyte(machine, addr);
    rx = op_inc(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xE8: /* INX         */
    op_inx(machine);
    break;

  case 0xE9: /* SBC #$VV    */
    addr = lea_immediat(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

  case 0xEA: /* NOP         */
    op_nop(machine);
    break;

  case 0xEC: /* CPX $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_cpx(machine, rx);
    break;

  case 0xED: /* SBC $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

		    case 0xEE: /* INC $AAAA   */
    addr = lea_abs(machine);
    rx = do_readbyte(machine, addr);
    rx = op_inc(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xF0: /* BEQ $AAAA   */
    op_beq(machine);
    break;
    
  case 0xF1: /* SBC ($AA),Y */
    addr = lea_ind_y(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

  case 0xF5: /* SBC $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

  case 0xF6: /* INC $AA,X   */
    addr = lea_zp_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_inc(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  case 0xF8: /* SED         */
    op_sed(machine);
    break;

  case 0xF9: /* SBC $AAAA,Y */
    addr = lea_abs_y(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;
  
  case 0xFD: /* SBC $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    op_sbc(machine, rx);
    break;

  case 0xFE: /* INC $AAAA,X */
    addr = lea_abs_x(machine);
    rx = do_readbyte(machine, addr);
    rx = op_inc(machine, rx);
    do_writebyte(machine, addr, rx);
    break;

  /* ------------------------------------------------------------------ 65C02 additions */
  case 0x04: /* TSB $AA     */
    addr = lea_zp(machine);
    op_tsb(machine, addr);
    break;

  case 0x0C: /* TSB $AAAA   */
    addr = lea_abs(machine);
    op_tsb(machine, addr);
    break;

  case 0x14: /* TRB $AA     */
    addr = lea_zp(machine);
    op_trb(machine, addr);
    break;

  case 0x1C: /* TRB $AAAA   */
    addr = lea_abs(machine);
    op_trb(machine, addr);
    break;

  case 0x12: /* ORA ($AA)   */
    addr = lea_zp_ind(machine);
    op_ora(machine, do_readbyte(machine, addr));
    break;

  case 0x32: /* AND ($AA)   */
    addr = lea_zp_ind(machine);
    op_and(machine, do_readbyte(machine, addr));
    break;

  case 0x52: /* EOR ($AA)   */
    addr = lea_zp_ind(machine);
    op_eor(machine, do_readbyte(machine, addr));
    break;

  case 0x72: /* ADC ($AA)   */
    addr = lea_zp_ind(machine);
    op_adc(machine, do_readbyte(machine, addr));
    break;

  case 0x92: /* STA ($AA)   */
    addr = lea_zp_ind(machine);
    op_sta(machine, addr);
    break;

  case 0xB2: /* LDA ($AA)   */
    addr = lea_zp_ind(machine);
    op_lda(machine, do_readbyte(machine, addr));
    break;

  case 0xD2: /* CMP ($AA)   */
    addr = lea_zp_ind(machine);
    op_cmp(machine, do_readbyte(machine, addr));
    break;

  case 0xF2: /* SBC ($AA)   */
    addr = lea_zp_ind(machine);
    op_sbc(machine, do_readbyte(machine, addr));
    break;

  case 0x1A: /* INC A       */
    cpu->A = op_inc(machine, cpu->A);
    break;

  case 0x3A: /* DEC A       */
    cpu->A = op_dec(machine, cpu->A);
    break;

  case 0x34: /* BIT $AA,X   */
    addr = lea_zp_x(machine);
    op_bit(machine, do_readbyte(machine, addr));
    break;

  case 0x3C: /* BIT $AAAA,X */
    addr = lea_abs_x(machine);
    op_bit(machine, do_readbyte(machine, addr));
    break;

  case 0x89: /* BIT #$AA : only Z is affected */
    rx = do_readbyte(machine, cpu->PC++);
    cpu->P &= ~P_ZERO;
    if (!(cpu->A & rx))
      cpu->P |= P_ZERO;
    break;

  case 0x5A: /* PHY         */
    do_push(machine, cpu->Y);
    break;

  case 0xDA: /* PHX         */
    do_push(machine, cpu->X);
    break;

  case 0x7A: /* PLY         */
    cpu->Y = do_pull(machine);
    do_adjust(machine, cpu->Y);
    break;

  case 0xFA: /* PLX         */
    cpu->X = do_pull(machine);
    do_adjust(machine, cpu->X);
    break;

  case 0x64: /* STZ $AA     */
    addr = lea_zp(machine);
    do_writebyte(machine, addr, 0);
    break;

  case 0x74: /* STZ $AA,X   */
    addr = lea_zp_x(machine);
    do_writebyte(machine, addr, 0);
    break;

  case 0x9C: /* STZ $AAAA   */
    addr = lea_abs(machine);
    do_writebyte(machine, addr, 0);
    break;

  case 0x9E: /* STZ $AAAA,X */
    addr = lea_abs_x(machine);
    do_writebyte(machine, addr, 0);
    break;

  case 0x7C: /* JMP ($AAAA,X) */
    addr  = lea_abs_x(machine);
    taddr = do_readbyte(machine, addr);
    taddr |= do_readbyte(machine, (uint16_t)(addr + 1)) << 8;
    op_jmp(machine, taddr);
    break;

  case 0x80: /* BRA $rel    */
    do_branch(machine, 1);
    break;

#ifdef C65_WAITSTOP
  case 0xCB: /* WAI         */
    cpu->waiting = 1;
    break;

  case 0xDB: /* STP         */
    cpu->stopped = 1;
    machine->break_flag = 1;      /* give the monitor a chance to notice */
    break;
#endif

  default:
#ifdef C65_BITOPS
    if ((op & 0x07) == 0x07) {    /* RMBn / SMBn : $07 $17 ... $F7 */
      addr = lea_zp(machine);
      rx = do_readbyte(machine, addr);
      if (op & 0x80)
        rx |= 1 << ((op >> 4) & 7);
      else
        rx &= ~(1 << ((op >> 4) & 7));
      do_writebyte(machine, addr, rx);
      break;
    }
    if ((op & 0x0F) == 0x0F) {    /* BBRn / BBSn : $0F $1F ... $FF */
      addr = lea_zp(machine);
      rx = do_readbyte(machine, addr);
      do_branch(machine, ((rx >> ((op >> 4) & 7)) & 1) == ((op & 0x80) ? 1 : 0));
      break;
    }
#endif
    /* every other undefined opcode is a NOP of known length and duration */
    for (taddr = 1; taddr < optable[op].bytes; taddr++)
      do_readbyte(machine, cpu->PC++);
    for (taddr = optable[op].bytes; taddr < optable[op].clock; taddr++)
      do_clock(machine);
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
      printf("%02X  %-4s %10lld %5.2f\n", 
	     i,
	     optable[i].name,
	     machine->opcode_stats[i],
	     opcount * (double) 100 / totopcount);
    }
  }
}  

static void
service(Machine *machine) {
  machine->pending |= I_SERVICE;
}

static void
irq(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  if (!(cpu->P & P_INTERRUPT)) 
    machine->pending |= I_IRQ;
  else if (cpu->waiting)               /* WAI resumes even when IRQ is masked */
    cpu->waiting = 0;
}

static void
nmi(Machine *machine) {
  machine->pending |= I_NMI;
}

static void
reset(Machine *machine) {
  CPU65C02 *cpu = (CPU65C02 *) machine->cpu;
  
  cpu->A  = 0;  
  cpu->X  = 0;  
  cpu->Y  = 0;  
  cpu->S  = 0xff;
  cpu->P  = P_UNKNOWN | P_INTERRUPT;   /* 65C02 reset: I set, D cleared */
  cpu->waiting = 0;
  cpu->stopped = 0;
  cpu->PC = lea_ind(machine, 0xfffc);
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
}
