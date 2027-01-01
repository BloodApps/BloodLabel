# The version of the app

The app shows the commit it was built from. The package has a version number of its own, set in
`packaging/linux/package.sh`.

The build passes it in a file named `version` next to the program, one line with the short
commit and the date of the commit:

```sh
git log -1 --abbrev=7 --date=format-local:'%Y-%m-%dT%H:%M' --format='%h %cd' > "$out/version"
```

`$out` is the folder of the built program. Without the file, or with any other text in it, the
app is a development version. Only Linux says where the program is so far, so other systems
show a development version too.

## Updating from inside the app

The app does not know how it was installed. Whoever starts it can name an updater, and only then
does the app show anything about updates.

### The variable

`BLOODLABEL_UPDATER` is the whole path of a program, starting with `/`. When it is not set, empty
or not a whole path, the app shows and runs nothing.

### The two calls

The app runs the program without a shell, with exactly one argument, no input and the environment
of the app. A script therefore needs an interpreter line.

| Argument | What it does | How long the app waits |
|---|---|---|
| `installed` | Prints the version installed now and changes nothing. | 10 seconds |
| `update` | Builds and installs the newest version, waits for an update that already runs, then prints the installed version. | 1 hour |

- **Output:** the last line that is not empty, on standard output, in the format of the `version`
  file above: `<commit> <YYYY-MM-DD>T<HH:MM>`. Everything before it is ignored, standard error is
  thrown away, and no output is ever shown. The app keeps only the last 4096 bytes.
- **Exit code:** 0 when the printed version is installed. Anything else is a failure, and the old
  version stays.
- **Too slow:** after its time the app ends the program and everything it started.
- **Closing the app:** a running `installed` is ended. A running `update` goes on by itself in its
  own session, but nobody reads its output any more, and writing to it raises `SIGPIPE`. So the
  updater should send the output of its build elsewhere, and be safe to run again at any time.

`installed` is asked at the start and then every 5 minutes, so that an update that ran in the
background shows up too.

### A new version

A new version is ready when the commit that the updater reports differs from the commit of the
running program. Two ids of the same commit may differ in length, so one that begins with the
other counts as the same. The side bar and Settings then offer "Restart". A development version
has no commit to compare with, so it offers no updates at all.

### Restart

"Restart" asks the same questions as closing the window. Then the app ends with exit code **75**.
It does not start anything itself: whoever started it starts it again, with the variable set, when
it sees that code.
