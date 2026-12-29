// The glyph table. A glyph is chosen here and nowhere else.
//
// The symbols (✓ ✗ ⚠ ▸ ...) are what a pipe, a file, a log and an agent read: they are part of the
// text. The icons are what a person sees on a terminal: three sets that say the same seven things
// (docs/output.md §4), each icon two columns wide, so that the text of a line does not move when its
// state changes.
//
// The dot sets are braille patterns (U+2800..U+28FF): one icon is a grid of four columns by three rows
// of dots over two characters. The fourth row stays empty, so that the icons of two rows that follow
// each other do not touch. Their East Asian width is N, one column everywhere. Whether a font has
// them cannot be asked, so a person can choose `ascii`.
export module mcpplibs.cliui.glyph;

import std;

export namespace mcpplibs::cliui::glyph {

inline constexpr auto pending     = "\xe2\x97\x8b";   // ○ U+25CB
inline constexpr auto downloading = "\xe2\x86\x93";   // ↓ U+2193
inline constexpr auto extracting  = "\xe2\x96\xbe";   // ▾ U+25BE
inline constexpr auto installing  = "\xe2\x8a\x95";   // ⊕ U+2295
inline constexpr auto done        = "\xe2\x9c\x93";   // ✓ U+2713
inline constexpr auto failed      = "\xe2\x9c\x97";   // ✗ U+2717
inline constexpr auto info        = "\xe2\x80\xba";   // › U+203A
inline constexpr auto arrow       = "\xe2\x96\xb8";   // ▸ U+25B8
inline constexpr auto package     = "\xe2\x97\x86";   // ◆ U+25C6
inline constexpr auto warn        = "\xe2\x9a\xa0";   // ⚠ U+26A0
inline constexpr auto note        = "\xe2\x80\xa2";   // • U+2022
inline constexpr auto bullet      = "\xc2\xb7";       // · U+00B7
inline constexpr auto remedy      = "\xe2\x86\x92";   // → U+2192
inline constexpr auto ellipsis    = "\xe2\x80\xa6";   // … U+2026
inline constexpr auto active      = arrow;            // the one in effect, never said by colour alone

// `<glyph> <text>`.
[[nodiscard]] inline std::string mark(std::string_view g, std::string_view text) {
    return std::string(g) + " " + std::string(text);
}

// ─── Icons for a terminal ──────────────────────────────────

enum class Set { Line, Block, Ascii, Symbols };   // Symbols: the plain text's own, off a terminal
enum class Icon { Wait, Busy, Done, Failed, Warn, Current, Next };   // Current: in effect; Next: a command to run

[[nodiscard]] constexpr std::string_view name(Set s) {
    return s == Set::Line ? "line" : s == Set::Block ? "block" : s == Set::Ascii ? "ascii" : "symbols";
}

[[nodiscard]] constexpr std::optional<Set> set_from_name(std::string_view n) {
    for (const auto s : {Set::Line, Set::Block, Set::Ascii})
        if (n == name(s)) return s;
    return std::nullopt;
}

// The frames of `Busy`: a ring whose gap turns, a wave that passes. None of them is the icon of another
// state, so a still picture says the same.
inline constexpr std::array<std::string_view, 6> line_busy{"⠢⠔", "⠪⠄", "⠪⠁", "⠊⠑", "⠈⠕", "⠠⠕"};
inline constexpr std::array<std::string_view, 4> block_busy{"⠶⠤", "⠿⠶", "⠶⠿", "⠤⠶"};

// `tick` counts tenths of a second.
[[nodiscard]] constexpr std::string_view icon(Set set, Icon what, std::uint64_t tick = 0) {
    if (what == Icon::Busy && set == Set::Line) return line_busy[tick % line_busy.size()];
    if (what == Icon::Busy && set == Set::Block) return block_busy[tick % block_busy.size()];
    constexpr std::array<std::array<std::string_view, 7>, 4> table{{
        // wait   busy  done  failed warn  current next
        {"⠐⠂", "⠢⠔", "⠢⠊", "⠕⠅", "⠼⠧", "⠶ ", "⠕ "},
        {"⠤⠤", "⠶⠤", "⠿⠿", "⠕⠅", "⠼⠧", "⠶ ", "⠇ "},
        {"..", "->", "ok", "xx", "!!", "* ", "> "},
        {pending, downloading, done, failed, warn, arrow, arrow},
    }};
    return table[static_cast<std::size_t>(set)][static_cast<std::size_t>(what)];
}

}  // namespace mcpplibs::cliui::glyph
