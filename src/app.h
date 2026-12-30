/* What the window's parts share. */
#pragma once

#include "fonts.h"
#include "session/agent.h"

#include <gtk/gtk.h>
#include <gtksourceview/gtksource.h>

#define DEFAULT_FONT FONT_CODE_FIRST " 11"
#define SYSTEM_FONT "system"

typedef enum { ANSWERS_RIGHT, ANSWERS_LEFT, ANSWERS_BELOW } AnswersSide;

typedef struct App {
  GtkWindow *window;
  struct {                   /* ui/settings.c has their names and defaults */
    char *font;              /* the terminal's and code blocks' (a Pango description), or NULL: DEFAULT_FONT */
    char *interface_font;    /* the windows' font, or NULL: Inter; "system": the desktop's */
    char *answers_font;      /* the answers' text, or NULL: the interface's */
    char *color_theme;       /* ui/palette.c's id */
    char *args[AGENT_COUNT]; /* more arguments for each start, as in a shell, or NULL */
    int agent;               /* Agent: what a project opens with */
    double font_scale;       /* the terminal's text size */
    double preview_scale;    /* the answers' text size */
    double line_height;      /* the terminal's, times the font's */
    int scrollback;          /* lines */
    int answers_side;        /* AnswersSide */
    int answers_width;       /* the text column's largest width at scale 1, pixels */
    gboolean ask_math;       /* tell Claude that math is drawn (MATH_PROMPT in ui/window.c) */
    gboolean bell;           /* the terminal's bell sounds */
    gboolean show_answers;
    gboolean reopen;        /* from the applications menu: the last project, without asking */
    gboolean resume;        /* a project opens with its last conversation */
    gboolean close_at_exit; /* the window goes with Claude Code */
    gboolean keep_size;     /* the window's size and its parts' from the last time */
  } settings;
} App;
