# Unclosed HTML

A custom tag block:

<my-instructions>
Follow these <b>steps carefully
<h1>not a real heading
</my-instructions>

This paragraph must be plain text: no bold, no heading size, no leaked style.

An unclosed inline tag in a paragraph: <b>this is bold until the paragraph ends

This next paragraph must be plain again.

A stray closing tag </i> in text and an unknown tag <foo>here</foo>.

<div>
An unclosed <em>em inside a div
</div>

After the div: plain.

## A heading after all of it

Plain text at the end.
