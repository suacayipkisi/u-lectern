/* The Access window: what Claude did, what allowed it and what it got back; saved sessions too. */
#pragma once

#include "access/access.h"
#include "access/store.h"
#include "app.h"

typedef struct AccessWindow AccessWindow;

AccessWindow *access_window_new(App *app, AccessLog *log, Store *store, Agent agent);
void access_window_free(AccessWindow *window);
void access_window_present(AccessWindow *window);
/* Opens it and asks for the passphrase the sessions are saved with from then on. */
void access_window_set_up(AccessWindow *window);
/* An entry came or changed (NULL: another session). */
void access_window_update(AccessWindow *window, const Access *entry);
gboolean access_window_is_open(AccessWindow *window);
