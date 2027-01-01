# The writer

The package `writer` suggests artists, lyrics and style prompts and changes single parts of them. It has no window: the app calls it.

## Ways to write

| Way | What happens |
|---|---|
| `.Hand` | The user writes. `begin` fails with `ByHand` and nothing is sent |
| `.Claude` | The Claude API with the user's own key. An empty model means the newest Opus that the key lists |
| `.Local` | An OpenAI-compatible server on this computer, such as the local API of BloodRunner (`LOCAL_ADDRESS`). An empty model means the first one it offers |

A Claude subscription cannot be used: Anthropic does not let other apps offer that sign-in.

## One job

```
let job = Writer.begin(way, ask)?     // nothing is sent yet
loop {
    match Writer.next(job)? {         // waits, so call it in a background task
        .Text(piece) => ...           // show it behind what is shown
        .Again { .. } => ...          // clear what is shown, a second attempt follows
        .Done(done) => ...            // done.output, and done.problems to show
    }
}
Writer.tokens(job)                    // used so far, over both attempts
Writer.close(job)                     // always
```

`stop(job)` can be called from another task and ends a `next` that is waiting.

`ask` is one of: an artist from a few words, a song from an idea and an artist, a change to lyrics, a main style for an artist and its genre, or a new version of one title, style, bio or voice.

A change never touches what it was not asked to: the lyrics are cut into parts at lines such as `[Chorus]`, the model returns only the parts it changes, and every other part stays byte for byte.

## Rules for texts

| Text | Rule |
|---|---|
| Title | not empty, one line, at most 256 characters |
| Style | not empty, one line, at most 1,000 characters, no "in the style of", "type beat" and the like |
| Lyrics | not empty, at most 5,000 characters, at least one section mark |
| Voice of an artist | the same as the style |
| Suggested artist | has a kind and writing rules, and members if it is a band |

An answer that breaks a rule, has the wrong form or is cut off is written once more. If it still breaks a rule, `Done` lists the problems; if it cannot be read, the job fails.

**Before anything goes to Suno the app must call `check_song`**, also for texts written by hand. `suno` does not do that itself.

That artists and lyrics are invented is asked for in the prompts (`writer/prompts.blood`). Code cannot check it, and the check of the style finds only the usual phrases, not every real name.

## Key and privacy

- The key is kept by `secrets`, under the account `writer.claude_key`.
- It is sent only to `https://api.anthropic.com`, over HTTPS. A local server never gets it.
- Errors keep a status and the server's short name for the reason, never its message.
- A local address must be `127.0.0.1` or `localhost`, so this way no text leaves the computer.
- With Claude, the idea, the artist and the lyrics go to Anthropic. For a main style that is the name, the words about the band, the genre and the style so far.

## Not tried yet

The tests use fake servers. Nothing was sent to the real Claude API or to a real local model.
