/*
 * ins8060.c : National Semiconductor INS8060 (SC/MP II) processor for em
 *
 * Build :  cc -O2 -Wall -shared -fPIC -o ins8060.so ins8060.c
 *
 * References (page numbers are those of the National Semiconductor manuals) :
 *   [PAM] SC/MP Programming and Assembler Manual, pub. 4200094B, Feb 1976
 *         - registers and status register bits   chapter 3.3
 *         - 12 bit page wrap of all addresses    chapter 3.4
 *         - addressing modes, E as displacement  chapter 3.5
 *         - instruction set                      chapter 5, appendices B, E
 *   [TD]  SC/MP Technical Description, pub. 4200079A, Jan 1976
 *         - reset : all registers cleared, first fetch at address 0001
 *
 * What is special about this processor :
 *   - the program counter P0 is incremented BEFORE every fetch, so P0 holds
 *     the address of the last byte of the previous instruction.  The "PC"
 *     register shown by the monitor is the address of the NEXT fetch (P0 + 1).
 *   - only the low 12 bits take part in an address addition, the 4 bit page
 *     number in bits 15-12 never changes.
 *   - there is no stack : XPPC swaps the program counter with a pointer.
 *   - the status register holds F0-F2 (flag outputs), IE, OV and CY.  Bits 4
 *     and 5 are the two sense inputs.  Sense A is also the interrupt input.
 *   - time is counted in microcycles ([PAM] appendix E).  DLY can take more than
 *     65535 of them, so the long ones go straight to machine->clocks.
 *
 * The interrupt input is a level : irq() asserts it, and it stays asserted
 * until the device releases it with ProcessorSetReg(machine, "SA", 0).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "../../machine.h"
#include "../../monitor.h"
#include "../../sysdep.h"
#include "ins8060.h"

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

Processor cpuins8060 = {
  "INS8060",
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
  return &cpuins8060;
}

//---------------------------------------
// bus and time
//---------------------------------------

/* Add microcycles.  machine->ticks is only 16 bits wide, so what does not fit
   goes to machine->clocks at once. */
static void do_cycles(Machine *machine, uint64_t count) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  cpu->cycles += count;
  if (machine->ticks + count > 0xFFFF) {
    machine->clocks += machine->ticks + count;
    machine->ticks = 0;
  } else {
    machine->ticks += (uint16_t) count;
  }
}

static uint8_t do_readbyte(Machine *machine, uint16_t addr) {
  return MMURead(machine, addr);
}

static void do_writebyte(Machine *machine, uint16_t addr, uint8_t value) {
  MMUWrite(machine, addr, value);
}

/* Only the low 12 bits take part in the addition [PAM 3.4] */
static uint16_t add12(uint16_t address, int offset) {
  return (address & 0xF000) | ((address + offset) & 0x0FFF);
}

//---------------------------------------
// input and output pins
//---------------------------------------

static int sense_a(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (cpu->pins && cpu->pins->sense_a)
    return cpu->pins->sense_a(machine) ? 1 : 0;
  return cpu->sa;
}

static int sense_b(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (cpu->pins && cpu->pins->sense_b)
    return cpu->pins->sense_b(machine) ? 1 : 0;
  return cpu->sb;
}

static int sin_level(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (cpu->pins && cpu->pins->sin)
    return cpu->pins->sin(machine) ? 1 : 0;
  return cpu->sin;
}

static void flags_changed(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (cpu->pins && cpu->pins->flags)
    cpu->pins->flags(machine, cpu->SR & (SR_F0 | SR_F1 | SR_F2));
}

static void sout_changed(Machine *machine, int bit) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (cpu->pins && cpu->pins->sout)
    cpu->pins->sout(machine, bit);
}

/* Exported, a device finds them with dlsym() in machine->processor->library */
void ins8060_pins(Machine *machine, const Ins8060Pins *pins) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  cpu->pins = pins;
}

uint64_t ins8060_cycles(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  return cpu->cycles;
}

void ins8060_wake(Machine *machine, uint64_t when) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  cpu->wake = when;
}

//---------------------------------------
// status register and ALU
//---------------------------------------

static int carry_flag(CPUINS8060 *cpu) {
  return (cpu->SR & SR_CY) ? 1 : 0;
}

static void set_flag(CPUINS8060 *cpu, uint8_t mask, int on) {
  if (on)
    cpu->SR |= mask;
  else
    cpu->SR &= (uint8_t) ~mask;
}

/* What CSA copies into the accumulator : the stored bits plus the two sense inputs */
static uint8_t status_value(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  uint8_t value = cpu->SR & (uint8_t) ~(SR_SA | SR_SB);

  if (sense_a(machine))
    value |= SR_SA;
  if (sense_b(machine))
    value |= SR_SB;
  return value;
}

/* Binary add with carry, sets CY/L and OV [PAM 5.2.3] */
static uint8_t binary_add(CPUINS8060 *cpu, uint8_t a, uint8_t b) {
  int sum = a + b + carry_flag(cpu);
  uint8_t result = (uint8_t) sum;
  int overflow = ((a ^ result) & (b ^ result) & 0x80) != 0;

  set_flag(cpu, SR_CY, sum > 0xFF);
  set_flag(cpu, SR_OV, overflow);
  return result;
}

/* Two digit BCD add with carry, CY/L gets the decimal carry, OV is unchanged */
static uint8_t decimal_add(CPUINS8060 *cpu, uint8_t a, uint8_t b) {
  int low        = (a & 0x0F) + (b & 0x0F) + carry_flag(cpu);
  int half_carry = 0;
  int high;
  int carry_out  = 0;

  if (low > 9) {
    low -= 10;
    half_carry = 1;
  }
  high = (a >> 4) + (b >> 4) + half_carry;
  if (high > 9) {
    high -= 10;
    carry_out = 1;
  }
  set_flag(cpu, SR_CY, carry_out);
  return (uint8_t) (((high & 0x0F) << 4) | (low & 0x0F));   /* digits kept to 4 bits for non BCD input */
}

/* The operation of the memory reference group on the operand */
static void alu_operation(CPUINS8060 *cpu, uint8_t group, uint8_t value) {
  switch (group) {
  case 0xC0: cpu->A = value;                                break;   /* LD  */
  case 0xD0: cpu->A &= value;                               break;   /* AND */
  case 0xD8: cpu->A |= value;                               break;   /* OR  */
  case 0xE0: cpu->A ^= value;                               break;   /* XOR */
  case 0xE8: cpu->A = decimal_add(cpu, cpu->A, value);      break;   /* DAD */
  case 0xF0: cpu->A = binary_add(cpu, cpu->A, value);       break;   /* ADD */
  case 0xF8: cpu->A = binary_add(cpu, cpu->A, (uint8_t) ~value); break;   /* CAD */
  default:                                                  break;
  }
}

/* Timing in microcycles [PAM appendix E] */
static int memory_ref_cycles(uint8_t group) {
  switch (group) {
  case 0xC0: return 18;   /* LD  */
  case 0xC8: return 18;   /* ST  */
  case 0xD0: return 18;   /* AND */
  case 0xD8: return 18;   /* OR  */
  case 0xE0: return 18;   /* XOR */
  case 0xE8: return 23;   /* DAD */
  case 0xF0: return 19;   /* ADD */
  default:   return 20;   /* CAD */
  }
}

static int immediate_cycles(uint8_t group) {
  switch (group) {
  case 0xC0: return 10;   /* LDI */
  case 0xD0: return 10;   /* ANI */
  case 0xD8: return 10;   /* ORI */
  case 0xE0: return 10;   /* XRI */
  case 0xE8: return 15;   /* DAI */
  case 0xF0: return 11;   /* ADI */
  default:   return 12;   /* CAI */
  }
}

//---------------------------------------
// effective address [PAM 3.5]
//---------------------------------------

/*
 * ptr         : pointer register 0..3 (0 = program counter relative)
 * auto_index  : 1 for the @disp(ptr) form
 * The displacement X'80 means "use the E register" in all these modes.
 */
static uint16_t effective_address(CPUINS8060 *cpu, int ptr, int auto_index, uint8_t disp_byte) {
  int displacement;
  uint16_t address;

  if (disp_byte == 0x80)
    displacement = (int8_t) cpu->E;
  else
    displacement = (int8_t) disp_byte;

  if (ptr == 0)
    return add12(cpu->P[0], displacement);

  if (!auto_index)
    return add12(cpu->P[ptr], displacement);

  if (displacement < 0) {                   /* pre-decrement */
    cpu->P[ptr] = add12(cpu->P[ptr], displacement);
    return cpu->P[ptr];
  }
  address = cpu->P[ptr];                    /* post-increment */
  cpu->P[ptr] = add12(cpu->P[ptr], displacement);
  return address;
}

//---------------------------------------
// instructions
//---------------------------------------

/* One byte instructions : opcode bit 7 is 0 */
static void execute_single_byte(Machine *machine, uint8_t op) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  int     ptr = op & 3;
  uint8_t saved;
  int     sin_bit;

  do_cycles(machine, 5);                    /* the base time, some add more below */

  switch (op) {
  case 0x00:                                /* HALT */
    cpu->halted = 1;
    machine->break_flag = 1;
    do_cycles(machine, 3);
    return;

  case 0x01:                                /* XAE */
    saved  = cpu->A;
    cpu->A = cpu->E;
    cpu->E = saved;
    do_cycles(machine, 2);
    return;

  case 0x02:                                /* CCL */
    set_flag(cpu, SR_CY, 0);
    return;

  case 0x03:                                /* SCL */
    set_flag(cpu, SR_CY, 1);
    return;

  case 0x04:                                /* DINT */
    set_flag(cpu, SR_IE, 0);
    do_cycles(machine, 1);
    return;

  case 0x05:                                /* IEN */
    if (!(cpu->SR & SR_IE))
      cpu->ie_hold = 1;                     /* enabled after the NEXT instruction [TD IEN] */
    set_flag(cpu, SR_IE, 1);
    do_cycles(machine, 1);
    return;

  case 0x06:                                /* CSA */
    cpu->A = status_value(machine);
    return;

  case 0x07:                                /* CAS : bits 4 and 5 are inputs */
    if (!(cpu->SR & SR_IE) && (cpu->A & SR_IE))
      cpu->ie_hold = 1;                     /* same one instruction delay as IEN */
    cpu->SR = cpu->A & (uint8_t) ~(SR_SA | SR_SB);
    do_cycles(machine, 1);
    flags_changed(machine);
    return;

  case 0x08:                                /* NOP */
    return;

  case 0x19:                                /* SIO : E shifts right, SIN enters bit 7 */
    sin_bit = sin_level(machine);
    sout_changed(machine, cpu->E & 1);
    cpu->E = (uint8_t) ((cpu->E >> 1) | (sin_bit << 7));
    return;

  case 0x1C:                                /* SR */
    cpu->A = (uint8_t) (cpu->A >> 1);
    return;

  case 0x1D:                                /* SRL : the link enters bit 7, the link is unchanged */
    cpu->A = (uint8_t) ((cpu->A >> 1) | (carry_flag(cpu) << 7));
    return;

  case 0x1E:                                /* RR */
    cpu->A = (uint8_t) ((cpu->A >> 1) | (cpu->A << 7));
    return;

  case 0x1F:                                /* RRL : AC and the link rotate as 9 bits */
    saved  = cpu->A;
    cpu->A = (uint8_t) ((saved >> 1) | (carry_flag(cpu) << 7));
    set_flag(cpu, SR_CY, saved & 1);
    return;

  case 0x40:                                /* LDE */
    cpu->A = cpu->E;
    do_cycles(machine, 1);
    return;

  case 0x50:                                /* ANE */
    cpu->A &= cpu->E;
    do_cycles(machine, 1);
    return;

  case 0x58:                                /* ORE */
    cpu->A |= cpu->E;
    do_cycles(machine, 1);
    return;

  case 0x60:                                /* XRE */
    cpu->A ^= cpu->E;
    do_cycles(machine, 1);
    return;

  case 0x68:                                /* DAE */
    cpu->A = decimal_add(cpu, cpu->A, cpu->E);
    do_cycles(machine, 6);
    return;

  case 0x70:                                /* ADE */
    cpu->A = binary_add(cpu, cpu->A, cpu->E);
    do_cycles(machine, 2);
    return;

  case 0x78:                                /* CAE */
    cpu->A = binary_add(cpu, cpu->A, (uint8_t) ~cpu->E);
    do_cycles(machine, 3);
    return;

  default:
    break;
  }

  /* The three instructions that name a pointer register */
  switch (op & 0xFC) {
  case 0x30:                                /* XPAL */
    saved = (uint8_t) (cpu->P[ptr] & 0xFF);
    cpu->P[ptr] = (uint16_t) ((cpu->P[ptr] & 0xFF00) | cpu->A);
    cpu->A = saved;
    do_cycles(machine, 3);
    return;

  case 0x34:                                /* XPAH */
    saved = (uint8_t) (cpu->P[ptr] >> 8);
    cpu->P[ptr] = (uint16_t) ((cpu->A << 8) | (cpu->P[ptr] & 0x00FF));
    cpu->A = saved;
    do_cycles(machine, 3);
    return;

  case 0x3C: {                              /* XPPC */
    uint16_t old_pc = cpu->P[0];

    cpu->P[0]   = cpu->P[ptr];
    cpu->P[ptr] = old_pc;
    do_cycles(machine, 2);
    return;
  }

  default:
    return;                                 /* undefined : a one byte NOP */
  }
}

/* Two byte instructions : opcode bit 7 is 1 */
static void execute_double_byte(Machine *machine, uint8_t op) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  uint8_t  disp;
  uint8_t  group = op & 0xF8;
  int      ptr = op & 3;
  int      auto_index = (op & 4) != 0;
  uint16_t address;
  uint8_t  value;
  int      take;

  cpu->P[0] = add12(cpu->P[0], 1);
  disp = do_readbyte(machine, cpu->P[0]);

  if (op == 0x8F) {                         /* DLY [PAM 5.2.8] */
    do_cycles(machine, 13 + 2 * (uint64_t) cpu->A + 514 * (uint64_t) disp);
    cpu->A = 0xFF;
    return;
  }

  if (op >= 0x90 && op <= 0x9F) {           /* JMP, JP, JZ, JNZ */
    address = effective_address(cpu, ptr, 0, disp);
    switch ((op >> 2) & 3) {
    case 0:  take = 1;                    break;    /* JMP */
    case 1:  take = (cpu->A & 0x80) == 0; break;    /* JP  */
    case 2:  take = (cpu->A == 0);        break;    /* JZ  */
    default: take = (cpu->A != 0);        break;    /* JNZ */
    }
    if (take) {
      cpu->P[0] = address;
      do_cycles(machine, 11);
    } else {
      do_cycles(machine, 9);
    }
    return;
  }

  if ((op & 0xFC) == 0xA8 || (op & 0xFC) == 0xB8) {      /* ILD, DLD */
    address = effective_address(cpu, ptr, 0, disp);
    value = do_readbyte(machine, address);
    value = ((op & 0xFC) == 0xA8) ? (uint8_t) (value + 1) : (uint8_t) (value - 1);
    do_writebyte(machine, address, value);
    cpu->A = value;
    do_cycles(machine, 22);
    return;
  }

  if (op < 0xC0) {                          /* undefined : a two byte NOP */
    do_cycles(machine, 5);
    return;
  }

  /* Memory reference group C0-FF */
  if (ptr == 0 && auto_index) {             /* immediate : LDI, ANI, ... */
    if (group != 0xC8)                      /* "ST immediate" does not exist */
      alu_operation(cpu, group, disp);
    do_cycles(machine, immediate_cycles(group));
    return;
  }

  address = effective_address(cpu, ptr, auto_index, disp);
  if (group == 0xC8)                        /* ST */
    do_writebyte(machine, address, cpu->A);
  else
    alu_operation(cpu, group, do_readbyte(machine, address));
  do_cycles(machine, memory_ref_cycles(group));
}

/* Sense A is the interrupt input when IE is set [TD 2.3.3] */
static void interrupt_check(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if ((cpu->SR & SR_IE) && sense_a(machine)) {
    uint16_t old_pc = cpu->P[0];

    set_flag(cpu, SR_IE, 0);
    cpu->P[0] = cpu->P[3];
    cpu->P[3] = old_pc;
  }
}

static void exec(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  uint8_t op;

  machine->clocks += machine->ticks;
  machine->ticks = 0;
  if ((machine->pending & I_SERVICE) && machine->console) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }
  if (cpu->halted) {                        /* HALT : only a reset gets out */
    do_cycles(machine, 1);
    machine->break_flag = 1;
    return;
  }
  machine->opcode_count++;

  if (cpu->wake && cpu->cycles >= cpu->wake) {   /* a device asked for the time */
    cpu->wake = 0;
    if (cpu->pins && cpu->pins->tick)
      cpu->pins->tick(machine, cpu->cycles);
  }

  if (cpu->ie_hold)
    cpu->ie_hold = 0;                       /* the instruction after IEN / CAS runs first */
  else
    interrupt_check(machine);

  cpu->P[0] = add12(cpu->P[0], 1);          /* the PC is incremented BEFORE the fetch */
  op = do_readbyte(machine, cpu->P[0]);
  machine->opcode_stats[op]++;

  if (op & 0x80)
    execute_double_byte(machine, op);
  else
    execute_single_byte(machine, op);
}

//---------------------------------------
// control
//---------------------------------------

static int attach(Machine *machine) {
  CPUINS8060 *cpu;

  machine->cpu = calloc(1, sizeof(CPUINS8060));
  assert(machine->cpu != NULL);
  cpu = (CPUINS8060 *) machine->cpu;
  cpu->sin = 1;                             /* SIN idles high */
  return 0;
}

static int detach(Machine *machine) {
  return 0;
}

static void reset(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  uint8_t sa = cpu->sa, sb = cpu->sb, sin = cpu->sin;
  const Ins8060Pins *pins = cpu->pins;
  uint64_t now = cpu->cycles;

  memset(cpu, 0, sizeof(*cpu));             /* all registers zero, the first fetch is at 0001 */
  cpu->sa = sa;
  cpu->sb = sb;
  cpu->sin = sin;
  cpu->pins = pins;
  cpu->cycles = now;                        /* the time goes on, a serial line needs it */
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
  flags_changed(machine);
}

/* The interrupt input is sense A, a level.  The device releases it with setreg("SA", 0). */
static void irq(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  cpu->sa = 1;
}

/* There is no non maskable interrupt on this chip */
static void nmi(Machine *machine) {
}

static void service(Machine *machine) {
  machine->pending |= I_SERVICE;
}

//---------------------------------------
// registers
//---------------------------------------

/*
 * PC       address of the next fetch (P0 + 1)      P0..P3   the raw pointers
 * A, AC    accumulator                             E        extension
 * SR, P    status register (SA and SB included)    SA SB SIN   input pins
 */
static uint16_t getreg(Machine *machine, const char *name) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    return add12(cpu->P[0], 1);
  else if (strcasecmp(name, "P0") == 0)
    return cpu->P[0];
  else if (strcasecmp(name, "P1") == 0)
    return cpu->P[1];
  else if (strcasecmp(name, "P2") == 0)
    return cpu->P[2];
  else if (strcasecmp(name, "P3") == 0)
    return cpu->P[3];
  else if (strcasecmp(name, "A") == 0 || strcasecmp(name, "AC") == 0)
    return cpu->A;
  else if (strcasecmp(name, "E") == 0)
    return cpu->E;
  else if (strcasecmp(name, "SR") == 0 || strcasecmp(name, "P") == 0)
    return status_value(machine);
  else if (strcasecmp(name, "SA") == 0)
    return sense_a(machine);
  else if (strcasecmp(name, "SB") == 0)
    return sense_b(machine);
  else if (strcasecmp(name, "SIN") == 0)
    return sin_level(machine);
  return 0;
}

static void setreg(Machine *machine, const char *name, const uint16_t value) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    cpu->P[0] = add12(value, -1);
  else if (strcasecmp(name, "P0") == 0)
    cpu->P[0] = value;
  else if (strcasecmp(name, "P1") == 0)
    cpu->P[1] = value;
  else if (strcasecmp(name, "P2") == 0)
    cpu->P[2] = value;
  else if (strcasecmp(name, "P3") == 0)
    cpu->P[3] = value;
  else if (strcasecmp(name, "A") == 0 || strcasecmp(name, "AC") == 0)
    cpu->A = value;
  else if (strcasecmp(name, "E") == 0)
    cpu->E = value;
  else if (strcasecmp(name, "SR") == 0 || strcasecmp(name, "P") == 0)
    cpu->SR = value & (uint8_t) ~(SR_SA | SR_SB);
  else if (strcasecmp(name, "SA") == 0)
    cpu->sa = value ? 1 : 0;
  else if (strcasecmp(name, "SB") == 0)
    cpu->sb = value ? 1 : 0;
  else if (strcasecmp(name, "SIN") == 0)
    cpu->sin = value ? 1 : 0;
}

static void regs(Machine *machine) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  uint8_t sr = status_value(machine);
  char    flags[9];

  flags[0] = (sr & SR_CY) ? 'C' : '-';
  flags[1] = (sr & SR_OV) ? 'V' : '-';
  flags[2] = (sr & SR_SB) ? 'B' : '-';
  flags[3] = (sr & SR_SA) ? 'A' : '-';
  flags[4] = (sr & SR_IE) ? 'I' : '-';
  flags[5] = (sr & SR_F2) ? '2' : '-';
  flags[6] = (sr & SR_F1) ? '1' : '-';
  flags[7] = (sr & SR_F0) ? '0' : '-';
  flags[8] = '\0';
  printf(" PC   AC E  SR CVBAI210 P1   P2   P3   cycles\n");
  printf("%04X%c %02X %02X %02X %s %04X %04X %04X %llu\n",
         add12(cpu->P[0], 1),
         machine->breakpoints[add12(cpu->P[0], 1)] ? '*' : ' ',
         cpu->A, cpu->E, sr, flags,
         cpu->P[1], cpu->P[2], cpu->P[3],
         (unsigned long long) cpu->cycles);
}

//---------------------------------------
// disassembler
//---------------------------------------

static const char *group_names[8]     = { "LD", "ST", "AND", "OR", "XOR", "DAD", "ADD", "CAD" };
static const char *immediate_names[8] = { "LDI", "?", "ANI", "ORI", "XRI", "DAI", "ADI", "CAI" };
static const char *jump_names[4]      = { "JMP", "JP", "JZ", "JNZ" };

/* Mnemonic only, for the statistics */
static const char *opcode_name(uint8_t op) {
  static char text[8];

  if (!(op & 0x80)) {
    switch (op) {
    case 0x00: return "HALT";
    case 0x01: return "XAE";
    case 0x02: return "CCL";
    case 0x03: return "SCL";
    case 0x04: return "DINT";
    case 0x05: return "IEN";
    case 0x06: return "CSA";
    case 0x07: return "CAS";
    case 0x08: return "NOP";
    case 0x19: return "SIO";
    case 0x1C: return "SR";
    case 0x1D: return "SRL";
    case 0x1E: return "RR";
    case 0x1F: return "RRL";
    case 0x40: return "LDE";
    case 0x50: return "ANE";
    case 0x58: return "ORE";
    case 0x60: return "XRE";
    case 0x68: return "DAE";
    case 0x70: return "ADE";
    case 0x78: return "CAE";
    }
    switch (op & 0xFC) {
    case 0x30: return "XPAL";
    case 0x34: return "XPAH";
    case 0x3C: return "XPPC";
    }
    return "???";
  }
  if (op == 0x8F)
    return "DLY";
  if (op >= 0x90 && op <= 0x9F)
    return jump_names[(op >> 2) & 3];
  if ((op & 0xFC) == 0xA8)
    return "ILD";
  if ((op & 0xFC) == 0xB8)
    return "DLD";
  if (op < 0xC0)
    return "???";
  if ((op & 7) == 4)                       /* ptr 0 with auto index : immediate */
    return immediate_names[((op & 0xF8) - 0xC0) >> 3];
  snprintf(text, sizeof(text), "%s", group_names[((op & 0xF8) - 0xC0) >> 3]);
  return text;
}

static uint16_t dasm(Machine *machine, uint16_t addr, uint8_t trace) {
  CPUINS8060 *cpu = (CPUINS8060 *) machine->cpu;
  uint8_t  op = MMURead(machine, addr);
  uint8_t  disp = 0;
  int      length = 1;
  int      ptr = op & 3;
  int      auto_index = (op & 4) != 0;
  int      n;
  char     operand[32];
  char     text[64];
  uint16_t target;

  if (op & 0x80) {
    length = 2;
    disp = MMURead(machine, add12(addr, 1));
  }
  if (disp == 0x80)
    strcpy(operand, "E");
  else
    sprintf(operand, "%d", (int8_t) disp);

  text[0] = '\0';
  if (!(op & 0x80)) {
    switch (op & 0xFC) {
    case 0x30: case 0x34: case 0x3C:
      sprintf(text, "%-5s P%d", opcode_name(op), ptr);
      break;
    default:
      strcpy(text, opcode_name(op));
      if (text[0] == '?')
        sprintf(text, ".BYTE $%02X", op);
      break;
    }
  } else if (op == 0x8F) {
    sprintf(text, "DLY   $%02X", disp);
  } else if (op >= 0x90 && op <= 0x9F) {
    if (ptr == 0) {
      target = add12(add12(add12(addr, 1), (int8_t) disp), 1);     /* the next fetch is at EA + 1 */
      sprintf(text, "%-5s $%04X", jump_names[(op >> 2) & 3], target);
    } else {
      sprintf(text, "%-5s %s(P%d)", jump_names[(op >> 2) & 3], operand, ptr);
    }
  } else if ((op & 0xFC) == 0xA8 || (op & 0xFC) == 0xB8) {
    if (ptr == 0) {
      target = add12(add12(addr, 1), (int8_t) disp);
      sprintf(text, "%-5s $%04X", opcode_name(op), target);
    } else {
      sprintf(text, "%-5s %s(P%d)", opcode_name(op), operand, ptr);
    }
  } else if (op < 0xC0) {
    sprintf(text, ".BYTE $%02X,$%02X", op, disp);
  } else {
    n = ((op & 0xF8) - 0xC0) >> 3;
    if (ptr == 0 && auto_index) {
      sprintf(text, "%-5s $%02X", immediate_names[n], disp);
    } else if (ptr == 0) {
      target = add12(add12(addr, 1), (int8_t) disp);
      sprintf(text, "%-5s $%04X", group_names[n], target);
    } else if (auto_index) {
      sprintf(text, "%-5s @%s(P%d)", group_names[n], operand, ptr);
    } else {
      sprintf(text, "%-5s %s(P%d)", group_names[n], operand, ptr);
    }
  }

  printf("%04X:%c ", addr, machine->breakpoints[addr] ? '*' : ' ');
  if (length == 1)
    printf("%02X        %-22s", op, text);
  else
    printf("%02X %02X     %-22s", op, disp, text);
  if (trace) {
    uint8_t sr = status_value(machine);

    printf(" AC=%02X E=%02X SR=%02X P1=%04X P2=%04X P3=%04X %d %llu",
           cpu->A, cpu->E, sr, cpu->P[1], cpu->P[2], cpu->P[3],
           machine->ticks, (unsigned long long) machine->clocks);
  }
  printf("\n");
  return length;
}

static void assm(Machine *machine, uint16_t start) {
  printf("no inline assembler for the INS8060, use scmp_asm and load the hex file\n");
}

static void listop(Machine *machine) {
  int i;

  printf("OP NAME   COUNT\n");
  for (i = 0; i < 256; i++) {
    if (machine->opcode_stats[i] > 0) {
      double opcount = (double) machine->opcode_stats[i];
      double total   = (double) machine->opcode_count;

      printf("%02X  %-4s %10lld %5.2f\n", i, opcode_name((uint8_t) i),
             machine->opcode_stats[i], opcount * 100.0 / total);
    }
  }
}
