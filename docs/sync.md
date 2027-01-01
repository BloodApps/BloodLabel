# The sync with Google Drive

**State:** the package `sync` does all of this (#138), tried with the fake Google and not yet with a real account. Nothing in `app/` uses it yet (#142).

`sync.run(library, told, halt)` makes one run and returns what it did: how many files went up, came down, went into a bin or trash, and which files it left as they are and why. A program provides what `drive.Drive` needs. It waits for the network, so it runs in a background task. `told` gets one message for each file that is moved, and `halt` ends the run between two files.

The library (see [library.md](library.md)) stays what the app works with. Drive holds a copy in the folder `BloodLabel` (see [drive.md](drive.md)), with the same folders and names. A sync compares the two and brings both to the same state. It never deletes anything for good: what it takes out of the library goes into the library's trash, what it takes out of Drive goes into Drive's bin.

## What is synced

Every regular file in the folder of an artist, also files that the app does not know, such as a note that the user put there. A folder of the library counts as an artist if it holds `artist.json`, or did at the last sync. Everything else in the library folder stays on the device, as it does for the app.

Left out:

- names that start with a dot: the trash folders, `.bloodlabel-tmp`, `.bloodlabel.lock` and what the sync itself writes
- symbolic links and anything else that is no regular file or folder
- `suno-order.json`: an open order at Suno stays on the device that made it. A second device could send it again, and that costs credits
- `visual-orders/`: the orders for images and videos stay on the device for the same reason
- files directly in the library folder or in the app folder of Drive
- names from Drive that a disk cannot hold, or that could lead out of the library: empty, longer than 255 bytes, starting with a dot, or with `/`, `\` or a control character

Settings, keys and sign-ins are not in the library, so they are never synced.

## What is remembered

The file `.bloodlabel-sync.json` lies in the library folder. It holds the id of the app folder that was synced last, and for each file its path, its SHA-256 at the last sync, its id in Drive, and its size and time, so that an unchanged file is not read again.

It lies with the files that it describes. A new or emptied folder has none, so nothing there looks deleted. If the id of the app folder is another one, for example after signing in with another account, the memory counts for nothing: everything goes up, and what is only in Drive comes down. The same is true if the file is damaged.

## The rules

"Memory" is the SHA-256 that both sides had at the last sync.

| Library | Drive | What happens |
|---|---|---|
| unchanged | unchanged | nothing |
| new | absent | goes up |
| absent | new | comes down |
| changed | unchanged | goes up in place of Drive's file |
| unchanged | changed | comes down; the old file goes into the library's trash |
| changed or new | changed or new, same content | only remembered |
| changed or new | changed or new, other content | the newer one counts on both sides, the other one goes into the library's trash |
| deleted | unchanged | Drive's file goes into Drive's bin |
| unchanged | deleted | the file goes into the library's trash |
| deleted | changed | the change comes down: it wins over the deletion |
| changed | deleted | the change goes up: it wins over the deletion |
| deleted | deleted | forgotten |

**What a folder is stays.** `artist.json`, `song.json` and `release.json` say that their folder is an artist, a song or a release. If one was deleted on one side, but another file in its folder stays or arrives, for example lyrics that were changed on the other device, the `.json` file comes back with it.

"Newer" goes by the time of the file, which an upload and a download keep. Devices with a wrong clock can therefore choose the other one. Both stay: the loser is in the trash. At the same time the library's file counts.

**Deleted in Drive** is only what is in Drive's bin or gone. A file that is merely missing from the list, because somebody moved it into a folder that BloodLabel may not see, stays in the library and is reported.

**Renaming** an artist or a song moves its folder. To the sync, the files under the old name are deleted and those under the new name are new. Nothing is lost, but the files go up again. A file that comes down and already lies in the library under another name is copied instead of fetched.

**Two files at one path** in Drive are possible, as names are not unique there. The newer one counts, the other one comes into the library's trash and then goes into Drive's bin.

## The trash of the sync

What the sync replaces or removes is kept in `<library>/.trash/sync/<number>/` with its path. The app's trash page does not show it; a file manager does. When the `.json` file of a song, an artist or a release has left and no other file is in the folder, the folder is moved there as a whole, with its own trash and its open orders.

## When something fails

- The folder is missing, cannot be read or holds a folder that cannot be read: the run ends and changes nothing. A missing folder is never read as "everything was deleted".
- A list of Drive that is not whole fails the run (see [drive.md](drive.md)).
- A broken connection, a crash or a closed app: each file is remembered when it is done. The next run finds the rest, and a download goes on where it stopped.
- Every change to the library happens under the library's lock, in one step, and only if the file is still what the run has read. If the user has changed it meanwhile, it waits for the next run.
- A full Drive: nothing more goes up, the rest of the run goes on.
- A file that fails is reported, and the others go on.
- Only one run at a time for one library.

## Not yet

- A renamed artist or song whose file was changed on another device before that device synced comes back under its old name, beside the new one.
- Sound files are fetched with everything else. Fetching them only when they are first needed, for phones, comes with #146.
- A renamed artist goes up again, as `drive` cannot rename yet.
