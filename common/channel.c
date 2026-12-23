/* channel.c : the serial lines of the devices (the channels of a serial board)
 *
 * A channel is where the characters of a serial port go to, and come from : the console of the
 * machine, a TCP connection, a tty, a file ...  A device asks for the channel that the user chose
 * with ChannelOpen(machine, specification) and then only uses Put(), Get() and Count().
 *
 * The specification is the value of the option "attach" of the device :
 *
 *   console            the console of the machine (the window)       also  std_console
 *   null               nothing : what is sent is lost, nothing comes
 *   net:8000           em waits for a connection on the port 8000 (127.0.0.1)
 *   net:host:8000      em connects to host, port 8000
 *   tty:/dev/ttyS3     a serial port (also  /dev/ttyS3:9600  to set the speed)
 *   file:capture.txt   what is sent is written in the file
 *
 * The options of "net" and "tty" are explained in channels/net.c and channels/tty.c.
 * console and null are here, the others are plugins : common/channels/<scheme>.so with
 *
 *   int channel_open(Channel *channel, const char *options)
 *
 * which fills the functions and the data of the channel and returns 0 (or -1 with a message).
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <dlfcn.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

/* ---------------------------------------------------------------------------------------------
 * the options of a device : "key=value,key=value"
 * --------------------------------------------------------------------------------------------- */

/* Copies the value of key in value.  Returns 1 if the key is there, 0 if not. */
int
ChannelOption(const char *param, const char *key, char *value, size_t size) {
  size_t      key_length = strlen(key);
  const char *cursor     = param;
  const char *end;

  if (param == NULL)
    return 0;
  while (*cursor != '\0') {
    while (*cursor == ' ' || *cursor == ',')
      cursor++;
    end = cursor;
    while (*end != '\0' && *end != ',')
      end++;
    if (strncmp(cursor, key, key_length) == 0 && cursor[key_length] == '=') {
      const char *start = cursor + key_length + 1;
      size_t      length = (size_t) (end - start);

      while (length > 0 && isspace((unsigned char) start[length - 1]))
        length--;
      if (length >= size)
        length = size - 1;
      memcpy(value, start, length);
      value[length] = '\0';
      return 1;
    }
    cursor = end;
  }
  return 0;
}

/* ---------------------------------------------------------------------------------------------
 * the channels that are in em : the console of the machine, and nothing
 * --------------------------------------------------------------------------------------------- */

static int
ConsolePut(Channel *channel, unsigned char c) {
  return channel->machine->console->Put(c);
}

static int
ConsoleGet(Channel *channel, unsigned char *c) {
  Console *console = channel->machine->console;

  if (console->KeyCount() <= 0)
    return 0;
  console->GetKey(0, c);
  return 1;
}

static int
ConsoleCount(Channel *channel) {
  return channel->machine->console->KeyCount();
}

static void
NoClose(Channel *channel) {
}

static int
NullPut(Channel *channel, unsigned char c) {
  return 0;
}

static int
NullGet(Channel *channel, unsigned char *c) {
  return 0;
}

static int
NullCount(Channel *channel) {
  return 0;
}

/* ---------------------------------------------------------------------------------------------
 * ChannelOpen
 * --------------------------------------------------------------------------------------------- */

/* 1 if text is a decimal number */
static int
IsNumber(const char *text) {
  if (*text == '\0')
    return 0;
  for (; *text != '\0'; text++)
    if (!isdigit((unsigned char) *text))
      return 0;
  return 1;
}

/* A specification without a scheme : a path of /dev is a tty, host:port is a connection. */
static void
AddScheme(const char *spec, char *full, size_t size) {
  const char *colon = strrchr(spec, ':');

  if (spec[0] == '/')
    snprintf(full, size, "tty:%s", spec);
  else if (colon != NULL && IsNumber(colon + 1) && strncmp(spec, "net:", 4) != 0 && strncmp(spec, "tty:", 4) != 0)
    snprintf(full, size, "net:%s", spec);
  else
    snprintf(full, size, "%s", spec);
}

Channel *
ChannelOpen(Machine *machine, const char *spec) {
  char     full[PATH_MAX];
  char     scheme[32];
  char     path[PATH_MAX];
  const char *colon;
  const char *options;
  Channel *channel;
  void    *library;
  int    (*channel_open)(Channel *, const char *);
  size_t   length;

  if (spec == NULL || spec[0] == '\0') {
    printf("channel: empty specification\n");
    return NULL;
  }
  channel = calloc(1, sizeof(Channel));
  if (channel == NULL)
    return NULL;
  channel->machine = machine;
  channel->name    = strdup(spec);

  if (strcmp(spec, "console") == 0 || strcmp(spec, "std_console") == 0) {
    channel->Put = ConsolePut;   channel->Get = ConsoleGet;
    channel->Count = ConsoleCount; channel->Close = NoClose;
    return channel;
  }
  if (strcmp(spec, "null") == 0) {
    channel->Put = NullPut;   channel->Get = NullGet;
    channel->Count = NullCount; channel->Close = NoClose;
    return channel;
  }

  AddScheme(spec, full, sizeof(full));
  colon = strchr(full, ':');
  if (colon == NULL) {
    printf("channel: unknown '%s' (console, null, net:port, net:host:port, tty:/dev/xxx, file:name)\n", spec);
    goto failed;
  }
  length = (size_t) (colon - full);
  if (length == 0 || length >= sizeof(scheme)) {
    printf("channel: bad specification '%s'\n", spec);
    goto failed;
  }
  memcpy(scheme, full, length);
  scheme[length] = '\0';
  options = colon + 1;

  if (em_lib_path("channels", ".so", scheme, path, sizeof(path)) == NULL)
    goto failed;
  if ((library = dlopen(path, RTLD_NOW)) == NULL) {
    printf("channel '%s': %s\n", scheme, dlerror());
    goto failed;
  }
  if ((channel_open = dlsym(library, "channel_open")) == NULL) {
    printf("channel '%s': no channel_open() in %s\n", scheme, path);
    dlclose(library);
    goto failed;
  }
  channel->library = library;
  if (channel_open(channel, options) != 0) {
    dlclose(library);
    goto failed;
  }
  return channel;

failed:
  free((void *) channel->name);
  free(channel);
  return NULL;
}

void
ChannelClose(Channel *channel) {
  void *library;

  if (channel == NULL)
    return;
  channel->Close(channel);
  library = channel->library;
  free((void *) channel->name);
  free(channel);
  if (library != NULL)
    dlclose(library);
}
