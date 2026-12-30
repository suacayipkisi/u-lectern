# U-Lectern

Claude Code, or Antigravity's agy, in its own terminal, with its answers beside it: Markdown laid out, LaTeX formulas drawn. A window lists
what was done, what allowed it and what came back.

The terminal runs the real `claude`, so everything it can do works as usual. U-Lectern listens through its hooks and
changes none of your settings files.

## Build

Linux (Fedora names):

    sudo dnf install cmake ninja-build gcc gtk4-devel gtksourceview5-devel vte291-gtk4-devel json-glib-devel md4c-devel openssl-devel
    cmake -B build -G Ninja && cmake --build build
    ctest --test-dir build
    sudo cmake --install build

As a package, on Fedora (.rpm), Debian 13 (.deb) or Arch (.pkg.tar.zst); what each needs to build is in
`.github/workflows/release.yml`:

    packaging/linux/build.sh           # the package is in build-package/

Windows, in MSYS2's UCRT64 shell (preview):

    pacman -S mingw-w64-ucrt-x86_64-{gcc,cmake,ninja,pkgconf,gtk4,gtksourceview5,json-glib,md4c,libvterm,openssl}
    cmake -B build -G Ninja && cmake --build build
    packaging/windows/build.sh         # a folder that runs without MSYS2, its zip and, with Inno Setup 6, an installer

A pushed tag `v<version>`, the version in `CMakeLists.txt`, makes a GitHub release with the packages for
Fedora 44 and 45, Debian 13, Arch and Windows (zip and installer).

It needs GCC 14 or newer and a recent Claude Code (tried with 2.1.358).

## Use

    u-lectern                          # in this folder; from the applications menu it asks for one
    u-lectern ~/project --resume       # what follows the folder goes to claude
    u-lectern --agy ~/project          # Antigravity's agy instead

| Key | |
|---|---|
| Ctrl+Shift+A | what was done |
| Ctrl+Shift+H | past conversations, of this folder or all |
| Ctrl+Shift+B | show or hide the answers |
| Ctrl+Shift+O | open another project |
| Ctrl+Shift+S | settings: fonts, themes, where the answers are, what happens at the start |
| Ctrl+Shift++ / - / 0 | text size of the side with the focus |
| Ctrl+Shift+C / V | copy, paste |
| Shift+Enter | a new line in the message |

All other keys go to Claude Code or agy.

## What it sends

One sentence, so that Claude writes formulas instead of plain text: added to the system prompt, or said once when an
earlier conversation goes on (`MATH_PROMPT` in `src/ui/window.c`). The settings can turn it off. Nothing else, to nobody. agy writes formulas by itself: nothing is added.

## agy

agy has no hooks for one session only, so U-Lectern reads the files agy writes: its log and the conversation's
transcript (`~/.gemini/antigravity-cli`). None of its settings change. It is started with `--log-file` and
`--no-server`. An answer shows once it is complete, not while it is written. Tried with agy 1.6.5.

## The access record

Kept in memory until you choose a passphrase in the Access window. After that each session is saved encrypted in
`~/.local/share/u-lectern/`. Read [what it protects and what it does not](docs/threat-model.md) before relying on it;
[the format](docs/ulog-format.md) is documented for reviewers. Your own paths to mark as important go in
`~/.config/u-lectern/watch.txt`, one a line.
