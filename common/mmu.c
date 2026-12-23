#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

int 
MMUAttach(Machine *machine, const char *mmuname) {
  char path[PATH_MAX];
  void *library;
  MMU *(*mmuinit)();
  MMU *mmu;
  
  if (em_lib_path("mmu", ".so", mmuname, path, sizeof(path)) == NULL)
    return -1;
  if ((library = dlopen(path, RTLD_NOW)) == NULL) {
    printf("dlopen failed %s, %s, %p\n", path, dlerror(), library);
    printf("library not found\n");
    return -1;
  } else {
    if ((mmuinit = dlsym(library, "mmu_init")) == NULL) {
      printf("mmu initialisation code not found\n");
      dlclose(library);
      return -1;
    } else {
      if ((mmu = (MMU *) mmuinit()) == NULL) {
	printf("mmu initialisation failed\n");
	dlclose(library);
	return -1;
      }
    }
  }
  if (mmu->attach(machine) != 0) {
    dlclose(library);
    return -1;
  }
  mmu->library = library;
  machine->mmu = mmu;
  mmu->enabled = 0;
  return 0;
}

int
MMUDetach(Machine *machine) {
  MMU *mmu;

  if (machine->mmu == NULL)
    return 1;
  mmu = machine->mmu;
  mmu->detach(machine);
  dlclose(mmu->library);
  return 0;
}

void
MMUReset(Machine *machine) {
  MMU *mmu = machine->mmu;
  int i;
  
  for (i = 0; i < machine->lastdevice; i++)
    (*machine->devicetable[i].reset)(machine);
  if (mmu && mmu->enabled)
    mmu->reset(machine);
}

unsigned char 
MMURead(Machine *machine, uint16_t addr) {
  MMU *mmu = machine->mmu;

  if (mmu && mmu->enabled)
    return mmu->read(machine, addr);
  else
    return (*machine->devicetable[machine->device[(uint32_t) addr]].read)(machine, (uint32_t) addr);
}

void
MMUWrite(Machine *machine, uint16_t addr, uint8_t value) {
  MMU *mmu = machine->mmu;

  if (mmu && mmu->enabled) {
    mmu->write(machine, addr, value);
  } else
    (*machine->devicetable[machine->device[(uint32_t) addr]].write)(machine, (uint32_t) addr, value);
}

void
MMUEnable(Machine *machine, uint8_t flag) {
  MMU *mmu = machine->mmu;
  
  if (mmu)
    mmu->enabled = flag;
}


uint8_t MMUDump(Machine *machine, uint8_t **data) {
  MMU *mmu = machine->mmu;
  
  if (mmu)
    return mmu->dump(machine, data);
  else
    return 0;
}
