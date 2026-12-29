// The help pages of a program that is declared with mcpplibs.cmdline (docs/output.md §7).
import std;
import mcpplibs.cmdline;
import mcpplibs.cliui.help.cmdline;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;
namespace cmdline = mcpplibs::cmdline;

namespace {

cmdline::App tool() {
    using cmdline::App;
    using cmdline::Arg;
    using cmdline::Level;
    using cmdline::Option;
    return App("tool").version("1.0").description("Installs packages.")
        .option(Option("directory").short_name('C').takes_value().value_name("dir").help("Run in another directory").global())
        .option(Option("agent-doc").help("How an agent uses the command").global())
        .subcommand(App("install").description("Install packages").group("Packages").alias("add")
                        .arg(Arg("name").required().repeatable().help("What to install"))
                        .option(Option("dev").help("For development only"))
                        .option(Option("jobs").short_name('j').takes_value().value_name("n").help("Downloads at once").level(Level::more))
                        .example("tool install ninja")
                        .related({"index update"}))
        .subcommand(App("index").description("Work with the indices").group("Packages")
                        .subcommand(App("update").description("Renew every index"))
                        .subcommand(App("check").description("Check an index").level(Level::more)))
        .subcommand(App("self").description("About this program").group("Itself"))
        .subcommand(App("debug").description("For its authors").group("Itself").level(Level::expert));
}

const help::Headings kHeadings{
    .usage = "Usage", .commands = "Commands", .arguments = "Arguments", .options = "Options", .examples = "Examples",
    .more = [](std::size_t commands, std::size_t options) { return std::format("{} commands and {} options more", commands, options); },
    .expert = [](std::size_t count) { return std::format("{} for experts", count); }};

help::Page page(std::vector<std::string> words) { return help::page(cmdline::snapshot(tool()), words, kHeadings); }

std::vector<std::string> syntaxes(const std::vector<help::Group>& groups) {
    std::vector<std::string> out;
    for (const auto& group : groups) {
        out.push_back(group.heading + ":");
        for (const auto& e : group.entries) out.push_back(e.syntax);
    }
    return out;
}

std::vector<std::string> next(const help::Page& page) {
    return page.next | std::views::transform([](const Command& c) { return c.command + " | " + c.purpose; }) | std::ranges::to<std::vector>();
}

using Lines = std::vector<std::string>;

}  // namespace

UTest HelpCmdline__TheProgram{"HelpCmdline.TheProgram", [] {
    const auto root = page({"--help"});
    expect(eq(root.title, std::string("tool")));
    expect(eq(root.version, std::string("1.0")));
    expect(eq(root.usage, Lines{"tool <command> [options]"}));
    expect(eq(syntaxes(root.groups), Lines{"Packages:", "install, add", "index", "Itself:", "self"}));
    expect(eq(syntaxes(root.options), Lines{"Options:", "-C, --directory <dir>", "--agent-doc", "-h, --help", "--version"}));
    expect(eq(next(root), Lines{"tool --help --all --expert | 1 for experts"}));
    expect(eq(syntaxes(page({"--help", "--all", "--expert"}).groups), Lines{"Packages:", "install, add", "index", "Itself:", "self", "debug"}));
}};

UTest HelpCmdline__ACommand{"HelpCmdline.ACommand", [] {
    const auto install = page({"-C", "self", "add", "--help"});
    expect(eq(install.title, std::string("tool install"))) << "by its other name, after an option with a value";
    expect(eq(install.usage, Lines{"tool install [options] <name>..."}));
    expect(eq(syntaxes(install.groups), Lines{"Arguments:", "<name>..."}));
    expect(eq(syntaxes(install.options), Lines{"Options:", "--dev", "-h, --help"}));
    expect(eq(install.examples.size(), std::size_t{1}));
    expect(eq(next(install), Lines{"tool index update | Renew every index", "tool install --help --all | 0 commands and 1 options more"}));
    expect(eq(syntaxes(page({"install", "--help", "--all"}).options), Lines{"Options:", "--dev", "-j, --jobs <n>", "-h, --help"}));
}};

UTest HelpCmdline__TheWordsReachTheCommandTheyName{"HelpCmdline.TheWordsReachTheCommandTheyName", [] {
    const auto tree = cmdline::snapshot(tool());
    const auto reached = [&](std::vector<std::string> words) { return help::asked(tree, words).line(); };
    expect(eq(reached({"index", "update", "-h"}), std::string("tool index update")));
    expect(eq(reached({"help", "index", "check"}), std::string("tool index check")));
    expect(eq(reached({"install", "--", "index"}), std::string("tool install")));
    expect(eq(reached({}), std::string("tool")));
}};
