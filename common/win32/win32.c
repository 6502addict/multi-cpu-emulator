/* win32.c : the functions of win32.h and of win32/include/ (Windows build only). */
#include <stdio.h>
#include <fcntl.h>
#include <io.h>
#include <errno.h>
#include <sys/stat.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>

#include <dlfcn.h>
#include <sys/mman.h>

/* ------------------------------------------------------------------------------------------
 * start : done before main()
 * ------------------------------------------------------------------------------------------ */

static void
SetDefault(const char *name, const char *value) {
  if (getenv(name) == NULL && value != NULL)
    _putenv_s(name, value);
}

static void __attribute__((constructor))
WinStart(void) {
  char  folder[MAX_PATH];
  char *slash;

  _fmode = _O_BINARY;                        /* disks and roms : no CR LF translation */
  timeBeginPeriod(1);                        /* Sleep() of 1 ms, for the speed limit */
  SetDefault("HOME",   getenv("USERPROFILE"));
  SetDefault("TMPDIR", getenv("TEMP"));
  /* without EMPATH, em uses the folder of em.exe if the machines are there (unzip and run) */
  if (getenv("EMPATH") == NULL && GetModuleFileNameA(NULL, folder, sizeof(folder)) > 0 &&
      (slash = strrchr(folder, '\\')) != NULL) {
    char machines[MAX_PATH + 16];

    *slash = '\0';
    snprintf(machines, sizeof(machines), "%s\\machines", folder);
    if (GetFileAttributesA(machines) != INVALID_FILE_ATTRIBUTES)
      _putenv_s("EMPATH", folder);
  }
}

/* ------------------------------------------------------------------------------------------
 * environment and temporary files
 * ------------------------------------------------------------------------------------------ */

int
setenv(const char *name, const char *value, int overwrite) {
  if (!overwrite && getenv(name) != NULL)
    return 0;
  return _putenv_s(name, value) == 0 ? 0 : -1;
}

int
unsetenv(const char *name) {
  return _putenv_s(name, "") == 0 ? 0 : -1;       /* an empty value removes the variable */
}

/* path ends with XXXXXX followed by suffix_length characters */
int
mkstemps(char *path, int suffix_length) {
  static unsigned serial = 0;
  size_t          length = strlen(path);
  char           *place;
  char            text[7];
  int             attempt, fd;

  if (length < (size_t) suffix_length + 6) {
    errno = EINVAL;
    return -1;
  }
  place = path + length - suffix_length - 6;
  for (attempt = 0; attempt < 1000; attempt++) {
    snprintf(text, sizeof(text), "%06x", (unsigned) ((GetCurrentProcessId() << 8) + serial++) & 0xFFFFFF);
    memcpy(place, text, 6);
    fd = _open(path, _O_CREAT | _O_EXCL | _O_RDWR | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (fd >= 0 || errno != EEXIST)
      return fd;
  }
  return -1;
}

#define MAX_REMOVED 32

static struct {
  char    path[MAX_PATH];
  HMODULE library;
} removed[MAX_REMOVED];

static int removed_count = 0;

static void
RemoveFiles(void) {
  while (removed_count > 0) {
    removed_count--;
    FreeLibrary(removed[removed_count].library);
    DeleteFileA(removed[removed_count].path);
  }
}

void
WinRemoveAtExit(const char *path, void *library) {
  if (library == NULL || removed_count >= MAX_REMOVED)
    return;
  if (removed_count == 0)
    atexit(RemoveFiles);
  snprintf(removed[removed_count].path, MAX_PATH, "%s", path);
  removed[removed_count].library = (HMODULE) library;
  removed_count++;
}

/* ------------------------------------------------------------------------------------------
 * files and strings (em has only one thread on the files : a seek followed by a read is enough)
 * ------------------------------------------------------------------------------------------ */

ssize_t
pread(int fd, void *buffer, size_t count, long long offset) {
  if (_lseeki64(fd, offset, SEEK_SET) < 0)
    return -1;
  return _read(fd, buffer, (unsigned) count);
}

ssize_t
pwrite(int fd, const void *buffer, size_t count, long long offset) {
  if (_lseeki64(fd, offset, SEEK_SET) < 0)
    return -1;
  return _write(fd, buffer, (unsigned) count);
}

char *
strcasestr(const char *text, const char *word) {
  size_t length = strlen(word);

  for (; *text != '\0'; text++)
    if (_strnicmp(text, word, length) == 0)
      return (char *) text;
  return NULL;
}

/* ------------------------------------------------------------------------------------------
 * Ctrl-C and the service timer
 * ------------------------------------------------------------------------------------------ */

static void       (*interrupt_handler)() = NULL;
static void       (*alarm_handler)()     = NULL;
static volatile LONG ctrl_c              = 0;
static ULONGLONG     period_ms           = 0;      /* 0 : the timer is stopped */
static ULONGLONG     next_ms             = 0;

static BOOL WINAPI
ConsoleEvent(DWORD event) {
  if (event != CTRL_C_EVENT && event != CTRL_BREAK_EVENT)
    return FALSE;                                  /* the window is closed : the normal end */
  InterlockedExchange(&ctrl_c, 1);
  if (interrupt_handler == NULL)
    return FALSE;
  interrupt_handler();
  return TRUE;
}

int
sigaction(int number, const struct sigaction *action, struct sigaction *old) {
  (void) old;
  if (number == SIGALRM)
    alarm_handler = action->sa_handler;
  else if (number == SIGINT) {
    interrupt_handler = action->sa_handler;
    SetConsoleCtrlHandler(ConsoleEvent, interrupt_handler != NULL);
  } else
    return -1;
  return 0;
}

int
setitimer(int which, const struct itimerval *value, struct itimerval *old) {
  (void) which;
  (void) old;
  period_ms = (ULONGLONG) value->it_interval.tv_sec * 1000 + value->it_interval.tv_usec / 1000;
  next_ms   = GetTickCount64() + period_ms;
  return 0;
}

/* called after each instruction : the clock is only looked at from time to time */
void
WinTimerPoll(void) {
  static unsigned calls = 0;
  ULONGLONG       now;

  if ((++calls & 0xFF) != 0 || period_ms == 0 || alarm_handler == NULL)
    return;
  now = GetTickCount64();
  if (now < next_ms)
    return;
  next_ms = now + period_ms;
  alarm_handler();
}

/* After Ctrl-C the read of the console ends at once, sometimes before the handler has run */
int
WinCtrlCPressed(void) {
  Sleep(50);
  return InterlockedExchange(&ctrl_c, 0) != 0;
}

/* ------------------------------------------------------------------------------------------
 * the clock of the speed limit
 * ------------------------------------------------------------------------------------------ */

void
WinMonotonic(struct timespec *now) {
  static LARGE_INTEGER frequency;
  LARGE_INTEGER        count;

  if (frequency.QuadPart == 0)
    QueryPerformanceFrequency(&frequency);
  QueryPerformanceCounter(&count);
  now->tv_sec  = count.QuadPart / frequency.QuadPart;
  now->tv_nsec = (long) ((count.QuadPart % frequency.QuadPart) * 1000000000LL / frequency.QuadPart);
}

void
WinSleepUntil(const struct timespec *target) {
  struct timespec now;
  long long       left_ns;

  for (;;) {
    WinMonotonic(&now);
    left_ns = (long long) (target->tv_sec - now.tv_sec) * 1000000000LL + (target->tv_nsec - now.tv_nsec);
    if (left_ns <= 0)
      return;
    Sleep((DWORD) ((left_ns + 999999) / 1000000));  /* rounded up : no busy loop */
  }
}

/* ------------------------------------------------------------------------------------------
 * dlopen() and friends over LoadLibrary()
 * ------------------------------------------------------------------------------------------ */

static DWORD dl_error = 0;

/* LoadLibrary() wants a full path with backslashes */
static const char *
WindowsPath(const char *path, char *full, size_t size) {
  DWORD length = GetFullPathNameA(path, (DWORD) size, full, NULL);

  return (length > 0 && length < size) ? full : path;
}

void *
dlopen(const char *path, int flags) {
  char    full[MAX_PATH];
  HMODULE library = NULL;

  if (flags & RTLD_NOLOAD) {
    /* one more reference, as on Linux : the caller does a dlclose() */
    if (!GetModuleHandleExA(0, WindowsPath(path, full, sizeof(full)), &library))
      return NULL;
    return library;
  }
  library = LoadLibraryA(WindowsPath(path, full, sizeof(full)));
  if (library == NULL)
    dl_error = GetLastError();
  return library;
}

void *
dlsym(void *library, const char *name) {
  void *symbol = (void *) GetProcAddress((HMODULE) library, name);

  if (symbol == NULL)
    dl_error = GetLastError();
  return symbol;
}

int
dlclose(void *library) {
  return FreeLibrary((HMODULE) library) ? 0 : -1;
}

char *
dlerror(void) {
  static char text[256];

  if (dl_error == 0)
    return NULL;
  if (FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, dl_error, 0,
                     text, sizeof(text), NULL) == 0)
    snprintf(text, sizeof(text), "Windows error %lu", dl_error);
  dl_error = 0;
  return text;
}

/* ------------------------------------------------------------------------------------------
 * mmap() : em only uses it to read a whole script.  The file is read in memory, with a 0 at
 * the end.
 * ------------------------------------------------------------------------------------------ */

void *
mmap(void *address, size_t length, int protection, int flags, int fd, long offset) {
  char  *memory = calloc(length + 1, 1);
  size_t done   = 0;
  int    count;

  (void) address;
  (void) protection;
  (void) flags;
  if (memory == NULL || _lseek(fd, offset, SEEK_SET) < 0) {
    free(memory);
    return NULL;
  }
  while (done < length && (count = _read(fd, memory + done, (unsigned) (length - done))) > 0)
    done += count;
  return memory;
}

int
munmap(void *memory, size_t length) {
  (void) length;
  free(memory);
  return 0;
}
