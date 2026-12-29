// Colours addressed by role: a theme file changes the roles it names and no other, what it gets wrong
// is reported, and every colour of text in a shipped theme can be read.
import std;
import mcpplibs.cliui.theme;
import mcpplibs.cliui.theme.json;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
namespace theme = mcpplibs::cliui::theme;
namespace glyph = mcpplibs::cliui::glyph;
using theme::Background;
using theme::LoadIssue;
using theme::Slot;

namespace {

bool same_(theme::Rgb a, theme::Rgb b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

theme::Rgb slot_(const theme::Theme& t, Slot s, Background bg) {
    return bg == Background::Light ? t.light[static_cast<int>(s)]
                                   : t.dark[static_cast<int>(s)];
}

}  // namespace

// ─── What is read is readable ──────────────────────────────

namespace {

double luminance_(theme::Rgb c) {
    const auto channel = [](unsigned char v) {
        const double x = v / 255.0;
        return x <= 0.03928 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.r) + 0.7152 * channel(c.g) + 0.0722 * channel(c.b);
}

double contrast_(theme::Rgb a, theme::Rgb b) {
    const auto [lo, hi] = std::minmax({luminance_(a), luminance_(b)});
    return (hi + 0.05) / (lo + 0.05);
}

// Every built-in theme.
std::vector<theme::Theme> shipped_() {
    const auto all = theme::builtins();
    return {all.begin(), all.end()};
}

}  // namespace

// 4.5:1 is WCAG AA for text. The colours are written on the terminal's own background, so they are
// measured against the usual ones, not against the theme's.
UTest Theme__EveryColourOfTextIsReadable{"Theme.EveryColourOfTextIsReadable", [] {
    constexpr theme::Rgb black{0x1E, 0x1E, 0x1E}, white{0xFF, 0xFF, 0xFF};
    for (const auto& t : shipped_())
        for (const auto s : {Slot::Accent, Slot::Alt, Slot::Success, Slot::Warn, Slot::Error, Slot::Text, Slot::Muted}) {
            expect(ge(contrast_(slot_(t, s, Background::Dark), black), 4.5)) << t.name << " dark " << theme::slot_name(s);
            expect(ge(contrast_(slot_(t, s, Background::Light), white), 4.5)) << t.name << " light " << theme::slot_name(s);
        }
}};

// Choosing a theme chooses its icons.
UTest Theme__EachShippedThemeHasItsIcons{"Theme.EachShippedThemeHasItsIcons", [] {
    using glyph::Set;
    std::map<std::string, Set> got;
    for (const auto& t : shipped_()) got[t.name] = t.icons;
    const std::map<std::string, Set> want{{"default", Set::Line}, {"indigo", Set::Block}, {"mono", Set::Line}, {"high-contrast", Set::Block}};
    expect(got == want);
    const auto odd = theme::load_from_json(R"({"name":"x","icons":"emoji"})", theme::builtin_default());
    expect(!odd.issues.empty()) << "a set nobody draws is reported";
    expect(odd.theme.icons == Set::Line);
}};

UTest Theme__EverySlotHasAName{"Theme.EverySlotHasAName", [] {
    // A slot with no name cannot be written in a theme file, so it would be
    // themeable in the type system and not in practice.
    for (int i = 0; i < theme::kSlotCount; ++i) {
        const auto s = static_cast<Slot>(i);
        const auto name = theme::slot_name(s);
        expect(!static_cast<bool>(name.empty())) << i;
        expect(eq(theme::slot_from_name(name), s)) << name;
    }
}};

// ─── Partial overlay ───────────────────────────────────────
UTest Theme__UnmentionedSlotsKeepTheBaseColour{"Theme.UnmentionedSlotsKeepTheBaseColour", [] {
    const auto& base = theme::builtin_default();
    auto r = theme::load_from_json(
        R"({"name":"mono","dark":{"accent":"#C9D1D9"}})", base);

    expect(fatal(static_cast<bool>(r.issues.empty())));
    expect(eq(r.theme.name, "mono"));
    // The one that was stated moved...
    expect(static_cast<bool>(same_(slot_(r.theme, Slot::Accent, Background::Dark),
                      theme::Rgb{0xC9, 0xD1, 0xD9})));
    // ...and everything else is untouched. This is why there is no `extends`:
    // "not mentioned" already means "inherit".
    expect(static_cast<bool>(same_(slot_(r.theme, Slot::Error, Background::Dark),
                      slot_(base, Slot::Error, Background::Dark))));
}};

UTest Theme__DarkAndLightFallBackIndependently{"Theme.DarkAndLightFallBackIndependently", [] {
    const auto& base = theme::builtin_default();
    auto r = theme::load_from_json(
        R"({"dark":{"accent":"#000000"}})", base);

    expect(fatal(static_cast<bool>(r.issues.empty())));
    // A theme that only states `dark` has said nothing about light terminals.
    // Mirroring the value into `light` would hand the user a scheme its author
    // never looked at.
    expect(static_cast<bool>(same_(slot_(r.theme, Slot::Accent, Background::Light),
                      slot_(base, Slot::Accent, Background::Light))));
}};

UTest Theme__ShortHexFormExpands{"Theme.ShortHexFormExpands", [] {
    auto r = theme::load_from_json(
        R"({"dark":{"accent":"#abc"}})", theme::builtin_default());
    expect(fatal(static_cast<bool>(r.issues.empty())));
    expect(static_cast<bool>(same_(slot_(r.theme, Slot::Accent, Background::Dark),
                      theme::Rgb{0xAA, 0xBB, 0xCC})));
}};

// ─── Nothing fails silently ────────────────────────────────
UTest Theme__UnknownSlotIsReportedWithASuggestion{"Theme.UnknownSlotIsReportedWithASuggestion", [] {
    auto r = theme::load_from_json(
        R"({"dark":{"acent":"#000000"}})", theme::builtin_default());

    // Silently ignoring it is indistinguishable from a theme that does not do
    // much -- and the user would never find the typo.
    expect(fatal(eq(r.issues.size(), 1u)));
    expect(eq(r.issues[0].kind, LoadIssue::Kind::UnknownSlot));
    expect(eq(r.issues[0].suggestion, "accent"));
}};

UTest Theme__WildlyWrongNameGetsNoSuggestionRatherThanANonsenseOne{"Theme.WildlyWrongNameGetsNoSuggestionRatherThanANonsenseOne", [] {
    auto r = theme::load_from_json(
        R"({"dark":{"zzzzzzzzzz":"#000000"}})", theme::builtin_default());
    expect(fatal(eq(r.issues.size(), 1u)));
    // A suggestion six edits away teaches the reader to stop reading
    // suggestions.
    expect(static_cast<bool>(r.issues[0].suggestion.empty()));
}};

UTest Theme__BadColourIsReportedAndLeavesTheSlotAlone{"Theme.BadColourIsReportedAndLeavesTheSlotAlone", [] {
    const auto& base = theme::builtin_default();
    for (auto* bad : { R"({"dark":{"accent":"C9D1D9"}})",     // no '#'
                       R"({"dark":{"accent":"#12345"}})",     // wrong length
                       R"({"dark":{"accent":"#gggggg"}})",    // not hex
                       R"({"dark":{"accent":42}})" }) {       // not a string
        auto r = theme::load_from_json(bad, base);
        expect(fatal(eq(r.issues.size(), 1u))) << bad;
        expect(eq(r.issues[0].kind, LoadIssue::Kind::BadColor)) << bad;
        expect(static_cast<bool>(same_(slot_(r.theme, Slot::Accent, Background::Dark),
                          slot_(theme::builtin_default(), Slot::Accent, Background::Dark)))) << bad;
    }
}};

UTest Theme__BadJsonIsReportedAndYieldsAUsableTheme{"Theme.BadJsonIsReportedAndYieldsAUsableTheme", [] {
    auto r = theme::load_from_json("{not json", theme::builtin_default());
    expect(fatal(eq(r.issues.size(), 1u)));
    expect(eq(r.issues[0].kind, LoadIssue::Kind::BadJson));
    // Still complete: the caller renders SOMETHING while reporting the problem.
    expect(static_cast<bool>(same_(slot_(r.theme, Slot::Accent, Background::Dark),
                      slot_(theme::builtin_default(), Slot::Accent, Background::Dark))));
}};

// ─── The active theme actually reaches the colour lookup ───
UTest Theme__SettingAThemeChangesWhatColorReturns{"Theme.SettingAThemeChangesWhatColorReturns", [] {
    const auto saved = theme::current();
    auto r = theme::load_from_json(
        R"({"dark":{"accent":"#010203"},"light":{"accent":"#040506"}})",
        theme::builtin_default());
    theme::set_current(r.theme);

    // If this failed, choosing a theme would be a setting that is stored,
    // echoed, and changes nothing.
    auto d = theme::color(Slot::Accent, Background::Dark);
    auto l = theme::color(Slot::Accent, Background::Light);
    expect(static_cast<bool>(same_(d, theme::Rgb{1, 2, 3})));
    expect(static_cast<bool>(same_(l, theme::Rgb{4, 5, 6})));

    theme::set_current(saved);
}};

// ─── Fewer colours ─────────────────────────────────────────

UTest Theme__FourAreBuiltIn{"Theme.FourAreBuiltIn", [] {
    std::vector<std::string> names;
    for (const auto& t : theme::builtins()) names.push_back(t.name);
    expect(names == std::vector<std::string>{"default", "indigo", "mono", "high-contrast"});
    expect(fatal(theme::find("indigo") != nullptr));
    expect(theme::find("indigo")->icons == glyph::Set::Block);
    expect(theme::find("nothing") == nullptr);
}};

UTest Theme__ARoleIsWrittenAsTheTerminalCanTakeIt{"Theme.ARoleIsWrittenAsTheTerminalCanTakeIt", [] {
    using theme::Depth;
    const theme::Rgb red{248, 113, 113};
    expect(eq(theme::sgr(red, Depth::TrueColor), std::string("\x1b[38;2;248;113;113m")));
    expect(eq(theme::sgr(red, Depth::Ansi256), std::string("\x1b[38;5;203m")));
    expect(eq(theme::sgr(red, Depth::Ansi16), std::string("\x1b[91m")));
    expect(eq(theme::sgr(red, Depth::None), std::string()));
    expect(eq(theme::sgr({128, 128, 128}, Depth::Ansi256), std::string("\x1b[38;5;244m")));
}};

// A terminal of 16 colours gives them its own values: red has to arrive as red, and grey as grey.
UTest Theme__SixteenColoursKeepTheirMeaning{"Theme.SixteenColoursKeepTheirMeaning", [] {
    const auto code = [](const theme::Palette& p, Slot s) { return p.fg(s); };
    const auto dark = theme::palette(theme::Depth::Ansi16, Background::Dark, theme::builtin_default());
    expect(eq(code(dark, Slot::Accent), std::string("\x1b[36m")));
    expect(eq(code(dark, Slot::Success), std::string("\x1b[32m")));
    expect(eq(code(dark, Slot::Warn), std::string("\x1b[33m")));
    expect(eq(code(dark, Slot::Error), std::string("\x1b[91m")));
    expect(eq(code(dark, Slot::Muted), std::string("\x1b[90m")));
    expect(eq(code(dark, Slot::Text), std::string("\x1b[97m")));
    const auto light = theme::palette(theme::Depth::Ansi16, Background::Light, theme::builtin_default());
    expect(eq(code(light, Slot::Text), std::string("\x1b[30m")));
    expect(eq(code(light, Slot::Error), std::string("\x1b[31m")));
}};

UTest Theme__NoColourWritesNothingButTheText{"Theme.NoColourWritesNothingButTheText", [] {
    namespace prose = mcpplibs::cliui::prose;
    const prose::Text text{{"ok", prose::Role::Success, true}, {" and more", prose::Role::Muted}};
    expect(eq(theme::paint(text, theme::palette(theme::Depth::None)), std::string("ok and more")));
}};
