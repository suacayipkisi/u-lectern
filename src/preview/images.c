/*
 * The preview's images (see state.h): local files only, decoded in the background and kept while the preview is
 * open; SVG drawn by GTK itself (4.22 or newer; before it gdk-pixbuf). Web addresses are never fetched. What is
 * not there yet shows its alt text, and the preview is shown again when it arrives.
 */
#include "preview/state.h"

#include "identity.h"
#include "ui/palette.h"

#include <glib/gstdio.h>
#include <string.h>

#define PENDING GINT_TO_POINTER(1) /* p->remote's values besides paintables */
#define FAILED GINT_TO_POINTER(2)
#define SVG_SCALE 2         /* an SVG is drawn at twice its size */
#define SVG_PIXELS 16000000 /* at most so many pixels drawn (64 MB): a huge SVG is not shown */

void preview_remote_free(gpointer data)
{
  if (data != PENDING && data != FAILED)
    g_object_unref(data);
}

/* A texture drawn SVG_SCALE times smaller than it is: an SVG's sharp texture at the SVG's size. */
#define ULECTERN_TYPE_SCALED (ulectern_scaled_get_type())
G_DECLARE_FINAL_TYPE(UlecternScaled, ulectern_scaled, ULECTERN, SCALED, GObject)

struct _UlecternScaled {
  GObject parent;
  GdkTexture *texture;
};

static void ulectern_scaled_snapshot(GdkPaintable *paintable, GdkSnapshot *snapshot, double width, double height)
{
  gdk_paintable_snapshot(GDK_PAINTABLE(ULECTERN_SCALED(paintable)->texture), snapshot, width, height);
}

static int ulectern_scaled_get_intrinsic_width(GdkPaintable *paintable)
{
  return gdk_texture_get_width(ULECTERN_SCALED(paintable)->texture) / SVG_SCALE;
}

static int ulectern_scaled_get_intrinsic_height(GdkPaintable *paintable)
{
  return gdk_texture_get_height(ULECTERN_SCALED(paintable)->texture) / SVG_SCALE;
}

static GdkPaintableFlags ulectern_scaled_get_flags(GdkPaintable *paintable G_GNUC_UNUSED)
{
  return GDK_PAINTABLE_STATIC_SIZE | GDK_PAINTABLE_STATIC_CONTENTS;
}

static void ulectern_scaled_paintable_init(GdkPaintableInterface *iface)
{
  iface->snapshot = ulectern_scaled_snapshot;
  iface->get_intrinsic_width = ulectern_scaled_get_intrinsic_width;
  iface->get_intrinsic_height = ulectern_scaled_get_intrinsic_height;
  iface->get_flags = ulectern_scaled_get_flags;
}

G_DEFINE_FINAL_TYPE_WITH_CODE(UlecternScaled, ulectern_scaled, G_TYPE_OBJECT,
                              G_IMPLEMENT_INTERFACE(GDK_TYPE_PAINTABLE, ulectern_scaled_paintable_init))

static void ulectern_scaled_finalize(GObject *object)
{
  g_object_unref(ULECTERN_SCALED(object)->texture);
  G_OBJECT_CLASS(ulectern_scaled_parent_class)->finalize(object);
}

static void ulectern_scaled_class_init(UlecternScaledClass *klass)
{
  G_OBJECT_CLASS(klass)->finalize = ulectern_scaled_finalize;
}

static void ulectern_scaled_init(UlecternScaled *self G_GNUC_UNUSED)
{
}

static GdkPaintable *scaled_new(GdkTexture *texture)
{
  UlecternScaled *scaled = g_object_new(ULECTERN_TYPE_SCALED, NULL);

  scaled->texture = texture;
  return GDK_PAINTABLE(scaled);
}

#if GTK_CHECK_VERSION(4, 22, 0)
static void ignore_svg_error(GtkWidget *svg G_GNUC_UNUSED, GError *error G_GNUC_UNUSED)
{
}

/* An SVG drawn once into a texture, SVG_SCALE times its size (sharp on HiDPI): cairo draws text that
 * GPU renderers can get wrong (badges scale 110 px text down to 11), and a texture costs nothing to
 * draw again. Its size in the text is its SVG's. NULL when it has no size. */
static GdkPaintable *rasterize(GdkPaintable *svg)
{
  int w = gdk_paintable_get_intrinsic_width(svg), h = gdk_paintable_get_intrinsic_height(svg);
  GtkSnapshot *snapshot;
  GskRenderNode *node;
  cairo_surface_t *surface;
  GdkTexture *texture = NULL;

  if (w <= 0 || h <= 0 || (double)w * h * SVG_SCALE * SVG_SCALE > SVG_PIXELS)
    return NULL;
  snapshot = gtk_snapshot_new();
  gtk_snapshot_scale(snapshot, SVG_SCALE, SVG_SCALE);
  gdk_paintable_snapshot(svg, snapshot, w, h);
  node = gtk_snapshot_free_to_node(snapshot);
  surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w * SVG_SCALE, h * SVG_SCALE);
  if (node) {
    cairo_t *cr = cairo_create(surface);
    gsk_render_node_draw(node, cr);
    cairo_destroy(cr);
    gsk_render_node_unref(node);
  }
  cairo_surface_flush(surface);
  GBytes *pixels = g_bytes_new(cairo_image_surface_get_data(surface),
                               (gsize)cairo_image_surface_get_stride(surface) * h * SVG_SCALE);
  texture = gdk_memory_texture_new(w * SVG_SCALE, h * SVG_SCALE, GDK_MEMORY_DEFAULT, pixels,
                                   cairo_image_surface_get_stride(surface));
  g_bytes_unref(pixels);
  cairo_surface_destroy(surface);
  return scaled_new(texture);
}
#else
static void at_svg_scale(GdkPixbufLoader *loader, int width, int height, gpointer data G_GNUC_UNUSED)
{
  if (width > 0 && height > 0 && (double)width * height * SVG_SCALE * SVG_SCALE <= SVG_PIXELS)
    gdk_pixbuf_loader_set_size(loader, width * SVG_SCALE, height * SVG_SCALE);
  else /* too big to draw (or no size): a pixel, which svg_from_pixbuf turns down */
    gdk_pixbuf_loader_set_size(loader, 1, 1);
}

/* Before GTK 4.22 (no GtkSvg; gdk_texture_new_from_bytes reads no SVG): gdk-pixbuf's SVG loader
 * (librsvg), SVG_SCALE times the SVG's size like rasterize(). NULL without the loader. */
static GdkPaintable *svg_from_pixbuf(GBytes *bytes)
{
  GdkPixbufLoader *loader = gdk_pixbuf_loader_new_with_type("svg", NULL);
  GdkPaintable *paintable = NULL;
  gsize size;
  const guchar *data = g_bytes_get_data(bytes, &size);

  if (!loader)
    return NULL;
  g_signal_connect(loader, "size-prepared", G_CALLBACK(at_svg_scale), NULL);
  if (gdk_pixbuf_loader_write(loader, data, size, NULL) && gdk_pixbuf_loader_close(loader, NULL)) {
    GdkPixbuf *pixbuf = gdk_pixbuf_loader_get_pixbuf(loader);
    if (pixbuf && gdk_pixbuf_get_width(pixbuf) >= SVG_SCALE && gdk_pixbuf_get_height(pixbuf) >= SVG_SCALE) {
      GBytes *pixels = gdk_pixbuf_read_pixel_bytes(pixbuf);
      GdkTexture *texture =
          gdk_memory_texture_new(gdk_pixbuf_get_width(pixbuf), gdk_pixbuf_get_height(pixbuf),
                                 gdk_pixbuf_get_has_alpha(pixbuf) ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8, pixels,
                                 gdk_pixbuf_get_rowstride(pixbuf));
      g_bytes_unref(pixels);
      paintable = scaled_new(texture);
    }
  } else {
    gdk_pixbuf_loader_close(loader, NULL);
  }
  g_object_unref(loader);
  return paintable;
}
#endif

/* An image file's bytes as a paintable (name: its file or address, for the extension), or NULL. */
static GdkPaintable *paintable_from_bytes(GBytes *bytes, const char *name)
{
  gsize size;
  const char *data = g_bytes_get_data(bytes, &size);
  char *lower = g_ascii_strdown(name ? name : "", -1);
  gboolean svg = strstr(lower, ".svg") || g_strstr_len(data, MIN(size, 1024), "<svg");
  GdkPaintable *paintable = NULL;

  g_free(lower);
  if (!size)
    return NULL;
#if GTK_CHECK_VERSION(4, 22, 0)
  if (svg) {
    GtkSvg *image = gtk_svg_new();
    if (g_signal_lookup("error", GTK_TYPE_SVG)) /* a web page's SVG may use what GtkSvg lacks: no warnings */
      g_signal_connect(image, "error", G_CALLBACK(ignore_svg_error), NULL);
    /* nothing it would fetch; ANIMATIONS on, as without it GtkSvg (4.24) leaves <text> out (badges lost their
     * labels), and it is drawn once into a texture anyway: nothing runs */
    gtk_svg_set_features(image, GTK_SVG_SYSTEM_RESOURCES | GTK_SVG_ANIMATIONS);
    gtk_svg_load_from_bytes(image, bytes);
    paintable = rasterize(GDK_PAINTABLE(image));
    g_object_unref(image);
    return paintable;
  }
#else
  if (svg && (paintable = svg_from_pixbuf(bytes)))
    return paintable;
#endif
  paintable = GDK_PAINTABLE(gdk_texture_new_from_bytes(bytes, NULL));
  return paintable;
}

static GdkPaintable *paintable_from_file(const char *path)
{
  char *data;
  gsize size;
  GdkPaintable *paintable = NULL;

  if (g_file_get_contents(path, &data, &size, NULL)) {
    GBytes *bytes = g_bytes_new_take(data, size);
    paintable = paintable_from_bytes(bytes, path);
    g_bytes_unref(bytes);
  }
  return paintable;
}

/* Images decoded in the background --------------------------------------------------------------- */

/* The paintable kept for key, when it is there; known: whether it was asked for before. */
static GdkPaintable *remote_lookup(Preview *p, const char *key, gboolean *known)
{
  gpointer value;

  *known = g_hash_table_lookup_extended(p->remote, key, NULL, &value);
  return *known && value != PENDING && value != FAILED ? g_object_ref(GDK_PAINTABLE(value)) : NULL;
}

/* A local image decoded in a thread: a big PNG took a quarter of a second, and the preview is shown
 * again on every save. The texture is kept while the preview is open (until the file changes). */
typedef struct {
  Preview *p;
  char *key, *path;
} Decode;

static void decode_free(gpointer data)
{
  Decode *decode = data;

  g_free(decode->key);
  g_free(decode->path);
  g_free(decode);
}

static void decode_in_thread(GTask *task, gpointer source G_GNUC_UNUSED, gpointer data,
                             GCancellable *cancel G_GNUC_UNUSED)
{
  Decode *decode = data;
  char *bytes;
  gsize size;
  GdkTexture *texture = NULL;

  if (g_file_get_contents(decode->path, &bytes, &size, NULL)) {
    GBytes *contents = g_bytes_new_take(bytes, size);
    texture = gdk_texture_new_from_bytes(contents, NULL); /* textures may be made in any thread */
    g_bytes_unref(contents);
  }
  g_task_return_pointer(task, texture, texture ? g_object_unref : NULL);
}

static void decode_done(GObject *source G_GNUC_UNUSED, GAsyncResult *result, gpointer data G_GNUC_UNUSED)
{
  Decode *decode = g_task_get_task_data(G_TASK(result));
  GError *error = NULL;
  GdkTexture *texture = g_task_propagate_pointer(G_TASK(result), &error);

  if (!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) { /* else the preview is gone */
    Preview *p = decode->p;
    char *prefix = g_strconcat(decode->path, "\n", NULL);
    GHashTableIter iter;
    gpointer key;
    g_hash_table_iter_init(&iter, p->remote); /* the file as it was before it changed */
    while (g_hash_table_iter_next(&iter, &key, NULL))
      if (g_str_has_prefix(key, prefix) && strcmp(key, decode->key) != 0)
        g_hash_table_iter_remove(&iter);
    g_free(prefix);
    g_hash_table_replace(p->remote, g_strdup(decode->key), texture ? (gpointer)texture : FAILED);
    if (texture)
      preview_reload_later(p);
  } else if (texture) {
    g_object_unref(texture);
  }
  g_clear_error(&error);
}

static GdkPaintable *local_image(Preview *p, const char *path)
{
  GStatBuf st;
  gboolean known;
  char *lower = g_ascii_strdown(path, -1);
  gboolean svg = g_str_has_suffix(lower, ".svg") || g_str_has_suffix(lower, ".svgz");

  g_free(lower);
  if (svg || g_stat(path, &st) != 0) /* drawn by GTK's widgets code: in this thread (and small) */
    return paintable_from_file(path);

  char *key = g_strdup_printf("%s\n%lld:%lld", path, (long long)st.st_mtime, (long long)st.st_size);
  GdkPaintable *paintable = remote_lookup(p, key, &known);
  if (!known) {
    Decode *decode = g_new0(Decode, 1);
    GTask *task = g_task_new(NULL, p->cancel, decode_done, NULL);
    decode->p = p;
    decode->key = g_strdup(key);
    decode->path = g_strdup(path);
    g_task_set_task_data(task, decode, decode_free);
    g_task_set_return_on_cancel(task, TRUE);
    g_hash_table_replace(p->remote, g_strdup(key), PENDING);
    g_task_run_in_thread(task, decode_in_thread);
    g_object_unref(task);
  }
  g_free(key);
  return paintable;
}

GdkPaintable *preview_image(Preview *p, const char *dir, const char *src)
{
  char *path;
  GdkPaintable *paintable;

  if (g_str_has_prefix(src, "https://") || g_str_has_prefix(src, "http://"))
    return NULL; /* never fetched: an address in an answer could carry data out */
  path = preview_local_path(dir, src);
  paintable = path ? local_image(p, path) : NULL;
  g_free(path);
  return paintable;
}

/* Pictures ---------------------------------------------------------------------------------------- */

static void on_picture_click(GtkGestureClick *gesture, int n_press G_GNUC_UNUSED, double x G_GNUC_UNUSED,
                             double y G_GNUC_UNUSED, Preview *p)
{
  GtkWidget *picture = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
  char *url = g_strdup(g_object_get_data(G_OBJECT(picture), "u-lectern-href")); /* following it may free the picture */

  preview_follow(p, url);
  g_free(url);
}

GtkWidget *preview_picture_new(Preview *p, GdkPaintable *paintable, int width, const char *href, const char *title)
{
  GtkWidget *picture = gtk_picture_new_for_paintable(paintable);

  g_object_set_data(G_OBJECT(picture), "u-lectern-width",
                    GINT_TO_POINTER(width > 0 ? width : gdk_paintable_get_intrinsic_width(paintable)));
  gtk_picture_set_content_fit(GTK_PICTURE(picture), GTK_CONTENT_FIT_CONTAIN);
  if (title && *title)
    gtk_widget_set_tooltip_text(picture, title);
  if (href && *href) { /* an image inside a link (a badge): clicking it follows the link */
    GtkGesture *click = gtk_gesture_click_new();
    g_object_set_data_full(G_OBJECT(picture), "u-lectern-href", g_strdup(href), g_free);
    g_signal_connect(click, "released", G_CALLBACK(on_picture_click), p);
    gtk_widget_add_controller(picture, GTK_EVENT_CONTROLLER(click));
    gtk_widget_set_cursor_from_name(picture, "pointer");
  }
  return picture;
}
