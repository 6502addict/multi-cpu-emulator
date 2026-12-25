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
  if (getenv("EM_SUPERVISED") != NULL) {   /* child of the service : the log is written at once */
    setvbuf(stdout, NULL, _IONBF, 0);
    setvbuf(stderr, NULL, _IONBF, 0);
  }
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

/* ------------------------------------------------------------------------------------------
 * em as a Windows service (the "daemon" of Windows)
 *
 *   em --install-service [config]   (as administrator) creates the service "em"
 *   em --remove-service             (as administrator) stops and removes it
 *   sc start em   /  sc stop em     starts and stops it
 *
 * The service manager runs "em.exe --service -net [config]".  This process is only the father : it
 * starts em again as a child, "em.exe -net [config]", and waits.  Windows has no exec that keeps the
 * process, so the command "machine" of the monitor writes what was typed in em-machine.txt and ends
 * the child with the code EM_RESTART : the father starts a new child for this machine.
 *
 * A service has no window : the monitor is on the port 8000 and the serial line on the port 8001,
 * for this computer only (the monitor has no password and a service has all the rights).  What em
 * prints is in em-service.log, in the folder of em.exe.
 * ------------------------------------------------------------------------------------------ */

#define SERVICE_NAME "em"
#define EM_RESTART   42
#define COMMAND_MAX  2048

static SERVICE_STATUS_HANDLE service_handle;
static SERVICE_STATUS        service_status;
static HANDLE                service_stop;       /* set by "sc stop" */
static int                   service_argc;
static char                **service_argv;

static void
ServiceState(DWORD state) {
  service_status.dwServiceType      = SERVICE_WIN32_OWN_PROCESS;
  service_status.dwCurrentState     = state;
  service_status.dwControlsAccepted = (state == SERVICE_RUNNING) ? SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN : 0;
  SetServiceStatus(service_handle, &service_status);
}

static void WINAPI
ServiceControl(DWORD control) {
  if (control == SERVICE_CONTROL_STOP || control == SERVICE_CONTROL_SHUTDOWN) {
    ServiceState(SERVICE_STOP_PENDING);
    SetEvent(service_stop);
  } else
    SetServiceStatus(service_handle, &service_status);
}

/* "em.exe" -net option ... : returns 0 when it does not fit */
static int
BuildCommand(char *command, size_t size, const char *program, const char *mode, int argc, char **argv) {
  size_t used = (size_t) snprintf(command, size, "\"%s\" %s", program, mode);
  int    i;

  for (i = 0; i < argc && used < size; i++)
    used += (size_t) snprintf(command + used, size - used, " \"%s\"", argv[i]);
  return used < size;
}

/* the line of the command "machine", written by the child : returns 0 if there is none */
static int
ReadRequest(const char *path, char *line, int size) {
  FILE *file = fopen(path, "r");
  int   found;

  if (file == NULL)
    return 0;
  found = fgets(line, size, file) != NULL;
  fclose(file);
  DeleteFileA(path);
  if (found)
    line[strcspn(line, "\r\n")] = '\0';
  return found;
}

/* starts the child and waits : returns its exit code, or -1 when the service must stop */
static int
RunChild(char *command, HANDLE job, HANDLE input, HANDLE log) {
  STARTUPINFOA        startup;
  PROCESS_INFORMATION child;
  HANDLE              waited[2];
  DWORD               code = 1;
  int                 stopped;

  memset(&startup, 0, sizeof(startup));
  startup.cb         = sizeof(startup);
  startup.dwFlags    = STARTF_USESTDHANDLES;
  startup.hStdInput  = input;
  startup.hStdOutput = log;
  startup.hStdError  = log;
  if (!CreateProcessA(NULL, command, NULL, NULL, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                      NULL, NULL, &startup, &child))
    return 1;
  AssignProcessToJobObject(job, child.hProcess);     /* the child does not survive its father */
  ResumeThread(child.hThread);
  waited[0] = service_stop;
  waited[1] = child.hProcess;
  stopped = WaitForMultipleObjects(2, waited, FALSE, INFINITE) == WAIT_OBJECT_0;
  if (stopped) {
    TerminateProcess(child.hProcess, 0);             /* em writes the disks at once : nothing is left to save */
    WaitForSingleObject(child.hProcess, 5000);
  } else
    GetExitCodeProcess(child.hProcess, &code);
  CloseHandle(child.hThread);
  CloseHandle(child.hProcess);
  return stopped ? -1 : (int) code;
}

static int
Supervise(void) {
  char                                 program[MAX_PATH], request[MAX_PATH];
  char                                 command[COMMAND_MAX], line[1024];
  char                                *slash;
  SECURITY_ATTRIBUTES                  inherit = { sizeof(SECURITY_ATTRIBUTES), NULL, TRUE };
  JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit;
  HANDLE                               job, input, log;
  int                                  code;

  /* a service starts in the folder of Windows : go to the folder of em.exe */
  if (GetModuleFileNameA(NULL, program, sizeof(program)) == 0 || (slash = strrchr(program, '\\')) == NULL)
    return 1;
  snprintf(request, sizeof(request), "%.*s\\em-machine.txt", (int) (slash - program), program);
  *slash = '\0';
  SetCurrentDirectoryA(program);
  *slash = '\\';
  input = CreateFileA("NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING, 0, NULL);
  log   = CreateFileA("em-service.log", GENERIC_WRITE, FILE_SHARE_READ, &inherit, CREATE_ALWAYS, 0, NULL);
  job   = CreateJobObjectA(NULL, NULL);
  memset(&limit, 0, sizeof(limit));
  limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
  SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limit, sizeof(limit));
  _putenv_s("EM_LOCAL_ONLY", "1");                   /* channels/net.c : this computer only */
  _putenv_s("EM_SUPERVISED", request);               /* em.c : the command "machine" */
  DeleteFileA(request);
  /* argv : em.exe --service -net [option ...] [config] */
  if (!BuildCommand(command, sizeof(command), program, "", service_argc - 2, service_argv + 2))
    return 1;
  while ((code = RunChild(command, job, input, log)) == EM_RESTART && ReadRequest(request, line, sizeof(line))) {
    if ((size_t) snprintf(command, sizeof(command), "\"%s\" -net %s", program, line) >= sizeof(command))
      return 1;
  }
  return (code < 0) ? 0 : code;
}

static void WINAPI
ServiceStart(DWORD argc, LPSTR *argv) {
  (void) argc;
  (void) argv;
  service_handle = RegisterServiceCtrlHandlerA(SERVICE_NAME, ServiceControl);
  if (service_handle == 0)
    return;
  service_stop = CreateEventA(NULL, TRUE, FALSE, NULL);
  ServiceState(SERVICE_RUNNING);
  service_status.dwWin32ExitCode = (Supervise() == 0) ? NO_ERROR : ERROR_PROCESS_ABORTED;
  ServiceState(SERVICE_STOPPED);
}

/* the command "machine" in the child of the service : does not return when em has a father */
void
WinRestart(const char *line) {
  const char *request = getenv("EM_SUPERVISED");
  FILE       *file;

  if (request == NULL || (file = fopen(request, "w")) == NULL)
    return;
  while (*line == ' ' || *line == '\t')
    line++;
  fprintf(file, "%s\n", line);
  fclose(file);
  Sleep(200);                                        /* the last message of the monitor leaves */
  exit(EM_RESTART);
}

static void
ServiceError(const char *what) {
  DWORD error = GetLastError();

  fprintf(stderr, "em: %s (Windows error %lu)\n", what, error);
  if (error == ERROR_ACCESS_DENIED)
    fprintf(stderr, "em: open the command prompt with \"Run as administrator\"\n");
}

/* "em.exe" --service -net option ... config */
static int
ServiceInstall(int argc, char **argv) {
  SC_HANDLE manager, service;
  char      program[MAX_PATH];
  char      command[COMMAND_MAX];

  if (GetModuleFileNameA(NULL, program, sizeof(program)) == 0)
    return 1;
  if (!BuildCommand(command, sizeof(command), program, "--service -net", argc - 2, argv + 2)) {
    fprintf(stderr, "em: the command line of the service is too long\n");
    return 1;
  }
  if ((manager = OpenSCManagerA(NULL, NULL, SC_MANAGER_CREATE_SERVICE)) == NULL) {
    ServiceError("cannot open the service manager");
    return 1;
  }
  service = CreateServiceA(manager, SERVICE_NAME, "em multi-processor emulator", SERVICE_ALL_ACCESS,
                           SERVICE_WIN32_OWN_PROCESS, SERVICE_DEMAND_START, SERVICE_ERROR_NORMAL,
                           command, NULL, NULL, NULL, NULL, NULL);
  if (service == NULL) {
    ServiceError("cannot create the service (remove the old one with --remove-service)");
    CloseServiceHandle(manager);
    return 1;
  }
  fprintf(stdout, "service \"em\" installed : %s\n"
                  "  sc start em              starts it, then telnet to localhost 8000 (monitor) and 8001\n"
                  "  sc stop em               stops it\n"
                  "  sc config em start= auto starts it with Windows\n", command);
  CloseServiceHandle(service);
  CloseServiceHandle(manager);
  return 0;
}

static int
ServiceRemove(void) {
  SC_HANDLE      manager, service;
  SERVICE_STATUS status;
  int            result = 1;

  if ((manager = OpenSCManagerA(NULL, NULL, SC_MANAGER_CONNECT)) == NULL) {
    ServiceError("cannot open the service manager");
    return 1;
  }
  if ((service = OpenServiceA(manager, SERVICE_NAME, SERVICE_STOP | DELETE)) == NULL)
    ServiceError("cannot open the service \"em\"");
  else {
    ControlService(service, SERVICE_CONTROL_STOP, &status);     /* fails when it is not running */
    if (DeleteService(service)) {
      fprintf(stdout, "service \"em\" removed\n");
      result = 0;
    } else
      ServiceError("cannot remove the service");
    CloseServiceHandle(service);
  }
  CloseServiceHandle(manager);
  return result;
}

int
WinService(int argc, char **argv) {
  static char          name[] = SERVICE_NAME;
  SERVICE_TABLE_ENTRYA table[] = { { name, ServiceStart }, { NULL, NULL } };

  if (argc < 2)
    return -1;
  if (strcmp(argv[1], "--install-service") == 0)
    return ServiceInstall(argc, argv);
  if (strcmp(argv[1], "--remove-service") == 0)
    return ServiceRemove();
  if (strcmp(argv[1], "--service") != 0)
    return -1;
  /* run by the service manager */
  service_argc = argc;
  service_argv = argv;
  if (!StartServiceCtrlDispatcherA(table)) {
    ServiceError("--service is for the service manager, use --install-service");
    return 1;
  }
  return 0;
}
