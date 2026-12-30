/*
 * Which of Claude's actions matter: secrets read, files outside the project, data leaving the computer, more
 * rights, changes that stay. Rules on names and paths, so they can miss (a script reads ~/.ssh) and can be
 * wrong (a word that only looks like a path). GLib only.
 */
#pragma once

#include <glib.h>

typedef enum {
  FLAG_SECRET = 1 << 0,     /* keys, passwords, tokens, browser profiles, the user's own list */
  FLAG_OUTSIDE = 1 << 1,    /* a file of the user's outside the project */
  FLAG_NETWORK = 1 << 2,    /* talks to another computer */
  FLAG_PRIVILEGE = 1 << 3,  /* sudo and the like, or permission checks turned off */
  FLAG_PERSISTENT = 1 << 4, /* starts again by itself later: shell start-up files, services, Claude's settings */
  FLAG_UNREPORTED = 1 << 5, /* seen running, not reported by Claude Code */
} AccessFlags;

typedef struct {
  char *home, *project; /* absolute, without a slash at the end */
  char **watched;       /* the user's own paths, absolute (NULL: none) */
} RulesContext;

/* A file read (or written). path: absolute, or relative to the project, or starting with "~". */
AccessFlags rules_path(const RulesContext *context, const char *path, gboolean write);

/* A shell command. */
AccessFlags rules_command(const RulesContext *context, const char *command);

/* The flags in words, for the list ("secret, network"); the caller frees it. */
char *rules_describe(AccessFlags flags);
