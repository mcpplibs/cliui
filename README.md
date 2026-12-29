# cliui

What a command-line program shows a person or an agent, in C++23 modules. Content is declared once and drawn
in two forms: for a person's terminal, and as stable plain text for pipes, files and agents. The rules are
[docs/output.md](docs/output.md). The library comes from [xlings](https://github.com/openxlings/xlings).

```cpp
import std;
import mcpplibs.cliui;

using namespace mcpplibs::cliui;

int main() {
    screen::set_up(screen::detect());
    show(Result{.mark = Mark::Done, .text = prose::read("example:ninja@1.12.1 is installed")}, screen::Kind::Result);
    show(Message{.mark = Mark::Warn, .summary = "the index is a week old",
                 .next = {{"tool update", "renew it"}}}, screen::Kind::Message);
    screen::release();
}
```

| Module `mcpplibs.cliui.` | What it has |
|---|---|
| `glyph` | the symbols of plain text and the icons of a terminal (`line`, `block`, `ascii`) |
| `dots` | a screen of braille dots, the animations of progress, three games |
| `prose` | spans of text with roles, East Asian width, breaking of rows |
| `theme` | roles to colours for 24-bit, 256, 16 or no colour; four built-in themes |
| `mode` | whether a stream's reader is a person or a program |
| `keys` | the keys a person presses, from the bytes of a terminal |
| `screen` | the one writer: the room, the space between blocks, the live region, questions |
| `block` | `Result`, `Rows`, `Fields`, `Message` and `draw(block, room)` |
| `choice` | one of several: rows with a cursor, or numbered where none can move |
| `help` | a help page as data: an overview, a category, a command |
| `progress` | a row for each item and one for all, or one line when an item starts and ends |

`import mcpplibs.cliui;` has them all. The feature `theme-json` adds `mcpplibs.cliui.theme.json`, which reads a
theme from a JSON document. The library has no words of its own: headings, sentences and labels are the caller's.

## Build and test

```sh
mcpp test                              # the cases; no terminal is asked or written to
mcpp test --target x86_64-openkal      # the same as ok images
mcpp run tour                          # each block and a help page at three depths
mcpp run tour -- --choose              # a choice among forty versions
bash tools/lint.sh                     # only the screen writes, and the other rules of the source
```

Apache-2.0.
