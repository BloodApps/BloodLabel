#!/usr/bin/env bash
# Tests of the package scripts that need no build: check-package.sh finds planted examples, and the
# notices of wgpu-native belong to the version that ui.sh pins.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# The owner's own list must not change the results.
export XDG_CONFIG_HOME="$tmp/config"
failed=0

# A package as it should be.
clean() {
  rm -rf "$tmp/tree"
  local lib="$tmp/tree/usr/lib/bloodlabel"
  mkdir -p "$lib/fonts" "$lib/licenses" "$tmp/tree/usr/bin" "$tmp/tree/usr/share/applications"
  echo program >"$lib/bloodlabel"
  echo "0a1b2c3 2026-01-02T03:04" >"$lib/version"
  # The first bytes of a TrueType font, and the licence beside it.
  printf '\0\1\0\0 glyphs' >"$lib/fonts/Some-Regular.ttf"
  echo "SIL Open Font License" >"$lib/fonts/Some-OFL.txt"
  # Licence texts name their authors with their addresses.
  echo "Copyright (c) An Author <author""@example.com>" >"$lib/licenses/Fonts.txt"
  echo "[Desktop Entry]" >"$tmp/tree/usr/share/applications/bloodlabel.desktop"
  ln -s ../lib/bloodlabel/bloodlabel "$tmp/tree/usr/bin/bloodlabel"
}

# expect pass|fail NAME: runs the check on the tree and compares.
expect() {
  local got=pass
  "$here/check-package.sh" "$tmp/tree" >"$tmp/out" 2>&1 || got=fail
  if [ "$got" != "$1" ]; then
    echo "FAIL: $2: expected $1" >&2
    cat "$tmp/out" >&2
    failed=1
  fi
}

# planted NAME TEXT: TEXT added to the program must be found, and must not be printed.
planted() {
  clean
  printf '%s\n' "$2" >>"$tmp/tree/usr/lib/bloodlabel/bloodlabel"
  expect fail "$1"
  if grep -qF -e "$2" "$tmp/out"; then echo "FAIL: $1: the check printed what it found" >&2; failed=1; fi
}

clean
expect pass "a clean package"
# Build folders of the upstream release of wgpu-native, which are no home of anybody here.
echo "/ro""ot/.cargo/registry/src/naga/src/lib.rs" >>"$tmp/tree/usr/lib/bloodlabel/bloodlabel"
expect pass "the build paths of wgpu-native"
echo "/ho""me/runner/work/awslc/awslc/.build/src/aws-lc/crypto/mem.c written by <appro""@openssl.org>" >>"$tmp/tree/usr/lib/bloodlabel/bloodlabel"
expect pass "the build paths and the author inside AWS-LC"

planted "a home folder" "/ho""me/erika/Music/BloodLabel"
planted "a home folder of macOS" "/Us""ers/erika/label"
planted "the home of root" "/ro""ot/label/settings.json"
planted "another folder of a build machine" "/ho""me/runner/work/BloodLabel/BloodLabel"
planted "a folder named like that of AWS-LC" "/ho""me/runner/work/awslc/awslc-private/key"
planted "another address of that domain" "erika""@openssl.org"
planted "a key for Claude" "sk""-ant-api03-abcdefghijklmnopqrstuvwxyz"
planted "a GitHub token" "gh""p_abcdefghijklmnopqrstuvwxyz0123456789"
planted "a Google client secret" "GOC""SPX-abcdefghijklmnopqrstuvwxyz"
planted "a Google client id" "123456789012-abcdefghijklmnopqrstuvwxyz012345.apps.google""usercontent.com"
planted "a sign-in token" "ey""JhbGciOiJIUzI1NiJ9abc.ey""JzdWIiOiIxMjM0NTY3ODkwIn0abc.dozjgNryP4J3jVmNHl0w5N"
planted "a private key" "-----BEGIN PRIVATE KEY""----- MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIB"
planted "a mail address" "erika""@mail.example.de"
planted "a mail address of another ending" "erika""@mail.example.eu"
planted "a Google access token" "ya""29.a0AfH6SMBabcdefghijklmnopqrstuvwxyz012345"
planted "a Google refresh token" "1/""/0gabcdefghijklmnopqrstuvwxyz0123456789ABCD"
# Keys are written over several lines, or with the line breaks of a JSON file.
planted "a private key over lines" "-----BEGIN PRIVATE KEY""-----"$'\n'"MIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIB"
planted "a private key in JSON" "-----BEGIN PRIVATE KEY""-----\\nMIIEvQIBADANBgkqhkiG9w0BAQEFAASCBKcwggSjAgEAAoIB"

# The program holds many build paths. A home folder among them must not be lost in the crowd.
clean
{
  echo "/ho""me/erika/first"
  for i in $(seq 20000); do echo "/ro""ot/.cargo/registry/src/part-$i.rs"; done
  echo "/ho""me/erika/last"
} >>"$tmp/tree/usr/lib/bloodlabel/bloodlabel"
expect fail "home folders among many build paths"

mkdir -p "$XDG_CONFIG_HOME/bloodapps"
printf '# names\nMusterfrau\n' >"$XDG_CONFIG_HOME/bloodapps/private-words.txt"
planted "a private word" "songs by musterfrau"
rm "$XDG_CONFIG_HOME/bloodapps/private-words.txt"

clean
echo sample >"$tmp/tree/usr/lib/bloodlabel/song.wav"
expect fail "a sample song"
clean
mkdir -p "$tmp/tree/usr/lib/bloodlabel/artists/sample"
echo "{}" >"$tmp/tree/usr/lib/bloodlabel/artists/sample/artist.json"
expect fail "a sample artist"
clean
echo "a list of songs" >"$tmp/tree/usr/lib/bloodlabel/licenses/My songs.txt"
expect fail "a list of songs among the notices"
clean
printf 'RIFF....WAVEfmt ' >"$tmp/tree/usr/lib/bloodlabel/fonts/Song.ttf"
expect fail "a song named like a font"
clean
echo "a list of songs" >"$tmp/tree/usr/lib/bloodlabel/fonts/Songs-OFL.txt"
expect fail "a list of songs named like a font licence"
clean
mkdir -p "$tmp/tree/usr/lib/bloodlabel/Erika Musterfrau"
expect fail "an empty folder with a name"
clean
ln -s /etc/hostname "$tmp/tree/usr/lib/bloodlabel/extra"
expect fail "a link that points outside"

# A run path needs a real program, so this one is compiled where there is a compiler.
if command -v cc >/dev/null && command -v readelf >/dev/null; then
  clean
  echo 'int main(void) { return 0; }' >"$tmp/main.c"
  cc "$tmp/main.c" -o "$tmp/tree/usr/lib/bloodlabel/bloodlabel"
  expect pass "a program without a run path"
  cc "$tmp/main.c" -Wl,-rpath,/usr/local/lib -o "$tmp/tree/usr/lib/bloodlabel/bloodlabel"
  expect fail "a program with a run path"
fi

version=$(sed -n 's/^wgpu=//p' "$here/../../ui.sh")
if [ "$(head -1 "$here/wgpu-native-notices.txt")" != "wgpu-native $version" ]; then
  echo "FAIL: the notices are not those of wgpu-native $version: run packaging/linux/wgpu-notices.sh" >&2
  failed=1
fi

[ "$failed" = 0 ] || exit 1
echo "Package scripts: all tests passed"
