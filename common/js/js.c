#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <time.h>
#include <string.h>
#include <unistd.h>
#include <setjmp.h>
#include <signal.h>
#include <stdarg.h>
#include <errno.h>
#include <string.h>
#include <assert.h>
#include <getopt.h>
#include <sys/time.h>
#include <sys/mman.h>

#include "../machine.h"
#include "js.h"


static int FileExist(const char *path) {
  struct stat statbuf;

  return (stat(path, &statbuf) == 0) ? 1 : 0;
}

static char *FileReadString(const char *path) {
  int fd;
  char *mapped_content;
  char *content;
  int filesize;
  struct stat sb;

  assert(path != (const char *) 0);
  if (stat(path, &sb) != 0) {
    printf("FileReadstring: file %s not found", path);
    return NULL;
  }
  filesize = sb.st_size;
  if (filesize == 0) 
    return strdup("");
  if ((fd = open(path, O_RDONLY)) < 0)  {
    printf("FileReadString: file %s not found", path);
    return NULL;
  }
  if ((mapped_content = mmap(0, filesize, PROT_READ, MAP_PRIVATE, fd, 0)) == NULL) {
    printf("FileReadString: mapping failed", path);
    close(fd);
    return NULL;
  }
  content = strdup(mapped_content);
  munmap(mapped_content, filesize);
  close(fd);
  return content;
}

int JSError(duk_context *ctx) {
  char name[MAXPATHLEN];
  char message[MAXPATHLEN];
  char filename[MAXPATHLEN];
  char line[MAXPATHLEN];
  char stack[MAXPATHLEN];
  
  duk_get_prop_string(ctx, -1, "name");
  snprintf(name, sizeof(name), "%s", duk_to_string(ctx, -1));
  duk_pop(ctx);
  
  duk_get_prop_string(ctx, -1, "message");
  snprintf(message, sizeof(message), "%s", duk_to_string(ctx, -1));
  duk_pop(ctx);
  
  duk_get_prop_string(ctx, -1, "fileName");
  snprintf(filename, sizeof(filename), "%s", duk_to_string(ctx, -1));
  duk_pop(ctx);
  
  duk_get_prop_string(ctx, -1, "lineNumber");
  snprintf(line, sizeof(line), "%s", duk_to_string(ctx, -1));
  duk_pop(ctx);
  
  duk_get_prop_string(ctx, -1, "stack");
  snprintf(stack, sizeof(stack), "%s", duk_to_string(ctx, -1));
  duk_pop(ctx);
  
  printf("Eval Error:\nfile '%s' line %d: %s %s\nstack:\n%s", filename, atoi(line), name, message, stack);
  return 0;
}


#ifdef _WIN32
// the debugger uses duk_trans_socket_unix.c, not ported
void JSDebuggerAttach(duk_context *ctx) {
  fprintf(stderr, "the javascript debugger is not available on Windows\n");
}

void JSDebuggerDetach(duk_context *ctx) {
}
#else
static void DebuggerDetached(duk_context *ctx, void *udata) {
  int debugger_reattach = 0;

  fprintf(stderr, "Debugger detached, udata: %p\n", (void *) udata);
  fflush(stderr);
  duk_trans_socket_finish();
  if (debugger_reattach) {
    duk_trans_socket_init();
    duk_trans_socket_waitconn();
    fprintf(stderr, "Debugger reconnected, call duk_debugger_attach()\n");
    fflush(stderr);
    duk_debugger_attach(ctx,
			duk_trans_socket_read_cb,
			duk_trans_socket_write_cb,
			duk_trans_socket_peek_cb,
			duk_trans_socket_read_flush_cb,
			duk_trans_socket_write_flush_cb,
			NULL,
			DebuggerDetached,
			NULL);
  }
}

void JSDebuggerAttach(duk_context *ctx) {
  fprintf(stderr, "Debugger enabled, create socket and wait for connection\n");
  fflush(stderr);
  duk_trans_socket_init();
  duk_trans_socket_waitconn();
  fprintf(stderr, "Debugger connected, call duk_debugger_attach() and then execute requested file(s)/eval\n");
  fflush(stderr);
  duk_debugger_attach(ctx,
		      duk_trans_socket_read_cb,
		      duk_trans_socket_write_cb,
		      duk_trans_socket_peek_cb,
		      duk_trans_socket_read_flush_cb,
		      duk_trans_socket_write_flush_cb,
		      NULL,
		      DebuggerDetached,
		      NULL);
}

void JSDebuggerDetach(duk_context *ctx) {
  duk_trans_socket_finish();
}
#endif

static duk_ret_t JSPrint(duk_context *ctx) {
  duk_push_string(ctx, " ");
  duk_insert(ctx, 0);
  duk_join(ctx, duk_get_top(ctx) - 1);
  printf("%s\n", duk_to_string(ctx, -1));
  return 0;
}

static duk_ret_t JSModSearch(duk_context *ctx) {
  const char *id;
  char buffer[MAXPATHLEN];
  char path[MAXPATHLEN];
  char *p;
  
  id = duk_to_string(ctx, 0);
  snprintf(buffer, sizeof(buffer), "js/%s", id);
  p = FileReadString(path);
  duk_push_string(ctx, p);
  free(p);
  return 1;
}

static duk_ret_t JSPrintf (duk_context *ctx) {
  const char *fmt;
  char rfmt[MAXPATHLEN];
  int c;
  int r = 0;
  int index;
  long long xn = 0;

  fmt = duk_to_string(ctx, 0);
  index = 1;
  while (*fmt) {
    int done;

    c = *fmt++;
    switch (c) {
    case '%':
      done = 0;
      r = 0;
      rfmt[r++] = c;
      rfmt[r] = '\0';
      while(*fmt) {
	if (done)
	  break;
	c = *fmt++;
	switch(c) {
	case 'd' :
	case 'i' :
	case 'c' :
	  rfmt[r++] = c;
	  rfmt[r] = '\0';
	  if (duk_is_number(ctx, index)) {
	    xn = (long long) duk_to_int(ctx, index);
	    printf(rfmt, xn);
	    index++;
	  }
	  done = 1;
	  break;

	case 'o' :
	case 'u' :
	case 'x' :
	case 'X' :
	  rfmt[r++] = c;
	  rfmt[r] = '\0';
	  if (duk_is_number(ctx, index)) {
	    xn = (long long) duk_to_int(ctx, index);
	    printf(rfmt, xn);
	    index++;
	  }
	  done = 1;
	  break;

	case 's' :
	  rfmt[r++] = c;
	  rfmt[r] = '\0';
	  if (duk_is_string(ctx, index)) {
	    printf(rfmt, duk_to_string(ctx, index));
	    index++;
	  }
	  done = 1;
	  break;

	case '%':
	  puts("%");
	  done = 1;
	  break;

	default:
	  rfmt[r++] = c;
	  rfmt[r] = '\0';
	  break;
	}
      }
      break;

    default:
      printf("%c", c);
      break;
    }
  }
  return 0;
}

static int JSLoadLib(duk_context *ctx) {
  const char *arg;
  int i;
  char *buf;
  char *saveptr = NULL;
  char *p = NULL;
  char *token;

  arg = duk_to_string(ctx, 0);
  buf = strdup(arg);
  for (i = 0, p = buf;; i++, p = NULL) {
    if ((token = strtok_r(p, ",", &saveptr)) == NULL)
      break;
    if (strcasecmp(token, "processor") == 0)
      JSProcessorRegister(ctx);
    else if (strcasecmp(token, "device") == 0)
      JSDeviceRegister(ctx);
    else if (strcasecmp(token, "mmu") == 0)
      JSMMURegister(ctx);
    else if (strcasecmp(token, "console") == 0)
      JSConsoleRegister(ctx);
    else if (strcasecmp(token, "monitor") == 0)
      JSMonitorRegister(ctx);
    else
      printf("lib '%s' does not exist!!!", token);      
  }
  free(buf);
  return 0;
}


int EmNextPort(void);                       // monchan.c

// net_port() : the next network port for a serial line (8000, or 8001 when the monitor is on 8000)
static int JSNetPort(duk_context *ctx) {
  duk_push_int(ctx, EmNextPort());
  return 1;
}

duk_context *JSAlloc(Machine *machine) {
  duk_context *ctx;

  ctx = duk_create_heap_default();
  duk_push_global_object(ctx);
  duk_push_c_function(ctx, JSPrint, DUK_VARARGS);
  duk_put_prop_string(ctx, -2, "print");
  duk_push_c_function(ctx, JSPrintf, DUK_VARARGS);
  duk_put_prop_string(ctx, -2, "printf");
  duk_push_pointer(ctx, machine);
  duk_put_prop_string(ctx, -2, "machine");  
  duk_push_c_function(ctx, JSLoadLib, 1);
  duk_put_prop_string(ctx, -2, "loadlib");
  duk_push_c_function(ctx, JSNetPort, 0);
  duk_put_prop_string(ctx, -2, "net_port");
  duk_get_global_string(ctx, "Duktape");
  duk_push_c_function(ctx, JSModSearch, 4);
  duk_put_prop_string(ctx, -2, "modSearch");
  duk_pop(ctx);
  duk_module_duktape_init((duk_context *) ctx);
  //  if (debugger)
  //    JSDebuggerAttach(ctx);
  return ctx;
}

// The options of the command line become the global object "options" of the script :
//
//   em -net altair.js            options.net  is true
//   em -D console=net:8000       options.console is "net:8000"
//   em -D sio2=off               options.sio2 is false  (on, yes, true -> true  /  off, no, false, 0 -> false)
//
// An option that was not given is undefined, so the script can test it : if (options.net) { ... }
void JSSetOptions(duk_context *ctx, int count, const char **keys, const char **values) {
  int index;

  duk_push_global_object(ctx);
  duk_push_object(ctx);
  for (index = 0; index < count; index++) {
    const char *value = values[index];

    if (value == NULL || strcasecmp(value, "on") == 0 || strcasecmp(value, "yes") == 0 || strcasecmp(value, "true") == 0)
      duk_push_boolean(ctx, 1);
    else if (strcasecmp(value, "off") == 0 || strcasecmp(value, "no") == 0 || strcasecmp(value, "false") == 0 ||
             strcmp(value, "0") == 0)
      duk_push_boolean(ctx, 0);
    else
      duk_push_string(ctx, value);
    duk_put_prop_string(ctx, -2, keys[index]);
  }
  duk_put_prop_string(ctx, -2, "options");
  duk_pop(ctx);
}

void JSFree(duk_context *ctx) {
  if (ctx) {
    //    if (debugger)
    //      JSDebuggerDetach(ctx);
    duk_destroy_heap((duk_context *) ctx);
  }
}

int JSGC(duk_context *ctx) {
  duk_gc((duk_context *) ctx, DUK_GC_COMPACT);
  return 0;
}

int JSFunctionCall(duk_context *ctx, const char *funcname, int maxresults) {
  return 0;
}

int JSLoadString(duk_context *ctx, const char *buffer) {
  int status = 0;

  if (duk_peval_string(ctx, buffer) != 0) {
    JSError(ctx);
    status = 1;                       // the script has an error
  }
  duk_pop(ctx); 
  return status;
}

int JSLoadFile(duk_context *ctx, const char *filename) {
  char path[MAXPATHLEN];
  char *file;

  if (!FileExist(filename)) {
    printf("file '%s' not found", filename);
    return 1;
  }  
  int status = 0;

  if ((file = FileReadString(filename))) {
    status = JSLoadString(ctx, file);
    free(file);
  } else {
    duk_push_undefined(ctx);
  }
  return status;
}

int JSStackDump(duk_context *ctx, const char *msg) {
  duk_idx_t   top;  
  int         i, b;
  void       *p;
  char        *s;
  float       f;

  for (i=0, top = duk_get_top(ctx); i <= 15; i++) {
    switch(duk_get_type(ctx, i)) {
    case DUK_TYPE_NONE: 
      break;
      
    case DUK_TYPE_UNDEFINED:
      printf("stack[%d] (%d) = %d, '%s'\n", i, i-top, DUK_TYPE_UNDEFINED, "UNDEFINED");
      break;
      
    case DUK_TYPE_NULL:     
      printf("stack[%d] (%d) = %d, '%s'\n", i, i-top, DUK_TYPE_NULL, "NULL");
      break;
      
    case DUK_TYPE_BOOLEAN:  
      b = duk_get_boolean(ctx, i);
      printf("stack[%d] (%d) = %d, '%s' %d\n", i, i-top, DUK_TYPE_BOOLEAN, "BOOLEAN", b);
      break;
      
    case DUK_TYPE_NUMBER:   
      f = duk_get_number(ctx, i);
      printf("stack[%d] (%d) = %d, '%s' %f\n", i, i-top, DUK_TYPE_NUMBER, "NUMBER", f);
      break;
      
    case DUK_TYPE_STRING:   
      s = (char *) duk_get_string(ctx, i);
      printf("stack[%d] (%d) = %d, '%s' '%s'\n", i, i-top, DUK_TYPE_STRING, "STRING", s);
      break;
      
    case DUK_TYPE_OBJECT:   
      printf("stack[%d] (%d) = %d, '%s'\n", i, i-top, DUK_TYPE_OBJECT, "OBJECT");
      break;
      
    case DUK_TYPE_BUFFER:   
      printf("stack[%d] (%d) = %d, '%s'\n", i, i-top, DUK_TYPE_BUFFER, "BUFFER");
      break;
      
    case DUK_TYPE_POINTER:  
      p = duk_get_pointer(ctx, i);
      printf("stack[%d] (%d) = %d, '%s' %p\n", i, i-top, DUK_TYPE_POINTER, "POINTER", p);
      break;
      
    case DUK_TYPE_LIGHTFUNC:
      printf("stack[%d] (%d) = %d, '%s'\n", i, i-top, DUK_TYPE_LIGHTFUNC, "LIGHTFUNC");
      break;
    }
  }
  return 0;
}


void *JSGetThisPointer(duk_context *ctx, const char *key) {
  void *ptr;
  
  ptr = NULL;
  duk_push_this(ctx);
  duk_get_prop_string(ctx, -1, key);
  if (duk_is_pointer(ctx, -1)) 
    ptr = (void *) duk_require_pointer(ctx, -1);
  duk_pop(ctx);
  duk_pop(ctx);    
  return ptr;
}

void *JSGetPointer(duk_context *ctx, const char *key, int pos) {
  void *ptr;
  
  ptr = NULL;
  duk_get_prop_string(ctx, pos, key);
  if (duk_is_pointer(ctx, -1)) 
    ptr = (void *) duk_require_pointer(ctx, -1);
  duk_pop(ctx);
  return ptr;
}

void JSSetAccessor(duk_context *ctx, int idx, const char *name, int (*getter)(duk_context *), int (*setter)(duk_context *)) {
  duk_push_string(ctx, name);
  duk_push_c_function(ctx, getter, 0);
  duk_push_c_function(ctx, setter, 1);
  duk_def_prop(ctx, idx, DUK_DEFPROP_HAVE_GETTER | DUK_DEFPROP_HAVE_SETTER | DUK_DEFPROP_SET_ENUMERABLE | DUK_DEFPROP_SET_CONFIGURABLE);
}

void JSSetAccessors(duk_context *ctx, int obj_idx, JSAccessorsListEntry list[]) {
  int index;
  
  index = 0;
  while (list[index].name) {
    JSSetAccessor(ctx, obj_idx, list[index].name, list[index].getter, list[index].setter);
    index++;
  }
}

int JSBuildObject (duk_context *ctx, void *ptr, const char *tag, duk_function_list_entry *prototype, JSAccessorsListEntry* accessors, duk_ret_t (*finalizer)(duk_context *)) {
  int obj_idx;

  if (ptr == NULL) {
    duk_push_null(ctx);
    return 1;
  }
  duk_push_object(ctx);               
  duk_push_pointer(ctx, ptr);       
  duk_put_prop_string(ctx, -2, tag);
  duk_push_string(ctx, tag);
  duk_def_prop(ctx, -2, DUK_DEFPROP_SET_CONFIGURABLE | DUK_DEFPROP_CLEAR_ENUMERABLE  | DUK_DEFPROP_CLEAR_WRITABLE | DUK_DEFPROP_FORCE);
  obj_idx = duk_push_object(ctx);   
  if (accessors) 
    JSSetAccessors(ctx, obj_idx, accessors);
  if (prototype) 
    duk_put_function_list(ctx, -2, prototype);
  duk_set_prototype(ctx, -2);
  if (finalizer) {
    duk_push_c_function(ctx, finalizer, 1);
    duk_set_finalizer(ctx, -2);
  }
  return 1;
}


