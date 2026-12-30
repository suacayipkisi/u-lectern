/* What the window's parts share. */
#pragma once

#include <gtk/gtk.h>
#include <gtksourceview/gtksource.h>

#define DEFAULT_FONT "monospace 11"

typedef struct App {
  GtkWindow *window;
  struct {
    char *font;           /* the terminal's and code blocks' (a Pango description), or NULL: DEFAULT_FONT */
    char *color_theme;    /* ui/palette.c's id */
    double font_scale;    /* the terminal's text size */
    double preview_scale; /* the answers' text size */
    gboolean ask_math;    /* tell Claude that math is drawn (MATH_PROMPT in ui/window.c) */
  } settings;
} App;
