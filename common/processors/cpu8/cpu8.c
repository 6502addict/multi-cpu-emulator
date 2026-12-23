/*
 * cpu8.c : cpu8 processor for em
 *
 * Build :  cc -O2 -Wall -shared -fPIC -o cpu8.so cpu8.c
 *
 * Instruction word, 16 bits, high byte first :   ooo i aaaaaaaaaaaa
 *   ooo = 0 LDA   1 STA   2 ADC (always with the carry)   3 NOR   4 JMP
 *         5 reserved (a 2 cycle NOP)   6 JSR (PDP-8 style)   7 OPR
 *   i   = indirect : the field points to a 2 byte pointer, high byte first, only the
 *         low 4 bits of the high byte are used.
 *   JSR stores the return address in the first two bytes of the subroutine and
 *   continues at the subroutine + 2.  There is no stack and no interrupt.
 *
 *   OPR with i = 0 (operate) :  800 CLA  400 CLC  200 CMA  100 CMC  080 INC
 *                               040 RAR  020 RAL
 *   OPR with i = 1 (skip)    :  800 skip if A = 0   400 skip if A is negative
 *                               200 skip if C = 1   100 inverts the test
 *                               080 HLT
 *
 * Time is counted in bus accesses, like the 6502 core of em : every byte read or
 * written is one tick.  It is not the clock count of the VHDL core.
 *
 * Reset : PC = 000, A = 00, C = 0.  The monitor of the machine is at 000, a program
 * is started where the machine description says (300H for Bonsai 1).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "../../machine.h"
#include "../../monitor.h"
#include "../../sysdep.h"
#include "cpu8.h"

#define MASK12 0x0FFF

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

Processor cpu8 = {
  "cpu8",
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
  return &cpu8;
}

//---------------------------------------
// bus
//---------------------------------------

static inline uint8_t do_readbyte(Machine *machine, uint16_t addr) {
  machine->ticks++;
  return MMURead(machine, addr & MASK12);
}

static inline void do_writebyte(Machine *machine, uint16_t addr, uint8_t value) {
  machine->ticks++;
  MMUWrite(machine, addr & MASK12, value);
}

/* The address of the operand, one level of indirection when the bit is set */
static uint16_t effective_address(Machine *machine, uint16_t word) {
  uint16_t address = word & MASK12;
  uint16_t high, low;

  if (word & 0x1000) {
    high = do_readbyte(machine, address) & 0x0F;
    low  = do_readbyte(machine, address + 1);
    return (high << 8) | low;
  }
  return address;
}

//---------------------------------------
// execution
//---------------------------------------

static void operate(CPU8 *cpu, uint16_t mask) {
  int rar = (mask & 0x040) != 0;
  int ral = (mask & 0x020) != 0;
  int sum, new_carry;

  if (mask & 0x800)                         /* CLA */
    cpu->A = 0;
  if (mask & 0x400)                         /* CLC */
    cpu->C = 0;
  if (mask & 0x200)                         /* CMA */
    cpu->A = (~cpu->A) & 0xFF;
  if (mask & 0x100)                         /* CMC */
    cpu->C ^= 1;
  if (mask & 0x080) {                       /* INC, the carry gets the carry out */
    sum = cpu->A + 1;
    cpu->A = sum & 0xFF;
    cpu->C = sum >> 8;
  }
  if (rar && !ral) {                        /* RAR : A and C rotate right as 9 bits */
    new_carry = cpu->A & 1;
    cpu->A = (cpu->C << 7) | (cpu->A >> 1);
    cpu->C = new_carry;
  } else if (ral && !rar) {                 /* RAL : A and C rotate left as 9 bits */
    new_carry = (cpu->A >> 7) & 1;
    cpu->A = ((cpu->A << 1) & 0xFF) | cpu->C;
    cpu->C = new_carry;
  }                                         /* both set : nothing */
}

/* The skip tests of OPR with i = 1.  Returns 1 when the next instruction is skipped. */
static int skip_test(CPU8 *cpu, uint16_t mask) {
  int test = ((mask & 0x800) && cpu->A == 0)
          || ((mask & 0x400) && (cpu->A & 0x80) != 0)
          || ((mask & 0x200) && cpu->C == 1);

  return (mask & 0x100) ? !test : test;
}

static void exec(Machine *machine) {
  CPU8 *cpu = (CPU8 *) machine->cpu;
  uint16_t word, next, address, mask;
  uint8_t  op, operand;
  int      sum;

  machine->clocks += machine->ticks;
  machine->ticks = 0;
  if ((machine->pending & I_SERVICE) && machine->console) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }
  if (cpu->halted) {                        /* HLT : only a reset gets out */
    machine->ticks++;
    machine->break_flag = 1;
    return;
  }
  word = do_readbyte(machine, cpu->PC) << 8;
  word |= do_readbyte(machine, cpu->PC + 1);
  next = (cpu->PC + 2) & MASK12;
  op = word >> 13;
  machine->opcode_stats[op]++;
  machine->opcode_count++;

  switch (op) {
  case 0:                                   /* LDA */
    address = effective_address(machine, word);
    cpu->A = do_readbyte(machine, address);
    cpu->PC = next;
    break;

  case 1:                                   /* STA */
    address = effective_address(machine, word);
    do_writebyte(machine, address, cpu->A);
    cpu->PC = next;
    break;

  case 2:                                   /* ADC */
    address = effective_address(machine, word);
    operand = do_readbyte(machine, address);
    sum = cpu->A + operand + cpu->C;
    cpu->A = sum & 0xFF;
    cpu->C = sum >> 8;
    cpu->PC = next;
    break;

  case 3:                                   /* NOR */
    address = effective_address(machine, word);
    operand = do_readbyte(machine, address);
    cpu->A = (~(cpu->A | operand)) & 0xFF;
    cpu->PC = next;
    break;

  case 4:                                   /* JMP */
    cpu->PC = effective_address(machine, word);
    break;

  case 5:                                   /* reserved : NOP */
    machine->ticks += 2;
    cpu->PC = next;
    break;

  case 6:                                   /* JSR */
    address = effective_address(machine, word);
    do_writebyte(machine, address, (next >> 8) & 0x0F);
    do_writebyte(machine, address + 1, next & 0xFF);
    cpu->PC = (address + 2) & MASK12;
    break;

  default:                                  /* OPR */
    mask = word & MASK12;
    if (!(word & 0x1000)) {
      operate(cpu, mask);
      cpu->PC = next;
    } else {
      cpu->PC = skip_test(cpu, mask) ? ((next + 2) & MASK12) : next;
      if (mask & 0x080) {                   /* HLT */
        cpu->halted = 1;
        machine->break_flag = 1;
      }
    }
    break;
  }
}

//---------------------------------------
// control
//---------------------------------------

static int attach(Machine *machine) {
  machine->cpu = calloc(1, sizeof(CPU8));
  assert(machine->cpu != NULL);
  return 0;
}

static int detach(Machine *machine) {
  return 0;
}

static void reset(Machine *machine) {
  CPU8 *cpu = (CPU8 *) machine->cpu;

  cpu->A = 0;
  cpu->C = 0;
  cpu->PC = 0;
  cpu->halted = 0;
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
}

/* The cpu8 has no interrupt */
static void irq(Machine *machine) {
}

static void nmi(Machine *machine) {
}

static void service(Machine *machine) {
  machine->pending |= I_SERVICE;
}

static uint16_t getreg(Machine *machine, const char *name) {
  CPU8 *cpu = (CPU8 *) machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    return cpu->PC;
  else if (strcasecmp(name, "A") == 0)
    return cpu->A;
  else if (strcasecmp(name, "C") == 0)
    return cpu->C;
  return 0;
}

static void setreg(Machine *machine, const char *name, const uint16_t value) {
  CPU8 *cpu = (CPU8 *) machine->cpu;

  if (strcasecmp(name, "PC") == 0)
    cpu->PC = value & MASK12;
  else if (strcasecmp(name, "A") == 0)
    cpu->A = value;
  else if (strcasecmp(name, "C") == 0)
    cpu->C = value ? 1 : 0;
}

static void regs(Machine *machine) {
  CPU8 *cpu = (CPU8 *) machine->cpu;

  printf(" PC  A  C\n");
  printf("%03X%c %02X %d  %d %llu\n",
         cpu->PC,
         machine->breakpoints[cpu->PC] ? '*' : ' ',
         cpu->A, cpu->C,
         machine->ticks, (unsigned long long) machine->clocks);
}

//---------------------------------------
// disassembler
//---------------------------------------

static const char *mri_names[7] = { "LDA", "STA", "ADC", "NOR", "JMP", "RSV", "JSR" };

/* The name used by the statistics */
static const char *opcode_name(uint8_t op) {
  static const char *names[8] = { "LDA", "STA", "ADC", "NOR", "JMP", "RSV", "JSR", "OPR" };

  return names[op & 7];
}

/* Text of an OPR instruction, the names are those of cpu8asm */
static void opr_text(uint16_t word, char *text) {
  uint16_t mask = word & MASK12;
  int      n = 0;

  text[0] = '\0';
  if (!(word & 0x1000)) {                   /* operate */
    if (mask == 0x000)
      strcpy(text, "NOP");
    else if (mask == 0x500)
      strcpy(text, "SEC");
    else if (mask == 0x280)
      strcpy(text, "NEG");
    else if (mask == 0xA00)
      strcpy(text, "LDM1");
    else {
      if (mask & 0x800) n += sprintf(text + n, "CLA ");
      if (mask & 0x400) n += sprintf(text + n, "CLC ");
      if (mask & 0x200) n += sprintf(text + n, "CMA ");
      if (mask & 0x100) n += sprintf(text + n, "CMC ");
      if (mask & 0x080) n += sprintf(text + n, "INC ");
      if (mask & 0x040) n += sprintf(text + n, "RAR ");
      if (mask & 0x020) n += sprintf(text + n, "RAL ");
      if (n > 0)
        text[n - 1] = '\0';
    }
    return;
  }
  switch (mask & 0xF00) {                   /* skip */
  case 0x800: strcpy(text, "SKZ"); break;
  case 0x400: strcpy(text, "SKN"); break;
  case 0x200: strcpy(text, "SKC"); break;
  case 0x900: strcpy(text, "SNZ"); break;
  case 0x500: strcpy(text, "SPA"); break;
  case 0x300: strcpy(text, "SNC"); break;
  case 0x100: strcpy(text, "SKP"); break;   /* inverted test of nothing : always skips */
  case 0x000:                    break;
  default:    sprintf(text, "SKIP %03X", mask & 0xF00); break;
  }
  if (mask & 0x080) {
    if (text[0])
      strcat(text, " ");
    strcat(text, "HLT");
  }
  if (text[0] == '\0')
    strcpy(text, "SKIP NEVER");
}

static uint16_t dasm(Machine *machine, uint16_t addr, uint8_t trace) {
  CPU8 *cpu = (CPU8 *) machine->cpu;
  uint8_t  high = MMURead(machine, addr & MASK12);
  uint8_t  low  = MMURead(machine, (addr + 1) & MASK12);
  uint16_t word = (high << 8) | low;
  uint8_t  op = word >> 13;
  char     text[40];

  if (op == 7)
    opr_text(word, text);
  else if (op == 5)
    sprintf(text, "RSV");
  else
    sprintf(text, "%s %s%03X", mri_names[op], (word & 0x1000) ? "I " : "", word & MASK12);

  printf("%03X:%c %02X %02X  %-18s", addr & MASK12, machine->breakpoints[addr & MASK12] ? '*' : ' ',
         high, low, text);
  if (trace)
    printf(" A=%02X C=%d %d %llu", cpu->A, cpu->C, machine->ticks, (unsigned long long) machine->clocks);
  printf("\n");
  return 2;
}

static void assm(Machine *machine, uint16_t start) {
  printf("no inline assembler for the cpu8, use cpu8asm and load the .mon file\n");
}

static void listop(Machine *machine) {
  int i;

  printf("OP NAME   COUNT\n");
  for (i = 0; i < 8; i++) {
    if (machine->opcode_stats[i] > 0) {
      double opcount = (double) machine->opcode_stats[i];
      double total   = (double) machine->opcode_count;

      printf("%02X  %-4s %10lld %5.2f\n", i, opcode_name((uint8_t) i),
             machine->opcode_stats[i], opcount * 100.0 / total);
    }
  }
}
