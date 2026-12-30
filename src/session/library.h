/*
 * The conversations Claude Code and agy keep on this computer: their names, folders and times. Claude Code's are in
 * ~/.claude/projects (or $CLAUDE_CONFIG_DIR), and only the start and the end of each file are read; agy's are listed in
 * its history.jsonl. GLib and json-glib only.
 */
#pragma once

#include "session/agent.h"

#include <gio/gio.h>

typedef struct {
  Agent agent;
  char *id;     /* for --resume */
  char *folder; /* where it ran, and must run again */
  char *title;  /* the user's name for it, else Claude Code's, else the first message's first line */
  gint64 time;  /* when it was last written to, seconds since 1970 */
} PastConversation;

/* All of them (PastConversation *), newest first. */
GPtrArray *library_read(void);
void library_read_async(GCancellable *cancel, GAsyncReadyCallback done, gpointer data);
GPtrArray *library_read_finish(GAsyncResult *result, GError **error);
