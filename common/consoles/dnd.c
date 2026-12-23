#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <limits.h>

#include <X11/Xlib.h>
#include <X11/Xatom.h>

#include "dnd.h"

// Receiving side of XDND (https://www.freedesktop.org/wiki/Specifications/XDND/)
//
// The sequence, as seen from the window that receives the drop:
//
//   source -> us  XdndEnter     a drag enters the window (the source gives its data types)
//   source -> us  XdndPosition  the mouse moves: we answer with XdndStatus (accept or not)
//   source -> us  XdndLeave     the drag leaves without a drop
//   source -> us  XdndDrop      the button is released
//   us -> X       XConvertSelection asks the source for the data as "text/uri-list"
//   X -> us       SelectionNotify the data is in a property of our window
//   us -> source  XdndFinished  we have read the data
//
// The data is a list of URIs, one per line: file:///home/didier/nibl.hex
// (only "file" URIs are used, the names are percent decoded).

#define XDND_VERSION   5
#define MAX_TYPES      64               // a drag does not offer more than a few types

static Atom XdndAware, XdndEnter, XdndPosition, XdndStatus, XdndLeave, XdndDrop, XdndFinished;
static Atom XdndSelection, XdndTypeList, XdndActionCopy;
static Atom TextUriList;
static Atom DropProperty;               // where the source puts the data

static Window  target;                  // our window
static void  (*load_file)(const char *);

static Window  source;                  // the window the drag comes from, None if no drag
static int     source_version;
static int     can_drop;                // the source offers text/uri-list

void DndInit(Display *display, Window win, void (*load)(const char *)) {
  Atom version = XDND_VERSION;

  XdndAware      = XInternAtom(display, "XdndAware",      False);
  XdndEnter      = XInternAtom(display, "XdndEnter",      False);
  XdndPosition   = XInternAtom(display, "XdndPosition",   False);
  XdndStatus     = XInternAtom(display, "XdndStatus",     False);
  XdndLeave      = XInternAtom(display, "XdndLeave",      False);
  XdndDrop       = XInternAtom(display, "XdndDrop",       False);
  XdndFinished   = XInternAtom(display, "XdndFinished",   False);
  XdndSelection  = XInternAtom(display, "XdndSelection",  False);
  XdndTypeList   = XInternAtom(display, "XdndTypeList",   False);
  XdndActionCopy = XInternAtom(display, "XdndActionCopy", False);
  TextUriList    = XInternAtom(display, "text/uri-list",  False);
  DropProperty   = XInternAtom(display, "EM_XDND_DATA",   False);
  target    = win;
  load_file = load;
  source    = None;
  can_drop  = 0;
  // the property tells the sources that this window accepts drops
  XChangeProperty(display, win, XdndAware, XA_ATOM, 32, PropModeReplace,
		  (unsigned char *) &version, 1);
}

static void SendToSource(Display *display, Atom message, long data1, long data2, long data3, long data4) {
  XEvent reply;

  memset(&reply, 0, sizeof(reply));
  reply.xclient.type         = ClientMessage;
  reply.xclient.display      = display;
  reply.xclient.window       = source;
  reply.xclient.message_type = message;
  reply.xclient.format       = 32;
  reply.xclient.data.l[0]    = target;
  reply.xclient.data.l[1]    = data1;
  reply.xclient.data.l[2]    = data2;
  reply.xclient.data.l[3]    = data3;
  reply.xclient.data.l[4]    = data4;
  XSendEvent(display, source, False, NoEventMask, &reply);
  XFlush(display);
}

// true if one of the types offered by the source is text/uri-list
static int OffersUriList(Display *display, XClientMessageEvent *message) {
  Atom          *types;
  Atom           type;
  int            format, i;
  unsigned long  count, remaining;
  unsigned char *data;
  int            found = 0;

  if ((message->data.l[1] & 1) == 0) {
    // up to three types are in the message
    for (i = 2; i < 5; i++)
      if ((Atom) message->data.l[i] == TextUriList)
	found = 1;
    return found;
  }
  // more types: the list is in the property XdndTypeList of the source
  if (XGetWindowProperty(display, source, XdndTypeList, 0, MAX_TYPES, False, XA_ATOM,
			 &type, &format, &count, &remaining, &data) == Success && data != NULL) {
    types = (Atom *) data;
    for (i = 0; i < (int) count; i++)
      if (types[i] == TextUriList)
	found = 1;
    XFree(data);
  }
  return found;
}

// the value of a hexadecimal digit, -1 if it is not one
static int HexValue(int c) {
  if ((c >= '0') && (c <= '9'))
    return c - '0';
  if ((c >= 'a') && (c <= 'f'))
    return c - 'a' + 10;
  if ((c >= 'A') && (c <= 'F'))
    return c - 'A' + 10;
  return -1;
}

// "file:///home/didier/my%20file.hex" -> "/home/didier/my file.hex"
// returns 0 if it is not a file URI or the name is too long
static int UriToPath(const char *uri, char *path, size_t size) {
  const char *p = uri;
  size_t      n = 0;
  int         high, low;

  if (strncmp(p, "file://", 7) != 0)
    return 0;
  p += 7;
  // file://host/path : the host is empty or "localhost" for the files of this machine
  // (a host name from another machine is not reachable, the path is used as it is)
  if (*p != '/')
    while ((*p != '\0') && (*p != '/'))
      p++;
  while ((*p != '\0') && (n < size - 1)) {
    if ((*p == '%') && ((high = HexValue(p[1])) >= 0) && ((low = HexValue(p[2])) >= 0)) {
      path[n++] = (char) ((high << 4) | low);
      p += 3;
    } else
      path[n++] = *p++;
  }
  path[n] = '\0';
  return (*p == '\0') && (n > 0);
}

// the data is a list of URIs separated by CR LF, a line that starts with # is a comment
static void LoadUriList(const char *list, unsigned long length) {
  char  *copy, *line, *end;
  char   path[PATH_MAX];

  if ((copy = malloc(length + 1)) == NULL)
    return;
  memcpy(copy, list, length);
  copy[length] = '\0';
  for (line = copy; *line != '\0'; line = end) {
    end = line + strcspn(line, "\r\n");
    if (*end != '\0')
      *end++ = '\0';
    while ((*end == '\r') || (*end == '\n'))
      end++;
    if ((*line == '#') || (*line == '\0'))
      continue;
    if (UriToPath(line, path, sizeof(path))) {
      printf("drop: %s\n", path);
      load_file(path);
    } else
      printf("drop: not a local file: %s\n", line);
  }
  free(copy);
}

int DndEvent(Display *display, XEvent *event) {
  unsigned long  count, remaining;
  unsigned char *data;
  Atom           type;
  int            format;

  switch(event->type) {
  case ClientMessage:
    if (event->xclient.message_type == XdndEnter) {
      source         = (Window) event->xclient.data.l[0];
      source_version = (int) (event->xclient.data.l[1] >> 24);
      can_drop       = OffersUriList(display, &event->xclient);
      return 1;
    }
    if (event->xclient.message_type == XdndPosition) {
      // the whole window accepts the drop (bit 0 of data 1): the answer does not depend
      // on the position, and the action is always "copy"
      if (source != None)
	SendToSource(display, XdndStatus, can_drop ? 1 : 0, 0, 0, can_drop ? XdndActionCopy : None);
      return 1;
    }
    if (event->xclient.message_type == XdndLeave) {
      source = None;
      can_drop = 0;
      return 1;
    }
    if (event->xclient.message_type == XdndDrop) {
      if (source == None)
	return 1;
      if (can_drop) {
	// the time of the drop (version 1 and above) says which selection we ask for
	Time when = (source_version >= 1) ? (Time) event->xclient.data.l[2] : CurrentTime;

	XConvertSelection(display, XdndSelection, TextUriList, DropProperty, target, when);
	XFlush(display);
      } else {
	SendToSource(display, XdndFinished, 0, None, 0, 0);
	source = None;
      }
      return 1;
    }
    return 0;

  case SelectionNotify:
    if (event->xselection.selection != XdndSelection)
      return 0;
    if ((source != None) && (event->xselection.property == DropProperty) &&
	(XGetWindowProperty(display, target, DropProperty, 0, 0x7FFFFFFF / 4, True, AnyPropertyType,
			    &type, &format, &count, &remaining, &data) == Success) && (data != NULL)) {
      if (format == 8)
	LoadUriList((const char *) data, count);
      XFree(data);
      SendToSource(display, XdndFinished, 1, XdndActionCopy, 0, 0);
    } else if (source != None)
      SendToSource(display, XdndFinished, 0, None, 0, 0);
    source = None;
    can_drop = 0;
    return 1;
  }
  return 0;
}
