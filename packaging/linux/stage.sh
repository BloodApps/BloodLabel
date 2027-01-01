#!/usr/bin/env bash
# stage.sh PROGRAM ROOT lays out the files of an installed BloodLabel under ROOT, which must be
# new or empty. PROGRAM is the built app. Needs build/ and app/fonts from setup.sh.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
[ $# -eq 2 ] || { echo "Usage: stage.sh PROGRAM ROOT" >&2; exit 2; }
program=$1 to=$2
[ -x "$program" ] || { echo "No program at $program" >&2; exit 1; }
[ ! -e "$to" ] || [ -z "$(ls -A "$to")" ] || { echo "$to is not empty" >&2; exit 1; }

lib="$to/usr/lib/bloodlabel"
mkdir -p "$lib/fonts" "$to/usr/bin" "$to/usr/share/applications" "$to/usr/share/icons/hicolor/scalable/apps" "$to/usr/share/licenses"
install -m 755 "$program" "$lib/bloodlabel"
# The program finds its fonts, notices and version next to itself, also through this link.
ln -s ../lib/bloodlabel/bloodlabel "$to/usr/bin/bloodlabel"
install -m 644 "$root"/app/fonts/* "$lib/fonts/"
# The commit the app shows, see docs/version.md. Without git it is a development version.
if git -C "$root" rev-parse -q --verify HEAD >/dev/null 2>&1; then
  git -C "$root" log -1 --abbrev=7 --date=format-local:'%Y-%m-%dT%H:%M' --format='%h %cd' >"$lib/version"
fi
"$here/notices.sh" "$lib/licenses"
ln -s ../../lib/bloodlabel/licenses "$to/usr/share/licenses/bloodlabel"
install -m 644 "$here/bloodlabel.desktop" "$to/usr/share/applications/bloodlabel.desktop"
install -m 644 "$here/bloodlabel.svg" "$to/usr/share/icons/hicolor/scalable/apps/bloodlabel.svg"
# The same rights on every computer, whatever its umask is.
find "$to" -type d -exec chmod 755 {} +
find "$lib/licenses" "$lib/fonts" -type f -exec chmod 644 {} +
[ ! -f "$lib/version" ] || chmod 644 "$lib/version"
