/*
 * 6809.h - Motorola 6809 processor core for the em emulator
 */

/* condition code register bits */
#define P_ENTIRE       0x80
#define P_FIRQ         0x40
#define P_HALFCARRY    0x20
#define P_INTERRUPT    0x10
#define P_NEGATIVE     0x08
#define P_ZERO         0x04
#define P_OVERFLOW     0x02
#define P_CARRY        0x01

/* bits of machine->pending */
#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04
#define I_WAI          0x08     /* CPU halted by SYNC or CWAI */
#define I_FIRQ         0x10     /* new: fast interrupt request */

/* addressing modes */
#define A_ILL   0
#define A_INH   1
#define A_IMM   2
#define A_DIR   3
#define A_EXT   4
#define A_IND   5               /* indexed, with post byte */
#define A_REL   6               /* 8 bit relative branch */
#define A_LREL  7               /* 16 bit relative branch */
#define A_REG   8               /* TFR / EXG post byte */
#define A_STK   9               /* PSH / PUL post byte */

/* CPU wait states */
#define W_NONE  0
#define W_SYNC  1
#define W_CWAI  2

typedef struct {
  char    *name;
  uint8_t  clock;               /* official cycle count (indexed: base, extra added at run time) */
  uint8_t  bytes;               /* instruction length including the page prefix, for A_IND without post byte extras */
  uint8_t  adrmode;
} Opcode;

struct flags6809 {
  uint8_t C:1;
  uint8_t V:1;
  uint8_t Z:1;
  uint8_t N:1;
  uint8_t I:1;
  uint8_t H:1;
  uint8_t F:1;
  uint8_t E:1;
} __attribute__((packed));

typedef union s_status {
  uint8_t           u8;
  struct flags6809  f;
} __attribute__((packed)) Flags6809;

typedef struct s_cpu6809 {
  uint8_t   A;
  uint8_t   B;
  uint16_t  X;
  uint16_t  Y;
  uint16_t  U;
  uint16_t  S;
  uint16_t  PC;
  uint8_t   DP;
  Flags6809 CC;
  uint8_t   wait;               /* W_NONE, W_SYNC or W_CWAI */
  uint8_t   nmi_armed;          /* NMI is ignored until S has been loaded */
  int       cycles;             /* cycles of the instruction being executed */
  Machine  *machine;
} CPU6809;
