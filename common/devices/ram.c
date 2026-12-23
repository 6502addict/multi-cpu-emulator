#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>

#include "machine.h"

        Device       *DeviceInit();
static int            ram_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            ram_detach  (Machine *);
static void           ram_reset   (Machine *);
static uint8_t        ram_read    (Machine *, uint32_t);
static void           ram_write   (Machine *, uint32_t, uint8_t);

Device device = {
  "ram",
  ram_attach,
  ram_detach,
  ram_reset,
  ram_read,   
  ram_write,
  0
};

Device *
DeviceInit() {
  return &device;
}

static int 
ram_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  return 0;
}

static int
ram_detach(Machine *machine) {
  return 0;
}

static void
ram_reset(Machine *machine) {
}

static unsigned char 
ram_read(Machine *machine, uint32_t addr) {
  return machine->memory[addr];
}

static void
ram_write(Machine *machine, uint32_t addr, uint8_t value) {
  machine->memory[addr] = value;
}


