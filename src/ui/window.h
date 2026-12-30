/* The window: Claude Code's or agy's terminal, and its answers beside it. */
#pragma once

#include "app.h"

/* folder: where the program runs; args: what it is given (NULL-ended). */
void window_new(GtkApplication *application, Agent agent, const char *folder, char **args);

/* A Markdown file alone in a window. */
void window_new_viewer(GtkApplication *application, const char *path);
