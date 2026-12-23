/* Independent reference model of the 65C02 family, built on ref6502.h.
 * Variants: ref_bitops (Rockwell/WDC RMBn SMBn BBRn BBSn), ref_waitstop (WDC WAI STP).
 * Unused opcodes are NOPs with the length given in nop_len[]. */
#include "ref6502.h"

static int ref_bitops = 0, ref_waitstop = 0;
static int ref_wait = 0, ref_stop = 0;

static int nop_len(uint8_t op) {
  switch (op) {
  case 0x02: case 0x22: case 0x42: case 0x62: case 0x82: case 0xC2: case 0xE2: return 2;
  case 0x44: case 0x54: case 0xD4: case 0xF4: return 2;
  case 0x5C: case 0xDC: case 0xFC: return 3;
  }
  return 1;
}

static uint16_t zp_ptr(Ref *c) { uint8_t z = rd(c->PC++); return rd(z) | (rd((uint8_t) (z + 1)) << 8); }

static void ref65_step(Ref *c) {
  uint8_t op = rd(c->PC), v; uint16_t ea; int cross, n;
  ref_wait = ref_stop = 0;
  c->illegal = 0;
  switch (op) {
  case 0x80: c->PC++; ref_branch(c, 1); return;                                  /* BRA */
  case 0x5A: c->PC++; push(c, c->Y); return;                                     /* PHY */
  case 0xDA: c->PC++; push(c, c->X); return;                                     /* PHX */
  case 0x7A: c->PC++; c->Y = pull(c); setnz(c, c->Y); return;                    /* PLY */
  case 0xFA: c->PC++; c->X = pull(c); setnz(c, c->X); return;                    /* PLX */
  case 0x1A: c->PC++; c->A++; setnz(c, c->A); return;                            /* INC A */
  case 0x3A: c->PC++; c->A--; setnz(c, c->A); return;                            /* DEC A */
  case 0x64: c->PC++; ea = ref_ea(c, M_ZP, &cross);  wr(ea, 0); return;          /* STZ */
  case 0x74: c->PC++; ea = ref_ea(c, M_ZPX, &cross); wr(ea, 0); return;
  case 0x9C: c->PC++; ea = ref_ea(c, M_ABS, &cross); wr(ea, 0); return;
  case 0x9E: c->PC++; ea = ref_ea(c, M_ABX, &cross); wr(ea, 0); return;
  case 0x04: case 0x0C: case 0x14: case 0x1C:                                     /* TSB TRB */
    c->PC++; ea = ref_ea(c, (op & 8) ? M_ABS : M_ZP, &cross); v = rd(ea);
    c->P = (c->P & ~RZ) | ((c->A & v) == 0 ? RZ : 0);
    wr(ea, (op & 0x10) ? (v & ~c->A) : (v | c->A)); return;
  case 0x89: c->PC++; ea = ref_ea(c, M_IMM, &cross); v = rd(ea);                  /* BIT # : Z only */
             c->P = (c->P & ~RZ) | ((c->A & v) == 0 ? RZ : 0); return;
  case 0x34: case 0x3C: c->PC++; ea = ref_ea(c, op == 0x34 ? M_ZPX : M_ABX, &cross); v = rd(ea);   /* BIT zp,X  abs,X */
             c->P = (c->P & ~(RN | RV | RZ)) | (v & (RN | RV)) | ((c->A & v) == 0 ? RZ : 0); return;
  case 0x12: case 0x32: case 0x52: case 0x72: case 0x92: case 0xB2: case 0xD2: case 0xF2:   /* (zp) */
    c->PC++; ea = zp_ptr(c);
    switch (op >> 5) {
    case 0: c->A |= rd(ea); setnz(c, c->A); break;
    case 1: c->A &= rd(ea); setnz(c, c->A); break;
    case 2: c->A ^= rd(ea); setnz(c, c->A); break;
    case 3: ref_adc(c, rd(ea)); break;
    case 4: wr(ea, c->A); break;
    case 5: c->A = rd(ea); setnz(c, c->A); break;
    case 6: ref_cmp(c, c->A, rd(ea)); break;
    case 7: ref_sbc(c, rd(ea)); break;
    }
    return;
  case 0x7C: { uint16_t p; c->PC++; p = ref_ea(c, M_ABS, &cross) + c->X; c->PC = rd(p) | (rd((uint16_t) (p + 1)) << 8); return; }  /* JMP (a,X) */
  case 0x6C: { uint16_t p; c->PC++; p = ref_ea(c, M_ABS, &cross); c->PC = rd(p) | (rd((uint16_t) (p + 1)) << 8); return; }          /* no page bug */
  case 0x00: c->PC++; c->PC++; push(c, c->PC >> 8); push(c, c->PC & 0xFF); push(c, c->P | 0x30); c->P |= RI; c->P &= ~RD;
             c->PC = rd(0xFFFE) | (rd(0xFFFF) << 8); return;
  case 0xCB: if (ref_waitstop) { c->PC++; ref_wait = 1; return; } break;
  case 0xDB: if (ref_waitstop) { c->PC++; ref_stop = 1; return; } break;
  }
  if (ref_bitops && (op & 0x07) == 0x07) {                                        /* RMBn SMBn */
    n = (op >> 4) & 7; c->PC++; ea = ref_ea(c, M_ZP, &cross); v = rd(ea);
    wr(ea, (op & 0x80) ? (v | (1 << n)) : (v & ~(1 << n))); return;
  }
  if (ref_bitops && (op & 0x0F) == 0x0F) {                                        /* BBRn BBSn */
    int8_t off; n = (op >> 4) & 7; c->PC++; ea = ref_ea(c, M_ZP, &cross); v = rd(ea); off = rd(c->PC++);
    if (((v >> n) & 1) == ((op & 0x80) ? 1 : 0)) c->PC += off;
    return;
  }
  ref_step(c);
  if (c->illegal) { c->illegal = 0; c->PC += nop_len(op) - 1; }                   /* NOP of the right length */
}
