/*
 * u-lectern [--agy] [folder] [arguments]: Claude Code (or agy) in a terminal of its own beside its answers, their formulas
 * set, and a list of what it did. The first argument that is a folder is where it runs; the rest is claude's.
 */
#include "access/export.h"
#include "identity.h"
#include "ui/settings.h"
#include "ui/start.h"
#include "ui/window.h"

#include <locale.h>
#include <string.h>
#ifdef G_OS_WIN32
#include <io.h>
#define isatty _isatty
#else
#include <unistd.h>
#endif

#ifdef __linux__
#include <glib-unix.h>
#include <signal.h>
#include <sys/prctl.h>
#endif

typedef struct {
  char *folder, *view;
  char **args;
  int agent;    /* Agent, or -1: the settings' */
  gboolean ask; /* the start window, whatever the settings say */
} Options;

#ifdef __linux__
static gboolean own_gdk_debug; /* set below, not by the user */
#endif

#ifdef __linux__
/* Logging out, or kill: the window closes as usual, so the log gets its end mark. */
static gboolean on_quit_signal(gpointer application)
{
  GList *windows = g_list_copy(gtk_application_get_windows(application));

  for (GList *window = windows; window; window = window->next)
    gtk_window_destroy(window->data);
  g_list_free(windows);
  return G_SOURCE_CONTINUE;
}
#endif

/* The project opened last, when the settings want it back (g_free), or NULL; the settings' program in *agent when it is
 * not given. */
static char *last_project(int *agent)
{
  App app = { 0 };
  char **recent = settings_recent(), *folder = NULL;

  settings_load(&app);
  if (app.settings.reopen && recent[0] && g_file_test(recent[0], G_FILE_TEST_IS_DIR))
    folder = g_strdup(recent[0]);
  if (*agent < 0)
    *agent = app.settings.agent;
  settings_free(&app);
  g_strfreev(recent);
  return folder;
}

static void on_activate(GtkApplication *application, Options *options)
{
  char *last = last_project(&options->agent);

  /* GTK has read them: not for what runs in the terminal */
#ifdef __linux__
  if (own_gdk_debug)
    g_unsetenv("GDK_DEBUG");
#endif
#ifdef G_OS_WIN32
  win32_gtk_env_restore();
#endif
  if (options->view)
    window_new_viewer(application, options->view);
  else if (!options->folder && (options->ask || !last))
    start_window_new(application);
  else
    window_new(application, (Agent)options->agent, options->folder ? options->folder : last, options->args);
  g_free(last);
}

int main(int argc, char **argv)
{
  Options options = { .agent = -1 };
  int first = 1;
  char *program = argv[0];
  static char *const none[] = { NULL };

#ifdef __linux__
  /* no other program of this user reads this one's memory (the log's key, the passphrase while it is typed) */
  prctl(PR_SET_DUMPABLE, 0);
  /* portals look into the calling process, which the line above forbids; nothing here needs one */
  if ((own_gdk_debug = !g_getenv("GDK_DEBUG")))
    g_setenv("GDK_DEBUG", "no-portals", TRUE);
#endif
#ifdef G_OS_WIN32
  win32_console_init(argc, argv);
  argv = g_win32_get_command_line(); /* UTF-8, unlike main's */
  argc = (int)g_strv_length(argv);
  win32_gtk_env_init();
#endif
  setlocale(LC_ALL, "");
  if (argc == 2 && strcmp(argv[1], "--version") == 0) {
    g_print("u-lectern %s\n", ULECTERN_VERSION);
    return 0;
  }
  if (argc == 2 && strcmp(argv[1], "--help") == 0) {
    g_print(
        "Usage: u-lectern [--agy | --claude] [folder] [arguments]\n       u-lectern --view file.md\n       u-lectern --access-export file.ulog\n\n"
        "Runs Claude Code, or Antigravity's agy, in folder (the current one) and shows its answers beside it.\n"
        "Everything after the folder goes to it: u-lectern ~/project --resume\n");
    return 0;
  }
  if (argc == 3 && strcmp(argv[1], "--access-export") == 0)
    return access_export(argv[2]);
  if (argc == 3 && strcmp(argv[1], "--view") == 0)
    options.view = g_canonicalize_filename(argv[2], NULL);
  for (int i = 0; i < AGENT_COUNT && argc > 1; i++) {
    if (strcmp(argv[1], i == AGENT_AGY ? "--agy" : "--claude") != 0)
      continue;
    options.agent = i;
    argv++;
    argc--;
    break;
  }
  if (argc > 1 && g_file_test(argv[1], G_FILE_TEST_IS_DIR)) {
    options.folder = g_canonicalize_filename(argv[1], NULL);
    first = 2;
  }
  options.ask = argc == 2 && strcmp(argv[1], START_ARGUMENT) == 0;
  if (!options.folder && !options.ask && (argc > 1 || isatty(0))) /* else from the applications menu: asks */
    options.folder = g_get_current_dir();
  options.args = first < argc ? argv + first : (char **)none;

  /* one process a window: a conversation that crashes takes no other with it */
  GtkApplication *application = gtk_application_new(ULECTERN_APP_ID, G_APPLICATION_NON_UNIQUE);
  g_signal_connect(application, "activate", G_CALLBACK(on_activate), &options);
#ifdef __linux__
  g_unix_signal_add(SIGTERM, on_quit_signal, application);
  g_unix_signal_add(SIGHUP, on_quit_signal, application);
#endif
  int status = g_application_run(G_APPLICATION(application), 1, &program);
  g_object_unref(application);
  g_free(options.folder);
  g_free(options.view);
  return status;
}
