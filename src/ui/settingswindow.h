/* The Settings window: pages of settings.h's values, applied and saved as they change. */
#pragma once

#include "app.h"

typedef struct {
  void (*changed)(gpointer data);       /* one changed: show it (or NULL) */
  void (*save_sessions)(gpointer data); /* set up the encrypted record (or NULL: not from here) */
} SettingsFuncs;

void settings_window_show(App *app, const SettingsFuncs *funcs, gpointer data);
