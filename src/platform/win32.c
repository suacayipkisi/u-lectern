/*
 * What the program needs from Windows (see win32.h): processes from a Toolhelp snapshot, paths, the console.
 */
#include <glib.h>
#ifdef G_OS_WIN32

#include "platform/win32.h"

#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <string.h>
#include <tlhelp32.h>

/* Processes -------------------------------------------------------------------------------------- */

/* When the process started; 0 when it cannot be read. */
static ULONGLONG start_time(HANDLE process)
{
  FILETIME created, exited, kernel, user;

  if (!process || !GetProcessTimes(process, &created, &exited, &kernel, &user))
    return 0;
  return ((ULONGLONG)created.dwHighDateTime << 32) | created.dwLowDateTime;
}

/* e's process, opened, when it is a child of pid, which started at since; else NULL. Windows gives an ended
 * process's pid to a new one, but its children keep naming it as their parent: those started before the new
 * one and are any program at all. A console host is left out: it ends with its console process, and the
 * shell keeps its own. */
static HANDLE open_child(const PROCESSENTRY32W *e, DWORD pid, ULONGLONG since, DWORD access)
{
  if (since == 0 || e->th32ParentProcessID != pid || e->th32ProcessID == pid ||
      _wcsicmp(e->szExeFile, L"conhost.exe") == 0)
    return NULL;
  HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | access, FALSE, e->th32ProcessID);
  if (h && start_time(h) < since) {
    CloseHandle(h);
    h = NULL;
  }
  return h;
}

/* The descendants of pid, which started at since, children before their own children, in out: open handles,
 * so that no pid of theirs goes to another process meanwhile. */
static void add_descendants(HANDLE snap, DWORD pid, ULONGLONG since, GArray *out, int depth)
{
  PROCESSENTRY32W e = { .dwSize = sizeof e };

  if (depth > 64 || !Process32FirstW(snap, &e))
    return;
  GArray *children = g_array_new(FALSE, FALSE, sizeof(HANDLE));
  do {
    HANDLE h = open_child(&e, pid, since, PROCESS_TERMINATE);
    if (h)
      g_array_append_val(children, h);
  } while (Process32NextW(snap, &e));
  for (guint i = 0; i < children->len; i++) {
    HANDLE child = g_array_index(children, HANDLE, i);
    g_array_append_val(out, child);
    add_descendants(snap, GetProcessId(child), start_time(child), out, depth + 1);
  }
  g_array_unref(children);
}

static void kill_descendants(DWORD pid)
{
  HANDLE parent = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  HANDLE snap = parent ? CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) : INVALID_HANDLE_VALUE;

  if (snap != INVALID_HANDLE_VALUE) {
    GArray *all = g_array_new(FALSE, FALSE, sizeof(HANDLE));
    add_descendants(snap, pid, start_time(parent), all, 0);
    CloseHandle(snap);
    for (guint i = all->len; i-- > 0;) { /* the deepest first, so none starts a new one meanwhile */
      HANDLE h = g_array_index(all, HANDLE, i);
      TerminateProcess(h, 1);
      CloseHandle(h);
    }
    g_array_unref(all);
  }
  if (parent)
    CloseHandle(parent);
}

static void end_process(DWORD pid)
{
  HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, pid);

  if (h) {
    TerminateProcess(h, 1);
    CloseHandle(h);
  }
}

/* Reading processes ------------------------------------------------------------------------------ */

typedef struct {
  DWORD ppid, threads;
  char *name;
} Entry;

static void entry_free(gpointer data)
{
  Entry *e = data;

  g_free(e->name);
  g_free(e);
}

/* Every process (pid -> Entry *) from one Toolhelp snapshot, taken again when it is over 200 ms old (or
 * fresh is set): a look reads each process and its children, all from the same moment. */
static GHashTable *snapshot(gboolean fresh)
{
  /* one per thread */
  static thread_local GHashTable *table;
  static thread_local gint64 taken;
  gint64 now = g_get_monotonic_time();

  if (table && !fresh && now - taken < 200 * 1000)
    return table;
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snap == INVALID_HANDLE_VALUE)
    return table;
  g_clear_pointer(&table, g_hash_table_unref);
  table = g_hash_table_new_full(g_direct_hash, g_direct_equal, NULL, entry_free);
  PROCESSENTRY32W pe = { .dwSize = sizeof pe };
  for (BOOL more = Process32FirstW(snap, &pe); more; more = Process32NextW(snap, &pe)) {
    Entry *e = g_new(Entry, 1);
    e->ppid = pe.th32ParentProcessID;
    e->threads = pe.cntThreads;
    e->name = g_utf16_to_utf8((const gunichar2 *)pe.szExeFile, -1, NULL, NULL, NULL);
    if (e->name && strlen(e->name) > 4 && g_ascii_strcasecmp(e->name + strlen(e->name) - 4, ".exe") == 0)
      e->name[strlen(e->name) - 4] = '\0';
    g_hash_table_insert(table, GINT_TO_POINTER((int)pe.th32ProcessID), e);
  }
  CloseHandle(snap);
  taken = now;
  return table;
}

static unsigned long long hundredths(FILETIME t)
{
  return (((unsigned long long)t.dwHighDateTime << 32) | t.dwLowDateTime) / 100000;
}

int win32_proc_read(int pid, Win32Proc *out)
{
  HANDLE h = pid > 0 ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid) : NULL;
  FILETIME created, exited, kernel, user;
  DWORD code = 0;

  if (!h)
    return FALSE;
  gboolean ok = GetExitCodeProcess(h, &code) && code == STILL_ACTIVE;
  GHashTable *table = ok ? snapshot(FALSE) : NULL;
  Entry *e = table ? g_hash_table_lookup(table, GINT_TO_POINTER(pid)) : NULL;
  /* started since the snapshot (a terminal's program, read as it starts, 200 ms after another): its
   * children were never seen */
  if (ok && !e && (table = snapshot(TRUE)))
    e = g_hash_table_lookup(table, GINT_TO_POINTER(pid));
  ok = ok && e && GetProcessTimes(h, &created, &exited, &kernel, &user);
  if (ok) {
    PROCESS_MEMORY_COUNTERS_EX mem = { .cb = sizeof mem };
    out->pid = pid;
    out->ppid = (int)e->ppid;
    out->threads = (int)e->threads;
    out->start = hundredths(created);
    out->used = hundredths(kernel) + hundredths(user);
    gboolean counted = K32GetProcessMemoryInfo(h, (PROCESS_MEMORY_COUNTERS *)&mem, sizeof mem);
    out->rss = counted ? mem.WorkingSetSize : 0;
    out->private_bytes = counted ? mem.PrivateUsage : 0;
    out->name = g_strdup(e->name ? e->name : "?");
  }
  CloseHandle(h);
  return ok;
}

/* A process whose parent's pid was taken by a newer process is not that one's child: it started
 * before it. */
GArray *win32_proc_children(int pid)
{
  GArray *pids = g_array_new(FALSE, FALSE, sizeof(int));
  GHashTable *table = snapshot(FALSE);
  Win32Proc parent = { 0 };
  GHashTableIter iter;
  gpointer key, value;

  if (!table || !win32_proc_read(pid, &parent))
    return pids;
  g_free(parent.name);
  g_hash_table_iter_init(&iter, table);
  while (g_hash_table_iter_next(&iter, &key, &value)) {
    Entry *e = value;
    int child = GPOINTER_TO_INT(key);
    Win32Proc c = { 0 };
    if ((int)e->ppid != pid || child == pid || (e->name && g_ascii_strcasecmp(e->name, "conhost") == 0))
      continue;
    if (win32_proc_read(child, &c) && c.start >= parent.start)
      g_array_append_val(pids, child);
    g_free(c.name);
  }
  return pids;
}

typedef struct {
  USHORT Length, MaximumLength;
  PWSTR Buffer;
} UNICODE_STRING_LIKE;

/* The command line through NtQueryInformationProcess (ProcessCommandLineInformation, Windows 8.1 and
 * later), which needs no more access than reading the process's times. */
char *win32_proc_command(int pid)
{
  typedef LONG(NTAPI * Query)(HANDLE, ULONG, PVOID, ULONG, PULONG);
  static Query query;
  static gboolean looked;

  if (!looked) {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    query = ntdll ? (Query)(void *)GetProcAddress(ntdll, "NtQueryInformationProcess") : NULL;
    looked = TRUE;
  }
  HANDLE h = query ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid) : NULL;
  if (!h)
    return NULL;
  ULONG size = 0;
  char *text = NULL;
  query(h, 60, NULL, 0, &size);
  if (size > 0 && size < 1024 * 1024) {
    guint8 *buf = g_malloc0(size);
    if (query(h, 60, buf, size, &size) >= 0) {
      /* a UNICODE_STRING: its length in bytes, then a pointer to the text right after it */
      const UNICODE_STRING_LIKE *us = (const UNICODE_STRING_LIKE *)buf;
      if (us->Buffer && us->Length > 0)
        text = g_utf16_to_utf8((const gunichar2 *)us->Buffer, us->Length / 2, NULL, NULL, NULL);
    }
    g_free(buf);
  }
  CloseHandle(h);
  return text;
}

int win32_first_child(int pid)
{
  HANDLE parent = pid > 0 ? OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, (DWORD)pid) : NULL;
  HANDLE snap = parent ? CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0) : INVALID_HANDLE_VALUE;
  PROCESSENTRY32W e = { .dwSize = sizeof e };
  int found = 0;

  if (snap != INVALID_HANDLE_VALUE) {
    ULONGLONG since = start_time(parent);
    for (BOOL more = Process32FirstW(snap, &e); more && !found; more = Process32NextW(snap, &e)) {
      HANDLE h = open_child(&e, (DWORD)pid, since, 0);
      if (h) {
        found = (int)e.th32ProcessID;
        CloseHandle(h);
      }
    }
    CloseHandle(snap);
  }
  if (parent)
    CloseHandle(parent);
  return found;
}

void win32_kill_tree(int pid)
{
  if (pid <= 0)
    return;
  kill_descendants((DWORD)pid);
  end_process((DWORD)pid);
}

/* Paths ------------------------------------------------------------------------------------------ */

/* Also the drive in capitals: language servers write file:///c:/..., Windows itself C:\... */
char *win32_slashes(char *path)
{
  if (path && g_ascii_isalpha(path[0]) && path[1] == ':')
    path[0] = g_ascii_toupper(path[0]);
  for (char *p = path; p && *p; p++)
    if (*p == '\\')
      *p = '/';
  return path;
}

/* GLib's directories live for good and are asked for often: each gets one copy with '/'. */
const char *win32_dir_slashes(const char *dir)
{
  static GHashTable *copies;
  static GMutex lock;

  if (!dir)
    return NULL;
  g_mutex_lock(&lock);
  if (!copies)
    copies = g_hash_table_new(g_str_hash, g_str_equal);
  const char *copy = g_hash_table_lookup(copies, dir);
  if (!copy) {
    copy = win32_slashes(g_strdup(dir));
    g_hash_table_insert(copies, (gpointer)dir, (gpointer)copy);
  }
  g_mutex_unlock(&lock);
  return copy;
}

#undef g_file_read_link
char *win32_read_link(const char *path, GError **error)
{
  if (g_strcmp0(path, "/proc/self/exe") == 0) {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(NULL, buf, G_N_ELEMENTS(buf));
    char *exe = n > 0 && n < G_N_ELEMENTS(buf) ? g_utf16_to_utf8((const gunichar2 *)buf, n, NULL, NULL, NULL) : NULL;
    if (!exe)
      g_set_error_literal(error, G_FILE_ERROR, G_FILE_ERROR_NOENT, "cannot find the program's own path");
    return win32_slashes(exe);
  }
  return win32_slashes(g_file_read_link(path, error));
}

/* Programs --------------------------------------------------------------------------------------- */

/* A Path value of the registry's (REG_EXPAND_SZ: expanded), or NULL. */
static char *registry_path(HKEY root, const wchar_t *key)
{
  DWORD size = 0;
  char *path = NULL;

  if (RegGetValueW(root, key, L"Path", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, NULL, NULL, &size) != ERROR_SUCCESS ||
      !size)
    return NULL;
  wchar_t *value = g_malloc(size);
  if (RegGetValueW(root, key, L"Path", RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, NULL, value, &size) == ERROR_SUCCESS)
    path = g_utf16_to_utf8(value, -1, NULL, NULL, NULL);
  g_free(value);
  return path;
}

/* A program put on PATH after this one's environment was made (Explorer, which starts it, keeps the one of when
 * the user logged in): the registry has the Path as it is now. */
static char *find_installed(const char *name)
{
  char *now = NULL, *user = registry_path(HKEY_CURRENT_USER, L"Environment");
  char *machine =
      registry_path(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\Session Manager\\Environment");
  char *found = NULL;

  now = g_strjoin(";", machine ? machine : "", user ? user : "", NULL);
  char **dirs = g_strsplit(now, ";", -1);
  static const char *const extensions[] = { ".exe", ".cmd", ".bat", ".com" }; /* as PATHEXT has them */
  gboolean has_extension = strchr(name, '.') != NULL;
  for (char **dir = dirs; *dir && !found; dir++) {
    if (!**dir)
      continue;
    for (size_t e = 0; e < G_N_ELEMENTS(extensions) && !found; e++) {
      char *candidate = g_strconcat(*dir, "/", name, has_extension ? "" : extensions[e], NULL);
      if (g_file_test(candidate, G_FILE_TEST_IS_REGULAR))
        found = g_steal_pointer(&candidate);
      g_free(candidate);
    }
  }
  g_strfreev(dirs);
  g_free(now);
  g_free(user);
  g_free(machine);
  return found;
}

char *win32_find_program(const char *name)
{
  char *found = g_find_program_in_path(name);

  if (!found) { /* where Claude Code's own installer puts it */
    char *file = g_strconcat(name, ".exe", NULL);
    found = g_build_filename(g_get_home_dir(), ".local", "bin", file, NULL);
    if (!g_file_test(found, G_FILE_TEST_IS_REGULAR))
      g_clear_pointer(&found, g_free);
    g_free(file);
  }
  return found ? found : win32_slashes(find_installed(name));
}

/* The console and GTK ---------------------------------------------------------------------------- */

/* The output of a command line answer (--version) goes to the console the program was started from, unless
 * it is redirected already. */
static void use_parent_console(void)
{
  if (!AttachConsole(ATTACH_PARENT_PROCESS))
    return;
  if (!GetStdHandle(STD_OUTPUT_HANDLE) || GetStdHandle(STD_OUTPUT_HANDLE) == INVALID_HANDLE_VALUE)
    (void)!freopen("CONOUT$", "w", stdout);
  if (!GetStdHandle(STD_ERROR_HANDLE) || GetStdHandle(STD_ERROR_HANDLE) == INVALID_HANDLE_VALUE)
    (void)!freopen("CONOUT$", "w", stderr);
}

/* AllocConsoleWithOptions (Windows 11 24H2 and later) and what it takes, declared here for older SDKs. */
typedef struct {
  int mode; /* 2: ALLOC_CONSOLE_MODE_NO_WINDOW */
  BOOL use_show_window;
  WORD show_window;
} AllocOptions;
typedef HRESULT(WINAPI *AllocConsoleWithOptionsFunc)(AllocOptions *options, int *result);

void win32_console_init(int argc, char **argv)
{
  for (int i = 1; i < argc; i++)
    if (g_str_equal(argv[i], "--version") || g_str_equal(argv[i], "--access-export") ||
        g_str_has_prefix(argv[i], "--help")) {
      use_parent_console();
      return;
    }
  if (GetConsoleWindow()) /* one was given (a console build, or a parent's) */
    return;
  AllocConsoleWithOptionsFunc alloc_with_options =
      (AllocConsoleWithOptionsFunc)(void *)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "AllocConsoleWithOptions");
  AllocOptions options = { .mode = 2 };
  int result = 0;
  if (alloc_with_options && SUCCEEDED(alloc_with_options(&options, &result)))
    return;
  /* older Windows: a console window, hidden at once */
  if (AllocConsole()) {
    HWND window = GetConsoleWindow();
    if (window)
      ShowWindow(window, SW_HIDE);
  }
}

/* What GTK and GLib read as they start (win32.h), each unless the user set it; whether win32_gtk_env_init
 * set it; whether Direct Composition is on. */
static struct {
  const char *name, *value;
  gboolean set;
} gtk_env[] = { { "GDK_DEBUG", "dcomp", FALSE },
                { "GDK_DISABLE", "vulkan", FALSE },
                { "DBUS_SESSION_BUS_ADDRESS", "disabled:", FALSE } };
static gboolean gpu_drawing;

void win32_gtk_env_init(void)
{
  for (guint i = 0; i < G_N_ELEMENTS(gtk_env); i++)
    if ((gtk_env[i].set = !g_getenv(gtk_env[i].name)))
      g_setenv(gtk_env[i].name, gtk_env[i].value, TRUE);
  const char *debug = g_getenv("GDK_DEBUG");
  gpu_drawing = debug && strstr(debug, "dcomp");
}

gboolean win32_gpu_drawing(void)
{
  return gpu_drawing;
}

void win32_gtk_env_restore(void)
{
  for (guint i = 0; i < G_N_ELEMENTS(gtk_env); i++)
    if (gtk_env[i].set) {
      g_unsetenv(gtk_env[i].name);
      gtk_env[i].set = FALSE;
    }
}

#endif /* G_OS_WIN32 */
