#include <stdio.h>
#include <dlfcn.h>

#include "../machine.h"

#define BLOCK0 0x10000L
#define BLOCK1 0x14000L
#define BLOCK2 0x18000L
#define BLOCK3 0x1C000L

       MMU         *mmu_init();
static int          cbm64k_attach (Machine *, unsigned short, unsigned short, const char *, void *);
static int          cbm64k_detach (Machine *);
static void         cbm64k_reset  (Machine *);
static uint8_t      cbm64k_read   (Machine *, uint16_t);
static void         cbm64k_write  (Machine *, uint16_t, uint8_t);

Device device = {
  "cbm64k",
  cbm64k_attach,
  cbm64k_detach,
  cbm64k_reset,
  cbm64k_read,   
  cbm64k_write,
  cbm64k_map,
  0
};

static unsigned char latch = 0;

MMU *
mmu_init() {
  return &device;
}

static int 
cbm64k_attach(Machine *machine, unsigned short start, unsigned short stop, const char *param, void *data) {
  return 0;
}

static int
cbm64k_detach(Machine *machine) {
  return 0;
}

static void
cbm64k_reset(Machine *machine) {
  latch = 0;
}

static unsigned char 
cbm64k_read(Machine *machine, unsigned short addr) {
  uint32_t long paddr = (uint32_t) addr;

  if (addr == 0xFFF0)
    goto do_read; // read rom content

  if (addr < 0x8000)
    goto do_read;  // not upper memory

  if ((latch & 0x80) == 0)  
    goto do_read; // board disabled

  if ((((addr >= 0x8000) && (addr <= 0x8FFF)) && ((latch & 0x20) > 0)) || 
      (((addr >= 0xE800) && (addr <= 0xEFFF)) && ((latch & 0x40) > 0)))
    goto do_read;  // peek through
  
 do_read:
  return (*machine->devicetable[machine->device[addr]].write)(machine, paddr, value); 
}

static void
cbm64k_write(Machine *machine, unsigned short addr, unsigned char value) {
  unsigned long paddr;
  unsigned sort key;
  
  paddr = (unsigned long) addr;
  if (addr == 0xFFF0) {
    latch = value;
    goto do_exit;
  }
  if (addr < 0x8000)
    goto do_write;  // not upper memory
  
  if ((latch & 0x80) == 0)  
    goto do_write; // board disabled

  if ((((addr >= 0x8000) && (addr <= 0x8FFF)) && ((latch & 0x20) > 0)) || 
      (((addr >= 0xE800) && (addr <= 0xEFFF)) && ((latch & 0x40) > 0)))
    goto do_write;  // peek through
  
  if ((((addr >= 0x8000) && (addr <= 0x8FFF)) && ((latch & 0x01) > 0)) || 
      (((addr >= 0xE800) && (addr <= 0xEFFF)) && ((latch & 0x02) > 0)))
    goto do_exit; // write protected

  if ((addr >= 0x8000) && (addr <= 0xBFFF)) {
    switch(latch & 0x0c) {
    case 0x00:
      paddr = BLOCK0 + (unsigned long) addr & 0x3FFF;
      break;
    case 0x04:
      paddr = BLOCK0 + (unsigned long) addr & 0x3FFF;
      break;      
    case 0x80:
      paddr = (unsigned long) 0x0001000 + (unsigned long) addr;
      break;      
    case 0xc0:
      paddr = (unsigned long) 0x0001000 + (unsigned long) addr;
      break;      
    }
  } else if ((addr >= 0xC000) && (addr <= 0xFFFF)) {
    switch(latch & 0x0c) {
    case 0x00:
      paddr = (unsigned long) 0x0001000 + (unsigned long) addr;
      break;
    case 0x04:
      paddr = (unsigned long) 0x0001000 + (unsigned long) addr;
      break;      
    case 0x80:
      paddr = (unsigned long) 0x0001000 + (unsigned long) addr;
      break;      
    case 0xc0:
      paddr = (unsigned long) 0x0001000 + (unsigned long) addr;
      break;      
    }
  } else {
    abort();
  }
  
 do_write:
  (*machine->devicetable[machine->device[addr]].write)(machine, paddr, value); 

 do_exit:
}
  




