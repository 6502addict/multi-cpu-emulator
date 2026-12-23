#define P_SPARE1       0x80
#define P_SPARE0       0x40
#define P_HALFCARRY    0x20
#define P_INTERRUPT    0x10
#define P_NEGATIVE     0x08
#define P_ZERO         0x04
#define P_OVERFLOW     0x02
#define P_CARRY        0x01

#define I_IRQ          0x01
#define I_NMI          0x02
#define I_SERVICE      0x04
#define I_WAI          0x08

#define A_ILL  0
#define A_INH  1
#define A_REL  2
#define A_ACC  3
#define A_IMM  4 
#define A_DIR  5
#define A_EXT  6
#define A_IND  7

typedef struct {
  char    *name;
  uint8_t  clock;
  uint8_t  bytes;
  uint8_t  acc;
  uint8_t  word;
  uint8_t  adrmode;
} Opcode;

struct flags6800 {
  uint8_t C:1;
  uint8_t V:1;
  uint8_t Z:1;
  uint8_t N:1;
  uint8_t I:1;
  uint8_t H:1;
  uint8_t S:2;
} __attribute__((packed));

typedef union s_status {
  uint8_t           u8;
  struct flags6800  f;
}  __attribute__((packed)) Flags6800;

typedef struct s_cpu6800 {
  uint8_t   A;
  uint8_t   B;
  uint16_t  X;
  uint16_t  SP;
  Flags6800 CC;
  uint16_t  PC;
  Machine  *machine;
} CPU6800;

typedef struct {
  char     name[10];
  uint8_t  opcode;
} Instruction;

extern Instruction    Instructiontable[];
