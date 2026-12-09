#!/usr/bin/env bash
set -euo pipefail
fatpak_root=$(cd -- "$(dirname -- "$0")/.." && pwd)
python3 "$fatpak_root/scripts/module_build.py" --headers
test_binary=$(mktemp /tmp/fatpak-terminal-test.XXXXXX)
trap 'rm -f "$test_binary"' EXIT
"${CC:-cc}" -std=c99 -Wall -Wextra -Werror "$fatpak_root/tests/test_command.c" -o "$test_binary"
"$test_binary"
"${CC:-cc}" -std=c99 -O1 -ffunction-sections -fdata-sections \
  "$fatpak_root/tests/test_terminal.c" "$fatpak_root/modules/lib/field_edit.c" "$fatpak_root/modules/lib/text.c" "$fatpak_root/modules/lib/digits.c" -Wl,--gc-sections -o "$test_binary"
"$test_binary"
