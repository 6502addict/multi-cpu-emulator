/* apple1_pia.c : the PIA of the Apple 1 (keyboard and display) as a device of em
 *
 *   $D010  KBD   keyboard data       $D011  KBDCR  keyboard control (bit 7 : a key waits)
 *   $D012  DSP   display data        $D013  DSPCR  display control
 *
 *   device.attach("apple1_pia.so", 0xD010, 0xD013, null);
 *   device.attach("apple1_pia.so", 0xD010, 0xD013, "attach=net:8000");
 *
 * The keyboard and the display are a channel (see channel.c), the console of the machine by default.
 * The parameter is a list of key=value :
 *
 *   attach=<channel>   console, net:8000, net:8000:any:wait, tty:/dev/ttyS3:9600, file:log.txt ...
 *   crlf=0|1           1 : the display sends CR LF for the Apple 1 end of line (CR alone), which a
 *                      terminal program needs; 0 : CR alone.  Default : 1 for a channel, 0 for the console
 *
 * The Apple 1 keyboard is upper case only and the bit 7 is always 1 (Woz monitor compares with
 * $8D for CR and $DF for "_").  A terminal sends BS or DEL to erase, which is the "_" of the Apple 1.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <dlfcn.h>
#include <ctype.h>
#include <string.h>

#include "machine.h"

#define PIA_PORTA  0
#define PIA_DDRA   0
#define PIA_CRA    1
#define PIA_PORTB  2
#define PIA_DDRB   2
#define PIA_CRB    3

        Device       *DeviceInit();
static int            apple1_pia_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            apple1_pia_detach  (Machine *);
static void           apple1_pia_reset   (Machine *);
static unsigned char  apple1_pia_read    (Machine *, uint32_t);
static void           apple1_pia_write   (Machine *, uint32_t, uint8_t);

static Channel      *line  = NULL;     // the keyboard and the display
static int           crlf  = 0;        // the display sends CR LF
static int           is_console = 1;   // the line is the console of the machine
static unsigned char PORTA  = 0x00;  
static unsigned char CRA    = 0x00;
static unsigned char DDRA   = 0x00;
static unsigned char PORTB  = 0x00;
static unsigned char CRB    = 0x00;
static unsigned char DDRB   = 0x00;

Device device = {
  "pia1",
  apple1_pia_attach,
  apple1_pia_detach,
  apple1_pia_reset,
  apple1_pia_read,   
  apple1_pia_write,
  4
};

Device *
DeviceInit() {
  return &device;
}

static int 
apple1_pia_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char spec[256];
  char value[16];

  if (!ChannelOption(param, "attach", spec, sizeof(spec)))
    snprintf(spec, sizeof(spec), "console");
  line = ChannelOpen(machine, spec);
  if (line == NULL)
    return -1;
  is_console = (strcmp(spec, "console") == 0 || strcmp(spec, "std_console") == 0);
  crlf = !is_console;
  if (ChannelOption(param, "crlf", value, sizeof(value)))
    crlf = (atoi(value) != 0);
  return 0;
}

static int
apple1_pia_detach(Machine *machine) {
  ChannelClose(line);
  line = NULL;
  return 0;
}

static void
apple1_pia_reset(Machine *machine) {
  CRA = 0;
  CRB = 0;
}

static uint8_t 
apple1_pia_read(Machine *machine, uint32_t addr) {
  unsigned short index;
  unsigned short base;

  base = machine->devicetable[machine->device[addr]].start;
  index = (addr - base) & 0x03;
  switch(index) {
  case PIA_PORTA:   /* 00 KBD*/
    if ((CRA & 0x04) == 0) {
      return DDRA;
    } else {
      unsigned char c = 0;
      CRA &= ~0x80;
      line->Get(line, &c);
      // the Apple 1 keyboard is upper case only and bit 7 is always 1 (the Woz monitor
      // compares with $8D for CR, $DF for "_"): the consoles send plain ASCII
      c &= 0x7f;
      // a terminal erases with BS or DEL, the Apple 1 with "_"
      if (!is_console && (c == 0x08 || c == 0x7f))
        c = '_';
      PORTA = toupper(c) | 0x80;
      return PORTA;
    }
    break;

  case PIA_CRA:     /* 01 */
    if (line->Count(line) > 0)
      CRA |= 0x80;
    return CRA;
    break;

  case PIA_PORTB:   /* 02 DSP */
    if ((CRB & 0x04) == 0) {
      return DDRB;
    } else {
      PORTB = 0x00; // dsp ever ready
      return PORTB; // dsp always ready
    }
    break;

  case PIA_CRB:    /* 03 */
    return CRB;

  default:
    abort();
  }
}

static void
apple1_pia_write(Machine *machine, uint32_t addr, uint8_t value) {
  unsigned short index;
  unsigned short base;

  base = machine->devicetable[machine->device[addr]].start;
  index = (addr - base) & 0x03;
  switch(index) {
  case PIA_PORTA:   // KBD
    if ((CRA & 0x04) == 0x00) {
      DDRA = value;
    } else {
      PORTA = value;
    }
    break;

  case PIA_CRA:     // 01 
    CRA = value;  
    break;

  case PIA_PORTB:   /* 02 */
    if ((CRB & 0x04) == 0x00) {
      DDRB = value;
    } else {
      PORTB = value;  
      line->Put(line, PORTB & 0x7f);
      if (crlf && (PORTB & 0x7f) == 0x0d)
        line->Put(line, 0x0a);
    }
    break;

  case PIA_CRB:    /* 03 */
    CRB = value;  
    break;
  }
}
