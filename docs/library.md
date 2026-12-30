# The library: files and folders

The package `library` keeps artists, songs and versions in plain folders on the user's disk. Other programs can read them, and the user can edit them by hand.

This page describes format version 1. Where it says "the app", it means the app through this package.

## Where it is

The library is one folder, and the caller says which. `library.default_folder` gives the default, `BloodLabel` in the user's music folder, for example `~/Music/BloodLabel`. It is told the home folder and the text of `user-dirs.dirs`, where Linux desktops keep the place of the music folder, because this package does not read the user's environment itself.

`Library.create` makes the folder on the first start. `Library.open` fails if the folder is missing, instead of starting an empty library, because the disk may only be unplugged.

Planned for the app (#8): it finds the default this way, lets the user choose another folder and remembers it. Choosing another folder does not move the old one.

The library folder is never inside the source code repository.

## Layout

```
<library>/
  Mira Muster/                    one folder per artist
    artist.json
    picture.png                   optional
    songs/
      Paper Boats/                one folder per song
        song.json
        lyrics.txt                optional, no file means no lyrics
        cover.png                 optional
        song.wav or song.mp3      optional, the sound of the chosen version
        versions/
          <Suno id>.json          one small file per version, no sound
          .trash/                 see "Trash"
        .trash/                   sounds of versions that were chosen before
      .trash/
  .trash/
  .bloodlabel-tmp/                unfinished writes, only the app uses it
  .bloodlabel.lock                empty, keeps two running apps apart
```

- A folder in `<library>` is an artist if it holds `artist.json`. A folder without `artist.json` but with a `songs` folder is reported as a problem. Other folders and files are ignored, so the library can share a folder with other things.
- Every folder in `songs` is a song. One without `song.json` is reported as a problem.
- Names that start with a dot are ignored, and so are file names that are not valid UTF-8.
- Extra files in an artist or song folder stay where they are. They move with the folder.

## Text files

All text is UTF-8 without a byte order mark. The `.json` files are indented and end with a new line. Each holds `format`, the version of its format, now `1`.

A key without "required" can be missing and then has the default. A value of the wrong type makes the file damaged.

### `artist.json`

| Key | Value | Default |
|---|---|---|
| `format` | `1` | required |
| `name` | the name, any text | required |
| `kind` | `"band"` or `"solo"` | `"solo"` |
| `bio` | text | `""` |
| `members` | list of `{"name": "...", "role": "..."}` | `[]` |
| `style` | how the music sounds | `""` |
| `voice` | how the voice sounds | `""` |
| `voice_id` | id of a voice in the user's Suno account, or `null` | `null` |
| `writing_rules` | list of texts, one rule each | `[]` |
| `colours` | list of colours such as `"#e0483e"`, the main one first | `[]` |

```json
{
  "format": 1,
  "name": "Mira Muster",
  "kind": "solo",
  "bio": "Sings about harbours she has never seen.",
  "members": [],
  "style": "slow folk pop, piano",
  "voice": "low and calm",
  "voice_id": null,
  "writing_rules": [
    "Short lines",
    "No rhymes on names"
  ],
  "colours": [
    "#1f3a5f",
    "#e0483e"
  ]
}
```

### `song.json`

| Key | Value | Default |
|---|---|---|
| `format` | `1` | required |
| `title` | the title, may be empty | required |
| `state` | `"draft"`, `"in_progress"`, `"ready"`, `"kept"` or `"released"` | `"draft"` |
| `idea` | what the song is about, as the user wrote it | `""` |
| `style` | the style prompt for Suno | `""` |
| `model` | the Suno model, empty for Suno's default | `""` |
| `settings` | object with other settings for Suno, stored as they are | `{}` |
| `chosen_version` | `suno_id` of the version to keep, or `null` | `null` |
| `credits` | list of `{"name": "...", "role": "..."}` | `[]` |
| `ai_use` | who made `lyrics`, `music` and `voice`: `"human"`, `"ai"`, `"both"` or `null` for unknown | all `null` |

```json
{
  "format": 1,
  "title": "Paper Boats",
  "state": "kept",
  "idea": "Two children race paper boats and one gets away",
  "style": "slow folk pop, piano, rain",
  "model": "",
  "settings": {
    "instrumental": false,
    "weirdness": 0.4
  },
  "chosen_version": "11111111-2222-4333-8444-555555555555",
  "credits": [
    {
      "name": "Mira Muster",
      "role": "artist"
    }
  ],
  "ai_use": {
    "lyrics": "both",
    "music": "ai",
    "voice": "ai"
  }
}
```

### `versions/<Suno id>.json`

| Key | Value | Default |
|---|---|---|
| `format` | `1` | required |
| `suno_id` | the id of the song at Suno | required |
| `name` | a name the user gave, may be empty | `""` |
| `made_at` | when Suno made it, such as `"2026-01-31T18:00:00Z"` | `""` |
| `rating` | `1` to `5`, or `null` for not rated | `null` |

```json
{
  "format": 1,
  "suno_id": "11111111-2222-4333-8444-555555555555",
  "name": "The quiet one",
  "made_at": "2026-01-31T18:00:00Z",
  "rating": 4
}
```

A version is only an id. Its sound is never saved here, because Suno allows keeping sound only from its own download. An id has 1 to 100 letters without accents, digits, `-` or `_`. The file must have the name of its `suno_id`, otherwise it is reported as damaged.

### `lyrics.txt`

Only the lyrics, exactly as written.

## Pictures and sound

Pictures are PNG. The sound is WAV or MP3, whichever Suno's download gave. The app checks only how the file begins. If both `song.wav` and `song.mp3` exist, `song.wav` counts.

The sound always belongs to `chosen_version`. When the user chooses another version, the app moves the sound of the old one into the `.trash` folder of the song. It is never deleted, because a download can cost money. Anyone who changes `chosen_version` by hand has to remove or replace the sound, too.

## Folder names

The name of an artist or the title of a song is in the `.json` file. The folder name is made from it and is only a label:

1. `/ \ : * ? " < > |` and control characters become `_`. Umlauts, other scripts and emoji stay.
2. Dots and spaces at both ends are removed.
3. The name is cut to 100 bytes, never inside a character.
4. If nothing is left, the folder is called `Unnamed`.
5. If the name is taken, ` (2)`, ` (3)` and so on is added. An existing folder is never replaced, unless it is empty.

So `AC/DC?` becomes `AC_DC_`, and `..` becomes `Unnamed`. Renaming in the app changes the `.json` file first and the folder second. Renaming a folder by hand is allowed and does not change the name in the app.

## Editing by hand

- The package keeps no copy in memory: each time the app opens a list or a page, it reads the files again.
- Before a save, the app compares the file with what it had read. If someone changed or deleted the file in between, the save is refused and the app has to read the file again. This check comes right before the new file is put in place. A change in the instant between the two can be lost.
- Unknown keys at the top level of a `.json` file and in `settings` are kept when the app saves. In `members`, `credits` and `ai_use` they are not allowed, and the file is reported as damaged.
- The app rewrites spacing and adds missing keys when it saves.

## Files the app does not touch

These are reported with the path and the reason, and never changed. Everything else still works. The user can still delete the artist, song or version with a file manager.

| Problem | Meaning |
|---|---|
| Missing | an artist or song folder without its `.json` file |
| Damaged | not valid JSON or UTF-8, a required key is missing, a key is there twice, or a value is wrong. The report says where |
| Newer | `format` is higher than this app knows |
| Link | the file or folder is a symbolic link, also a `songs`, `versions` or `.trash` folder. Only the library folder itself may be one |
| Unreadable | the system refused to read it, for example missing rights |

A picture or sound that is a link or a folder counts as not there. The app refuses to replace it.

## Trash

Deleting moves the folder or file, complete, into the `.trash` folder next to it:

- an artist into `<library>/.trash/<number>/`
- a song into `<artist>/songs/.trash/<number>/`
- a version into `<song>/versions/.trash/<number>/`

Choosing another version moves the replaced sound into `<song>/.trash/<number>/`. The app does not list it there, and the file does not say which version it belongs to.

The highest number was deleted last. Undo moves it back. If the name is taken by then, an artist or song gets ` (2)`; a version with the same id is refused. Because the trash of an artist's songs lies in the artist's folder, undo still works after the artist was renamed.

To undo by hand, move the folder back. Nothing empties the trash by itself. To free the space, delete the `.trash` folders in a file manager.

## Crashes and a full disk

- Everything new is first written completely into `.bloodlabel-tmp`, forced to the disk, and then moved to its place in one step. So a file holds either the old or the new content, and a new artist or song is there completely or not at all. A full disk is noticed before anything changes.
- After a crash, `.bloodlabel-tmp` can hold leftovers. The app deletes this folder when it opens the library, unless another app is writing right now.
- Renaming takes two steps. After a crash in between, the new name is saved and the folder still has the old one.
- Choosing another version first moves the old sound to `<song>/.trash/<number>/`, where it stays. After a crash in between, the song may have no sound, but never the sound of another version.
- If the app runs twice, each change waits until the other app has finished its own. The apps lock `.bloodlabel.lock` for that. The system ends the lock when an app crashes, so a file that is still there blocks nothing. Do not delete it while the app runs.
- Some network disks have no locks. There, leftovers in `.bloodlabel-tmp` stay until you delete them, and of two changes to the same file in the same instant one can be lost.

Files are readable for all users of the computer (mode 0644), unless the folders above forbid it.

## Changing the format

- A new key at the top level that may be missing does not raise `format`. Older apps keep it.
- Anything else does: a new key in `members`, `credits` or `ai_use`, a new allowed value, or a new meaning. Older apps then report the file as Newer and leave it alone.
