
typedef struct s_cmd {
  char *name;
  void (*func)(Machine *, char *, size_t, int *);
} CMD;

extern int start_in_monitor;       // set by em --mon
extern const char *startup_file;   // set by em config file : loaded once before the run
extern int startup_file_go;        // set by em --go : the PC follows startup_file

char *    GetString(char *, size_t, int *, char *);
uint8_t   GetHexa(char *,   size_t, int *, uint16_t *);
uint8_t   GetNumber(char *, size_t, int *, uint16_t *);

void     MonitorQuit();
void     MonitorHelp();
void     MonitorFill(Machine *, uint16_t, uint16_t, uint8_t);
void     MonitorProfile(Machine *, uint16_t);
void     Monitor(Machine *);
uint16_t MonitorLoad(Machine *, const char *, int);
uint16_t MonitorLoadFile(Machine *, const char *);
uint16_t MonitorLoadFileEx(Machine *, const char *, int);
void     MonitorLoadStartupFile(Machine *);
int      S19Load(Machine *, const char *, int *, uint16_t *);
int      IHexLoad(Machine *, const char *, int *, uint16_t *);
void     MonitorSave(Machine *, uint16_t, uint16_t, const char *);
void     MonitorBreakPoint(Machine *, uint16_t);
void     MonitorBreakPointList(Machine *);
void     MonitorMemory(Machine *, uint16_t, uint16_t);
void     MonitorExecute(Machine *, uint16_t);
void     MonitorGO(Machine *, uint16_t);
void     MonitorStart(Machine *);
void     MonitorTrace(Machine *, int);
void     MonitorProfile(Machine *, uint16_t);
void     MonitorDeviceMap(Machine *, uint16_t, uint16_t);
void     MonitorProtect(Machine *, uint8_t);
void     MonitorSetSpeed(Machine *, double);
double   MonitorGetSpeed();


int      MonitorAttach(Machine *, const char *);
int      MonitorChannelPoll(void);
int      MonitorChannelKeep(void);
void     EmReservePort(int);
int      EmNextPort(void);
extern int em_no_machine;                    // em --daemon without machine : only the commands of em work
void     em_switch_machine(const char *);    // command "machine" : em is started again with this machine

void   start_irq_timer();
void   stop_irq_timer();
void   start_service_timer();
void   stop_service_timer();
