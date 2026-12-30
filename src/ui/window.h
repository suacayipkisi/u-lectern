/* The window: Claude Code's terminal on the left, its answers on the right. */
#pragma once

#include "app.h"

/* folder: where Claude Code runs; args: what it is given (NULL-ended). */
void window_new(GtkApplication *application, const char *folder, char **args);

/* A Markdown file alone in a window. */
void window_new_viewer(GtkApplication *application, const char *path);
