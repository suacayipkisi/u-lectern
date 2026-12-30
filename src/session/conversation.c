/* See conversation.h. */
#include "session/conversation.h"

#include "session/events.h"
#include "session/history.h"

#include <string.h>

struct Conversation {
  Preview *preview;
  GString *answer;   /* the message being written, as far as it came */
  char *message;     /* its id */
  gint64 next;       /* the piece that comes next */
  gboolean lost;     /* a piece is missing: Stop's text takes its place */
  gboolean answered; /* the last message shown is an answer to the last prompt */
  GCancellable *reading;
};

Conversation *conversation_new(Preview *preview)
{
  Conversation *c = g_new0(Conversation, 1);

  c->preview = preview;
  c->answer = g_string_new(NULL);
  return c;
}

static void stop_reading(Conversation *c)
{
  if (c->reading)
    g_cancellable_cancel(c->reading);
  g_clear_object(&c->reading);
}

void conversation_free(Conversation *c)
{
  stop_reading(c);
  g_string_free(c->answer, TRUE);
  g_free(c->message);
  g_free(c);
}

static void on_history(GObject *source G_GNUC_UNUSED, GAsyncResult *result, gpointer data)
{
  GPtrArray *messages = history_read_finish(result, NULL);
  Conversation *c = data;

  if (!messages) /* cancelled: another session, or c is gone */
    return;
  g_clear_object(&c->reading);
  for (guint i = 0; i < messages->len; i++) {
    const HistoryMessage *message = g_ptr_array_index(messages, i);
    preview_insert(c->preview, i, message->prompt ? MESSAGE_PROMPT : MESSAGE_ANSWER, message->text);
  }
  g_ptr_array_unref(messages);
}

static void on_start(Conversation *c, JsonObject *event)
{
  const char *source = event_string(event, "source"), *path = event_string(event, "transcript_path");

  preview_set_dir(c->preview, event_string(event, "cwd"));
  if (strcmp(source, "compact") == 0) /* the same conversation, shorter for Claude only */
    return;
  stop_reading(c);
  preview_clear(c->preview);
  c->answered = FALSE;
  g_clear_pointer(&c->message, g_free);
  if ((strcmp(source, "resume") == 0 || strcmp(source, "fork") == 0) && *path) {
    c->reading = g_cancellable_new();
    history_read_async(path, c->reading, on_history, c);
  }
}

static void on_piece(Conversation *c, JsonObject *event)
{
  const char *id = event_string(event, "message_id");
  gint64 index = json_object_get_int_member_with_default(event, "index", 0);

  if (g_strcmp0(id, c->message) != 0) {
    g_set_str(&c->message, id);
    g_string_truncate(c->answer, 0);
    c->next = 0;
    c->lost = FALSE;
    c->answered = TRUE;
    preview_add(c->preview, MESSAGE_ANSWER, "");
  }
  if (index != c->next)
    c->lost = TRUE;
  c->next = index + 1;
  g_string_append(c->answer, event_string(event, "delta"));
  preview_set_last(c->preview, c->answer->str);
}

/* The turn is over: its last message is here whole. */
static void on_stop(Conversation *c, JsonObject *event)
{
  const char *whole = event_string(event, "last_assistant_message");

  if (!*whole)
    return;
  if (!c->answered)
    preview_add(c->preview, MESSAGE_ANSWER, whole);
  else if (c->lost)
    preview_set_last(c->preview, whole);
  c->answered = TRUE;
}

void conversation_event(Conversation *c, const char *name, JsonObject *event)
{
  if (json_object_has_member(event, "agent_id")) /* a subagent's: Claude tells what came of it */
    return;
  if (strcmp(name, "SessionStart") == 0) {
    on_start(c, event);
  } else if (strcmp(name, "UserPromptSubmit") == 0) {
    char *prompt = history_prompt(event_string(event, "prompt"));
    c->answered = FALSE;
    if (prompt) {
      preview_add(c->preview, MESSAGE_PROMPT, prompt);
      preview_follow_end(c->preview);
    }
    g_free(prompt);
  } else if (strcmp(name, "MessageDisplay") == 0) {
    on_piece(c, event);
  } else if (strcmp(name, "Stop") == 0) {
    on_stop(c, event);
  }
}
