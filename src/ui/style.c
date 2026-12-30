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
#include <unistd.h>

#define FONT_RESOURCE ULAUDE_RESOURCES "/InterVariable.ttf"

static const char *const css =
    "window.background { background: var(--ul-frame); color: var(--ul-fg); font-family: 'Inter Variable', sans-serif;"
    "  font-size: 10.5pt; }"
    "paned > separator { min-width: 1px; min-height: 1px; background: var(--ul-border); border: none; box-shadow: none; }"
    ".ulaude-panel { background: var(--ul-panel); }"
    ".ulaude-terminal { padding: 6px 0 6px 10px; background: var(--ul-panel); }"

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
    ".ulaude-bar { background: var(--ul-raised); border-top: 1px solid var(--ul-border); padding: 6px 10px; }"
    ".ulaude-empty { color: var(--ul-fg-dim); }"

    "window.csd.ulaude-dialog { box-shadow: 0 0 0 1px color-mix(in srgb, var(--ul-fg) 24%, var(--ul-panel)),"
    "  0 4px 18px 4px rgba(0, 0, 0, .5); }"
    ".ulaude-dialog { background: var(--ul-panel); }"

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

    ".ulaude-settings { padding: 8px 10px; }"
    ".ulaude-settings .name { color: var(--ul-fg); }"
    ".ulaude-settings .note { color: var(--ul-fg-dim); font-size: smaller; }"

    ".ulaude-start list { background: none; padding: 8px; }"
    ".ulaude-start row { padding: 6px 10px; border-radius: 4px; }"
    ".ulaude-start row:hover { background: var(--ul-hover); }"
    ".ulaude-start .name { color: var(--ul-fg-strong); }"
    ".ulaude-start .where { color: var(--ul-fg-dim); font-size: smaller; }"
    ".ulaude-start .pages { padding: 10px 12px 2px; }"
    ".ulaude-start .ulaude-conversations { padding: 8px 12px 0; }"
    ".ulaude-conversations listview { background: none; }"
    ".ulaude-conversations row { padding: 5px 10px; border-radius: 4px; }"
    ".ulaude-conversations row:hover { background: var(--ul-hover); }"
    ".ulaude-conversations .name { color: var(--ul-fg-strong); }"
    ".ulaude-conversations .where { color: var(--ul-fg-dim); font-size: smaller; }"
    ".ulaude-start .open { margin: 10px 12px; }"

    ".ulaude-access .summary { font-size: larger; font-weight: bold; color: var(--ul-fg-bright); }"
    ".ulaude-access .note { color: var(--ul-fg-dim); font-size: smaller; }"
    ".ulaude-access columnview, .ulaude-access columnview > listview { background: var(--ul-panel); }"
    ".ulaude-access columnview > header { background: var(--ul-panel); border-bottom: 1px solid var(--ul-border); }"
    ".ulaude-access columnview > header > button { color: var(--ul-fg-dim); font-size: smaller; font-weight: normal;"
    "  padding: 4px 8px; background: none; border: none; box-shadow: none; }"
    ".ulaude-access columnview row { min-height: 0; border: none; }"
    ".ulaude-access columnview row > cell { padding: 4px 8px; border: none; }"
    ".ulaude-access columnview row > cell:first-child, .ulaude-access columnview > header > button:first-child {"
    "  padding-left: 12px; }"
    ".ulaude-access columnview row:hover { background: var(--ul-hover); }"
    ".ulaude-access columnview row:selected { background: var(--ul-selection); color: var(--ul-fg-strong); }"
    ".ulaude-access .time, .ulaude-access .size { font-feature-settings: 'tnum'; color: var(--ul-fg-dim); }"
    ".ulaude-access .what { font-family: monospace; }"
    ".ulaude-access .flags { color: var(--ul-warning); }"
    ".ulaude-access .detail, .ulaude-access .detail text { background: var(--ul-frame); color: var(--ul-fg);"
    "  font-family: monospace; }"
    ".ulaude-access .detail { padding: 8px 12px; border-top: 1px solid var(--ul-border); }"
    ".ulaude-access .foot { border-top: 1px solid var(--ul-border); padding: 7px 12px; }";

/* Pango adds fonts from files only: the built-in one is written to the cache folder once. */
static void add_font(void)
{
  GBytes *bytes = g_resources_lookup_data(FONT_RESOURCE, G_RESOURCE_LOOKUP_FLAGS_NONE, NULL);
  char *path = g_build_filename(g_get_user_cache_dir(), ULAUDE_NAME, "InterVariable.ttf", NULL);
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

void style_init(App *app)
{
  static gboolean done;

  if (done) /* the start window did it */
    return;
  done = TRUE;
  gtk_icon_theme_add_resource_path(gtk_icon_theme_get_for_display(gdk_display_get_default()),
                                   ULAUDE_RESOURCES "/icons");
  add_font();
  palette_init(app->settings.color_theme);
  palette_add_css(css);
#ifdef G_OS_WIN32
  win32_gpu_look(gdk_display_get_default());
  win32_snap_init();
#endif
}

void style_set_theme(App *app, const char *id)
{
  g_set_str(&app->settings.color_theme, id);
  palette_init(id);
  preview_restyle_all();
}
