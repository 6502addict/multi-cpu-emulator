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
#include <limits.h>

#include "console.h"
#include "machine.h"
#include "js/js.h"
#include "processors/6502/6502.h"
#include "sysdep.h"
#include "monitor.h"
#include "empath.h"

#define MAX_OPTIONS 32
#define EM_VERSION "1.2"

//int break_flag = 0;
Machine machine;

void handle_reset() {
  ProcessorReset(&machine);
}

void handle_load(const char *path) {
  MonitorLoadFile(&machine, path);
}

void
start_service_timer() {
  struct itimerval timer;
  
  bzero(&timer, sizeof(timer));
  timer.it_value.tv_sec = 0;  
  timer.it_value.tv_usec = 1000000/50;
  timer.it_interval.tv_sec = 0;  
  timer.it_interval.tv_usec = 1000000/50;
  setitimer(ITIMER_REAL, &timer, NULL);
}

void
stop_service_timer() {
  struct itimerval timer;
  
  bzero(&timer, sizeof(timer));
  setitimer(ITIMER_REAL, &timer, NULL);
}

//void service_timer_device() {
//  service(&machine);
//}


void
start_irq_timer() {
  //  struct itimerval timer;
  //
  //  bzero(&timer, sizeof(timer));
  //  timer.it_value.tv_sec = 0;  
  //  timer.it_value.tv_usec = 1000000/50;
  //  timer.it_interval.tv_sec = 0;  
  //  timer.it_interval.tv_usec = 1000000/50;
  //  setitimer(ITIMER_REAL, &timer, NULL);
}

void
stop_irq_timer() {
  //  struct itimerval timer;
  //
  //  bzero(&timer, sizeof(timer));
  //  setitimer(ITIMER_REAL, &timer, NULL);
}

void 
sigint_device() {
  //  stop_irq_timer();
  stop_service_timer();
  //  break_flag = 1;
  machine.break_flag = 1;
}

void timer_device() {
  //  irq(&machine);
  ProcessorService(&machine);
  if (MonitorChannelPoll())          // Ctrl-C typed on the channel of the monitor
    sigint_device();
}

void power_up(Machine *machine) {
  bzero(machine, sizeof(Machine));
  // no console until the script attaches one: console.attach("consoles/xxx.so")
  ConsoleInit(machine);
}


// ---------------------------------------------------------------------------------------------
// The mode of em : the options that choose where the monitor is (-net, -monitor, --daemon) are
// kept, so that the command "machine" starts the next machine in the same mode.
// ---------------------------------------------------------------------------------------------
#define MAX_MODE_ARGS 16
static char *mode_args[MAX_MODE_ARGS];
static int   mode_count = 0;
static char *program    = NULL;               // argv[0]
int          em_no_machine = 0;

static void
KeepModeArgs(char **argv, int first, int last) {
  int i;

  for (i = first; i <= last && mode_count < MAX_MODE_ARGS; i++)
    mode_args[mode_count++] = argv[i];
}

static int
IsNumber(const char *text) {
  if (*text == '\0')
    return 0;
  for (; *text != '\0'; text++)
    if (*text < '0' || *text > '9')
      return 0;
  return 1;
}

// Where the monitor goes, from the options : -net and --daemon give the port 8000, -monitor too,
// -D monitor=8002 or -D monitor=net:8002:any or -D monitor=tty:... are the other choices.
// Returns NULL when the monitor stays on the terminal.
static const char *
MonitorSpec(int count, const char **keys, const char **values, int daemon, char *buffer, size_t size) {
  int         i;
  const char *spec = NULL;

  for (i = 0; i < count; i++) {
    if (strcmp(keys[i], "monitor") == 0) {
      if (values[i] == NULL)
        spec = "net:8000:any";
      else if (strcmp(values[i], "0") == 0 || strcasecmp(values[i], "off") == 0 || strcasecmp(values[i], "no") == 0)
        return NULL;
      else if (IsNumber(values[i])) {
        snprintf(buffer, size, "net:%s:any", values[i]);
        spec = buffer;
      } else
        spec = values[i];
    } else if (strcmp(keys[i], "net") == 0 && spec == NULL)
      spec = "net:8000:any";
  }
  if (spec == NULL && daemon)
    spec = "net:8000:any";
  if (spec != NULL && strncmp(spec, "net:", 4) == 0)
    EmReservePort(atoi(spec + 4));          // net:8000:any (a host name gives 0 : nothing is reserved)
  return spec;
}

// Command "machine [-name] [-D name=value] config" of the monitor : em is started again (exec, same
// process number) with the options of the mode and the ones that were typed.  The listening socket and
// the connection of the monitor stay open and the new em goes on with them : the session is not cut.
void
em_switch_machine(const char *line) {
  char *text, *token, *save;
  char *args[MAX_OPTIONS + 4];
  char *config_name = NULL;
  char  config[PATH_MAX];
  char *argv_new[MAX_MODE_ARGS + MAX_OPTIONS + 4];
  int   count = 0, i, n = 0;

  text = strdup(line);
  for (token = strtok_r(text, " \t\r\n", &save); token != NULL && count < MAX_OPTIONS; token = strtok_r(NULL, " \t\r\n", &save))
    args[count++] = token;
  // the configuration is the first word that is not an option (-D is followed by its value)
  for (i = 0; i < count; i++) {
    if (strcmp(args[i], "-D") == 0)
      i++;
    else if (args[i][0] != '-') {
      config_name = args[i];
      break;
    }
  }
  if (config_name == NULL) {
    printf("usage: MACHINE [-name] [-D name=value] config   (LIST shows the configurations)\n");
    free(text);
    return;
  }
  if (em_config_path(config_name, config, sizeof(config)) == NULL || access(config, R_OK) != 0) {
    printf("machine: no configuration '%s' (LIST shows them)\n", config_name);
    free(text);
    return;
  }
  argv_new[n++] = program;
  for (i = 0; i < mode_count; i++)
    argv_new[n++] = mode_args[i];
  for (i = 0; i < count && n < MAX_MODE_ARGS + MAX_OPTIONS + 3; i++)
    argv_new[n++] = args[i];
  argv_new[n] = NULL;
#ifdef _WIN32
  if (getenv("EM_SUPERVISED") != NULL) {
    printf("machine: starting %s ... connect again to the monitor\r\n", config_name);
    WinRestart(line);
  }
  printf("machine: only in the service on Windows, leave em (X) and start em %s\n", config_name);
#else
  stop_service_timer();
  printf("machine: starting %s ...\n", config_name);
  fflush(stdout);
  MonitorChannelKeep();
  execv("/proc/self/exe", argv_new);
  printf("machine: cannot start em again: %s\n", strerror(errno));
#endif
  free(text);
}

// em --daemon : em goes in the background, the monitor is on the port 8000 (telnet).  Its output
// goes nowhere, the monitor is the way to talk to it.
#ifdef _WIN32
static void
Daemonize(void) {
  fprintf(stderr, "em: --daemon is not available on Windows\n");
  exit(1);
}
#else
static void
Daemonize(void) {
  pid_t pid;
  int   null_fd;

  if (getenv("EM_DAEMONIZED") != NULL)           // already done : em was started again by "machine"
    return;
  fflush(stdout);
  pid = fork();
  if (pid < 0) {
    perror("em: fork");
    exit(1);
  }
  if (pid > 0) {
    printf("em: daemon started (pid %d), telnet to the port 8000\n", (int) pid);
    exit(0);
  }
  setsid();
  setenv("EM_DAEMONIZED", "1", 1);
  null_fd = open("/dev/null", O_RDWR);
  if (null_fd >= 0) {
    dup2(null_fd, 0);
    dup2(null_fd, 1);
    dup2(null_fd, 2);
    if (null_fd > 2)
      close(null_fd);
  }
}
#endif

static void
usage() {
  fprintf(stderr, "usage: em [--mon] [--go] [--daemon] [-option] [-D name=value] machine/config [file.bin|file.hex|file.s19]\n");
  fprintf(stderr, "       em --daemon                 em in the background, the monitor is on the port 8000 (telnet)\n");
  fprintf(stderr, "       em [--list] [machine]       list the configurations\n");
  fprintf(stderr, "  machine/config  $EMPATH/machines/machine/config/config.js (EMPATH is %s)\n", em_root());
  fprintf(stderr, "                  or the file itself if it is a path (./x.js, /abs/x.js)\n");
  fprintf(stderr, "  file            loaded before the run; with --go the PC is set from the file\n");
  fprintf(stderr, "  -name           the script sees options.name == true   (em -net altair/dcdd)\n");
  fprintf(stderr, "  -D name=value   the script sees options.name == \"value\" (on/off, yes/no give true/false)\n");
}

// em without argument, or em --list [machine] : the configurations that can be run
static int
list_configs(const char *machine) {
  int count;

  if (machine == NULL)
    printf("The configurations in %s/machines (em machine/config) :\n\n", em_root());
  else
    printf("The configurations of %s (em %s/config) :\n\n", machine, machine);
  count = em_list_configs(stdout, machine);
  if (count == 0)
    printf("  none\n");
  printf("\n");
  return (count > 0) ? 0 : 1;
}

#ifdef _WIN32
// before the service is installed : the machine must exist, else the service would not start
static int
CheckConfig(int argc, char **argv) {
  char config[PATH_MAX];
  int  i;

  for (i = 2; i < argc; i++) {
    if (strcmp(argv[i], "-D") == 0)
      i++;
    else if (argv[i][0] != '-') {
      if (em_config_path(argv[i], config, sizeof(config)) != NULL && access(config, R_OK) == 0)
        return 1;
      fprintf(stderr, "em: no configuration '%s'\n", argv[i]);
      return 0;
    }
  }
  return 1;                       // no machine : the command "machine" of the monitor chooses one
}
#endif

int
main(int argc, char **argv) {
  duk_context *ctx;
  char config[PATH_MAX];
  //  int fd;
  //  int i;
  int arg = 1;
  int list = 0;
  int daemon = 0;
#ifdef _WIN32
  int service;

  if (argc > 1 && strcmp(argv[1], "--install-service") == 0 && !CheckConfig(argc, argv))
    return 1;
  if ((service = WinService(argc, argv)) >= 0)
    return service;
#endif
  char monitor_buffer[64];
  const char *monitor_spec;
  char *option_text[MAX_OPTIONS];                 // the options for the script
  const char *option_key[MAX_OPTIONS];
  const char *option_value[MAX_OPTIONS];
  int option_count = 0;
  struct sigaction timer_sa, sigint_sa;

  program = argv[0];
  bzero(&timer_sa, sizeof(timer_sa));
  bzero(&sigint_sa, sizeof(sigint_sa));
  sigint_sa.sa_handler = &sigint_device;
  sigaction(SIGINT, &sigint_sa, NULL);
  timer_sa.sa_handler = &timer_device;
  sigaction(SIGALRM, &timer_sa, NULL);
  printf("em %s - multi-processor machine emulator\n", EM_VERSION);
  printf("(C) Didier Derny Lapierre 2021-2026 - Didier@aida.org\n");
  printf("\n");
  // em [--mon] [--go] [-option] [-D name=value] config [file]
  //   --mon, --go, --list (-m, -g, -l) are for em itself, any other -name or --name[=value] and
  //   -D name[=value] are given to the script in the object "options" (see JSSetOptions)
  while (arg < argc && argv[arg][0] == '-' && argv[arg][1] != '\0') {
    const char *text = argv[arg];
    char       *equal;
    int         first_arg = arg;

    if (strcmp(text, "--") == 0) {
      arg++;
      break;
    }
    if (strcmp(text, "-m") == 0 || strcmp(text, "--mon") == 0)
      start_in_monitor = 1;
    else if (strcmp(text, "-g") == 0 || strcmp(text, "--go") == 0)
      startup_file_go = 1;
    else if (strcmp(text, "-l") == 0 || strcmp(text, "--list") == 0)
      list = 1;
    else if (strcmp(text, "--daemon") == 0) {
      daemon = 1;
      KeepModeArgs(argv, arg, arg);
    }
    else {
      if (strncmp(text, "-D", 2) == 0) {              // -D name=value  or  -Dname=value
        if (text[2] != '\0')
          text += 2;
        else if (arg + 1 < argc)
          text = argv[++arg];
        else {
          usage();
          return 1;
        }
      } else
        text += (text[1] == '-') ? 2 : 1;              // -name  or  --name[=value]
      if (option_count >= MAX_OPTIONS || *text == '\0') {
        usage();
        return 1;
      }
      option_text[option_count] = strdup(text);
      if ((equal = strchr(option_text[option_count], '=')) != NULL) {
        *equal = '\0';
        option_value[option_count] = equal + 1;
      } else
        option_value[option_count] = NULL;
      option_key[option_count] = option_text[option_count];
      if (strcmp(option_key[option_count], "net") == 0 || strcmp(option_key[option_count], "monitor") == 0)
        KeepModeArgs(argv, first_arg, arg);
      option_count++;
    }
    arg++;
  }
  // no argument, or --list [machine]: the list of the configurations
#ifdef _WIN32
  if (getenv("EM_SUPERVISED") != NULL && !list && arg >= argc)
    daemon = 2;                   // child of the service without machine : as --daemon
#endif
  if (!daemon && (list || arg >= argc))
    return list_configs((arg < argc) ? argv[arg] : NULL);
  if (daemon == 1) {
    Daemonize();
    if (option_count < MAX_OPTIONS) {              // the configurations see -net
      option_key[option_count]   = "net";
      option_value[option_count] = NULL;
      option_count++;
    }
  }
  if (argc - arg > 2) {
    usage();
    return 1;
  }
  if (arg < argc && (em_config_path(argv[arg], config, sizeof(config)) == NULL))
    return 1;
  if (arg < argc && access(config, R_OK) != 0) {
    fprintf(stderr, "em: cannot read the configuration '%s'\n", config);
    return 1;
  }
  if (arg + 1 < argc)
    startup_file = argv[arg + 1];
  power_up(&machine);
  DevicesInit(&machine);
  // the monitor first : it is on its channel (telnet) before the machine is built
  monitor_spec = MonitorSpec(option_count, option_key, option_value, daemon, monitor_buffer, sizeof(monitor_buffer));
  if (monitor_spec != NULL && MonitorAttach(&machine, monitor_spec) != 0)
    return 1;
  if (arg >= argc) {                               // em --daemon : no machine yet, the monitor chooses one
    em_no_machine = 1;
    Monitor(&machine);
    return 0;
  }
  ctx = JSAlloc(&machine);
  JSSetOptions(ctx, option_count, option_key, option_value);
  if (JSLoadFile(ctx, config) != 0 && monitor_spec != NULL) {
    // the script of the machine has an error : the monitor session stays, MACHINE chooses another one
    printf("\r\nthe configuration '%s' failed\r\n", config);
    em_no_machine = 1;
    Monitor(&machine);
  }
  JSFree(ctx);
  bzero(&sigint_sa, sizeof(sigint_sa));
  sigint_sa.sa_handler = NULL;
  sigaction(SIGINT, &sigint_sa, NULL);
  return 0;
}

