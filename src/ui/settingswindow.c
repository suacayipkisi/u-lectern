/* See settingswindow.h. */
#include "ui/settingswindow.h"

#include "access/store.h"
#include "identity.h"
#include "preview/preview.h"
#include "preview/state.h"
#include "ui/palette.h"
#include "ui/settings.h"
#include "ui/style.h"

#include <glib/gstdio.h>
#include <math.h>
#include <string.h>

typedef struct {
  App *app;
  SettingsFuncs funcs;
  gpointer data;
  GtkWidget *window;
  GtkWidget *answers_font, *answers_size; /* two controls of one text size */
} SettingsWindow;

/* Where a page's next row goes. */
typedef struct {
  SettingsWindow *w;
  GtkGrid *grid;
  int row;
} Page;

static const char *last_page = "general"; /* opened again on it */

static void changed(SettingsWindow *w, gconstpointer field)
{
  settings_save(w->app, field);
  preview_restyle_all();
  if (w->funcs.changed)
    w->funcs.changed(w->data);
}

/* Controls ------------------------------------------------------------------------------------- */

static SettingsWindow *window_of(gpointer control)
{
  return g_object_get_data(control, "settings-window");
}

static GtkWidget *control_of(Page *page, GtkWidget *control)
{
  g_object_set_data(G_OBJECT(control), "settings-window", page->w);
  return control;
}

static void add_heading(Page *page, const char *title)
{
  GtkWidget *heading = gtk_label_new(title);

  gtk_widget_add_css_class(heading, "section");
  gtk_label_set_xalign(GTK_LABEL(heading), 0);
  gtk_grid_attach(page->grid, heading, 0, page->row++, 2, 1);
}

/* A row: the name, a note under it, and the control on the right. */
static void add_row(Page *page, const char *name, const char *note, GtkWidget *control)
{
  GtkWidget *labels = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2), *label = gtk_label_new(name);

  gtk_widget_add_css_class(label, "name");
  gtk_label_set_xalign(GTK_LABEL(label), 0);
  gtk_box_append(GTK_BOX(labels), label);
  if (note) {
    GtkWidget *small = gtk_label_new(note);
    gtk_widget_add_css_class(small, "note");
    gtk_label_set_xalign(GTK_LABEL(small), 0);
    gtk_label_set_wrap(GTK_LABEL(small), TRUE);
    gtk_box_append(GTK_BOX(labels), small);
  }
  gtk_widget_set_hexpand(labels, TRUE);
  gtk_widget_set_valign(control, GTK_ALIGN_CENTER);
  gtk_widget_set_halign(control, GTK_ALIGN_END);
  gtk_accessible_update_property(GTK_ACCESSIBLE(control), GTK_ACCESSIBLE_PROPERTY_LABEL, name, -1);
  gtk_grid_attach(page->grid, labels, 0, page->row, 1, 1);
  gtk_grid_attach(page->grid, control, 1, page->row++, 1, 1);
}

static void on_switch(GtkSwitch *button, GParamSpec *spec G_GNUC_UNUSED, gboolean *setting)
{
  *setting = gtk_switch_get_active(button);
  changed(window_of(button), setting);
}

static GtkWidget *switch_for(Page *page, gboolean *setting)
{
  GtkWidget *button = control_of(page, gtk_switch_new());

  gtk_switch_set_active(GTK_SWITCH(button), *setting);
  g_signal_connect(button, "notify::active", G_CALLBACK(on_switch), setting);
  return button;
}

static void on_number(GtkSpinButton *spin, int *setting)
{
  *setting = gtk_spin_button_get_value_as_int(spin);
  changed(window_of(spin), setting);
}

static GtkWidget *number_for(Page *page, int *setting, int low, int high, int step)
{
  GtkWidget *spin = control_of(page, gtk_spin_button_new_with_range(low, high, step));

  gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), *setting);
  g_signal_connect(spin, "value-changed", G_CALLBACK(on_number), setting);
  return spin;
}

static void on_percent(GtkSpinButton *spin, double *setting)
{
  *setting = gtk_spin_button_get_value(spin) / 100;
  changed(window_of(spin), setting);
}

static GtkWidget *percent_for(Page *page, double *setting, int low, int high)
{
  GtkWidget *spin = control_of(page, gtk_spin_button_new_with_range(low, high, 5));

  gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), *setting * 100);
  g_signal_connect(spin, "value-changed", G_CALLBACK(on_percent), setting);
  return spin;
}

static void on_choice(GtkDropDown *choice, GParamSpec *spec G_GNUC_UNUSED, int *setting)
{
  *setting = (int)gtk_drop_down_get_selected(choice);
  changed(window_of(choice), setting);
}

static GtkWidget *choice_for(Page *page, int *setting, const char *const *names)
{
  GtkWidget *choice = control_of(page, gtk_drop_down_new_from_strings(names));

  gtk_drop_down_set_selected(GTK_DROP_DOWN(choice), (guint)*setting);
  g_signal_connect(choice, "notify::selected", G_CALLBACK(on_choice), setting);
  return choice;
}

static GtkWidget *button_for(Page *page, const char *title, GCallback clicked)
{
  GtkWidget *button = control_of(page, gtk_button_new_with_label(title));

  g_signal_connect(button, "clicked", clicked, NULL);
  return button;
}

/* Fonts ---------------------------------------------------------------------------------------- */

/* The font a setting stands for: NULL, the program's own, and the desktop's have to be looked up. */
static PangoFontDescription *font_now(App *app, char *const *setting)
{
  const char *name = *setting;
  char *system = NULL;

  if (!name && setting == &app->settings.answers_font)
    name = app->settings.interface_font;
  if (g_strcmp0(name, SYSTEM_FONT) == 0)
    g_object_get(gtk_settings_get_default(), "gtk-font-name", &system, NULL);
  if (!name)
    name = setting == &app->settings.font ? DEFAULT_FONT : FONT_TEXT_FIRST " 10.5";
  PangoFontDescription *font = pango_font_description_from_string(system ? system : name);
  g_free(system);
  if (setting == &app->settings.answers_font) /* its size is the answers' text size */
    pango_font_description_set_size(font,
                                    (int)(round(BODY_POINTS * app->settings.preview_scale * 10) / 10 * PANGO_SCALE));
  return font;
}

static void on_font(GtkFontDialogButton *button, GParamSpec *spec, char **setting);
static void on_answers_size(GtkSpinButton *spin, gpointer data);

/* The font button shows what the settings say. */
static void show_font(SettingsWindow *w, GtkWidget *button, char **setting)
{
  PangoFontDescription *font = font_now(w->app, setting);

  g_signal_handlers_block_by_func(button, on_font, setting);
  gtk_font_dialog_button_set_font_desc(GTK_FONT_DIALOG_BUTTON(button), font);
  g_signal_handlers_unblock_by_func(button, on_font, setting);
  pango_font_description_free(font);
}

/* The answers' text size, chosen with their font: also in its own row. */
static void set_answers_scale(SettingsWindow *w, double scale)
{
  double *setting = &w->app->settings.preview_scale;

  *setting = CLAMP(scale, 0.5, 3);
  g_signal_handlers_block_by_func(w->answers_size, on_percent, setting);
  g_signal_handlers_block_by_func(w->answers_size, on_answers_size, NULL); /* the font button is right already */
  gtk_spin_button_set_value(GTK_SPIN_BUTTON(w->answers_size), *setting * 100);
  g_signal_handlers_unblock_by_func(w->answers_size, on_answers_size, NULL);
  g_signal_handlers_unblock_by_func(w->answers_size, on_percent, setting);
  settings_save(w->app, setting);
}

static void on_font(GtkFontDialogButton *button, GParamSpec *spec G_GNUC_UNUSED, char **setting)
{
  PangoFontDescription *font = gtk_font_dialog_button_get_font_desc(button);
  SettingsWindow *w = window_of(button);

  if (!font)
    return;
  if (setting == &w->app->settings.answers_font) {
    if (pango_font_description_get_size(font) > 0)
      set_answers_scale(w, (double)pango_font_description_get_size(font) / PANGO_SCALE / BODY_POINTS);
    font = pango_font_description_copy(font);
    pango_font_description_unset_fields(font, PANGO_FONT_MASK_SIZE);
  } else
    font = pango_font_description_copy(font);
  g_free(*setting);
  *setting = pango_font_description_to_string(font);
  pango_font_description_free(font);
  style_set_fonts(w->app);
  changed(w, setting);
}

/* "Default" (no value) or "System": the font button shows it. */
static void on_font_reset(GtkButton *clicked, const char *value)
{
  GtkWidget *button = gtk_widget_get_first_child(gtk_widget_get_parent(GTK_WIDGET(clicked)));
  char **setting = g_object_get_data(G_OBJECT(button), "setting");
  SettingsWindow *w = window_of(button);

  g_set_str(setting, value);
  if (setting == &w->app->settings.answers_font && !value)
    set_answers_scale(w, 1);
  show_font(w, button, setting);
  style_set_fonts(w->app);
  changed(w, setting);
}

static gboolean is_monospace(gpointer item, gpointer data G_GNUC_UNUSED)
{
  PangoFontFamily *family = PANGO_IS_FONT_FACE(item) ? pango_font_face_get_family(item) : item;

  return PANGO_IS_FONT_FAMILY(family) && pango_font_family_is_monospace(family);
}

/* A font button, "Default" and, for text that is no code, "System". */
static GtkWidget *font_for(Page *page, char **setting, gboolean monospace)
{
  GtkFontDialog *dialog = gtk_font_dialog_new();
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *button = control_of(page, gtk_font_dialog_button_new(dialog));
  GtkWidget *standard = gtk_button_new_with_label("Default");
  PangoFontDescription *font = font_now(page->w->app, setting);

  if (monospace) {
    GtkCustomFilter *filter = gtk_custom_filter_new(is_monospace, NULL, NULL);
    gtk_font_dialog_set_filter(dialog, GTK_FILTER(filter));
    g_object_unref(filter);
  }
  gtk_font_dialog_button_set_font_desc(GTK_FONT_DIALOG_BUTTON(button), font);
  pango_font_description_free(font);
  if (setting == &page->w->app->settings.answers_font)
    page->w->answers_font = button;
  g_object_set_data(G_OBJECT(button), "setting", setting);
  g_signal_connect(button, "notify::font-desc", G_CALLBACK(on_font), setting);
  g_signal_connect(standard, "clicked", G_CALLBACK(on_font_reset), NULL);
  gtk_box_append(GTK_BOX(box), button);
  gtk_box_append(GTK_BOX(box), standard);
  if (!monospace) {
    GtkWidget *system = gtk_button_new_with_label("System");
    g_signal_connect(system, "clicked", G_CALLBACK(on_font_reset), (gpointer)SYSTEM_FONT);
    gtk_box_append(GTK_BOX(box), system);
  }
  return box;
}

static void on_answers_size(GtkSpinButton *spin, gpointer data G_GNUC_UNUSED)
{
  SettingsWindow *w = window_of(spin);

  show_font(w, w->answers_font, &w->app->settings.answers_font);
}

/* The other rows ------------------------------------------------------------------------------- */

static void on_theme(GtkDropDown *drop, GParamSpec *spec G_GNUC_UNUSED, gpointer data G_GNUC_UNUSED)
{
  SettingsWindow *w = window_of(drop);

  style_set_theme(w->app, palette_nth_id((int)gtk_drop_down_get_selected(drop)));
  changed(w, &w->app->settings.color_theme);
}

static GtkWidget *themes(Page *page)
{
  GtkStringList *names = gtk_string_list_new(NULL);
  guint current = 0;

  for (int i = 0; i < palette_count(); i++) {
    gtk_string_list_append(names, palette_nth_name(i));
    if (g_strcmp0(palette_nth_id(i), page->w->app->settings.color_theme) == 0)
      current = (guint)i;
  }
  GtkWidget *drop = control_of(page, gtk_drop_down_new(G_LIST_MODEL(names), NULL));
  gtk_drop_down_set_selected(GTK_DROP_DOWN(drop), current);
  g_signal_connect(drop, "notify::selected", G_CALLBACK(on_theme), NULL);
  return drop;
}

static void on_args(GtkEditable *entry, char **setting)
{
  SettingsWindow *w = window_of(entry);
  const char *text = gtk_editable_get_text(entry);
  gboolean empty = !text[strspn(text, " \t")];
  GError *error = NULL;

  if (!empty && !g_shell_parse_argv(text, NULL, NULL, &error)) { /* a quote still open: saved once it is closed */
    gtk_widget_add_css_class(GTK_WIDGET(entry), "error");
    gtk_widget_set_tooltip_text(GTK_WIDGET(entry), error->message);
    g_error_free(error);
    return;
  }
  gtk_widget_remove_css_class(GTK_WIDGET(entry), "error");
  gtk_widget_set_tooltip_text(GTK_WIDGET(entry), NULL);
  g_set_str(setting, empty ? NULL : text);
  settings_save(w->app, setting);
}

static GtkWidget *args_for(Page *page, char **setting, const char *example)
{
  GtkWidget *entry = control_of(page, gtk_entry_new());

  gtk_entry_set_placeholder_text(GTK_ENTRY(entry), example);
  gtk_editable_set_width_chars(GTK_EDITABLE(entry), 28);
  gtk_editable_set_text(GTK_EDITABLE(entry), *setting ? *setting : "");
  g_signal_connect(entry, "changed", G_CALLBACK(on_args), setting);
  return entry;
}

static void open_path(SettingsWindow *w, const char *path)
{
  GFile *file = g_file_new_for_path(path);
  GtkFileLauncher *launcher = gtk_file_launcher_new(file);

  gtk_file_launcher_launch(launcher, GTK_WINDOW(w->window), NULL, NULL, NULL);
  g_object_unref(launcher);
  g_object_unref(file);
}

static void on_open_settings(GtkButton *button, gpointer data G_GNUC_UNUSED)
{
  SettingsWindow *w = window_of(button);
  char *path = settings_path("settings.ini");

  settings_save(w->app, &w->app->settings.color_theme); /* there from now on */
  open_path(w, path);
  g_free(path);
}

static void on_open_watched(GtkButton *button, gpointer data G_GNUC_UNUSED)
{
  char *path = settings_path("watch.txt"), *dir = g_path_get_dirname(path);

  g_mkdir_with_parents(dir, 0700);
  if (!g_file_test(path, G_FILE_TEST_EXISTS))
    g_file_set_contents(path, "# Paths to mark in the Access window, one a line:\n# ~/Documents/private\n", -1, NULL);
  open_path(window_of(button), path);
  g_free(dir);
  g_free(path);
}

static void on_clear_recent(GtkButton *button, gpointer data G_GNUC_UNUSED)
{
  settings_clear_recent();
  gtk_widget_set_sensitive(GTK_WIDGET(button), FALSE);
}

static void on_save_sessions(GtkButton *button, gpointer data G_GNUC_UNUSED)
{
  SettingsWindow *w = window_of(button);
  void (*save_sessions)(gpointer) = w->funcs.save_sessions;
  gpointer whose = w->data;

  gtk_window_destroy(GTK_WINDOW(w->window)); /* w goes with it */
  save_sessions(whose);
}

/* The pages ------------------------------------------------------------------------------------ */

static Page add_page(SettingsWindow *w, GtkStack *stack, const char *name, const char *title)
{
  GtkWidget *grid = gtk_grid_new(), *scrolled = gtk_scrolled_window_new();
  Page page = { w, GTK_GRID(grid), 0 };

  gtk_grid_set_row_spacing(page.grid, 12);
  gtk_grid_set_column_spacing(page.grid, 24);
  gtk_widget_set_margin_start(grid, 24);
  gtk_widget_set_margin_end(grid, 24);
  gtk_widget_set_margin_bottom(grid, 24);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), grid);
  gtk_stack_add_titled(stack, scrolled, name, title);
  add_heading(&page, title);
  return page;
}

static void add_general(SettingsWindow *w, GtkStack *stack)
{
  App *app = w->app;
  Page page = add_page(w, stack, "general", "General");

  add_row(&page, "Reopen the last project",
          "When started from the applications menu, instead of asking. Ctrl+Shift+O opens another one",
          switch_for(&page, &app->settings.reopen));
  add_row(&page, "Continue the last conversation", "A project opens with the conversation it had last, if any",
          switch_for(&page, &app->settings.resume));
  add_row(&page, "Close at the exit", "The window closes when you leave Claude Code or agy (/exit)",
          switch_for(&page, &app->settings.close_at_exit));
  add_row(&page, "Remember the window's size", "And how it is divided", switch_for(&page, &app->settings.keep_size));
  char **recent = settings_recent();
  GtkWidget *clear = button_for(&page, "Clear", G_CALLBACK(on_clear_recent));
  gtk_widget_set_sensitive(clear, recent[0] != NULL);
  g_strfreev(recent);
  add_row(&page, "Recent projects", "The list shown at the start. The conversations stay", clear);
  add_row(&page, "Settings file", "settings.ini, to edit by hand",
          button_for(&page, "Open", G_CALLBACK(on_open_settings)));
}

static void add_appearance(SettingsWindow *w, GtkStack *stack)
{
  App *app = w->app;
  Page page = add_page(w, stack, "appearance", "Appearance");

  add_row(&page, "Color theme", NULL, themes(&page));
  add_row(&page, "Interface font", "Title bar, lists and windows",
          font_for(&page, &app->settings.interface_font, FALSE));
  add_row(&page, "Answers font", "Its size is the answers' text size. Formulas keep their own font",
          font_for(&page, &app->settings.answers_font, FALSE));
  add_row(&page, "Terminal and code font", "Code in the answers has it too",
          font_for(&page, &app->settings.font, TRUE));
}

static void add_answers(SettingsWindow *w, GtkStack *stack)
{
  App *app = w->app;
  Page page = add_page(w, stack, "answers", "Answers");

  add_row(&page, "Show the answers", "When a window opens; Ctrl+Shift+B shows or hides them",
          switch_for(&page, &app->settings.show_answers));
  add_row(
      &page, "Place", NULL,
      choice_for(&page, &app->settings.answers_side,
                 (const char *const[]){ "Right of the terminal", "Left of the terminal", "Below the terminal", NULL }));
  w->answers_size = percent_for(&page, &app->settings.preview_scale, 50, 300);
  g_signal_connect(w->answers_size, "value-changed", G_CALLBACK(on_answers_size), NULL); /* after on_percent */
  add_row(&page, "Text size (%)", "Also Ctrl+Shift++ and Ctrl+Shift+- after a click in the answers", w->answers_size);
  add_row(&page, "Text width (px)", "Longer lines wrap here; the text stays in the middle",
          number_for(&page, &app->settings.answers_width, 400, 4000, 20));
}

static void add_terminal(SettingsWindow *w, GtkStack *stack)
{
  App *app = w->app;
  Page page = add_page(w, stack, "terminal", "Terminal");

  add_row(&page, "Text size (%)", "Also Ctrl+Shift++ and Ctrl+Shift+- with the terminal in focus",
          percent_for(&page, &app->settings.font_scale, 50, 300));
#ifndef G_OS_WIN32
  add_row(&page, "Line height (%)", NULL, percent_for(&page, &app->settings.line_height, 100, 200));
  add_row(&page, "Bell", "A sound when the program rings the terminal's bell", switch_for(&page, &app->settings.bell));
#endif
  add_row(&page, "Lines kept", "How far the terminal scrolls back",
          number_for(&page, &app->settings.scrollback, 0, 1000000, 1000));
}

static void add_programs(SettingsWindow *w, GtkStack *stack)
{
  App *app = w->app;
  Page page = add_page(w, stack, "programs", "Claude and agy");

  add_row(&page, "Open projects with", "The start window asks each time; this is its first choice",
          choice_for(&page, &app->settings.agent,
                     (const char *const[]){ agent_title(AGENT_CLAUDE), agent_title(AGENT_AGY), NULL }));
  add_row(&page, "Arguments for claude", "Added at every start, before those you type. From the next start on",
          args_for(&page, &app->settings.args[AGENT_CLAUDE], "--model opus"));
  add_row(&page, "Arguments for agy", NULL, args_for(&page, &app->settings.args[AGENT_AGY], "--mode plan"));
  add_row(&page, "Ask Claude for drawn formulas",
          "One sentence to Claude, or it writes formulas as plain text in a terminal. From the next start on",
          switch_for(&page, &app->settings.ask_math));
}

static void add_access(SettingsWindow *w, GtkStack *stack)
{
  Page page = add_page(w, stack, "access", "Access");
  gboolean saved = store_has_key();
  GtkWidget *save = button_for(&page, saved ? "On" : "Set Up…", G_CALLBACK(on_save_sessions));

  gtk_widget_set_sensitive(save, !saved && w->funcs.save_sessions);
  add_row(&page, "Save sessions encrypted",
          saved ? "Each session is saved; only your passphrase opens them"
                : "What was done, readable only with a passphrase you choose. Until then it is gone with the window",
          save);
  add_row(&page, "Your own important paths", "watch.txt: files and folders to mark, one a line. From the next start on",
          button_for(&page, "Open", G_CALLBACK(on_open_watched)));
}

static void on_page(GtkStack *stack, GParamSpec *spec G_GNUC_UNUSED, gpointer data G_GNUC_UNUSED)
{
  last_page = g_intern_string(gtk_stack_get_visible_child_name(stack));
}

void settings_window_show(App *app, const SettingsFuncs *funcs, gpointer data)
{
  SettingsWindow *w = g_new0(SettingsWindow, 1);
  GtkWidget *stack = gtk_stack_new(), *sidebar = gtk_stack_sidebar_new();
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
  GtkEventController *keys = gtk_shortcut_controller_new();

  w->app = app;
  w->funcs = *funcs;
  w->data = data;
  settings_load(app); /* another window may have changed them */
  style_set_theme(app, app->settings.color_theme);
  style_set_fonts(app);
  preview_restyle_all();
  if (funcs->changed)
    funcs->changed(data);
  w->window = gtk_window_new();
  g_object_set_data_full(G_OBJECT(w->window), "settings", w, g_free);
  gtk_window_set_title(GTK_WINDOW(w->window), "Settings");
  gtk_window_set_transient_for(GTK_WINDOW(w->window), app->window);
  gtk_window_set_modal(GTK_WINDOW(w->window), TRUE);
  gtk_window_set_destroy_with_parent(GTK_WINDOW(w->window), TRUE);
  gtk_window_set_default_size(GTK_WINDOW(w->window), 780, 500);
  gtk_widget_add_css_class(w->window, "u-lectern-dialog");
  gtk_widget_add_css_class(w->window, "u-lectern-settings");
  add_general(w, GTK_STACK(stack));
  add_appearance(w, GTK_STACK(stack));
  add_programs(w, GTK_STACK(stack));
  add_answers(w, GTK_STACK(stack));
  add_terminal(w, GTK_STACK(stack));
  add_access(w, GTK_STACK(stack));
  gtk_stack_set_visible_child_name(GTK_STACK(stack), last_page);
  g_signal_connect(stack, "notify::visible-child", G_CALLBACK(on_page), NULL);
  gtk_widget_set_hexpand(stack, TRUE);
  gtk_stack_sidebar_set_stack(GTK_STACK_SIDEBAR(sidebar), GTK_STACK(stack));
  gtk_box_append(GTK_BOX(box), sidebar);
  gtk_box_append(GTK_BOX(box), stack);
  gtk_window_set_child(GTK_WINDOW(w->window), box);
  gtk_shortcut_controller_add_shortcut(
      GTK_SHORTCUT_CONTROLLER(keys),
      gtk_shortcut_new(gtk_keyval_trigger_new(GDK_KEY_Escape, 0), gtk_named_action_new("window.close")));
  gtk_widget_add_controller(w->window, keys);
  gtk_window_present(GTK_WINDOW(w->window));
}
