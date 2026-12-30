/* See events.h. */
#include "session/events.h"

#include <gio/gio.h>
#include <gio/gunixsocketaddress.h>
#include <glib/gstdio.h>
#include <string.h>

#define MAX_EVENT (64 * 1024 * 1024) /* a tool's result may be long; more than this is not read */
#define PIECE 65536

struct Events {
  GSocketService *service;
  GCancellable *cancel;
  char *dir, *path, *settings;
  EventFunc func;
  gpointer data;
  char *log;
};

/* The hooks a session gets. MessageDisplay is waited for by Claude Code before it shows each piece of an
 * answer, so none of them may take long: u-lectern-hook only passes the event on. */
static const char *const names[] = {
  "SessionStart", "SessionEnd",           "UserPromptSubmit",   "MessageDisplay",   "Stop",          "PreToolUse",
  "PostToolUse",  "PermissionRequest",    "PostToolUseFailure", "PermissionDenied", "SubagentStart", "SubagentStop",
  "ConfigChange", "PreSkillShellCommand", "InstructionsLoaded", "DirectoryAdded",
};

const char *event_string(JsonObject *event, const char *field)
{
  JsonNode *node = json_object_get_member(event, field);
  const char *text = node && JSON_NODE_HOLDS_VALUE(node) ? json_node_get_string(node) : NULL;

  return text ? text : "";
}

typedef struct {
  Events *events;
  GSocketConnection *connection;
  GByteArray *bytes;
} Reading;

static void reading_free(Reading *reading)
{
  g_object_unref(reading->connection);
  g_byte_array_free(reading->bytes, TRUE);
  g_free(reading);
}

static void read_next(Reading *reading);

static void deliver(Events *events, const GByteArray *bytes)
{
  JsonParser *parser = json_parser_new();

  if (json_parser_load_from_data(parser, (const char *)bytes->data, bytes->len, NULL)) {
    JsonNode *root = json_parser_get_root(parser);
    if (root && JSON_NODE_HOLDS_OBJECT(root)) {
      JsonObject *event = json_node_get_object(root);
      events->func(event_string(event, "hook_event_name"), event, events->data);
    }
  }
  g_object_unref(parser);
}

static void on_read(GObject *stream, GAsyncResult *result, gpointer data)
{
  Reading *reading = data;
  GError *error = NULL;
  GBytes *piece = g_input_stream_read_bytes_finish(G_INPUT_STREAM(stream), result, &error);
  gsize size = piece ? g_bytes_get_size(piece) : 0;

  if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { /* events is gone */
    g_error_free(error);
    reading_free(reading);
    return;
  }
  if (size > 0 && reading->bytes->len + size <= MAX_EVENT) {
    g_byte_array_append(reading->bytes, g_bytes_get_data(piece, NULL), (guint)size);
    g_bytes_unref(piece);
    read_next(reading);
    return;
  }
  g_clear_pointer(&piece, g_bytes_unref);
  if (!error && size == 0 && reading->bytes->len)
    deliver(reading->events, reading->bytes);
  g_clear_error(&error);
  reading_free(reading);
}

static void read_next(Reading *reading)
{
  g_input_stream_read_bytes_async(g_io_stream_get_input_stream(G_IO_STREAM(reading->connection)), PIECE,
                                  G_PRIORITY_DEFAULT, reading->events->cancel, on_read, reading);
}

/* Whether the other end is a program of the same user (where the system can tell). */
static gboolean same_user(GSocketConnection *connection)
{
#ifdef G_OS_WIN32
  return connection != NULL; /* the socket's folder is the user's own */
#else
  GCredentials *credentials = g_socket_get_credentials(g_socket_connection_get_socket(connection), NULL);
  GCredentials *own = g_credentials_new();
  gboolean same = credentials && g_credentials_is_same_user(credentials, own, NULL);

  g_clear_object(&credentials);
  g_object_unref(own);
  return same;
#endif
}

static gboolean on_incoming(GSocketService *service G_GNUC_UNUSED, GSocketConnection *connection,
                            GObject *source G_GNUC_UNUSED, Events *events)
{
  if (!same_user(connection))
    return TRUE;
  Reading *reading = g_new0(Reading, 1);
  reading->events = events;
  reading->connection = g_object_ref(connection);
  reading->bytes = g_byte_array_new();
  read_next(reading);
  return TRUE;
}

Events *events_new(EventFunc func, gpointer data, GError **error)
{
  Events *events = g_new0(Events, 1);
  GSocketAddress *address;
#ifdef G_OS_WIN32
  const char *base = g_get_tmp_dir(); /* its runtime folder is a cache cleaned up by others */
#else
  const char *base = g_get_user_runtime_dir();
#endif
  char *template = g_build_filename(base, "u-lectern-XXXXXX", NULL);

  events->func = func;
  events->data = data;
  events->cancel = g_cancellable_new();
  events->dir = g_mkdtemp(template); /* 0700: other users cannot reach the socket */
  if (!events->dir) {
    g_set_error(error, G_FILE_ERROR, g_file_error_from_errno(errno), "Cannot make a folder in %s", base);
    g_free(template);
    events_free(events);
    return NULL;
  }
  events->path = g_build_filename(events->dir, "events", NULL);
  events->log = g_build_filename(events->dir, "log", NULL);
  address = g_unix_socket_address_new(events->path);
  events->service = g_socket_service_new();
  gboolean listening = g_socket_listener_add_address(G_SOCKET_LISTENER(events->service), address, G_SOCKET_TYPE_STREAM,
                                                     G_SOCKET_PROTOCOL_DEFAULT, NULL, NULL, error);
  g_object_unref(address);
  if (!listening) {
    events_free(events);
    return NULL;
  }
  g_signal_connect(events->service, "incoming", G_CALLBACK(on_incoming), events);
  g_socket_service_start(events->service);
  return events;
}

void events_free(Events *events)
{
  if (!events)
    return;
  g_cancellable_cancel(events->cancel);
  g_object_unref(events->cancel);
  if (events->service) {
    g_socket_service_stop(events->service);
    g_socket_listener_close(G_SOCKET_LISTENER(events->service));
    g_object_unref(events->service);
  }
  if (events->path)
    g_unlink(events->path);
  if (events->settings)
    g_unlink(events->settings);
  if (events->log)
    g_unlink(events->log);
  g_free(events->log);
  g_free(events->settings);
  if (events->dir)
    g_rmdir(events->dir);
  g_free(events->path);
  g_free(events->dir);
  g_free(events);
}

const char *events_path(Events *events)
{
  return events->path;
}

const char *events_log_path(Events *events)
{
  return events->log;
}

/* The user's own --settings, as an object. */
static JsonObject *user_settings(const char *user)
{
  JsonParser *parser = json_parser_new();
  JsonObject *settings = NULL;
  const char *text = user;

  while (text && g_ascii_isspace(*text))
    text++;
  if (text && (*text == '{' ? json_parser_load_from_data(parser, text, -1, NULL)
                            : json_parser_load_from_file(parser, text, NULL))) {
    JsonNode *root = json_parser_get_root(parser);
    if (root && JSON_NODE_HOLDS_OBJECT(root))
      settings = json_object_ref(json_node_get_object(root));
  }
  g_object_unref(parser);
  return settings ? settings : json_object_new();
}

/* The member name of object as an object (or array), made when it is not there. */
static JsonObject *object_member(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);

  if (!node || !JSON_NODE_HOLDS_OBJECT(node))
    json_object_set_object_member(object, name, json_object_new());
  return json_object_get_object_member(object, name);
}

static JsonArray *array_member(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);

  if (!node || !JSON_NODE_HOLDS_ARRAY(node))
    json_object_set_array_member(object, name, json_array_new());
  return json_object_get_array_member(object, name);
}

/* An entry that runs hook, as it is (no shell), with argument (or NULL). */
static JsonObject *hook_entry(const char *hook, const char *argument)
{
  JsonObject *run = json_object_new(), *entry = json_object_new();
  JsonArray *runs = json_array_new(), *args = json_array_new();

  if (argument)
    json_array_add_string_element(args, argument);
  json_object_set_string_member(run, "type", "command");
  json_object_set_string_member(run, "command", hook);
  json_object_set_array_member(run, "args", args);
  json_object_set_int_member(run, "timeout", 5);
  json_array_add_object_element(runs, run);
  json_object_set_array_member(entry, "hooks", runs);
  return entry;
}

/* What a SessionStart hook prints to add text to the conversation. */
static char *context_answer(const char *text)
{
  JsonObject *answer = json_object_new(), *output = json_object_new();
  JsonNode *root = json_node_new(JSON_NODE_OBJECT);

  json_object_set_string_member(output, "hookEventName", "SessionStart");
  json_object_set_string_member(output, "additionalContext", text);
  json_object_set_object_member(answer, "hookSpecificOutput", output);
  json_node_take_object(root, answer);
  char *json = json_to_string(root, FALSE);
  json_node_unref(root);
  return json;
}

char *events_settings(const char *hook, const char *user, const char *tell_resumed)
{
  JsonObject *settings = user_settings(user), *hooks = object_member(settings, "hooks");
  JsonNode *root = json_node_new(JSON_NODE_OBJECT);
  char *text;

  for (gsize i = 0; i < G_N_ELEMENTS(names); i++)
    json_array_add_object_element(array_member(hooks, names[i]), hook_entry(hook, NULL));
  if (tell_resumed) {
    char *answer = context_answer(tell_resumed);
    JsonObject *entry = hook_entry(hook, answer);
    json_object_set_string_member(entry, "matcher", "resume|fork");
    json_array_add_object_element(array_member(hooks, "SessionStart"), entry);
    g_free(answer);
  }
  json_node_take_object(root, settings);
  text = json_to_string(root, FALSE);
  json_node_unref(root);
  return text;
}

char *events_settings_file(Events *events, const char *hook, const char *user, const char *tell_resumed)
{
  char *text = events_settings(hook, user, tell_resumed);

  if (!events->settings)
    events->settings = g_build_filename(events->dir, "settings.json", NULL);
  gboolean ok = g_file_set_contents_full(events->settings, text, -1, G_FILE_SET_CONTENTS_CONSISTENT, 0600, NULL);
  g_free(text);
  return ok ? g_strdup(events->settings) : NULL;
}
