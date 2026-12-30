/* See watch.h. */
#include "access/watch.h"

#include "access/procs.h"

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
  const char *title;
  void (*before)(gpointer data);
  gpointer data;
};

/* What Claude Code and agy run all the time for itself. */
static const char *const own_helpers[] = { "u-lectern-hook", "claude", "agy", "rg", "git", "ps", "which", "uname" };

static void process_free(gpointer data)
{
  g_free(((Process *)data)->name);
  g_free(data);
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
  char *command = procs_command(pid);
  if (command && *command && !strstr(command, "u-lectern-hook")) {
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

  if ((process && process->seen) || !procs_read(pid, &start, &name))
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
  GArray *children = procs_children(pid);
  for (guint i = 0; i < children->len; i++)
    visit(w, g_array_index(children, int, i), reported);
  g_array_unref(children);
}

static void on_connection(int pid, const char *address, gpointer data)
{
  Watch *w = data;
  const Process *process = g_hash_table_lookup(w->processes, GINT_TO_POINTER(pid));

  if (process)
    tell(w, ACCESS_CONNECTION, pid == w->root ? w->title : process->name, address, pid == w->root ? 0 : FLAG_NETWORK);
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

  if (w->before)
    w->before(w->data);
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
    if (process && !process->seen && procs_read(GPOINTER_TO_INT(pid->data), &start, &name)) {
      if (start == process->start)
        visit(w, GPOINTER_TO_INT(pid->data), process->reported);
      g_free(name);
    }
  }
  g_list_free(known);
  g_hash_table_foreach_remove(w->processes, is_gone, NULL);
  if (w->looks++ % CONNECTIONS_EVERY == 0)
    procs_connections(w->processes, on_connection, w);
  return G_SOURCE_CONTINUE;
}

Watch *watch_new(AccessLog *log, int pid, const char *title, void (*before)(gpointer data), gpointer data)
{
  Watch *w = g_new0(Watch, 1);

  w->log = log;
  w->root = pid;
  w->title = g_intern_string(title);
  w->before = before;
  w->data = data;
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
