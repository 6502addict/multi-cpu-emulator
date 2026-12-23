#define _GNU_SOURCE

#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <string.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

       Device       *DeviceInit();
static int           rom_attach  (Machine *, uint32_t, uint32_t, const char *);
static int           rom_detach  (Machine *);
static void          rom_reset   (Machine *);
static uint8_t       rom_read    (Machine *, uint32_t);
static void          rom_write   (Machine *, uint32_t, uint8_t);

Device device = {
  "rom",
  rom_attach,
  rom_detach,
  rom_reset,
  rom_read,   
  rom_write,
  0
};

Device *
DeviceInit() {
  return &device;
}

static int 
rom_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  int  fd;
  char path[PATH_MAX];

  // a name without "/" is looked for in $EMPATH/roms/<target>/ (monitor.target)
  if (param == NULL || em_rom_path(machine->target, param, path, sizeof(path)) == NULL) {
    printf("rom: no usable file name\n");
    return -1;
  }
  fd = open(path, O_RDONLY, S_IREAD | S_IWRITE);
  if (fd < 0) {
    printf("rom: cannot open '%s'\n", path);
    return -1;
  }
  printf("rom: %s\n", path);
  if (strcasestr(path, ".rom") != NULL)
    lseek(fd, 2L, SEEK_SET);
  else 
    lseek(fd, 0L, SEEK_SET);
  read(fd, &machine->memory[start], stop - start + 1);
  close(fd);
  return 0;
}

static int
rom_detach(Machine *machine) {
  return 0;
}

static void
rom_reset(Machine *machine) {
}

static unsigned char 
rom_read(Machine *machine, uint32_t addr) {
  return machine->memory[addr];
}

static void
rom_write(Machine *machine, uint32_t addr, uint8_t value) {
  if (!machine->protected)
    machine->memory[addr] = value;
}

