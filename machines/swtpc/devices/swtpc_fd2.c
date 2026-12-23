/* swtpc_fd2.c : the SWTPC floppy controller (WD1771 family) with disk images
 *
 * The registers, as the FLEX disk drivers of the SWTPC use them (6800 : $8014,
 * 6809 : $E014) :
 *
 *     +0   write : drive select  bits 1-0 = drive, bit 6 = side
 *          read  : bit 7 = DRQ, bit 6 = INTRQ
 *     +4   write : command       read : status
 *     +5   track                 +6   sector                +7   data
 *
 * Attach it on 8 addresses, the parameter is the list of the images of the drives
 * (up to 4, separated by commas, an empty name is an empty drive) :
 *
 *     device.attach("devices/swtpc_fd2.so", 0xE014, 0xE01B, "disks/FLEX291.IMA,disks/DATA.IMA");
 *
 * An IMA file is a raw dump in the order of FLEX : the cylinder 0, then the cylinder 1 ...
 * and in a cylinder the sectors of the side 0, then the sectors of the side 1.  The
 * cylinder 0 is single density (10 sectors by side) on the double density disks.
 * The geometry comes from the size of the file.  The file does not tell how the sectors
 * are numbered : FLEX numbers them from 1, the SWTPC FDOS from 0.  The default is 1, a name
 * followed by ":0" is a disk numbered from 0 ("disks/FDOS.DSK:0").
 *
 * The transfers are instantaneous : the data request (DRQ) is there as soon as the
 * command is given, and again after each byte.  Not done yet : write track (format),
 * read track.  A disk that cannot be written to is read only (status bit 6).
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

#define DRIVE_COUNT   4
#define SECTOR_SIZE   256          /* the biggest sector, the one of FLEX */

/* A byte not taken by the processor after so many clocks is lost : the command ends with the
 * lost data error, as the controller does (a byte lasts 32 us at double density).  The
 * loaders of FLEX read only a part of a sector and rely on that. */
#define LOST_DATA_CLOCKS  500

/* The index hole of a disk that turns at 300 rpm (a mini floppy) goes by every 200 ms, that is
 * 200000 clocks at 1 MHz.  After a type I command the controller shows it in the bit 1 of the
 * status.  FDOS looks at that bit after a restore to know that the disk turns : with a bit that
 * never changes it stops with NOT READY. */
#define INDEX_PERIOD_CLOCKS  200000
#define INDEX_WIDTH_CLOCKS     4000

/* the registers, as an offset from the start of the device */
#define REG_DRIVE     0
#define REG_COMMAND   4
#define REG_STATUS    4
#define REG_TRACK     5
#define REG_SECTOR    6
#define REG_DATA      7

/* the status bits */
#define ST_NOT_READY      0x80
#define ST_WRITE_PROTECT  0x40
#define ST_HEAD_LOADED    0x20     /* type I */
#define ST_RECORD_TYPE    0x20     /* type II */
#define ST_SEEK_ERROR     0x10     /* type I */
#define ST_NOT_FOUND      0x10     /* type II */
#define ST_CRC_ERROR      0x08
#define ST_TRACK_ZERO     0x04     /* type I */
#define ST_LOST_DATA      0x04     /* type II */
#define ST_INDEX          0x02     /* type I */
#define ST_DRQ            0x02     /* type II */
#define ST_BUSY           0x01

/* the bits of the register read at +0 */
#define LINE_DRQ          0x80
#define LINE_INTRQ        0x40

typedef struct {
  int       fd;                    /* -1 : no disk */
  int       writable;
  int       sides;
  int       cylinders;
  int       sectors_cylinder_0;    /* both sides */
  int       sectors_cylinder;      /* both sides */
  int       cylinder;              /* where the head is */
  int       sector_size;           /* 256 (FLEX, FDOS) or 128 (DOS-68) */
  int       first_sector;          /* the number of the first sector of a cylinder : 1 (FLEX) or 0 (FDOS) */
  int       first_sector_0;        /* the same for the cylinder 0 : 0 on a CP/68 disk, whose other cylinders start at 1 */
} Drive;

/* the size of the file : sides, cylinders, sectors by cylinder, sectors on the cylinder 0, bytes by sector */
static const struct { int size, sides, cylinders, sectors, sectors_0, bytes; } formats[] = {
  {  80640, 1, 35, 18, 18, 128 },   /* DOS-68 (Smoke Signal) : 18 sectors of 128 bytes on every cylinder */
  { 161280, 2, 35, 36, 36, 128 },   /* the same on two sides */
  {  89600, 1, 35, 10, 10, 256 }, { 179200, 2, 35, 20, 20, 256 }, { 159232, 1, 35, 18, 10, 256 }, { 318464, 2, 35, 36, 20, 256 },
  { 102400, 1, 40, 10, 10, 256 }, { 204800, 2, 40, 20, 20, 256 }, { 182272, 1, 40, 18, 10, 256 }, { 364544, 2, 40, 36, 20, 256 },
  { 204800, 1, 80, 10, 10, 256 }, { 409600, 2, 80, 20, 20, 256 }, { 366592, 1, 80, 18, 10, 256 }, { 733184, 2, 80, 36, 20, 256 },
  { 591360, 2, 77, 30, 30, 256 },   /* 8 inch, double sided, 15 sectors by side, no short cylinder 0 */
  { 1470464, 2, 160, 36, 20, 256 },     /* Michael Evenson : 160 tracks of 36 sectors, track 0 in single density */
  { 1474560, 2, 80, 72, 72, 256 },
};

        Device       *DeviceInit();
static int            fd2_attach (Machine *, uint32_t, uint32_t, const char *);
static int            fd2_detach (Machine *);
static void           fd2_reset  (Machine *);
static unsigned char  fd2_read   (Machine *, uint32_t);
static void           fd2_write  (Machine *, uint32_t, uint8_t);

Device device = {
  "SWTPC-FD2",
  fd2_attach,
  fd2_detach,
  fd2_reset,
  fd2_read,
  fd2_write,
  8
};

static Drive    drives[DRIVE_COUNT];
static uint8_t  drive_select;      /* the last value written at +0 */
static uint8_t  status;
static uint8_t  track;
static uint8_t  sector;
static uint8_t  data;
static int      intrq;
static int      step_direction;    /* +1 toward the center, -1 toward the cylinder 0 */

/* the transfer going on */
static enum { IDLE, READING, WRITING } transfer;
static int      multiple;
static int      type_one;          /* the last command is a type I command : the index bit lives */
static uint8_t  buffer[SECTOR_SIZE];
static int      position;
static uint64_t now;               /* the clock at the access in progress */
static uint64_t last_service;      /* the clock of the last data request served */

Device *
DeviceInit() {
  return &device;
}

static Drive *
current_drive() {
  return &drives[drive_select & 0x03];
}

static int
current_side() {
  return (drive_select & 0x40) ? 1 : 0;
}

/* The number of the first sector of a cylinder */
static int
first_sector_of(Drive *drive, int cylinder) {
  return cylinder == 0 ? drive->first_sector_0 : drive->first_sector;
}

/* The place of a sector in the file, -1 when the disk has no such sector.
 * FLEX numbers the sectors of a cylinder from 1, over both sides : the FLEX drivers
 * write 1-10 or 1-18 for the side 0 and, with the side bit, 11-20 or 19-36 for the side 1.
 * A number inside the first side with the side bit set is taken as the same sector
 * of the side 1 (the numbering of a controller that starts again on the second side). */
static long
sector_offset(Drive *drive, int cylinder, int side, int number) {
  int in_cylinder, per_side, first, index;

  number = number - first_sector_of(drive, cylinder) + 1;      /* from here the sectors are numbered from 1 */
  if (cylinder >= drive->cylinders || side >= drive->sides)
    return -1;
  if (cylinder == 0) {
    in_cylinder = drive->sectors_cylinder_0;
    first       = 0;
  } else {
    in_cylinder = drive->sectors_cylinder;
    first       = drive->sectors_cylinder_0 + (cylinder - 1) * drive->sectors_cylinder;
  }
  per_side = in_cylinder / drive->sides;
  if (number < 1 || number > in_cylinder)
    return -1;
  index = number - 1;
  if (drive->sectors_cylinder_0 == 72 && drive->sectors_cylinder == 72)
    return (long) (first + index) * drive->sector_size;   /* uniform 72 sectors per cylinder : the side bit is ignored */
  if (cylinder != 0 && drive->sides == 2 && (number > per_side) != (side == 1))
    return -1;          /* side 0 holds the first sectors, side 1 the following ones */
  if (cylinder == 0 && side == 1 && number <= per_side)
    index += per_side;
  return (long) (first + index) * drive->sector_size;
}

/* A transfer waiting for the processor for too long is over. */
static void
check_lost_data() {
  if (transfer != IDLE && now - last_service > LOST_DATA_CLOCKS) {
    transfer = IDLE;
    status   = ST_LOST_DATA;
    intrq    = 1;
  }
}

static void
finish(uint8_t value) {
  status   = value;
  transfer = IDLE;
  intrq    = 1;
}

static int
load_disk(Drive *drive, const char *target, const char *name) {
  struct stat st;
  size_t i, length;
  char file[PATH_MAX], path[PATH_MAX];

  // a name ending with ":0" or ":1" tells the number of the first sector,
  // ":01" tells 0 on the cylinder 0 and 1 on the other ones (CP/68)
  snprintf(file, sizeof file, "%s", name);
  length = strlen(file);
  drive->first_sector   = 1;
  drive->first_sector_0 = 1;
  if (length > 3 && file[length - 3] == ':' && file[length - 2] == '0' && file[length - 1] == '1') {
    drive->first_sector   = 1;
    drive->first_sector_0 = 0;
    file[length - 3] = '\0';
  } else if (length > 2 && file[length - 2] == ':' && (file[length - 1] == '0' || file[length - 1] == '1')) {
    drive->first_sector   = file[length - 1] - '0';
    drive->first_sector_0 = drive->first_sector;
    file[length - 2] = '\0';
  }
  // a name without "/" is looked for in $EMPATH/disks/<target>/ (monitor.target)
  if (em_disk_path(target, file, path, sizeof path) == NULL) {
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
    printf("swtpc_fd2: cannot open '%s'\n", path);
    drive->fd = -1;
    return -1;
  }
  for (i = 0; i < sizeof formats / sizeof formats[0]; i++) {
    if (formats[i].size == st.st_size) {
      drive->sides              = formats[i].sides;
      drive->cylinders          = formats[i].cylinders;
      drive->sectors_cylinder   = formats[i].sectors;
      drive->sectors_cylinder_0 = formats[i].sectors_0;
      drive->sector_size        = formats[i].bytes;
      printf("swtpc_fd2: '%s' : %d sides, %d cylinders, %d bytes sectors, sectors from %d (cylinder 0 : %d)%s\n", path,
	     drive->sides, drive->cylinders, drive->sector_size, drive->first_sector, drive->first_sector_0,
	     drive->writable ? "" : ", read only");
      return 0;
    }
  }
  printf("swtpc_fd2: '%s' : %ld bytes is not the size of a known disk\n", path, (long) st.st_size);
  close(drive->fd);
  drive->fd = -1;
  return -1;
}

static int
fd2_attach(Machine *machine, uint32_t start, uint32_t stop, const char *param) {
  char  list[1024], *name, *next;
  int   number;

  for (number = 0; number < DRIVE_COUNT; number++)
    drives[number].fd = -1;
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
fd2_detach(Machine *machine) {
  int number;

  for (number = 0; number < DRIVE_COUNT; number++) {
    if (drives[number].fd >= 0)
      close(drives[number].fd);
    drives[number].fd = -1;
  }
  return 0;
}

static void
fd2_reset(Machine *machine) {
  int number;

  for (number = 0; number < DRIVE_COUNT; number++)
    drives[number].cylinder = 0;
  drive_select   = 0;
  status         = 0;
  track          = 0;
  sector         = 0;
  data           = 0;
  intrq          = 0;
  step_direction = 1;
  transfer       = IDLE;
  type_one       = 0;
}

/* The status of a type I command (restore, seek, step) once it is done. */
static void
finish_type_one(Drive *drive, uint8_t command, int error) {
  uint8_t value = 0;

  if (drive->fd < 0)
    value |= ST_NOT_READY;
  else if (!drive->writable)
    value |= ST_WRITE_PROTECT;
  if (command & 0x08)
    value |= ST_HEAD_LOADED;
  if (error)
    value |= ST_SEEK_ERROR;
  if (drive->cylinder == 0)
    value |= ST_TRACK_ZERO;
  finish(value);
}

/* A move of the head, a destination out of the disk is an error. */
static void
move_head(Drive *drive, int destination, uint8_t command) {
  int error = 0;

  if (drive->fd >= 0 && destination >= drive->cylinders) {
    destination = drive->cylinders - 1;
    error = 1;
  }
  if (destination < 0)
    destination = 0;
  drive->cylinder = destination;
  finish_type_one(drive, command, error);
}

/* Start to read the sector, the data request comes at once. */
static void
start_read(Drive *drive) {
  long offset = sector_offset(drive, drive->cylinder, current_side(), sector);

  if (drive->fd < 0) {
    finish(ST_NOT_READY);
    return;
  }
  if (offset < 0 || pread(drive->fd, buffer, drive->sector_size, offset) != drive->sector_size) {
    finish(ST_NOT_FOUND);
    return;
  }
  position = 0;
  transfer = READING;
  status   = ST_BUSY | ST_DRQ;
  intrq    = 0;
  last_service = now;
}

static void
start_write(Drive *drive) {
  long offset = sector_offset(drive, drive->cylinder, current_side(), sector);

  if (drive->fd < 0) {
    finish(ST_NOT_READY);
    return;
  }
  if (!drive->writable) {
    finish(ST_WRITE_PROTECT);
    return;
  }
  if (offset < 0) {
    finish(ST_NOT_FOUND);
    return;
  }
  position = 0;
  transfer = WRITING;
  status   = ST_BUSY | ST_DRQ;
  intrq    = 0;
  last_service = now;
}

/* The last byte of the sector is transferred.  A multiple sector command goes on with the
 * next sector of the track, and ends when there is no more. */
static void
sector_done(Drive *drive) {
  int was_reading = (transfer == READING);

  if (!multiple) {
    finish(0);
    return;
  }
  sector++;
  if (sector_offset(drive, drive->cylinder, current_side(), sector) < 0) {
    finish(0);
  } else if (was_reading) {
    start_read(drive);
  } else {
    start_write(drive);
  }
}

static void
command_write(uint8_t command) {
  Drive *drive = current_drive();

  intrq = 0;
  type_one = ((command & 0x80) == 0) || ((command & 0xF0) == 0xD0);
  if ((command & 0xF0) == 0xD0) {                /* force interrupt */
    transfer = IDLE;
    finish_type_one(drive, 0x08, 0);
    return;
  }
  switch (command >> 4) {
  case 0x0:                                      /* restore */
    track = 0;
    move_head(drive, 0, command);
    break;
  case 0x1:                                      /* seek, the destination is in the data register */
    if (data > track)
      step_direction = 1;
    else if (data < track)
      step_direction = -1;
    track = data;
    move_head(drive, data, command);
    break;
  case 0x2: case 0x3: case 0x4: case 0x5: case 0x6: case 0x7: {   /* step, step in, step out */
    int direction = (command >> 4) < 4 ? step_direction : ((command >> 4) < 6 ? 1 : -1);

    step_direction = direction;
    if (command & 0x10)                          /* u : the track register follows */
      track += direction;
    move_head(drive, drive->cylinder + direction, command);
    break;
  }
  case 0x8: case 0x9:                            /* read sector */
    /* SWTBUG's D command clears the sector register and gives a multiple sector read.  A disk
     * numbered from 1 (FLEX 2) has no sector 0 : the track is then read from its first sector,
     * the boot sector comes first.  A disk numbered from 0 (FDOS) is read from its sector 0. */
    if (sector == 0 && sector_offset(drive, drive->cylinder, current_side(), 0) < 0)
      sector = 1;
    multiple = command & 0x10;
    start_read(drive);
    break;
  case 0xA: case 0xB:                            /* write sector */
    multiple = command & 0x10;
    start_write(drive);
    break;
  case 0xC:                                      /* read address : track, side, sector, length, 2 CRC */
    if (drive->fd < 0) {
      finish(ST_NOT_READY);
    } else {
      buffer[0] = drive->cylinder;
      buffer[1] = current_side();
      buffer[2] = sector < first_sector_of(drive, drive->cylinder) ? first_sector_of(drive, drive->cylinder) : sector;
      buffer[3] = drive->sector_size == 128 ? 0 : 1;      /* length code of the ID field */
      buffer[4] = buffer[5] = 0;
      position  = drive->sector_size - 6;               /* only the last 6 bytes of the buffer */
      memmove(buffer + position, buffer, 6);
      multiple  = 0;
      transfer  = READING;
      status    = ST_BUSY | ST_DRQ;
      last_service = now;
    }
    break;
  default:                                       /* read track, write track : not done */
    finish(ST_NOT_FOUND);
    break;
  }
}

static uint8_t
fd2_read(Machine *machine, uint32_t addr) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x07;
  Drive   *drive = current_drive();

  now = machine->clocks;
  check_lost_data();
  switch (index) {
  case REG_DRIVE:
    return (transfer != IDLE ? LINE_DRQ : 0) | (intrq ? LINE_INTRQ : 0);

  case REG_STATUS:
    intrq = 0;
    if (transfer == IDLE && drive->fd < 0)
      return status | ST_NOT_READY;
    if (transfer == IDLE && type_one)                       /* the index hole goes by */
      return (now % INDEX_PERIOD_CLOCKS < INDEX_WIDTH_CLOCKS) ? (status | ST_INDEX) : (status & ~ST_INDEX);
    return status;

  case REG_TRACK:
    return track;

  case REG_SECTOR:
    return sector;

  case REG_DATA:
    if (transfer == READING) {
      data = buffer[position++];
      last_service = now;
      if (position == drive->sector_size)
	sector_done(drive);
    }
    return data;

  default:
    return 0xFF;
  }
}

static void
fd2_write(Machine *machine, uint32_t addr, uint8_t value) {
  uint32_t index = (addr - machine->devicetable[machine->device[addr]].start) & 0x07;
  Drive   *drive = current_drive();

  now = machine->clocks;
  check_lost_data();
  switch (index) {
  case REG_DRIVE:
    drive_select = value;
    break;

  case REG_COMMAND:
    command_write(value);
    break;

  case REG_TRACK:
    track = value;
    break;

  case REG_SECTOR:
    sector = value;
    break;

  case REG_DATA:
    data = value;
    if (transfer == WRITING) {
      buffer[position++] = value;
      last_service = now;
      if (position == drive->sector_size) {
	long offset = sector_offset(drive, drive->cylinder, current_side(), sector);

	if (pwrite(drive->fd, buffer, drive->sector_size, offset) != drive->sector_size) {
	  finish(ST_LOST_DATA);
	} else {
	  sector_done(drive);
	}
      }
    }
    break;
  }
}
