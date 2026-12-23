#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>

#include "../machine.h"

       MMU           *mmu_init();
static int            flat_attach (Machine *);
static int            flat_detach (Machine *);
static void           flat_reset  (Machine *);
static uint8_t        flat_read   (Machine *, uint16_t);
static void           flat_write  (Machine *, uint16_t, uint8_t);
static uint8_t        flat_dump   (Machine *, uint8_t **);

static MMU mmu = {
  "flat",
  NULL,
  NULL,
  0,
  flat_attach,
  flat_detach,
  flat_reset,
  flat_read,   
  flat_write,
  flat_dump
};

MMU *
mmu_init() {
  return &mmu;
}

static int 
flat_attach(Machine *machine) {
  return 0;
}

static int
flat_detach(Machine *machine) {
  return 0;
}

static void
flat_reset(Machine *machine) {
}

static uint8_t 
flat_read(Machine *machine, uint16_t addr) {
  return (*machine->devicetable[machine->device[addr]].read)(machine, addr);
}

static void
flat_write(Machine *machine, uint16_t addr, uint8_t value) {
  (*machine->devicetable[machine->device[addr]].write)(machine, addr, value); 
}
  
static uint8_t
flat_dump(Machine *machine, uint8_t **data) {
  return 0;
}


