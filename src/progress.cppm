// What is under way (docs/output.md §5): a row for each item, and under them one row for all of them with
// a picture and numbers. A terminal draws them in the screen's region; anything else gets one line when an
// item starts and one when it ends. The same data draws both. Its words are the caller's.
export module mcpplibs.cliui.progress;

import std;
export import mcpplibs.cliui.block;
export import mcpplibs.cliui.dots;

export namespace mcpplibs::cliui::progress {

// Patterns: each `{}` is replaced by a value. An empty word is left out.
struct Words {
    std::string count { "{}/{}" };           // items fetched, of all: "{} of {}"
    std::string done { "{}/{}" };            // items done, of all: "{} of {} installed"
    std::string left { "{}" };               // the time left: "{} left"
    std::string busy {};                     // of a busy item that says nothing: "installing"
    std::string failed {};                   // "failed"
    std::string connecting {};               // "connecting"
    std::string connecting_to { "{}" };      // "connecting to {}"
};

// What a command works on.
struct Work {
    enum class State { Waiting, Fetching, Fetched, Busy, Done, Failed };
    struct Item {
        std::string name;
        State state { State::Waiting };
        double total { 0 }, have { 0 };   // bytes; a total of 0 is not known
        std::string doing {};             // of a busy one: "extracting 40%"; of one that is fetched: from where
        bool cached { false };            // its file was here already: it is no part of what is fetched
        // Since when its source is waited for. Said from two seconds on, while nothing has come.
        std::optional<std::chrono::steady_clock::time_point> since {};
    };
    std::vector<Item> items {};
    double seconds { 0 };                 // the downloads have taken
    double said { 0 };                    // the share last shown: one that is shown never goes back
    bool failed { false };
    Words words {};

    // Of the bytes to be fetched, once every size is known, until then of the items to be fetched alike;
    // where nothing is fetched, of the items done.
    [[nodiscard]] double fetched() const;
    [[nodiscard]] double done() const;
};

// The rows of the items, and under them one row for all of them: the picture and the numbers. `picture` is
// one row of text of 20 columns, or empty where there is none.
[[nodiscard]] std::string draw(const Work& work, const Room& room, std::span<const std::string> picture, std::uint64_t tick);

// The picture of a run: the bar of finished, current and waiting cells, or the animation of `dots` that is
// named: `chomp`, `stack`, `ions`; `plain` for none.
class Picture {
public:
    explicit Picture(std::string_view name = {}, std::uint64_t seed = 0);
    [[nodiscard]] std::vector<std::string> next(const Work& work, const Room& room, std::uint64_t tick);
    // The work its numbers are read from: taken at most twice a second, and at once where an item comes,
    // goes or changes its state. A count that changes ten times a second tells a person nothing, and each
    // change writes its row again.
    [[nodiscard]] const Work& paced(const Work& work, std::uint64_t tick);

private:
    std::string name_;
    std::unique_ptr<dots::Animation> animation_;
    std::vector<double> have_;            // of each item, when the last frame was drawn
    std::uint64_t tick_ { 0 };
    std::optional<Work> read_;            // what `paced` gave last, and when it was taken
    std::uint64_t read_at_ { 0 };
};

// The work in the screen's region, until `screen::live_end`. Only a terminal has one.
void show(Work work, std::shared_ptr<Picture> picture);

// The form for what is no terminal: a line for each item that started or ended since the last call, so that
// a log grows with the items and not with the time they take.
class Milestones {
public:
    [[nodiscard]] std::string next(const Work& work);

private:
    std::set<std::string> started_, ended_;
};

// "512 B", "12.3 KB"; "3.7 / 66.5 MB", both in the unit of the whole; "6 s", "1 m 05 s".
[[nodiscard]] std::string size_text(double bytes);
[[nodiscard]] std::string size_text(double have, double total);
[[nodiscard]] std::string size_column(std::string_view size);   // behind a name, in the rows of a run and in its results
[[nodiscard]] std::string time_text(std::chrono::seconds t);

}  // namespace mcpplibs::cliui::progress

module :private;

namespace mcpplibs::cliui::progress {

namespace {

using State = Work::State;

constexpr dots::Size kPicture{40, 4};   // one row of text of 20 characters
constexpr int kPictureWidth = kPicture.width / 2;

// The dots of the bar: a cell that is finished, the one the work is at, one that waits. An ASCII
// terminal has `#` and `-`.
constexpr std::string_view kDone = "⣿", kCurrent = "⡇", kWaiting = "⠄";

struct Unit { double bytes; std::string_view name; };

Unit unit_(double bytes) {
    constexpr std::array<std::string_view, 4> names{"B", "KB", "MB", "GB"};
    std::size_t u = 0;
    double of = 1;
    for (; bytes / of >= 1024.0 && u + 1 < names.size(); ++u) of *= 1024.0;
    return {of, names[u]};
}

// Cut, not rounded: a download is not said to have what it has not.
std::string number_(double bytes, const Unit& unit) {
    if (unit.bytes == 1) return std::format("{}", static_cast<long long>(bytes));
    const auto tenths = static_cast<long long>(bytes / unit.bytes * 10.0);
    return std::format("{}.{}", tenths / 10, tenths % 10);
}

std::string percent_(double fraction) { return std::format("{}%", static_cast<int>(std::clamp(fraction, 0.0, 1.0) * 100)); }

std::size_t count_(const Work& work, std::initializer_list<State> states) {
    return static_cast<std::size_t>(std::ranges::count_if(work.items, [&](const auto& i) { return std::ranges::contains(states, i.state); }));
}

bool fetching_(const Work& work) { return count_(work, {State::Fetching}) > 0 || (work.seconds > 0 && count_(work, {State::Waiting}) > 0); }

bool here_(const Work::Item& i) { return i.state == State::Fetched || i.state == State::Busy || i.state == State::Done; }

// The items a window has room for: those something happens to, then those that wait, then those that are
// fetched; in the order they were given.
std::vector<const Work::Item*> shown_(const Work& work, std::size_t room) {
    const auto rank = [](State s) { return s == State::Busy || s == State::Fetching ? 0 : s == State::Failed ? 1 : s == State::Waiting ? 2 : 3; };
    std::vector<const Work::Item*> out;
    for (int r = 0; r <= 3; ++r)
        for (const auto& item : work.items)
            if (item.state != State::Done && rank(item.state) == r && out.size() < room) out.push_back(&item);
    std::ranges::sort(out);
    return out;
}

// One item: its icon and its name, its size or how much of it is here, and what happens to it. A row keeps
// its columns from the first to the last state, and the result that replaces it stands in the same ones.
std::string item_(const Work::Item& item, const Words& words, int names, const Room& room, std::uint64_t tick) {
    const bool quiet = item.state == State::Waiting || item.state == State::Fetched, fetching = item.state == State::Fetching;
    const auto icon = item.state == State::Waiting ? glyph::Icon::Wait : item.state == State::Fetched ? glyph::Icon::Done
                    : item.state == State::Failed ? glyph::Icon::Failed : glyph::Icon::Busy;
    Text text{{std::string(screen::kMargin, ' ') + std::string(glyph::icon(room.icons, icon, tick)) + " ",
               item.state == State::Failed ? Role::Error : quiet ? Role::Muted : Role::Accent}};
    if (quiet || prose::columns(item.name) > names) text.push_back({prose::elide(item.name, names), quiet ? Role::Muted : Role::Plain});
    else text.append_range(prose::qualified_name(item.name));
    text.push_back({std::string(static_cast<std::size_t>(std::max(screen::kText + names - prose::columns(text), 0)), ' ')});
    const auto add = [&](std::string more, Role role) {
        if (prose::columns(text) + prose::columns(more) <= room.width) text.push_back({std::move(more), role});
    };
    const auto say = [&](const std::string& word) { if (!word.empty()) add("   " + word, Role::Muted); };
    const auto size = fetching ? (item.total > 0 ? percent_(item.have / item.total) : "") : item.total > 0 ? size_text(item.total) : "";
    add(size_column(size), fetching ? Role::Plain : Role::Muted);
    if (item.state == State::Busy) say(item.doing.empty() ? words.busy : item.doing);
    if (item.state == State::Failed) say(words.failed);
    if (fetching && item.have > 0) say(item.total > 0 ? size_text(item.have, item.total) : size_text(item.have));
    if (fetching && item.have <= 0) {
        const auto waited = item.since ? std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - *item.since).count() : 0;
        say((item.doing.empty() ? words.connecting : prose::fill(words.connecting_to, {item.doing})) + (waited >= 2 ? std::format("  {} s", waited) : ""));
    }
    while (!text.empty() && text.back().text.find_first_not_of(' ') == std::string::npos) text.pop_back();
    return theme::paint(text, room.palette) + "\n";
}

// The numbers of the row for all of them. While something is fetched: the share of the bytes, how many
// items are here, how much of what is fetched, how fast, how long still; then: how many are done, and for
// how long it has gone on. One item is named where several are counted, its name cut to fit.
std::vector<Text> numbers_(const Work& work, std::uint64_t tick, int width) {
    const auto n = work.items.size();
    const auto lone = n == 1 ? std::optional(work.items.front()) : std::nullopt;
    const auto named = [&](int room) {
        const auto text = prose::qualified_name(lone->name);
        return prose::columns(text) <= room ? text : Text{{prose::elide(lone->name, std::max(room, 8)), Role::Plain, true}};
    };
    const auto quiet = [](std::string text) { return Text{{std::move(text), Role::Muted}}; };
    const auto of = [&](const std::string& pattern, std::size_t some) {
        return prose::fill(pattern, {std::to_string(some), std::to_string(n)});
    };
    if (!fetching_(work)) {
        const auto elapsed = time_text(std::chrono::seconds(tick / 10));
        if (!lone) return {{{of(work.words.done, count_(work, {State::Done}))}}, quiet(elapsed)};
        const auto doing = lone->doing.empty() ? work.words.busy : lone->doing;
        return {named(width - prose::columns(doing) - prose::columns(elapsed) - 4), quiet(doing), quiet(elapsed)};
    }
    double total = 0, have = 0;
    bool sized = true;
    for (const auto& i : work.items) {
        if (i.cached) continue;
        total += i.total;
        have += here_(i) ? i.total : i.have;
        sized = sized && (i.total > 0 || here_(i));
    }
    const double speed = work.seconds > 0.5 ? have / work.seconds : 0;
    const Text share{{percent_(work.fetched()), Role::Plain, true}};
    const auto counted = lone ? named(width - prose::columns(share) - 2)
                              : Text{{of(work.words.count, static_cast<std::size_t>(std::ranges::count_if(work.items, here_)))}};
    return {share, counted,
            quiet(sized && total > 0 ? size_text(have, total) : have > 0 ? size_text(have) : ""),
            quiet(speed > 0 ? size_text(speed) + "/s" : ""),
            quiet(sized && speed > 0 && have < total
                      ? prose::fill(work.words.left, {time_text(std::chrono::seconds(static_cast<long long>((total - have) / speed)))})
                      : "")};
}

// The parts of the row that fit, two columns apart, the last of them leaving first.
Text fitting_(std::span<const Text> parts, int width) {
    Text row;
    int used = 0;
    for (const auto& part : parts) {
        const int more = prose::columns(part);
        if (more == 0) continue;
        const int gap = row.empty() ? 0 : 2;
        if (used + gap + more > width) break;
        if (gap > 0) row.push_back({std::string(static_cast<std::size_t>(gap), ' ')});
        used += gap + more;
        row.append_range(part);
    }
    return row;
}

theme::Rgb between_(theme::Rgb a, theme::Rgb b) {
    const auto mid = [](int x, int y) { return static_cast<unsigned char>((x + y) / 2); };
    return {mid(a.r, b.r), mid(a.g, b.g), mid(a.b, b.b)};
}

// The dots in the colours of the theme. Red is a failure's: a piece that is red elsewhere is between two others.
std::string paint_(const theme::Palette& p, dots::Colour c) {
    using enum dots::Colour;
    using theme::Slot;
    const auto at = [&](Slot s) { return p.colors[static_cast<std::size_t>(s)]; };
    switch (c) {
        case Dark:        return p.fg(Slot::Border);
        case Grey:        return p.fg(Slot::Muted);
        case Cyan:
        case BrightCyan:  return p.fg(Slot::Accent);
        case Blue:        return theme::sgr(between_(at(Slot::Accent), at(Slot::Alt)), p.depth);
        case Magenta:     return p.fg(Slot::Alt);
        case Red:         return theme::sgr(between_(at(Slot::Alt), at(Slot::Error)), p.depth);
        case Yellow:      return p.fg(Slot::Warn);
        case Green:
        case BrightGreen: return p.fg(Slot::Success);
        case Failed:      return p.fg(Slot::Error);
        default:          return p.fg(Slot::Text);
    }
}

// A line under what is empty yet, so that the picture has its extent from the first frame.
void ground_(dots::Screen& screen) {
    const auto size = screen.size();
    for (int x = 0; x < size.width; x += 2) {
        bool empty = true;
        for (int y = 0; y < 8; ++y) empty = empty && screen.at(x + y / 4, size.height - 4 + y % 4) == dots::Colour::None;
        if (empty) screen.set(x, size.height - 1, dots::Colour::Dark);
    }
}

// The bar: the cells finished, the one the work is at, and those that wait.
std::string bar_(const Work& work, const Room& room) {
    const bool ascii = room.icons == glyph::Set::Ascii;
    const auto filled = static_cast<int>(std::clamp(work.fetched(), 0.0, 1.0) * kPictureWidth);
    const auto cells = [](std::string_view cell, int n) {
        std::string out;
        for (int i = 0; i < n; ++i) out += cell;
        return out;
    };
    const auto role = work.failed ? Role::Error : Role::Accent;
    const int current = !ascii && filled < kPictureWidth ? 1 : 0;
    return theme::paint(Text{{cells(ascii ? "#" : kDone, filled), role}, {cells(kCurrent, current), role},
                             {cells(ascii ? "-" : kWaiting, kPictureWidth - filled - current), Role::Muted}}, room.palette);
}

}  // namespace

double Work::done() const { return items.empty() ? 0 : static_cast<double>(count_(*this, {State::Done})) / static_cast<double>(items.size()); }

double Work::fetched() const {
    double total = 0, have = 0, parts = 0;
    std::size_t n = 0;
    bool sized = true;
    for (const auto& i : items) {
        if (i.cached) continue;   // it was here: nothing of it is fetched
        ++n;
        total += i.total;
        have += here_(i) ? i.total : i.have;
        parts += here_(i) ? 1 : i.total > 0 ? std::min(i.have / i.total, 1.0) : 0;
        sized = sized && (i.total > 0 || here_(i));
    }
    if (seconds <= 0 || n == 0) return std::max(said, done());
    return std::max(said, sized && total > 0 ? have / total : parts / static_cast<double>(n));
}

std::string size_text(double bytes) {
    const auto unit = unit_(bytes);
    return std::format("{} {}", number_(bytes, unit), unit.name);
}

std::string size_text(double have, double total) {
    const auto unit = unit_(total);
    return std::format("{} / {} {}", number_(std::min(have, total), unit), number_(total, unit), unit.name);
}

std::string size_column(std::string_view size) { return std::format("   {:>9}", size); }

std::string time_text(std::chrono::seconds t) {
    const auto s = t.count();
    return s < 60 ? std::format("{} s", s) : s < 3600 ? std::format("{} m {:02} s", s / 60, s % 60) : std::format("{} h {:02} m", s / 3600, s / 60 % 60);
}

std::string draw(const Work& work, const Room& room, std::span<const std::string> picture, std::uint64_t tick) {
    std::string out;
    // One item is said by the row for all of them.
    if (work.items.size() > 1) {
        // With the blank rows around it and the row for all of them, the region takes no more than half of the window: what was
        // said before it stays in sight, also above a phone's keyboard.
        constexpr int kAround = 3, kMost = 7;
        const auto items = shown_(work, static_cast<std::size_t>(std::clamp(room.height / 2 - kAround, 1, kMost)));
        int names = 0;
        for (const auto& i : work.items) names = std::max(names, prose::columns(i.name));
        names = std::min(names, room.width - screen::kText - prose::columns(size_column("")));
        for (const auto* item : items) out += item_(*item, work.words, names, room, tick);
        if (!items.empty()) out += '\n';
    }
    const bool beside = !picture.empty() && room.width >= screen::kText + kPictureWidth + 2 + 24;
    const int at = screen::kText + (beside ? kPictureWidth + 2 : 0);
    const auto numbers = fitting_(numbers_(work, tick, room.width - at), room.width - at);
    out += std::string(screen::kText, ' ') + (beside ? picture.front() + "  " : "") + theme::paint(numbers, room.palette) + "\n";
    return out;
}

const Work& Picture::paced(const Work& work, std::uint64_t tick) {
    constexpr std::uint64_t kPace = 5;   // ticks: half a second
    const bool same = read_ && read_->failed == work.failed
                      && std::ranges::equal(read_->items, work.items, [](const Work::Item& a, const Work::Item& b) {
                             return a.name == b.name && a.state == b.state && (a.total > 0) == (b.total > 0);
                         });
    if (!same || tick < read_at_ || tick - read_at_ >= kPace) {
        read_ = work;
        read_at_ = tick;
    }
    return *read_;
}

Picture::Picture(std::string_view name, std::uint64_t seed) : name_(name) {
    if (std::ranges::contains(std::array<std::string_view, 3>{"chomp", "stack", "ions"}, name_))
        animation_ = dots::make(name_, seed, kPicture);
}

std::vector<std::string> Picture::next(const Work& work, const Room& room, std::uint64_t tick) {
    if (name_ == "plain" || room.height < 6) return {};
    if (!animation_ || room.icons == glyph::Set::Ascii) return {bar_(paced(work, tick), room)};
    dots::Screen screen(kPicture);
    // What arrived since the last frame, and of which item the most: what is laid down has its colour, one
    // of those that are no verdict's.
    constexpr std::array<dots::Colour, 5> kParts{dots::Colour::Cyan, dots::Colour::Magenta, dots::Colour::Blue, dots::Colour::White, dots::Colour::Red};
    have_.resize(work.items.size());
    double arrived = 0, most = 0;
    for (std::size_t i = 0; i < have_.size(); ++i) {
        const double more = work.items[i].have - std::exchange(have_[i], work.items[i].have);
        arrived += std::max(more, 0.0);
        if (more > most) { most = more; animation_->part(kParts[i % kParts.size()]); }
    }
    animation_->update({.dt = static_cast<double>(tick - std::min(tick_, tick)) / 10.0,
                        .finished = arrived > 0 ? static_cast<std::size_t>(std::clamp(arrived / (64.0 * 1024.0), 1.0, 40.0)) : 0,
                        .fraction = work.fetched(), .failed = work.failed});
    tick_ = tick;
    animation_->draw(screen);
    ground_(screen);
    const auto palette = room.palette;
    return screen.lines(palette.depth == theme::Depth::None ? dots::Paint{}
                                                            : dots::Paint([&](dots::Colour c) { return paint_(palette, c); }));
}

void show(Work work, std::shared_ptr<Picture> picture) {
    // The region shows a copy of the work: what draws it runs on the screen's thread.
    screen::live([work = std::move(work), picture = std::move(picture)](const Room& room, std::uint64_t tick) {
        const auto lines = picture->next(work, room, tick);
        return draw(picture->paced(work, tick), room, lines, tick);
    });
}

std::string Milestones::next(const Work& work) {
    std::string out;
    const auto say = [&](std::string_view symbol, const Work::Item& item, std::string_view after) {
        out += std::format("    {} {}{}{}\n", symbol, item.name, item.total > 0 ? "  " + size_text(item.total) : "", after);
    };
    for (const auto& item : work.items) {
        if (item.state == State::Waiting) continue;
        if (started_.insert(item.name).second) say(glyph::incoming, item, "");
        if (item.state == State::Fetching || !ended_.insert(item.name).second) continue;
        if (item.state == State::Failed)
            out += std::format("    {} {}{}\n", glyph::failed, item.name, work.words.failed.empty() ? "" : "  " + work.words.failed);
        else
            say(glyph::done, item, std::format("  {:.1f}s", work.seconds));
    }
    return out;
}

}  // namespace mcpplibs::cliui::progress
