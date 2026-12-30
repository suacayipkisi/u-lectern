/* See library.h. */
#include "session/library.h"

#include "session/agy.h"
#include "session/history.h"

#include <glib/gstdio.h>
#include <json-glib/json-glib.h>
#include <stdio.h>
#include <string.h>

#define HEAD (256 * 1024) /* the folder and the first message are in here */
#define TAIL (128 * 1024) /* Claude Code writes the title again every few messages */

static void conversation_free(gpointer data)
{
  PastConversation *c = data;

  g_free(c->id);
  g_free(c->folder);
  g_free(c->title);
  g_free(c);
}

/* size bytes from offset, NUL-ended (fewer at the end); NULL when it cannot be read. */
static char *read_part(FILE *file, gint64 offset, gsize size)
{
  char *text = g_malloc(size + 1);

  if (fseek(file, (long)offset, SEEK_SET) != 0) {
    g_free(text);
    return NULL;
  }
  text[fread(text, 1, size, file)] = '\0';
  return text;
}

static const char *string_of(JsonObject *object, const char *name)
{
  JsonNode *node = json_object_get_member(object, name);

  return node && JSON_NODE_HOLDS_VALUE(node) ? json_node_get_string(node) : NULL;
}

/* The first line of what the user typed, or NULL. */
static char *prompt_of(JsonObject *line)
{
  JsonNode *message = json_object_get_member(line, "message"), *content;
  const char *text = NULL;

  if (!message || !JSON_NODE_HOLDS_OBJECT(message))
    return NULL;
  content = json_object_get_member(json_node_get_object(message), "content");
  if (content && JSON_NODE_HOLDS_VALUE(content)) {
    text = json_node_get_string(content);
  } else if (content && JSON_NODE_HOLDS_ARRAY(content)) {
    JsonArray *blocks = json_node_get_array(content);
    for (guint i = 0; i < json_array_get_length(blocks) && !text; i++) {
      JsonNode *block = json_array_get_element(blocks, i);
      if (JSON_NODE_HOLDS_OBJECT(block))
        text = string_of(json_node_get_object(block), "text");
    }
  }
  char *prompt = text ? history_prompt(text) : NULL;
  if (prompt)
    prompt[strcspn(prompt, "\r\n")] = '\0';
  return prompt;
}

/* Calls func for each whole line of text that is a JSON object and has mark in it, until it says FALSE. */
static void each_line(JsonParser *parser, char *text, const char *mark, gboolean (*func)(JsonObject *, gpointer),
                      gpointer data)
{
  for (char *line = text, *end; line && *line; line = end) {
    end = strchr(line, '\n');
    if (end)
      *end++ = '\0';
    if (!strstr(line, mark) || !json_parser_load_from_data(parser, line, -1, NULL))
      continue;
    JsonNode *root = json_parser_get_root(parser);
    if (root && JSON_NODE_HOLDS_OBJECT(root) && !func(json_node_get_object(root), data))
      return;
  }
}

typedef struct {
  char *folder, *prompt, *named, *title;
  gboolean program; /* run by a program (claude -p), not a conversation */
} Found;

static gboolean on_head(JsonObject *line, gpointer data)
{
  Found *found = data;
  const char *folder = string_of(line, "cwd"), *entry = string_of(line, "entrypoint");
  JsonNode *meta = json_object_get_member(line, "isMeta");

  if (folder && !found->folder)
    found->folder = g_strdup(folder);
  if (entry && g_str_has_prefix(entry, "sdk"))
    found->program = TRUE;
  if (g_strcmp0(string_of(line, "type"), "user") == 0 &&
      !(meta && JSON_NODE_HOLDS_VALUE(meta) && json_node_get_boolean(meta)))
    found->prompt = prompt_of(line);
  return !found->prompt && !found->program;
}

static gboolean on_tail(JsonObject *line, gpointer data)
{
  Found *found = data;
  const char *named = string_of(line, "customTitle"), *title = string_of(line, "aiTitle");

  if (named) /* the last one counts */
    g_set_str(&found->named, named);
  if (title)
    g_set_str(&found->title, title);
  return TRUE;
}

static PastConversation *read_one(JsonParser *parser, const char *path, const char *id)
{
  FILE *file = g_fopen(path, "rb");
  PastConversation *c = NULL;
  Found found = { 0 };
  GStatBuf st;

  if (!file)
    return NULL;
  if (g_stat(path, &st) == 0 && st.st_size > 0) {
    char *head = read_part(file, 0, HEAD);
    char *tail = read_part(file, MAX(0, (gint64)st.st_size - TAIL), TAIL);
    if (head)
      each_line(parser, head, "\"cwd\"", on_head, &found);
    if (tail && !found.program)
      each_line(parser, tail, "itle\"", on_tail, &found);
    g_free(tail);
    g_free(head);
    const char *title = found.named && *found.named ? found.named : found.title ? found.title : found.prompt;
    if (!found.program && found.folder && title && *title) {
      c = g_new0(PastConversation, 1);
      c->id = g_strdup(id);
      c->folder = g_strdup(found.folder);
      c->title = g_utf8_make_valid(title, -1);
      c->time = (gint64)st.st_mtime;
    }
  }
  fclose(file);
  g_free(found.folder);
  g_free(found.prompt);
  g_free(found.named);
  g_free(found.title);
  return c;
}

static int by_time(gconstpointer a, gconstpointer b)
{
  const PastConversation *one = *(PastConversation *const *)a, *other = *(PastConversation *const *)b;

  return (one->time < other->time) - (one->time > other->time);
}

/* agy's: a line for each message sent, with its conversation; the first message names it. */
static void read_agy(GPtrArray *all, JsonParser *parser)
{
  char *dir = agy_data_dir(), *path = g_build_filename(dir, "history.jsonl", NULL), *text = NULL;
  GHashTable *known = g_hash_table_new(g_str_hash, g_str_equal);

  g_file_get_contents(path, &text, NULL, NULL);
  for (char *line = text, *end; line && *line; line = end) {
    end = strchr(line, '\n');
    if (end)
      *end++ = '\0';
    if (!json_parser_load_from_data(parser, line, -1, NULL))
      continue;
    JsonNode *root = json_parser_get_root(parser);
    JsonObject *said = root && JSON_NODE_HOLDS_OBJECT(root) ? json_node_get_object(root) : NULL;
    const char *id = said ? string_of(said, "conversationId") : NULL,
               *folder = said ? string_of(said, "workspace") : NULL;
    const char *title = said ? string_of(said, "display") : NULL;
    if (!id || !folder || !title || !*title || !g_uuid_string_is_valid(id)) /* it becomes an argument of agy's */
      continue;
    PastConversation *c = g_hash_table_lookup(known, id);
    if (!c) {
      char *kept = g_build_filename(dir, "brain", id, NULL);
      gboolean there = g_file_test(kept, G_FILE_TEST_IS_DIR);
      g_free(kept);
      if (!there) /* deleted since */
        continue;
      c = g_new0(PastConversation, 1);
      c->agent = AGENT_AGY;
      c->id = g_strdup(id);
      c->folder = g_strdup(folder);
      c->title = g_utf8_make_valid(title, (gssize)strcspn(title, "\r\n"));
      g_hash_table_insert(known, c->id, c);
      g_ptr_array_add(all, c);
    } else if (c->title[0] == '/' && title[0] != '/') { /* a command says less than a question */
      g_free(c->title);
      c->title = g_utf8_make_valid(title, (gssize)strcspn(title, "\r\n"));
    }
    c->time = MAX(c->time, json_object_get_int_member_with_default(said, "timestamp", 0) / 1000);
  }
  g_hash_table_destroy(known);
  g_free(text);
  g_free(path);
  g_free(dir);
}

GPtrArray *library_read(void)
{
  GPtrArray *all = g_ptr_array_new_with_free_func(conversation_free);
  const char *config = g_getenv("CLAUDE_CONFIG_DIR");
  char *root = config && *config ? g_build_filename(config, "projects", NULL)
                                 : g_build_filename(g_get_home_dir(), ".claude", "projects", NULL);
  GDir *projects = g_dir_open(root, 0, NULL);
  JsonParser *parser = json_parser_new();

  for (const char *project; projects && (project = g_dir_read_name(projects));) {
    char *dir = g_build_filename(root, project, NULL);
    GDir *files = g_dir_open(dir, 0, NULL);
    for (const char *name; files && (name = g_dir_read_name(files));) {
      char *id = g_str_has_suffix(name, ".jsonl") ? g_strndup(name, strlen(name) - strlen(".jsonl")) : NULL;
      if (id && g_uuid_string_is_valid(id)) { /* it becomes an argument of claude's */
        char *path = g_build_filename(dir, name, NULL);
        PastConversation *c = read_one(parser, path, id);
        if (c)
          g_ptr_array_add(all, c);
        g_free(path);
      }
      g_free(id);
    }
    if (files)
      g_dir_close(files);
    g_free(dir);
  }
  if (projects)
    g_dir_close(projects);
  read_agy(all, parser);
  g_object_unref(parser);
  g_free(root);
  g_ptr_array_sort(all, by_time);
  return all;
}

static void read_in_thread(GTask *task, gpointer source G_GNUC_UNUSED, gpointer data G_GNUC_UNUSED,
                           GCancellable *cancel G_GNUC_UNUSED)
{
  g_task_return_pointer(task, library_read(), (GDestroyNotify)g_ptr_array_unref);
}

void library_read_async(GCancellable *cancel, GAsyncReadyCallback done, gpointer data)
{
  GTask *task = g_task_new(NULL, cancel, done, data);

  g_task_set_return_on_cancel(task, TRUE);
  g_task_run_in_thread(task, read_in_thread);
  g_object_unref(task);
}

GPtrArray *library_read_finish(GAsyncResult *result, GError **error)
{
  return g_task_propagate_pointer(G_TASK(result), error);
}
