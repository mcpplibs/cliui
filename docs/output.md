# Output

What a program writes for a person or an agent. The source is `src/`; the cases of `tests/` assert what is
said here.

## 1. Two destinations

| Destination | What it gets |
|---|---|
| a person's terminal | icons, colour, rows broken to the window, a region that is drawn again |
| anything else | plain text: whole lines of any length, the symbols `✓ ✗ ⚠ ▸`; no colour, no cursor control, no break |

Standard output and standard error are judged each by itself (`mode::readers`). A stream is a person's unless
one of these holds:

- it is not a terminal in whose foreground the program is;
- the program was told that a program reads: an option, or a variable the program names;
- an option or a configuration asks for the plain form;
- a coding agent started the program, which `mode::agent_variables` tell: `AI_AGENT`,
  `CLAUDE_CODE_CHILD_SESSION`, `CODEX_SANDBOX_NETWORK_DISABLED`, `CURSOR_AGENT`, `GEMINI_CLI`.

An agent changes what is drawn. Whether a question may be asked stays with what was declared.

`NO_COLOR` and `TERM=dumb` take the colour away and nothing else. `CLICOLOR_FORCE` and `FORCE_COLOR` add it to plain
text, whose layout stays. A width that the caller states holds for any destination; `0` is no limit.

The plain text is stable: a script may match it. What a terminal shows is no interface.

## 2. Content and its forms

A block is data. `draw(block, room)` is a pure function of the block and the room: width, height, whether a
person reads it, the colours and the icon set. The same data draws both forms. Only `screen` writes.

The text of a block has no leading space and no symbol of its own. The mark gives the symbol.

## 3. Blocks

| Block | Holds | For |
|---|---|---|
| `Result` | a mark, a sentence, the lines under it | what a command did |
| `Rows` | rows of the same columns, each column with its way to overflow | lists, plans |
| `Fields` | labels and values, in groups | what a thing is, settings, checks |
| `Message` | a mark, a summary, facts, the next commands, remarks | a problem |
| `Choice` | a question, options with a name and a remark, the one the cursor is on | one of several |

The first column of a row is empty, an icon stands in the next two, and text begins at column 4, in every block
and with every icon set. In plain text it begins at column 3, and a heading, which has no strong letters there, at
column 0. A row that continues begins under the text it continues. What qualifies a value (where it is from, what
it was before) stands after it in the quiet colour, and whole on the next row where this one does not hold both.
Commands that follow stand in one column and their purposes in another, where a long one goes on beneath itself; each
purpose stands under its command where the window leaves that column fewer than 24 columns.

A fact there are many of is a list: one row of it that counts the rest, or all of it in columns.

A qualified name is shown one way wherever it is named: in `ns:name@version` and in `name@1.2.3` the name stands out
and what is around it is quiet. `prose::read` finds such names and what stands in backticks in a sentence.

Rows have names over their columns where the values do not say what they are. The names are a row in the quiet
colour, and there is none where there are no rows. In plain text such a table begins at column 0 where no row has a
mark, so that a line can be found by its first word. A list may have a sign (`Rows::sign`), which plain text shows
before each row that has no mark.

A command shows no title that repeats what was typed.

A `Message` may state a word for its mark, such as `error`. Plain text then begins with `error: ` at column 0, which
is what programs search a log for. A terminal shows the mark.

**A choice.** On a person's terminal the options are rows with a cursor. The arrows, `j` and `k` move it and go
round at the ends, Page Up, Page Down, Home and End move it further, Enter chooses, and Esc, `q` and Ctrl-C leave
with nothing chosen. Where there are more options than fit, at most fifteen rows around the cursor are shown, and
under them which row of how many it is on. The rows are gone afterwards, and the caller says what was chosen.

Where no cursor can move (standard output is redirected, or a program reads it) the options are numbered on
standard error, and a question takes the number, the name, or an empty line for the option the choice began at. What
names none is asked again. The end of input chooses nothing.

## 4. Text and icons

**Width.** A character of East Asian width W or F takes two columns, a combining one none, any other one.

**Breaking.** A row breaks between words, between two Chinese characters where their punctuation allows it, and
after a `/` of a path that is wider than a row. A qualified name, a command and what stands in backticks are
never broken or shortened, even where they are wider than the window: they are copied from the screen. A word
that has no place to break stays whole.

**Overflow.** A list has one row for each thing. Where its columns do not fit, those that have a `rank` are left out,
the greatest first, until what stays has the columns it wants (`least`); a column in which no row has anything is left
out as well. What is left out is given where the one thing is shown, and in the plain text, which always has every
column. A column without a rank that does not fit moves to a line of its own, in every row alike, and its name is not
drawn; one that wraps does not fit where a word of it does not and that line would hold the word. The value of a `Field`
that does not fit beside its label stands under it, every value does where most of a block's do not fit, and so does the
remark of a `Result` beside its sentence. A column that is `Cut` or `Shorten` is shortened, which `…` says. The window's
width is the only limit a row has: it leaves the last column free, because a Windows console takes a row that reaches it
for one that goes on in the next. A window of fewer than 25 columns is drawn as 24.

**Compact windows.** A window of fewer than 56 columns, a phone's or a pane, has no form of its own: the same blocks take
the room there is (`compact`).

- A thing in a list takes a line or two, its name first. What has no room beside the names stands on the second line, which
  begins with whatever there is of it: no column is kept free for a value this row does not have. A `Cut` column that
  would have fewer than 24 columns there has the second line, unless it states what it wants.
- A command that is suggested has its line to itself, without an icon before it, and its purpose under it: a finger held on
  the line takes the command. A command wider than the window is left to the terminal, which breaks it without a newline.

**A few wide names.** Names before their descriptions, such as the options of a command, are a column that is `Reach`:
the descriptions stand in one column where that takes no more than two rows above the fewest; else it has the width that
takes the fewest rows, and at most a third of the names are wider. A wider name has its description under it, in the column of the others; one among at least four has it beside itself where the row holds
both. Where more names are wide, or the descriptions have no room, each description stands under its name.

**Colour.** Each role has one meaning. A verdict colours its icon and not its sentence. Nothing is said by
colour alone.

**Icons.** An icon is two columns wide and changes in place as the state does.

| Meaning | `line` | `block` | `ascii` | plain text |
|---|---|---|---|---|
| waiting | `⠐⠂` | `⠤⠤` | `..` | `○` |
| under way | `⠢⠔`, turning | `⠿⠶`, moving | `->` | `↓` |
| done | `⠢⠊` | `⠿⠿` | `ok` | `✓` |
| failed | `⠕⠅` | `⠕⠅` | `xx` | `✗` |
| warning | `⠼⠧` | `⠼⠧` | `!!` | `⚠` |
| the one in effect | `⠶` | `⠶` | `*` | `▸` |
| a command to run, but in a compact window | `⠕` | `⠇` | `>` | `▸` |

The dot sets are braille patterns (U+2800 to U+28FF), whose East Asian width is N: one column in every
terminal. The lowest of the four rows of dots stays empty, so that the icons of two rows that follow each other
do not touch.

The set is the theme's unless the caller chooses one, and `ascii` where the locale's character set is not UTF-8,
`TERM` is `linux`, or the terminal is the console window of Windows, whose font lacks the patterns: one that has
them states `WT_SESSION`, `TERM_PROGRAM`, `ConEmuANSI` or `TERM`. Whether a font has the patterns cannot be asked:
a terminal that shows boxes takes `ascii`.

## 5. The screen

`screen` is the only writer of a person's terminal. A program's other writers (a log) hold
`screen::output_mutex()` for one whole piece of output and call `screen::wrote_elsewhere()`.

**Space.** One blank line stands between two blocks of different kinds, around rows, fields and messages, and
none between results. Output of more than one row has one before it and one after it; a single row has none.
The writer adds it: no text brings its own.

**The region that is drawn again** stands at the bottom, for progress and for what is waited on.

- It appears after 300 ms and is composed ten times a second, and at once where the caller says that it changed
  (`refresh`). An operation that ends sooner shows its result only. After a frame of more than 1 KB, or one that took more
  than 20 ms, the next is composed after twice the time, up to half a second, until they are light again.
- The rows of a run take no more than half of the window, those around them included.
- A composed frame reaches the terminal as the rows that differ from the one before. A row that did not change
  gets no bytes, so what a person has selected in it stays selected. The region is erased and drawn again whole
  after other output, in a window whose size changed, and in one too low to reach its first row. In a window made narrower
  a row stands on as many rows as the terminal has broken it into; xterm and the kernel's console, which cut it, are known
  by `XTERM_VERSION` and `TERM=linux`.
- What is waited on is one row, with the seconds it has stood or, where the caller states when its cause began, the
  seconds since then (`status`).
- What is written meanwhile stands above it. At the end it is gone and the results remain.
- The cursor stays visible, so an interrupted program leaves nothing to restore.

**Questions** stand on standard error: they are not output. Keys are read one at a time (`presses`) with the terminal
in the mode that gives them, for no longer than they are asked for; Ctrl-C is a key then, so the mode is restored on
every way out.

**Progress.**

- A row for each item (waiting, connecting, fetching, fetched, busy, done, failed), at most seven, and under
  them one row for all of them. A row keeps its columns through every state. One that has waited two seconds for its
  source says for how long: `connecting to github.com  4 s`.
- The row for all of them is a bar of twenty cells and its numbers:
  `⣿⣿⣿⣿⣿⣿⣿⣿⣿⣿⡇⠄⠄⠄⠄⠄⠄⠄⠄⠄  52%  3 of 5  39.4 / 75.4 MB  6.1 MB/s  6 s left`. A finished cell is `⣿`,
  the one the work is at `⡇`, a waiting one `⠄`; with `ascii` the bar is `#` and `-`. An animation may stand in
  its place: `chomp`, `stack` or `ions`.
- The share is of what is to be fetched: a file that was here already is no part of it. It counts bytes once
  every size is known, and items until then. One that was shown never goes back.
- The numbers change at most twice a second; a state an item reaches, and an item that comes or goes, are shown
  at once. An icon that turns does so ten times a second.
- Every row fits the window. The time left leaves first, then the speed; a window of fewer than 50 columns has
  the numbers without the bar.
- Where the destination is no terminal there is one line when an item starts and one when it ends.

## 6. Themes and colour

A theme gives colours to nine slots for a dark and for a light background, and names an icon set. The slots are
`accent`, `alt`, `success`, `warn`, `error`, `text`, `muted`, `border`, `surface`; the set is closed. Built in
are `default`, `indigo`, `mono` and `high-contrast`. Every colour of text in them has a contrast of 4.5:1 or
more against `#1E1E1E` and `#FFFFFF`.

A terminal takes 24-bit, 256, 16 or no colour. `COLORTERM` and `TERM` say which; where they say nothing it is
24-bit. Among 256 a colour is the nearest one. Among 16 it is chosen by hue and lightness, so that red arrives
as red and grey as grey. Those 16 are the terminal's own colours, which stand on its background whichever it is; for
more colours the background is asked for once, before the first of them (`Setup::background`).

A theme file (feature `theme-json`) is a partial override: what it does not say is the base's.

```json
{ "name": "my-theme", "icons": "block", "dark": { "accent": "#4FC1FF" }, "light": { "accent": "#0969DA" } }
```

`dark` and `light` fall back independently. A slot that does not exist is reported with the nearest name, a
colour that cannot be read leaves only its slot unchanged, and the theme returned is always usable.

## 7. Help

A page holds, in this order: title and version, a line or more about it, usage, examples (a command and what it is
for), groups of entries (a heading; per entry its syntax, a short tag, what it does), groups of options, and
the commands to go on with. A part that is empty is not drawn. Every heading and sentence is the caller's.

One shape serves every depth of a tree: an overview of the categories with a few entries each, one category
whole, one command. An overview that is to fit a window has its headings beside the entries (`beside`), where they
take no row of their own, as long as the window leaves the descriptions 36 columns.

Where the commands are declared with mcpplibs.cmdline, the feature `cmdline` makes the page from the declaration: the
command the words of the command line reach, its commands under their groups, what it takes, its examples, the related
commands with what they do, and how to see what this level of help leaves out.

The descriptions of a page stand in one column, and one after a syntax much wider than the others under it (§4). In a
narrow window all of them move under their syntax, set in by two. In plain text each entry is one line.

## 8. What a test looks at

The feature `testing` (module `mcpplibs.cliui.testing`) holds a terminal: it reads the bytes a program wrote in a window of
some size and has the rows that stand there then, however they were drawn, erased and drawn again.

| | |
|---|---|
| `Terminal::text` | the rows as text, for a test to compare |
| `Terminal::faults` | what no person should be shown: a row the terminal had to break, a cursor that stays hidden, a sequence that is not read |
| `svg` | the picture, with a mark at each row that was too wide |
| `room`, `shown` | the room of a window of so many columns, and what stands there once a block is drawn in it |

It runs no program: whoever has a terminal to give one passes on what was written. A command is looked at in windows of
several widths, since what is right at 120 columns may be broken at 80. The picture is text, so it needs no font and no
graphics library, and a browser shows it.

```cpp
import mcpplibs.cliui.testing;
auto seen = testing::shown(draw(rows, testing::room(60)), 60);
expect(seen.faults().empty()) << testing::line_of(seen.faults());
```
