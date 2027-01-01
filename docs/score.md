# The score

A score describes a song in a few numbers: the tempo, the sections, and for every channel of an FL Studio template the notes that it plays. An AI assistant or the writer makes it, the [FL Studio connection](flstudio.md) builds a project from it. The same score gives the same song again, and it can be checked without FL Studio.

The package is `score`. `score.parse(text)` reads a score and checks it. A wrong score is refused, and `Wrong.message` says where and why, for example `tracks[0].parts[0].notes[2].key: must be from 0 to 131`.

## Format

JSON, at most 1 MiB. A key that is not listed here is an error.

| Key | Value |
|---|---|
| `title` | 1 to 128 bytes |
| `tempo` | beats per minute, 10 to 999 |
| `beats_per_bar` | 1 to 16. Only sections are counted in bars. |
| `sections` | 1 to 64, in the order in which they play |
| `tracks` | 1 to 32 |

A **section** has `name` (different in each) and `bars` (at least 1). All sections together are at most 1024 beats.

A **track** is one channel of the template:

| Key | Value |
|---|---|
| `channel` | the name of the channel in the channel rack, different in each track |
| `volume` | 0 to 1, optional. Without it the channel keeps the volume of the template. |
| `pan` | -1 (left) to 1 (right), optional |
| `parts` | the notes, at most 256 parts |

A **part** plays in one section:

| Key | Value |
|---|---|
| `section` | the name of a section |
| `every` | optional: the notes start again every so many beats, to the end of the section. At least 0.03125. |
| `notes` | the notes of the part |

A **note**:

| Key | Value |
|---|---|
| `at` | the beat where it starts, from the start of the part. 0 is the first one. |
| `len` | how many beats it lasts, at least 0.03125 |
| `key` | MIDI number 0 to 131. 60 is middle C, which FL Studio calls C5. |
| `vel` | how hard it is played, 0 to 1, optional (0.8) |

A note ends inside its part: before `every`, or before the end of the section. A score has at most 20000 notes, counted with every repetition.

## Example

An invented song. It is `score.EXAMPLE` in the code, and a test checks it.

```json
{
  "title": "Paper Lanterns",
  "tempo": 96,
  "beats_per_bar": 4,
  "sections": [
    { "name": "intro", "bars": 4 },
    { "name": "verse", "bars": 8 }
  ],
  "tracks": [
    {
      "channel": "Kick",
      "volume": 0.8,
      "parts": [
        { "section": "verse", "every": 4, "notes": [
          { "at": 0, "len": 0.5, "key": 60 },
          { "at": 2.5, "len": 0.5, "key": 60, "vel": 0.6 }
        ] }
      ]
    },
    {
      "channel": "Snare",
      "parts": [
        { "section": "verse", "every": 4, "notes": [
          { "at": 1, "len": 0.5, "key": 60 },
          { "at": 3, "len": 0.5, "key": 60 }
        ] }
      ]
    },
    {
      "channel": "Bass",
      "volume": 0.7,
      "parts": [
        { "section": "verse", "every": 16, "notes": [
          { "at": 0, "len": 3.5, "key": 45 },
          { "at": 4, "len": 3.5, "key": 41 },
          { "at": 8, "len": 3.5, "key": 48 },
          { "at": 12, "len": 3.5, "key": 43 }
        ] }
      ]
    },
    {
      "channel": "Keys",
      "volume": 0.6,
      "pan": -0.2,
      "parts": [
        { "section": "intro", "every": 8, "notes": [
          { "at": 0, "len": 4, "key": 57 },
          { "at": 0, "len": 4, "key": 60 },
          { "at": 0, "len": 4, "key": 64 },
          { "at": 4, "len": 4, "key": 53 },
          { "at": 4, "len": 4, "key": 57 },
          { "at": 4, "len": 4, "key": 60 }
        ] }
      ]
    }
  ]
}
```

## Not in the format yet

Swing, automation, effects on the mixer, tempo changes, and which mixer track a channel goes to. They stay as the template has them.
