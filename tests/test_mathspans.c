// sources: src/preview/mathspans.c
#include "preview/mathspans.h"

#include <glib.h>

static void check(const char *text, const char *expected)
{
  char *got = preview_mathspans(text);

  g_assert_cmpstr(got, ==, expected);
  g_free(got);
}

static void test_delimiters(void)
{
  check("\\(x^2\\) ok", "$x^2$ ok");
  check("\\( x^2 \\)", "$x^2$");
  check("\\[\na\n= b\n\\]", "$$a = b$$");
  check("$$\na\n- b\n$$", "$$a - b$$");
  check("x\\(y\\)z", "x\u2060$y$\u2060z");
  check("> $$\n> a\n> + b\n> $$", "> $$a + b$$");
  check("\\[no link\\](x)", "\\[no link\\](x)");
  check("$a<b>c$", "$a\\lt b\\gt c$");
  check("| \\(|x|\\) |", "| $\\vert x\\vert $ |");
}

static void test_prices(void)
{
  check("costs $5 and $10.", "costs \\$5 and \\$10.");
  check("$5 to 10$ now", "\\$5 to 10\\$ now");
  check("$E = mc^2$", "$E = mc^2$");
  check("$2x + 1$", "$2x + 1$");
  check("$HOME and $PATH", "\\$HOME and \\$PATH");
}

static void test_code(void)
{
  check("`\\(x\\)` and `$x$`", "`\\(x\\)` and `$x$`");
  check("```tex\n\\[x\\]\n$a$\n```\n$b$", "```tex\n\\[x\\]\n$a$\n```\n$b$");
  check("~~~\n```\n$a$\n~~~\n\\(b\\)", "~~~\n```\n$a$\n~~~\n$b$");
  check("- x\n  ```\n  $a$\n  ```\n", "- x\n  ```\n  $a$\n  ```\n");
}

/* Every prefix of a streamed answer: nothing crashes, an open formula stays text. */
static void test_unfinished(void)
{
  const char *text = "a $$\\frac{1}{2}$$ `c` \\(x\\) \\[y\\] $z$ ```\n$q\n```\n\\";

  check("see $$\\frac{1}", "see \\$\\$\\frac{1}");
  check("see \\(x", "see \\\\(x");
  for (gsize i = 0; text[i]; i++) {
    char *part = g_strndup(text, i);
    g_free(preview_mathspans(part));
    g_free(part);
  }
}

int main(int argc, char **argv)
{
  g_test_init(&argc, &argv, NULL);
  g_test_add_func("/mathspans/delimiters", test_delimiters);
  g_test_add_func("/mathspans/prices", test_prices);
  g_test_add_func("/mathspans/code", test_code);
  g_test_add_func("/mathspans/unfinished", test_unfinished);
  return g_test_run();
}
