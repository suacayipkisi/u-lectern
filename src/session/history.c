/* See history.h. */
#include "session/history.h"

#include <json-glib/json-glib.h>
#include <string.h>

typedef struct {
  char *parent; /* the entry this one answers, or NULL */
  gboolean prompt;
  char *text; /* NULL: nothing to show (a tool's call or result) */
} Entry;

static void entry_free(gpointer data)
{
  Entry *entry = data;

  g_free(entry->parent);
  g_free(entry->text);
  g_free(entry);
}

static void message_free(gpointer data)
{
  HistoryMessage *message = data;

  g_free(message->text);
  g_free(message);
}

char *history_prompt(const char *text)
{
  static const char *const not_typed[] = { "<task-notification", "<command-",         "<local-command", "<bash-",
                                           "<system-reminder",   "<teammate-message", "<cross-session" };
  GString *out;

  while (g_ascii_isspace(*text))
    text++;
  if (!*text)
    return NULL;
  for (gsize i = 0; i < G_N_ELEMENTS(not_typed); i++)
    if (g_str_has_prefix(text, not_typed[i]))
      return NULL;
  out = g_string_new(NULL);
  for (const char *line = text; *line;) {
    const char *end = strchr(line, '\n');
    gsize size = end ? (gsize)(end - line) + 1 : strlen(line);
    if (!g_str_has_prefix(line, "<pasted_content") && !g_str_has_prefix(line, "</pasted_content"))
      g_string_append_len(out, line, (gssize)size);
    line += size;
  }
  g_strchomp(out->str);
  return g_string_free(out, FALSE);
}

static const char *string_of(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);

  return node && JSON_NODE_HOLDS_VALUE(node) ? json_node_get_string(node) : NULL;
}

static gboolean flag_of(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);

  return node && JSON_NODE_HOLDS_VALUE(node) && json_node_get_boolean(node);
}

/* The text of a message's content: a string, or its "text" blocks. */
static char *content_text(JsonNode *content)
{
  GString *text = g_string_new(NULL);

  if (content && JSON_NODE_HOLDS_VALUE(content)) {
    const char *string = json_node_get_string(content);
    g_string_append(text, string ? string : "");
  } else if (content && JSON_NODE_HOLDS_ARRAY(content)) {
    JsonArray *blocks = json_node_get_array(content);
    for (guint i = 0; i < json_array_get_length(blocks); i++) {
      JsonNode *node = json_array_get_element(blocks, i);
      JsonObject *block = JSON_NODE_HOLDS_OBJECT(node) ? json_node_get_object(node) : NULL;
      const char *string = block && g_strcmp0(string_of(block, "type"), "text") == 0 ? string_of(block, "text") : NULL;
      if (string)
        g_string_append_printf(text, "%s%s", text->len ? "\n\n" : "", string);
    }
  }
  return g_string_free(text, FALSE);
}

/* An entry of the conversation from its line, its id in *uuid; NULL for the other lines. */
static Entry *entry_of(JsonObject *line, const char **uuid)
{
  const char *type = string_of(line, "type"), *parent = string_of(line, "parentUuid");
  JsonNode *message = json_object_get_member(line, "message");
  gboolean user = g_strcmp0(type, "user") == 0, claude = g_strcmp0(type, "assistant") == 0;
  Entry *entry;

  *uuid = string_of(line, "uuid");
  if (!*uuid || flag_of(line, "isSidechain"))
    return NULL;
  entry = g_new0(Entry, 1);
  entry->parent = g_strdup(parent ? parent : string_of(line, "logicalParentUuid")); /* across a compaction */
  entry->prompt = user;
  if ((user || claude) && message && JSON_NODE_HOLDS_OBJECT(message) && !flag_of(line, "isMeta") &&
      !flag_of(line, "isCompactSummary") && !flag_of(line, "isVisibleInTranscriptOnly")) {
    char *text = content_text(json_object_get_member(json_node_get_object(message), "content"));
    entry->text = user ? history_prompt(text) : *text ? g_strdup(text) : NULL;
    g_free(text);
  }
  return entry;
}

GPtrArray *history_read(const char *path)
{
  GPtrArray *messages = g_ptr_array_new_with_free_func(message_free);
  GHashTable *entries;
  JsonParser *parser;
  char *text, *last = NULL;

  if (!g_file_get_contents(path, &text, NULL, NULL))
    return messages;
  entries = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, entry_free);
  parser = json_parser_new();
  for (char *line = text, *next; line && *line; line = next) {
    const char *uuid;
    Entry *entry;
    next = strchr(line, '\n');
    if (next)
      *next++ = '\0';
    if (!strstr(line, "\"parentUuid\"") || !json_parser_load_from_data(parser, line, -1, NULL))
      continue;
    JsonNode *root = json_parser_get_root(parser);
    entry = root && JSON_NODE_HOLDS_OBJECT(root) ? entry_of(json_node_get_object(root), &uuid) : NULL;
    if (entry) {
      g_hash_table_replace(entries, g_strdup(uuid), entry);
      g_set_str(&last, uuid);
    }
  }
  g_object_unref(parser);
  g_free(text);
  /* from the last entry back to the first: what a rewind left behind is not on the way */
  while (last) {
    Entry *entry = g_hash_table_lookup(entries, last);
    g_clear_pointer(&last, g_free);
    if (!entry)
      break;
    if (entry->text) {
      HistoryMessage *message = g_new(HistoryMessage, 1);
      message->prompt = entry->prompt;
      message->text = g_steal_pointer(&entry->text);
      g_ptr_array_add(messages, message);
    }
    last = g_steal_pointer(&entry->parent); /* taken: a loop in the file ends here */
  }
  for (guint i = 0; i < messages->len / 2; i++) {
    gpointer swap = messages->pdata[i];
    messages->pdata[i] = messages->pdata[messages->len - 1 - i];
    messages->pdata[messages->len - 1 - i] = swap;
  }
  g_hash_table_destroy(entries);
  return messages;
}

static void read_in_thread(GTask *task, gpointer source G_GNUC_UNUSED, gpointer path,
                           GCancellable *cancel G_GNUC_UNUSED)
{
  g_task_return_pointer(task, history_read(path), (GDestroyNotify)g_ptr_array_unref);
}

void history_read_async(const char *path, GCancellable *cancel, GAsyncReadyCallback done, gpointer data)
{
  GTask *task = g_task_new(NULL, cancel, done, data);

  g_task_set_task_data(task, g_strdup(path), g_free);
  g_task_set_return_on_cancel(task, TRUE);
  g_task_run_in_thread(task, read_in_thread);
  g_object_unref(task);
}

GPtrArray *history_read_finish(GAsyncResult *result, GError **error)
{
  return g_task_propagate_pointer(G_TASK(result), error);
}
