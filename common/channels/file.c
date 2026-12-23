/* file.c : a channel that writes in a file
 *
 *   attach=file:capture.txt
 *
 * Everything that the machine sends is appended to the file, nothing is received.  It is a way to
 * keep what a printer port, or a serial port, would print.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>

#include "machine.h"

int channel_open(Channel *, const char *);

static int
file_put(Channel *channel, unsigned char c) {
  FILE *file = channel->data;

  fputc(c, file);
  fflush(file);
  return 0;
}

static int
file_get(Channel *channel, unsigned char *c) {
  return 0;
}

static int
file_count(Channel *channel) {
  return 0;
}

static void
file_close(Channel *channel) {
  fclose((FILE *) channel->data);
}

int
channel_open(Channel *channel, const char *options) {
  FILE *file;

  if (options[0] == '\0') {
    printf("file: a name is needed (file:capture.txt)\n");
    return -1;
  }
  file = fopen(options, "a");
  if (file == NULL) {
    perror(options);
    return -1;
  }
  channel->data  = file;
  channel->Put   = file_put;
  channel->Get   = file_get;
  channel->Count = file_count;
  channel->Close = file_close;
  return 0;
}
