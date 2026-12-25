/* dlfcn.h for Windows : see win32.c */
#ifndef EM_WIN32_DLFCN_H
#define EM_WIN32_DLFCN_H

#define RTLD_LAZY   0x0001
#define RTLD_NOW    0x0002
#define RTLD_NOLOAD 0x0004

void *dlopen(const char *path, int flags);
void *dlsym(void *library, const char *name);
int   dlclose(void *library);
char *dlerror(void);

#endif
