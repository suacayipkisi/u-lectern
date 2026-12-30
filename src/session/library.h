/*
 * The conversations Claude Code keeps on this computer (~/.claude/projects, or $CLAUDE_CONFIG_DIR): their names,
 * folders and times. Only the start and the end of each file are read. GLib and json-glib only.
 */
#pragma once

#include <gio/gio.h>

typedef struct {
  char *id;     /* for claude --resume */
  char *folder; /* where it ran, and must run again */
  char *title;  /* the user's name for it, else Claude Code's, else the first message's first line */
  gint64 time;  /* when it was last written to, seconds since 1970 */
} PastConversation;

/* All of them (PastConversation *), newest first. */
GPtrArray *library_read(void);
void library_read_async(GCancellable *cancel, GAsyncReadyCallback done, gpointer data);
GPtrArray *library_read_finish(GAsyncResult *result, GError **error);
