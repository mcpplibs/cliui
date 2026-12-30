// The keys a person presses, read one at a time (docs/output.md §5): what the bytes of a terminal say, and
// the terminal held in the mode that gives them. Windows consoles send the same sequences in that mode.
export module mcpplibs.cliui.keys;

import std;
import mcpplibs.os.terminal;

export namespace mcpplibs::cliui::keys {

enum class Key {
    Character,                                     // `Press::character` says which
    Enter, Escape, Tab, Backspace, Delete,
    Up, Down, Left, Right, Home, End, PageUp, PageDown,
    Interrupt,                                     // Ctrl-C, where the reader was opened to be told
};

struct Press {
    Key key { Key::Character };
    char32_t character { 0 };
    bool operator==(const Press&) const = default;
};

// The keys in `pending`, which keeps the beginning of a sequence that has not ended. `whole`: nothing
// follows, so an escape that begins no sequence is the key. A sequence of a key without a name is left out.
[[nodiscard]] std::vector<Press> decode(std::string& pending, bool whole = false);

// The keyboard, from here until it is closed or destroyed: no echo, no wait for the end of a line. The
// mode the terminal had is then back.
class Reader {
public:
    // Nothing where standard input is no terminal that this program is in the foreground of. With
    // `keep_interrupt` Ctrl-C stays the system's and ends the program; else it is a key.
    [[nodiscard]] static std::optional<Reader> open(bool keep_interrupt = false);

    // What was pressed within `timeout`; nothing at the end of input. An empty list: no key. A Windows console
    // is waited on without a bound: there it is the next key, whenever it comes.
    [[nodiscard]] std::optional<std::vector<Press>> read(std::chrono::milliseconds timeout);
    void close() { mode_ = {}; }

private:
    mcpplibs::os::terminal::raw_mode mode_;
    std::string pending_;
};

}  // namespace mcpplibs::cliui::keys

module :private;

import mcpplibs.os.stdio;

namespace mcpplibs::cliui::keys {

namespace {

// The rest of a sequence arrives with its beginning; a person does not press the next key as soon.
constexpr auto kRest = std::chrono::milliseconds(50);

// The key an escape sequence is, by its last byte and its first parameter. A modifier is not told apart.
std::optional<Key> named_(char last, std::string_view parameters) {
    switch (last) {
        case 'A': return Key::Up;
        case 'B': return Key::Down;
        case 'C': return Key::Right;
        case 'D': return Key::Left;
        case 'H': return Key::Home;
        case 'F': return Key::End;
        case 'M': return Key::Enter;               // of the keypad in application mode
        case '~': break;
        default:  return std::nullopt;
    }
    const auto first = parameters.substr(0, parameters.find(';'));
    if (first == "1" || first == "7") return Key::Home;
    if (first == "4" || first == "8") return Key::End;
    if (first == "3") return Key::Delete;
    if (first == "5") return Key::PageUp;
    if (first == "6") return Key::PageDown;
    return std::nullopt;
}

std::optional<Key> control_(char c) {
    switch (c) {
        case '\r': case '\n':   return Key::Enter;
        case '\t':              return Key::Tab;
        case '\b': case '\x7f': return Key::Backspace;
        case '\x03':            return Key::Interrupt;
        default:                return std::nullopt;
    }
}

// How many bytes the character that begins with `c` has; 1 for a byte that begins none.
std::size_t length_(unsigned char c) { return c < 0xC2 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : c < 0xF5 ? 4 : 1; }

char32_t character_(std::string_view bytes) {
    const auto first = static_cast<unsigned char>(bytes.front());
    if (bytes.size() == 1) return first < 0x80 ? first : U'\uFFFD';
    char32_t code = first & (0x7Fu >> bytes.size());
    for (const char c : bytes.substr(1)) code = (code << 6) | (static_cast<unsigned char>(c) & 0x3Fu);
    return code;
}

// The bytes of the sequence that begins `text` with an escape; 0: it has not ended.
std::size_t sequence_(std::string_view text) {
    if (text.size() < 2) return 0;
    if (text[1] != '[' && text[1] != 'O') return 1;
    std::size_t at = 2;
    while (at < text.size() && text[at] >= 0x20 && text[at] <= 0x3F) ++at;
    return at < text.size() ? at + 1 : 0;
}

}  // namespace

std::vector<Press> decode(std::string& pending, bool whole) {
    std::vector<Press> out;
    std::string_view rest(pending);
    while (!rest.empty()) {
        const bool escape = rest.front() == '\x1b';
        std::size_t n = escape ? sequence_(rest) : length_(static_cast<unsigned char>(rest.front()));
        if (n == 0 || n > rest.size()) {
            if (!whole) break;
            n = escape ? 1 : rest.size();
        }
        const auto piece = rest.substr(0, n);
        rest.remove_prefix(n);
        if (escape && n == 1) out.push_back({Key::Escape});
        else if (escape) { if (const auto key = named_(piece.back(), piece.substr(2, n - 3))) out.push_back({*key}); }
        else if (const auto key = control_(piece.front())) out.push_back({*key});
        else if (static_cast<unsigned char>(piece.front()) >= 0x20) out.push_back({Key::Character, character_(piece)});
    }
    pending.erase(0, pending.size() - rest.size());
    return out;
}

std::optional<Reader> Reader::open(bool keep_interrupt) {
    namespace terminal = mcpplibs::os::terminal;
    if (!terminal::foreground()) return std::nullopt;
    auto mode = terminal::raw_mode::enter({.keep_interrupt = keep_interrupt});
    if (!mode) return std::nullopt;
    Reader reader;
    reader.mode_ = std::move(*mode);
    return reader;
}

std::optional<std::vector<Press>> Reader::read(std::chrono::milliseconds timeout) {
    namespace stdio = mcpplibs::os::stdio;
    bool bounded = true;
    const auto more = [&](std::chrono::milliseconds wait) -> std::optional<bool> {
        auto bytes = stdio::read_input_for(wait, 256);
        if (!bytes && bytes.error().code == mcpplibs::os::errc::not_supported) {
            bounded = false;
            bytes = stdio::read_input(256).transform([](std::string text) { return std::optional(std::move(text)); });
        }
        if (!bytes) return std::nullopt;
        if (!*bytes) return false;
        if ((*bytes)->empty()) return std::nullopt;
        pending_ += **bytes;
        return true;
    };
    const auto arrived = more(timeout);
    if (!arrived) return std::nullopt;
    if (!*arrived) return std::vector<Press>{};
    auto pressed = decode(pending_);
    while (!pending_.empty()) {
        // Where a wait has no bound the rest is not waited for: a console gives a sequence whole.
        const auto rest = bounded ? more(kRest) : std::optional(false);
        pressed.append_range(decode(pending_, !rest.value_or(false)));
    }
    return pressed;
}

}  // namespace mcpplibs::cliui::keys
