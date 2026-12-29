#!/usr/bin/env bash
# Installs the tools a CI job names at the versions of xlings.toml, through xlings, on Linux, macOS and
# Windows. A download that fails is tried again: a mirror answers late after a release.
set -euo pipefail
windows=; case "$(uname -s)" in MINGW*|MSYS*|CYGWIN*) windows=1 ;; esac
if [ -n "$windows" ]; then
  for attempt in 1 2 3 4 5; do
    if powershell -NoProfile -Command 'irm https://raw.githubusercontent.com/openxlings/xlings/main/tools/other/quick_install.ps1 | iex'; then break; fi
    [ "$attempt" != 5 ] || { echo "::error::xlings could not be installed"; exit 1; }
    sleep 30
  done
  home=$(cygpath "$USERPROFILE")
else
  curl -fsSL --retry 5 https://raw.githubusercontent.com/openxlings/xlings/main/tools/other/quick_install.sh | bash
  home=$HOME
fi

# For this script, and for the steps after it.
bin="$home/.xlings/subos/current/bin"
export PATH="$bin:$PATH"
if [ -n "$windows" ]; then cygpath -w "$bin"; else echo "$bin"; fi >> "$GITHUB_PATH"

version_of() { sed -n "s/^$1 *= *\"\\([^\"]*\\)\".*/\\1/p" xlings.toml; }
for tool in "$@"; do
  version=$(version_of "$tool")
  for attempt in 1 2 3 4 5; do
    # In the home, and here. In this order: the other way round the second fails.
    if xlings install -y -g "$tool${version:+@$version}" && xlings install -y "$tool${version:+@$version}"; then break; fi
    [ "$attempt" != 5 ] || { echo "::error::$tool $version could not be installed"; exit 1; }
    sleep 30
  done
  "$tool" --version
done
