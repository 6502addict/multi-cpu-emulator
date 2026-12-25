#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <fcntl.h>
#include <unistd.h>
#include <dlfcn.h>
#include <limits.h>

#include "machine.h"
#include "empath.h"

/* 1 while DeviceAttachIO attaches a device : the device is mapped on the I/O ports and not in the memory */
static int attaching_io;

int
DevicesInit(Machine *machine) {
  int port;

  machine->lastdevice = 0;
  for (port = 0; port < 256; port++)
    machine->io[port] = -1;
  return 0;
}

/* dlopen() gives the same library, so the same static data, to every attach of one .so : two
 * attach of mc6850.so would share their registers.  The first attach of a device uses the .so as it
 * is.  The next ones get a private copy of the file (a temporary file, removed as soon as it is
 * loaded), so each attach has its own data. */
static void *
OpenPrivateCopy(const char *path) {
  const char *directory;
  char        copy[PATH_MAX];
  char        buffer[65536];
  ssize_t     count;
  int         from, to;
  void       *library;

  directory = getenv("TMPDIR");
  if (directory == NULL || directory[0] == '\0')
    directory = "/tmp";
  snprintf(copy, sizeof(copy), "%s/em-device-XXXXXX.so", directory);
  to = mkstemps(copy, 3);
  if (to < 0) {
    printf("%s: cannot create a copy of %s in %s, the data of the device is shared\n", path, path, directory);
    return dlopen(path, RTLD_NOW);
  }
  from = open(path, O_RDONLY);
  if (from < 0) {
    close(to);
    unlink(copy);
    return dlopen(path, RTLD_NOW);
  }
  while ((count = read(from, buffer, sizeof(buffer))) > 0)
    if (write(to, buffer, (size_t) count) != count)
      break;
  close(from);
  close(to);
  library = dlopen(copy, RTLD_NOW);
#ifdef _WIN32
  WinRemoveAtExit(copy, library);          // a loaded file cannot be removed : done when em ends
#else
  unlink(copy);
#endif
  return library;
}

static void *
OpenDeviceLibrary(const char *path) {
  void *library;

  /* RTLD_NOLOAD : only tells if the library is already there */
  library = dlopen(path, RTLD_NOW | RTLD_NOLOAD);
  if (library == NULL)
    return dlopen(path, RTLD_NOW);
  dlclose(library);
  return OpenPrivateCopy(path);
}

int 
DeviceAttach(Machine *machine, const char *devicename, uint32_t start, uint32_t stop, const char *param) {
  int handle;
  uint32_t addr;
  char path[PATH_MAX];
  void *library;
  Device *(*deviceinit)();
  Device *device;
  
  if (machine->lastdevice > 254)
    return -1;
  if (em_lib_path("devices", ".so", devicename, path, sizeof(path)) == NULL)
    return -1;
  if ((library = OpenDeviceLibrary(path)) == NULL) {
    printf("dlopen failed %s, %s, %p\n", path, dlerror(), library);
    printf("library not found\n");
    return -1;
  } else {
    if ((deviceinit = dlsym(library, "DeviceInit")) == NULL) {
      printf("device initialisation code not found\n");
      dlclose(library);
      return -1;
    } else {
      if ((device = (Device *) deviceinit()) == NULL) {
	printf("device initialisation failed\n");
	dlclose(library);
	return -1;
      }
    }
  }
  if (device->attach(machine, start, stop, param) != 0) {
    dlclose(library);
    return -1;
  }
  handle = machine->lastdevice++;
  stop = device->len > 0 ? start + device->len : stop;
  if (attaching_io && device->len > 0)       /* an I/O device is mapped on exactly len ports */
    stop = start + device->len - 1;
  machine->devicetable[handle].name    = device->name; 
  machine->devicetable[handle].read    = device->read; 
  machine->devicetable[handle].write   = device->write; 
  machine->devicetable[handle].start   = start;   
  machine->devicetable[handle].stop    = stop;   
  machine->devicetable[handle].param   = param;   
  machine->devicetable[handle].device = device; 
  machine->devicetable[handle].library = library; 
  //  machine->devicetable[handle].data    = data; 
  if (attaching_io) {
    for (addr = start; addr <= stop && addr < 256; addr++)
      machine->io[addr] = handle;
  } else {
    for (addr = start; addr <= stop; addr++)
      machine->device[addr] = handle;
  }
  return 0;
}

/* Attach a device on I/O ports (0-255) instead of memory addresses.  The device sees the port
 * number as its address, as it sees an address in the memory. */
int
DeviceAttachIO(Machine *machine, const char *devicename, uint32_t start, uint32_t stop, const char *param) {
  int result;

  attaching_io = 1;
  result = DeviceAttach(machine, devicename, start, stop, param);
  attaching_io = 0;
  return result;
}

/* IN and OUT of the 8080, 8085 and Z80.  A port without device reads 0xFF and ignores a write. */
uint8_t
IORead(Machine *machine, uint8_t port) {
  int handle = machine->io[port];

  if (handle < 0)
    return 0xFF;
  return (*machine->devicetable[handle].read)(machine, port);
}

void
IOWrite(Machine *machine, uint8_t port, uint8_t value) {
  int handle = machine->io[port];

  if (handle >= 0)
    (*machine->devicetable[handle].write)(machine, port, value);
}

int
DeviceDetach(Machine *machine, uint8_t handle) {
  uint32_t addr, start, stop;
  Device *device;

  if (handle >= machine->lastdevice)
    return 1;
  device = machine->devicetable[handle].device;
  device->detach(machine);
  dlclose(machine->devicetable[handle].library);
  start = machine->devicetable[handle].start;
  stop  = machine->devicetable[handle].stop;
  for (addr = start; addr <= stop; addr++)
    machine->device[addr] = 0;
  machine->lastdevice--;
  return 0;
}

/* An order from a device to another one, found by its name (the name of the Device structure).
 * It is how a device that decodes a few lines of a board (the drive select register) tells a
 * controller what to do.  The result is the one of the control function of the target, or -1 when
 * there is no such device, or when it has no control function. */
int
DeviceControl(Machine *machine, const char *devicename, const char *command, uint32_t value) {
  int handle;
  Device *device;

  for (handle = 0; handle < machine->lastdevice; handle++) {
    device = machine->devicetable[handle].device;
    if (device != NULL && device->name != NULL && strcmp(device->name, devicename) == 0)
      return device->control != NULL ? device->control(machine, command, value) : -1;
  }
  return -1;
}
