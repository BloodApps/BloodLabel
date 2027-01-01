# BloodLabel

BloodLabel is a desktop app to create bands and artists and to make songs with your own Suno account.

It works like a small record label of your own and needs your own Suno account. It runs on Linux x64. Mastering and release preparation with LANDR are planned as optional extras.

It ships empty: no artists, songs, keys or account data come with it. Your data belongs in a data folder on your computer, never in this repository.

**State:** early development, no release yet.

- **Works:**
  - The first start and the settings, with the sign-in to Suno.
  - Signing bands, editing and searching the roster, copying and dropping a band or solo artist, and adding and editing band members.
  - A list of all songs with search and filters. It plays them and downloads the ones from Suno. Downloading has only been tested against a fake Suno.
  - Adding your own WAV, MP3, FLAC, AIFF, OGG and Opus files as songs, also by dragging them onto the window.
  - A trash for deleted songs and bands, with undo and restore.
- **Not yet:** signing solo artists, and making a song or writing lyrics in the app. The rest is planned, see [docs/architecture.md](docs/architecture.md) and the [changelog](CHANGELOG.md).

BloodLabel is written in [Blood](https://blood-lang.org/) ([source](https://github.com/anomalyco/blood)). Another language is also called Blood (`jkindrix/blood`), and its documentation does not apply here. Blood is early pre-alpha, so the version is pinned in `workspace.blood`.

## Install

On Arch Linux and CachyOS, one command builds the package and installs it, see [docs/install.md](docs/install.md):

```sh
./packaging/linux/package.sh --install
```

## Build

Linux x64 first. Windows and macOS are not part of this version. You need a CPU with AVX2, a Vulkan driver and these packages:

| Distribution | Command |
|---|---|
| Ubuntu 24.04 | `sudo apt install git curl unzip pkg-config clang-19 lld-19 mesa-vulkan-drivers libwayland-dev libxcb1-dev libxcb-randr0-dev libxcb-imdkit-dev libxkbcommon-dev libfreetype-dev libharfbuzz-dev libfontconfig-dev libfribidi-dev` |
| Arch, CachyOS | `sudo pacman -S --needed git curl unzip pkgconf clang lld wayland libxcb xcb-imdkit libxkbcommon freetype2 harfbuzz fontconfig fribidi`, and the Vulkan driver for your card |

Only `xcb-imdkit` may be missing: then the window has no input methods on X11.

```sh
blood=$(./setup.sh)                  # compiler, window library and wgpu-native, into build/
export PATH="$blood:$PATH"
export BLOOD_CC="$PWD/build/cc/clang"
blood build app.main -o build/bin/app
build/bin/app
```

The first start asks where your label lives. It suggests `BloodLabel` in your music folder. `build/bin/app --folder FOLDER` opens another one. Your choices are kept in `bloodlabel/settings.json` in your config folder (`~/.config`), and no key or token is in that file.

To sign in to Suno, the app also needs `ca-certificates libsecret-1-0 xdg-utils` (Arch: `ca-certificates libsecret xdg-utils`); without the certificates of the system it reaches no server. OGG and Opus files are played with `libvorbisfile3` and `libopusfile0` (Arch: `libvorbis opusfile`). The dialogs for choosing a folder or sound files come from the desktop portal (`xdg-desktop-portal`). Without it, you type the path.

## Android test build

`android/` builds an APK for trying the pages on a phone (64-bit ARM, Android 9 or newer). It is not a release. Suno works there as far as signing in, the credits, links to songs and opening their pages, which nobody has tried on a real phone yet; sound, the writer, downloads and making songs do not work. On a phone the app has [its own layout](docs/design.md#on-a-phone), in portrait and on the whole screen; a tablet shows the desktop layout, drawn smaller to fit. The workflow `android` builds it on GitHub; with the Android SDK and NDK, `./android/build.sh` builds it at home. The same workflow tests in an emulator [HTTPS with Blood's TLS](docs/https.md) (`android/tls-test/`), secrets sealed with the Keystore (`android/vault-test/`), and the sign-in at a fake Suno on a thread of its own (`android/suno-test/`).

## Check

One command runs everything:

```sh
./check.sh
```

It type-checks, lints, tests, builds the program and opens the window. For the full run on hidden desktops and private sound servers, also install:

| Distribution | Command |
|---|---|
| Ubuntu 24.04 | `sudo apt install xvfb xauth weston pulseaudio pulseaudio-utils gnome-keyring dbus libsecret-1-0 libvorbisfile3 libopusfile0 openssl libarchive-tools zstd fonts-inter fonts-noto-core fonts-wqy-microhei fonts-noto-color-emoji` |
| Arch, CachyOS | `sudo pacman -S --needed xorg-server-xvfb xorg-xauth weston pulseaudio gnome-keyring dbus libsecret openssl noto-fonts noto-fonts-cjk noto-fonts-emoji` |

Without `xvfb` and `weston`, the window shows up on your desktop for a moment. Without `pulseaudio`, some or all sound device tests are skipped, and `check.sh` says so. The same goes for `gnome-keyring` and the keyring tests, which never touch your own keyring.

## Website

`site/` holds the texts and pictures of the website for `bloodlabel.bloodapps.org`, in English and German. The look comes from the template [`web/` of BloodTheme](https://github.com/BloodApps/BloodTheme/tree/main/web), at the commit pinned in `site/build.sh`. Build and look at it with Node.js:

```sh
sh site/build.sh _site
python3 -m http.server -d _site
```

`wrangler.jsonc` publishes it as a Cloudflare Worker with static files. Screenshots show invented data only.

## Security and private data

Report security problems privately, see [SECURITY.md](SECURITY.md).

Keys, tokens, account data, e-mail addresses, paths from your home folder and real artists or songs never go into the repository. Tests use invented examples only.

## Layout

| Folder | What it is |
|---|---|
| `app/` | The app: its window, look, pages and texts. `ui.sh` puts the fonts of BloodTheme and their licences into `app/fonts/` |
| `sound/` | Plays and records sound through PulseAudio or PipeWire |
| `player/` | Plays songs from files and streams, and measures them for pictures |
| `secrets/` | Keeps tokens and keys in the system keyring through libsecret, and on Android in files sealed with a key of its Keystore (`secrets/phone/`) |
| `web/` | Requests to servers, opening the browser, and the callback of a sign-in |
| `web/tls/` | [HTTPS with Blood's own TLS](docs/https.md) |
| `drive/` | Signs in with the user's own Google account and connects Google Drive, see [docs/drive.md](docs/drive.md). The app does not use it yet. `drive/fake/` is a fake Google for tests, `drive/try/` a command to try it |
| `suno/` | Talks to Suno with the user's own account, see [docs/suno.md](docs/suno.md). `suno/fake/` is a fake Suno for tests, `suno/try/` a command to try it |
| `writer/` | Suggests artists, lyrics and style prompts, see [docs/writer.md](docs/writer.md) |
| `ui-patch/` | Our Linux patch of Blood's window library `ui` |
| `site/` | Texts and pictures of the [website](#website) |

`setup.sh`, `ui.sh`, `ui-patch/`, `check.sh` and `sound/` come from [BloodCode](https://github.com/BloodApps/BloodCode) (MIT). Its `docs/window.md` explains the patch.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md). The [Code of Conduct](https://github.com/BloodApps/BloodCode/blob/main/CODE_OF_CONDUCT.md) of BloodApps applies.

## License

MIT, see [LICENSE](LICENSE). The window library `ui` and its patch have their own licence, see [ui-patch/LICENSE-ui](ui-patch/LICENSE-ui). The fonts that come with BloodTheme into `app/fonts/` are under the SIL Open Font License, and the licence of each one lies beside it. The MP3 decoder `player/minimp3/minimp3.h` is CC0, and the Wayland protocol files in `ui-patch/files/linux/third_party/` carry their own notice.
