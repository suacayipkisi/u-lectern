/* See terminal.h. */
#include "ui/terminal.h"

#include "ui/palette.h"

#ifdef G_OS_WIN32
#include "platform/vte-win32.h"
#else
#include <vte/vte.h>
#endif

#include <string.h>

struct Terminal {
  App *app;
  VteTerminal *vte;
  TerminalFuncs funcs;
  gpointer data;
};

void terminal_restyle(Terminal *t)
{
  PangoFontDescription *font =
      pango_font_description_from_string(t->app->settings.font ? t->app->settings.font : DEFAULT_FONT);
  const char *family = pango_font_description_get_family(font);
  /* a font that is not installed falls back to the default ones, not to a proportional one */
  char *families = g_strconcat(family ? family : FONT_CODE_FIRST, "," FONT_CODE, NULL);

  pango_font_description_set_family(font, families);
  vte_terminal_set_font(t->vte, font);
  vte_terminal_set_font_scale(t->vte, t->app->settings.font_scale);
  vte_terminal_set_scrollback_lines(t->vte, t->app->settings.scrollback);
#ifndef G_OS_WIN32
  vte_terminal_set_cell_height_scale(t->vte, t->app->settings.line_height);
  vte_terminal_set_audible_bell(t->vte, t->app->settings.bell);
#endif
  vte_terminal_set_colors(t->vte, palette_rgba(PAL_FG), palette_rgba(PAL_PANEL), palette_terminal(), 16);
  g_free(families);
  pango_font_description_free(font);
}

static void on_ended(VteTerminal *vte G_GNUC_UNUSED, int status, Terminal *t)
{
  t->funcs.ended(status, NULL, t->data);
}

static void on_spawned(VteTerminal *vte, GPid pid, GError *error, gpointer data)
{
  Terminal *t = data;

  if (!vte) /* the terminal went before it started */
    return;
  if (error)
    t->funcs.ended(-1, error->message, t->data);
  else
    t->funcs.started((int)(gintptr)pid, t->data);
}

void terminal_run(Terminal *t, const char *folder, char **argv, const char *socket)
{
  char **env = g_get_environ();

  env = g_environ_setenv(env, "ULECTERN_SOCKET", socket, TRUE);
  env = g_environ_setenv(env, "TERM", "xterm-256color", TRUE);
  env = g_environ_setenv(env, "COLORTERM", "truecolor", TRUE);
  /* the terminal U-Lectern was started from is not this one */
  static const char *const others[] = { "TERM_PROGRAM",
                                        "TERM_PROGRAM_VERSION",
                                        "KITTY_WINDOW_ID",
                                        "TMUX",
                                        "TMUX_PANE",
                                        "STY",
                                        "WT_SESSION",
                                        "ALACRITTY_WINDOW_ID",
                                        "GHOSTTY_RESOURCES_DIR",
                                        "CLAUDECODE",
                                        "CLAUDE_CODE_ENTRYPOINT",
                                        "CLAUDE_CODE_SESSION_ID",
                                        "CLAUDE_CODE_CHILD_SESSION" };
  for (gsize i = 0; i < G_N_ELEMENTS(others); i++)
    env = g_environ_unsetenv(env, others[i]);
  vte_terminal_reset(t->vte, TRUE, TRUE);
  vte_terminal_spawn_async(t->vte, VTE_PTY_DEFAULT, folder, argv, env, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, -1, NULL,
                           on_spawned, t);
  g_strfreev(env);
}

/* Keys a terminal cannot tell apart or keeps for the window; all others go to Claude Code. */
static gboolean on_key(GtkEventControllerKey *keys G_GNUC_UNUSED, guint key, guint code G_GNUC_UNUSED,
                       GdkModifierType state, Terminal *t)
{
  GdkModifierType held = state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_ALT_MASK);

  if (held == GDK_SHIFT_MASK && (key == GDK_KEY_Return || key == GDK_KEY_KP_Enter)) {
    vte_terminal_feed_child(t->vte, "\x1b\r", 2); /* a new line in the message, as Alt+Enter */
    return TRUE;
  }
  if (held != (GDK_CONTROL_MASK | GDK_SHIFT_MASK))
    return FALSE;
  switch (key) {
    case GDK_KEY_C:
    case GDK_KEY_c: vte_terminal_copy_clipboard_format(t->vte, VTE_FORMAT_TEXT); return TRUE;
    case GDK_KEY_V:
    case GDK_KEY_v: vte_terminal_paste_clipboard(t->vte); return TRUE;
    default: return FALSE;
  }
}

#ifndef G_OS_WIN32
/* Ctrl+Click opens the link under the pointer: web pages only. */
static void on_click(GtkGestureClick *click, int n_press G_GNUC_UNUSED, double x, double y, Terminal *t)
{
  GdkModifierType state = gtk_event_controller_get_current_event_state(GTK_EVENT_CONTROLLER(click));
  char *url = state & GDK_CONTROL_MASK ? vte_terminal_check_hyperlink_at(t->vte, x, y) : NULL;

  if ((state & GDK_CONTROL_MASK) && !url)
    url = vte_terminal_check_match_at(t->vte, x, y, NULL);
  if (url && (g_str_has_prefix(url, "https://") || g_str_has_prefix(url, "http://"))) {
    GtkUriLauncher *launcher = gtk_uri_launcher_new(url);
    gtk_gesture_set_state(GTK_GESTURE(click), GTK_EVENT_SEQUENCE_CLAIMED);
    gtk_uri_launcher_launch(launcher, t->app->window, NULL, NULL, NULL);
    g_object_unref(launcher);
  }
  g_free(url);
}

static void add_links(Terminal *t)
{
  VteRegex *regex = vte_regex_new_for_match("https?://[^\\s\"'<>`]+[^\\s\"'<>`.,;:!?)\\]]", -1,
                                            0x00000400u /* PCRE2_MULTILINE */, NULL);
  GtkGesture *click = gtk_gesture_click_new();

  vte_terminal_set_allow_hyperlink(t->vte, TRUE);
  if (regex) {
    vte_terminal_match_set_cursor_name(t->vte, vte_terminal_match_add_regex(t->vte, regex, 0), "pointer");
    vte_regex_unref(regex);
  }
  gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(click), GTK_PHASE_CAPTURE);
  g_signal_connect(click, "pressed", G_CALLBACK(on_click), t);
  gtk_widget_add_controller(GTK_WIDGET(t->vte), GTK_EVENT_CONTROLLER(click));
}
#endif

static void act_copy(GSimpleAction *a G_GNUC_UNUSED, GVariant *p G_GNUC_UNUSED, gpointer vte)
{
  vte_terminal_copy_clipboard_format(vte, VTE_FORMAT_TEXT);
}

static void act_paste(GSimpleAction *a G_GNUC_UNUSED, GVariant *p G_GNUC_UNUSED, gpointer vte)
{
  vte_terminal_paste_clipboard(vte);
}

static void add_menu(VteTerminal *vte)
{
  static const GActionEntry entries[] = { { .name = "copy", .activate = act_copy },
                                          { .name = "paste", .activate = act_paste } };
  GSimpleActionGroup *group = g_simple_action_group_new();
  GMenu *menu = g_menu_new();

  g_action_map_add_action_entries(G_ACTION_MAP(group), entries, G_N_ELEMENTS(entries), vte);
  gtk_widget_insert_action_group(GTK_WIDGET(vte), "term", G_ACTION_GROUP(group));
  g_menu_append(menu, "Copy", "term.copy");
  g_menu_append(menu, "Paste", "term.paste");
  vte_terminal_set_context_menu_model(vte, G_MENU_MODEL(menu));
  g_object_unref(menu);
  g_object_unref(group);
}

static void on_destroy(GtkWidget *widget G_GNUC_UNUSED, Terminal *t)
{
  g_free(t);
}

Terminal *terminal_new(App *app, const TerminalFuncs *funcs, gpointer data, GtkWidget **widget)
{
  Terminal *t = g_new0(Terminal, 1);
  GtkEventController *keys = gtk_event_controller_key_new();

  t->app = app;
  t->funcs = *funcs;
  t->data = data;
  t->vte = VTE_TERMINAL(vte_terminal_new());
  gtk_widget_add_css_class(GTK_WIDGET(t->vte), "u-lectern-terminal");
  terminal_restyle(t);
  vte_terminal_set_mouse_autohide(t->vte, TRUE);
  gtk_widget_set_hexpand(GTK_WIDGET(t->vte), TRUE);
  gtk_widget_set_vexpand(GTK_WIDGET(t->vte), TRUE);
  add_menu(t->vte);
#ifndef G_OS_WIN32
  add_links(t);
#endif
  gtk_event_controller_set_propagation_phase(keys, GTK_PHASE_CAPTURE);
  g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), t);
  gtk_widget_add_controller(GTK_WIDGET(t->vte), keys);
  g_signal_connect(t->vte, "child-exited", G_CALLBACK(on_ended), t);
  g_signal_connect(t->vte, "destroy", G_CALLBACK(on_destroy), t);
  *widget = GTK_WIDGET(t->vte);
  return t;
}
