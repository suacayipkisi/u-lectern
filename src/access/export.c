/* See export.h. */
#ifndef _WIN32
#define _DEFAULT_SOURCE
#include <termios.h>
#include <unistd.h>
#endif

#include "access/export.h"

#include "access/store.h"

#include <openssl/crypto.h>
#include <stdio.h>
#include <string.h>

/* A line from stdin, not shown while it is typed (where the system lets that be asked for). */
static gboolean read_passphrase(char *line, int size)
{
  fputs("Passphrase: ", stderr);
#ifndef _WIN32
  struct termios before, silent;
  gboolean terminal = tcgetattr(STDIN_FILENO, &before) == 0;
  if (terminal) {
    silent = before;
    silent.c_lflag &= ~(tcflag_t)ECHO;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &silent);
  }
#endif
  gboolean ok = fgets(line, size, stdin) != NULL;
#ifndef _WIN32
  if (terminal)
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &before);
#endif
  fputc('\n', stderr);
  if (ok)
    line[strcspn(line, "\r\n")] = '\0';
  return ok;
}

int access_export(const char *path)
{
  char passphrase[1024] = "", *problem = NULL;
  GPtrArray *entries = NULL;
  gboolean intact = FALSE;
  GError *error = NULL;
  VaultKeys keys;

  if (read_passphrase(passphrase, sizeof passphrase) && store_unlock(passphrase, &keys, &error))
    entries = store_open(path, &keys, &intact, &problem, &error);
  OPENSSL_cleanse(passphrase, sizeof passphrase);
  OPENSSL_cleanse(&keys, sizeof keys);
  if (!entries) {
    g_printerr("%s: %s\n", path, error ? error->message : "no passphrase");
    g_clear_error(&error);
    return 2;
  }
  for (guint i = 0; i < entries->len; i++) {
    char *text = access_to_json(g_ptr_array_index(entries, i));
    puts(text);
    g_free(text);
  }
  g_printerr("%u entries, %s\n", entries->len, problem ? problem : "whole and unchanged");
  int status = problem ? 1 : 0;
  g_ptr_array_unref(entries);
  g_free(problem);
  return status;
}
