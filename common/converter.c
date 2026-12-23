#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>

#include "machine.h"

int
ConverterInit(Machine *machine) {
  machine->lastconverter = 0;
  return 0;
}

int 
ConverterAttach(Machine *machine, const char *convertername) {
  int handle;
  uint32_t addr;
  void *library;
  Converter *(*converterinit)();
  Converter *converter;
  
  if (machine->lastconverter > 15)
    return -1;
  if ((library = dlopen(convertername, RTLD_NOW)) == NULL) {
    printf("dlopen failed %s, %s, %p\n", convertername, dlerror(), library);
    printf("library not found\n");
    return -1;
  } else {
    if ((converterinit = dlsym(library, "ConverterInit")) == NULL) {
      printf("converter initialisation code not found\n");
      dlclose(library);
      return -1;
    } else {
      if ((converter = (Converter *) converterinit()) == NULL) {
	printf("converter initialisation failed\n");
	dlclose(library);
	return -1;
      }
    }
  }
  if (device->attach(machine, start, stop, param) != 0) {
    dlclose(library);
    return -1;
  }
  handle = machine->lastconverter++;
  return 0;
}

int
ConverterDetach(Machine *machine, uint8_t handle) {
  uint32_t addr, start, stop;
  Device *device;

  if (handle >= machine->lastdevice)
    return 1;
  device = machine->devicetable[handle].device;
  device->detach(machine);
  dlclose(machine->devicetable[handle].library);
  start = machine->devicetable[handle].start;
  stop  = machine->devicetable[handle].stop;
  for (addr = start; addr <= stop; addr++)
    machine->device[addr] = 0;
  machine->lastdevice--;
  return 0;
}



