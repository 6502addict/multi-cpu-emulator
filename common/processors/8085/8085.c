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
#include "8085.h"

static Opcode optable[] = {
  // 00 - 0F
  { "NOP",       4, 1, A_IMP,   }, /* 0x00 */
  { "LXI  B,",  10, 3, A_IMM16, }, /* 0x01 */
  { "STAX B",    7, 1, A_IMP,   }, /* 0x02 */
  { "INX  B",    6, 1, A_IMP,   }, /* 0x03 */
  { "INR  B",    4, 1, A_IMP,   }, /* 0x04 */
  { "DCR  B",    4, 1, A_IMP,   }, /* 0x05 */
  { "MVI  B,",   7, 2, A_IMM8,  }, /* 0x06 */
  { "RLC",       4, 1, A_IMP,   }, /* 0x07 */
  { "*NOP",      4, 1, A_IMP,   }, /* 0x08 */
  { "DAD  B",   10, 1, A_IMP,   }, /* 0x09 */
  { "LDAX B",    7, 1, A_IMP,   }, /* 0x0a */
  { "DCX  B",    6, 1, A_IMP,   }, /* 0x0b */
  { "INR  C",    4, 1, A_IMP,   }, /* 0x0c */
  { "DCR  C",    4, 1, A_IMP,   }, /* 0x0d */
  { "MVI  C,",   7, 2, A_IMM8,  }, /* 0x0e */
  { "RRC",       4, 1, A_IMP,   }, /* 0x0f */

  // 10 - 1F
  { "*NOP",      4, 1, A_IMP,   }, /* 0x10 */
  { "LXI  D,",  10, 3, A_IMM16, }, /* 0x11 */
  { "STAX D",    7, 1, A_IMP,   }, /* 0x12 */
  { "INX  D",    6, 1, A_IMP,   }, /* 0x13 */
  { "INR  D",    4, 1, A_IMP,   }, /* 0x14 */
  { "DCR  D",    4, 1, A_IMP,   }, /* 0x15 */
  { "MVI  D,",   7, 2, A_IMM8,  }, /* 0x16 */
  { "RAL",       4, 1, A_IMP,   }, /* 0x17 */
  { "*NOP",      4, 1, A_IMP,   }, /* 0x18 */
  { "DAD  D",   10, 1, A_IMP,   }, /* 0x19 */
  { "LDAX D",    7, 1, A_IMP,   }, /* 0x1a */
  { "DCX  D",    6, 1, A_IMP,   }, /* 0x1b */
  { "INR  E",    4, 1, A_IMP,   }, /* 0x1c */
  { "DCR  E",    4, 1, A_IMP,   }, /* 0x1d */
  { "MVI  E,",   7, 2, A_IMM8,  }, /* 0x1e */
  { "RAR",       4, 1, A_IMP,   }, /* 0x1f */

  // 20 - 2F
  { "RIM",       4, 1, A_IMP,   }, /* 0x20 */
  { "LXI  H,",  10, 3, A_IMM16, }, /* 0x21 */
  { "SHLD ",    16, 3, A_ABS,   }, /* 0x22 */
  { "INX  H",    6, 1, A_IMP,   }, /* 0x23 */
  { "INR  H",    4, 1, A_IMP,   }, /* 0x24 */
  { "DCR  H",    4, 1, A_IMP,   }, /* 0x25 */
  { "MVI  H,",   7, 2, A_IMM8,  }, /* 0x26 */
  { "DAA",       4, 1, A_IMP,   }, /* 0x27 */
  { "*NOP",      4, 1, A_IMP,   }, /* 0x28 */
  { "DAD  H",   10, 1, A_IMP,   }, /* 0x29 */
  { "LHLD ",    16, 3, A_ABS,   }, /* 0x2a */
  { "DCX  H",    6, 1, A_IMP,   }, /* 0x2b */
  { "INR  L",    4, 1, A_IMP,   }, /* 0x2c */
  { "DCR  L",    4, 1, A_IMP,   }, /* 0x2d */
  { "MVI  L,",   7, 2, A_IMM8,  }, /* 0x2e */
  { "CMA",       4, 1, A_IMP,   }, /* 0x2f */

  // 30 - 3F
  { "SIM",       4, 1, A_IMP,   }, /* 0x30 */
  { "LXI  SP,", 10, 3, A_IMM16, }, /* 0x31 */
  { "STA  ",    13, 3, A_ABS,   }, /* 0x32 */
  { "INX  SP",   6, 1, A_IMP,   }, /* 0x33 */
  { "INR  M",   10, 1, A_IMP,   }, /* 0x34 */
  { "DCR  M",   10, 1, A_IMP,   }, /* 0x35 */
  { "MVI  M,",  10, 2, A_IMM8,  }, /* 0x36 */
  { "STC",       4, 1, A_IMP,   }, /* 0x37 */
  { "*NOP",      4, 1, A_IMP,   }, /* 0x38 */
  { "DAD  SP",  10, 1, A_IMP,   }, /* 0x39 */
  { "LDA  ",    13, 3, A_ABS,   }, /* 0x3a */
  { "DCX  SP",   6, 1, A_IMP,   }, /* 0x3b */
  { "INR  A",    4, 1, A_IMP,   }, /* 0x3c */
  { "DCR  A",    4, 1, A_IMP,   }, /* 0x3d */
  { "MVI  A,",   7, 2, A_IMM8,  }, /* 0x3e */
  { "CMC",       4, 1, A_IMP,   }, /* 0x3f */

  // 40 - 4F
  { "MOV  B,B",  4, 1, A_IMP,   }, /* 0x40 */
  { "MOV  B,C",  4, 1, A_IMP,   }, /* 0x41 */
  { "MOV  B,D",  4, 1, A_IMP,   }, /* 0x42 */
  { "MOV  B,E",  4, 1, A_IMP,   }, /* 0x43 */
  { "MOV  B,H",  4, 1, A_IMP,   }, /* 0x44 */
  { "MOV  B,L",  4, 1, A_IMP,   }, /* 0x45 */
  { "MOV  B,M",  7, 1, A_IMP,   }, /* 0x46 */
  { "MOV  B,A",  4, 1, A_IMP,   }, /* 0x47 */
  { "MOV  C,B",  4, 1, A_IMP,   }, /* 0x48 */
  { "MOV  C,C",  4, 1, A_IMP,   }, /* 0x49 */
  { "MOV  C,D",  4, 1, A_IMP,   }, /* 0x4a */
  { "MOV  C,E",  4, 1, A_IMP,   }, /* 0x4b */
  { "MOV  C,H",  4, 1, A_IMP,   }, /* 0x4c */
  { "MOV  C,L",  4, 1, A_IMP,   }, /* 0x4d */
  { "MOV  C,M",  7, 1, A_IMP,   }, /* 0x4e */
  { "MOV  C,A",  4, 1, A_IMP,   }, /* 0x4f */

  // 50 - 5F
  { "MOV  D,B",  4, 1, A_IMP,   }, /* 0x50 */
  { "MOV  D,C",  4, 1, A_IMP,   }, /* 0x51 */
  { "MOV  D,D",  4, 1, A_IMP,   }, /* 0x52 */
  { "MOV  D,E",  4, 1, A_IMP,   }, /* 0x53 */
  { "MOV  D,H",  4, 1, A_IMP,   }, /* 0x54 */
  { "MOV  D,L",  4, 1, A_IMP,   }, /* 0x55 */
  { "MOV  D,M",  7, 1, A_IMP,   }, /* 0x56 */
  { "MOV  D,A",  4, 1, A_IMP,   }, /* 0x57 */
  { "MOV  E,B",  4, 1, A_IMP,   }, /* 0x58 */
  { "MOV  E,C",  4, 1, A_IMP,   }, /* 0x59 */
  { "MOV  E,D",  4, 1, A_IMP,   }, /* 0x5a */
  { "MOV  E,E",  4, 1, A_IMP,   }, /* 0x5b */
  { "MOV  E,H",  4, 1, A_IMP,   }, /* 0x5c */
  { "MOV  E,L",  4, 1, A_IMP,   }, /* 0x5d */
  { "MOV  E,M",  7, 1, A_IMP,   }, /* 0x5e */
  { "MOV  E,A",  4, 1, A_IMP,   }, /* 0x5f */

  // 60 - 6F
  { "MOV  H,B",  4, 1, A_IMP,   }, /* 0x60 */
  { "MOV  H,C",  4, 1, A_IMP,   }, /* 0x61 */
  { "MOV  H,D",  4, 1, A_IMP,   }, /* 0x62 */
  { "MOV  H,E",  4, 1, A_IMP,   }, /* 0x63 */
  { "MOV  H,H",  4, 1, A_IMP,   }, /* 0x64 */
  { "MOV  H,L",  4, 1, A_IMP,   }, /* 0x65 */
  { "MOV  H,M",  7, 1, A_IMP,   }, /* 0x66 */
  { "MOV  H,A",  4, 1, A_IMP,   }, /* 0x67 */
  { "MOV  L,B",  4, 1, A_IMP,   }, /* 0x68 */
  { "MOV  L,C",  4, 1, A_IMP,   }, /* 0x69 */
  { "MOV  L,D",  4, 1, A_IMP,   }, /* 0x6a */
  { "MOV  L,E",  4, 1, A_IMP,   }, /* 0x6b */
  { "MOV  L,H",  4, 1, A_IMP,   }, /* 0x6c */
  { "MOV  L,L",  4, 1, A_IMP,   }, /* 0x6d */
  { "MOV  L,M",  7, 1, A_IMP,   }, /* 0x6e */
  { "MOV  L,A",  4, 1, A_IMP,   }, /* 0x6f */

  // 70 - 7F
  { "MOV  M,B",  7, 1, A_IMP,   }, /* 0x70 */
  { "MOV  M,C",  7, 1, A_IMP,   }, /* 0x71 */
  { "MOV  M,D",  7, 1, A_IMP,   }, /* 0x72 */
  { "MOV  M,E",  7, 1, A_IMP,   }, /* 0x73 */
  { "MOV  M,H",  7, 1, A_IMP,   }, /* 0x74 */
  { "MOV  M,L",  7, 1, A_IMP,   }, /* 0x75 */
  { "HLT",       5, 1, A_IMP,   }, /* 0x76 */
  { "MOV  M,A",  7, 1, A_IMP,   }, /* 0x77 */
  { "MOV  A,B",  4, 1, A_IMP,   }, /* 0x78 */
  { "MOV  A,C",  4, 1, A_IMP,   }, /* 0x79 */
  { "MOV  A,D",  4, 1, A_IMP,   }, /* 0x7a */
  { "MOV  A,E",  4, 1, A_IMP,   }, /* 0x7b */
  { "MOV  A,H",  4, 1, A_IMP,   }, /* 0x7c */
  { "MOV  A,L",  4, 1, A_IMP,   }, /* 0x7d */
  { "MOV  A,M",  7, 1, A_IMP,   }, /* 0x7e */
  { "MOV  A,A",  4, 1, A_IMP,   }, /* 0x7f */

  // 80 - 8F
  { "ADD  B",    4, 1, A_IMP,   }, /* 0x80 */
  { "ADD  C",    4, 1, A_IMP,   }, /* 0x81 */
  { "ADD  D",    4, 1, A_IMP,   }, /* 0x82 */
  { "ADD  E",    4, 1, A_IMP,   }, /* 0x83 */
  { "ADD  H",    4, 1, A_IMP,   }, /* 0x84 */
  { "ADD  L",    4, 1, A_IMP,   }, /* 0x85 */
  { "ADD  M",    7, 1, A_IMP,   }, /* 0x86 */
  { "ADD  A",    4, 1, A_IMP,   }, /* 0x87 */
  { "ADC  B",    4, 1, A_IMP,   }, /* 0x88 */
  { "ADC  C",    4, 1, A_IMP,   }, /* 0x89 */
  { "ADC  D",    4, 1, A_IMP,   }, /* 0x8a */
  { "ADC  E",    4, 1, A_IMP,   }, /* 0x8b */
  { "ADC  H",    4, 1, A_IMP,   }, /* 0x8c */
  { "ADC  L",    4, 1, A_IMP,   }, /* 0x8d */
  { "ADC  M",    7, 1, A_IMP,   }, /* 0x8e */
  { "ADC  A",    4, 1, A_IMP,   }, /* 0x8f */

  // 90 - 9F
  { "SUB  B",    4, 1, A_IMP,   }, /* 0x90 */
  { "SUB  C",    4, 1, A_IMP,   }, /* 0x91 */
  { "SUB  D",    4, 1, A_IMP,   }, /* 0x92 */
  { "SUB  E",    4, 1, A_IMP,   }, /* 0x93 */
  { "SUB  H",    4, 1, A_IMP,   }, /* 0x94 */
  { "SUB  L",    4, 1, A_IMP,   }, /* 0x95 */
  { "SUB  M",    7, 1, A_IMP,   }, /* 0x96 */
  { "SUB  A",    4, 1, A_IMP,   }, /* 0x97 */
  { "SBB  B",    4, 1, A_IMP,   }, /* 0x98 */
  { "SBB  C",    4, 1, A_IMP,   }, /* 0x99 */
  { "SBB  D",    4, 1, A_IMP,   }, /* 0x9a */
  { "SBB  E",    4, 1, A_IMP,   }, /* 0x9b */
  { "SBB  H",    4, 1, A_IMP,   }, /* 0x9c */
  { "SBB  L",    4, 1, A_IMP,   }, /* 0x9d */
  { "SBB  M",    7, 1, A_IMP,   }, /* 0x9e */
  { "SBB  A",    4, 1, A_IMP,   }, /* 0x9f */

  // A0 - AF
  { "ANA  B",    4, 1, A_IMP,   }, /* 0xa0 */
  { "ANA  C",    4, 1, A_IMP,   }, /* 0xa1 */
  { "ANA  D",    4, 1, A_IMP,   }, /* 0xa2 */
  { "ANA  E",    4, 1, A_IMP,   }, /* 0xa3 */
  { "ANA  H",    4, 1, A_IMP,   }, /* 0xa4 */
  { "ANA  L",    4, 1, A_IMP,   }, /* 0xa5 */
  { "ANA  M",    7, 1, A_IMP,   }, /* 0xa6 */
  { "ANA  A",    4, 1, A_IMP,   }, /* 0xa7 */
  { "XRA  B",    4, 1, A_IMP,   }, /* 0xa8 */
  { "XRA  C",    4, 1, A_IMP,   }, /* 0xa9 */
  { "XRA  D",    4, 1, A_IMP,   }, /* 0xaa */
  { "XRA  E",    4, 1, A_IMP,   }, /* 0xab */
  { "XRA  H",    4, 1, A_IMP,   }, /* 0xac */
  { "XRA  L",    4, 1, A_IMP,   }, /* 0xad */
  { "XRA  M",    7, 1, A_IMP,   }, /* 0xae */
  { "XRA  A",    4, 1, A_IMP,   }, /* 0xaf */

  // B0 - BF
  { "ORA  B",    4, 1, A_IMP,   }, /* 0xb0 */
  { "ORA  C",    4, 1, A_IMP,   }, /* 0xb1 */
  { "ORA  D",    4, 1, A_IMP,   }, /* 0xb2 */
  { "ORA  E",    4, 1, A_IMP,   }, /* 0xb3 */
  { "ORA  H",    4, 1, A_IMP,   }, /* 0xb4 */
  { "ORA  L",    4, 1, A_IMP,   }, /* 0xb5 */
  { "ORA  M",    7, 1, A_IMP,   }, /* 0xb6 */
  { "ORA  A",    4, 1, A_IMP,   }, /* 0xb7 */
  { "CMP  B",    4, 1, A_IMP,   }, /* 0xb8 */
  { "CMP  C",    4, 1, A_IMP,   }, /* 0xb9 */
  { "CMP  D",    4, 1, A_IMP,   }, /* 0xba */
  { "CMP  E",    4, 1, A_IMP,   }, /* 0xbb */
  { "CMP  H",    4, 1, A_IMP,   }, /* 0xbc */
  { "CMP  L",    4, 1, A_IMP,   }, /* 0xbd */
  { "CMP  M",    7, 1, A_IMP,   }, /* 0xbe */
  { "CMP  A",    4, 1, A_IMP,   }, /* 0xbf */

  // C0 - CF
  { "RNZ",       6, 1, A_IMP,   }, /* 0xc0 */
  { "POP  B",   10, 1, A_IMP,   }, /* 0xc1 */
  { "JNZ  ",     7, 3, A_ABS,   }, /* 0xc2 */
  { "JMP  ",    10, 3, A_ABS,   }, /* 0xc3 */
  { "CNZ  ",     9, 3, A_ABS,   }, /* 0xc4 */
  { "PUSH B",   12, 1, A_IMP,   }, /* 0xc5 */
  { "ADI  ",     7, 2, A_IMM8,  }, /* 0xc6 */
  { "RST  0",   12, 1, A_RST,   }, /* 0xc7 */
  { "RZ",        6, 1, A_IMP,   }, /* 0xc8 */
  { "RET",      10, 1, A_IMP,   }, /* 0xc9 */
  { "JZ   ",     7, 3, A_ABS,   }, /* 0xca */
  { "*NOP",      4, 1, A_IMP,   }, /* 0xcb */
  { "CZ   ",     9, 3, A_ABS,   }, /* 0xcc */
  { "CALL ",    18, 3, A_ABS,   }, /* 0xcd */
  { "ACI  ",     7, 2, A_IMM8,  }, /* 0xce */
  { "RST  1",   12, 1, A_RST,   }, /* 0xcf */

  // D0 - DF
  { "RNC",       6, 1, A_IMP,   }, /* 0xd0 */
  { "POP  D",   10, 1, A_IMP,   }, /* 0xd1 */
  { "JNC  ",     7, 3, A_ABS,   }, /* 0xd2 */
  { "OUT  ",    10, 2, A_IMM8,  }, /* 0xd3 */
  { "CNC  ",     9, 3, A_ABS,   }, /* 0xd4 */
  { "PUSH D",   12, 1, A_IMP,   }, /* 0xd5 */
  { "SUI  ",     7, 2, A_IMM8,  }, /* 0xd6 */
  { "RST  2",   12, 1, A_RST,   }, /* 0xd7 */
  { "RC",        6, 1, A_IMP,   }, /* 0xd8 */
  { "*NOP",      4, 1, A_IMP,   }, /* 0xd9 */
  { "JC   ",     7, 3, A_ABS,   }, /* 0xda */
  { "IN   ",    10, 2, A_IMM8,  }, /* 0xdb */
  { "CC   ",     9, 3, A_ABS,   }, /* 0xdc */
  { "*NOP",      4, 1, A_IMP,   }, /* 0xdd */
  { "SBI  ",     7, 2, A_IMM8,  }, /* 0xde */
  { "RST  3",   12, 1, A_RST,   }, /* 0xdf */

  // E0 - EF
  { "RPO",       6, 1, A_IMP,   }, /* 0xe0 */
  { "POP  H",   10, 1, A_IMP,   }, /* 0xe1 */
  { "JPO  ",     7, 3, A_ABS,   }, /* 0xe2 */
  { "XTHL",     16, 1, A_IMP,   }, /* 0xe3 */
  { "CPO  ",     9, 3, A_ABS,   }, /* 0xe4 */
  { "PUSH H",   12, 1, A_IMP,   }, /* 0xe5 */
  { "ANI  ",     7, 2, A_IMM8,  }, /* 0xe6 */
  { "RST  4",   12, 1, A_RST,   }, /* 0xe7 */
  { "RPE",       6, 1, A_IMP,   }, /* 0xe8 */
  { "PCHL",      6, 1, A_IMP,   }, /* 0xe9 */
  { "JPE  ",     7, 3, A_ABS,   }, /* 0xea */
  { "XCHG",      4, 1, A_IMP,   }, /* 0xeb */
  { "CPE  ",     9, 3, A_ABS,   }, /* 0xec */
  { "*NOP",      4, 1, A_IMP,   }, /* 0xed */
  { "XRI  ",     7, 2, A_IMM8,  }, /* 0xee */
  { "RST  5",   12, 1, A_RST,   }, /* 0xef */

  // F0 - FF
  { "RP",        6, 1, A_IMP,   }, /* 0xf0 */
  { "POP  PSW", 10, 1, A_IMP,   }, /* 0xf1 */
  { "JP   ",     7, 3, A_ABS,   }, /* 0xf2 */
  { "DI",        4, 1, A_IMP,   }, /* 0xf3 */
  { "CP   ",     9, 3, A_ABS,   }, /* 0xf4 */
  { "PUSH PSW", 12, 1, A_IMP,   }, /* 0xf5 */
  { "ORI  ",     7, 2, A_IMM8,  }, /* 0xf6 */
  { "RST  6",   12, 1, A_RST,   }, /* 0xf7 */
  { "RM",        6, 1, A_IMP,   }, /* 0xf8 */
  { "SPHL",      6, 1, A_IMP,   }, /* 0xf9 */
  { "JM   ",     7, 3, A_ABS,   }, /* 0xfa */
  { "EI",        4, 1, A_IMP,   }, /* 0xfb */
  { "CM   ",     9, 3, A_ABS,   }, /* 0xfc */
  { "*NOP",      4, 1, A_IMP,   }, /* 0xfd */
  { "CPI  ",     7, 2, A_IMM8,  }, /* 0xfe */
  { "RST  7",   12, 1, A_RST,   }, /* 0xff */
};

/* Assembler lookup table: "MNEMONIC" or "MNEMONIC:OPERAND" */
Instruction instructiontable8085[] = {
  { "ACI",      0xce }, { "ADC:A",    0x8f }, { "ADC:B",    0x88 }, { "ADC:C",    0x89 },
  { "ADC:D",    0x8a }, { "ADC:E",    0x8b }, { "ADC:H",    0x8c }, { "ADC:L",    0x8d },
  { "ADC:M",    0x8e }, { "ADD:A",    0x87 }, { "ADD:B",    0x80 }, { "ADD:C",    0x81 },
  { "ADD:D",    0x82 }, { "ADD:E",    0x83 }, { "ADD:H",    0x84 }, { "ADD:L",    0x85 },
  { "ADD:M",    0x86 }, { "ADI",      0xc6 }, { "ANA:A",    0xa7 }, { "ANA:B",    0xa0 },
  { "ANA:C",    0xa1 }, { "ANA:D",    0xa2 }, { "ANA:E",    0xa3 }, { "ANA:H",    0xa4 },
  { "ANA:L",    0xa5 }, { "ANA:M",    0xa6 }, { "ANI",      0xe6 }, { "CALL",     0xcd },
  { "CC",       0xdc }, { "CM",       0xfc }, { "CMA",      0x2f }, { "CMC",      0x3f },
  { "CMP:A",    0xbf }, { "CMP:B",    0xb8 }, { "CMP:C",    0xb9 }, { "CMP:D",    0xba },
  { "CMP:E",    0xbb }, { "CMP:H",    0xbc }, { "CMP:L",    0xbd }, { "CMP:M",    0xbe },
  { "CNC",      0xd4 }, { "CNZ",      0xc4 }, { "CP",       0xf4 }, { "CPE",      0xec },
  { "CPI",      0xfe }, { "CPO",      0xe4 }, { "CZ",       0xcc }, { "DAA",      0x27 },
  { "DAD:B",    0x09 }, { "DAD:D",    0x19 }, { "DAD:H",    0x29 }, { "DAD:SP",   0x39 },
  { "DCR:A",    0x3d }, { "DCR:B",    0x05 }, { "DCR:C",    0x0d }, { "DCR:D",    0x15 },
  { "DCR:E",    0x1d }, { "DCR:H",    0x25 }, { "DCR:L",    0x2d }, { "DCR:M",    0x35 },
  { "DCX:B",    0x0b }, { "DCX:D",    0x1b }, { "DCX:H",    0x2b }, { "DCX:SP",   0x3b },
  { "DI",       0xf3 }, { "EI",       0xfb }, { "HLT",      0x76 }, { "IN",       0xdb },
  { "INR:A",    0x3c }, { "INR:B",    0x04 }, { "INR:C",    0x0c }, { "INR:D",    0x14 },
  { "INR:E",    0x1c }, { "INR:H",    0x24 }, { "INR:L",    0x2c }, { "INR:M",    0x34 },
  { "INX:B",    0x03 }, { "INX:D",    0x13 }, { "INX:H",    0x23 }, { "INX:SP",   0x33 },
  { "JC",       0xda }, { "JM",       0xfa }, { "JMP",      0xc3 }, { "JNC",      0xd2 },
  { "JNZ",      0xc2 }, { "JP",       0xf2 }, { "JPE",      0xea }, { "JPO",      0xe2 },
  { "JZ",       0xca }, { "LDA",      0x3a }, { "LDAX:B",   0x0a }, { "LDAX:D",   0x1a },
  { "LHLD",     0x2a }, { "LXI:B",    0x01 }, { "LXI:D",    0x11 }, { "LXI:H",    0x21 },
  { "LXI:SP",   0x31 }, { "MOV:A,A",  0x7f }, { "MOV:A,B",  0x78 }, { "MOV:A,C",  0x79 },
  { "MOV:A,D",  0x7a }, { "MOV:A,E",  0x7b }, { "MOV:A,H",  0x7c }, { "MOV:A,L",  0x7d },
  { "MOV:A,M",  0x7e }, { "MOV:B,A",  0x47 }, { "MOV:B,B",  0x40 }, { "MOV:B,C",  0x41 },
  { "MOV:B,D",  0x42 }, { "MOV:B,E",  0x43 }, { "MOV:B,H",  0x44 }, { "MOV:B,L",  0x45 },
  { "MOV:B,M",  0x46 }, { "MOV:C,A",  0x4f }, { "MOV:C,B",  0x48 }, { "MOV:C,C",  0x49 },
  { "MOV:C,D",  0x4a }, { "MOV:C,E",  0x4b }, { "MOV:C,H",  0x4c }, { "MOV:C,L",  0x4d },
  { "MOV:C,M",  0x4e }, { "MOV:D,A",  0x57 }, { "MOV:D,B",  0x50 }, { "MOV:D,C",  0x51 },
  { "MOV:D,D",  0x52 }, { "MOV:D,E",  0x53 }, { "MOV:D,H",  0x54 }, { "MOV:D,L",  0x55 },
  { "MOV:D,M",  0x56 }, { "MOV:E,A",  0x5f }, { "MOV:E,B",  0x58 }, { "MOV:E,C",  0x59 },
  { "MOV:E,D",  0x5a }, { "MOV:E,E",  0x5b }, { "MOV:E,H",  0x5c }, { "MOV:E,L",  0x5d },
  { "MOV:E,M",  0x5e }, { "MOV:H,A",  0x67 }, { "MOV:H,B",  0x60 }, { "MOV:H,C",  0x61 },
  { "MOV:H,D",  0x62 }, { "MOV:H,E",  0x63 }, { "MOV:H,H",  0x64 }, { "MOV:H,L",  0x65 },
  { "MOV:H,M",  0x66 }, { "MOV:L,A",  0x6f }, { "MOV:L,B",  0x68 }, { "MOV:L,C",  0x69 },
  { "MOV:L,D",  0x6a }, { "MOV:L,E",  0x6b }, { "MOV:L,H",  0x6c }, { "MOV:L,L",  0x6d },
  { "MOV:L,M",  0x6e }, { "MOV:M,A",  0x77 }, { "MOV:M,B",  0x70 }, { "MOV:M,C",  0x71 },
  { "MOV:M,D",  0x72 }, { "MOV:M,E",  0x73 }, { "MOV:M,H",  0x74 }, { "MOV:M,L",  0x75 },
  { "MVI:A",    0x3e }, { "MVI:B",    0x06 }, { "MVI:C",    0x0e }, { "MVI:D",    0x16 },
  { "MVI:E",    0x1e }, { "MVI:H",    0x26 }, { "MVI:L",    0x2e }, { "MVI:M",    0x36 },
  { "NOP",      0x00 }, { "ORA:A",    0xb7 }, { "ORA:B",    0xb0 }, { "ORA:C",    0xb1 },
  { "ORA:D",    0xb2 }, { "ORA:E",    0xb3 }, { "ORA:H",    0xb4 }, { "ORA:L",    0xb5 },
  { "ORA:M",    0xb6 }, { "ORI",      0xf6 }, { "OUT",      0xd3 }, { "PCHL",     0xe9 },
  { "POP:B",    0xc1 }, { "POP:D",    0xd1 }, { "POP:H",    0xe1 }, { "POP:PSW",  0xf1 },
  { "PUSH:B",   0xc5 }, { "PUSH:D",   0xd5 }, { "PUSH:H",   0xe5 }, { "PUSH:PSW", 0xf5 },
  { "RAL",      0x17 }, { "RAR",      0x1f }, { "RC",       0xd8 }, { "RET",      0xc9 },
  { "RIM",      0x20 },
  { "RLC",      0x07 }, { "RM",       0xf8 }, { "RNC",      0xd0 }, { "RNZ",      0xc0 },
  { "RP",       0xf0 }, { "RPE",      0xe8 }, { "RPO",      0xe0 }, { "RRC",      0x0f },
  { "RST:0",    0xc7 }, { "RST:1",    0xcf }, { "RST:2",    0xd7 }, { "RST:3",    0xdf },
  { "RST:4",    0xe7 }, { "RST:5",    0xef }, { "RST:6",    0xf7 }, { "RST:7",    0xff },
  { "RZ",       0xc8 }, { "SBB:A",    0x9f }, { "SBB:B",    0x98 }, { "SBB:C",    0x99 },
  { "SBB:D",    0x9a }, { "SBB:E",    0x9b }, { "SBB:H",    0x9c }, { "SBB:L",    0x9d },
  { "SBB:M",    0x9e }, { "SBI",      0xde }, { "SHLD",     0x22 },
  { "SIM",      0x30 }, { "SPHL",     0xf9 },
  { "STA",      0x32 }, { "STAX:B",   0x02 }, { "STAX:D",   0x12 }, { "STC",      0x37 },
  { "SUB:A",    0x97 }, { "SUB:B",    0x90 }, { "SUB:C",    0x91 }, { "SUB:D",    0x92 },
  { "SUB:E",    0x93 }, { "SUB:H",    0x94 }, { "SUB:L",    0x95 }, { "SUB:M",    0x96 },
  { "SUI",      0xd6 }, { "XCHG",     0xeb }, { "XRA:A",    0xaf }, { "XRA:B",    0xa8 },
  { "XRA:C",    0xa9 }, { "XRA:D",    0xaa }, { "XRA:E",    0xab }, { "XRA:H",    0xac },
  { "XRA:L",    0xad }, { "XRA:M",    0xae }, { "XRI",      0xee }, { "XTHL",     0xe3 },
  { "",         0x00 }
};

/* Precomputed even-parity table (1 = even number of set bits) */
static const uint8_t parity_table[256] = {
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1, 0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0, 1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0, 1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1, 0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0, 1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1,
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1, 0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1, 0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0,
  0,1,1,0,1,0,0,1,1,0,0,1,0,1,1,0, 1,0,0,1,0,1,1,0,0,1,1,0,1,0,0,1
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

Processor cpu8085 = {
  "8085",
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
  return &cpu8085;
}

/*
 * The byte that RIM puts in the accumulator (also available as register IM).
 * I7.5 is the latch, I6.5 and I5.5 are the pending request lines.
 * Right after a TRAP, the IE bit shows the value that IE had before the TRAP.
 */
static uint8_t
im_byte(Machine *machine) {
  CPU8080 *cpu   = (CPU8080 *) machine->cpu;
  CPU8085 *cpu85 = (CPU8085 *) machine->cpu;
  uint8_t  ie    = cpu85->trap_ie_valid ? cpu85->trap_ie_value : cpu->inte;
  uint8_t  value = 0;

  if (cpu85->sid)
    value |= RIM_SID;
  if (machine->pending & I_RST75)
    value |= RIM_I75;
  if (machine->pending & I_RST65)
    value |= RIM_I65;
  if (machine->pending & I_RST55)
    value |= RIM_I55;
  if (ie)
    value |= RIM_IE;
  if (cpu85->mask75)
    value |= RIM_M75;
  if (cpu85->mask65)
    value |= RIM_M65;
  if (cpu85->mask55)
    value |= RIM_M55;
  return value;
}

static int
attach(Machine *machine) {
  CPU8080 *cpu;
  CPU8085 *cpu85;

  machine->cpu = calloc(1, sizeof(CPU8085));
  assert(machine->cpu != NULL);
  cpu   = (CPU8080 *) machine->cpu;
  cpu85 = (CPU8085 *) machine->cpu;
  cpu->F = F_FIXED_SET;
  cpu85->mask55 = 1;
  cpu85->mask65 = 1;
  cpu85->mask75 = 1;
  return 0;
}

static int
detach(Machine *machine) {
  return 0;
}

static uint16_t
getreg(Machine *machine, const char *name) {
  CPU8080 *cpu = machine->cpu;
  uint8_t f = (cpu->F | F_FIXED_SET) & ~F_FIXED_CLR;

  if (strcasecmp(name, "PC") == 0)
    return cpu->PC;
  else if (strcasecmp(name, "SP") == 0)
    return cpu->SP;
  else if (strcasecmp(name, "A") == 0)
    return cpu->A;
  else if (strcasecmp(name, "F") == 0)
    return f;
  else if (strcasecmp(name, "B") == 0)
    return cpu->B;
  else if (strcasecmp(name, "C") == 0)
    return cpu->C;
  else if (strcasecmp(name, "D") == 0)
    return cpu->D;
  else if (strcasecmp(name, "E") == 0)
    return cpu->E;
  else if (strcasecmp(name, "H") == 0)
    return cpu->H;
  else if (strcasecmp(name, "L") == 0)
    return cpu->L;
  else if (strcasecmp(name, "AF") == 0 || strcasecmp(name, "PSW") == 0)
    return ((uint16_t) cpu->A << 8) | f;
  else if (strcasecmp(name, "BC") == 0)
    return ((uint16_t) cpu->B << 8) | cpu->C;
  else if (strcasecmp(name, "DE") == 0)
    return ((uint16_t) cpu->D << 8) | cpu->E;
  else if (strcasecmp(name, "HL") == 0)
    return ((uint16_t) cpu->H << 8) | cpu->L;
  else if (strcasecmp(name, "SID") == 0)
    return ((CPU8085 *) cpu)->sid;
  else if (strcasecmp(name, "SOD") == 0)
    return ((CPU8085 *) cpu)->sod;
  else if (strcasecmp(name, "IM") == 0)
    return im_byte(machine);
  else
    abort();
}

static void
setreg(Machine *machine, const char *name, const uint16_t value) {
  CPU8080 *cpu = machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    cpu->PC = value;
  else if (strcasecmp(name, "SP") == 0)
    cpu->SP = value;
  else if (strcasecmp(name, "A") == 0)
    cpu->A = value & 0xff;
  else if (strcasecmp(name, "F") == 0)
    cpu->F = (value | F_FIXED_SET) & ~F_FIXED_CLR;
  else if (strcasecmp(name, "B") == 0)
    cpu->B = value & 0xff;
  else if (strcasecmp(name, "C") == 0)
    cpu->C = value & 0xff;
  else if (strcasecmp(name, "D") == 0)
    cpu->D = value & 0xff;
  else if (strcasecmp(name, "E") == 0)
    cpu->E = value & 0xff;
  else if (strcasecmp(name, "H") == 0)
    cpu->H = value & 0xff;
  else if (strcasecmp(name, "L") == 0)
    cpu->L = value & 0xff;
  else if (strcasecmp(name, "AF") == 0 || strcasecmp(name, "PSW") == 0) {
    cpu->A = (value >> 8) & 0xff;
    cpu->F = (value | F_FIXED_SET) & ~F_FIXED_CLR;
  } else if (strcasecmp(name, "BC") == 0) {
    cpu->B = (value >> 8) & 0xff;
    cpu->C = value & 0xff;
  } else if (strcasecmp(name, "DE") == 0) {
    cpu->D = (value >> 8) & 0xff;
    cpu->E = value & 0xff;
  } else if (strcasecmp(name, "HL") == 0) {
    cpu->H = (value >> 8) & 0xff;
    cpu->L = value & 0xff;
  } else if (strcasecmp(name, "SID") == 0) {
    ((CPU8085 *) cpu)->sid = value & 1;
  } else if (strcasecmp(name, "SOD") == 0) {
    ((CPU8085 *) cpu)->sod = value & 1;
  } else
    abort();
}

static void
assm(Machine *machine, uint16_t start) {
  int i, value, done;
  char cmdline[512];
  int  cmdpos;
  char op[32];
  char param[64];
  char key[32];
  char *comma;
  uint8_t opcode;

  cmdline[0] = '\0';
  for (;;) {
    printf("%04X: ", start);
    fflush(stdout);
    if (fgets(cmdline, sizeof(cmdline), stdin) == NULL || feof(stdin))
      exit(0);
    if (cmdline[0] == '\0' || cmdline[0] == '\n')
      return;
    strupper(cmdline);
    cmdpos = 0;
    op[0] = '\0';
    GetString(cmdline, sizeof(cmdline), &cmdpos, op);
    param[0] = '\0';
    GetString(cmdline, sizeof(cmdline), &cmdpos, param);

    value = 0;
    strcpy(key, op);

    if (param[0] != '\0') {
      comma = strchr(param, ',');
      if (comma != NULL) {
        /* Two-operand forms: MOV D,S | MVI R,$VV | LXI RP,$AAAA */
        *comma = '\0';
        if (strcmp(op, "MOV") == 0) {
          sprintf(key, "%s:%s,%s", op, param, comma + 1);
        } else {
          sprintf(key, "%s:%s", op, param);
          if (*(comma + 1) == '$')
            sscanf(comma + 2, "%x", &value);
          else
            sscanf(comma + 1, "%x", &value);
        }
      } else if (param[0] == '$') {
        /* Immediate / address operand without register: JMP $AAAA, ADI $VV, etc. */
        sscanf(&param[1], "%x", &value);
      } else {
        /* Single register or RST number: ADD B, PUSH PSW, RST 7 */
        sprintf(key, "%s:%s", op, param);
      }
    }

    cmdline[0] = '\0';
    done = 0;
    for (i = 0; instructiontable8085[i].name[0] != '\0'; i++) {
      if (strcmp(key, instructiontable8085[i].name) == 0) {
        done = 1;
        opcode = instructiontable8085[i].opcode;
        MMUWrite(machine, start++, opcode);
        switch (optable[opcode].bytes) {
        case 2:
          MMUWrite(machine, start++, value & 0xff);
          break;
        case 3:
          MMUWrite(machine, start++, value & 0xff);
          MMUWrite(machine, start++, (value >> 8) & 0xff);
          break;
        default:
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
  CPU8080 *cpu = machine->cpu;
  uint8_t code;
  uint8_t byte1;
  uint8_t byte2;
  uint16_t offset;

  printf("%04X:%c ", addr, machine->breakpoints[addr] ? '*' : ' ');
  code = MMURead(machine, addr);
  switch (optable[code].adrmode) {
  case A_ILL:
  case A_IMP:
  case A_REG:
  case A_RST:
    printf("%02X        %-15s", code, optable[code].name);
    break;

  case A_IMM8:
    byte1 = MMURead(machine, addr + 1);
    printf("%02X %02X     %s$%02X", code, byte1, optable[code].name, byte1);
    /* Pad to match 15-char instruction column */
    {
      int len = (int) strlen(optable[code].name) + 3;
      while (len++ < 15) putchar(' ');
    }
    break;

  case A_IMM16:
  case A_ABS:
    byte1 = MMURead(machine, addr + 1);
    byte2 = MMURead(machine, addr + 2);
    offset = (byte2 << 8) | byte1;
    printf("%02X %02X %02X  %s$%04X", code, byte1, byte2, optable[code].name, offset);
    {
      int len = (int) strlen(optable[code].name) + 5;
      while (len++ < 15) putchar(' ');
    }
    break;
  }

  if (trace) {
    tmp[0] = (cpu->F & F_SIGN)     ? 'S' : '-';
    tmp[1] = (cpu->F & F_ZERO)     ? 'Z' : '-';
    tmp[2] = '-';
    tmp[3] = (cpu->F & F_AUXCARRY) ? 'A' : '-';
    tmp[4] = '-';
    tmp[5] = (cpu->F & F_PARITY)   ? 'P' : '-';
    tmp[6] = '-';
    tmp[7] = (cpu->F & F_CARRY)    ? 'C' : '-';
    tmp[8] = '\0';
    printf("PC=%04X%c A=%02X BC=%02X%02X DE=%02X%02X HL=%02X%02X SP=%04X F=%02X %s %d %llu",
           cpu->PC,
           machine->breakpoints[cpu->PC] ? '*' : ' ',
           cpu->A,
           cpu->B, cpu->C,
           cpu->D, cpu->E,
           cpu->H, cpu->L,
           cpu->SP,
           cpu->F,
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
  CPU8080 *cpu = machine->cpu;

  tmp[0] = (cpu->F & F_SIGN)     ? '1' : '0';
  tmp[1] = (cpu->F & F_ZERO)     ? '1' : '0';
  tmp[2] = '0';
  tmp[3] = (cpu->F & F_AUXCARRY) ? '1' : '0';
  tmp[4] = '0';
  tmp[5] = (cpu->F & F_PARITY)   ? '1' : '0';
  tmp[6] = '1';
  tmp[7] = (cpu->F & F_CARRY)    ? '1' : '0';
  tmp[8] = '\0';
  printf(" PC   A  BC   DE   HL   SP   SZ0A0P1C IE\n");
  printf("%04X%c %02X %02X%02X %02X%02X %02X%02X %04X %s %d  %d %llu\n",
         cpu->PC,
         machine->breakpoints[cpu->PC] ? '*' : ' ',
         cpu->A,
         cpu->B, cpu->C,
         cpu->D, cpu->E,
         cpu->H, cpu->L,
         cpu->SP,
         tmp,
         cpu->inte,
         machine->ticks,
         (unsigned long long) machine->clocks
         );
  printf("IM %02X  SID %d  SOD %d  masks 7.5:%d 6.5:%d 5.5:%d\n",
         im_byte(machine),
         ((CPU8085 *) cpu)->sid,
         ((CPU8085 *) cpu)->sod,
         ((CPU8085 *) cpu)->mask75,
         ((CPU8085 *) cpu)->mask65,
         ((CPU8085 *) cpu)->mask55);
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

/* IN and OUT go to the I/O ports of the machine (device.attach_io) */
static inline uint8_t do_in(Machine *machine, uint8_t port) {
  do_clock(machine);
  return IORead(machine, port);
}

static inline void do_out(Machine *machine, uint8_t port, uint8_t val) {
  do_clock(machine);
  IOWrite(machine, port, val);
}

static inline uint16_t get_hl(CPU8080 *cpu) {
  return ((uint16_t) cpu->H << 8) | cpu->L;
}

static inline uint16_t get_bc(CPU8080 *cpu) {
  return ((uint16_t) cpu->B << 8) | cpu->C;
}

static inline uint16_t get_de(CPU8080 *cpu) {
  return ((uint16_t) cpu->D << 8) | cpu->E;
}

static inline void set_hl(CPU8080 *cpu, uint16_t v) {
  cpu->H = (v >> 8) & 0xff;
  cpu->L = v & 0xff;
}

static inline void set_bc(CPU8080 *cpu, uint16_t v) {
  cpu->B = (v >> 8) & 0xff;
  cpu->C = v & 0xff;
}

static inline void set_de(CPU8080 *cpu, uint16_t v) {
  cpu->D = (v >> 8) & 0xff;
  cpu->E = v & 0xff;
}

static inline uint8_t fetch_byte(Machine *machine) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  return do_readbyte(machine, cpu->PC++);
}

static inline uint16_t fetch_word(Machine *machine) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  uint16_t lo = do_readbyte(machine, cpu->PC++);
  uint16_t hi = do_readbyte(machine, cpu->PC++);
  return (hi << 8) | lo;
}

static inline void do_push16(Machine *machine, uint16_t v) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  do_writebyte(machine, --cpu->SP, (v >> 8) & 0xff);
  do_writebyte(machine, --cpu->SP, v & 0xff);
}

static inline uint16_t do_pop16(Machine *machine) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  uint16_t lo = do_readbyte(machine, cpu->SP++);
  uint16_t hi = do_readbyte(machine, cpu->SP++);
  return (hi << 8) | lo;
}

static inline void do_adjust_szp(CPU8080 *cpu, uint8_t val) {
  cpu->F &= ~(F_SIGN | F_ZERO | F_PARITY);
  if (val & 0x80)
    cpu->F |= F_SIGN;
  if (val == 0)
    cpu->F |= F_ZERO;
  if (parity_table[val])
    cpu->F |= F_PARITY;
}

/*
 * Interrupt acceptance.  Every interrupt resets IE, wakes the CPU from HLT,
 * pushes PC and jumps to its vector (8085 datasheet, interrupt table).
 *
 * TODO: Once interrupt bus vectoring (INTA opcode / RST vector) is added to
 * Machine, fetch the instruction for INTR from Machine instead of defaulting
 * to RST 7 (0x0038).
 */
static void
do_interrupt(Machine *machine, uint16_t vector) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;

  cpu->halted = 0;
  cpu->inte = 0;
  do_push16(machine, cpu->PC);
  cpu->PC = vector;
}

/*
 * TRAP is not maskable.  The 8085 remembers the value that IE had before the
 * TRAP, so that the first RIM executed afterwards can still report it.
 */
static void
do_trap(Machine *machine) {
  CPU8080 *cpu   = (CPU8080 *) machine->cpu;
  CPU8085 *cpu85 = (CPU8085 *) machine->cpu;

  machine->pending &= ~I_NMI;
  cpu85->trap_ie_valid = 1;
  cpu85->trap_ie_value = cpu->inte;
  do_interrupt(machine, VECTOR_TRAP);
}

static void
do_rst75(Machine *machine) {
  machine->pending &= ~I_RST75;
  do_interrupt(machine, VECTOR_RST75);
}

static void
do_rst65(Machine *machine) {
  machine->pending &= ~I_RST65;
  do_interrupt(machine, VECTOR_RST65);
}

static void
do_rst55(Machine *machine) {
  machine->pending &= ~I_RST55;
  do_interrupt(machine, VECTOR_RST55);
}

static inline void
do_irq(Machine *machine) {
  machine->pending &= ~I_IRQ;
  do_interrupt(machine, VECTOR_INTR);   /* Default: RST 7 */
}


//---------------------------------------
//---------------------------------------
// ALU & instruction helpers

static inline void op_add(CPU8080 *cpu, uint8_t val, uint8_t cy) {
  uint16_t res = (uint16_t) cpu->A + val + cy;
  uint8_t  a = cpu->A;

  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY | F_CARRY);
  if (((a & 0x0f) + (val & 0x0f) + cy) > 0x0f)
    cpu->F |= F_AUXCARRY;
  if (res & 0x100)
    cpu->F |= F_CARRY;
  cpu->A = res & 0xff;
  do_adjust_szp(cpu, cpu->A);
}

static inline void op_sub(CPU8080 *cpu, uint8_t val, uint8_t cy) {
  uint16_t res = (uint16_t) cpu->A - val - cy;
  uint8_t  a = cpu->A;

  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY | F_CARRY);
  /* On 8080, AC on subtraction is set if there is NO borrow out of bit 3 */
  if (((int)(a & 0x0f) - (int)(val & 0x0f) - (int)cy) >= 0)
    cpu->F |= F_AUXCARRY;
  if (res & 0x100)
    cpu->F |= F_CARRY;
  cpu->A = res & 0xff;
  do_adjust_szp(cpu, cpu->A);
}

static inline void op_cmp(CPU8080 *cpu, uint8_t val) {
  uint16_t res = (uint16_t) cpu->A - val;
  uint8_t  a = cpu->A;

  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY | F_CARRY);
  if (((int)(a & 0x0f) - (int)(val & 0x0f)) >= 0)
    cpu->F |= F_AUXCARRY;
  if (res & 0x100)
    cpu->F |= F_CARRY;
  do_adjust_szp(cpu, res & 0xff);
}

static inline void op_ana(CPU8080 *cpu, uint8_t val) {
  uint8_t a = cpu->A;

  cpu->A = a & val;
  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY | F_CARRY);
  /* Intel 8085 always sets AC on ANA/ANI (8080 : OR of bit 3 of both operands).
   * Source : Intel 8080/8085 Assembly Language Programming Manual, page 1-11. */
  cpu->F |= F_AUXCARRY;
  do_adjust_szp(cpu, cpu->A);
}

static inline void op_xra(CPU8080 *cpu, uint8_t val) {
  cpu->A ^= val;
  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY | F_CARRY);
  do_adjust_szp(cpu, cpu->A);
}

static inline void op_ora(CPU8080 *cpu, uint8_t val) {
  cpu->A |= val;
  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY | F_CARRY);
  do_adjust_szp(cpu, cpu->A);
}

static inline uint8_t op_inr(CPU8080 *cpu, uint8_t val) {
  uint8_t res = val + 1;

  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY);
  if ((val & 0x0f) == 0x0f)
    cpu->F |= F_AUXCARRY;
  do_adjust_szp(cpu, res);
  return res;
}

static inline uint8_t op_dcr(CPU8080 *cpu, uint8_t val) {
  uint8_t res = val - 1;

  cpu->F &= ~(F_SIGN | F_ZERO | F_AUXCARRY | F_PARITY);
  /* Set AC when no borrow from bit 4 (i.e. low nibble wasn't 0x0) */
  if ((val & 0x0f) != 0x00)
    cpu->F |= F_AUXCARRY;
  do_adjust_szp(cpu, res);
  return res;
}

static inline void op_dad(Machine *machine, uint16_t rp) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  uint32_t res = (uint32_t) get_hl(cpu) + rp;

  do_clock(machine);
  do_clock(machine);
  cpu->F &= ~F_CARRY;
  if (res & 0x10000)
    cpu->F |= F_CARRY;
  set_hl(cpu, res & 0xffff);
}

static inline void op_daa(CPU8080 *cpu) {
  uint8_t add = 0;
  uint8_t cy = cpu->F & F_CARRY;

  if ((cpu->F & F_AUXCARRY) || (cpu->A & 0x0f) > 9)
    add |= 0x06;
  if (cy || (cpu->A >> 4) > 9 || ((cpu->A >> 4) >= 9 && (cpu->A & 0x0f) > 9)) {
    add |= 0x60;
    cy = F_CARRY;
  }
  op_add(cpu, add, 0);
  if (cy)
    cpu->F |= F_CARRY;
}

static inline void op_call_cond(Machine *machine, int cond) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  uint16_t addr = fetch_word(machine);

  if (cond) {
    do_push16(machine, cpu->PC);
    cpu->PC = addr;
  }
}

static inline void op_ret_cond(Machine *machine, int cond) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;

  do_clock(machine);
  if (cond)
    cpu->PC = do_pop16(machine);
}

static inline void op_jmp_cond(Machine *machine, int cond) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;
  uint16_t addr = fetch_word(machine);

  if (cond)
    cpu->PC = addr;
}

static inline void op_rst(Machine *machine, uint16_t vec) {
  CPU8080 *cpu = (CPU8080 *) machine->cpu;

  do_push16(machine, cpu->PC);
  cpu->PC = vec;
}


//---------------------------------------
//---------------------------------------

static void
exec(Machine *machine) {
  CPU8080 *cpu   = (CPU8080 *) machine->cpu;
  CPU8085 *cpu85 = (CPU8085 *) machine->cpu;
  uint16_t addr, val16;
  uint8_t  op, tmp, cy;
  uint8_t  enable_after;   /* IE is set after this instruction (delayed EI) */

  machine->clocks += machine->ticks;
  machine->ticks = 0;

  enable_after = cpu85->ei_delay;
  cpu85->ei_delay = 0;

  if (machine->pending & I_NMI) {      /* TRAP */
    do_trap(machine);
    enable_after = 0;
  }
  if (machine->pending & I_SERVICE) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }
  /* priority : TRAP, RST 7.5, RST 6.5, RST 5.5, INTR */
  if (cpu->inte) {
    if ((machine->pending & I_RST75) && !cpu85->mask75)
      do_rst75(machine);
    else if ((machine->pending & I_RST65) && !cpu85->mask65)
      do_rst65(machine);
    else if ((machine->pending & I_RST55) && !cpu85->mask55)
      do_rst55(machine);
    else if (machine->pending & I_IRQ)
      do_irq(machine);
  }

  if (cpu->halted) {
    do_clock(machine);
    return;
  }

  op = do_readbyte(machine, cpu->PC++);
  machine->opcode_stats[op]++;
  machine->opcode_count++;

  switch (op) {
  /* 0x00 - 0x0F */
  case 0x00: /* NOP */
  /* the undocumented opcodes are plain NOPs (no halt, no message) */
  case 0x08: /* *NOP */
  case 0xCB: /* *NOP (JMP on the Z80 side, not documented on the 8080) */
  case 0xD9: /* *NOP (RET) */
  case 0xDD: /* *NOP (CALL) */
  case 0xED: /* *NOP (CALL) */
  case 0xFD: /* *NOP (CALL) */
    break;
  case 0x01: /* LXI B,d16 */
    set_bc(cpu, fetch_word(machine));
    break;
  case 0x02: /* STAX B */
    do_writebyte(machine, get_bc(cpu), cpu->A);
    break;
  case 0x03: /* INX B */
    do_clock(machine);
    set_bc(cpu, get_bc(cpu) + 1);
    break;
  case 0x04: /* INR B */
    cpu->B = op_inr(cpu, cpu->B);
    break;
  case 0x05: /* DCR B */
    cpu->B = op_dcr(cpu, cpu->B);
    break;
  case 0x06: /* MVI B,d8 */
    cpu->B = fetch_byte(machine);
    break;
  case 0x07: /* RLC */
    cy = (cpu->A >> 7) & 1;
    cpu->A = (cpu->A << 1) | cy;
    cpu->F = (cpu->F & ~F_CARRY) | cy;
    break;
  case 0x09: /* DAD B */
    op_dad(machine, get_bc(cpu));
    break;
  case 0x0A: /* LDAX B */
    cpu->A = do_readbyte(machine, get_bc(cpu));
    break;
  case 0x0B: /* DCX B */
    do_clock(machine);
    set_bc(cpu, get_bc(cpu) - 1);
    break;
  case 0x0C: /* INR C */
    cpu->C = op_inr(cpu, cpu->C);
    break;
  case 0x0D: /* DCR C */
    cpu->C = op_dcr(cpu, cpu->C);
    break;
  case 0x0E: /* MVI C,d8 */
    cpu->C = fetch_byte(machine);
    break;
  case 0x0F: /* RRC */
    cy = cpu->A & 1;
    cpu->A = (cpu->A >> 1) | (cy << 7);
    cpu->F = (cpu->F & ~F_CARRY) | cy;
    break;

  /* 0x10 - 0x1F */
  case 0x10: /* *NOP */
  case 0x18: /* *NOP */
    break;
  case 0x11: /* LXI D,d16 */
    set_de(cpu, fetch_word(machine));
    break;
  case 0x12: /* STAX D */
    do_writebyte(machine, get_de(cpu), cpu->A);
    break;
  case 0x13: /* INX D */
    do_clock(machine);
    set_de(cpu, get_de(cpu) + 1);
    break;
  case 0x14: /* INR D */
    cpu->D = op_inr(cpu, cpu->D);
    break;
  case 0x15: /* DCR D */
    cpu->D = op_dcr(cpu, cpu->D);
    break;
  case 0x16: /* MVI D,d8 */
    cpu->D = fetch_byte(machine);
    break;
  case 0x17: /* RAL */
    cy = cpu->F & F_CARRY;
    cpu->F = (cpu->F & ~F_CARRY) | ((cpu->A >> 7) & 1);
    cpu->A = (cpu->A << 1) | cy;
    break;
  case 0x19: /* DAD D */
    op_dad(machine, get_de(cpu));
    break;
  case 0x1A: /* LDAX D */
    cpu->A = do_readbyte(machine, get_de(cpu));
    break;
  case 0x1B: /* DCX D */
    do_clock(machine);
    set_de(cpu, get_de(cpu) - 1);
    break;
  case 0x1C: /* INR E */
    cpu->E = op_inr(cpu, cpu->E);
    break;
  case 0x1D: /* DCR E */
    cpu->E = op_dcr(cpu, cpu->E);
    break;
  case 0x1E: /* MVI E,d8 */
    cpu->E = fetch_byte(machine);
    break;
  case 0x1F: /* RAR */
    cy = (cpu->F & F_CARRY) << 7;
    cpu->F = (cpu->F & ~F_CARRY) | (cpu->A & 1);
    cpu->A = (cpu->A >> 1) | cy;
    break;

  /* 0x20 - 0x2F */
  case 0x20: /* RIM */
    cpu->A = im_byte(machine);
    cpu85->trap_ie_valid = 0;
    break;
  case 0x28: /* *NOP */
    break;
  case 0x21: /* LXI H,d16 */
    set_hl(cpu, fetch_word(machine));
    break;
  case 0x22: /* SHLD addr */
    addr = fetch_word(machine);
    do_writebyte(machine, addr, cpu->L);
    do_writebyte(machine, addr + 1, cpu->H);
    break;
  case 0x23: /* INX H */
    do_clock(machine);
    set_hl(cpu, get_hl(cpu) + 1);
    break;
  case 0x24: /* INR H */
    cpu->H = op_inr(cpu, cpu->H);
    break;
  case 0x25: /* DCR H */
    cpu->H = op_dcr(cpu, cpu->H);
    break;
  case 0x26: /* MVI H,d8 */
    cpu->H = fetch_byte(machine);
    break;
  case 0x27: /* DAA */
    op_daa(cpu);
    break;
  case 0x29: /* DAD H */
    op_dad(machine, get_hl(cpu));
    break;
  case 0x2A: /* LHLD addr */
    addr = fetch_word(machine);
    cpu->L = do_readbyte(machine, addr);
    cpu->H = do_readbyte(machine, addr + 1);
    break;
  case 0x2B: /* DCX H */
    do_clock(machine);
    set_hl(cpu, get_hl(cpu) - 1);
    break;
  case 0x2C: /* INR L */
    cpu->L = op_inr(cpu, cpu->L);
    break;
  case 0x2D: /* DCR L */
    cpu->L = op_dcr(cpu, cpu->L);
    break;
  case 0x2E: /* MVI L,d8 */
    cpu->L = fetch_byte(machine);
    break;
  case 0x2F: /* CMA */
    cpu->A = ~cpu->A;
    break;

  /* 0x30 - 0x3F */
  case 0x30: /* SIM */
    if (cpu->A & SIM_MSE) {
      cpu85->mask55 = (cpu->A & SIM_M55) ? 1 : 0;
      cpu85->mask65 = (cpu->A & SIM_M65) ? 1 : 0;
      cpu85->mask75 = (cpu->A & SIM_M75) ? 1 : 0;
    }
    if (cpu->A & SIM_R75)
      machine->pending &= ~I_RST75;
    if (cpu->A & SIM_SOE)
      cpu85->sod = (cpu->A & SIM_SOD) ? 1 : 0;
    break;
  case 0x38: /* *NOP */
    break;
  case 0x31: /* LXI SP,d16 */
    cpu->SP = fetch_word(machine);
    break;
  case 0x32: /* STA addr */
    addr = fetch_word(machine);
    do_writebyte(machine, addr, cpu->A);
    break;
  case 0x33: /* INX SP */
    do_clock(machine);
    cpu->SP++;
    break;
  case 0x34: /* INR M */
    addr = get_hl(cpu);
    tmp = op_inr(cpu, do_readbyte(machine, addr));
    do_writebyte(machine, addr, tmp);
    break;
  case 0x35: /* DCR M */
    addr = get_hl(cpu);
    tmp = op_dcr(cpu, do_readbyte(machine, addr));
    do_writebyte(machine, addr, tmp);
    break;
  case 0x36: /* MVI M,d8 */
    tmp = fetch_byte(machine);
    do_writebyte(machine, get_hl(cpu), tmp);
    break;
  case 0x37: /* STC */
    cpu->F |= F_CARRY;
    break;
  case 0x39: /* DAD SP */
    op_dad(machine, cpu->SP);
    break;
  case 0x3A: /* LDA addr */
    addr = fetch_word(machine);
    cpu->A = do_readbyte(machine, addr);
    break;
  case 0x3B: /* DCX SP */
    do_clock(machine);
    cpu->SP--;
    break;
  case 0x3C: /* INR A */
    cpu->A = op_inr(cpu, cpu->A);
    break;
  case 0x3D: /* DCR A */
    cpu->A = op_dcr(cpu, cpu->A);
    break;
  case 0x3E: /* MVI A,d8 */
    cpu->A = fetch_byte(machine);
    break;
  case 0x3F: /* CMC */
    cpu->F ^= F_CARRY;
    break;

  /* 0x40 - 0x7F: MOV & HLT */
  case 0x40: cpu->B = cpu->B; break;
  case 0x41: cpu->B = cpu->C; break;
  case 0x42: cpu->B = cpu->D; break;
  case 0x43: cpu->B = cpu->E; break;
  case 0x44: cpu->B = cpu->H; break;
  case 0x45: cpu->B = cpu->L; break;
  case 0x46: cpu->B = do_readbyte(machine, get_hl(cpu)); break;
  case 0x47: cpu->B = cpu->A; break;

  case 0x48: cpu->C = cpu->B; break;
  case 0x49: cpu->C = cpu->C; break;
  case 0x4A: cpu->C = cpu->D; break;
  case 0x4B: cpu->C = cpu->E; break;
  case 0x4C: cpu->C = cpu->H; break;
  case 0x4D: cpu->C = cpu->L; break;
  case 0x4E: cpu->C = do_readbyte(machine, get_hl(cpu)); break;
  case 0x4F: cpu->C = cpu->A; break;

  case 0x50: cpu->D = cpu->B; break;
  case 0x51: cpu->D = cpu->C; break;
  case 0x52: cpu->D = cpu->D; break;
  case 0x53: cpu->D = cpu->E; break;
  case 0x54: cpu->D = cpu->H; break;
  case 0x55: cpu->D = cpu->L; break;
  case 0x56: cpu->D = do_readbyte(machine, get_hl(cpu)); break;
  case 0x57: cpu->D = cpu->A; break;

  case 0x58: cpu->E = cpu->B; break;
  case 0x59: cpu->E = cpu->C; break;
  case 0x5A: cpu->E = cpu->D; break;
  case 0x5B: cpu->E = cpu->E; break;
  case 0x5C: cpu->E = cpu->H; break;
  case 0x5D: cpu->E = cpu->L; break;
  case 0x5E: cpu->E = do_readbyte(machine, get_hl(cpu)); break;
  case 0x5F: cpu->E = cpu->A; break;

  case 0x60: cpu->H = cpu->B; break;
  case 0x61: cpu->H = cpu->C; break;
  case 0x62: cpu->H = cpu->D; break;
  case 0x63: cpu->H = cpu->E; break;
  case 0x64: cpu->H = cpu->H; break;
  case 0x65: cpu->H = cpu->L; break;
  case 0x66: cpu->H = do_readbyte(machine, get_hl(cpu)); break;
  case 0x67: cpu->H = cpu->A; break;

  case 0x68: cpu->L = cpu->B; break;
  case 0x69: cpu->L = cpu->C; break;
  case 0x6A: cpu->L = cpu->D; break;
  case 0x6B: cpu->L = cpu->E; break;
  case 0x6C: cpu->L = cpu->H; break;
  case 0x6D: cpu->L = cpu->L; break;
  case 0x6E: cpu->L = do_readbyte(machine, get_hl(cpu)); break;
  case 0x6F: cpu->L = cpu->A; break;

  case 0x70: do_writebyte(machine, get_hl(cpu), cpu->B); break;
  case 0x71: do_writebyte(machine, get_hl(cpu), cpu->C); break;
  case 0x72: do_writebyte(machine, get_hl(cpu), cpu->D); break;
  case 0x73: do_writebyte(machine, get_hl(cpu), cpu->E); break;
  case 0x74: do_writebyte(machine, get_hl(cpu), cpu->H); break;
  case 0x75: do_writebyte(machine, get_hl(cpu), cpu->L); break;
  case 0x76: /* HLT */
    cpu->halted = 1;
    break;
  case 0x77: do_writebyte(machine, get_hl(cpu), cpu->A); break;

  case 0x78: cpu->A = cpu->B; break;
  case 0x79: cpu->A = cpu->C; break;
  case 0x7A: cpu->A = cpu->D; break;
  case 0x7B: cpu->A = cpu->E; break;
  case 0x7C: cpu->A = cpu->H; break;
  case 0x7D: cpu->A = cpu->L; break;
  case 0x7E: cpu->A = do_readbyte(machine, get_hl(cpu)); break;
  case 0x7F: cpu->A = cpu->A; break;

  /* 0x80 - 0x8F: ADD & ADC */
  case 0x80: op_add(cpu, cpu->B, 0); break;
  case 0x81: op_add(cpu, cpu->C, 0); break;
  case 0x82: op_add(cpu, cpu->D, 0); break;
  case 0x83: op_add(cpu, cpu->E, 0); break;
  case 0x84: op_add(cpu, cpu->H, 0); break;
  case 0x85: op_add(cpu, cpu->L, 0); break;
  case 0x86: op_add(cpu, do_readbyte(machine, get_hl(cpu)), 0); break;
  case 0x87: op_add(cpu, cpu->A, 0); break;

  case 0x88: op_add(cpu, cpu->B, cpu->F & F_CARRY); break;
  case 0x89: op_add(cpu, cpu->C, cpu->F & F_CARRY); break;
  case 0x8A: op_add(cpu, cpu->D, cpu->F & F_CARRY); break;
  case 0x8B: op_add(cpu, cpu->E, cpu->F & F_CARRY); break;
  case 0x8C: op_add(cpu, cpu->H, cpu->F & F_CARRY); break;
  case 0x8D: op_add(cpu, cpu->L, cpu->F & F_CARRY); break;
  case 0x8E: op_add(cpu, do_readbyte(machine, get_hl(cpu)), cpu->F & F_CARRY); break;
  case 0x8F: op_add(cpu, cpu->A, cpu->F & F_CARRY); break;

  /* 0x90 - 0x9F: SUB & SBB */
  case 0x90: op_sub(cpu, cpu->B, 0); break;
  case 0x91: op_sub(cpu, cpu->C, 0); break;
  case 0x92: op_sub(cpu, cpu->D, 0); break;
  case 0x93: op_sub(cpu, cpu->E, 0); break;
  case 0x94: op_sub(cpu, cpu->H, 0); break;
  case 0x95: op_sub(cpu, cpu->L, 0); break;
  case 0x96: op_sub(cpu, do_readbyte(machine, get_hl(cpu)), 0); break;
  case 0x97: op_sub(cpu, cpu->A, 0); break;

  case 0x98: op_sub(cpu, cpu->B, cpu->F & F_CARRY); break;
  case 0x99: op_sub(cpu, cpu->C, cpu->F & F_CARRY); break;
  case 0x9A: op_sub(cpu, cpu->D, cpu->F & F_CARRY); break;
  case 0x9B: op_sub(cpu, cpu->E, cpu->F & F_CARRY); break;
  case 0x9C: op_sub(cpu, cpu->H, cpu->F & F_CARRY); break;
  case 0x9D: op_sub(cpu, cpu->L, cpu->F & F_CARRY); break;
  case 0x9E: op_sub(cpu, do_readbyte(machine, get_hl(cpu)), cpu->F & F_CARRY); break;
  case 0x9F: op_sub(cpu, cpu->A, cpu->F & F_CARRY); break;

  /* 0xA0 - 0xAF: ANA & XRA */
  case 0xA0: op_ana(cpu, cpu->B); break;
  case 0xA1: op_ana(cpu, cpu->C); break;
  case 0xA2: op_ana(cpu, cpu->D); break;
  case 0xA3: op_ana(cpu, cpu->E); break;
  case 0xA4: op_ana(cpu, cpu->H); break;
  case 0xA5: op_ana(cpu, cpu->L); break;
  case 0xA6: op_ana(cpu, do_readbyte(machine, get_hl(cpu))); break;
  case 0xA7: op_ana(cpu, cpu->A); break;

  case 0xA8: op_xra(cpu, cpu->B); break;
  case 0xA9: op_xra(cpu, cpu->C); break;
  case 0xAA: op_xra(cpu, cpu->D); break;
  case 0xAB: op_xra(cpu, cpu->E); break;
  case 0xAC: op_xra(cpu, cpu->H); break;
  case 0xAD: op_xra(cpu, cpu->L); break;
  case 0xAE: op_xra(cpu, do_readbyte(machine, get_hl(cpu))); break;
  case 0xAF: op_xra(cpu, cpu->A); break;

  /* 0xB0 - 0xBF: ORA & CMP */
  case 0xB0: op_ora(cpu, cpu->B); break;
  case 0xB1: op_ora(cpu, cpu->C); break;
  case 0xB2: op_ora(cpu, cpu->D); break;
  case 0xB3: op_ora(cpu, cpu->E); break;
  case 0xB4: op_ora(cpu, cpu->H); break;
  case 0xB5: op_ora(cpu, cpu->L); break;
  case 0xB6: op_ora(cpu, do_readbyte(machine, get_hl(cpu))); break;
  case 0xB7: op_ora(cpu, cpu->A); break;

  case 0xB8: op_cmp(cpu, cpu->B); break;
  case 0xB9: op_cmp(cpu, cpu->C); break;
  case 0xBA: op_cmp(cpu, cpu->D); break;
  case 0xBB: op_cmp(cpu, cpu->E); break;
  case 0xBC: op_cmp(cpu, cpu->H); break;
  case 0xBD: op_cmp(cpu, cpu->L); break;
  case 0xBE: op_cmp(cpu, do_readbyte(machine, get_hl(cpu))); break;
  case 0xBF: op_cmp(cpu, cpu->A); break;

  /* 0xC0 - 0xCF */
  case 0xC0: /* RNZ */
    op_ret_cond(machine, !(cpu->F & F_ZERO));
    break;
  case 0xC1: /* POP B */
    set_bc(cpu, do_pop16(machine));
    break;
  case 0xC2: /* JNZ */
    op_jmp_cond(machine, !(cpu->F & F_ZERO));
    break;
  case 0xC3: /* JMP */
    cpu->PC = fetch_word(machine);
    break;
  case 0xC4: /* CNZ */
    op_call_cond(machine, !(cpu->F & F_ZERO));
    break;
  case 0xC5: /* PUSH B */
    do_push16(machine, get_bc(cpu));
    break;
  case 0xC6: /* ADI d8 */
    op_add(cpu, fetch_byte(machine), 0);
    break;
  case 0xC7: /* RST 0 */
    op_rst(machine, 0x0000);
    break;
  case 0xC8: /* RZ */
    op_ret_cond(machine, (cpu->F & F_ZERO));
    break;
  case 0xC9: /* RET */
    cpu->PC = do_pop16(machine);
    break;
  case 0xCA: /* JZ */
    op_jmp_cond(machine, (cpu->F & F_ZERO));
    break;
  case 0xCC: /* CZ */
    op_call_cond(machine, (cpu->F & F_ZERO));
    break;
  case 0xCD: /* CALL */
    addr = fetch_word(machine);
    do_push16(machine, cpu->PC);
    cpu->PC = addr;
    break;
  case 0xCE: /* ACI d8 */
    op_add(cpu, fetch_byte(machine), cpu->F & F_CARRY);
    break;
  case 0xCF: /* RST 1 */
    op_rst(machine, 0x0008);
    break;

  /* 0xD0 - 0xDF */
  case 0xD0: /* RNC */
    op_ret_cond(machine, !(cpu->F & F_CARRY));
    break;
  case 0xD1: /* POP D */
    set_de(cpu, do_pop16(machine));
    break;
  case 0xD2: /* JNC */
    op_jmp_cond(machine, !(cpu->F & F_CARRY));
    break;
  case 0xD3: /* OUT port */
    tmp = fetch_byte(machine);
    do_out(machine, tmp, cpu->A);
    break;
  case 0xD4: /* CNC */
    op_call_cond(machine, !(cpu->F & F_CARRY));
    break;
  case 0xD5: /* PUSH D */
    do_push16(machine, get_de(cpu));
    break;
  case 0xD6: /* SUI d8 */
    op_sub(cpu, fetch_byte(machine), 0);
    break;
  case 0xD7: /* RST 2 */
    op_rst(machine, 0x0010);
    break;
  case 0xD8: /* RC */
    op_ret_cond(machine, (cpu->F & F_CARRY));
    break;
  case 0xDA: /* JC */
    op_jmp_cond(machine, (cpu->F & F_CARRY));
    break;
  case 0xDB: /* IN port */
    tmp = fetch_byte(machine);
    cpu->A = do_in(machine, tmp);
    break;
  case 0xDC: /* CC */
    op_call_cond(machine, (cpu->F & F_CARRY));
    break;
  case 0xDE: /* SBI d8 */
    op_sub(cpu, fetch_byte(machine), cpu->F & F_CARRY);
    break;
  case 0xDF: /* RST 3 */
    op_rst(machine, 0x0018);
    break;

  /* 0xE0 - 0xEF */
  case 0xE0: /* RPO */
    op_ret_cond(machine, !(cpu->F & F_PARITY));
    break;
  case 0xE1: /* POP H */
    set_hl(cpu, do_pop16(machine));
    break;
  case 0xE2: /* JPO */
    op_jmp_cond(machine, !(cpu->F & F_PARITY));
    break;
  case 0xE3: /* XTHL */
    val16 = do_pop16(machine);
    do_push16(machine, get_hl(cpu));
    set_hl(cpu, val16);
    break;
  case 0xE4: /* CPO */
    op_call_cond(machine, !(cpu->F & F_PARITY));
    break;
  case 0xE5: /* PUSH H */
    do_push16(machine, get_hl(cpu));
    break;
  case 0xE6: /* ANI d8 */
    op_ana(cpu, fetch_byte(machine));
    break;
  case 0xE7: /* RST 4 */
    op_rst(machine, 0x0020);
    break;
  case 0xE8: /* RPE */
    op_ret_cond(machine, (cpu->F & F_PARITY));
    break;
  case 0xE9: /* PCHL */
    cpu->PC = get_hl(cpu);
    break;
  case 0xEA: /* JPE */
    op_jmp_cond(machine, (cpu->F & F_PARITY));
    break;
  case 0xEB: /* XCHG */
    val16 = get_de(cpu);
    set_de(cpu, get_hl(cpu));
    set_hl(cpu, val16);
    break;
  case 0xEC: /* CPE */
    op_call_cond(machine, (cpu->F & F_PARITY));
    break;
  case 0xEE: /* XRI d8 */
    op_xra(cpu, fetch_byte(machine));
    break;
  case 0xEF: /* RST 5 */
    op_rst(machine, 0x0028);
    break;

  /* 0xF0 - 0xFF */
  case 0xF0: /* RP */
    op_ret_cond(machine, !(cpu->F & F_SIGN));
    break;
  case 0xF1: /* POP PSW */
    val16 = do_pop16(machine);
    cpu->F = (val16 | F_FIXED_SET) & ~F_FIXED_CLR;
    cpu->A = (val16 >> 8) & 0xff;
    break;
  case 0xF2: /* JP */
    op_jmp_cond(machine, !(cpu->F & F_SIGN));
    break;
  case 0xF3: /* DI */
    cpu->inte = 0;
    enable_after = 0;
    break;
  case 0xF4: /* CP */
    op_call_cond(machine, !(cpu->F & F_SIGN));
    break;
  case 0xF5: /* PUSH PSW */
    val16 = ((uint16_t) cpu->A << 8) | ((cpu->F | F_FIXED_SET) & ~F_FIXED_CLR);
    do_push16(machine, val16);
    break;
  case 0xF6: /* ORI d8 */
    op_ora(cpu, fetch_byte(machine));
    break;
  case 0xF7: /* RST 6 */
    op_rst(machine, 0x0030);
    break;
  case 0xF8: /* RM */
    op_ret_cond(machine, (cpu->F & F_SIGN));
    break;
  case 0xF9: /* SPHL */
    cpu->SP = get_hl(cpu);
    break;
  case 0xFA: /* JM */
    op_jmp_cond(machine, (cpu->F & F_SIGN));
    break;
  case 0xFB: /* EI : IE is set after the next instruction */
    cpu85->ei_delay = 1;
    break;
  case 0xFC: /* CM */
    op_call_cond(machine, (cpu->F & F_SIGN));
    break;
  case 0xFE: /* CPI d8 */
    op_cmp(cpu, fetch_byte(machine));
    break;
  case 0xFF: /* RST 7 */
    op_rst(machine, 0x0038);
    break;
  }

  if (enable_after)
    cpu->inte = 1;
}

static void
listop(Machine *machine) {
  int i;

  printf("OP NAME        COUNT\n");
  for (i = 0; i < 256; i++) {
    if (machine->opcode_stats[i] > 0) {
      double opcount, totopcount;
      totopcount = (double) machine->opcode_count;
      opcount = (double) machine->opcode_stats[i];
      printf("%02X  %-10s %10lld %5.2f\n",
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
  CPU8080 *cpu = (CPU8080 *) machine->cpu;

  CPU8085 *cpu85 = (CPU8085 *) machine->cpu;

  if (cpu->inte || cpu85->ei_delay)
    machine->pending |= I_IRQ;
}

/* the NMI line of the machine is the TRAP input of the 8085 */
static void
nmi(Machine *machine) {
  machine->pending |= I_NMI;
}

static void
reset(Machine *machine) {
  CPU8080 *cpu   = (CPU8080 *) machine->cpu;
  CPU8085 *cpu85 = (CPU8085 *) machine->cpu;

  cpu->A      = 0;
  cpu->F      = F_FIXED_SET;
  cpu->B      = 0;
  cpu->C      = 0;
  cpu->D      = 0;
  cpu->E      = 0;
  cpu->H      = 0;
  cpu->L      = 0;
  cpu->SP     = 0x0000;
  cpu->PC     = 0x0000;   /* the 8085 resets to 0x0000 too */
  cpu->inte   = 0;
  cpu->halted = 0;
  /* RESET IN masks RST 5.5, 6.5 and 7.5, resets the 7.5 latch (pending) and SOD */
  cpu85->mask55 = 1;
  cpu85->mask65 = 1;
  cpu85->mask75 = 1;
  cpu85->sod = 0;
  cpu85->ei_delay = 0;
  cpu85->trap_ie_valid = 0;
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
}
