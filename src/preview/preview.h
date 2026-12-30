/*
 * The conversation shown as styled text: each message is Markdown (md4c, TeX math included) appended to one
 * read-only GtkTextView. Only the last message is rendered again as it grows, so a long conversation costs no
 * more per update than a short one.
 */
#pragma once

#include "app.h"

typedef struct Preview Preview;

typedef enum {
  MESSAGE_ANSWER, /* Markdown */
  MESSAGE_PROMPT, /* what the user wrote: shown as it is, in a box */
} MessageKind;

/* An empty conversation: its widget (a scrolled window) in *widget, the Preview freed with it. dir: where
 * relative links and images are. */
Preview *preview_new(App *app, const char *dir, GtkWidget **widget);
void preview_set_dir(Preview *p, const char *dir);

/* A message at the end; the last message's whole text again (it is still being written); all of them gone. */
void preview_add(Preview *p, MessageKind kind, const char *text);
void preview_set_last(Preview *p, const char *text);
/* A message before the one at index (what was said earlier, once it is read). */
void preview_insert(Preview *p, guint index, MessageKind kind, const char *text);
void preview_clear(Preview *p);
guint preview_count(Preview *p);

/* The view goes to its end and follows it again. */
void preview_follow_end(Preview *p);

void preview_set_zoom(Preview *p, double scale);

/* The settings changed (theme, fonts, sizes): every preview takes them. */
void preview_restyle_all(void);
