#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

int
ProcessorInit(Machine *machine) {
  return 0;
}

int 
ProcessorAttach(Machine *machine, const char *processorname) {
  char path[PATH_MAX];
  void *library;
  Processor *(*processorinit)();
  Processor *processor;
  
  if (em_lib_path("processors", ".so", processorname, path, sizeof(path)) == NULL)
    return -1;
  if ((library = dlopen(path, RTLD_NOW)) == NULL) {
    printf("dlopen failed %s, %s, %p\n", path, dlerror(), library);
    printf("library not found\n");
    return -1;
  } else {
    if ((processorinit = dlsym(library, "ProcessorInit")) == NULL) {
      printf("processor initialisation code not found\n");
      dlclose(library);
      return -1;
    } else {
      if ((processor = (Processor *) processorinit()) == NULL) {
	printf("processor initialisation failed\n");
	dlclose(library);
	return -1;
      }
    }
  }
  if (processor->attach(machine) != 0) {
    dlclose(library);
    return -1;
  }
  processor->library = library;
  machine->processor = processor;
  return 0;
}

int
ProcessorDetach(Machine *machine) {
  // do nothing
  return 0;
}


uint16_t
ProcessorGetReg(Machine *machine, const char *name) {
  return (*machine->processor->getreg)(machine, name); 
}

void
ProcessorSetReg(Machine *machine, const char *name, const uint16_t value) {
  (*machine->processor->setreg)(machine, name, value); 
}

void
ProcessorReset(Machine *machine) {
  (*machine->processor->reset)(machine); 
}

void
ProcessorIRQ(Machine *machine) {
  (*machine->processor->irq)(machine); 
}

void
ProcessorNMI(Machine *machine) {
  (*machine->processor->nmi)(machine); 
}

void
ProcessorExec(Machine *machine) {
  (*machine->processor->exec)(machine); 
}

void
ProcessorASM(Machine *machine, uint16_t start) {
  (*machine->processor->assm)(machine, start); 
}

uint16_t
ProcessorDASM(Machine *machine, uint16_t addr, uint8_t trace) {
  return (*machine->processor->dasm)(machine, addr, trace); 
}

void
ProcessorRegs(Machine *machine) {
  (*machine->processor->regs)(machine); 
}

void
ProcessorListOp(Machine *machine) {
  (*machine->processor->listop)(machine); 
}

void
ProcessorService(Machine *machine) {
  (*machine->processor->service)(machine); 
}


