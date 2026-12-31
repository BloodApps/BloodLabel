# The version of the app

The app shows the commit it was built from. There are no version numbers yet.

The build passes it in a file named `version` next to the program, one line with the short
commit and the date of the commit:

```sh
git log -1 --abbrev=7 --date=format-local:'%Y-%m-%dT%H:%M' --format='%h %cd' > "$out/version"
```

`$out` is the folder of the built program. Without the file, or with any other text in it, the
app is a development version. Only Linux says where the program is so far, so other systems
show a development version too.
