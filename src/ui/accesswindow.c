/* See accesswindow.h. */
#include "ui/accesswindow.h"

#include <openssl/crypto.h>
#include <string.h>

/* A row: an entry of the running session's log, or of a saved one. */
#define ULECTERN_TYPE_ROW (ulectern_row_get_type())
G_DECLARE_FINAL_TYPE(UlecternRow, ulectern_row, ULECTERN, ROW, GObject)

struct _UlecternRow {
  GObject parent;
  const Access *entry;
};

G_DEFINE_FINAL_TYPE(UlecternRow, ulectern_row, G_TYPE_OBJECT)

static void ulectern_row_class_init(UlecternRowClass *klass G_GNUC_UNUSED)
{
}

static void ulectern_row_init(UlecternRow *self G_GNUC_UNUSED)
{
}

typedef enum { SHOW_IMPORTANT, SHOW_ALL, SHOW_COMMANDS, SHOW_FILES, SHOW_NETWORK, SHOW_COUNT } Show;

struct AccessWindow {
  App *app;
  AccessLog *log;
  Store *store;
  Agent agent;
  GtkWidget *window, *summary, *search, *detail, *foot, *save, *back, *list, *empty;
  GListStore *rows;
  GtkFilter *filter;
  GtkSingleSelection *selection;
  Show show;
  GPtrArray *saved;  /* a saved session's entries shown instead, or NULL */
  char *saved_title; /* its name */
  char *saved_state; /* whether it is intact */
};

static UlecternRow *row_new(const Access *entry)
{
  UlecternRow *row = g_object_new(ULECTERN_TYPE_ROW, NULL);

  row->entry = entry;
  return row;
}

/* Text ------------------------------------------------------------------------------------------- */

static const char *first_line(const char *text, char *buffer, gsize size)
{
  gsize n = strcspn(text, "\n");

  g_strlcpy(buffer, text, MIN(size, n + 1));
  char *end;
  g_utf8_validate(buffer, -1, (const char **)&end); /* not cut inside a character */
  *end = '\0';
  return buffer;
}

static char *size_text(gsize size)
{
  return size ? g_format_size_full(size, G_FORMAT_SIZE_IEC_UNITS) : g_strdup("–");
}

static char *time_text(gint64 time, const char *format)
{
  GDateTime *utc = g_date_time_new_from_unix_utc(time / G_USEC_PER_SEC), *local = g_date_time_to_local(utc);
  char *text = g_date_time_format(local, format);

  g_date_time_unref(local);
  g_date_time_unref(utc);
  return text;
}

static const GPtrArray *entries_of(AccessWindow *w)
{
  return w->saved ? w->saved : access_log_entries(w->log);
}

static void update_texts(AccessWindow *w)
{
  const GPtrArray *entries = entries_of(w);
  guint important = 0;
  gsize sent = 0;

  for (guint i = 0; i < entries->len; i++) {
    const Access *entry = g_ptr_array_index(entries, i);
    important += entry->flags != 0;
    sent += entry->size; /* what was only seen running has none */
  }
  char *size = size_text(sent), *text;
  text = g_strdup_printf("%u important · %u routine · %s sent to %s", important, entries->len - important,
                         sent ? size : "nothing", w->saved ? "the model" : agent_name(w->agent));
  gtk_label_set_text(GTK_LABEL(w->summary), text);
  g_free(text);
  g_free(size);

  gboolean key = store_has_key();
  gtk_widget_set_visible(w->save, !key && !w->saved);
  gtk_widget_set_visible(w->back, w->saved != NULL);
  if (w->saved)
    text = g_strdup_printf("%s. %s", w->saved_title, w->saved_state);
  else
    text = g_strdup_printf(
        "%s%s",
        store_problem(w->store) ? "This session is not being saved: "
        : key                   ? "Saved encrypted; only your passphrase opens it."
                                : "Kept only while this window is open.",
        store_problem(w->store)
            ? store_problem(w->store)
            : " Programs and connections are looked at four times a second: a very short one can be missed.");
  gtk_label_set_text(GTK_LABEL(w->foot), text);
  g_free(text);
  gboolean shown = g_list_model_get_n_items(G_LIST_MODEL(w->selection)) > 0;
  gtk_widget_set_visible(w->empty, !shown);
  gtk_label_set_text(GTK_LABEL(w->empty), w->show == SHOW_IMPORTANT && entries->len
                                              ? "Nothing important so far. Everything is under All."
                                              : "Nothing here yet.");
}

static void show_detail(AccessWindow *w)
{
  UlecternRow *row = gtk_single_selection_get_selected_item(w->selection);
  GtkTextBuffer *buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(w->detail));
  GString *text = g_string_new(NULL);

  if (row) {
    const Access *entry = row->entry;
    char *when = time_text(entry->time, "%Y-%m-%d %H:%M:%S"), *flags = rules_describe(entry->flags);
    char *size = size_text(entry->size);
    g_string_append_printf(text, "%s\n\n", entry->detail);
    g_string_append_printf(text, "When      %s\n", when);
    g_string_append_printf(text, "Allowed   %s%s%s%s\n", *entry->decision ? entry->decision : "–",
                           *entry->mode ? " (mode: " : "", entry->mode, *entry->mode ? ")" : "");
    if (*entry->folder)
      g_string_append_printf(text, "Folder    %s\n", entry->folder);
    if (*entry->agent)
      g_string_append_printf(text, "Subagent  %s\n", entry->agent);
    if (entry->duration >= 0)
      g_string_append_printf(text, "Took      %.1f s\n", (double)entry->duration / 1000);
    if (*flags)
      g_string_append_printf(text, "Marked    %s\n", flags);
    if (entry->kind == ACCESS_TOOL)
      g_string_append_printf(text, "Received  %s%s\n\n%s", size,
                             entry->size > RECEIVED_KEPT ? " (its first 64 KiB kept)" : "", entry->received);
    g_free(size);
    g_free(flags);
    g_free(when);
  }
  gtk_text_buffer_set_text(buffer, text->str, (int)text->len);
  g_string_free(text, TRUE);
}

/* The list --------------------------------------------------------------------------------------- */

static gboolean is_shown(gpointer item, gpointer data)
{
  static const char *const files[] = { "Read", "Write", "Edit", "MultiEdit", "NotebookEdit", "Glob", "Grep", NULL };
  AccessWindow *w = data;
  const Access *entry = ULECTERN_ROW(item)->entry;
  const char *search = gtk_editable_get_text(GTK_EDITABLE(w->search));

  switch (w->show) {
    case SHOW_IMPORTANT:
      if (!entry->flags)
        return FALSE;
      break;
    case SHOW_COMMANDS:
      if (entry->kind != ACCESS_PROCESS && strcmp(entry->tool, "Bash") != 0 &&
          strcmp(entry->tool, "Skill command") != 0)
        return FALSE;
      break;
    case SHOW_FILES:
      if (!g_strv_contains(files, entry->tool))
        return FALSE;
      break;
    case SHOW_NETWORK:
      if (!(entry->flags & FLAG_NETWORK) && entry->kind != ACCESS_CONNECTION)
        return FALSE;
      break;
    default: break;
  }
  return !*search || g_str_match_string(search, entry->detail, FALSE) || strstr(entry->detail, search) ||
         g_ascii_strcasecmp(search, entry->tool) == 0;
}

static void refilter(AccessWindow *w)
{
  gtk_filter_changed(w->filter, GTK_FILTER_CHANGE_DIFFERENT);
  update_texts(w);
}

static void fill(AccessWindow *w)
{
  const GPtrArray *entries = entries_of(w);

  g_list_store_remove_all(w->rows);
  for (guint i = entries->len; i-- > 0;) {
    UlecternRow *row = row_new(g_ptr_array_index(entries, i));
    g_list_store_append(w->rows, row);
    g_object_unref(row);
  }
  refilter(w);
  show_detail(w);
}

typedef enum { COLUMN_TIME, COLUMN_TOOL, COLUMN_WHAT, COLUMN_ACCESS, COLUMN_MARK, COLUMN_SIZE } Column;

static void on_setup(GtkSignalListItemFactory *factory G_GNUC_UNUSED, GtkListItem *item, gpointer column)
{
  static const char *const classes[] = { "time", "tool", "what", "decision", "flags", "size" };
  GtkWidget *label = gtk_label_new(NULL);

  gtk_label_set_xalign(GTK_LABEL(label), GPOINTER_TO_INT(column) == COLUMN_SIZE ? 1 : 0);
  gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_END);
  gtk_label_set_single_line_mode(GTK_LABEL(label), TRUE);
  gtk_widget_add_css_class(label, classes[GPOINTER_TO_INT(column)]);
  gtk_list_item_set_child(item, label);
}

static void on_bind(GtkSignalListItemFactory *factory G_GNUC_UNUSED, GtkListItem *item, gpointer column)
{
  GtkLabel *label = GTK_LABEL(gtk_list_item_get_child(item));
  const Access *entry = ULECTERN_ROW(gtk_list_item_get_item(item))->entry;
  char buffer[400], *text = NULL;

  switch ((Column)GPOINTER_TO_INT(column)) {
    case COLUMN_TIME: text = time_text(entry->time, "%H:%M:%S"); break;
    case COLUMN_TOOL: text = g_strdup(entry->tool); break;
    case COLUMN_WHAT: text = g_strdup(first_line(entry->detail, buffer, sizeof buffer)); break;
    case COLUMN_ACCESS: text = g_strdup(entry->decision); break;
    case COLUMN_MARK: text = rules_describe(entry->flags); break;
    case COLUMN_SIZE: text = size_text(entry->size); break;
  }
  gtk_label_set_text(label, text);
  g_free(text);
}

static void add_column(AccessWindow *w, const char *title, Column column, int width, gboolean expand)
{
  GtkListItemFactory *factory = gtk_signal_list_item_factory_new();

  g_signal_connect(factory, "setup", G_CALLBACK(on_setup), GINT_TO_POINTER(column));
  g_signal_connect(factory, "bind", G_CALLBACK(on_bind), GINT_TO_POINTER(column));
  GtkColumnViewColumn *view = gtk_column_view_column_new(title, factory);
  if (width > 0)
    gtk_column_view_column_set_fixed_width(view, width);
  gtk_column_view_column_set_expand(view, expand);
  gtk_column_view_column_set_resizable(view, TRUE);
  gtk_column_view_append_column(GTK_COLUMN_VIEW(w->list), view);
  g_object_unref(view);
}

/* The passphrase --------------------------------------------------------------------------------- */

typedef struct {
  AccessWindow *w;
  GtkWidget *dialog, *first, *second, *problem;
  char *path; /* the log to open; NULL: a new key */
} Ask;

static void ask_free(gpointer data)
{
  Ask *ask = data;

  g_free(ask->path);
  g_free(ask);
}

static void save_so_far(AccessWindow *w)
{
  const GPtrArray *entries = access_log_entries(w->log);

  for (guint i = 0; i < entries->len; i++)
    if (((const Access *)entries->pdata[i])->done)
      store_add(w->store, entries->pdata[i]);
}

static void show_saved(AccessWindow *w, const char *path, GPtrArray *entries, gboolean intact, const char *problem)
{
  char *name = g_path_get_basename(path);

  g_list_store_remove_all(w->rows);
  g_clear_pointer(&w->saved, g_ptr_array_unref);
  w->saved = entries;
  g_free(w->saved_title);
  w->saved_title = g_strdup_printf("Saved session %.*s", (int)strcspn(name, "."), name);
  g_free(w->saved_state);
  w->saved_state = !intact   ? g_strdup_printf("NOT INTACT: %s.", problem)
                   : problem ? g_strdup_printf("What is here is unchanged, but %s.", problem)
                             : g_strdup("Whole and unchanged since it was written.");
  g_free(name);
  fill(w);
}

static void on_ask_done(GtkWidget *widget G_GNUC_UNUSED, Ask *ask)
{
  const char *passphrase = gtk_editable_get_text(GTK_EDITABLE(ask->first));
  AccessWindow *w = ask->w;
  GError *error = NULL;

  if (ask->path) {
    VaultKeys keys;
    gboolean intact = FALSE;
    char *problem = NULL;
    GPtrArray *entries =
        store_unlock(passphrase, &keys, &error) ? store_open(ask->path, &keys, &intact, &problem, &error) : NULL;
    OPENSSL_cleanse(&keys, sizeof keys);
    if (entries) {
      show_saved(w, ask->path, entries, intact, problem);
      gtk_window_destroy(GTK_WINDOW(ask->dialog));
      g_free(problem);
      return;
    }
  } else if (g_utf8_strlen(passphrase, -1) < 10) {
    g_set_error_literal(&error, G_IO_ERROR, G_IO_ERROR_FAILED, "At least 10 characters");
  } else if (strcmp(passphrase, gtk_editable_get_text(GTK_EDITABLE(ask->second))) != 0) {
    g_set_error_literal(&error, G_IO_ERROR, G_IO_ERROR_FAILED, "The two are not the same");
  } else if (store_make_key(passphrase, &error)) {
    save_so_far(w);
    update_texts(w);
    gtk_window_destroy(GTK_WINDOW(ask->dialog));
    return;
  }
  gtk_label_set_text(GTK_LABEL(ask->problem), error->message);
  gtk_widget_set_visible(ask->problem, TRUE);
  g_error_free(error);
}

/* Asks for the passphrase: of the log at path, or a new one (NULL). */
static void ask_passphrase(AccessWindow *w, const char *path)
{
  Ask *ask = g_new0(Ask, 1);
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
  GtkWidget *note =
      gtk_label_new(path ? "The passphrase of your saved sessions"
                         : "Sessions are saved encrypted from now on, and only this passphrase opens them. "
                           "It cannot be recovered. Do not give it to an AI.");
  GtkWidget *done = gtk_button_new_with_label(path ? "Open" : "Save Sessions");

  ask->w = w;
  ask->path = g_strdup(path);
  ask->dialog = gtk_window_new();
  gtk_window_set_title(GTK_WINDOW(ask->dialog), path ? "Open a Saved Session" : "Save Encrypted");
  gtk_window_set_transient_for(GTK_WINDOW(ask->dialog), GTK_WINDOW(w->window));
  gtk_window_set_modal(GTK_WINDOW(ask->dialog), TRUE);
  gtk_window_set_resizable(GTK_WINDOW(ask->dialog), FALSE);
  gtk_widget_add_css_class(ask->dialog, "u-lectern-dialog");
  g_object_set_data_full(G_OBJECT(ask->dialog), "ask", ask, ask_free);
  gtk_label_set_wrap(GTK_LABEL(note), TRUE);
  gtk_label_set_max_width_chars(GTK_LABEL(note), 46);
  gtk_label_set_xalign(GTK_LABEL(note), 0);
  ask->first = gtk_password_entry_new();
  ask->second = gtk_password_entry_new();
  gtk_password_entry_set_show_peek_icon(GTK_PASSWORD_ENTRY(ask->first), TRUE);
  g_object_set(ask->first, "placeholder-text", "Passphrase", NULL);
  g_object_set(ask->second, "placeholder-text", "The same again", NULL);
  gtk_widget_set_visible(ask->second, !path);
  ask->problem = gtk_label_new(NULL);
  gtk_widget_add_css_class(ask->problem, "error");
  gtk_label_set_xalign(GTK_LABEL(ask->problem), 0);
  gtk_widget_set_visible(ask->problem, FALSE);
  gtk_widget_set_halign(done, GTK_ALIGN_END);
  g_signal_connect(done, "clicked", G_CALLBACK(on_ask_done), ask);
  g_signal_connect(path ? ask->first : ask->second, "activate", G_CALLBACK(on_ask_done), ask);
  gtk_widget_set_margin_top(box, 14);
  gtk_widget_set_margin_bottom(box, 14);
  gtk_widget_set_margin_start(box, 16);
  gtk_widget_set_margin_end(box, 16);
  gtk_box_append(GTK_BOX(box), note);
  gtk_box_append(GTK_BOX(box), ask->first);
  gtk_box_append(GTK_BOX(box), ask->second);
  gtk_box_append(GTK_BOX(box), ask->problem);
  gtk_box_append(GTK_BOX(box), done);
  gtk_window_set_child(GTK_WINDOW(ask->dialog), box);
  gtk_window_present(GTK_WINDOW(ask->dialog));
}

static void on_save(GtkButton *button G_GNUC_UNUSED, AccessWindow *w)
{
  ask_passphrase(w, NULL);
}

static void on_back(GtkButton *button G_GNUC_UNUSED, AccessWindow *w)
{
  g_list_store_remove_all(w->rows);
  g_clear_pointer(&w->saved, g_ptr_array_unref);
  fill(w);
}

static void on_pick_saved(GtkListBox *box, GtkListBoxRow *row, AccessWindow *w)
{
  char *path = g_strdup(g_object_get_data(G_OBJECT(row), "path"));

  gtk_popover_popdown(GTK_POPOVER(gtk_widget_get_ancestor(GTK_WIDGET(box), GTK_TYPE_POPOVER)));
  if (path)
    ask_passphrase(w, path);
  g_free(path);
}

/* The saved sessions, listed each time the button is pressed. */
static void on_saved_menu(GtkMenuButton *button, gpointer w)
{
  GtkWidget *popover = gtk_popover_new(), *box = gtk_list_box_new(), *scrolled = gtk_scrolled_window_new();
  GPtrArray *paths = store_list();

  gtk_list_box_set_selection_mode(GTK_LIST_BOX(box), GTK_SELECTION_NONE);
  for (guint i = 0; i < paths->len && i < 200; i++) {
    const char *path = g_ptr_array_index(paths, i);
    GFile *file = g_file_new_for_path(path);
    GFileInfo *info = g_file_query_info(file, "time::modified,standard::size", G_FILE_QUERY_INFO_NONE, NULL, NULL);
    char *name = g_path_get_basename(path), *when = NULL, *text;
    if (info) {
      when = time_text((gint64)g_file_info_get_attribute_uint64(info, "time::modified") * G_USEC_PER_SEC,
                       "%Y-%m-%d %H:%M");
      g_object_unref(info);
    }
    text = g_strdup_printf("%s   %.8s", when ? when : "", name);
    GtkWidget *label = gtk_label_new(text), *row = gtk_list_box_row_new();
    gtk_label_set_xalign(GTK_LABEL(label), 0);
    gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), label);
    g_object_set_data_full(G_OBJECT(row), "path", g_strdup(path), g_free);
    gtk_list_box_append(GTK_LIST_BOX(box), row);
    g_free(text);
    g_free(when);
    g_free(name);
    g_object_unref(file);
  }
  if (!paths->len)
    gtk_list_box_set_placeholder(GTK_LIST_BOX(box), gtk_label_new("No saved sessions"));
  g_ptr_array_unref(paths);
  g_signal_connect(box, "row-activated", G_CALLBACK(on_pick_saved), w);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), box);
  gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scrolled), TRUE);
  gtk_scrolled_window_set_propagate_natural_width(GTK_SCROLLED_WINDOW(scrolled), TRUE);
  gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scrolled), 320);
  gtk_popover_set_child(GTK_POPOVER(popover), scrolled);
  gtk_menu_button_set_popover(button, popover);
}

/* The window ------------------------------------------------------------------------------------- */

static void on_show(GtkToggleButton *button, AccessWindow *w)
{
  if (gtk_toggle_button_get_active(button)) {
    w->show = (Show)GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "show"));
    refilter(w);
  }
}

static gboolean on_key(GtkEventControllerKey *keys G_GNUC_UNUSED, guint key, guint code G_GNUC_UNUSED,
                       GdkModifierType state G_GNUC_UNUSED, AccessWindow *w)
{
  if (key != GDK_KEY_Escape)
    return FALSE;
  gtk_window_close(GTK_WINDOW(w->window));
  return TRUE;
}

static GtkWidget *make_top(AccessWindow *w)
{
  static const char *const names[SHOW_COUNT] = { "Important", "All", "Commands", "Files", "Network" };
  GtkWidget *top = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8), *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
  GtkWidget *saved = gtk_menu_button_new(), *space = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0), *first = NULL;

  w->summary = gtk_label_new(NULL);
  gtk_widget_add_css_class(w->summary, "summary");
  gtk_label_set_xalign(GTK_LABEL(w->summary), 0);
  for (int i = 0; i < SHOW_COUNT; i++) {
    GtkWidget *button = gtk_toggle_button_new_with_label(names[i]);
    gtk_widget_add_css_class(button, "plain");
    g_object_set_data(G_OBJECT(button), "show", GINT_TO_POINTER(i));
    if (first)
      gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(button), GTK_TOGGLE_BUTTON(first));
    else
      first = button;
    gtk_box_append(GTK_BOX(bar), button);
  }
  gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(first), TRUE);
  for (GtkWidget *button = first; button; button = gtk_widget_get_next_sibling(button))
    g_signal_connect(button, "toggled", G_CALLBACK(on_show), w);
  gtk_widget_set_hexpand(space, TRUE);
  gtk_box_append(GTK_BOX(bar), space);
  gtk_menu_button_set_label(GTK_MENU_BUTTON(saved), "Saved sessions");
  gtk_menu_button_set_has_frame(GTK_MENU_BUTTON(saved), FALSE);
  gtk_menu_button_set_create_popup_func(GTK_MENU_BUTTON(saved), on_saved_menu, w, NULL);
  gtk_widget_set_margin_end(saved, 6);
  gtk_box_append(GTK_BOX(bar), saved);
  w->search = gtk_entry_new();
  gtk_entry_set_icon_from_icon_name(GTK_ENTRY(w->search), GTK_ENTRY_ICON_PRIMARY, "u-lectern-search-symbolic");
  gtk_entry_set_placeholder_text(GTK_ENTRY(w->search), "Search");
  gtk_editable_set_width_chars(GTK_EDITABLE(w->search), 22);
  g_signal_connect_swapped(w->search, "changed", G_CALLBACK(refilter), w);
  gtk_box_append(GTK_BOX(bar), w->search);
  gtk_widget_set_margin_top(top, 12);
  gtk_widget_set_margin_bottom(top, 6);
  gtk_widget_set_margin_start(top, 12);
  gtk_widget_set_margin_end(top, 12);
  gtk_box_append(GTK_BOX(top), w->summary);
  gtk_box_append(GTK_BOX(top), bar);
  return top;
}

static GtkWidget *make_foot(AccessWindow *w)
{
  GtkWidget *foot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);

  gtk_widget_add_css_class(foot, "foot");
  w->foot = gtk_label_new(NULL);
  gtk_widget_add_css_class(w->foot, "note");
  gtk_label_set_xalign(GTK_LABEL(w->foot), 0);
  gtk_label_set_wrap(GTK_LABEL(w->foot), TRUE);
  gtk_widget_set_hexpand(w->foot, TRUE);
  w->save = gtk_button_new_with_label("Save Encrypted…");
  g_signal_connect(w->save, "clicked", G_CALLBACK(on_save), w);
  w->back = gtk_button_new_with_label("Back to This Session");
  g_signal_connect(w->back, "clicked", G_CALLBACK(on_back), w);
  gtk_box_append(GTK_BOX(foot), w->foot);
  gtk_box_append(GTK_BOX(foot), w->save);
  gtk_box_append(GTK_BOX(foot), w->back);
  return foot;
}

AccessWindow *access_window_new(App *app, AccessLog *log, Store *store, Agent agent)
{
  AccessWindow *w = g_new0(AccessWindow, 1);
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *panes = gtk_paned_new(GTK_ORIENTATION_VERTICAL);
  GtkWidget *scrolled = gtk_scrolled_window_new(), *over = gtk_overlay_new(), *below = gtk_scrolled_window_new();
  GtkEventController *keys = gtk_event_controller_key_new();

  w->app = app;
  w->log = log;
  w->store = store;
  w->agent = agent;
  w->window = gtk_window_new();
  gtk_window_set_title(GTK_WINDOW(w->window), "Access");
  gtk_window_set_default_size(GTK_WINDOW(w->window), 940, 600);
  gtk_window_set_transient_for(GTK_WINDOW(w->window), app->window);
  gtk_window_set_hide_on_close(GTK_WINDOW(w->window), TRUE);
  gtk_widget_add_css_class(w->window, "u-lectern-dialog");
  gtk_widget_add_css_class(w->window, "u-lectern-access");

  GtkWidget *top = make_top(w);
  w->rows = g_list_store_new(ULECTERN_TYPE_ROW);
  w->filter = GTK_FILTER(gtk_custom_filter_new(is_shown, w, NULL));
  GtkFilterListModel *shown = gtk_filter_list_model_new(G_LIST_MODEL(g_object_ref(w->rows)), w->filter);
  w->selection = gtk_single_selection_new(G_LIST_MODEL(shown));
  gtk_single_selection_set_autoselect(w->selection, FALSE);
  gtk_single_selection_set_can_unselect(w->selection, TRUE);
  g_signal_connect_swapped(w->selection, "notify::selected-item", G_CALLBACK(show_detail), w);
  w->list = gtk_column_view_new(GTK_SELECTION_MODEL(w->selection));
  add_column(w, "Time", COLUMN_TIME, 90, FALSE);
  add_column(w, "Action", COLUMN_TOOL, 120, FALSE);
  add_column(w, "What", COLUMN_WHAT, 0, TRUE);
  add_column(w, "Allowed by", COLUMN_ACCESS, 165, FALSE);
  add_column(w, "Marked", COLUMN_MARK, 175, FALSE);
  add_column(w, "Received", COLUMN_SIZE, 90, FALSE);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), w->list);
  gtk_widget_set_vexpand(scrolled, TRUE);
  w->empty = gtk_label_new(NULL);
  gtk_widget_add_css_class(w->empty, "u-lectern-empty");
  gtk_widget_set_can_target(w->empty, FALSE);
  gtk_overlay_set_child(GTK_OVERLAY(over), scrolled);
  gtk_overlay_add_overlay(GTK_OVERLAY(over), w->empty);

  w->detail = gtk_text_view_new();
  gtk_text_view_set_editable(GTK_TEXT_VIEW(w->detail), FALSE);
  gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(w->detail), FALSE);
  gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(w->detail), GTK_WRAP_WORD_CHAR);
  gtk_widget_add_css_class(w->detail, "detail");
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(below), w->detail);

  gtk_paned_set_start_child(GTK_PANED(panes), over);
  gtk_paned_set_end_child(GTK_PANED(panes), below);
  gtk_paned_set_position(GTK_PANED(panes), 300);
  gtk_paned_set_shrink_start_child(GTK_PANED(panes), FALSE);
  gtk_box_append(GTK_BOX(box), top);
  gtk_box_append(GTK_BOX(box), panes);
  gtk_box_append(GTK_BOX(box), make_foot(w));
  gtk_window_set_child(GTK_WINDOW(w->window), box);
  g_signal_connect(keys, "key-pressed", G_CALLBACK(on_key), w);
  gtk_widget_add_controller(w->window, keys);
  return w;
}

void access_window_free(AccessWindow *w)
{
  gtk_window_destroy(GTK_WINDOW(w->window));
  g_object_unref(w->rows);
  g_clear_pointer(&w->saved, g_ptr_array_unref);
  g_free(w->saved_title);
  g_free(w->saved_state);
  g_free(w);
}

gboolean access_window_is_open(AccessWindow *w)
{
  return gtk_widget_get_visible(w->window);
}

void access_window_present(AccessWindow *w)
{
  if (!access_window_is_open(w))
    fill(w);
  gtk_window_present(GTK_WINDOW(w->window));
}

void access_window_set_up(AccessWindow *w)
{
  access_window_present(w);
  ask_passphrase(w, NULL);
}

void access_window_update(AccessWindow *w, const Access *entry)
{
  if (!entry && !w->saved) /* the rows' entries are gone, open or not */
    g_list_store_remove_all(w->rows);
  if (w->saved || !access_window_is_open(w))
    return;
  if (!entry) {
    fill(w);
    return;
  }
  for (guint i = 0; i < g_list_model_get_n_items(G_LIST_MODEL(w->rows)); i++) { /* a changed one is near the top */
    UlecternRow *row = g_list_model_get_item(G_LIST_MODEL(w->rows), i);
    gboolean same = row->entry == entry;
    if (same) {
      UlecternRow *again = row_new(entry);
      gboolean selected = gtk_single_selection_get_selected_item(w->selection) == row;
      g_list_store_splice(w->rows, i, 1, (gpointer *)&again, 1);
      for (guint k = 0; selected && k < g_list_model_get_n_items(G_LIST_MODEL(w->selection)); k++) {
        gpointer item = g_list_model_get_item(G_LIST_MODEL(w->selection), k);
        if (item == again)
          gtk_single_selection_set_selected(w->selection, k);
        g_object_unref(item);
      }
      g_object_unref(again);
    }
    g_object_unref(row);
    if (same) {
      update_texts(w);
      return;
    }
  }
  UlecternRow *row = row_new(entry);
  g_list_store_insert(w->rows, 0, row);
  g_object_unref(row);
  update_texts(w);
}
