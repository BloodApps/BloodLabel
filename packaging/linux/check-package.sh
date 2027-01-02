#!/usr/bin/env bash
# check-package.sh PACKAGE_OR_FOLDER fails when a package holds a file it should not, or personal
# data, keys or sample data. It names the file and the kind of problem, never what it found.
set -euo pipefail
[ $# -eq 1 ] || { echo "Usage: check-package.sh PACKAGE_OR_FOLDER" >&2; exit 2; }
if [ -d "$1" ]; then
  tree=$1
else
  [ -f "$1" ] || { echo "No package at $1" >&2; exit 2; }
  tree=$(mktemp -d)
  trap 'rm -rf "$tree"' EXIT
  zstd -q -d -c "$1" | tar -xf - -C "$tree"
fi
cd "$tree"

problems=0
problem() { echo "check-package: $1: $2" >&2; problems=$((problems + 1)); }

# Only the files and folders of the app belong in a package, so sample data has no place to hide.
while IFS= read -r path; do
  case "${path#./}" in
    . | usr | usr/bin | usr/lib | usr/lib/bloodlabel | usr/lib/bloodlabel/fonts | usr/lib/bloodlabel/licenses) ;;
    usr/share | usr/share/applications | usr/share/licenses | usr/share/icons) ;;
    usr/share/icons/hicolor | usr/share/icons/hicolor/scalable | usr/share/icons/hicolor/scalable/apps) ;;
    *) problem "${path#./}" "a folder that the app does not have" ;;
  esac
done < <(find . -type d | LC_ALL=C sort)
while IFS= read -r path; do
  path=${path#./}
  if [ -L "$path" ]; then
    case "$path $(readlink "$path")" in
      "usr/bin/bloodlabel ../lib/bloodlabel/bloodlabel") ;;
      "usr/share/licenses/bloodlabel ../../lib/bloodlabel/licenses") ;;
      *) problem "$path" "a link that the app does not have" ;;
    esac
  else
    case "$path" in
      .PKGINFO | .MTREE) ;;
      usr/lib/bloodlabel/bloodlabel | usr/lib/bloodlabel/version) ;;
      usr/share/applications/bloodlabel.desktop | usr/share/icons/hicolor/scalable/apps/bloodlabel.svg) ;;
      # The notices that notices.sh writes.
      "usr/lib/bloodlabel/licenses/BloodLabel.txt" | "usr/lib/bloodlabel/licenses/Blood.txt") ;;
      "usr/lib/bloodlabel/licenses/AWS-LC.txt") ;;
      "usr/lib/bloodlabel/licenses/Blood ui.txt" | "usr/lib/bloodlabel/licenses/BloodTheme.txt") ;;
      "usr/lib/bloodlabel/licenses/Fonts.txt" | "usr/lib/bloodlabel/licenses/Wayland protocols.txt") ;;
      "usr/lib/bloodlabel/licenses/minimp3.txt" | "usr/lib/bloodlabel/licenses/wgpu-native.txt") ;;
      *)
        if [[ "$path" =~ ^usr/lib/bloodlabel/fonts/[A-Za-z0-9-]+\.(ttf|otf)$ ]]; then
          # The first bytes of a font, so that no other file hides behind such a name.
          case "$(head -c 4 "$path" | od -An -tx1 | tr -d ' \n')" in
            00010000 | 4f54544f | 74727565 | 74746366) ;;
            *) problem "$path" "a file that is not a font" ;;
          esac
        elif ! [[ "$path" =~ ^usr/lib/bloodlabel/fonts/[A-Za-z0-9-]+-OFL\.txt$ ]]; then
          problem "$path" "a file that the app does not have"
        elif ! grep -qi 'SIL OPEN FONT LICENSE' "$path"; then
          problem "$path" "a file that is not the licence of a font"
        fi
        ;;
    esac
  fi
done < <(find . ! -type d | LC_ALL=C sort)

# A run path in the program would make it prefer libraries from there to those of the system.
program=usr/lib/bloodlabel/bloodlabel
if [ -f "$program" ] && [ "$(head -c 4 "$program" | od -An -tx1 | tr -d ' \n')" = 7f454c46 ]; then
  command -v readelf >/dev/null || { echo "readelf is missing (package binutils)" >&2; exit 2; }
  dynamic=$(LC_ALL=C readelf -d "$program")
  if grep -qE '\((RPATH|RUNPATH)\)' <<<"$dynamic"; then
    problem "$program" "a search path for libraries"
  fi
fi

# search KIND PATTERN: the files that match, without showing the match. Also in the program.
search() {
  local kind=$1 pattern=$2 file
  # -z reads a file in one piece, so a pattern can go over the end of a line.
  while IFS= read -r file; do problem "${file#./}" "$kind"; done < <(LC_ALL=C grep -rlazE -e "$pattern" . || true)
}
# The releases of wgpu-native and AWS-LC were built in the home folders of their build machines, and
# their file names stay in the program. Only exactly these folders are no home of anybody here.
upstream='^(/root/\.cargo/registry|/home/runner/work/awslc/awslc)(/|$)'
while IFS= read -r file; do
  # Counted to the end: grep -q would stop early, and pipefail then hides what it found.
  found=$(LC_ALL=C grep -aoE '/(home|Users|root)/[A-Za-z0-9._-]+(/[A-Za-z0-9._+-]*)*' "$file" |
    grep -cvE "$upstream" || true)
  [ "$found" = 0 ] || problem "${file#./}" "a path from a home folder"
done < <(find . -type f)
search "a private key" '-----BEGIN [A-Z ]*PRIVATE KEY-----([[:space:]]|\\[rn])*[A-Za-z0-9+/]{40}'
search "a key or token" '(sk-ant-[A-Za-z0-9_-]{20}|sk-proj-[A-Za-z0-9_-]{20}|ghp_[A-Za-z0-9]{36}|github_pat_[A-Za-z0-9_]{40}|AIza[0-9A-Za-z_-]{35}|GOCSPX-[0-9A-Za-z_-]{20}|AKIA[0-9A-Z]{16})'
search "a Google token" '(ya29\.[A-Za-z0-9_-]{30}|1//0[A-Za-z0-9_-]{30})'
search "a sign-in token" 'eyJ[A-Za-z0-9_-]{20,}\.eyJ[A-Za-z0-9_-]{20,}\.[A-Za-z0-9_-]{10}'
search "a Google client id" '[0-9]{6,}-[a-z0-9]{20,}\.apps\.googleusercontent\.com'
# Authors in licence texts give their addresses, so those folders are not searched for addresses.
# One author of the code that AWS-LC comes from also names himself inside the program.
mail='[A-Za-z0-9._%+-]{2,}@[A-Za-z0-9-]+(\.[A-Za-z0-9-]+)*\.(com|org|net|de|ch|at|li|eu|fr|it|nl|uk|us|io|me|co|info|biz|email|app|dev|ai|xyz|gmbh)([^A-Za-z]|$)'
while IFS= read -r file; do
  found=$(LC_ALL=C grep -aoE "$mail" "$file" | LC_ALL=C grep -acvE '^appro@openssl\.org([^A-Za-z]|$)' || true)
  [ "$found" = 0 ] || problem "${file#./}" "a mail address"
done < <(LC_ALL=C grep -rlaE --exclude-dir=licenses --exclude-dir=fonts -e "$mail" . || true)

# What belongs to the computer that built it: its name, and the owner's own private words.
host=$(uname -n)
words="${XDG_CONFIG_HOME:-$HOME/.config}/bloodapps/private-words.txt"
while IFS= read -r word; do
  [ "${#word}" -ge 4 ] || continue
  while IFS= read -r file; do problem "${file#./}" "a private word or the name of this computer"; done < <(
    LC_ALL=C grep -rlaiF --exclude-dir=licenses --exclude-dir=fonts -e "$word" . || true)
done < <(
  # A short name would be found by chance in any program.
  case "$host" in
    localhost* | "") ;;
    *) if [ "${#host}" -ge 6 ]; then echo "$host"; else echo "check-package: the name of this computer is too short to search for" >&2; fi ;;
  esac
  [ ! -f "$words" ] || grep -v '^[[:space:]]*\(#\|$\)' "$words" || true
)

[ "$problems" -eq 0 ] || { echo "check-package: $problems problem(s)" >&2; exit 1; }
echo "check-package: nothing private in the package"
