/*
 * 65C02 family.  Select the variant at compile time:
 *   (nothing)    -D none     base 65C02 (GTE/CMD G65SC02 instruction set)  -> 65c02.so
 *   -D rockwell              + RMBn SMBn BBRn BBSn                         -> r65c02.so
 *   -D wdc                   + RMBn SMBn BBRn BBSn + WAI + STP             -> w65c02.so
 * (upper case ROCKWELL / WDC are accepted too; WDC wins if both are given)
 */
#if defined(wdc) || defined(WDC)
#  define C65_BITOPS   1
#  define C65_WAITSTOP 1
#  define C65_NAME     "W65C02"
#elif defined(rockwell) || defined(ROCKWELL)
#  define C65_BITOPS   1
#  define C65_NAME     "R65C02"
#else
#  define C65_NAME     "65C02"
#endif

#define P_NEGATIVE     0x80
#define P_OVERFLOW     0x40
#define P_UNKNOWN      0x20
#define P_BREAK        0x10
#define P_DECIMAL      0x08
#define P_INTERRUPT    0x04
#define P_ZERO         0x02
#define P_CARRY        0x01

#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04

#define A_ILL 0
#define A_ACC 1
#define A_IMM 2
#define A_IMP 3
#define A_REL 4
#define A_ABS 5
#define A_ABX 6
#define A_ABY 7
#define A_IND 8
#define A_ZPE 9
#define A_ZPX 10
#define A_ZPY 11
#define A_IDX 12
#define A_IDY 13
#define A_ZPI 14   /* ($zp)      */
#define A_AIX 15   /* ($abs,X)   */
#define A_ZPR 16   /* $zp,$rel   (BBRn / BBSn) */

typedef struct {
  char    *name;
  uint8_t  clock;
  uint8_t  bytes;
  uint8_t  adrmode;
} Opcode;

struct flags6502 {
  uint8_t C:1;
  uint8_t Z:1;
  uint8_t I:1;
  uint8_t D:1;
  uint8_t B:1;
  uint8_t U:1;
  uint8_t V:1;
  uint8_t N:1;
} __attribute__((packed));

typedef union s_cc {
  uint8_t           u8;
  struct flags6502  flag;
}  __attribute__((packed)) CC;

typedef struct s_cpu65c02 {
  uint8_t  A;
  uint8_t  X;
  uint8_t  Y;
  uint8_t  S;
  uint8_t  P;
  uint16_t PC;
  uint8_t  waiting;   /* WAI executed, resume on interrupt */
  uint8_t  stopped;   /* STP executed, only reset restarts */
} CPU65C02;

typedef struct {
  char    name[10];
  uint8_t opcode;
} Instruction;

extern Instruction    Instructiontable[];
