/* See store.h. */
#include "access/store.h"

#include "identity.h"

#include <glib/gstdio.h>
#include <string.h>

struct Store {
  VaultWriter *writer;
  char *session, *project, *problem;
};

static char *key_path(void)
{
  return g_build_filename(g_get_user_config_dir(), ULECTERN_NAME, "access.key", NULL);
}

static char *log_dir(void)
{
  return g_build_filename(g_get_user_data_dir(), ULECTERN_NAME, NULL);
}

/* The last entry of a log closed as it should be: without it the end may have been cut off. */
static const char end_mark[] = "{\"end\":true}";

static void close_writer(Store *store)
{
  if (store->writer)
    vault_writer_add(store->writer, end_mark, strlen(end_mark), NULL);
  g_clear_pointer(&store->writer, vault_writer_free);
}

Store *store_new(void)
{
  return g_new0(Store, 1);
}

void store_free(Store *store)
{
  close_writer(store);
  g_free(store->session);
  g_free(store->project);
  g_free(store->problem);
  g_free(store);
}

gboolean store_has_key(void)
{
  char *path = key_path();
  gboolean there = g_file_test(path, G_FILE_TEST_IS_REGULAR);

  g_free(path);
  return there;
}

gboolean store_make_key(const char *passphrase, GError **error)
{
  char *path = key_path();
  gboolean ok = store_has_key() || vault_keys_create(path, passphrase, error); /* never over one: its logs need it */

  g_free(path);
  return ok;
}

gboolean store_unlock(const char *passphrase, VaultKeys *keys, GError **error)
{
  char *path = key_path();
  gboolean ok = vault_keys_unlock(path, passphrase, keys, error);

  g_free(path);
  return ok;
}

void store_session(Store *store, const char *session, const char *project)
{
  close_writer(store);
  g_clear_pointer(&store->problem, g_free);
  g_set_str(&store->session, session);
  g_set_str(&store->project, project);
}

static void take_problem(Store *store, GError *error)
{
  g_set_str(&store->problem, error->message);
  g_warning("The access log: %s", error->message);
  g_error_free(error);
}

/* The session's file, made for its first entry. */
static gboolean open_writer(Store *store)
{
  guint8 public[VAULT_KEY_BYTES];
  GError *error = NULL;

  if (store->writer)
    return TRUE;
  if (store->problem || !store->session || !*store->session || !store_has_key())
    return FALSE;
  char *key = key_path(), *dir = log_dir(), *name = g_strconcat(store->session, ".ulog", NULL);
  g_strdelimit(name, "/\\:", '_'); /* the id comes from outside */
  char *path = g_build_filename(dir, name, NULL);
  if (vault_keys_public(key, public, &error))
    store->writer = vault_writer_new(path, public, &error);
  if (store->writer) {
    char *project = g_strescape(store->project ? store->project : "", NULL);
    char *head = g_strdup_printf("{\"session\":\"%s\",\"project\":\"%s\",\"program\":\"" ULECTERN_NAME
                                 " " ULECTERN_VERSION "\"}",
                                 store->session, project);
    vault_writer_add(store->writer, head, strlen(head), NULL);
    g_free(head);
    g_free(project);
  } else {
    take_problem(store, error);
  }
  g_free(path);
  g_free(name);
  g_free(dir);
  g_free(key);
  return store->writer != NULL;
}

void store_add(Store *store, const Access *entry)
{
  GError *error = NULL;

  if (!open_writer(store))
    return;
  char *text = access_to_json(entry);
  if (!vault_writer_add(store->writer, text, strlen(text), &error)) {
    take_problem(store, error);
    g_clear_pointer(&store->writer, vault_writer_free);
  }
  g_free(text);
}

const char *store_problem(Store *store)
{
  return store->problem;
}

static gint64 time_of(const char *path)
{
  GStatBuf st;

  return g_stat(path, &st) == 0 ? (gint64)st.st_mtime : 0;
}

static int by_time(gconstpointer a, gconstpointer b)
{
  gint64 x = time_of(*(char *const *)a), y = time_of(*(char *const *)b);

  return (y > x) - (y < x);
}

GPtrArray *store_list(void)
{
  GPtrArray *paths = g_ptr_array_new_with_free_func(g_free);
  char *dir = log_dir();
  GDir *open = g_dir_open(dir, 0, NULL);

  for (const char *name; open && (name = g_dir_read_name(open));)
    if (g_str_has_suffix(name, ".ulog"))
      g_ptr_array_add(paths, g_build_filename(dir, name, NULL));
  if (open)
    g_dir_close(open);
  g_ptr_array_sort(paths, by_time);
  g_free(dir);
  return paths;
}

GPtrArray *store_open(const char *path, const VaultKeys *keys, gboolean *intact, char **problem, GError **error)
{
  VaultContent *content = vault_read(path, keys, error);
  GPtrArray *entries;
  gboolean ended = FALSE;

  if (!content)
    return NULL;
  entries = g_ptr_array_new_with_free_func(access_free);
  for (guint i = 0; i < content->entries->len; i++) {
    gsize size;
    const char *text = g_bytes_get_data(content->entries->pdata[i], &size);
    Access *entry = access_from_json(text, (gssize)size);
    ended = strcmp(text, end_mark) == 0;
    if (entry)
      g_ptr_array_add(entries, entry);
  }
  *intact = content->intact;
  *problem = g_steal_pointer(&content->problem);
  if (*intact && !ended)
    *problem = g_strdup("it has no end mark: still open, U-Lectern was killed, or its end was cut off");
  vault_content_free(content);
  return entries;
}
