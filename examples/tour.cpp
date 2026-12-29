// Each block, a help page at three depths, and a run with its progress. On a terminal this is what a person
// sees; piped, or with `--plain`, the same data as plain text. `TOOL_WIDTH` states a width. `--choose` asks for
// one of several and says which it was.
import std;
import mcpplibs.cliui;

using namespace mcpplibs::cliui;

namespace {

void blocks() {
    using screen::Kind;
    show(Result{.mark = Mark::Done, .text = prose::read("example:ninja@1.12.1 is installed")}, Kind::Result);
    show(Result{.mark = Mark::Warn, .text = prose::read("the index is a week old; `tool update` renews it")}, Kind::Result);

    Rows rows{.columns = {{Overflow::Keep}, {Overflow::Keep}, {Overflow::Cut}}, .sign = std::string(glyph::note)};
    rows.rows.push_back({.cells = {prose::qualified_name("example:glibc@2.44"), {{"inactive", Role::Muted}}, {{"the GNU C library"}}}});
    rows.rows.push_back({.cells = {prose::qualified_name("example:jq@1.8.2"), {{"declared", Role::Muted}}, {{"a command line JSON processor"}}},
                         .mark = Mark::Current});
    show(rows, Kind::Rows);

    std::vector<Text> versions;
    for (int minor = 40; minor > 0; --minor) versions.push_back({{std::format("1.{}.0", minor)}});
    show(Fields{.title = prose::qualified_name("example:ninja"), .about = {{"a small build system with a focus on speed"}},
                .groups = {{{"homepage", {{"https://ninja-build.org/"}}}, {.label = "versions", .list = versions, .folded = true, .more = "… {} more"}}}},
         Kind::Fields);

    show(Message{.mark = Mark::Failed, .summary = "no package is called example:ninaj",
                 .facts = {{"from", {{"the default index"}}}},
                 .next = {{"tool search ninja", "look for a name like it"}},
                 .remarks = {"nothing was changed"}},
         Kind::Message);
}

help::Page overview() {
    return {.title = "tool", .version = "1.0", .about = "Installs packages and keeps the environments they are used in.",
            .usage_heading = "Usage", .usage = {"tool [OPTIONS] <COMMAND>"},
            .groups = {{"Packages", {{"install <name>...", "install packages and use them", "writes"}, {"search <word>", "find packages", "reads"}}},
                       {"Itself", {{"self update", "replace this program with its newest release", "network"}}}},
            .options = {{"Options", {{"-v, --verbose", "say what is done at each step"}, {"--color <when>", "`auto`, `always` or `never`"}}}},
            .next = {{"tool help packages", "one category, whole"}, {"tool --help --all", "3 more commands"}}};
}

help::Page category() {
    return {.title = "tool packages", .about = "Finding, installing and removing packages.",
            .usage_heading = "Usage", .usage = {"tool <COMMAND> [OPTIONS]"},
            .groups = {{"Commands", {{"install <name>...", "install packages; a version is written as `name@version`", "writes"},
                                     {"remove <name>...", "remove packages; files another environment uses are kept", "writes"},
                                     {"search <word>", "find packages by name or description", "reads"},
                                     {"info <name>", "what a package is, its versions and where they are", "reads"}}}},
            .next = {{"tool <COMMAND> --help", "one command: its arguments, options and examples"}}};
}

help::Page command() {
    return {.title = "tool install", .about = "安装软件包，并设为当前使用的版本。",
            .usage_heading = "用法", .usage = {"tool install <name>... [OPTIONS]"},
            .examples_heading = "示例",
            .examples = {{"tool install ninja", "最新发布版"}, {"tool install ninja@1.12.1", "指定版本"}},
            .groups = {{"参数", {{"<name>", "软件包，写作 `ns:name@version`；命名空间和版本可以省略"}}}},
            .options = {{"选项", {{"-g, --global", "对所有环境生效，而不只是当前环境", "写入"}, {"--offline", "只用本地已有的内容"}}}},
            .next = {{"tool info <name>", "查看将要安装的内容"}}};
}

void run() {
    using State = progress::Work::State;
    progress::Work work{.words = {.count = "{} of {}", .done = "{} of {} installed", .left = "{} left", .busy = "installing"}};
    for (const std::string_view name : {"example:gcc@16.1.0", "example:ninja@1.12.1", "example:jq@1.8.2"})
        work.items.push_back({.name = std::string(name), .total = 24e6});
    const bool terminal = screen::room().terminal;
    const auto picture = std::make_shared<progress::Picture>();
    progress::Milestones lines;
    for (int step = 0; step <= 30; ++step) {
        work.seconds = step / 10.0;
        for (std::size_t i = 0; i < work.items.size(); ++i) {
            auto& item = work.items[i];
            item.have = std::clamp((step - 4.0 * static_cast<double>(i)) / 20.0, 0.0, 1.0) * item.total;
            item.state = item.have <= 0 ? State::Waiting : item.have < item.total ? State::Fetching
                       : step < 24 + 2 * static_cast<int>(i) ? State::Fetched : State::Done;
        }
        work.said = work.fetched();
        if (terminal) {
            progress::show(work, picture);
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        } else {
            screen::write(screen::Stream::Out, screen::Kind::Result, lines.next(work));
        }
    }
    screen::live_end();
}

int ask() {
    Choice choice{.question = "which version of example:ninja?", .at = 2, .keys = "Enter chooses, Esc leaves"};
    for (int minor = 40; minor > 0; --minor) choice.options.push_back({std::format("1.{}.0", minor)});
    choice.options[choice.at].text = "in use";
    const auto chosen = choose(choice);
    show(chosen ? Result{.mark = Mark::Done, .text = prose::read("example:ninja@" + choice.options[*chosen].name + " is in use")}
                : Result{.text = {{"nothing was changed"}}}, screen::Kind::Result);
    screen::release();
    return chosen ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    const bool plain = argc > 1 && std::string_view(argv[1]) == "--plain";
    auto setup = screen::detect({.program = plain});
    if (const auto width = mode::process_environment("TOOL_WIDTH")) setup.width = screen::width_of(*width);
    screen::set_up(std::move(setup));
    if (argc > 1 && std::string_view(argv[1]) == "--choose") return ask();

    blocks();
    for (const auto& page : {overview(), category(), command()})
        show(page, screen::Kind::Message);
    run();
    screen::release();
}
