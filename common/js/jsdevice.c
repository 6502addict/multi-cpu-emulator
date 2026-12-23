#include <stdint.h>

#include "../machine.h"
#include "js.h"

static int       JSDeviceInit    (duk_context *);
static int       JSDeviceAttach  (duk_context *);
static int       JSDeviceAttachIO(duk_context *);
static int       JSDeviceDetach  (duk_context *);

static duk_function_list_entry device_funcs[] = {
  { "init",    JSDeviceInit,     1 },
  { "attach",  JSDeviceAttach,   4 },
  { "attach_io", JSDeviceAttachIO, 4 },
  { "detach",  JSDeviceDetach,   1 },
  { NULL,      NULL,             0 }
};

static duk_number_list_entry device_consts[] = {
  { NULL, 0.0 }
};

static duk_function_list_entry js_device_prototype[] = {
  { NULL,            NULL,         0 }  
};

static Machine *getMachine(duk_context *ctx) {
  Machine *machine;

  duk_get_global_string(ctx, "machine");
  machine = (Machine *) duk_get_pointer(ctx, -1);
  return machine;
}

static int JSDeviceInit(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  duk_push_int(ctx, DevicesInit(machine));  
  return 1;
}

static int JSDeviceAttach(duk_context *ctx) {
  Machine *machine;
  const char *name, *param;
  uint32_t start, stop;
  
  machine = getMachine(ctx);
  name = duk_require_string(ctx, 0);				
  start = (uint32_t) duk_require_int(ctx, 1);				
  stop  = (uint32_t) duk_require_int(ctx, 2);				
  param = NULL;
  if (!duk_is_null(ctx, 3))
    param = duk_require_string(ctx, 3);				
  duk_push_int(ctx, DeviceAttach(machine, name, start, stop, param));  
  return 1;
}

/* device.attach_io(name, first port, last port, parameter) : a device on the I/O ports */
static int JSDeviceAttachIO(duk_context *ctx) {
  Machine *machine;
  const char *name, *param;
  uint32_t start, stop;

  machine = getMachine(ctx);
  name = duk_require_string(ctx, 0);
  start = (uint32_t) duk_require_int(ctx, 1);
  stop  = (uint32_t) duk_require_int(ctx, 2);
  param = NULL;
  if (!duk_is_null(ctx, 3))
    param = duk_require_string(ctx, 3);
  duk_push_int(ctx, DeviceAttachIO(machine, name, start, stop, param));
  return 1;
}

static int JSDeviceDetach(duk_context *ctx) {
  Machine *machine;
  uint8_t handle;
  
  machine = getMachine(ctx);
  handle = (uint8_t) duk_require_int(ctx, 1);				
  duk_push_int(ctx, DeviceDetach(machine, handle)); 
  return 1;
}

int JSDeviceRegister(duk_context *ctx) {
  duk_push_global_object(ctx);
  duk_push_object(ctx);
  duk_put_function_list(ctx, -1, device_funcs);
  duk_put_number_list(ctx, -1, device_consts);
  duk_put_prop_string(ctx, -2, "device");
  duk_pop(ctx);
  return 0;
}





