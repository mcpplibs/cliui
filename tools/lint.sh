#!/usr/bin/env bash
# What the source keeps to. It looks at src/, and at its own samples first.
#
#   write    a stream written outside screen: drawing is pure
#   escape   a terminal sequence outside theme, screen and dots
#   icon     a symbol of the glyph table spelled out outside glyph
#   system   a preprocessor line: one source for every system
#   import   a dependency on the programs this library was taken from
set -euo pipefail

found() {
  local at=$1
  rule() { # <name> <allowed files> <expression>
    { grep -rnE "$3" "$at" || true; } | { grep -vE "^$at/($2):|^[^:]+:[0-9]+:[[:space:]]*//" || true; } | sed "s/^/$1: /"
  }
  rule write 'screen\.cppm' 'std::(print|println|fputs|fwrite|fputc|puts|fprintf|printf)\(|std::(cout|cerr|clog)\b'
  rule escape 'theme\.cppm|screen\.cppm|dots\.cppm' '"[^"]*(\\033|\\x1b|\\e)[][]'
  rule icon 'glyph\.cppm' '"[^"]*(✓|✗|⚠|▸|▾|◆|⊕|○|›|⠢|⠕|⠼|⠶|⠿)'
  rule system '-' '^[[:space:]]*#[[:space:]]*(if|ifdef|ifndef|include|define)\b'
  rule import '-' '^[[:space:]]*(export )?import (luban|xlings|ftxui)\b'
}

samples() {
  local dir n=0; dir=$(mktemp -d)
  expect() { # <0|1> <line of code>
    printf '%s\n' "$2" > "$dir/sample.cppm"
    local judged=0; [ -z "$(found "$dir")" ] || judged=1
    [ "$judged" = "$1" ] || { echo "the sample '$2' is judged $judged"; n=$((n + 1)); }
  }
  expect 1 'std::cout << name;'
  expect 1 'out = "\x1b[1mhere";'
  expect 1 'out = "✓ here";'
  expect 1 '#ifdef _WIN32'
  expect 1 'import xlings.ui;'
  expect 0 '// std::cout << "a comment"'
  expect 0 'out += glyph::done;'
  rm "$dir/sample.cppm"; rmdir "$dir"
  return $((n > 0))
}

samples
cd "$(dirname "${BASH_SOURCE[0]}")/.."
bad=$(found src)
[ -z "$bad" ] || { printf '%s\n' "$bad"; exit 1; }
echo "lint: ok"
