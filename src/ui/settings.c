/* See settings.h. */
#include "ui/settings.h"

#include "identity.h"
#include "ui/palette.h"
#include "ui/style.h"

#include <glib/gstdio.h>
#include <string.h>

#define GROUP "settings"
#define RECENT_KEPT 12

typedef struct {
  App *app;
  SettingsFunc changed;
  gpointer data;
} Popover;

char *settings_path(const char *name)
{
  return g_build_filename(g_get_user_config_dir(), ULECTERN_NAME, name, NULL);
}

static double load_scale(GKeyFile *file, const char *key)
{
  double value = g_key_file_get_double(file, GROUP, key, NULL);

  return value >= 0.5 && value <= 4 ? value : 1;
}

void settings_load(App *app)
{
  GKeyFile *file = g_key_file_new();
  char *path = settings_path("settings.ini");

  g_key_file_load_from_file(file, path, G_KEY_FILE_NONE, NULL);
  char *theme = g_key_file_get_string(file, GROUP, "color-theme", NULL);
  app->settings.color_theme = g_strdup(palette_known_id(theme));
  app->settings.font = g_key_file_get_string(file, GROUP, "font", NULL);
  app->settings.font_scale = load_scale(file, "font-scale");
  app->settings.preview_scale = load_scale(file, "answers-scale");
  app->settings.ask_math =
      !g_key_file_has_key(file, GROUP, "ask-math", NULL) || g_key_file_get_boolean(file, GROUP, "ask-math", NULL);
  g_free(theme);
  g_free(path);
  g_key_file_free(file);
}

void settings_save(App *app)
{
  GKeyFile *file = g_key_file_new();
  char *path = settings_path("settings.ini"), *dir = g_path_get_dirname(path);
  GError *error = NULL;

  g_key_file_load_from_file(file, path, G_KEY_FILE_KEEP_COMMENTS, NULL); /* keys of a newer version stay */
  g_key_file_set_string(file, GROUP, "color-theme", app->settings.color_theme);
  if (app->settings.font)
    g_key_file_set_string(file, GROUP, "font", app->settings.font);
  g_key_file_set_double(file, GROUP, "font-scale", app->settings.font_scale);
  g_key_file_set_double(file, GROUP, "answers-scale", app->settings.preview_scale);
  g_key_file_set_boolean(file, GROUP, "ask-math", app->settings.ask_math);
  g_mkdir_with_parents(dir, 0700);
  if (!g_key_file_save_to_file(file, path, &error)) {
    g_warning("The settings were not saved: %s", error->message);
    g_error_free(error);
  }
  g_free(dir);
  g_free(path);
  g_key_file_free(file);
}

char **settings_recent(void)
{
  GKeyFile *file = g_key_file_new();
  char *path = settings_path("settings.ini");

  g_key_file_load_from_file(file, path, G_KEY_FILE_NONE, NULL);
  char **recent = g_key_file_get_string_list(file, GROUP, "recent", NULL, NULL);
  g_free(path);
  g_key_file_free(file);
  return recent ? recent : g_new0(char *, 1);
}

void settings_add_recent(const char *folder)
{
  GKeyFile *file = g_key_file_new();
  char *path = settings_path("settings.ini"), *dir = g_path_get_dirname(path), **old = settings_recent();
  const char *now[RECENT_KEPT] = { folder };
  gsize n = 1;

  for (int i = 0; old[i] && n < RECENT_KEPT; i++)
    if (strcmp(old[i], folder) != 0)
      now[n++] = old[i];
  g_key_file_load_from_file(file, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
  g_key_file_set_string_list(file, GROUP, "recent", now, n);
  g_mkdir_with_parents(dir, 0700);
  g_key_file_save_to_file(file, path, NULL);
  g_strfreev(old);
  g_free(dir);
  g_free(path);
  g_key_file_free(file);
}

char *settings_short_path(const char *path)
{
  const char *home = g_get_home_dir();
  gsize size = strlen(home);

  return g_str_has_prefix(path, home) && (path[size] == '/' || !path[size]) ? g_strconcat("~", path + size, NULL)
                                                                            : g_strdup(path);
}

static void apply(Popover *popover)
{
  popover->changed(popover->app, popover->data);
  settings_save(popover->app);
}

static void on_theme(GtkDropDown *drop, GParamSpec *spec G_GNUC_UNUSED, Popover *popover)
{
  const char *id = palette_nth_id((int)gtk_drop_down_get_selected(drop));

  if (g_strcmp0(id, popover->app->settings.color_theme) == 0)
    return;
  style_set_theme(popover->app, id);
  apply(popover);
}

static void on_font(GtkFontDialogButton *button, GParamSpec *spec G_GNUC_UNUSED, Popover *popover)
{
  PangoFontDescription *font = gtk_font_dialog_button_get_font_desc(button);

  if (!font)
    return;
  g_free(popover->app->settings.font);
  popover->app->settings.font = pango_font_description_to_string(font);
  apply(popover);
}

static void on_math(GtkSwitch *button, GParamSpec *spec G_GNUC_UNUSED, Popover *popover)
{
  popover->app->settings.ask_math = gtk_switch_get_active(button);
  apply(popover);
}

static void add_row(GtkGrid *grid, int row, const char *name, GtkWidget *control)
{
  GtkWidget *label = gtk_label_new(name);

  gtk_widget_add_css_class(label, "name");
  gtk_label_set_xalign(GTK_LABEL(label), 0);
  gtk_widget_set_hexpand(label, TRUE);
  gtk_grid_attach(grid, label, 0, row, 1, 1);
  gtk_grid_attach(grid, control, 1, row, 1, 1);
}

GtkWidget *settings_popover(App *app, SettingsFunc changed, gpointer data)
{
  Popover *popover = g_new0(Popover, 1);
  GtkWidget *widget = gtk_popover_new(), *grid = gtk_grid_new();
  GtkStringList *names = gtk_string_list_new(NULL);
  guint current = 0;

  popover->app = app;
  popover->changed = changed;
  popover->data = data;
  g_object_set_data_full(G_OBJECT(widget), "settings", popover, g_free);
  for (int i = 0; i < palette_count(); i++) {
    gtk_string_list_append(names, palette_nth_name(i));
    if (g_strcmp0(palette_nth_id(i), app->settings.color_theme) == 0)
      current = (guint)i;
  }
  GtkWidget *theme = gtk_drop_down_new(G_LIST_MODEL(names), NULL);
  gtk_drop_down_set_selected(GTK_DROP_DOWN(theme), current);
  g_signal_connect(theme, "notify::selected", G_CALLBACK(on_theme), popover);

  GtkWidget *font = gtk_font_dialog_button_new(gtk_font_dialog_new());
  PangoFontDescription *desc =
      pango_font_description_from_string(app->settings.font ? app->settings.font : DEFAULT_FONT);
  gtk_font_dialog_button_set_font_desc(GTK_FONT_DIALOG_BUTTON(font), desc);
  pango_font_description_free(desc);
  g_signal_connect(font, "notify::font-desc", G_CALLBACK(on_font), popover);

  gtk_widget_add_css_class(grid, "u-lectern-settings");
  gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
  gtk_grid_set_column_spacing(GTK_GRID(grid), 24);
  add_row(GTK_GRID(grid), 0, "Color theme", theme);
  add_row(GTK_GRID(grid), 1, "Terminal and code font", font);
  GtkWidget *math = gtk_switch_new();
  gtk_switch_set_active(GTK_SWITCH(math), app->settings.ask_math);
  gtk_widget_set_halign(math, GTK_ALIGN_END);
  gtk_widget_set_valign(math, GTK_ALIGN_CENTER);
  gtk_widget_set_tooltip_text(math,
                              "Adds one sentence to the system prompt, or Claude writes formulas as plain text in a "
                              "terminal. From the next start on.");
  g_signal_connect(math, "notify::active", G_CALLBACK(on_math), popover);
  add_row(GTK_GRID(grid), 2, "Ask Claude for drawn formulas", math);
  GtkWidget *note = gtk_label_new("Text size: Ctrl+Shift++ and Ctrl+Shift+-, for the side with the focus");
  gtk_widget_add_css_class(note, "note");
  gtk_label_set_xalign(GTK_LABEL(note), 0);
  gtk_grid_attach(GTK_GRID(grid), note, 0, 3, 2, 1);
  gtk_popover_set_child(GTK_POPOVER(widget), grid);
  return widget;
}
