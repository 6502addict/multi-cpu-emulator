#ifndef EMPATH_H
#define EMPATH_H

#include <stddef.h>
#include <stdio.h>

// em is installed in one directory, the root: $EMPATH, or $HOME/em when EMPATH is not set.
//
//   $EMPATH/em                              the program
//   $EMPATH/common/processors/  mmu/  devices/  consoles/  consoles/fonts/  js/
//   $EMPATH/machines/<machine>/config/      the configuration scripts of the machine
//   $EMPATH/machines/<machine>/devices/     the devices of this machine only
//   $EMPATH/machines/<machine>/roms/        the ROM images
//   $EMPATH/machines/<machine>/disks/       the disk images (em writes in them)
//   $EMPATH/machines/<machine>/softwares/   the programs loaded by monitor.load()
//
// To remove a machine: rm -r machines/<machine>
//
// The machine that is emulated is the target.  It comes from the configuration script that is run
// (em altair/dcdd runs machines/altair/config/dcdd.js, the target is altair) and monitor.target()
// can check it.  A resource given without any "/" is looked for in the directory of the target first,
// then in the one of common/ :
//
//   device.attach("wd1795.so", ...)         machines/<target>/devices/wd1795.so, else common/devices/wd1795.so
//   processor.attach("6502")                machines/<target>/processors/6502.so, else common/processors/6502.so
//   font: "tvi950"                          machines/<target>/consoles/fonts/tvi950.fnt, else common/consoles/fonts/...
//   a ROM, a disk image, a program          machines/<target>/roms|disks|softwares/<name>, else common/roms|disks|softwares/<name>
//
// A path given by a configuration script is resolved like this:
//   /abs/path, ./x, ../x    used as it is
//   anything else with a "/"   $EMPATH/<path>

// the root, without a trailing slash
const char *em_root(void);

// the target: the name of the machine, "" until a configuration script or monitor.target() gives it.
// It is at most 31 characters long.
void        em_set_target(const char *name);
const char *em_target(void);

// 1 for /abs/path, ./x and ../x
int         em_is_explicit(const char *name);

// full path of name according to the rules above (no search in the directories of the target).
// Returns buf, or NULL (with a message) if it does not fit.
char       *em_path(const char *name, char *buf, size_t size);

// full path of a ROM file, of a disk image, of a program.  A name without any "/" is looked for
// in machines/<target>/roms (disks, softwares) and then in common/roms (disks, softwares).
// target may be NULL or empty: the target of em_set_target() is used.
// Returns buf, or NULL (with a message) if there is no target and no file in common/, or if it does not fit.
char       *em_rom_path     (const char *target, const char *name, char *buf, size_t size);
char       *em_disk_path    (const char *target, const char *name, char *buf, size_t size);
char       *em_software_path(const char *target, const char *name, char *buf, size_t size);

// full path of a library or of a font: a name without any "/" is looked for in
// machines/<target>/<dir>/ and then in common/<dir>/ (dir is "devices", "processors", "consoles/fonts"...),
// ext (".so", ".fnt") is added if the name has not got it.
// A name with a "/" is handled by em_path(), it is not changed.
// Returns buf, or NULL (with a message) if it does not fit.
char       *em_lib_path(const char *dir, const char *ext, const char *name, char *buf, size_t size);

// full path of a configuration script, and sets the target:
//   "altair/dcdd"  or  "altair/dcdd.js"   machines/altair/config/dcdd.js, the target is altair
//   "altair"                              machines/altair/config/altair.js
//   "altair/dcdd" also finds machines/altair/config/altair-dcdd.js when there is no dcdd.js
//   a path (/abs, ./x, ../x, or any name with other "/")  used as it is (".js" is added if missing); the
//                                         target is the machine when the path is .../machines/<machine>/config/<file>
// Returns buf, or NULL (with a message) if the machine is unknown or if it does not fit.
char       *em_config_path(const char *name, char *buf, size_t size);

// lists the configuration scripts: one line for each machines/<machine>/config/*.js, with the
// name to give to em and the description found in the first comment of the script:
//
//   /* MITS Altair 8800, 88-2SIO, 88-DCDD disk controller
//      more text ... */
//
// only_machine limits the list to one machine (NULL: all of them).
// Returns the count of scripts listed.
int         em_list_configs(FILE *out, const char *only_machine);

#endif
