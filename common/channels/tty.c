/* tty.c : a channel on a serial port of the computer
 *
 *   attach=/dev/ttyS3            9600 bauds, 8 bits, no parity, 1 stop bit
 *   attach=tty:/dev/ttyS3:19200  the speed after the name
 *
 * The speeds are 300, 600, 1200, 2400, 4800, 9600, 19200, 38400, 57600 and 115200.  No flow control.
 * The port is looked at when the device asks for a character, as for the network console.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>

#include "machine.h"

#define RING_SIZE 1024

typedef struct {
  int           fd;
  unsigned char ring[RING_SIZE];
  int           head;
  int           count;
} Tty;

int channel_open(Channel *, const char *);

static void
fill(Tty *tty) {
  unsigned char buffer[256];
  int           result, i;

  if (tty->count > 0)
    return;
  result = read(tty->fd, buffer, sizeof(buffer));
  for (i = 0; i < result; i++) {
    tty->ring[(tty->head + tty->count) % RING_SIZE] = buffer[i];
    tty->count++;
  }
}

static int
tty_put(Channel *channel, unsigned char c) {
  Tty *tty = channel->data;
  int  result;

  do {
    result = write(tty->fd, &c, 1);
  } while (result < 0 && errno == EINTR);
  return 0;
}

static int
tty_count(Channel *channel) {
  Tty *tty = channel->data;

  fill(tty);
  return tty->count;
}

static int
tty_get(Channel *channel, unsigned char *c) {
  Tty *tty = channel->data;

  fill(tty);
  if (tty->count == 0)
    return 0;
  *c = tty->ring[tty->head];
  tty->head = (tty->head + 1) % RING_SIZE;
  tty->count--;
  return 1;
}

static void
tty_close(Channel *channel) {
  Tty *tty = channel->data;

  close(tty->fd);
  free(tty);
}

static speed_t
speed_of(int bauds) {
  switch (bauds) {
  case 300:    return B300;
  case 600:    return B600;
  case 1200:   return B1200;
  case 2400:   return B2400;
  case 4800:   return B4800;
  case 9600:   return B9600;
  case 19200:  return B19200;
  case 38400:  return B38400;
  case 57600:  return B57600;
  case 115200: return B115200;
  }
  return B0;
}

int
channel_open(Channel *channel, const char *options) {
  char            name[256];
  char           *colon;
  int             bauds = 9600;
  speed_t         speed;
  struct termios  settings;
  Tty            *tty;

  snprintf(name, sizeof(name), "%s", options);
  colon = strchr(name, ':');
  if (colon != NULL) {
    *colon = '\0';
    bauds  = atoi(colon + 1);
  }
  speed = speed_of(bauds);
  if (name[0] == '\0' || speed == B0) {
    printf("tty: a name and a speed are needed (tty:/dev/ttyS3:9600), %d is not a speed\n", bauds);
    return -1;
  }
  tty = calloc(1, sizeof(Tty));
  if (tty == NULL)
    return -1;
  tty->fd = open(name, O_RDWR | O_NOCTTY | O_NONBLOCK);
  if (tty->fd < 0) {
    perror(name);
    free(tty);
    return -1;
  }
  if (tcgetattr(tty->fd, &settings) == 0) {
    cfmakeraw(&settings);
    settings.c_cflag |= CLOCAL | CREAD;
    settings.c_cflag &= ~(CSTOPB | PARENB | CRTSCTS);
    cfsetispeed(&settings, speed);
    cfsetospeed(&settings, speed);
    tcsetattr(tty->fd, TCSANOW, &settings);
  }
  printf("tty: %s, %d bauds\n", name, bauds);
  channel->data  = tty;
  channel->Put   = tty_put;
  channel->Get   = tty_get;
  channel->Count = tty_count;
  channel->Close = tty_close;
  return 0;
}
