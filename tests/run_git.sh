#!/usr/bin/env bash
set -euo pipefail
fatpak_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
python3 "$fatpak_root/scripts/module_build.py" --headers
test_binary=$(mktemp /tmp/fatpak-git-test.XXXXXX)
trap 'rm -f "$test_binary"' EXIT
"${CC:-cc}" -std=c99 -DHOST_TEST -O1 -Wall -Wextra -Wno-unused-function -Wno-unused-parameter \
  "$fatpak_root/tests/test_git.c" -o "$test_binary"
# Desktop Git without the user's or the system's settings.
GIT_CONFIG_NOSYSTEM=1 GIT_CONFIG_GLOBAL=/dev/null "$test_binary"
