/* differential test: the user's 6502 core against ref6502.h */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "machine.h"
#include "processors/6502/6502.h"
#include "ref6502.h"

uint8_t rmem[65536];
static uint8_t  umem[65536];
static uint16_t wlog[64]; static int wcount;
void ref_write_hook(uint16_t a) { if (wcount < 64) wlog[wcount++] = a; }
static uint16_t ulog[64]; static int ucount;

/* stubs for the bus and the monitor helpers used by 6502.c */
uint8_t MMURead(Machine *m, uint16_t a) { return umem[a]; }
void    MMUWrite(Machine *m, uint16_t a, uint8_t v) { umem[a] = v; if (ucount < 64) ulog[ucount++] = a; }
char   *GetString(char *a, size_t b, int *c, char *d) { return NULL; }
void    strupper(char *s) {}

extern Processor *ProcessorInit();
static unsigned long long seed = 88172645463325252ULL;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (uint32_t) (seed >> 16); }
static uint8_t  pick8(void) { static const uint8_t v[] = { 0x00, 0x01, 0x7F, 0x80, 0xFF, 0xFE, 0x0F, 0x10, 0x99, 0x09 }; return (rnd() & 3) ? (uint8_t) rnd() : v[rnd() % 10]; }

static int fails[256], cyc_fails[256], tests[256];
static int shown[256];

int main(int argc, char **argv) {
  Processor *p = ProcessorInit();
  Machine *m = calloc(1, sizeof(Machine));
  int n = argc > 1 ? atoi(argv[1]) : 3000, op, i, k;
  int only_decimal = argc > 2 ? atoi(argv[2]) : -1;       /* -1 mixed, 0 binary only, 1 decimal only */
  int illegal_ok = 0, illegal_total = 0;
  p->attach(m);
  for (op = 0; op < 256; op++) {
    for (i = 0; i < n; i++) {
      Ref r, r0; uint8_t b0, b1, b2; CPU6502 *cpu = (CPU6502 *) m->cpu; int bad = 0; char why[200] = "";
      for (k = 0; k < 65536; k++) rmem[k] = rnd();
      memcpy(umem, rmem, 65536);
      r.PC = rnd(); if (r.PC > 0xFFF0) r.PC = 0xFFF0 - (rnd() & 0xFF);
      r.A = pick8(); r.X = pick8(); r.Y = pick8(); r.S = (rnd() & 7) ? rnd() : 0xFF;
      if ((rnd() & 15) == 0) r.S = (rnd() & 1) ? 0x00 : 0x01;
      r.P = (rnd() | 0x20) & ~0x10;
      if (only_decimal == 0) r.P &= ~RD; else if (only_decimal == 1) r.P |= RD;
      rmem[r.PC] = op;
      if (rnd() & 1) rmem[(uint16_t) (r.PC + 1)] = pick8();
      if (rnd() & 1) rmem[(uint16_t) (r.PC + 2)] = (rnd() & 1) ? 0x00 : pick8();
      memcpy(umem, rmem, 65536);
      cpu->A = r.A; cpu->X = r.X; cpu->Y = r.Y; cpu->S = r.S; cpu->P = r.P | 0x20; cpu->PC = r.PC;
      m->pending = 0; m->break_flag = 0; m->ticks = 0; m->clocks = 0;
      wcount = ucount = 0;
      r0 = r; b0 = rmem[r.PC]; b1 = rmem[(uint16_t) (r.PC + 1)]; b2 = rmem[(uint16_t) (r.PC + 2)];
      ref_step(&r);
      if (r.illegal) { illegal_total++; m->break_flag = 0; p->exec(m); if (m->break_flag) illegal_ok++; break; }
      p->exec(m);
      tests[op]++;
      if (m->break_flag) { sprintf(why, "core stopped (opcode not implemented)"); bad = 1; }
      else {
        if (cpu->A != r.A) { sprintf(why, "A %02X != ref %02X", cpu->A, r.A); bad = 1; }
        else if (cpu->X != r.X) { sprintf(why, "X %02X != ref %02X", cpu->X, r.X); bad = 1; }
        else if (cpu->Y != r.Y) { sprintf(why, "Y %02X != ref %02X", cpu->Y, r.Y); bad = 1; }
        else if (cpu->S != r.S) { sprintf(why, "S %02X != ref %02X", cpu->S, r.S); bad = 1; }
        else if (cpu->PC != r.PC) { sprintf(why, "PC %04X != ref %04X", cpu->PC, r.PC); bad = 1; }
        else if ((cpu->P & ~0x10 & 0xFF) != (r.P & ~0x10 & 0xFF)) { sprintf(why, "P %02X != ref %02X", cpu->P, r.P); bad = 1; }
        else {
          for (k = 0; k < wcount && !bad; k++) if (umem[wlog[k]] != rmem[wlog[k]]) { sprintf(why, "mem[%04X] %02X != ref %02X", wlog[k], umem[wlog[k]], rmem[wlog[k]]); bad = 1; }
          for (k = 0; k < ucount && !bad; k++) if (umem[ulog[k]] != rmem[ulog[k]]) { sprintf(why, "mem[%04X] %02X != ref %02X (written by core)", ulog[k], umem[ulog[k]], rmem[ulog[k]]); bad = 1; }
        }
      }
      if (bad) {
        fails[op]++;
        if (shown[op] < 2) { shown[op]++; printf("op %02X: %s   [A=%02X X=%02X Y=%02X S=%02X P=%02X PC=%04X  bytes %02X %02X %02X]\n", op, why, r0.A, r0.X, r0.Y, r0.S, r0.P, r0.PC, b0, b1, b2); }
      }
      if (!bad && (int) m->ticks != r.cycles) cyc_fails[op]++;
    }
  }
  printf("\n== summary: opcodes with value/flag/memory differences\n");
  for (op = 0; op < 256; op++) if (fails[op]) printf("  %02X: %d of %d tests differ\n", op, fails[op], tests[op]);
  printf("== undocumented opcodes: %d tested, the core stops (break_flag) on %d\n", illegal_total, illegal_ok);
  { int total = 0, ops = 0; for (op = 0; op < 256; op++) if (cyc_fails[op]) { total += cyc_fails[op]; ops++; }
    printf("== cycle counts (bus accesses of the core) differ from the real 6502 on %d opcodes\n", ops); }
  return 0;
}
