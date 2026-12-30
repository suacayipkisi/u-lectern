/* See procs.h: Linux's /proc. */
#include "access/procs.h"

#ifdef __linux__

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static char *proc_text(int pid, const char *file, gsize *size)
{
  char path[64], *text = NULL;

  g_snprintf(path, sizeof path, "/proc/%d/%s", pid, file);
  return g_file_get_contents(path, &text, size, NULL) ? text : NULL;
}

/* A process's start time and name; FALSE when it is gone. */
gboolean procs_read(int pid, guint64 *start, char **name)
{
  char *text = proc_text(pid, "stat", NULL), *open = text ? strchr(text, '(') : NULL;
  char *close = text ? strrchr(text, ')') : NULL;
  gboolean ok = FALSE;

  if (open && close && close > open) {
    char **fields = g_strsplit(close + 2, " ", 21); /* from the 3rd field on; the 22nd is the start time */
    if (g_strv_length(fields) > 19) {
      *start = g_ascii_strtoull(fields[19], NULL, 10);
      *name = g_strndup(open + 1, (gsize)(close - open) - 1);
      ok = TRUE;
    }
    g_strfreev(fields);
  }
  g_free(text);
  return ok;
}

char *procs_command(int pid)
{
  gsize size = 0;
  char *text = proc_text(pid, "cmdline", &size);

  for (gsize i = 0; text && i + 1 < size; i++)
    if (!text[i])
      text[i] = ' ';
  return text;
}

GArray *procs_children(int pid)
{
  GArray *pids = g_array_new(FALSE, FALSE, sizeof(int));
  char path[64];

  g_snprintf(path, sizeof path, "/proc/%d/task", pid);
  GDir *tasks = g_dir_open(path, 0, NULL);
  for (const char *task; tasks && (task = g_dir_read_name(tasks));) {
    char *file = g_strdup_printf("task/%s/children", task), *children = proc_text(pid, file, NULL);
    char **words = g_strsplit(children ? children : "", " ", -1);
    for (int i = 0; words[i]; i++) {
      int child = atoi(words[i]);
      if (child > 0)
        g_array_append_val(pids, child);
    }
    g_strfreev(words);
    g_free(children);
    g_free(file);
  }
  if (tasks)
    g_dir_close(tasks);
  return pids;
}

/* An address of /proc/net/tcp(6) ("0100007F:1F90": 32-bit words in the machine's order) as text. */
static char *address_text(const char *hex)
{
  const char *colon = strchr(hex, ':');
  gsize words = colon ? (gsize)(colon - hex) / 8 : 0;
  guint32 raw[4] = { 0 };

  if (words != 1 && words != 4)
    return NULL;
  for (gsize i = 0; i < words; i++) {
    char word[9] = { 0 };
    memcpy(word, hex + 8 * i, 8);
    raw[i] = (guint32)g_ascii_strtoull(word, NULL, 16);
  }
  return procs_address((const guint8 *)raw, words == 4, (guint)g_ascii_strtoull(colon + 1, NULL, 16));
}

/* Socket inode -> where it is connected to. */
static void read_connections(GHashTable *connections, const char *path)
{
  char *text;

  if (!g_file_get_contents(path, &text, NULL, NULL))
    return;
  char **lines = g_strsplit(text, "\n", -1);
  for (int i = 1; lines[0] && lines[i]; i++) {
    char local[64], remote[64], inode[32];
    unsigned state;
    if (sscanf(lines[i], " %*[^:]: %63s %63s %x %*s %*s %*s %*s %*s %31s", local, remote, &state, inode) == 4 &&
        (state == 1 || state == 2)) { /* established, or being made */
      char *address = address_text(remote);
      if (address)
        g_hash_table_replace(connections, g_strdup(inode), address);
    }
  }
  g_strfreev(lines);
  g_free(text);
}

void procs_connections(GHashTable *pids, ConnectionFunc func, gpointer data)
{
  GHashTable *connections = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
  GHashTableIter iter;
  gpointer key;

  read_connections(connections, "/proc/net/tcp");
  read_connections(connections, "/proc/net/tcp6");
  g_hash_table_iter_init(&iter, pids);
  while (g_hash_table_size(connections) && g_hash_table_iter_next(&iter, &key, NULL)) {
    char path[96];
    g_snprintf(path, sizeof path, "/proc/%d/fd", GPOINTER_TO_INT(key));
    GDir *files = g_dir_open(path, 0, NULL);
    for (const char *file; files && (file = g_dir_read_name(files));) {
      char *link = g_build_filename(path, file, NULL), *target = g_file_read_link(link, NULL);
      if (target && g_str_has_prefix(target, "socket:[")) {
        target[strlen(target) - 1] = '\0';
        const char *address = g_hash_table_lookup(connections, target + strlen("socket:["));
        if (address)
          func(GPOINTER_TO_INT(key), address, data);
      }
      g_free(target);
      g_free(link);
    }
    if (files)
      g_dir_close(files);
  }
  g_hash_table_destroy(connections);
}

#endif
