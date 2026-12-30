/*
 * What runs under Claude Code, looked at from outside it: the system's process list a few times a
 * second, without root. It sees
 * the programs it starts and the addresses they connect to, whatever its hooks say. A program that ends between
 * two looks is missed, and so is what a connection carries.
 */
#pragma once

#include "access/access.h"

typedef struct Watch Watch;

/* Watches pid, the program title, and what it starts, into log. before (or NULL) is called ahead of each look: what
 * the program reported by then has to be in the log. */
Watch *watch_new(AccessLog *log, int pid, const char *title, void (*before)(gpointer data), gpointer data);
void watch_free(Watch *watch);
