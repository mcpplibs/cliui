// A help page (docs/output.md §7): one shape for three depths of a command tree, in English and in Chinese,
// drawn for a terminal of several widths and as plain text.
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;

namespace {

constexpr std::array<int, 3> kWidths{40, 80, 160};
constexpr std::string_view kLong = "tool install example:a-package-with-a-long-name@2026.12.29.1 --global";

Room window(int width, bool color = false) {
    return {.width = width, .height = 24, .terminal = true,
            .palette = theme::palette(color ? theme::Depth::TrueColor : theme::Depth::None), .icons = glyph::Set::Line};
}

// The categories of the whole tree, a few entries each.
help::Page overview_en() {
    return {.title = "tool", .version = "1.0",
            .about = "Installs packages and keeps the environments they are used in.",
            .usage_heading = "Usage", .usage = {"tool [OPTIONS] <COMMAND>"},
            .examples_heading = "Examples",
            .examples = {{"tool install ninja", "install a package and use it"}, {std::string(kLong), "one version of it, for every environment"}},
            .groups = {{"Packages", {{"install <name>...", "install packages and use them", "writes"}, {"search <word>", "find packages by name or description", "reads"}}},
                       {"Environments", {{"env new <name>", "make an environment of its own, apart from the others", "writes"}, {"env list", "the environments there are", "reads"}}},
                       {"Itself", {{"self update", "replace this program with its newest release", "network"}}}},
            .options = {{"Options", {{"-v, --verbose", "say what is done at each step"}, {"--color <when>", "`auto`, `always` or `never`"}}}},
            .next = {{"tool help packages", "one category, whole"}, {"tool --help --all", "3 more commands, 7 more options"}}};
}

help::Page overview_zh() {
    return {.title = "tool", .version = "1.0",
            .about = "安装软件包，并维护使用它们的环境。",
            .usage_heading = "用法", .usage = {"tool [OPTIONS] <COMMAND>"},
            .examples_heading = "示例",
            .examples = {{"tool install ninja", "安装一个软件包并使用它"}, {std::string(kLong), "指定版本，对所有环境生效"}},
            .groups = {{"软件包", {{"install <name>...", "安装软件包并使用它们", "写入"}, {"search <word>", "按名称或描述查找软件包", "只读"}}},
                       {"环境", {{"env new <name>", "新建一个独立的环境，与其他环境互不影响", "写入"}, {"env list", "列出现有的环境", "只读"}}},
                       {"自身", {{"self update", "把本程序换成最新发布的版本", "联网"}}}},
            .options = {{"选项", {{"-v, --verbose", "说明每一步在做什么"}, {"--color <when>", "`auto`、`always` 或 `never`"}}}},
            .next = {{"tool help packages", "查看一个完整的分类"}, {"tool --help --all", "另有 3 个命令、7 个选项"}}};
}

// One category, whole.
help::Page category_en() {
    return {.title = "tool packages",
            .about = "Finding, installing and removing packages.",
            .usage_heading = "Usage", .usage = {"tool <COMMAND> [OPTIONS]"},
            .groups = {{"Commands", {{"install <name>...", "install packages and use them; a version is written as `name@version`", "writes"},
                                     {"remove <name>...", "remove packages; files another environment uses are kept", "writes"},
                                     {"search <word>", "find packages by name or description", "reads"},
                                     {"info <name>", "what a package is, its versions and where they are", "reads"},
                                     {"list", "the installed packages", "reads"},
                                     {"update", "bring the index of packages up to date", "network"}}}},
            .next = {{"tool <COMMAND> --help", "one command: its arguments, options and examples"}}};
}

help::Page category_zh() {
    return {.title = "tool packages",
            .about = "查找、安装和删除软件包。",
            .usage_heading = "用法", .usage = {"tool <COMMAND> [OPTIONS]"},
            .groups = {{"命令", {{"install <name>...", "安装软件包并使用它们；版本写作 `name@version`", "写入"},
                                 {"remove <name>...", "删除软件包；其他环境仍在使用的文件会保留", "写入"},
                                 {"search <word>", "按名称或描述查找软件包", "只读"},
                                 {"info <name>", "软件包是什么、有哪些版本、装在哪里", "只读"},
                                 {"list", "已安装的软件包", "只读"},
                                 {"update", "更新软件包索引", "联网"}}}},
            .next = {{"tool <COMMAND> --help", "查看单个命令的参数、选项和示例"}}};
}

// One command.
help::Page command_en() {
    return {.title = "tool install",
            .about = "Installs packages and makes them the ones in use.\nWhat it writes can be taken back with `tool remove`.",
            .usage_heading = "Usage", .usage = {"tool install <name>... [OPTIONS]", "tool install --file <path>"},
            .examples_heading = "Examples",
            .examples = {{"tool install ninja", "the newest release"}, {"tool install ninja@1.12.1", "one version of it"}, {std::string(kLong), "for every environment"}},
            .groups = {{"Arguments", {{"<name>", "a package, as `ns:name@version`; the namespace and the version may be left out"}}}},
            .options = {{"Options", {{"-g, --global", "for every environment, not only the one in use", "writes"},
                                     {"--file <path>", "read the names from a file, one on each line"},
                                     {"-y, --yes", "do not ask before anything is written"}}},
                        {"Network", {{"--mirror <url>", "take archives from here first"}, {"--offline", "use what is here already"}}}},
            .next = {{"tool info <name>", "what would be installed"}}};
}

help::Page command_zh() {
    return {.title = "tool install",
            .about = "安装软件包，并设为当前使用的版本。",
            .usage_heading = "用法", .usage = {"tool install <name>... [OPTIONS]", "tool install --file <path>"},
            .examples_heading = "示例",
            .examples = {{"tool install ninja", "最新发布版"}, {"tool install ninja@1.12.1", "指定版本"}, {std::string(kLong), "对所有环境生效"}},
            .groups = {{"参数", {{"<name>", "软件包，写作 `ns:name@version`；命名空间和版本可以省略"}}}},
            .options = {{"选项", {{"-g, --global", "对所有环境生效，而不只是当前环境", "写入"},
                                  {"--file <path>", "从文件读取名称，每行一个"},
                                  {"-y, --yes", "写入之前不再询问"}}},
                        {"网络", {{"--mirror <url>", "优先从这里下载归档"}, {"--offline", "只用本地已有的内容"}}}},
            .next = {{"tool info <name>", "查看将要安装的内容"}}};
}

// The same with the headings beside their entries.
help::Page beside(help::Page page) { return page.beside = true, page; }

std::vector<std::pair<std::string_view, help::Page>> pages() {
    return {{"overview en", overview_en()}, {"overview zh", overview_zh()}, {"category en", category_en()},
            {"overview beside en", beside(overview_en())}, {"overview beside zh", beside(overview_zh())},
            {"category zh", category_zh()}, {"command en", command_en()}, {"command zh", command_zh()}};
}

std::vector<std::string> lines(std::string_view text) {
    std::vector<std::string> out;
    for (const auto part : std::views::split(text, '\n')) out.emplace_back(std::string_view(part));
    if (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

// What a drawing says, without where it breaks, its spaces and the icon before a command to run.
std::string words(std::string_view drawn) {
    std::string out(drawn);
    for (const std::string_view icon : {"⠕ ", "▸ "})
        for (auto at = out.find(icon); at != std::string::npos; at = out.find(icon, at)) out.erase(at, icon.size());
    std::erase_if(out, [](char c) { return c == ' ' || c == '\n'; });
    return out;
}

std::string uncoloured(std::string_view text) {
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '\033') { i = text.find('m', i); continue; }
        out += text[i];
    }
    return out;
}

}  // namespace

// What may never be broken is here a command to be copied, alone on its row.
UTest Help__NoRowIsWiderThanTheWindow{"Help.NoRowIsWiderThanTheWindow", [] {
    for (const auto& [name, page] : pages())
        for (const int width : kWidths) {
            const auto drawn = help::draw(page, window(width));
            expect(!drawn.empty());
            for (const auto& row : lines(drawn))
                expect(prose::columns(row) <= width || row.ends_with(kLong)) << name << " at " << width << ": " << row;
        }
}};

UTest Help__ACommandStaysOnOneRow{"Help.ACommandStaysOnOneRow", [] {
    for (const auto& [name, page] : pages())
        for (const int width : kWidths) {
            const auto rows = lines(help::draw(page, window(width)));
            for (const auto* commands : {&page.examples, &page.next})
                for (const auto& c : *commands)
                    expect(std::ranges::any_of(rows, [&](const auto& r) { return r.contains(c.command); })) << name << " at " << width << ": " << c.command;
        }
}};

// One declaration, two forms: the same words in the same order, at every width.
UTest Help__BothFormsSayTheSame{"Help.BothFormsSayTheSame", [] {
    for (const auto& [name, page] : pages()) {
        const auto plain = help::draw(page, Room{});
        expect(!plain.contains('\033')) << name;
        expect(!plain.contains('\r')) << name;
        for (const int width : kWidths)
            expect(eq(words(help::draw(page, window(width))), words(plain))) << name << " at " << width;
    }
}};

// Plain text is whole lines: an entry, a command and a sentence each on one, at any length.
UTest Help__PlainTextBreaksNothing{"Help.PlainTextBreaksNothing", [] {
    for (const auto& [name, page] : pages()) {
        const auto rows = lines(help::draw(page, Room{}));
        for (const auto* groups : {&page.groups, &page.options})
            for (const auto& group : *groups)
                for (const auto& e : group.entries)
                    expect(std::ranges::any_of(rows, [&](const auto& r) { return r.contains(e.syntax) && r.contains(e.tag) && r.ends_with(e.text); }))
                        << name << ": " << e.syntax;
        for (const auto* commands : {&page.examples, &page.next})
            for (const auto& c : *commands)
                expect(std::ranges::any_of(rows, [&](const auto& r) { return r.contains(c.command) && r.ends_with(c.purpose); })) << name << ": " << c.command;
    }
}};

UTest Help__TheCommandPageInPlainText{"Help.TheCommandPageInPlainText", [] {
    expect(eq(help::draw(command_en(), Room{}), std::string(
R"(   tool install
   Installs packages and makes them the ones in use.
   What it writes can be taken back with `tool remove`.

   Usage
   tool install <name>... [OPTIONS]
   tool install --file <path>

   Examples
   tool install ninja                                                      the newest release
   tool install ninja@1.12.1                                               one version of it
   tool install example:a-package-with-a-long-name@2026.12.29.1 --global   for every environment

   Arguments
   <name>                      a package, as `ns:name@version`; the namespace and the version may be left out

   Options
   -g, --global        writes  for every environment, not only the one in use
       --file <path>           read the names from a file, one on each line
   -y, --yes                   do not ask before anything is written

   Network
       --mirror <url>          take archives from here first
       --offline               use what is here already

▸  tool info <name>   what would be installed
)")));
}};

// A heading beside its entries takes no row of its own, and no blank one before it.
UTest Help__HeadingsStandBesideTheirEntries{"Help.HeadingsStandBesideTheirEntries", [] {
    auto page = beside(overview_en());
    page.usage = {}, page.examples = {}, page.next = {}, page.options = {};
    expect(eq(help::draw(page, Room{}), std::string(
R"(   tool 1.0
   Installs packages and keeps the environments they are used in.

   Packages      install <name>...  writes   install packages and use them
                 search <word>      reads    find packages by name or description
   Environments  env new <name>     writes   make an environment of its own, apart from the others
                 env list           reads    the environments there are
   Itself        self update        network  replace this program with its newest release
)")));
    expect(lt(lines(help::draw(beside(overview_zh()), window(120))).size(), lines(help::draw(overview_zh(), window(120))).size()));
}};

// The descriptions of a page stand in one column; where they move to rows of their own, they are set in.
UTest Help__DescriptionsStandInOneColumn{"Help.DescriptionsStandInOneColumn", [] {
    const auto wide = lines(help::draw(category_en(), window(160)));
    std::set<int> columns;
    for (const auto& e : category_en().groups.front().entries)
        for (const auto& row : wide)
            if (const auto at = row.find(e.text.substr(0, 12)); at != std::string::npos) columns.insert(prose::columns(row.substr(0, at)));
    expect(eq(columns.size(), std::size_t{1}));
    const auto narrow = lines(help::draw(category_en(), window(40)));
    const auto list = std::ranges::find_if(narrow, [](const auto& r) { return r.starts_with("    list"); });
    expect(fatal(list != narrow.end() && std::next(list) != narrow.end()));
    expect(std::next(list)->starts_with("      the installed")) << *std::next(list);
}};

UTest Help__APartThatIsEmptyIsNotDrawn{"Help.APartThatIsEmptyIsNotDrawn", [] {
    expect(eq(help::draw(help::Page{}, window(80)), std::string()));
    expect(eq(help::draw(help::Page{.title = "tool"}, window(80)), std::string("    tool\n")));
    const help::Page page{.title = "tool", .examples_heading = "Examples", .groups = {{"Empty", {}}}};
    expect(eq(help::draw(page, window(80)), std::string("    tool\n")));
}};

UTest Help__APageKeepsNoSpaceOfItsOwn{"Help.APageKeepsNoSpaceOfItsOwn", [] {
    for (const auto& [name, page] : pages())
        for (const int width : kWidths) {
            const auto drawn = help::draw(page, window(width));
            expect(!drawn.starts_with('\n')) << name;
            expect(drawn.ends_with('\n') && !drawn.ends_with("\n\n")) << name;
            expect(!drawn.contains("\n\n\n")) << name << " at " << width << "\n" << drawn;
            for (const auto& row : lines(drawn)) expect(row.empty() || !row.ends_with(' ')) << "[" << row << "]";
        }
}};

UTest Help__ColourSaysNothingByItself{"Help.ColourSaysNothingByItself", [] {
    for (const auto& [name, page] : pages())
        for (const int width : kWidths) {
            const auto coloured = help::draw(page, window(width, true));
            expect(coloured.contains('\033')) << name;
            expect(eq(uncoloured(coloured), help::draw(page, window(width)))) << name << " at " << width;
        }
}};
