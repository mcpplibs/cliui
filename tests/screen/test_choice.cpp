// A choice among several (docs/output.md §3): with a cursor on a person's terminal, by number elsewhere.
// The keys, the answers and what is written are this program's; no terminal is asked.
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;
using keys::Key;

namespace {

struct Seen {
    std::string out, err;
};

Seen& seen() {
    static Seen seen;
    return seen;
}

struct Given {
    mode::Readers readers { .out = true, .err = true, .ask = true };
    std::vector<keys::Press> keys {};
    std::vector<std::string> answers {};
};

void begin(Given given) {
    screen::release();
    screen::set_up({.readers = given.readers,
                    .icons = glyph::Set::Line,
                    .size = [] { return std::pair{60, 24}; },
                    .write = [](screen::Stream stream, std::string_view text) { (stream == screen::Stream::Out ? seen().out : seen().err) += text; },
                    .read = [answers = given.answers, at = std::size_t{0}]() mutable {
                        return at < answers.size() ? std::optional(answers[at++]) : std::nullopt;
                    },
                    .press = [keys = given.keys, at = std::make_shared<std::size_t>(0)] {
                        return *at < keys.size() ? std::optional(keys[(*at)++]) : std::nullopt;
                    }});
    std::lock_guard guard(screen::output_mutex());
    seen() = {};
}

Choice versions(std::size_t count, std::size_t at = 0) {
    Choice choice{.question = "which version of node?", .at = at, .keys = "Enter chooses, Esc leaves"};
    for (auto n = count; n > 0; --n) choice.options.push_back({std::format("{}.0.0", n)});
    choice.options[at].text = "current";
    return choice;
}

keys::Press letter(char32_t c) { return {Key::Character, c}; }

std::optional<std::size_t> chosen(Choice choice, std::vector<keys::Press> keys) {
    begin({.keys = std::move(keys)});
    const auto at = choose(std::move(choice));
    screen::release();
    return at;
}

constexpr screen::Room kRoom{.width = 60, .height = 24, .terminal = true, .icons = glyph::Set::Line};

}  // namespace

UTest Choice__TheCursorIsMovedByKeys{"Choice.TheCursorIsMovedByKeys", [] {
    const keys::Press enter{Key::Enter}, up{Key::Up}, down{Key::Down};
    expect(chosen(versions(5, 2), {enter}) == std::optional<std::size_t>(2)) << "it begins where the caller says";
    expect(chosen(versions(5), {down, down, up, enter}) == std::optional<std::size_t>(1));
    expect(chosen(versions(5), {letter(U'j'), letter(U'j'), letter(U'k'), enter}) == std::optional<std::size_t>(1));
    expect(chosen(versions(5), {up, enter}) == std::optional<std::size_t>(4)) << "it goes round";
    expect(chosen(versions(5, 4), {down, enter}) == std::optional<std::size_t>(0));
    expect(chosen(versions(40), {{Key::PageDown}, enter}) == std::optional<std::size_t>(15));
    expect(chosen(versions(40), {{Key::End}, {Key::PageDown}, enter}) == std::optional<std::size_t>(39)) << "a page does not go round";
    expect(chosen(versions(40, 20), {{Key::Home}, {Key::PageUp}, enter}) == std::optional<std::size_t>(0));
}};

// A phone's keyboard has digits, and may have no arrows.
UTest Choice__ANumberChooses{"Choice.ANumberChooses", [] {
    const keys::Press enter{Key::Enter};
    expect(chosen(versions(5), {letter(U'3')}) == std::optional<std::size_t>(2)) << "no other number begins with it";
    expect(chosen(versions(40), {letter(U'1'), letter(U'2')}) == std::optional<std::size_t>(11));
    expect(chosen(versions(40), {letter(U'1'), enter}) == std::optional<std::size_t>(0)) << "1, and none of 10 to 19";
    expect(chosen(versions(40), {letter(U'5')}) == std::optional<std::size_t>(4));
    expect(chosen(versions(5), {letter(U'9'), letter(U'0'), letter(U'2')}) == std::optional<std::size_t>(1)) << "a number no option has is no answer";
    expect(chosen(versions(40), {letter(U'1'), {Key::Down}, letter(U'2'), enter}) == std::optional<std::size_t>(1)) << "another key ends a number";
}};

UTest Choice__NothingIsChosenByLeaving{"Choice.NothingIsChosenByLeaving", [] {
    for (const auto& leave : {keys::Press{Key::Escape}, keys::Press{Key::Interrupt}, letter(U'q')})
        expect(!chosen(versions(5), {{Key::Down}, leave, {Key::Enter}}));
    expect(!chosen(versions(5), {{Key::Down}})) << "the end of input chooses nothing";
    expect(!choose({.question = "which?"})) << "nothing to choose from";
}};

UTest Choice__TheRowsAreGoneAfterwards{"Choice.TheRowsAreGoneAfterwards", [] {
    begin({.keys = {{Key::Down}, {Key::Enter}}});
    expect(choose(versions(3)) == std::optional<std::size_t>(1));
    const auto out = seen().out;
    expect(out.contains(" ⠕  2  2.0.0")) << out;
    expect(out.ends_with("\r\x1b[J")) << out;
    expect(eq(seen().err, std::string()));
    screen::release();
}};

UTest Choice__TheRowsOfAChoice{"Choice.TheRowsOfAChoice", [] {
    expect(eq(draw(versions(3, 1), kRoom),
              std::string("    which version of node?\n"
                          "\n"
                          "    1  3.0.0\n"
                          " ⠕  2  2.0.0  current\n"
                          "    3  1.0.0\n"
                          "\n"
                          "    Enter chooses, Esc leaves\n")));
}};

// More than the room holds: a window around the cursor, whose columns do not move with it.
UTest Choice__AWindowOfRows{"Choice.AWindowOfRows", [] {
    auto choice = versions(100);
    const auto rows = [&](std::size_t at) {
        choice.at = at;
        const auto drawn = draw(choice, {.width = 60, .height = 12, .terminal = true, .icons = glyph::Set::Line});
        return drawn | std::views::split('\n') | std::views::transform([](auto row) { return std::string(std::string_view(row)); })
                     | std::ranges::to<std::vector>();
    };
    const auto first = rows(0), middle = rows(50), last = rows(99);
    expect(eq(first.size(), std::size_t{10})) << "nine lines, and the end of the last";
    expect(eq(first[2], std::string(" ⠕    1  100.0.0  current")));
    expect(eq(first[6], std::string("      5  96.0.0")));
    expect(eq(first[8], std::string("    1/100   Enter chooses, Esc leaves")));
    expect(eq(middle[4], std::string(" ⠕   51  50.0.0")));
    expect(eq(middle.size(), first.size()));
    expect(eq(last[6], std::string(" ⠕  100  1.0.0")));
    expect(eq(last[8], std::string("    100/100   Enter chooses, Esc leaves")));
}};

UTest Choice__ByNumberWhereNoCursorMoves{"Choice.ByNumberWhereNoCursorMoves", [] {
    const auto by_number = [](std::vector<std::string> answers) {
        begin({.readers = {.ask = true}, .answers = std::move(answers)});
        return choose(versions(3, 1));
    };
    expect(by_number({"3"}) == std::optional<std::size_t>(2));
    expect(eq(seen().err, std::string("   1  3.0.0\n"
                                      "   2  2.0.0  current\n"
                                      "   3  1.0.0\n"
                                      "▸  which version of node? [1-3] (2) ")));
    expect(eq(seen().out, std::string())) << "a question is not output";
    expect(by_number({""}) == std::optional<std::size_t>(1)) << "an empty line is the option it begins at";
    expect(by_number({"1.0.0"}) == std::optional<std::size_t>(2)) << "a name is taken as well";
    expect(by_number({"0", "4", "1x", "1"}) == std::optional<std::size_t>(0)) << "what names none is asked again";
    expect(!by_number({"9"})) << "the end of input chooses nothing";
}};
