/* X11/Xutil.h for Windows : see Xlib.h */
#ifndef EM_WIN32_XUTIL_H
#define EM_WIN32_XUTIL_H

#include <X11/Xlib.h>

#define PPosition (1L << 0)
#define PSize     (1L << 1)
#define PMinSize  (1L << 4)
#define PMaxSize  (1L << 5)

typedef struct {
  long flags;
  int  x, y, width, height;
  int  min_width, min_height, max_width, max_height;
} XSizeHints;

int XSetStandardProperties(Display *, Window, const char *window_name, const char *icon_name, Pixmap icon,
                           char **argv, int argc, XSizeHints *);

#endif
