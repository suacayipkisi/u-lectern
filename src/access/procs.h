/* The system's processes and connections: /proc on Linux (procs.c), Toolhelp and IP Helper on Windows
 * (procs_win32.c). */
#pragma once

#include <glib.h>

/* A process's start time (a pid used again is another process) and name (g_free); FALSE when it is gone. */
gboolean procs_read(int pid, guint64 *start, char **name);
/* Its command line (g_free), or NULL. */
char *procs_command(int pid);
/* The pids it started that still run, as ints. */
GArray *procs_children(int pid);

/* Each address ("1.2.3.4:443") a process that is a key of pids is connected to, not this computer's own. */
typedef void (*ConnectionFunc)(int pid, const char *address, gpointer data);
void procs_connections(GHashTable *pids, ConnectionFunc func, gpointer data);

/* An address as text, NULL for this computer's own: bytes as they go over the wire, 4 or 16 of them. */
char *procs_address(const guint8 *bytes, gboolean v6, guint port);
