#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>

#include "machine.h"
#include "monitor.h"

// Motorola S-record loader
//
//   S<type><count><address><data...><checksum>
//
//   count    = number of bytes following the count (address + data + checksum)
//   checksum = one's complement of the low byte of the sum of count, address and data
//
//   S0         header, ignored
//   S1 S2 S3   data with a 16, 24 or 32 bit address
//   S5 S6      record count, ignored
//   S7 S8 S9   end of file with a 32, 24 or 16 bit start address
//
// Only the lower 64K can be loaded (MMUWrite takes a 16 bit address).
// A bare "S9" without any count is accepted too: it is what is left of the
// S9 record once it has been shortened for the SWTBUG loader.

#define MAX_RECORD   256

static int HexDigit(int c) {
  if ((c >= '0') && (c <= '9'))
    return c - '0';
  if ((c >= 'A') && (c <= 'F'))
    return c - 'A' + 10;
  if ((c >= 'a') && (c <= 'f'))
    return c - 'a' + 10;
  return -1;
}

// convert "2 hexa digits" to a byte, -1 if not hexadecimal
static int HexByte(const char *s) {
  int high, low;

  high = HexDigit(s[0]);
  low  = HexDigit(s[1]);
  if ((high < 0) || (low < 0))
    return -1;
  return (high << 4) | low;
}

// number of address bytes of a record type, -1 if the type does not exist
static int AddressSize(int type) {
  switch(type) {
  case 0: case 1: case 5: case 9:
    return 2;
  case 2: case 6: case 8:
    return 3;
  case 3: case 7:
    return 4;
  }
  return -1;
}

// Load an S-record file into memory.
//   returns 0 if the file is loaded, -1 on error (a message has been printed)
//   *has_start is set if the file gives a start address, *start receives it
int S19Load(Machine *machine, const char *filename, int *has_start, uint16_t *start) {
  FILE          *file;
  char           line[2 * MAX_RECORD + 16];
  uint8_t        record[MAX_RECORD];
  int            line_number = 0;
  int            finished = 0;
  unsigned long  total = 0;
  unsigned long  lowest  = 0xFFFFFFFF;
  unsigned long  highest = 0;
  int            i, type, count, address_size, data_size, value, length;
  unsigned long  address;
  unsigned       sum;
  char          *p;

  *has_start = 0;
  *start = 0;
  if ((file = fopen(filename, "r")) == NULL) {
    printf("file not found %s\n", filename);
    return -1;
  }
  while (!finished && (fgets(line, sizeof(line), file) != NULL)) {
    line_number++;
    // skip leading blanks, drop the end of line
    p = line;
    while ((*p == ' ') || (*p == '\t'))
      p++;
    length = strlen(p);
    while ((length > 0) && isspace((unsigned char) p[length - 1]))
      p[--length] = '\0';
    if (length == 0)
      continue;
    if ((p[0] != 'S') && (p[0] != 's')) {
      printf("%s:%d: not an S-record\n", filename, line_number);
      goto error;
    }
    // bare S9 (shortened end record)
    if ((length == 2) && (p[1] == '9')) {
      finished = 1;
      break;
    }
    if (length < 4) {
      printf("%s:%d: record too short\n", filename, line_number);
      goto error;
    }
    type = p[1] - '0';
    address_size = AddressSize(type);
    if (address_size < 0) {
      printf("%s:%d: unknown record type S%c\n", filename, line_number, p[1]);
      goto error;
    }
    // count
    if ((count = HexByte(p + 2)) < 0) {
      printf("%s:%d: bad byte count\n", filename, line_number);
      goto error;
    }
    if ((count < address_size + 1) || (length != 4 + 2 * count)) {
      printf("%s:%d: bad record length\n", filename, line_number);
      goto error;
    }
    // address, data and checksum, converted to bytes
    sum = count;
    for (i = 0; i < count; i++) {
      if ((value = HexByte(p + 4 + 2 * i)) < 0) {
	printf("%s:%d: bad hexadecimal digit\n", filename, line_number);
	goto error;
      }
      record[i] = value;
      sum += value;
    }
    if ((sum & 0xFF) != 0xFF) {
      printf("%s:%d: checksum error\n", filename, line_number);
      goto error;
    }
    address = 0;
    for (i = 0; i < address_size; i++)
      address = (address << 8) | record[i];
    data_size = count - address_size - 1;
    switch(type) {
    case 1: case 2: case 3:
      if ((address + data_size > 0x10000) && (data_size > 0)) {
	printf("%s:%d: address %lX is above 64K\n", filename, line_number, address);
	goto error;
      }
      for (i = 0; i < data_size; i++)
	MMUWrite(machine, (uint16_t) (address + i), record[address_size + i]);
      if (data_size > 0) {
	if (address < lowest)
	  lowest = address;
	if (address + data_size - 1 > highest)
	  highest = address + data_size - 1;
	total += data_size;
      }
      break;

    case 7: case 8: case 9:
      // a start address of 0 means "no start address"
      if ((address != 0) && (address <= 0xFFFF)) {
	*has_start = 1;
	*start = (uint16_t) address;
      }
      finished = 1;
      break;

    default:
      // S0 header, S5 S6 record count
      break;
    }
  }
  fclose(file);
  if (total > 0)
    printf("%lu bytes loaded from $%04lX to $%04lX", total, lowest, highest);
  else
    printf("no data loaded");
  if (*has_start)
    printf(", start address $%04X", *start);
  printf("\n");
  return 0;

 error:
  fclose(file);
  return -1;
}
