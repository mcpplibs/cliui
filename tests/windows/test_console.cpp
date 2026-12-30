// The keys of a Windows console (docs/output.md §5): a console of this program's own, with the records a keyboard
// leaves in it. A console is no pipe -- it is not waited on with a bound -- so only a real one shows whether a key
// is had at all.
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui::keys;

// The system's own names, as the program meets them: no header is read in a unit that imports `std`.
extern "C" {
__declspec(dllimport) int __stdcall AllocConsole();
__declspec(dllimport) int __stdcall FreeConsole();
__declspec(dllimport) void* __stdcall CreateFileW(const wchar_t*, unsigned long, unsigned long, void*, unsigned long, unsigned long, void*);
__declspec(dllimport) void* __stdcall GetStdHandle(unsigned long);
__declspec(dllimport) int __stdcall SetStdHandle(unsigned long, void*);
__declspec(dllimport) int __stdcall CloseHandle(void*);
__declspec(dllimport) int __stdcall WriteConsoleInputW(void*, const void*, unsigned long, unsigned long*);
}

namespace {

struct Record {
    unsigned short type { 1 };       // KEY_EVENT
    unsigned short pad { 0 };
    int            down { 1 };
    unsigned short repeat { 1 };
    unsigned short key { 0 };        // the virtual key
    unsigned short scan { 0 };
    wchar_t        character { 0 };
    unsigned long  state { 0 };
};
static_assert(sizeof(Record) == 20);

constexpr unsigned long kInput = static_cast<unsigned long>(-10);

// Standard input is a console of this program's own for the length of a case.
class Console {
public:
    Console() : before_(GetStdHandle(kInput)) {
        FreeConsole();
        made_ = AllocConsole() != 0;
        handle_ = CreateFileW(L"CONIN$", 0xC0000000u, 3, nullptr, 3, 0, nullptr);
        SetStdHandle(kInput, handle_);
    }
    ~Console() {
        SetStdHandle(kInput, before_);
        CloseHandle(handle_);
        FreeConsole();
    }
    Console(const Console&) = delete;
    Console& operator=(const Console&) = delete;

    [[nodiscard]] bool made() const { return made_; }
    // A key goes down, and comes up again.
    void press(unsigned short key, wchar_t character) const {
        const std::array records{Record{.key = key, .character = character}, Record{.down = 0, .key = key, .character = character}};
        unsigned long written = 0;
        expect(fatal(WriteConsoleInputW(handle_, records.data(), records.size(), &written) != 0 && written == records.size()));
    }

private:
    void* before_;
    void* handle_ { nullptr };
    bool  made_ { false };
};

}  // namespace

UTest Console__AKeyIsHadAsItIsPressed{"Console.AKeyIsHadAsItIsPressed", timeout{std::chrono::seconds(30)}, [] {
    const Console console;
    if (!console.made()) skip("no console can be made here");
    auto reader = Reader::open();
    expect(fatal(reader.has_value())) << "the console is in no mode that gives keys";
    struct Case { unsigned short key; wchar_t character; Press press; };
    for (const auto& c : {Case{'J', L'j', {Key::Character, U'j'}}, Case{0x0D, L'\r', {Key::Enter}}, Case{0x1B, L'\x1b', {Key::Escape}},
                          Case{0x28, 0, {Key::Down}}, Case{0x26, 0, {Key::Up}}, Case{0x24, 0, {Key::Home}}}) {
        console.press(c.key, c.character);
        std::vector<Press> pressed;
        while (pressed.empty()) {
            const auto read = reader->read(std::chrono::seconds(10));
            expect(fatal(read.has_value())) << "the end of input in the place of the key " << c.key;
            pressed = *read;
        }
        expect(pressed == std::vector{c.press}) << c.key << ": " << pressed.size() << " keys, the first " << static_cast<int>(pressed.front().key);
    }
}};
