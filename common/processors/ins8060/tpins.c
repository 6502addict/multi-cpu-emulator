/* Small check of the pin callbacks : CAS -> flags, SIO -> sout / sin, CSA -> sense B, interrupt */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include "machine.h"
#include "processors/ins8060/ins8060.h"
static uint8_t mem[65536];
uint8_t MMURead(Machine *m, uint16_t a) { return mem[a]; }
void MMUWrite(Machine *m, uint16_t a, uint8_t v) { mem[a] = v; }
char *GetString(char *a, size_t b, int *c, char *d) { return NULL; }
void strupper(char *s) {}
extern Processor *ProcessorInit();
static int sb_level, sin_level;
static int sb(Machine *m)  { return sb_level; }
static int sin(Machine *m) { return sin_level; }
static void flags(Machine *m, uint8_t f) { printf("flags callback: F=%d at %llu\n", f, (unsigned long long) ins8060_cycles(m)); }
static void sout(Machine *m, int bit)    { printf("sout callback : %d at %llu\n", bit, (unsigned long long) ins8060_cycles(m)); }
static Ins8060Pins pins = { 0, sb, sin, flags, sout };
int main(void) {
  Processor *p = ProcessorInit(); static Machine mach; Machine *m = &mach; int i;
  const uint8_t prog[] = { 0xC4,0x01, 0x07,              /* LDI 1 ; CAS     F0 = 1            */
                           0xC4,0x00, 0x07,              /* LDI 0 ; CAS     F0 = 0            */
                           0xC4,0xA5, 0x01,              /* LDI A5 ; XAE                      */
                           0x19, 0x19,                   /* SIO SIO         E = A5 shifts out */
                           0x06,                         /* CSA             AC = status        */
                           0xC4,0x08, 0x07, 0x08, 0x08,  /* LDI 8 ; CAS (IE) ; NOP ; NOP      */
                           0x00 };                       /* HALT */
  for (i = 0; i < (int) sizeof prog; i++) mem[i + 1] = prog[i];
  mem[0x0123] = 0x00;
  p->attach(m); p->reset(m); ins8060_pins(m, &pins);
  sb_level = 1; sin_level = 1;
  for (i = 0; i < 9; i++) p->exec(m);
  printf("AC after CSA = %02X (SB set -> bit 5, IE clear)  E = %02X\n", p->getreg(m, "A"), p->getreg(m, "E"));
  p->setreg(m, "P3", 0x0200);                               /* interrupt vector : P3 = handler - 1 */
  mem[0x0201] = 0x08;
  for (i = 0; i < 3; i++) p->exec(m);
  p->irq(m);                                                /* assert SA */
  for (i = 0; i < 2; i++) { p->exec(m); }
  printf("after irq: PC=%04X P3=%04X (handler at 0201, old PC saved in P3)\n", p->getreg(m, "PC"), p->getreg(m, "P3"));
  p->regs(m);
  p->dasm(m, 1, 1);
  return 0;
}
