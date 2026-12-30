/* See conversations.h. */
#include "ui/conversations.h"

#include "session/library.h"
#include "ui/settings.h"

#include <string.h>

#define ULECTERN_TYPE_PAST (ulectern_past_get_type())
G_DECLARE_FINAL_TYPE(UlecternPast, ulectern_past, ULECTERN, PAST, GObject)

struct _UlecternPast {
  GObject parent;
  GPtrArray *all; /* keeps conversation */
  const PastConversation *conversation;
};

G_DEFINE_FINAL_TYPE(UlecternPast, ulectern_past, G_TYPE_OBJECT)

static void ulectern_past_finalize(GObject *object)
{
  g_ptr_array_unref(ULECTERN_PAST(object)->all);
  G_OBJECT_CLASS(ulectern_past_parent_class)->finalize(object);
}

static void ulectern_past_class_init(UlecternPastClass *klass)
{
  G_OBJECT_CLASS(klass)->finalize = ulectern_past_finalize;
}

static void ulectern_past_init(UlecternPast *self G_GNUC_UNUSED)
{
}

typedef struct {
  char *folder, *open;
  gboolean all; /* folders */
  ConversationFunc func;
  gpointer data;
  GListStore *store;
  GtkFilter *filter;
  GListModel *shown;
  GtkWidget *search, *empty;
  GCancellable *reading;
} List;

static List *list_of(GtkWidget *widget)
{
  return g_object_get_data(G_OBJECT(widget), "list");
}

static void list_free(gpointer data)
{
  List *l = data;

  if (l->reading)
    g_cancellable_cancel(l->reading);
  g_clear_object(&l->reading);
  g_object_unref(l->store);
  g_free(l->folder);
  g_free(l->open);
  g_free(l);
}

static gboolean contains(const char *text, const char *folded)
{
  char *own = g_utf8_casefold(text, -1);
  gboolean found = strstr(own, folded) != NULL;

  g_free(own);
  return found;
}

static gboolean is_shown(gpointer item, gpointer data)
{
  List *l = data;
  const PastConversation *c = ULECTERN_PAST(item)->conversation;
  const char *search = gtk_editable_get_text(GTK_EDITABLE(l->search));

  if (!l->all && g_strcmp0(c->folder, l->folder) != 0)
    return FALSE;
  if (!*search)
    return TRUE;
  char *folded = g_utf8_casefold(search, -1);
  gboolean found = contains(c->title, folded) || contains(c->folder, folded);
  g_free(folded);
  return found;
}

static void refilter(List *l)
{
  gtk_filter_changed(l->filter, GTK_FILTER_CHANGE_DIFFERENT);
  gtk_widget_set_visible(l->empty, g_list_model_get_n_items(l->shown) == 0);
  gtk_label_set_text(GTK_LABEL(l->empty), l->reading                                        ? "Reading…"
                                          : *gtk_editable_get_text(GTK_EDITABLE(l->search)) ? "Nothing found"
                                          : l->all ? "No conversations yet"
                                                   : "No conversations in this folder yet");
}

/* "14:20" today, "Dec 20" this year, else the date. */
static char *time_text(gint64 time)
{
  GDateTime *then = g_date_time_new_from_unix_local(time), *now = g_date_time_new_now_local();
  gboolean year = g_date_time_get_year(then) == g_date_time_get_year(now);
  gboolean today = year && g_date_time_get_day_of_year(then) == g_date_time_get_day_of_year(now);
  char *text = g_date_time_format(then, today ? "%H:%M" : year ? "%-d %b %H:%M" : "%Y-%m-%d");

  g_date_time_unref(now);
  g_date_time_unref(then);
  return text;
}

static void on_setup(GtkSignalListItemFactory *factory G_GNUC_UNUSED, GtkListItem *item, gpointer data G_GNUC_UNUSED)
{
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
  static const char *const classes[] = { "name", "where" };

  for (int i = 0; i < 2; i++) {
    GtkWidget *label = gtk_label_new(NULL);
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_label_set_ellipsize(GTK_LABEL(label), i ? PANGO_ELLIPSIZE_MIDDLE : PANGO_ELLIPSIZE_END);
    gtk_label_set_single_line_mode(GTK_LABEL(label), TRUE);
    gtk_widget_add_css_class(label, classes[i]);
    gtk_box_append(GTK_BOX(box), label);
  }
  gtk_list_item_set_child(item, box);
}

static void on_bind(GtkSignalListItemFactory *factory G_GNUC_UNUSED, GtkListItem *item, gpointer data)
{
  List *l = data;
  GtkWidget *title = gtk_widget_get_first_child(gtk_list_item_get_child(item));
  const PastConversation *c = ULECTERN_PAST(gtk_list_item_get_item(item))->conversation;
  char *when = time_text(c->time), *where = settings_short_path(c->folder);
  const char *state = g_strcmp0(c->id, l->open) == 0                ? "open here"
                      : !g_file_test(c->folder, G_FILE_TEST_IS_DIR) ? "its folder is gone"
                                                                    : NULL;
  char *below = g_strdup_printf("%s%s%s%s%s%s", when, c->agent == AGENT_AGY ? "  ·  agy" : "", l->all ? "  ·  " : "",
                                l->all ? where : "", state ? "  ·  " : "", state ? state : "");

  gtk_label_set_text(GTK_LABEL(title), c->title);
  gtk_label_set_text(GTK_LABEL(gtk_widget_get_next_sibling(title)), below);
  gtk_list_item_set_activatable(item, !state);
  gtk_widget_set_sensitive(gtk_list_item_get_child(item), !state);
  g_free(below);
  g_free(where);
  g_free(when);
}

static void on_activate(GtkListView *view G_GNUC_UNUSED, guint position, List *l)
{
  UlecternPast *past = g_list_model_get_item(l->shown, position);

  if (past && g_strcmp0(past->conversation->id, l->open) != 0 &&
      g_file_test(past->conversation->folder, G_FILE_TEST_IS_DIR)) /* also a double click: once */
    l->func(past->conversation, l->data);
  g_clear_object(&past); /* it kept the conversation: func may have ended the list */
}

static void on_folder(GtkToggleButton *button, List *l)
{
  l->all = !gtk_toggle_button_get_active(button);
  refilter(l);
}

static void on_read(GObject *source G_GNUC_UNUSED, GAsyncResult *result, gpointer data)
{
  GPtrArray *all = library_read_finish(result, NULL), *items;
  List *l = data;

  if (!all) /* cancelled: the list may be gone */
    return;
  g_clear_object(&l->reading);
  items = g_ptr_array_new_with_free_func(g_object_unref);
  for (guint i = 0; i < all->len; i++) {
    UlecternPast *past = g_object_new(ULECTERN_TYPE_PAST, NULL);
    past->all = g_ptr_array_ref(all);
    past->conversation = g_ptr_array_index(all, i);
    g_ptr_array_add(items, past);
  }
  g_list_store_splice(l->store, 0, g_list_model_get_n_items(G_LIST_MODEL(l->store)), items->pdata, items->len);
  g_ptr_array_unref(items);
  g_ptr_array_unref(all);
  refilter(l);
}

void conversations_refresh(GtkWidget *widget, const char *open)
{
  List *l = list_of(widget);

  g_set_str(&l->open, open);
  if (l->reading)
    g_cancellable_cancel(l->reading);
  g_clear_object(&l->reading);
  l->reading = g_cancellable_new();
  gtk_editable_set_text(GTK_EDITABLE(l->search), "");
  refilter(l);
  library_read_async(l->reading, on_read, l);
}

static gboolean focus_search(gpointer search)
{
  gtk_widget_grab_focus(search);
  return G_SOURCE_REMOVE;
}

static void on_map(GtkWidget *box G_GNUC_UNUSED, List *l)
{
  g_idle_add_full(G_PRIORITY_DEFAULT_IDLE, focus_search, g_object_ref(l->search),
                  g_object_unref); /* after the popover's own */
}

GtkWidget *conversations_new(const char *folder, ConversationFunc func, gpointer data)
{
  List *l = g_new0(List, 1);
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6), *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
  GtkWidget *scrolled = gtk_scrolled_window_new(), *over = gtk_overlay_new();
  GtkListItemFactory *factory = gtk_signal_list_item_factory_new();

  l->folder = g_strdup(folder);
  l->all = !folder;
  l->func = func;
  l->data = data;
  g_object_set_data_full(G_OBJECT(box), "list", l, list_free);
  gtk_widget_add_css_class(box, "u-lectern-conversations");

  l->search = gtk_entry_new();
  gtk_entry_set_icon_from_icon_name(GTK_ENTRY(l->search), GTK_ENTRY_ICON_PRIMARY, "u-lectern-search-symbolic");
  gtk_entry_set_placeholder_text(GTK_ENTRY(l->search), "Search");
  gtk_widget_set_hexpand(l->search, TRUE);
  if (folder) {
    GtkWidget *here = gtk_toggle_button_new_with_label("This Folder"), *all = gtk_toggle_button_new_with_label("All");
    gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(all), GTK_TOGGLE_BUTTON(here));
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(here), TRUE);
    gtk_widget_add_css_class(here, "plain");
    gtk_widget_add_css_class(all, "plain");
    gtk_widget_set_margin_end(all, 6);
    g_signal_connect(here, "toggled", G_CALLBACK(on_folder), l);
    gtk_box_append(GTK_BOX(bar), here);
    gtk_box_append(GTK_BOX(bar), all);
  }
  gtk_box_append(GTK_BOX(bar), l->search);

  l->store = g_list_store_new(ULECTERN_TYPE_PAST);
  l->filter = GTK_FILTER(gtk_custom_filter_new(is_shown, l, NULL));
  l->shown = G_LIST_MODEL(gtk_filter_list_model_new(G_LIST_MODEL(g_object_ref(l->store)), l->filter));
  g_signal_connect(factory, "setup", G_CALLBACK(on_setup), NULL);
  g_signal_connect(factory, "bind", G_CALLBACK(on_bind), l);
  GtkWidget *view = gtk_list_view_new(GTK_SELECTION_MODEL(gtk_no_selection_new(l->shown)), factory);
  gtk_list_view_set_single_click_activate(GTK_LIST_VIEW(view), TRUE);
  g_signal_connect(view, "activate", G_CALLBACK(on_activate), l);
  gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), view);
  gtk_widget_set_vexpand(scrolled, TRUE);
  l->empty = gtk_label_new(NULL);
  gtk_widget_add_css_class(l->empty, "u-lectern-empty");
  gtk_widget_set_can_target(l->empty, FALSE);
  gtk_overlay_set_child(GTK_OVERLAY(over), scrolled);
  gtk_overlay_add_overlay(GTK_OVERLAY(over), l->empty);
  g_signal_connect_swapped(l->search, "changed", G_CALLBACK(refilter), l);

  g_signal_connect_after(box, "map", G_CALLBACK(on_map), l); /* typing searches at once */
  gtk_box_append(GTK_BOX(box), bar);
  gtk_box_append(GTK_BOX(box), over);
  return box;
}
