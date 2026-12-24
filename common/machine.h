#include <stddef.h>

typedef struct s_machine Machine; 

typedef struct s_console {
  char  *name;
  int    Lines;
  int    Columns;
  int  (*Init)(void *);
  int  (*Exit)();
  int  (*ClearScreen)();
  int  (*ScrollUp)(int);
  int  (*ScrollDown)(int);
  int  (*CursorOn)();
  int  (*CursorOff)();
  int  (*DrawChar)(unsigned char, int, int);
  int  (*RingBell)();
  int  (*MakeBitmap)(char *, void **, int, int);
  int  (*DestroyBitmap)(void *);
  int  (*Event)();
  int  (*GetKey)(unsigned char, unsigned char *);
  int  (*Put)(unsigned char);
  int  (*KeyCount)();
  int  (*Service)();
  void  *library;         // dlopen handle, set by ConsoleAttach
} Console;

// the options of console.attach(), 0 or NULL = the default of the console.
// The strings belong to the caller : a console copies what it keeps.
typedef struct s_console_options {
  int          columns;
  int          lines;
  const char  *title;      // title of the window
  const char  *cursor;     // "block", "underline", "none" or one character
  const char  *font;       // path of a .fnt file
  const char  *term;       // "tty", "ansi", "tvi950", "vt100"
  double       scale;      // zoom of the font, 1 to 4, may be fractional (1.5) : 0 = not given
  int          scan;       // 0 or 1 : every line of the font is drawn once, 2 : twice (the scan "double")
  const char  *keymap;     // "system" (NULL too) : the layout of the machine, "azerty" : built in table
} ConsoleOptions;

// A serial line of a device (the channel of a serial board) : the console of the machine, a TCP
// connection, a tty, a file ...  The device chooses it with the option attach= and then only
// uses these functions (see channel.c).
typedef struct s_channel Channel;
struct s_channel {
  const char  *name;                                    // the specification, "net:8000" ...
  int        (*Put)   (Channel *, unsigned char);       // sends a character
  int        (*Get)   (Channel *, unsigned char *);     // 1 and the character, or 0 if none waits
  int        (*Count) (Channel *);                      // the characters that wait
  void       (*Close) (Channel *);
  void        *data;                                    // the data of the backend
  Machine     *machine;
  void        *library;                                 // the backend (NULL for console and null)
};

typedef struct s_fontbuilder {
  char   *name;
  int     width;
  int     height;
  int   (*Load)(Console *, const char *);
  void *(*Char)(int, int);
} FontBuilder;

typedef struct s_mmu {
  const char     *name;
  void           *library;
  void           *data;
  int             enabled;
  int           (*attach)  (Machine *);
  int           (*detach)  (Machine *);
  void          (*reset)   (Machine *);
  uint8_t       (*read)    (Machine *, uint16_t);
  void          (*write)   (Machine *, uint16_t, uint8_t);
  uint8_t       (*dump)    (Machine *, uint8_t **);    
} MMU;

typedef struct s_processor {
  const char     *name;
  void           *library;
  int            (*attach)  (Machine *);
  int            (*detach)  (Machine *);
  void           (*reset)   (Machine *);
  void           (*irq)     (Machine *);
  void           (*nmi)     (Machine *);
  void           (*exec)    (Machine *);
  void           (*assm)    (Machine *, uint16_t);
  uint16_t       (*dasm)    (Machine *, uint16_t, uint8_t);
  void           (*regs)    (Machine *);
  uint16_t       (*getreg)  (Machine *, const char *);
  void           (*setreg)  (Machine *, const char *, const uint16_t);
  void           (*listop)  (Machine *);
  void           (*service) (Machine *);
} Processor;

typedef struct s_device {
  const char     *name;
  int           (*attach)  (Machine *, uint32_t, uint32_t, const char *);
  int           (*detach)  (Machine *);
  void          (*reset)   (Machine *);
  uint8_t       (*read)    (Machine *, uint32_t);
  void          (*write)   (Machine *, uint32_t, uint8_t);
  unsigned short len;
  int           (*control) (Machine *, const char *, uint32_t);   /* optional : orders from a linked device */
} Device;

typedef struct {
  const char      *name;
  void           (*reset) (Machine *);
  uint8_t        (*read)  (Machine *, uint32_t);
  void           (*write) (Machine *, uint32_t, uint8_t);
  uint32_t       start;
  uint32_t       stop;
  const char     *param;
  Device         *device;
  void           *library;
  //  void           *data;
} DeviceTable;

struct s_machine {
  Processor     *processor;
  void          *cpu;
  MMU           *mmu;
  int            protected;
  int            break_flag;
  uint16_t       ticks;
  uint64_t       clocks;
  uint8_t        lastdevice;
  uint8_t        pending;
  uint8_t        memory[0x1000000];
  uint8_t        device[0x1000000];
  uint8_t        breakpoints[65536];
  DeviceTable    devicetable[256];
  int16_t        io[256];            /* the device of each I/O port (8080, 8085, Z80), -1 : none */
  long long      opcode_stats[256];
  long long      opcode_count;
  Console       *console;
  int            trace_mode;
  char           target[32];
};

int            DevicesInit(Machine *);
int            DeviceAttach(Machine *, const char *, uint32_t, uint32_t, const char *);
int            DeviceDetach(Machine *, uint8_t);
int            DeviceControl(Machine *, const char *, const char *, uint32_t);
int            DeviceAttachIO(Machine *, const char *, uint32_t, uint32_t, const char *);
Channel       *ChannelOpen(Machine *, const char *);
void           ChannelClose(Channel *);
int            ChannelOption(const char *, const char *, char *, size_t);
uint8_t        IORead(Machine *, uint8_t);
void           IOWrite(Machine *, uint8_t, uint8_t);

int            ProcessorAttach(Machine *, const char *);
int            ProcessorDetach(Machine *);
uint16_t       ProcessorGetReg(Machine *, const char *);
void           ProcessorSetReg(Machine *, const char *, const uint16_t);
void           ProcessorReset(Machine *);
void           ProcessorIRQ(Machine *); 
void           ProcessorNMI(Machine *);
void           ProcessorExec(Machine *);
void           ProcessorASM(Machine *, uint16_t);
uint16_t       ProcessorDASM(Machine *, uint16_t, uint8_t);
void           ProcessorRegs(Machine *);
void           ProcessorListOp(Machine *);
void           ProcessorService(Machine *);

void           ConsoleInit(Machine *);
int            ConsoleAttach(Machine *, const char *, const ConsoleOptions *);
int            ConsoleDetach(Machine *);
int            ConsoleClear(Machine *);

int            MMUAttach(Machine *, const char *);
int            MMUDetach(Machine *);
void           MMUReset(Machine *);
uint8_t        MMURead(Machine *, uint16_t); 
void           MMUWrite(Machine *, uint16_t, uint8_t);
void           MMUProtect(Machine *, uint8_t);
void           MMUEnable(Machine *, uint8_t);
uint8_t        MMUDump(Machine *, uint8_t **);


