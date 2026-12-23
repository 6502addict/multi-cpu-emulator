#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include "sysdep.h"

char *
rtrim(char *s) {
  char *p; 
  
  p = s+strlen(s)-1;
  while (*p == ' ')
    *p-- = '\0';
  return s;
}

void
strlower(char *s) {
  while(*s) {
    *s = tolower(*s);
    s++;
  }
}

void
strupper(char *s) {
  while(*s) {
    *s = toupper(*s);
    s++;
  }
}

char * 
ltrim(char *s) {
  for (;*s == ' '; s++);
  return s;
}

