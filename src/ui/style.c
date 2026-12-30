/* See style.h. */
#include "ui/style.h"

#include "identity.h"
#include "preview/preview.h"
#include "ui/palette.h"

#ifdef G_OS_WIN32
#include "platform/win32-gpu.h"
#include "platform/win32-snap.h"
#endif

#include <glib/gstdio.h>
#include <pango/pangocairo.h>
#include <string.h>
#include <unistd.h>

#define FONT_RESOURCE ULECTERN_RESOURCES "/InterVariable.ttf"

static const char *const css =
    "window.background { background: var(--ul-frame); color: var(--ul-fg); font-family: 'Inter Variable', sans-serif;"
    "  font-size: 10.5pt; }"
    "paned > separator { min-width: 1px; min-height: 1px; background: var(--ul-border); border: none; box-shadow: none; }"
    ".u-lectern-panel { background: var(--ul-panel); }"
    ".u-lectern-terminal { padding: 6px 0 6px 10px; background: var(--ul-panel); }"

    /* The title bar: thin, the theme's own heights and paddings go. */
    "headerbar { min-height: 30px; padding: 0 4px 0 10px; background: var(--ul-frame); box-shadow: none; border: none;"
    "  border-bottom: 1px solid var(--ul-border); }"
    "headerbar * { min-height: 0; margin-top: 0; margin-bottom: 0; padding-top: 0; padding-bottom: 0; }"
    "headerbar .project { color: var(--ul-fg-strong); }"
    "headerbar .where { color: var(--ul-fg-dim); }"
    "headerbar button { min-height: 22px; min-width: 24px; padding: 0 5px; margin: 4px 1px; border-radius: 4px;"
    "  background: none; box-shadow: none; border: none; color: var(--ul-fg); -gtk-icon-size: 16px; }"
    "headerbar button:hover { background: color-mix(in srgb, var(--ul-fg) 8%, transparent); }"
    "headerbar button:active, headerbar button:checked { background: color-mix(in srgb, var(--ul-fg) 14%, transparent);"
    "  color: var(--ul-fg-strong); }"
    "headerbar .new-mark { min-width: 6px; min-height: 6px; border-radius: 3px; background: var(--ul-accent);"
    "  margin: 5px 3px; }"
    "windowcontrols { border-spacing: 2px; margin-left: 8px; }"
    "windowcontrols > button { min-width: 36px; min-height: 22px; padding: 0; margin: 4px 0; border-radius: 4px; }"
    "windowcontrols > button > image, windowcontrols > button:hover > image, windowcontrols > button:active > image {"
    "  background: none; box-shadow: none; padding: 0; margin: 0; min-width: 16px; min-height: 16px;"
    "  -gtk-icon-size: 14px; }"
    "windowcontrols > button.close:hover { background: #c42b1c; color: #ffffff; }"

    /* The bar shown when Claude Code ended or could not start. */
    ".u-lectern-bar { background: var(--ul-raised); border-top: 1px solid var(--ul-border); padding: 6px 10px; }"
    ".u-lectern-empty { color: var(--ul-fg-dim); }"

    "window.csd.u-lectern-dialog { box-shadow: 0 0 0 1px color-mix(in srgb, var(--ul-fg) 24%, var(--ul-panel)),"
    "  0 4px 18px 4px rgba(0, 0, 0, .5); }"
    ".u-lectern-dialog { background: var(--ul-panel); }"

    "button, entry, spinbutton { border-radius: 4px; }"
    "button.plain { background: none; box-shadow: none; border: none; padding: 3px 9px; min-height: 0; font-weight: normal;"
    "  color: var(--ul-fg-dim); }"
    "button.plain:hover { color: var(--ul-fg); background: color-mix(in srgb, var(--ul-fg) 6%, transparent); }"
    "button.plain:checked { color: var(--ul-fg-strong); background: color-mix(in srgb, var(--ul-fg) 12%, transparent); }"
    "entry { background: var(--ul-input); border: 1px solid var(--ul-border); box-shadow: none; outline: none;"
    "  min-height: 26px; color: var(--ul-fg); }"
    "entry:focus-within { border-color: var(--ul-accent); }"
    "tooltip, tooltip.background { border-radius: 4px; background: var(--ul-raised); color: var(--ul-fg);"
    "  border: 1px solid var(--ul-border-strong); }"
    "popover > contents, popover > arrow { background: var(--ul-raised); border-color: var(--ul-border-strong); }"
    "popover > contents { border-radius: 6px; padding: 5px; }"
    "dropdown > popover listview, popover list { background: none; }"
    "popover list > row { border-radius: 4px; padding: 4px 8px; min-height: 0; }"
    "popover list > row:hover { background: var(--ul-hover); }"
    "popover list > row:selected { background: none; color: inherit; }"
    "button:focus-visible, row:focus-visible, entry:focus-visible { outline-color: var(--ul-accent); }"
    "switch:checked { background: var(--ul-accent); }"
    ".error { color: var(--ul-error); }"

    ".u-lectern-settings stacksidebar { background: var(--ul-frame); border-right: 1px solid var(--ul-border); }"
    ".u-lectern-settings stacksidebar list { background: none; padding: 8px 6px; }"
    ".u-lectern-settings stacksidebar row { padding: 6px 12px; min-height: 0; border-radius: 4px; }"
    ".u-lectern-settings stacksidebar row:hover { background: var(--ul-hover); }"
    ".u-lectern-settings stacksidebar row:selected { background: var(--ul-selection); color: var(--ul-fg-strong); }"
    ".u-lectern-settings .section { font-size: larger; font-weight: bold; color: var(--ul-fg-bright);"
    "  margin: 18px 0 4px; }"
    ".u-lectern-settings .name { color: var(--ul-fg); }"
    ".u-lectern-settings .note { color: var(--ul-fg-dim); font-size: smaller; }"

    ".u-lectern-start list { background: none; padding: 8px; }"
    ".u-lectern-start row { padding: 6px 10px; border-radius: 4px; }"
    ".u-lectern-start row:hover { background: var(--ul-hover); }"
    ".u-lectern-start .name { color: var(--ul-fg-strong); }"
    ".u-lectern-start .where { color: var(--ul-fg-dim); font-size: smaller; }"
    ".u-lectern-start .pages { padding: 10px 12px 2px; }"
    ".u-lectern-start .u-lectern-conversations { padding: 8px 12px 0; }"
    ".u-lectern-conversations listview { background: none; }"
    ".u-lectern-conversations row { padding: 5px 10px; border-radius: 4px; }"
    ".u-lectern-conversations row:hover { background: var(--ul-hover); }"
    ".u-lectern-conversations .name { color: var(--ul-fg-strong); }"
    ".u-lectern-conversations .where { color: var(--ul-fg-dim); font-size: smaller; }"
    ".u-lectern-start .open { margin: 10px 12px; }"

    ".u-lectern-access .summary { font-size: larger; font-weight: bold; color: var(--ul-fg-bright); }"
    ".u-lectern-access .note { color: var(--ul-fg-dim); font-size: smaller; }"
    ".u-lectern-access columnview, .u-lectern-access columnview > listview { background: var(--ul-panel); }"
    ".u-lectern-access columnview > header { background: var(--ul-panel); border-bottom: 1px solid var(--ul-border); }"
    ".u-lectern-access columnview > header > button { color: var(--ul-fg-dim); font-size: smaller; font-weight: normal;"
    "  padding: 4px 8px; background: none; border: none; box-shadow: none; }"
    ".u-lectern-access columnview row { min-height: 0; border: none; }"
    ".u-lectern-access columnview row > cell { padding: 4px 8px; border: none; }"
    ".u-lectern-access columnview row > cell:first-child, .u-lectern-access columnview > header > button:first-child {"
    "  padding-left: 12px; }"
    ".u-lectern-access columnview row:hover { background: var(--ul-hover); }"
    ".u-lectern-access columnview row:selected { background: var(--ul-selection); color: var(--ul-fg-strong); }"
    ".u-lectern-access .time, .u-lectern-access .size { font-feature-settings: 'tnum'; color: var(--ul-fg-dim); }"
    ".u-lectern-access .what { font-family: monospace; }"
    ".u-lectern-access .flags { color: var(--ul-warning); }"
    ".u-lectern-access .detail, .u-lectern-access .detail text { background: var(--ul-frame); color: var(--ul-fg);"
    "  font-family: monospace; }"
    ".u-lectern-access .detail { padding: 8px 12px; border-top: 1px solid var(--ul-border); }"
    ".u-lectern-access .foot { border-top: 1px solid var(--ul-border); padding: 7px 12px; }";

/* Pango adds fonts from files only: the built-in one is written to the cache folder once. */
static void add_font(void)
{
  GBytes *bytes = g_resources_lookup_data(FONT_RESOURCE, G_RESOURCE_LOOKUP_FLAGS_NONE, NULL);
  char *path = g_build_filename(g_get_user_cache_dir(), ULECTERN_NAME, "InterVariable.ttf", NULL);
  char *dir = g_path_get_dirname(path);
  GStatBuf st;

  if (bytes && (g_stat(path, &st) != 0 || (gsize)st.st_size != g_bytes_get_size(bytes))) {
    g_mkdir_with_parents(dir, 0700);
    g_file_set_contents(path, g_bytes_get_data(bytes, NULL), (gssize)g_bytes_get_size(bytes), NULL);
  }
  if (bytes)
    pango_font_map_add_font_file(pango_cairo_font_map_get_default(), path, NULL);
  g_clear_pointer(&bytes, g_bytes_unref);
  g_free(dir);
  g_free(path);
}

/* The settings' interface and answers fonts, over the CSS above. */
void style_set_fonts(App *app)
{
  static GtkCssProvider *provider;
  GString *text = g_string_new(NULL);
  char *system = NULL;
  const char *fonts[] = { app->settings.interface_font, app->settings.answers_font };
  static const char *const where[] = { "window.background", ".u-lectern-preview" };

  if (!provider) {
    provider = gtk_css_provider_new();
    gtk_style_context_add_provider_for_display(gdk_display_get_default(), GTK_STYLE_PROVIDER(provider),
                                               GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
  }
  g_object_get(gtk_settings_get_default(), "gtk-font-name", &system, NULL);
  for (gsize i = 0; i < G_N_ELEMENTS(fonts); i++) {
    const char *name = g_strcmp0(fonts[i], SYSTEM_FONT) == 0 ? system : fonts[i];
    PangoFontDescription *font = name ? pango_font_description_from_string(name) : NULL;
    const char *families = font ? pango_font_description_get_family(font) : NULL;
    if (families) {
      char *first = g_strndup(families, strcspn(families, ",")), *safe = g_strdelimit(first, "\"\\\n", ' ');
      char size[G_ASCII_DTOSTR_BUF_SIZE];
      g_ascii_formatd(size, sizeof size, "%.2f", (double)pango_font_description_get_size(font) / PANGO_SCALE);
      g_string_append_printf(text, "%s { font-family: \"%s\", 'Inter Variable', sans-serif; font-weight: %d;", where[i],
                             safe, (int)pango_font_description_get_weight(font));
      if (pango_font_description_get_style(font) != PANGO_STYLE_NORMAL)
        g_string_append(text, " font-style: italic;");
      if (pango_font_description_get_size(font) > 0)
        g_string_append_printf(text, " font-size: %s%s;", size,
                               pango_font_description_get_size_is_absolute(font) ? "px" : "pt");
      g_string_append(text, " }");
      g_free(first);
    }
    g_clear_pointer(&font, pango_font_description_free);
  }
  gtk_css_provider_load_from_string(provider, text->str);
  g_string_free(text, TRUE);
  g_free(system);
}

void style_init(App *app)
{
  static gboolean done;

  if (done) /* the start window did it */
    return;
  done = TRUE;
  gtk_icon_theme_add_resource_path(gtk_icon_theme_get_for_display(gdk_display_get_default()),
                                   ULECTERN_RESOURCES "/icons");
  add_font();
  palette_init(app->settings.color_theme);
  palette_add_css(css);
  style_set_fonts(app);
#ifdef G_OS_WIN32
  win32_gpu_look(gdk_display_get_default());
  win32_snap_init();
#endif
}

void style_set_theme(App *app, const char *id)
{
  g_set_str(&app->settings.color_theme, id);
  if (g_strcmp0(palette_id(), id) != 0)
    palette_init(id);
}
