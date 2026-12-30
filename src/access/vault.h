/*
 * A session's saved record, <session>.ulog: only the user's passphrase opens it, and what was written cannot
 * be changed unnoticed, not even by a program that runs as the user (docs/ulog-format.md, and
 * docs/threat-model.md for what this does not stop: deleting the whole file, say). GLib and OpenSSL only.
 *
 * Each entry is sealed for a public key with a one-time key (X25519, HKDF-SHA256, ChaCha20-Poly1305), so the
 * writer itself cannot read back what it wrote. Each also carries an HMAC whose key is replaced by its hash
 * after every entry: whoever takes over the program later has no key for the entries before.
 */
#pragma once

#include <glib.h>

#define VAULT_KEY_BYTES 32

typedef struct {
  guint8 public[VAULT_KEY_BYTES], private[VAULT_KEY_BYTES];
} VaultKeys;

typedef enum {
  VAULT_ERROR_FORMAT,
  VAULT_ERROR_PASSPHRASE,
  VAULT_ERROR_CRYPTO,
  VAULT_ERROR_IO,
} VaultError;
#define VAULT_ERROR (g_quark_from_static_string("u-lectern-vault-error"))

/* Makes a key pair and saves it at path, the private half locked with passphrase (scrypt). */
gboolean vault_keys_create(const char *path, const char *passphrase, GError **error);
/* The public half: all that writing needs. */
gboolean vault_keys_public(const char *path, guint8 public[VAULT_KEY_BYTES], GError **error);
/* Both, with the passphrase; also checks that the public half was not swapped. */
gboolean vault_keys_unlock(const char *path, const char *passphrase, VaultKeys *keys, GError **error);

typedef struct VaultWriter VaultWriter;

/* A new log at path (never over one that is there: a number is added). */
VaultWriter *vault_writer_new(const char *path, const guint8 public[VAULT_KEY_BYTES], GError **error);
gboolean vault_writer_add(VaultWriter *writer, const char *text, gsize length, GError **error);
void vault_writer_free(VaultWriter *writer);

typedef struct {
  GPtrArray *entries; /* GBytes *: each ends with a NUL that is not counted */
  gboolean intact;    /* every entry checked, and nothing after the last whole one */
  char *problem;      /* what is wrong, when it is not */
} VaultContent;

VaultContent *vault_read(const char *path, const VaultKeys *keys, GError **error);
void vault_content_free(VaultContent *content);
