/* 88-dcdd.c : the MITS 88-DCDD floppy disk controller (8 inch disks) and 88-MDS (mini disks)
 *
 * Three I/O ports, the usual ones are $08 to $0A (the boot loader and the CP/M of Mike Douglas use them) :
 *
 *   $08  write  drive select  bit 7 = 1 : no drive.  Else bits 3-0 : the drive number
 *        read   status        the flags are active low (0 = true) :
 *                               bit 0  ENWD   the controller wants a byte to write
 *                               bit 1  MOVEOK the head may move (always true)
 *                               bit 2  HEAD   the head is loaded (8 inch) / the motor runs (mini disk)
 *                               bit 3  DSKEN  a drive is selected
 *                               bit 5  INTEN  interrupts (never)
 *                               bit 6  TRACK0 the head is on the track 0
 *                               bit 7  NRDA   a byte of the sector can be read
 *   $09  write  command       bit 0 step in, bit 1 step out, bit 2 load the head (restart the motor
 *                             timer on a mini disk), bit 3 unload the head, bit 4 / bit 5 interrupts
 *                             on / off, bit 6 reduced head current, bit 7 write enable
 *        read   sector position   bit 0 = 0 : a sector starts, bits 5-1 : the number of the sector
 *   $0A  read / write the data of the sector, one byte at a time
 *
 * (The equates of BOOT.ASM and BIOS.ASM of Mike Douglas's CP/M 2.2 for the Altair, and his article
 * "Read Timing / Write Timing for the Altair 8 inch Floppy".)
 *
 * A sector is 137 bytes on the disk : for a CP/M system track 3 bytes of header (the track number with
 * the bit 7 set ...), the 128 bytes of data, the stop byte $FF, the checksum, and four bytes more.  The
 * image of a disk is the sectors one after the other : track 0 sector 0, track 0 sector 1 ...
 *   8 inch    77 tracks of 32 sectors = 337568 bytes (some images have a few bytes more)
 *   mini disk 35 tracks of 16 sectors =  76720 bytes
 * The kind of the disk comes from the size of the image.
 *
 * The disk does not turn : each time the processor looks at the sector position, the next sector of
 * the track comes (so a sector is always found in a short time, and in the order of the disk).  The
 * bytes of a sector are there at once, whatever the speed of the processor, which is why the speed of
 * the 8080 does not matter here.  A write ends when the next sector comes.
 *
 * The parameter is the list of the images of the drives (up to 16, separated by commas, an empty name
 * is an empty drive), looked for in $EMPATH/disks/<target>/ :
 *
 *   device.attach_io("88-dcdd.so", 0x08, 0x0A, "CPM22-56K.dsk,DATA.dsk");
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

#define DRIVE_COUNT      16
#define SECTOR_LENGTH    137          /* bytes of a sector on the disk */

#define FLOPPY_TRACKS    77
#define FLOPPY_SECTORS   32
#define MINI_TRACKS      35
#define MINI_SECTORS     16

/* the ports, as an offset from the first one */
#define PORT_SELECT      0
#define PORT_STATUS      0
#define PORT_COMMAND     1
#define PORT_SECTOR      1
#define PORT_DATA        2

/* the status bits (0 = true) */
#define ST_ENWD          0x01
#define ST_MOVEOK        0x02
#define ST_HEAD          0x04
#define ST_DSKEN         0x08
#define ST_UNUSED        0x10
#define ST_INTEN         0x20
#define ST_TRACK0        0x40
#define ST_NRDA          0x80

/* the command bits */
#define CMD_STEP_IN      0x01
#define CMD_STEP_OUT     0x02
#define CMD_HEAD_LOAD    0x04
#define CMD_HEAD_UNLOAD  0x08
#define CMD_WRITE_ENABLE 0x80

#define SELECT_NONE      0x80

typedef struct {
  int  fd;                /* -1 : no disk */
  int  writable;
  int  tracks;
  int  sectors;           /* by track */
  int  track;             /* where the head is */
  int  head_loaded;
} Drive;

        Device       *DeviceInit();
static int            dcdd_attach (Machine *, uint32_t, uint32_t, const char *);
static int            dcdd_detach (Machine *);
static void           dcdd_reset  (Machine *);
static uint8_t        dcdd_read   (Machine *, uint32_t);
static void           dcdd_write  (Machine *, uint32_t, uint8_t);

static Device device = {
  "88-dcdd",
  dcdd_attach,
  dcdd_detach,
  dcdd_reset,
  dcdd_read,
  dcdd_write,
  3
};

static Drive    drives[DRIVE_COUNT];
static uint32_t base;                      /* the first port of the controller */
static int      selected;                  /* the drive number, -1 : none */
static int      sector_number;             /* the sector under the head */
static int      sector_start;              /* 1 : the next look at the position finds a new sector */
static uint8_t  buffer[SECTOR_LENGTH];     /* the sector under the head */
static int      position;                  /* the next byte of the sector */
static int      writing;                   /* a write command is going on */

Device *
DeviceInit() {
  return &device;
}

static Drive *
current_drive() {
  return (selected >= 0) ? &drives[selected] : NULL;
}

static long
sector_offset(Drive *drive, int track, int sector) {
  return ((long) track * drive->sectors + sector) * SECTOR_LENGTH;
}

static int
load_disk(Drive *drive, const char *target, const char *name) {
  struct stat st;
  char        path[PATH_MAX];

  if (em_disk_path(target, name, path, sizeof path) == NULL) {
    drive->fd = -1;
    return -1;
  }
  drive->fd = open(path, O_RDWR);
  drive->writable = 1;
  if (drive->fd < 0) {
    drive->fd = open(path, O_RDONLY);
    drive->writable = 0;
  }
  if (drive->fd < 0 || fstat(drive->fd, &st) < 0) {
    printf("88-dcdd: cannot open '%s'\n", path);
    drive->fd = -1;
    return -1;
  }
  if (st.st_size >= (off_t) FLOPPY_TRACKS * FLOPPY_SECTORS * SECTOR_LENGTH) {
    drive->tracks  = FLOPPY_TRACKS;
    drive->sectors = FLOPPY_SECTORS;
  } else if (st.st_size >= (off_t) MINI_TRACKS * MINI_SECTORS * SECTOR_LENGTH) {
    drive->tracks  = MINI_TRACKS;
    drive->sectors = MINI_SECTORS;
  } else {
    printf("88-dcdd: '%s' : %ld bytes is not the size of an Altair disk\n", path, (long) st.st_size);
    close(drive->fd);
    drive->fd = -1;
    return -1;
  }
  printf("88-dcdd: '%s' : %s disk, %d tracks of %d sectors%s\n", path,
	 drive->tracks == FLOPPY_TRACKS ? "8 inch" : "mini", drive->tracks, drive->sectors,
	 drive->writable ? "" : ", read only");
  return 0;
}

static int
dcdd_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char  list[1024], *name, *next;
  int   number;

  base = start;
  for (number = 0; number < DRIVE_COUNT; number++) {
    drives[number].fd = -1;
    drives[number].sectors = FLOPPY_SECTORS;
    drives[number].tracks  = FLOPPY_TRACKS;
  }
  if (param == NULL)
    return 0;
  snprintf(list, sizeof list, "%s", param);
  name = list;
  for (number = 0; number < DRIVE_COUNT && name != NULL; number++) {
    next = strchr(name, ',');
    if (next != NULL)
      *next++ = '\0';
    if (*name != '\0')
      load_disk(&drives[number], machine->target, name);
    name = next;
  }
  return 0;
}

static int
dcdd_detach(Machine *machine) {
  int number;

  for (number = 0; number < DRIVE_COUNT; number++) {
    if (drives[number].fd >= 0)
      close(drives[number].fd);
    drives[number].fd = -1;
  }
  return 0;
}

static void
dcdd_reset(Machine *machine) {
  selected      = -1;
  sector_number = 0;
  sector_start  = 1;
  position      = SECTOR_LENGTH;
  writing       = 0;
}

/* The bytes written go to the sector under the head, what the processor did not send is zero. */
static void
end_write() {
  Drive *drive = current_drive();

  if (!writing)
    return;
  writing = 0;
  if (drive == NULL || drive->fd < 0 || !drive->writable)
    return;
  memset(buffer + position, 0, SECTOR_LENGTH - position);
  pwrite(drive->fd, buffer, SECTOR_LENGTH, sector_offset(drive, drive->track, sector_number));
  position = SECTOR_LENGTH;
}

/* A new sector comes under the head : it is read from the image. */
static void
next_sector() {
  Drive *drive = current_drive();

  sector_number = (sector_number + 1) % drive->sectors;
  memset(buffer, 0, sizeof buffer);
  if (drive->fd >= 0)
    pread(drive->fd, buffer, SECTOR_LENGTH, sector_offset(drive, drive->track, sector_number));
  position = 0;
}

static uint8_t
read_status() {
  Drive   *drive = current_drive();
  uint8_t  value = ST_ENWD | ST_MOVEOK | ST_HEAD | ST_DSKEN | ST_UNUSED | ST_INTEN | ST_TRACK0 | ST_NRDA;

  if (drive == NULL)
    return value;
  value &= ~(ST_MOVEOK | ST_DSKEN);
  if (drive->head_loaded)
    value &= ~ST_HEAD;
  if (drive->track == 0)
    value &= ~ST_TRACK0;
  if (writing && position < SECTOR_LENGTH)
    value &= ~ST_ENWD;
  if (!writing && drive->head_loaded && position < SECTOR_LENGTH)
    value &= ~ST_NRDA;
  return value;
}

/* The position of the sector : bit 0 is 0 when a sector starts, bits 5-1 are its number.
 * Every other look finds a new sector. */
static uint8_t
read_sector_position() {
  Drive   *drive = current_drive();
  uint8_t  value;

  if (drive == NULL)
    return 0xFF;
  end_write();
  if (sector_start) {
    next_sector();
    sector_start = 0;
    value = 0xC0 | (sector_number << 1);
  } else {
    sector_start = 1;
    value = 0xC1 | (sector_number << 1);
  }
  return value;
}

static void
command(uint8_t value) {
  Drive *drive = current_drive();

  if (drive == NULL)
    return;
  if ((value & CMD_STEP_IN) && drive->track < drive->tracks - 1)
    drive->track++;
  if ((value & CMD_STEP_OUT) && drive->track > 0)
    drive->track--;
  if (value & CMD_HEAD_LOAD)
    drive->head_loaded = 1;
  if (value & CMD_HEAD_UNLOAD)
    drive->head_loaded = 0;
  if ((value & CMD_WRITE_ENABLE) && drive->head_loaded && !writing) {
    writing  = 1;
    position = 0;
    memset(buffer, 0, sizeof buffer);
  }
}

static uint8_t
dcdd_read(Machine *machine, uint32_t port) {
  Drive *drive = current_drive();

  switch ((port - base) & 0x03) {
  case PORT_STATUS:
    return read_status();
  case PORT_SECTOR:
    return read_sector_position();
  case PORT_DATA:
    if (drive != NULL && !writing && drive->head_loaded && position < SECTOR_LENGTH)
      return buffer[position++];
    return 0;
  }
  return 0xFF;
}

static void
dcdd_write(Machine *machine, uint32_t port, uint8_t value) {
  switch ((port - base) & 0x03) {
  case PORT_SELECT:
    end_write();
    selected = (value & SELECT_NONE) ? -1 : (value & 0x0F);
    sector_start = 1;
    break;
  case PORT_COMMAND:
    command(value);
    break;
  case PORT_DATA:
    if (writing && position < SECTOR_LENGTH)
      buffer[position++] = value;
    break;
  }
}
