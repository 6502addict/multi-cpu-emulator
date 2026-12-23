int            ConverterAttach(Machine *, const char *);
int            ConverterDetach(Machine *);


static HOTSPOT uint16_t *
ConverterRead(Machine *machine, const char *name) {
  return (*machine->converter->getpc)(machine); 
}

static HOTSPOT uint16_t
ConverterWrite(Machine *machine, const char *name) {
  return (*machine->processor->getreg)(machine, name); 
}

static HOTSPOT void
ProcessorSetReg(Machine *machine, const char *name, const uint16_t value) {
  (*machine->processor->setreg)(machine, name, value); 
}

static HOTSPOT void
ProcessorReset(Machine *machine) {
  (*machine->processor->reset)(machine); 
}

static HOTSPOT void
ProcessorIRQ(Machine *machine) {
  (*machine->processor->reset)(machine); 
}

static HOTSPOT void
ProcessorNMI(Machine *machine) {
  (*machine->processor->nmi)(machine); 
}

static HOTSPOT int
ProcessorExec(Machine *machine, int speed) {
  return (*machine->processor->exec)(machine, speed); 
}

static HOTSPOT void
ProcessorASM(Machine *machine, uint16_t start) {
  (*machine->processor->assm)(machine, start); 
}

static HOTSPOT uint16_t
ProcessorDASM(Machine *machine, uint16_t addr, uint8_t trace, FILE *fp) {
  return (*machine->processor->dasm)(machine, addr, trace, fp); 
}

static HOTSPOT void
ProcessorRegs(Machine *machine) {
  (*machine->processor->regs)(machine); 
}

static HOTSPOT void
ProcessorListOp(Machine *machine) {
  (*machine->processor->listop)(machine); 
}

static HOTSPOT void
ProcessorService(Machine *machine) {
  (*machine->processor->service)(machine); 
}

