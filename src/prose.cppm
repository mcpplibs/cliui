// Text for a terminal: how wide it is and where it breaks (docs/output.md §4). Pure functions; what
// colour a role has is the theme's, and who writes is the screen's.
export module mcpplibs.cliui.prose;

import std;
import mcpplibs.cliui.glyph;

export namespace mcpplibs::cliui::prose {

// What a piece of text is, by the slots of a theme. `Plain` is the terminal's own colour.
enum class Role { Plain, Accent, Success, Warn, Error, Muted };

struct Span {
    std::string text;
    Role role { Role::Plain };
    bool strong { false };
    bool keep { false };    // stays on one row: a command, a version
};

using Text = std::vector<Span>;

// The text of the spans, without roles.
[[nodiscard]] std::string plain(const Text& text);

// The columns `text` takes: SGR escapes take none, East Asian wide characters two.
[[nodiscard]] int columns(std::string_view text);
[[nodiscard]] int columns(const Text& text);
[[nodiscard]] int widest_word(const Text& text, int most);   // of the words that take no more than `most` columns

// The bytes of the character that starts `text`; 1 for a byte that starts none, 0 for no text.
[[nodiscard]] std::size_t character(std::string_view text);

// At most `width` columns of `text`, a cut said with `…`.
[[nodiscard]] std::string elide(std::string_view text, int width);

// `text` with spaces after it up to `width` columns.
[[nodiscard]] std::string pad(std::string text, int width);

// `text` as rows of at most `first` columns, then `rest` (0: no limit). A break falls at a newline, between
// words, between two Chinese characters where their punctuation allows it, and after a `/` of a path
// that is wider than a row. A word that is wider and is no path stays whole, so that it can be copied.
[[nodiscard]] std::vector<Text> wrap(const Text& text, int first, int rest);

// The columns of the widest word that `wrap` would keep whole.
[[nodiscard]] int widest(const Text& text);

// `wrap` for plain text.
[[nodiscard]] std::vector<std::string> wrap(std::string_view text, int width);

// A qualified name, `ns:name@version` or a part of it: the name stands out, what is around it is quiet, and it stays on
// one row.
[[nodiscard]] Text qualified_name(std::string_view text);

// A sentence with its parts named: a qualified name and what stands in backticks. Everything else is
// `base`.
[[nodiscard]] Text read(std::string_view sentence, Role base = Role::Plain);

// `pattern` with its `{}` replaced by `with`, in order. A caller's wording with the library's values.
[[nodiscard]] std::string fill(std::string_view pattern, std::initializer_list<std::string_view> with);

}  // namespace mcpplibs::cliui::prose

module :private;

namespace mcpplibs::cliui::prose {

namespace {

struct Character {
    char32_t code { 0 };
    std::size_t bytes { 1 };
};

Character decode_(std::string_view s) {
    const auto c = static_cast<unsigned char>(s.front());
    const std::size_t n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    if (n == 1 || n > s.size()) return {c, 1};
    char32_t code = c & (0x7Fu >> n);
    for (std::size_t i = 1; i < n; ++i) code = (code << 6) | (static_cast<unsigned char>(s[i]) & 0x3Fu);
    return {code, n};
}

// East Asian width W and F (UAX #11), by ranges: the scripts, the fullwidth forms and the emoji.
bool wide_(char32_t c) {
    constexpr std::array<std::pair<char32_t, char32_t>, 51> kWide{{
        {0x1100, 0x115F}, {0x231A, 0x231B}, {0x2329, 0x232A}, {0x23E9, 0x23EC}, {0x23F0, 0x23F0}, {0x23F3, 0x23F3},
        {0x25FD, 0x25FE}, {0x2614, 0x2615}, {0x2648, 0x2653}, {0x267F, 0x267F}, {0x2693, 0x2693}, {0x26A1, 0x26A1},
        {0x26AA, 0x26AB}, {0x26BD, 0x26BE}, {0x26C4, 0x26C5}, {0x26CE, 0x26CE}, {0x26D4, 0x26D4}, {0x26EA, 0x26EA},
        {0x26F2, 0x26F3}, {0x26F5, 0x26F5}, {0x26FA, 0x26FA}, {0x26FD, 0x26FD}, {0x2705, 0x2705}, {0x270A, 0x270B},
        {0x2728, 0x2728}, {0x274C, 0x274C}, {0x274E, 0x274E}, {0x2753, 0x2755}, {0x2757, 0x2757}, {0x2795, 0x2797},
        {0x27B0, 0x27B0}, {0x27BF, 0x27BF}, {0x2B1B, 0x2B1C}, {0x2B50, 0x2B50}, {0x2B55, 0x2B55}, {0x2E80, 0x303E},
        {0x3041, 0xA4CF}, {0xA960, 0xA97C}, {0xAC00, 0xD7A3}, {0xF900, 0xFAFF}, {0xFE10, 0xFE19}, {0xFE30, 0xFE6F},
        {0xFF00, 0xFF60}, {0xFFE0, 0xFFE6}, {0x16FE0, 0x18CFF}, {0x1AFF0, 0x1B2FF}, {0x1F004, 0x1F004},
        {0x1F0CF, 0x1F0CF}, {0x1F18E, 0x1F19A}, {0x1F200, 0x1F265}, {0x1F300, 0x3FFFD}}};
    return std::ranges::any_of(kWide, [c](const auto& r) { return c >= r.first && c <= r.second; });
}

int width_of_(char32_t c) {
    if (c < 0x20 || c == 0x7F || (c >= 0x300 && c <= 0x36F) || (c >= 0x200B && c <= 0x200F) || (c >= 0xFE00 && c <= 0xFE0F)) return 0;
    return wide_(c) ? 2 : 1;
}

// What does not begin a row, and what does not end one, in Chinese text.
bool closes_(char32_t c) { return std::u32string_view(U"，。、；：！？）】》」』”’…").contains(c); }
bool opens_(char32_t c) { return std::u32string_view(U"（【《「『“‘").contains(c); }

// What stays together on a row, with the spaces before it.
struct Word {
    int gap { 0 };
    Text parts;
    int width { 0 };
    bool ends { false };    // no word: the text says that the row ends here
};

void append_(Word& word, std::string_view text, const Span& like) {
    if (!word.parts.empty() && word.parts.back().role == like.role && word.parts.back().strong == like.strong
        && word.parts.back().keep == like.keep)
        word.parts.back().text += text;
    else
        word.parts.push_back({std::string(text), like.role, like.strong, like.keep});
    word.width += columns(text);
}

std::vector<Word> words_(const Text& text) {
    std::vector<Word> words;
    int gap = 0;
    bool open = false;        // the next character may go on in the last word
    bool kept = false;        // the character before stays on one row
    char32_t before = 0;
    for (const auto& span : text) {
        for (std::size_t i = 0; i < span.text.size();) {
            const auto c = decode_(std::string_view(span.text).substr(i));
            const auto piece = std::string_view(span.text).substr(i, c.bytes);
            i += c.bytes;
            if (c.code == '\n') {
                words.push_back({.ends = true});
                gap = 0;
                open = false;
                before = ' ';
                kept = false;
                continue;
            }
            if (c.code == ' ' && !span.keep) {
                ++gap;
                open = false;
                before = ' ';
                kept = false;
                continue;
            }
            // Beside Chinese text a row may break, also before what is kept, but never inside it.
            const bool between = (wide_(c.code) || wide_(before)) && !closes_(c.code) && !opens_(before) && !(span.keep && kept);
            if (!open || between) words.push_back({.gap = std::exchange(gap, 0)});
            append_(words.back(), piece, span);
            open = true;
            before = c.code;
            kept = span.keep;
        }
    }
    return words;
}

bool path_(const Word& word) {
    if (word.parts.size() != 1 || word.parts.front().keep) return false;
    const std::string_view t = word.parts.front().text;
    return t.contains('/') && !t.contains("://");
}

// A path wider than a row, in pieces that end after a `/`.
std::vector<Word> pieces_(const Word& word, int first, int rest) {
    std::vector<Word> out;
    std::string_view left = word.parts.front().text;
    int room = first, gap = word.gap;
    while (!left.empty() && columns(left) > room) {
        std::size_t cut = 0;
        for (auto at = left.find('/'); at != std::string_view::npos && columns(left.substr(0, at + 1)) <= room; at = left.find('/', at + 1)) cut = at + 1;
        if (cut == 0 && room < rest) { room = rest; gap = std::max(gap, 1); continue; }   // not one component here: a row of its own
        if (cut == 0) cut = std::min(left.find('/', 1), left.size() - 1) + 1;             // a component wider than a row
        Word piece{.gap = std::exchange(gap, 0)};
        append_(piece, left.substr(0, cut), word.parts.front());
        out.push_back(std::move(piece));
        left.remove_prefix(cut);
        room = rest;
    }
    if (!left.empty()) {
        Word piece{.gap = gap};
        append_(piece, left, word.parts.front());
        out.push_back(std::move(piece));
    }
    return out;
}

// Digits and dots, then what follows a `-` or a `+`: no version of `me@163.com`.
bool version_(std::string_view v) {
    const auto numbers = v.substr(0, v.find_first_of("-+"));
    return !numbers.empty() && std::ranges::all_of(numbers, [](char c) { return c == '.' || (c >= '0' && c <= '9'); });
}

// `ns:name@version`, or `name@1.2.3`, as it can be given back to a command.
bool qualified_(std::string_view w) {
    const auto colon = w.find(':'), at = w.find('@');
    const auto name = colon == std::string_view::npos ? 0 : colon + 1;
    if (colon == 0 || at == std::string_view::npos || at < name + 1 || at + 1 >= w.size()) return false;
    if (name == 0 && !version_(w.substr(at + 1))) return false;
    return std::ranges::all_of(w, [](char c) { return std::isalnum(static_cast<unsigned char>(c)) != 0 || std::string_view(":@._+-").contains(c); });
}

}  // namespace

std::string plain(const Text& text) {
    std::string out;
    for (const auto& span : text) out += span.text;
    return out;
}

int columns(std::string_view text) {
    int total = 0;
    for (std::size_t i = 0; i < text.size();) {
        if (text[i] == '\x1b') {
            const auto end = text.find_first_of("mKJAhl", i + 1);
            i = end == std::string_view::npos ? text.size() : end + 1;
            continue;
        }
        const auto c = decode_(text.substr(i));
        total += width_of_(c.code);
        i += c.bytes;
    }
    return total;
}

int widest_word(const Text& text, int most) {
    int widest = 0;
    for (const auto& word : words_(text))
        if (word.width <= most) widest = std::max(widest, word.width);
    return widest;
}

int columns(const Text& text) {
    int total = 0;
    for (const auto& span : text) total += columns(span.text);
    return total;
}

std::size_t character(std::string_view text) { return text.empty() ? 0 : decode_(text).bytes; }

std::string elide(std::string_view text, int width) {
    if (width <= 0) return {};
    if (columns(text) <= width) return std::string(text);
    std::size_t i = 0;
    for (int used = 0; i < text.size();) {
        const auto c = decode_(text.substr(i));
        used += width_of_(c.code);
        if (used > width - 1) break;
        i += c.bytes;
    }
    auto shown = text.substr(0, i);
    while (shown.ends_with(' ')) shown.remove_suffix(1);
    return std::string(shown) + glyph::ellipsis;
}

std::string pad(std::string text, int width) {
    if (const int w = columns(text); w < width) text.append(static_cast<std::size_t>(width - w), ' ');
    return text;
}

std::vector<Text> wrap(const Text& text, int first, int rest) {
    std::vector<Text> rows(1);
    int limit = first, at = 0;
    const auto begin = [&] {
        rows.emplace_back();
        limit = rest;
        at = 0;
    };
    const auto put = [&](const Word& word) {
        const bool fresh = rows.back().empty();
        const int gap = fresh && rows.size() > 1 ? 0 : word.gap;
        if (limit > 0 && !fresh && at + gap + word.width > limit) {
            begin();
        } else if (gap > 0) {
            rows.back().push_back({std::string(static_cast<std::size_t>(gap), ' ')});
            at += gap;
        }
        rows.back().append_range(word.parts);
        at += word.width;
    };
    for (const auto& word : words_(text)) {
        if (word.ends) { begin(); continue; }
        if (limit > 0 && word.width > rest && path_(word)) {
            for (const auto& piece : pieces_(word, std::max(limit - at - word.gap, 1), rest)) put(piece);
            continue;
        }
        put(word);
    }
    return rows;
}

int widest(const Text& text) {
    int most = 0;
    for (const auto& word : words_(text))
        if (!path_(word)) most = std::max(most, word.width);
    return most;
}

std::vector<std::string> wrap(std::string_view text, int width) {
    std::vector<std::string> out;
    for (const auto line : std::views::split(text, '\n'))
        for (const auto& row : wrap(Text{{std::string(std::string_view(line))}}, width, width)) out.push_back(plain(row));
    return out;
}

Text qualified_name(std::string_view text) {
    const auto at = text.rfind('@'), colon = text.find(':');
    const auto from = colon == std::string_view::npos ? 0 : colon + 1;
    const auto to = at == std::string_view::npos || at < from ? text.size() : at;
    Text out;
    if (from > 0) out.push_back({std::string(text.substr(0, from)), Role::Muted, false, true});
    out.push_back({std::string(text.substr(from, to - from)), Role::Plain, true, true});
    if (to < text.size()) out.push_back({std::string(text.substr(to)), Role::Muted, false, true});
    return out;
}

Text read(std::string_view sentence, Role base) {
    Text out;
    const auto put = [&](std::string_view text, Role role, bool keep) {
        if (text.empty()) return;
        if (!out.empty() && out.back().role == role && out.back().keep == keep) out.back().text += text;
        else out.push_back({std::string(text), role, false, keep});
    };
    const auto ascii = [](char c) { return static_cast<unsigned char>(c) < 0x80; };
    for (std::size_t i = 0; i < sentence.size();) {
        if (sentence[i] == '`')
            if (const auto close = sentence.find('`', i + 1); close != std::string_view::npos) {
                put(sentence.substr(i, close - i + 1), Role::Accent, true);
                i = close + 1;
                continue;
            }
        // A piece: a space or a word. A word of ASCII ends where Chinese text begins, without a space.
        auto end = i + 1;
        while (end < sentence.size() && sentence[end] != ' ' && sentence[end] != '`' && ascii(sentence[end]) == ascii(sentence[i])) ++end;
        const auto word = sentence.substr(i, end - i);
        const auto from = word.find_first_not_of(" (["), last = word.find_last_not_of(" ,;:.)]");
        const auto lead = from == std::string_view::npos ? word.size() : from;
        const auto bare = last == std::string_view::npos || last < lead ? std::string_view{} : word.substr(lead, last + 1 - lead);
        if (qualified_(bare)) {
            put(word.substr(0, lead), base, false);
            out.append_range(qualified_name(bare));
            put(word.substr(lead + bare.size()), base, false);
        } else {
            put(word, base, false);
        }
        i = end;
    }
    return out;
}

std::string fill(std::string_view pattern, std::initializer_list<std::string_view> with) {
    std::string out;
    for (const auto value : with) {
        const auto at = pattern.find("{}");
        if (at == std::string_view::npos) break;
        out += pattern.substr(0, at);
        out += value;
        pattern.remove_prefix(at + 2);
    }
    out += pattern;
    return out;
}

}  // namespace mcpplibs::cliui::prose
