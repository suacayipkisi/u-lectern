/* The terminal Claude Code itself runs in, unchanged: everything it can do, it does here. */
#pragma once

#include "app.h"

typedef struct Terminal Terminal;

typedef struct {
  void (*started)(int pid, gpointer data);
  void (*ended)(int status, const char *error, gpointer data); /* error: it could not start */
} TerminalFuncs;

Terminal *terminal_new(App *app, const TerminalFuncs *funcs, gpointer data, GtkWidget **widget);

/* Runs argv in folder with $ULECTERN_SOCKET set to socket (freed: neither). */
void terminal_run(Terminal *terminal, const char *folder, char **argv, const char *socket);

/* What the settings say of it: font, size, colors, lines kept, bell. */
void terminal_restyle(Terminal *terminal);
