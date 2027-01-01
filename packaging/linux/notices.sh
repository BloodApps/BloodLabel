#!/usr/bin/env bash
# notices.sh DIR writes the licence notices of everything the program is built from into DIR, one
# file per part. The app lists them by file name. Needs build/ from setup.sh.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
out=${1:?Usage: notices.sh DIR}
version=$(sed -n 's/^ *toolchain: *"\([^"]*\)".*/\1/p' "$root/workspace.blood")
blood="$root/build/$version"
deps="$root/build/deps"
mkdir -p "$out"

# join FILE NAME SOURCE...: the sources into one file, each under its name.
join() {
  local to="$out/$1" name="$2" f
  shift 2
  printf '%s\n' "$name" >"$to"
  for f in "$@"; do
    [ -f "$f" ] || { echo "A licence file is missing: $f" >&2; exit 1; }
    printf '\n------------------------------------------------------------------------\n%s\n\n' "$(basename "$f")" >>"$to"
    tr -d '\r' <"$f" >>"$to"
  done
}

join "BloodLabel.txt" "BloodLabel" "$root/LICENSE"
join "Blood.txt" "The Blood language: its runtime and libraries are part of the program. https://github.com/anomalyco/blood" \
  "$blood/LICENSE" "$blood/THIRD-PARTY-NOTICES.md" "$blood/UNICODE-LICENSE.txt"
join "Blood ui.txt" "The window library of Blood (ui, abi, color, gpu, motion), with our patch." "$deps/LICENSE"
join "BloodTheme.txt" "BloodTheme (themes and controls). https://github.com/BloodApps/BloodTheme" \
  "$deps/theme/LICENSE" "$deps"/controls/*LICENSE*
join "Fonts.txt" "The fonts, each under the SIL Open Font License." "$root"/app/fonts/*-OFL.txt

# The Wayland protocols are compiled in. Their notice is the comment at the top of each file.
{
  printf 'Wayland protocols, compiled into the window library.\n'
  for f in "$deps"/ui/linux/protocols/*-protocol.c "$deps"/ui/linux/third_party/*-protocol.c; do
    printf '\n------------------------------------------------------------------------\n%s\n\n' "$(basename "$f")"
    awk '/^[[:space:]]*\/\*/ { block = ""; in_block = 1 }
      in_block { block = block $0 "\n" }
      in_block && /\*\// { in_block = 0; if (block ~ /Copyright/) { printf "%s", block; found = 1; exit } }
      END { if (!found) exit 1 }' "$f" || { echo "No copyright notice in $f" >&2; exit 1; }
  done
} >"$out/Wayland protocols.txt"

{
  printf 'minimp3, which plays MP3 files.\n\n'
  sed -n '/^\/\*/,/\*\//p' "$root/player/minimp3/minimp3.h" | sed -n '1,/\*\//p'
} >"$out/minimp3.txt"

cp "$here/wgpu-native-notices.txt" "$out/wgpu-native.txt"
