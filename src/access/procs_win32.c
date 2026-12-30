/* See procs.h: Windows. */
#include "access/procs.h"

#ifdef _WIN32

#include "platform/win32.h"

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

gboolean procs_read(int pid, guint64 *start, char **name)
{
  Win32Proc process;

  if (!win32_proc_read(pid, &process))
    return FALSE;
  *start = process.start;
  *name = process.name;
  return TRUE;
}

char *procs_command(int pid)
{
  return win32_proc_command(pid);
}

GArray *procs_children(int pid)
{
  return win32_proc_children(pid);
}

/* The table of TCP connections with their processes, for one address family (g_free); NULL when it fails. */
static void *read_table(ULONG family)
{
  DWORD size = 64 * 1024;
  void *table = NULL;

  for (int tries = 0; tries < 4; tries++) { /* it may grow between two calls */
    g_free(table);
    table = g_malloc(size);
    DWORD result = GetExtendedTcpTable(table, &size, FALSE, family, TCP_TABLE_OWNER_PID_CONNECTIONS, 0);
    if (result == NO_ERROR)
      return table;
    if (result != ERROR_INSUFFICIENT_BUFFER)
      break;
  }
  g_free(table);
  return NULL;
}

static void tell(GHashTable *pids, DWORD pid, const void *bytes, gboolean v6, DWORD port, ConnectionFunc func,
                 gpointer data)
{
  if (!g_hash_table_contains(pids, GINT_TO_POINTER((int)pid)))
    return;
  char *address = procs_address(bytes, v6, ntohs((u_short)port));
  if (address)
    func((int)pid, address, data);
  g_free(address);
}

void procs_connections(GHashTable *pids, ConnectionFunc func, gpointer data)
{
  MIB_TCPTABLE_OWNER_PID *v4 = read_table(AF_INET);
  MIB_TCP6TABLE_OWNER_PID *v6 = read_table(AF_INET6);

  for (DWORD i = 0; v4 && i < v4->dwNumEntries; i++)
    tell(pids, v4->table[i].dwOwningPid, &v4->table[i].dwRemoteAddr, FALSE, v4->table[i].dwRemotePort, func, data);
  for (DWORD i = 0; v6 && i < v6->dwNumEntries; i++)
    tell(pids, v6->table[i].dwOwningPid, v6->table[i].ucRemoteAddr, TRUE, v6->table[i].dwRemotePort, func, data);
  g_free(v4);
  g_free(v6);
}

#endif
