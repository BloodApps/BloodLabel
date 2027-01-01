# The MCP server

`bloodlabel_mcp` lets an AI assistant make a song in FL Studio. It speaks [MCP](https://modelcontextprotocol.io/) over standard input and output, with Blood's own packages `mcp` and `mcp.stdio`. It opens no port and connects to nothing. It is a thin layer over the packages [`flstudio`](flstudio.md) and [`score`](score.md), and the app does not need it.

**State:** first version. All tools have run against the fake FL Studio only, not yet against the real one. It works on Linux, with FL Studio under Wine.

## Setting it up

1. Start FL Studio once so that it has settings, then close every FL Studio.
2. Build the server and set FL Studio up, which installs the script that [flstudio.md](flstudio.md#what-changes) describes:

   ```sh
   blood=$(./setup.sh)
   export PATH="$blood:$PATH"
   blood build bloodlabel_mcp.main -o build/bin/bloodlabel_mcp
   build/bin/bloodlabel_mcp setup
   ```

3. Put at least one template into `templates/` in BloodLabel's data folder, normally `~/.local/share/bloodlabel/templates`. A template is a `.flp` with the channels that a song needs, each with its sound already chosen, and without a title in Options > Project info.
4. Connect the assistant. With Claude Code:

   ```sh
   claude mcp add bloodlabel -- "$PWD/build/bin/bloodlabel_mcp"
   ```

`--read-only` after the path offers only `score_format`, `check_score` and `status`. With several FL Studios, add `--fl` and the Wine prefix or `FL64.exe` that you mean. `bloodlabel_mcp remove` takes the script out of FL Studio again.

## Tools

| Tool | Changes | What it does |
|---|---|---|
| `score_format` | no | describes the [score format](score.md), with an example |
| `check_score` | no | checks a score, says how long it is and counts the notes |
| `status` | no | FL Studio's state and the templates |
| `read_project` | no | tempo, patterns and channels of the open copy |
| `open_template` | yes | starts FL Studio on a new copy of a template |
| `build_song` | yes | tempo, one pattern as long as the song, volume and pan of the channels |
| `write_notes` | yes | prepares the notes of one channel for the piano roll |
| `save_and_close` | yes | saves in pattern mode and closes FL Studio |
| `render_song` | yes | renders the saved copy to WAV and measures it |

## Making a song

Ask for example: "Make a calm 16-bar beat from my template `beat.flp`, with my channels Kick and Bass." The assistant reads the format, writes a score, opens the template and builds the song.

**You still have to press keys.** FL Studio lets no script put notes into the piano roll by itself. After each `write_notes`, check that the title of the piano roll names the right channel, then run the prepared script in the piano roll that is shown: the first time since FL Studio started, menu > Tools > Scripting > BloodLabel notes, then Ctrl+Alt+Y for each further channel. Tell the assistant when it is done.

## What it protects

- It opens only files of the `templates` folder, by name, and works on a copy. The template stays as it is.
- It drives only an FL Studio that it has started itself, as `flstudio` does.
- A score is limited in size, length and number of notes, and unknown keys or arguments are refused. Two tracks for the same channel are refused too.
- `render_song` says so when the copy was not saved with `save_and_close`, for example because you closed FL Studio yourself.
- The assistant, and with it the company that runs it, gets to see the file names of your templates and the names of the channels and patterns of the open copy. It does not get paths, window titles or the list of your plugins.
- Names that come from a project can hold any text. The server tells the assistant that they are data, but cannot make sure that it treats them so. `--read-only` opens no project, so no names reach the assistant apart from those of the templates.

## Not there yet

- The sections of a song are one long pattern, not arranged in the playlist.
- It chooses no sounds: they come from the template.
- The last change cannot be undone. Each `open_template` starts from a new copy.
- No skills for music theory yet.
- A channel with no notes in the score keeps whatever the template has in that pattern.
