/* Independent reference model of the NMOS 6502 (documented opcodes only), written for
 * differential testing.  Decimal mode follows Bruce Clark's description of the NMOS
 * behaviour ("Decimal Mode" tutorial, sequences 1-3 for ADC/SBC).  The B flag is not stored. */
#include <stdint.h>

typedef struct { uint8_t A, X, Y, S, P; uint16_t PC; int illegal; int cycles; } Ref;

extern uint8_t rmem[65536];
static int ref_cmos = 0;              /* 1: 65C02 decimal-mode flag behaviour */
extern void    ref_write_hook(uint16_t addr);     /* called for every write */

#define RC 0x01
#define RZ 0x02
#define RI 0x04
#define RD 0x08
#define RV 0x40
#define RN 0x80

static uint8_t rd(uint16_t a) { return rmem[a]; }
static void    wr(uint16_t a, uint8_t v) { rmem[a] = v; ref_write_hook(a); }
static void    push(Ref *c, uint8_t v) { wr(0x100 | c->S--, v); }
static uint8_t pull(Ref *c) { return rd(0x100 | ++c->S); }
static void    setnz(Ref *c, uint8_t v) { c->P = (c->P & ~(RN | RZ)) | (v & 0x80) | (v == 0 ? RZ : 0); }

static void ref_adc(Ref *c, uint8_t b) {
  uint8_t a = c->A; int carry = c->P & RC; int sum = a + b + carry;
  if (c->P & RD) {
    int al = (a & 0x0F) + (b & 0x0F) + carry;
    int t;
    if (al >= 0x0A) al = ((al + 0x06) & 0x0F) + 0x10;
    t = (a & 0xF0) + (b & 0xF0) + al;
    c->P &= ~(RN | RV | RZ | RC);
    if (t & 0x80) c->P |= RN;                                   /* N, V from the intermediate result */
    if (~(a ^ b) & (a ^ t) & 0x80) c->P |= RV;
    if ((sum & 0xFF) == 0) c->P |= RZ;                          /* Z from the binary result */
    if (t >= 0xA0) t += 0x60;
    if (t >= 0x100) c->P |= RC;
    c->A = t & 0xFF;
    if (ref_cmos) setnz(c, c->A);                               /* 65C02: N and Z describe the final result */
  } else {
    c->P &= ~(RN | RV | RZ | RC);
    if (~(a ^ b) & (a ^ sum) & 0x80) c->P |= RV;
    if (sum > 0xFF) c->P |= RC;
    c->A = sum & 0xFF; setnz(c, c->A);
  }
}

static void ref_sbc(Ref *c, uint8_t b) {
  uint8_t a = c->A; int carry = c->P & RC; int diff = a - b - (1 - carry);
  uint8_t bin = diff & 0xFF;
  c->P &= ~(RN | RV | RZ | RC);                                 /* flags are the binary ones, also in decimal mode */
  if ((a ^ b) & (a ^ bin) & 0x80) c->P |= RV;
  if (diff >= 0) c->P |= RC;
  setnz(c, bin);
  if (c->P & RD) {
    int al = (a & 0x0F) - (b & 0x0F) + carry - 1;
    int t;
    if (al < 0) al = ((al - 0x06) & 0x0F) - 0x10;
    t = (a & 0xF0) - (b & 0xF0) + al;
    if (t < 0) t -= 0x60;
    c->A = t & 0xFF;
    if (ref_cmos) setnz(c, c->A);                               /* 65C02: N and Z describe the final result */
  } else
    c->A = bin;
}

static void ref_cmp(Ref *c, uint8_t r, uint8_t b) {
  int d = r - b;
  c->P &= ~RC; if (d >= 0) c->P |= RC;
  setnz(c, d & 0xFF);
}

static uint8_t ref_shift(Ref *c, int kind, uint8_t v) {         /* 0 ASL 1 ROL 2 LSR 3 ROR */
  int cin = c->P & RC; uint8_t r;
  c->P &= ~RC;
  if (kind < 2) { if (v & 0x80) c->P |= RC; r = v << 1; if (kind == 1) r |= cin; }
  else          { if (v & 0x01) c->P |= RC; r = v >> 1; if (kind == 3) r |= cin << 7; }
  setnz(c, r);
  return r;
}

enum { M_IMM, M_ZP, M_ZPX, M_ZPY, M_ABS, M_ABX, M_ABY, M_INX, M_INY, M_ACC, M_NONE };

/* effective address; *cross is set when an indexed read crosses a page */
static uint16_t ref_ea(Ref *c, int mode, int *cross) {
  uint16_t base; uint8_t zp; *cross = 0;
  switch (mode) {
  case M_IMM: return c->PC++;
  case M_ZP:  return rd(c->PC++);
  case M_ZPX: return (uint8_t) (rd(c->PC++) + c->X);
  case M_ZPY: return (uint8_t) (rd(c->PC++) + c->Y);
  case M_ABS: base = rd(c->PC++); base |= rd(c->PC++) << 8; return base;
  case M_ABX: base = rd(c->PC++); base |= rd(c->PC++) << 8; *cross = ((base & 0xFF) + c->X) > 0xFF; return base + c->X;
  case M_ABY: base = rd(c->PC++); base |= rd(c->PC++) << 8; *cross = ((base & 0xFF) + c->Y) > 0xFF; return base + c->Y;
  case M_INX: zp = rd(c->PC++) + c->X; base = rd(zp) | (rd((uint8_t) (zp + 1)) << 8); return base;
  case M_INY: zp = rd(c->PC++); base = rd(zp) | (rd((uint8_t) (zp + 1)) << 8);
              *cross = ((base & 0xFF) + c->Y) > 0xFF; return base + c->Y;
  }
  return 0;
}

static void ref_branch(Ref *c, int cond) {
  int8_t off = rd(c->PC++); uint16_t old;
  c->cycles = 2;
  if (cond) { old = c->PC; c->PC += off; c->cycles += 1 + ((old & 0xFF00) != (c->PC & 0xFF00)); }
}

/* one instruction; c->illegal is set for the undocumented opcodes (nothing is done) */
static void ref_step(Ref *c) {
  uint8_t op = rd(c->PC++), v; int aaa = op >> 5, bbb = (op >> 2) & 7, cc = op & 3;
  int mode = M_NONE, cross, store = 0, rmw = 0; uint16_t ea; int base;
  static const int cyc01[8] = { 6, 3, 2, 4, 5, 4, 4, 4 };
  c->illegal = 0; c->cycles = 2;

  switch (op) {
  case 0x00: c->PC++; push(c, c->PC >> 8); push(c, c->PC & 0xFF); push(c, c->P | 0x30); c->P |= RI;
             c->PC = rd(0xFFFE) | (rd(0xFFFF) << 8); c->cycles = 7; return;
  case 0x20: { uint8_t lo = rd(c->PC++); push(c, c->PC >> 8); push(c, c->PC & 0xFF); c->PC = lo | (rd(c->PC) << 8); c->cycles = 6; return; }
  case 0x40: c->P = (pull(c) | 0x20) & ~0x10; c->PC = pull(c); c->PC |= pull(c) << 8; c->cycles = 6; return;
  case 0x60: c->PC = pull(c); c->PC |= pull(c) << 8; c->PC++; c->cycles = 6; return;
  case 0x08: push(c, c->P | 0x30); c->cycles = 3; return;
  case 0x28: c->P = (pull(c) | 0x20) & ~0x10; c->cycles = 4; return;
  case 0x48: push(c, c->A); c->cycles = 3; return;
  case 0x68: c->A = pull(c); setnz(c, c->A); c->cycles = 4; return;
  case 0x88: c->Y--; setnz(c, c->Y); return;
  case 0xA8: c->Y = c->A; setnz(c, c->Y); return;
  case 0xC8: c->Y++; setnz(c, c->Y); return;
  case 0xE8: c->X++; setnz(c, c->X); return;
  case 0xCA: c->X--; setnz(c, c->X); return;
  case 0x18: c->P &= ~RC; return;  case 0x38: c->P |= RC; return;
  case 0x58: c->P &= ~RI; return;  case 0x78: c->P |= RI; return;
  case 0xB8: c->P &= ~RV; return;
  case 0xD8: c->P &= ~RD; return;  case 0xF8: c->P |= RD; return;
  case 0x98: c->A = c->Y; setnz(c, c->A); return;
  case 0x8A: c->A = c->X; setnz(c, c->A); return;
  case 0xAA: c->X = c->A; setnz(c, c->X); return;
  case 0x9A: c->S = c->X; return;
  case 0xBA: c->X = c->S; setnz(c, c->X); return;
  case 0xEA: return;
  case 0x4C: ea = ref_ea(c, M_ABS, &cross); c->PC = ea; c->cycles = 3; return;
  case 0x6C: { uint16_t p = ref_ea(c, M_ABS, &cross); c->PC = rd(p) | (rd((p & 0xFF00) | ((p + 1) & 0xFF)) << 8); c->cycles = 5; return; }
  }
  if ((op & 0x1F) == 0x10) {                                       /* branches */
    int flag = ((int[]) { c->P & RN, c->P & RV, c->P & RC, c->P & RZ })[op >> 6];
    ref_branch(c, (flag != 0) == ((op >> 5) & 1));
    return;
  }
  /* addressing mode and legality by group */
  if (cc == 1) {
    if (op == 0x89) { c->illegal = 1; return; }
    mode = (int[]) { M_INX, M_ZP, M_IMM, M_ABS, M_INY, M_ZPX, M_ABY, M_ABX }[bbb];
    store = (aaa == 4);
  } else if (cc == 2) {
    if (aaa < 4) {                                                 /* ASL ROL LSR ROR */
      if (bbb == 0 || bbb == 4 || bbb == 6) { c->illegal = 1; return; }
      mode = (int[]) { 0, M_ZP, M_ACC, M_ABS, 0, M_ZPX, 0, M_ABX }[bbb]; rmw = 1;
    } else if (aaa == 4) {                                         /* STX */
      if (bbb == 1) mode = M_ZP; else if (bbb == 3) mode = M_ABS; else if (bbb == 5) mode = M_ZPY; else { c->illegal = 1; return; }
      store = 1;
    } else if (aaa == 5) {                                         /* LDX */
      if (bbb == 4 || bbb == 6 || bbb == 2) { c->illegal = 1; return; }
      mode = (int[]) { M_IMM, M_ZP, 0, M_ABS, 0, M_ZPY, 0, M_ABY }[bbb];
    } else {                                                       /* DEC INC */
      if (bbb == 0 || bbb == 2 || bbb == 4 || bbb == 6) { c->illegal = 1; return; }
      mode = (int[]) { 0, M_ZP, 0, M_ABS, 0, M_ZPX, 0, M_ABX }[bbb]; rmw = 1;
    }
  } else if (cc == 0) {
    if (aaa == 1 && (bbb == 1 || bbb == 3)) mode = (bbb == 1) ? M_ZP : M_ABS;                  /* BIT */
    else if (aaa == 4 && (bbb == 1 || bbb == 3 || bbb == 5)) { mode = (int[]) { 0, M_ZP, 0, M_ABS, 0, M_ZPX }[bbb]; store = 1; }
    else if (aaa == 5 && (bbb == 0 || bbb == 1 || bbb == 3 || bbb == 5 || bbb == 7)) mode = (int[]) { M_IMM, M_ZP, 0, M_ABS, 0, M_ZPX, 0, M_ABX }[bbb];
    else if ((aaa == 6 || aaa == 7) && (bbb == 0 || bbb == 1 || bbb == 3)) mode = (int[]) { M_IMM, M_ZP, 0, M_ABS }[bbb];
    else { c->illegal = 1; return; }
  } else { c->illegal = 1; return; }

  if (mode == M_ACC) {
    c->A = ref_shift(c, aaa, c->A); c->cycles = 2; return;
  }
  ea = ref_ea(c, mode, &cross);
  /* cycles */
  if (cc == 1) {
    c->cycles = cyc01[bbb];
    if (store && (mode == M_ABX || mode == M_ABY)) c->cycles = 5;
    else if (store && mode == M_INY) c->cycles = 6;
    else if (cross) c->cycles++;
  } else if (rmw) {
    c->cycles = (int[]) { 0, 5, 0, 6, 0, 6, 0, 7 }[bbb];
  } else {
    c->cycles = (mode == M_IMM) ? 2 : (mode == M_ZP) ? 3 : (mode == M_ABS) ? 4 : (mode == M_ZPX || mode == M_ZPY) ? 4 : 4;
    if (cross) c->cycles++;
  }
  (void) base;

  if (cc == 1) {
    if (aaa == 4) { wr(ea, c->A); return; }
    v = rd(ea);
    switch (aaa) {
    case 0: c->A |= v; setnz(c, c->A); break;
    case 1: c->A &= v; setnz(c, c->A); break;
    case 2: c->A ^= v; setnz(c, c->A); break;
    case 3: ref_adc(c, v); break;
    case 5: c->A = v; setnz(c, c->A); break;
    case 6: ref_cmp(c, c->A, v); break;
    case 7: ref_sbc(c, v); break;
    }
    return;
  }
  if (cc == 2) {
    if (aaa == 4) { wr(ea, c->X); return; }
    v = rd(ea);
    if (aaa == 5) { c->X = v; setnz(c, c->X); return; }
    if (aaa < 4) v = ref_shift(c, aaa, v);
    else if (aaa == 6) { v--; setnz(c, v); }
    else               { v++; setnz(c, v); }
    wr(ea, v);
    return;
  }
  /* cc == 0 */
  if (aaa == 4) { wr(ea, c->Y); return; }
  v = rd(ea);
  switch (aaa) {
  case 1: c->P = (c->P & ~(RN | RV | RZ)) | (v & (RN | RV)) | ((c->A & v) == 0 ? RZ : 0); break;
  case 5: c->Y = v; setnz(c, c->Y); break;
  case 6: ref_cmp(c, c->Y, v); break;
  case 7: ref_cmp(c, c->X, v); break;
  }
}
