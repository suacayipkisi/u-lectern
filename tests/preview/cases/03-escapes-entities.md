# Escapes and entities

Backslash escapes: \*not italic\*, \_not italic\_, \`not code\`, \# not a heading, \[not a link\](x), \<not a tag\>, \\ one backslash.

Entities: &amp; &lt; &gt; &quot; &copy; &reg; &trade; &nbsp;(nbsp) &mdash; &ndash; &hellip; &euro; &pound; &yen; &frac12; &rarr; &hearts;

Numeric: &#35; &#x2603; &#128512; &#xA9;

Invalid entities stay as text: &notanentity; &#xZZ; & alone.

Entities inside code stay literal: `&amp; &lt;`

```
&copy; in a code block stays &copy;
```

Typographic characters typed directly: “quotes” ‘single’ — – … © ™ ° ± × ÷
