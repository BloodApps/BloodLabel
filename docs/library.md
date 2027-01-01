# The library: files and folders

The package `library` keeps artists, songs and versions in plain folders on the user's disk. Other programs can read them, and the user can edit them by hand.

This page describes format versions 1 and 2. Version 2 is only for the version files of songs that are not from Suno, and for artists with details about a member. Where it says "the app", it means the app through this package.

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
    logo.png                      optional, shown beside the artist
    songs/
      Paper Boats/                one folder per song
        song.json
        lyrics.txt                optional, no file means no lyrics
        cover.png                 optional
        suno-order.json           only while it is open whether Suno made songs, see "Orders at Suno"
        visual-orders/            only while images or videos are ordered, see "Orders for images and videos"
        versions/
          <id>.json               one small file per version
          <id>.wav, .mp3, .flac, .aiff, .ogg or .opus   the sound of that version, optional for Suno
          .trash/                 see "Trash"
        references/
          A mood/                 one folder per reference track, see "`references/<name>/reference.json`"
            reference.json
            sound.wav             only for an added file, or .mp3, .flac, .aiff, .ogg or .opus
          .trash/
        .trash/                   sounds that were replaced
      .trash/
    releases/
      Small Fires/                one folder per single, EP or album
        release.json
        cover.png                 optional
      .trash/
  .trash/
  .bloodlabel-tmp/                unfinished writes, only the app uses it
  .bloodlabel.lock                empty, keeps two running apps apart
```

- A folder in `<library>` is an artist if it holds `artist.json`. A folder without `artist.json` but with a `songs` folder is reported as a problem. Other folders and files are ignored, so the library can share a folder with other things.
- Every folder in `songs` is a song. One without `song.json` is reported as a problem.
- The same holds for `releases` and `release.json`.
- Names that start with a dot are ignored, and so are file names that are not valid UTF-8.
- Extra files in an artist, song or release folder stay where they are. They move with the folder.

## Text files

All text is UTF-8 without a byte order mark. The `.json` files are indented and end with a new line. Each holds `format`, the version of its format: `1`, or `2` for a version file that is not from Suno and for an `artist.json` with details about a member.

A key without "required" can be missing and then has the default. A value of the wrong type makes the file damaged.

### `artist.json`

| Key | Value | Default |
|---|---|---|
| `format` | `1`, or `2` with details about a member | required |
| `name` | the name, any text | required |
| `kind` | `"band"` or `"solo"` | `"solo"` |
| `bio` | text | `""` |
| `members` | list of members, see below | `[]` |
| `style` | the genre, any text | `""` |
| `main_style` | how the music sounds; a new song without a style of its own starts with it | `""` |
| `voice` | how the voice sounds | `""` |
| `voice_id` | id of a voice in the user's Suno account, or `null` | `null` |
| `writing_rules` | list of texts, one rule each | `[]` |
| `colours` | list of colours such as `"#e0483e"`, the main one first | `[]` |

A member has these keys. Only `name` is required.

| Key | Value | Default |
|---|---|---|
| `name` | the name, any text | required |
| `role` | what the member does, any text, for example `"Drums"` | `""` |
| `story` | who the member is | `""` |
| `voice` | how the voice sounds, in your own words | `""` |
| `vocals` | `"female"` or `"male"` | missing |
| `tone` | `"airy"`, `"deep"`, `"rough"`, `"bright"` or `"soft"` | missing |

The last four are details. A key that says nothing is not written. A file that holds one of them has format 2, so an older app leaves the artist alone and reports the file as Newer. A file without them has format 1.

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
| `id` | `"song-"` and a random UUID, which releases keep. The app gives it when the song is put in a release for the first time | not written |
| `state` | `"draft"`, `"in_progress"`, `"ready"`, `"kept"` or `"released"` | `"draft"` |
| `idea` | what the song is about, as the user wrote it | `""` |
| `style` | the style prompt for Suno | `""` |
| `model` | the Suno model, empty for Suno's default | `""` |
| `settings` | object with other settings for Suno, stored as they are | `{}` |
| `chosen_version` | id of the version to keep, from any source, or `null` | `null` |
| `sound_format` | `"wav"` or `"mp3"`: which file is used while Suno's download is there in both, or `null` for WAV first | `null` |
| `credits` | list of `{"name": "...", "role": "..."}` | `[]` |
| `featured` | further artists of the song, for "feat.", as a list like `credits`. Each is kept by name, whether or not there is an artist of that name in the library | `[]`, and the key is not added while empty |
| `ai_use` | who made `lyrics`, `music` and `voice`: `"human"`, `"ai"`, `"both"` or `null` for unknown | all `null` |
| `liked` | `true` if the user likes the song | `false`, and the key is not added while `false` |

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
  "sound_format": "wav",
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

### `release.json`

A single, an EP or an album: songs of one artist put together.

| Key | Value | Default |
|---|---|---|
| `format` | `1` | required |
| `title` | the title, may be empty | required |
| `kind` | `"single"`, `"ep"` or `"album"`. A label only: nothing counts the songs against it | required |
| `planned` | when it is meant to come out, such as `"2027-03-01"`, any text, not checked | `""` |
| `songs` | the `id` of the songs, in their order | `[]` |

An id without a song stays in the list: the song can be in the trash and come back. If a song folder was copied by hand, two songs have the same id, and a release means the first of them in the list of songs.

The folder of a release is named after its title, like the folder of a song. The cover is `cover.png`.

### `versions/<id>.json`

A version has one of three sources. The file has the name of the version's id, otherwise it is reported as damaged.

| Source | `source` | The id | Where the sound is |
|---|---|---|---|
| Suno | not written | `suno_id`, the id of the song at Suno | `versions/<id>.wav` or `.mp3`, Suno's download; only a link while there is none |
| FL Studio | `"fl_studio"` | `id`, `fl-` and a random UUID | `versions/<id>.wav`, `.mp3`, `.flac`, `.aiff`, `.ogg` or `.opus` |
| Own file | `"file"` | `id`, `file-` and a random UUID | `versions/<id>.wav`, `.mp3`, `.flac`, `.aiff`, `.ogg` or `.opus` |

| Key | Value | Default |
|---|---|---|
| `format` | `1` for Suno, `2` for the other sources, `3` with a marked part or a heart in `comments` | required |
| `suno_id` | Suno only: the id of the song at Suno | required for Suno |
| `id` | other sources only: the id of the version, made by the app | required for them |
| `source` | `"fl_studio"` or `"file"`, missing for Suno | |
| `name` | a name the user gave, may be empty | `""` |
| `made_at` | when it was made, such as `"2026-01-31T18:00:00Z"` | `""` |
| `rating` | `1` to `5`, or `null` for not rated | `null` |
| `seconds` | how long it is, in whole seconds, or `null` for unknown | `null` |
| `comments` | list of `{"at_ms": 42500, "text": "..."}`: what the user wrote to a moment of this recording, in the order of the time. `at_ms` counts milliseconds from the start. A comment on a part also has its end, `until_ms`, and one with a heart has `"loved": true`. With a heart the text may be empty. What a comment does not say is not written | `[]`, and the key is not added while empty |

```json
{
  "format": 1,
  "suno_id": "11111111-2222-4333-8444-555555555555",
  "name": "The quiet one",
  "made_at": "2026-01-31T18:00:00Z",
  "rating": 4,
  "seconds": 187
}
```

```json
{
  "format": 2,
  "id": "file-0b6f7a52-93c4-4d8e-9a1b-2f5c7e8d9a01",
  "source": "file",
  "name": "Kitchen recording",
  "made_at": "2026-01-31T18:00:00.000Z",
  "rating": null,
  "seconds": null
}
```

An id has 1 to 100 letters without accents, digits, `-` or `_`. Ids that begin with `file-` or `fl-` are never from Suno, so the id in `chosen_version` alone says where to look for the sound.

The app gives a new version from FL Studio or from a file an id that no other version anywhere has, and notes in `made_at` when it was added. Libraries written before have numbers such as `file-1`; they stay as they are.

A comment belongs to the version it was written on, because the same second is another place in another take. It goes to the trash and comes back with its version.

A song can have many versions. Their names may be the same, and the title belongs to the song: the id alone tells the files apart.

In a version file of format 1, `source` and `id` mean nothing, and a `seconds` that is no whole number is left as it is. Before format 2 they were unknown keys.

A Suno version is its id, from making a song in the app or from a link that the user gives (`Library.add_suno_version`, or `Library.add_linked_song` for a new song; `holder_of_suno` names the song that has an id already). Sound is kept only from Suno's own download, because Suno allows nothing else. The page of the version at Suno is `https://suno.com/song/<suno_id>`.

Sound from FL Studio or from a file of the user belongs to the user. It is copied into `versions`, and the original is never changed.

### `references/<name>/reference.json`

A reference track is what a song should sound like: a link, or a copy of a sound file. It is not a version. The state, the length, the downloads and `chosen_version` never look at it. The folder is named after the reference, see "Folder names".

| Key | Meaning | Without it |
|---|---|---|
| `name` | a name, may be `""` | required |
| `link` | an address that begins with `https://`, left out for an added file | `""` |
| `added_at` | when it was added | `""` |

A reference without `link` has its sound in `sound.<ending>` in the same folder. The original file is copied and never changed. Removing a reference moves its folder to `references/.trash/`.

### `lyrics.txt`

Only the lyrics, exactly as written.

### Orders at Suno

Making songs at Suno costs credits, so the app writes down what was asked for before it sends it. `suno-order.json` in the song folder holds it, from the user's yes until Suno has named the new songs. The package `suno` makes and reads the text, the library only keeps it (`Library.save_order`, `order`, `remove_order`). A song has one order at most: a second one is refused, because the first may have cost credits.

"Create music" keeps what its two pages ask in `idea`, `style`, `model`, `lyrics.txt`, `title` and these keys of `settings`. A key that has nothing to say is not written.

| Key in `settings` | Value |
|---|---|
| `mood` | `"dreamy"`, `"uplifting"`, `"dark"`, `"calm"` or `"wild"` |
| `singer` | the name of the member who sings |
| `vocal_gender` | `"female"` or `"male"`, as that member's `vocals` |
| `weirdness` | a number from 0 to 1, how far Suno may stray from the usual |
| `style_influence` | a number from 0 to 1, how closely Suno follows the style |
| `lyrics_by` | `"me"` when the user writes the lyrics |
| `instrumental` | `true` for a song without lyrics |
| `negative_style` | what the song should stay away from |

Two keys of `settings` belong to this:

| Key in `settings` | Value |
|---|---|
| `suno_waiting` | list of the ids of the songs that Suno was asked for and is still making |
| `suno_failed` | object that holds, for each version that Suno could not make, its id and Suno's words |

`Library.state_of` works the state of a song that is made with Suno out from its files, so that it is the same after a restart. The first rule that fits wins:

1. A released song stays `"released"`.
2. With a `suno-order.json` or ids in `suno_waiting` it is `"in_progress"`.
3. With a chosen version it is `"kept"`.
4. With a version that did not fail it is `"ready"`.
5. Else it is a `"draft"`.

### Orders for images and videos

Making an image or a video costs money or credits, so the app writes the order down before it sends it: `visual-orders/<id>.json` in the folder of the artist, song or release it is for. The package `visuals` makes and reads the text, the library only keeps it (`Library.keep_visual_order`, `visual_orders`, `remove_visual_order`). There can be many at once. A change names the text it replaces, so that two apps never send the same order. A file that cannot be read is listed with an empty text, because it may be an order that was paid.

## Pictures and sound

Pictures are PNG. The logo of an artist is `logo.png`; without one, an app shows the initials of the name on the first of `colours`. Removing the logo deletes this copy, not the file it was added from.

Suno's download is WAV or MP3. Own files and versions from FL Studio can also be FLAC, AIFF, OGG Vorbis or Opus. The app checks only how the file begins, so a WAV file in the RF64 form, for more than 4 GB, is refused. If both a `.wav` and an `.mp3` file of the same name exist, the `.wav` counts, except where `sound_format` names the other one for Suno's download.

Every version keeps its sound in `versions`, whatever is chosen, so choosing again needs no download. A version from Suno can have its download as WAV, as MP3 or as both, and `sound_format` says which one of the version that stands for the song is used. A download that replaces one of the same format takes its place in one step, and a copy of the old one is kept in the `.trash` folder of the song: nothing is deleted, because a download can cost money.

Libraries written before keep the download in `song.wav` and `song.mp3` of the song. Those belong to `chosen_version`, or to the version that stands for the song while none is chosen, and they are read from there. When the user chooses another version or takes the choice back, and before a version is added, deleted or brought back, the app moves them to `versions/<id>.wav` and `.mp3` of the version they belong to. Anyone who changes `chosen_version` in such a song by hand has to move them, too.

## What a list shows

`Library.about` tells for each song where it comes from, whether its sound is on the computer, and the format, length and size of it. It goes by the chosen version, or by the last one of the list of versions while none is chosen.

- The source follows from the id, so it is known even when the version file is gone.
- Format and length are read from the first bytes of the sound, not from its name. Nothing is stored for them, so a file that the user replaces by hand shows correctly.
- The length of an MP3 file without a count of frames is worked out from its size and first bit rate. Files that change the bit rate and do not say how many frames they have show a wrong length.
- A sound that is there but cannot be read is shown with its size only. A problem with one song never hides the others.
- While there is no sound, the length is the `seconds` of the version, if the app noted it. For a Suno song it can note what Suno says.

## What a sound file says about itself

`read_tags` reads title, artist and cover from a sound file: ID3 in MP3, WAV and AIFF, the comments of FLAC, OGG Vorbis and Opus, and the text chunks of WAV and AIFF. It is what the app proposes when a file is added, and the user can change it. Nothing is written to the file. A cover becomes a PNG of at most 1200 pixels wide and high; what cannot be read is left out.

## Adding a file as a new song

- `look_into(path)` says what a file is before it is added: format, size, length and what the file says about itself. It refuses a file that is no sound the app plays, one without a length (cut off or broken), one over 256 MiB (MP3: 64 MiB) and one over 20 minutes. These are the limits of the player.
- `Library.add_own_song` creates the song, copies the sound and writes the cover. If a step fails, for example on a full disk, the new song is removed again, not moved to the trash.
- `Library.holder_of(path)` names a song that holds the same bytes, so that the app can say so before a file is added twice.

## Folder names

The name of an artist or the title of a song is in the `.json` file. The folder name is made from it and is only a label:

1. `/ \ : * ? " < > |` and control characters become `_`. Umlauts, other scripts and emoji stay.
2. Dots and spaces at both ends are removed.
3. The name is cut to 100 bytes, never inside a character.
4. If nothing is left, the folder is called `Unnamed`.
5. If the name is taken, ` (2)`, ` (3)` and so on is added. An existing folder is never replaced, unless it is empty.

So `AC/DC?` becomes `AC_DC_`, and `..` becomes `Unnamed`. Renaming in the app changes the `.json` file first and the folder second. Renaming a folder by hand is allowed and does not change the name in the app.

`Library.copy_artist` copies an artist under a new name. The copy has the same `artist.json` except the name, the picture and other files in the artist folder. Songs and releases stay with the original, so the copy starts with an empty `songs` folder. Names that start with a dot and links are left out. The original is not changed. If the folder name is taken, the copy gets ` (2)` and so on, like a new artist.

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
- a release into `<artist>/releases/.trash/<number>/`, without its songs
- a version into `<song>/versions/.trash/<number>/`, together with its sound

A sound that a new download replaces is kept in `<song>/.trash/<number>/`. The app does not list it there; the name of the file is the id of its version.

The highest number was deleted last. Undo moves it back. If the name is taken by then, an artist, song or release gets ` (2)`; a version with the same id is refused. If the sound of a deleted Suno version was downloaded again since, Undo keeps the newer file and leaves the older one in the trash. Because the trash of an artist's songs lies in the artist's folder, undo still works after the artist was renamed.

An app that knows only format 1 brings back only the `.json` file when it undoes the deletion of a version that has its own sound. The sound stays in the same numbered folder of the trash; move it back by hand. The same goes for the download of a Suno version in an app written before downloads moved to `versions`, which also does not find it there.

To undo by hand, move the folder back. Nothing empties the trash by itself.

The trash page shows the deleted artists, the deleted songs of the artists who are not deleted, and the deleted versions of their songs (`Library.trashed_versions`). A song that was deleted before its artist stays in the artist's folder and shows again when the artist is back. Replaced sounds are not on the page.

Deleting for good (`Library.purge`) removes one numbered folder with everything in it and cannot be undone. It first moves the folder into `.bloodlabel-tmp` in one step, so that the trash never holds half of it. A link inside is removed itself, never what it points to. Nothing outside of the library changes, and nothing at Suno. A number of the trash is used again once it is the highest free one, so the app checks that the folder is still the one it showed. To free the space of what the page does not show, delete the `.trash` folders in a file manager.

## Crashes and a full disk

- Everything new is first written completely into `.bloodlabel-tmp`, forced to the disk, and then moved to its place in one step. So a file holds either the old or the new content, and a new artist or song is there completely or not at all. A full disk is noticed before anything changes.
- After a crash, `.bloodlabel-tmp` can hold leftovers. The app deletes this folder when it opens the library, unless another app is writing right now.
- Renaming takes two steps. After a crash in between, the new name is saved and the folder still has the old one.
- A new version with sound puts the sound in place first and its `.json` file second. Deleting moves the `.json` file first. After a crash in between, a sound can lie in `versions` without a version. The app does not show it, and never gives its id to another version.
- A download is in its place before `chosen_version` names its version. A `song.wav` of a library written before moves to its version in one step, so a crash loses no sound and gives none to another version.
- If the app runs twice, each change waits until the other app has finished its own. The apps lock `.bloodlabel.lock` for that. The system ends the lock when an app crashes, so a file that is still there blocks nothing. Do not delete it while the app runs.
- Some network disks have no locks. There, leftovers in `.bloodlabel-tmp` stay until you delete them, and of two changes to the same file in the same instant one can be lost.

Files are readable for all users of the computer (mode 0644), unless the folders above forbid it.

## Changing the format

- A new key at the top level that may be missing does not raise `format`. Older apps keep it.
- Anything else does: a new key in `members`, `credits` or `ai_use`, a new allowed value, or a new meaning. Older apps then report the file as Newer and leave it alone.

Version 2 added versions from FL Studio and own files, and later the details about a member. Only their version files and those `artist.json` files have it, so a library with Suno songs alone and without such details is still in version 1, and nothing had to be converted. Version 3 added the end and the heart of a comment. Only version files with such a comment have it, and they go back once it is removed.

An app that knows only version 1 reports the new files as Newer. It reads a `chosen_version` such as `file-1`, finds no sound for it, and can lose nothing.
