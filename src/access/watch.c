/* See watch.h. */
#include "access/watch.h"

#ifdef __linux__

#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOOK_MS 250
#define CONNECTIONS_EVERY 2 /* looks */
#define START_LOOKS 40      /* the first ten seconds: MCP servers start then */

typedef struct {
  guint64 start; /* clock ticks after boot: a pid used again is another process */
  gboolean reported;
  gboolean seen; /* in this look */
  char *name;
} Process;

struct Watch {
  AccessLog *log;
  int root;
  guint timer, looks;
  GHashTable *processes; /* pid -> Process: also those whose parent ended, which left the tree */
  GHashTable *told;      /* what was entered already, so each shows once */
  char *session;
};

/* What Claude Code runs all the time for itself. */
static const char *const own_helpers[] = { "ulaude-hook", "claude", "rg", "git", "ps", "which", "uname" };

static void process_free(gpointer data)
{
  g_free(((Process *)data)->name);
  g_free(data);
}

static char *proc_text(int pid, const char *file, gsize *size)
{
  char path[64], *text = NULL;

  g_snprintf(path, sizeof path, "/proc/%d/%s", pid, file);
  return g_file_get_contents(path, &text, size, NULL) ? text : NULL;
}

/* A process's start time and name; FALSE when it is gone. */
static gboolean read_stat(int pid, guint64 *start, char **name)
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

static char *command_of(int pid)
{
  gsize size = 0;
  char *text = proc_text(pid, "cmdline", &size);

  for (gsize i = 0; text && i + 1 < size; i++)
    if (!text[i])
      text[i] = ' ';
  return text;
}

/* Enters something once a session. */
static void tell(Watch *w, AccessKind kind, const char *name, const char *detail, AccessFlags flags)
{
  char *key = g_strdup_printf("%d\n%s\n%s", kind, name, detail);

  if (g_hash_table_add(w->told, key))
    access_log_seen(w->log, kind, name, detail, flags);
}

static void on_new_process(Watch *w, int pid, const Process *process)
{
  gboolean helper = pid == w->root;

  for (gsize i = 0; i < G_N_ELEMENTS(own_helpers); i++)
    helper |= strcmp(process->name, own_helpers[i]) == 0;
  if (process->reported || helper)
    return;
  char *command = command_of(pid);
  if (command && *command && !strstr(command, "ulaude-hook")) {
    AccessFlags flags = rules_command(access_log_rules(w->log), command);
    /* started through /proc/self/exe: its own first argument says more than "exe" */
    char *first = g_strndup(command, strcspn(command, " ")), *name = g_path_get_basename(first);
    tell(w, ACCESS_PROCESS, strcmp(process->name, "exe") == 0 ? name : process->name, command,
         flags | (w->looks > START_LOOKS ? FLAG_UNREPORTED : 0));
    g_free(name);
    g_free(first);
  }
  g_free(command);
}

/* pid and what it started, each looked at once a look. */
static void visit(Watch *w, int pid, gboolean parent_reported)
{
  Process *process = g_hash_table_lookup(w->processes, GINT_TO_POINTER(pid));
  guint64 start;
  char *name;

  if ((process && process->seen) || !read_stat(pid, &start, &name))
    return;
  if (!process || process->start != start) {
    process = g_new0(Process, 1);
    process->start = start;
    process->name = name;
    process->reported = pid != w->root && (parent_reported || access_log_busy(w->log));
    g_hash_table_replace(w->processes, GINT_TO_POINTER(pid), process);
    process->seen = TRUE;
    on_new_process(w, pid, process);
  } else if (strcmp(process->name, name) != 0) { /* it became another program (exec) */
    g_free(process->name);
    process->name = name;
    process->seen = TRUE;
    on_new_process(w, pid, process);
  } else {
    g_free(name);
    process->seen = TRUE;
  }
  gboolean reported = process->reported;
  char path[64];
  g_snprintf(path, sizeof path, "/proc/%d/task", pid);
  GDir *tasks = g_dir_open(path, 0, NULL);
  for (const char *task; tasks && (task = g_dir_read_name(tasks));) {
    char *file = g_strdup_printf("task/%s/children", task), *children = proc_text(pid, file, NULL);
    char **pids = g_strsplit(children ? children : "", " ", -1);
    for (int i = 0; pids[i]; i++)
      if (g_ascii_isdigit(*pids[i]))
        visit(w, atoi(pids[i]), reported);
    g_strfreev(pids);
    g_free(children);
    g_free(file);
  }
  if (tasks)
    g_dir_close(tasks);
}

/* Connections ---------------------------------------------------------------------------------- */

/* An address of /proc/net/tcp(6) ("0100007F:1F90": 32-bit words in the machine's order) as text; NULL for
 * this computer's own. */
static char *address_text(const char *hex)
{
  const char *colon = strchr(hex, ':');
  gsize words = colon ? (gsize)(colon - hex) / 8 : 0;
  guint32 raw[4] = { 0 };
  char *text = NULL;

  if (words != 1 && words != 4)
    return NULL;
  for (gsize i = 0; i < words; i++) {
    char word[9] = { 0 };
    memcpy(word, hex + 8 * i, 8);
    raw[i] = (guint32)g_ascii_strtoull(word, NULL, 16);
  }
  GInetAddress *address;
  if (words == 4 && !raw[0] && !raw[1] && raw[2] == GUINT32_TO_BE(0xFFFF)) /* IPv4 in IPv6 */
    address = g_inet_address_new_from_bytes((const guint8 *)&raw[3], G_SOCKET_FAMILY_IPV4);
  else
    address =
        g_inet_address_new_from_bytes((const guint8 *)raw, words == 1 ? G_SOCKET_FAMILY_IPV4 : G_SOCKET_FAMILY_IPV6);
  if (!g_inet_address_get_is_loopback(address) && !g_inet_address_get_is_any(address)) {
    char *ip = g_inet_address_to_string(address);
    text = g_strdup_printf(strchr(ip, ':') ? "[%s]:%u" : "%s:%u", ip, (guint)g_ascii_strtoull(colon + 1, NULL, 16));
    g_free(ip);
  }
  g_object_unref(address);
  return text;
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

static void look_at_connections(Watch *w)
{
  GHashTable *connections = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
  GHashTableIter iter;
  gpointer key, value;

  read_connections(connections, "/proc/net/tcp");
  read_connections(connections, "/proc/net/tcp6");
  g_hash_table_iter_init(&iter, w->processes);
  while (g_hash_table_size(connections) && g_hash_table_iter_next(&iter, &key, &value)) {
    const Process *process = value;
    char path[96];
    g_snprintf(path, sizeof path, "/proc/%d/fd", GPOINTER_TO_INT(key));
    GDir *files = g_dir_open(path, 0, NULL);
    for (const char *file; files && (file = g_dir_read_name(files));) {
      char *link = g_build_filename(path, file, NULL), *target = g_file_read_link(link, NULL);
      if (target && g_str_has_prefix(target, "socket:[")) {
        target[strlen(target) - 1] = '\0';
        const char *address = g_hash_table_lookup(connections, target + 8);
        if (address)
          tell(w, ACCESS_CONNECTION, GPOINTER_TO_INT(key) == w->root ? "Claude Code" : process->name, address,
               GPOINTER_TO_INT(key) == w->root ? 0 : FLAG_NETWORK);
      }
      g_free(target);
      g_free(link);
    }
    if (files)
      g_dir_close(files);
  }
  g_hash_table_destroy(connections);
}

static gboolean is_gone(gpointer key G_GNUC_UNUSED, gpointer value, gpointer data G_GNUC_UNUSED)
{
  return !((Process *)value)->seen;
}

static gboolean look(gpointer data)
{
  Watch *w = data;
  GList *known = g_hash_table_get_keys(w->processes);
  GHashTableIter iter;
  gpointer value;

  if (g_strcmp0(w->session, access_log_session(w->log)) != 0) { /* another session: its own list */
    g_set_str(&w->session, access_log_session(w->log));
    g_hash_table_remove_all(w->told);
  }
  g_hash_table_iter_init(&iter, w->processes);
  while (g_hash_table_iter_next(&iter, NULL, &value))
    ((Process *)value)->seen = FALSE;
  visit(w, w->root, FALSE);
  for (GList *pid = known; pid; pid = pid->next) { /* those whose parent ended */
    Process *process = g_hash_table_lookup(w->processes, pid->data);
    guint64 start;
    char *name;
    if (process && !process->seen && read_stat(GPOINTER_TO_INT(pid->data), &start, &name)) {
      if (start == process->start)
        visit(w, GPOINTER_TO_INT(pid->data), process->reported);
      g_free(name);
    }
  }
  g_list_free(known);
  g_hash_table_foreach_remove(w->processes, is_gone, NULL);
  if (w->looks++ % CONNECTIONS_EVERY == 0)
    look_at_connections(w);
  return G_SOURCE_CONTINUE;
}

gboolean watch_available(void)
{
  return g_file_test("/proc/self/task", G_FILE_TEST_IS_DIR);
}

Watch *watch_new(AccessLog *log, int pid)
{
  Watch *w = g_new0(Watch, 1);

  w->log = log;
  w->root = pid;
  w->processes = g_hash_table_new_full(NULL, NULL, NULL, process_free);
  w->told = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  w->timer = g_timeout_add(LOOK_MS, look, w);
  return w;
}

void watch_free(Watch *w)
{
  if (!w)
    return;
  g_source_remove(w->timer);
  g_hash_table_destroy(w->processes);
  g_hash_table_destroy(w->told);
  g_free(w->session);
  g_free(w);
}

#else /* not Linux */

gboolean watch_available(void)
{
  return FALSE;
}

Watch *watch_new(AccessLog *log G_GNUC_UNUSED, int pid G_GNUC_UNUSED)
{
  return NULL;
}

void watch_free(Watch *watch G_GNUC_UNUSED)
{
}

#endif
