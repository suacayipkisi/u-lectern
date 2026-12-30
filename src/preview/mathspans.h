/*
 * The math in an answer's Markdown, made into what md4c reads: \(...\) and \[...\] become $...$ and $$...$$,
 * a display formula goes on one line (a line of it starting with "-" or "=" would be a list or a heading),
 * and dollar signs that are prices are escaped. Code is left alone. GLib only.
 */
#pragma once

/* The text to parse instead of text; the caller frees it. */
char *preview_mathspans(const char *text);
