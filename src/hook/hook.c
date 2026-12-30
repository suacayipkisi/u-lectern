/*
 * u-lectern-hook: Claude Code runs it for each event with the event's JSON on stdin. It passes that on to
 * U-Lectern's socket ($ULECTERN_SOCKET) and ends. With an argument it prints that instead (an answer to Claude Code,
 * made by events_settings). Otherwise it prints nothing. It always succeeds: whatever goes wrong here,
 * Claude Code goes on as if it were not there. No library but the C one, so it starts in about a millisecond
 * (Claude Code waits for it before each piece of an answer).
 */
#ifdef _WIN32
#include <winsock2.h>
#include <afunix.h>
#include <fcntl.h>
#include <io.h>
#define read _read
#define close_socket closesocket
#else
#define _DEFAULT_SOURCE
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#define close_socket close
#define SOCKET int
#define INVALID_SOCKET (-1)
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static SOCKET connect_to(const char *path)
{
  struct sockaddr_un address = { .sun_family = AF_UNIX };
  SOCKET s;

  if (!path || strlen(path) >= sizeof address.sun_path)
    return INVALID_SOCKET;
  memcpy(address.sun_path, path, strlen(path) + 1);
  s = socket(AF_UNIX, SOCK_STREAM, 0);
  if (s == INVALID_SOCKET)
    return s;
#ifdef _WIN32
  DWORD wait = 1000;
#else
  struct timeval wait = { .tv_sec = 1 };
#endif
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, (const char *)&wait, sizeof wait);
  if (connect(s, (struct sockaddr *)&address, sizeof address) != 0) {
    close_socket(s);
    return INVALID_SOCKET;
  }
  return s;
}

int main(int argc, char **argv)
{
  static char piece[65536];
  SOCKET s;
  int n;

#ifdef _WIN32
  WSADATA data;
  WSAStartup(MAKEWORD(2, 2), &data);
  _setmode(0, _O_BINARY);
#endif
  if (argc > 1)
    puts(argv[1]);
  s = argc > 1 ? INVALID_SOCKET : connect_to(getenv("ULECTERN_SOCKET"));
  while ((n = (int)read(0, piece, sizeof piece)) > 0) { /* to its end also without u-lectern: no broken pipe */
    for (int sent = 0; s != INVALID_SOCKET && sent < n;) {
#ifdef MSG_NOSIGNAL
      int m = (int)send(s, piece + sent, (size_t)(n - sent), MSG_NOSIGNAL);
#else
      int m = send(s, piece + sent, n - sent, 0);
#endif
      if (m <= 0) {
        close_socket(s);
        s = INVALID_SOCKET;
      } else {
        sent += m;
      }
    }
  }
  if (s != INVALID_SOCKET)
    close_socket(s);
  return 0;
}
