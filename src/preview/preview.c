/*
 * The conversation's view (see preview.h): messages become text with tags in one read-only GtkTextView
 * (markdown.c, view.c). The buffer holds the messages from first to done; mark is what it held before the last
 * one, so an update takes that message's text out and renders only it again. Everything is rendered again when
 * the width changes how tables wrap, for another size or theme, or when an image arrives.
 */
#include "preview/state.h"

#include "ui/palette.h"

#include <string.h>

#define FIRST_BUDGET 120000 /* bytes of messages shown when a long conversation is opened */
#define EARLIER_LINK "u-lectern:earlier"

static const char *const css =
    ".u-lectern-preview, .u-lectern-preview text { background: var(--ul-panel); color: var(--ul-fg); }"
    /* the selection is drawn below the text (view.c's draw_selection), as one band across the column */
    ".u-lectern-preview text selection { background: transparent; color: inherit; }"
    ".u-lectern-preview .u-lectern-copy-code { min-width: 24px; min-height: 24px; padding: 2px; border-radius: 6px;"
    "  background: var(--ul-raised); border: 1px solid var(--ul-border); }";

static GPtrArray *previews; /* Preview *, while their widgets are there */

static void message_clear(gpointer data)
{
  g_free(((Message *)data)->text);
}

/* Showing ------------------------------------------------------------------------------------- */

static void truncate_links(Preview *p, guint length)
{
  for (guint i = length; i < p->links->len; i++) {
    g_free(g_array_index(p->links, Link, i).url);
    g_free(g_array_index(p->links, Link, i).title);
  }
  g_array_set_size(p->links, length);
}

static Mark mark_now(Preview *p)
{
  return (Mark){ gtk_text_buffer_get_char_count(p->buffer),
                 p->links->len,
                 p->code_spans->len,
                 p->blocks->len,
                 p->tables->len,
                 p->pictures->len,
                 p->details->len };
}

/* Takes out what was rendered after mark. */
static void back_to_mark(Preview *p, const Mark *mark)
{
  GtkTextIter from, end;

  g_ptr_array_set_size(p->tables, (int)mark->tables);
  g_ptr_array_set_size(p->pictures, (int)mark->pictures);
  g_array_set_size(p->code_spans, mark->code_spans);
  g_array_set_size(p->blocks, mark->blocks);
  g_array_set_size(p->details, mark->details);
  if (p->hovered >= (int)mark->links)
    p->hovered = -1;
  truncate_links(p, mark->links);
  gtk_text_buffer_get_iter_at_offset(p->buffer, &from, mark->offset);
  gtk_text_buffer_get_end_iter(p->buffer, &end);
  gtk_text_buffer_delete(p->buffer, &from, &end);
}

/* The first message to show when starting over: the last ones within the budget. */
static guint first_within_budget(Preview *p)
{
  gsize sum = 0;
  guint i = p->messages->len;

  while (i > 0) {
    gsize size = strlen(g_array_index(p->messages, Message, i - 1).text);
    if (sum > 0 && sum + size > p->budget)
      break;
    sum += size;
    i--;
  }
  return i;
}

static void render_messages(Preview *p)
{
  if (p->full) {
    back_to_mark(p, &(Mark){ 0 });
    g_hash_table_remove_all(p->anchors);
    p->first = first_within_budget(p);
    p->done = p->first;
    if (p->first > 0)
      preview_render(p, "[Show earlier messages](" EARLIER_LINK ")");
    p->full = FALSE;
    p->math_natural = 0;
  } else {
    back_to_mark(p, &p->mark);
  }
  for (guint i = p->done; i < p->messages->len; i++) {
    const Message *message = &g_array_index(p->messages, Message, i);
    p->done = i;
    p->mark = mark_now(p);
    if (message->kind == MESSAGE_PROMPT)
      preview_render_prompt(p, message->text);
    else
      preview_render(p, message->text);
  }
  if (!p->messages->len)
    p->mark = mark_now(p);
}

/* Whether the view shows its end (or cannot scroll): new text keeps it there. */
static gboolean at_end(Preview *p)
{
  GtkAdjustment *adjustment = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(p->view));

  return !adjustment || gtk_adjustment_get_value(adjustment) + gtk_adjustment_get_page_size(adjustment) >=
                            gtk_adjustment_get_upper(adjustment) - 8;
}

/* Shows what changed, its end in view when it was before. */
static gboolean show_now(gpointer data)
{
  Preview *p = data;
  GtkAdjustment *adjustment = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(p->view));
  gboolean keeping = p->keep_value >= 0 || p->keep_below >= 0;

  /* while a place is still to come back, the layout is short of it: not the end */
  p->follow = !keeping && (p->follow || at_end(p));
  p->user_until = 0; /* the moves from here on are the new layout's (a button still down is the user's) */
  if (!p->follow && !keeping && adjustment) /* the user scrolled up: taking text out would lose the place */
    p->keep_value = gtk_adjustment_get_value(adjustment);
  g_clear_handle_id(&p->keep_id, g_source_remove); /* this layout puts it back until it settles */
  p->reload_id = 0;
  render_messages(p);
  preview_update_layout(p, p->width); /* laid out later: on_grown keeps its end in view */
  return G_SOURCE_REMOVE;
}

/* Once for a burst of changes. */
static void show_later(Preview *p)
{
  if (!p->render_pending && !p->reload_id) /* else rendered once it has its width (preview_sized) */
    p->reload_id = g_timeout_add(40, show_now, p);
}

void preview_reload_later(Preview *p)
{
  p->full = TRUE;
  show_later(p);
}

void preview_sized(Preview *p)
{
  if (!p->render_pending)
    return;
  p->render_pending = FALSE;
  p->full = TRUE;
  g_clear_handle_id(&p->reload_id, g_source_remove);
  p->reload_id = g_idle_add_full(G_PRIORITY_HIGH_IDLE, show_now, p, NULL); /* not while it is being sized */
}

/* Details -------------------------------------------------------------------------------------- */

void preview_show_details(Preview *p, Details *details)
{
  GtkTextIter from, to;

  if (details->summary < 0 || details->content < 0 || details->end < details->content)
    return; /* no summary to click: it stays open */
  gtk_text_buffer_get_iter_at_offset(p->buffer, &from, details->summary);
  GSList *tags = gtk_text_iter_get_tags(&from); /* the line's indent among them: the new arrow keeps them */
  to = from;
  gtk_text_iter_forward_char(&to);
  gtk_text_buffer_delete(p->buffer, &from, &to);
  gtk_text_buffer_insert(p->buffer, &from, details->open ? "▼" : "▶", -1);
  gtk_text_buffer_get_iter_at_offset(p->buffer, &from, details->summary);
  to = from;
  gtk_text_iter_forward_char(&to);
  for (GSList *tag = tags; tag; tag = tag->next)
    gtk_text_buffer_apply_tag(p->buffer, tag->data, &from, &to);
  g_slist_free(tags);
  gtk_text_buffer_apply_tag_by_name(p->buffer, "bold", &from, &to);
  gtk_text_buffer_apply_tag_by_name(p->buffer, "base", &from, &to);
  gtk_text_buffer_get_iter_at_offset(p->buffer, &from, details->content);
  gtk_text_buffer_get_iter_at_offset(p->buffer, &to, details->end);
  if (details->open)
    gtk_text_buffer_remove_tag_by_name(p->buffer, "hidden", &from, &to);
  else
    gtk_text_buffer_apply_tag_by_name(p->buffer, "hidden", &from, &to);
}

/* The <details> whose summary is at offset, or NULL. */
static Details *details_at(Preview *p, int offset)
{
  for (guint i = 0; i < p->details->len; i++) {
    Details *details = &g_array_index(p->details, Details, i);
    if (details->summary >= 0 && offset >= details->summary && offset < details->content)
      return details;
  }
  return NULL;
}

/* Links -------------------------------------------------------------------------------------- */

/* The link at a point of the view, or NULL. */
static const Link *link_at(Preview *p, double x, double y)
{
  GtkTextIter iter;
  int bx, by;

  gtk_text_view_window_to_buffer_coords(p->view, GTK_TEXT_WINDOW_WIDGET, (int)x, (int)y, &bx, &by);
  if (!gtk_text_view_get_iter_at_location(p->view, &iter, bx, by) ||
      !gtk_text_iter_has_tag(&iter, gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(p->buffer), "link")))
    return NULL;
  int offset = gtk_text_iter_get_offset(&iter);
  for (guint i = 0; i < p->links->len; i++) {
    const Link *link = &g_array_index(p->links, Link, i);
    if (offset >= link->start && offset < link->end)
      return link;
  }
  return NULL;
}

/* Web pages and mail only: a README's link to another scheme could start any program registered for it. */
gboolean preview_launchable(const char *url)
{
  const char *scheme = g_uri_peek_scheme(url); /* lowercase, GLib's own */

  return scheme && (strcmp(scheme, "http") == 0 || strcmp(scheme, "https") == 0 || strcmp(scheme, "mailto") == 0);
}

/* Anchors scroll to their heading, web pages and mail addresses open in the default app, local files
 * show in the file manager; other links are not followed. */
void preview_follow(Preview *p, const char *url)
{
  if (strcmp(url, EARLIER_LINK) == 0) {
    GtkAdjustment *adjustment = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(p->view));
    p->budget *= 4;
    p->follow = FALSE;
    p->keep_value = -1;
    p->keep_below = gtk_adjustment_get_upper(adjustment) - gtk_adjustment_get_value(adjustment);
    preview_reload_later(p);
    return;
  }
  char *path = preview_local_path(p->dir, url);

  if (url[0] == '#') {
    char *slug = g_uri_unescape_string(url + 1, NULL);
    gpointer offset;
    if (slug && g_hash_table_lookup_extended(p->anchors, slug, NULL, &offset)) {
      GtkTextIter iter;
      gtk_text_buffer_get_iter_at_offset(p->buffer, &iter, GPOINTER_TO_INT(offset));
      gtk_text_view_scroll_to_iter(p->view, &iter, 0, TRUE, 0, 0);
    }
    g_free(slug);
  } else if (path && g_file_test(path, G_FILE_TEST_EXISTS)) { /* shown in the file manager, never run */
    GFile *file = g_file_new_for_path(path);
    GtkFileLauncher *launcher = gtk_file_launcher_new(file);
    gtk_file_launcher_open_containing_folder(launcher, p->app->window, NULL, NULL, NULL);
    g_object_unref(launcher);
    g_object_unref(file);
  } else if (!path && preview_launchable(url)) {
    GtkUriLauncher *launcher = gtk_uri_launcher_new(url);
    gtk_uri_launcher_launch(launcher, p->app->window, NULL, NULL, NULL);
    g_object_unref(launcher);
  }
  g_free(path);
}

/* The offset of the text at a point of the view, or -1. */
static int offset_at(Preview *p, double x, double y)
{
  GtkTextIter iter;
  int bx, by;

  gtk_text_view_window_to_buffer_coords(p->view, GTK_TEXT_WINDOW_WIDGET, (int)x, (int)y, &bx, &by);
  return gtk_text_view_get_iter_at_location(p->view, &iter, bx, by) ? gtk_text_iter_get_offset(&iter) : -1;
}

static void on_click(GtkGestureClick *gesture G_GNUC_UNUSED, int n_press, double x, double y, Preview *p)
{
  gboolean plain = n_press == 1 && !gtk_text_buffer_get_has_selection(p->buffer);
  const Link *link = plain ? link_at(p, x, y) : NULL;
  Details *details = plain && !link ? details_at(p, offset_at(p, x, y)) : NULL;

  if (details) { /* a summary: its details open or close */
    details->open = !details->open;
    preview_show_details(p, details);
  } else if (link) {
    char *url = g_strdup(link->url); /* following it may show the file again */
    preview_follow(p, url);
    g_free(url);
  }
}

/* Underlines the link at index (-1: none) and only it: the one under the pointer. */
static void hover_link(Preview *p, int index)
{
  GtkTextIter from, to;

  if (index == p->hovered)
    return;
  if (p->hovered >= 0 && (guint)p->hovered < p->links->len) {
    const Link *old = &g_array_index(p->links, Link, p->hovered);
    gtk_text_buffer_get_iter_at_offset(p->buffer, &from, old->start);
    gtk_text_buffer_get_iter_at_offset(p->buffer, &to, old->end);
    gtk_text_buffer_remove_tag_by_name(p->buffer, "link-hover", &from, &to);
  }
  p->hovered = index;
  if (index >= 0) {
    const Link *link = &g_array_index(p->links, Link, index);
    gtk_text_buffer_get_iter_at_offset(p->buffer, &from, link->start);
    gtk_text_buffer_get_iter_at_offset(p->buffer, &to, link->end);
    gtk_text_buffer_apply_tag_by_name(p->buffer, "link-hover", &from, &to);
  }
}

/* The hand over links, and the link underlined. */
static void on_motion(GtkEventControllerMotion *motion G_GNUC_UNUSED, double x, double y, Preview *p)
{
  const Link *link = link_at(p, x, y);
  gboolean over = link != NULL;

  hover_link(p, link ? (int)(link - &g_array_index(p->links, Link, 0)) : -1);
  if (over != p->over_link) {
    p->over_link = over;
    gtk_widget_set_cursor_from_name(GTK_WIDGET(p->view), over ? "pointer" : "text");
  }
  preview_hover_code(p, x, y);
}

static void on_leave(GtkEventControllerMotion *motion G_GNUC_UNUSED, Preview *p)
{
  hover_link(p, -1);
  preview_hover_code(p, -1, -1);
}

/* Over a link: its title, else where it goes. */
static gboolean on_query_tooltip(GtkWidget *view G_GNUC_UNUSED, int x, int y, gboolean keyboard, GtkTooltip *tooltip,
                                 Preview *p)
{
  const Link *link = keyboard ? NULL : link_at(p, x, y);

  if (!link)
    return FALSE;
  gtk_tooltip_set_text(tooltip, link->title && *link->title ? link->title : link->url);
  return TRUE;
}

/* Copying: a formula gives its TeX (the buffer's own text has nothing for it). */
static void on_copy(GtkTextView *view, Preview *p)
{
  GtkTextIter from, to;

  if (!gtk_text_buffer_get_selection_bounds(p->buffer, &from, &to))
    return;
  GString *text = g_string_new(NULL);
  GtkTextTag *hidden = gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(p->buffer), "hidden");
  for (; gtk_text_iter_compare(&from, &to) < 0; gtk_text_iter_forward_char(&from)) {
    GdkPaintable *paintable = gtk_text_iter_get_paintable(&from);
    gunichar c = gtk_text_iter_get_char(&from);
    if (gtk_text_iter_has_tag(&from, hidden))
      continue;
    if (paintable) {
      const char *tex = g_object_get_data(G_OBJECT(paintable), "tex");
      g_string_append(text, tex ? tex : "");
    } else if (c == 0x2028) {
      g_string_append_c(text, '\n');
    } else if (c != 0xFFFC && c != 0x2060) {
      g_string_append_unichar(text, c);
    }
  }
  gdk_clipboard_set_text(gtk_widget_get_clipboard(GTK_WIDGET(view)), text->str);
  g_string_free(text, TRUE);
  g_signal_stop_emission_by_name(view, "copy-clipboard");
}

/* Scrolling ----------------------------------------------------------------------------------- */

/* The text's layout stopped growing: the place it was scrolled to is back for good. */
static gboolean keep_settled(gpointer data)
{
  Preview *p = data;

  p->keep_id = 0;
  p->keep_value = p->keep_below = -1;
  return G_SOURCE_REMOVE;
}

/* A text's view got longer (laid out after it was shown again): its end stays in view when it followed, else
 * the place the user scrolled to comes back as soon as the layout reaches it, and again each time it grows
 * until it settles (GTK may move the view while it lays out the lines above). */
static void on_grown(GtkAdjustment *adjustment, Preview *p)
{
  double bottom = gtk_adjustment_get_upper(adjustment) - gtk_adjustment_get_page_size(adjustment);

  if (p->follow) {
    gtk_adjustment_set_value(adjustment, bottom);
  } else if (p->keep_below >= 0) {
    gtk_adjustment_set_value(adjustment, MAX(0, gtk_adjustment_get_upper(adjustment) - p->keep_below));
    g_clear_handle_id(&p->keep_id, g_source_remove);
    p->keep_id = g_timeout_add(400, keep_settled, p);
  } else if (p->keep_value >= 0) {
    gtk_adjustment_set_value(adjustment, MIN(p->keep_value, bottom));
    g_clear_handle_id(&p->keep_id, g_source_remove);
    if (bottom >= p->keep_value)
      p->keep_id = g_timeout_add(250, keep_settled, p);
  }
}

/* How long after a scroll or a key the view's moves count as the user's (keys and some scrolls glide there). */
enum { USER_MOVE_US = 500 * 1000 };

/* Whether the view's move now is the user's: a scroll or a key just now, or a button held (the scroll bar). */
static gboolean user_moving(Preview *p)
{
  return p->pointer_down || g_get_monotonic_time() < p->user_until;
}

static gboolean on_wheel(GtkEventControllerScroll *scroll G_GNUC_UNUSED, double dx G_GNUC_UNUSED,
                         double dy G_GNUC_UNUSED, Preview *p)
{
  p->user_until = g_get_monotonic_time() + USER_MOVE_US;
  return FALSE; /* the scrolled window still scrolls */
}

/* Buttons, fingers and keys on the view and its scroll bars: what the user does, not the layout. */
static gboolean on_input(GtkEventControllerLegacy *legacy G_GNUC_UNUSED, GdkEvent *event, Preview *p)
{
  switch (gdk_event_get_event_type(event)) {
    case GDK_BUTTON_PRESS:
    case GDK_TOUCH_BEGIN: p->pointer_down = TRUE; break;
    case GDK_BUTTON_RELEASE:
    case GDK_TOUCH_END:
    case GDK_TOUCH_CANCEL:
      p->pointer_down = FALSE;
      p->user_until = g_get_monotonic_time() + USER_MOVE_US;
      break;
    case GDK_KEY_PRESS: p->user_until = g_get_monotonic_time() + USER_MOVE_US; break;
    default: break;
  }
  return FALSE;
}

/* GTK moved a following view away from the end (laying out the lines above, GTK 4.25 puts back a line that
 * was on top earlier): back to the end. */
static gboolean back_to_end(gpointer data)
{
  Preview *p = data;
  GtkAdjustment *adjustment = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(p->view));

  p->end_id = 0;
  if (p->follow && adjustment)
    gtk_adjustment_set_value(adjustment,
                             gtk_adjustment_get_upper(adjustment) - gtk_adjustment_get_page_size(adjustment));
  return G_SOURCE_REMOVE;
}

/* The view was scrolled. The user's moves decide whether it follows the text: only while it shows its end.
 * Without this a finished answer kept following, and the lines above, measured again as the user scrolled up,
 * sent the view back to the end. The other moves are the layout's: one that leaves the end of a following
 * view is undone (before the next frame), the place the user scrolled to is left alone, and so are the moves
 * while that place is being put back (keep_value). */
static void on_scrolled(GtkAdjustment *adjustment G_GNUC_UNUSED, Preview *p)
{
  if (p->keep_value >= 0 || p->keep_below >= 0) /* a place being put back: the layout's moves */
    return;
  if (user_moving(p) || at_end(p))
    p->follow = at_end(p);
  else if (p->follow && !p->end_id)
    p->end_id = g_idle_add_full(G_PRIORITY_HIGH_IDLE, back_to_end, p, NULL);
}

/* The preview ------------------------------------------------------------------------------------ */

static void on_destroy(GtkWidget *widget G_GNUC_UNUSED, Preview *p)
{
  g_ptr_array_remove(previews, p);
  g_clear_handle_id(&p->reload_id, g_source_remove);
  g_clear_handle_id(&p->keep_id, g_source_remove);
  g_clear_handle_id(&p->end_id, g_source_remove);
  g_cancellable_cancel(p->cancel); /* the background decoding: its answers find no preview */
  g_object_unref(p->cancel);
  truncate_links(p, 0);
  g_array_free(p->links, TRUE);
  g_array_free(p->code_spans, TRUE);
  g_array_free(p->blocks, TRUE);
  g_array_free(p->messages, TRUE);
  g_hash_table_destroy(p->anchors);
  g_hash_table_destroy(p->colors);
  g_ptr_array_free(p->tables, TRUE);
  g_ptr_array_free(p->pictures, TRUE);
  g_hash_table_destroy(p->rises);
  g_hash_table_destroy(p->spacers);
  g_hash_table_destroy(p->tab_tags);
  g_hash_table_destroy(p->remote);
  g_array_free(p->details, TRUE);
  g_free(p->dir);
  g_free(p);
}

/* The code's font, and the default ones for when it is not installed (g_free). */
static char *code_families(App *app)
{
  PangoFontDescription *font =
      pango_font_description_from_string(app->settings.font ? app->settings.font : DEFAULT_FONT);
  const char *family = pango_font_description_get_family(font);
  char *families = g_strconcat(family ? family : FONT_CODE_FIRST, "," FONT_CODE, NULL);

  pango_font_description_free(font);
  return families;
}

Preview *preview_new(App *app, const char *dir, GtkWidget **widget)
{
  Preview *p = g_new0(Preview, 1);
  GtkWidget *scrolled = gtk_scrolled_window_new();
  GtkGesture *click = gtk_gesture_click_new();
  GtkEventController *motion = gtk_event_controller_motion_new();

  palette_add_css(css);
  p->app = app;
  p->dir = g_strdup(dir);
  p->scale = app->settings.preview_scale;
  p->budget = FIRST_BUDGET;
  p->messages = g_array_new(FALSE, FALSE, sizeof(Message));
  g_array_set_clear_func(p->messages, message_clear);
  p->links = g_array_new(FALSE, FALSE, sizeof(Link));
  p->code_spans = g_array_new(FALSE, FALSE, sizeof(CodeSpan));
  p->blocks = g_array_new(FALSE, FALSE, sizeof(Block));
  p->hovered = -1;
  p->anchors = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  p->colors = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  p->tables = g_ptr_array_new_with_free_func(preview_table_free);
  p->pictures = g_ptr_array_new();
  p->rises = g_hash_table_new(NULL, NULL);
  p->spacers = g_hash_table_new(NULL, NULL);
  p->tab_tags = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
  p->remote = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, preview_remote_free);
  p->cancel = g_cancellable_new();
  p->details = g_array_new(FALSE, FALSE, sizeof(Details));
  p->buffer = gtk_text_buffer_new(NULL);
  char *families = code_families(app);
  preview_create_tags(p->buffer, families);
  g_free(families);
  p->view = preview_view_new(p);
  g_object_unref(p->buffer); /* the view holds it */
  gtk_text_view_set_editable(p->view, FALSE);
  gtk_text_view_set_cursor_visible(p->view, FALSE);
  gtk_text_view_set_wrap_mode(p->view, GTK_WRAP_WORD_CHAR);
  gtk_text_view_set_pixels_inside_wrap(p->view, 5);
  gtk_text_view_set_left_margin(p->view, MARGIN);
  gtk_text_view_set_right_margin(p->view, MARGIN);
  gtk_text_view_set_top_margin(p->view, 16);
  gtk_text_view_set_bottom_margin(p->view, 24);
  gtk_widget_add_css_class(GTK_WIDGET(p->view), "u-lectern-preview");
  /* Nothing is wider than the view (code blocks wrap, images and tables are sized to it), but
   * GtkTextView measures lines with a hanging indent (list items) a few pixels too wide: no
   * horizontal scrollbar for those. EXTERNAL, not NEVER, which would make the view's width the
   * scrolled window's minimum. */
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_EXTERNAL, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), GTK_WIDGET(p->view));
  gtk_widget_set_hexpand(scrolled, TRUE);
  gtk_widget_set_vexpand(scrolled, TRUE);
  g_signal_connect(click, "released", G_CALLBACK(on_click), p);
  gtk_widget_add_controller(GTK_WIDGET(p->view), GTK_EVENT_CONTROLLER(click));
  g_signal_connect(motion, "motion", G_CALLBACK(on_motion), p);
  g_signal_connect(motion, "leave", G_CALLBACK(on_leave), p);
  gtk_widget_add_controller(GTK_WIDGET(p->view), motion);
  gtk_widget_set_has_tooltip(GTK_WIDGET(p->view), TRUE);
  g_signal_connect(p->view, "query-tooltip", G_CALLBACK(on_query_tooltip), p);
  g_signal_connect(p->view, "copy-clipboard", G_CALLBACK(on_copy), p);
  g_signal_connect(scrolled, "destroy", G_CALLBACK(on_destroy), p);
  p->render_pending = TRUE; /* rendered once the view has its width (preview_sized) */
  p->follow = TRUE;
  p->keep_value = p->keep_below = -1;
  GtkAdjustment *adjustment = gtk_scrolled_window_get_vadjustment(GTK_SCROLLED_WINDOW(scrolled));
  g_signal_connect(adjustment, "changed", G_CALLBACK(on_grown), p);
  g_signal_connect(adjustment, "value-changed", G_CALLBACK(on_scrolled), p);
  GtkEventController *wheel = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
  gtk_event_controller_set_propagation_phase(wheel, GTK_PHASE_CAPTURE);
  g_signal_connect(wheel, "scroll", G_CALLBACK(on_wheel), p);
  gtk_widget_add_controller(scrolled, wheel);
  GtkEventController *input = gtk_event_controller_legacy_new();
  gtk_event_controller_set_propagation_phase(input, GTK_PHASE_CAPTURE);
  g_signal_connect(input, "event", G_CALLBACK(on_input), p);
  gtk_widget_add_controller(scrolled, input);
  if (!previews)
    previews = g_ptr_array_new();
  g_ptr_array_add(previews, p);
  *widget = scrolled;
  return p;
}

void preview_set_dir(Preview *p, const char *dir)
{
  g_set_str(&p->dir, dir);
}

void preview_add(Preview *p, MessageKind kind, const char *text)
{
  Message message = { kind, g_strdup(text) };

  g_array_append_val(p->messages, message);
  show_later(p);
}

void preview_insert(Preview *p, guint index, MessageKind kind, const char *text)
{
  Message message = { kind, g_strdup(text) };

  g_array_insert_val(p->messages, index, message);
  preview_reload_later(p);
}

void preview_set_last(Preview *p, const char *text)
{
  if (p->messages->len && g_set_str(&g_array_index(p->messages, Message, p->messages->len - 1).text, text))
    show_later(p);
}

void preview_clear(Preview *p)
{
  g_array_set_size(p->messages, 0);
  p->budget = FIRST_BUDGET;
  p->keep_value = p->keep_below = -1;
  p->follow = TRUE;
  preview_reload_later(p);
}

guint preview_count(Preview *p)
{
  return p->messages->len;
}

void preview_follow_end(Preview *p)
{
  GtkAdjustment *adjustment = gtk_scrollable_get_vadjustment(GTK_SCROLLABLE(p->view));

  p->follow = TRUE;
  p->keep_value = p->keep_below = -1;
  g_clear_handle_id(&p->keep_id, g_source_remove);
  if (adjustment)
    gtk_adjustment_set_value(adjustment,
                             gtk_adjustment_get_upper(adjustment) - gtk_adjustment_get_page_size(adjustment));
}

void preview_set_zoom(Preview *p, double scale)
{
  p->scale = scale;
  preview_reload_later(p); /* the tables' cells and columns are sized at the text size */
}

void preview_restyle_all(void)
{
  for (guint i = 0; previews && i < previews->len; i++) {
    Preview *p = g_ptr_array_index(previews, i);
    static const char *const code[] = { "code", "code-flat", "pre" };
    char *families = code_families(p->app);
    for (gsize k = 0; k < G_N_ELEMENTS(code); k++)
      g_object_set(gtk_text_tag_table_lookup(gtk_text_buffer_get_tag_table(p->buffer), code[k]), "family", families,
                   NULL);
    g_free(families);
    p->scale = p->app->settings.preview_scale;
    preview_color_tags(p->buffer);
    g_hash_table_remove_all(p->colors);
    preview_reload_later(p);
  }
}
