# minimp3

The MP3 decoder that `../mp3.c` includes. Unchanged; do not edit it here.

| | |
|---|---|
| Source | https://github.com/lieff/minimp3, file `minimp3.h` |
| Commit | `928adbca79502dbeb4cd6dc8194c31c36228e221` |
| SHA-256 | `fd0653dd2fc64a508013bf1069259a1d83dd225ebbebc2971295f1249603bd4e` |
| Licence | CC0-1.0 (public domain), named at the top of the file |

`minimp3_ex.h` is left out on purpose: `../mp3.blood` finds the frames and reads the tags itself, where a mistake cannot touch foreign memory. Check for memory fixes upstream before a release.
