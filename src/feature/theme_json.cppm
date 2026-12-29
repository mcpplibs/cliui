// A theme read from a JSON document (docs/output.md §6): a partial override of another theme. The
// package's feature `theme-json`; the core reads no JSON.
export module mcpplibs.cliui.theme.json;

import std;
export import mcpplibs.cliui.theme;

export namespace mcpplibs::cliui::theme {

// What can be wrong with a document. That a file is not there, or cannot be read, the caller says.
struct LoadIssue {
    enum class Kind { BadJson, UnknownSlot, BadColor };
    Kind kind {};
    std::string detail;      // the key or value at fault, when there is one
    std::string suggestion;  // the nearest known name, for UnknownSlot
};

struct LoadResult {
    Theme theme;                      // always usable: the base with what could be read
    std::vector<LoadIssue> issues;
};

// Keys: `name`, `icons`, and `dark` and `light` with a colour (`#RRGGBB` or `#RGB`) for each slot they
// change. What is not said is the base's. Other keys are the caller's own.
[[nodiscard]] LoadResult load_from_json(std::string_view json, const Theme& base);

}  // namespace mcpplibs::cliui::theme

module :private;

import nlohmann.json;

namespace mcpplibs::cliui::theme {

namespace {

// Levenshtein, to turn "acent" into a suggestion.
std::size_t distance_(std::string_view a, std::string_view b) {
    std::vector<std::size_t> prev(b.size() + 1), next(b.size() + 1);
    std::iota(prev.begin(), prev.end(), std::size_t{0});
    for (std::size_t i = 0; i < a.size(); ++i) {
        next[0] = i + 1;
        for (std::size_t j = 0; j < b.size(); ++j)
            next[j + 1] = std::min({prev[j + 1] + 1, next[j] + 1, prev[j] + (a[i] == b[j] ? 0u : 1u)});
        std::swap(prev, next);
    }
    return prev.back();
}

// Empty where nothing is close: a suggestion that is unrelated teaches the reader to stop reading them.
std::string nearest_slot_(std::string_view name) {
    std::string best;
    auto least = std::numeric_limits<std::size_t>::max();
    for (int i = 0; i < kSlotCount; ++i) {
        const auto known = slot_name(static_cast<Slot>(i));
        if (const auto d = distance_(name, known); d < least) {
            least = d;
            best = std::string(known);
        }
    }
    return least <= std::max<std::size_t>(2, name.size() / 3) ? best : std::string{};
}

std::optional<Rgb> parse_color_(std::string_view s) {
    if (s.empty() || s.front() != '#') return std::nullopt;
    s.remove_prefix(1);
    const auto hex = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    const std::size_t w = s.size() == 3 ? 1 : s.size() == 6 ? 2 : 0;
    if (w == 0) return std::nullopt;
    const auto component = [&](std::size_t i) -> int {
        if (w == 1) {
            const int v = hex(s[i]);
            return v < 0 ? -1 : v * 17;      // #abc is #aabbcc
        }
        const int hi = hex(s[i]), lo = hex(s[i + 1]);
        return hi < 0 || lo < 0 ? -1 : hi * 16 + lo;
    };
    const int r = component(0), g = component(w), b = component(2 * w);
    if (r < 0 || g < 0 || b < 0) return std::nullopt;
    return Rgb{static_cast<unsigned char>(r), static_cast<unsigned char>(g), static_cast<unsigned char>(b)};
}

void apply_(const nlohmann::json& section, Colors& into, std::string_view which, std::vector<LoadIssue>& issues) {
    if (!section.is_object()) return;
    for (auto it = section.begin(); it != section.end(); ++it) {
        const auto slot = slot_from_name(it.key());
        if (!slot) {
            issues.push_back({LoadIssue::Kind::UnknownSlot, std::format("{}.{}", which, it.key()), nearest_slot_(it.key())});
            continue;
        }
        if (!it.value().is_string()) {
            issues.push_back({LoadIssue::Kind::BadColor, std::format("{}.{}", which, it.key()), {}});
            continue;
        }
        const auto rgb = parse_color_(it.value().get<std::string>());
        if (!rgb) {
            issues.push_back({LoadIssue::Kind::BadColor, std::format("{}.{} = {}", which, it.key(), it.value().get<std::string>()), {}});
            continue;
        }
        into[static_cast<std::size_t>(*slot)] = *rgb;
    }
}

}  // namespace

LoadResult load_from_json(std::string_view json, const Theme& base) {
    LoadResult out{.theme = base, .issues = {}};
    const auto doc = nlohmann::json::parse(json, nullptr, false);
    if (doc.is_discarded() || !doc.is_object()) {
        out.issues.push_back({LoadIssue::Kind::BadJson, {}, {}});
        return out;
    }
    if (doc.contains("name") && doc["name"].is_string()) out.theme.name = doc["name"].get<std::string>();
    if (doc.contains("icons")) {
        const auto name = doc["icons"].is_string() ? doc["icons"].get<std::string>() : std::string{};
        if (const auto set = glyph::set_from_name(name)) out.theme.icons = *set;
        else out.issues.push_back({LoadIssue::Kind::UnknownSlot, "icons = " + name, "line, block or ascii"});
    }
    // `dark` and `light` fall back independently: a theme that states only `dark` has said nothing about
    // light terminals.
    if (doc.contains("dark")) apply_(doc["dark"], out.theme.dark, "dark", out.issues);
    if (doc.contains("light")) apply_(doc["light"], out.theme.light, "light", out.issues);
    return out;
}

}  // namespace mcpplibs::cliui::theme
