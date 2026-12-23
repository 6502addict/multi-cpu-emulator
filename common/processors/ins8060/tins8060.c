/* Differential test : the em INS8060 core against scmp_sim.c (the simulator that was
 * compared with the VHDL core), instruction by instruction, random states.
 *   cc -O1 -w -I. -DSCMP_SIM_SRC=\"path/to/scmp_sim.c\" -o t_ins8060 t_ins8060.c ins8060.o
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>

#define main scmp_sim_main
#ifndef SCMP_SIM_SRC
#define SCMP_SIM_SRC "tools/scmp_sim/scmp_sim.c"      /* adjust, or give -DSCMP_SIM_SRC=\"path\" */
#endif
#include SCMP_SIM_SRC
#undef main

#include "machine.h"
#include "processors/ins8060/ins8060.h"

static uint8_t umem[65536];
uint8_t MMURead(Machine *m, uint16_t a)             { return umem[a]; }
void    MMUWrite(Machine *m, uint16_t a, uint8_t v) { umem[a] = v; }
char   *GetString(char *a, size_t b, int *c, char *d) { return NULL; }
void    strupper(char *s) {}
extern Processor *ProcessorInit();

static unsigned long long seed = 88172645463325252ULL;
static uint32_t rnd(void) { seed ^= seed << 13; seed ^= seed >> 7; seed ^= seed << 17; return (uint32_t) (seed >> 16); }

int main(int argc, char **argv) {
  Processor *p = ProcessorInit();
  Machine *m = calloc(1, sizeof(Machine));
  CPUINS8060 *c;
  int n = argc > 1 ? atoi(argv[1]) : 3000, op, i, k, fails = 0, total = 0, cyc_bad = 0;
  int bad_op[256] = { 0 };

  p->attach(m); c = (CPUINS8060 *) m->cpu;
  c->sa = 1; c->sb = 0; c->sin = 1;                       /* what scmp_sim gives without a machine */
  for (k = 0; k < 65536; k++) memory_kind[k] = MEM_RAM;
  for (op = 0; op < 256; op++) {
    for (i = 0; i < n; i++) {
      uint64_t before; char why[120] = ""; int bad = 0; uint16_t pc;
      for (k = 0; k < 65536; k++) memory[k] = rnd();
      memcpy(umem, memory, 65536);
      memset(&cpu, 0, sizeof cpu);
      cpu.ac = rnd(); cpu.e = (rnd() & 3) ? rnd() : 0x80; cpu.sr = rnd() & 0xCF;
      if ((rnd() & 3) == 0) cpu.sr &= ~SR_IE;
      for (k = 0; k < 4; k++) cpu.p[k] = rnd();
      cpu.ie_hold = (rnd() & 7) == 0;
      cpu.cycles = 1000;
      pc = add12(cpu.p[0], 1);
      memory[pc] = op; if (rnd() & 1) memory[add12(pc, 1)] = (rnd() & 3) ? rnd() : 0x80;
      memcpy(umem, memory, 65536);
      c->A = cpu.ac; c->E = cpu.e; c->SR = cpu.sr; for (k = 0; k < 4; k++) c->P[k] = cpu.p[k];
      c->halted = 0; c->ie_hold = cpu.ie_hold; c->cycles = 1000; m->ticks = 0; m->break_flag = 0; m->pending = 0;
      before = cpu.cycles;
      cpu_step();
      p->exec(m);
      total++;
      if (c->A != cpu.ac) { sprintf(why, "AC %02X != %02X", c->A, cpu.ac); bad = 1; }
      else if (c->E != cpu.e) { sprintf(why, "E %02X != %02X", c->E, cpu.e); bad = 1; }
      else if (c->SR != cpu.sr) { sprintf(why, "SR %02X != %02X", c->SR, cpu.sr); bad = 1; }
      else if (c->halted != cpu.halted) { sprintf(why, "halted"); bad = 1; }
      else if (c->ie_hold != cpu.ie_hold) { sprintf(why, "ie_hold"); bad = 1; }
      for (k = 0; k < 4 && !bad; k++) if (c->P[k] != cpu.p[k]) { sprintf(why, "P%d %04X != %04X", k, c->P[k], cpu.p[k]); bad = 1; }
      if (!bad && memcmp(umem, memory, 65536)) { sprintf(why, "memory differs"); bad = 1; }
      if (!bad && c->cycles - 1000 != cpu.cycles - before) { cyc_bad++; sprintf(why, "cycles %llu != %llu", (unsigned long long) (c->cycles - 1000), (unsigned long long) (cpu.cycles - before)); bad = 1; }
      if (bad) { fails++; if (bad_op[op]++ < 2) printf("op %02X: %s\n", op, why); }
    }
  }
  printf("== %d tests, %d differences (%d cycle count differences)\n", total, fails, cyc_bad);
  return fails != 0;
}
