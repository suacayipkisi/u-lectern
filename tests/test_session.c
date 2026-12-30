#include "access/access.h"
#include "session/agy.h"
#include "session/events.h"
#include "session/history.h"
#include "session/library.h"

#include <glib/gstdio.h>
#include <string.h>

static char *dir;

static void check_message(const GPtrArray *messages, guint i, gboolean prompt, const char *text)
{
  const HistoryMessage *message = g_ptr_array_index(messages, i);

  g_assert_cmpint(message->prompt, ==, prompt);
  g_assert_cmpstr(message->text, ==, text);
}

static void test_history(void)
{
  static const char *const lines[] = {
    "{\"type\":\"summary\",\"summary\":\"x\"}",
    "{\"type\":\"user\",\"uuid\":\"1\",\"parentUuid\":null,\"message\":{\"content\":\"First\"}}",
    "{\"type\":\"assistant\",\"uuid\":\"2\",\"parentUuid\":\"1\",\"message\":{\"content\":[{\"type\":\"text\","
    "\"text\":\"Answer\"},{\"type\":\"tool_use\",\"id\":\"t\"}]}}",
    "{\"type\":\"user\",\"uuid\":\"3\",\"parentUuid\":\"2\",\"message\":{\"content\":[{\"type\":\"tool_result\"}]}}",
    "{\"type\":\"user\",\"uuid\":\"9\",\"parentUuid\":\"3\",\"message\":{\"content\":\"Taken back\"}}",
    "{\"type\":\"user\",\"uuid\":\"s\",\"parentUuid\":\"3\",\"isSidechain\":true,\"message\":{\"content\":\"Sub\"}}",
    "not json \"parentUuid\"",
    "{\"type\":\"user\",\"uuid\":\"4\",\"parentUuid\":\"3\",\"message\":{\"content\":\"<command-name>/x\"}}",
    "{\"type\":\"user\",\"uuid\":\"5\",\"parentUuid\":\"4\",\"message\":{\"content\":\"Second\"}}",
    "{\"type\":\"assistant\",\"uuid\":\"6\",\"parentUuid\":\"5\",\"message\":{\"content\":\"Last\"}}",
    NULL,
  };
  char *path = g_build_filename(dir, "t.jsonl", NULL), *text = g_strjoinv("\n", (char **)lines);

  g_assert_true(g_file_set_contents(path, text, -1, NULL));
  GPtrArray *messages = history_read(path);
  g_assert_cmpuint(messages->len, ==, 4);
  check_message(messages, 0, TRUE, "First");
  check_message(messages, 1, FALSE, "Answer");
  check_message(messages, 2, TRUE, "Second");
  check_message(messages, 3, FALSE, "Last");
  g_ptr_array_unref(messages);
  g_unlink(path);
  messages = history_read(path);
  g_assert_cmpuint(messages->len, ==, 0);
  g_ptr_array_unref(messages);
  g_free(text);
  g_free(path);
}

static void test_big_history(void)
{
  GString *text = g_string_new(NULL);
  char *path = g_build_filename(dir, "big.jsonl", NULL), *filler = g_strnfill(15000, 'x');

  for (int i = 1; i <= 2000; i++)
    g_string_append_printf(text,
                           "{\"type\":\"assistant\",\"uuid\":\"%d\",\"parentUuid\":\"%d\",\"message\":{\"content\":"
                           "[{\"type\":\"text\",\"text\":\"%s\"}]}}\n",
                           i, i - 1, filler);
  g_assert_true(g_file_set_contents(path, text->str, (gssize)text->len, NULL));
  gint64 start = g_get_monotonic_time();
  GPtrArray *messages = history_read(path);
  double seconds = (double)(g_get_monotonic_time() - start) / G_USEC_PER_SEC;
  g_test_message("%zu MB read in %.2f s", text->len >> 20, seconds);
  g_assert_cmpuint(messages->len, ==, 2000);
  g_assert_cmpfloat(seconds, <, 10);
  g_ptr_array_unref(messages);
  g_unlink(path);
  g_string_free(text, TRUE);
  g_free(filler);
  g_free(path);
}

static JsonObject *parse(JsonParser *parser, const char *text)
{
  g_assert_true(json_parser_load_from_data(parser, text, -1, NULL));
  return json_node_get_object(json_parser_get_root(parser));
}

static void test_settings(void)
{
  JsonParser *parser = json_parser_new();
  char *text =
      events_settings("/opt/a b/u-lectern-hook",
                      "{\"model\":\"opus\",\"hooks\":{\"Stop\":[{\"hooks\":[{\"command\":\"mine\"}]}]}}", "say \"it\"");
  JsonObject *settings = parse(parser, text), *hooks = json_object_get_object_member(settings, "hooks");

  g_assert_cmpstr(json_object_get_string_member(settings, "model"), ==, "opus");
  g_assert_cmpuint(json_array_get_length(json_object_get_array_member(hooks, "Stop")), ==, 2);
  g_assert_nonnull(strstr(text, "\"/opt/a b/u-lectern-hook\""));
  JsonArray *starts = json_object_get_array_member(hooks, "SessionStart");
  g_assert_cmpuint(json_array_get_length(starts), ==, 2);
  JsonObject *told = json_array_get_object_element(starts, 1);
  g_assert_cmpstr(json_object_get_string_member(told, "matcher"), ==, "resume|fork");
  g_assert_nonnull(strstr(text, "additionalContext"));
  g_free(text);
  text = events_settings("/hook", NULL, NULL);
  hooks = json_object_get_object_member(parse(parser, text), "hooks");
  g_assert_true(json_object_has_member(hooks, "MessageDisplay"));
  g_assert_cmpuint(json_array_get_length(json_object_get_array_member(hooks, "SessionStart")), ==, 1);
  g_free(text);
  g_object_unref(parser);
}

static void on_event(const char *name, JsonObject *event, gpointer data)
{
  GString *got = data;

  g_string_append_printf(got, "%s:%zu ", name, strlen(event_string(event, "text")));
}

static void test_hook(void)
{
  GString *got = g_string_new(NULL);
  GError *error = NULL;
  Events *events = events_new(on_event, got, &error);
  char *big = g_strnfill(3 << 20, 'y');
  char *input = g_strdup_printf("{\"hook_event_name\":\"Big\",\"text\":\"%s\"}", big);
  const char *const inputs[] = { "{\"hook_event_name\":\"Small\",\"text\":\"ab\"}", "broken", input };

  g_assert_no_error(error);
  g_setenv("ULECTERN_SOCKET", events_path(events), TRUE);
  for (gsize i = 0; i < G_N_ELEMENTS(inputs); i++) {
    GSubprocess *hook =
        g_subprocess_new(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE, &error, ULECTERN_HOOK, NULL);
    g_assert_no_error(error);
    g_subprocess_communicate_utf8_async(hook, inputs[i], NULL, NULL, NULL);
    gint64 end = g_get_monotonic_time() + 2 * G_USEC_PER_SEC;
    while (!strstr(got->str, i ? "Big" : "Small") && g_get_monotonic_time() < end && i != 1)
      g_main_context_iteration(NULL, FALSE);
    for (int k = 0; k < 50; k++) {
      g_main_context_iteration(NULL, FALSE);
      g_usleep(1000);
    }
    g_object_unref(hook);
  }
  g_assert_cmpstr(got->str, ==, "Small:2 Big:3145728 ");
  events_free(events);
  g_free(input);
  g_free(big);
  g_string_free(got, TRUE);
}

static void write_conversation(const char *id, const char *text)
{
  char *folder = g_build_filename(dir, "projects", "-p", NULL), *name = g_strconcat(id, ".jsonl", NULL);
  char *path = g_build_filename(folder, name, NULL);

  g_mkdir_with_parents(folder, 0700);
  g_assert_true(g_file_set_contents(path, text, -1, NULL));
  g_free(path);
  g_free(name);
  g_free(folder);
}

#define USER(text) "{\"type\":\"user\",\"cwd\":\"/p\",\"entrypoint\":\"cli\",\"message\":{\"content\":\"" text "\"}}\n"

static const char *title_of(const GPtrArray *all, const char *id)
{
  for (guint i = 0; i < all->len; i++)
    if (strcmp(((PastConversation *)all->pdata[i])->id, id) == 0)
      return ((PastConversation *)all->pdata[i])->title;
  return NULL;
}

static void test_library(void)
{
  static const char *const ids[] = { "00000000-0000-4000-8000-000000000001", "00000000-0000-4000-8000-000000000002",
                                     "00000000-0000-4000-8000-000000000003", "00000000-0000-4000-8000-000000000004" };
  char *filler = g_strnfill(600 * 1024, 'x');
  char *big = g_strconcat(USER("Ask"), "{\"x\":\"", filler, "\"}\n{\"type\":\"ai-title\",\"aiTitle\":\"Old\"}\n",
                          "{\"type\":\"ai-title\",\"aiTitle\":\"New\"}\n", NULL);

  g_setenv("CLAUDE_CONFIG_DIR", dir, TRUE);
  write_conversation(ids[0], USER("<command-name>/x") USER("First line\\nsecond"));
  write_conversation(ids[1], big);
  write_conversation(ids[2],
                     "{\"type\":\"user\",\"cwd\":\"/p\",\"entrypoint\":\"sdk-cli\",\"message\":{\"content\":\"a\"}}\n");
  write_conversation(ids[3], USER("Ask") "{\"customTitle\":\"Mine\"}\n{\"aiTitle\":\"Its\"}\n");
  write_conversation("--help", USER("Not an id"));
  GPtrArray *all = library_read();
  g_assert_cmpuint(all->len, ==, 3);
  g_assert_cmpstr(title_of(all, ids[0]), ==, "First line");
  g_assert_cmpstr(title_of(all, ids[1]), ==, "New");
  g_assert_cmpstr(title_of(all, ids[3]), ==, "Mine");
  g_assert_cmpstr(((PastConversation *)all->pdata[0])->folder, ==, "/p");
  g_ptr_array_unref(all);
  for (gsize i = 0; i <= G_N_ELEMENTS(ids); i++) {
    char *name = g_strconcat(i < G_N_ELEMENTS(ids) ? ids[i] : "--help", ".jsonl", NULL);
    char *path = g_build_filename(dir, "projects", "-p", name, NULL);
    g_unlink(path);
    g_free(path);
    g_free(name);
  }
  char *project = g_build_filename(dir, "projects", "-p", NULL), *projects = g_build_filename(dir, "projects", NULL);
  g_rmdir(project);
  g_rmdir(projects);
  g_free(projects);
  g_free(project);
  g_free(big);
  g_free(filler);
}

/* agy ------------------------------------------------------------------------------------------ */

#define AGY_ID "00000000-0000-4000-8000-00000000000a"
#define STEP(n, source, type, time, rest)                                                                              \
  "{\"step_index\":" #n ",\"source\":\"" source "\",\"type\":\"" type "\",\"status\":\"DONE\",\"created_at\":\"" time  \
  "\"," rest "}\n"
#define OLD "2020-01-01T10:00:00Z"
#define NEW "2999-01-01T10:00:00Z"

static void append(const char *path, const char *text)
{
  FILE *file = g_fopen(path, "ab");

  g_assert_nonnull(file);
  fputs(text, file);
  fclose(file);
}

typedef struct {
  GString *got;
  AccessLog *log;
} AgyTest;

static void on_agy(const char *name, JsonObject *event, gpointer data)
{
  AgyTest *test = data;
  gboolean replayed = json_object_has_member(event, "replayed");

  g_string_append_printf(test->got, "%s%s(%s%s%s) ", replayed ? "old " : "", name, event_string(event, "prompt"),
                         event_string(event, "delta"), event_string(event, "tool_name"));
  if (!replayed)
    access_log_event(test->log, name, event);
}

static void test_agy(void)
{
  char *logs = g_build_filename(dir, "brain", AGY_ID, ".system_generated", "logs", NULL);
  char *transcript = g_build_filename(logs, "transcript_full.jsonl", NULL), *log = g_build_filename(dir, "log", NULL);
  AgyTest test = { g_string_new(NULL), access_log_new("/p", NULL, NULL) };

  g_mkdir_with_parents(logs, 0700);
  append(transcript, STEP(0, "USER_EXPLICIT", "USER_INPUT", OLD, "\"content\":\"Before\""));
  Agy *agy = agy_new(dir, log, "/p", on_agy, &test);
  agy_read(agy); /* no log yet */
  append(log, "I1 1 server.go:1] Created conversation " AGY_ID " (x)\nI1 1 a.go:1] Streaming conversation --help-me\n");
  agy_read(agy);
  g_assert_cmpstr(test.got->str, ==, "");
  append(log, "I1 1 a.go:1] Streaming conversation " AGY_ID "\n");
  agy_read(agy);
  g_assert_cmpstr(test.got->str, ==, "SessionStart() old UserPromptSubmit(Before) ");
  g_string_truncate(test.got, 0);

  append(transcript, STEP(1, "USER_EXPLICIT", "USER_INPUT", NEW,
                          "\"content\":\"<USER_REQUEST>\\nHi $x$\\n</USER_REQUEST>\\n<ADDITIONAL_METADATA>\\nt\""));
  append(transcript,
         STEP(2, "MODEL", "PLANNER_RESPONSE", NEW,
              "\"content\":\"Look\",\"tool_calls\":[{\"name\":\"run_command\",\"args\":{\"CommandLine\":\"sudo ls\"}},"
              "{\"name\":\"read_file\",\"args\":{\"Path\":\"/etc/shadow\"}},{\"name\":\"new_tool\",\"args\":{}}]"));
  append(transcript, "{\"step_index\":3,\"source\":\"MODEL\",\"type\":\"GENERIC\",\"status\":\"DO"); /* half a line */
  agy_read(agy);
  g_assert_cmpstr(
      test.got->str, ==,
      "UserPromptSubmit(Hi $x$) MessageDisplay(Look) PreToolUse(Bash) PreToolUse(Read) PreToolUse(new_tool) ");
  g_assert_true(access_log_busy(test.log));
  append(log, "I1 1 server.go:1] Tool confirmation for conversation " AGY_ID " step 3 (type=*x approved=true)\n");
  append(transcript,
         "NE\",\"content\":\"root\"}\n{\"step_index\":4,\"source\":\"SYSTEM\",\"type\":\"SYSTEM_MESSAGE\"}\n");
  append(transcript, "not json\n{\"step_index\":5,\"source\":\"MODEL\",\"type\":\"GENERIC\",\"status\":\"ERROR\","
                     "\"content\":\"no\"}\n");
  agy_read(agy);
  const GPtrArray *entries = access_log_entries(test.log);
  g_assert_cmpuint(entries->len, ==, 4);
  const Access *command = entries->pdata[1], *file = entries->pdata[2], *other = entries->pdata[3];
  g_assert_cmpstr(command->detail, ==, "sudo ls");
  g_assert_cmpstr(command->decision, ==, "you");
  g_assert_cmpstr(command->received, ==, "root");
  g_assert_true(command->flags & FLAG_PRIVILEGE);
  g_assert_cmpstr(file->detail, ==, "/etc/shadow");
  g_assert_cmpstr(file->decision, ==, "not asked");
  g_assert_true(file->flags & FLAG_SECRET);
  g_assert_false(other->done);
  append(transcript, STEP(6, "MODEL", "PLANNER_RESPONSE", NEW, "\"content\":\"Done\""));
  agy_read(agy);
  g_assert_true(other->done);
  g_assert_false(access_log_busy(test.log));
  agy_free(agy);

  char *home = g_build_filename(dir, ".gemini", "antigravity-cli", NULL),
       *history = g_build_filename(home, "history.jsonl", NULL);
  char *kept = g_build_filename(home, "brain", AGY_ID, NULL);
  g_mkdir_with_parents(kept, 0700);
  append(history,
         "{\"display\":\"/model\",\"workspace\":\"/p\",\"timestamp\":1000,\"conversationId\":\"" AGY_ID "\"}\n"
         "{\"display\":\"Ask\\nmore\",\"workspace\":\"/p\",\"timestamp\":9000,\"conversationId\":\"" AGY_ID "\"}\n"
         "{\"display\":\"Gone\",\"workspace\":\"/p\",\"timestamp\":1,\"conversationId\":"
         "\"00000000-0000-4000-8000-00000000000b\"}\n{\"display\":\"None\",\"workspace\":\"/p\"}\n");
  g_setenv("CLAUDE_CONFIG_DIR", dir, TRUE);
  GPtrArray *all = library_read();
  g_assert_cmpuint(all->len, ==, 1);
  const PastConversation *c = all->pdata[0];
  g_assert_cmpint(c->agent, ==, AGENT_AGY);
  g_assert_cmpstr(c->title, ==, "Ask");
  g_assert_cmpint(c->time, ==, 9);
  g_ptr_array_unref(all);
  g_unlink(history);
  g_unlink(transcript);
  g_unlink(log);
  g_free(kept);
  g_free(history);
  g_free(home);
  access_log_free(test.log);
  g_string_free(test.got, TRUE);
  g_free(log);
  g_free(transcript);
  g_free(logs);
}

static void remove_tree(const char *path)
{
  GDir *open = g_file_test(path, G_FILE_TEST_IS_SYMLINK) ? NULL : g_dir_open(path, 0, NULL);

  for (const char *name; open && (name = g_dir_read_name(open));) {
    char *inside = g_build_filename(path, name, NULL);
    remove_tree(inside);
    g_free(inside);
  }
  if (open)
    g_dir_close(open);
  g_remove(path);
}

int main(int argc, char **argv)
{
  g_test_init(&argc, &argv, NULL);
  dir = g_dir_make_tmp("u-lectern-XXXXXX", NULL);
  g_setenv("HOME", dir, TRUE); /* before GLib asks for it: no files of the user's */
  g_test_add_func("/session/history", test_history);
  g_test_add_func("/session/big-history", test_big_history);
  g_test_add_func("/session/settings", test_settings);
  g_test_add_func("/session/library", test_library);
  g_test_add_func("/session/agy", test_agy);
  g_test_add_func("/session/hook", test_hook);
  int status = g_test_run();
  remove_tree(dir);
  g_free(dir);
  return status;
}
