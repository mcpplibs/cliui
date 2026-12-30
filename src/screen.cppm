// The one writer of a person's terminal: whole blocks, the space around and between them, and the region
// at the bottom that is drawn again (docs/output.md §5). A caller says what a block is; where it stands
// and whether a blank line precedes it is decided here.
//
// A destination that is not a person's terminal (a pipe, a file, CI, an agent) gets the text as it is
// given: no spacing, no region. That is also so until `set_up` says otherwise.
export module mcpplibs.cliui.screen;

import std;
import mcpplibs.os.platform;
import mcpplibs.os.terminal;
export import mcpplibs.cliui.glyph;
export import mcpplibs.cliui.prose;
export import mcpplibs.cliui.theme;
export import mcpplibs.cliui.mode;
export import mcpplibs.cliui.keys;

export namespace mcpplibs::cliui::screen {

enum class Stream { Out, Err };

// Everything drawing a block depends on. The functions that draw read nothing else.
struct Room {
    int width { 0 };                              // columns a row may take: the window's but its last; 0: no limit
    int height { 0 };
    bool terminal { false };                      // a person reads it
    theme::Palette palette {};                    // how many colours, and which
    glyph::Set icons { glyph::Set::Symbols };
};

inline constexpr int kNarrowest = 24;             // a window under this is drawn as this

// A row begins with an empty column; an icon stands in the next two, and text begins at `kText`.
inline constexpr int kMargin = 1;
inline constexpr int kText = 4;

// ─── What the program states ───────────────────────────────

struct Setup {
    mode::Readers readers {};
    theme::Depth depth { theme::Depth::None };    // of what a person reads
    theme::Depth forced { theme::Depth::None };   // of plain text: whoever collects it draws colours (`CLICOLOR_FORCE`)
    // Asked once, before the first drawing with colours: a terminal answers in its own time. None: dark.
    std::function<theme::Background()> background {};
    bool unicode { true };                        // the terminal shows more than ASCII
    bool reflows { true };                        // a row wider than a window that was made narrower goes on in the next
    std::optional<glyph::Set> icons {};           // nullopt: the theme's, `ascii` without `unicode`
    std::optional<int> width {};                  // stated for this run, whatever the destination; 0: no limit
    std::function<std::pair<int, int>()> size {};                 // columns, rows; none: 80 by 24
    std::function<void(Stream, std::string_view)> write {};       // none: std::cout and std::cerr, flushed
    std::function<std::optional<std::string>()> read {};          // an answer's line; none: std::cin
    std::function<std::optional<keys::Press>()> press {};         // a key; none: the terminal's
};

void set_up(Setup setup);

// The setup of this process: who reads each stream, what the terminal shows, its size.
[[nodiscard]] Setup detect(const mode::Declaration& declaration = {}, const mode::Environment& environment = mode::process_environment);

// `NO_COLOR` and `TERM=dumb` take the colour away. `COLORTERM` and `TERM` say how many there are; where
// they say nothing, 24-bit.
[[nodiscard]] theme::Depth depth_of(const mode::Environment& environment = mode::process_environment);

// `CLICOLOR_FORCE` and `FORCE_COLOR`, to something other than empty, `0` and `false`: colours also where no
// person reads. `NO_COLOR` outranks both.
[[nodiscard]] theme::Depth forced_depth(const mode::Environment& environment = mode::process_environment);

// Whether the terminal shows more than ASCII, as far as the environment says. The console window of Windows
// has a font without these icons; a terminal that shows them names itself, or states `TERM`.
[[nodiscard]] bool shows_unicode(const mode::Environment& environment = mode::process_environment,
                                 bool windows = os::host() == os::platform::windows);

// Whether the terminal breaks the rows that stand there anew when its window is made narrower, as they do but for xterm and
// the kernel's console, which cut them.
[[nodiscard]] bool reflows(const mode::Environment& environment = mode::process_environment);

// What `COLORFGBG` says, rxvt's "fg;bg": 7 and 9 to 15 are light backgrounds. Nothing where it says nothing.
[[nodiscard]] std::optional<theme::Background> background_of(const mode::Environment& environment = mode::process_environment);

// A width given as text, as a variable or an option states it: `0` is no limit. Nothing for no number.
[[nodiscard]] std::optional<int> width_of(std::string_view text);

// The room to draw in for a stream.
[[nodiscard]] Room room(Stream stream = Stream::Out);

// ─── Writing ───────────────────────────────────────────────

// What a block is, for the space around it. A `Step` is a row of a list that the region goes on with; a
// `Detail` belongs to the block above it.
enum class Kind { Result, Step, Detail, Rows, Fields, Text, Message, Total };

// `text`: whole lines.
void write(Stream stream, Kind kind, std::string_view text);

// A question, answered on the row it ends on: written without a newline, the region gone before it.
// Without a text: what follows is drawn by someone else (a menu).
void ask(Stream stream, std::string_view text = {});

// The line a person typed; nothing at the end of input.
[[nodiscard]] std::optional<std::string> answer();

// Each call waits for a key and returns it; nothing at the end of input. The terminal gives its keys as
// they are pressed for as long as the function lives. Empty where there is no keyboard to read.
[[nodiscard]] std::function<std::optional<keys::Press>()> presses();

// ─── The region that is drawn again ────────────────────────
//
// `draw` gives its lines for a room and a tick (tenths of a second); it runs under the
// screen's lock and owns what it shows. The region appears once `delay` has passed, is composed ten times a
// second and by `refresh` at once, and stands under everything written meanwhile. Only a person's
// terminal has one. A composed frame reaches the terminal as the rows that differ from the one before
// (`rewrite`).
using Draw = std::function<std::string(const Room&, std::uint64_t tick)>;
void live(Draw draw, std::chrono::milliseconds delay = std::chrono::milliseconds(300));
void refresh();
void live_end();

// The bytes that bring a region standing just above the cursor from `shown` to `frame`, both whole
// lines: a row that did not change gets none, neither text nor an erase, so what a person has selected
// in it stays selected.
[[nodiscard]] std::string rewrite(std::string_view shown, std::string_view frame);

// One line of what is waited on: a region that the next output ends. It says how long it has stood, or,
// with `since`, how long ago that was.
void status(std::string text, std::optional<std::chrono::steady_clock::time_point> since = {});

// Before another program takes the terminal, and at the end: the region is gone, nothing draws, and what
// was said is set off from what follows.
void release();

// The program was asked to end (Ctrl-C): the region is gone and none comes again.
void close();

// ─── Others who write to the terminal ──────────────────────
//
// A program's own writer (a log) holds this mutex for one whole piece of output and says that it wrote:
// the region is then drawn again whole, below. Nothing that draws is called while it is held.
[[nodiscard]] std::mutex& output_mutex();
void wrote_elsewhere();

}  // namespace mcpplibs::cliui::screen

module :private;

namespace mcpplibs::cliui::screen {

namespace {

using Clock = std::chrono::steady_clock;
constexpr auto kFrame = std::chrono::milliseconds(100), kSlowest = std::chrono::milliseconds(500);
// A frame that costs the terminal or this machine more is drawn half as often, down to twice a second.
constexpr std::size_t kLight = 1024;
constexpr auto kQuick = std::chrono::milliseconds(20);

struct State {
    Setup setup;
    std::optional<theme::Background> background;   // the answer to `setup.background`
    // Held apart: it is called without the lock, and keeps its place from one question to the next.
    std::shared_ptr<std::function<std::optional<std::string>()>> read;
    std::optional<Kind> before;          // the last block on the terminal
    // Output of more than one row is set off from the prompts by a blank line above and below it; one row
    // is not. Whether a second comes is not known when the first is written: `alone` is that first row,
    // which then moves one down.
    bool page { false };
    std::string alone;
    std::uint64_t alone_epoch { 0 };
    // The region. Its lines are held so that a block written above it does not wait for a frame.
    Draw draw;
    bool transient { false };            // the next output ends it (`status`)
    bool closed { false };               // none comes again (`close`)
    Clock::time_point since {}, due {};
    std::string shown;                   // the frame on the terminal; empty: none
    int widest { 0 };
    std::pair<int, int> drawn_for {};    // the window it was drawn for: columns, rows
    std::uint64_t epoch { 0 };           // the count of what others wrote, when it was drawn
    std::condition_variable_any wake;
    std::jthread ticker;                 // last: joined before what it reads is gone
};

// Never destroyed: the region's thread may outlive the statics.
State& state_() {
    static State& state = *new State;
    return state;
}

std::atomic<std::uint64_t>& elsewhere_() {
    static std::atomic<std::uint64_t> count { 0 };
    return count;
}

// Under the lock.
void put_(Stream stream, std::string_view text) {
    if (text.empty()) return;
    if (const auto& write = state_().setup.write) return write(stream, text);
    auto& out = stream == Stream::Out ? std::cout : std::cerr;
    out.write(text.data(), static_cast<std::streamsize>(text.size()));
    out.flush();
}

bool person_(const State& s, Stream stream) { return stream == Stream::Out ? s.setup.readers.out : s.setup.readers.err; }

// The setup is read under a lock of its own: a region's `draw` runs under the output's and may ask for a room.
std::mutex& settings_() {
    static std::mutex mutex;
    return mutex;
}

// Under the settings' lock. Colours of 16 are the terminal's own, on whichever background.
theme::Palette palette_(State& s, theme::Depth depth) {
    if (depth == theme::Depth::None) return {};
    if (depth != theme::Depth::Ansi16 && !s.background) s.background = s.setup.background ? s.setup.background() : theme::Background::Dark;
    return theme::palette(depth, s.background.value_or(theme::Background::Dark));
}

Room room_(State& s, Stream stream) {
    std::lock_guard guard(settings_());
    const auto& setup = s.setup;
    Room r;
    r.terminal = person_(s, stream);
    if (!r.terminal) {
        r.width = setup.width.value_or(0);
        r.palette = palette_(s, setup.forced);
        return r;
    }
    const auto [columns, rows] = setup.size ? setup.size() : std::pair{80, 24};
    // THE LAST COLUMN STAYS FREE: a row that reaches it is, for a Windows console, one that goes on in the next, and the two are put
    // together where the window grows or the text is copied.
    r.width = setup.width.value_or(std::max(columns - 1, kNarrowest));
    r.height = rows;
    r.palette = palette_(s, setup.depth);
    r.icons = setup.icons ? *setup.icons : setup.unicode ? theme::current().icons : glyph::Set::Ascii;
    return r;
}

// How many rows of the window `text`, whole lines, stands on: a line that a window made narrower has broken stands on
// several where the terminal breaks it.
std::ptrdiff_t rows_of_(const State& s, std::string_view text, const Room& r) {
    if (r.width <= 0 || !s.setup.reflows) return std::ranges::count(text, '\n');
    const int columns = r.width + 1;              // the last column, which nothing is written to, is there
    std::ptrdiff_t rows = 0;
    for (std::size_t end; (end = text.find('\n')) != std::string_view::npos; text.remove_prefix(end + 1))
        rows += std::max(1, (prose::columns(text.substr(0, end)) + columns - 1) / columns);
    return rows;
}

// Takes the region off the terminal, unless somebody else wrote since.
std::string erased_(State& s, const Room& r) {
    const auto frame = std::exchange(s.shown, {});
    if (frame.empty() || s.epoch != elsewhere_()) return {};
    return std::format("\x1b[{}A\r\x1b[J", rows_of_(s, frame, r));
}

// The blank line above the output, once it is known to be more than a row. The row that was alone is drawn
// again under it, unless something else wrote since or the window has broken it.
std::string opened_(State& s, const Room& r) {
    if (std::exchange(s.page, true)) return {};
    const auto alone = std::exchange(s.alone, {});
    if (!s.before) return "\n";
    if (alone.empty() || s.alone_epoch != elsewhere_() || (r.width > 0 && prose::columns(alone) > r.width)) return {};
    return "\x1b[1A\r\x1b[J\n" + alone;
}

// The region's next frame, and what has to stand before it. Empty: there is none to draw.
struct Composed { std::string opened, frame; };

Composed composed_(State& s, const Room& r) {
    if (!s.draw || Clock::now() < s.due) return {};
    auto frame = s.draw(r, static_cast<std::uint64_t>((Clock::now() - s.since) / kFrame));
    if (frame.empty()) return {};
    if (!frame.ends_with('\n')) frame += '\n';
    // Apart from what was said above it. A wait is one row, and is replaced by a result that may be alone.
    std::string opened;
    if (!s.transient) opened = opened_(s, r);
    if (s.before && s.page && *s.before != Kind::Step) frame.insert(0, "\n");
    s.widest = 0;
    for (const auto line : std::views::split(frame, '\n')) s.widest = std::max(s.widest, prose::columns(std::string_view(line)));
    s.epoch = elsewhere_();
    s.drawn_for = {r.width, r.height};
    s.shown = frame;
    return {std::move(opened), std::move(frame)};
}

std::string drawn_(State& s, const Room& r) {
    const auto next = composed_(s, r);
    return next.opened + next.frame;
}

// The region brought to its next frame: row by row where it stands as it was left, else erased and drawn
// again: after other output, in a window of another size, or one too low to reach its first row.
std::string redrawn_(State& s, const Room& r) {
    const auto shown = s.shown;
    const bool intact = !shown.empty() && s.epoch == elsewhere_()
                        && s.drawn_for == std::pair{r.width, r.height} && (r.width <= 0 || s.widest <= r.width)
                        && std::ranges::count(shown, '\n') < r.height;
    if (!intact) {
        const auto erase = erased_(s, r);
        return erase + drawn_(s, r);
    }
    const auto next = composed_(s, r);
    if (next.frame.empty()) return erased_(s, r);
    if (next.opened.empty()) return rewrite(shown, next.frame);
    return std::format("\x1b[{}A\r\x1b[J", std::ranges::count(shown, '\n')) + next.opened + next.frame;
}

void tick_(std::stop_token stop) {
    auto& s = state_();
    std::unique_lock lock(output_mutex());
    auto pause = kFrame;
    while (!stop.stop_requested()) {
        if (!s.draw) { pause = kFrame; s.wake.wait(lock, stop, [&] { return static_cast<bool>(s.draw); }); continue; }
        const auto begun = Clock::now();
        const auto r = room_(s, Stream::Out);
        std::size_t written = 0;
        if (begun >= s.due) {
            const auto frame = redrawn_(s, r);
            written = frame.size();
            put_(Stream::Out, frame);
        }
        const bool light = written <= kLight && Clock::now() - begun <= kQuick;
        pause = light ? std::max(pause / 2, kFrame) : std::min(pause * 2, kSlowest);
        s.wake.wait_for(lock, stop, pause, [] { return false; });
    }
}

bool apart_(std::optional<Kind> before, Kind kind) {
    if (!before || kind == Kind::Detail) return false;
    return *before != kind || kind == Kind::Rows || kind == Kind::Fields || kind == Kind::Message;
}

void live_(Draw draw, std::chrono::milliseconds delay, bool transient) {
    auto& s = state_();
    std::lock_guard guard(output_mutex());
    if (s.closed || !s.setup.readers.out) return;
    if (!s.draw) {
        s.since = Clock::now();
        s.due = s.since + delay;
    }
    s.draw = std::move(draw);
    s.transient = transient;
    if (!s.ticker.joinable()) {
        static const bool once = std::atexit(release) == 0;
        (void)once;
        s.ticker = std::jthread(tick_);
    }
    s.wake.notify_all();
}

// Under the lock.
std::string ended_(State& s) {
    s.draw = nullptr;
    return erased_(s, room_(s, Stream::Out));
}

std::string lower_(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
}

}  // namespace

std::mutex& output_mutex() {
    static std::mutex mutex;
    return mutex;
}

void wrote_elsewhere() { elsewhere_().fetch_add(1); }

void set_up(Setup setup) {
    std::lock_guard guard(output_mutex());
    auto& s = state_();
    std::lock_guard settings(settings_());
    s.read = setup.read ? std::make_shared<std::function<std::optional<std::string>()>>(std::move(setup.read)) : nullptr;
    s.setup = std::move(setup);
    s.background.reset();
}

theme::Depth depth_of(const mode::Environment& environment) {
    using theme::Depth;
    const auto value = [&](std::string_view name) { return environment(name).value_or(""); };
    // Present and not empty, as the NO_COLOR convention has it: `NO_COLOR=` clears an inherited value.
    if (!value("NO_COLOR").empty()) return Depth::None;
    const auto term = value("TERM");
    if (term == "dumb") return Depth::None;
    if (const auto said = lower_(value("COLORTERM")); said == "truecolor" || said == "24bit") return Depth::TrueColor;
    if (term == "linux" || term == "ansi" || term.starts_with("vt") || term.ends_with("-16color")) return Depth::Ansi16;
    if (term.contains("256color")) return Depth::Ansi256;
    return Depth::TrueColor;
}

theme::Depth forced_depth(const mode::Environment& environment) {
    using theme::Depth;
    if (!environment("NO_COLOR").value_or("").empty()) return Depth::None;
    const bool asked = std::ranges::any_of(std::array{"CLICOLOR_FORCE", "FORCE_COLOR"}, [&](std::string_view name) {
        const auto said = lower_(environment(name).value_or(""));
        return !said.empty() && said != "0" && said != "false";
    });
    if (!asked) return Depth::None;
    return depth_of([&](std::string_view name) { return name == "TERM" ? std::nullopt : environment(name); });
}

bool shows_unicode(const mode::Environment& environment, bool windows) {
    const auto value = [&](std::string_view name) { return environment(name).value_or(""); };
    if (value("TERM") == "linux") return false;   // the kernel's console: 512 glyphs, no braille
    if (windows && std::ranges::all_of(std::array<std::string_view, 4>{"TERM", "WT_SESSION", "TERM_PROGRAM", "ConEmuANSI"},
                                       [&](std::string_view name) { return value(name).empty(); }))
        return false;
    for (const std::string_view name : {"LC_ALL", "LC_CTYPE", "LANG"}) {
        const auto locale = value(name);
        if (locale.empty()) continue;
        const auto dot = locale.find('.');
        if (dot == std::string::npos) return true;   // no code set named (C, POSIX, en_US)
        const auto set = lower_(locale.substr(dot + 1, locale.find('@') - dot - 1));
        return set == "utf-8" || set == "utf8";
    }
    return true;
}

bool reflows(const mode::Environment& environment) {
    const auto value = [&](std::string_view name) { return environment(name).value_or(""); };
    return value("XTERM_VERSION").empty() && value("TERM") != "linux";
}

std::optional<theme::Background> background_of(const mode::Environment& environment) {
    const auto said = environment("COLORFGBG");
    if (!said) return std::nullopt;
    const auto last = std::string_view(*said).substr(said->rfind(';') + 1);
    int n = 0;
    const auto [end, ec] = std::from_chars(last.data(), last.data() + last.size(), n);
    if (ec != std::errc{} || end != last.data() + last.size() || n < 0 || n > 15) return std::nullopt;
    return n == 7 || n >= 9 ? theme::Background::Light : theme::Background::Dark;
}

std::optional<int> width_of(std::string_view text) {
    int w = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), w);
    if (ec != std::errc{} || end != text.data() + text.size() || w < 0) return std::nullopt;
    return w == 0 ? 0 : std::max(w, kNarrowest);
}

Setup detect(const mode::Declaration& declaration, const mode::Environment& environment) {
    Setup setup;
    setup.readers = mode::readers(mode::detect(declaration, environment));
    setup.depth = depth_of(environment);
    setup.forced = forced_depth(environment);
    setup.unicode = shows_unicode(environment);
    setup.reflows = reflows(environment);
    setup.background = [environment] { return background_of(environment).value_or(theme::Background::Dark); };
    setup.size = [] {
        namespace terminal = mcpplibs::os::terminal;
        auto size = terminal::size(terminal::stream::out);
        if (!size) size = terminal::size(terminal::stream::err);
        return size ? std::pair{static_cast<int>(size->columns), static_cast<int>(size->rows)} : std::pair{80, 24};
    };
    return setup;
}

Room room(Stream stream) { return room_(state_(), stream); }

// The cursor stands below the last row before and after. It goes to the first row and down from there, so
// that only the rows that differ are written; a row is erased as it is written, from its first column,
// because the cursor after a row as wide as the window stands on its last cell.
std::string rewrite(std::string_view shown, std::string_view frame) {
    const auto rows = [](std::string_view text) {
        std::vector<std::string_view> out;
        for (std::size_t end; (end = text.find('\n')) != std::string_view::npos; text.remove_prefix(end + 1))
            out.push_back(text.substr(0, end));
        return out;
    };
    const auto before = rows(shown), after = rows(frame);
    if (before == after) return {};
    std::string out = before.empty() ? std::string() : std::format("\x1b[{}A", before.size());
    std::size_t at = 0;
    const auto down = [&](std::size_t to) {
        if (to > at) out += std::format("\x1b[{}B", to - at);
        at = to;
        out += '\r';
    };
    for (std::size_t i = 0; i < std::min(before.size(), after.size()); ++i) {
        if (before[i] == after[i]) continue;
        down(i);
        out += "\x1b[K";
        out += after[i];
    }
    if (after.size() > before.size()) {
        down(before.size());
        for (std::size_t i = before.size(); i < after.size(); ++i) out += std::format("\x1b[K{}\n", after[i]);
    } else if (after.size() < before.size()) {
        down(after.size());
        out += "\x1b[J";
    } else {
        down(before.size());
    }
    return out;
}

void write(Stream stream, Kind kind, std::string_view text) {
    if (text.empty()) return;
    std::string block(text);
    if (!block.ends_with('\n')) block += '\n';
    std::lock_guard guard(output_mutex());
    auto& s = state_();
    if (!person_(s, stream)) {
        put_(stream, block);
        return;
    }
    const auto r = room_(s, stream);
    // The region is standard output's, and both streams end at the one terminal.
    if (s.setup.readers.out) put_(Stream::Out, s.transient ? ended_(s) : erased_(s, r));
    const bool row = kind == Kind::Result || kind == Kind::Step || kind == Kind::Detail;
    if (!s.before && !s.page && row && std::ranges::count(block, '\n') == 1) {
        s.alone = block;
        s.alone_epoch = elsewhere_();
    } else {
        block.insert(0, opened_(s, r) + (apart_(s.before, kind) ? "\n" : ""));
    }
    put_(stream, block);
    if (kind != Kind::Detail) s.before = kind;
    else if (!s.before) s.before = Kind::Result;
    if (s.setup.readers.out) put_(Stream::Out, drawn_(s, room_(s, Stream::Out)));
}

void ask(Stream stream, std::string_view text) {
    std::lock_guard guard(output_mutex());
    auto& s = state_();
    put_(Stream::Out, ended_(s));
    const auto r = room_(s, stream);
    put_(stream, (r.terminal ? opened_(s, r) + (s.before ? "\n" : "") : std::string()) + std::string(text));
    s.before = Kind::Text;
}

std::optional<std::string> answer() {
    std::shared_ptr<std::function<std::optional<std::string>()>> read;
    {
        std::lock_guard guard(output_mutex());
        read = state_().read;
    }
    if (read) return (*read)();
    std::string line;
    if (!std::getline(std::cin, line)) return std::nullopt;
    return line;
}

std::function<std::optional<keys::Press>()> presses() {
    {
        std::lock_guard guard(output_mutex());
        if (const auto& press = state_().setup.press) return press;
    }
    auto opened = keys::Reader::open();
    if (!opened) return {};
    // Shared by the copies of the function: the last one gives the terminal back.
    struct Keyboard {
        keys::Reader reader;
        std::deque<keys::Press> pressed;
    };
    return [keyboard = std::make_shared<Keyboard>(std::move(*opened))] -> std::optional<keys::Press> {
        auto& [reader, pressed] = *keyboard;
        while (pressed.empty()) {
            const auto read = reader.read(std::chrono::hours(1));
            if (!read) return std::nullopt;
            pressed.append_range(*read);
        }
        const auto first = pressed.front();
        pressed.pop_front();
        return first;
    };
}

void live(Draw draw, std::chrono::milliseconds delay) { live_(std::move(draw), delay, false); }

void refresh() {
    std::lock_guard guard(output_mutex());
    auto& s = state_();
    if (s.draw && Clock::now() >= s.due) put_(Stream::Out, redrawn_(s, room_(s, Stream::Out)));
}

void live_end() {
    std::lock_guard guard(output_mutex());
    put_(Stream::Out, ended_(state_()));
}

void status(std::string text, std::optional<Clock::time_point> since) {
    live_([text = std::move(text), since](const Room& r, std::uint64_t tick) {
        const auto seconds = since ? std::chrono::duration_cast<std::chrono::seconds>(Clock::now() - *since).count() : static_cast<std::int64_t>(tick / 10);
        const std::string elapsed = seconds >= (since ? 1 : 3) ? std::format("  {} s", seconds) : "";
        const auto shown = prose::elide(text, r.width - kText - 1 - prose::columns(elapsed));
        return theme::paint({{std::string(kMargin, ' ') + std::string(glyph::icon(r.icons, glyph::Icon::Busy, tick)), prose::Role::Accent},
                             {" " + shown}, {elapsed, prose::Role::Muted}}, r.palette);
    }, std::chrono::milliseconds(300), true);
}

void release() {
    auto& s = state_();
    {
        std::lock_guard guard(output_mutex());
        put_(Stream::Out, ended_(s));
        if (s.page && s.before) put_(s.setup.readers.out ? Stream::Out : Stream::Err, "\n");
        s.page = false;
        s.before.reset();
        s.alone.clear();
    }
    if (s.ticker.joinable()) {
        s.ticker.request_stop();
        s.ticker.join();
        s.ticker = {};
    }
}

void close() {
    std::lock_guard guard(output_mutex());
    auto& s = state_();
    s.closed = true;
    put_(Stream::Out, ended_(s));
}

}  // namespace mcpplibs::cliui::screen
