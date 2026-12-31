# The connection to FL Studio

BloodLabel starts FL Studio on a copy of a template and drives it through a small script that runs inside FL Studio. The two talk over MIDI ports of their own. BloodLabel never touches an FL Studio that it has not started itself, and never changes a project of the user.

**State:** everything below works against a fake FL Studio. The setup, the start and closing through the window were also tried with the real Wine 9.0 and another program in place of FL Studio, and the MIDI ports with a real ALSA sequencer. Nothing has been tried with the real FL Studio yet. The app does not use it yet. It works only on Linux, with FL Studio under Wine.

| Works against the fake FL Studio | Function of the package `flstudio` |
|---|---|
| Find FL Studio | `find` |
| Show, install and remove the setup | `setup_state`, `plan_install`, `install`, `remove` |
| Start it on a copy of a template, follow its state | `Studio.start`, `check`, `state`, `wait_closed` |
| Tempo, playing, position, pattern or song mode | `tempo`, `set_tempo`, `transport`, `set_transport` |
| Patterns | `patterns`, `select_pattern`, `new_pattern`, `change_pattern` |
| Channels and mixer tracks | `channels`, `change_channel`, `tracks`, `change_track` |
| Plugins and their parameters | `effects`, `parameters`, `set_parameter` |
| Save and close | `save`, `close` |

It cannot write notes, add plugins, or render.

## Using it

A program provides `{ flstudio.Alsa, flstudio.X11, flstudio.Machine.System }`, and inside that `flstudio.Studio.Live(place, folder, flstudio.Limits {})`. `place` comes from `find`, and `folder` is where the package keeps its files. The program needs the caps `[.Clock, .Fs, .Process, .Random]`. To run, it needs these packages: Ubuntu `libasound2t64 libx11-6`, Arch `alsa-lib libx11`, and the Wine that FL Studio was installed with.

- **Call from a background task.** Only `state` and `stop` return at once.
- **Call `check` about once a second.** Only then does anybody notice that FL Studio has ended or waits for the user.
- **`Unknown` means that the change may have run.** Read the value before trying again.
- **`Blocked` means that FL Studio shows a window.** Show its title to the user, but do not store it.
- **`NotOurs` means that nothing was touched.** With `User` or `EarlierRun`, the user has to close that FL Studio. With `TakenOver`, another project is open in ours, or ours was saved as another file. That stays until FL Studio is closed, so offer the user a way to save a copy from the app, which copies the file after `save`.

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

From then on two things must hold, or BloodLabel does not touch that FL Studio any more (`TakenOver`):

- The title of its window begins with the file name of the copy. BloodLabel reads it through X11, because the title that FL Studio gives its script has only the name of the program.
- FL Studio has not begun to load another project. The script counts that with `OnProjectLoad`, and it refuses a change that was made for an earlier load. If FL Studio does not tell the script about loading the copy, the start fails.

The title does not show the folder, so it looks the same after File > Save As with the same name in another folder. BloodLabel notices that in another way: FL Studio says that all changes are saved, but the copy in `work/` has not changed. That is `TakenOver`, too. It stays until FL Studio is closed, even if the title fits again, so that BloodLabel does not write into a file of the user. A gap is left, see [What is not protected](#what-is-not-protected).

A template whose project info has a title cannot be used, because the window then shows that title and not the name of the file.

FL Studio can report "Problems loading the project" because it cannot open a plugin. That window only informs, and it stops everything else. During a start BloodLabel closes it in its own FL Studio and `Studio.missing_plugin` returns true, so that the app can tell the user. The copy then plays without the plugin, and saving it may leave the plugin out for good. The template is not changed. This is the only window that BloodLabel closes by itself. Tried with the fake only.

If a start fails after step 3, or if BloodLabel ends, FL Studio stays open. The next session does not touch it (`EarlierRun`), and only the user can close it.

## How values are changed

- Before each call BloodLabel looks again whether only its own FL Studio runs and has our copy open.
- Each change is sent once and never again. Then BloodLabel reads the value until it fits, for at most a second. If it does not fit, the call fails with `NotDone` and says what FL Studio has instead.
- After a change BloodLabel asks once more how things are. Only when it has seen that there is something to save, it can notice that somebody has saved the project as another file.
- FL Studio only has toggles for "play" and for pattern or song mode. BloodLabel reads the value first and sends the toggle only if it is needed.
- The length of a pattern goes to FL Studio in steps, four for a beat. Its manual says beats, but others measured steps with version 26.1.7. The tour measures which one is right.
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

## What is not protected

- A program that runs as the same user can change the script, `setup.json` or the settings, and can send messages to the MIDI ports. BloodLabel compares the script only when it checks the setup.
- Between a look and the change after it lies a short moment. If another project is opened just then, the script refuses the order, because a load has been counted. If ours is saved under the same name in another folder just then, one order can still arrive there.
- **File > Save As with the same name while FL Studio marks nothing as changed is not noticed.** The title shows no folder, and no mark goes away. BloodLabel then goes on in the user's file. Right after a change, before BloodLabel has looked again, it is the same. Only a `save` finds out, because the copy in `work/` does not change, but by then it has written to that file. So the app should say that a project named `BloodLabel-...` belongs to it, and offer its own way to save a copy.
- The mark that shows whose FL Studio runs is a variable of the process. It protects against mistakes, not against a program that copies it.

## Not known yet

Only the real FL Studio can show these. The tour answers those of the first list by itself:

- Whether the title of the window has the name of the copy also while it plays and after changes, and whether File > New counts as a load.
- Whether all processes of FL Studio show the token, and how long the start takes.
- Whether the length of a pattern is counted in steps, and whether tempo 120.5 comes back as 120.5.
- Whether the values of parameters come as texts, and how long many parameters, 500 mixer tracks and saving take.
- Whether the script answers while a dialog is open. It answers from `OnIdle`, which others report to stand still then. The windows show the dialog in any case.
- Whether FL Studio goes on when it gets many large orders while it plays. Others report that it froze when a script answered from `OnSysEx`. Ours only keeps a message there and answers from `OnIdle`, about 50 ms later.
- Whether a new name of a pattern and another mode are saved, although FL Studio may not mark them as changes.
- Whether File > Save As is noticed.
- Whether FL Studio refuses changes now and then. That would be `Refused`.
- Whether `Enable MIDI output` is needed, if you switch it off when the tour asks.
- Whether the settings are as before after `remove`.

For these a person has to look, see the list below:

- Whether a welcome or recovery window gets in the way of the start.
- Whether what the script reads is also what FL Studio shows.
- Whether the user's own FL Studio really stays as it was.
- What FL Studio itself leaves behind: entries for the copies in its list of recent files, and automatic backups. `remove` does not undo those. Whether such backups push out older ones of the user is not checked.

FL Studio may also need fewer settings than `install` makes. Those come from reports of others, except `ScriptFolder` and `Port`.

## Trying it

```sh
blood build flstudio_try.main -o build/bin/flstudio_try
build/bin/flstudio_try                      # a tour against a fake FL Studio, touches nothing
build/bin/flstudio_try midi                 # messages through the real ALSA sequencer, without FL Studio
build/bin/flstudio_try real find            # lists the FL Studios and whether they are set up
build/bin/flstudio_try real plan            # lists what install would change
build/bin/flstudio_try real install         # installs the script and its settings
build/bin/flstudio_try real remove          # undoes that
build/bin/flstudio_try real tour TEMPLATE   # the tour with your FL Studio
```

If there are several FL Studios, add the path of the Wine prefix or of the `FL64.exe` that you mean.

Before `install` or the real tour, start FL Studio once so that it has settings, then save your work and close every FL Studio. Both refuse to work while one runs, because FL Studio writes its settings again when it ends.

### The real tour

`TEMPLATE` is the whole path of a `.flp`. It is only read. Best is a small project made for this:

- one channel or more with a plugin, best one with many parameters,
- an effect on one of the first ten mixer tracks,
- no title in Options > Project info.

Before it:

1. Copy the folder with your projects, and the file `user.reg` in the Wine prefix. The tour does not change your projects, but nothing has been tried with the real FL Studio yet.
2. Note how many backups FL Studio has of your projects, if you need them.

The tour asks before it installs, before each start and before it removes. Only `yes` goes on. First it works alone: it sets each kind of value, gives FL Studio many large orders while it plays, saves and closes. Then it starts FL Studio with a copy of what was saved and asks you to do some things in it. Type `skip` to leave one out. At the end it takes the script out and deletes its copies. It ends with 0 if nothing was wrong.

During it:

- Use File > Save As only when the tour asks for it. Delete that file afterwards.
- Do not open a project that you need in the FL Studio of the tour.
- If FL Studio freezes, end it yourself. The tour notices that and goes on.
- If the tour stops before its end, for example because you closed the terminal, the script is still installed. Close FL Studio, then run `flstudio_try real remove`.

What to look at:

1. While FL Studio starts: does a welcome, news or recovery window appear, and does the start still work?
2. While it runs, type `aconnect -l` in another terminal. FL Studio must be connected to both ports of `BloodLabel`, `to FL` and `from FL`.
3. When the tour asks for the first thing in the second start, compare: tempo 120, a pattern `BloodLabel Übung "1" 🎹` that is two bars long, and the same name on the first channel and on mixer track 1, both with the volume knob in the middle and the pan 25 % to the left.
4. In the lines about the plugins: `LOOK` means that no value came as a text. Do the plugins show texts such as `-6 dB` themselves?
5. When your own FL Studio runs at the end: no project, window or value in it may have changed.
6. Under `a dialog`, how long it took to notice the window. About 1000 ms or more mean that the script is silent while a window is open.
7. FL Studio's list of recent files and its folder of backups: what of the tour is in them?
8. The times. More than a few seconds for the mixer or for 200 parameters is too slow for the app.

The output of the tour has only states, numbers and times, so it can go into an issue. The output of `find`, `plan`, `install`, `remove` and `aconnect` has paths or names of your computer, so do not paste it.

## Undo it by hand

1. Close FL Studio.
2. In the user data folder, delete `BloodLabel` in `FL Studio/Settings/Hardware`. Keep files of your own that are in it.
3. Open Wine's registry editor for the prefix: `WINEPREFIX=<prefix> wine regedit`.
4. Go to `HKEY_CURRENT_USER\Software\Image-Line\FL Studio <number>\Devices`. Delete `BloodLabel - to FL` in `MIDI input` and `BloodLabel - from FL` in `MIDI output`.
5. If `setup.json` says that `midi_output_before` was something else than `"1"`, set `Enable MIDI output` in `General` back to that. For `null`, delete the value.
6. Delete `setup.json`.
