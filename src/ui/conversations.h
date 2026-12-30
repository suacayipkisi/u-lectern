/* The list of past conversations: of one folder or all, with a search. Used by the title bar and the start window. */
#pragma once

#include "session/library.h"

#include <gtk/gtk.h>

typedef void (*ConversationFunc)(const PastConversation *conversation, gpointer data);

/* folder: whose are shown first; NULL: only all of them. func: one was picked. */
GtkWidget *conversations_new(const char *folder, ConversationFunc func, gpointer data);
/* Reads them again; open: the id of the one open here, which is marked and cannot be picked (or NULL). */
void conversations_refresh(GtkWidget *list, const char *open);
