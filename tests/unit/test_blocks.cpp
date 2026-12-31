// What a person sees is made of blocks, and a block is a pure function of the room it is drawn in
// (docs/output.md §3).
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;
namespace ui = mcpplibs::cliui;

namespace {

constexpr std::array<int, 5> kWidths{24, 40, 60, 80, 120};

screen::Room window(int width, glyph::Set icons = glyph::Set::Line, bool color = false) {
    return {.width = width, .height = 24, .terminal = true,
            .palette = theme::palette(color ? theme::Depth::TrueColor : theme::Depth::None), .icons = icons};
}

std::vector<std::string> lines(std::string_view text) {
    std::vector<std::string> out;
    for (const auto part : std::views::split(text, '\n')) out.emplace_back(std::string_view(part));
    if (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

// The words of a drawing, without where it breaks: what must be the same at every width.
std::string words(std::string_view drawn) {
    std::string out;
    for (const char c : drawn) if (c != ' ' && c != '\n') out += c;
    return out;
}

std::string uncoloured(std::string_view text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\033') { i = text.find('m', i); continue; }
        out += text[i];
    }
    return out;
}

ui::Message refusal() {
    return {.mark = Mark::Failed,
            .summary = "ninja is 1.12.1 in this SubOS's declaration, so 9.9 would not run here",
            .facts = {{"from", {{"@xlings/subos/default/xlings.toml"}}}, {"to switch", {{"xlings install writes the new version into the declaration"}}}},
            .next = {{"xlings install ninja@9.9", "change the declaration and install it"}},
            .remarks = {"nothing was changed"}};
}

ui::Fields panel() {
    return {.title = prose::qualified_name("xim:ninja"),
            .about = {{"a small build system with a focus on speed"}},
            .groups = {{{"description", {{"what it is, in a sentence of its own"}}}, {"repo", {{"https://github.com/ninja-build/ninja"}}}, {"status", {{"stable"}}}},
                       {{.label = "active", .value = {{"1.12.1", prose::Role::Plain, true}}, .mark = Mark::Current, .remark = {{"from @xlings/subos/default/xlings.toml", prose::Role::Muted}}},
                        {"xpkg path", {{"@xlings/data/xpkgs/xim-x-ninja"}}}}}};
}

ui::Fields versions(bool folded) {
    std::vector<ui::Text> all;
    for (int i = 40; i > 0; --i) all.push_back({{std::format("1.{}.0", i), prose::Role::Plain, false, true}});
    return {.groups = {{{.label = "available", .list = std::move(all), .folded = folded, .more = "… {} more"}}}};
}

ui::Rows listing() {
    ui::Rows rows{.columns = {{Overflow::Keep}, {Overflow::Keep}, {Overflow::Cut}}};
    rows.rows.push_back({.cells = {{{"xim:glibc@2.44.3"}}, {{"inactive"}}, {{"the GNU C library, as the toolchains of this index link it"}}}});
    rows.rows.push_back({.cells = {{{"xim:jq@1.8.2"}}, {{"declared"}}, {{"a command line JSON processor"}}}});
    return rows;
}

}  // namespace

// A word or a command that is wider than the window by itself.
bool stands_alone(std::string_view row) {
    if (const auto text = row.find("xlings "); text != row.npos && prose::columns(row.substr(0, text)) <= screen::kText) return true;
    const auto from = row.find_first_not_of(' ');
    return from != row.npos && !row.substr(from).contains(' ');
}

// The names of the columns stand over them, and are not there where there is no row. In a pipe a line is found by its first word.
UTest Rows__AColumnHasItsName{"Rows.AColumnHasItsName", [] {
    ui::Rows runs{.columns = {{Overflow::Keep, true}, {Overflow::Keep}, {Overflow::Cut}}, .header = {"RUN", "STATE", "COMMAND"},
                  .rows = {{.cells = {{{"7"}}, {{"running"}}, {{"make"}}}}, {.cells = {{{"12"}}, {{"paused"}}, {{"make check"}}}}}};
    expect(eq(ui::draw(runs, Room{}), std::string("RUN  STATE    COMMAND\n  7  running  make\n 12  paused   make check\n"))) << ui::draw(runs, Room{});
    expect(eq(ui::draw(runs, window(80)), std::string("    RUN  STATE    COMMAND\n      7  running  make\n     12  paused   make check\n"))) << ui::draw(runs, window(80));
    runs.rows.front().mark = ui::Mark::Warn;
    expect(ui::draw(runs, Room{}).starts_with("   RUN  STATE")) << "beside a mark there is room for it: " << ui::draw(runs, Room{});
    runs.rows = {};
    expect(ui::draw(runs, Room{}).empty());
}};

// V121, V122: a narrow window moves words to other rows. It takes none away, and only a word with no
// place to break is wider than the window.
UTest UiBlocks__AWindowMovesWordsAndTakesNone{"UiBlocks.AWindowMovesWordsAndTakesNone", [] {
    const auto wide = words(ui::draw(refusal(), window(120))), wide_panel = words(ui::draw(panel(), window(120)));
    for (const int width : kWidths) {
        for (const auto& drawn : {ui::draw(refusal(), window(width)), ui::draw(panel(), window(width))})
            for (const auto& row : lines(drawn))
                expect(prose::columns(row) <= width || stands_alone(row)) << width << ": " << row;
        // In a compact window a command has its line to itself: the icon is not there.
        const bool alone = ui::compact(window(width));
        expect(eq(words(ui::draw(refusal(), window(width))), alone ? wide.substr(0, wide.rfind("⠕")) + wide.substr(wide.rfind("⠕") + std::string_view("⠕").size()) : wide)) << "at " << width;
        expect(eq(words(ui::draw(panel(), window(width))), wide_panel)) << "at " << width;
    }
}};

// A command is copied from the screen: it is never cut, and never broken by us.
UTest UiBlocks__ACommandStaysOnOneRow{"UiBlocks.ACommandStaysOnOneRow", [] {
    for (const int width : kWidths) {
        const auto rows = lines(ui::draw(refusal(), window(width)));
        expect(std::ranges::any_of(rows, [](const auto& r) { return r.contains("xlings install ninja@9.9"); })) << "at " << width;
    }
}};

// One that the window holds, and not from the text column on, begins further out; one longer than the window is whole.
UTest UiBlocks__ACommandThatFitsTheWindowStaysInIt{"UiBlocks.ACommandThatFitsTheWindowStaysInIt", [] {
    const std::vector<Command> ways{{"tool --agent-skill-doc", "how it is used"}, {"tool list", "all"}};
    for (const auto& [width, row] : {std::pair<int, std::string>{26, "    tool --agent-skill-doc"}, {24, "  tool --agent-skill-doc"},
                                     {22, "tool --agent-skill-doc"}, {20, "    tool --agent-skill-doc"}}) {
        const auto rows = lines(ui::draw(std::span<const Command>(ways), window(width)));
        expect(eq(rows.front(), row)) << width;
        expect(std::ranges::contains(rows, std::string("    tool list"))) << width;
    }
}};

// Only a description is shortened, it says so, and every identifier is whole.
UTest UiBlocks__OnlyADescriptionIsShortened{"UiBlocks.OnlyADescriptionIsShortened", [] {
    for (const int width : kWidths) {
        const auto drawn = ui::draw(listing(), window(width));
        for (std::string_view whole : {"xim:glibc@2.44.3", "xim:jq@1.8.2", "inactive", "declared"}) expect(drawn.contains(whole)) << width << ": " << drawn;
        for (const auto& row : lines(drawn)) expect(le(prose::columns(row), width)) << width << ": " << row;
    }
    expect(ui::draw(listing(), window(60)).contains("…"));
    expect(!ui::draw(listing(), window(120)).contains("…"));
}};

// The text of a row begins at one column, whatever stands before it and whatever set draws it.
UTest UiBlocks__TextBeginsAtOneColumn{"UiBlocks.TextBeginsAtOneColumn", [] {
    for (const auto set : {glyph::Set::Line, glyph::Set::Block, glyph::Set::Ascii})
        for (const auto mark : {Mark::None, Mark::Done, Mark::Failed, Mark::Warn, Mark::Current, Mark::Next}) {
            const auto lead = ui::lead(mark, window(80, set));
            expect(eq(prose::columns(lead), screen::kText)) << glyph::name(set);
            expect(prose::plain(lead).starts_with(' ')) << glyph::name(set) << ": the first column is empty";
        }
}};

// V128: every icon is two columns, a set's icons differ, a frame of `Busy` is no other state's icon,
// and `ascii` is ASCII.
UTest UiBlocks__TheIconsOfASet{"UiBlocks.TheIconsOfASet", [] {
    using enum glyph::Icon;
    for (const auto set : {glyph::Set::Line, glyph::Set::Block, glyph::Set::Ascii}) {
        std::set<std::string_view> still;
        for (const auto icon : {Wait, Done, Failed, Warn, Current, Next}) {
            const auto drawn = glyph::icon(set, icon);
            expect(eq(prose::columns(drawn), 2)) << glyph::name(set);
            expect(still.insert(drawn).second) << glyph::name(set) << ": two states look alike";
            if (set == glyph::Set::Ascii) expect(std::ranges::all_of(drawn, [](unsigned char c) { return c < 0x80; }));
        }
        for (std::uint64_t tick = 0; tick < 24; ++tick) {
            const auto frame = glyph::icon(set, Busy, tick);
            expect(eq(prose::columns(frame), 2));
            expect(!still.contains(frame)) << glyph::name(set) << " tick " << tick;
        }
    }
}};

// V123: a block has no blank line at its ends, none doubled, and nothing after a row's last word.
UTest UiBlocks__ABlockKeepsNoSpaceOfItsOwn{"UiBlocks.ABlockKeepsNoSpaceOfItsOwn", [] {
    for (const int width : kWidths)
        for (const auto& drawn : {ui::draw(refusal(), window(width)), ui::draw(panel(), window(width)), ui::draw(listing(), window(width))}) {
            expect(!drawn.starts_with('\n'));
            expect(drawn.ends_with('\n') && !drawn.ends_with("\n\n"));
            expect(!drawn.contains("\n\n\n"));
            for (const auto& row : lines(drawn)) expect(row.empty() || !row.ends_with(' ')) << "[" << row << "]";
        }
}};

// V124: colour is beside the text, never instead of it.
UTest UiBlocks__ColourSaysNothingByItself{"UiBlocks.ColourSaysNothingByItself", [] {
    for (const int width : kWidths) {
        expect(eq(uncoloured(ui::draw(refusal(), window(width, glyph::Set::Block, true))), ui::draw(refusal(), window(width, glyph::Set::Block))));
        expect(eq(uncoloured(ui::draw(panel(), window(width, glyph::Set::Line, true))), ui::draw(panel(), window(width))));
    }
}};

// The values of a panel stand in one column; one that does not fit stands under its label, and the others
// stay. In a window where most do not fit, every value stands under its label.
UTest UiBlocks__AValueThatFitsStaysInItsColumn{"UiBlocks.AValueThatFitsStaysInItsColumn", [] {
    const auto has = [&](int width, std::string_view row) { return std::ranges::contains(lines(ui::draw(panel(), window(width))), row); };
    expect(has(44, "    status        stable")) << ui::draw(panel(), window(44));
    expect(has(44, "    repo"));
    expect(has(32, "    description") && has(32, "    status") && has(32, "      stable")) << ui::draw(panel(), window(32));
}};

// V133: what qualifies a value stands beside it where the row holds both, and whole under it where it does not.
UTest UiBlocks__ARemarkStaysTogether{"UiBlocks.ARemarkStaysTogether", [] {
    expect(ui::draw(panel(), window(80)).contains("1.12.1   from @xlings/subos/default/xlings.toml\n")) << ui::draw(panel(), window(80));
    const auto rows = lines(ui::draw(panel(), window(60)));
    expect(std::ranges::any_of(rows, [](const auto& r) { return r.ends_with("1.12.1"); }));
    expect(std::ranges::any_of(rows, [](const auto& r) { return r.ends_with("  from @xlings/subos/default/xlings.toml"); })) << ui::draw(panel(), window(60));
}};

// V134: many values alike are one row that counts the rest, or all of them in columns.
UTest UiBlocks__AListIsOneRowOrAllOfIt{"UiBlocks.AListIsOneRowOrAllOfIt", [] {
    for (const int width : kWidths) {
        // Beside its label, or under it where the window holds not even one value and the count.
        const auto rows = lines(ui::draw(versions(true), window(width)));
        expect(fatal(eq(rows.size(), width < 40 ? std::size_t{2} : std::size_t{1}))) << width << ": " << rows.front();
        const auto& row = rows.back();
        expect(le(prose::columns(row), width)) << width << ": " << row;
        expect(row.contains("1.40.0") && row.ends_with(" more")) << row;
        const auto more = std::string_view(row).substr(row.find("… ") + 4);
        const auto shown = std::ranges::count(row, '.') / 2;
        expect(eq(shown + std::stoi(std::string(more)), 40)) << "what is shown and what is counted are all of them: " << row;
        const auto all = ui::draw(versions(false), window(width));
        for (int i = 1; i <= 40; ++i) expect(all.contains(std::format(" 1.{}.0", i))) << width << ": " << i;
        for (const auto& row : lines(all)) expect(le(prose::columns(row), width)) << width << ": " << row;
    }
}};

// V132: the window's width is the only limit a row has.
UTest UiBlocks__AWideWindowIsUsed{"UiBlocks.AWideWindowIsUsed", [] {
    const std::string sentence = "a sentence of more than one hundred and twenty columns stands on one row of a window that is wide enough for all of its many words";
    expect(eq(lines(ui::draw(ui::Result{.mark = Mark::Done, .text = {{sentence}}}, window(200))).size(), std::size_t{1}));
    expect(eq(lines(ui::draw(ui::Fields{.groups = {{{"what", {{sentence}}}}}}, window(200))).size(), std::size_t{1}));
}};

UTest UiBlocks__AMessageKeepsTheIndentOfItsLines{"UiBlocks.AMessageKeepsTheIndentOfItsLines", [] {
    const auto drawn = ui::draw(ui::Message{.mark = Mark::Warn, .summary = "two sources failed\n  the first of them, whose reason takes more than one row of this window\n  the second"}, window(40));
    const auto rows = lines(drawn);
    for (std::size_t i = 1; i < rows.size(); ++i) expect(rows[i].starts_with("      ") && rows[i][6] != ' ') << drawn;
}};

// V135: a package is named one way wherever it is named: its name stands out, its index and version do not.
UTest UiBlocks__APackageIsNamedOneWay{"UiBlocks.APackageIsNamedOneWay", [] {
    const auto name = theme::paint(prose::Span{"gcc", prose::Role::Plain, true}, theme::palette(theme::Depth::TrueColor));
    const auto sentence = ui::draw(ui::Result{.mark = Mark::Done, .text = prose::read("xim:gcc@16.1.0 is already installed")}, window(80, glyph::Set::Line, true));
    const auto row = ui::draw(ui::Rows{.columns = {{Overflow::Keep}}, .rows = {{.cells = {prose::qualified_name("xim:gcc@16.1.0")}}}}, window(80, glyph::Set::Line, true));
    const auto candidates = ui::draw(ui::Message{.mark = Mark::Failed, .summary = "two", .facts = {{"candidates", prose::read("xim:gcc@16.1.0, xim:gcc-runtime@16.1.0")}}}, window(80, glyph::Set::Line, true));
    for (const auto& drawn : {sentence, row, candidates}) expect(drawn.contains(name)) << drawn;
}};

// V130's plain side: where nobody looks at a terminal, the panel is the text it has been.
UTest UiBlocks__OffATerminalAPanelIsPlain{"UiBlocks.OffATerminalAPanelIsPlain", [] {
    const auto drawn = ui::draw(panel(), screen::Room{});
    for (const char c : drawn) expect(c != '\033');
    expect(drawn.contains("repo          https://github.com/ninja-build/ninja") || drawn.contains("repo         https://github.com/ninja-build/ninja")) << drawn;
}};

// A program that looks for `error:` in a log finds it; a person sees the mark.
UTest Blocks__AWordStandsForTheMarkInPlainText{"Blocks.AWordStandsForTheMarkInPlainText", [] {
    auto message = refusal();
    message.word = "error";
    const auto plain = lines(draw(message, screen::Room{}));
    expect(eq(plain[0], std::string("error: ninja is 1.12.1 in this SubOS's declaration, so 9.9 would not run here")));
    expect(eq(plain[1], std::string("   from       @xlings/subos/default/xlings.toml")));
    expect(eq(draw(message, window(80)), draw(refusal(), window(80))));
}};

// Names before their descriptions, one of them much wider than the others (`Overflow::Reach`).
const std::vector<Command> kWays{{"tool <command> -h", "a command's options and examples"},
                                 {"tool --agent-skill-doc", "how an agent uses it; every command takes it"},
                                 {"https://example.org/a/rather/long/way/to/the/documentation", "the documentation"},
                                 {"tool --help --all", "3 more commands"}};

UTest Reach__OneWideNameStandsBesideItsDescription{"Reach.OneWideNameStandsBesideItsDescription", [] {
    const std::vector<std::string> expected{" ⠕  tool <command> -h        a command's options and examples",
                                            " ⠕  tool --agent-skill-doc   how an agent uses it; every command takes it",
                                            " ⠕  https://example.org/a/rather/long/way/to/the/documentation   the documentation",
                                            " ⠕  tool --help --all        3 more commands"};
    expect(eq(lines(ui::draw(std::span<const Command>(kWays), window(100))), expected));
}};

UTest Reach__WhereTheRowHasNoRoomItStandsUnderIt{"Reach.WhereTheRowHasNoRoomItStandsUnderIt", [] {
    const std::vector<std::string> expected{" ⠕  tool <command> -h        a command's options and",
                                            "                             examples",
                                            " ⠕  tool --agent-skill-doc   how an agent uses it; every",
                                            "                             command takes it",
                                            " ⠕  https://example.org/a/rather/long/way/to/the/documentation",
                                            "                             the documentation",
                                            " ⠕  tool --help --all        3 more commands"};
    expect(eq(lines(ui::draw(std::span<const Command>(kWays), window(60))), expected));
}};

UTest Reach__NamesThatAreWideAlikeAreAColumn{"Reach.NamesThatAreWideAlikeAreAColumn", [] {
    const std::vector<Command> two{{"tool info acme.widget --agent-skill-doc", "how it is used"}, {"tool add acme.widget", "adds it"}};
    const auto wide = lines(ui::draw(std::span<const Command>(two), window(80)));
    expect(eq(wide.size(), 2u));
    expect(eq(wide[0].find("how it"), wide[1].find("adds it")));
    // One of two is not one of many: each has its purpose under it.
    const std::vector<std::string> narrow{" ⠕  tool info acme.widget --agent-skill-doc", "    how it is used", " ⠕  tool add acme.widget", "    adds it"};
    expect(eq(lines(ui::draw(std::span<const Command>(two), window(56))), narrow));
}};

// Names nearly alike: a few are wider, and one column for every description takes a row more at most.
UTest Reach__NamesNearlyAlikeAreOneColumn{"Reach.NamesNearlyAlikeAreOneColumn", [] {
    Rows commands{.columns = {{Overflow::Reach}, {Overflow::Wrap}}, .hang = 2};
    for (std::string name : {"new <name>", "use <name>", "list", "remove <name>", "status", "start <name>", "stop <name>", "log <name>",
                             "run [program]...", "upgrade <name>", "port <port> [here]", "at <node> <command>..."})
        commands.rows.push_back({.cells = {{{name}}, {{name == "list" ? "|a longer sentence, which takes a second row at 80 only" : "|what the command does"}}}});
    for (const int width : {60, 72, 80, 100, 120}) {
        std::set<std::size_t> columns;
        for (const auto& row : lines(ui::draw(commands, window(width))))
            if (const auto at = row.find('|'); at != std::string::npos) columns.insert(at);
        expect(eq(columns.size(), 1u)) << width << "\n" << ui::draw(commands, window(width));
    }
}};
UTest Reach__EveryWidthHoldsItsRows{"Reach.EveryWidthHoldsItsRows", [] {
    const Rows options{.columns = {{Overflow::Reach}, {Overflow::Wrap}},
                       .rows = {{.cells = {{{"-q, --quiet"}}, {{"Print results and errors only"}}}},
                                {.cells = {{{"    --lock-wait <duration>"}}, {{"Wait this long for another program's lock"}}}},
                                {.cells = {{{"    --reproducibility <strict|default|relaxed>"}}, {{"How fixed the inputs are"}}}},
                                {.cells = {{{"-h, --help"}}, {{"Print help"}}}}},
                       .hang = 2};
    const auto said = words(ui::draw(options, window(200)));
    for (int width = 34; width <= 200; ++width) {
        const auto drawn = ui::draw(options, window(width));
        expect(eq(words(drawn), said)) << width;
        for (const auto& row : lines(drawn)) expect(prose::columns(row) <= width) << width << " [" << row << "]";
    }
}};

UTest Rows__AColumnOnALineOfItsOwnHasNoName{"Rows.AColumnOnALineOfItsOwnHasNoName", [] {
    const Rows rows{.columns = {{}, {}, {}}, .header = {"index", "state", "path"},
                    .rows = {{.cells = {{{"xim"}}, {{"fresh"}}, {{"/home/user/.tool/registry/data/xim-pkgindex"}}}}}};
    const std::vector<std::string> narrow{"    index  state", "    xim    fresh", "      /home/user/.tool/registry/data/xim-pkgindex"};
    expect(eq(lines(ui::draw(rows, window(50))), narrow));
    expect(ui::draw(rows, window(80)).starts_with("    index  state  path\n"));
}};

UTest Result__ItsRemarkStandsBesideItOrUnderIt{"Result.ItsRemarkStandsBesideItOrUnderIt", [] {
    const ui::Result made{.mark = Mark::Done, .text = {{"Created app in ./app"}}, .remark = {{"git repository, branch main", prose::Role::Muted}}};
    expect(eq(ui::draw(made, window(60)), std::string(" ⠢⠊ Created app in ./app   git repository, branch main\n")));
    expect(eq(ui::draw(made, window(40)), std::string(" ⠢⠊ Created app in ./app\n    git repository, branch main\n")));
}};

// An empty remark took a row of its own where its value ended within three columns of the margin.
UTest Blocks__NoWidthMakesARowOfNothing{"Blocks.NoWidthMakesARowOfNothing", [] {
    const ui::Text nothing{{"", prose::Role::Muted}};
    const ui::Fields fields{.title = nothing, .about = nothing,
                            .groups = {{{.label = "home", .value = {{"/home/user/.tool"}}, .remark = nothing}, {.label = "version", .value = {{"2.1.0, linked"}}, .remark = nothing}}}};
    const ui::Result made{.mark = Mark::Done, .text = {{"Created app in ./app"}}, .details = {nothing}, .remark = nothing};
    const ui::Message told{.mark = Mark::Warn, .summary = "the index is old", .facts = {{.label = "index", .value = {{"/home/user/.tool"}}, .remark = nothing}}, .remarks = {""}};
    for (int width = 0; width <= 120; ++width)
        for (const auto& drawn : {ui::draw(fields, window(width)), ui::draw(made, window(width)), ui::draw(told, window(width))})
            for (const auto& row : lines(drawn)) expect(row.find_first_not_of(' ') != row.npos) << width << "\n" << drawn;
}};

UTest Fields__AShortListIsOneRow{"Fields.AShortListIsOneRow", [] {
    const ui::Fields fields{.groups = {{{.label = "systems", .list = {{{"linux"}}, {{"macosx"}}, {{"windows"}}}}}}};
    expect(eq(ui::draw(fields, window(60)), std::string("    systems   linux  macosx  windows\n")));
}};

UTest Fields__APathStandsWholeUnderItsLabel{"Fields.APathStandsWholeUnderItsLabel", [] {
    const ui::Fields fields{.groups = {{{"active subos", {{"default"}}}, {"bin", {{"/home/user/.tool/subos/default/bin"}}}}}};
    expect(eq(ui::draw(fields, window(60)), std::string("    active subos   default\n    bin            /home/user/.tool/subos/default/bin\n")));
    expect(eq(ui::draw(fields, window(48)), std::string("    active subos   default\n    bin\n      /home/user/.tool/subos/default/bin\n")));
    // Where no row holds it, it is broken after a `/`, beside its label.
    expect(ui::draw(fields, window(36)).contains("    bin"));
}};

UTest Lines__WhatDoesNotFitGoesOnUnderItsLine{"Lines.WhatDoesNotFitGoesOnUnderItsLine", [] {
    expect(eq(lines(ui::draw_lines(Mark::None, "  source: pinned by the manifest, which every member of the workspace reads", window(40))),
              std::vector<std::string>{"      source: pinned by the manifest,", "      which every member of the", "      workspace reads"}));
    // The last column stands in the second half of the row: the rest goes on a step further in.
    expect(eq(lines(ui::draw_lines(Mark::None, "  abi=glibc  library=libstdc++  arch=x86_64  triple=x86_64-linux-gnu", window(50))),
              std::vector<std::string>{"      abi=glibc  library=libstdc++  arch=x86_64", "        triple=x86_64-linux-gnu"}));
}};

UTest Rows__TheNamesOfColumnsStandOverTheFirstSection{"Rows.TheNamesOfColumnsStandOverTheFirstSection", [] {
    const Rows rows{.columns = {{}, {.right = true}}, .header = {"in MiB", "total"},
                    .rows = {{.heading = "dev"}, {.cells = {{{"obj"}}, {{"12.4"}}}}, {.heading = "release"}, {.cells = {{{"obj"}}, {{"3.1"}}}}}};
    expect(eq(lines(ui::draw(rows, window(60))),
              std::vector<std::string>{"    in MiB  total", "    dev", "    obj      12.4", "", "    release", "    obj       3.1"}));
}};

UTest Rows__AColumnOfPathsIsNotBroken{"Rows.AColumnOfPathsIsNotBroken", [] {
    const Rows rows{.columns = {{}, {}, {Overflow::Wrap}},
                    .rows = {{.cells = {{{"default"}}, {{"3 packages"}}, {{"/home/user/.tool/subos/default"}}}}, {.cells = {{{"work"}}, {{"0 packages"}}, {{"/home/user/.tool/subos/work"}}}}}};
    expect(eq(lines(ui::draw(rows, window(50))),
              std::vector<std::string>{"    default  3 packages", "      /home/user/.tool/subos/default", "    work     0 packages", "      /home/user/.tool/subos/work"}));
    expect(eq(lines(ui::draw(rows, window(60))).size(), 2u));
}};

// A phone's window (kCompact): a thing takes a line or two, its name first; what stands under it is packed.
UTest Compact__AListIsReadAThingToALineOrTwo{"Compact.AListIsReadAThingToALineOrTwo", [] {
    const auto row = [](std::string name, std::string state, std::string text) { return Row{.cells = {{{name}}, {{state}}, {{text}}}}; };
    const Rows rows{.columns = {{}, {}, {Overflow::Cut}},
                    .rows = {row("xim:bat@0.26.1", "declared", "A cat clone with syntax highlighting and Git integration"),
                             row("xim:libjpeg-turbo@3.2.0", "", "High-speed JPEG codec library")}};
    expect(eq(lines(ui::draw(rows, window(40))),
              std::vector<std::string>{"    xim:bat@0.26.1           declared", "      A cat clone with syntax highlight…", "    xim:libjpeg-turbo@3.2.0", "      High-speed JPEG codec library"}));
    expect(eq(lines(ui::draw(rows, window(36))),
              std::vector<std::string>{"    xim:bat@0.26.1", "      declared  A cat clone with sy…", "    xim:libjpeg-turbo@3.2.0", "      High-speed JPEG codec library"}))
        << "the state has no room beside the longest name";
    expect(eq(lines(ui::draw(rows, window(100))).size(), 2u)) << "a wide one has a row for each";
    const Rows found{.columns = {{}, {Overflow::Cut}}, .rows = {{.cells = {{{"xim:jq"}}, {{"Command-line JSON processor"}}}}, {.cells = {{{"xim:mcpp-ide"}}, {{"The IDE backend of mcpp projects"}}}}}};
    expect(eq(lines(ui::draw(found, window(36))),
              std::vector<std::string>{"    xim:jq", "      Command-line JSON processor", "    xim:mcpp-ide", "      The IDE backend of mcpp proje…"}));
    expect(eq(lines(ui::draw(found, window(50))).front(), std::string("    xim:jq        Command-line JSON processor")));
}};

// A finger held on a row takes the row: a command has one to itself.
// A word that does not fit beside a name takes the text under it: the name of a host is not broken by the terminal.
UTest Compact__AWordStaysWhole{"Compact.AWordStaysWhole", [] {
    const std::string text = "xim, awesome not refreshed (no network: raw.githubusercontent.com did not answer in 10 s)";
    for (const int width : {32, 36, 40, 48}) {
        const auto drawn = ui::draw(ui::Rows{.columns = {{ui::Overflow::Reach}, {ui::Overflow::Wrap}}, .rows = {{.cells = {ui::Text{{"index"}}, ui::Text{{text}}}}}}, window(width));
        expect(drawn.contains("raw.githubusercontent.com")) << drawn;
        for (const auto part : std::views::split(drawn, '\n')) expect(le(prose::columns(std::string_view(part)), width)) << width << "\n" << drawn;
    }
}};

UTest Compact__ACommandHasItsLineToItself{"Compact.ACommandHasItsLineToItself", [] {
    const std::vector<ui::Command> next{{"xlings update", "fetch the newest index"}, {"xlings install xim:a-name-as-long-as-this@2026.12.31.1", ""}};
    expect(eq(ui::draw(std::span(next), window(40)), std::string("    xlings update\n"
                                                                "      fetch the newest index\n"
                                                                "    xlings install xim:a-name-as-long-as-this@2026.12.31.1\n")));
    expect(ui::draw(std::span(next), window(80)).starts_with(" ⠕  xlings update"));
    // And stands apart from the sentence it follows from, which no icon tells it from.
    expect(eq(ui::draw(ui::Message{.mark = Mark::Failed, .summary = "it is not here", .next = {{"xlings list", ""}}}, window(40)),
              std::string(" ⠕⠅ it is not here\n\n    xlings list\n")));
}};

UTest Question__IsBrokenBetweenWords{"Question.IsBrokenBetweenWords", [] {
    constexpr auto question = "Remove xim:fx@40.0.2 from SubOS default?";
    expect(eq(ui::draw_question(question, "[y/N]", window(80)), std::string(" ⠕  Remove xim:fx@40.0.2 from SubOS default? [y/N] ")));
    expect(eq(ui::draw_question(question, "[y/N]", window(40)), std::string(" ⠕  Remove xim:fx@40.0.2 from SubOS\n    default? [y/N] ")));
}};

// A name wider than its column ran past the window where another row of the column had a space in it.
UTest Rows__AWordIsWholeWhereALineOfItsOwnHoldsIt{"Rows.AWordIsWholeWhereALineOfItsOwnHoldsIt", [] {
    const Rows rows{.columns = {{}, {.right = true, .rank = 1}, {Overflow::Wrap}},
                    .rows = {{.cells = {{{"262d3f7a7417a1b2"}}, {{"140.2 KiB"}}, {{"compat.pocketfft@2026.12.01+r1"}}}},
                             {.cells = {{{"358a30cdfb0e387a"}}, {{"1.1 MiB"}}, {{"std for gcc 16.1.0"}}}}}};
    const std::vector<std::string> beside{"    262d3f7a7417a1b2  compat.pocketfft@2026.12.01+r1", "    358a30cdfb0e387a  std for gcc 16.1.0"};
    const std::vector<std::string> under{"    262d3f7a7417a1b2  140.2 KiB", "    compat.pocketfft@2026.12.01+r1",
                                         "    358a30cdfb0e387a    1.1 MiB", "    std for gcc 16.1.0"};
    expect(eq(lines(ui::draw(rows, window(60))), beside)) << "the column that may be left out gives its place";
    auto kept = rows;
    kept.columns[1].rank = 0;
    expect(eq(lines(ui::draw(kept, window(60))), under));
    expect(eq(lines(ui::draw(kept, window(100))).size(), 2uz));
}};
