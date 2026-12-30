/* See mathspans.h. */
#include "preview/mathspans.h"

#include <glib.h>
#include <string.h>

#define WORD_JOINER "\u2060" /* md4c wants no letter or digit right beside a dollar sign */

static const char *line_end(const char *at)
{
  const char *end = strchr(at, '\n');

  return end ? end : at + strlen(at);
}

/* Whether a paragraph ends at the line break at at: a blank line follows (quote marks do not count). */
static gboolean paragraph_ends(const char *at)
{
  at++;
  while (*at == ' ' || *at == '\t' || *at == '>' || *at == '\r')
    at++;
  return *at == '\n' || !*at;
}

/* Where close starts after from, in the same paragraph and outside escapes; NULL when it is not there (yet). */
static const char *find_close(const char *from, const char *close)
{
  gsize length = strlen(close);

  for (const char *at = from; *at; at++) {
    if (strncmp(at, close, length) == 0)
      return at;
    if (*at == '\n' && paragraph_ends(at))
      return NULL;
    if (*at == '\\' && at[1])
      at++;
  }
  return NULL;
}

/* The kind of line the formula is on: marks at the start of its lines and | mean something else there. */
typedef struct {
  gboolean table, quote;
} Line;

/* The formula from from to to: on one line, trimmed, without what Markdown would read in it. */
static void append_formula(GString *out, const char *from, const char *to, Line line)
{
  GString *flat = g_string_sized_new((gsize)(to - from) + 1);

  for (const char *at = from; at < to; at++) {
    if (*at != '\n' && *at != '\r') {
      g_string_append_c(flat, *at);
      continue;
    }
    while (at + 1 < to && (g_ascii_isspace(at[1]) || (line.quote && at[1] == '>')))
      at++;
    g_string_append_c(flat, ' ');
  }
  g_strstrip(flat->str);
  for (const char *at = flat->str; *at; at++) {
    if (*at == '<') {
      g_string_append(out, "\\lt "); /* "<b>" would be a tag */
    } else if (*at == '>') {
      g_string_append(out, "\\gt ");
    } else if (line.table && (*at == '|' || (*at == '\\' && at[1] == '|'))) {
      g_string_append(out, "\\vert "); /* a cell's end otherwise */
      at += *at == '\\';
    } else if (*at == '\\' && at[1]) {
      g_string_append_len(out, at++, 2);
    } else {
      g_string_append_c(out, *at);
    }
  }
  if (g_str_has_suffix(flat->str, "\\")) /* "\\ " was its end */
    g_string_append_c(out, ' ');
  g_string_free(flat, TRUE);
}

static void append_inline(GString *out, const char *from, const char *to, const char *after, Line line)
{
  if (out->len && g_ascii_isalnum(out->str[out->len - 1]))
    g_string_append(out, WORD_JOINER);
  g_string_append_c(out, '$');
  append_formula(out, from, to, line);
  g_string_append_c(out, '$');
  if (g_ascii_isalnum(*after))
    g_string_append(out, WORD_JOINER);
}

static void append_display(GString *out, const char *from, const char *to, const char *after, Line line)
{
  if (out->len && g_ascii_isalnum(out->str[out->len - 1]))
    g_string_append_c(out, ' ');
  g_string_append(out, "$$");
  append_formula(out, from, to, line);
  g_string_append(out, "$$");
  if (g_ascii_isalnum(*after))
    g_string_append_c(out, ' ');
}

/* The dollar sign that closes the one before from, by pandoc's rules: no space inside the pair, no digit after
 * it. NULL: from is after a plain dollar sign (a price). */
static const char *closing_dollar(const char *from)
{
  gboolean math = FALSE, spaces = FALSE;

  if (!*from || g_ascii_isspace(*from) || *from == '$')
    return NULL;
  for (const char *at = from; *at; at++) {
    if (*at == '\n' && paragraph_ends(at))
      return NULL;
    if (*at == '`')
      return NULL;
    if (strchr("\\^_=+*/<>{}|", *at))
      math = TRUE;
    if (g_ascii_isspace(*at))
      spaces = TRUE;
    if (*at == '\\' && at[1]) {
      at++;
      continue;
    }
    if (*at == '$') {
      if (g_ascii_isspace(at[-1]) || g_ascii_isdigit(at[1]))
        return NULL;
      /* "$5 and up to 10$": a number, then words */
      return g_ascii_isdigit(*from) && spaces && !math ? NULL : at;
    }
  }
  return NULL;
}

/* A fence (``` or ~~~) at the start of line, after its indent and quote marks: its character and length. */
static gboolean fence_at(const char *line, char *mark, int *length)
{
  int n = 0;

  while (*line == ' ' || *line == '\t' || *line == '>')
    line++;
  if (*line != '`' && *line != '~')
    return FALSE;
  while (line[n] == *line)
    n++;
  *mark = *line;
  *length = n;
  if (n < 3)
    return FALSE;
  /* "```x```" on one line is inline code */
  const char *end = strchr(line, '\n');
  const char *again = *line == '`' ? strchr(line + n, '`') : NULL;
  return !again || (end && again > end);
}

char *preview_mathspans(const char *text)
{
  GString *out = g_string_sized_new(strlen(text) + 64);
  gboolean line_start = TRUE;
  Line line = { 0 };
  char fence = 0;
  int fence_length = 0;

  for (const char *at = text; *at;) {
    if (line_start) {
      char mark;
      int length;
      const char *end = line_end(at), *first = at;
      gboolean is_fence = fence_at(at, &mark, &length);
      line_start = FALSE;
      while (*first == ' ')
        first++;
      line = (Line){ *first == '|', *first == '>' };
      if (fence || is_fence) { /* the line as it is */
        if (!fence) {
          fence = mark;
          fence_length = length;
        } else if (is_fence && mark == fence && length >= fence_length) {
          fence = 0;
        }
        if (*end)
          end++;
        g_string_append_len(out, at, end - at);
        at = end;
        line_start = TRUE;
        continue;
      }
    }
    if (*at == '\n') {
      line_start = TRUE;
      g_string_append_c(out, *at++);
    } else if (*at == '`') { /* inline code, to the same number of backticks */
      gsize n = strspn(at, "`");
      const char *end = at + n;
      while (*end && !(*end == '\n' && paragraph_ends(end))) {
        gsize m = strspn(end, "`");
        if (m == n)
          break;
        end += m ? m : 1;
      }
      if (*end == '`')
        end += n;
      else
        end = at + n;
      g_string_append_len(out, at, end - at);
      at = end;
    } else if (*at == '\\' && (at[1] == '(' || at[1] == '[')) {
      gboolean display = at[1] == '[';
      const char *close = find_close(at + 2, display ? "\\]" : "\\)");
      if (close && display && close[2] == '(') { /* \[text\](address): a link written not to be one */
        g_string_append_len(out, at, close + 2 - at);
        at = close + 2;
      } else if (close) {
        (display ? append_display : append_inline)(out, at + 2, close, close + 2, line);
        at = close + 2;
      } else { /* still being written: as it is, not as an escaped bracket */
        g_string_append(out, "\\\\");
        g_string_append_c(out, at[1]);
        at += 2;
      }
    } else if (*at == '\\' && at[1]) {
      g_string_append_len(out, at, 2);
      line_start = at[1] == '\n';
      at += 2;
    } else if (at[0] == '$' && at[1] == '$') {
      const char *close = find_close(at + 2, "$$");
      if (close && close > at + 2) {
        append_display(out, at + 2, close, close + 2, line);
        at = close + 2;
      } else {
        g_string_append(out, "\\$\\$");
        at += 2;
      }
    } else if (*at == '$') {
      const char *close = closing_dollar(at + 1);
      if (close) {
        append_inline(out, at + 1, close, close + 1, line);
        at = close + 1;
      } else {
        g_string_append(out, "\\$");
        at++;
      }
    } else {
      g_string_append_c(out, *at++);
    }
  }
  return g_string_free(out, FALSE);
}
