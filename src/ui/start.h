/* The window shown when no folder was given and there is no terminal to take it from (the applications menu):
 * the last projects, and a button for another folder. */
#pragma once

#include <gtk/gtk.h>

/* Opens it also when the settings want the last project back. */
#define START_ARGUMENT "--start"

void start_window_new(GtkApplication *application);
