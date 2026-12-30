/* Where a session's record is saved: ~/.local/share/u-lectern/<session>.ulog, once the user has a passphrase. */
#pragma once

#include "access/access.h"
#include "access/vault.h"

typedef struct Store Store;

Store *store_new(void);
void store_free(Store *store);

/* Whether there is a key: without one nothing is saved. */
gboolean store_has_key(void);
gboolean store_make_key(const char *passphrase, GError **error);
gboolean store_unlock(const char *passphrase, VaultKeys *keys, GError **error);

/* Another session: its entries go to a file of its own. */
void store_session(Store *store, const char *session, const char *project);
/* A finished entry; why it could not be saved in store_problem. */
void store_add(Store *store, const Access *entry);
const char *store_problem(Store *store);

/* The saved logs' paths, newest first (char *). */
GPtrArray *store_list(void);
/* A saved log's entries (Access *); intact and problem as vault_read's, with a problem also in an intact log
 * that has no end mark. */
GPtrArray *store_open(const char *path, const VaultKeys *keys, gboolean *intact, char **problem, GError **error);
