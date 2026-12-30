/*
 * What the program needs from Windows. CMakeLists.txt puts this header before every source file there (-include);
 * elsewhere it is not used. Paths: the code joins and splits them at '/', so the GLib calls a path comes from
 * give it with '/' between its parts, which Windows takes as well. It does not include <windows.h>, whose macros
 * (ERROR, DELETE, near, ...) would clash with other names: win32.c does.
 */
#pragma once

#ifdef _WIN32

#include <gio/gio.h>

#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0 /* Windows' handles are not inherited unless asked for */
#endif

/* Ends pid and every process it started. */
void win32_kill_tree(int pid);
/* A process pid started that still runs (not its console host), 0 when there is none. */
int win32_first_child(int pid);

/* A process. Times are in hundredths of a second: start since 1601, used of CPU. */
typedef struct {
  int pid, ppid, threads;
  unsigned long long start, used;
  unsigned long long rss, private_bytes; /* bytes: working set, and memory only it uses */
  char *name;                            /* "claude" (without .exe); free it */
} Win32Proc;

/* FALSE when pid does not run (or cannot be read). */
int win32_proc_read(int pid, Win32Proc *out);
/* The processes pid started that still run (console hosts left out), as ints. */
GArray *win32_proc_children(int pid);
/* pid's command line, NULL when it cannot be read. */
char *win32_proc_command(int pid);

char *win32_slashes(char *path);
const char *win32_dir_slashes(const char *dir); /* a copy kept for good, for GLib's const dirs */
/* /proc/self/exe is the running program's path here too. */
char *win32_read_link(const char *path, GError **error);

#define g_file_read_link(path, error) win32_read_link((path), (error))
#define g_file_get_path(file) win32_slashes(g_file_get_path(file))
#define g_build_filename(...) win32_slashes(g_build_filename(__VA_ARGS__))
#define g_build_filenamev(parts) win32_slashes(g_build_filenamev(parts))
#define g_build_path(...) win32_slashes(g_build_path(__VA_ARGS__))
#define g_canonicalize_filename(name, base) win32_slashes(g_canonicalize_filename((name), (base)))
#define g_filename_from_uri(uri, host, error) win32_slashes(g_filename_from_uri((uri), (host), (error)))
#define g_get_current_dir() win32_slashes(g_get_current_dir())
#define g_find_program_in_path(name) win32_slashes(g_find_program_in_path(name))
#define g_dir_make_tmp(tmpl, error) win32_slashes(g_dir_make_tmp((tmpl), (error)))
#define g_get_home_dir() win32_dir_slashes(g_get_home_dir())
#define g_get_tmp_dir() win32_dir_slashes(g_get_tmp_dir())
#define g_get_user_config_dir() win32_dir_slashes(g_get_user_config_dir())
#define g_get_user_data_dir() win32_dir_slashes(g_get_user_data_dir())
#define g_get_user_cache_dir() win32_dir_slashes(g_get_user_cache_dir())
#define g_get_user_state_dir() win32_dir_slashes(g_get_user_state_dir())
#define g_get_user_runtime_dir() win32_dir_slashes(g_get_user_runtime_dir())

/* PATH's, else ~/.local/bin's, else the one on the PATH the registry has now. NULL when it is nowhere. */
char *win32_find_program(const char *name);

/* u-lectern.exe is a GUI program (no console window opens with it). With --version or --help it writes to the console
 * it was started from; otherwise it takes a console nobody sees. */
void win32_console_init(int argc, char **argv);
/* What GTK and GLib read as they start, each unless the user set it:
 * - drawing on the graphics card: GTK 4.24 draws with OpenGL on Windows only through Direct Composition,
 *   which it still keeps behind GDK_DEBUG=dcomp. Without it OpenGL fails, GTK falls back to Vulkan, which
 *   crashed as the window was shown (AMD Radeon 780M), and with Vulkan off it draws with Cairo, on the
 *   CPU. So GDK_DEBUG=dcomp and GDK_DISABLE=vulkan.
 * - no D-Bus: GApplication looks for a session bus, which on Windows means starting gdbus.exe to run one
 *   and waiting for it, at every start (more after an install, the new gdbus.exe being looked through
 *   first). It uses none: DBUS_SESSION_BUS_ADDRESS=disabled:,
 *   which fails at once, and GApplication goes on without a bus. */
void win32_gtk_env_init(void);
/* Once GTK has read them: the ones win32_gtk_env_init set go, so the programs the program starts (a GTK
 * program run in the terminal) do not get them. */
void win32_gtk_env_restore(void);
/* Whether GTK draws through Direct Composition (GDK_DEBUG has dcomp, from win32_gtk_env_init or the user):
 * then nothing it draws may be transparent (platform/win32-gpu.h). */
gboolean win32_gpu_drawing(void);

/* GLib's sockets are inheritable on Windows: every program started meanwhile holds a copy, and the other
 * end does not see the connection close until the last of them ends. These keep a socket, and the ones a
 * listener makes from now on (call it before adding addresses), this program's own. */
void win32_socket_own(GSocket *socket);
void win32_listener_own(GSocketListener *listener);

#endif /* _WIN32 */
