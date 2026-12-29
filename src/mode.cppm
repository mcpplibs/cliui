// Whether a stream's reader is a person or a program (docs/output.md §1). A stream is a person's unless
// it is no terminal, the program was told otherwise, or a coding agent started it. Which options and
// variables say so is the caller's.
export module mcpplibs.cliui.mode;

import std;
import mcpplibs.os.env;
import mcpplibs.os.terminal;

export namespace mcpplibs::cliui::mode {

// The variables coding agents set in the commands they start, each from its maker's documentation.
// Not CLAUDECODE: the IDE extensions set it in their integrated terminals, where a person types.
inline constexpr std::array<std::string_view, 5> agent_variables{
    "AI_AGENT",                         // the general declaration
    "CLAUDE_CODE_CHILD_SESSION",        // Claude Code: its Bash, PowerShell and Monitor tools, its hooks
    "CODEX_SANDBOX_NETWORK_DISABLED",   // Codex: its shell tool
    "CURSOR_AGENT",                     // Cursor: its terminal tool
    "GEMINI_CLI",                       // Gemini CLI: run_shell_command
};

// Where a variable is looked up: nothing when it is not set.
using Environment = std::function<std::optional<std::string>(std::string_view name)>;

// The one this program was started with.
[[nodiscard]] std::optional<std::string> process_environment(std::string_view name);

// Whether one of `variables` is set, to something other than empty and `0`.
[[nodiscard]] bool any_set(std::span<const std::string_view> variables, const Environment& environment = process_environment);
[[nodiscard]] bool started_by_agent(const Environment& environment = process_environment);

// What an option or a configuration asks for.
enum class Form { Auto, Plain, Rich };

// What is known when a program starts.
struct Facts {
    bool in { false }, out { false }, err { false };  // terminals this program is in the foreground of
    bool by_agent { false };                          // a coding agent started it
    bool program { false };                           // it was told that a program reads
    Form form { Form::Auto };
};

struct Readers {
    bool out { false }, err { false };   // a person reads it: icons, colour, broken rows, a region
    bool ask { false };                  // a question can be answered
};

// An agent changes what is drawn, not whether a question may be asked: that stays with what was
// declared. `Rich` outranks the agent on standard output only.
[[nodiscard]] constexpr Readers readers(const Facts& facts) {
    if (facts.program) return {};
    const bool rich = facts.out && facts.form != Form::Plain && !(facts.by_agent && facts.form == Form::Auto);
    // Standard error on its own terminal while standard output is redirected still reaches a person.
    return {.out = rich, .err = facts.err && !facts.by_agent && (rich || !facts.out), .ask = facts.in};
}

// What the caller states about this run.
struct Declaration {
    bool program { false };                          // an option of the program said so
    Form form { Form::Auto };
    std::span<const std::string_view> variables {};  // the program's own, whose setting declares a program
};

// The facts of this process.
[[nodiscard]] Facts detect(const Declaration& declaration = {}, const Environment& environment = process_environment);

}  // namespace mcpplibs::cliui::mode

module :private;

namespace mcpplibs::cliui::mode {

std::optional<std::string> process_environment(std::string_view name) { return mcpplibs::os::env::get(name); }

bool any_set(std::span<const std::string_view> variables, const Environment& environment) {
    return std::ranges::any_of(variables, [&](std::string_view name) {
        const auto value = environment(name);
        return value && !value->empty() && *value != "0";
    });
}

bool started_by_agent(const Environment& environment) { return any_set(agent_variables, environment); }

Facts detect(const Declaration& declaration, const Environment& environment) {
    namespace terminal = mcpplibs::os::terminal;
    using terminal::stream;
    // A terminal whose foreground is another process group (a background job) is none to draw on or ask
    // through: redrawing and prompting change its modes, and the system stops the group for that.
    const auto drawn = [](stream s) { return terminal::foreground(s) && terminal::sequences(s); };
    return {
        .in = terminal::foreground(stream::in),
        .out = drawn(stream::out),
        .err = drawn(stream::err),
        .by_agent = started_by_agent(environment),
        .program = declaration.program || any_set(declaration.variables, environment),
        .form = declaration.form,
    };
}

}  // namespace mcpplibs::cliui::mode
