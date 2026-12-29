// One declaration of content, two forms (docs/output.md §1): what a person's terminal shows, and stable
// plain text. Also the single lines, the commands and the rows that are not covered by the blocks' cases.
import std;
import mcpplibs.cliui;

import mcpplibs.mtest;

using namespace mcpplibs::mtest;
using namespace mcpplibs::cliui;

namespace {

Room window(int width) {
    return {.width = width, .height = 24, .terminal = true, .palette = theme::palette(theme::Depth::None), .icons = glyph::Set::Line};
}

std::vector<std::string> lines(std::string_view text) {
    std::vector<std::string> out;
    for (const auto part : std::views::split(text, '\n')) out.emplace_back(std::string_view(part));
    if (!out.empty() && out.back().empty()) out.pop_back();
    return out;
}

// Without spaces, breaks and marks: what a drawing says.
std::string words(std::string_view drawn) {
    std::string out(drawn);
    for (const std::string_view icon : {"⠢⠊", "⠕⠅", "⠼⠧", "⠶ ", "⠕ ", "✓", "✗", "⚠", "▸"})
        for (auto at = out.find(icon); at != std::string::npos; at = out.find(icon, at)) out.erase(at, icon.size());
    std::erase_if(out, [](char c) { return c == ' ' || c == '\n'; });
    return out;
}

Result result() {
    return {.mark = Mark::Done, .text = prose::read("example:gcc@16.1.0 已安装到当前环境，下次打开终端时生效 `tool use gcc`"),
            .details = {{{"一个说明它从哪里来的句子，长到一行放不下的时候就换行显示", Role::Muted}}}};
}

Message message() {
    return {.mark = Mark::Failed, .summary = "没有找到 example:ninja@9.9",
            .facts = {{"来源", {{"默认索引"}}}, {"可选版本", {{"1.12.1, 1.11.0"}}}},
            .next = {{"tool search ninja", "查找名称相近的软件包"}},
            .remarks = {"没有做任何改动"}};
}

Fields fields() {
    return {.title = prose::qualified_name("example:ninja"), .about = {{"a small build system with a focus on speed"}},
            .groups = {{{"homepage", {{"https://ninja-build.org/"}}}, {"状态", {{"稳定版本，随索引一起更新"}}}}}};
}

Rows rows() {
    Rows out{.columns = {{Overflow::Keep}, {Overflow::Wrap}}};
    out.rows.push_back({.cells = {{{"example:glibc@2.44.3"}}, {{"the GNU C library, as the toolchains of this index link it"}}}});
    out.rows.push_back({.cells = {{{"example:jq@1.8.2"}}, {{"命令行下的 JSON 处理工具，可以过滤和改写数据"}}}, .mark = Mark::Current});
    return out;
}

}  // namespace

UTest Forms__TheSameDataSaysTheSameInBoth{"Forms.TheSameDataSaysTheSameInBoth", [] {
    for (const int width : {40, 80, 160}) {
        expect(eq(words(draw(result(), window(width))), words(draw(result(), Room{})))) << width;
        expect(eq(words(draw(message(), window(width))), words(draw(message(), Room{})))) << width;
        expect(eq(words(draw(fields(), window(width))), words(draw(fields(), Room{})))) << width;
        expect(eq(words(draw(rows(), window(width))), words(draw(rows(), Room{})))) << width;
    }
}};

UTest Forms__PlainTextIsWholeLines{"Forms.PlainTextIsWholeLines", [] {
    for (const auto& drawn : {draw(result(), Room{}), draw(message(), Room{}), draw(fields(), Room{}), draw(rows(), Room{})}) {
        expect(!drawn.contains('\033'));
        expect(!drawn.contains('\r'));
    }
    expect(eq(lines(draw(result(), Room{})).size(), std::size_t{2}));
    expect(eq(lines(draw(rows(), Room{})).size(), std::size_t{2}));
    expect(eq(draw(message(), Room{}), std::string(
R"(✗  没有找到 example:ninja@9.9
   来源      默认索引
   可选版本  1.12.1, 1.11.0
   没有做任何改动

▸  tool search ninja   查找名称相近的软件包
)")));
}};

UTest Forms__NoRowIsWiderThanTheWindow{"Forms.NoRowIsWiderThanTheWindow", [] {
    for (const int width : {24, 40, 80, 160})
        for (const auto& drawn : {draw(result(), window(width)), draw(message(), window(width)), draw(fields(), window(width)), draw(rows(), window(width))})
            for (const auto& row : lines(drawn))
                expect(prose::columns(row) <= width || row.ends_with("tool search ninja") || row.ends_with("https://ninja-build.org/")) << width << ": " << row;
}};

// A row may break before a command that stands against Chinese text, never inside it.
UTest Forms__ARowBreaksBeforeACommandNotInsideIt{"Forms.ARowBreaksBeforeACommandNotInsideIt", [] {
    const auto text = prose::read("请先运行`tool update --all`再试一次");
    for (int width = 22; width <= 34; ++width) {
        const auto wrapped = prose::wrap(text, width, width);
        for (const auto& row : wrapped) expect(le(prose::columns(row), width)) << width << ": " << prose::plain(row);
        expect(std::ranges::any_of(wrapped, [](const auto& r) { return prose::plain(r).contains("`tool update --all`"); })) << width;
    }
}};

UTest Forms__ANameBesideChineseTextIsStillAName{"Forms.ANameBesideChineseTextIsStillAName", [] {
    const auto text = prose::read("请安装example:gcc@16.1.0。");
    const auto name = std::ranges::find(text, std::string("gcc"), &prose::Span::text);
    expect(fatal(name != text.end()));
    expect(name->strong && name->keep);
    expect(eq(prose::plain(text), std::string("请安装example:gcc@16.1.0。")));
}};

UTest Forms__AReportsLineGoesOnUnderItsLastColumn{"Forms.AReportsLineGoesOnUnderItsLastColumn", [] {
    const auto drawn = draw_lines(Mark::Warn, "index   older than a week, which `tool update` changes when the network allows it", window(40));
    const auto at = lines(drawn);
    expect(fatal(ge(at.size(), std::size_t{2})));
    for (std::size_t i = 1; i < at.size(); ++i) expect(at[i].starts_with("            ") && at[i][12] != ' ') << drawn;
}};

UTest Forms__WordsAreFilledIntoAPattern{"Forms.WordsAreFilledIntoAPattern", [] {
    expect(eq(prose::fill("{} of {}", {"3", "5"}), std::string("3 of 5")));
    expect(eq(prose::fill("还剩 {}", {"6 s"}), std::string("还剩 6 s")));
    expect(eq(prose::fill("done", {"3"}), std::string("done")));
    expect(eq(prose::fill("{} and {}", {"one"}), std::string("one and {}")));
}};

// The library has no words of its own: what a folded list leaves out is a number until the caller says more.
UTest Forms__TheLibraryHasNoWordsOfItsOwn{"Forms.TheLibraryHasNoWordsOfItsOwn", [] {
    std::vector<Text> all(30, Text{{"1.0.0"}});
    const auto drawn = draw(Fields{.groups = {{{.label = "v", .list = all, .folded = true}}}}, window(40));
    expect(drawn.contains("… +")) << drawn;
    const progress::Work work{.items = {{.name = "a", .state = progress::Work::State::Busy}, {.name = "b", .state = progress::Work::State::Failed}},
                              .seconds = 1.0};
    const auto region = progress::draw(work, window(80), {}, 40);
    for (const std::string_view word : {"installing", "failed", "installed", "connecting", "left"}) expect(!region.contains(word)) << region;
}};

UTest Forms__AProgressInChineseFitsTheWindow{"Forms.AProgressInChineseFitsTheWindow", [] {
    progress::Work work{.seconds = 4.0, .words = {.count = "{}/{} 个", .done = "已安装 {}/{}", .left = "还剩 {}", .busy = "正在安装",
                                                    .failed = "失败", .connecting = "正在连接", .connecting_to = "正在连接 {}"}};
    using State = progress::Work::State;
    work.items = {{.name = "示例:工具@1.0", .state = State::Busy, .total = 4e6, .have = 4e6},
                  {.name = "example:two@2.0", .state = State::Fetching, .total = 8e6, .doing = "example.org"},
                  {.name = "example:three@3.0", .state = State::Failed, .total = 8e6}};
    for (const int width : {40, 80, 160}) {
        const auto drawn = progress::draw(work, window(width), {}, 40);
        for (const auto& row : lines(drawn)) expect(le(prose::columns(row), width)) << width << ": " << row;
    }
    const auto wide = progress::draw(work, window(160), {}, 40);
    for (const std::string_view word : {"正在安装", "失败", "正在连接 example.org", "还剩"}) expect(wide.contains(word)) << wide;
}};
