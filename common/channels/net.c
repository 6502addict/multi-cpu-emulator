/* net.c : a channel on a TCP connection (the network console)
 *
 *   attach=net:8000              em waits for a connection on the port 8000 (the terminal program,
 *                                ZOC for example, connects to it); only the machine itself can connect
 *   attach=net:8000:any          the same, from any computer of the network
 *   attach=net:host:8000         em connects to host, port 8000 (tried again every 2 seconds)
 *   attach=host:8000             the same
 *
 * and the options, after the port :
 *
 *   :raw                         no telnet, the characters are sent as they are (a raw TCP connection)
 *   :wait                        the machine does not start until the first connection is made, so
 *                                the terminal program sees everything from the reset (the prompt of the
 *                                monitor, for example).  Ctrl-C stops em while it waits.
 *
 * In the default mode the line is a telnet line : em tells the terminal program that it does the echo
 * and that the characters are sent one by one (WILL ECHO, WILL SUPPRESS-GO-AHEAD), so the program does
 * not do a local echo and does not wait for the end of a line.  The telnet commands that come from the
 * program are removed, an end of line CR LF or CR NUL is a CR, and the byte 255 is doubled when it is sent.
 *
 * One connection at a time : em accepts a new one when the last one is closed.  What the machine
 * sends while nobody is connected is lost.
 *
 * Nothing is done in a thread : the connection is looked at when the device asks for a character
 * (the status of the serial board), which is what the programs of the machine do all the time.
 */
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#define MSG_NOSIGNAL        0
#define poll                WSAPoll
#define close_socket(fd)    closesocket(fd)
#define socket_error()      WSAGetLastError()
#define WOULD_BLOCK(error)  ((error) == WSAEWOULDBLOCK)
#define INTERRUPTED(error)  ((error) == WSAEINTR)
// SO_REUSEADDR on Windows would let a second em take the port of the first one
#define reuse_address(fd, one)  ((void) (one))
#else
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <netdb.h>
#define close_socket(fd)    close(fd)
#define socket_error()      errno
#define WOULD_BLOCK(error)  ((error) == EAGAIN || (error) == EWOULDBLOCK)
#define INTERRUPTED(error)  ((error) == EINTR)
#define reuse_address(fd, one)  setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &(one), sizeof(one))
#endif

#include "machine.h"

#define IAC    255
#define DONT   254
#define DO     253
#define WONT   252
#define WILL   251
#define SB     250
#define SE     240

#define OPT_ECHO 1
#define OPT_SGA  3

#define RING_SIZE      1024
#define HOLD_SIZE      4096                 /* what is kept for the first connection */
#define RETRY_SECONDS  2

typedef enum { ST_DATA, ST_IAC, ST_OPTION, ST_SB, ST_SB_IAC, ST_CR } ParserState;

typedef struct {
  int           server;                 /* 1 : em waits for the connection */
  int           telnet;
  int           listen_fd;              /* the server socket, -1 for a client */
  int           fd;                     /* the connection, -1 when there is none */
  char          host[256];
  int           port;
  int           any;                    /* the server accepts from any computer */
  int           wait;                   /* the start of the machine waits for the first connection */
  int           hold;                   /* keep what is sent while nobody is connected (not for the monitor) */
  unsigned char held[HOLD_SIZE];        /* a ring : the last characters sent before the connection */
  int           held_head;
  int           held_count;
  int           adopt_listen;           /* lfd= : the server socket that a previous em left open */
  int           adopt_fd;               /* fd=  : the connection that a previous em left open */
  time_t        last_try;               /* the client : the last time a connection was tried */
  ParserState   state;
  unsigned char command;                /* WILL, WONT, DO or DONT being read */
  unsigned char ring[RING_SIZE];
  int           head;
  int           count;
} Net;

int  channel_open(Channel *, const char *);
static int   net_put  (Channel *, unsigned char);
static int   net_get  (Channel *, unsigned char *);
static int   net_count(Channel *);
static void  net_close(Channel *);

static void
set_nonblocking(int fd) {
#ifdef _WIN32
  u_long on = 1;

  ioctlsocket(fd, FIONBIO, &on);
#else
  fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
#endif
}

static void
send_bytes(Net *net, const unsigned char *bytes, int count) {
  int sent = 0;
  int result;

  while (sent < count && net->fd >= 0) {
    result = send(net->fd, (const void *) (bytes + sent), (size_t) (count - sent), MSG_NOSIGNAL);
    if (result > 0) {
      sent += result;
    } else if (result < 0 && INTERRUPTED(socket_error())) {
      continue;
    } else if (result < 0 && WOULD_BLOCK(socket_error())) {
      struct pollfd waiting = { net->fd, POLLOUT, 0 };

      if (poll(&waiting, 1, 50) <= 0)
        return;                         /* the program does not read : the characters are lost */
    } else {
      close_socket(net->fd);
      net->fd = -1;
      printf("net: connection closed\n");
      return;
    }
  }
}

static void
connected(Net *net, int fd, int greeting) {
  net->fd    = fd;
  net->state = ST_DATA;
  net->head  = 0;
  net->count = 0;
  set_nonblocking(fd);
  {
    int one = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const void *) &one, sizeof(one));
  }
  if (net->telnet && greeting) {
    static const unsigned char greeting_bytes[] = { IAC, WILL, OPT_ECHO, IAC, WILL, OPT_SGA };

    send_bytes(net, greeting_bytes, sizeof(greeting_bytes));
  }
  /* the banner of the machine (ALTMON ...) was sent before the user connected : it is shown now */
  while (net->held_count > 0) {
    unsigned char c = net->held[net->held_head];
    unsigned char bytes[2] = { c, c };

    net->held_head = (net->held_head + 1) % HOLD_SIZE;
    net->held_count--;
    send_bytes(net, bytes, (net->telnet && c == IAC) ? 2 : 1);
  }
}

static void
put_ring(Net *net, unsigned char c) {
  if (net->count < RING_SIZE) {
    net->ring[(net->head + net->count) % RING_SIZE] = c;
    net->count++;
  }
}

/* the telnet commands are answered as little as possible : the options asked by the program, except the
 * ones that em offers, are refused */
static void
refuse(Net *net, unsigned char command, unsigned char option) {
  unsigned char answer[3] = { IAC, 0, option };

  if (command == DO && option != OPT_ECHO && option != OPT_SGA) {
    answer[1] = WONT;
    send_bytes(net, answer, 3);
  } else if (command == WILL && option != OPT_SGA) {
    answer[1] = DONT;
    send_bytes(net, answer, 3);
  }
}

static void
parse(Net *net, unsigned char c) {
  if (!net->telnet) {
    put_ring(net, c);
    return;
  }
  switch (net->state) {
  case ST_DATA:
    if (c == IAC)
      net->state = ST_IAC;
    else {
      put_ring(net, c);
      if (c == '\r')
        net->state = ST_CR;
    }
    break;
  case ST_CR:                                    /* CR LF and CR NUL are one CR */
    net->state = ST_DATA;
    if (c == '\n' || c == '\0')
      break;
    parse(net, c);
    break;
  case ST_IAC:
    if (c == IAC) {                              /* a byte 255 */
      put_ring(net, IAC);
      net->state = ST_DATA;
    } else if (c == WILL || c == WONT || c == DO || c == DONT) {
      net->command = c;
      net->state   = ST_OPTION;
    } else if (c == SB) {
      net->state = ST_SB;
    } else {
      net->state = ST_DATA;                      /* NOP, AYT, BRK ... : ignored */
    }
    break;
  case ST_OPTION:
    refuse(net, net->command, c);
    net->state = ST_DATA;
    break;
  case ST_SB:
    if (c == IAC)
      net->state = ST_SB_IAC;
    break;
  case ST_SB_IAC:
    net->state = (c == SE) ? ST_DATA : ST_SB;
    break;
  }
}

static void
try_connect(Net *net) {
  struct addrinfo  hints, *result;
  char             service[16];
  time_t           now = time(NULL);
  int              fd;

  if (now - net->last_try < RETRY_SECONDS)
    return;
  net->last_try = now;
  memset(&hints, 0, sizeof(hints));
  hints.ai_family   = AF_INET;
  hints.ai_socktype = SOCK_STREAM;
  snprintf(service, sizeof(service), "%d", net->port);
  if (getaddrinfo(net->host, service, &hints, &result) != 0)
    return;
  fd = socket(result->ai_family, result->ai_socktype, 0);
  if (fd >= 0 && connect(fd, result->ai_addr, result->ai_addrlen) == 0) {
    printf("net: connected to %s:%d\n", net->host, net->port);
    connected(net, fd, 1);
  } else if (fd >= 0) {
    close_socket(fd);
  }
  freeaddrinfo(result);
}

/* accepts a connection, or reads what the program sent */
static void
poll_net(Net *net) {
  unsigned char buffer[256];
  int           result, i;

  if (net->fd < 0) {
    if (net->server) {
      struct sockaddr_storage peer;
      socklen_t               length = sizeof(peer);
      int                     fd = accept(net->listen_fd, (struct sockaddr *) &peer, &length);

      if (fd >= 0) {
        char address[128] = "?";

        getnameinfo((struct sockaddr *) &peer, length, address, sizeof(address), NULL, 0, NI_NUMERICHOST);
        printf("net: connection from %s\n", address);
        connected(net, fd, 1);
      }
    } else {
      try_connect(net);
    }
    return;
  }
  if (net->count > 0)
    return;
  result = recv(net->fd, (void *) buffer, sizeof(buffer), 0);
  if (result > 0) {
    for (i = 0; i < result; i++)
      parse(net, buffer[i]);
  } else if (result == 0 || (!WOULD_BLOCK(socket_error()) && !INTERRUPTED(socket_error()))) {
    close_socket(net->fd);
    net->fd = -1;
    printf("net: connection closed\n");
  }
}

static int
net_put(Channel *channel, unsigned char c) {
  Net           *net = channel->data;
  unsigned char  bytes[2];

  poll_net(net);
  if (net->fd < 0) {
    if (net->hold && net->server) {                    // nobody here : the last characters are kept
      net->held[(net->held_head + net->held_count) % HOLD_SIZE] = c;
      if (net->held_count < HOLD_SIZE)
        net->held_count++;
      else
        net->held_head = (net->held_head + 1) % HOLD_SIZE;
    }
    return 0;
  }
  bytes[0] = c;
  if (net->telnet && c == IAC) {
    bytes[1] = IAC;
    send_bytes(net, bytes, 2);
  } else {
    send_bytes(net, bytes, 1);
  }
  return 0;
}

static int
net_count(Channel *channel) {
  Net *net = channel->data;

  poll_net(net);
  return net->count;
}

static int
net_get(Channel *channel, unsigned char *c) {
  Net *net = channel->data;

  poll_net(net);
  if (net->count == 0)
    return 0;
  *c = net->ring[net->head];
  net->head = (net->head + 1) % RING_SIZE;
  net->count--;
  return 1;
}

/* For the monitor : the sockets are kept open through an exec of em (command "machine").
 * Returns 1 if the channel is a server, with the listening socket and the connection (-1 if none). */
int
net_detach(Channel *channel, int *listen_fd, int *fd) {
  Net *net = channel->data;

  if (!net->server)
    return 0;
  *listen_fd = net->listen_fd;
  *fd        = net->fd;
  return 1;
}

/* 1 when somebody is connected (the monitor shows its prompt to a new connection) */
int
net_is_connected(Channel *channel) {
  Net *net = channel->data;

  poll_net(net);
  return net->fd >= 0;
}

static void
net_close(Channel *channel) {
  Net *net = channel->data;

  if (net->fd >= 0)
    close_socket(net->fd);
  if (net->listen_fd >= 0)
    close_socket(net->listen_fd);
  free(net);
}

static int
all_digits(const char *text) {
  if (*text == '\0')
    return 0;
  for (; *text != '\0'; text++)
    if (*text < '0' || *text > '9')
      return 0;
  return 1;
}

/* options : port[:any][:raw][:wait]   or   host:port[:raw][:wait] */
int
channel_open(Channel *channel, const char *options) {
  char   text[256];
  char  *token, *save;
  Net   *net;
  int    first = 1;

#ifdef _WIN32
  {
    WSADATA data;                                    // Winsock must be started (once per channel is fine)

    if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
      return -1;
  }
#endif
  net = calloc(1, sizeof(Net));
  if (net == NULL)
    return -1;
  net->telnet    = 1;
  net->server    = 1;
  net->listen_fd = -1;
  net->fd        = -1;
  net->adopt_listen = -1;
  net->adopt_fd     = -1;
  net->hold         = 1;
  snprintf(text, sizeof(text), "%s", options);
  for (token = strtok_r(text, ":", &save); token != NULL; token = strtok_r(NULL, ":", &save)) {
    if (strcmp(token, "raw") == 0)
      net->telnet = 0;
    else if (strcmp(token, "telnet") == 0)
      net->telnet = 1;
    else if (strcmp(token, "any") == 0)
      net->any = 1;
    else if (strcmp(token, "wait") == 0)
      net->wait = 1;
    else if (strcmp(token, "nohold") == 0)
      net->hold = -1;
    else if (strncmp(token, "lfd=", 4) == 0)           // given by the em that is replaced by an exec
      net->adopt_listen = atoi(token + 4);
    else if (strncmp(token, "fd=", 3) == 0)
      net->adopt_fd = atoi(token + 3);
    else if (all_digits(token))
      net->port = atoi(token);
    else if (first)
      snprintf(net->host, sizeof(net->host), "%s", token), net->server = 0;
    else {
      printf("net: unknown option '%s'\n", token);
      free(net);
      return -1;
    }
    first = 0;
  }
  if (net->hold < 0)
    net->hold = 0;
  if (net->port <= 0 || net->port > 65535) {
    printf("net: a port is needed (net:8000 or net:host:8000)\n");
    free(net);
    return -1;
  }
  if (net->server && net->adopt_listen >= 0) {
    // the socket is already listening : the session of the monitor goes on through an exec of em
    net->listen_fd = net->adopt_listen;
    set_nonblocking(net->listen_fd);
    if (net->adopt_fd >= 0)
      connected(net, net->adopt_fd, 0);                 // no greeting : the client was told already
  } else if (net->server) {
    struct addrinfo hints, *result;
    char            service[16];
    int             one = 1;

    /* 127.0.0.1 or ::1 (the program that runs on the same computer, or under WSL), or any address */
    if (getenv("EM_LOCAL_ONLY") != NULL)    /* em as a Windows service */
      net->any = 0;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family   = AF_INET6;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags    = AI_PASSIVE;
    snprintf(service, sizeof(service), "%d", net->port);
    if (getaddrinfo(net->any ? NULL : "::1", service, &hints, &result) != 0) {
      printf("net: cannot find the address of the server\n");
      free(net);
      return -1;
    }
    net->listen_fd = socket(AF_INET6, SOCK_STREAM, 0);
    if (net->listen_fd >= 0) {
      int zero = 0;

      reuse_address(net->listen_fd, one);
      if (net->any)
        setsockopt(net->listen_fd, IPPROTO_IPV6, IPV6_V6ONLY, (const void *) &zero, sizeof(zero));   /* IPv4 and IPv6 */
    }
#ifdef _WIN32
    /* a socket of ::1 does not take 127.0.0.1, that many telnet clients use : IPv4 for localhost */
    if (!net->any && net->listen_fd >= 0) {
      close_socket(net->listen_fd);
      net->listen_fd = -1;
    }
#endif
    if (net->listen_fd < 0 || bind(net->listen_fd, result->ai_addr, result->ai_addrlen) != 0 || listen(net->listen_fd, 1) != 0) {
      /* no IPv6 here : IPv4 */
      struct sockaddr_in address;

      if (net->listen_fd >= 0)
        close_socket(net->listen_fd);
      net->listen_fd = socket(AF_INET, SOCK_STREAM, 0);
      memset(&address, 0, sizeof(address));
      address.sin_family      = AF_INET;
      address.sin_port        = htons((uint16_t) net->port);
      address.sin_addr.s_addr = htonl(net->any ? INADDR_ANY : INADDR_LOOPBACK);
      reuse_address(net->listen_fd, one);
      if (net->listen_fd < 0 || bind(net->listen_fd, (struct sockaddr *) &address, sizeof(address)) != 0 ||
          listen(net->listen_fd, 1) != 0) {
        printf("net: port %d is not available (error %d)\n", net->port, (int) socket_error());
        if (net->listen_fd >= 0)
          close_socket(net->listen_fd);
        freeaddrinfo(result);
        free(net);
        return -1;
      }
    }
    freeaddrinfo(result);
    set_nonblocking(net->listen_fd);
    printf("net: waiting for a %s connection on port %d (%s)\n", net->telnet ? "telnet" : "raw", net->port,
           net->any ? "any address" : "localhost only");
  } else {
    printf("net: will connect to %s:%d (%s)\n", net->host, net->port, net->telnet ? "telnet" : "raw");
  }
  if (net->wait) {
    printf("net: the machine starts when the connection is made ...\n");
    fflush(stdout);
    while (net->fd < 0) {
      poll_net(net);
      if (net->fd < 0)
        usleep(100000);
    }
  }
  channel->data  = net;
  channel->Put   = net_put;
  channel->Get   = net_get;
  channel->Count = net_count;
  channel->Close = net_close;
  return 0;
}
