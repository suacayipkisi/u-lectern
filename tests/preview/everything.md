<a name="top"></a>

# Markdown Preview: End-to-End Manual Test

This document is a test script for t-code's Markdown preview. Open it in t-code, press
<kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>V</kbd> (or use "Open Preview" in the Files panel) and walk through
the sections in order. Every section starts with an italic **Check:** line that says exactly what to look
at. Anything that does not match the check is a bug: note the section name and what you saw.

*Check: this title is the largest heading on the page and has a thin rule under it; the paragraph above
wraps at the window width (or at the comfortable reading width on a wide window); the keys look like
keyboard keys.*

## Table of contents

*Check: every entry is a link; clicking one scrolls the preview so that the section heading is at (or
near) the top; each section ends with a "Back to top" link that returns here.*

1. [Typography](#typography)
2. [Headings](#headings)
3. [Paragraphs and line breaks](#paragraphs-and-line-breaks)
4. [Emphasis](#emphasis)
5. [Lists](#lists)
6. [Task lists](#task-lists)
7. [Blockquotes](#blockquotes)
8. [Alerts](#alerts)
9. [Code blocks](#code-blocks)
10. [Inline code](#inline-code)
11. [Tables](#tables)
12. [Links](#links)
13. [Images](#images)
14. [Footnotes](#footnotes)
15. [Math](#math)
16. [Emoji and entities](#emoji-and-entities)
17. [HTML](#html)
18. [Mermaid](#mermaid)
19. [Horizontal rules](#horizontal-rules)
20. [RTL, CJK and combining characters](#rtl-cjk-and-combining-characters)
21. [A very long paragraph](#a-very-long-paragraph)
22. [Selection tests](#selection-tests)
23. [Interactive points](#interactive-points)
24. [Stress section](#stress-section)

---

## Typography

*Check: body text is a proportional sans-serif font; code is monospace; the line height is comfortable
(about 1.5); paragraphs are separated by a blank line of space; nothing is clipped on the right edge,
even when the window is made narrow.*

t-code is a lightweight C and C++ IDE for Linux. It is written in C23 on top of GTK 4 and GtkSourceView 5,
and it keeps every language server, the debugger and every plugin in a separate process, so that the
window itself stays small. This paragraph is plain prose without any formatting at all, long enough to wrap
over three or four lines on a typical window, which makes it easy to judge the line height, the word
spacing and the right margin.

A second paragraph with a few typographic characters: "straight double quotes", 'straight single quotes',
an en dash in 1990–2026, an em dash — like this one — an ellipsis… and a non-breaking space between
10&nbsp;MB. Numbers such as 0123456789 and the letters Il1| O0 should be easy to tell apart in `code`
(`Il1| O0`).

Mixed scripts in one line: English, Türkçe (ğüşıöç İ), Deutsch (äöüß), Ελληνικά, Русский, and a few
symbols: © ® ™ § ¶ † ‡ • ° ± × ÷ ≤ ≥ ≠ ≈ ∞ → ← ↑ ↓ ⇒ ⇔.

[Back to top](#top)

---

## Headings

*Check: six heading sizes, each smaller than the one before; H1 and H2 have a rule under them, H3–H6 do
not; H6 is the smallest and is drawn in a dimmer color; the Setext headings below look exactly like the
ATX H1 and H2; trailing `#` characters are not shown; inline formatting inside headings works.*

# Heading level 1
## Heading level 2
### Heading level 3
#### Heading level 4
##### Heading level 5
###### Heading level 6

Setext heading level 1
======================

Setext heading level 2
----------------------

## Closed ATX heading ##

### A heading with *emphasis*, **bold**, `code` and a [link](#headings)

#### A heading that is long enough to wrap onto a second line when the window is not very wide at all, which checks the wrapped line's indentation

#   Heading with extra spaces after the hashes

\# This is not a heading: the hash is escaped.

#This is not a heading either (no space after the hash).

### Duplicate name

### Duplicate name

*Check (anchors): [the first "Duplicate name"](#duplicate-name) and [the second one](#duplicate-name-1)
jump to two different headings; [Heading level 4](#heading-level-4) jumps to the H4 above.*

[Back to top](#top)

---

## Paragraphs and line breaks

*Check: lines inside one paragraph join into one flowing paragraph; a line ending in two spaces or a
backslash breaks the line without starting a new paragraph; several blank lines count as one; leading
spaces (up to three) are not shown.*

These three source lines
are joined into one paragraph
because there is no blank line between them.

This line ends with two spaces  
so this text starts on a new line, in the same paragraph.

This line ends with a backslash\
so this text also starts on a new line.

This paragraph is separated from the one above by four blank lines in the source,



and still the gap above it is the same as between any two paragraphs.

   This paragraph starts with three spaces in the source; they are not shown.

A hard break with the HTML tag:<br>after the `<br>` tag the text continues on the next line.

A paragraph that ends with spaces but no break.   

[Back to top](#top)

---

## Emphasis

*Check: each phrase looks like what it says; underscores inside words are not emphasis; escaped
characters show literally; strikethrough has a line through the text.*

- *italic with asterisks* and _italic with underscores_
- **bold with asterisks** and __bold with underscores__
- ***bold italic*** and ___bold italic___ and **_mixed bold italic_**
- ~~strikethrough with two tildes~~ and ~single tilde strikethrough~
- **bold with *nested italic* inside** and *italic with **nested bold** inside*
- ~~strikethrough with **bold** and `code` inside~~
- snake_case_identifier and __init__ and file_name_with_underscores.c stay plain
- intra*word*emphasis with asterisks works: un**frigging**believable
- Escaped: \*not italic\*, \_not italic\_, \~\~not struck\~\~, \`not code\`, \\ a backslash
- A lone * asterisk and a lone _ underscore stay as they are.
- **Bold that runs
  over a line break** inside a list item.

[Back to top](#top)

---

## Lists

*Check: bullets change shape with each nesting level (disc, circle, square); nested items are indented by
one step per level; tight lists have no gap between items, loose lists have a paragraph gap; ordered
lists keep their start number (7, 0, 2026, 98); two-digit numbers line up with one-digit numbers (the dots in one
column); continuation paragraphs and code inside items are indented with the item text.*

### Tight bullet list

- Open the project folder
- Build with `make`
- Run the test suite
- Read the summary only

### Loose bullet list

- The first item is followed by a blank line, so the list is loose.

- The second item: loose lists put a paragraph gap between items.

- The third item has two paragraphs.

  This is the second paragraph of the third item. It is indented with the item text, not with the bullet.

### Nested four levels

- Level one: `src/`
  - Level two: `src/editor/`
    - Level three: `src/editor/preview/`
      - Level four: `markdown.c`
      - Level four: `table.c`
      - Level four: `view.c`
    - Level three: `src/editor/gutter/`
  - Level two: `src/lsp/`
- Level one again: `tests/`
  1. Ordered inside unordered
  2. Second ordered item
     - Unordered inside ordered inside unordered
       1. And ordered once more (level four)

### Ordered with start numbers

1. One
2. Two
3. Three

A new list that starts at seven (a paragraph between ends the list above):

7. This list starts at seven
8. Eight
9. Nine

A list that starts at zero:

0. A list may start at zero
1. One

A list with a large start number:

2026. A large start number (the year)
2027. The next year

### Two-digit numbers

1. January
2. February
3. March
4. April
5. May
6. June
7. July
8. August
9. September
10. October
11. November
12. December

A list that starts at 98 and reaches three digits:

98. Ninety-eight
99. Ninety-nine
100. One hundred: three digits
101. One hundred and one

### Ordered with parentheses

1) The parenthesis style
2) is a different list
3) from the dot style

### Mixed content in items

1. **Install the dependencies.** On Fedora:

   ```sh
   sudo dnf install gtk4-devel gtksourceview5-devel json-glib-devel vte291-gtk4-devel md4c-devel
   ```

2. **Build.** Run `make`; the binary is `build/t-code`.

   > A quote inside a list item: the build is incremental and writes `compile_commands.json`.

3. **Test.**

   | Target | What it runs |
   |--------|--------------|
   | `make test` | the GLib test suite |
   | `make test-asan` | the GLib-only tests under ASan |

4. A list item that contains a very long line of text that must wrap, and the wrapped line must start under the first letter of the item text, not under the number, for the whole length of the paragraph.

### Different bullet characters

* Asterisk bullet
* Another

+ Plus bullet
+ Another

- Dash bullet
- Another

*Check: the three groups above are three separate lists (a change of bullet character starts a new list).*

[Back to top](#top)

---

## Task lists

*Check: `[ ]` shows an empty checkbox and `[x]`/`[X]` a checked one, in place of the bullet; checkboxes
are for display only (clicking does not change the file); nested task lists are indented; a task item
with formatting renders it; `[ ]` that is not at the start of an item stays as text.*

### Release checklist for 0.5.2

- [x] Bump `VERSION` in the Makefile
- [x] Update the spec, both PKGBUILDs and `.SRCINFO`
- [ ] Update the Flatpak manifest and snapcraft.yaml
- [X] Update the Debian changelog (capital X)
- [ ] Run the packaging tests
  - [x] RPM
  - [ ] DEB
    - [ ] Ubuntu 24.04
    - [x] Debian trixie
  - [ ] Arch
- [ ] Tag the release with **`v0.5.2`** and push ~~on Friday~~ on Monday

### Ordered task list

1. [x] Write the failing test
2. [x] Make it pass
3. [ ] Refactor

### Not tasks

- This [ ] is in the middle of the line.
- [link-looking](#task-lists) text is not a checkbox.
- [] empty brackets without a space are not a checkbox.

[Back to top](#top)

---

## Blockquotes

*Check: a quote has a vertical bar on its left and slightly dimmer text; nested quotes have one bar per
level; code, lists and tables inside quotes keep their own styling and stay inside the bars; lazy
continuation lines join the quote.*

> The preview is a read-only GtkTextView: there is no browser engine. Everything you see here is drawn
> with text tags, embedded images and a few custom-drawn backgrounds.

> This quote uses lazy continuation:
the second source line has no `>` but still belongs to the quote.

> Level one
>
> > Level two
> >
> > > Level three: three bars on the left.
> >
> > Back to level two.
>
> Back to level one.

> #### A heading inside a quote
>
> - a list inside a quote
> - with **bold** and `code`
>   1. and a nested ordered list
>
> ```c
> /* A code block inside a quote */
> static int answer(void)
> {
>   return 42;
> }
> ```
>
> | Column | Inside a quote |
> |:------:|---------------:|
> | centered | right |
> | `code` | **bold** |
>
> The table above sits inside the quote bars.

> Quote one

> Quote two, separated by a blank line: two separate quotes.

[Back to top](#top)

---

## Alerts

*Check: the five GitHub alerts each have their own color and icon/title (Note blue, Tip green, Important
purple, Warning yellow, Caution red); the lowercase `[!note]` is still a Note; `[!UNKNOWN]` is a plain
quote that shows the marker text; an alert can contain several paragraphs, lists and code.*

> [!NOTE]
> Language servers start only when a file of their language is opened.

> [!TIP]
> Press <kbd>Ctrl</kbd>+<kbd>P</kbd> to open any file of the project by name.

> [!IMPORTANT]
> The GLib-only modules must stay free of GTK: they are tested without a display.

> [!WARNING]
> Closing the window while a debug session runs ends the debuggee.

> [!CAUTION]
> `git reset --hard` discards every uncommitted change. There is no undo.

> [!NOTE]
> An alert with several blocks.
>
> 1. a numbered list
> 2. with `inline code`
>
> ```sh
> make test 2>&1 | grep -E '^not ok|warning:|error:'
> ```
>
> And a closing paragraph with a [link](#alerts).

> [!note]
> A lowercase marker is still a Note alert.

> [!Tip]
> A mixed-case marker.

> [!UNKNOWN]
> Not an alert type: this must be a plain quote that shows `[!UNKNOWN]` as text.

> [!WARNING]
> > A nested quote inside an alert.

[Back to top](#top)

---

## Code blocks

*Check: every fenced block has a background box with padding and uses monospace; known languages are
syntax highlighted (keywords, strings, comments, numbers in different colors); a block without a
language is plain monospace; indented code works; the very long line either wraps inside the box
(with the same line spacing as the other code lines) or scrolls horizontally, and the page never gets wider
than the window; tabs line up to tab
stops; empty lines inside blocks are kept.*

### C

```c
#include <stdio.h>
#include <stdlib.h>

/* Counts the lines of a file; returns -1 when it cannot be opened. */
static long count_lines(const char *path)
{
  FILE *f = fopen(path, "r");
  if (!f)
    return -1;
  long n = 0;
  for (int c; (c = fgetc(f)) != EOF;)
    n += c == '\n';
  fclose(f);
  return n;
}

int main(int argc, char **argv)
{
  for (int i = 1; i < argc; i++)
    printf("%8ld %s\n", count_lines(argv[i]), argv[i]);
  return EXIT_SUCCESS;
}
```

### C++

```cpp
#include <algorithm>
#include <string>
#include <vector>

template <typename T>
class RingBuffer {
public:
  explicit RingBuffer(std::size_t capacity) : data_(capacity) {}

  void push(T value) {
    data_[head_] = std::move(value);
    head_ = (head_ + 1) % data_.size();
    size_ = std::min(size_ + 1, data_.size());
  }

  [[nodiscard]] std::size_t size() const noexcept { return size_; }

private:
  std::vector<T> data_;
  std::size_t head_ = 0, size_ = 0;
};

int main() {
  RingBuffer<std::string> log{3};
  for (auto word : {"alpha", "beta", "gamma", "delta"})
    log.push(word);
  return log.size() == 3 ? 0 : 1;
}
```

### Python

```python
from dataclasses import dataclass
from pathlib import Path


@dataclass(frozen=True)
class Stat:
    path: Path
    lines: int


def scan(root: Path, suffix: str = ".c") -> list[Stat]:
    """Return line counts for every file with the suffix, largest first."""
    stats = [Stat(p, sum(1 for _ in p.open())) for p in root.rglob(f"*{suffix}")]
    return sorted(stats, key=lambda s: s.lines, reverse=True)


if __name__ == "__main__":
    for s in scan(Path("src"))[:10]:
        print(f"{s.lines:6d}  {s.path}")
```

### Rust

```rust
use std::collections::HashMap;

#[derive(Debug, Default)]
struct WordCount {
    counts: HashMap<String, usize>,
}

impl WordCount {
    fn add(&mut self, text: &str) {
        for word in text.split_whitespace() {
            *self.counts.entry(word.to_lowercase()).or_insert(0) += 1;
        }
    }

    fn top(&self, n: usize) -> Vec<(&String, &usize)> {
        let mut v: Vec<_> = self.counts.iter().collect();
        v.sort_by(|a, b| b.1.cmp(a.1).then(a.0.cmp(b.0)));
        v.truncate(n);
        v
    }
}

fn main() {
    let mut wc = WordCount::default();
    wc.add("the quick brown fox jumps over the lazy dog the end");
    println!("{:?}", wc.top(3));
}
```

### Go

```go
package main

import (
	"fmt"
	"os"
	"path/filepath"
	"strings"
)

func main() {
	total := 0
	err := filepath.WalkDir(".", func(path string, d os.DirEntry, err error) error {
		if err != nil || d.IsDir() || !strings.HasSuffix(path, ".go") {
			return err
		}
		data, err := os.ReadFile(path)
		if err == nil {
			total += strings.Count(string(data), "\n")
		}
		return err
	})
	if err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
	fmt.Printf("%d lines of Go\n", total)
}
```

### JavaScript

```js
// Debounce: call fn only after `wait` ms without another call.
export function debounce(fn, wait = 200) {
  let timer = null;
  return function (...args) {
    clearTimeout(timer);
    timer = setTimeout(() => fn.apply(this, args), wait);
  };
}

const onResize = debounce(() => console.log(`width: ${window.innerWidth}px`), 150);
window.addEventListener("resize", onResize);
```

### TypeScript

```ts
interface Diagnostic {
  file: string;
  line: number;
  severity: "error" | "warning" | "info";
  message: string;
}

function summarize(diags: readonly Diagnostic[]): Record<Diagnostic["severity"], number> {
  const out = { error: 0, warning: 0, info: 0 };
  for (const d of diags) out[d.severity]++;
  return out;
}

const result = summarize([{ file: "main.c", line: 3, severity: "error", message: "expected ';'" }]);
console.log(result satisfies Record<string, number>);
```

### JSON

```json
{
  "name": "t-code",
  "version": "0.5.2",
  "servers": ["clangd", "pylsp", "gopls", "rust-analyzer"],
  "settings": {
    "autosave": false,
    "tabWidth": 2,
    "theme": null,
    "zoom": 1.25
  }
}
```

### YAML

```yaml
name: CI
on:
  push:
    branches: [main]
  pull_request:
concurrency:
  group: ci-${{ github.ref }}
  cancel-in-progress: true
jobs:
  build:
    runs-on: ubuntu-latest
    container: fedora:44
    steps:
      - uses: actions/checkout@v4
      - run: dnf install -y make gcc gtk4-devel  # build dependencies
      - run: make && xvfb-run make test
```

### Bash

```bash
#!/usr/bin/env bash
set -euo pipefail

# Print the five biggest source files with their line counts.
find src -name '*.c' -print0 \
  | xargs -0 wc -l \
  | sort -rn \
  | head -n 6 \
  | tail -n 5

for f in "$@"; do
  [[ -f "$f" ]] || { echo "missing: $f" >&2; exit 1; }
done
echo "done in ${SECONDS}s"
```

### Diff

```diff
diff --git a/src/editor/preview/table.c b/src/editor/preview/table.c
index 3af9ee0..08588d5 100644
--- a/src/editor/preview/table.c
+++ b/src/editor/preview/table.c
@@ -120,7 +120,9 @@ static void layout_cell(Cell *cell, int width)
   int pad = CELL_PAD * 2;
-  pango_layout_set_width(cell->layout, width * PANGO_SCALE);
+  if (width <= pad)
+    width = pad + 1;
+  pango_layout_set_width(cell->layout, (width - pad) * PANGO_SCALE);
   pango_layout_get_pixel_size(cell->layout, &cell->w, &cell->h);
 }
```

### SQL

```sql
-- Monthly active users, last twelve months.
SELECT date_trunc('month', e.created_at) AS month,
       COUNT(DISTINCT e.user_id)          AS active_users
FROM   events AS e
JOIN   users  AS u ON u.id = e.user_id
WHERE  e.created_at >= now() - INTERVAL '12 months'
  AND  u.deleted_at IS NULL
GROUP  BY 1
ORDER  BY 1 DESC;
```

### HTML

```html
<!doctype html>
<html lang="en">
  <head>
    <meta charset="utf-8">
    <title>Release notes</title>
    <link rel="stylesheet" href="style.css">
  </head>
  <body>
    <!-- The list is filled by release.js -->
    <ul id="notes" class="notes"></ul>
    <script src="release.js" defer></script>
  </body>
</html>
```

### CSS

```css
:root {
  --bg: #0d1117;
  --fg: #e6edf3;
  --accent: #2f81f7;
}

.notes > li:not(:last-child) {
  border-bottom: 1px solid color-mix(in srgb, var(--fg) 15%, transparent);
  padding: 0.5rem 0;
}

@media (prefers-color-scheme: light) {
  :root { --bg: #ffffff; --fg: #1f2328; }
}
```

### Makefile

```make
CC      ?= gcc
CFLAGS  += -std=c23 -Wall -Wextra -O2 -MMD
PKGS    := gtk4 gtksourceview-5 json-glib-1.0 vte-2.91-gtk4 md4c
SRCS    := $(shell find src -name '*.c')
OBJS    := $(SRCS:src/%.c=build/%.o)

build/t-code: $(OBJS)
	$(CC) -o $@ $^ $(shell pkg-config --libs $(PKGS))

build/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(shell pkg-config --cflags $(PKGS)) -c -o $@ $<

-include $(OBJS:.o=.d)
.PHONY: clean
clean:
	rm -rf build
```

### No language

```
This block has no language: no highlighting at all.
    Indentation inside is kept exactly.
Symbols like <b>, **, $x$ and :smile: are shown literally.
```

### Unknown language

```notalanguage
An unknown language name falls back to plain monospace text.
```

### Tilde fence and a longer backtick fence

~~~python
print("a tilde fence")
~~~

````markdown
A four-backtick fence can contain a three-backtick fence:

```c
int x = 1;
```
````

### Indented code

The block below is indented by four spaces instead of fenced:

    $ make test-scenarios
    ok 1 - open a project
    ok 2 - type in the editor
    ok 3 - open the preview

### A very long line

```c
static const char *const very_long_line = "This string literal is deliberately much longer than any reasonable window so that the code block must either scroll horizontally or show the whole line without wrapping it and without pushing the rest of the page wider than the window: 0123456789 abcdefghijklmnopqrstuvwxyz ABCDEFGHIJKLMNOPQRSTUVWXYZ end.";
```

### Tabs

```make
# Each line below starts with one or more tab characters.
all:
	@echo "one tab"
		@echo "two tabs"
			@echo "three tabs"
a	b	c	d
aa	bb	cc	dd
aaa	bbb	ccc	ddd
```

*Check (tabs): the columns `a b c d` line up at tab stops in the last three lines.*

### Empty lines inside a block

```python
def first():
    pass



def second():
    pass
```

### An empty block

```
```

*Check: the empty block above is a small empty box, not missing and not breaking the next paragraph.*

[Back to top](#top)

---

## Inline code

*Check: inline code has a subtle rounded background and monospace font; the background hugs the text
and does not overlap the lines above or below; backticks inside spans are shown; many spans in one
paragraph all get backgrounds; a code span inside a link is both code and a link; HTML and Markdown
inside spans are literal.*

Use `make` to build, `make test` to test and `build/t-code` to run.

Backticks inside: ``a `single` backtick inside double`` and ``` two `` backticks ``` and `` `leading `` and `` trailing` ``.

Literal markup inside code: `**not bold**`, `<b>not bold</b>`, `$not math$`, `:smile:`, `&amp;`, `[not](a-link)`.

Many spans in one paragraph: the window is built in `window.c`, the menu bar in `titlebar.c`, the docks
in `docks.c`, the commands in `commands.c`, the tabs in `tabs.c`, the editor page in `editorview.c`, the
LSP client in `client.c`, positions in `positions.c`, documents in `documents.c`, the server's life in
`server.c`, the server table in `servers.c`, the DAP client in `dap.c`, adapters in `adapters.c`, git in
`gitrun.c`, staging in `staging.c`, stash in `stash.c` and the preview in `markdown.c`, `table.c`,
`view.c` and `preview.c`.

A code span inside a link: [`open_preview()`](#inline-code) and a link with mixed text:
[see `preview.h` for the API](#inline-code).

Bold and italic around code: **`bold code`**, *`italic code`*, ~~`struck code`~~.

A long span that has to wrap: `g_signal_connect_object(G_OBJECT(view), "notify::vadjustment", G_CALLBACK(on_vadjustment_changed), tab, G_CONNECT_DEFAULT)` and text after it.

| Function | Header |
|----------|--------|
| `open_preview(App *t, const char *path)` | `editor/preview/preview.h` |
| `preview_set_zoom()` | inside a table cell |

[Back to top](#top)

---

## Tables

*Check: tables have borders (or row separators) and a bold header row; alternate rows may be shaded;
alignment follows the `:` markers; a long cell wraps inside its column and the row grows taller; a wide
table either fits by wrapping or scrolls without breaking the page; selecting from the paragraph above
a table through the table copies the cells separated by tabs and rows by newlines.*

### Alignment

| Left aligned | Centered | Right aligned | Default |
|:-------------|:--------:|--------------:|---------|
| apple | banana | 1.00 | x |
| a much longer left cell | c | 12,345.67 | yy |
| l | a much longer centered cell | 3 | zzz |

### Inline formatting, links, code, images and math in cells

| Kind | Example | Notes |
|------|---------|-------|
| Bold / italic | **bold** and *italic* and ***both*** | ~~struck~~ too |
| Code | `int main(void)` | `a \| b` escaped pipe inside code |
| Link | [Headings](#headings) | [web](https://example.com "Example title") |
| Image | ![checker](assets/checker.png) | a 64×64 PNG in a cell |
| Math | $\sqrt{a^2 + b^2}$ | $\sum_{i=1}^{n} i = \frac{n(n+1)}{2}$ |
| Emoji | :rocket: :white_check_mark: | &copy; &rarr; entities |
| HTML | <kbd>Ctrl</kbd>+<kbd>S</kbd> | H<sub>2</sub>O, x<sup>2</sup> |

### Empty cells and escaped pipes

| A | B | C |
|---|---|---|
| | only B | |
| only A | | |
| | | only C |
| a \| pipe | `|` in code? | \|\| two |

### Long text that must wrap

| Setting | Default | Description |
|---------|:-------:|-------------|
| `autosave` | `false` | When on, every modified editor is saved a moment after the last keystroke and when the window loses focus, so that builds and language servers always see what is on screen. Unsaved buffers that were never written to disk are not affected. |
| `reopen-last-project` | `true` | Opens the last project at start-up, with the same tabs, the same split groups, the same cursor positions and the same panel layout as when the window was closed. |
| `check-updates` | `true` | Asks the release feed once a day whether a newer version exists. |

### A 12-column table

| Mon | Tue | Wed | Thu | Fri | Sat | Sun | Total | Avg | Min | Max | Trend |
|----:|----:|----:|----:|----:|----:|----:|------:|----:|----:|----:|:-----:|
| 418 | 422 | 431 | 429 | 436 | 440 | 441 | 3017 | 431 | 418 | 441 | ↑ |
| 70 | 69 | 68 | 66 | 66 | 67 | 70 | 476 | 68 | 66 | 70 | → |
| 345 | 353 | 362 | 363 | 366 | 368 | 370 | 2527 | 361 | 345 | 370 | ↑ |
| 12 | 11 | 10 | 10 | 9 | 9 | 8 | 69 | 9.9 | 8 | 12 | ↓ |

### A 40-row table

| # | Module | Lines | Functions | Tests | Owner | Status |
|--:|--------|------:|----------:|:-----:|-------|--------|
| 1 | `src/window/window.c` | 1506 | 40 | ✗ | editor | stable |
| 2 | `src/window/titlebar.c` | 476 | 17 | ✓ | files | ~~deprecated~~ kept |
| 3 | `src/window/commands.c` | 417 | 13 | ✓ | editor | ~~deprecated~~ kept |
| 4 | `src/window/docks/docks.c` | 1956 | 72 | ✓ | editor | **needs tests** |
| 5 | `src/editor/tabs.c` | 1918 | 44 | ✓ | lsp | stable |
| 6 | `src/editor/editor.c` | 433 | 10 | ✓ | editor | ~~deprecated~~ kept |
| 7 | `src/editor/editorview.c` | 1085 | 25 | ✓ | debug | stable |
| 8 | `src/editor/gutter/diff.c` | 1896 | 45 | ✓ | files | stable |
| 9 | `src/editor/decor/guides.c` | 1443 | 48 | ✓ | files | ~~deprecated~~ kept |
| 10 | `src/editor/editing/multicursor.c` | 949 | 33 | ✗ | ui | being split |
| 11 | `src/editor/preview/markdown.c` | 437 | 16 | ✗ | lsp | ~~deprecated~~ kept |
| 12 | `src/editor/preview/table.c` | 2213 | 52 | ✓ | debug | `static` only |
| 13 | `src/editor/preview/view.c` | 2087 | 53 | ✓ | debug | ~~deprecated~~ kept |
| 14 | `src/lsp/client/client.c` | 1197 | 37 | ✓ | files | stable |
| 15 | `src/lsp/client/positions.c` | 1409 | 35 | ✓ | ui | ~~deprecated~~ kept |
| 16 | `src/lsp/client/documents.c` | 2018 | 45 | ✓ | editor | being split |
| 17 | `src/lsp/client/server.c` | 2276 | 75 | ✓ | lsp | **needs tests** |
| 18 | `src/lsp/servers.c` | 2182 | 83 | ✗ | editor | **needs tests** |
| 19 | `src/lsp/inline/completion.c` | 1465 | 40 | ✗ | git | being split |
| 20 | `src/lsp/inline/hover.c` | 2048 | 75 | ✓ | git | stable |
| 21 | `src/lsp/symbols/outline.c` | 446 | 13 | ✗ | files | stable |
| 22 | `src/debug/dap.c` | 2005 | 54 | ✗ | debug | being split |
| 23 | `src/debug/adapters.c` | 272 | 7 | ✓ | files | **needs tests** |
| 24 | `src/debug/debugger.c` | 659 | 25 | ✓ | debug | **needs tests** |
| 25 | `src/debug/view/variables.c` | 709 | 22 | ✓ | git | `static` only |
| 26 | `src/git/scm/scm.c` | 2213 | 73 | ✓ | git | stable |
| 27 | `src/git/scm/gitrun.c` | 1318 | 34 | ✗ | debug | stable |
| 28 | `src/git/scm/staging.c` | 1881 | 50 | ✓ | lsp | being split |
| 29 | `src/git/scm/stash.c` | 519 | 17 | ✓ | ui | stable |
| 30 | `src/git/compare.c` | 1135 | 28 | ✗ | lsp | stable |
| 31 | `src/files/files.c` | 1256 | 50 | ✓ | git | being split |
| 32 | `src/files/rows.c` | 2369 | 53 | ✗ | debug | being split |
| 33 | `src/files/actions.c` | 694 | 16 | ✗ | ui | `static` only |
| 34 | `src/testing/testing.c` | 401 | 9 | ✓ | git | **needs tests** |
| 35 | `src/testing/frameworks.c` | 1814 | 64 | ✓ | ui | **needs tests** |
| 36 | `src/search/search.c` | 1820 | 58 | ✓ | lsp | stable |
| 37 | `src/popups/picker.c` | 1984 | 70 | ✓ | files | stable |
| 38 | `src/dialogs/settings.c` | 395 | 15 | ✗ | lsp | stable |
| 39 | `src/ipc/socket.c` | 2377 | 66 | ✗ | editor | stable |
| 40 | `src/plugins/plugins.c` | 468 | 10 | ✓ | lsp | stable |

### A table inside a list

- Memory reference, PSS in MB:

  | Version | Window | clangd | Total |
  |---------|-------:|-------:|------:|
  | 0.3 | 70 | 345–367 | 418–442 |
  | 0.3.2 | 66–70 | 366–370 | 436–441 |

- The table above is indented with the list item text.

### A table inside a quote

> | Key | Action |
> |-----|--------|
> | <kbd>F5</kbd> | Start debugging |
> | <kbd>F9</kbd> | Toggle breakpoint |
> | <kbd>F10</kbd> | Step over |

### Raw HTML table

<table>
  <thead>
    <tr>
      <th align="left">Panel</th>
      <th align="center">Shortcut</th>
      <th align="right">Since</th>
    </tr>
  </thead>
  <tbody>
    <tr>
      <td align="left">Files</td>
      <td align="center"><kbd>Ctrl</kbd>+<kbd>B</kbd></td>
      <td align="right">0.1</td>
    </tr>
    <tr>
      <td align="left">Source Control</td>
      <td align="center"><kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>G</kbd></td>
      <td align="right">0.2</td>
    </tr>
    <tr>
      <td align="left">Testing</td>
      <td align="center">(none)</td>
      <td align="right">0.5</td>
    </tr>
  </tbody>
</table>

*Check (raw HTML table): header cells bold, the three alignments as written in `align`.*

### A table with only a header

| Only | A | Header |
|------|---|--------|

### Not a table

| this line has pipes | but no delimiter row |
| so it is a paragraph |

[Back to top](#top)

---

## Links

*Check: links are colored (and underlined on hover or always); hovering a link with a title shows a
tooltip; heading links scroll within the preview; web links open in the default browser; relative file
links open that file; reference links resolve; bare URLs and emails become links when GFM autolinks
apply; a link with no target stays text.*

- Inline link: [md4c on GitHub](https://github.com/mity/md4c)
- Inline link with a title: [GTK](https://www.gtk.org "The GTK project: hover to see this tooltip")
- Reference link: [GtkSourceView][gsv] and a collapsed reference: [Pango][]
- Shortcut reference: [KaTeX]
- Case-insensitive reference: [the clangd docs][CLANGD]
- Angle autolink: <https://example.com/path?query=1&b=2#frag>
- GFM bare URL: https://example.org/a/b and www.example.net and a trailing period https://example.com.
- Email: <someone@example.com> and bare email someone.else@example.org
- Heading anchors: [Tables](#tables), [Code blocks](#code-blocks), [RTL section](#rtl-cjk-and-combining-characters)
- Relative file link: [linked.md](assets/linked.md) and the same with a heading: [linked.md#linked-file](assets/linked.md#linked-file)
- Relative image file link: [open the SVG](assets/shapes.svg)
- A link to a missing file: [does-not-exist.md](assets/does-not-exist.md)
- A link to a missing anchor: [#no-such-heading](#no-such-heading)
- An empty link target: [empty]() and a link with spaces in angle brackets: [spaced](<assets/linked.md>)
- Not a link (escaped): \[not a link\](https://example.com)
- A reference with no definition stays text: [undefined reference][nope]
- Link text with formatting: [**bold** *italic* `code` link](#links)

[gsv]: https://wiki.gnome.org/Projects/GtkSourceView "GtkSourceView wiki"
[Pango]: https://pango.gnome.org
[KaTeX]: https://katex.org 'Single-quoted title'
[clangd]: https://clangd.llvm.org (Parenthesized title)

[Back to top](#top)

---

## Images

*Check: the PNG and SVG show at their natural size (never wider than the text column); the `<img
width>` images are scaled to that width; the linked image is clickable; the missing image shows its alt
text instead; an image in a list is indented with the item; the image with a title shows a tooltip.*

A PNG (320×120 gradient):

![a gradient PNG](assets/gradient.png)

An SVG with shapes (a red circle, a green square, a blue triangle, an orange line):

![an SVG with shapes](assets/shapes.svg)

Sized with `<img width>`: 160 px and 48 px wide.

<img src="assets/gradient.png" width="160" alt="gradient at 160 px"> <img src="assets/checker.png" width="48" alt="checker at 48 px">

A linked image (click opens https://example.com):

[![checker linking to example.com](assets/checker.png)](https://example.com)

An image with a title (hover for a tooltip) inline in text: before ![checker](assets/checker.png "A checkerboard") after.

A reference-style image:

![shapes by reference][shapes-ref]

[shapes-ref]: assets/shapes.svg

A missing image shows its alt text: ![this alt text replaces a missing image](assets/no-such-image.png)

Images in a list:

- First item with an image:

  ![checker in a list](assets/checker.png)

- Second item with an inline image ![tiny](assets/checker.png) in the text.

[Back to top](#top)

---

## Footnotes

*Check: footnote references are small superscript numbers in order of first use (1, 2, 3, ...); they are
links; clicking one jumps to its note at the bottom of the document; each note has a back link (↩) that
jumps back to the reference; a note referenced twice has two back links; the multi-paragraph note keeps
its paragraphs and code; a named note gets a number, not its name.*

The preview parses Markdown with md4c[^md4c] and draws it with Pango[^pango]. Footnotes are not part of
CommonMark[^cm]; they follow GitHub's syntax[^gfm-notes].

A footnote with a long name[^a-very-long-footnote-name] and one with several paragraphs[^multi].

The md4c note referenced a second time[^md4c] gives it a second back link.

A reference to an undefined note stays as text: [^undefined-note].

[^md4c]: md4c is a C Markdown parser that is fast and follows CommonMark 0.31 with GFM extensions.
[^pango]: Pango lays out and renders text with HarfBuzz shaping.
[^cm]: CommonMark is a strongly defined, highly compatible specification of Markdown.
[^gfm-notes]: See the GitHub documentation on footnotes.
[^a-very-long-footnote-name]: The name in the source does not matter: the rendered reference is a number.
[^multi]: The first paragraph of a footnote with several paragraphs.

    The second paragraph is indented by four spaces.

    ```c
    int in_a_footnote = 1;
    ```

    And a third paragraph after the code.

[Back to top](#top)

---

## Math

*Check: inline math sits on the text baseline in a serif math font and does not change the line height
much; display math is centered on its own line; fractions have a horizontal bar with the numerator
above; sums and integrals have limits; matrices have brackets around aligned columns; `aligned` lines up
at `&`; dollar amounts like $5 are not math; math in a heading and in a table cell renders.*

### Inline

Einstein's $E = mc^2$, Pythagoras' $a^2 + b^2 = c^2$, Greek letters $\alpha, \beta, \gamma, \Delta,
\Omega$, subscripts $x_i$, $x_{i,j}$, $a_{n+1}$, superscripts $e^{i\pi} + 1 = 0$, and a root
$\sqrt{x^2 + y^2}$ in running text.

Inline fractions $\frac{1}{2}$, $\frac{a+b}{c-d}$ and a nested one $\frac{1}{1 + \frac{1}{x}}$ next to
text that wraps around them across lines so that the line spacing can be judged.

### Display

$$
\int_0^\infty e^{-x^2}\,dx = \frac{\sqrt{\pi}}{2}
$$

$$\sum_{n=1}^{\infty} \frac{1}{n^2} = \frac{\pi^2}{6}$$

$$
\prod_{p\ \text{prime}} \frac{1}{1 - p^{-s}} = \sum_{n=1}^{\infty} \frac{1}{n^s} = \zeta(s)
$$

$$
\lim_{x \to 0} \frac{\sin x}{x} = 1 \qquad \oint_C \mathbf{F} \cdot d\mathbf{r} = \iint_S (\nabla \times \mathbf{F}) \cdot d\mathbf{S}
$$

### Matrices

$$
A = \begin{pmatrix} a_{11} & a_{12} & a_{13} \\ a_{21} & a_{22} & a_{23} \\ a_{31} & a_{32} & a_{33} \end{pmatrix}
\qquad
I = \begin{bmatrix} 1 & 0 \\ 0 & 1 \end{bmatrix}
\qquad
\det M = \begin{vmatrix} a & b \\ c & d \end{vmatrix} = ad - bc
$$

Inline matrix: $\begin{pmatrix} \cos\theta & -\sin\theta \\ \sin\theta & \cos\theta \end{pmatrix}$ rotates by $\theta$.

### Aligned (math fence)

```math
\begin{aligned}
(x + 1)^2 &= (x + 1)(x + 1) \\
          &= x^2 + x + x + 1 \\
          &= x^2 + 2x + 1
\end{aligned}
```

### Cases

$$
|x| = \begin{cases} x & \text{if } x \ge 0 \\ -x & \text{otherwise} \end{cases}
$$

### Math in a heading: $\nabla \cdot \mathbf{E} = \frac{\rho}{\varepsilon_0}$

The heading above contains inline math, drawn at the heading size.

### Math in table cells

| Name | Formula | Value |
|------|:-------:|------:|
| Golden ratio | $\varphi = \frac{1 + \sqrt{5}}{2}$ | 1.618… |
| Euler's number | $e = \sum_{k=0}^{\infty} \frac{1}{k!}$ | 2.718… |
| Basel | $\sum \frac{1}{n^2}$ | $\frac{\pi^2}{6}$ |

### Not math

It costs $5 and the other one costs $10 (a dollar followed by a digit and a space before the next dollar is not
math). An escaped pair: \$x\$ shows both dollars and a plain x. A shell variable in code: `echo $HOME`.

[Back to top](#top)

---

## Emoji and entities

*Check: known shortcodes become emoji pictures (in color when the emoji font is installed); unknown
shortcodes stay as text; shortcodes inside code are not replaced; named, decimal and hex entities show
the character; an invalid entity stays as typed.*

### Shortcodes

:smile: :rocket: :tada: :+1: :-1: :heart: :warning: :white_check_mark: :x: :fire: :thinking: :bug:
:memo: :zap: :sparkles: :construction: :lock: :key: :package: :penguin: :coffee: :100:

- :bug: Fix the crash when closing a preview while it loads
- :sparkles: Add the Testing panel
- :zap: Draw inline code backgrounds without stalling
- :memo: Document the socket commands

Unknown shortcodes stay as text: :not_an_emoji_code: and :smile (unclosed) and : smile : (spaces).

In code they stay literal: `:rocket:` and

```
:tada: in a code block
```

Literal emoji: 😀 🚀 🎉 👍 ❤️ ⚠️ ✅ ❌ 🔥 🤔 🐧 ☕ — with ZWJ sequences 👨‍👩‍👧 🧑‍💻 and flags 🇹🇷 🇩🇪 🇯🇵 and a
skin tone 👋🏽.

### Entities

| Source | Result |
|--------|--------|
| `&amp;` `&lt;` `&gt;` `&quot;` | &amp; &lt; &gt; &quot; |
| `&copy;` `&reg;` `&trade;` | &copy; &reg; &trade; |
| `&nbsp;` between words | a&nbsp;b |
| `&mdash;` `&ndash;` `&hellip;` | &mdash; &ndash; &hellip; |
| `&rarr;` `&larr;` `&hArr;` | &rarr; &larr; &hArr; |
| `&alpha;` `&Omega;` `&infin;` | &alpha; &Omega; &infin; |
| `&#169;` `&#x1F600;` `&#X41;` | &#169; &#x1F600; &#X41; |
| `&frac12;` `&deg;` `&plusmn;` | &frac12; &deg; &plusmn; |
| `&notanentity;` | &notanentity; |
| `&amp;copy;` | &amp;copy; |

[Back to top](#top)

---

## HTML

*Check: formatting tags render as their style; `<details>` starts closed and opens when its summary is
clicked (`<details open>` starts open); `align="center"` centers; `<img width>` scales; `<picture>`
shows the dark image on a dark theme and the light image on a light theme; `<a name>` and `id` anchors
can be linked to; HTML comments are invisible; `<script>`, `<style>`, `<iframe>`, `<textarea>` and
`<title>` are shown as literal text, not run; unknown tags are dropped but their text is shown; an
unclosed tag does not leak its style past its block.*

### Inline formatting tags

Subscript H<sub>2</sub>O and CO<sub>2</sub>, superscript x<sup>2</sup> + y<sup>n+1</sup>, and both
a<sub>i</sub><sup>2</sup>.

Keys: <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>P</kbd>, <kbd>Alt</kbd>+<kbd>F4</kbd>, <kbd>Esc</kbd>.

<b>b</b>, <strong>strong</strong>, <i>i</i>, <em>em</em>, <u>u</u>, <ins>ins</ins>, <s>s</s>,
<del>del</del>, <strike>strike</strike>, <mark>mark</mark>, <small>small</small>, <code>code</code>,
<samp>samp</samp>, <tt>tt</tt>, <var>var</var>, <cite>cite</cite>, <dfn>dfn</dfn>.

An <abbr title="HyperText Markup Language">HTML</abbr> abbreviation, a <span style="color: red">styled
span</span> (the style is ignored), a <a href="https://example.com" title="Raw anchor title">raw anchor
link</a> and nested <b>bold <i>bold italic <u>and underlined</u></i> bold</b> plain.

A line<br>broken with br and another<br/>with br-slash.

### details and summary

<details>
<summary>Click to expand: build instructions</summary>

Hidden content with **Markdown** inside:

1. `make`
2. `make test`

```sh
build/t-code --version
```

</details>

<details open>
<summary>Open by default</summary>

This content is visible when the preview opens. Clicking the summary closes it.

</details>

<details>
<summary>Outer details</summary>

<details>
<summary>Inner details</summary>

Nested content: open the outer one first, then the inner one.

</details>

</details>

### div and p align

<div align="center">

**Centered bold text in a div**

<img src="assets/checker.png" width="48" alt="centered checker">

</div>

<p align="center">A centered paragraph in a p tag.</p>

<p align="right">A right-aligned paragraph in a p tag.</p>

<h3 align="center">A centered HTML heading</h3>

### picture and source for themes

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="assets/theme-dark.png">
  <source media="(prefers-color-scheme: light)" srcset="assets/theme-light.png">
  <img alt="theme-dependent picture" src="assets/theme-light.png">
</picture>

*Check: on a dark color theme the image is a dark box with a light frame; switch to a light theme and it
becomes a light box with a dark frame.*

### a name and id anchors

<a name="custom-anchor"></a>This paragraph follows an `<a name="custom-anchor">`.

<p id="paragraph-with-id">This paragraph has <code>id="paragraph-with-id"</code>.</p>

*Check: [jump to custom-anchor](#custom-anchor) and [jump to paragraph-with-id](#paragraph-with-id)
both scroll to the lines above.*

### Raw table and pre

<table>
  <tr><th>HTML</th><th>table</th></tr>
  <tr><td>cell 1</td><td><b>cell 2</b></td></tr>
</table>

<pre>
preformatted   text
   keeps   its   spaces
and <b>bold</b> inside pre
</pre>

### Comments

Before the comment. <!-- an inline comment that must not appear --> After the comment.

<!--
A multi-line comment block.
None of this text may appear in the preview.
-->

The comment block above is invisible.

### Filtered tags

<script>alert("this must be shown as text, never run");</script>

<style>body { display: none; }</style>

An inline <iframe src="https://example.com"></iframe> and a <textarea>text area</textarea> and a
<title>title</title>.

*Check: the script, style, iframe, textarea and title tags above appear as literal text (with their
angle brackets), and the page is not hidden.*

### Unknown tags

A <foo>foo tag</foo>, a <custom-element data-x="1">custom element</custom-element> and a stray closing
tag </i> in text.

### Unclosed tags inside a custom-tag block

<my-instructions>
Follow these <b>steps carefully
<h1>not a real heading
</my-instructions>

This paragraph must be plain text: no bold, no heading size, no leaked style.

An unclosed inline tag in a paragraph: <b>this is bold until the paragraph ends

This next paragraph must be plain again.

<div>
An unclosed <em>em inside a div
</div>

After the div: plain.

### After the unclosed tags

*Check: this heading has the normal H3 size and the text here is plain, not bold, not italic.*

[Back to top](#top)

---

## Mermaid

*Check: when `mmdc` (mermaid-cli) is installed, each block is drawn as a diagram picture; without it,
the source is shown as a plain code block. Either way the text after the diagrams is in place.*

```mermaid
graph TD
    A[Open file] --> B{Markdown?}
    B -->|Yes| C[Open preview]
    B -->|No| D[Open editor]
    C --> E[Parse with md4c]
    E --> F[Draw in GtkTextView]
```

```mermaid
sequenceDiagram
    participant E as Editor
    participant L as clangd
    E->>L: textDocument/didChange
    L-->>E: textDocument/publishDiagnostics
    E->>L: textDocument/completion
    L-->>E: CompletionList
```

```mermaid
pie title Memory (PSS, MB)
    "window" : 68
    "clangd" : 366
```

Text after the diagrams.

[Back to top](#top)

---

## Horizontal rules

*Check: each of the five rules below is a thin full-width line with space above and below; `***`,
`___`, `- - -` and `<hr>` look the same as `---`; a `---` right under text makes a Setext heading
instead.*

---

***

___

- - -

<hr>

Text right above three dashes becomes an H2:
---

[Back to top](#top)

---

## RTL, CJK and combining characters

*Check: Arabic and Hebrew paragraphs run right to left and are right-aligned; mixed lines keep the
numbers and Latin words in order; CJK characters are full width and wrap between characters; combining
accents sit on their base letters; nothing is drawn as boxes (missing glyphs) when the fonts exist.*

العربية: هذا نص تجريبي باللغة العربية لاختبار الكتابة من اليمين إلى اليسار في المعاينة.

עברית: זהו טקסט לדוגמה בעברית כדי לבדוק כתיבה מימין לשמאל.

Mixed: the file `main.c` is called ملف رئيسي in Arabic and קובץ ראשי in Hebrew, version 0.5.2.

中文：这是一个用于测试中文换行的段落，没有空格，所以必须在字符之间换行，而不是溢出窗口的右边缘。这是一个用于测试中文换行的段落。

日本語：これはプレビューの日本語テキストです。ひらがな、カタカナ、漢字が混在しています。

한국어: 이것은 한국어 미리보기 테스트 문장입니다.

Combining: e&#x301; (e + combining acute), n&#x303;, a&#x308;, Z&#x335;&#x30C;&#x317;a&#x334;&#x32B;l&#x336;g&#x337;o&#x338; (zalgo-lite), Vietnamese: Tiếng Việt có dấu.

| Script | Sample |
|--------|--------|
| Arabic | مرحبا بالعالم |
| Hebrew | שלום עולם |
| Chinese | 你好，世界 |
| Thai | สวัสดีชาวโลก |
| Devanagari | नमस्ते दुनिया |

[Back to top](#top)

---

## A very long paragraph

*Check: the paragraph below (several thousand characters, dozens of code spans) wraps cleanly; every
code span's background sits exactly behind its text, including spans that land at the end or start of a
wrapped line; scrolling through it is smooth; resizing the window rewraps it without delay.*

When a preview opens, `open_preview()` looks for an existing tab that shows the same path and switches to it instead of creating a second one; the file is read with `g_file_load_contents_async()` so that a slow disk never blocks the main loop. Then md4c walks the text once and calls `enter_block()`, `leave_block()`, `enter_span()`, `leave_span()` and `text()` in document order; each callback appends to a `GtkTextBuffer` through `gtk_text_buffer_insert_with_tags()` with tags such as `bold`, `italic`, `code` and `link`. Inline code is not drawn with a background tag because a tag background fills the whole line height; instead `view.c` collects `CodeSpan` ranges and paints rounded rectangles in `snapshot_layer()`; the rectangles are computed from `gtk_text_view_get_iter_location()` for the start and end of every span, and a span that wraps is split into one rectangle per display line. Tables are laid out by `table.c`: every cell becomes a `PangoLayout`, column widths are found from the widest unbreakable word and the natural width, and the remaining space is shared in proportion; when the window is resized, the preview does not re-parse the Markdown; it only re-measures the tables and invalidates the code span cache with `preview_relayout()`. Math is handled in `math.c`, which turns a TeX subset into a small box tree with `\frac`, `\sqrt`, `^`, `_`, `\sum`, `\int` and matrix environments and renders it to a `GdkTexture`; the texture is inserted with `gtk_text_buffer_insert_paintable()` and baseline-aligned by shifting it with the `rise` property of a tag. Images go through `images.c`, which loads PNG and JPEG with `gdk_texture_new_from_file()` and SVG with librsvg, scaled to the column width or to the `width` attribute of an `<img>` tag; links store their target in a `Link` record with `start`, `end`, `url` and `title`; a motion handler sets the hand cursor and the tooltip, and a click handler calls `preview_follow_link()`. Anchors such as `#tables` are resolved against a hash table filled while headings are emitted, using the same slug rules as GitHub: lower case, spaces to `-`, punctuation dropped and `-1`, `-2` for duplicates; footnotes are collected by `footnotes.c` during the first pass and emitted after the last block, each with a back link that remembers the offset of every reference. The whole process is measured with `tools/measure.sh`, which opens 25 files, shows each tab once and reports PSS for the window and for `clangd` separately; a regression in the preview usually shows up as a stall while scrolling, so `make test-big` also opens a large Markdown file and records the longest frame. When a preview opens, `open_preview()` looks for an existing tab that shows the same path and switches to it instead of creating a second one; the file is read with `g_file_load_contents_async()` so that a slow disk never blocks the main loop. Then md4c walks the text once and calls `enter_block()`, `leave_block()`, `enter_span()`, `leave_span()` and `text()` in document order; each callback appends to a `GtkTextBuffer` through `gtk_text_buffer_insert_with_tags()` with tags such as `bold`, `italic`, `code` and `link`. Inline code is not drawn with a background tag because a tag background fills the whole line height; instead `view.c` collects `CodeSpan` ranges and paints rounded rectangles in `snapshot_layer()`; the rectangles are computed from `gtk_text_view_get_iter_location()` for the start and end of every span, and a span that wraps is split into one rectangle per display line. Tables are laid out by `table.c`: every cell becomes a `PangoLayout`, column widths are found from the widest unbreakable word and the natural width, and the remaining space is shared in proportion; when the window is resized, the preview does not re-parse the Markdown; it only re-measures the tables and invalidates the code span cache with `preview_relayout()`. Math is handled in `math.c`, which turns a TeX subset into a small box tree with `\frac`, `\sqrt`, `^`, `_`, `\sum`, `\int` and matrix environments and renders it to a `GdkTexture`; the texture is inserted with `gtk_text_buffer_insert_paintable()` and baseline-aligned by shifting it with the `rise` property of a tag. Images go through `images.c`, which loads PNG and JPEG with `gdk_texture_new_from_file()` and SVG with librsvg, scaled to the column width or to the `width` attribute of an `<img>` tag; links store their target in a `Link` record with `start`, `end`, `url` and `title`; a motion handler sets the hand cursor and the tooltip, and a click handler calls `preview_follow_link()`. Anchors such as `#tables` are resolved against a hash table filled while headings are emitted, using the same slug rules as GitHub: lower case, spaces to `-`, punctuation dropped and `-1`, `-2` for duplicates; footnotes are collected by `footnotes.c` during the first pass and emitted after the last block, each with a back link that remembers the offset of every reference. The whole process is measured with `tools/measure.sh`, which opens 25 files, shows each tab once and reports PSS for the window and for `clangd` separately; a regression in the preview usually shows up as a stall while scrolling, so `make test-big` also opens a large Markdown file and records the longest frame. When a preview opens, `open_preview()` looks for an existing tab that shows the same path and switches to it instead of creating a second one; the file is read with `g_file_load_contents_async()` so that a slow disk never blocks the main loop. Then md4c walks the text once and calls `enter_block()`, `leave_block()`, `enter_span()`, `leave_span()` and `text()` in document order; each callback appends to a `GtkTextBuffer` through `gtk_text_buffer_insert_with_tags()` with tags such as `bold`, `italic`, `code` and `link`. Inline code is not drawn with a background tag because a tag background fills the whole line height; instead `view.c` collects `CodeSpan` ranges and paints rounded rectangles in `snapshot_layer()`; the rectangles are computed from `gtk_text_view_get_iter_location()` for the start and end of every span, and a span that wraps is split into one rectangle per display line.

[Back to top](#top)

---

## Selection tests

*Check: everything selectable is selected with a visible highlight; copied text matches what is
described below. Paste into an editor tab (<kbd>Ctrl</kbd>+<kbd>N</kbd>, then <kbd>Ctrl</kbd>+<kbd>V</kbd>)
to compare.*

Use this small block as the target:

The selection starts in this paragraph, which has **bold**, *italic* and `inline code` in it.

```c
int selected = 1;  /* a code block */
```

| Left | Right |
|------|------:|
| cell one | cell two |
| a cell whose text is long enough to wrap onto at least two lines inside its narrow column | 2 |

- list item one
- list item two

> A quote at the end of the selection.

Instructions and expected results:

1. **Drag across blocks.** Press the mouse in the word "selection" in the first paragraph above and drag
   down to the end of the quote. Copy with <kbd>Ctrl</kbd>+<kbd>C</kbd>.
   *Expected:* the paragraph text without Markdown markers; then `int selected = 1;  /* a code block */`
   on its own line; then the table as `Left⇥Right`, `cell one⇥cell two`, and the long cell's text on one
   line (no line break inside the cell) followed by `⇥2`; then `list item one` and `list item two` (with
   or without a bullet character, but on separate lines); then the quote's text.
2. **Select all.** Click into the preview and press <kbd>Ctrl</kbd>+<kbd>A</kbd>.
   *Expected:* the whole document is highlighted; <kbd>Ctrl</kbd>+<kbd>C</kbd> copies it all; images and
   math do not break the copy.
3. **Double-click in inline code.** Double-click the word `inline` inside `inline code` above.
   *Expected:* only the word `inline` is selected.
4. **Triple-click a table row.** Triple-click `cell one`.
   *Expected:* the whole row (or at least the whole cell) is selected; copying gives `cell one⇥cell two`
   or `cell one`.
5. **Select inside a wrapped cell.** Drag from "long" to "lines" in the long cell.
   *Expected:* the highlight follows the wrapped lines inside the cell and stays inside its column; the
   copy is `long enough to wrap onto at least two lines` with no tab or newline.
6. **Shift+click extend.** Click before "list item one", then <kbd>Shift</kbd>+click after "two".
   *Expected:* both list items are selected.
7. **Keyboard selection.** Click in a paragraph and use <kbd>Shift</kbd>+arrows,
   <kbd>Shift</kbd>+<kbd>End</kbd>, <kbd>Ctrl</kbd>+<kbd>Shift</kbd>+<kbd>End</kbd>.
   *Expected:* the selection grows as in a read-only text view; no text can be typed or deleted.
8. **Selection across a footnote reference and a link.** Select "Markdown with md4c" in the
   [Footnotes](#footnotes) section including the superscript.
   *Expected:* the copy contains the reference number (for example `md4c1`) or nothing extra, never
   garbage characters.

[Back to top](#top)

---

## Interactive points

*Check: each point below behaves as its "Expected" line says.*

- **Jump within the document.** Click [go to Math](#math), then [go to the 40-row table](#a-40-row-table).
  *Expected:* the preview scrolls so the heading is at the top.
- **Back to top.** Click [Back to top](#top). *Expected:* the title of this document is at the top.
- **Footnote and back link.** Click this reference[^interactive], then click the ↩ in the note.
  *Expected:* the view jumps to the note at the end, then back to this line.
- **details.** Open and close the summary below.

  <details>
  <summary>Toggle me</summary>

  Now you see me. Click the summary again to hide this text.

  </details>

  *Expected:* the content appears and disappears; the text below moves accordingly.
- **Tooltip.** Hover [this link with a title](https://example.com "Tooltip: the link title") for a
  second. *Expected:* a tooltip shows "Tooltip: the link title"; the pointer becomes a hand over links.
- **Local file.** Click [assets/linked.md](assets/linked.md).
  *Expected:* `linked.md` opens in t-code (a tab), and its own link leads back here.
- **Web link.** Click [example.com](https://example.com).
  *Expected:* the default browser opens the page; the preview stays where it was.
- **Task checkboxes.** Click a checkbox in [Task lists](#task-lists).
  *Expected:* nothing changes; the file is not modified (checkboxes are display only).
- **Zoom.** Press <kbd>Ctrl</kbd>+<kbd>=</kbd> three times, <kbd>Ctrl</kbd>+<kbd>-</kbd> once and
  <kbd>Ctrl</kbd>+<kbd>0</kbd>.
  *Expected:* text, code, tables, math and images grow and shrink together; tables re-wrap; inline code
  backgrounds stay aligned with their text; <kbd>Ctrl</kbd>+<kbd>0</kbd> restores the default size.
- **Live update.** Open this file in an editor next to the preview, change a word in this line and save.
  *Expected:* the preview updates without jumping back to the top.
- **Theme.** Switch between a dark and a light color theme.
  *Expected:* the preview restyles: text, code highlighting, tables, alerts and the `<picture>` image in
  [HTML](#html) all follow the theme.

[^interactive]: This is the interactive footnote. Click ↩ to go back to the Interactive points section.

[Back to top](#top)

---

## Stress section

*Check: scrolling through the 30 generated subsections below (with the scroll wheel, Page Down held
down and by dragging the scrollbar) is smooth, with no visible stalls or blank areas; every table and
code block is drawn; jumping here from the [table of contents](#table-of-contents) is instant; zooming
while scrolled down keeps the position roughly in place.*

### Stress 01: stage 1 in c

Stage 1 multiplies its input by **6**, adds `1` and clamps the result to `1000`.

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 6 + 1` | 1 | no |
| 1 | `1 * 6 + 1` | 7 | no |
| 10 | `10 * 6 + 1` | 61 | no |
| 100 | `100 * 6 + 1` | 601 | no |
| 250 | `250 * 6 + 1` | 1000 | yes |

```c
static int step_1(int x)
{
  /* stage 1: scale and clamp */
  int y = x * 6 + 1;
  return y > 1000 ? 1000 : y;
}
```

### Stress 02: stage 2 in python

Stage 2 multiplies its input by **7**, adds `2` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in python. See [the previous stage](#stress-01-stage-1-in-c).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 7 + 2` | 2 | no |
| 1 | `1 * 7 + 2` | 9 | no |
| 10 | `10 * 7 + 2` | 72 | no |
| 100 | `100 * 7 + 2` | 702 | no |
| 250 | `250 * 7 + 2` | 1000 | yes |

```python
def step_2(x: int) -> int:
    """Stage 2: scale and clamp."""
    y = x * 7 + 2
    return min(y, 1000)
```

### Stress 03: stage 3 in rust

Stage 3 multiplies its input by **7**, adds `3` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in rust. See [the previous stage](#stress-02-stage-2-in-python).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 7 + 3` | 3 | no |
| 1 | `1 * 7 + 3` | 10 | no |
| 10 | `10 * 7 + 3` | 73 | no |
| 100 | `100 * 7 + 3` | 703 | no |
| 250 | `250 * 7 + 3` | 1000 | yes |

```rust
fn step_3(x: i32) -> i32 {
    // stage 3: scale and clamp
    (x * 7 + 3).min(1000)
}
```

### Stress 04: stage 4 in go

Stage 4 multiplies its input by **9**, adds `4` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in go. See [the previous stage](#stress-03-stage-3-in-rust).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 9 + 4` | 4 | no |
| 1 | `1 * 9 + 4` | 13 | no |
| 10 | `10 * 9 + 4` | 94 | no |
| 100 | `100 * 9 + 4` | 904 | no |
| 250 | `250 * 9 + 4` | 1000 | yes |

```go
func step4(x int) int {
	// stage 4: scale and clamp
	return min(x*9+4, 1000)
}
```

### Stress 05: stage 5 in ts

Stage 5 multiplies its input by **3**, adds `5` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in ts. See [the previous stage](#stress-04-stage-4-in-go).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 3 + 5` | 5 | no |
| 1 | `1 * 3 + 5` | 8 | no |
| 10 | `10 * 3 + 5` | 35 | no |
| 100 | `100 * 3 + 5` | 305 | no |
| 250 | `250 * 3 + 5` | 755 | no |

```ts
export function step5(x: number): number {
  // stage 5: scale and clamp
  return Math.min(x * 3 + 5, 1000);
}
```

### Stress 06: stage 6 in bash

Stage 6 multiplies its input by **3**, adds `6` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in bash. See [the previous stage](#stress-05-stage-5-in-ts).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 3 + 6` | 6 | no |
| 1 | `1 * 3 + 6` | 9 | no |
| 10 | `10 * 3 + 6` | 36 | no |
| 100 | `100 * 3 + 6` | 306 | no |
| 250 | `250 * 3 + 6` | 756 | no |

```bash
step_6() {
  # stage 6: scale and clamp
  local y=$(( $1 * 3 + 6 ))
  (( y > 1000 )) && y=1000
  echo "$y"
}
```

### Stress 07: stage 7 in c

Stage 7 multiplies its input by **9**, adds `7` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in c. See [the previous stage](#stress-06-stage-6-in-bash).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 9 + 7` | 7 | no |
| 1 | `1 * 9 + 7` | 16 | no |
| 10 | `10 * 9 + 7` | 97 | no |
| 100 | `100 * 9 + 7` | 907 | no |
| 250 | `250 * 9 + 7` | 1000 | yes |

```c
static int step_7(int x)
{
  /* stage 7: scale and clamp */
  int y = x * 9 + 7;
  return y > 1000 ? 1000 : y;
}
```

### Stress 08: stage 8 in python

Stage 8 multiplies its input by **9**, adds `8` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in python. See [the previous stage](#stress-07-stage-7-in-c).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 9 + 8` | 8 | no |
| 1 | `1 * 9 + 8` | 17 | no |
| 10 | `10 * 9 + 8` | 98 | no |
| 100 | `100 * 9 + 8` | 908 | no |
| 250 | `250 * 9 + 8` | 1000 | yes |

```python
def step_8(x: int) -> int:
    """Stage 8: scale and clamp."""
    y = x * 9 + 8
    return min(y, 1000)
```

### Stress 09: stage 9 in rust

Stage 9 multiplies its input by **9**, adds `9` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in rust. See [the previous stage](#stress-08-stage-8-in-python).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 9 + 9` | 9 | no |
| 1 | `1 * 9 + 9` | 18 | no |
| 10 | `10 * 9 + 9` | 99 | no |
| 100 | `100 * 9 + 9` | 909 | no |
| 250 | `250 * 9 + 9` | 1000 | yes |

```rust
fn step_9(x: i32) -> i32 {
    // stage 9: scale and clamp
    (x * 9 + 9).min(1000)
}
```

### Stress 10: stage 10 in go

Stage 10 multiplies its input by **9**, adds `10` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in go. See [the previous stage](#stress-09-stage-9-in-rust).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 9 + 10` | 10 | no |
| 1 | `1 * 9 + 10` | 19 | no |
| 10 | `10 * 9 + 10` | 100 | no |
| 100 | `100 * 9 + 10` | 910 | no |
| 250 | `250 * 9 + 10` | 1000 | yes |

```go
func step10(x int) int {
	// stage 10: scale and clamp
	return min(x*9+10, 1000)
}
```

### Stress 11: stage 11 in ts

Stage 11 multiplies its input by **6**, adds `11` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in ts. See [the previous stage](#stress-10-stage-10-in-go).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 6 + 11` | 11 | no |
| 1 | `1 * 6 + 11` | 17 | no |
| 10 | `10 * 6 + 11` | 71 | no |
| 100 | `100 * 6 + 11` | 611 | no |
| 250 | `250 * 6 + 11` | 1000 | yes |

```ts
export function step11(x: number): number {
  // stage 11: scale and clamp
  return Math.min(x * 6 + 11, 1000);
}
```

### Stress 12: stage 12 in bash

Stage 12 multiplies its input by **3**, adds `12` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in bash. See [the previous stage](#stress-11-stage-11-in-ts).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 3 + 12` | 12 | no |
| 1 | `1 * 3 + 12` | 15 | no |
| 10 | `10 * 3 + 12` | 42 | no |
| 100 | `100 * 3 + 12` | 312 | no |
| 250 | `250 * 3 + 12` | 762 | no |

```bash
step_12() {
  # stage 12: scale and clamp
  local y=$(( $1 * 3 + 12 ))
  (( y > 1000 )) && y=1000
  echo "$y"
}
```

### Stress 13: stage 13 in c

Stage 13 multiplies its input by **4**, adds `13` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in c. See [the previous stage](#stress-12-stage-12-in-bash).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 4 + 13` | 13 | no |
| 1 | `1 * 4 + 13` | 17 | no |
| 10 | `10 * 4 + 13` | 53 | no |
| 100 | `100 * 4 + 13` | 413 | no |
| 250 | `250 * 4 + 13` | 1000 | yes |

```c
static int step_13(int x)
{
  /* stage 13: scale and clamp */
  int y = x * 4 + 13;
  return y > 1000 ? 1000 : y;
}
```

### Stress 14: stage 14 in python

Stage 14 multiplies its input by **3**, adds `14` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in python. See [the previous stage](#stress-13-stage-13-in-c).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 3 + 14` | 14 | no |
| 1 | `1 * 3 + 14` | 17 | no |
| 10 | `10 * 3 + 14` | 44 | no |
| 100 | `100 * 3 + 14` | 314 | no |
| 250 | `250 * 3 + 14` | 764 | no |

```python
def step_14(x: int) -> int:
    """Stage 14: scale and clamp."""
    y = x * 3 + 14
    return min(y, 1000)
```

### Stress 15: stage 15 in rust

Stage 15 multiplies its input by **7**, adds `15` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in rust. See [the previous stage](#stress-14-stage-14-in-python).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 7 + 15` | 15 | no |
| 1 | `1 * 7 + 15` | 22 | no |
| 10 | `10 * 7 + 15` | 85 | no |
| 100 | `100 * 7 + 15` | 715 | no |
| 250 | `250 * 7 + 15` | 1000 | yes |

```rust
fn step_15(x: i32) -> i32 {
    // stage 15: scale and clamp
    (x * 7 + 15).min(1000)
}
```

### Stress 16: stage 16 in go

Stage 16 multiplies its input by **6**, adds `16` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in go. See [the previous stage](#stress-15-stage-15-in-rust).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 6 + 16` | 16 | no |
| 1 | `1 * 6 + 16` | 22 | no |
| 10 | `10 * 6 + 16` | 76 | no |
| 100 | `100 * 6 + 16` | 616 | no |
| 250 | `250 * 6 + 16` | 1000 | yes |

```go
func step16(x int) int {
	// stage 16: scale and clamp
	return min(x*6+16, 1000)
}
```

### Stress 17: stage 17 in ts

Stage 17 multiplies its input by **9**, adds `17` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in ts. See [the previous stage](#stress-16-stage-16-in-go).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 9 + 17` | 17 | no |
| 1 | `1 * 9 + 17` | 26 | no |
| 10 | `10 * 9 + 17` | 107 | no |
| 100 | `100 * 9 + 17` | 917 | no |
| 250 | `250 * 9 + 17` | 1000 | yes |

```ts
export function step17(x: number): number {
  // stage 17: scale and clamp
  return Math.min(x * 9 + 17, 1000);
}
```

### Stress 18: stage 18 in bash

Stage 18 multiplies its input by **4**, adds `18` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in bash. See [the previous stage](#stress-17-stage-17-in-ts).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 4 + 18` | 18 | no |
| 1 | `1 * 4 + 18` | 22 | no |
| 10 | `10 * 4 + 18` | 58 | no |
| 100 | `100 * 4 + 18` | 418 | no |
| 250 | `250 * 4 + 18` | 1000 | yes |

```bash
step_18() {
  # stage 18: scale and clamp
  local y=$(( $1 * 4 + 18 ))
  (( y > 1000 )) && y=1000
  echo "$y"
}
```

### Stress 19: stage 19 in c

Stage 19 multiplies its input by **2**, adds `19` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in c. See [the previous stage](#stress-18-stage-18-in-bash).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 2 + 19` | 19 | no |
| 1 | `1 * 2 + 19` | 21 | no |
| 10 | `10 * 2 + 19` | 39 | no |
| 100 | `100 * 2 + 19` | 219 | no |
| 250 | `250 * 2 + 19` | 519 | no |

```c
static int step_19(int x)
{
  /* stage 19: scale and clamp */
  int y = x * 2 + 19;
  return y > 1000 ? 1000 : y;
}
```

### Stress 20: stage 20 in python

Stage 20 multiplies its input by **5**, adds `20` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in python. See [the previous stage](#stress-19-stage-19-in-c).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 5 + 20` | 20 | no |
| 1 | `1 * 5 + 20` | 25 | no |
| 10 | `10 * 5 + 20` | 70 | no |
| 100 | `100 * 5 + 20` | 520 | no |
| 250 | `250 * 5 + 20` | 1000 | yes |

```python
def step_20(x: int) -> int:
    """Stage 20: scale and clamp."""
    y = x * 5 + 20
    return min(y, 1000)
```

### Stress 21: stage 21 in rust

Stage 21 multiplies its input by **7**, adds `21` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in rust. See [the previous stage](#stress-20-stage-20-in-python).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 7 + 21` | 21 | no |
| 1 | `1 * 7 + 21` | 28 | no |
| 10 | `10 * 7 + 21` | 91 | no |
| 100 | `100 * 7 + 21` | 721 | no |
| 250 | `250 * 7 + 21` | 1000 | yes |

```rust
fn step_21(x: i32) -> i32 {
    // stage 21: scale and clamp
    (x * 7 + 21).min(1000)
}
```

### Stress 22: stage 22 in go

Stage 22 multiplies its input by **4**, adds `22` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in go. See [the previous stage](#stress-21-stage-21-in-rust).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 4 + 22` | 22 | no |
| 1 | `1 * 4 + 22` | 26 | no |
| 10 | `10 * 4 + 22` | 62 | no |
| 100 | `100 * 4 + 22` | 422 | no |
| 250 | `250 * 4 + 22` | 1000 | yes |

```go
func step22(x int) int {
	// stage 22: scale and clamp
	return min(x*4+22, 1000)
}
```

### Stress 23: stage 23 in ts

Stage 23 multiplies its input by **2**, adds `23` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in ts. See [the previous stage](#stress-22-stage-22-in-go).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 2 + 23` | 23 | no |
| 1 | `1 * 2 + 23` | 25 | no |
| 10 | `10 * 2 + 23` | 43 | no |
| 100 | `100 * 2 + 23` | 223 | no |
| 250 | `250 * 2 + 23` | 523 | no |

```ts
export function step23(x: number): number {
  // stage 23: scale and clamp
  return Math.min(x * 2 + 23, 1000);
}
```

### Stress 24: stage 24 in bash

Stage 24 multiplies its input by **6**, adds `24` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in bash. See [the previous stage](#stress-23-stage-23-in-ts).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 6 + 24` | 24 | no |
| 1 | `1 * 6 + 24` | 30 | no |
| 10 | `10 * 6 + 24` | 84 | no |
| 100 | `100 * 6 + 24` | 624 | no |
| 250 | `250 * 6 + 24` | 1000 | yes |

```bash
step_24() {
  # stage 24: scale and clamp
  local y=$(( $1 * 6 + 24 ))
  (( y > 1000 )) && y=1000
  echo "$y"
}
```

### Stress 25: stage 25 in c

Stage 25 multiplies its input by **3**, adds `25` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in c. See [the previous stage](#stress-24-stage-24-in-bash).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 3 + 25` | 25 | no |
| 1 | `1 * 3 + 25` | 28 | no |
| 10 | `10 * 3 + 25` | 55 | no |
| 100 | `100 * 3 + 25` | 325 | no |
| 250 | `250 * 3 + 25` | 775 | no |

```c
static int step_25(int x)
{
  /* stage 25: scale and clamp */
  int y = x * 3 + 25;
  return y > 1000 ? 1000 : y;
}
```

### Stress 26: stage 26 in python

Stage 26 multiplies its input by **6**, adds `26` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in python. See [the previous stage](#stress-25-stage-25-in-c).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 6 + 26` | 26 | no |
| 1 | `1 * 6 + 26` | 32 | no |
| 10 | `10 * 6 + 26` | 86 | no |
| 100 | `100 * 6 + 26` | 626 | no |
| 250 | `250 * 6 + 26` | 1000 | yes |

```python
def step_26(x: int) -> int:
    """Stage 26: scale and clamp."""
    y = x * 6 + 26
    return min(y, 1000)
```

### Stress 27: stage 27 in rust

Stage 27 multiplies its input by **7**, adds `27` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in rust. See [the previous stage](#stress-26-stage-26-in-python).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 7 + 27` | 27 | no |
| 1 | `1 * 7 + 27` | 34 | no |
| 10 | `10 * 7 + 27` | 97 | no |
| 100 | `100 * 7 + 27` | 727 | no |
| 250 | `250 * 7 + 27` | 1000 | yes |

```rust
fn step_27(x: i32) -> i32 {
    // stage 27: scale and clamp
    (x * 7 + 27).min(1000)
}
```

### Stress 28: stage 28 in go

Stage 28 multiplies its input by **4**, adds `28` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in go. See [the previous stage](#stress-27-stage-27-in-rust).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 4 + 28` | 28 | no |
| 1 | `1 * 4 + 28` | 32 | no |
| 10 | `10 * 4 + 28` | 68 | no |
| 100 | `100 * 4 + 28` | 428 | no |
| 250 | `250 * 4 + 28` | 1000 | yes |

```go
func step28(x int) int {
	// stage 28: scale and clamp
	return min(x*4+28, 1000)
}
```

### Stress 29: stage 29 in ts

Stage 29 multiplies its input by **7**, adds `29` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in ts. See [the previous stage](#stress-28-stage-28-in-go).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 7 + 29` | 29 | no |
| 1 | `1 * 7 + 29` | 36 | no |
| 10 | `10 * 7 + 29` | 99 | no |
| 100 | `100 * 7 + 29` | 729 | no |
| 250 | `250 * 7 + 29` | 1000 | yes |

```ts
export function step29(x: number): number {
  // stage 29: scale and clamp
  return Math.min(x * 7 + 29, 1000);
}
```

### Stress 30: stage 30 in bash

Stage 30 multiplies its input by **5**, adds `30` and clamps the result to `1000`; the table lists a few inputs and the expected outputs, and the code shows the same function in bash. See [the previous stage](#stress-29-stage-29-in-ts).

| Input | Computation | Output | Clamped |
|------:|-------------|-------:|:-------:|
| 0 | `0 * 5 + 30` | 30 | no |
| 1 | `1 * 5 + 30` | 35 | no |
| 10 | `10 * 5 + 30` | 80 | no |
| 100 | `100 * 5 + 30` | 530 | no |
| 250 | `250 * 5 + 30` | 1000 | yes |

```bash
step_30() {
  # stage 30: scale and clamp
  local y=$(( $1 * 5 + 30 ))
  (( y > 1000 )) && y=1000
  echo "$y"
}
```

[Back to top](#top)

---

*End of the test document. If every check passed, the preview is in good shape.*
