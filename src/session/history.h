/*
 * The messages of a session resumed: read from its transcript, a file with one JSON object per line. Its
 * format is Claude Code's own and may change: lines not understood are left out. Only used for what was said
 * before this window opened; what comes after arrives as events. GLib and json-glib only.
 */
#pragma once

#include <gio/gio.h>

typedef struct {
  gboolean prompt; /* the user's, else Claude's */
  char *text;
} HistoryMessage;

/* The messages (HistoryMessage *) of the conversation the transcript ends with: messages taken back by a
 * rewind and those of subagents are not in it. Empty when it cannot be read. */
GPtrArray *history_read(const char *path);

/* The same in a thread. */
void history_read_async(const char *path, GCancellable *cancel, GAsyncReadyCallback done, gpointer data);
GPtrArray *history_read_finish(GAsyncResult *result, GError **error);

/* What the user typed, out of a prompt as Claude Code passes it on (marks around pasted text go); NULL when it
 * is not the user's (a background task's report, a command's output). */
char *history_prompt(const char *text);
