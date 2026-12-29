// Who reads a stream, and what the environment says of a terminal (docs/output.md §1). Nothing here asks a
// terminal: the facts and the environment are given.
import std;
import mcpplibs.cliui.mode;
import mcpplibs.cliui.screen;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;

namespace {

mode::Environment environment(std::map<std::string, std::string, std::less<>> set) {
    return [set = std::move(set)](std::string_view name) -> std::optional<std::string> {
        const auto it = set.find(name);
        return it == set.end() ? std::nullopt : std::optional(it->second);
    };
}

constexpr mode::Facts kTerminal{.in = true, .out = true, .err = true};

mode::Readers with(mode::Facts facts, const std::function<void(mode::Facts&)>& change) {
    change(facts);
    return mode::readers(facts);
}

bool is(mode::Readers r, bool out, bool err, bool ask) { return r.out == out && r.err == err && r.ask == ask; }

}  // namespace

UTest Mode__APersonAtATerminal{"Mode.APersonAtATerminal", [] {
    expect(is(mode::readers(kTerminal), true, true, true));
    expect(is(mode::readers(mode::Facts{}), false, false, false));
}};

// Each stream is judged by itself: errors reach a person while the output goes into a file.
UTest Mode__EachStreamByItself{"Mode.EachStreamByItself", [] {
    expect(is(with(kTerminal, [](auto& f) { f.out = false; }), false, true, true));
    expect(is(with(kTerminal, [](auto& f) { f.err = false; }), true, false, true));
    expect(is(with(kTerminal, [](auto& f) { f.in = false; }), true, true, false));
}};

UTest Mode__WhatIsDeclaredTakesEverything{"Mode.WhatIsDeclaredTakesEverything", [] {
    expect(is(with(kTerminal, [](auto& f) { f.program = true; }), false, false, false));
    expect(is(with(kTerminal, [](auto& f) { f.program = true; f.form = mode::Form::Rich; }), false, false, false));
}};

// An agent changes what is drawn; whether a question may be asked stays with what was declared.
UTest Mode__AnAgentChangesWhatIsDrawn{"Mode.AnAgentChangesWhatIsDrawn", [] {
    expect(is(with(kTerminal, [](auto& f) { f.by_agent = true; }), false, false, true));
    expect(is(with(kTerminal, [](auto& f) { f.by_agent = true; f.form = mode::Form::Rich; }), true, false, true));
}};

UTest Mode__APlainFormWasAskedFor{"Mode.APlainFormWasAskedFor", [] {
    expect(is(with(kTerminal, [](auto& f) { f.form = mode::Form::Plain; }), false, false, true));
    expect(is(with(kTerminal, [](auto& f) { f.form = mode::Form::Plain; f.out = false; }), false, true, true));
}};

UTest Mode__AVariableIsSetUnlessItIsEmptyOrZero{"Mode.AVariableIsSetUnlessItIsEmptyOrZero", [] {
    constexpr std::array<std::string_view, 1> own{"TOOL_AGENT_MODE"};
    expect(mode::any_set(own, environment({{"TOOL_AGENT_MODE", "1"}})));
    for (const std::string value : {"", "0"}) expect(!mode::any_set(own, environment({{"TOOL_AGENT_MODE", value}}))) << value;
    expect(!mode::any_set(own, environment({})));
    for (const auto name : mode::agent_variables) expect(mode::started_by_agent(environment({{std::string(name), "1"}}))) << name;
    // The IDE extensions set it in their terminals, where a person types.
    expect(!mode::started_by_agent(environment({{"CLAUDECODE", "1"}})));
}};

UTest Mode__TheColoursATerminalHas{"Mode.TheColoursATerminalHas", [] {
    using theme::Depth;
    const auto depth = [](std::map<std::string, std::string, std::less<>> set) { return screen::depth_of(environment(std::move(set))); };
    expect(depth({}) == Depth::TrueColor);
    expect(depth({{"TERM", "xterm"}}) == Depth::TrueColor);
    expect(depth({{"TERM", "xterm-256color"}}) == Depth::Ansi256);
    expect(depth({{"TERM", "xterm-256color"}, {"COLORTERM", "truecolor"}}) == Depth::TrueColor);
    expect(depth({{"COLORTERM", "24bit"}, {"TERM", "screen-256color"}}) == Depth::TrueColor);
    for (const std::string term : {"linux", "ansi", "vt100", "xterm-16color"}) expect(depth({{"TERM", term}}) == Depth::Ansi16) << term;
    expect(depth({{"TERM", "dumb"}, {"COLORTERM", "truecolor"}}) == Depth::None);
    expect(depth({{"NO_COLOR", "1"}, {"COLORTERM", "truecolor"}}) == Depth::None);
    expect(depth({{"NO_COLOR", ""}}) == Depth::TrueColor);
}};

UTest Mode__WhetherMoreThanAsciiIsShown{"Mode.WhetherMoreThanAsciiIsShown", [] {
    const auto shows = [](std::map<std::string, std::string, std::less<>> set, bool windows = false) {
        return screen::shows_unicode(environment(std::move(set)), windows);
    };
    expect(shows({}));
    expect(shows({{"LANG", "zh_CN.UTF-8"}}));
    expect(shows({{"LANG", "en_US"}}));
    expect(!shows({{"LANG", "zh_CN.GBK"}}));
    expect(shows({{"LC_ALL", "C.utf8"}, {"LANG", "zh_CN.GBK"}}));
    expect(!shows({{"TERM", "linux"}, {"LANG", "en_US.UTF-8"}}));
    // The console window of Windows, and the terminals that name themselves.
    expect(!shows({}, true));
    for (const std::string name : {"WT_SESSION", "TERM_PROGRAM", "ConEmuANSI", "TERM"}) expect(shows({{name, "x"}}, true)) << name;
}};

UTest Mode__AWidthStatedAsText{"Mode.AWidthStatedAsText", [] {
    expect(screen::width_of("0") == std::optional(0));
    expect(screen::width_of("100") == std::optional(100));
    expect(screen::width_of("5") == std::optional(screen::kNarrowest));
    for (const std::string_view text : {"", "-1", "wide", "80x"}) expect(!screen::width_of(text)) << text;
}};
