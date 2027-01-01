#!/usr/bin/env bash
# pack.sh ROOT VERSION FILE packs the tree under ROOT as a pacman package. `makepkg` is not used,
# because it writes the folders and the list of installed packages of the building computer into
# every package.
set -euo pipefail
[ $# -eq 3 ] || { echo "Usage: pack.sh ROOT VERSION FILE" >&2; exit 2; }
root=$1 version=$2
file=$(cd "$(dirname "$3")" && pwd)/$(basename "$3")
commit_time=$(git -C "$(dirname "$0")" log -1 --format=%ct 2>/dev/null || date +%s)

cd "$root"
{
  cat <<INFO
pkgname = bloodlabel
pkgbase = bloodlabel
pkgver = $version
pkgdesc = Create bands and artists and make songs with your own Suno account
url = https://github.com/BloodApps/BloodLabel
builddate = $commit_time
packager = BloodApps
size = $(find . -type f ! -name .PKGINFO ! -name .MTREE -exec cat {} + | wc -c)
arch = x86_64
license = MIT
INFO
  # The libraries the program is linked with, and those it loads while it runs.
  for d in glibc gcc-libs wayland libxkbcommon libxcb xcb-imdkit harfbuzz fontconfig freetype2 fribidi \
    vulkan-icd-loader vulkan-driver libpulse ca-certificates libsecret xdg-utils dbus libvorbis opusfile; do
    printf 'depend = %s\n' "$d"
  done
  printf 'optdepend = xdg-desktop-portal: the dialogs for choosing folders and files\n'
  printf 'optdepend = org.freedesktop.secrets: keeps the sign-ins, for example gnome-keyring or KWallet\n'
} >.PKGINFO

# pacman checks installed files against .MTREE. Every file belongs to root.
rm -f .MTREE
LC_ALL=C bsdtar -czf .MTREE --format=mtree --uid 0 --gid 0 --uname root --gname root \
  --options='!all,use-set,type,uid,gid,mode,time,size,sha256,link' .PKGINFO usr
LC_ALL=C bsdtar -cf - --uid 0 --gid 0 --uname root --gname root .PKGINFO .MTREE usr | zstd -q -f -19 -o "$file"
rm -f .PKGINFO .MTREE
