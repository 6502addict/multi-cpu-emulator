#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <dlfcn.h>

#include "../machine.h"

/**********************************************/
/* DAT RAM (as implemented on SWTPC           */
/* the dat ram on a swtpc is a 16x8 ram       */
/* but the output is inverted                 */
/* to access a page we have to store          */
/* the complement of the page number          */
/*                                            */
/* the dat ram is located under the boot prom */
/* the area $0000 to $FEFF can be mapped      */
/* in 16 4k pages                             */
/* the area $FF00 to $FFFF is always mapped   */
/* (physical $FFF00 to $FFFFF)                */
/* the dat ram has 8 bits : 20 bit physical   */
/* addresses, 1 MB of ram                     */
/* the ram dat is read only                   */
/**********************************************/

       MMU           *mmu_init();
static int            dat_attach (Machine *);
static int            dat_detach (Machine *);
static void           dat_reset  (Machine *);
static uint8_t        dat_read   (Machine *, uint16_t);
static void           dat_write  (Machine *, uint16_t, uint8_t);
static uint8_t        dat_dump   (Machine *, uint8_t **);

static MMU mmu = {
  "dat",
  NULL,
  NULL,
  0,
  dat_attach,
  dat_detach,
  dat_reset,
  dat_read,   
  dat_write,
  dat_dump
};

static uint8_t dat_ram[16];       // two 74LS189 : 16 x 8 bits

// physical address (20 bits) as computed by the SBUG LRA routine :
//   bits 12..15 = low  nibble of the DAT entry, inverted
//   bits 16..19 = high nibble of the DAT entry, not inverted
//   bits  0..11 = logical address
/*
static inline uint32_t dat_translate(uint16_t addr) {
  uint8_t  entry = dat_ram[(addr >> 12) & 0x000F];

  return ((uint32_t) (entry & 0xF0) << 12) | ((uint32_t) ((~entry) & 0x0F) << 12) | (addr & 0x0FFF);
}
*/

/* The 74S189 inverts both nibbles: the entry holds the complement of A16-A19 and A12-A15 */
static inline uint32_t dat_translate(uint16_t addr) {
  uint8_t entry = dat_ram[addr >> 12];
  return ((uint32_t) (uint8_t) ~entry << 12) | (addr & 0x0FFF);
}


MMU *
mmu_init() {
  return &mmu;
}

static int 
dat_attach(Machine *machine) {
  return 0;
}

static int
dat_detach(Machine *machine) {
  return 0;
}

static void
dat_reset(Machine *machine) {
  int i;

  for (i = 0; i < 16; i++) 
    dat_ram[i] = 0x00;
}

// DAT_ADDRESS_BITS is 20 for a mother board that carries A16-A19 (1 MB), and 16 for the
// older ones (an upgraded 6800 board) : the dat then only remaps A12-A15 inside 64K, the bank
// bits are not connected, rom is at $0F800 and the slots at $0E000
#ifndef DAT_ADDRESS_BITS
#define DAT_ADDRESS_BITS 20
#endif

/*
static inline uint32_t dat_physical(uint16_t addr) {
  uint32_t paddr = dat_translate(addr);

#if DAT_ADDRESS_BITS == 16
  paddr &= 0x0FFFF;
#else
  if ((addr >> 12) == 0x0E)             // the i/o page ignores the bank bits A16-A19
    paddr &= 0x0FFFF;
#endif
  return paddr;
}

static uint8_t 
dat_read(Machine *machine, uint16_t addr) {
  #if DAT_ADDRESS_BITS == 16
  uint32_t paddr = addr;                // $FF00-$FFFF : the boot prom, in the 64K
#else
  uint32_t paddr = 0xF0000 | addr;      // $FF00-$FFFF : the boot prom, at the top of the 1 MB
#endif

  if (addr < 0xFF00) 
    paddr = dat_physical(addr);
  return (*machine->devicetable[machine->device[paddr]].read)(machine, paddr); 
}
*/

static inline uint32_t dat_physical(uint16_t addr) {
  uint32_t paddr = dat_translate(addr);

#if DAT_ADDRESS_BITS == 16
  paddr &= 0x0FFFF;
#else
  // rom and i/o are decoded on A11-A15 only : pages E and F ignore the bank bits A16-A19
  if (((paddr >> 12) & 0x0F) >= 0x0E)
    paddr &= 0x0FFFF;
#endif
  return paddr;
}

static uint8_t
dat_read(Machine *machine, uint16_t addr) {
  uint32_t paddr = addr;                // $FF00-$FFFF : not translated, boot prom in bank 0

  if (addr < 0xFF00)
    paddr = dat_physical(addr);
  return (*machine->devicetable[machine->device[paddr]].read)(machine, paddr);
}

static void
dat_write(Machine *machine, uint16_t addr, uint8_t value) {
  uint32_t paddr;

  if (addr >= 0xFFF0) {               // write dat ram
    if (getenv("DAT_TRACE") != NULL)    // log what the monitor puts in the dat ram
      fprintf(stderr, "DAT[%X] <- %02X  PC=%04X\n", addr & 0x000F, value,
              machine->processor != NULL ? machine->processor->getreg(machine, "PC") : 0);
    dat_ram[addr & 0x000F] = value;
    return;
  }
  if (addr < 0xFF00) {                 // write memory mapped area
    paddr = dat_physical(addr);
    (*machine->devicetable[machine->device[paddr]].write)(machine, paddr, value); 
  }
}
  
static uint8_t
dat_dump(Machine *machine, uint8_t **data) {
  *data = dat_ram;
  return sizeof(dat_ram);
}
