// A help page (docs/output.md §7): what a command is, how it is called, and what it has. One shape serves
// every depth of a tree: the categories with a few entries each, one category whole, one command. Every
// heading and sentence is the caller's; a part that is empty is not drawn.
export module mcpplibs.cliui.help;

import std;
export import mcpplibs.cliui.block;

export namespace mcpplibs::cliui::help {

// A command, an argument or an option.
struct Entry {
    std::string syntax;      // what a person types
    std::string text;        // what it does
    std::string tag;         // a short word about it, such as its effect; optional
};
struct Group {
    std::string heading;
    std::vector<Entry> entries;
};

struct Page {
    std::string title, version;
    std::string about;                       // one sentence, or a line for each
    std::string usage_heading;
    std::vector<std::string> usage;
    std::string examples_heading;
    std::vector<Command> examples;
    std::vector<Group> groups;               // of commands or arguments
    bool beside { false };                   // their headings stand beside them, where the window has room for that: a page that is to fit it
    std::vector<Group> options;              // of options: long names stand under each other
    std::vector<Command> next;               // where to go from here
};

[[nodiscard]] std::string draw(const Page& page, const Room& room);

}  // namespace mcpplibs::cliui::help

module :private;

namespace mcpplibs::cliui::help {

namespace {

constexpr int kBeside = 36;    // the columns a description wants for the headings to stand beside the entries

bool short_(const Entry& e) { return e.syntax.starts_with('-') && !e.syntax.starts_with("--"); }

}  // namespace

std::string draw(const Page& page, const Room& room) {
    const auto indent = lead(Mark::None, room);
    std::string out;
    const auto part = [&](std::string_view heading) {
        if (!out.empty()) out += '\n';
        if (!heading.empty()) out += line(indent, {{std::string(heading), Role::Plain, true}}, room);
    };
    if (!page.title.empty())
        out += line(indent, {{page.title, Role::Plain, true}, {page.version.empty() ? "" : " " + page.version, Role::Muted}}, room);
    if (!page.about.empty())
        for (const auto part : std::views::split(page.about, '\n')) out += line(indent, prose::read(std::string_view(part)), room);
    if (!page.usage.empty()) {
        part(page.usage_heading);
        for (const auto& usage : page.usage) out += line(indent, {{usage, Role::Accent}}, room, 2);
    }
    if (!page.examples.empty()) {
        part(page.examples_heading);
        out += cliui::draw(std::span<const Command>(page.examples), room, Mark::None);
    }
    // One table for the page, so that the descriptions of every group stand under each other. The first
    // column is that of the headings beside their entries, and takes no room where there are none.
    Rows table{.columns = {{Overflow::Keep}, {Overflow::Keep}, {Overflow::Keep}, {Overflow::Wrap}}, .hang = 2};
    const auto widest = [&](auto&& of) {
        int out = 0;
        for (const auto* groups : {&page.groups, &page.options})
            for (const auto& group : *groups)
                for (const auto& e : group.entries) out = std::max(out, prose::columns(of(group, e)));
        return out > 0 ? out + 2 : 0;
    };
    const int before = text_column(room) + widest([](const Group&, const Entry& e) { return e.syntax; }) + widest([](const Group&, const Entry& e) { return e.tag; });
    const bool beside = page.beside && (room.width == 0 || before + widest([](const Group& g, const Entry&) { return g.heading; }) + kBeside <= room.width);
    const auto add = [&](const Group& group, std::string_view set_in) {
        if (group.entries.empty()) return;
        if (!beside && !group.heading.empty()) table.rows.push_back({.heading = group.heading});
        auto heading = beside ? group.heading : std::string();
        for (const auto& e : group.entries) {
            const auto syntax = !set_in.empty() && e.syntax.starts_with("--") ? std::string(set_in) + e.syntax : e.syntax;
            table.rows.push_back({.cells = {{{std::exchange(heading, {}), Role::Plain, true}}, {{syntax, Role::Accent}}, {{e.tag, Role::Muted}}, prose::read(e.text)}});
        }
    };
    for (const auto& group : page.groups) add(group, {});
    // Where one option has a short name, those without one are set in by its width.
    const bool shorts = std::ranges::any_of(page.options, [](const Group& g) { return std::ranges::any_of(g.entries, short_); });
    for (const auto& group : page.options) add(group, shorts ? "    " : "");
    if (!table.rows.empty()) {
        part({});
        out += cliui::draw(table, room);
    }
    if (!page.next.empty()) {
        part({});
        out += cliui::draw(std::span<const Command>(page.next), room, Mark::Next);
    }
    return out;
}

}  // namespace mcpplibs::cliui::help
