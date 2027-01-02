#!/usr/bin/env bash
# Puts Blood's window library `ui` into build/deps, with our patch for text, input methods and
# dropped files on Linux, BloodTheme's `theme`, `controls` and `signin` beside it, and on Linux also
# wgpu-native, which `ui` draws with. setup.sh calls this.
set -euo pipefail
cd "$(dirname "$0")"

# The commit of the Blood release in workspace.blood. Change both together.
commit=c28f09053cb2fdabfd3bd6ee6aa8222ad3614309
# The commit of BloodTheme that `theme`, `controls` and `signin` come from. Git checks what it downloads
# against the id.
theme_commit=5c7850561a1177200d9401706c7375525a8ddf3f
wgpu=29.0.1.1
wgpu_sha256=95a4d90c071005a98d03eab348beaa6b07e16eb00d1dcdb9f8348f75eb97ec5a

hash() { if command -v sha256sum >/dev/null; then sha256sum "$@"; else shasum -a 256 "$@"; fi; }
want="$commit $theme_commit $(cat ui.sh ui-patch/ui.patch $(find ui-patch/files -type f | LC_ALL=C sort) | hash)"
if [ "$(cat build/deps/.installed 2>/dev/null)" != "$want" ]; then
  echo "Installing the Blood package ui" >&2
  rm -rf build/deps build/ui-src
  git init -q build/ui-src
  (
    cd build/ui-src
    git config core.autocrlf false
    git config core.longpaths true
    # Through stdin, because Git Bash would turn arguments like /pkg/ui/ into Windows paths.
    git sparse-checkout set --no-cone --stdin <<'END'
/LICENSE
/pkg/abi/
/pkg/color/
/pkg/gpu/
/pkg/motion/
/pkg/ui/
!/pkg/ui/android/
!/pkg/ui/app/
!/pkg/ui/desktop/
!/pkg/ui/examples/
!/pkg/ui/terminal/
!/pkg/ui/web/
!*_tests.blood
END
    # Git checks the content against the commit id. Give up when the download stands still, also in checkout.
    git config http.lowSpeedLimit 1000
    git config http.lowSpeedTime 60
    git fetch -q --depth 1 --filter=blob:none https://github.com/anomalyco/blood "$commit"
    git -c advice.detachedHead=false checkout -q "$commit"
    git apply --directory=pkg/ui ../../ui-patch/ui.patch || { echo "ui-patch/ui.patch does not fit this version of ui" >&2; exit 1; }
  )
  cp -R ui-patch/files/. build/ui-src/pkg/ui/
  mv build/ui-src/LICENSE build/ui-src/pkg/
  mv build/ui-src/pkg build/deps
  rm -rf build/ui-src
  git init -q build/theme-src
  (
    cd build/theme-src
    git config core.autocrlf false
    git sparse-checkout set --no-cone --stdin <<'END'
/LICENSE
/theme/
/controls/
/signin/
!*_tests.blood
END
    git config http.lowSpeedLimit 1000
    git config http.lowSpeedTime 60
    git fetch -q --depth 1 --filter=blob:none https://github.com/BloodApps/BloodTheme.git "$theme_commit"
    git -c advice.detachedHead=false checkout -q "$theme_commit"
  )
  mv build/theme-src/theme build/theme-src/controls build/theme-src/signin build/deps/
  mv build/theme-src/LICENSE build/deps/theme/
  rm -rf build/theme-src
  # `controls` asks for `ui` and `motion` of Blood itself. Here they are the ones beside it, `ui`
  # with our patch.
  sed -e 's/, source: \.Blood, allow_ffi: true, allow_callbacks: \[[^]]*\]/, allow_ffi: true/' -e 's/, source: \.Blood }/ }/' build/deps/controls/package.blood > build/controls.package
  mv build/controls.package build/deps/controls/package.blood
  echo "$want" > build/deps/.installed
fi
# The app loads its fonts from app/fonts and ships them with their licences. They are the ones of
# the pinned theme, so they are copied here and not committed: raising theme_commit is one line.
rm -rf app/fonts
cp -R build/deps/theme/fonts app/fonts
# Set BLOOD_NO_WINDOW to get only the Blood package, without what the window needs to build.
[ "$(uname -s)" = Linux ] && [ -z "${BLOOD_NO_WINDOW:-}" ] || exit 0

packages="libwayland-dev libxcb1-dev libxcb-randr0-dev libxcb-imdkit-dev libxkbcommon-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev libfribidi-dev"
missing() { ! pkg-config --exists wayland-client xcb xcb-randr xkbcommon freetype2 harfbuzz fontconfig fribidi 2>/dev/null; }
if missing || { [ "${CI:-}" = true ] && ! pkg-config --exists xcb-imdkit; }; then
  # GitHub sets CI. Nobody else gets packages installed without asking.
  if [ "${CI:-}" = true ]; then
    # The mirror is sometimes very slow. A new connection helps, and apt continues where it stopped.
    apt() { sudo timeout 180 apt-get -q "$@" >&2; }
    apt update || apt update
    ci="$packages clang-19 lld-19 unzip pkg-config xvfb weston xdotool xclip mesa-vulkan-drivers fonts-inter fonts-noto-core fonts-wqy-microhei fonts-noto-color-emoji"
    for _ in 1 2 3; do apt install -y --no-install-recommends --download-only $ci && break; done
    apt install -y --no-install-recommends $ci
  else
    echo "The window needs development packages:
  Ubuntu, Debian: sudo apt install $packages clang-19 lld-19 unzip pkg-config
  Arch, CachyOS:  sudo pacman -S --needed clang lld wayland libxcb xcb-imdkit libxkbcommon freetype2 harfbuzz fontconfig fribidi unzip pkgconf" >&2
    exit 1
  fi
fi
pkg-config --exists xcb-imdkit || echo "Without libxcb-imdkit-dev (Arch: xcb-imdkit) the window has no input methods on X11." >&2

if [ ! -f "build/wgpu-$wgpu/.installed" ]; then
  echo "Installing wgpu-native $wgpu" >&2
  tmp="$(mktemp -d)"; trap 'rm -rf "$tmp"' EXIT
  curl -fsSL --retry 3 --speed-limit 1000 --speed-time 60 -o "$tmp/w.zip" "https://github.com/gfx-rs/wgpu-native/releases/download/v$wgpu/wgpu-linux-x86_64-release.zip"
  sum=$(hash < "$tmp/w.zip")
  [ "${sum%% *}" = "$wgpu_sha256" ] || { echo "wgpu-native does not match its checksum in ui.sh" >&2; exit 1; }
  rm -rf build/wgpu-*; mkdir -p "build/wgpu-$wgpu"
  unzip -q "$tmp/w.zip" -d "build/wgpu-$wgpu"
  # Only the static library stays, so the program needs no extra file.
  rm "build/wgpu-$wgpu/lib/libwgpu_native.so"
  touch "build/wgpu-$wgpu/.installed"
fi

# `ui` needs #embed, so Clang 19 or newer.
for cc in ${BLOOD_WINDOW_CC:-clang clang-19 clang-20 clang-21 clang-22}; do
  if printf '#if __clang_major__ < 19\n#error\n#endif\n' | "$cc" -E - >/dev/null 2>&1; then break; fi
  cc=
done
[ -n "$cc" ] || { echo "${BLOOD_WINDOW_CC:-clang} is missing or too old. The window needs Clang 19 or newer. Ubuntu 24.04: sudo apt install clang-19 lld-19" >&2; exit 1; }
mkdir -p build/cc
printf '#!/bin/sh\nexec %s -DUI_LINUX_HAS_WGPU=1 -I"%s/include" -L"%s/lib" "$@"\n' "$cc" "$PWD/build/wgpu-$wgpu" "$PWD/build/wgpu-$wgpu" > build/cc/clang.new
chmod +x build/cc/clang.new
# Blood keys its caches on this file, so replace it only when it changed.
cmp -s build/cc/clang.new build/cc/clang || mv build/cc/clang.new build/cc/clang
