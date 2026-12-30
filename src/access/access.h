/*
 * One session's record of what Claude did: each action Claude Code reports (its hooks), what allowed it, what
 * came back to it, and what was seen running that it did not report. GLib and json-glib only.
 */
#pragma once

#include "access/rules.h"

#include <json-glib/json-glib.h>

typedef enum {
  ACCESS_TOOL,       /* a tool's call, reported by Claude Code */
  ACCESS_PROMPT,     /* what the user wrote: sent as well */
  ACCESS_PROCESS,    /* a program seen running (access/watch.h) */
  ACCESS_CONNECTION, /* a connection seen */
  ACCESS_NOTE,       /* a change of the session itself: its settings, a folder added */
} AccessKind;

typedef struct {
  AccessKind kind;
  gint64 time;     /* microseconds since 1970 */
  char *id;        /* the tool call's id, or "" */
  char *tool;      /* "Bash", "Read", ... or what was seen: "process", "connection" */
  char *detail;    /* the command, the path, the address */
  char *decision;  /* what allowed it: "you", "auto mode", "rule or default", "denied by auto mode", "running" ... */
  char *mode;      /* the session's permission mode then */
  char *folder;    /* where it ran */
  char *agent;     /* the subagent's kind, or "" */
  char *received;  /* what Claude got back, its first RECEIVED_KEPT bytes */
  gsize size;      /* all of what it got */
  gint64 duration; /* milliseconds, or -1 */
  gboolean done;
  AccessFlags flags;
} Access;

#define RECEIVED_KEPT (64 * 1024)

typedef struct AccessLog AccessLog;

/* An entry came or changed; entry is NULL after access_log_reset. */
typedef void (*AccessFunc)(AccessLog *log, const Access *entry, gpointer data);

AccessLog *access_log_new(const char *project, AccessFunc func, gpointer data);
void access_log_free(AccessLog *log);

/* A session starts: its entries are the ones from here on. */
void access_log_reset(AccessLog *log, const char *session);
const char *access_log_session(AccessLog *log);

/* A hook's event. */
void access_log_event(AccessLog *log, const char *name, JsonObject *event);

/* Something seen on the system: name, what of it, and whether Claude Code must have reported it but did not. */
void access_log_seen(AccessLog *log, AccessKind kind, const char *name, const char *detail, AccessFlags flags);

/* Whether a tool that may start programs is running now. */
gboolean access_log_busy(AccessLog *log);

/* The entries (Access *), oldest first. */
const GPtrArray *access_log_entries(AccessLog *log);
/* Bytes that went to Claude: prompts and what its tools returned. */
gsize access_log_sent(AccessLog *log);

RulesContext *access_log_rules(AccessLog *log);

/* An entry as JSON (what the saved log holds) and back; NULL when it is not one. */
char *access_to_json(const Access *entry);
Access *access_from_json(const char *text, gssize length);
void access_free(gpointer entry);
