# FL Studio: what the setup changes, how to undo it, and how it is started

BloodLabel drives FL Studio through a small script that runs inside it. This page describes what the package `flstudio` puts into FL Studio, how it takes it out again, how to do that by hand, and how it starts FL Studio. The app does not use it yet.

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
| `flstudio.lock` | empty, keeps two BloodLabel programs apart. Held during `install` and `remove`, and as long as our FL Studio runs |
| `work/BloodLabel-*.flp` | the copies of templates that were opened. BloodLabel does not delete them |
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

## How FL Studio is started

BloodLabel drives only an FL Studio that it has started itself. `Studio.start` does this:

1. It takes the lock and looks whether any FL Studio runs, of any Wine prefix. If one does, nothing starts.
2. It checks the setup, copies the template to `work/BloodLabel-<8 hex digits>.flp` and opens the MIDI ports.
3. It starts FL Studio without a file and waits for the script to answer. If the user was faster and theirs is the one that runs, ours just ends, and no file reaches the other one.
4. It looks again: every FL Studio that runs must have the token of this session in the variable `BLOODLABEL_FL`.
5. It starts the program once more with the path of the copy. FL Studio hands that to the one that runs. If nothing happens for ten seconds, it does this a second time.

From then on the title of FL Studio's window must begin with the file name of the copy. If another project is opened there, BloodLabel does not touch it any more (`TakenOver`).

The title does not show the folder, so it looks the same after File > Save As with the same name in another folder. BloodLabel notices that in another way: FL Studio says that all changes are saved, but the copy in `work/` has not changed. That is `TakenOver`, too. It stays until FL Studio is closed, even if the title fits again, so that BloodLabel never writes into a file of the user.

A template whose project info has a title cannot be used, because the window then shows that title and not the name of the file.

FL Studio can report "Problems loading the project" because it cannot open a plugin. That window only informs, and it stops everything else. During a start BloodLabel closes it in its own FL Studio and `Studio.missing_plugin` returns true, so that the app can tell the user. The copy then plays without the plugin, and saving it may leave the plugin out for good. The template is not changed. This is the only window that BloodLabel closes by itself. Tried with the fake only.

If a start fails after step 3, or if BloodLabel ends, FL Studio stays open. The next session does not touch it (`EarlierRun`), and only the user can close it.

Tried with Wine 9.0 and another program in place of FL Studio: starting, the token, and the path of the copy. Not tried with the real FL Studio yet: the title of its window, and handing over the copy with this package.

## How values are changed

- Before each call BloodLabel looks again whether only its own FL Studio runs and has our copy open.
- Each change is sent once and never again. Then BloodLabel reads the value until it fits, for at most a second. If it does not fit, the call fails with `NotDone` and says what FL Studio has instead.
- After a change BloodLabel asks once more how things are. Only when it has seen that there is something to save, it can notice that somebody has saved the project as another file.
- FL Studio only has toggles for "play" and for pattern or song mode. BloodLabel reads the value first and sends the toggle only if it is needed.
- The length of a pattern goes to FL Studio in steps, four for a beat. Its manual says beats, but others measured steps with version 26.1.7. Not tried with the real FL Studio here yet.
- A switch of a plugin goes to one of its steps. So a parameter is no error if it differs from what was asked for: the call returns the value it has.

## How it saves and closes

`Studio.save` saves if FL Studio says that there are changes, or if BloodLabel has changed something since it saved the last time. FL Studio alone is not enough: others report that it does not count a new name of a pattern as a change.

Then two things must happen within 60 seconds: FL Studio says that nothing is left to save, and the size or the time of the copy on the disk changes. Nothing is sent again.

- If FL Studio still has changes, the error is `NotSaved`, and the next try may work.
- If it says that all is saved and the copy is as before, it may have saved another file. That is `TakenOver`: BloodLabel changes, saves and closes nothing any more until FL Studio is closed.

`Studio.close` works like the X button of the window:

1. It looks whether only our FL Studio runs, whether our copy is open and whether all is saved, also what FL Studio does not count as a change. If not, it asks nobody to close anything.
2. It looks for the window of our process whose title begins with the name of the copy. If there is none or more than one, it stops there.
3. It asks that window to close, once, and waits up to 20 seconds until the process has ended.

If FL Studio shows a dialog instead, the state is `Blocked` and the user decides. The script most likely cannot answer then. So if no answer comes, BloodLabel looks at the windows of our FL Studio: one with a title that is not the main window counts as the dialog, at once if it has the focus, and otherwise after five seconds. A mixer or plugin in a window of its own can be taken for a dialog like that, but only while FL Studio does not answer. BloodLabel never ends FL Studio by force. The copy in `work/` stays.

The window is found through X11. That also works on a Wayland desktop, because Wine uses X11 there unless its Wayland driver was switched on.

Tried with Wine 9.0 and another program in place of FL Studio: finding the window, closing it while a second program of the same name stays, and a dialog that keeps it open. Not tried with the real FL Studio yet.

## Undo it by hand

1. Close FL Studio.
2. In the user data folder, delete `BloodLabel` in `FL Studio/Settings/Hardware`. Keep files of your own that are in it.
3. Open Wine's registry editor for the prefix: `WINEPREFIX=<prefix> wine regedit`.
4. Go to `HKEY_CURRENT_USER\Software\Image-Line\FL Studio <number>\Devices`. Delete `BloodLabel - to FL` in `MIDI input` and `BloodLabel - from FL` in `MIDI output`.
5. If `setup.json` says that `midi_output_before` was something else than `"1"`, set `Enable MIDI output` in `General` back to that. For `null`, delete the value.
6. Delete `setup.json`.
