/*
 * What the preview's files share. Only they include it.
 */
#pragma once

#include "preview/preview.h"

#include <md4c.h>

#define BODY_POINTS 10.5      /* the text at text size 1: 14 px */
#define MARGIN 32             /* minimum pixels left and right of the text */
#define MAX_CONTENT_WIDTH 840 /* maximum comfortable reading width */
#define INDENT 24             /* pixels per list or quote level */
#define MAX_LEVEL 8
#define CELL_PAD 10    /* pixels left and right of a table cell's text (its CSS padding) */
#define TABLE_GAP 16   /* below a table */
#define CELL_VPAD 6    /* and above and below it */
#define MATH_SCALE 1.1 /* serif math beside the sans text looks smaller at the same size */
#define PRE_PAD 14     /* pixels between a code block's box and its text */
#define BAR_WIDTH 4    /* a quote's bar left of it */

typedef struct {
  int start, end;
  char *url;
  char *title; /* shown over it, or NULL */
} Link;

typedef struct {
  int start, end;
  gboolean flat; /* in a very long paragraph: the text's own background, no box (while rendering) */
} CodeSpan;

/* What snapshot_layer draws below a block's text, within the text's column. */
typedef enum { BLOCK_QUOTE, BLOCK_PRE, BLOCK_RULE, BLOCK_HR, BLOCK_TASK, BLOCK_PROMPT } BlockKind;

typedef struct {
  BlockKind kind;
  int start, end; /* the block's text: a heading's for the rule under it */
  int level;      /* lists and quotes around it */
  int alert;      /* BLOCK_QUOTE: a GitHub alert's kind (1 note ... 5 caution), or 0; BLOCK_TASK: 1 when done */
} Block;

/* <details>: its content shows when it is open; a click on its summary opens or closes it. */
typedef struct {
  int summary, content, end; /* offsets: the summary's line, the content, its end (-1: none) */
  gboolean open;
} Details;

/* An open HTML element (html.c): what its end tag applies, from start. */
typedef struct {
  int element; /* in html.c's table */
  int start;
  int extra;  /* <details>: its index in p->details */
  char align; /* 'c'enter, 'r'ight, or 0 */
  int depth;  /* the Markdown blocks around it when it opened (Render's depth) */
  char *href, *title;
} HtmlOpen;

/* A name and the text it stands for (entities.h). */
typedef struct {
  const char *name, *text;
} PreviewName;

/* A table cell while md4c reads the table: its content as runs (table.c's TableRun). */
typedef struct {
  int column, row;
  gboolean head;
  MD_ALIGN align;
  GArray *runs;
} TableCell;

/* A table: text in the buffer, one line per line of its rows' cells, the cells separated by tabs at
 * its tag's tab stops; its grid is drawn below the text (view.c). */
typedef struct {
  GArray *cells; /* TableCell, until it is laid out */
  int columns;
  int level;       /* the lists and quotes around it */
  int *edges;      /* columns + 1 x positions from its left edge */
  GArray *rows;    /* int: the offset where each row starts, then its end */
  int start;       /* its first character */
  GtkTextTag *tag; /* its lines': tab stops, left margin, no wrapping */
  int natural;     /* the width it needs without wrapping a cell */
  int content;     /* the text's width it was laid out for */
} PreviewTable;

typedef struct {
  MessageKind kind;
  char *text;
} Message;

/* What the buffer and the lists held before the last message: rendering it again starts from here. */
typedef struct {
  int offset;
  guint links, code_spans, blocks, tables, pictures, details;
} Mark;

struct Preview {
  App *app;
  char *dir; /* where relative links and images are */
  GtkTextView *view;
  GtkTextBuffer *buffer;
  GArray *messages;     /* Message, all of them */
  guint first;          /* the first one shown (a link above it shows earlier ones) */
  guint done;           /* the last one rendered, from mark on */
  Mark mark;            /* before that one */
  gboolean full;        /* the next showing starts over */
  gsize budget;         /* at most so many bytes of messages when starting over */
  GArray *links;        /* Link, in the order of the text */
  GArray *code_spans;   /* CodeSpan: inline code spans for pill background */
  GArray *blocks;       /* Block: quotes, code blocks, the rules under h1 / h2, horizontal rules */
  GHashTable *anchors;  /* heading slug -> its offset */
  GHashTable *colors;   /* a code coloring ("fg|weight|style") -> its tag, made once per preview */
  GPtrArray *tables;    /* PreviewTable: the tables shown, sized to the view's width */
  int math_natural;     /* the widest formula and its indent, as wide as it wants to be */
  int math_content;     /* the text's width the formulas were fitted to */
  GPtrArray *pictures;  /* the images shown, sized to the view's width */
  GHashTable *rises;    /* a formula's depth below the baseline -> the tag that lowers it that far */
  GHashTable *spacers;  /* pixels a list marker's space widens by -> its tag (letter-spacing) */
  GHashTable *tab_tags; /* a table's tab stops (pango_tab_array_to_string) -> its tag: one per layout */
  GHashTable *remote;   /* a local image's path and date -> its paintable (or pending, failed) */
  GCancellable *cancel; /* the background decoding, cancelled when the preview goes */
  GArray *details;      /* Details, in the order of the text */
  int width;            /* the view's width the images were sized for */
  double scale;         /* the text size */
  gboolean over_link;
  int hovered; /* the link under the pointer (its index in links, underlined), or -1 */
  guint reload_id;
  gboolean render_pending; /* the first rendering waits for the view's width: its tables are laid out for it */
  gboolean follow;         /* its end stays in view as it grows (it showed its end) */
  double keep_value;       /* the scroll position before it was shown again, put back once the new layout is that
                            * tall (-1: none) */
  double keep_below;       /* the same from the end up, when earlier messages came in above (-1: none) */
  guint keep_id;           /* forgets them once the layout has not grown for a while */
  gint64 user_until;       /* moves of its view until then are the user's (just scrolled, a key) */
  gboolean pointer_down;   /* a button or a finger is down on it (the scroll bar dragged) */
  guint end_id;            /* a view that follows goes back to its end, which GTK moved it away from */
  GtkWidget *copy_button;  /* the Copy button over the code block under the pointer (made when first needed) */
  int copy_x, copy_y;      /* where it is, in buffer coordinates */
};

/* view.c: the Copy button shows over the code block at the view's point x, y (x < 0, or no block there: it
 * hides). */
void preview_hover_code(Preview *p, double x, double y);

/* preview.c: whether url may go to the default app: web pages and mail only. */
gboolean preview_launchable(const char *url);

/* markdown.c: parses text and appends it to the buffer: its text, tags, links, anchors, blocks, tables and
 * images. */
void preview_render(Preview *p, const char *text);
/* markdown.c: a prompt appended as it is, in a box. */
void preview_render_prompt(Preview *p, const char *text);

/* markdown.c: an HTML entity (&amp;, &#169;, &#xA9;: any of HTML5's), as the text it stands for; the
 * caller frees it. */
char *preview_decode_entity(const char *text, gsize size);

/* markdown.c: text with GitHub's :emoji: shortcodes replaced, or NULL when it has none. */
char *preview_emojify(const char *text, gsize size);

/* markdown.c: a link's or image's target as a string, "" when it is empty: md4c gives no text for
 * ![alt]() (a half typed image), and NULL would crash. */
char *preview_target(const MD_ATTRIBUTE *target);

/* markdown.c: the local file a link or image points to (relative to dir, the Markdown file's
 * folder; one starting with / from the root of its git repository), or NULL. */
char *preview_local_path(const char *dir, const char *target);

/* view.c: the view (UlecternPreviewView, drawing the blocks and inline code below the text), the
 * width the text has, and the margins, images and tables fitted to a view this wide. */
GtkTextView *preview_view_new(Preview *p);
int preview_content_width(Preview *p);
void preview_update_layout(Preview *p, int width);
/* view.c: an image's size in a text this wide. */
void preview_size_picture(GtkWidget *picture, int max_width);
/* view.c: the tags every rendering uses, made with the buffer (mono: the code's font families),
 * and their colors from the color theme (again when it changes). */
void preview_create_tags(GtkTextBuffer *b, const char *mono);
void preview_color_tags(GtkTextBuffer *b);
/* view.c: a heading's text size (level 1 to 6) relative to the body's. */
double preview_heading_scale(int level);
/* view.c: the color of a GitHub alert (1 note ... 5 caution). */
const GdkRGBA *preview_alert_color(int alert);

/* footnotes.c: the Markdown text with GitHub's footnotes turned into links, anchors and a numbered
 * list at the end (md4c does not know them), or NULL when it has none. */
char *preview_footnotes(const char *text);

/* images.c: the paintable for an image (src relative to dir), or NULL when it cannot be shown now: a
 * web image is fetched in the background, and the preview shown again when it arrives. */
GdkPaintable *preview_image(Preview *p, const char *dir, const char *src);
/* images.c: an image's picture: width its own when 0, clicking it follows href, title shown over it. */
GtkWidget *preview_picture_new(Preview *p, GdkPaintable *paintable, int width, const char *href, const char *title);
/* images.c: frees a value of p->remote. */
void preview_remote_free(gpointer data);

/* preview.c: hides a closed <details>' content, shows an open one's, its summary's ▶ or ▼ to match. */
void preview_show_details(Preview *p, Details *details);

/* preview.c: shows the file again shortly (once for a burst of calls), keeping the scroll position. */
void preview_reload_later(Preview *p);
void preview_sized(Preview *p); /* the view has its width: the first rendering, if it waits for that */

/* math.c: a TeX formula as a paintable in the text's color, size: the text's size in pixels; display: set
 * apart (larger operators, limits above and below). It is drawn on the baseline; *depth: how far it
 * reaches below it, in pixels (the caller lowers it that far). NULL when it shows nothing. */
GdkPaintable *preview_math_new(const char *tex, gboolean display, double size, int *depth);

/* One rendering: md4c's callbacks append to the end of the buffer. Tags are applied when a block or
 * span ends, from where it started (starts) to the end. */
typedef struct {
  Preview *p;
  char *dir;                /* the file's folder: relative links and images are in it */
  GArray *starts;           /* int: where each open block and span started */
  GArray *images;           /* gboolean: per open image, whether it is shown (then its alt text is not) */
  GPtrArray *hrefs;         /* per open link, its target */
  GPtrArray *titles;        /* per open link, its title (or NULL) */
  int level;                /* lists and quotes around the text */
  int lists[MAX_LEVEL + 1]; /* per open list: the next number, or 0 for bullets */
  gboolean tight[MAX_LEVEL + 1];
  int nlists;
  gboolean in_item_start; /* at the start of a list item before its first block/text */
  gboolean in_item_p;     /* inside the first paragraph of a list item */
  PreviewTable *table;    /* inside a table */
  gboolean in_cell;       /* inside a table cell (its runs: the table's last cell) */
  GArray *cell_styles;    /* table.c's CellStyle: the spans and HTML elements open in the cell */
  int row, cell;          /* the cell in the table */
  GString *code;          /* inside a code block: its text */
  char *lang;
  GHashTable *colors;      /* language → the GtkSourceBuffer its code blocks are highlighted in, made for the first
                       * one: a buffer's language context is slow to build */
  int hidden;              /* inside a shown image: its alt text is not added */
  gboolean html_block;     /* inside an HTML block: its lines flow like a paragraph's */
  int html_pre;            /* inside <pre> in raw HTML: its text as it is, line breaks and spaces kept */
  gboolean html_table;     /* the table is raw HTML's <table> (its cells end at </td>, the next <td>, ...) */
  gboolean html_th;        /* its cell open is a <th> */
  gboolean after_break;    /* right after a <br>: the line break and spaces that follow it are left out */
  GString *html_carry;     /* raw HTML cut inside a tag: the rest comes with the next piece */
  gboolean in_comment;     /* inside an HTML comment */
  GArray *html_open;       /* the HTML elements open (html.c's HtmlOpen) */
  int depth;               /* the Markdown blocks open (md4c's enter_block / leave_block) */
  char *picture_src;       /* inside <picture>: the image for the theme */
  GString *math;           /* inside a math span: its TeX */
  gboolean after_display;  /* a display formula ended the line: what follows starts a new one */
  int heading;             /* inside a heading: its level (formulas are as large as its text) */
  GArray *alerts;          /* int: per open quote, its GitHub alert (0: none) */
  gboolean quote_start;    /* the next block is a quote's first */
  gboolean alert_p;        /* inside a quote's first paragraph: it may start with [!NOTE] */
  GHashTable *cell_widths; /* table.c: a cell's width on one line by its text and styles, for this render
                            * (laying a cell out is most of a table's cost, and tables repeat cells) */
} Render;

/* markdown.c, for html.c and table.c: appending to the buffer, tags from start to its end, blocks,
 * anchors, links, code, images. */
int preview_end_offset(Render *r);
void preview_append(Render *r, const char *text, gssize len);
void preview_append_text(Render *r, const char *text, gsize size); /* emoji shortcodes replaced */
gboolean preview_at_line_start(Render *r);
void preview_tag(Render *r, const char *name, GtkTextTag *tag, int start);
void preview_begin_block(Render *r);
void preview_tag_last_line(Render *r, const char *name);
int preview_content_level(Render *r);            /* the indent of blocks here: a list item's are under its text */
void preview_end_code_box(Render *r, int start); /* the text from start in a code block's box */
void preview_end_paragraph(Render *r, int start, const char *gap);
void preview_add_block(Render *r, BlockKind kind, int start, int level);
void preview_add_rule(Render *r);
void preview_add_anchor(Render *r, int start); /* a heading's, from its text */
void preview_add_named_anchor(Render *r, const char *name, int offset);
void preview_add_link(Render *r, int start, char *url, char *title); /* takes url and title */
void preview_add_code_span(Render *r, int start);
/* An image at the end (width, height: wanted size, 0 for its own; href: a link around it); FALSE when it
 * cannot be shown (its alt text is, then). */
gboolean preview_append_image(Render *r, const char *src, int width, int height, const char *href, const char *title);
void preview_add_picture(Render *r, GtkWidget *picture);                /* at the end of the text */
void preview_append_math(Render *r, const char *tex, gboolean display); /* a TeX formula */

/* html.c: raw HTML (block: an HTML block's lines, which flow like a paragraph's); the elements left open
 * at the end; an attribute's value (entities decoded) or NULL; frees an open element. */
void preview_html(Render *r, const char *text, gsize size, gboolean block);
void preview_html_finish(Render *r);
void preview_html_close_inline(Render *r); /* a Markdown block ends: its inline elements left open with it */
char *preview_html_attribute(const char *tag, const char *name);
void preview_html_open_clear(gpointer data);
/* html.c: a tag's element name, lower case (closing: whether it is an end tag). */
char *preview_html_name(const char *tag, gboolean *closing);

/* table.c: a table starts (r->table) and ends (laid out into the text); a cell starts (r->in_cell),
 * gets text and spans, and ends. */
void preview_table_begin(Render *r);
void preview_table_end(Render *r);
void preview_cell_begin(Render *r, MD_ALIGN align);
void preview_cell_text(Render *r, MD_TEXTTYPE type, const char *text, gsize size);
void preview_cell_span(Render *r, MD_SPANTYPE type, void *detail);
void preview_cell_span_end(Render *r);
void preview_cell_end(Render *r, gboolean head);
void preview_table_free(gpointer data); /* Preview's tables */
/* table.c: whether the tables were laid out as they would be for this text width (else: rendered again). */
gboolean preview_tables_fit(Preview *p, int content);

/* preview.c: follows a link (an anchor, a file, a web address). */
void preview_follow(Preview *p, const char *url);
