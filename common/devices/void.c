#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>

#include "machine.h"

        Device       *DeviceInit();
static int            void_attach (Machine *, uint32_t, uint32_t, const char *);
static int            void_detach (Machine *);
static void           void_reset  (Machine *);
static uint8_t        void_read   (Machine *, uint32_t);
static void           void_write  (Machine *, uint32_t, uint8_t);

Device device = {
  "void",
  void_attach,
  void_detach,
  void_reset,
  void_read,   
  void_write,
  0
};

Device *
DeviceInit() {
  return &device;
}

static int 
void_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  return 0;
}

static int
void_detach(Machine *machine) {
  return 0;
}

static void
void_reset(Machine *machine) {
}

static uint8_t 
void_read(Machine *machine, uint32_t addr) {
  return (uint8_t) ((addr & 0xffff) / 256);
}

static void
void_write(Machine *machine, uint32_t addr, uint8_t value) {
}



