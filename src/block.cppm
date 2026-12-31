// What a person sees is made of these blocks and of nothing else (docs/output.md §3). A block is data;
// `draw` is a pure function of the block and the room it is drawn in, and the screen writes it. A room
// that is no terminal gets the plain text of the same data.
//
// Rows of every block begin at the same two places on a terminal: an icon after the empty first column,
// and text at column 4. The window's width is the only limit a row has.
export module mcpplibs.cliui.block;

import std;
export import mcpplibs.cliui.screen;

export namespace mcpplibs::cliui {

using prose::Role;
using prose::Span;
using prose::Text;
using screen::Room;

enum class Mark { None, Done, Failed, Warn, Current, Next };

// The column text begins at; plain text has three spaces.
[[nodiscard]] inline int text_column(const Room& room) { return room.terminal ? screen::kText : 3; }

// A window this narrow is read a thing to a line or two: a phone's, or a pane beside another.
inline constexpr int kCompact = 56;
[[nodiscard]] inline bool compact(const Room& room) { return room.terminal && room.width > 0 && room.width < kCompact; }

// What a command did, or one statement: a mark, a sentence, the lines under it.
struct Result {
    Mark mark { Mark::None };
    Text text;
    std::vector<Text> details;
    Text remark {};                          // quiet, beside the sentence where the row holds both, else under it
};

// A label and its value, or its values. They stand in one column; in a narrow window, a value that does not
// fit beside its label stands under it. `list` is for facts there are many of: `folded` shows one row of them
// and counts the rest as `more` says, else they stand in columns.
struct Field {
    std::string label;
    Text value;
    Mark mark { Mark::None };
    std::vector<Text> list;
    bool folded { false };
    Text remark;                             // quiet, beside the value where the row holds both, else under it
    std::string more { "… +{}" };            // the caller's words for what a folded list does not show
};
struct Fields {
    Text title;                              // the object these are about, on a row of its own
    Text about;                              // what it is, in a paragraph
    std::vector<std::vector<Field>> groups;  // a blank line between two
};

// Rows of one shape. Where they do not fit, the columns that have a `rank` are left out first, the greatest before the
// others: a list is to be looked over, a thing to a row, and what is left out is given where the one thing is shown.
// A column without a rank that does not fit moves to a line of its own under the row, with those after it, in every row
// alike; so does a `Wrap` one too narrow for a word that such a line holds. What stands on a line of its own in a compact
// window begins where the line does, whatever is left out before it. `Cut` is for a description that is given in full
// elsewhere, and has a line of its own in a compact window that leaves it little; `Shorten` is cut too, but takes a line of its own rather than be left out. `Reach` is for names before
// a description, where a few are much wider than the others: the column has the width that takes the fewest rows, and
// what follows a wider name stands under it, in its own column.
enum class Overflow { Keep, Wrap, Cut, Shorten, Reach };
struct Column {
    Overflow overflow { Overflow::Keep };
    bool right { false };
    int rank { 0 };                          // 0: never left out
    int least { 0 };                         // the columns a `Wrap`, `Cut` or `Shorten` one wants; 0: as its kind has it.
                                             // A `Cut` one that states them stays in its row
};
struct Row {
    std::vector<Text> cells;
    Mark mark { Mark::None };
    std::string heading;                     // a section's name instead of cells; its rows share the columns
    bool across { false };                   // its one cell takes the whole row and no part in the columns
};
struct Rows {
    std::vector<Column> columns;
    std::vector<std::string> header {};      // what each column has, where the values do not say it themselves
    std::vector<Row> rows;
    std::string sign {};                     // of a list, one column wide: in plain text a row without a mark starts with it
    int hang { 0 };                          // how far a column that moved to a line of its own is set in
    int gap { 2 };                           // between two columns
};

// A command to run, and what for.
struct Command {
    std::string command;
    std::string purpose;
};

// A problem or a remark: what, where, the facts, and the commands that follow from it.
struct Message {
    Mark mark { Mark::None };
    std::string summary;
    std::vector<Field> facts;
    std::vector<Command> next;
    std::vector<std::string> remarks;        // sentences about the whole of it
    std::string word {};                     // what plain text says for the mark, such as `error`: programs look for it
};

[[nodiscard]] std::string draw(const Result& block, const Room& room);
[[nodiscard]] std::string draw(const Fields& block, const Room& room);
[[nodiscard]] std::string draw(const Rows& block, const Room& room);
[[nodiscard]] std::string draw(const Message& block, const Room& room);

// Commands in one column (`Overflow::Reach`) and their purposes in another, where a long one goes on beneath itself; or
// each purpose under its command, where the window has no room for a second column. A command is never broken.
// `Mark::Next` puts its icon before each; in a compact window nothing stands on a command's line but the command, which a
// finger held on it then takes whole, and one longer than the rest of the row from the text column on begins before that.
[[nodiscard]] std::string draw(std::span<const Command> commands, const Room& room, Mark mark = Mark::Next);

// The icon of `mark` with what brings the text to its column; spaces for none.
[[nodiscard]] Text lead(Mark mark, const Room& room);

// A name over what follows it. In plain text, which has no strong letters, it begins at column 0.
[[nodiscard]] std::string heading(Text text, const Room& room);

// One line of text behind `lead`, its continuation at the text column (`hang` columns further in).
[[nodiscard]] std::string line(Text lead, const Text& text, const Room& room, int hang = 0);

// The lines of a program's own report behind one mark: each keeps the columns it was written with, and what
// does not fit goes on under its last column, where that stands in the first half of the row, else two columns
// further in than the line, where it is set in.
[[nodiscard]] std::string draw_lines(Mark mark, std::string_view text, const Room& room, Role role = Role::Plain);

// Drawn for `stream` and written to it.
template<typename Block>
void show(const Block& block, screen::Kind kind, screen::Stream stream = screen::Stream::Out) {
    screen::write(stream, kind, draw(block, screen::room(stream)));
}

// A question and what may be typed (`[y/N]`), the cursor left behind it.
[[nodiscard]] std::string draw_question(std::string_view question, std::string_view answers, const Room& room);

// A yes or no question with its default, on standard error: a question is not output. Nothing at the end of
// input: nobody said anything, and it is not for the program to answer. Whether to ask at all is the
// caller's (`mode::Readers::ask`).
[[nodiscard]] std::optional<bool> confirm(std::string_view question, bool default_yes);

}  // namespace mcpplibs::cliui

module :private;

namespace mcpplibs::cliui {

namespace {

constexpr int kGap = 2;             // between two columns
constexpr int kLabelGap = 3;        // between a label and its value
constexpr int kFewRows = 2;         // that a list may take more, for its descriptions to stand in one column
constexpr int kValue = 24;          // a value that does not fit in a column under this stands under its label
constexpr int kDescription = 12;    // a description cut to less says nothing
constexpr int kBesideShort = 16;    // a description of a few words has room beside short names in a compact window

// Text that says nothing takes no row and no room, also where it is a span with no characters in it.
bool says_(const Text& text) { return prose::columns(text) > 0; }

Text spaces_(int n) { return {{std::string(static_cast<std::size_t>(std::max(n, 0)), ' ')}}; }

std::string row_(Text text, const Room& room) {
    while (!text.empty() && text.back().text.find_first_not_of(' ') == std::string::npos) text.pop_back();
    if (!text.empty()) text.back().text.erase(text.back().text.find_last_not_of(' ') + 1);
    return theme::paint(text, room.palette) + "\n";
}

// `text` behind `lead`, its later rows at `hang`.
std::string hung_(Text lead, const Text& text, int hang, const Room& room) {
    const int at = prose::columns(lead), limit = room.width;
    std::string out;
    for (auto& cells : prose::wrap(text, limit > 0 ? std::max(limit - at, 1) : 0, limit > 0 ? std::max(limit - hang, 1) : 0)) {
        lead.append_range(cells);
        out += row_(std::exchange(lead, spaces_(hang)), room);
    }
    return out;
}

glyph::Icon icon_(Mark m) {
    switch (m) {
        case Mark::Done:    return glyph::Icon::Done;
        case Mark::Failed:  return glyph::Icon::Failed;
        case Mark::Warn:    return glyph::Icon::Warn;
        case Mark::Current: return glyph::Icon::Current;
        default:            return glyph::Icon::Next;
    }
}

Role role_(Mark m) {
    switch (m) {
        case Mark::Done:   return Role::Success;
        case Mark::Failed: return Role::Error;
        case Mark::Warn:   return Role::Warn;
        default:           return Role::Accent;
    }
}

int labels_(std::span<const Field> fields) {
    int w = 0;
    for (const auto& f : fields) w = std::max(w, prose::columns(f.label));
    return w;
}

// One row of a list, and how many of it are not shown.
Text folded_(const Field& f, int width) {
    const std::span<const Text> list = f.list;
    Text row;
    std::size_t shown = 0;
    const auto rest = [&](std::size_t after) {
        return after < list.size() ? "  " + prose::fill(f.more, {std::to_string(list.size() - after)}) : std::string();
    };
    for (int used = 0; shown < list.size(); ++shown) {
        used += prose::columns(list[shown]) + (shown > 0 ? kGap : 0);
        if (shown > 0 && width > 0 && used + prose::columns(rest(shown + 1)) > width) break;
        if (shown > 0) row.append_range(spaces_(kGap));
        row.append_range(list[shown]);
    }
    if (shown < list.size()) row.push_back({rest(shown), Role::Muted, false, true});
    return row;
}

// All of a list: one row where that holds it, else columns, which are read along the rows.
std::vector<Text> columns_(std::span<const Text> list, int width) {
    int whole = 0;
    for (const auto& item : list) whole += prose::columns(item) + kGap;
    if (width == 0 || whole - kGap <= width) {
        Text row;
        for (const auto& item : list) {
            if (!row.empty()) row.append_range(spaces_(kGap));
            row.append_range(item);
        }
        return {std::move(row)};
    }
    int widest = 0;
    for (const auto& item : list) widest = std::max(widest, prose::columns(item));
    const auto across = static_cast<std::size_t>(width > 0 ? std::max((width + kGap) / (widest + kGap), 1) : static_cast<int>(list.size()));
    std::vector<Text> rows;
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (i % across == 0) rows.emplace_back();
        rows.back().append_range(list[i]);
        if ((i + 1) % across != 0) rows.back().append_range(spaces_(widest - prose::columns(list[i]) + kGap));
    }
    return rows;
}

int value_column_(int labels, const Room& room) { return text_column(room) + labels + (room.terminal ? kLabelGap : kGap); }

// Whether a value has room beside its label.
bool beside_(const Field& f, int labels, const Room& room) {
    if (room.width == 0) return true;
    const int left = room.width - value_column_(labels, room);
    const Text first = f.list.empty() ? f.value : f.folded ? folded_(f, std::max(left, 1)) : f.list.front();
    // One word that its label leaves no room for, a path or an address, stands whole under the label where it can.
    const bool word = !prose::plain(first).contains(' ') && prose::columns(first) <= room.width - text_column(room) - kGap;
    return prose::columns(first) <= left || (left >= kValue && prose::widest(first) <= left && !word);
}

// A long value stands under its label, among others that stand beside theirs; where most are long, every value does.
bool most_beside_(std::ranges::input_range auto&& fields, int labels, const Room& room) {
    int under = 0, all = 0;
    for (const Field& f : fields) { ++all; under += beside_(f, labels, room) ? 0 : 1; }
    return under * 2 <= all;
}

std::string field_(const Field& f, int labels, bool beside, const Room& room) {
    const int text = text_column(room), column = value_column_(labels, room);
    auto head = lead(f.mark, room);
    const int at = beside ? column : text + kGap;
    std::string out;
    if (beside) head.push_back({prose::pad(f.label, column - text), Role::Muted});
    else { out = hung_(std::move(head), {{f.label, Role::Muted}}, text, room); head = spaces_(at); }
    if (f.list.empty()) {
        const int both = at + prose::columns(f.value) + kLabelGap + prose::columns(f.remark);
        if (!says_(f.remark)) return out + hung_(std::move(head), f.value, at, room);
        if (room.width > 0 && both > room.width) return out + hung_(std::move(head), f.value, at, room) + hung_(spaces_(at), f.remark, at, room);
        auto value = f.value;
        value.append_range(spaces_(kLabelGap));
        value.append_range(f.remark);
        return out + hung_(std::move(head), value, at, room);
    }
    const int width = room.width > 0 ? std::max(room.width - at, 1) : 0;
    for (auto& row : f.folded ? std::vector<Text>(1, folded_(f, width)) : columns_(f.list, width)) {
        head.append_range(row);
        out += row_(std::exchange(head, spaces_(at)), room);
    }
    return out;
}

// The spaces a cell begins with.
int set_in_(const Text& cell) {
    const auto text = prose::plain(cell);
    return static_cast<int>(std::min(text.find_first_not_of(' '), text.size()));
}

// What the cells from `c` on take in one row.
int rest_(const Row& row, std::size_t c, std::size_t n, int gap) {
    int total = -gap;
    for (; c < n && c < row.cells.size(); ++c)
        if (const int width = prose::columns(row.cells[c]); width > 0) total += width + gap;
    return total;
}

// A report's line keeps the columns its caller laid out: what does not fit goes on under its last column,
// when that stands in the first half of the row, else a step further in than the line began.
int hang_(std::string_view text, const Room& room) {
    std::size_t at = 0;
    for (auto run = text.find("  "); run != std::string_view::npos; run = text.find("  ", at)) {
        const auto next = text.find_first_not_of(' ', run);
        if (next == std::string_view::npos) break;
        at = next;
    }
    const int column = prose::columns(text.substr(0, at)), begun = static_cast<int>(std::min(text.find_first_not_of(' '), text.size()));
    return room.width > 0 && column * 2 <= room.width ? column : begun > 0 ? begun + kGap : 0;
}

}  // namespace

Text lead(Mark mark, const Room& room) {
    const int text = text_column(room), margin = room.terminal ? screen::kMargin : 0;
    if (mark == Mark::None) return spaces_(text);
    const std::string icon(glyph::icon(room.icons, icon_(mark)));
    auto out = spaces_(margin);
    out.push_back({icon, role_(mark), mark != Mark::Next && mark != Mark::Current});
    out.append_range(spaces_(std::max(text - margin - prose::columns(icon), 1)));
    return out;
}

std::string heading(Text text, const Room& room) {
    for (auto& span : text) span.strong = span.strong || span.role == Role::Plain;
    return hung_(room.terminal ? lead(Mark::None, room) : Text{}, text, room.terminal ? text_column(room) : 0, room);
}

std::string line(Text lead, const Text& text, const Room& room, int hang) { return hung_(std::move(lead), text, text_column(room) + hang, room); }

std::string draw_lines(Mark mark, std::string_view text, const Room& room, Role role) {
    std::string out;
    auto head = lead(mark, room);
    for (const auto part : std::views::split(text, '\n')) {
        const std::string_view row(part);
        out += line(std::exchange(head, lead(Mark::None, room)), prose::read(row, role), room, hang_(row, room));
    }
    return out;
}

std::string draw(const Result& block, const Room& room) {
    auto text = block.text;
    const bool beside = says_(block.remark) && (room.width == 0
        || text_column(room) + prose::columns(text) + kLabelGap + prose::columns(block.remark) <= room.width);
    if (beside) {
        text.append_range(spaces_(kLabelGap));
        text.append_range(block.remark);
    }
    std::string out = line(lead(block.mark, room), text, room);
    if (!beside && says_(block.remark)) out += line(lead(Mark::None, room), block.remark, room);
    for (const auto& detail : block.details | std::views::filter(says_)) out += line(lead(Mark::None, room), detail, room);
    return out;
}

std::string draw(const Fields& block, const Room& room) {
    const auto indent = lead(Mark::None, room);
    std::string out;
    if (says_(block.title)) out += heading(block.title, room);
    if (says_(block.about)) out += (out.empty() ? "" : "\n") + line(indent, block.about, room);
    int labels = 0;
    for (const auto& group : block.groups) labels = std::max(labels, labels_(group));
    if (!room.terminal) labels = std::max(labels, 12);
    const bool some = most_beside_(block.groups | std::views::join, labels, room);
    for (const auto& group : block.groups) {
        if (group.empty()) continue;
        if (!out.empty()) out += '\n';
        for (const auto& f : group) out += field_(f, labels, some && beside_(f, labels, room), room);
    }
    return out;
}

std::string draw(std::span<const Command> list, const Room& room, Mark mark) {
    if (compact(room)) {
        std::string out;
        for (const auto& [command, purpose] : list) {
            if (command.empty()) { out += line(lead(Mark::None, room), prose::read(purpose), room); continue; }
            // One that fits the window and not the rest of it from the text on begins further out.
            const Text whole{{command, Role::Accent}};
            const int left = room.width - prose::columns(whole);
            auto text = spaces_(left < 0 ? text_column(room) : std::min(left, text_column(room)));
            text.append_range(whole);
            out += row_(std::move(text), room);
            if (!purpose.empty()) out += line(lead(Mark::None, room), {{std::string(kGap, ' ')}, {purpose, Role::Muted}}, room, kGap);
        }
        return out;
    }
    // Under a command with no icon to set it off, its purpose is set in.
    Rows rows{.columns = {{Overflow::Reach}, {Overflow::Wrap}}, .hang = mark == Mark::None ? kGap : 0, .gap = kLabelGap};
    for (const auto& [command, purpose] : list) {
        if (command.empty()) rows.rows.push_back({.cells = {prose::read(purpose)}, .mark = mark, .across = true});
        else rows.rows.push_back({.cells = {{{command, Role::Accent, false, true}}, {{purpose, Role::Muted}}}, .mark = mark});
    }
    return draw(rows, room);
}

std::string draw(const Message& block, const Room& room) {
    const auto indent = lead(Mark::None, room);
    std::string out;
    auto head = block.word.empty() || room.terminal ? lead(block.mark, room) : Text{{block.word + ": "}};
    for (const auto part : std::views::split(block.summary, '\n')) {
        std::string_view text(part);
        const auto hang = static_cast<int>(std::min(text.find_first_not_of(' '), text.size()));
        text.remove_prefix(static_cast<std::size_t>(hang));
        head.append_range(spaces_(hang));
        out += line(std::exchange(head, indent), prose::read(text), room, hang);
    }
    const int labels = labels_(block.facts);
    const bool some = most_beside_(block.facts, labels, room);
    for (const auto& f : block.facts) out += field_(f, labels, some && beside_(f, labels, room), room);
    for (const auto& r : block.remarks | std::views::filter([](const std::string& text) { return !text.empty(); })) out += line(indent, {{r, Role::Muted}}, room);
    // What to do about it stands apart from what is known.
    if (!block.next.empty() && !out.empty() && (compact(room) || !(block.facts.empty() && block.remarks.empty()))) out += '\n';
    return out + draw(std::span<const Command>(block.next), room, Mark::Next);
}

namespace {

// How wide a column that reaches is, standing at `at`, and whether what follows a wider cell may stand beside it.
struct Reach { int width { 0 }; bool beside { false }; };

// The width that takes the fewest rows, with at most a third of the cells wider than it; of two that take as many
// the wider, unless one cell alone makes it more than twice as wide. Nothing: what follows stands under every cell, for that takes fewer rows or there is no
// room for it. `after` is the last column, `between` what the columns between the two take.
std::optional<Reach> reach_(std::span<const Row> rows, std::size_t column, std::size_t after, int at, int between, const Rows& block, int limit) {
    struct Pair { int name, text; const Text* cell; };
    std::vector<Pair> pairs;
    std::set<int> widths;
    int widest = 0;
    for (const auto& row : rows) {
        if (!row.heading.empty() || row.across || column >= row.cells.size()) continue;
        const Text* cell = after < row.cells.size() ? &row.cells[after] : nullptr;
        pairs.push_back({prose::columns(row.cells[column]), cell ? prose::columns(*cell) : 0, cell});
        widest = std::max(widest, pairs.back().text);
        if (pairs.back().text > 0) widths.insert(pairs.back().name);
    }
    const auto lines = [](const Pair& p, int width) { return p.text == 0 ? 0 : static_cast<int>(prose::wrap(*p.cell, width, width).size()); };
    const int stacked = limit == 0 ? 0 : std::max(limit - at - block.hang, 1);
    int fewest = 0, before = 0, narrower = 0;
    for (const auto& p : pairs) fewest += 1 + (limit == 0 ? 1 : lines(p, stacked));
    // What the texts need beside a name: a few words of them, and their widest word whole.
    int least = std::min(widest, limit < kCompact ? kBesideShort : kValue);
    for (const auto& p : pairs) if (limit > 0 && p.cell) least = std::max(least, prose::widest_word(*p.cell, stacked));
    std::optional<Reach> best;
    for (const int width : widths) {
        const int left = limit == 0 ? 0 : limit - at - width - block.gap - between;
        if (limit > 0 && left < least) break;
        const auto wider = static_cast<std::size_t>(std::ranges::count_if(pairs, [&](const Pair& p) { return p.name > width && p.text > 0; }));
        before = std::exchange(narrower, width);
        if (wider * 3 > pairs.size()) continue;   // many: then they are not the few
        const bool beside = wider * 4 <= pairs.size();
        int taken = 0;
        for (const auto& p : pairs) {
            const bool fits = beside && (limit == 0 || at + p.name + block.gap + between + p.text <= limit);
            taken += p.text == 0 ? 1 : p.name <= width || fits ? std::max(p.name <= width ? lines(p, left) : 1, 1) : 1 + lines(p, left);
        }
        const bool alone = best && wider == 0 && width > before * 2 && std::ranges::count(pairs, width, &Pair::name) == 1;
        // Names nearly alike stand in one column with every description beside them, where that takes no more than a few rows.
        const int most = fewest + (wider == 0 && !alone ? kFewRows : 0);
        if (taken < most || (taken == most && !alone)) { fewest = std::min(fewest, taken); best = Reach{width, beside}; }
    }
    return best;
}

}  // namespace

std::string draw(const Rows& block, const Room& room) {
    const auto n = block.columns.size();
    std::vector<int> natural(n, 0), word(n, 0);   // of each column, its widest cell and the widest word a line of its own holds
    // The names of the columns are a row of their own, and there where any other row is.
    std::vector<Row> named;
    if (!block.header.empty() && !block.rows.empty()) {
        named.push_back({.cells = block.header | std::views::transform([](const auto& name) { return Text{{name, Role::Muted}}; }) | std::ranges::to<std::vector>()});
        named.append_range(block.rows);
    }
    const auto& rows = named.empty() ? block.rows : named;
    for (const auto& row : rows)
        for (std::size_t c = 0; !row.across && c < n && c < row.cells.size(); ++c) {
            natural[c] = std::max(natural[c], prose::columns(row.cells[c]));
            word[c] = std::max(word[c], prose::widest_word(row.cells[c], room.width - text_column(room) - block.hang));
        }

    // What each column wants, and which are left out: those nobody has anything in, which a person need not be told, and then by rank.
    const auto least = [&](std::size_t c) {
        const auto& column = block.columns[c];
        if (column.overflow == Overflow::Keep) return natural[c];
        const bool wraps = column.overflow == Overflow::Wrap;
        const int wants = column.least > 0 ? column.least : wraps ? kValue : kDescription;
        return std::min(natural[c], wraps ? std::max(wants, word[c]) : wants);
    };
    if (room.terminal && !named.empty())
        for (std::size_t c = 0; c < n; ++c)
            if (std::ranges::all_of(block.rows, [c](const Row& row) { return row.across || c >= row.cells.size() || prose::columns(row.cells[c]) == 0; })) natural[c] = 0;
    if (room.width > 0)
        for (;;) {
            int wanted = text_column(room) - block.gap;
            std::optional<std::size_t> last;
            for (std::size_t c = 0; c < n; ++c) {
                if (natural[c] == 0) continue;
                wanted += least(c) + block.gap;
                if (block.columns[c].rank > 0 && (!last || block.columns[c].rank >= block.columns[*last].rank)) last = c;
            }
            if (wanted <= room.width || !last) break;
            natural[*last] = 0;
        }

    // Where each column stands, the same in every row: beside the one before it, or on a new line.
    struct Place { int line { 0 }, at { 0 }, width { 0 }; };
    const bool signs = !block.sign.empty() && !room.terminal;
    // In plain text a table is for `grep '^name'` and `cut` as well: where no row has a mark there is nothing to stand beside.
    const bool flush = !room.terminal && !named.empty() && !signs && std::ranges::none_of(rows, [](const Row& row) { return row.mark != Mark::None || !row.heading.empty(); });
    const int limit = room.width, text_at = flush ? 0 : text_column(room);
    const bool packed = compact(room);         // lines of their own are packed, and set in from the name they belong to
    const int hang = packed ? std::max(block.hang, kGap) : block.hang;
    std::vector<Place> place(n);
    const int begin = signs ? 4 : text_at, moved = text_at + hang;
    int line = 0, at = begin, first = begin;   // `first`: where the line being filled began
    std::optional<Reach> reach;
    bool under = false;                        // the last column stands under the one that reaches
    for (std::size_t c = 0; c < n; ++c) {
        if (natural[c] == 0) continue;
        if (under && c + 1 == n) { ++line; at = first = begin + hang; }
        if (block.columns[c].overflow == Overflow::Reach && c + 1 < n) {
            int between = 0;
            for (auto m = c + 1; m + 1 < n; ++m) between += natural[m] > 0 ? natural[m] + block.gap : 0;
            reach = reach_(rows, c, n - 1, at, between, block, limit);
            under = !reach;
            place[c] = {line, at, reach ? reach->width : limit == 0 ? natural[c] : std::min(natural[c], limit - at)};
            at += place[c].width + block.gap;
            continue;
        }
        const int left = limit == 0 ? natural[c] : limit - at;
        if (block.columns[c].overflow == Overflow::Cut) {
            const bool little = packed && block.columns[c].least == 0 && left < std::min(natural[c], kValue);
            if (little && line == 0 && at > first) { ++line; at = first = begin + hang; }
            if (little || (packed && line > 0)) { place[c] = {line, at, std::max(std::min(natural[c], limit - at), 0)}; continue; }
            place[c] = {line, at, left >= std::min(natural[c], kDescription) ? std::min(natural[c], left) : 0};
            continue;
        }
        if (left < least(c) && at > first) { ++line; at = first = begin + hang; }
        place[c] = {line, at, limit == 0 ? natural[c] : std::min(natural[c], limit - at)};
        at += place[c].width + block.gap;
    }

    std::string out;
    for (const auto& row : rows) {
        if (row.across) { out += cliui::line(lead(row.mark, room), row.cells.front(), room); continue; }
        if (!row.heading.empty()) {
            // The names of the columns stand over the first section, not apart from it.
            if (!out.empty() && (named.empty() || &row != &named[1])) out += '\n';
            out += heading({{row.heading}}, room);
            continue;
        }
        auto text = flush ? Text{} : lead(row.mark, room);
        if (signs && row.mark == Mark::None) text = {{"  " + block.sign + " "}};
        int on = 0, column = prose::columns(text);
        bool wrote = false, past = false;      // `past`: the cell before is wider than its column
        const auto end = [&] { if (wrote) out += row_(std::exchange(text, {}), room); wrote = false; };
        for (std::size_t c = 0; c < n && c < row.cells.size(); ++c) {
            const auto& p = place[c];
            const int width = prose::columns(row.cells[c]);
            // A column on a line of its own needs no name: nothing stands above it.
            if (p.width == 0 || width == 0 || (p.line > 0 && !named.empty() && &row == &named.front())) continue;
            if (p.line != on && wrote) { end(); text = spaces_(moved); column = moved; }
            on = p.line;
            if (std::exchange(past, false) && !(reach->beside && (limit == 0 || column + block.gap + rest_(row, c, n, block.gap) <= limit))) {
                end();
                text = spaces_(p.at);
                column = p.at;
            }
            const bool loose = packed && p.line > 0;
            const int next = wrote ? column + block.gap : column;
            const int to = loose ? next : std::max(p.at + (block.columns[c].right ? p.width - width : 0), next);
            text.append_range(spaces_(to - column));
            column = to;
            if (block.columns[c].overflow == Overflow::Cut || block.columns[c].overflow == Overflow::Shorten) {
                const auto& cell = row.cells[c].front();
                const int most = loose ? limit - column : p.width;
                text.push_back({prose::elide(cell.text, most), cell.role, cell.strong});
                column += std::min(width, most);
            } else if (block.columns[c].overflow == Overflow::Reach && reach) {
                text.append_range(row.cells[c]);
                column += width;
                past = width > p.width;
            } else {
                const int most = loose ? limit - column : to > p.at ? std::max(p.width, width) : p.width;
                // A name that is set in goes on further in than it began.
                const int set_in = block.columns[c].overflow == Overflow::Reach && width > most ? set_in_(row.cells[c]) + kGap : 0;
                auto parts = prose::wrap(row.cells[c], std::max(most, 1), std::max(most - set_in, 1));
                for (std::size_t i = 0; i < parts.size(); ++i) {
                    if (i > 0) { wrote = true; end(); column = (loose ? moved : p.at) + set_in; text = spaces_(column); }
                    column += prose::columns(parts[i]);
                    text.append_range(parts[i]);
                }
            }
            wrote = true;
        }
        end();
    }
    return out;
}

std::string draw_question(std::string_view question, std::string_view answers, const Room& room) {
    auto rows = line(lead(Mark::Next, room), {{std::string(question)}, {" "}, {std::string(answers), Role::Muted, false, true}}, room);
    rows.back() = ' ';
    return rows;
}

std::optional<bool> confirm(std::string_view question, bool default_yes) {
    using screen::Stream;
    screen::ask(Stream::Err, draw_question(question, default_yes ? "[Y/n]" : "[y/N]", screen::room(Stream::Err)));
    const auto said = screen::answer();
    if (!said) return std::nullopt;
    if (said->empty()) return default_yes;
    return said->front() == 'y' || said->front() == 'Y';
}

}  // namespace mcpplibs::cliui
