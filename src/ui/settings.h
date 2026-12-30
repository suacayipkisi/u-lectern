/* The settings (~/.config/u-lectern/settings.ini) and their popover. */
#pragma once

#include "app.h"

void settings_load(App *app);
void settings_save(App *app);

/* The folders opened last, newest first (g_strfreev), and one more. */
char **settings_recent(void);
void settings_add_recent(const char *folder);
/* A path with "~" for the home folder (g_free). */
char *settings_short_path(const char *path);

/* What the settings' choices change: applied by the window. */
typedef void (*SettingsFunc)(App *app, gpointer data);
GtkWidget *settings_popover(App *app, SettingsFunc changed, gpointer data);

/* ~/.config/u-lectern/<name>; the caller frees it. */
char *settings_path(const char *name);
