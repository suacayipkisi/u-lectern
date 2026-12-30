/* See agy.h. */
#include "session/agy.h"

#include <glib/gstdio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define LOOK_MS 100
#define ID_LENGTH 36
#define LONGEST_LINE (64 << 20)

/* A file that grows, read line by line. */
typedef struct {
  char *path;
  gint64 at;
  GString *rest; /* the last line, as far as it is there */
} Tail;

typedef struct {
  char *id, *tool;
  JsonObject *input;
} Call;

struct Agy {
  char *data_dir, *folder, *session;
  EventFunc func;
  gpointer data;
  gint64 start; /* seconds since 1970 */
  Tail log, transcript;
  GQueue *calls;       /* Call *: their results come in this order */
  GHashTable *decided; /* step -> what the user said */
  JsonParser *parser;
  guint timer;
};

/* Files ---------------------------------------------------------------------------------------- */

static void tail_set(Tail *tail, char *path)
{
  g_free(tail->path);
  tail->path = path;
  tail->at = 0;
  if (tail->rest)
    g_string_truncate(tail->rest, 0);
  else
    tail->rest = g_string_new(NULL);
}

static void tail_clear(Tail *tail)
{
  g_free(tail->path);
  if (tail->rest)
    g_string_free(tail->rest, TRUE);
}

/* The whole lines that are new, or NULL (g_free). */
static char *tail_read(Tail *tail)
{
  FILE *file = tail->path ? g_fopen(tail->path, "rb") : NULL;
  char buffer[65536], *lines = NULL;
  gsize n;

  if (!file)
    return NULL;
  if (fseek(file, (long)tail->at, SEEK_SET) == 0) {
    while ((n = fread(buffer, 1, sizeof buffer, file)) > 0) {
      g_string_append_len(tail->rest, buffer, (gssize)n);
      tail->at += (gint64)n;
    }
  }
  fclose(file);
  gsize size = tail->rest->len;
  while (size > 0 && tail->rest->str[size - 1] != '\n')
    size--;
  if (size) {
    lines = g_strndup(tail->rest->str, size);
    g_string_erase(tail->rest, 0, (gssize)size);
  } else if (tail->rest->len > LONGEST_LINE) {
    g_string_truncate(tail->rest, 0);
  }
  return lines;
}

/* Events --------------------------------------------------------------------------------------- */

static void call_free(gpointer data)
{
  Call *call = data;

  g_free(call->id);
  g_free(call->tool);
  json_object_unref(call->input);
  g_free(call);
}

static JsonObject *event_new(Agy *agy, gboolean replayed)
{
  JsonObject *event = json_object_new();

  json_object_set_string_member(event, "session_id", agy->session);
  json_object_set_string_member(event, "cwd", agy->folder);
  if (replayed)
    json_object_set_boolean_member(event, "replayed", TRUE);
  return event;
}

static void send_event(Agy *agy, const char *name, JsonObject *event)
{
  agy->func(name, event, agy->data);
  json_object_unref(event);
}

static JsonObject *call_event(Agy *agy, const Call *call, gboolean replayed)
{
  JsonObject *event = event_new(agy, replayed);

  json_object_set_string_member(event, "tool_use_id", call->id);
  json_object_set_string_member(event, "tool_name", call->tool);
  json_object_set_object_member(event, "tool_input", json_object_ref(call->input));
  return event;
}

/* The arguments that name a file or a folder, over the versions of agy. */
static const char *path_in(JsonObject *args)
{
  static const char *const names[] = { "Path", "AbsolutePath", "TargetFile", "DirectoryPath", "SearchPath" };

  for (gsize i = 0; i < G_N_ELEMENTS(names); i++)
    if (*event_string(args, names[i]))
      return event_string(args, names[i]);
  return "";
}

/* A call of agy's with Claude Code's names, which the access rules know. */
static Call *call_new(JsonObject *tool, gint64 step, guint number)
{
  static const struct {
    const char *name, *as, *from, *to; /* from: the argument that becomes to; NULL: the path */
  } tools[] = {
    { "run_command", "Bash", "CommandLine", "command" },
    { "read_file", "Read", NULL, "file_path" },
    { "view_file", "Read", NULL, "file_path" },
    { "write_file", "Write", NULL, "file_path" },
    { "write_to_file", "Write", NULL, "file_path" },
    { "edit_file", "Edit", NULL, "file_path" },
    { "replace_file_content", "Edit", NULL, "file_path" },
    { "multi_replace_file_content", "Edit", NULL, "file_path" },
    { "search_web", "WebSearch", "query", "query" },
    { "read_url_content", "WebFetch", "Url", "url" },
  };
  Call *call = g_new0(Call, 1);
  const char *name = event_string(tool, "name");
  JsonNode *node = json_object_get_member(tool, "args");
  JsonObject *args = node && JSON_NODE_HOLDS_OBJECT(node) ? json_node_get_object(node) : NULL;

  call->id = g_strdup_printf("%" G_GINT64_FORMAT ".%u", step, number);
  call->input = args ? json_object_ref(args) : json_object_new();
  const char *path = path_in(call->input);
  if (g_str_has_prefix(path, "file://"))
    path += strlen("file://");
  for (gsize i = 0; i < G_N_ELEMENTS(tools) && !call->tool; i++) {
    if (strcmp(name, tools[i].name) != 0)
      continue;
    char *value = g_strdup(tools[i].from ? event_string(call->input, tools[i].from) : path);
    call->tool = g_strdup(tools[i].as);
    json_object_set_string_member(call->input, tools[i].to, value);
    g_free(value);
  }
  if (!call->tool && *event_string(call->input, "ServerName"))
    call->tool =
        g_strdup_printf("mcp__%s__%s", event_string(call->input, "ServerName"), event_string(call->input, "ToolName"));
  if (!call->tool) {
    char *value = g_strdup(path);
    call->tool = g_strdup(name);
    if (*value)
      json_object_set_string_member(call->input, "path", value);
    g_free(value);
  }
  return call;
}

/* What the user typed, without what agy adds to it. */
static char *typed(const char *text)
{
  static const char open[] = "<USER_REQUEST>", close[] = "</USER_REQUEST>";
  const char *from = strstr(text, open), *to = from ? strstr(from, close) : NULL;

  if (!from)
    return g_strdup(text);
  from += strlen(open);
  return g_strstrip(to ? g_strndup(from, (gsize)(to - from)) : g_strdup(from));
}

static void on_answer(Agy *agy, JsonObject *line, gint64 step, gboolean replayed)
{
  const char *text = event_string(line, "content");
  JsonNode *node = json_object_get_member(line, "tool_calls");
  JsonArray *tools = node && JSON_NODE_HOLDS_ARRAY(node) ? json_node_get_array(node) : NULL;
  guint count = tools ? json_array_get_length(tools) : 0;

  if (*text) {
    JsonObject *event = event_new(agy, replayed);
    char *id = g_strdup_printf("%" G_GINT64_FORMAT, step);
    json_object_set_string_member(event, "message_id", id);
    json_object_set_int_member(event, "index", 0);
    json_object_set_boolean_member(event, "final", TRUE);
    json_object_set_string_member(event, "delta", text);
    send_event(agy, "MessageDisplay", event);
    g_free(id);
  }
  for (guint i = 0; i < count; i++) {
    JsonNode *tool = json_array_get_element(tools, i);
    if (!JSON_NODE_HOLDS_OBJECT(tool))
      continue;
    Call *call = call_new(json_node_get_object(tool), step, i);
    g_queue_push_tail(agy->calls, call);
    send_event(agy, "PreToolUse", call_event(agy, call, replayed));
  }
  if (!count) { /* nothing more to do: the turn is over */
    g_queue_clear_full(agy->calls, call_free);
    send_event(agy, "Stop", event_new(agy, replayed));
  }
}

static void on_result(Agy *agy, JsonObject *line, gint64 step, gboolean replayed)
{
  Call *call = g_queue_pop_head(agy->calls);
  gboolean failed = strcmp(event_string(line, "status"), "ERROR") == 0;
  const char *decided = g_hash_table_lookup(agy->decided, GINT_TO_POINTER((int)step));

  if (!call)
    return;
  JsonObject *event = call_event(agy, call, replayed);
  json_object_set_string_member(event, failed ? "error" : "tool_response", event_string(line, "content"));
  json_object_set_string_member(event, "decided", decided ? decided : "not asked");
  send_event(agy, failed ? "PostToolUseFailure" : "PostToolUse", event);
  call_free(call);
}

static void on_step(Agy *agy, JsonObject *line)
{
  const char *type = event_string(line, "type");
  gint64 step = json_object_get_int_member_with_default(line, "step_index", -1);
  GDateTime *made = g_date_time_new_from_iso8601(event_string(line, "created_at"), NULL);
  gboolean replayed = made && g_date_time_to_unix(made) < agy->start;

  g_clear_pointer(&made, g_date_time_unref);
  if (strcmp(type, "USER_INPUT") == 0) {
    JsonObject *event = event_new(agy, replayed);
    char *text = typed(event_string(line, "content"));
    json_object_set_string_member(event, "prompt", text);
    g_free(text);
    send_event(agy, "UserPromptSubmit", event);
  } else if (strcmp(type, "PLANNER_RESPONSE") == 0) {
    on_answer(agy, line, step, replayed);
  } else if (strcmp(event_string(line, "source"), "MODEL") == 0) { /* a call's: "GENERIC" */
    on_result(agy, line, step, replayed);
  }
}

/* The files' lines ----------------------------------------------------------------------------- */

static void set_session(Agy *agy, const char *id)
{
  if (g_strcmp0(agy->session, id) == 0)
    return;
  g_set_str(&agy->session, id);
  g_queue_clear_full(agy->calls, call_free);
  g_hash_table_remove_all(agy->decided);
  tail_set(&agy->transcript,
           g_build_filename(agy->data_dir, "brain", id, ".system_generated", "logs", "transcript_full.jsonl", NULL));
  JsonObject *event = event_new(agy, FALSE);
  json_object_set_string_member(event, "source", "startup");
  send_event(agy, "SessionStart", event);
}

/* The conversation's id after mark in a line of the log, or NULL (g_free). */
static char *id_after(const char *line, const char *mark)
{
  const char *at = strstr(line, mark);
  char *id = at ? g_strndup(at + strlen(mark), ID_LENGTH) : NULL;

  if (id && !g_uuid_string_is_valid(id))
    g_clear_pointer(&id, g_free);
  return id;
}

static void on_log_line(Agy *agy, const char *line)
{
  static const char *const marks[] = { "] Sending user message to conversation ",
                                       "] Forwarding user message to conversation ", "] Streaming conversation " };
  static const char asked[] = "] Tool confirmation for conversation ";
  char *id = NULL;

  for (gsize i = 0; i < G_N_ELEMENTS(marks) && !id; i++)
    id = id_after(line, marks[i]);
  if (id) {
    set_session(agy, id);
    g_free(id);
    return;
  }
  id = id_after(line, asked);
  const char *step = id ? strstr(line, " step ") : NULL;
  if (step && g_strcmp0(id, agy->session) == 0)
    g_hash_table_insert(agy->decided, GINT_TO_POINTER(atoi(step + strlen(" step "))),
                        strstr(step, "approved=true") ? "you" : "not allowed by you");
  g_free(id);
}

static void each_line(Agy *agy, char *lines, gboolean log)
{
  for (char *line = lines, *end; line && *line; line = end) {
    end = strchr(line, '\n');
    if (end)
      *end++ = '\0';
    if (log) {
      on_log_line(agy, line);
    } else if (json_parser_load_from_data(agy->parser, line, -1, NULL)) {
      JsonNode *root = json_parser_steal_root(agy->parser);
      if (root && JSON_NODE_HOLDS_OBJECT(root))
        on_step(agy, json_node_get_object(root));
      g_clear_pointer(&root, json_node_unref);
    }
  }
  g_free(lines);
}

void agy_read(Agy *agy)
{
  each_line(agy, tail_read(&agy->log), TRUE); /* first: what was allowed comes before what came of it */
  each_line(agy, tail_read(&agy->transcript), FALSE);
}

static gboolean look(gpointer agy)
{
  agy_read(agy);
  return G_SOURCE_CONTINUE;
}

char *agy_data_dir(void)
{
  return g_build_filename(g_get_home_dir(), ".gemini", "antigravity-cli", NULL);
}

Agy *agy_new(const char *data_dir, const char *log, const char *folder, EventFunc func, gpointer data)
{
  Agy *agy = g_new0(Agy, 1);

  agy->data_dir = g_strdup(data_dir);
  agy->folder = g_strdup(folder);
  agy->func = func;
  agy->data = data;
  agy->start = g_get_real_time() / G_USEC_PER_SEC;
  agy->calls = g_queue_new();
  agy->decided = g_hash_table_new(NULL, NULL);
  agy->parser = json_parser_new();
  tail_set(&agy->log, g_strdup(log));
  agy->timer = g_timeout_add(LOOK_MS, look, agy);
  return agy;
}

void agy_free(Agy *agy)
{
  if (!agy)
    return;
  g_source_remove(agy->timer);
  g_queue_free_full(agy->calls, call_free);
  g_hash_table_destroy(agy->decided);
  g_object_unref(agy->parser);
  tail_clear(&agy->log);
  tail_clear(&agy->transcript);
  g_free(agy->data_dir);
  g_free(agy->folder);
  g_free(agy->session);
  g_free(agy);
}
