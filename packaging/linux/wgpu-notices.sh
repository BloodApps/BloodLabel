#!/usr/bin/env bash
# Writes packaging/linux/wgpu-native-notices.txt: the licence notices of wgpu-native and of the Rust
# libraries inside it. The program links wgpu-native statically, so its notices ship with it.
# Run this after raising `wgpu` in ui.sh; test.sh fails until you do. It needs git and cargo.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
version=$(sed -n 's/^wgpu=//p' "$here/../../ui.sh")
[ -n "$version" ] || { echo "No wgpu version in ui.sh" >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cargo_home=${CARGO_HOME:-$HOME/.cargo}

git -c advice.detachedHead=false clone -q --depth 1 --branch "v$version" https://github.com/gfx-rs/wgpu-native "$tmp/wgpu"

# "name version" of every library that is linked in on Linux x64. Macros only run while building.
(cd "$tmp/wgpu" && cargo tree --locked --target x86_64-unknown-linux-gnu -e normal,no-proc-macro --prefix none --format '{p}') |
  sed -n 's/^\([^ ]*\) v\([^ ]*\).*/\1 \2/p' | grep -v '^wgpu-native ' | LC_ALL=C sort -u >"$tmp/crates"

# The Rust standard library is linked in, too, with the libraries it is built from. Their names are
# in the binary of the release that ui.sh downloads.
library="$here/../../build/wgpu-$version/lib/libwgpu_native.a"
[ -f "$library" ] || { echo "Run ./setup.sh first: $library is missing" >&2; exit 1; }
strings "$library" | grep -o '/rust/deps/[a-z0-9_-]*-[0-9]*\.[0-9]*\.[0-9]*' |
  sed 's|.*/||; s/-\([0-9]*\.[0-9]*\.[0-9]*\)$/ \1/' | LC_ALL=C sort -u >"$tmp/std"

# Download what is not here yet.
mkdir -p "$tmp/std-crates/src"
: >"$tmp/std-crates/src/lib.rs"
{
  printf '[package]\nname = "std-crates"\nversion = "0.0.0"\nedition = "2021"\n\n[workspace]\n\n[dependencies]\n'
  while read -r name v; do printf '%s_std = { package = "%s", version = "=%s" }\n' "${name//-/_}" "$name" "$v"; done <"$tmp/std"
} >"$tmp/std-crates/Cargo.toml"
(cd "$tmp/std-crates" && cargo fetch -q)
(cd "$tmp/wgpu" && cargo fetch -q --locked --target x86_64-unknown-linux-gnu)

crate_dir() {
  local dir
  for dir in "$cargo_home"/registry/src/*/"$1-$2"; do [ -d "$dir" ] && { echo "$dir"; return; }; done
  echo "The library $1 $2 is not in $cargo_home" >&2
  return 1
}
# The licence files that apply. Where there is a choice, MIT.
licence_files() {
  local files=() f
  for f in "$1"/LICEN[CS]E*MIT*; do [ -f "$f" ] && files+=("$f"); done
  if [ ${#files[@]} -eq 0 ]; then
    for f in "$1"/LICEN[CS]E* "$1"/COPYING* "$1"/NOTICE*; do [ -f "$f" ] && files+=("$f"); done
  fi
  # unicode-ident needs the Unicode licence on top of its choice.
  for f in "$1"/LICEN[CS]E*UNICODE*; do
    if [ -f "$f" ]; then case " ${files[*]-} " in *" $f "*) ;; *) files+=("$f") ;; esac; fi
  done
  [ ${#files[@]} -eq 0 ] || printf '%s\n' "${files[@]}"
}

notices() {
  local name v dir files f
  while read -r name v; do
    dir=$(crate_dir "$name" "$v")
    printf '\n------------------------------------------------------------------------\n'
    printf '%s %s\nLicence: %s\n' "$name" "$v" "$(sed -n 's/^license *= *"\(.*\)"/\1/p' "$dir/Cargo.toml" | head -1)"
    files=$(licence_files "$dir")
    if [ -z "$files" ]; then
      # Some published libraries carry no licence file; the standard texts are at the end.
      printf 'Authors: %s\n' "$(sed -n '/^authors *= *\[/,/\]/p' "$dir/Cargo.toml" | tr -d '\n' | sed 's/^authors *= *\[//; s/\].*//; s/"//g; s/ <[^>]*>//g; s/^ *//; s/,$//')"
    else
      while IFS= read -r f; do printf '\n'; tr -d '\r' <"$f"; done <<<"$files"
    fi
  done
}

out="$here/wgpu-native-notices.txt"
{
  printf 'wgpu-native %s\n' "$version"
  printf 'https://github.com/gfx-rs/wgpu-native\n'
  printf 'BloodLabel draws with it. Licence: MIT OR Apache-2.0, used under MIT.\n\n'
  tr -d '\r' <"$tmp/wgpu/LICENSE.MIT"
  printf '\n========================================================================\n'
  printf 'Rust libraries inside wgpu-native\n'
  notices <"$tmp/crates"
  printf '\n========================================================================\n'
  printf 'Rust standard library, used under MIT\n'
  printf 'Copyright (c) The Rust Project Contributors\n'
  printf 'https://github.com/rust-lang/rust\n'
  printf '\nLibraries inside it:\n'
  notices <"$tmp/std"
  printf '\n========================================================================\n'
  printf 'Standard text of the MIT licence, for the libraries above without a licence file\n\n'
  sed -n '/^Permission is hereby granted/,$p' "$tmp/wgpu/LICENSE.MIT" | tr -d '\r'
  printf '\nStandard text of the Apache License 2.0, for the libraries above that need it\n\n'
  tr -d '\r' <"$tmp/wgpu/LICENSE.APACHE"
} | sed 's/[[:space:]]*$//' >"$out"
echo "Wrote $out ($(grep -c '^Licence: ' "$out") libraries)"
