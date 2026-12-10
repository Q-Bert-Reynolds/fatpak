#!/usr/bin/env bash
set -euo pipefail
fatpak_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
test_binary=$(mktemp /tmp/fatpak-git-inflate.XXXXXX)
trap 'rm -f "$test_binary"' EXIT
"${CC:-cc}" -std=c99 -D_DEFAULT_SOURCE -O1 -Wall -Wextra -Wno-unused-parameter \
  "$fatpak_root/tests/test_git_inflate.c" "$fatpak_root/modules/git/git_inflate.c" "$fatpak_root/modules/git/git_core.c" -o "$test_binary"
cd "$fatpak_root" # the samples are this project's files
GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null "$test_binary"
