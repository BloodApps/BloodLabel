# The connection to Suno

BloodLabel uses the user's own Suno account through [Suno's official MCP server](https://suno.com/mcp). It needs no key and spends the credits of the user's plan. Unofficial "Suno API" services and browser cookies are not used, because they risk the account.

**State:** everything below works against a fake server. A test with the real Suno (#27) worked for sign-in, credits, plan, voices, making two songs and repeating that order without paying again. Playing inside the app does not work, and a download that costs a credit has not been tried.

| Works against the fake server | Function of `suno.Suno` |
|---|---|
| Sign in through the browser, stay signed in, sign out | `sign_in`, `state`, `sign_out` |
| Credits, downloads, plan, models | `account` |
| The user's voices | `voices` |
| Make two songs, without paying twice | `create` with an `Order` |
| Follow songs | `wait`, `song` |
| Read a link to a song, and look up a short `suno.com/s/` link | `page_link`, `resolve` |
| Download as MP3 or WAV, and spend a download credit only after a yes | `download`, `accept`, `save`, `save_telling` (says how far it is) |
| What an image or a video costs, order it without paying twice, follow it | `visual_price`, `make_visual`, `visual_job` |
| Download a finished image or video | `visual_file`, `save` |

**Listening:** `song_url` is a web page and not a sound file. Suno's stream address answered our sign-in with 403, so the app cannot stream a song. To listen, the app opens the song's page in the browser, which the owner chose on 2026-12-30 over downloading first. Downloading stays an extra and can cost a download credit.

**Credits:** the app shows how many credits are left in the settings and, after a sign-in there, at the first start. It asks when the settings are opened while somebody is signed in, and when a sign-in or an order ends there, never when the app starts. If Suno does not say the number, the line only says that Suno is connected.

**Links:** `page_link` reads `suno.com/song/<id>`, `/embed/<id>` and `/s/<code>` without asking anybody. Only a short link is looked up: `resolve` reads where Suno redirects it, without following and without a token. Suno's embed player is a web page, and the app has no web view, so it cannot play inside the app.

**WAV and MP3:** the user chooses the format at the song. Suno describes its download credit as unlocking a song, so the other format of the same song should cost nothing more; this has not been tried with the real Suno. The app does not rely on it: `download` never spends, and if Suno asks for a credit again, the app asks the user again.

## Using it

A program provides `{ secrets.Host, web.tls.Blood, suno.Browser.System, suno.Suno.Live(suno.Site.suno()) }` (`web.tls.Client` in place of `web.tls.Blood` if it provides `std.sys.Host`) and needs the caps `[.Clock, .Fs, .Net, .Process, .Random]`. To run, it needs these packages: Ubuntu `ca-certificates libsecret-1-0 xdg-utils`, Arch `ca-certificates libsecret xdg-utils`.

- **Call from a background task.** Calls wait for the network, `sign_in` up to 5 minutes. `state` never waits for the network. `stop` ends everything that waits.
- **Show `State`.** With `SigningIn { opened: false }`, no browser started: show the address. With `SignedIn { kept: Memory }`, the sign-in ends with the app: say so. With `SignedOut { keyring: Some(Locked) }`, the user should unlock the keyring. The next call tries again.
- **Make an `Order`, save it, then call `create`.** Remove the saved order once you have the ids or a refusal.
- **`Unknown` means that Suno may have made the songs.** Send the same `Order` again, never a new one.
- **`OrderTooOld` means that nothing was sent.** Suno may have forgotten the order, and sending it could cost credits again. Show the user's library at Suno instead.
- **Ask before `accept`.** `download` never spends a credit. When it answers `NeedsCredit`, ask the user, then pass the offer on. If the answer to `accept` gets lost and Suno still wants a credit, a new offer comes back. The new question must say that the first credit may already be spent. If the second look fails too, `accept` fails with what happened to the yes (for example `Lost`), so a refusal it reports is always about the yes itself.
- **`RateLimited`** is never repeated by itself. Wait `wait_s` seconds.

## How it works

**Sign-in** follows OAuth 2.1. The app reads Suno's metadata, registers itself, opens the browser and waits on `http://127.0.0.1:<port>/callback`, with a new port each time. A callback counts only with the right `state`, and it must name the server that was asked. The code works only together with a secret (PKCE) that never leaves the app. SHA-256 for that comes from Blood's `std.crypto`, which nobody has audited. A wrong hash would only make the sign-in fail. When the network is gone as the code arrives, as on a phone that had put the app to sleep, the app tries for about a minute, not counting time it was asleep. It repeats the request only while the server has certainly not seen it, because a code works once.

**Requests** go through the package `web`, sent by `web.tls` with Blood's TLS, see [https.md](https.md). It checks the certificate and the host name. Tokens go only to `suno.com` and its subdomains over HTTPS, and redirects are not followed. A proxy cannot be used.

**Tokens** lie in the system keyring, or only in memory if there is none. They are renewed one minute before they end. A copy of the app that was started twice takes the newer token from the keyring.

**Paying once:** Suno remembers the key of an order for 24 hours and answers a repeated call with the first songs, says its tool description. An `Order` fixes the key and the exact arguments. After a lost, late or unclear answer, `create` sends the same order again, three times at most. Once an attempt is in doubt, a later refusal says nothing about it, so the result stays `Unknown`. After 23 hours an order is not sent any more.

## On a phone

The Android test build signs in, shows the credits, looks up links and opens pages. `android/suno-test/` tries the sign-in against the fake server in an emulator; nobody has signed in to the real Suno on a phone yet.

- **A thread of its own.** Android ends an app whose main thread does not answer, so one worker (`app/phone/`) does everything with Suno, for as long as the process lives. Android's main thread only hands over jobs and takes answers, after each event, and never waits. While an answer is awaited the app asks for pictures, at most 6 minutes after the last touch for a sign-in and 2 minutes for the rest, because Android gives it no other time of its own.
- **The browser** gets only HTTPS addresses, through Android's `ACTION_VIEW`. Android can drop that without telling the app, so the app always shows the address of a sign-in too, with "Open browser" to ask for the page again. A phone cannot copy text yet.
- **Coming back.** The browser calls `http://127.0.0.1:<port>/callback` as on a computer. Android may freeze the app while the browser is in front. The page then keeps loading until the user comes back to BloodLabel, and the text says so. If Android ended the process, the sign-in has to be started again.
- **Another activity** of the same process finds the same worker, with a sign-in that waits, and can cancel it.
- **Tokens** lie in a file in the private folder of the app, sealed with a key of Android's Keystore (`secrets/phone/`), and in no backup.
- **After a fault** on the worker, the app goes on, and everything it waits for from Suno fails until the app is started again. The log gets the number of the fault, never an address, a code or a token.
- **Not built:** downloads and making songs. The app says so, and nothing of it reaches the worker, so a phone spends no credits.

## Images and videos

Images and videos cost Visuals credits, which are not the credits for songs. `visual_price` asks with a dry run and spends nothing. `make_visual` takes a key, and Suno answers a repeated call with the same key with the first job, for 24 hours. Pictures to go by would have to be uploaded to Suno first, which is not built.

The package `visuals_suno` offers the same through the services of `visuals`, which is what the app will use for every provider.

## What is not protected

- A program that runs as the same user can read an open keyring and the memory of the app. Tokens are wiped from memory only where that is easy.
- If the keyring refuses to remove a token at sign-out, `SignedOut.keyring` says why. When Suno has confirmed the sign-out (`revoked`), that token is worthless.

## Not known yet

- Whether a download that costs a credit works with Suno. The test stopped at the question.
- Whether images and videos work with the real Suno. Only the list of models and a dry run for the price were tried, which cost nothing. Which field names the finished files, and where their downloads come from, is not confirmed.
- Whether sign-out and renewing the token work with Suno.
- Whether `resolve` works with Suno. It has only met the fake server.

## Limits from Suno's terms

Suno describes its MCP server for AI assistants. Its [terms](https://suno.com/terms) neither allow nor forbid a desktop app of one's own. So BloodLabel

- uses only the account of the person who runs it, never shares or pools accounts and never resells;
- gets songs only through Suno's own download;
- is no competing music generator and collects nothing from Suno.

## Trying it

```sh
blood build suno_try.main -o build/bin/suno_try
build/bin/suno_try         # a tour against the fake server, costs nothing
build/bin/suno_try real    # the real Suno with your own account
```

The real test asks for commands one after another: `sign-in`, `credits`, `voices`, `song FILE`, `wait ID...`, `listen ID`, `link ADDRESS`, `download ID mp3|wav FILE`, `sign-out`, `quit`. `song` and `download` can cost something, so they go on only after you type `yes`. `song` keeps the order in `FILE`. If the answer gets lost, the same command sends the same order again.

To check that a repeated order is not paid twice, note the `credits`, send the same `FILE` once more, and compare.

Do not paste addresses, ids, titles, lyrics, voices or your balance into an issue. Error names such as `NotAllowed`, and the status that `listen` shows, are fine.
