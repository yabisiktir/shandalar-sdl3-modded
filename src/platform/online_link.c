#include "platform/online_link.h"
#include "platform/online_ws.h"

#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <sys/system_properties.h>
#endif

#define FRAME_HEADER 5 /* uint32 length, big-endian, then uint8 type */

static int s_listener = -1;
static int s_peer = -1;
static int s_hosting;
static int s_connecting;
static struct sockaddr_in s_address;
static uint8_t s_header[FRAME_HEADER];
static uint32_t s_header_read;
static uint32_t s_body_read;
/* Through the relay instead: the other player is there once it says "peer". */
static int s_relay;
static int s_paired;
static char s_chosen[320];
static char s_token[33] = "00000000000000000000000000000000";

void online_link_set_spec(const char *spec)
{
  snprintf(s_chosen, sizeof(s_chosen), "%s", spec != NULL ? spec : "");
}

void online_link_set_token(const char *token)
{
  snprintf(s_token, sizeof(s_token), "%s", token);
}

const char *online_link_spec(void)
{
  if (s_chosen[0] != '\0')
    return s_chosen;
  const char *spec = getenv("SHANDALAR_ONLINE");
#ifdef __ANDROID__
  static char property[PROP_VALUE_MAX];
  if ((spec == NULL || *spec == '\0') &&
      __system_property_get("debug.shandalar.online", property) > 0)
    spec = property;
#endif
  return spec != NULL && *spec != '\0' ? spec : NULL;
}

static int set_nonblocking(int fd)
{
  int flags = fcntl(fd, F_GETFL, 0);
  return flags >= 0 && fcntl(fd, F_SETFL, flags | O_NONBLOCK) == 0;
}

static void tune_peer(int fd)
{
  int one = 1;
  setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof(one));
#ifdef SO_NOSIGPIPE
  setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof(one));
#endif
}

static int start_connect(void)
{
  s_peer = socket(AF_INET, SOCK_STREAM, 0);
  if (s_peer < 0 || !set_nonblocking(s_peer))
    return 0;
  tune_peer(s_peer);
  if (connect(s_peer, (struct sockaddr *)&s_address, sizeof(s_address)) == 0)
    return 1;
  if (errno == EINPROGRESS)
  {
    s_connecting = 1;
    return 1;
  }
  close(s_peer);
  s_peer = -1;
  return 0;
}

#if !defined(__APPLE__) && !defined(__ANDROID__)
/* No WebSocket for this platform yet. */
int online_ws_open(const char *url) { (void)url; return 0; }
int online_ws_send(uint8_t type, const void *data, uint32_t size) { (void)type; (void)data; (void)size; return 0; }
int online_ws_take(int *is_text, uint8_t *type, void *data, uint32_t capacity, uint32_t *size)
{
  (void)is_text; (void)type; (void)data; (void)capacity; (void)size;
  return -1;
}
void online_ws_close(void) {}
#endif

/* Unencrypted only as far as this machine, or the Android emulator's name for
 * the machine it runs on. */
static int is_local(const char *address)
{
  static const char *const names[] = {"127.0.0.1", "localhost", "10.0.2.2"};
  size_t index;
  for (index = 0; index < sizeof(names) / sizeof(names[0]); ++index)
  {
    size_t length = strlen(names[index]);
    if (strncmp(address, names[index], length) == 0 && (address[length] == ':' || address[length] == '/'))
      return 1;
  }
  return 0;
}

static int start_relay(const char *url)
{
  char full[320];
  if (strncmp(url, "ws://", 5) == 0 && !is_local(url + 5))
    return 0;
  if (snprintf(full, sizeof(full), "%s?role=%s&token=%s", url, s_hosting ? "host" : "guest", s_token) >=
      (int)sizeof(full))
    return 0;
  s_relay = 1;
  return online_ws_open(full);
}

int online_link_start(const char *spec)
{
  char text[64];
  char *address = NULL;
  char *port;
  char *rest;
  long number;
  int one = 1;

  online_link_close();
  if (spec == NULL)
    return 0;
  if (strncmp(spec, "host:", 5) == 0)
    s_hosting = 1;
  else if (strncmp(spec, "join:", 5) == 0)
    s_hosting = 0;
  else
    return 0;
  if (strncmp(spec + 5, "ws://", 5) == 0 || strncmp(spec + 5, "wss://", 6) == 0)
    return start_relay(spec + 5);
  if (strlen(spec) >= sizeof(text))
    return 0;
  strcpy(text, spec + 5);
  port = strrchr(text, ':');
  if (port != NULL)
  {
    *port++ = '\0';
    address = text;
  }
  else
    port = text;
  number = strtol(port, &rest, 10);
  if (number < 1 || number > 65535 || *rest != '\0' || (!s_hosting && address == NULL))
    return 0;
  memset(&s_address, 0, sizeof(s_address));
  s_address.sin_family = AF_INET;
  s_address.sin_port = htons((uint16_t)number);
  /* A host listens to this machine only, unless an address is named. */
  if (inet_pton(AF_INET, address != NULL ? address : "127.0.0.1", &s_address.sin_addr) != 1)
    return 0;
  if (!s_hosting)
    return start_connect();

  s_listener = socket(AF_INET, SOCK_STREAM, 0);
  if (s_listener < 0)
    return 0;
  setsockopt(s_listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof(one));
  if (!set_nonblocking(s_listener) ||
      bind(s_listener, (struct sockaddr *)&s_address, sizeof(s_address)) != 0 ||
      listen(s_listener, 1) != 0)
  {
    online_link_close();
    return 0;
  }
  return 1;
}

int online_link_is_host(void) { return s_hosting; }

/* The relay speaks before it passes anything on, so nothing of the other
 * player's can be waiting until "peer" has been read. */
static int poll_relay(void)
{
  char text[16];
  uint8_t type;
  uint32_t size;
  int is_text = 0;
  int state;
  if (s_paired)
    return 1;
  state = online_ws_take(&is_text, &type, text, sizeof(text), &size);
  if (state <= 0)
    return state;
  /* "gone" can still arrive for someone who was never met. */
  if (!is_text || size != 4 || memcmp(text, "peer", 4) != 0)
    return 0;
  s_paired = 1;
  return 1;
}

static int receive_relay(uint8_t *type, void *data, uint32_t capacity, uint32_t *size)
{
  int is_text = 0;
  int state = s_paired ? online_ws_take(&is_text, type, data, capacity, size) : 0;
  if (state < 0)
  {
    online_link_close();
    return -1;
  }
  /* Its only word after "peer" is that the other player has gone. */
  if (state == 1 && is_text)
  {
    s_paired = 0;
    return ONLINE_PEER_LEFT;
  }
  return state;
}

int online_link_poll(void)
{
  if (s_relay)
    return poll_relay();
  if (s_hosting && s_peer < 0)
  {
    if (s_listener < 0)
      return -1;
    s_peer = accept(s_listener, NULL, NULL);
    if (s_peer < 0)
      return 0;
    if (!set_nonblocking(s_peer))
      return -1;
    tune_peer(s_peer);
    /* One duel, one guest. */
    close(s_listener);
    s_listener = -1;
    return 1;
  }
  if (s_connecting)
  {
    struct pollfd ready = {s_peer, POLLOUT, 0};
    int error = 0;
    socklen_t length = sizeof(error);
    if (poll(&ready, 1, 0) <= 0)
      return 0;
    getsockopt(s_peer, SOL_SOCKET, SO_ERROR, &error, &length);
    s_connecting = 0;
    if (error != 0)
    {
      /* The host is not up yet: try again on the next poll. */
      close(s_peer);
      s_peer = -1;
    }
    else
      return 1;
  }
  if (!s_hosting && s_peer < 0)
  {
    static unsigned attempts;
    if ((++attempts % 50) == 0 && !start_connect())
      return -1;
    return 0;
  }
  return s_peer >= 0 ? 1 : -1;
}

static int write_all(const void *data, size_t size)
{
  const uint8_t *next = data;
  while (size > 0)
  {
#ifdef MSG_NOSIGNAL
    ssize_t sent = send(s_peer, next, size, MSG_NOSIGNAL);
#else
    ssize_t sent = send(s_peer, next, size, 0);
#endif
    if (sent > 0)
    {
      next += sent;
      size -= (size_t)sent;
    }
    else if (sent < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
    {
      struct pollfd ready = {s_peer, POLLOUT, 0};
      if (poll(&ready, 1, 2000) <= 0)
        return 0;
    }
    else
      return 0;
  }
  return 1;
}

int online_link_send(uint8_t type, const void *data, uint32_t size)
{
  uint8_t header[FRAME_HEADER] = {(uint8_t)(size >> 24), (uint8_t)(size >> 16),
                                  (uint8_t)(size >> 8), (uint8_t)size, type};
  if (s_relay)
  {
    if (!s_paired)
      return 0; /* nobody there to hear it; the link is fine */
    if (online_ws_send(type, data, size))
      return 1;
    online_link_close();
    return 0;
  }
  if (s_peer < 0 || s_connecting)
    return 0;
  if (write_all(header, sizeof(header)) && (size == 0 || write_all(data, size)))
    return 1;
  online_link_close();
  return 0;
}

/* Reads what has arrived into [done, size); 1 when complete. */
static int fill(uint8_t *buffer, uint32_t *done, uint32_t size)
{
  while (*done < size)
  {
    ssize_t got = recv(s_peer, buffer + *done, size - *done, 0);
    if (got > 0)
      *done += (uint32_t)got;
    else if (got < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR))
      return 0;
    else
      return -1;
  }
  return 1;
}

int online_link_receive(uint8_t *type, void *data, uint32_t capacity, uint32_t *size)
{
  uint32_t length;
  int state;

  if (s_relay)
    return receive_relay(type, data, capacity, size);
  if (s_peer < 0 || s_connecting)
    return -1;
  state = fill(s_header, &s_header_read, FRAME_HEADER);
  if (state == 1)
  {
    length = (uint32_t)s_header[0] << 24 | (uint32_t)s_header[1] << 16 |
             (uint32_t)s_header[2] << 8 | s_header[3];
    if (length > capacity)
      state = -1;
    else
      state = fill(data, &s_body_read, length);
    if (state == 1)
    {
      *type = s_header[4];
      *size = length;
      s_header_read = s_body_read = 0;
    }
  }
  if (state < 0)
    online_link_close();
  return state;
}

void online_link_close(void)
{
  if (s_relay)
    online_ws_close();
  s_relay = s_paired = 0;
  if (s_peer >= 0)
    close(s_peer);
  if (s_listener >= 0)
    close(s_listener);
  s_peer = s_listener = -1;
  s_connecting = 0;
  s_header_read = s_body_read = 0;
}
