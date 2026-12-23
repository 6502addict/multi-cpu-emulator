#ifndef CPU_8080_H
#define CPU_8080_H

/* Status Flag Bits (SZ0A0P1C) */
#define F_SIGN         0x80
#define F_ZERO         0x40
#define F_UNDEF5       0x20
#define F_AUXCARRY     0x10
#define F_UNDEF3       0x08
#define F_PARITY       0x04
#define F_UNDEF1       0x02
#define F_CARRY        0x01

/* Fixed flag mask: bit 1 always 1, bits 3 & 5 always 0 on 8080 */
#define F_FIXED_SET    0x02
#define F_FIXED_CLR    (F_UNDEF5 | F_UNDEF3)

/* Interrupt pending bits (matching machine.h conventions) */
#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04

/* Addressing / Operand formats for disassembler */
#define A_ILL          0
#define A_IMP          1   /* e.g. NOP, HLT, RET, XCHG */
#define A_REG          2   /* e.g. MOV B,C / ADD B / INR A */
#define A_IMM8         3   /* e.g. MVI A,$12 / ADI $12 / IN $01 */
#define A_IMM16        4   /* e.g. LXI H,$1234 */
#define A_ABS          5   /* e.g. JMP $1234 / LDA $1234 / CALL $1234 */
#define A_RST          6   /* e.g. RST 0..7 */

typedef struct {
  char    *name;
  uint8_t  clock;
  uint8_t  bytes;
  uint8_t  adrmode;
} Opcode;

struct flags8080 {
  uint8_t C:1;
  uint8_t U1:1;
  uint8_t P:1;
  uint8_t U3:1;
  uint8_t AC:1;
  uint8_t U5:1;
  uint8_t Z:1;
  uint8_t S:1;
} __attribute__((packed));

typedef union s_cc8080 {
  uint8_t          u8;
  struct flags8080 flag;
} __attribute__((packed)) CC8080;

typedef struct s_cpu8080 {
  uint8_t  A;
  uint8_t  F;
  uint8_t  B;
  uint8_t  C;
  uint8_t  D;
  uint8_t  E;
  uint8_t  H;
  uint8_t  L;
  uint16_t SP;
  uint16_t PC;
  uint8_t  inte;     /* Interrupt Enable flip-flop (1 = enabled, 0 = disabled) */
  uint8_t  halted;   /* 1 if HLT executed, cleared on interrupt or reset */
} CPU8080;

typedef struct {
  char    name[16];
  uint8_t opcode;
} Instruction;

extern Instruction instructiontable8080[];

#endif /* CPU_8080_H */
