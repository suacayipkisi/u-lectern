// sources: src/access/vault.c
#include "access/vault.h"

#include <glib/gstdio.h>
#include <string.h>

static char *dir, *key_path;
static VaultKeys keys;

static char *write_log(const char *name)
{
  char *path = g_build_filename(dir, name, NULL);
  GError *error = NULL;
  guint8 public[VAULT_KEY_BYTES];

  g_assert_true(vault_keys_public(key_path, public, &error));
  VaultWriter *w = vault_writer_new(path, public, &error);
  g_assert_no_error(error);
  g_assert_true(vault_writer_add(w, "first", 5, &error));
  g_assert_true(vault_writer_add(w, "", 0, &error));
  g_assert_true(vault_writer_add(w, "third ğ", strlen("third ğ"), &error));
  vault_writer_free(w);
  return path;
}

static void test_round_trip(void)
{
  char *path = write_log("a.ulog");
  VaultContent *content = vault_read(path, &keys, NULL);

  g_assert_true(content->intact);
  g_assert_cmpuint(content->entries->len, ==, 3);
  g_assert_cmpstr(g_bytes_get_data(content->entries->pdata[0], NULL), ==, "first");
  g_assert_cmpstr(g_bytes_get_data(content->entries->pdata[2], NULL), ==, "third ğ");
  vault_content_free(content);
  char *text;
  gsize size;
  g_assert_true(g_file_get_contents(path, &text, &size, NULL));
  g_assert_null(g_strstr_len(text, (gssize)size, "first")); /* nothing readable in it */
  g_free(text);
  g_free(path);
}

/* Every byte changed, and every shorter length but the ends of whole entries: noticed. */
static void test_tampering(void)
{
  char *path = write_log("b.ulog"), *text, *copy = g_build_filename(dir, "c.ulog", NULL);
  gsize size;
  int whole = 0;

  g_assert_true(g_file_get_contents(path, &text, &size, NULL));
  for (gsize i = 0; i < size; i++) {
    text[i] ^= 1;
    g_assert_true(g_file_set_contents(copy, text, (gssize)size, NULL));
    VaultContent *content = vault_read(copy, &keys, NULL);
    g_assert_true(!content || !content->intact);
    g_clear_pointer(&content, vault_content_free);
    text[i] ^= 1;
  }
  for (gsize i = 0; i < size; i++) {
    g_assert_true(g_file_set_contents(copy, text, (gssize)i, NULL));
    VaultContent *content = vault_read(copy, &keys, NULL);
    whole += content && content->intact; /* cut between entries: only the daemon's count tells */
    g_clear_pointer(&content, vault_content_free);
  }
  g_assert_cmpint(whole, ==, 3);
  g_free(text);
  g_free(copy);
  g_free(path);
}

static void test_keys(void)
{
  VaultKeys other;
  GError *error = NULL;

  g_assert_false(vault_keys_unlock(key_path, "wrong", &other, &error));
  g_assert_error(error, VAULT_ERROR, VAULT_ERROR_PASSPHRASE);
  g_clear_error(&error);
  char *text;
  gsize size;
  g_assert_true(g_file_get_contents(key_path, &text, &size, NULL));
  text[10] ^= 1; /* the public half swapped */
  char *swapped = g_build_filename(dir, "swapped", NULL);
  g_assert_true(g_file_set_contents(swapped, text, (gssize)size, NULL));
  g_assert_false(vault_keys_unlock(swapped, "pass ş", &other, &error));
  g_assert_error(error, VAULT_ERROR, VAULT_ERROR_FORMAT);
  g_clear_error(&error);
  g_free(swapped);
  g_free(text);
}

static void test_no_overwrite(void)
{
  g_free(write_log("d.ulog"));
  g_free(write_log("d.ulog"));
  char *second = g_build_filename(dir, "d.2.ulog", NULL);
  g_assert_true(g_file_test(second, G_FILE_TEST_EXISTS));
  g_free(second);
}

int main(int argc, char **argv)
{
  g_test_init(&argc, &argv, NULL);
  dir = g_dir_make_tmp("ulaude-vault-XXXXXX", NULL);
  key_path = g_build_filename(dir, "key", NULL);
  g_assert_true(vault_keys_create(key_path, "pass ş", NULL));
  g_assert_true(vault_keys_unlock(key_path, "pass ş", &keys, NULL));
  g_test_add_func("/vault/round-trip", test_round_trip);
  g_test_add_func("/vault/tampering", test_tampering);
  g_test_add_func("/vault/keys", test_keys);
  g_test_add_func("/vault/no-overwrite", test_no_overwrite);
  int result = g_test_run();
  GDir *open = g_dir_open(dir, 0, NULL);
  for (const char *name; (name = g_dir_read_name(open));) {
    char *path = g_build_filename(dir, name, NULL);
    g_unlink(path);
    g_free(path);
  }
  g_dir_close(open);
  g_rmdir(dir);
  g_free(key_path);
  g_free(dir);
  return result;
}
