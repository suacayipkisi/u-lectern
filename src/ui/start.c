/* See start.h. */
#include "ui/start.h"

#include "ui/conversations.h"
#include "ui/settings.h"
#include "ui/settingswindow.h"
#include "ui/style.h"
#include "ui/window.h"

#include <string.h>

static void on_destroy(GtkWidget *widget G_GNUC_UNUSED, App *app)
{
  settings_free(app);
  g_free(app);
}

/* The program picked at the top right. */
static Agent chosen_agent(App *app)
{
  GtkDropDown *drop = g_object_get_data(G_OBJECT(app->window), "agent");

  return (Agent)gtk_drop_down_get_selected(drop);
}

/* The project's window first: the application ends with its last window. */
static void open_folder(App *app, Agent agent, const char *folder, const char *conversation)
{
  char *args[] = { (char *)(conversation ? "--resume" : NULL), (char *)conversation, NULL };

  window_new(gtk_window_get_application(app->window), agent, folder, args);
  gtk_window_destroy(app->window);
}

static void on_conversation(const PastConversation *c, gpointer app)
{
  open_folder(app, c->agent, c->folder, c->id);
}

static void on_row(GtkListBox *list G_GNUC_UNUSED, GtkListBoxRow *row, App *app)
{
  char *folder = g_strdup(g_object_get_data(G_OBJECT(row), "folder")); /* the row goes with the window */

  open_folder(app, chosen_agent(app), folder, NULL);
  g_free(folder);
}

static void on_chosen(GObject *dialog, GAsyncResult *result, gpointer data)
{
  GtkWindow *window = data;
  GFile *file = gtk_file_dialog_select_folder_finish(GTK_FILE_DIALOG(dialog), result, NULL);
  char *folder = file ? g_file_get_path(file) : NULL;

  if (folder && gtk_widget_get_visible(GTK_WIDGET(window)))
    open_folder(g_object_get_data(G_OBJECT(window), "app"), chosen_agent(g_object_get_data(G_OBJECT(window), "app")),
                folder, NULL);
  g_free(folder);
  g_clear_object(&file);
  g_object_unref(window);
}

static void on_choose(GtkButton *button G_GNUC_UNUSED, App *app)
{
  GtkFileDialog *dialog = gtk_file_dialog_new();

  gtk_file_dialog_set_title(dialog, "Open Folder");
  gtk_file_dialog_select_folder(dialog, app->window, NULL, on_chosen, g_object_ref(app->window));
  g_object_unref(dialog);
}

static void on_page(GtkToggleButton *button, GtkStack *stack)
{
  if (gtk_toggle_button_get_active(button))
    gtk_stack_set_visible_child_name(stack, gtk_button_get_label(GTK_BUTTON(button)));
}

static void on_settings(GtkButton *button G_GNUC_UNUSED, App *app)
{
  settings_window_show(app, &(SettingsFuncs){ 0 }, NULL);
}

static GtkWidget *make_row(const char *folder)
{
  GtkWidget *row = gtk_list_box_row_new(), *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 1);
  char *name = g_path_get_basename(folder), *where = settings_short_path(folder);
  GtkWidget *title = gtk_label_new(name), *path = gtk_label_new(where);

  gtk_widget_add_css_class(title, "name");
  gtk_widget_add_css_class(path, "where");
  gtk_label_set_xalign(GTK_LABEL(title), 0);
  gtk_label_set_xalign(GTK_LABEL(path), 0);
  gtk_label_set_ellipsize(GTK_LABEL(title), PANGO_ELLIPSIZE_END);
  gtk_label_set_ellipsize(GTK_LABEL(path), PANGO_ELLIPSIZE_MIDDLE);
  gtk_box_append(GTK_BOX(box), title);
  gtk_box_append(GTK_BOX(box), path);
  gtk_list_box_row_set_child(GTK_LIST_BOX_ROW(row), box);
  g_object_set_data_full(G_OBJECT(row), "folder", g_strdup(folder), g_free);
  g_free(where);
  g_free(name);
  return row;
}

void start_window_new(GtkApplication *application)
{
  App *app = g_new0(App, 1);
  GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0), *list = gtk_list_box_new();
  GtkWidget *scrolled = gtk_scrolled_window_new(), *choose = gtk_button_new_with_label("Open Folder…");
  char **recent = settings_recent();

  settings_load(app);
  style_init(app);
  app->window = GTK_WINDOW(gtk_application_window_new(application));
  gtk_window_set_title(app->window, "Open a Project");
  gtk_window_set_default_size(app->window, 520, 480);
  gtk_widget_add_css_class(GTK_WIDGET(app->window), "u-lectern-dialog");
  gtk_widget_add_css_class(GTK_WIDGET(app->window), "u-lectern-start");
  g_object_set_data(G_OBJECT(app->window), "app", app);
  g_signal_connect(app->window, "destroy", G_CALLBACK(on_destroy), app);

  gtk_list_box_set_selection_mode(GTK_LIST_BOX(list), GTK_SELECTION_NONE);
  GtkWidget *none = gtk_label_new("The projects you open are listed here.");
  gtk_widget_add_css_class(none, "u-lectern-empty");
  gtk_list_box_set_placeholder(GTK_LIST_BOX(list), none);
  for (int i = 0; recent[i]; i++)
    if (g_file_test(recent[i], G_FILE_TEST_IS_DIR))
      gtk_list_box_append(GTK_LIST_BOX(list), make_row(recent[i]));
  g_strfreev(recent);
  g_signal_connect(list, "row-activated", G_CALLBACK(on_row), app);
  gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), list);
  gtk_widget_set_vexpand(scrolled, TRUE);
  g_signal_connect(choose, "clicked", G_CALLBACK(on_choose), app);
  GtkWidget *foot = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8), *settings = gtk_button_new_with_label("Settings");
  g_signal_connect(settings, "clicked", G_CALLBACK(on_settings), app);
  gtk_widget_set_hexpand(choose, TRUE);
  gtk_widget_set_halign(choose, GTK_ALIGN_END);
  gtk_widget_add_css_class(foot, "open");
  gtk_box_append(GTK_BOX(foot), settings);
  gtk_box_append(GTK_BOX(foot), choose);
  GtkWidget *stack = gtk_stack_new(), *past = conversations_new(NULL, on_conversation, app);
  GtkWidget *bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 2);
  static const char *const names[] = { "Projects", "Conversations" };
  gtk_stack_add_named(GTK_STACK(stack), scrolled, names[0]);
  gtk_stack_add_named(GTK_STACK(stack), past, names[1]);
  for (int i = 0; i < 2; i++) {
    GtkWidget *button = gtk_toggle_button_new_with_label(names[i]);
    gtk_widget_add_css_class(button, "plain");
    if (i)
      gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(button), GTK_TOGGLE_BUTTON(gtk_widget_get_first_child(bar)));
    else
      gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(button), TRUE);
    g_signal_connect(button, "toggled", G_CALLBACK(on_page), stack);
    gtk_box_append(GTK_BOX(bar), button);
  }
  gtk_widget_add_css_class(bar, "pages");
  GtkWidget *agent =
      gtk_drop_down_new_from_strings((const char *const[]){ agent_title(AGENT_CLAUDE), agent_title(AGENT_AGY), NULL });
  gtk_drop_down_set_selected(GTK_DROP_DOWN(agent), (guint)app->settings.agent);
  gtk_widget_set_tooltip_text(agent, "What a project opens with");
  gtk_widget_set_hexpand(agent, TRUE);
  gtk_widget_set_halign(agent, GTK_ALIGN_END);
  g_object_set_data(G_OBJECT(app->window), "agent", agent);
  gtk_box_append(GTK_BOX(bar), agent);
  conversations_refresh(past, NULL);
  gtk_box_append(GTK_BOX(box), bar);
  gtk_box_append(GTK_BOX(box), stack);
  gtk_box_append(GTK_BOX(box), foot);
  gtk_window_set_child(app->window, box);
  gtk_window_present(app->window);
}
