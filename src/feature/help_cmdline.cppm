// A help page of a program whose commands are declared with mcpplibs.cmdline (docs/output.md §7): the tree says
// what there is, the page how it is laid out. The package's feature `cmdline`.
//
//     const auto tree = cmdline::snapshot(app);
//     if (const auto parsed = app.parse_silent(words); !parsed && parsed.error().is_help())
//         show(help::page(tree, words, headings), screen::Kind::Text);
export module mcpplibs.cliui.help.cmdline;

import std;
import mcpplibs.cmdline;
export import mcpplibs.cliui.help;

export namespace mcpplibs::cliui::help {

// The words of a program's pages. A heading that is empty is not drawn.
struct Headings {
    std::string usage, commands, arguments, options, examples;
    // What `--all` would add, and `--expert` with it; none: it is not said.
    std::function<std::string(std::size_t commands, std::size_t options)> more {};
    std::function<std::string(std::size_t count)> expert {};
};

// The command that the words of a command line reach before the help they ask for, and how far that help goes.
struct Asked {
    std::vector<const cmdline::completions::Command*> path;   // from the program to the command
    cmdline::Level upto { cmdline::Level::common };

    [[nodiscard]] const cmdline::completions::Command& command() const { return *path.back(); }
    [[nodiscard]] std::string line() const;                   // `tool sub`
};
[[nodiscard]] Asked asked(const cmdline::completions::Command& program, std::span<const std::string> words);

// The page of a command: its commands under the names of their groups, its arguments and options, its examples,
// and where to go on: the related commands with what they do, the flags that point to themselves, what is left out.
[[nodiscard]] Page page(const Asked& asked, const Headings& headings);
[[nodiscard]] Page page(const cmdline::completions::Command& program, std::span<const std::string> words, const Headings& headings);

}  // namespace mcpplibs::cliui::help

module :private;

namespace mcpplibs::cliui::help {

namespace {

using cmdline::Level;
using Node = cmdline::completions::Command;
using Flag = cmdline::Option;

const Node* below_(const Node& node, std::string_view word) {
    const auto it = std::ranges::find_if(node.subcommands, [&](const Node& sub) { return sub.named(word); });
    return it == node.subcommands.end() ? nullptr : &*it;
}

// Whether the word after `word` is its value: an option of a command on the path that takes one.
bool takes_next_(const Asked& at, std::string_view word) {
    if (word.contains('=')) return false;
    const bool with_name = word.starts_with("--");
    return std::ranges::any_of(at.path, [&](const Node* node) {
        return std::ranges::any_of(node->options, [&](const Flag& o) {
            return o.takes_value_ && (with_name ? word.substr(2) == o.long_name : word.size() == 2 && word[1] == o.short_);
        });
    });
}

std::string syntax_(const Flag& o) {
    std::string out = o.short_ != '\0' ? std::format("-{}", o.short_) : std::string();
    if (!o.long_name.empty()) out += (out.empty() ? "--" : ", --") + o.long_name;
    if (const auto value = o.placeholder(); !value.empty()) out += " " + std::string(value);
    return out;
}

std::string syntax_(const Node& node) {
    std::string out = node.name;
    for (const auto& alias : node.aliases) out += ", " + alias;
    return out;
}

std::string syntax_(const cmdline::Arg& a) {
    return (a.required_ ? "<" + a.name + ">" : "[" + a.name + "]") + (a.repeatable_ ? "..." : "");
}

// The command a program's word for it names, `index update` for one below another.
const Node* named_(const Node& program, std::string_view words) {
    const Node* node = &program;
    for (const auto word : std::views::split(words, ' '))
        if (node && !std::string_view(word).empty()) node = below_(*node, std::string_view(word));
    return node;
}

}  // namespace

std::string Asked::line() const {
    std::string out;
    for (const auto* node : path) out += (out.empty() ? "" : " ") + node->name;
    return out;
}

Asked asked(const Node& program, std::span<const std::string> words) {
    Asked out{.path = {&program}};
    bool all = false, expert = false;
    for (std::size_t i = 0; i < words.size() && words[i] != "--"; ++i) {
        const auto& word = words[i];
        all = all || word == "--all";
        expert = expert || word == "--expert";
        if (word.starts_with('-')) i += takes_next_(out, word) ? 1 : 0;
        else if (const auto* sub = below_(out.command(), word); sub && !sub->generated) out.path.push_back(sub);
    }
    out.upto = !all ? Level::common : expert ? Level::expert : Level::more;
    return out;
}

Page page(const Asked& at, const Headings& headings) {
    const auto& program = *at.path.front();
    const auto& node = at.command();
    const auto line = at.line();
    std::size_t commands = 0, options = 0, expert = 0;
    const auto shown = [&](Level level, std::size_t& more) {
        if (level <= at.upto) return true;
        ++(level == Level::more ? more : expert);
        return false;
    };

    Page out{.title = line, .version = node.version, .about = node.description,
             .usage_heading = headings.usage, .examples_heading = headings.examples};

    const bool parent = std::ranges::any_of(node.subcommands, [](const Node& sub) { return !sub.generated; });
    for (const auto& sub : node.subcommands) {
        if (sub.generated || !shown(sub.level, commands)) continue;
        const auto heading = sub.group.empty() ? headings.commands : sub.group;
        if (out.groups.empty() || out.groups.back().heading != heading) out.groups.push_back({.heading = heading});
        out.groups.back().entries.push_back({.syntax = syntax_(sub), .text = sub.description});
    }
    Group arguments{.heading = headings.arguments}, flags{.heading = headings.options};
    for (const auto& a : node.args)
        if (!a.help_.empty()) arguments.entries.push_back({.syntax = syntax_(a), .text = a.help_});
    for (const auto& o : node.options)
        if (shown(o.level_, options)) flags.entries.push_back({.syntax = syntax_(o), .text = o.help_});

    auto usage = line + (parent ? " <command>" : "") + (flags.entries.empty() && options == 0 ? "" : " [options]");
    for (const auto& a : node.args) usage += " " + syntax_(a);
    out.usage.push_back(std::move(usage));
    if (!arguments.entries.empty()) out.groups.push_back(std::move(arguments));
    if (!flags.entries.empty()) out.options.push_back(std::move(flags));
    for (const auto& example : node.examples) out.examples.push_back({.command = example});

    for (const auto& words : node.related) {
        const auto* other = named_(program, words);
        out.next.push_back({.command = program.name + " " + words, .purpose = other ? other->description : ""});
    }
    if (&node != &program)
        for (const auto& o : program.options)
            if (o.answered_ && !o.pointer_.empty()) out.next.push_back({.command = line + " --" + o.long_name, .purpose = o.help_});
    if (commands + options > 0 && headings.more) out.next.push_back({.command = line + " --help --all", .purpose = headings.more(commands, options)});
    if (expert > 0 && headings.expert) out.next.push_back({.command = line + " --help --all --expert", .purpose = headings.expert(expert)});
    return out;
}

Page page(const Node& program, std::span<const std::string> words, const Headings& headings) { return page(asked(program, words), headings); }

}  // namespace mcpplibs::cliui::help
