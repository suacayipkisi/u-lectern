/* The conversation from Claude Code's events, into the preview. */
#pragma once

#include "preview/preview.h"

#include <json-glib/json-glib.h>

typedef struct Conversation Conversation;

Conversation *conversation_new(Preview *preview);
void conversation_free(Conversation *c);
void conversation_event(Conversation *c, const char *name, JsonObject *event);
