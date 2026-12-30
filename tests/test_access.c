#define _GNU_SOURCE /* memmem */
#include "access/access.h"
#include "access/store.h"
#include "access/watch.h"

#include <glib/gstdio.h>
#include <signal.h>
#include <string.h>

static void send(AccessLog *log, const char *name, const char *fields)
{
  char *text = g_strdup_printf("{\"permission_mode\":\"default\",\"cwd\":\"/p\",%s}", fields);
  JsonParser *parser = json_parser_new();

  g_assert_true(json_parser_load_from_data(parser, text, -1, NULL));
  access_log_event(log, name, json_node_get_object(json_parser_get_root(parser)));
  g_object_unref(parser);
  g_free(text);
}

static const Access *nth(AccessLog *log, guint i)
{
  g_assert_cmpuint(i, <, access_log_entries(log)->len);
  return g_ptr_array_index(access_log_entries(log), i);
}

#define CALL(id, command)                                                                                              \
  "\"tool_name\":\"Bash\",\"tool_use_id\":\"" id "\",\"tool_input\":{\"command\":\"" command "\"}"

static void test_decisions(void)
{
  AccessLog *log = access_log_new("/p", NULL, NULL);

  access_log_reset(log, "s1");
  send(log, "PreToolUse", CALL("1", "ls"));
  g_assert_true(access_log_busy(log));
  send(log, "PostToolUse", CALL("1", "ls") ",\"duration_ms\":7,\"tool_response\":{\"stdout\":\"abc\",\"stderr\":\"\"}");
  g_assert_false(access_log_busy(log));
  g_assert_cmpstr(nth(log, 0)->decision, ==, "rule or default");
  g_assert_cmpstr(nth(log, 0)->received, ==, "abc");
  g_assert_cmpint(nth(log, 0)->duration, ==, 7);

  send(log, "PreToolUse", CALL("2", "sudo x"));
  send(log, "PermissionRequest", "\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"sudo x\"}");
  g_assert_cmpstr(nth(log, 1)->decision, ==, "asking you");
  send(log, "PostToolUse", CALL("2", "sudo x") ",\"tool_response\":\"done\"");
  g_assert_cmpstr(nth(log, 1)->decision, ==, "you");
  g_assert_cmpuint(nth(log, 1)->flags, ==, FLAG_PRIVILEGE);

  send(log, "PreToolUse", CALL("3", "rm y"));
  send(log, "PermissionRequest", "\"tool_name\":\"Bash\",\"tool_input\":{\"command\":\"rm y\"}");
  send(log, "Stop", "\"x\":1");
  g_assert_cmpstr(nth(log, 2)->decision, ==, "not allowed by you");

  send(log, "PostToolUseFailure", CALL("4", "false") ",\"error\":\"Exit code 1\"");
  g_assert_cmpstr(nth(log, 3)->received, ==, "Exit code 1");
  g_assert_cmpuint(access_log_sent(log), ==, 3 + 4 + 11);

  send(log, "UserPromptSubmit", "\"prompt\":\"<task-notification>x\"");
  g_assert_cmpstr(nth(log, 4)->tool, ==, "Notice");
  g_assert_cmpstr(nth(log, 4)->decision, ==, "Claude Code");
  access_log_free(log);
}

static void test_store(void)
{
  AccessLog *log = access_log_new("/p", NULL, NULL);
  Store *store = store_new();
  GError *error = NULL;
  VaultKeys keys;
  gboolean intact;
  char *problem = NULL, *data;
  gsize size;

  access_log_reset(log, "../s2");
  send(log, "UserPromptSubmit", "\"prompt\":\"secret words\"");
  store_session(store, "../s2", "/p");
  store_add(store, nth(log, 0)); /* no key yet: not saved, no problem either */
  g_assert_null(store_problem(store));
  g_assert_true(store_make_key("a long passphrase", &error));
  g_assert_no_error(error);
  store_add(store, nth(log, 0));
  store_free(store);
  store = store_new(); /* the session resumed later */
  store_session(store, "../s2", "/p");
  store_add(store, nth(log, 0));
  store_free(store);

  GPtrArray *paths = store_list();
  g_assert_cmpuint(paths->len, ==, 2); /* a file is never opened again: its chain key is gone */
  const char *path = g_ptr_array_index(paths, 0);
  g_assert_true(g_file_get_contents(path, &data, &size, NULL));
  g_assert_null(memmem(data, size, "secret", 6));
  g_assert_false(store_unlock("another passphrase", &keys, &error));
  g_clear_error(&error);
  g_assert_true(store_unlock("a long passphrase", &keys, &error));
  GPtrArray *entries = store_open(path, &keys, &intact, &problem, &error);
  g_assert_no_error(error);
  g_assert_true(intact);
  g_assert_null(problem);
  g_assert_cmpuint(entries->len, ==, 1);
  g_assert_cmpstr(((Access *)entries->pdata[0])->detail, ==, "secret words");
  g_ptr_array_unref(entries);

  data[size / 2] ^= 1;
  g_assert_true(g_file_set_contents(path, data, (gssize)size, NULL));
  entries = store_open(path, &keys, &intact, &problem, &error);
  g_assert_false(entries && intact);
  g_clear_error(&error);
  g_clear_pointer(&entries, g_ptr_array_unref);
  g_free(problem);
  g_free(data);
  g_ptr_array_unref(paths);
  access_log_free(log);
}

static void test_watch(void)
{
  AccessLog *log = access_log_new("/p", NULL, NULL);
  char *argv[] = { (char *)"/bin/sh", (char *)"-c", (char *)"sleep 1.2; sleep 1.7; :", NULL };
  GPid pid;
  guint found = 0;

  g_assert_true(g_spawn_async(NULL, argv, NULL, G_SPAWN_DO_NOT_REAP_CHILD, NULL, NULL, &pid, NULL));
  Watch *watch = watch_new(log, pid, "Claude Code", NULL, NULL);
  gint64 end = g_get_monotonic_time() + 5 * G_USEC_PER_SEC;
  while (found < 2 && g_get_monotonic_time() < end) {
    g_main_context_iteration(NULL, FALSE);
    g_usleep(2000);
    found = access_log_entries(log)->len;
  }
  g_assert_cmpuint(found, ==, 2);
  g_assert_cmpstr(nth(log, 1)->detail, ==, "sleep 1.7");
  watch_free(watch);
  kill(pid, SIGTERM);
  access_log_free(log);
}

int main(int argc, char **argv)
{
  char *home = g_dir_make_tmp("u-lectern-XXXXXX", NULL), *data = g_build_filename(home, "data", NULL);

  g_setenv("HOME", home, TRUE);
  g_setenv("XDG_CONFIG_HOME", home, TRUE);
  g_setenv("XDG_DATA_HOME", data, TRUE);
  g_test_init(&argc, &argv, NULL);
  g_test_add_func("/access/decisions", test_decisions);
  g_test_add_func("/access/store", test_store);
  g_test_add_func("/access/watch", test_watch);
  int status = g_test_run();
  char *remove[] = { (char *)"rm", (char *)"-rf", home, NULL };
  g_spawn_sync(NULL, remove, NULL, G_SPAWN_SEARCH_PATH, NULL, NULL, NULL, NULL, NULL, NULL);
  g_free(data);
  g_free(home);
  return status;
}
