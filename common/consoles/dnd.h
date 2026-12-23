#ifndef DND_H
#define DND_H

#include <X11/Xlib.h>

// Drag and drop of files onto an X11 window (XDND protocol, version 5, receiving side).
//
//   DndInit(display, win, load)  declares the window as a drop target.
//                                load(path) is called once for every file dropped.
//   DndEvent(display, &event)    to call for every event of the window: returns 1 if the
//                                event belongs to the drag and drop (and has been handled),
//                                0 if the caller must look at it.

void DndInit(Display *, Window, void (*load)(const char *));
int  DndEvent(Display *, XEvent *);

#endif
