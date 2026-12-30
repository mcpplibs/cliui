// A choice of one among several (docs/output.md §3): numbered rows with a cursor on a person's terminal, and with a
// question for the number where a cursor cannot move. A number chooses as the arrows and Enter do: a phone's keyboard has
// digits and may have no arrows.
export module mcpplibs.cliui.choice;

import std;
export import mcpplibs.cliui.block;

export namespace mcpplibs::cliui {

struct Option {
    std::string name;
    std::string text {};                     // what tells it from the others; quiet
};
struct Choice {
    std::string question;
    std::vector<Option> options;
    std::size_t at { 0 };                    // the option the cursor is on
    std::string keys {};                     // under the rows: which keys do what
};

// The choice as it stands: a window of rows around the cursor where there are more than the room holds,
// and then which row of how many it is on.
[[nodiscard]] std::string draw(const Choice& choice, const Room& room);

// Asks, and gives the index of the option that was chosen; nothing when none was. The rows are gone
// afterwards: what was chosen is the caller's to say. Whether to ask at all is, too (`mode::Readers::ask`).
[[nodiscard]] std::optional<std::size_t> choose(Choice choice);

}  // namespace mcpplibs::cliui

module :private;

namespace mcpplibs::cliui {

namespace {

constexpr int kRows = 15;            // of options at most
constexpr int kDescribed = 12;       // an option's text cut to less says nothing
constexpr int kAround = 7;           // of a window's height, for what stands around them

std::size_t shown_(const Choice& choice, const Room& room) {
    const int fit = room.height > 0 ? std::clamp(room.height - kAround, 3, kRows) : kRows;
    return std::min(choice.options.size(), static_cast<std::size_t>(fit));
}

// Where a key moves the cursor to. It goes round at both ends, a page does not.
std::size_t moved_(const Choice& choice, const keys::Press& press, std::size_t page) {
    using keys::Key;
    const auto last = choice.options.size() - 1;
    const auto at = choice.at;
    if (press.key == Key::Up || press.character == U'k') return at == 0 ? last : at - 1;
    if (press.key == Key::Down || press.character == U'j') return at == last ? 0 : at + 1;
    if (press.key == Key::Home) return 0;
    if (press.key == Key::End) return last;
    if (press.key == Key::PageUp) return at - std::min(at, page);
    if (press.key == Key::PageDown) return std::min(at + page, last);
    return at;
}

// The number that `digit` goes on with, or begins; nothing where no option has it.
std::optional<std::size_t> numbered_(const Choice& choice, std::size_t typed, std::size_t digit) {
    for (const auto number : {typed * 10 + digit, digit})
        if (number >= 1 && number <= choice.options.size()) return number;
    return std::nullopt;
}

std::optional<std::size_t> by_cursor_(Choice choice, const std::function<std::optional<keys::Press>()>& press) {
    using keys::Key;
    // The region draws the copy it holds; the cursor is all that changes.
    const auto at = std::make_shared<std::atomic<std::size_t>>(choice.at);
    screen::live([at, drawn = choice](const Room& room, std::uint64_t) mutable {
        drawn.at = *at;
        return draw(drawn, room);
    }, std::chrono::milliseconds(0));
    screen::refresh();
    std::optional<std::size_t> chosen;
    std::size_t typed = 0;               // the number begun
    while (const auto pressed = press()) {
        if (pressed->key == Key::Escape || pressed->key == Key::Interrupt || pressed->character == U'q') break;
        if (pressed->key == Key::Enter) { chosen = choice.at; break; }
        const auto digit = pressed->character >= U'0' && pressed->character <= U'9' ? std::optional(static_cast<std::size_t>(pressed->character - U'0')) : std::nullopt;
        if (const auto number = digit ? numbered_(choice, typed, *digit) : std::nullopt) {
            choice.at = *number - 1;
            typed = *number;
            // No other option's number goes on from this one: it is meant.
            if (typed * 10 > choice.options.size()) { chosen = choice.at; break; }
        } else {
            typed = 0;
            choice.at = moved_(choice, *pressed, shown_(choice, screen::room()));
        }
        *at = choice.at;
        screen::refresh();
    }
    screen::live_end();
    return chosen;
}

// The number or the name that was typed; the option the cursor is on for an empty line.
std::optional<std::size_t> named_(const Choice& choice, std::string_view said) {
    if (said.empty()) return choice.at;
    std::size_t number = 0;
    const auto [end, error] = std::from_chars(said.data(), said.data() + said.size(), number);
    if (error == std::errc{} && end == said.data() + said.size() && number >= 1 && number <= choice.options.size()) return number - 1;
    const auto found = std::ranges::find(choice.options, said, &Option::name);
    if (found == choice.options.end()) return std::nullopt;
    return static_cast<std::size_t>(found - choice.options.begin());
}

std::optional<std::size_t> by_number_(const Choice& choice) {
    using screen::Stream;
    const auto room = screen::room(Stream::Err);
    Rows rows{.columns = {{.right = true}, {}, {.overflow = Overflow::Cut, .least = kDescribed}}};
    for (std::size_t i = 0; i < choice.options.size(); ++i)
        rows.rows.push_back({.cells = {{{std::to_string(i + 1), Role::Muted}}, {{choice.options[i].name}}, {{choice.options[i].text, Role::Muted}}}});
    screen::write(Stream::Err, screen::Kind::Rows, draw(rows, room));
    const auto question = draw_question(choice.question, std::format("[1-{}] ({})", choice.options.size(), choice.at + 1), room);
    for (;;) {
        screen::ask(Stream::Err, question);
        const auto said = screen::answer();
        if (!said) return std::nullopt;
        if (const auto chosen = named_(choice, *said)) return chosen;
    }
}

}  // namespace

std::string draw(const Choice& choice, const Room& room) {
    const auto count = shown_(choice, room), all = choice.options.size();
    if (count == 0) return {};
    const auto first = std::min(choice.at - std::min(choice.at, count / 2), all - count);
    // The columns are those of all the options: they stay where they are while the window moves.
    int names = 0;
    for (const auto& option : choice.options) names = std::max(names, prose::columns(option.name));
    Rows rows{.columns = {{.right = true}, {Overflow::Shorten}, {.overflow = Overflow::Cut, .least = kDescribed}}};
    const auto digits = std::to_string(all).size();
    for (std::size_t i = first; i < first + count; ++i) {
        const auto& [name, text] = choice.options[i];
        const bool here = i == choice.at;
        rows.rows.push_back({.cells = {{{std::format("{:>{}}", i + 1, digits), Role::Muted}},
                                       {{prose::pad(name, names), here ? Role::Accent : Role::Plain, here}}, {{text, Role::Muted}}},
                             .mark = here ? Mark::Next : Mark::None});
    }
    const auto indent = lead(Mark::None, room);
    std::string out = line(indent, {{choice.question, Role::Plain, true}}, room) + "\n" + draw(rows, room);
    std::string under = count < all ? std::format("{}/{}", choice.at + 1, all) : std::string();
    if (!choice.keys.empty()) under += (under.empty() ? "" : "   ") + choice.keys;
    if (!under.empty()) out += "\n" + line(indent, {{under, Role::Muted}}, room);
    return out;
}

std::optional<std::size_t> choose(Choice choice) {
    if (choice.options.empty()) return std::nullopt;
    choice.at = std::min(choice.at, choice.options.size() - 1);
    if (screen::room().terminal)
        if (const auto press = screen::presses()) return by_cursor_(std::move(choice), press);
    return by_number_(choice);
}

}  // namespace mcpplibs::cliui
