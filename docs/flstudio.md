# FL Studio: what the setup changes, and how to undo it

BloodLabel drives FL Studio through a small script that runs inside it. This page describes what the package `flstudio` puts into FL Studio, how it takes it out again, and how to do that by hand. The app does not use it yet.

It works with FL Studio under Wine on Linux.

## Try it

`flstudio_try` does each step from the terminal. `check.sh` builds it as `build/bin/flstudio_try`.

| Command | What it does |
|---|---|
| `flstudio_try real find` | Lists the FL Studios it finds and whether they are set up. Changes nothing |
| `flstudio_try real plan` | Lists what `install` would change, with old and new values. Changes nothing |
| `flstudio_try real install` | Installs the script and its settings, and lists what changed |
| `flstudio_try real remove` | Undoes that, and lists what changed and what had to stay |

If there are several FL Studios, add the path of the Wine prefix or of the `FL64.exe` that you mean.

Before the first `install`:

1. Start FL Studio once and close it again, so that it has settings.
2. Close every FL Studio. `install` and `remove` refuse to work while one runs, because FL Studio writes its settings again when it ends.

## Where it looks

In the prefix of the variable `WINEPREFIX`, in `~/.wine` and in each folder of `~/.local/share/wineprefixes`, at `drive_c/Program Files/Image-Line/FL Studio*/FL64.exe`. An FL Studio in another place has to be named.

It does not look into prefixes of Bottles, Lutris or Proton. They have a Wine of their own, and another one would convert the prefix.

## What changes

The file, in the user data folder of FL Studio, which normally is `Documents/Image-Line`:

| File | Content |
|---|---|
| `FL Studio/Settings/Hardware/BloodLabel/device_BloodLabel.py` | the script |

The settings, in Wine's registry below `HKEY_CURRENT_USER\Software\Image-Line\FL Studio 26`. The number is that of the program folder without the 20: `FL Studio 2026` has 26.

| Key | Values |
|---|---|
| `Devices\MIDI input\BloodLabel - to FL` | `Enabled`=1, `Port`=P, `ScriptFolder`=BloodLabel, `Type`=-3, `IDString`=-, `ConnectionCounter`=1 |
| `Devices\MIDI output\BloodLabel - from FL` | `Port`=P, `IDString`=-, `SendAllNotesOff`=1, `Sync`=0 |
| `General` | `Enable MIDI output`=1 |

- All values are text. P is the first number from 200 to 255 that no other MIDI device has.
- The two keys with `BloodLabel` in their name are only ours. `Enable MIDI output` is a setting for all of FL Studio.
- Settings of other devices do not change. After each change all settings of this FL Studio are read again and compared.
- All of it goes through Wine's own `reg` program, never by editing Wine's files.

Not tried with a real FL Studio yet: whether it needs every one of these values. The values come from reports of others, except `ScriptFolder` and `Port`.

## What BloodLabel remembers

The caller names a folder for the package. `flstudio_try` uses `~/.local/share/bloodlabel-try/flstudio`.

| File | What it is for |
|---|---|
| `setup.json` | the old values and what did not exist before. Written before anything changes, and deleted by `remove` |
| `flstudio.lock` | empty, keeps two BloodLabel programs apart |
| `settings-*.reg` | settings on their way to or from Wine. They exist only for a moment. If the program is killed in it, the next `install` or `remove` deletes them |

`setup.json` has `format`, now `1`, and `entries`, one for each Wine prefix and version of FL Studio:

| Key | Value |
|---|---|
| `prefix`, `version` | which FL Studio |
| `port` | P |
| `script` | the SHA-256 of the script |
| `folders` | where the script is. More than one, if the user data folder was moved after the first install |
| `folders_made`, `keys_made` | folders and keys that did not exist before |
| `midi_output_before` | the old `Enable MIDI output` as in a `.reg` file, for example `"\"0\""`, or `null` if there was none |
| `midi_output_known` | `false` if `setup.json` got lost while the setup was there, so that the old value is unknown |

## What `remove` does

- It deletes the script, what Python made of it in `__pycache__`, and the two keys.
- `Enable MIDI output` gets its old value, or is removed if there was none.
- Folders and keys that `install` made are deleted if they are empty now.

These things stay, and `remove` names them:

- Files that somebody else put into the `BloodLabel` folder.
- `Enable MIDI output`, if somebody has changed it since, or if `setup.json` is missing.
- The script, if another version of FL Studio in the same prefix is still set up. All versions share this folder.

If `install` or `remove` stops halfway, for example because Wine fails, run `remove` or `install` again.

If FL Studio was updated or its settings were reset, the state is `Missing`, and with an old script `Outdated`. Run `install` again. It keeps the old values of the first time.

If `setup.json` is damaged, `install` and `remove` refuse to work, so that the old values in it do not get lost. Read `midi_output_before` in it, then delete the file and run `remove`.

## Undo it by hand

1. Close FL Studio.
2. In the user data folder, delete `BloodLabel` in `FL Studio/Settings/Hardware`. Keep files of your own that are in it.
3. Open Wine's registry editor for the prefix: `WINEPREFIX=<prefix> wine regedit`.
4. Go to `HKEY_CURRENT_USER\Software\Image-Line\FL Studio <number>\Devices`. Delete `BloodLabel - to FL` in `MIDI input` and `BloodLabel - from FL` in `MIDI output`.
5. If `setup.json` says that `midi_output_before` was something else than `"1"`, set `Enable MIDI output` in `General` back to that. For `null`, delete the value.
6. Delete `setup.json`.
