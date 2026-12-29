// Colours addressed by role (docs/output.md §6): the themes that are built in, and what a role's colour
// is written as on a terminal of 24-bit, 256, 16 or no colour. Pure; which of those a terminal is, and
// whether its background is dark, the caller says.
export module mcpplibs.cliui.theme;

import std;
export import mcpplibs.cliui.glyph;
export import mcpplibs.cliui.prose;

export namespace mcpplibs::cliui::theme {

struct Rgb {
    unsigned char r, g, b;
    bool operator==(const Rgb&) const = default;
};

enum class Background { Dark, Light };

// The complete set. A theme that names anything else has a typo.
enum class Slot {
    Accent,   // emphasis, the current item, progress
    Alt,      // command names and other identifiers
    Success,
    Warn,
    Error,
    Text,     // body
    Muted,    // secondary: paths, explanations
    Border,   // rules and panel edges
    Surface,  // backgrounds
    Count_
};

inline constexpr int kSlotCount = static_cast<int>(Slot::Count_);

// One colour for each slot, in the order of `Slot`.
using Colors = std::array<Rgb, kSlotCount>;

[[nodiscard]] std::string_view slot_name(Slot s);
[[nodiscard]] std::optional<Slot> slot_from_name(std::string_view name);

// Built in. Every colour that carries text stands at 4.5:1 or more against the usual backgrounds
// (#1E1E1E, #FFFFFF); the tests measure it.
namespace colors {
//                                     accent              alt                 success             warn                error               text                muted               border              surface
inline constexpr Colors default_dark  {{{ 34, 211, 238}, {192, 132, 252}, { 34, 197,  94}, {245, 158,  11}, {248, 113, 113}, {248, 250, 252}, {148, 163, 184}, { 51,  65,  85}, { 30,  41,  59}}};
inline constexpr Colors default_light {{{ 14, 116, 144}, {126,  34, 206}, { 21, 128,  61}, {180,  83,   9}, {185,  28,  28}, { 15,  23,  42}, {100, 116, 139}, {203, 213, 225}, {241, 245, 249}}};
inline constexpr Colors indigo_dark   {{{165, 180, 252}, {125, 211, 252}, { 74, 222, 128}, {251, 191,  36}, {251, 113, 133}, {231, 229, 228}, {168, 162, 158}, { 68,  64,  60}, { 41,  37,  36}}};
inline constexpr Colors indigo_light  {{{ 67,  56, 202}, {  3, 105, 161}, { 21, 128,  61}, {161,  98,   7}, {190,  18,  60}, { 28,  25,  23}, { 87,  83,  78}, {214, 211, 209}, {245, 245, 244}}};
inline constexpr Colors mono_dark     {{{230, 237, 243}, {230, 237, 243}, {201, 209, 217}, {201, 209, 217}, {240, 246, 252}, {240, 246, 252}, {139, 148, 158}, { 48,  54,  61}, { 13,  17,  23}}};
inline constexpr Colors mono_light    {{{ 31,  35,  40}, { 31,  35,  40}, { 66,  74,  83}, { 66,  74,  83}, { 14,  17,  22}, { 14,  17,  22}, {101, 109, 118}, {208, 215, 222}, {255, 255, 255}}};
inline constexpr Colors contrast_dark {{{  0, 255, 255}, {255,   0, 255}, {  0, 255,   0}, {255, 255,   0}, {255,  68,  68}, {255, 255, 255}, {192, 192, 192}, {128, 128, 128}, {  0,   0,   0}}};
inline constexpr Colors contrast_light{{{  0,  95, 135}, {135,   0, 175}, {  0,  95,   0}, {135,  95,   0}, {135,   0,   0}, {  0,   0,   0}, { 58,  58,  58}, {118, 118, 118}, {255, 255, 255}}};
}  // namespace colors

// Colours for both backgrounds, and the icons drawn with them.
struct Theme {
    std::string name { "default" };
    Colors dark { colors::default_dark };
    Colors light { colors::default_light };
    glyph::Set icons { glyph::Set::Line };
};

// `default`, `indigo`, `mono`, `high-contrast`, in this order.
[[nodiscard]] std::span<const Theme> builtins();
[[nodiscard]] const Theme& builtin_default();
[[nodiscard]] const Theme* find(std::string_view name);   // among the built-in ones; null: no such name

// The process's theme: the default until one is set.
void set_current(Theme theme);
[[nodiscard]] const Theme& current();
[[nodiscard]] Rgb color(Slot s, Background bg);          // of the current theme

// ─── On a terminal ─────────────────────────────────────────

enum class Depth { None, Ansi16, Ansi256, TrueColor };

inline constexpr std::string_view reset = "\x1b[0m";
inline constexpr std::string_view bold = "\x1b[1m";

// The escape sequence that begins text of this colour, or the nearest the depth has; empty for `None`.
[[nodiscard]] std::string sgr(Rgb colour, Depth depth);

// What drawing needs of a theme: how many colours, and which.
struct Palette {
    Depth depth { Depth::None };
    Colors colors { theme::colors::default_dark };

    [[nodiscard]] std::string fg(Slot s) const { return sgr(colors[static_cast<std::size_t>(s)], depth); }
};

[[nodiscard]] Palette palette(Depth depth, Background bg = Background::Dark, const Theme& of = current());

// The text with the colours of its roles; without any escape for `Depth::None`.
[[nodiscard]] std::string paint(const prose::Span& span, const Palette& palette);
[[nodiscard]] std::string paint(const prose::Text& text, const Palette& palette);

}  // namespace mcpplibs::cliui::theme

module :private;

namespace mcpplibs::cliui::theme {

namespace {

constexpr std::array<std::string_view, kSlotCount> kSlotNames{
    "accent", "alt", "success", "warn", "error", "text", "muted", "border", "surface"};

const std::array<Theme, 4>& builtins_() {
    static const std::array<Theme, 4> all{{
        {"default", colors::default_dark, colors::default_light, glyph::Set::Line},
        {"indigo", colors::indigo_dark, colors::indigo_light, glyph::Set::Block},
        {"mono", colors::mono_dark, colors::mono_light, glyph::Set::Line},
        {"high-contrast", colors::contrast_dark, colors::contrast_light, glyph::Set::Block},
    }};
    return all;
}

Theme& current_() {
    static Theme theme = builtins_().front();
    return theme;
}

// The nearest of the 256 colours: the cube of six levels, or the ramp of 24 greys.
int indexed_(Rgb c) {
    constexpr std::array<int, 6> levels{0, 95, 135, 175, 215, 255};
    const auto nearest = [&](int v) {
        int best = 0;
        for (int i = 1; i < 6; ++i)
            if (std::abs(levels[static_cast<std::size_t>(i)] - v) < std::abs(levels[static_cast<std::size_t>(best)] - v)) best = i;
        return best;
    };
    const auto distance = [&](int r, int g, int b) { return (c.r - r) * (c.r - r) + (c.g - g) * (c.g - g) + (c.b - b) * (c.b - b); };
    const int r = nearest(c.r), g = nearest(c.g), b = nearest(c.b);
    const int step = std::clamp(((c.r + c.g + c.b) / 3 - 8 + 5) / 10, 0, 23), grey = 8 + 10 * step;
    const auto level = [&](int i) { return levels[static_cast<std::size_t>(i)]; };
    return distance(grey, grey, grey) < distance(level(r), level(g), level(b)) ? 232 + step : 16 + 36 * r + 6 * g + b;
}

// One of the 16, by hue and lightness: a terminal gives those colours its own values, so what a theme
// means by red has to arrive as red. The nearest by distance would make a pale red grey.
int sixteen_(Rgb c) {
    const int most = std::max({c.r, c.g, c.b}), least = std::min({c.r, c.g, c.b}), chroma = most - least;
    if (chroma < 48) {
        const int light = (most + least) / 2;
        return light < 64 ? 30 : light < 176 ? 90 : light < 232 ? 37 : 97;
    }
    const int sector = most == c.r ? (c.g - c.b) * 60 / chroma : most == c.g ? 120 + (c.b - c.r) * 60 / chroma : 240 + (c.r - c.g) * 60 / chroma;
    const int hue = (sector + 360) % 360;
    const int base = hue < 20 || hue >= 345 ? 31 : hue < 70 ? 33 : hue < 160 ? 32 : hue < 200 ? 36 : hue < 255 ? 34 : 35;
    return (most + least) / 2 > 150 ? base + 60 : base;
}

}  // namespace

std::string_view slot_name(Slot s) {
    const auto i = static_cast<int>(s);
    return i >= 0 && i < kSlotCount ? kSlotNames[static_cast<std::size_t>(i)] : std::string_view{};
}

std::optional<Slot> slot_from_name(std::string_view name) {
    for (std::size_t i = 0; i < kSlotNames.size(); ++i)
        if (kSlotNames[i] == name) return static_cast<Slot>(i);
    return std::nullopt;
}

std::span<const Theme> builtins() { return builtins_(); }
const Theme& builtin_default() { return builtins_().front(); }

const Theme* find(std::string_view name) {
    const auto it = std::ranges::find(builtins_(), name, &Theme::name);
    return it == builtins_().end() ? nullptr : &*it;
}

void set_current(Theme theme) { current_() = std::move(theme); }
const Theme& current() { return current_(); }

Rgb color(Slot s, Background bg) {
    return (bg == Background::Light ? current_().light : current_().dark)[static_cast<std::size_t>(s)];
}

std::string sgr(Rgb c, Depth depth) {
    switch (depth) {
        case Depth::TrueColor: return std::format("\x1b[38;2;{};{};{}m", int(c.r), int(c.g), int(c.b));
        case Depth::Ansi256:   return std::format("\x1b[38;5;{}m", indexed_(c));
        case Depth::Ansi16:    return std::format("\x1b[{}m", sixteen_(c));
        case Depth::None:      break;
    }
    return {};
}

Palette palette(Depth depth, Background bg, const Theme& of) {
    return {depth, bg == Background::Light ? of.light : of.dark};
}

std::string paint(const prose::Span& s, const Palette& p) {
    using prose::Role;
    if (p.depth == Depth::None || s.text.empty() || (s.role == Role::Plain && !s.strong)) return s.text;
    std::string out(s.strong ? bold : std::string_view{});
    switch (s.role) {
        case Role::Accent:  out += p.fg(Slot::Accent); break;
        case Role::Success: out += p.fg(Slot::Success); break;
        case Role::Warn:    out += p.fg(Slot::Warn); break;
        case Role::Error:   out += p.fg(Slot::Error); break;
        case Role::Muted:   out += p.fg(Slot::Muted); break;
        case Role::Plain:   break;
    }
    out += s.text;
    out += reset;
    return out;
}

std::string paint(const prose::Text& text, const Palette& p) {
    std::string out;
    for (const auto& span : text) out += paint(span, p);
    return out;
}

}  // namespace mcpplibs::cliui::theme
