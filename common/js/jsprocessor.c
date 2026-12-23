#include <stdint.h>

#include "../machine.h"
#include "js.h"

static int       JSProcessorAttach  (duk_context *);
static int       JSProcessorDetach  (duk_context *);
static int       JSProcessorGetReg  (duk_context *);
static int       JSProcessorSetReg  (duk_context *);
static int       JSProcessorReset   (duk_context *);
static int       JSProcessorIRQ     (duk_context *);
static int       JSProcessorNMI     (duk_context *);
static int       JSProcessorExec    (duk_context *);
static int       JSProcessorASM     (duk_context *);
static int       JSProcessorDASM    (duk_context *);
static int       JSProcessorRegs    (duk_context *);
static int       JSProcessorListOp  (duk_context *);
static int       JSProcessorService (duk_context *);

static duk_function_list_entry processor_funcs[] = {
  { "attach",  JSProcessorAttach,   2 },
  { "detach",  JSProcessorDetach,   1 },
  { "getreg",  JSProcessorGetReg,   2 },
  { "setreg",  JSProcessorSetReg,   3 },
  { "reset",   JSProcessorReset,    1 },
  { "irq",     JSProcessorIRQ,      1 },
  { "nmi",     JSProcessorNMI,      1 },
  { "exec",    JSProcessorExec,     1 },
  { "asm",     JSProcessorASM,      2 },
  { "dasm",    JSProcessorDASM,     2 },
  { "regs",    JSProcessorRegs,     1 },
  { "listop",  JSProcessorListOp,   1 },
  { "service", JSProcessorService,  1 },
  { NULL,       NULL,               0 }
};

static duk_number_list_entry processor_consts[] = {
  { NULL, 0.0 }
};

static duk_function_list_entry js_processor_prototype[] = {
  { NULL,            NULL,         0 }  
};

static Machine *getMachine(duk_context *ctx) {
  Machine *machine;

  duk_get_global_string(ctx, "machine");
  machine = duk_get_pointer(ctx, -1);
  return machine;
}

static int JSProcessorAttach(duk_context *ctx) {
  Machine *machine;
  const char *name;
  
  machine = getMachine(ctx);
  name = duk_require_string(ctx, 0);				
  duk_push_int(ctx, ProcessorAttach(machine, name));  
  return 1;
}

static int JSProcessorDetach(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  duk_push_int(ctx, ProcessorDetach(machine)); 
  return 1;
}

static int JSProcessorGetReg(duk_context *ctx) {
  Machine *machine;
  const char *name;
  
  machine = getMachine(ctx);
  name = duk_require_string(ctx, 1);				
  duk_push_int(ctx, (*machine->processor->getreg)(machine, name));  
  return 1;
}

static int JSProcessorSetReg(duk_context *ctx) {
  Machine *machine;
  const char *name;
  uint16_t value;
  
  machine = getMachine(ctx);
  name = duk_require_string(ctx, 1);				
  value = (uint16_t) duk_require_int(ctx, 2);				
  (*machine->processor->setreg)(machine, name, value); 
  return 0;
}

static int JSProcessorReset(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->reset)(machine); 
  return 0;
}

static int JSProcessorIRQ(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->irq)(machine); 
  return 0;
}

static int JSProcessorNMI(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->nmi)(machine); 
  return 0;
}

static int JSProcessorExec(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->exec)(machine); 
  return 0;
}

static int JSProcessorASM(duk_context *ctx) {
  Machine *machine;
  uint16_t start;  

  machine = getMachine(ctx);
  start = (uint16_t) duk_require_int(ctx, 1);
  (*machine->processor->assm)(machine, start); 
  return 0;
}

static int JSProcessorDASM(duk_context *ctx) {
  Machine *machine;
  uint16_t addr;  
  uint8_t  trace;

  machine = getMachine(ctx);
  addr = (uint16_t) duk_require_int(ctx, 1);
  trace = (uint8_t) duk_require_int(ctx, 2);
  duk_push_int(ctx, (*machine->processor->dasm)(machine, addr, trace));  
  return 1;
}

static int JSProcessorRegs(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->regs)(machine); 
  return 0;
}

static int JSProcessorListOp(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->listop)(machine); 
  return 0;
}

static int JSProcessorService(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  (*machine->processor->service)(machine); 
  return 0;
}

int JSProcessorRegister(duk_context *ctx) {
  duk_push_global_object(ctx);
  duk_push_object(ctx);
  duk_put_function_list(ctx, -1, processor_funcs);
  duk_put_number_list(ctx, -1, processor_consts);
  duk_put_prop_string(ctx, -2, "processor");
  duk_pop(ctx);
  return 0;
}


