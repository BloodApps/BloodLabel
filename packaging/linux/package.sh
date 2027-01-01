#!/usr/bin/env bash
# Builds BloodLabel and packs it for Arch Linux and CachyOS into build/dist/. One command:
#   ./packaging/linux/package.sh             build the package
#   ./packaging/linux/package.sh --install   build it and install it with pacman
# The package holds only the installed files: no paths, names or package list of this computer.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
install=
case "${1-}" in
  "") ;;
  --install) install=1 ;;
  *) echo "Usage: package.sh [--install]" >&2; exit 2 ;;
esac
[ "$(uname -sm)" = "Linux x86_64" ] || { echo "The package is for Linux on x86-64." >&2; exit 1; }
for tool in bsdtar zstd; do
  command -v "$tool" >/dev/null || { echo "$tool is missing (Arch: libarchive and zstd, Ubuntu: libarchive-tools and zstd)" >&2; exit 1; }
done

version=0.1.0
cd "$root"
blood=$(./setup.sh)
export PATH="$blood:$PATH" BLOOD_CC="$root/build/cc/clang"
mkdir -p build/bin
blood build app.main -o build/bin/app

rm -rf build/package
"$here/stage.sh" build/bin/app build/package
mkdir -p build/dist
name="bloodlabel-$version-1-x86_64.pkg.tar.zst"
"$here/pack.sh" build/package "$version-1" "build/dist/$name"
"$here/check-package.sh" "build/dist/$name"
echo "Built build/dist/$name"

if [ -n "$install" ]; then
  sudo pacman -U "build/dist/$name"
else
  echo "Install it with: sudo pacman -U build/dist/$name"
fi
