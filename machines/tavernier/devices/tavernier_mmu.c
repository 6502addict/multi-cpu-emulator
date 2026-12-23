#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>

#include "machine.h"

/**********************************************************/
/* The memory pages of the TAVERNIER (6809)               */
/*                                                        */
/* The area $0000-$DFFF is in 4 pages of 56K.  The page   */
/* is given by PA0 and PA1 of the PIA of the CPU board    */
/* (tavernier_pia.so), they are the address lines A16 and */
/* A17 of the bus.  The PIA is at 0 at the reset : page 0 */
/* (the video board IVG09 is there), TAVBUG selects the   */
/* page with its command U, FLEX runs in the page 1.      */
/*                                                        */
/* The area $E000-$FFFF (i/o and rom) is in every page.   */
/*                                                        */
/* The physical address has 18 bits :                     */
/*     $0000-$DFFF   page 0 : $00000-$0DFFF               */
/*                   page 1 : $10000-$1DFFF               */
/*                   page 2 : $20000-$2DFFF               */
/*                   page 3 : $30000-$3DFFF               */
/*     $E000-$FFFF   always $0E000-$0FFFF                 */
/*                                                        */
/* The devices are attached at these physical addresses.  */
/**********************************************************/

       MMU           *mmu_init();
static int            tav_attach (Machine *);
static int            tav_detach (Machine *);
static void           tav_reset  (Machine *);
static uint8_t        tav_read   (Machine *, uint16_t);
static void           tav_write  (Machine *, uint16_t, uint8_t);
static uint8_t        tav_dump   (Machine *, uint8_t **);
       void           tavernier_set_page(int);          // called by tavernier_pia.so

#define PAGE_SIZE_MASK  0xE000          // addresses below this are paged

static MMU mmu = {
  "tavernier",
  NULL,
  NULL,
  0,
  tav_attach,
  tav_detach,
  tav_reset,
  tav_read,
  tav_write,
  tav_dump
};

static uint8_t page = 0;                // 0 to 3

MMU *
mmu_init() {
  return &mmu;
}

// the page asked by the PIA (PA1 and PA0)
void
tavernier_set_page(int new_page) {
  page = (uint8_t) (new_page & 0x03);
}

static int
tav_attach(Machine *machine) {
  page = 0;
  return 0;
}

static int
tav_detach(Machine *machine) {
  return 0;
}

static void
tav_reset(Machine *machine) {
  page = 0;
}

static inline uint32_t
tav_physical(uint16_t addr) {
  if (addr < PAGE_SIZE_MASK)
    return ((uint32_t) page << 16) | addr;
  return addr;                          // i/o and rom : the same in every page
}

static uint8_t
tav_read(Machine *machine, uint16_t addr) {
  uint32_t paddr = tav_physical(addr);

  return (*machine->devicetable[machine->device[paddr]].read)(machine, paddr);
}

static void
tav_write(Machine *machine, uint16_t addr, uint8_t value) {
  uint32_t paddr = tav_physical(addr);

  (*machine->devicetable[machine->device[paddr]].write)(machine, paddr, value);
}

// the monitor command MD shows the page
static uint8_t
tav_dump(Machine *machine, uint8_t **data) {
  *data = &page;
  return 1;
}
