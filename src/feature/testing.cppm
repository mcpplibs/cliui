// What a person sees of a program's output, for its tests (feature `testing`). `Terminal` reads the bytes a program wrote
// at a terminal of some size and holds the rows that stand there then; `faults` says what no person should be shown; `text`
// is for a test to compare, and `svg` is the picture, which a browser shows and whoever reviews a change looks at.
//
// It runs nothing: a program is run by whoever has a terminal to give it. Drawing alone needs none, since every `draw` of
// this library is a function of the room (`room`).
export module mcpplibs.cliui.testing;

import std;
import mcpplibs.cliui.prose;
import mcpplibs.cliui.screen;

export namespace mcpplibs::cliui::testing {

struct Colour {
    std::uint8_t red { 0 }, green { 0 }, blue { 0 };
    bool operator==(const Colour&) const = default;
};
struct Style {
    std::optional<Colour> text, behind;    // nullopt: the terminal's own
    bool strong { false }, faint { false }, underlined { false };
    bool operator==(const Style&) const = default;
};
struct Cell {
    std::string character { " " };         // empty: the second column of a wide one
    Style style {};
};

struct Fault {
    enum class What : std::uint8_t {
        broken,       // the terminal had to break the row, which was wider than the window
        cursor,       // the cursor was hidden and is not shown again
        unknown       // a control sequence this does not read, which other terminals may not either
    };
    What what {};
    std::size_t row { 0 };                 // from 0; of `broken`
    std::string text;                      // the row, or the sequence
};

class Terminal {
public:
    explicit Terminal(int columns, int rows = 40);
    ~Terminal();
    Terminal(Terminal&&) noexcept;
    Terminal& operator=(Terminal&&) noexcept;

    // What was written. How it is cut into calls changes nothing.
    void wrote(std::string_view bytes);

    int columns() const;
    // All rows there were, those that have left the window at the top as well; without the empty ones at the end.
    const std::vector<std::vector<Cell>>& rows() const;
    // The same as text: no colour, and no space at the end of a row.
    std::string text() const;
    std::vector<Fault> faults() const;

private:
    struct State;
    std::unique_ptr<State> state_;
};

// The picture. `title` stands above it: the command, and the window it was in.
std::string svg(const Terminal& terminal, std::string_view title);
// `row 3 is wider than the window: ...`, a line for each; empty where there is none.
std::string line_of(const std::vector<Fault>& faults);

// The room of a person's terminal of that many columns, in colour: what `draw` is given for a test.
screen::Room room(int columns);
// What stands at such a terminal once that is written: each newline begins the next row, as a system's terminals have it.
Terminal shown(std::string_view drawn, int columns);

}  // namespace mcpplibs::cliui::testing

module :private;

import mcpplibs.cliui.glyph;
import mcpplibs.cliui.theme;

namespace mcpplibs::cliui::testing {

namespace {

constexpr std::array<Colour, 16> kSixteen{{{40, 42, 54}, {224, 82, 82}, {80, 200, 120}, {229, 192, 80}, {98, 140, 249}, {214, 112, 214}, {86, 182, 194}, {200, 200, 200},
                                           {120, 124, 145}, {255, 110, 110}, {105, 235, 148}, {255, 225, 120}, {140, 170, 255}, {240, 140, 240}, {130, 225, 235}, {255, 255, 255}}};

Colour of_256(int n) {
    if (n < 16) return kSixteen[static_cast<std::size_t>(std::max(n, 0))];
    if (n >= 232) { const auto grey = static_cast<std::uint8_t>(8 + (std::min(n, 255) - 232) * 10); return {grey, grey, grey}; }
    const auto part = [](int v) { return static_cast<std::uint8_t>(v == 0 ? 0 : 55 + v * 40); };
    n -= 16;
    return {part(n / 36), part(n / 6 % 6), part(n % 6)};
}

std::string plain(const std::vector<Cell>& row) {
    std::string out;
    for (const auto& cell : row) out += cell.character;
    out.erase(out.find_last_not_of(' ') + 1);
    return out;
}

std::string escaped(std::string_view text) {
    std::string out;
    for (const char c : text) {
        if (c == '&') out += "&amp;";
        else if (c == '<') out += "&lt;";
        else if (c == '>') out += "&gt;";
        else out += c;
    }
    return out;
}

}  // namespace

struct Terminal::State {
    int width, height;
    std::vector<std::vector<Cell>> lines { 1 };
    std::size_t row { 0 };                  // where the cursor stands, counted from the first row there ever was
    int         column { 0 };
    Style       style {};
    bool        hidden { false };
    std::set<std::size_t> broken;
    std::vector<std::string> unknown;
    std::string held;                       // a character or a sequence that is not whole yet

    std::vector<Cell>& line() {
        if (lines.size() <= row) lines.resize(row + 1);
        return lines[row];
    }
    std::size_t top() const { return lines.size() > static_cast<std::size_t>(height) ? lines.size() - static_cast<std::size_t>(height) : 0; }

    void character(std::string_view one) {
        const int takes = prose::columns(one);
        if (takes == 0) return;
        if (column + takes > width) broken.insert(row), ++row, column = 0;
        auto& at = line();
        if (at.size() < static_cast<std::size_t>(column + takes)) at.resize(static_cast<std::size_t>(column + takes));
        at[static_cast<std::size_t>(column)] = {std::string(one), style};
        if (takes == 2) at[static_cast<std::size_t>(column) + 1] = {{}, style};
        column += takes;
    }

    void looks(const std::vector<int>& how) {
        for (std::size_t i = 0; i < how.size(); ++i) {
            const int n = how[i];
            if (n == 0) style = {};
            else if (n == 1) style.strong = true;
            else if (n == 2) style.faint = true;
            else if (n == 4) style.underlined = true;
            else if (n == 22) style.strong = style.faint = false;
            else if (n == 24) style.underlined = false;
            else if (n >= 30 && n <= 37) style.text = kSixteen[static_cast<std::size_t>(n - 30)];
            else if (n >= 90 && n <= 97) style.text = kSixteen[static_cast<std::size_t>(n - 82)];
            else if (n >= 40 && n <= 47) style.behind = kSixteen[static_cast<std::size_t>(n - 40)];
            else if (n >= 100 && n <= 107) style.behind = kSixteen[static_cast<std::size_t>(n - 92)];
            else if (n == 39) style.text.reset();
            else if (n == 49) style.behind.reset();
            else if ((n == 38 || n == 48) && i + 2 < how.size() && (how[i + 1] == 5 || i + 4 < how.size())) {
                const auto part = [&](std::size_t k) { return static_cast<std::uint8_t>(how[i + k]); };
                (n == 38 ? style.text : style.behind) = how[i + 1] == 5 ? of_256(how[i + 2]) : Colour{part(2), part(3), part(4)};
                i += how[i + 1] == 5 ? 2 : 4;
            } else unknown.push_back(std::format("[{}m", n));
        }
    }

    // `[`, what is between, and the letter that says what it does.
    void control(std::string_view all) {
        const char does = all.back();
        auto between = all.substr(1, all.size() - 2);
        const bool of_its_own = !between.empty() && std::string_view("?>=<").contains(between.front());
        if (of_its_own) between.remove_prefix(1);
        std::vector<int> n;
        for (const auto part : std::views::split(between, ';')) {
            int value = 0;
            for (const char c : part) if (c >= '0' && c <= '9') value = std::min(value * 10 + (c - '0'), 1 << 20);
            n.push_back(value);
        }
        const int first = n.empty() ? 0 : n.front(), most = std::max(first, 1);
        if (of_its_own) {
            if (first == 25 && (does == 'l' || does == 'h')) hidden = does == 'l';
            return;
        }
        switch (does) {
            case 'm': return looks(n);
            case 'A': row -= std::min(row - top(), static_cast<std::size_t>(most)); return;
            case 'B': row += static_cast<std::size_t>(most); line(); return;
            case 'C': column = std::min(column + most, width - 1); return;
            case 'D': column = std::max(column - most, 0); return;
            case 'G': column = std::min(most, width) - 1; return;
            case 'H': row = top() + static_cast<std::size_t>(most) - 1, column = std::min(n.size() > 1 ? std::max(n[1], 1) : 1, width) - 1; line(); return;
            case 'd': row = top() + static_cast<std::size_t>(most) - 1; line(); return;
            case 'X':    // a Windows console says this, and the two above, of what its program wrote as spaces
                for (int at = column; at < column + most && static_cast<std::size_t>(at) < line().size(); ++at) line()[static_cast<std::size_t>(at)] = {};
                return;
            case 'K':
                if (first == 0 && line().size() > static_cast<std::size_t>(column)) line().resize(static_cast<std::size_t>(column));
                if (first == 2) line().clear();
                return;
            case 'J':
                if (first == 0) {
                    if (line().size() > static_cast<std::size_t>(column)) line().resize(static_cast<std::size_t>(column));
                    lines.resize(row + 1);
                } else lines.resize(top()), lines.resize(row + 1);
                return;
            default: unknown.emplace_back(all);
        }
    }

    // How many bytes at the front of `text` were read; 0: more is wanted.
    std::size_t one(std::string_view text) {
        const char c = text.front();
        if (c == '\x1b') {
            if (text.size() < 2) return 0;
            if (text[1] == '[') {
                const auto end = std::ranges::find_if(text.substr(2), [](char at) { return at >= '@' && at <= '~'; });
                if (end == text.substr(2).end()) return 0;
                const auto length = static_cast<std::size_t>(&*end - text.data()) + 1;
                control(text.substr(1, length - 1));
                return length;
            }
            if (text[1] == ']') {    // a title, or where a link leads: nothing of it stands in a row
                const auto bell = text.find('\x07'), close = text.find("\x1b\\", 2);
                if (bell == text.npos && close == text.npos) return 0;
                return bell < close ? bell + 1 : close + 2;
            }
            if (!std::string_view("78=>").contains(text[1])) unknown.emplace_back(text.substr(1, 1));
            return 2;
        }
        if (c == '\n') return ++row, line(), 1;
        if (c == '\r') return column = 0, 1;
        if (c == '\b') return column = std::max(column - 1, 0), 1;
        if (c == '\t') return column = std::min((column / 8 + 1) * 8, width - 1), 1;
        if (static_cast<unsigned char>(c) < 0x20) return 1;
        const auto lead = static_cast<unsigned char>(c);
        const std::size_t length = lead < 0x80 ? 1 : (lead & 0xE0) == 0xC0 ? 2 : (lead & 0xF0) == 0xE0 ? 3 : (lead & 0xF8) == 0xF0 ? 4 : 1;
        if (text.size() < length) return 0;
        character(text.substr(0, length));
        return length;
    }
};

Terminal::Terminal(int columns, int rows) : state_(std::make_unique<State>(std::max(columns, 1), std::max(rows, 1))) {}
Terminal::~Terminal() = default;
Terminal::Terminal(Terminal&&) noexcept = default;
Terminal& Terminal::operator=(Terminal&&) noexcept = default;

void Terminal::wrote(std::string_view bytes) {
    auto& s = *state_;
    s.held += bytes;
    std::string_view rest(s.held);
    while (!rest.empty()) {
        const auto n = s.one(rest);
        if (n == 0) break;
        rest.remove_prefix(n);
    }
    s.held = std::string(rest);
    while (s.lines.size() > s.row + 1 && s.lines.back().empty()) s.lines.pop_back();
}

int Terminal::columns() const { return state_->width; }
const std::vector<std::vector<Cell>>& Terminal::rows() const { return state_->lines; }

std::string Terminal::text() const {
    std::string out;
    for (const auto& row : state_->lines) out += plain(row) + '\n';
    out.erase(out.find_last_not_of('\n') + 1);
    return out.empty() ? out : out + '\n';
}

std::vector<Fault> Terminal::faults() const {
    std::vector<Fault> out;
    for (const auto row : state_->broken) out.push_back({Fault::What::broken, row, row < state_->lines.size() ? plain(state_->lines[row]) : std::string()});
    if (state_->hidden) out.push_back({Fault::What::cursor, 0, {}});
    for (const auto& one : state_->unknown) out.push_back({Fault::What::unknown, 0, one});
    return out;
}

std::string line_of(const std::vector<Fault>& faults) {
    std::string out;
    for (const auto& f : faults) switch (f.what) {
        case Fault::What::broken:  out += std::format("row {} is wider than the window: {}\n", f.row + 1, f.text); break;
        case Fault::What::cursor:  out += "the cursor stays hidden\n"; break;
        case Fault::What::unknown: out += std::format("a sequence that is not read: ESC {}\n", f.text); break;
    }
    return out;
}

std::string svg(const Terminal& terminal, std::string_view title) {
    constexpr int kWide = 9, kHigh = 19, kSide = 10, kHead = 26;
    auto rows = std::span(terminal.rows());
    while (!rows.empty() && plain(rows.back()).empty()) rows = rows.first(rows.size() - 1);
    const int width = terminal.columns() * kWide + 2 * kSide, height = static_cast<int>(rows.size()) * kHigh + kHead + 12;
    const auto colour = [](Colour c) { return std::format("#{:02x}{:02x}{:02x}", c.red, c.green, c.blue); };
    std::string out = std::format("<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"{0}\" height=\"{1}\" viewBox=\"0 0 {0} {1}\" font-size=\"15\" "
                                  "font-family=\"'DejaVu Sans Mono', Menlo, Consolas, 'Noto Sans Mono CJK SC', 'Microsoft YaHei', monospace\" xml:space=\"preserve\">\n"
                                  "<rect width=\"100%\" height=\"100%\" fill=\"#1e1f29\"/><rect width=\"100%\" height=\"{2}\" fill=\"#3b3d4f\"/>"
                                  "<text x=\"{3}\" y=\"18\" fill=\"#c4c6da\">{4}</text>\n",
                                  width, height, kHead, kSide, escaped(title));
    const auto faults = terminal.faults();
    for (std::size_t r = 0; r < rows.size(); ++r) {
        const auto& row = rows[r];
        const int  y    = kHead + 4 + static_cast<int>(r) * kHigh;
        // Cells of one look are written together, each run at its own column, so that no font moves what follows it.
        for (std::size_t from = 0; from < row.size();) {
            std::size_t to = from;
            std::string text;
            for (; to < row.size() && row[to].style == row[from].style; ++to) text += row[to].character;
            const auto& look = row[from].style;
            const int   x = kSide + static_cast<int>(from) * kWide, wide = static_cast<int>(to - from) * kWide;
            if (look.behind) out += std::format("<rect x=\"{}\" y=\"{}\" width=\"{}\" height=\"{}\" fill=\"{}\"/>", x, y, wide, kHigh, colour(*look.behind));
            if (text.find_first_not_of(' ') != text.npos)
                out += std::format("<text x=\"{}\" y=\"{}\" textLength=\"{}\" fill=\"{}\"{}{}{}>{}</text>", x, y + 14, wide, look.text ? colour(*look.text) : "#e1e1e1",
                                   look.strong ? " font-weight=\"bold\"" : "", look.faint ? " opacity=\"0.6\"" : "", look.underlined ? " text-decoration=\"underline\"" : "", escaped(text));
            from = to;
        }
        if (std::ranges::any_of(faults, [&](const Fault& f) { return f.what == Fault::What::broken && f.row == r; }))
            out += std::format("<rect x=\"{}\" y=\"{}\" width=\"5\" height=\"{}\" fill=\"#ff4040\"/>", width - 6, y, kHigh);
        out += '\n';
    }
    return out + "</svg>\n";
}

Terminal shown(std::string_view drawn, int columns) {
    Terminal out(columns);
    for (const auto part : std::views::split(drawn, '\n')) {
        if (part.data() != drawn.data()) out.wrote("\r\n");
        out.wrote(std::string_view(part));
    }
    return out;
}

screen::Room room(int columns) {
    return {.width = columns, .height = 40, .terminal = true, .palette = {theme::Depth::TrueColor}, .icons = glyph::Set::Line};
}

}  // namespace mcpplibs::cliui::testing
