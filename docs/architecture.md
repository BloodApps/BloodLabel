# Architecture

BloodLabel is a desktop app in Blood. Each part is a package with its own `package.blood`.

## Packages

`caps` lists what a package may access: files (`.Fs`), the network (`.Net`), other programs (`.Process`), the environment and arguments (`.Env`), the terminal (`.Stdio`), the time (`.Clock`), random numbers (`.Random`) and background tasks (`.Scheduler`). `[]` means nothing.

The caps of planned packages are a first proposal. The task that creates a package sets them, as narrow as it can, and updates this table.

| Package | State | Task | What it is for | `caps` |
|---|---|---|---|---|
| `sound` | exists | #2 | Plays and records sound | `[]`, tests also `[.Env, .Process, .Scheduler]` |
| `web` | exists | #136 | Requests over HTTPS (sent by `web.tls`, with Blood's TLS), opening the browser, the callback address of a sign-in and its page. `suno`, `writer` and `drive` use it | `[.Clock, .Net, .Process, .Random]`: `.Net` only for the local callback address, `.Process` only for the browser; tests also `[.Env, .Fs, .Scheduler]` |
| `suno` | exists | #3 | Talks to Suno's MCP server and signs in there through `web`, see [suno.md](suno.md) | `[.Clock, .Fs, .Net, .Process, .Random]`: `.Net` only for the local callback address, `.Process` only for `web`, `.Fs` only to save a song; tests also `[.Env, .Scheduler]` |
| `suno_fake` | exists | #3 | A fake Suno on this computer for tests | `[.Clock, .Net, .Process, .Random, .Scheduler]`, `.Process` only because it depends on `web` |
| `suno_try` | exists | #3 | A command to try `suno`: a tour against the fake server, or the real Suno | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]` |
| `drive` | exists | #136 | Signs in at Google, connects and disconnects Google Drive, and works with folders and files there, see [drive.md](drive.md) | `[.Clock, .Fs, .Net, .Process, .Random]`: `.Fs` only for the client file and the files that go up and down, the rest passed on from `web`; tests also `[.Env, .Scheduler]` |
| `drive_fake` | exists | #136 | A fake Google on this computer for tests | `[.Clock, .Net, .Process, .Random, .Scheduler]`, `.Process` only because it depends on `web` |
| `drive_try` | exists | #136 | A command to try `drive`: a tour against the fake server, or the real Google | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]` |
| `sync` | exists | #138 | Keeps the library and the folder in Drive the same, see [sync.md](sync.md) | `[.Clock, .Fs, .Net, .Process, .Random]`: `.Fs` for the library, the rest only passed on to `drive`; tests also `[.Env, .Scheduler]` |
| `secrets` | exists | #3 | Keeps tokens and keys in the system keyring, in memory without one | `[]`, reaches the keyring through C; tests also `[.Env]` |
| `secrets.phone` | exists | #340 | Keeps secrets in sealed files where there is no keyring, on Android with keys of the Keystore | `[.Fs]`, reaches the Keystore through C; tests also `[.Env, .Scheduler]` |
| `secrets.phone.probe` | exists | #340 | Asks the Keystore of a real Android what `secrets.phone` does, for `android/vault-test/` | `[.Fs, .Scheduler]` |
| `scene` | exists | #4 | Draws 3D scenes in the window, see [scene.md](scene.md); `scene/example` (`[.Env, .Stdio]`) shows it | `[]`, reaches the graphics device and X11 through C |
| `library` | exists | #5 | Stores artists, songs and versions in the user's data folder, see [library.md](library.md) | `[.Clock, .Fs, .Random]`: `.Random` for the ids of songs and of own files; tests also `[.Env]` |
| `player` | exists | #6 | Plays songs, gives loudness and spectrum, decodes MP3 through C | `[]`, tests also `[.Fs, .Env, .Process, .Scheduler]` |
| `flstudio` | exists | #87 | Drives FL Studio, see [flstudio.md](flstudio.md): finding it, seeing whether one runs, setting it up through Wine, starting one on a copy of a template and watching its state, reading and setting tempo, transport, patterns, channels, mixer tracks and parameters of plugins, saving and closing, the script that runs inside FL Studio, and orders to it that run only once, as SysEx messages through two ALSA sequencer ports of our own | `[.Clock, .Fs, .Process, .Random]`, reaches the sequencer and X11 windows through C; tests also `[.Env, .Scheduler]` |
| `flstudio_fake` | exists | #87 | A fake FL Studio and Wine for tests | `[.Clock, .Fs, .Process, .Random]`, `.Process` and `.Random` only because it depends on `flstudio` |
| `flstudio_try` | exists | #87 | A command to try `flstudio`: a tour against the fake, or the real FL Studio | `[.Clock, .Env, .Fs, .Process, .Random, .Stdio]` |
| `score` | exists, not yet used by `app` | #89 | The format of a song as notes, and its checks, see [score.md](score.md) | `[]` |
| `bloodlabel_mcp` (folder `mcp/`) | exists | #94 | The MCP server: lets an AI assistant make a song in FL Studio, see [mcp.md](mcp.md) | `[.Clock, .Env, .Fs, .Process, .Random, .Stdio]`, no `.Net`; all but `.Env` and `.Stdio` only for `flstudio` |
| `visuals` | exists, not yet used by `app` | #220 | One way to ask providers for images and videos, and the orders that are saved before they are sent | `[.Random]` |
| `visuals_fake` | exists | #220 | Providers that cost nothing, for tests | `[.Fs, .Random]`: `.Fs` to write the fetched files, `.Random` only because it depends on `visuals` |
| `visuals_suno` | exists, not yet used by `app` | #229 | Suno as a provider of `visuals`, not tried with a paid order | `[.Clock, .Fs, .Net, .Process, .Random]`, all only because it depends on `suno`; tests also `[.Env, .Scheduler]` |
| `writer` | exists | #7 | Suggests artists, lyrics and style prompts, through Claude or a local model, see [writer.md](writer.md) | `[.Clock, .Net, .Process, .Random]`, only because it sends its requests through `web.Transport`; tests also `[.Scheduler]` |
| `app` | exists | #8 | The app itself: frame, pages, texts, first start and settings, see [design.md](design.md). Connects the other packages | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]`, `.Net`, `.Process` and `.Random` for Suno and the writer, `.Process` also for the updater ([version.md](version.md)); reaches the desktop portal through C |
| `app.phone` | exists | #343 | Runs work that waits, such as the one with Suno, on a thread of its own on Android, where the app must answer at all times, and opens the browser there. It must not depend on `app`: Blood would then refuse the `main` of `app` | `[.Clock, .Fs, .Net, .Process, .Random, .Scheduler]`, only because it depends on `web.tls` and `secrets.phone`; reaches threads and Android through C; tests also `[.Env, .Stdio]` |
| `phone.suno` | exists | #343 | In `android/suno/`, only in the workspaces that the scripts of `android/` make: hands the Suno jobs of the app to the worker of `app.phone` and its answers back, holds back what the phone test does not have, and says how long pictures are needed for an answer | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]`, because it depends on `app` |
| `phone.probe` | exists | #343 | In `android/suno-test/`: signs in at a fake Suno on a real Android, for the emulator | `[.Clock, .Env, .Fs, .Net, .Process, .Random, .Scheduler, .Stdio]` |
| `landr` | only if built | #13 | Mastering through LANDR's API | `[.Net]` |

The other tasks add no package:

| Task | What it does | Where |
|---|---|---|
| #9 | Create and manage bands and artists | `app` |
| #10 | Make a new song step by step | `app`, small additions in `library` and `suno` |
| #11 | 3D scenes move with the music | `scene`, `app` |
| #12 | Prepare a release for LANDR or another distributor | `app`, `library` |
| #13 | Master songs with LANDR, optional | `app`, `library`, maybe `landr` |
| #14 | Package the app for Linux and test it as a whole | build scripts, `docs/` |

## Rules

- `caps` does not limit C code, or access that a caller passes in. `secrets`, `secrets.phone`, `app.phone`, `sound`, `scene`, `web` and `flstudio` can do more through C than their `caps` say.
- A package without a `caps` line may access everything. `check.sh` fails in that case.
- A package that uses another one must itself have the caps that the other one passes on.
- No package uses raw memory (`std.Unsafe`). `check.sh` refuses it.
- The app ships empty. User data goes to the user's data folder, never into the repository.

## Limits of the player

- A WAV, FLAC, AIFF, OGG or Opus file is decoded as a whole before it plays. A WAV of 200 MB needs about 1 GB of memory at its peak and several seconds to load. Files above 256 MB or 20 minutes are refused.
- When the sound server hangs while a speaker is being opened, quitting waits for that and can take about 5 seconds.

## The window library

`ui.sh` downloads Blood's window library `ui` at a fixed commit, applies `ui-patch/` and puts it into `build/deps/`. `app` and `scene` allow its C code with `allow_ffi: true`. `ui.sh` also downloads the packages `theme` and `controls` of [BloodTheme](https://github.com/BloodApps/BloodTheme) at a fixed commit into `build/deps/`. A new component that other apps can use is built there and not in `app/`. The patch also hands files that are dragged onto the window to the app (`br_drop.h`, `br_xdnd.h`), asks for the strong graphics chip and adds four functions, with which another package can draw into the window (`ui-patch/files/linux/br_scene_host.h`).
