// What a command-line program shows a person or an agent (docs/output.md). Each layer is a module of its
// own and can be imported alone; this one exports them all. The reader of theme files is the package's
// feature `theme-json`, module `mcpplibs.cliui.theme.json`.
export module mcpplibs.cliui;

export import mcpplibs.cliui.glyph;
export import mcpplibs.cliui.dots;
export import mcpplibs.cliui.prose;
export import mcpplibs.cliui.theme;
export import mcpplibs.cliui.mode;
export import mcpplibs.cliui.keys;
export import mcpplibs.cliui.screen;
export import mcpplibs.cliui.block;
export import mcpplibs.cliui.choice;
export import mcpplibs.cliui.help;
export import mcpplibs.cliui.progress;
