/*
 * What runs under Claude Code, looked at from outside it: /proc a few times a second, without root. It sees
 * the programs it starts and the addresses they connect to, whatever its hooks say. A program that ends between
 * two looks is missed, and so is what a connection carries. Linux only; elsewhere watch_available is FALSE.
 */
#pragma once

#include "access/access.h"

typedef struct Watch Watch;

gboolean watch_available(void);

/* Watches pid and what it starts, into log. */
Watch *watch_new(AccessLog *log, int pid);
void watch_free(Watch *watch);
