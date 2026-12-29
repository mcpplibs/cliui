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

// What a command did, or one statement: a mark, a sentence, the lines under it.
struct Result {
    Mark mark { Mark::None };
    Text text;
    std::vector<Text> details;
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
// alike. `Cut` is for a description that is given in full elsewhere; `Shorten` is cut too, but takes a line of its own
// rather than be left out.
enum class Overflow { Keep, Wrap, Cut, Shorten };
struct Column {
    Overflow overflow { Overflow::Keep };
    bool right { false };
    int rank { 0 };                          // 0: never left out
    int least { 0 };                         // the columns a `Wrap`, `Cut` or `Shorten` one wants; 0: as its kind has it
};
struct Row {
    std::vector<Text> cells;
    Mark mark { Mark::None };
    std::string heading;                     // a section's name instead of cells; its rows share the columns
};
struct Rows {
    std::vector<Column> columns;
    std::vector<std::string> header {};      // what each column has, where the values do not say it themselves
    std::vector<Row> rows;
    bool symbols { false };                  // in plain text every row starts with the package symbol
    int hang { 0 };                          // how far a column that moved to a line of its own is set in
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
};

[[nodiscard]] std::string draw(const Result& block, const Room& room);
[[nodiscard]] std::string draw(const Fields& block, const Room& room);
[[nodiscard]] std::string draw(const Rows& block, const Room& room);
[[nodiscard]] std::string draw(const Message& block, const Room& room);

// Commands in one column and their purposes in another, where a long one goes on beneath itself; or each purpose under its
// command, where the window has no room for a second column. A command is never broken. `Mark::Next` puts its icon before each.
[[nodiscard]] std::string draw(std::span<const Command> commands, const Room& room, Mark mark = Mark::Next);

// The icon of `mark` with what brings the text to its column; spaces for none.
[[nodiscard]] Text lead(Mark mark, const Room& room);

// One line of text behind `lead`, its continuation at the text column (`hang` columns further in).
[[nodiscard]] std::string line(Text lead, const Text& text, const Room& room, int hang = 0);

// The lines of a program's own report behind one mark: each keeps the columns it was written with, and what
// does not fit goes on under its last column, where that stands in the first half of the row.
[[nodiscard]] std::string draw_lines(Mark mark, std::string_view text, const Room& room, Role role = Role::Plain);

// Drawn for `stream` and written to it.
template<typename Block>
void show(const Block& block, screen::Kind kind, screen::Stream stream = screen::Stream::Out) {
    screen::write(stream, kind, draw(block, screen::room(stream)));
}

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
constexpr int kValue = 24;          // a value that does not fit in a column under this stands under its label
constexpr int kDescription = 12;    // a description cut to less says nothing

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

// All of a list in columns, which are read along the rows.
std::vector<Text> columns_(std::span<const Text> list, int width) {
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

std::string field_(const Field& f, int labels, const Room& room) {
    const int text = text_column(room), column = text + labels + (room.terminal ? kLabelGap : kGap);
    const int left = room.width > 0 ? room.width - column : 0;
    auto head = lead(f.mark, room);
    const Text first = f.list.empty() ? f.value : f.folded ? folded_(f, std::max(left, 1)) : f.list.front();
    const bool beside = room.width == 0 || prose::columns(first) <= left || (left >= kValue && prose::widest(first) <= left);
    const int at = beside ? column : text + kGap;
    std::string out;
    if (beside) head.push_back({prose::pad(f.label, column - text), Role::Muted});
    else { out = hung_(std::move(head), {{f.label, Role::Muted}}, text, room); head = spaces_(at); }
    if (f.list.empty()) {
        const int both = at + prose::columns(f.value) + kLabelGap + prose::columns(f.remark);
        if (f.remark.empty()) return out + hung_(std::move(head), f.value, at, room);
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

// A report's line keeps the columns its caller laid out: what does not fit goes on under its last column,
// when that stands in the first half of the row.
int hang_(std::string_view text, const Room& room) {
    std::size_t at = 0;
    for (auto run = text.find("  "); run != std::string_view::npos; run = text.find("  ", at)) {
        const auto next = text.find_first_not_of(' ', run);
        if (next == std::string_view::npos) break;
        at = next;
    }
    const int column = prose::columns(text.substr(0, at));
    return room.width > 0 && column * 2 <= room.width ? column : 0;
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
    std::string out = line(lead(block.mark, room), block.text, room);
    for (const auto& detail : block.details) out += line(lead(Mark::None, room), detail, room);
    return out;
}

std::string draw(const Fields& block, const Room& room) {
    const auto indent = lead(Mark::None, room);
    std::string out;
    if (!block.title.empty()) out += line(indent, block.title, room);
    if (!block.about.empty()) out += (out.empty() ? "" : "\n") + line(indent, block.about, room);
    int labels = 0;
    for (const auto& group : block.groups) labels = std::max(labels, labels_(group));
    if (!room.terminal) labels = std::max(labels, 12);
    for (const auto& group : block.groups) {
        if (group.empty()) continue;
        if (!out.empty()) out += '\n';
        for (const auto& f : group) out += field_(f, labels, room);
    }
    return out;
}

std::string draw(std::span<const Command> list, const Room& room, Mark mark) {
    int commands = 0, purposes = 0;
    for (const auto& [command, purpose] : list) {
        if (!command.empty() && !purpose.empty()) commands = std::max(commands, prose::columns(command));
        if (!command.empty()) purposes = std::max(purposes, prose::columns(purpose));
    }
    const bool beside = room.width == 0 || text_column(room) + commands + kLabelGap + std::min(purposes, kValue) <= room.width;
    // Under a command with no icon to set it off, its purpose is set in.
    const int under = mark == Mark::None ? kGap : 0;
    std::string out;
    for (const auto& [command, purpose] : list) {
        if (command.empty()) { out += line(lead(mark, room), prose::read(purpose), room); continue; }
        Text text = lead(mark, room);
        text.push_back({command, Role::Accent, false, true});
        if (beside && !purpose.empty()) {
            text.append_range(spaces_(commands - prose::columns(command) + kLabelGap));
            const int at = prose::columns(text);
            out += hung_(std::move(text), {{purpose, Role::Muted}}, at, room);
            continue;
        }
        out += row_(std::move(text), room);
        if (!beside && !purpose.empty()) {
            auto indent = lead(Mark::None, room);
            indent.append_range(spaces_(under));
            out += line(std::move(indent), {{purpose, Role::Muted}}, room, under);
        }
    }
    return out;
}

std::string draw(const Message& block, const Room& room) {
    const auto indent = lead(Mark::None, room);
    std::string out;
    auto head = lead(block.mark, room);
    for (const auto part : std::views::split(block.summary, '\n')) {
        std::string_view text(part);
        const auto hang = static_cast<int>(std::min(text.find_first_not_of(' '), text.size()));
        text.remove_prefix(static_cast<std::size_t>(hang));
        head.append_range(spaces_(hang));
        out += line(std::exchange(head, indent), prose::read(text), room, hang);
    }
    const int labels = labels_(block.facts);
    for (const auto& f : block.facts) out += field_(f, labels, room);
    for (const auto& r : block.remarks) out += line(indent, {{r, Role::Muted}}, room);
    // What to do about it stands apart from what is known.
    if (!block.next.empty() && !out.empty() && !(block.facts.empty() && block.remarks.empty())) out += '\n';
    return out + draw(std::span<const Command>(block.next), room, Mark::Next);
}

std::string draw(const Rows& block, const Room& room) {
    const auto n = block.columns.size();
    std::vector<int> natural(n, 0);
    // The names of the columns are a row of their own, and there where any other row is.
    std::vector<Row> named;
    if (!block.header.empty() && !block.rows.empty()) {
        named.push_back({.cells = block.header | std::views::transform([](const auto& name) { return Text{{name, Role::Muted}}; }) | std::ranges::to<std::vector>()});
        named.append_range(block.rows);
    }
    const auto& rows = named.empty() ? block.rows : named;
    for (const auto& row : rows)
        for (std::size_t c = 0; c < n && c < row.cells.size(); ++c) natural[c] = std::max(natural[c], prose::columns(row.cells[c]));

    // What each column wants, and which are left out: those nobody has anything in, which a person need not be told, and then by rank.
    const auto least = [&](std::size_t c) {
        const auto& column = block.columns[c];
        const int wants = column.least > 0 ? column.least : column.overflow == Overflow::Wrap ? kValue : kDescription;
        return column.overflow == Overflow::Keep ? natural[c] : std::min(natural[c], wants);
    };
    if (room.terminal && !named.empty())
        for (std::size_t c = 0; c < n; ++c)
            if (std::ranges::all_of(block.rows, [c](const Row& row) { return c >= row.cells.size() || prose::columns(row.cells[c]) == 0; })) natural[c] = 0;
    if (room.width > 0)
        for (;;) {
            int wanted = text_column(room) - kGap;
            std::optional<std::size_t> last;
            for (std::size_t c = 0; c < n; ++c) {
                if (natural[c] == 0) continue;
                wanted += least(c) + kGap;
                if (block.columns[c].rank > 0 && (!last || block.columns[c].rank >= block.columns[*last].rank)) last = c;
            }
            if (wanted <= room.width || !last) break;
            natural[*last] = 0;
        }

    // Where each column stands, the same in every row: beside the one before it, or on a new line.
    struct Place { int line { 0 }, at { 0 }, width { 0 }; };
    const bool symbols = block.symbols && !room.terminal;
    // In plain text a table is for `grep '^name'` and `cut` as well: where no row has a mark there is nothing to stand beside.
    const bool flush = !room.terminal && !named.empty() && !symbols && std::ranges::none_of(rows, [](const Row& row) { return row.mark != Mark::None || !row.heading.empty(); });
    const int limit = room.width, text_at = flush ? 0 : text_column(room);
    std::vector<Place> place(n);
    const int begin = symbols ? 4 : text_at, moved = text_at + block.hang;
    int line = 0, at = begin, first = begin;   // `first`: where the line being filled began
    for (std::size_t c = 0; c < n; ++c) {
        if (natural[c] == 0) continue;
        const int left = limit == 0 ? natural[c] : limit - at;
        if (block.columns[c].overflow == Overflow::Cut) {
            place[c] = {line, at, left >= std::min(natural[c], kDescription) ? std::min(natural[c], left) : 0};
            continue;
        }
        if (left < least(c) && at > first) { ++line; at = first = begin + block.hang; }
        place[c] = {line, at, limit == 0 ? natural[c] : std::min(natural[c], limit - at)};
        at += place[c].width + kGap;
    }

    std::string out;
    for (const auto& row : rows) {
        if (!row.heading.empty()) {
            if (!out.empty()) out += '\n';
            out += mcpplibs::cliui::line(spaces_(text_at), {{row.heading, Role::Plain, true}}, room);
            continue;
        }
        auto text = flush ? Text{} : lead(row.mark, room);
        if (symbols && row.mark == Mark::None) text = {{std::string("  ") + glyph::package + " "}};
        int on = 0, column = prose::columns(text);
        bool wrote = false;
        const auto end = [&] { if (wrote) out += row_(std::exchange(text, {}), room); wrote = false; };
        for (std::size_t c = 0; c < n && c < row.cells.size(); ++c) {
            const auto& p = place[c];
            const int width = prose::columns(row.cells[c]);
            if (p.width == 0 || width == 0) continue;
            if (p.line != on && wrote) { end(); text = spaces_(moved); column = moved; }
            on = p.line;
            const int to = std::max(p.at + (block.columns[c].right ? p.width - width : 0), wrote ? column + kGap : column);
            text.append_range(spaces_(to - column));
            column = to;
            if (block.columns[c].overflow == Overflow::Cut || block.columns[c].overflow == Overflow::Shorten) {
                const auto& cell = row.cells[c].front();
                text.push_back({prose::elide(cell.text, p.width), cell.role, cell.strong});
                column += std::min(width, p.width);
            } else {
                auto parts = prose::wrap(row.cells[c], std::max(p.width, 1), std::max(p.width, 1));
                for (std::size_t i = 0; i < parts.size(); ++i) {
                    if (i > 0) { wrote = true; end(); text = spaces_(p.at); column = p.at; }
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

std::optional<bool> confirm(std::string_view question, bool default_yes) {
    using screen::Stream;
    const auto room = screen::room(Stream::Err);
    const std::string choice = default_yes ? " [Y/n] " : " [y/N] ";
    screen::ask(Stream::Err, theme::paint(lead(Mark::Next, room), room.palette)
                                 + theme::paint(Text{{std::string(question)}, {choice, Role::Muted}}, room.palette));
    const auto said = screen::answer();
    if (!said) return std::nullopt;
    if (said->empty()) return default_yes;
    return said->front() == 'y' || said->front() == 'Y';
}

}  // namespace mcpplibs::cliui
