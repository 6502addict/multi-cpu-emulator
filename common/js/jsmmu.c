#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>

#include "../machine.h"
#include "js.h"

static int       JSMMUAttach  (duk_context *);
static int       JSMMUDetach  (duk_context *);
static int       JSMMUReset   (duk_context *);
static int       JSMMURead    (duk_context *);
static int       JSMMUWrite   (duk_context *);
static int       JSMMUEnable  (duk_context *);
static int       JSMMUProtect (duk_context *);
static int       JSMMUDump    (duk_context *);

static duk_function_list_entry mmu_funcs[] = {
  { "attach",  JSMMUAttach,   1 },
  { "detach",  JSMMUDetach,   0 },
  { "reset",   JSMMUReset,    0 },
  { "read",    JSMMURead,     1 },
  { "write",   JSMMUWrite,    2 },
  { "enable",  JSMMUEnable,   1 },
  { "dump",    JSMMUDump,     0 },
  { NULL,      NULL,          0 }
};

static duk_number_list_entry mmu_consts[] = {
  { NULL, 0.0 }
};

static duk_function_list_entry js_mmu_prototype[] = {
  { NULL,            NULL,         0 }  
};

static Machine *getMachine(duk_context *ctx) {
  Machine *machine;

  duk_get_global_string(ctx, "machine");
  machine = (Machine *) duk_get_pointer(ctx, -1);
  return machine;
}

static int JSMMUAttach(duk_context *ctx) {
  Machine *machine;
  const char *name, *param;
  uint32_t start, stop;
  
  machine = getMachine(ctx);
  name = duk_require_string(ctx, 0);				
  duk_push_int(ctx, MMUAttach(machine, name));  
  return 1;
}

static int JSMMUDetach(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  duk_push_int(ctx, MMUDetach(machine)); 
  return 1;
}

static int JSMMUReset(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  MMUReset(machine); 
  return 0;
}

static int JSMMURead(duk_context *ctx) {
  Machine *machine;
  uint16_t addr;
  
  machine = getMachine(ctx);
  addr = (uint16_t) duk_require_int(ctx, 0);				
  duk_push_int(ctx, MMURead(machine, addr)); 
  return 1;
}

static int JSMMUWrite(duk_context *ctx) {
  Machine *machine;
  uint16_t addr;
  uint8_t  value;
  
  machine = getMachine(ctx);
  addr    = (uint16_t) duk_require_int(ctx, 0);				
  value   = (uint8_t) duk_require_int(ctx, 1);				
  MMUWrite(machine, addr, value); 
  return 0;
}

static int JSMMUEnable(duk_context *ctx) {
  Machine *machine;
  uint8_t  flag;
  
  machine = getMachine(ctx);
  flag  = (uint8_t) duk_require_int(ctx, 0);				
  MMUEnable(machine, flag); 
  return 0;
}

static int JSMMUDump(duk_context *ctx) {
  Machine *machine;
  uint8_t *addr;
  uint8_t n;
  int     i;

  machine = getMachine(ctx);
  n = (uint8_t) MMUDump(machine, &addr);
  for (i = 0; i < n; i++)
    printf("%2X ",  addr[i]);
  printf("\n");
  duk_push_int(ctx, n);
  return 1;
}

int JSMMURegister(duk_context *ctx) {
  duk_push_global_object(ctx);
  duk_push_object(ctx);
  duk_put_function_list(ctx, -1, mmu_funcs);
  duk_put_number_list(ctx, -1, mmu_consts);
  duk_put_prop_string(ctx, -2, "mmu");
  duk_pop(ctx);
  return 0;
}

