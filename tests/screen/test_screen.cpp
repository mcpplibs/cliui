// The one writer (docs/output.md §5): the space between blocks, the region that is drawn again, questions.
// What it writes goes into a string here; no terminal is asked and none is written to.
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;
using screen::Kind;
using screen::Stream;

namespace {

struct Seen {
    std::string out, err;
};

Seen& seen() {
    static Seen seen;
    return seen;
}

// A screen that nothing has been written to, whose streams are read as `readers` says.
void begin(mode::Readers readers, std::vector<std::optional<std::string>> answers = {}) {
    screen::release();
    screen::set_up({.readers = readers,
                    .icons = glyph::Set::Line,
                    .size = [] { return std::pair{80, 24}; },
                    .write = [](Stream stream, std::string_view text) { (stream == Stream::Out ? seen().out : seen().err) += text; },
                    .read = [answers = std::move(answers), at = std::size_t{0}]() mutable {
                        return at < answers.size() ? answers[at++] : std::nullopt;
                    }});
    std::lock_guard guard(screen::output_mutex());
    seen() = {};
}

std::string out() {
    std::lock_guard guard(screen::output_mutex());
    return seen().out;
}

bool eventually(const std::function<bool()>& is) {
    for (const auto until = std::chrono::steady_clock::now() + std::chrono::seconds(20); std::chrono::steady_clock::now() < until;
         std::this_thread::sleep_for(std::chrono::milliseconds(5)))
        if (is()) return true;
    return is();
}

constexpr mode::Readers kPerson{.out = true, .err = true, .ask = true};

}  // namespace

UTest Screen__AProgramGetsTheTextAsItIsGiven{"Screen.AProgramGetsTheTextAsItIsGiven", [] {
    begin({});
    screen::write(Stream::Out, Kind::Result, "one");
    screen::write(Stream::Out, Kind::Rows, "two\nthree\n");
    screen::write(Stream::Err, Kind::Message, "four\n");
    screen::live([](const screen::Room&, std::uint64_t) { return std::string("region\n"); }, std::chrono::milliseconds(0));
    screen::status("waiting");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    screen::release();
    expect(eq(out(), std::string("one\ntwo\nthree\n")));
    expect(eq(seen().err, std::string("four\n")));
    const auto room = screen::room();
    expect(!room.terminal && room.width == 0 && room.palette.depth == theme::Depth::None && room.icons == glyph::Set::Symbols);
}};

UTest Screen__OneRowStandsAlone{"Screen.OneRowStandsAlone", [] {
    begin(kPerson);
    screen::write(Stream::Out, Kind::Result, "one");
    screen::release();
    expect(eq(out(), std::string("one\n")));
}};

// More than one row is set off from the prompts; the row that was alone moves down.
UTest Screen__TheSpaceBetweenBlocks{"Screen.TheSpaceBetweenBlocks", [] {
    begin(kPerson);
    screen::write(Stream::Out, Kind::Result, "a");
    screen::write(Stream::Out, Kind::Result, "b");
    screen::write(Stream::Out, Kind::Detail, "c");
    screen::write(Stream::Out, Kind::Rows, "d");
    screen::write(Stream::Out, Kind::Total, "e");
    screen::release();
    expect(eq(out(), std::string("a\n" "\x1b[1A\r\x1b[J\na\n" "b\n" "c\n" "\nd\n" "\ne\n" "\n")));
}};

UTest Screen__TheRoomIsTheWindows{"Screen.TheRoomIsTheWindows", [] {
    begin(kPerson);
    const auto room = screen::room(Stream::Err);
    expect(room.terminal);
    expect(eq(room.width, 79)) << "the last column of the window stays free";
    expect(eq(room.height, 24));
    expect(room.icons == glyph::Set::Line);
    screen::set_up({.readers = kPerson, .unicode = false, .width = 0});
    expect(eq(screen::room().width, 0));
    expect(screen::room().icons == glyph::Set::Ascii);
    screen::set_up({.width = 50});
    expect(eq(screen::room().width, 50)) << "a stated width holds for any destination";
}};

// A terminal answers in its own time, so it is asked when a colour is first wanted, and once.
UTest Screen__TheBackgroundIsAskedOnce{"Screen.TheBackgroundIsAskedOnce", [] {
    const auto asked = std::make_shared<int>(0);
    const auto setup = [&](theme::Depth depth, mode::Readers readers) {
        *asked = 0;
        screen::set_up({.readers = readers, .depth = depth, .background = [asked] { ++*asked; return theme::Background::Light; }});
    };
    setup(theme::Depth::TrueColor, kPerson);
    expect(eq(*asked, 0));
    expect(screen::room().palette.colors == theme::current().light);
    expect(screen::room(Stream::Err).palette.colors == theme::current().light);
    expect(eq(*asked, 1));
    for (const auto depth : {theme::Depth::None, theme::Depth::Ansi16}) {
        setup(depth, kPerson);
        (void)screen::room();
        expect(eq(*asked, 0)) << "without colours, and with the terminal's own, it does not matter";
    }
    setup(theme::Depth::TrueColor, {});
    (void)screen::room();
    expect(eq(*asked, 0)) << "nobody reads";
}};

UTest Screen__ColoursAreForcedOnPlainText{"Screen.ColoursAreForcedOnPlainText", [] {
    const auto depth = [](std::map<std::string, std::string, std::less<>> set) {
        return screen::forced_depth([set = std::move(set)](std::string_view name) {
            const auto it = set.find(name);
            return it == set.end() ? std::nullopt : std::optional(it->second);
        });
    };
    using theme::Depth;
    expect(depth({}) == Depth::None);
    expect(depth({{"CLICOLOR_FORCE", "1"}, {"TERM", "dumb"}}) == Depth::TrueColor) << "no terminal is asked";
    expect(depth({{"FORCE_COLOR", "true"}}) == Depth::TrueColor);
    expect(depth({{"FORCE_COLOR", "0"}}) == Depth::None);
    expect(depth({{"FORCE_COLOR", "False"}}) == Depth::None);
    expect(depth({{"FORCE_COLOR", "1"}, {"NO_COLOR", "1"}}) == Depth::None);
    screen::set_up({.forced = Depth::Ansi16});
    const auto room = screen::room();
    expect(!room.terminal && room.width == 0);
    expect(eq(theme::paint({{"here", prose::Role::Success}}, room.palette), std::string("\x1b[32mhere\x1b[0m")));
}};

UTest Screen__TheRegionStandsUnderWhatIsWritten{"Screen.TheRegionStandsUnderWhatIsWritten", [] {
    begin(kPerson);
    screen::live([](const screen::Room&, std::uint64_t) { return std::string("region\n"); }, std::chrono::milliseconds(0));
    expect(fatal(eventually([] { return out().contains("region"); })));
    screen::write(Stream::Out, Kind::Result, "above");
    // Taken away, written over, drawn again under it.
    expect(out().contains("\x1b[1A\r\x1b[Jabove\n")) << out();
    expect(out().ends_with("region\n")) << out();
    screen::live_end();
    expect(out().ends_with("\x1b[J")) << out();
    const auto ended = out();
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    expect(eq(out(), ended)) << "nothing draws after its end";
    screen::release();
}};

UTest Screen__ARegionThatDoesNotChangeIsNotWritten{"Screen.ARegionThatDoesNotChangeIsNotWritten", [] {
    begin(kPerson);
    screen::live([](const screen::Room&, std::uint64_t) { return std::string("still\n"); }, std::chrono::milliseconds(0));
    expect(fatal(eventually([] { return out().contains("still"); })));
    const auto first = out();
    std::this_thread::sleep_for(std::chrono::milliseconds(350));
    expect(eq(out(), first));
    screen::release();
}};

UTest Screen__ARegionMayAskForARoom{"Screen.ARegionMayAskForARoom", [] {
    begin(kPerson);
    screen::live([](const screen::Room&, std::uint64_t) { return std::format("err is {} wide\n", screen::room(Stream::Err).width); },
                 std::chrono::milliseconds(0));
    expect(eventually([] { return out().contains("err is 79 wide"); })) << out();
    screen::release();
}};

// What another writer put on the terminal is under the cursor: the region is not erased over it.
// A phone that is turned: the rows that stood there are broken by the terminal, and all of them go.
UTest Screen__ARegionInANarrowerWindowLeavesNothing{"Screen.ARegionInANarrowerWindowLeavesNothing", isolate{}, [] {
    for (const bool reflows : {true, false}) {
        const auto columns = std::make_shared<std::atomic<int>>(80);
        screen::release();
        screen::set_up({.readers = kPerson, .reflows = reflows, .icons = glyph::Set::Line, .size = [columns] { return std::pair{columns->load(), 24}; },
                        .write = [](Stream stream, std::string_view text) { (stream == Stream::Out ? seen().out : seen().err) += text; }});
        { std::lock_guard guard(screen::output_mutex()); seen() = {}; }
        const std::string row(70, 'x');
        screen::live([row](const screen::Room& room, std::uint64_t) { return room.width > 60 ? row + "\n" + row + "\nshort\n" : std::string("narrow\n"); }, std::chrono::milliseconds(0));
        expect(fatal(eventually([&] { return out().contains("short"); })));
        *columns = 40;
        expect(fatal(eventually([&] { return out().contains("narrow"); })));
        // Two rows of 70 stand on two each of 40; the third and the blank one above them, which is the region's, on one.
        const auto drawn = out();
        const auto erased = drawn.substr(drawn.find("short") + 5);
        expect(erased.contains(std::format("\x1b[{}A\r\x1b[J", std::ranges::count(drawn.substr(0, drawn.find("short") + 6), '\n') - 1 + (reflows ? 2 : 0)))
               || erased.contains(std::format("\x1b[{}A\r\x1b[J", std::ranges::count(drawn.substr(0, drawn.find("short") + 6), '\n') + (reflows ? 2 : 0)))) << reflows << drawn;
        screen::live_end();
    }
    screen::release();
}};

UTest Screen__AfterAnotherWriterTheRegionIsDrawnBelow{"Screen.AfterAnotherWriterTheRegionIsDrawnBelow", [] {
    begin(kPerson);
    screen::live([](const screen::Room&, std::uint64_t) { return std::string("region\n"); }, std::chrono::milliseconds(0));
    expect(fatal(eventually([] { return out().contains("region"); })));
    {
        std::lock_guard guard(screen::output_mutex());
        seen().out += "a log line\n";
        screen::wrote_elsewhere();
    }
    expect(eventually([] { return out().ends_with("region\n") && out().find("a log line") < out().rfind("region"); })) << out();
    expect(!out().contains("\x1b[J")) << out();
    screen::release();
}};

UTest Screen__AWaitEndsWithTheNextOutput{"Screen.AWaitEndsWithTheNextOutput", [] {
    begin(kPerson);
    screen::status("looking");
    expect(fatal(eventually([] { return out().contains("looking"); })));
    screen::write(Stream::Out, Kind::Result, "found");
    expect(out().ends_with("\x1b[J" "found\n")) << out();
    const auto ended = out();
    std::this_thread::sleep_for(std::chrono::milliseconds(250));
    expect(eq(out(), ended));
    screen::release();
}};

UTest Screen__AWaitSaysHowLongItsCauseHasLasted{"Screen.AWaitSaysHowLongItsCauseHasLasted", [] {
    begin(kPerson);
    screen::status("waiting for example.org", std::chrono::steady_clock::now() - std::chrono::seconds(7));
    expect(eventually([] { return out().contains("waiting for example.org  7 s"); })) << out();
    screen::release();
}};

UTest Screen__TheProgressOfARunIsShownInTheRegion{"Screen.TheProgressOfARunIsShownInTheRegion", [] {
    begin(kPerson);
    progress::Work work{.items = {{.name = "xim:one@1.0", .state = progress::Work::State::Fetching, .total = 100, .have = 50}}, .seconds = 1.0};
    progress::show(work, std::make_shared<progress::Picture>());
    expect(eventually([] { return out().contains("50%"); })) << out();
    screen::release();
}};

UTest Screen__AQuestionAndItsAnswer{"Screen.AQuestionAndItsAnswer", [] {
    begin(kPerson, {"y", "", "no", std::nullopt});
    expect(confirm("remove it?", false) == std::optional(true));
    expect(eq(seen().err, std::string("\n ⠕  remove it? [y/N] "))) << "a question is set off from what stood before";
    expect(confirm("go on?", true) == std::optional(true));
    expect(confirm("go on?", true) == std::optional(false));
    expect(!confirm("go on?", true)) << "the end of input is not the default";
    expect(eq(out(), std::string()));
    screen::release();
}};

UTest Screen__NoRegionComesAfterClose{"Screen.NoRegionComesAfterClose", isolate{}, [] {
    begin(kPerson);
    screen::close();
    screen::live([](const screen::Room&, std::uint64_t) { return std::string("region\n"); }, std::chrono::milliseconds(0));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    expect(eq(out(), std::string()));
}};
