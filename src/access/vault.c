/* See vault.h. */
#include "access/vault.h"

#include <fcntl.h>
#include <glib/gstdio.h>
#include <openssl/core_names.h>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/hmac.h>
#include <openssl/kdf.h>
#include <openssl/rand.h>
#include <string.h>
#include <unistd.h>

#define LOG_MAGIC "ULOG\1\0\0\0"
#define KEY_MAGIC "UKEY\1\0\0\0"
#define MAGIC_SIZE 8
#define ID_SIZE 16
#define TAG 16
#define MAC_SIZE 32
#define SALT 16
#define HEADER_SIZE (MAGIC_SIZE + ID_SIZE)
#define MAX_ENTRY (16u * 1024 * 1024)
#define KEY_FILE_SIZE (MAGIC_SIZE + VAULT_KEY_BYTES + SALT + VAULT_KEY_BYTES + TAG)

/* scrypt: 128 MB and about a third of a second a guess */
#define SCRYPT_N (1u << 17)
#define SCRYPT_R 8
#define SCRYPT_P 1

struct VaultWriter {
  int fd;
  guint8 id[ID_SIZE], public[VAULT_KEY_BYTES], mac_key[MAC_SIZE], last[MAC_SIZE];
  guint64 count;
};

static gboolean fail(GError **error, VaultError code, const char *message)
{
  g_set_error_literal(error, VAULT_ERROR, (int)code, message);
  return FALSE;
}

/* Primitives ----------------------------------------------------------------------------------- */

static gboolean derive(const guint8 *secret, gsize secret_size, const guint8 *salt, gsize salt_size, const guint8 *info,
                       gsize info_size, guint8 key[32])
{
  EVP_KDF *kdf = EVP_KDF_fetch(NULL, "HKDF", NULL);
  EVP_KDF_CTX *context = kdf ? EVP_KDF_CTX_new(kdf) : NULL;
  OSSL_PARAM params[] = {
    OSSL_PARAM_construct_utf8_string(OSSL_KDF_PARAM_DIGEST, (char *)"SHA256", 0),
    OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_KEY, (void *)secret, secret_size),
    OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_SALT, (void *)salt, salt_size),
    OSSL_PARAM_construct_octet_string(OSSL_KDF_PARAM_INFO, (void *)info, info_size),
    OSSL_PARAM_construct_end(),
  };
  gboolean ok = context && EVP_KDF_derive(context, key, 32, params) > 0;

  EVP_KDF_CTX_free(context);
  EVP_KDF_free(kdf);
  return ok;
}

static gboolean shared_secret(const guint8 private[32], const guint8 public[32], guint8 secret[32])
{
  EVP_PKEY *own = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, private, 32);
  EVP_PKEY *other = EVP_PKEY_new_raw_public_key(EVP_PKEY_X25519, NULL, public, 32);
  EVP_PKEY_CTX *context = own ? EVP_PKEY_CTX_new(own, NULL) : NULL;
  size_t size = 32;
  gboolean ok = context && other && EVP_PKEY_derive_init(context) > 0 && EVP_PKEY_derive_set_peer(context, other) > 0 &&
                EVP_PKEY_derive(context, secret, &size) > 0 && size == 32;

  EVP_PKEY_CTX_free(context);
  EVP_PKEY_free(other);
  EVP_PKEY_free(own);
  return ok;
}

static gboolean new_pair(guint8 private[32], guint8 public[32])
{
  EVP_PKEY *pair = EVP_PKEY_Q_keygen(NULL, NULL, "X25519");
  size_t a = 32, b = 32;
  gboolean ok =
      pair && EVP_PKEY_get_raw_private_key(pair, private, &a) > 0 && EVP_PKEY_get_raw_public_key(pair, public, &b) > 0;

  EVP_PKEY_free(pair);
  return ok;
}

/* ChaCha20-Poly1305 with a zero nonce: every key here is used for one message only. */
static gboolean seal(const guint8 key[32], const guint8 *plain, gsize size, guint8 *out)
{
  static const guint8 nonce[12];
  EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
  int n = 0, m = 0;
  gboolean ok = context && EVP_EncryptInit_ex2(context, EVP_chacha20_poly1305(), key, nonce, NULL) > 0 &&
                EVP_EncryptUpdate(context, out, &n, plain, (int)size) > 0 &&
                EVP_EncryptFinal_ex(context, out + n, &m) > 0 &&
                EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_AEAD_GET_TAG, TAG, out + size) > 0;

  EVP_CIPHER_CTX_free(context);
  return ok;
}

/* size: with the tag at its end. */
static gboolean unseal(const guint8 key[32], const guint8 *sealed, gsize size, guint8 *out)
{
  static const guint8 nonce[12];
  EVP_CIPHER_CTX *context = EVP_CIPHER_CTX_new();
  int n = 0, m = 0;
  gboolean ok = context && size >= TAG && EVP_DecryptInit_ex2(context, EVP_chacha20_poly1305(), key, nonce, NULL) > 0 &&
                EVP_DecryptUpdate(context, out, &n, sealed, (int)(size - TAG)) > 0 &&
                EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_AEAD_SET_TAG, TAG, (void *)(sealed + size - TAG)) > 0 &&
                EVP_DecryptFinal_ex(context, out + n, &m) > 0;

  EVP_CIPHER_CTX_free(context);
  return ok;
}

/* The key of entry number count: from the one-time key's secret, bound to this file and place in it. */
static gboolean entry_key(const guint8 secret[32], const guint8 one_time[32], const guint8 public[32],
                          const guint8 id[ID_SIZE], guint64 count, guint8 key[32])
{
  guint8 salt[64], info[5 + ID_SIZE + 8] = "ulog1";
  guint64 order = GUINT64_TO_LE(count);

  memcpy(salt, one_time, 32);
  memcpy(salt + 32, public, 32);
  memcpy(info + 5, id, ID_SIZE);
  memcpy(info + 5 + ID_SIZE, &order, 8);
  return derive(secret, 32, salt, sizeof salt, info, sizeof info, key);
}

/* The HMAC of an entry's bytes and the HMAC before it; then the key becomes its own hash. */
static gboolean chain(guint8 key[MAC_SIZE], const guint8 last[MAC_SIZE], const guint8 *bytes, gsize size,
                      guint8 out[MAC_SIZE])
{
  EVP_MAC *mac = EVP_MAC_fetch(NULL, "HMAC", NULL);
  EVP_MAC_CTX *context = mac ? EVP_MAC_CTX_new(mac) : NULL;
  OSSL_PARAM params[] = { OSSL_PARAM_construct_utf8_string(OSSL_MAC_PARAM_DIGEST, (char *)"SHA256", 0),
                          OSSL_PARAM_construct_end() };
  size_t length = 0;
  guint8 next[4 + MAC_SIZE] = "next";
  unsigned digest = 0;
  gboolean ok = context && EVP_MAC_init(context, key, MAC_SIZE, params) > 0 &&
                EVP_MAC_update(context, last, MAC_SIZE) > 0 && EVP_MAC_update(context, bytes, size) > 0 &&
                EVP_MAC_final(context, out, &length, MAC_SIZE) > 0;

  memcpy(next + 4, key, MAC_SIZE);
  ok = ok && EVP_Digest(next, sizeof next, key, &digest, EVP_sha256(), NULL) > 0;
  OPENSSL_cleanse(next, sizeof next);
  EVP_MAC_CTX_free(context);
  EVP_MAC_free(mac);
  return ok;
}

/* Keys ----------------------------------------------------------------------------------------- */

static gboolean lock_key(const char *passphrase, const guint8 salt[SALT], guint8 key[32])
{
  return EVP_PBE_scrypt(passphrase, strlen(passphrase), salt, SALT, SCRYPT_N, SCRYPT_R, SCRYPT_P, 256u << 20, key, 32) >
         0;
}

gboolean vault_keys_create(const char *path, const char *passphrase, GError **error)
{
  guint8 file[KEY_FILE_SIZE] = KEY_MAGIC, private[32], key[32];
  guint8 *public = file + MAGIC_SIZE, *salt = public + 32, *locked = salt + SALT;
  gboolean ok = new_pair(private, public) && RAND_bytes(salt, SALT) > 0 && lock_key(passphrase, salt, key) &&
                seal(key, private, 32, locked);

  OPENSSL_cleanse(private, sizeof private);
  OPENSSL_cleanse(key, sizeof key);
  if (!ok)
    return fail(error, VAULT_ERROR_CRYPTO, "The key could not be made");
  char *dir = g_path_get_dirname(path);
  g_mkdir_with_parents(dir, 0700);
  g_free(dir);
  return g_file_set_contents_full(path, (const char *)file, sizeof file,
                                  G_FILE_SET_CONTENTS_CONSISTENT | G_FILE_SET_CONTENTS_DURABLE, 0600, error);
}

static gboolean load_keys(const char *path, guint8 file[KEY_FILE_SIZE], GError **error)
{
  char *bytes;
  gsize size;

  if (!g_file_get_contents(path, &bytes, &size, error))
    return FALSE;
  gboolean ok = size == KEY_FILE_SIZE && memcmp(bytes, KEY_MAGIC, MAGIC_SIZE) == 0;
  if (ok)
    memcpy(file, bytes, size);
  g_free(bytes);
  return ok || fail(error, VAULT_ERROR_FORMAT, "This is not a key file of U-Lectern's");
}

gboolean vault_keys_public(const char *path, guint8 public[VAULT_KEY_BYTES], GError **error)
{
  guint8 file[KEY_FILE_SIZE];

  if (!load_keys(path, file, error))
    return FALSE;
  memcpy(public, file + MAGIC_SIZE, 32);
  return TRUE;
}

gboolean vault_keys_unlock(const char *path, const char *passphrase, VaultKeys *keys, GError **error)
{
  guint8 file[KEY_FILE_SIZE], key[32], derived[32];
  size_t size = 32;

  if (!load_keys(path, file, error))
    return FALSE;
  const guint8 *public = file + MAGIC_SIZE, *salt = public + 32, *locked = salt + SALT;
  gboolean ok = lock_key(passphrase, salt, key) && unseal(key, locked, 32 + TAG, keys->private);
  OPENSSL_cleanse(key, sizeof key);
  if (!ok)
    return fail(error, VAULT_ERROR_PASSPHRASE, "The passphrase is not right");
  EVP_PKEY *own = EVP_PKEY_new_raw_private_key(EVP_PKEY_X25519, NULL, keys->private, 32);
  ok = own && EVP_PKEY_get_raw_public_key(own, derived, &size) > 0 && memcmp(derived, public, 32) == 0;
  EVP_PKEY_free(own);
  if (!ok) {
    OPENSSL_cleanse(keys, sizeof *keys);
    return fail(error, VAULT_ERROR_FORMAT, "The key file was changed: its public key is not the private one's");
  }
  memcpy(keys->public, public, 32);
  return TRUE;
}

/* Writing -------------------------------------------------------------------------------------- */

static gboolean write_all(int fd, const guint8 *bytes, gsize size, GError **error)
{
  while (size > 0) {
    gssize n = write(fd, bytes, size);
    if (n < 0 && errno == EINTR)
      continue;
    if (n <= 0) {
      g_set_error(error, VAULT_ERROR, VAULT_ERROR_IO, "The log cannot be written: %s", g_strerror(errno));
      return FALSE;
    }
    bytes += n;
    size -= (gsize)n;
  }
  return TRUE;
}

/* An entry: its size, the one-time public key, the sealed text, the HMAC. */
static gboolean add_sealed(VaultWriter *w, const guint8 *text, gsize length, guint8 mac_key[MAC_SIZE], GError **error)
{
  guint8 private[32], secret[32], key[32];
  gsize size = 4 + 32 + length + TAG + MAC_SIZE;
  guint8 *entry = g_malloc(size), *one_time = entry + 4, *sealed = one_time + 32, *mac = sealed + length + TAG;
  guint32 stored = GUINT32_TO_LE((guint32)(length + TAG));
  gboolean ok;

  memcpy(entry, &stored, 4);
  ok = new_pair(private, one_time) && shared_secret(private, w->public, secret) &&
       entry_key(secret, one_time, w->public, w->id, w->count, key) && seal(key, text, length, sealed) &&
       chain(mac_key, w->last, entry, size - MAC_SIZE, mac);
  OPENSSL_cleanse(private, sizeof private);
  OPENSSL_cleanse(secret, sizeof secret);
  OPENSSL_cleanse(key, sizeof key);
  if (ok) {
    memcpy(w->last, mac, MAC_SIZE);
    w->count++;
    ok = write_all(w->fd, entry, size, error); /* one write: two entries never mix */
  } else {
    fail(error, VAULT_ERROR_CRYPTO, "An entry could not be sealed");
  }
  g_free(entry);
  return ok;
}

VaultWriter *vault_writer_new(const char *path, const guint8 public[VAULT_KEY_BYTES], GError **error)
{
  VaultWriter *w = g_new0(VaultWriter, 1);
  guint8 header[HEADER_SIZE] = LOG_MAGIC, first[MAC_SIZE], opening[MAC_SIZE] = { 0 };
  char *dir = g_path_get_dirname(path), *name = g_strdup(path);
  int flags = O_WRONLY | O_CREAT | O_EXCL | O_APPEND;

#ifdef O_CLOEXEC
  flags |= O_CLOEXEC;
#endif
#ifdef O_BINARY
  flags |= O_BINARY;
#endif
  g_mkdir_with_parents(dir, 0700);
  g_free(dir);
  memcpy(w->public, public, 32);
  w->fd = g_open(name, flags, 0600);
  for (int i = 2; w->fd < 0 && errno == EEXIST && i < 10000; i++) { /* the session went on in another window */
    g_free(name);
    name = g_str_has_suffix(path, ".ulog") ? g_strdup_printf("%.*s.%d.ulog", (int)strlen(path) - 5, path, i)
                                           : g_strdup_printf("%s.%d", path, i);
    w->fd = g_open(name, flags, 0600);
  }
  g_free(name);
  if (w->fd < 0) {
    g_set_error(error, VAULT_ERROR, VAULT_ERROR_IO, "The log cannot be made: %s", g_strerror(errno));
    vault_writer_free(w);
    return NULL;
  }
  gboolean ok = (RAND_bytes(w->id, ID_SIZE) > 0 && RAND_bytes(first, MAC_SIZE) > 0) ||
                fail(error, VAULT_ERROR_CRYPTO, "No random numbers");
  memcpy(header + MAGIC_SIZE, w->id, ID_SIZE);
  /* the first entry is the HMAC's first key, for the reader; its own HMAC uses a known key */
  ok = ok && write_all(w->fd, header, sizeof header, error) && add_sealed(w, first, MAC_SIZE, opening, error);
  memcpy(w->mac_key, first, MAC_SIZE);
  OPENSSL_cleanse(first, sizeof first);
  if (!ok) {
    vault_writer_free(w);
    return NULL;
  }
  return w;
}

gboolean vault_writer_add(VaultWriter *w, const char *text, gsize length, GError **error)
{
  if (length > MAX_ENTRY - TAG)
    return fail(error, VAULT_ERROR_FORMAT, "The entry is too long");
  return add_sealed(w, (const guint8 *)text, length, w->mac_key, error);
}

void vault_writer_free(VaultWriter *w)
{
  if (!w)
    return;
  if (w->fd >= 0)
    close(w->fd);
  OPENSSL_cleanse(w, sizeof *w);
  g_free(w);
}

/* Reading -------------------------------------------------------------------------------------- */

void vault_content_free(VaultContent *content)
{
  g_ptr_array_free(content->entries, TRUE);
  g_free(content->problem);
  g_free(content);
}

VaultContent *vault_read(const char *path, const VaultKeys *keys, GError **error)
{
  char *text;
  gsize size, at = HEADER_SIZE;
  guint8 mac_key[MAC_SIZE] = { 0 }, last[MAC_SIZE] = { 0 };
  VaultContent *content;
  const guint8 *file;

  if (!g_file_get_contents(path, &text, &size, error))
    return NULL;
  file = (const guint8 *)text;
  if (size < HEADER_SIZE || memcmp(file, LOG_MAGIC, MAGIC_SIZE) != 0) {
    g_free(text);
    fail(error, VAULT_ERROR_FORMAT, "This is not a log of U-Lectern's");
    return NULL;
  }
  content = g_new0(VaultContent, 1);
  content->entries = g_ptr_array_new_with_free_func((GDestroyNotify)g_bytes_unref);
  for (guint64 count = 0; at < size && !content->problem; count++) {
    guint8 secret[32], key[32], mac[MAC_SIZE];
    guint32 stored;
    if (size - at < 4 + 32 + TAG + MAC_SIZE) {
      content->problem = g_strdup_printf("It ends in the middle of entry %" G_GUINT64_FORMAT, count);
      break;
    }
    memcpy(&stored, file + at, 4);
    gsize sealed = GUINT32_FROM_LE(stored);
    if (sealed < TAG || sealed > MAX_ENTRY || size - at - 4 - 32 - MAC_SIZE < sealed) {
      content->problem = g_strdup_printf("Entry %" G_GUINT64_FORMAT " is cut off or its size was changed", count);
      break;
    }
    const guint8 *one_time = file + at + 4, *body = one_time + 32, *stored_mac = body + sealed;
    guint8 *plain = g_malloc(sealed - TAG + 1);
    gboolean ok =
        chain(mac_key, last, file + at, 4 + 32 + sealed, mac) && CRYPTO_memcmp(mac, stored_mac, MAC_SIZE) == 0;
    if (!ok) {
      content->problem = g_strdup_printf("Entry %" G_GUINT64_FORMAT " or one before it was changed", count);
    } else if (!shared_secret(keys->private, one_time, secret) ||
               !entry_key(secret, one_time, keys->public, file + MAGIC_SIZE, count, key) ||
               !unseal(key, body, sealed, plain)) {
      ok = FALSE;
      content->problem = g_strdup_printf("Entry %" G_GUINT64_FORMAT " does not open with this key", count);
    }
    OPENSSL_cleanse(secret, sizeof secret);
    OPENSSL_cleanse(key, sizeof key);
    if (ok && count == 0) {
      if (sealed - TAG == MAC_SIZE)
        memcpy(mac_key, plain, MAC_SIZE);
      else
        content->problem = g_strdup("Its first entry is not a key");
      g_free(plain);
    } else if (ok) {
      plain[sealed - TAG] = '\0';
      g_ptr_array_add(content->entries, g_bytes_new_with_free_func(plain, sealed - TAG, g_free, plain));
    } else {
      g_free(plain);
    }
    memcpy(last, stored_mac, MAC_SIZE);
    at += 4 + 32 + sealed + MAC_SIZE;
  }
  if (size == HEADER_SIZE)
    content->problem = g_strdup("It has no entries");
  content->intact = !content->problem;
  OPENSSL_cleanse(mac_key, sizeof mac_key);
  g_free(text);
  return content;
}
