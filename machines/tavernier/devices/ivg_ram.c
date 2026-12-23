/*
 * Video RAM of the board IVG09 : 4096 words of 12 bits, 8 bits of data (the ASCII code, or 8 points in
 * graphic mode) and 4 bits of attribute.  The CPU only sees the 8 bits of data, at $1000-$1FFF in the
 * page 0 of the Tavernier.
 *
 * The 4 attribute bits are not in the memory map : they come from the port A of the PIA of the board
 * (PA3..PA0, see ivg_pia) at the moment the byte is written.  The program first puts the attribute in the
 * PIA (TAVBUG : ESC 0 to ESC 7), then writes the characters, and each character keeps the attribute it had.
 *
 * The console (the screen of the board) reads the RAM with
 *
 *    DeviceControl(machine, "ivg_ram", "cell", index)    (attribute << 8) | data of the word 0 to 4095
 *    DeviceControl(machine, "ivg_ram", "count", 0)       number of writes (to see that the screen changed)
 *
 * Usage : device.attach("ivg_ram.so", 0x1000, 0x1FFF, "pia=ivg_pia");
 *         pia=<name> is the name of the PIA device (default ivg_pia).
 *
 * Source : "Carte video IVG09", Ordinateur Individuel n.1685 (Oct. 1982) p.126-127.
 */
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "machine.h"

#define WORDS  4096

        Device       *DeviceInit();
static int            ram_attach  (Machine *, uint32_t, uint32_t, const char *);
static int            ram_detach  (Machine *);
static void           ram_reset   (Machine *);
static uint8_t        ram_read    (Machine *, uint32_t);
static void           ram_write   (Machine *, uint32_t, uint8_t);
static int            ram_control (Machine *, const char *, uint32_t);

Device device = {
  "ivg_ram",
  ram_attach,
  ram_detach,
  ram_reset,
  ram_read,
  ram_write,
  0,
  ram_control
};

static uint8_t  data[WORDS];
static uint8_t  attribute[WORDS];
static char     pia_name[32] = "ivg_pia";
static int      writes;

Device *
DeviceInit() {
  return &device;
}

static int
ram_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  const char *found;
  char        name[32];

  if (param != NULL && (found = strstr(param, "pia=")) != NULL)
    if (sscanf(found + 4, "%31[A-Za-z0-9_]", name) == 1)
      strcpy(pia_name, name);
  return 0;
}

static int
ram_detach(Machine *machine) {
  return 0;
}

/* the RAM keeps its contents at the reset (it is a RAM) */
static void
ram_reset(Machine *machine) {
}

static uint32_t
word_of(Machine *machine, uint32_t addr) {
  return (addr - machine->devicetable[machine->device[addr]].start) % WORDS;
}

static uint8_t
ram_read(Machine *machine, uint32_t addr) {
  return data[word_of(machine, addr)];
}

static void
ram_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint32_t word = word_of(machine, addr);
  int      bits = DeviceControl(machine, pia_name, "attr", 0);

  data[word]      = value;
  attribute[word] = bits < 0 ? 0 : (uint8_t) (bits & 0x0F);
  writes++;
}

static int
ram_control(Machine *machine, const char *command, uint32_t value) {
  if (strcmp(command, "cell") == 0)
    return value < WORDS ? (attribute[value] << 8) | data[value] : -1;
  if (strcmp(command, "count") == 0)
    return writes;
  return -1;
}
