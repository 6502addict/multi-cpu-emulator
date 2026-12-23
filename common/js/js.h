#ifndef JS_H_INCLUDED
#define JS_H_INCLUDED

#include "duktape.h"
#include "duk_trans_socket.h"
#include "duk_module_duktape.h"

typedef struct s_js_accessors_list_entry {
  const char *name;
  int (*getter)(duk_context *);
  int (*setter)(duk_context *);
} JSAccessorsListEntry;

#ifdef	__cplusplus
extern "C" {
#endif
  extern     int JSProcessorRegister (duk_context *);
  extern     int JSDeviceRegister    (duk_context *);
  extern     int JSMMURegister       (duk_context *);
  extern     int JSConsoleRegister   (duk_context *);
  extern     int JSMonitorRegister   (duk_context *);

  duk_context *JSAlloc(Machine *);
  void         JSFree(duk_context *);
  int          JSError(duk_context *);
  int          JSGC(duk_context *);
  int          JSFunctionCall(duk_context *, const char *, int);
  int          JSLoadString(duk_context *, const char *);
  int          JSLoadFile(duk_context *, const char *);
  void         JSSetOptions(duk_context *, int, const char **, const char **);
  int          JSStackDump(duk_context *, const char *);
  void        *JSGetThisPointer(duk_context *, const char *);
  void        *JSGetPointer(duk_context *, const char *, int);
  void         JSSetAccessor(duk_context *, int, const char *, int (*)(duk_context *), int (*)(duk_context *));
  void         JSSetAccessors(duk_context *, int, JSAccessorsListEntry []);
  int          JSBuildObject (duk_context *, void *, const char *, duk_function_list_entry *, JSAccessorsListEntry *, duk_ret_t (*)(duk_context *));
  int          JSCreateWeakObject(duk_context *, void *);

#ifdef	__cplusplus
}
#endif


#endif // JS_H_INCLUDED
