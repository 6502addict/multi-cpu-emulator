/* stdio_channel.h : the monitor on a channel (telnet) without fopencookie(), which Windows does
 * not have.
 *
 * The monitor, the processors and the devices write with printf() and read with fgets(stdin).
 * These names are replaced by functions of em (monchan.c) that use the channel of the monitor when
 * there is one, and the window of em otherwise.  So the sources stay the same as for Linux.
 */
#ifndef EM_STDIO_CHANNEL_H
#define EM_STDIO_CHANNEL_H

#include <stdio.h>                          // before the macros : it declares the real functions

int   EmPrintf(const char *format, ...);
int   EmFprintf(FILE *file, const char *format, ...);    // "list" writes on stdout with fprintf()
int   EmPuts(const char *text);
int   EmPutchar(int c);
char *EmFgets(char *buffer, int size, FILE *file);

#define printf(...)          EmPrintf(__VA_ARGS__)
#define fprintf(...)         EmFprintf(__VA_ARGS__)
#define puts(text)           EmPuts(text)
#define putchar(c)           EmPutchar(c)
#define fgets(buffer, n, f)  EmFgets((buffer), (n), (f))

#endif
