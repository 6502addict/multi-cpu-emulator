#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <ctype.h>

#include "machine.h"
#include "monitor.h"

// Intel HEX loader
//
//   :LLAAAATT<data...>CC
//
//   LL   = number of data bytes
//   AAAA = 16 bit address (offset inside the current segment)
//   TT   = record type
//   CC   = checksum: two's complement of the low byte of the sum of all the other bytes
//
//   00  data
//   01  end of file
//   02  extended segment address (base = value * 16)
//   03  start segment address (CS:IP), the offset (IP) is used as start address
//   04  extended linear address (upper 16 bits of the address)
//   05  start linear address (EIP), the low 16 bits are used as start address
//
// Only the lower 64K can be loaded (MMUWrite takes a 16 bit address).
// Data above 64K is an error.

#define MAX_DATA   255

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

// Load an Intel HEX file into memory.
//   returns 0 if the file is loaded, -1 on error (a message has been printed)
//   *has_start is set if the file gives a start address, *start receives it
int IHexLoad(Machine *machine, const char *filename, int *has_start, uint16_t *start) {
  FILE          *file;
  char           line[2 * MAX_DATA + 32];
  uint8_t        record[MAX_DATA + 5];     // count, address (2), type, data, checksum
  int            line_number = 0;
  int            finished = 0;
  unsigned long  total = 0;
  unsigned long  lowest  = 0xFFFFFFFF;
  unsigned long  highest = 0;
  unsigned long  base = 0;                 // set by record 02 or 04
  unsigned long  address;
  int            i, count, type, value, length;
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
    if (p[0] != ':') {
      printf("%s:%d: not an Intel HEX record\n", filename, line_number);
      goto error;
    }
    if (length < 11) {
      printf("%s:%d: record too short\n", filename, line_number);
      goto error;
    }
    if ((count = HexByte(p + 1)) < 0) {
      printf("%s:%d: bad byte count\n", filename, line_number);
      goto error;
    }
    if (length != 11 + 2 * count) {
      printf("%s:%d: bad record length\n", filename, line_number);
      goto error;
    }
    // count, address, type, data and checksum, converted to bytes
    sum = 0;
    for (i = 0; i < count + 5; i++) {
      if ((value = HexByte(p + 1 + 2 * i)) < 0) {
	printf("%s:%d: bad hexadecimal digit\n", filename, line_number);
	goto error;
      }
      record[i] = value;
      sum += value;
    }
    if ((sum & 0xFF) != 0) {
      printf("%s:%d: checksum error\n", filename, line_number);
      goto error;
    }
    address = (record[1] << 8) | record[2];
    type    = record[3];
    switch(type) {
    case 0:
      address += base;
      if ((count > 0) && (address + count > 0x10000)) {
	printf("%s:%d: address %lX is above 64K\n", filename, line_number, address);
	goto error;
      }
      for (i = 0; i < count; i++)
	MMUWrite(machine, (uint16_t) (address + i), record[4 + i]);
      if (count > 0) {
	if (address < lowest)
	  lowest = address;
	if (address + count - 1 > highest)
	  highest = address + count - 1;
	total += count;
      }
      break;

    case 1:
      finished = 1;
      break;

    case 2:
    case 4:
      if (count != 2) {
	printf("%s:%d: bad record length\n", filename, line_number);
	goto error;
      }
      value = (record[4] << 8) | record[5];
      base = (type == 2) ? ((unsigned long) value << 4) : ((unsigned long) value << 16);
      break;

    case 3:
    case 5:
      // 03: CS:IP, 05: EIP. Only the low 16 bits make sense here.
      if (count != 4) {
	printf("%s:%d: bad record length\n", filename, line_number);
	goto error;
      }
      value = (record[6] << 8) | record[7];
      // a start address of 0 means "no start address" (as for S-records)
      if (value != 0) {
	*has_start = 1;
	*start = (uint16_t) value;
      }
      break;

    default:
      printf("%s:%d: unknown record type %02X\n", filename, line_number, type);
      goto error;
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
