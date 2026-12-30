/* The settings (~/.config/ulaude/settings.ini) and their popover. */
#pragma once

#include "app.h"

void settings_load(App *app);
void settings_save(App *app);

/* What the settings' choices change: applied by the window. */
typedef void (*SettingsFunc)(App *app, gpointer data);
GtkWidget *settings_popover(App *app, SettingsFunc changed, gpointer data);

/* ~/.config/ulaude/<name>; the caller frees it. */
char *settings_path(const char *name);
