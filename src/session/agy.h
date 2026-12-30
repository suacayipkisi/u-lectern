/*
 * What Antigravity's agy does, as the events Claude Code's hooks would report: read from the files agy itself writes.
 * Its hooks cannot be given for one session only, and nothing of the user's is changed for them. Its log (--log-file,
 * this window's own) names the conversation and the calls the user was asked about; the conversation's transcript has
 * the rest, each step once it is complete. Both formats are agy's own and may change: lines not understood are left
 * out. GLib and json-glib only.
 */
#pragma once

#include "session/events.h"

typedef struct Agy Agy;

/* Where agy keeps its conversations: ~/.gemini/antigravity-cli (g_free). */
char *agy_data_dir(void);

/* data_dir: agy_data_dir's; log: the file agy is given; folder: where it runs. Steps older than this call come with
 * "replayed": an earlier conversation that goes on. func gets SessionStart, UserPromptSubmit, MessageDisplay,
 * PreToolUse, PostToolUse, PostToolUseFailure and Stop, with Claude Code's names for tools and fields. */
Agy *agy_new(const char *data_dir, const char *log, const char *folder, EventFunc func, gpointer data);
void agy_free(Agy *agy);

/* Reads what is new; it does so by itself ten times a second. */
void agy_read(Agy *agy);
