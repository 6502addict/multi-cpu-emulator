/* win32.h : what the Windows build of em needs and Windows does not have.
 *
 * The Windows Makefile gives this file to every source with  -include , so the sources stay the
 * same for Linux and Windows.  No <windows.h> here : it would define names that em uses.
 */
#ifndef EM_WIN32_H
#define EM_WIN32_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/param.h>                      // MAXPATHLEN
#include <sys/time.h>
#include <time.h>

// printf() and fgets() of the monitor on a channel
#include "stdio_channel.h"

#define bzero(pointer, size) memset((pointer), 0, (size))

int setenv(const char *name, const char *value, int overwrite);
int unsetenv(const char *name);
int mkstemps(char *path, int suffix_length);

/* missing in mingw */
ssize_t pread(int fd, void *buffer, size_t count, long long offset);
ssize_t pwrite(int fd, const void *buffer, size_t count, long long offset);
char   *strcasestr(const char *text, const char *word);

/* The service timer : there is no SIGALRM.  setitimer() only notes the period, and the run loop of
 * the monitor calls WinTimerPoll(), which calls the handler when the time has come.  The handler
 * runs in the thread of the processor, as it does on Linux with a signal. */
#ifndef SIGALRM
#define SIGALRM     14
#endif
#define ITIMER_REAL 0

struct itimerval {
  struct timeval it_interval;
  struct timeval it_value;
};

struct sigaction {
  void (*sa_handler)();
  int    sa_flags;
};

int  sigaction(int number, const struct sigaction *action, struct sigaction *old);
int  setitimer(int which, const struct itimerval *value, struct itimerval *old);

void WinTimerPoll(void);
int  WinCtrlCPressed(void);                 /* 1 once after a Ctrl-C */

/* the clock of the speed limit */
void WinMonotonic(struct timespec *now);
void WinSleepUntil(const struct timespec *target);

/* a file that cannot be removed while it is loaded */
void WinRemoveAtExit(const char *path, void *library);

/* --install-service, --remove-service, --service : returns -1 when argv is none of these, else the
 * exit code */
int  WinService(int argc, char **argv);

/* command "machine" in the service : em is started again by its father.  Returns when there is none. */
void WinRestart(const char *line);

#endif
