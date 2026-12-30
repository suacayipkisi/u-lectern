/* See window.h. */
#include "ui/window.h"

#include "access/access.h"
#include "access/store.h"
#include "access/watch.h"
#include "preview/preview.h"
#include "session/agy.h"
#include "session/conversation.h"
#include "session/events.h"
#include "session/library.h"
#include "ui/accesswindow.h"
#include "ui/conversations.h"
#include "ui/settings.h"
#include "ui/settingswindow.h"
#include "ui/start.h"
#include "ui/style.h"
#include "ui/terminal.h"

#include <glib/gstdio.h>
#include <math.h>
#include <string.h>

#ifdef G_OS_WIN32
#define HOOK_NAME "u-lectern-hook.exe"
#else
#define HOOK_NAME "u-lectern-hook"
#endif

/* The only words U-Lectern itself ever sends to Claude; short, as every request carries them. A conversation that goes
 * on is told once: Claude Code keeps the system prompt it began with, and its older answers set an example. */
#define MATH_PROMPT "Math is rendered: write it as LaTeX in $...$ or, on its own line, $$...$$, not as Unicode or code."
#define MATH_PROMPT_RESUMED                                                                                            \
  "From now on math is rendered: write all of it as LaTeX in $...$ or, on its own line, $$...$$, "                     \
  "not as Unicode or code as before."

typedef struct {
  App app;
  Agent agent;
  char *folder;
  char **args;
  Events *events;
  Agy *agy; /* agy's events: it has no hooks for one session */
  Terminal *terminal;
  Preview *preview;
  Conversation *conversation;
  AccessLog *log;
  Store *store;
  Watch *watch;
  AccessWindow *access;
  GtkWidget *left, *right, *terminal_widget, *answers, *panes, *mark, *bar, *bar_text, *hint, *history;
  guint hint_id;
  int side; /* where the answers are now: AnswersSide */
} Window;

/* Claude Code ------------------------------------------------------------------------------------ */

/* u-lectern-hook: beside the program (as built, and on Windows), else in PATH, libexec or (Arch) lib. */
static char *find_hook(void)
{
  char *self = g_file_read_link("/proc/self/exe", NULL), *dir = self ? g_path_get_dirname(self) : g_strdup(".");
  g_free(self);
  static const char *const places[] = { HOOK_NAME, "bin/" HOOK_NAME, "../libexec/u-lectern/" HOOK_NAME,
                                        "../lib/u-lectern/" HOOK_NAME };
  char *found = NULL;

  for (gsize i = 0; i < G_N_ELEMENTS(places) && !found; i++) {
    char *path = g_build_filename(dir, places[i], NULL);
    if (g_file_test(path, G_FILE_TEST_IS_EXECUTABLE))
      found = g_canonicalize_filename(path, NULL);
    g_free(path);
  }
  g_free(dir);
  return found ? found : g_find_program_in_path(HOOK_NAME);
}

static char *find_program(Agent agent)
{
#ifdef G_OS_WIN32
  return win32_find_program(agent_program(agent));
#else
  return g_find_program_in_path(agent_program(agent));
#endif
}

static void show_bar(Window *w, const char *text)
{
  gtk_label_set_text(GTK_LABEL(w->bar_text), text);
  gtk_widget_set_visible(w->bar, text != NULL);
}

static void on_event(const char *name, JsonObject *event, gpointer data);

static gboolean has_argument(char **args, const char *name)
{
  for (; *args; args++)
    if (g_str_has_prefix(*args, name) && strchr("=", (*args)[strlen(name)]))
      return TRUE;
  return FALSE;
}

/* agy with the user's arguments, a log that names its conversation, and no server shared with other windows: what it
 * runs is then under this one. */
static void run_agy(Window *w, char *program)
{
  GPtrArray *argv = g_ptr_array_new_with_free_func(g_free);
  const char *log = events_log_path(w->events);
  char *data_dir = agy_data_dir();

  g_ptr_array_add(argv, program);
  if (has_argument(w->args, "--log-file")) {
    show_bar(w, "The answers and the access list stay empty: they need agy's --log-file for themselves.");
  } else {
    g_ptr_array_add(argv, g_strdup("--log-file"));
    g_ptr_array_add(argv, g_strdup(log));
  }
  if (!has_argument(w->args, "--server") && !has_argument(w->args, "--no-server"))
    g_ptr_array_add(argv, g_strdup("--no-server"));
  for (int i = 0; w->args[i]; i++)
    g_ptr_array_add(argv, g_strdup(w->args[i]));
  g_ptr_array_add(argv, NULL);
  agy_free(w->agy);
  g_unlink(log); /* started again: not what the last run wrote */
  w->agy = agy_new(data_dir, log, w->folder, on_event, w);
  terminal_run(w->terminal, w->folder, (char **)argv->pdata, events_path(w->events));
  g_ptr_array_unref(argv);
  g_free(data_dir);
}

/* The window's program: claude with the user's arguments and the hooks' settings (theirs merged in), or agy. */
static void run_program(Window *w)
{
  GPtrArray *argv = g_ptr_array_new_with_free_func(g_free);
  char *program = find_program(w->agent), *hook = find_hook();
  const char *own = NULL;
  gboolean ask_math = w->app.settings.ask_math;

  show_bar(w, NULL);
  if (!program || w->agent == AGENT_AGY) {
    if (program) {
      run_agy(w, program);
    } else {
      char *text = g_strdup_printf("%s is not installed: the program “%s” is not in PATH.", agent_title(w->agent),
                                   agent_program(w->agent));
      show_bar(w, text);
      g_free(text);
    }
    g_ptr_array_unref(argv);
    g_free(hook);
    return;
  }
  g_ptr_array_add(argv, program);
  for (int i = 0; w->args[i]; i++) {
    ask_math &= !g_str_has_prefix(w->args[i], "--append-system-prompt"); /* it takes one: the user's */
    if (strcmp(w->args[i], "--settings") == 0 && w->args[i + 1])
      own = w->args[++i];
    else if (g_str_has_prefix(w->args[i], "--settings="))
      own = w->args[i] + strlen("--settings=");
  }
  char *settings = hook ? events_settings_file(w->events, hook, own, ask_math ? MATH_PROMPT_RESUMED : NULL) : NULL;
  if (settings) { /* first: an argument that takes a list would swallow it at the end */
    g_ptr_array_add(argv, g_strdup("--settings"));
    g_ptr_array_add(argv, settings);
  }
  if (ask_math) {
    g_ptr_array_add(argv, g_strdup("--append-system-prompt"));
    g_ptr_array_add(argv, g_strdup(MATH_PROMPT));
  }
  for (int i = 0; w->args[i]; i++) {
    if (settings && strcmp(w->args[i], "--settings") == 0 && w->args[i + 1])
      i++;
    else if (!settings || !g_str_has_prefix(w->args[i], "--settings="))
      g_ptr_array_add(argv, g_strdup(w->args[i]));
  }
  g_ptr_array_add(argv, NULL);
  if (!settings)
    show_bar(w, "u-lectern-hook was not found: the answers and the access list stay empty.");
  terminal_run(w->terminal, w->folder, (char **)argv->pdata, events_path(w->events));
  g_ptr_array_unref(argv);
  g_free(hook);
}

/* Hooks may be turned off in the settings: then nothing ever comes. */
static gboolean no_events(gpointer data)
{
  Window *w = data;

  w->hint_id = 0;
  gtk_label_set_text(
      GTK_LABEL(w->hint),
      "Answers show here with their formulas.\n\nIf they do not after your first message, hooks are turned "
      "off in Claude Code's settings (disableAllHooks).");
  return G_SOURCE_REMOVE;
}

/* Ahead of each look at the processes: a program whose call is in the transcript already was reported. */
static void read_agy(gpointer data)
{
  Window *w = data;

  if (w->agy)
    agy_read(w->agy);
}

static void on_started(int pid, gpointer data)
{
  Window *w = data;

  g_clear_pointer(&w->watch, watch_free);
  w->watch = watch_new(w->log, pid, agent_title(w->agent), read_agy, w);
  g_clear_handle_id(&w->hint_id, g_source_remove);
  if (w->agent == AGENT_CLAUDE)
    w->hint_id = g_timeout_add_seconds(20, no_events, w);
  gtk_widget_grab_focus(w->terminal_widget);
}

static void on_ended(int status, const char *error, gpointer data)
{
  Window *w = data;

  g_clear_pointer(&w->watch, watch_free);
  if (!error && status == 0 && w->app.settings.close_at_exit) { /* /exit: as a terminal that ran only it */
    gtk_window_close(w->app.window);
    return;
  }
  char *text =
      error    ? g_strdup_printf("%s did not start: %s", agent_title(w->agent), error)
      : status ? g_strdup_printf("%s ended (status %d).", agent_title(w->agent), status > 255 ? status >> 8 : status)
               : g_strdup_printf("%s ended.", agent_title(w->agent));
  show_bar(w, text);
  g_free(text);
}

static void on_again(GtkButton *button G_GNUC_UNUSED, Window *w)
{
  run_program(w);
}

static void on_event(const char *name, JsonObject *event, gpointer data)
{
  Window *w = data;

  if (strcmp(name, "SessionStart") == 0) {
    g_clear_handle_id(&w->hint_id, g_source_remove);
    if (g_strcmp0(access_log_session(w->log), event_string(event, "session_id")) != 0) {
      store_session(w->store, event_string(event, "session_id"), w->folder);
      access_log_reset(w->log, event_string(event, "session_id"));
      gtk_widget_set_visible(w->mark, FALSE);
    }
  }
  if (!json_object_has_member(event, "replayed")) /* done before this window */
    access_log_event(w->log, name, event);
  conversation_event(w->conversation, name, event);
  gtk_widget_set_visible(w->hint, preview_count(w->preview) == 0);
}

static void on_access(AccessLog *log G_GNUC_UNUSED, const Access *entry, gpointer data)
{
  Window *w = data;

  if (entry && entry->done)
    store_add(w->store, entry);
  if (!w->access)
    return;
  if (entry && entry->flags && !access_window_is_open(w->access)) {
    gtk_widget_set_visible(w->mark, TRUE);
  }
  access_window_update(w->access, entry);
}

/* The window ------------------------------------------------------------------------------------- */

static void on_access_button(GtkButton *button G_GNUC_UNUSED, Window *w)
{
  gtk_widget_set_visible(w->mark, FALSE);
  access_window_present(w->access);
}

/* The terminal's and the answers' places: the settings' side, each its share of the window. */
static void arrange(Window *w, double split)
{
  GtkPaned *panes = GTK_PANED(w->panes);
  gboolean below = w->app.settings.answers_side == ANSWERS_BELOW, first = w->app.settings.answers_side == ANSWERS_LEFT;
  int width = 0, height = 0;

  gtk_window_get_default_size(w->app.window, &width, &height);
  gtk_paned_set_start_child(panes, NULL); /* the window holds both (window_new) */
  gtk_paned_set_end_child(panes, NULL);
  gtk_orientable_set_orientation(GTK_ORIENTABLE(panes), below ? GTK_ORIENTATION_VERTICAL : GTK_ORIENTATION_HORIZONTAL);
  gtk_paned_set_start_child(panes, first ? w->right : w->left);
  gtk_paned_set_end_child(panes, first ? w->left : w->right);
  gtk_paned_set_shrink_start_child(panes, first);
  gtk_paned_set_shrink_end_child(panes, !first);
  gtk_paned_set_position(panes, (int)((below ? height : width) * split));
  w->side = w->app.settings.answers_side;
}

/* The first part's share of the window now. */
static double split_now(Window *w)
{
  gboolean below = w->side == ANSWERS_BELOW;
  int size = below ? gtk_widget_get_height(w->panes) : gtk_widget_get_width(w->panes);

  return size > 0 ? CLAMP((double)gtk_paned_get_position(GTK_PANED(w->panes)) / size, 0.1, 0.9) : 0.5;
}

static void on_settings_changed(gpointer data)
{
  Window *w = data;

  terminal_restyle(w->terminal);
  if (w->side != w->app.settings.answers_side)
    arrange(w, 0.5);
}

static void on_save_sessions(gpointer data)
{
  access_window_set_up(((Window *)data)->access);
}

static void on_settings(GtkButton *button G_GNUC_UNUSED, Window *w)
{
  settings_window_show(&w->app, &(SettingsFuncs){ on_settings_changed, on_save_sessions }, w);
}

static gboolean on_close(GtkWindow *window, Window *w)
{
  WindowSize size = { .maximized = gtk_window_is_maximized(window) };

  if (w->app.settings.keep_size) {
    gtk_window_get_default_size(window, &size.width, &size.height); /* the size when it is not maximized */
    size.split = split_now(w);
    settings_save_window_size(&size);
  }
  return FALSE;
}

/* This program again, in a process of its own. */
static gboolean run_self(Window *w, const char *first, const char *second, const char *third, const char *fourth)
{
  char *self = g_file_read_link("/proc/self/exe", NULL);
  char *argv[] = { self, (char *)first, (char *)second, (char *)third, (char *)fourth, NULL };
  GError *error = NULL;
  gboolean ok = self && g_spawn_async(NULL, argv, NULL, G_SPAWN_DEFAULT, NULL, NULL, NULL, &error);

  if (!ok)
    show_bar(w, error ? error->message : "Another window could not be opened.");
  g_clear_error(&error);
  g_free(self);
  return ok;
}

static void on_history(GtkMenuButton *button, gpointer data)
{
  Window *w = data;
  GtkWidget *popover = GTK_WIDGET(gtk_menu_button_get_popover(button));

  conversations_refresh(gtk_popover_get_child(GTK_POPOVER(popover)), access_log_session(w->log));
}

/* A past conversation goes on in a window of its own; one where nothing was said yet makes room for it. */
static void on_past(const PastConversation *c, gpointer data)
{
  Window *w = data;

  gtk_menu_button_popdown(GTK_MENU_BUTTON(w->history));
  if (run_self(w, c->agent == AGENT_AGY ? "--agy" : "--claude", c->folder, "--resume", c->id) &&
      preview_count(w->preview) == 0)
    gtk_window_close(w->app.window);
}

static void on_toggle_answers(GtkToggleButton *button, Window *w)
{
  gtk_widget_set_visible(w->right, gtk_toggle_button_get_active(button));
}

static void zoom(Window *w, double step)
{
  GtkWidget *focus = gtk_window_get_focus(w->app.window);
  gboolean answers = focus && gtk_widget_is_ancestor(focus, w->answers);
  double *scale = answers ? &w->app.settings.preview_scale : &w->app.settings.font_scale;

  *scale = step == 0 ? 1 : CLAMP(round((*scale + step) * 100) / 100, 0.5, 3);
  if (answers)
    preview_set_zoom(w->preview, *scale);
  else
    terminal_restyle(w->terminal);
  settings_save(&w->app, scale);
}

/* Ctrl+Shift only: the others are Claude Code's. */
static gboolean on_key(GtkEventControllerKey *keys G_GNUC_UNUSED, guint key, guint code G_GNUC_UNUSED,
                       GdkModifierType state, Window *w)
{
  GtkWidget *toggle = g_object_get_data(G_OBJECT(w->app.window), "answers-toggle");

  if ((state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK)) != (GDK_CONTROL_MASK | GDK_SHIFT_MASK))
    return FALSE;
  switch (key) {
    case GDK_KEY_plus:
    case GDK_KEY_equal:
    case GDK_KEY_KP_Add: zoom(w, 0.1); return TRUE;
    case GDK_KEY_underscore:
    case GDK_KEY_minus:
    case GDK_KEY_question: /* Shift and the minus key's neighbour on a Turkish keyboard */
    case GDK_KEY_KP_Subtract: zoom(w, -0.1); return TRUE;
    case GDK_KEY_parenright:
    case GDK_KEY_0: zoom(w, 0); return TRUE;
    case GDK_KEY_A:
    case GDK_KEY_a: on_access_button(NULL, w); return TRUE;
    case GDK_KEY_H:
    case GDK_KEY_h: gtk_menu_button_popup(GTK_MENU_BUTTON(w->history)); return TRUE;
    case GDK_KEY_O:
    case GDK_KEY_o: run_self(w, START_ARGUMENT, NULL, NULL, NULL); return TRUE;
    case GDK_KEY_S:
    case GDK_KEY_s: on_settings(NULL, w); return TRUE;
    case GDK_KEY_B:
    case GDK_KEY_b:
      gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(toggle), !gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(toggle)));
      return TRUE;
    default: return FALSE;
  }
}

/* The window controls with the program's icons instead of the theme's. */
static void own_controls(GtkWidget *widget, gboolean maximized)
{
  for (GtkWidget *child = gtk_widget_get_first_child(widget); child; child = gtk_widget_get_next_sibling(child)) {
    GtkWidget *button = gtk_widget_get_parent(child);
    const char *name = NULL;
    if (GTK_IS_IMAGE(child) && gtk_widget_has_css_class(button, "minimize"))
      name = "u-lectern-window-minimize-symbolic";
    else if (GTK_IS_IMAGE(child) && gtk_widget_has_css_class(button, "maximize"))
      name = maximized ? "u-lectern-window-restore-symbolic" : "u-lectern-window-maximize-symbolic";
    else if (GTK_IS_IMAGE(child) && gtk_widget_has_css_class(button, "close"))
      name = "u-lectern-window-close-symbolic";
    if (name && g_strcmp0(gtk_image_get_icon_name(GTK_IMAGE(child)), name) != 0)
      gtk_image_set_from_icon_name(GTK_IMAGE(child), name);
    own_controls(child, maximized);
  }
}

static void on_window_state(GtkWindow *window, GParamSpec *spec G_GNUC_UNUSED, GtkWidget *header)
{
  own_controls(header, gtk_window_is_maximized(window));
}

static void on_window_map(GtkWindow *window, GtkWidget *header)
{
  on_window_state(window, NULL, header);
}

static GtkWidget *icon_button(GtkWidget *button, const char *icon, const char *tooltip)
{
  gtk_button_set_child(GTK_BUTTON(button), gtk_image_new_from_icon_name(icon));
  gtk_widget_set_tooltip_text(button, tooltip);
  gtk_widget_set_focus_on_click(button, FALSE);
  return button;
}

static GtkWidget *make_header(Window *w)
{
  GtkWidget *header = gtk_header_bar_new(), *title = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
  char *name = g_path_get_basename(w->folder), *parent = g_path_get_dirname(w->folder);
  char *where = settings_short_path(parent);
  GtkWidget *project = gtk_label_new(name), *place = gtk_label_new(where);
  GtkWidget *agent = gtk_label_new(agent_name(w->agent));

  gtk_widget_add_css_class(agent, "where");
  gtk_widget_set_visible(agent, w->agent != AGENT_CLAUDE);

  gtk_widget_add_css_class(project, "project");
  gtk_widget_add_css_class(place, "where");
  gtk_label_set_ellipsize(GTK_LABEL(place), PANGO_ELLIPSIZE_MIDDLE);
  gtk_box_append(GTK_BOX(title), project);
  gtk_box_append(GTK_BOX(title), place);
  gtk_box_append(GTK_BOX(title), agent);
  gtk_header_bar_pack_start(GTK_HEADER_BAR(header), title);
  gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), gtk_label_new(NULL));
  g_free(where);
  g_free(parent);
  g_free(name);

  GtkWidget *answers =
      icon_button(gtk_toggle_button_new(), "u-lectern-sidebar-right-symbolic", "Answers (Ctrl+Shift+B)");
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(answers), w->app.settings.show_answers);
  g_signal_connect(answers, "toggled", G_CALLBACK(on_toggle_answers), w);
  g_object_set_data(G_OBJECT(w->app.window), "answers-toggle", answers);

  GtkWidget *settings = icon_button(gtk_button_new(), "u-lectern-settings-symbolic", "Settings (Ctrl+Shift+S)");
  g_signal_connect(settings, "clicked", G_CALLBACK(on_settings), w);

  GtkWidget *access =
      icon_button(gtk_button_new(), "u-lectern-access-symbolic", "Access: what was done (Ctrl+Shift+A)");
  GtkWidget *over = gtk_overlay_new();
  w->mark = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_add_css_class(w->mark, "new-mark");
  gtk_widget_set_halign(w->mark, GTK_ALIGN_END);
  gtk_widget_set_valign(w->mark, GTK_ALIGN_START);
  gtk_widget_set_can_target(w->mark, FALSE);
  gtk_widget_set_visible(w->mark, FALSE);
  gtk_overlay_set_child(GTK_OVERLAY(over), access);
  gtk_overlay_add_overlay(GTK_OVERLAY(over), w->mark);
  g_signal_connect(access, "clicked", G_CALLBACK(on_access_button), w);

  w->history = gtk_menu_button_new();
  GtkWidget *popover = gtk_popover_new(), *past = conversations_new(w->folder, on_past, w);
  gtk_widget_set_size_request(past, 460, 420);
  gtk_popover_set_child(GTK_POPOVER(popover), past);
  gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(w->history), "u-lectern-history-symbolic");
  gtk_widget_set_tooltip_text(w->history, "Past conversations (Ctrl+Shift+H)");
  gtk_menu_button_set_popover(GTK_MENU_BUTTON(w->history), popover);
  gtk_menu_button_set_create_popup_func(GTK_MENU_BUTTON(w->history), on_history, w, NULL);

  gtk_header_bar_pack_end(GTK_HEADER_BAR(header), settings);
  gtk_header_bar_pack_end(GTK_HEADER_BAR(header), over);
  gtk_header_bar_pack_end(GTK_HEADER_BAR(header), w->history);
  gtk_header_bar_pack_end(GTK_HEADER_BAR(header), answers);
  g_signal_connect(w->app.window, "notify::maximized", G_CALLBACK(on_window_state), header);
  g_signal_connect_after(w->app.window, "map", G_CALLBACK(on_window_map), header);
  return header;
}

static void on_destroy(GtkWidget *widget G_GNUC_UNUSED, Window *w)
{
  g_clear_handle_id(&w->hint_id, g_source_remove);
  g_clear_pointer(&w->watch, watch_free);
  g_clear_pointer(&w->agy, agy_free);
  g_clear_pointer(&w->events, events_free);
  conversation_free(w->conversation);
  g_clear_pointer(&w->access, access_window_free);
  access_log_free(w->log);
  store_free(w->store);
  g_object_unref(w->left);
  g_object_unref(w->right);
  g_strfreev(w->args);
  g_free(w->folder);
  settings_free(&w->app);
  g_free(w);
}

static GtkWidget *make_bar(Window *w)
{
  GtkWidget *again = gtk_button_new_with_label("Start Again");

  w->bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
  w->bar_text = gtk_label_new(NULL);
  gtk_widget_add_css_class(w->bar, "u-lectern-bar");
  gtk_label_set_xalign(GTK_LABEL(w->bar_text), 0);
  gtk_label_set_wrap(GTK_LABEL(w->bar_text), TRUE);
  gtk_widget_set_hexpand(w->bar_text, TRUE);
  g_signal_connect(again, "clicked", G_CALLBACK(on_again), w);
  gtk_box_append(GTK_BOX(w->bar), w->bar_text);
  gtk_box_append(GTK_BOX(w->bar), again);
  gtk_widget_set_visible(w->bar, FALSE);
  return w->bar;
}

/* The settings' arguments, then the user's; none of those: the folder's last conversation, when it is to go on. */
static char **all_arguments(App *app, Agent agent, const char *folder, char **args)
{
  GStrvBuilder *all = g_strv_builder_new();
  char **more = NULL;

  if (app->settings.args[agent] && g_shell_parse_argv(app->settings.args[agent], NULL, &more, NULL))
    g_strv_builder_addv(all, (const char **)more);
  g_strv_builder_addv(all, (const char **)args);
  if (app->settings.resume && !args[0]) {
    GPtrArray *past = library_read();
    for (guint i = 0; i < past->len; i++) { /* newest first */
      const PastConversation *c = past->pdata[i];
      if (c->agent == agent && strcmp(c->folder, folder) == 0) {
        g_strv_builder_add_many(all, "--resume", c->id, NULL);
        break;
      }
    }
    g_ptr_array_unref(past);
  }
  g_strfreev(more);
  char **result = g_strv_builder_end(all);
  g_strv_builder_unref(all);
  return result;
}

void window_new(GtkApplication *application, Agent agent, const char *folder, char **args)
{
  static const TerminalFuncs funcs = { on_started, on_ended };
  Window *w = g_new0(Window, 1);
  GtkWidget *left = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *right = gtk_overlay_new();
  WindowSize size;
  GtkEventController *keys = gtk_event_controller_key_new();
  GError *error = NULL;

  w->agent = agent;
  w->folder = g_strdup(folder);
  w->left = g_object_ref_sink(left);
  w->right = g_object_ref_sink(right);
  settings_add_recent(folder);
  settings_load(&w->app);
  w->args = all_arguments(&w->app, agent, folder, args);
  style_init(&w->app);
  w->app.window = GTK_WINDOW(gtk_application_window_new(application));
  char *name = g_path_get_basename(folder), *title = g_strdup_printf("%s – U-Lectern", name);
  gtk_window_set_title(w->app.window, title);
  g_free(title);
  g_free(name);
  size = settings_window_size();
  if (!w->app.settings.keep_size)
    size = (WindowSize)WINDOW_SIZE_DEFAULT;
  gtk_window_set_default_size(w->app.window, size.width, size.height);
  if (size.maximized)
    gtk_window_maximize(w->app.window);
  gtk_window_set_titlebar(w->app.window, make_header(w));

  w->terminal = terminal_new(&w->app, &funcs, w, &w->terminal_widget);
  gtk_box_append(GTK_BOX(left), w->terminal_widget);
  gtk_box_append(GTK_BOX(left), make_bar(w));
  gtk_widget_add_css_class(left, "u-lectern-panel");
  w->preview = preview_new(&w->app, folder, &w->answers);
  w->conversation = conversation_new(w->preview);
  w->hint = gtk_label_new("Answers show here with their formulas.");
  gtk_widget_add_css_class(w->hint, "u-lectern-empty");
  gtk_label_set_wrap(GTK_LABEL(w->hint), TRUE);
  gtk_label_set_justify(GTK_LABEL(w->hint), GTK_JUSTIFY_CENTER);
  gtk_label_set_max_width_chars(GTK_LABEL(w->hint), 44);
  gtk_widget_set_can_target(w->hint, FALSE);
  gtk_widget_set_halign(w->hint, GTK_ALIGN_CENTER);
  gtk_widget_set_valign(w->hint, GTK_ALIGN_CENTER);
  gtk_overlay_set_child(GTK_OVERLAY(right), w->answers);
  gtk_overlay_add_overlay(GTK_OVERLAY(right), w->hint);

  w->panes = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
  arrange(w, size.split);
  gtk_widget_set_visible(right, w->app.settings.show_answers);
  gtk_window_set_child(w->app.window, w->panes);

  w->log = access_log_new(folder, on_access, w);
  w->store = store_new();
  w->access = access_window_new(&w->app, w->log, w->store, agent);
  gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
  g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), w);
  gtk_widget_add_controller(GTK_WIDGET(w->app.window), keys);
  g_signal_connect(w->app.window, "close-request", G_CALLBACK(on_close), w);
  g_signal_connect(w->app.window, "destroy", G_CALLBACK(on_destroy), w);
  gtk_window_present(w->app.window);

  w->events = events_new(on_event, w, &error);
  if (!w->events) {
    show_bar(w, error->message);
    g_error_free(error);
    return;
  }
  run_program(w);
}

static void on_viewer_destroy(GtkWidget *widget G_GNUC_UNUSED, App *app)
{
  settings_free(app);
  g_free(app);
}

void window_new_viewer(GtkApplication *application, const char *path)
{
  App *app = g_new0(App, 1);
  GtkWidget *view;
  char *text = NULL, *dir = g_path_get_dirname(path);
  GError *error = NULL;

  settings_load(app);
  style_init(app);
  app->window = GTK_WINDOW(gtk_application_window_new(application));
  gtk_window_set_title(app->window, path);
  gtk_window_set_default_size(app->window, 900, 900);
  Preview *preview = preview_new(app, dir, &view);
  gtk_window_set_child(app->window, view);
  if (g_file_get_contents(path, &text, NULL, &error)) {
    preview_add(preview, MESSAGE_ANSWER, text);
  } else {
    preview_add(preview, MESSAGE_ANSWER, error->message);
    g_error_free(error);
  }
  g_signal_connect(app->window, "destroy", G_CALLBACK(on_viewer_destroy), app);
  gtk_window_present(app->window);
  g_free(text);
  g_free(dir);
}
