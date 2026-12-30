/* See access.h. */
#include "access/access.h"

#include "identity.h"

#include "session/history.h"

#include <glib/gstdio.h>
#include <string.h>

struct AccessLog {
  RulesContext rules;
  char *session;
  GPtrArray *entries;
  GHashTable *open; /* tool_use_id -> Access *: calls not done */
  gsize sent;
  AccessFunc func;
  gpointer data;
};

static const char *string_of(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);
  const char *text = node && JSON_NODE_HOLDS_VALUE(node) ? json_node_get_string(node) : NULL;

  return text ? text : "";
}

static gint64 int_of(JsonObject *object, const char *name, gint64 other)
{
  JsonNode *node = json_object_get_member(object, name);

  return node && JSON_NODE_HOLDS_VALUE(node) ? json_node_get_int(node) : other;
}

static JsonObject *object_of(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);

  return node && JSON_NODE_HOLDS_OBJECT(node) ? json_node_get_object(node) : NULL;
}

void access_free(gpointer data)
{
  Access *entry = data;

  g_free(entry->id);
  g_free(entry->tool);
  g_free(entry->detail);
  g_free(entry->decision);
  g_free(entry->mode);
  g_free(entry->folder);
  g_free(entry->agent);
  g_free(entry->received);
  g_free(entry);
}

/* The user's own list of paths that matter: one a line in ~/.config/u-lectern/watch.txt, # for a comment. */
static char **read_watched(const char *home)
{
  char *path = g_build_filename(g_get_user_config_dir(), ULECTERN_NAME, "watch.txt", NULL), *text = NULL;
  GPtrArray *paths = g_ptr_array_new();

  if (g_file_get_contents(path, &text, NULL, NULL)) {
    char **lines = g_strsplit(text, "\n", -1);
    for (int i = 0; lines[i]; i++) {
      const char *line = g_strstrip(lines[i]);
      if (*line && *line != '#')
        g_ptr_array_add(paths, g_canonicalize_filename(g_str_has_prefix(line, "~/") ? line + 2 : line, home));
    }
    g_strfreev(lines);
  }
  g_free(text);
  g_free(path);
  g_ptr_array_add(paths, NULL);
  return (char **)g_ptr_array_free(paths, FALSE);
}

AccessLog *access_log_new(const char *project, AccessFunc func, gpointer data)
{
  AccessLog *log = g_new0(AccessLog, 1);

  log->rules.home = g_strdup(g_get_home_dir());
  log->rules.project = g_strdup(project);
  log->rules.watched = read_watched(log->rules.home);
  log->entries = g_ptr_array_new_with_free_func(access_free);
  log->open = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  log->session = g_strdup("");
  log->func = func;
  log->data = data;
  return log;
}

void access_log_free(AccessLog *log)
{
  g_hash_table_destroy(log->open);
  g_ptr_array_free(log->entries, TRUE);
  g_strfreev(log->rules.watched);
  g_free(log->rules.home);
  g_free(log->rules.project);
  g_free(log->session);
  g_free(log);
}

static void changed(AccessLog *log, const Access *entry)
{
  if (log->func)
    log->func(log, entry, log->data);
}

void access_log_reset(AccessLog *log, const char *session)
{
  g_set_str(&log->session, session);
  g_hash_table_remove_all(log->open);
  g_ptr_array_set_size(log->entries, 0);
  log->sent = 0;
  changed(log, NULL);
}

const char *access_log_session(AccessLog *log)
{
  return log->session;
}

const GPtrArray *access_log_entries(AccessLog *log)
{
  return log->entries;
}

gsize access_log_sent(AccessLog *log)
{
  return log->sent;
}

RulesContext *access_log_rules(AccessLog *log)
{
  return &log->rules;
}

gboolean access_log_busy(AccessLog *log)
{
  return g_hash_table_size(log->open) > 0;
}

/* A new entry with what every event says. */
static Access *add_entry(AccessLog *log, AccessKind kind, const char *tool, const char *detail, JsonObject *event)
{
  Access *entry = g_new0(Access, 1);

  entry->kind = kind;
  entry->time = g_get_real_time();
  entry->id = g_strdup(event ? string_of(event, "tool_use_id") : "");
  entry->tool = g_strdup(tool);
  entry->detail = g_utf8_make_valid(detail, -1);
  entry->decision = g_strdup("");
  entry->mode = g_strdup(event ? string_of(event, "permission_mode") : "");
  entry->folder = g_strdup(event ? string_of(event, "cwd") : "");
  entry->agent = g_strdup(event && json_object_has_member(event, "agent_id") ? string_of(event, "agent_type") : "");
  entry->received = g_strdup("");
  entry->duration = -1;
  g_ptr_array_add(log->entries, entry);
  return entry;
}

/* What a call is about: its command, file, address; else its input as JSON. */
static char *detail_of(JsonObject *input)
{
  static const char *const fields[] = { "command", "file_path", "notebook_path", "url",
                                        "query",   "pattern",   "skill",         "description" };

  if (!input)
    return g_strdup("");
  for (gsize i = 0; i < G_N_ELEMENTS(fields); i++) {
    const char *text = string_of(input, fields[i]), *path = string_of(input, "path");
    if (*text)
      return strcmp(fields[i], "pattern") == 0 && *path ? g_strdup_printf("%s in %s", text, path) : g_strdup(text);
  }
  JsonNode *node = json_node_new(JSON_NODE_OBJECT);
  json_node_set_object(node, input);
  char *text = json_to_string(node, FALSE);
  json_node_unref(node);
  return text;
}

static AccessFlags flags_of(AccessLog *log, const char *tool, JsonObject *input, const char *mode)
{
  AccessFlags flags = 0;
  gboolean writes = strcmp(tool, "Write") == 0 || strcmp(tool, "Edit") == 0 || strcmp(tool, "MultiEdit") == 0 ||
                    strcmp(tool, "NotebookEdit") == 0;

  if (input && *string_of(input, "command"))
    flags |= rules_command(&log->rules, string_of(input, "command"));
  if (input && *string_of(input, "file_path"))
    flags |= rules_path(&log->rules, string_of(input, "file_path"), writes);
  if (input && *string_of(input, "path"))
    flags |= rules_path(&log->rules, string_of(input, "path"), writes);
  if (g_str_has_prefix(tool, "mcp__") || g_str_has_prefix(tool, "Web"))
    flags |= FLAG_NETWORK;
  if (strcmp(mode, "bypassPermissions") == 0)
    flags |= FLAG_PRIVILEGE;
  return flags;
}

/* What let a call run that nobody was asked about. */
static const char *silent_decision(const char *mode)
{
  static const char *const names[][2] = {
    { "auto", "auto mode" },
    { "acceptEdits", "edits accepted or rule" },
    { "bypassPermissions", "no checks" },
    { "dontAsk", "rule" },
  };

  for (gsize i = 0; i < G_N_ELEMENTS(names); i++)
    if (strcmp(mode, names[i][0]) == 0)
      return names[i][1];
  return "rule or default";
}

static void take_result(AccessLog *log, Access *entry, JsonObject *event, const char *field)
{
  JsonNode *node = json_object_get_member(event, field);
  char *text = !node                         ? g_strdup("")
               : JSON_NODE_HOLDS_VALUE(node) ? g_strdup(string_of(event, field))
                                             : json_to_string(node, TRUE);
  JsonObject *object = node && JSON_NODE_HOLDS_OBJECT(node) ? json_node_get_object(node) : NULL;

  if (object && json_object_has_member(object, "stdout")) { /* a command's output, as it was */
    g_free(text);
    text = g_strconcat(string_of(object, "stdout"), *string_of(object, "stderr") ? "\n" : "",
                       string_of(object, "stderr"), NULL);
  } else if (object && object_of(object, "file") && *string_of(object_of(object, "file"), "content")) {
    g_free(text);
    text = g_strdup(string_of(object_of(object, "file"), "content"));
  }
  entry->size = strlen(text);
  log->sent += entry->size;
  g_free(entry->received);
  if (entry->size > RECEIVED_KEPT)
    text[RECEIVED_KEPT] = '\0';
  entry->received = g_utf8_make_valid(text, -1);
  g_free(text);
}

/* Calls asked about that never ran: the user said no (or stopped the turn). */
static void close_open(AccessLog *log)
{
  GHashTableIter iter;
  gpointer value;

  g_hash_table_iter_init(&iter, log->open);
  while (g_hash_table_iter_next(&iter, NULL, &value)) {
    Access *entry = value;
    if (*entry->agent)
      continue; /* a subagent in the background works on */
    g_set_str(&entry->decision, strcmp(entry->decision, "asking you") == 0 ? "not allowed by you" : "did not finish");
    entry->done = TRUE;
    g_hash_table_iter_remove(&iter);
    changed(log, entry);
  }
}

static void on_before(AccessLog *log, JsonObject *event)
{
  const char *tool = string_of(event, "tool_name");
  JsonObject *input = object_of(event, "tool_input");
  char *detail = detail_of(input);
  Access *entry = add_entry(log, ACCESS_TOOL, tool, detail, event);

  g_free(detail);
  g_set_str(&entry->decision, "running");
  entry->flags = flags_of(log, tool, input, entry->mode);
  g_hash_table_replace(log->open, g_strdup(entry->id), entry);
  changed(log, entry);
}

/* The question has no call id: it is about the newest open call of that tool with that input. */
static void on_question(AccessLog *log, JsonObject *event)
{
  char *detail = detail_of(object_of(event, "tool_input"));

  for (guint i = log->entries->len; i-- > 0;) {
    Access *entry = g_ptr_array_index(log->entries, i);
    if (!entry->done && strcmp(entry->tool, string_of(event, "tool_name")) == 0 && strcmp(entry->detail, detail) == 0) {
      g_set_str(&entry->decision, "asking you");
      changed(log, entry);
      break;
    }
  }
  g_free(detail);
}

static void on_after(AccessLog *log, JsonObject *event, const char *field)
{
  Access *entry = g_hash_table_lookup(log->open, string_of(event, "tool_use_id"));

  if (!entry) { /* its start was missed */
    on_before(log, event);
    entry = g_ptr_array_index(log->entries, log->entries->len - 1);
  }
  const char *decided = string_of(event, "decided"); /* agy's: session/agy.h */
  if (!*decided)
    decided = strcmp(entry->decision, "asking you") == 0 ? "you" : silent_decision(entry->mode);
  g_set_str(&entry->decision, decided);
  entry->duration = int_of(event, "duration_ms", -1);
  entry->done = TRUE;
  take_result(log, entry, event, field);
  g_hash_table_remove(log->open, entry->id);
  changed(log, entry);
}

static void on_denied(AccessLog *log, JsonObject *event)
{
  Access *entry = g_hash_table_lookup(log->open, string_of(event, "tool_use_id"));

  if (!entry)
    return;
  g_set_str(&entry->decision, "denied by auto mode");
  g_free(entry->received);
  entry->received = g_utf8_make_valid(string_of(event, "reason"), -1);
  entry->done = TRUE;
  g_hash_table_remove(log->open, entry->id);
  changed(log, entry);
}

static void add_note(AccessLog *log, const char *what, const char *detail, AccessFlags flags, JsonObject *event)
{
  Access *entry = add_entry(log, ACCESS_NOTE, what, detail, event);

  entry->done = TRUE;
  entry->flags = flags;
  changed(log, entry);
}

void access_log_event(AccessLog *log, const char *name, JsonObject *event)
{
  if (strcmp(name, "PreToolUse") == 0) {
    on_before(log, event);
  } else if (strcmp(name, "PermissionRequest") == 0) {
    on_question(log, event);
  } else if (strcmp(name, "PostToolUse") == 0) {
    on_after(log, event, "tool_response");
  } else if (strcmp(name, "PostToolUseFailure") == 0) {
    on_after(log, event, json_object_has_member(event, "error") ? "error" : "tool_response");
  } else if (strcmp(name, "PermissionDenied") == 0) {
    on_denied(log, event);
  } else if (strcmp(name, "UserPromptSubmit") == 0) {
    close_open(log);
    char *typed = history_prompt(string_of(event, "prompt")); /* else Claude Code's own: a background task's report */
    Access *entry = add_entry(log, ACCESS_PROMPT, typed ? "Prompt" : "Notice", string_of(event, "prompt"), event);
    entry->size = strlen(string_of(event, "prompt"));
    entry->done = TRUE;
    g_set_str(&entry->decision, typed ? "you" : "Claude Code");
    g_free(typed);
    log->sent += entry->size;
    changed(log, entry);
  } else if (strcmp(name, "Stop") == 0 || strcmp(name, "SessionEnd") == 0) {
    close_open(log);
  } else if (strcmp(name, "PreSkillShellCommand") == 0) {
    const char *command = string_of(event, "command");
    add_note(log, "Skill command", command, rules_command(&log->rules, command), event);
  } else if (strcmp(name, "ConfigChange") == 0) {
    add_note(log, "Settings changed", string_of(event, "file_path"), FLAG_PERSISTENT, event);
  } else if (strcmp(name, "DirectoryAdded") == 0) {
    add_note(log, "Folder added", string_of(event, "directory"), FLAG_OUTSIDE, event);
  } else if (strcmp(name, "InstructionsLoaded") == 0) {
    Access *entry = add_entry(log, ACCESS_NOTE, "Instructions", string_of(event, "file_path"), event);
    GStatBuf st;
    if (g_stat(entry->detail, &st) == 0) /* all of it goes to Claude */
      entry->size = (gsize)st.st_size;
    log->sent += entry->size;
    entry->done = TRUE;
    changed(log, entry);
  }
}

void access_log_seen(AccessLog *log, AccessKind kind, const char *name, const char *detail, AccessFlags flags)
{
  Access *entry = add_entry(log, kind, name, detail, NULL);

  entry->done = TRUE;
  entry->flags = flags;
  g_set_str(&entry->decision, flags & FLAG_UNREPORTED ? "not reported" : "seen");
  changed(log, entry);
}

/* Saved entries -------------------------------------------------------------------------------- */

char *access_to_json(const Access *entry)
{
  JsonObject *object = json_object_new();
  JsonNode *node = json_node_new(JSON_NODE_OBJECT);
  char *text;

  json_object_set_int_member(object, "kind", entry->kind);
  json_object_set_int_member(object, "time", entry->time);
  json_object_set_string_member(object, "id", entry->id);
  json_object_set_string_member(object, "tool", entry->tool);
  json_object_set_string_member(object, "detail", entry->detail);
  json_object_set_string_member(object, "decision", entry->decision);
  json_object_set_string_member(object, "mode", entry->mode);
  json_object_set_string_member(object, "folder", entry->folder);
  json_object_set_string_member(object, "agent", entry->agent);
  json_object_set_string_member(object, "received", entry->received);
  json_object_set_int_member(object, "size", (gint64)entry->size);
  json_object_set_int_member(object, "duration", entry->duration);
  json_object_set_int_member(object, "flags", entry->flags);
  json_node_take_object(node, object);
  text = json_to_string(node, FALSE);
  json_node_unref(node);
  return text;
}

Access *access_from_json(const char *text, gssize length)
{
  JsonParser *parser = json_parser_new();
  Access *entry = NULL;
  JsonNode *root = json_parser_load_from_data(parser, text, length, NULL) ? json_parser_get_root(parser) : NULL;

  if (root && JSON_NODE_HOLDS_OBJECT(root) && json_object_has_member(json_node_get_object(root), "kind")) {
    JsonObject *object = json_node_get_object(root);
    entry = g_new0(Access, 1);
    entry->kind = (AccessKind)int_of(object, "kind", 0);
    entry->time = int_of(object, "time", 0);
    entry->id = g_strdup(string_of(object, "id"));
    entry->tool = g_strdup(string_of(object, "tool"));
    entry->detail = g_strdup(string_of(object, "detail"));
    entry->decision = g_strdup(string_of(object, "decision"));
    entry->mode = g_strdup(string_of(object, "mode"));
    entry->folder = g_strdup(string_of(object, "folder"));
    entry->agent = g_strdup(string_of(object, "agent"));
    entry->received = g_strdup(string_of(object, "received"));
    entry->size = (gsize)MAX(0, int_of(object, "size", 0));
    entry->duration = int_of(object, "duration", -1);
    entry->flags = (AccessFlags)int_of(object, "flags", 0);
    entry->done = TRUE;
  }
  g_object_unref(parser);
  return entry;
}
