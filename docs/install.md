# Installing BloodLabel

BloodLabel installs as a package on Arch Linux and CachyOS (x86-64). You need a processor with AVX2 (any of the last ten years) and a Vulkan driver for your graphics card.

## Build and install

Once, the tools that build it:

```sh
sudo pacman -S --needed git curl unzip pkgconf clang lld libarchive zstd wayland libxcb xcb-imdkit libxkbcommon freetype2 harfbuzz fontconfig fribidi
```

Then get the source and build the package. This downloads the Blood compiler, the window library and `wgpu-native` (all checked against pinned checksums), builds the app, checks the package and installs it:

```sh
git clone https://github.com/BloodApps/BloodLabel
cd BloodLabel
./packaging/linux/package.sh --install
```

Without `--install` it only builds the package into `build/dist/`. That file installs on another computer with `sudo pacman -U bloodlabel-*.pkg.tar.zst`; `pacman` gets what the app needs. The package holds the app, its fonts and licence notices, the start menu entry and the icon. It holds nothing of the computer that built it.

BloodLabel is then in the start menu, and `bloodlabel` starts it from a terminal.

## Update

```sh
cd BloodLabel
git pull
./packaging/linux/package.sh --install
```

Settings shows the commit and date of the running version.

## Remove

```sh
sudo pacman -R bloodlabel
```

This removes only the program. Your label folder (bands, songs and their sound files), your settings in `~/.config/bloodlabel` and the sign-in in your keyring stay. To sign out of Suno first, use Settings.

## Licences

The notices of all included parts are in `/usr/share/licenses/bloodlabel/` and in the app under Settings, "Licences".

## For developers

- `packaging/linux/stage.sh` lays out the files, `notices.sh` gathers the licence notices, `pack.sh` makes the package and `check-package.sh` searches it for private data, keys, sample data and files that do not belong in it. `./check.sh` runs all of that.
- The program carries no run path: libraries come from where the system loader looks. A library that is only in `/usr/local/lib` links, but the program finds it at start only if the loader knows that folder (a file in `/etc/ld.so.conf.d/` with the line `/usr/local/lib`, then `sudo ldconfig`).
- After raising `wgpu` in `ui.sh`, run `packaging/linux/wgpu-notices.sh` (needs `cargo`) and commit the new notices.
- `pacman` packages are made with `pack.sh` instead of `makepkg`, which would write the build folder and the list of installed packages into every package.
