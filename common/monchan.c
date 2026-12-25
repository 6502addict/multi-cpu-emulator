/* monchan.c : the monitor on a channel (telnet on the network, a tty ...)
 *
 * The monitor reads its commands from stdin and writes everything with printf (the monitor, the
 * registers and the disassembler of the processors).  MonitorAttach() replaces stdin and stdout by
 * two streams that go to a channel (see channel.c), so nothing else has to change:
 *
 *   monitor.attach("net:8000:any")      in the script, or monitor.attach("console") : the terminal
 *
 * The output : a new line is sent as CR LF.
 * The input  : the monitor is the "echo" of a telnet client (the channel says WILL ECHO), so the
 *              characters are echoed here, Backspace/Delete work, and the line is given to the
 *              monitor when Enter is typed.
 * Ctrl-C     : while the machine runs (G, E) the characters of the channel are looked at 50 times a
 *              second (MonitorChannelPoll(), called by the service timer).  Ctrl-C stops the
 *              machine and the monitor prompt comes back.  Other characters typed while the
 *              machine runs wait for the next prompt.
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dlfcn.h>
#include <fcntl.h>

#include "machine.h"
#include "monitor.h"

#define PENDING_SIZE 256

static Channel      *channel = NULL;
static int         (*is_connected)(Channel *) = NULL;   // net channel only : somebody is connected
#ifndef _WIN32
static int         (*detach_sockets)(Channel *, int *, int *) = NULL;
#endif
static unsigned char pending[PENDING_SIZE];     // typed while the machine was running
static int           pending_head, pending_count;
static int           known_connected    = 0;      // somebody was connected the last time we looked
static int           waiting_connection __attribute__((unused)) = 0;      // the prompt was shown while nobody was connected

/* ------------------------------------------------------------------------------------------ */

static void
Send(unsigned char c) {
  channel->Put(channel, c);
}

static void
SendString(const char *text) {
  while (*text != '\0')
    Send((unsigned char) *text++);
}

#ifndef _WIN32                          // fopencookie() is only in Linux
// stdout : what the monitor prints goes to the channel
static ssize_t
CookieWrite(void *cookie, const char *buffer, size_t size) {
  size_t i;

  for (i = 0; i < size; i++) {
    if (buffer[i] == '\n')
      Send('\r');
    Send((unsigned char) buffer[i]);
  }
  return (ssize_t) size;
}

// the next character typed by the user : a pending one first, then wait for one
static unsigned char
NextChar(void) {
  unsigned char c;

  for (;;) {
    if (pending_count > 0) {
      c = pending[pending_head];
      pending_head = (pending_head + 1) % PENDING_SIZE;
      pending_count--;
      return c;
    }
    if (channel->Get(channel, &c))
      return c;
    if (waiting_connection && is_connected(channel)) {  // somebody connects to the monitor
      waiting_connection = 0;
      known_connected    = 1;
      SendString("\r\nem monitor (? for help)\r\n>");
    }
    usleep(10000);
  }
}

// stdin : one line is given at a time, with the echo and the editing of the line
static ssize_t
CookieRead(void *cookie, char *buffer, size_t size) {
  size_t        length = 0;
  unsigned char c;

  if (size < 2)
    return 0;
  known_connected    = (is_connected != NULL) && is_connected(channel);
  waiting_connection = (is_connected != NULL) && !known_connected;
  for (;;) {
    c = NextChar();
    if (c == '\r' || c == '\n') {
      SendString("\r\n");
      buffer[length++] = '\n';
      return (ssize_t) length;
    }
    if (c == 0x08 || c == 0x7F) {                       // Backspace, Delete
      if (length > 0) {
        length--;
        SendString("\b \b");
      }
    } else if (c == 0x15) {                             // Ctrl-U : erase the line
      while (length > 0) {
        length--;
        SendString("\b \b");
      }
    } else if (c == 0x03) {                             // Ctrl-C at the prompt : a new prompt
      SendString("^C\r\n");
      buffer[0] = '\n';                                // an empty line : the monitor shows the prompt again
      return 1;
    } else if (c >= 0x20 && c < 0x7F && length < size - 2) {
      buffer[length++] = (char) c;
      Send(c);
    }
  }
}

static cookie_io_functions_t input_functions  = { CookieRead, NULL, NULL, NULL };
static cookie_io_functions_t output_functions = { NULL, CookieWrite, NULL, NULL };

/* ------------------------------------------------------------------------------------------ */


// "console" (or nothing) : the monitor stays on the terminal of em.
// The monitor is on its channel before the machine is built, so that it can be reached from the start;
// the machine runs by itself (monitor.start()), Ctrl-C on the channel gives the prompt.
// A second call (the script of the machine, after em did it) does nothing.
#endif

// adds text at the end of buffer, if it fits
static void __attribute__((unused))
AppendText(char *buffer, size_t size, const char *text) {
  size_t used = strlen(buffer);

  if (used + strlen(text) < size)
    strcpy(buffer + used, text);
}

#ifdef _WIN32
// The monitor on a channel is not written yet for Windows : it stays in the window of em.
int
MonitorAttach(Machine *machine, const char *spec) {
  static int told = 0;

  if (spec != NULL && spec[0] != '\0' && strcmp(spec, "console") != 0 && !told) {
    printf("monitor: the monitor on '%s' is not available on Windows yet, it stays in this window\n", spec);
    told = 1;
  }
  return 0;
}

int
MonitorChannelKeep(void) {
  return 0;
}
#else
int
MonitorAttach(Machine *machine, const char *spec) {
  FILE       *in, *out;
  char        full[1024];                 // the specification, with what is added for a net channel
  char        tail[48];
  const char *adopted;
  int         listen_fd, fd;

  if (spec == NULL || spec[0] == '\0' || strcmp(spec, "console") == 0)
    return 0;
  if (channel != NULL)
    return 0;
  full[0] = '\0';
  AppendText(full, sizeof(full), spec);
  if (strncmp(full, "net:", 4) == 0) {
    // em was started again by the command "machine" : the session of the monitor goes on
    adopted = getenv("EM_MONITOR_FDS");
    if (adopted != NULL && sscanf(adopted, "%d,%d", &listen_fd, &fd) == 2) {
      snprintf(tail, sizeof(tail), ":lfd=%d:fd=%d", listen_fd, fd);
      AppendText(full, sizeof(full), tail);
    }
    unsetenv("EM_MONITOR_FDS");
    // the monitor does not keep what it said before the connection
    AppendText(full, sizeof(full), ":nohold");
  }
  spec = full;
  channel = ChannelOpen(machine, spec);
  if (channel == NULL)
    return -1;
  if (channel->library != NULL) {
    is_connected   = dlsym(channel->library, "net_is_connected");
    detach_sockets = dlsym(channel->library, "net_detach");
  }
  in  = fopencookie(NULL, "r", input_functions);
  out = fopencookie(NULL, "w", output_functions);
  if (in == NULL || out == NULL) {
    fprintf(stderr, "monitor: cannot use the channel '%s'\n", spec);
    return -1;
  }
  setvbuf(in,  NULL, _IOFBF, 1024);          // read() is asked for a block: it must not be 1 byte
  setvbuf(out, NULL, _IOLBF, 0);
  stdin  = in;
  stdout = out;
  return 0;
}

// Before an exec of em (command "machine") : the listening socket and the connection of the monitor
// stay open, the new em gets their numbers in the environment.  Everything else is closed by the exec.
// Returns 1 if there is a session to keep.
int
MonitorChannelKeep(void) {
  int  listen_fd = -1, fd = -1, i;
  char text[64];

  for (i = 3; i < 1024; i++) {
    int flags = fcntl(i, F_GETFD);

    if (flags >= 0)
      fcntl(i, F_SETFD, flags | FD_CLOEXEC);
  }
  if (channel == NULL || detach_sockets == NULL || !detach_sockets(channel, &listen_fd, &fd))
    return 0;
  if (listen_fd >= 0)
    fcntl(listen_fd, F_SETFD, fcntl(listen_fd, F_GETFD) & ~FD_CLOEXEC);
  if (fd >= 0)
    fcntl(fd, F_SETFD, fcntl(fd, F_GETFD) & ~FD_CLOEXEC);
  snprintf(text, sizeof(text), "%d,%d", listen_fd, fd);
  setenv("EM_MONITOR_FDS", text, 1);
  return 1;
}
#endif

/* ------------------------------------------------------------------------------------------
 * the network ports of the serial lines : the monitor has the first one (8000)
 * ------------------------------------------------------------------------------------------ */

#define MAX_RESERVED 8
static int reserved[MAX_RESERVED];
static int reserved_count = 0;
static int last_port      = 7999;

void
EmReservePort(int port) {
  if (reserved_count < MAX_RESERVED)
    reserved[reserved_count++] = port;
}

// the next free port, for the script : net_port() gives 8000 or 8001, 8002 ... (not the reserved ones)
int
EmNextPort(void) {
  int i, again;

  do {
    again = 0;
    last_port++;
    for (i = 0; i < reserved_count; i++)
      if (reserved[i] == last_port)
        again = 1;
  } while (again);
  return last_port;
}

// Called by the service timer (50 times a second) while the machine runs : Ctrl-C stops it.
// Returns 1 if the machine must stop.
int
MonitorChannelPoll(void) {
  unsigned char c;
  int           stop = 0, hint = 0;

  if (channel == NULL)
    return 0;
  if (is_connected != NULL) {                          // somebody connects while the machine runs
    int now = is_connected(channel);

    if (now && !known_connected)
      SendString("\r\n[em monitor : the machine is running, Ctrl-C stops it and gives the prompt]\r\n");
    known_connected = now;
  }
  while (channel->Count(channel) > 0 && channel->Get(channel, &c)) {
    if (c == 0x03)
      stop = 1;
    else {
      if (pending_count < PENDING_SIZE)
        pending[(pending_head + pending_count++) % PENDING_SIZE] = c;
      hint = 1;
    }
  }
  if (hint && !stop)
    SendString("\r\n[the machine is running : Ctrl-C stops it and gives the prompt]\r\n");
  return stop;
}
