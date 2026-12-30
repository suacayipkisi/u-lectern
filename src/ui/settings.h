/* The settings: ~/.config/u-lectern/settings.ini. Their window is settingswindow.h. */
#pragma once

#include "app.h"

void settings_load(App *app);
void settings_free(App *app);
/* Writes one setting, given by its place (&app->settings.font), and leaves the others as they are in the file: another
 * window may have changed them. */
void settings_save(App *app, gconstpointer field);

typedef struct {
  int width, height;
  double split; /* the first part's share of the window */
  gboolean maximized;
} WindowSize;

#define WINDOW_SIZE_DEFAULT { 1360, 820, 0.515, FALSE }

/* The window's size when one was closed last. */
WindowSize settings_window_size(void);
void settings_save_window_size(const WindowSize *size);

/* The folders opened last, newest first (g_strfreev), one more, and none. */
char **settings_recent(void);
void settings_add_recent(const char *folder);
void settings_clear_recent(void);
/* A path with "~" for the home folder (g_free). */
char *settings_short_path(const char *path);

/* ~/.config/u-lectern/<name>; the caller frees it. */
char *settings_path(const char *name);
