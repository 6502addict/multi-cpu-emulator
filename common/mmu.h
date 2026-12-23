int            MMUAttach(Machine *, const char *);
int            MMUDetach(Machine *);

static HOTSPOT void
MMUReset(Machine *machine) {
  MMU *mmu = machine->mmu;
  int i;
  
  for (i = 0; i < machine->lastdevice; i++)
    (*machine->devicetable[i].reset)(machine);
  if (mmu && mmu->enabled)
    mmu->reset(machine);
}


static HOTSPOT uint8_t
MMURead(Machine *machine, uint16_t addr) {
  return (machine->mmu && machine->mmu->enabled) ?
    machine->mmu->read(machine, addr)            :
    (*machine->devicetable[machine->device[(uint32_t) addr]].read)(machine, (uint32_t) addr);
}

static HOTSPOT void
MMUWrite(Machine *machine, uint16_t addr, uint8_t value) {
  (machine->mmu && machine->mmu->enabled) ?
    machine->mmu->write(machine, addr, value) :
    (*machine->devicetable[machine->device[(uint32_t) addr]].write)(machine, (uint32_t) addr, value);
}

static HOTSPOT void
MMUEnable(Machine *machine, uint8_t flag) {
  MMU *mmu = machine->mmu;
  
  if (mmu)
    mmu->enabled = flag;
}


static HOTSPOT uint8_t
MMUDump(Machine *machine, uint8_t **data) {
  MMU *mmu = machine->mmu;
  
  if (mmu)
    return mmu->dump(machine, data);
  else
    return 0;
}
