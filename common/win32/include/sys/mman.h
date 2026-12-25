/* sys/mman.h for Windows : only what js.c needs, see win32.c */
#ifndef EM_WIN32_MMAN_H
#define EM_WIN32_MMAN_H

#include <stddef.h>

#define PROT_READ   1
#define MAP_PRIVATE 2

void *mmap(void *address, size_t length, int protection, int flags, int fd, long offset);
int   munmap(void *memory, size_t length);

#endif
