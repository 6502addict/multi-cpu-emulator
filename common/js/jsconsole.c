#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "../machine.h"
#include "js.h"

static int       JSConsoleAttach  (duk_context *);
static int       JSConsoleDetach  (duk_context *);
static int       JSConsoleClear   (duk_context *);

static duk_function_list_entry console_funcs[] = {
  { "attach",  JSConsoleAttach,  DUK_VARARGS },
  { "detach",  JSConsoleDetach,  0 },
  { "clear",   JSConsoleClear,   0 },
  { NULL,      NULL,             0 }
};

static duk_number_list_entry console_consts[] = {
  { NULL, 0.0 }
};

static Machine *getMachine(duk_context *ctx) {
  Machine *machine;

  duk_get_global_string(ctx, "machine");
  machine = (Machine *) duk_get_pointer(ctx, -1);
  duk_pop(ctx);
  return machine;
}

// the terminals that the consoles know (the option "term")
static const char *terminals[] = { "tty", "ansi", "tvi950", "vt100", NULL };

// reads the object of options at the index, an unknown name or a bad type is an error of the script
static void ParseOptions(duk_context *ctx, duk_idx_t index, ConsoleOptions *options) {
  const char *key;
  const char *scan;
  int i;

  duk_enum(ctx, index, DUK_ENUM_OWN_PROPERTIES_ONLY);
  while (duk_next(ctx, -1, 1)) {                  // the key is at -2, the value at -1
    key = duk_get_string(ctx, -2);
    if (!strcmp(key, "cols") || !strcmp(key, "columns"))
      options->columns = duk_require_int(ctx, -1);
    else if (!strcmp(key, "rows") || !strcmp(key, "lines"))
      options->lines = duk_require_int(ctx, -1);
    else if (!strcmp(key, "title"))
      options->title = duk_require_string(ctx, -1);
    else if (!strcmp(key, "cursor"))
      options->cursor = duk_require_string(ctx, -1);
    else if (!strcmp(key, "keymap"))
      options->keymap = duk_require_string(ctx, -1);       // "system" or "azerty"
    else if (!strcmp(key, "font"))
      options->font = duk_require_string(ctx, -1);
    else if (!strcmp(key, "scale")) {
      options->scale = duk_require_number(ctx, -1);       // 1, 1.5 or 3/2 ...
      if (options->scale < 1.0 || options->scale > 4.0)
        duk_error(ctx, DUK_ERR_TYPE_ERROR, "console.attach: scale must be 1 to 4");
    }
    else if (!strcmp(key, "scan")) {
      scan = duk_require_string(ctx, -1);                  // "simple" or "double"
      if (!strcmp(scan, "simple"))
        options->scan = 1;
      else if (!strcmp(scan, "double"))
        options->scan = 2;
      else
        duk_error(ctx, DUK_ERR_TYPE_ERROR, "console.attach: scan must be \"simple\" or \"double\"");
    }
    else if (!strcmp(key, "term")) {
      options->term = duk_require_string(ctx, -1);
      for (i = 0; terminals[i] != NULL; i++)
        if (!strcmp(terminals[i], options->term))
          break;
      if (terminals[i] == NULL)
        duk_error(ctx, DUK_ERR_TYPE_ERROR, "console.attach: unknown term '%s' (tty, ansi, tvi950, vt100)", options->term);
    } else
      duk_error(ctx, DUK_ERR_TYPE_ERROR, "console.attach: unknown option '%s'", key);
    duk_pop_2(ctx);
  }
  duk_pop(ctx);                                    // the enumerator
}

static int JSConsoleAttach(duk_context *ctx) {
  Machine *machine;
  const char *name;
  ConsoleOptions options;

  // console.attach(library [, columns [, lines]])
  // console.attach(library, { cols, rows, title, cursor, font, term, keymap })
  // the strings of the options stay on the stack of duktape until the console is attached
  machine = getMachine(ctx);
  memset(&options, 0, sizeof(options));
  name = duk_require_string(ctx, 0);
  if (duk_get_top(ctx) > 1 && duk_is_object(ctx, 1)) {
    ParseOptions(ctx, 1, &options);
  } else {
    if (duk_get_top(ctx) > 1)
      options.columns = duk_require_int(ctx, 1);
    if (duk_get_top(ctx) > 2)
      options.lines = duk_require_int(ctx, 2);
  }
  duk_push_int(ctx, ConsoleAttach(machine, name, &options));
  return 1;
}

static int JSConsoleDetach(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  duk_push_int(ctx, ConsoleDetach(machine)); 
  return 1;
}

static int JSConsoleClear(duk_context *ctx) {
  Machine *machine;
  
  machine = getMachine(ctx);
  duk_push_int(ctx, ConsoleClear(machine)); 
  return 1;
}

int JSConsoleRegister(duk_context *ctx) {
  duk_push_global_object(ctx);
  duk_push_object(ctx);
  duk_put_function_list(ctx, -1, console_funcs);
  duk_put_number_list(ctx, -1, console_consts);
  duk_put_prop_string(ctx, -2, "console");
  duk_pop(ctx);
  return 0;
}
