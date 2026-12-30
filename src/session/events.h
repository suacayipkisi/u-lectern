/*
 * What Claude Code reports through its hooks: a Unix socket of this window's own, which u-lectern-hook writes
 * each event's JSON to, one per connection. GLib, GIO and json-glib only.
 */
#pragma once

#include <json-glib/json-glib.h>

typedef struct Events Events;

/* An event: its name ("MessageDisplay") and fields. */
typedef void (*EventFunc)(const char *name, JsonObject *event, gpointer data);

/* Starts listening; NULL and error when it cannot. */
Events *events_new(EventFunc func, gpointer data, GError **error);
void events_free(Events *events);

/* The socket's path, for $ULECTERN_SOCKET. */
const char *events_path(Events *events);

/* Where a program may write its log: beside the socket, gone with it. */
const char *events_log_path(Events *events);

/* The settings that add the hooks to a session (claude --settings): hook is u-lectern-hook's path; user, the
 * JSON or the file the user gave --settings themselves (or NULL), whose settings are kept. tell_resumed: told to
 * Claude once when an earlier conversation goes on (or NULL), as that keeps the system prompt it began with. */
char *events_settings(const char *hook, const char *user, const char *tell_resumed);
/* The same written to a file beside the socket; its path (g_free), NULL when it cannot be written. */
char *events_settings_file(Events *events, const char *hook, const char *user, const char *tell_resumed);

/* A string field, or "" when it is missing or something else. */
const char *event_string(JsonObject *event, const char *field);
