#!/usr/bin/env bash
set -euo pipefail
fatpak_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
test_binary=$(mktemp /tmp/fatpak-git-core.XXXXXX)
trap 'rm -f "$test_binary"' EXIT
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -O1 -Wall -Wextra -Wno-unused-parameter \
  "$fatpak_root/tests/test_git_core.c" "$fatpak_root/modules/git/git_core.c" -o "$test_binary"
# Desktop Git without the user's or the system's settings (signing, identity, hooks).
GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null "$test_binary"
