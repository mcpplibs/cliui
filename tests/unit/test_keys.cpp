// What the bytes of a terminal are as keys (docs/output.md §5).
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui::keys;

namespace {

struct Decoded {
    std::vector<Press> pressed;
    std::string left;
    bool operator==(const Decoded&) const = default;
};

Decoded decoded(std::string bytes, bool whole = false) {
    auto pressed = decode(bytes, whole);
    return {std::move(pressed), std::move(bytes)};
}

std::vector<Press> named(std::initializer_list<Key> keys) {
    return keys | std::views::transform([](Key key) { return Press{key}; }) | std::ranges::to<std::vector>();
}

}  // namespace

UTest Keys__TheKeysOfATerminal{"Keys.TheKeysOfATerminal", [] {
    using enum Key;
    const std::vector<std::pair<std::string, Key>> cases{
        {"\x1b[A", Up}, {"\x1bOA", Up}, {"\x1b[1;5A", Up}, {"\x1b[B", Down}, {"\x1b[C", Right}, {"\x1b[D", Left},
        {"\x1b[H", Home}, {"\x1b[1~", Home}, {"\x1b[7~", Home}, {"\x1b[F", End}, {"\x1b[4~", End}, {"\x1bOF", End},
        {"\x1b[5~", PageUp}, {"\x1b[6~", PageDown}, {"\x1b[3~", Delete}, {"\x1bOM", Enter},
        {"\r", Enter}, {"\n", Enter}, {"\t", Tab}, {"\x7f", Backspace}, {"\b", Backspace}, {"\x03", Interrupt}};
    for (const auto& [bytes, key] : cases) expect(decoded(bytes) == Decoded{named({key}), ""}) << static_cast<int>(key);
}};

UTest Keys__ACharacterIsOnePress{"Keys.ACharacterIsOnePress", [] {
    expect(decoded("jé中") == Decoded{{{Key::Character, U'j'}, {Key::Character, U'é'}, {Key::Character, U'中'}}, ""});
    // A byte that begins no character is one press of its own, and the next is read.
    expect(decoded("\xffq") == Decoded{{{Key::Character, U'\uFFFD'}, {Key::Character, U'q'}}, ""});
}};

UTest Keys__ASequenceWaitsForItsEnd{"Keys.ASequenceWaitsForItsEnd", [] {
    expect(decoded("k\x1b[") == Decoded{{{Key::Character, U'k'}}, "\x1b["});
    expect(decoded("\xe4\xb8") == Decoded{{}, "\xe4\xb8"});
    expect(decoded("\x1b") == Decoded{{}, "\x1b"});
    expect(decoded("\x1b", true) == Decoded{named({Key::Escape}), ""}) << "nothing follows: it is the key";
}};

UTest Keys__AKeyWithoutANameIsLeftOutWhole{"Keys.AKeyWithoutANameIsLeftOutWhole", [] {
    expect(decoded("\x1b[15~\x1b[?1;2cq") == Decoded{{{Key::Character, U'q'}}, ""});
}};
