/* See settings.h. */
#include "ui/settings.h"

#include "identity.h"
#include "ui/palette.h"

#include <glib/gstdio.h>
#include <string.h>

#define GROUP "settings"
#define WINDOW_GROUP "window"
#define RECENT_KEPT 12

typedef enum { TEXT, REAL, NUMBER, SWITCH } Kind;

/* Each setting: its key, where it is, its value without one, and what a number may be. */
static const struct {
  const char *key;
  Kind kind;
  gsize offset;
  double standard, low, high;
} settings[] = {
#define FIELD(name) offsetof(App, settings.name)
  { "color-theme", TEXT, FIELD(color_theme), 0, 0, 0 },
  { "font", TEXT, FIELD(font), 0, 0, 0 },
  { "interface-font", TEXT, FIELD(interface_font), 0, 0, 0 },
  { "answers-font", TEXT, FIELD(answers_font), 0, 0, 0 },
  { "claude-arguments", TEXT, FIELD(args[AGENT_CLAUDE]), 0, 0, 0 },
  { "agy-arguments", TEXT, FIELD(args[AGENT_AGY]), 0, 0, 0 },
  { "program", NUMBER, FIELD(agent), AGENT_CLAUDE, AGENT_CLAUDE, AGENT_AGY },
  { "font-scale", REAL, FIELD(font_scale), 1, 0.5, 4 },
  { "answers-scale", REAL, FIELD(preview_scale), 1, 0.5, 4 },
  { "line-height", REAL, FIELD(line_height), 1, 1, 2 },
  { "scrollback-lines", NUMBER, FIELD(scrollback), 20000, 0, 1000000 },
  { "answers-side", NUMBER, FIELD(answers_side), ANSWERS_RIGHT, ANSWERS_RIGHT, ANSWERS_BELOW },
  { "answers-width", NUMBER, FIELD(answers_width), 840, 400, 4000 },
  { "ask-math", SWITCH, FIELD(ask_math), TRUE, 0, 0 },
  { "bell", SWITCH, FIELD(bell), TRUE, 0, 0 },
  { "show-answers", SWITCH, FIELD(show_answers), TRUE, 0, 0 },
  { "reopen-last-project", SWITCH, FIELD(reopen), FALSE, 0, 0 },
  { "continue-last-conversation", SWITCH, FIELD(resume), FALSE, 0, 0 },
  { "close-at-exit", SWITCH, FIELD(close_at_exit), TRUE, 0, 0 },
  { "keep-window-size", SWITCH, FIELD(keep_size), TRUE, 0, 0 },
#undef FIELD
};

char *settings_path(const char *name)
{
  return g_build_filename(g_get_user_config_dir(), ULECTERN_NAME, name, NULL);
}

static GKeyFile *read_file(void)
{
  GKeyFile *file = g_key_file_new();
  char *path = settings_path("settings.ini");

  g_key_file_load_from_file(file, path, G_KEY_FILE_KEEP_COMMENTS, NULL);
  g_free(path);
  return file;
}

/* Writes the file and frees it. */
static void write_file(GKeyFile *file)
{
  char *path = settings_path("settings.ini"), *dir = g_path_get_dirname(path);
  GError *error = NULL;

  g_mkdir_with_parents(dir, 0700);
  if (!g_key_file_save_to_file(file, path, &error)) {
    g_warning("The settings were not saved: %s", error->message);
    g_error_free(error);
  }
  g_free(dir);
  g_free(path);
  g_key_file_free(file);
}

void settings_load(App *app)
{
  GKeyFile *file = read_file();

  for (gsize i = 0; i < G_N_ELEMENTS(settings); i++) {
    gpointer field = (char *)app + settings[i].offset;
    const char *key = settings[i].key;
    double value = settings[i].standard;
    if (settings[i].kind == TEXT) {
      char *text = g_key_file_get_string(file, GROUP, key, NULL);
      g_free(*(char **)field);
      *(char **)field = text && *text ? g_steal_pointer(&text) : NULL;
      g_free(text);
      continue;
    }
    if (settings[i].kind == SWITCH) {
      GError *error = NULL;
      gboolean on = g_key_file_get_boolean(file, GROUP, key, &error);
      *(gboolean *)field = error ? settings[i].standard != 0 : on;
      g_clear_error(&error);
      continue;
    }
    double given = g_key_file_get_double(file, GROUP, key, NULL);
    if (g_key_file_has_key(file, GROUP, key, NULL) && given >= settings[i].low && given <= settings[i].high)
      value = given;
    if (settings[i].kind == REAL)
      *(double *)field = value;
    else
      *(int *)field = (int)value;
  }
  char *theme = g_strdup(palette_known_id(app->settings.color_theme));
  g_free(app->settings.color_theme);
  app->settings.color_theme = theme;
  g_key_file_free(file);
}

void settings_free(App *app)
{
  for (gsize i = 0; i < G_N_ELEMENTS(settings); i++)
    if (settings[i].kind == TEXT)
      g_clear_pointer((char **)(gpointer)((char *)app + settings[i].offset), g_free);
}

void settings_save(App *app, gconstpointer field)
{
  GKeyFile *file = read_file();

  for (gsize i = 0; i < G_N_ELEMENTS(settings); i++) {
    const char *key = settings[i].key;
    if ((const char *)app + settings[i].offset != (const char *)field)
      continue;
    switch (settings[i].kind) {
      case TEXT:
        if (*(char *const *)field)
          g_key_file_set_string(file, GROUP, key, *(char *const *)field);
        else
          g_key_file_remove_key(file, GROUP, key, NULL);
        break;
      case REAL: g_key_file_set_double(file, GROUP, key, *(const double *)field); break;
      case NUMBER: g_key_file_set_integer(file, GROUP, key, *(const int *)field); break;
      case SWITCH: g_key_file_set_boolean(file, GROUP, key, *(const gboolean *)field); break;
    }
  }
  write_file(file);
}

WindowSize settings_window_size(void)
{
  WindowSize size = WINDOW_SIZE_DEFAULT;
  GKeyFile *file = read_file();
  int width = g_key_file_get_integer(file, WINDOW_GROUP, "width", NULL);
  int height = g_key_file_get_integer(file, WINDOW_GROUP, "height", NULL);
  double split = g_key_file_get_double(file, WINDOW_GROUP, "split", NULL);

  if (width >= 300 && height >= 200 && width <= 20000 && height <= 20000) {
    size.width = width;
    size.height = height;
    size.maximized = g_key_file_get_boolean(file, WINDOW_GROUP, "maximized", NULL);
  }
  if (split >= 0.1 && split <= 0.9)
    size.split = split;
  g_key_file_free(file);
  return size;
}

void settings_save_window_size(const WindowSize *size)
{
  GKeyFile *file = read_file();

  g_key_file_set_integer(file, WINDOW_GROUP, "width", size->width);
  g_key_file_set_integer(file, WINDOW_GROUP, "height", size->height);
  g_key_file_set_double(file, WINDOW_GROUP, "split", size->split);
  g_key_file_set_boolean(file, WINDOW_GROUP, "maximized", size->maximized);
  write_file(file);
}

char **settings_recent(void)
{
  GKeyFile *file = read_file();
  char **recent = g_key_file_get_string_list(file, GROUP, "recent", NULL, NULL);

  g_key_file_free(file);
  return recent ? recent : g_new0(char *, 1);
}

void settings_add_recent(const char *folder)
{
  GKeyFile *file = read_file();
  char **old = settings_recent();
  const char *now[RECENT_KEPT] = { folder };
  gsize n = 1;

  for (int i = 0; old[i] && n < RECENT_KEPT; i++)
    if (strcmp(old[i], folder) != 0)
      now[n++] = old[i];
  g_key_file_set_string_list(file, GROUP, "recent", now, n);
  write_file(file);
  g_strfreev(old);
}

void settings_clear_recent(void)
{
  GKeyFile *file = read_file();

  g_key_file_remove_key(file, GROUP, "recent", NULL);
  write_file(file);
}

char *settings_short_path(const char *path)
{
  const char *home = g_get_home_dir();
  gsize size = strlen(home);

  char *text = g_str_has_prefix(path, home) && (path[size] == '/' || !path[size]) ? g_strconcat("~", path + size, NULL)
                                                                                  : g_strdup(path);
#ifdef G_OS_WIN32
  g_strdelimit(text, "/", '\\'); /* as Windows writes paths */
#endif
  return text;
}
