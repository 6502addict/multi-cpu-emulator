/*
 * 2650.c : Signetics 2650A processor for em
 *
 * Build :  cc -O2 -Wall -shared -fPIC -o 2650.so 2650.c
 *
 * Reference : Signetics 2650 Microprocessor User Manual.  The page numbers are
 * those of the manual.
 *
 *   - registers, PSW (PSU, PSL)            chapter II, "Registers"
 *   - 15 bit address, 4 pages of 8192      "Memory organization", "Addressing modes"
 *   - return address stack, 8 levels       "Subroutine linkage"
 *   - instruction descriptions             chapter II, in alphabetical order of function
 *   - opcodes                              appendix D
 *
 * What is special about this processor :
 *   - 7 registers of 8 bits : R0 and two banks of R1-R3 chosen by the RS bit of the PSL.
 *   - the address is 15 bits, but the program counter only counts inside a page of
 *     8192 bytes : the 2 page bits change only by a branch.  A non branch instruction
 *     reaches a byte of its own page, unless it is indirect (the pointer holds 15 bits).
 *   - relative addressing is a 7 bit signed displacement from the byte that follows the
 *     instruction, modulo 8192 (inside the page).  ZBRR and ZBSR count from page 0 byte 0.
 *   - the stack of return addresses is inside the chip : 8 levels, a 3 bit pointer
 *     that wraps, BSR pushes the address of the next instruction, RET pops it.
 *   - the PSU holds SENSE (bit 7, an input pin), FLAG (bit 6, an output pin), the interrupt
 *     inhibit and the stack pointer.  A program makes a serial line with FLAG and SENSE.
 *   - time : 1 machine cycle = 3 clock periods.  This core counts clock periods.
 *
 * Only the documented instructions exist.  An opcode that the manual does not define
 * is a two clock NOP that is reported once on the standard error.
 *
 * Registers shown by the monitor : "PC" (IAR), R0 R1 R2 R3 (current bank), R4 R5 R6
 * (R1 R2 R3 of the bank 1 as PIPBUG numbers them in its S command), PSU, PSL, SP.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>

#include "../../machine.h"
#include "../../monitor.h"
#include "../../sysdep.h"
#include "2650.h"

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

Processor cpu2650 = {
  "2650",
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
  return &cpu2650;
}

#define PAGE_MASK      0x6000          /* address bits 14 and 13 */
#define OFFSET_MASK    0x1FFF          /* address bits 12 to 0   */
#define ADDRESS_MASK   0x7FFF

//---------------------------------------
// bus and time
//---------------------------------------

/* Add clock periods.  machine->ticks is only 16 bits wide. */
static void do_clocks(Machine *machine, uint64_t count) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  cpu->cycles += count;
  if (machine->ticks + count > 0xFFFF) {
    machine->clocks += machine->ticks + count;
    machine->ticks = 0;
  } else {
    machine->ticks += (uint16_t) count;
  }
}

/* machine cycles (3 clock periods each) */
#define CYCLES(n)      ((n) * 3)

static uint8_t do_readbyte(Machine *machine, uint16_t addr) {
  return MMURead(machine, addr & ADDRESS_MASK);
}

static void do_writebyte(Machine *machine, uint16_t addr, uint8_t value) {
  MMUWrite(machine, addr & ADDRESS_MASK, value);
}

/* A 13 bit increment : the page does not change */
static uint16_t add_in_page(uint16_t address, int offset) {
  return (address & PAGE_MASK) | ((address + offset) & OFFSET_MASK);
}

//---------------------------------------
// pins
//---------------------------------------

static int sense_level(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (cpu->pins && cpu->pins->sense)
    return cpu->pins->sense(machine) ? 1 : 0;
  return cpu->sense;
}

static void flag_changed(Machine *machine, uint8_t before) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (((before ^ cpu->psu) & PSU_F) && cpu->pins && cpu->pins->flag)
    cpu->pins->flag(machine, (cpu->psu & PSU_F) ? 1 : 0);
}

/* Exported, a device finds them with dlsym() in machine->processor->library */
void cpu2650_pins(Machine *machine, const Pins2650 *pins) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  cpu->pins = pins;
}

uint64_t cpu2650_cycles(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  return cpu->cycles;
}

void cpu2650_wake(Machine *machine, uint64_t when) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  cpu->wake = when;
}

static uint8_t io_in(Machine *machine, int kind, uint8_t address) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (cpu->pins && cpu->pins->io_read)
    return cpu->pins->io_read(machine, kind, address);
  if (kind == IO_EXTENDED)                  /* the I/O ports of em, like the 8080 */
    return IORead(machine, address);
  return 0xFF;
}

static void io_out(Machine *machine, int kind, uint8_t address, uint8_t value) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (cpu->pins && cpu->pins->io_write)
    cpu->pins->io_write(machine, kind, address, value);
  else if (kind == IO_EXTENDED)
    IOWrite(machine, address, value);
}

//---------------------------------------
// registers and status
//---------------------------------------

/* The register r (0 to 3) of the current bank */
static uint8_t *reg_ptr(CPU2650 *cpu, int r) {
  if (r == 0)
    return &cpu->r0;
  return &cpu->rb[(cpu->psl & PSL_RS) ? 1 : 0][r - 1];
}

static void set_cc(CPU2650 *cpu, uint8_t value) {
  uint8_t cc = (value == 0) ? 0x00 : ((value & 0x80) ? 0x80 : 0x40);   /* zero 00, positive 01, negative 10 */

  cpu->psl = (cpu->psl & ~PSL_CC) | cc;
}

static void set_cc_value(CPU2650 *cpu, int cc) {
  cpu->psl = (cpu->psl & ~PSL_CC) | (uint8_t) (cc << 6);
}

static int cc_field(CPU2650 *cpu) {
  return (cpu->psl >> 6) & 3;
}

static uint8_t psu_value(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  return (cpu->psu & PSU_MASK) | (sense_level(machine) ? PSU_S : 0);
}

//---------------------------------------
// the ALU
//---------------------------------------

/* a + b + carry, sets C, IDC and OVF [manual : ADD] */
static uint8_t alu_add(CPU2650 *cpu, uint8_t a, uint8_t b, int carry_in) {
  int sum   = a + b + carry_in;
  int idc   = ((a & 0x0F) + (b & 0x0F) + carry_in) > 0x0F;
  int ovf   = (~(a ^ b) & (a ^ sum) & 0x80) != 0;

  cpu->psl &= ~(PSL_C | PSL_IDC | PSL_OVF);
  if (sum > 0xFF)
    cpu->psl |= PSL_C;
  if (idc)
    cpu->psl |= PSL_IDC;
  if (ovf)
    cpu->psl |= PSL_OVF;
  return (uint8_t) sum;
}

/*
 * a - b : the 2's complement of b is added.  C = 1 means that there was NO borrow.
 * Without WC the carry in is 1, with WC the carry in is C [manual : SUB].
 */
static uint8_t alu_sub(CPU2650 *cpu, uint8_t a, uint8_t b) {
  int carry_in = (cpu->psl & PSL_WC) ? (cpu->psl & PSL_C) : 1;

  return alu_add(cpu, a, (uint8_t) ~b, carry_in);
}

static uint8_t alu_addc(CPU2650 *cpu, uint8_t a, uint8_t b) {
  int carry_in = (cpu->psl & PSL_WC) ? (cpu->psl & PSL_C) : 0;

  return alu_add(cpu, a, b, carry_in);
}

/* Compare, sets CC only : greater 01, equal 00, less 10.  COM = 1 : unsigned [manual : COM] */
static void alu_compare(CPU2650 *cpu, uint8_t a, uint8_t b) {
  int result;

  if (cpu->psl & PSL_COM)
    result = (a > b) - (a < b);
  else
    result = ((int8_t) a > (int8_t) b) - ((int8_t) a < (int8_t) b);
  set_cc_value(cpu, (result > 0) ? 1 : ((result < 0) ? 2 : 0));
}

/*
 * ROTATE.  WC = 0 : 8 bit rotate.  WC = 1 : 9 bit rotate through the carry, IDC follows
 * the bit 5 of the result.  OVF is set when bit 7 changes [manual : RRL, RRR].
 */
static uint8_t rotate(CPU2650 *cpu, uint8_t value, int left) {
  uint8_t result;
  int     carry_out;
  int     carry_in = (cpu->psl & PSL_C) ? 1 : 0;

  if (left) {
    carry_out = (value >> 7) & 1;
    result = (uint8_t) (value << 1);
    result |= (cpu->psl & PSL_WC) ? (uint8_t) carry_in : (uint8_t) carry_out;
  } else {
    carry_out = value & 1;
    result = (uint8_t) (value >> 1);
    result |= (cpu->psl & PSL_WC) ? (uint8_t) (carry_in << 7) : (uint8_t) (carry_out << 7);
  }
  cpu->psl &= ~PSL_OVF;
  if ((value ^ result) & 0x80)
    cpu->psl |= PSL_OVF;
  if (cpu->psl & PSL_WC) {
    cpu->psl &= ~(PSL_C | PSL_IDC);
    if (carry_out)
      cpu->psl |= PSL_C;
    if (result & 0x20)
      cpu->psl |= PSL_IDC;
  }
  return result;
}

/*
 * Decimal adjust.  Each digit has its own 4 bit adder, no carry goes from the low digit to the
 * high one : C = 0 adds 10 to the high digit, IDC = 0 adds 10 to the low digit [manual : DAR,
 * "conditionally adds a decimal ten (two's complement negative six in a four-bit binary number
 * system) to either the high order 4 bits and/or the low order 4 bits"].
 */
static uint8_t decimal_adjust(CPU2650 *cpu, uint8_t value) {
  int     c   = (cpu->psl & PSL_C) != 0;
  int     idc = (cpu->psl & PSL_IDC) != 0;
  uint8_t high = value & 0xF0;
  uint8_t low  = value & 0x0F;

  if (!c)
    high = (uint8_t) ((high + 0xA0) & 0xF0);
  if (!idc)
    low = (uint8_t) ((low + 0x0A) & 0x0F);
  return (uint8_t) (high | low);
}

//---------------------------------------
// effective addresses
//---------------------------------------

static uint8_t fetch(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  value = do_readbyte(machine, cpu->iar);

  cpu->iar = add_in_page(cpu->iar, 1);
  return value;
}

/* The pointer of an indirect address : 2 bytes, 15 bits, the high bit is not used [Indirect addressing] */
static uint16_t indirect(Machine *machine, uint16_t address) {
  uint8_t high = do_readbyte(machine, address);
  uint8_t low  = do_readbyte(machine, add_in_page(address, 1));

  return (uint16_t) (((high & 0x7F) << 8) | low);
}

/* Relative : the displacement counts from the byte after the instruction, inside the page */
static uint16_t relative_address(Machine *machine, int zero_page, int *indirect_cycles) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  byte = fetch(machine);
  int      disp = byte & 0x7F;
  uint16_t address;

  if (disp & 0x40)
    disp -= 128;
  if (zero_page)
    address = (uint16_t) (disp & OFFSET_MASK);                /* page 0, byte 0 */
  else
    address = add_in_page(cpu->iar, disp);
  *indirect_cycles = 0;
  if (byte & 0x80) {
    address = indirect(machine, address);
    *indirect_cycles = 2;
  }
  return address;
}

/*
 * Absolute, non branch : 13 bit address in the page of the instruction, with the index
 * control bits.  Returns the address, sets *reg to the register of the data (R0 when indexed).
 */
static uint16_t absolute_address(Machine *machine, uint8_t op, int *reg, int *indirect_cycles) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  byte1 = fetch(machine);
  uint8_t  byte2 = fetch(machine);
  int      control = (byte1 >> 5) & 3;
  uint16_t offset = (uint16_t) (((byte1 & 0x1F) << 8) | byte2);
  uint16_t address = (cpu->iar & PAGE_MASK) | offset;
  uint8_t *index;

  *reg = op & 3;
  *indirect_cycles = 0;
  if (byte1 & 0x80) {
    address = indirect(machine, address);
    *indirect_cycles = 2;
  }
  if (control) {
    index = reg_ptr(cpu, op & 3);
    if (control == 1)
      (*index)++;
    else if (control == 2)
      (*index)--;
    if (byte1 & 0x80)
      address = (address + *index) & ADDRESS_MASK;            /* post indexing of the indirect address */
    else
      address = (address & PAGE_MASK) | ((offset + *index) & OFFSET_MASK);
    *reg = 0;
  }
  return address;
}

/* Absolute, branch : 15 bit address (the page bits are the bits 6-5 of the first byte) */
static uint16_t branch_address(Machine *machine, int *indirect_cycles) {
  uint8_t  byte1 = fetch(machine);
  uint8_t  byte2 = fetch(machine);
  uint16_t address = (uint16_t) (((byte1 & 0x7F) << 8) | byte2);

  *indirect_cycles = 0;
  if (byte1 & 0x80) {
    address = indirect(machine, address);
    *indirect_cycles = 2;
  }
  return address;
}

/* BXA, BSXA : the register 3 is added to the address (to the indirect address if any) */
static uint16_t indexed_branch_address(Machine *machine, int *indirect_cycles) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  return (branch_address(machine, indirect_cycles) + *reg_ptr(cpu, 3)) & ADDRESS_MASK;
}

//---------------------------------------
// subroutine linkage
//---------------------------------------

static void push_return(CPU2650 *cpu) {
  int sp = ((cpu->psu & PSU_SP) + 1) & 7;

  cpu->psu = (cpu->psu & ~PSU_SP) | (uint8_t) sp;
  cpu->ras[sp] = cpu->iar;
}

static void pop_return(CPU2650 *cpu) {
  int sp = cpu->psu & PSU_SP;

  cpu->iar = cpu->ras[sp];
  cpu->psu = (cpu->psu & ~PSU_SP) | (uint8_t) ((sp - 1) & 7);
}

/* The v field of a conditional instruction against the condition code : 3 is always true */
static int condition_true(CPU2650 *cpu, int v) {
  return v == 3 || v == cc_field(cpu);
}

//---------------------------------------
// one instruction
//---------------------------------------

/* ALU group : the 3 high bits of the opcode, the addressing mode is the bits 3-2 */
enum { G_LOD, G_EOR, G_AND, G_IOR, G_ADD, G_SUB, G_STR, G_COM };

static void warn_undefined(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (!(cpu->warned[op >> 5] & (1u << (op & 31)))) {
    cpu->warned[op >> 5] |= 1u << (op & 31);
    fprintf(stderr, "2650: undefined opcode %02X at %04X, executed as a NOP\n", op,
            (unsigned) add_in_page(cpu->iar, -1));
  }
}

static void execute_alu(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  int      group = op >> 5;
  int      mode  = (op >> 2) & 3;          /* 0 = Z, 1 = I, 2 = R, 3 = A */
  int      r     = op & 3;
  int      dest  = r;
  int      extra = 0;
  uint8_t  source = 0;
  uint16_t address = 0;
  uint8_t *target;
  int      cycles;

  /* the opcodes that do not exist or that the manual gives to another instruction */
  if (mode == 0 && r == 0) {
    if (group == G_AND) {                  /* ANDZ R0 is HALT */
      cpu->halted = 1;
      do_clocks(machine, CYCLES(2));
      return;
    }
    if (group == G_STR) {                  /* STRZ R0 is NOP */
      do_clocks(machine, CYCLES(2));
      return;
    }
    if (group == G_LOD) {                  /* LODZ R0 : the manual gives the opcode to nothing */
      warn_undefined(machine, op);
      do_clocks(machine, CYCLES(2));
      return;
    }
  }
  if (group == G_STR && mode == 1) {       /* there is no store immediate */
    warn_undefined(machine, op);
    fetch(machine);
    do_clocks(machine, CYCLES(2));
    return;
  }

  switch (mode) {
  case 0:                                  /* register : R0 is the other operand */
    source = *reg_ptr(cpu, r);
    dest = 0;
    cycles = 2;
    break;
  case 1:                                  /* immediate */
    source = fetch(machine);
    cycles = (group == G_COM) ? 2 : 2;
    break;
  case 2:                                  /* relative */
    address = relative_address(machine, 0, &extra);
    cycles = 3;
    break;
  default:                                 /* absolute */
    address = absolute_address(machine, op, &dest, &extra);
    cycles = 4;
    break;
  }
  if (mode >= 2 && group != G_STR)
    source = do_readbyte(machine, address);

  target = reg_ptr(cpu, dest);
  switch (group) {
  case G_LOD:
    *target = source;
    set_cc(cpu, *target);
    break;
  case G_STR:
    if (mode == 0) {                       /* STRZ r : R0 into r */
      *reg_ptr(cpu, r) = cpu->r0;
      set_cc(cpu, cpu->r0);
    } else {
      do_writebyte(machine, address, *target);
    }
    break;
  case G_EOR:
    *target ^= source;
    set_cc(cpu, *target);
    break;
  case G_AND:
    *target &= source;
    set_cc(cpu, *target);
    break;
  case G_IOR:
    *target |= source;
    set_cc(cpu, *target);
    break;
  case G_ADD:
    *target = alu_addc(cpu, *target, source);
    set_cc(cpu, *target);
    break;
  case G_SUB:
    *target = alu_sub(cpu, *target, source);
    set_cc(cpu, *target);
    break;
  case G_COM:
    if (mode == 0)
      alu_compare(cpu, cpu->r0, source);
    else
      alu_compare(cpu, *target, source);
    break;
  }
  do_clocks(machine, CYCLES(cycles + extra));
}

/* PPSU, CPSU, PPSL, CPSL, TPSU, TPSL */
static void execute_psw_immediate(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  mask = fetch(machine);
  uint8_t  before = cpu->psu;

  switch (op) {
  case 0x74:                               /* CPSU */
    cpu->psu &= (uint8_t) ~(mask & PSU_MASK);
    break;
  case 0x75:                               /* CPSL */
    cpu->psl &= (uint8_t) ~mask;
    break;
  case 0x76:                               /* PPSU */
    cpu->psu |= mask & PSU_MASK;
    break;
  case 0x77:                               /* PPSL */
    cpu->psl |= mask;
    break;
  case 0xB4:                               /* TPSU : the selected bits are all ones ? */
    set_cc_value(cpu, ((psu_value(machine) & mask) == mask) ? 0 : 2);
    break;
  case 0xB5:                               /* TPSL */
    set_cc_value(cpu, ((cpu->psl & mask) == mask) ? 0 : 2);
    break;
  }
  flag_changed(machine, before);
  do_clocks(machine, CYCLES(3));
}

static void execute_branch(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  int      kind = op & 0xFC;
  int      r = op & 3;
  int      relative, subroutine, taken = 0, extra = 0;
  uint16_t target;

  switch (kind) {
  case 0x18: case 0x38: case 0x58: case 0x78:      /* BCTR BSTR BRNR BSNR */
  case 0x98: case 0xB8: case 0xD8: case 0xF8:      /* BCFR BSFR BIRR BDRR */
    relative = 1;
    break;
  default:
    relative = 0;
    break;
  }
  subroutine = (kind == 0x38 || kind == 0x3C || kind == 0x78 || kind == 0x7C ||
                kind == 0xB8 || kind == 0xBC);

  if (op == 0x9B || op == 0xBB) {                  /* ZBRR, ZBSR : relative to page 0 byte 0 */
    target = relative_address(machine, 1, &extra);
    taken = 1;
  } else if (op == 0x9F || op == 0xBF) {           /* BXA, BSXA */
    target = indexed_branch_address(machine, &extra);
    taken = 1;
  } else {
    if (relative)
      target = relative_address(machine, 0, &extra);
    else
      target = branch_address(machine, &extra);
    switch (kind) {
    case 0x18: case 0x1C: case 0x38: case 0x3C:    /* on condition true */
      taken = condition_true(cpu, r);
      break;
    case 0x98: case 0x9C: case 0xB8: case 0xBC:    /* on condition false */
      taken = !condition_true(cpu, r) ;
      break;
    case 0x58: case 0x5C: case 0x78: case 0x7C:    /* register non zero */
      taken = *reg_ptr(cpu, r) != 0;
      break;
    case 0xD8: case 0xDC:                          /* increment the register */
      taken = ++*reg_ptr(cpu, r) != 0;
      break;
    case 0xF8: case 0xFC:                          /* decrement the register */
      taken = --*reg_ptr(cpu, r) != 0;
      break;
    }
  }
  if (taken) {
    if (subroutine)
      push_return(cpu);
    cpu->iar = target & ADDRESS_MASK;
  }
  do_clocks(machine, CYCLES(3 + extra));
}

static void execute_return(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (condition_true(cpu, op & 3)) {
    pop_return(cpu);
    if ((op & 0xFC) == 0x34)                       /* RETE enables the interrupts */
      cpu->psu &= ~PSU_II;
  }
  do_clocks(machine, CYCLES(3));
}

static void execute_io(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  int      r = op & 3;
  uint8_t  address = 0;
  uint8_t *target = reg_ptr(cpu, r);
  int      cycles = 2;

  switch (op & 0xFC) {
  case 0x70:                                       /* REDD */
    *target = io_in(machine, IO_DATA, 0);
    set_cc(cpu, *target);
    break;
  case 0x30:                                       /* REDC */
    *target = io_in(machine, IO_CONTROL, 0);
    set_cc(cpu, *target);
    break;
  case 0x54:                                       /* REDE */
    address = fetch(machine);
    *target = io_in(machine, IO_EXTENDED, address);
    set_cc(cpu, *target);
    cycles = 3;
    break;
  case 0xF0:                                       /* WRTD */
    io_out(machine, IO_DATA, 0, *target);
    break;
  case 0xB0:                                       /* WRTC */
    io_out(machine, IO_CONTROL, 0, *target);
    break;
  case 0xD4:                                       /* WRTE */
    address = fetch(machine);
    io_out(machine, IO_EXTENDED, address, *target);
    cycles = 3;
    break;
  }
  do_clocks(machine, CYCLES(cycles));
}

static void execute_other(Machine *machine, uint8_t op) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  int      r = op & 3;
  uint8_t  before = cpu->psu;
  uint8_t *target;
  uint8_t  mask;

  switch (op & 0xFC) {
  case 0x10:                                       /* 10 11 undefined, SPSU, SPSL */
    if (op == 0x12) {
      cpu->r0 = psu_value(machine);
      set_cc(cpu, cpu->r0);
      do_clocks(machine, CYCLES(2));
    } else if (op == 0x13) {
      cpu->r0 = cpu->psl;
      set_cc(cpu, cpu->r0);
      do_clocks(machine, CYCLES(2));
    } else {
      warn_undefined(machine, op);
      do_clocks(machine, CYCLES(2));
    }
    return;
  case 0x90:                                       /* 90 91 undefined, LPSU, LPSL */
    if (op == 0x92) {
      cpu->psu = cpu->r0 & PSU_MASK;
      flag_changed(machine, before);
    } else if (op == 0x93) {
      cpu->psl = cpu->r0;
    } else {
      warn_undefined(machine, op);
    }
    do_clocks(machine, CYCLES(2));
    return;
  case 0x74:                                       /* CPSU CPSL PPSU PPSL */
    execute_psw_immediate(machine, op);
    return;
  case 0xB4:                                       /* TPSU TPSL, B6 B7 undefined */
    if (op == 0xB4 || op == 0xB5) {
      execute_psw_immediate(machine, op);
    } else {
      warn_undefined(machine, op);
      do_clocks(machine, CYCLES(2));
    }
    return;
  case 0x14: case 0x34:                            /* RETC RETE */
    execute_return(machine, op);
    return;
  case 0x30: case 0x54: case 0x70: case 0xB0: case 0xD4: case 0xF0:
    execute_io(machine, op);
    return;
  case 0x50: case 0xD0:                            /* RRR RRL */
    target = reg_ptr(cpu, r);
    *target = rotate(cpu, *target, (op & 0xFC) == 0xD0);
    set_cc(cpu, *target);
    do_clocks(machine, CYCLES(2));
    return;
  case 0x94:                                       /* DAR */
    target = reg_ptr(cpu, r);
    *target = decimal_adjust(cpu, *target);
    set_cc(cpu, *target);
    do_clocks(machine, CYCLES(3));
    return;
  case 0xF4:                                       /* TMI */
    target = reg_ptr(cpu, r);
    mask = fetch(machine);
    set_cc_value(cpu, ((*target & mask) == mask) ? 0 : 2);
    do_clocks(machine, CYCLES(3));
    return;
  default:
    execute_branch(machine, op);
    return;
  }
}

static void execute(Machine *machine, uint8_t op) {
  if (!(op & 0x10))
    execute_alu(machine, op);
  else
    execute_other(machine, op);
}

/* The interrupt acknowledge puts a byte on the bus, the processor executes a ZBSR with it */
static void interrupt_enter(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  vector = cpu->pins && cpu->pins->vector ? cpu->pins->vector(machine) : cpu->vector;
  int      disp = vector & 0x7F;
  uint16_t address;

  if (disp & 0x40)
    disp -= 128;
  address = (uint16_t) (disp & OFFSET_MASK);
  if (vector & 0x80)
    address = indirect(machine, address);
  cpu->halted = 0;
  cpu->intreq = 0;                                 /* the request is taken : a device asserts it again with irq() */
  push_return(cpu);
  cpu->psu |= PSU_II;
  cpu->iar = address & ADDRESS_MASK;
  do_clocks(machine, CYCLES(3));
}

static void exec(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  op;

  machine->clocks += machine->ticks;
  machine->ticks = 0;
  if ((machine->pending & I_SERVICE) && machine->console) {
    machine->console->Service();
    machine->pending &= ~I_SERVICE;
  }

  if (cpu->wake && cpu->cycles >= cpu->wake) {     /* a device asked for the time */
    cpu->wake = 0;
    if (cpu->pins && cpu->pins->tick)
      cpu->pins->tick(machine, cpu->cycles);
  }

  if (cpu->intreq && !(cpu->psu & PSU_II)) {
    interrupt_enter(machine);
    return;
  }
  if (cpu->halted) {                               /* HALT : a reset or an interrupt gets out */
    do_clocks(machine, CYCLES(1));
    machine->break_flag = 1;
    return;
  }
  machine->opcode_count++;

  op = fetch(machine);
  machine->opcode_stats[op]++;
  execute(machine, op);
}

//---------------------------------------
// control
//---------------------------------------

static int attach(Machine *machine) {
  CPU2650 *cpu;

  machine->cpu = calloc(1, sizeof(CPU2650));
  assert(machine->cpu != NULL);
  cpu = (CPU2650 *) machine->cpu;
  cpu->sense = 1;                                  /* a serial line idles high */
  return 0;
}

static int detach(Machine *machine) {
  return 0;
}

/*
 * RESET clears the interrupt inhibit bit, the interrupt waiting signal and the IAR (page 0, byte 0)
 * [manual : RESET, Start-up procedure].  The other registers keep their value.
 */
static void reset(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  before = cpu->psu;

  cpu->iar = 0;
  cpu->psu &= (uint8_t) ~PSU_II;
  cpu->halted = 0;
  cpu->intreq = 0;
  machine->pending = 0;
  machine->clocks += machine->ticks;
  machine->ticks = 0;
  flag_changed(machine, before);
}

/*
 * INTREQ : irq() asserts the request.  It is cleared when the processor takes the interrupt
 * (a device that still wants to interrupt calls irq() again), or by setreg("INTREQ", 0).
 */
static void irq(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  cpu->intreq = 1;
}

static void nmi(Machine *machine) {
}

static void service(Machine *machine) {
  machine->pending |= I_SERVICE;
}

//---------------------------------------
// registers
//---------------------------------------

static uint16_t getreg(Machine *machine, const char *name) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;

  if (strcasecmp(name, "PC") == 0 || strcasecmp(name, "IAR") == 0)
    return cpu->iar;
  else if (strcasecmp(name, "R0") == 0)
    return cpu->r0;
  else if (strcasecmp(name, "R1") == 0)
    return *reg_ptr(cpu, 1);
  else if (strcasecmp(name, "R2") == 0)
    return *reg_ptr(cpu, 2);
  else if (strcasecmp(name, "R3") == 0)
    return *reg_ptr(cpu, 3);
  else if (strcasecmp(name, "R4") == 0)
    return cpu->rb[1][0];
  else if (strcasecmp(name, "R5") == 0)
    return cpu->rb[1][1];
  else if (strcasecmp(name, "R6") == 0)
    return cpu->rb[1][2];
  else if (strcasecmp(name, "B0R1") == 0)
    return cpu->rb[0][0];
  else if (strcasecmp(name, "B0R2") == 0)
    return cpu->rb[0][1];
  else if (strcasecmp(name, "B0R3") == 0)
    return cpu->rb[0][2];
  else if (strcasecmp(name, "PSU") == 0)
    return psu_value(machine);
  else if (strcasecmp(name, "PSL") == 0)
    return cpu->psl;
  else if (strcasecmp(name, "PSW") == 0)
    return (uint16_t) ((psu_value(machine) << 8) | cpu->psl);
  else if (strcasecmp(name, "SP") == 0)
    return cpu->psu & PSU_SP;
  else if (strcasecmp(name, "CC") == 0)
    return (uint16_t) cc_field(cpu);
  else if (strcasecmp(name, "SENSE") == 0)
    return (uint16_t) sense_level(machine);
  else if (strcasecmp(name, "FLAG") == 0)
    return (cpu->psu & PSU_F) ? 1 : 0;
  else if (strcasecmp(name, "INTREQ") == 0)
    return cpu->intreq;
  return 0;
}

static void setreg(Machine *machine, const char *name, const uint16_t value) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  before = cpu->psu;

  if (strcasecmp(name, "PC") == 0 || strcasecmp(name, "IAR") == 0)
    cpu->iar = value & ADDRESS_MASK;
  else if (strcasecmp(name, "R0") == 0)
    cpu->r0 = (uint8_t) value;
  else if (strcasecmp(name, "R1") == 0)
    *reg_ptr(cpu, 1) = (uint8_t) value;
  else if (strcasecmp(name, "R2") == 0)
    *reg_ptr(cpu, 2) = (uint8_t) value;
  else if (strcasecmp(name, "R3") == 0)
    *reg_ptr(cpu, 3) = (uint8_t) value;
  else if (strcasecmp(name, "R4") == 0)
    cpu->rb[1][0] = (uint8_t) value;
  else if (strcasecmp(name, "R5") == 0)
    cpu->rb[1][1] = (uint8_t) value;
  else if (strcasecmp(name, "R6") == 0)
    cpu->rb[1][2] = (uint8_t) value;
  else if (strcasecmp(name, "B0R1") == 0)
    cpu->rb[0][0] = (uint8_t) value;
  else if (strcasecmp(name, "B0R2") == 0)
    cpu->rb[0][1] = (uint8_t) value;
  else if (strcasecmp(name, "B0R3") == 0)
    cpu->rb[0][2] = (uint8_t) value;
  else if (strcasecmp(name, "PSU") == 0)
    cpu->psu = (uint8_t) (value & PSU_MASK);
  else if (strcasecmp(name, "PSL") == 0)
    cpu->psl = (uint8_t) value;
  else if (strcasecmp(name, "PSW") == 0) {
    cpu->psu = (uint8_t) ((value >> 8) & PSU_MASK);
    cpu->psl = (uint8_t) value;
  } else if (strcasecmp(name, "SP") == 0)
    cpu->psu = (cpu->psu & ~PSU_SP) | (uint8_t) (value & PSU_SP);
  else if (strcasecmp(name, "SENSE") == 0)
    cpu->sense = value ? 1 : 0;
  else if (strcasecmp(name, "INTREQ") == 0)
    cpu->intreq = value ? 1 : 0;
  else if (strcasecmp(name, "VECTOR") == 0)
    cpu->vector = (uint8_t) value;
  flag_changed(machine, before);
}

static void regs(Machine *machine) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  psu = psu_value(machine);
  char     flags[16];

  flags[0] = (psu & PSU_S)      ? 'S' : '-';
  flags[1] = (psu & PSU_F)      ? 'F' : '-';
  flags[2] = (psu & PSU_II)     ? 'I' : '-';
  flags[3] = (cpu->psl & PSL_IDC) ? 'D' : '-';
  flags[4] = (cpu->psl & PSL_RS)  ? 'B' : '-';
  flags[5] = (cpu->psl & PSL_WC)  ? 'W' : '-';
  flags[6] = (cpu->psl & PSL_OVF) ? 'V' : '-';
  flags[7] = (cpu->psl & PSL_COM) ? 'L' : '-';
  flags[8] = (cpu->psl & PSL_C)   ? 'C' : '-';
  flags[9] = '\0';
  printf(" PC   R0 R1 R2 R3 R4 R5 R6 PSU PSL CC SP SFIDBWVLC cycles\n");
  printf("%04X%c %02X %02X %02X %02X %02X %02X %02X  %02X  %02X  %d  %d %s %llu\n",
         cpu->iar, machine->breakpoints[cpu->iar] ? '*' : ' ',
         cpu->r0,
         *reg_ptr(cpu, 1), *reg_ptr(cpu, 2), *reg_ptr(cpu, 3),
         cpu->rb[1][0], cpu->rb[1][1], cpu->rb[1][2],
         psu, cpu->psl, cc_field(cpu), cpu->psu & PSU_SP, flags,
         (unsigned long long) cpu->cycles);
  printf("R1 R2 R3 of the bank %d : %02X %02X %02X   RAS", (cpu->psl & PSL_RS) ? 0 : 1,
         (cpu->psl & PSL_RS) ? cpu->rb[0][0] : cpu->rb[1][0],
         (cpu->psl & PSL_RS) ? cpu->rb[0][1] : cpu->rb[1][1],
         (cpu->psl & PSL_RS) ? cpu->rb[0][2] : cpu->rb[1][2]);
  for (int i = 0; i < 8; i++)
    printf(" %04X%c", cpu->ras[i], (i == (cpu->psu & PSU_SP)) ? '<' : ' ');
  printf("\n");
}

//---------------------------------------
// disassembler
//---------------------------------------

static const char *alu_names[8][4] = {
  { "LODZ", "LODI", "LODR", "LODA" },
  { "EORZ", "EORI", "EORR", "EORA" },
  { "ANDZ", "ANDI", "ANDR", "ANDA" },
  { "IORZ", "IORI", "IORR", "IORA" },
  { "ADDZ", "ADDI", "ADDR", "ADDA" },
  { "SUBZ", "SUBI", "SUBR", "SUBA" },
  { "STRZ", NULL,   "STRR", "STRA" },
  { "COMZ", "COMI", "COMR", "COMA" }
};

static const char *condition_names[4] = { "EQ", "GT", "LT", "UN" };

/* Mnemonic with its register or condition, for the statistics. NULL : not an opcode. */
static const char *opcode_name(uint8_t op) {
  if (!(op & 0x10)) {
    int group = op >> 5, mode = (op >> 2) & 3;

    if (mode == 0 && (op & 3) == 0) {
      if (group == G_AND) return "HALT";
      if (group == G_STR) return "NOP";
      if (group == G_LOD) return NULL;
    }
    return alu_names[group][mode];
  }
  switch (op & 0xFC) {
  case 0x10: return op == 0x12 ? "SPSU" : op == 0x13 ? "SPSL" : NULL;
  case 0x14: return "RETC";
  case 0x18: return "BCTR";
  case 0x1C: return "BCTA";
  case 0x30: return "REDC";
  case 0x34: return "RETE";
  case 0x38: return "BSTR";
  case 0x3C: return "BSTA";
  case 0x50: return "RRR";
  case 0x54: return "REDE";
  case 0x58: return "BRNR";
  case 0x5C: return "BRNA";
  case 0x70: return "REDD";
  case 0x74: return op == 0x74 ? "CPSU" : op == 0x75 ? "CPSL" : op == 0x76 ? "PPSU" : "PPSL";
  case 0x78: return "BSNR";
  case 0x7C: return "BSNA";
  case 0x90: return op == 0x92 ? "LPSU" : op == 0x93 ? "LPSL" : NULL;
  case 0x94: return "DAR";
  case 0x98: return op == 0x9B ? "ZBRR" : "BCFR";
  case 0x9C: return op == 0x9F ? "BXA" : "BCFA";
  case 0xB0: return "WRTC";
  case 0xB4: return op == 0xB4 ? "TPSU" : op == 0xB5 ? "TPSL" : NULL;
  case 0xB8: return op == 0xBB ? "ZBSR" : "BSFR";
  case 0xBC: return op == 0xBF ? "BSXA" : "BSFA";
  case 0xD0: return "RRL";
  case 0xD4: return "WRTE";
  case 0xD8: return "BIRR";
  case 0xDC: return "BIRA";
  case 0xF0: return "WRTD";
  case 0xF4: return "TMI";
  case 0xF8: return "BDRR";
  case 0xFC: return "BDRA";
  }
  return NULL;
}

static uint16_t dasm(Machine *machine, uint16_t addr, uint8_t trace) {
  CPU2650 *cpu = (CPU2650 *) machine->cpu;
  uint8_t  op = MMURead(machine, addr);
  uint8_t  b1 = 0, b2 = 0;
  int      length = 1;
  int      r = op & 3;
  int      mode = (op >> 2) & 3;
  int      ind = 0;
  const char *name = opcode_name(op);
  char     text[80], operand[48], suffix[8];
  uint16_t target, next, page = addr & PAGE_MASK;
  int      disp;

  text[0] = operand[0] = suffix[0] = '\0';
  if (name == NULL) {
    snprintf(text, sizeof(text), ".BYTE $%02X", op);
  } else if (!(op & 0x10)) {                               /* ALU group */
    int group = op >> 5;

    switch (mode) {
    case 0:
      if (name[0] == 'H' || name[0] == 'N')
        snprintf(text, sizeof(text), "%s", name);
      else
        snprintf(text, sizeof(text), "%-5sR%d", name, r);
      break;
    case 1:
      length = 2;
      b1 = MMURead(machine, add_in_page(addr, 1));
      snprintf(text, sizeof(text), "%s,R%d $%02X", name, r, b1);
      break;
    case 2:
      length = 2;
      b1 = MMURead(machine, add_in_page(addr, 1));
      disp = b1 & 0x7F;
      if (disp & 0x40)
        disp -= 128;
      next = add_in_page(addr, 2);
      target = add_in_page(next, disp);
      snprintf(text, sizeof(text), "%s,R%d %s$%04X", name, r, (b1 & 0x80) ? "*" : "", target);
      break;
    default: {
      int control;
      uint16_t offset;

      length = 3;
      b1 = MMURead(machine, add_in_page(addr, 1));
      b2 = MMURead(machine, add_in_page(addr, 2));
      control = (b1 >> 5) & 3;
      offset = (uint16_t) (((b1 & 0x1F) << 8) | b2);
      target = page | offset;
      if (control == 0)
        snprintf(text, sizeof(text), "%s,R%d %s$%04X", name, r, (b1 & 0x80) ? "*" : "", target);
      else
        snprintf(text, sizeof(text), "%s,R%d %s$%04X,R%d%s", name, r, (b1 & 0x80) ? "*" : "", target, r,
                 control == 1 ? ",+" : control == 2 ? ",-" : "");
      break;
    }
    }
    (void) group;
  } else {
    switch (op & 0xFC) {
    case 0x18: case 0x38: case 0x98: case 0xB8:            /* relative branches on a condition */
    case 0x58: case 0x78: case 0xD8: case 0xF8:            /* on a register */
      length = 2;
      b1 = MMURead(machine, add_in_page(addr, 1));
      if (op == 0x9B || op == 0xBB) {
        disp = b1 & 0x7F;
        if (disp & 0x40)
          disp -= 128;
        target = (uint16_t) (disp & OFFSET_MASK);
        snprintf(text, sizeof(text), "%-5s %s$%04X", name, (b1 & 0x80) ? "*" : "", target);
      } else {
        disp = b1 & 0x7F;
        if (disp & 0x40)
          disp -= 128;
        target = add_in_page(add_in_page(addr, 2), disp);
        if ((op & 0xFC) == 0x18 || (op & 0xFC) == 0x38 || (op & 0xFC) == 0x98 || (op & 0xFC) == 0xB8)
          snprintf(text, sizeof(text), "%s,%s %s$%04X", name, condition_names[r], (b1 & 0x80) ? "*" : "", target);
        else
          snprintf(text, sizeof(text), "%s,R%d %s$%04X", name, r, (b1 & 0x80) ? "*" : "", target);
      }
      break;
    case 0x1C: case 0x3C: case 0x9C: case 0xBC:
    case 0x5C: case 0x7C: case 0xDC: case 0xFC:            /* absolute branches */
      length = 3;
      b1 = MMURead(machine, add_in_page(addr, 1));
      b2 = MMURead(machine, add_in_page(addr, 2));
      target = (uint16_t) (((b1 & 0x7F) << 8) | b2);
      if (op == 0x9F || op == 0xBF)
        snprintf(text, sizeof(text), "%-5s %s$%04X,R3", name, (b1 & 0x80) ? "*" : "", target);
      else if ((op & 0xFC) == 0x1C || (op & 0xFC) == 0x3C || (op & 0xFC) == 0x9C || (op & 0xFC) == 0xBC)
        snprintf(text, sizeof(text), "%s,%s %s$%04X", name, condition_names[r], (b1 & 0x80) ? "*" : "", target);
      else
        snprintf(text, sizeof(text), "%s,R%d %s$%04X", name, r, (b1 & 0x80) ? "*" : "", target);
      break;
    case 0x14: case 0x34:
      snprintf(text, sizeof(text), "%s,%s", name, condition_names[r]);
      break;
    case 0x50: case 0xD0: case 0x30: case 0x70: case 0xB0: case 0xF0: case 0x94:
      snprintf(text, sizeof(text), "%s,R%d", name, r);
      break;
    case 0x54: case 0xD4: case 0xF4:
      length = 2;
      b1 = MMURead(machine, add_in_page(addr, 1));
      snprintf(text, sizeof(text), "%s,R%d $%02X", name, r, b1);
      break;
    case 0x74: case 0xB4:
      length = 2;
      b1 = MMURead(machine, add_in_page(addr, 1));
      snprintf(text, sizeof(text), "%-5s $%02X", name, b1);
      break;
    default:
      snprintf(text, sizeof(text), "%s", name);
      break;
    }
  }
  (void) ind;

  printf("%04X:%c ", addr, machine->breakpoints[addr] ? '*' : ' ');
  if (length == 1)
    printf("%02X          %-26s", op, text);
  else if (length == 2)
    printf("%02X %02X       %-26s", op, b1, text);
  else
    printf("%02X %02X %02X    %-26s", op, b1, b2, text);
  if (trace)
    printf(" R0=%02X R1=%02X R2=%02X R3=%02X PSU=%02X PSL=%02X %d %llu",
           cpu->r0, *reg_ptr(cpu, 1), *reg_ptr(cpu, 2), *reg_ptr(cpu, 3),
           psu_value(machine), cpu->psl, machine->ticks, (unsigned long long) machine->clocks);
  printf("\n");
  return length;
}

static void assm(Machine *machine, uint16_t start) {
  printf("no inline assembler for the 2650, use as2650 and load the hex file\n");
}

static void listop(Machine *machine) {
  int i;

  printf("OP NAME   COUNT\n");
  for (i = 0; i < 256; i++) {
    if (machine->opcode_stats[i] > 0) {
      const char *name = opcode_name((uint8_t) i);
      double opcount = (double) machine->opcode_stats[i];
      double total   = (double) machine->opcode_count;

      printf("%02X  %-4s %10lld %5.2f\n", i, name ? name : "???",
             machine->opcode_stats[i], opcount * 100.0 / total);
    }
  }
}
