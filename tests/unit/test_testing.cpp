// The terminal a test looks at (docs/output.md §8), and every block of the library looked at in it.
import std;
import mcpplibs.cliui;
import mcpplibs.cliui.testing;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace ui = mcpplibs::cliui;
using ui::Mark;
using ui::Overflow;
using ui::testing::Fault;
using ui::testing::Terminal;

namespace {

Terminal seen(std::string_view bytes, int columns, int rows = 40) {
    Terminal out(columns, rows);
    out.wrote(bytes);
    return out;
}
std::vector<Fault::What> kinds(const Terminal& t) { return t.faults() | std::views::transform(&Fault::what) | std::ranges::to<std::vector>(); }

ui::Rows runs() {
    return {.columns = {{Overflow::Keep, true}, {}, {.rank = 2}, {.rank = 1}, {.rank = 3}, {.rank = 5}, {.rank = 4}, {.overflow = Overflow::Cut, .least = 24}},
            .header  = {"RUN", "STATE", "WHO", "IN", "SINCE", "PROGRAMS", "MEMORY", "COMMAND"},
            .rows    = {{.cells = {{{"4"}}, {{"running"}}, {{"person ann"}}, {{"confined"}}, {{"8s"}}, {{"3+"}}, {{"8.8M"}}, {{"sh -c sleep 3000"}}}},
                        {.cells = {{{"12"}}, {{"returned 0"}}, {{"person ann"}}, {{"branch"}}, {{"0s"}}, {}, {}, {{"make a great many things that take a row of their own"}}}}}};
}

}  // namespace

UTest Testing__ATerminalHoldsWhatStandsThere{"Testing.ATerminalHoldsWhatStandsThere", [] {
    expect(eq(seen("one\r\ntwo\r\n", 20).text(), std::string("one\ntwo\n")));
    // What is written again takes the place of what stood there, and what is erased is gone.
    expect(eq(seen("\x1b[1mwaiting\x1b[0m\r\nbelow\r\n\x1b[2A\x1b[Kdone\x1b[2B\r", 20).text(), std::string("done\nbelow\n")));
    // As a Windows console has it: a row by its number, and cells that are erased.
    expect(eq(seen("one two three\x1b[2;1Hbelow\x1b[1d\x1b[5G\x1b[3X", 20).text(), std::string("one     three\nbelow\n")) && seen("a\x1b[4X", 20).faults().empty());
    expect(eq(seen("one\r\ntwo\r\nthree\x1b[1A\r\x1b[J", 20).text(), std::string("one\n")));
    expect(eq(seen("\xe4\xb8\xad\xe6\x96\x87 ok\r\n", 20).text(), std::string("\xe4\xb8\xad\xe6\x96\x87 ok\n")));
    // A title and a link's address stand in no row.
    expect(eq(seen("\x1b]0;a title\x07here\x1b]8;;https://example.org\x1b\\ and there", 40).text(), std::string("here and there\n")));
    // However it is cut.
    const std::string_view all = "\x1b[38;5;45m\xe2\xa0\x95 \x1b[0m \x1b[1mluban\x1b[22m help\r\n\xe4\xb8\xad\r\n";
    for (std::size_t at = 0; at <= all.size(); ++at) {
        Terminal cut(30);
        cut.wrote(all.substr(0, at));
        cut.wrote(all.substr(at));
        expect(eq(cut.text(), seen(all, 30).text()) && cut.rows().front().front().style == seen(all, 30).rows().front().front().style) << at;
    }
}};

UTest Testing__WhatNobodyShouldBeShownIsSaid{"Testing.WhatNobodyShouldBeShownIsSaid", [] {
    expect(seen("exactly ten\r\nas wide\r\n", 11).faults().empty());
    const auto broken = seen("exactly ten\r\n", 10);
    expect(eq(kinds(broken), (std::vector{Fault::What::broken})) && eq(broken.faults().front().text, std::string("exactly te")));
    expect(eq(ui::testing::line_of(broken.faults()), std::string("row 1 is wider than the window: exactly te\n")));
    // Half a wide character has no place at the edge.
    expect(eq(kinds(seen("abc\xe4\xb8\xad", 4)), (std::vector{Fault::What::broken})));
    expect(eq(kinds(seen("\x1b[?25lworking", 20)), (std::vector{Fault::What::cursor})) && seen("\x1b[?25lworking\x1b[?25h", 20).faults().empty());
    expect(eq(kinds(seen("\x1b[3@", 20)), (std::vector{Fault::What::unknown})));
}};

UTest Testing__ThePictureHoldsWhatIsSeen{"Testing.ThePictureHoldsWhatIsSeen", [] {
    const auto picture = ui::testing::svg(seen("\x1b[31;1ma < b\x1b[0m plain\r\nmuch too wide for it", 12), "a & b");
    for (const auto* part : {"<svg ", "a &amp; b", "a &lt; b", "font-weight=\"bold\"", "fill=\"#e05252\"", "</svg>"}) expect(picture.contains(part)) << part << "\n" << picture;
    expect(eq(std::ranges::distance(picture | std::views::split(std::string_view("#ff4040"))), 2)) << "the row that is too wide is marked: " << picture;
}};

// A list is one row for each thing, in every window: what matters least is left out, and the last is cut.
UTest Rows__OneRowForEachThing{"Rows.OneRowForEachThing", [] {
    for (int width = 33; width <= 160; ++width) {
        const auto drawn = ui::testing::shown(ui::draw(runs(), ui::testing::room(width)), width);
        expect(drawn.faults().empty()) << width << ": " << ui::testing::line_of(drawn.faults());
        expect(eq(drawn.rows().size() - (drawn.rows().back().empty() ? 1 : 0), std::size_t{3})) << width << ":\n" << drawn.text();
        expect(drawn.text().contains("RUN") && drawn.text().contains("COMMAND")) << width << ":\n" << drawn.text();
    }
    const auto at = [](int width) { const auto t = ui::testing::shown(ui::draw(runs(), ui::testing::room(width)), width).text(); return t.substr(0, t.find('\n')); };
    expect(eq(at(120), std::string("    RUN  STATE       WHO         IN        SINCE  PROGRAMS  MEMORY  COMMAND"))) << at(120);
    expect(eq(at(80), std::string("    RUN  STATE       WHO         IN        SINCE  COMMAND"))) << at(80);
    expect(eq(at(60), std::string("    RUN  STATE       IN        COMMAND"))) << at(60);
    // What a program reads has all of it, whatever the window.
    expect(ui::draw(runs(), {}).contains("PROGRAMS  MEMORY"));
    // A column nobody has anything in is none.
    auto idle = runs();
    for (auto& row : idle.rows) row.cells[2] = {};
    expect(!ui::testing::shown(ui::draw(idle, ui::testing::room(160)), 160).text().contains("WHO") && ui::draw(idle, {}).contains("WHO"));
}};

// Whatever the window, a help page keeps a command and what it does together, and the headings where they are read first.
UTest Help__APageIsReadInEveryWindow{"Help.APageIsReadInEveryWindow", [] {
    ui::help::Page page{.title = "tool", .about = "does things", .beside = true, .next = {{"tool <command> --help", "one command"}}};
    page.groups = {{"Runs", {{"run [program]...", "Run a program, and keep track of all it starts"}, {"ps", "What runs, who started it, and what it uses"}}},
                   {"This computer", {{"me", "Who you are here, what you may do, and what waits for you"}}}};
    for (int width = 30; width <= 160; ++width) {
        const auto drawn = ui::testing::shown(ui::help::draw(page, ui::testing::room(width)), width);
        const auto text  = drawn.text();
        expect(drawn.faults().empty()) << width << ": " << ui::testing::line_of(drawn.faults());
        const bool beside = text.contains("    Runs   ");
        expect(beside == (width >= 73)) << width << ":\n" << text;
        if (!beside) expect(text.contains("\n    Runs\n    run [program]...")) << width << ":\n" << text;
    }
}};

// A command is found at one glance, in a column of its own; what it is for goes on beneath itself.
UTest UiBlocks__AListOfCommandsHasTwoColumns{"UiBlocks.AListOfCommandsHasTwoColumns", [] {
    const std::vector<ui::Command> some{{"tool run -- make test", "a command, as a run"}, {"tool run --detach --time 30m -- make world", "it goes on by itself, for half an hour at most"}};
    const auto at = [&](int width) { return ui::testing::shown(ui::draw(some, ui::testing::room(width), Mark::None), width).text(); };
    expect(eq(at(80), std::string("    tool run -- make test                        a command, as a run\n"
                                  "    tool run --detach --time 30m -- make world   it goes on by itself, for half\n"
                                  "                                                 an hour at most\n"))) << at(80);
    expect(eq(at(60), std::string("    tool run -- make test\n      a command, as a run\n    tool run --detach --time 30m -- make world\n      it goes on by itself, for half an hour at most\n"))) << at(60);
    for (int width = 48; width <= 160; ++width) expect(ui::testing::shown(ui::draw(some, ui::testing::room(width)), width).faults().empty()) << width;
}};
