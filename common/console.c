#include <stdio.h>
#include <stdint.h>
#include <dlfcn.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

// The null console is used while no console is attached, so devices and
// processors can always call machine->console->xxx() without testing for NULL.

static int NullInit(void *param)                           { return 0; }
static int NullExit()                                      { return 0; }
static int NullClearScreen()                               { return 0; }
static int NullScroll(int n)                               { return 0; }
static int NullCursor()                                    { return 0; }
static int NullDrawChar(unsigned char c, int l, int col)   { return 0; }
static int NullRingBell()                                  { return 0; }
static int NullMakeBitmap(char *b, void **p, int w, int h) { *p = NULL; return 0; }
static int NullDestroyBitmap(void *p)                      { return 0; }
static int NullEvent()                                     { return 0; }
static int NullGetKey(unsigned char row, unsigned char *k) { *k = 0x00; return 0; }
static int NullPut(unsigned char c)                        { return 0; }
static int NullKeyCount()                                  { return 0; }
static int NullService()                                   { return 0; }

static Console null_console = {
  "NullConsole",
  25,
  80,
  NullInit,
  NullExit,
  NullClearScreen,
  NullScroll,
  NullScroll,
  NullCursor,
  NullCursor,
  NullDrawChar,
  NullRingBell,
  NullMakeBitmap,
  NullDestroyBitmap,
  NullEvent,
  NullGetKey,
  NullPut,
  NullKeyCount,
  NullService,
  NULL
};

void
ConsoleInit(Machine *machine) {
  machine->console = &null_console;
}

int 
ConsoleAttach(Machine *machine, const char *consolename, const ConsoleOptions *options) {
  char path[PATH_MAX];
  void *library;
  Console *(*consoleopen)(const ConsoleOptions *);
  Console *(*consoleinit)(int, int);
  Console *console;

  if (machine->console != &null_console)
    ConsoleDetach(machine);
  if (em_lib_path("consoles", ".so", consolename, path, sizeof(path)) == NULL)
    return -1;
  if ((library = dlopen(path, RTLD_NOW)) == NULL) {
    printf("dlopen failed %s, %s\n", path, dlerror());
#ifdef _WIN32
    printf("there is no window on Windows yet : start em with -net and connect to the network port\n");
#endif
    return -1;
  }
  if ((consoleopen = dlsym(library, "console_open")) != NULL) {
    console = consoleopen(options);
  } else if ((consoleinit = dlsym(library, "console_init")) != NULL) {
    // a console of the first kind : only the size can be chosen
    if (options->title || options->cursor || options->font || options->term)
      printf("%s: only the size can be set on this console\n", consolename);
    console = consoleinit(options->columns, options->lines);
  } else {
    printf("console initialisation code not found in %s\n", consolename);
    dlclose(library);
    return -1;
  }
  if (console == NULL) {
    printf("console initialisation failed\n");
    dlclose(library);
    return -1;
  }
  console->library = library;
  machine->console = console;
  return 0;
}

int
ConsoleDetach(Machine *machine) {
  Console *console;

  if (machine->console == &null_console)
    return 1;
  console = machine->console;
  // switch to the null console first, the service timer may fire at any time
  machine->console = &null_console;
  console->Exit();
  dlclose(console->library);
  return 0;
}

int
ConsoleClear(Machine *machine) {
  return machine->console->ClearScreen();
}
