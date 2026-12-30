/* The Access window: what Claude did, what allowed it and what it got back; saved sessions too. */
#pragma once

#include "access/access.h"
#include "access/store.h"
#include "app.h"

typedef struct AccessWindow AccessWindow;

/* watched: whether programs and connections are looked at from outside as well. */
AccessWindow *access_window_new(App *app, AccessLog *log, Store *store, gboolean watched);
void access_window_free(AccessWindow *window);
void access_window_present(AccessWindow *window);
/* An entry came or changed (NULL: another session). */
void access_window_update(AccessWindow *window, const Access *entry);
gboolean access_window_is_open(AccessWindow *window);
