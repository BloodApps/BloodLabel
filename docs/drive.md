# Google sign-in and Google Drive

**State:** a design for #133. Only the package `web` exists, see [The move into `web`](#the-move-into-web). Each further pull request below replaces its part with a description of what exists. "Tried" means tried in a scratch copy with Blood 0.0.26 and the system's libcurl. Google's pages were read on 2026-12-31.

The user signs in with Google in the system browser and can then connect Google Drive. The app keeps its files in a visible folder `BloodLabel` and sees only files it made itself (`drive.file`). The sync (#138) and the screens (#142) use the package `drive` and nothing below it. Phones are a task of their own: Google does not accept a 127.0.0.1 callback for Android clients.

## Packages

```
app ──> drive ──> web ──> libcurl          drive_fake   a fake Google on 127.0.0.1, for tests
 │        └─────> secrets ──> keyring      drive_try    a command: tour against the fake, or the real Google
 ├────> suno ───> web, secrets
 └────> writer ─> web, secrets
```

| Package | What it is for | `caps` |
|---|---|---|
| `web` (exists) | Moved out of `suno`: HTTPS through libcurl, opening the browser, the callback address and its page | `[.Clock, .Net, .Process, .Random]`, tests also `[.Env, .Fs, .Scheduler]` |
| `drive` (new) | Sign-in at Google, tokens, files in Drive | `[.Clock, .Fs, .Net, .Process, .Random]`: `.Fs` for the client file and the files that are sent and fetched, the rest passed on from `web`; tests also `[.Env, .Scheduler]` |
| `drive_fake` (new, `drive/fake`) | The fake Google | as `drive`, and `.Scheduler` |
| `drive_try` (new, `drive/try`) | Tries it by hand | as `drive_fake`, and `[.Env, .Stdio]` |
| `suno` | Lost its C code (`ffi`) | unchanged |
| `suno_fake` | Depends on `web` and no longer on `suno` | lost `.Fs` |
| `writer` | Depends on `web` and no longer on `suno` | lost `.Fs` |

## The move into `web`

**Done.** `http.c`, `Transport`, `Request`, `Head`, `TransportError`, `Curl`, `Browser`, the callback and its page moved out of `suno` with their tests. The parts of `suno/oauth.blood` and `suno/site.blood` that Google needs, too, are public in `web`:

| Function | What it does | Fails with |
|---|---|---|
| `exchange` | One request, whole answer | `TransportError`, or `TooLarge` |
| `header` | One header of an answer | never |
| `form` | Encodes a form or a query | never |
| `random_text`, `challenge` | `state`, verifier and its hash (PKCE) | `std.os.Errno` without random numbers; `challenge` never |
| `parse_address` | Checks an address and takes it apart | `TransportError.BadAddress` |
| `wait_for_code` | Waits for the callback | `CallbackError`: `NoListener`, `Refused`, `TimedOut`, `Stopped` |

`suno` translates these errors into its own, and `drive` will do the same. The caller of `wait_for_code` opens the listener. Reading events, sessions and Suno's metadata stayed in `suno`. `Request.post` became `Request.method`, with `.Get` and `.Post`.

**`app/` did not change.** Blood has no alias for a service, but a `bundle` may contain a service or a bundle of another package. These lines in `suno/requests.blood` keep the names that `app/` uses:

```blood
pub bundle Curl = { web.Curl }
pub bundle Browser = { web.Browser }
pub bundle Browser.System = { web.Browser.System }
pub fn Browser.open(url: str) -> bool needs { web.Browser } { web.Browser.open(url) }
```

`app` needs no `Dep` on `web` because it has an `ffi` section of its own; `suno_try`, which has none, needs one. A bundle cannot be implemented by a `layer`, so `suno_fake.Visitor` and the tests of `suno` implement `web.Browser`. #142 can remove the four lines when it changes `app/` anyway: then `suno.Curl` and `suno.Browser` become `web.…` in `app/main.blood` (`main`, `run`), `app/suno_link.blood` (4 functions) and the tests of `app/` that name them, and `app/package.blood` gets `Dep { name: "web", allow_ffi: true, … }`.

**With #130:** Git carries its change of `suno/http.c` over to `web/http.c` by itself (tried). Its `android/build.sh` lists the packages whose `pthread` it removes: `{app,secrets,sound,suno}` must become `{app,secrets,sound,web}`. Whoever merges second does that. `"build/deps/controls"` must stay the last member in `workspace.blood`, because the script looks for it.

**New in `http.c`** (step 3): the methods PUT and PATCH, chosen by a flag and never by text from the caller, through one more allowed option, `CUSTOMREQUEST` (10036). There is no DELETE, so this app cannot delete anything for good. Nothing else is needed: the answer's headers (`Location`, `Range`) already arrive in `Head`, and a large file goes in pieces that fit in memory.

**The page in the browser** is shared as it is. Its headings fit both sign-ins. As it is shown before the tokens arrive, step 2 changes the line for success to "Du kannst dieses Fenster schliessen. BloodLabel zeigt dir, ob alles geklappt hat." and "You can close this window. BloodLabel shows you whether everything worked."

## Interface of `drive`

A program provides `{ web.Curl, web.Browser.System, secrets.Host, drive.Drive.Live(drive.Site.google(client_files)) }`. Tests use `drive.Site.local(port, client_files)`.

```blood
pub struct State { pub access: Access, pub attempt: Option<Attempt> }
pub enum Access {
    Unread,                                        // before the first `load`
    NotSetUp { why: ClientFault },                 // Missing, Unreadable, NotDesktop, Refused (by Google)
    SignedOut { keyring: Option<secrets.Error> },  // why the keyring could not be read
    SignedIn { account: Account, drive: Connection, kept: secrets.Kept },
}
pub enum Connection { Off, On, Ended }             // Ended: Google took the access back, connect again
pub struct Account { pub name: str, pub email: str, priv id: str }   // `Show` prints only "Account"
pub struct Attempt { pub number: u64, pub goal: Goal, pub step: Step }   // the latest one, counted up
pub enum Goal { SignIn, ConnectDrive }
pub enum Step { Starting, InBrowser { url: str, opened: bool }, Finishing, Worked, Failed { why: Error } }
pub enum Reach { ThisDevice, Everywhere }
pub struct Parted { pub revoked: bool, pub keyring: Option<secrets.Error> }
pub struct Entry { pub id: str, pub parent: str, pub name: str, pub folder: bool,
                   pub size: u64, pub modified_ms: i64, pub sha256: str }  // sha256 "" if Google has none
pub struct Folder { pub id: str, pub made: bool }
pub enum Place { New { parent: str, name: str }, Replace { id: str, was: str } }  // was: its last known sha256

pub shareable service Drive {
    fn state() -> State                            // never waits: not for the network, not for the keyring
    fn load()                                      // reads the client file and the keyring; the others do it, too
    fn sign_in() fails { Error }                   // up to 5 minutes
    fn connect() fails { Error }                   // the same with Drive; also works when signed out
    fn disconnect(reach: Reach) -> Parted          // stays signed in
    fn sign_out(reach: Reach) -> Parted
    fn stop_sign_in()
    fn stop()                                      // ends every waiting call of this package, for closing the app
    fn app_folder() -> Folder fails { Error }      // finds or makes `BloodLabel`
    fn folder(parent: str, name: str) -> Folder fails { Error }   // finds or makes
    fn list() -> Vec<Entry> fails { Error }        // everything below the app folder, whole or not at all
    fn upload(path: str, to: Place, told: std.sync.Channel<u64>) -> Entry fails { Error }   // told: bytes so far
    fn download(file: Entry, path: str, told: std.sync.Channel<u64>) fails { Error }        // goes on with a part
    fn bin(id: str) fails { Error }                // to Drive's bin, where Google keeps it for 30 days
}
```

Everything but `state` and the two `stop` functions waits, so call it in a background task. Several calls may run at once. The modal of #142 polls `state()`: it opens when `attempt.number` rises and shows `Worked` or `Failed { why }`. The texts for the errors are the app's, in English and German, as for `suno.Error`.

| `Error` | When |
|---|---|
| `NotSetUp`, `SignedOut`, `NotConnected` | No usable client file; nobody signed in; Drive is `Off` or `Ended` |
| `SignInRefused`, `SignInTimedOut`, `AlreadySigningIn` | As in `suno` |
| `DriveRefused`, `OtherAccount` | Signed in, but the box for Drive was unticked; `connect` came back with another account, nothing changed |
| `NoLibrary`, `Offline`, `Tls`, `TimedOut`, `Lost`, `Stopped`, `BadAnswer`, `Server { status }` | As in `suno` |
| `RateLimited { wait_s }`, `DriveFull` | Still too many calls after waiting; `storageQuotaExceeded` |
| `NotFound`, `NotAllowed`, `Refused { reason }` | 404; the file or the domain does not allow it; Google's short reason, letters and digits only |
| `Changed` | `Replace.was` does not match, or the local file changed while it was sent. Nothing was replaced |
| `Damaged`, `LocalFile` | A download has the wrong checksum, and the part was emptied; the local file cannot be read or written |

No value contains a token, a code, a session address or an e-mail address. `InBrowser.url` contains the client id, `state` and `login_hint`: show it, do not log it.

## The client file

The app passes a list of paths and `drive` reads the first that exists, so that #14 can add a place inside the installed app. The first is `bloodlabel/google-client.json` in the folder for settings (`$XDG_CONFIG_HOME` or `~/.config`), next to `settings.json`. It is the file Google offers for a client of type "Desktop app": `{"installed": {"client_id": "…", "client_secret": "…", …}}`.

- Only `client_id` and `client_secret` are read, at most 16 KiB. The addresses are fixed in the code, so a changed file cannot send a code or a token elsewhere.
- **Without the file** `access` is `NotSetUp { why: .Missing }`, `sign_in` and `connect` fail with `NotSetUp`, nothing is sent, and the rest of the app works. `load` and `sign_in` look again, so no restart is needed. A `web` client is `NotDesktop`. `invalid_client` from Google is `Refused`.
- Google calls the secret [optional](https://developers.google.com/identity/protocols/oauth2/native-app) for the code and for renewals, but developers report [`client_secret is missing`](https://discuss.google.dev/t/desktop-oauth-pkce-exchange-returns-invalid-request-after-successful-loopback-callback-with-no-client-secret/390526) for desktop clients. So it is sent in both requests if the file has one. Google does not treat it as confidential in such apps; PKCE protects the sign-in.

**At Google**, once: a project with the Drive API, a consent screen, and a client "Desktop app". The secret can be downloaded [only when the client is made](https://support.google.com/cloud/answer/15549257?hl=en), and a client that nobody uses for six months is deleted. The app must be "In production": with the status "Testing" every connection to Drive [ends after 7 days](https://developers.google.com/identity/protocols/oauth2). All scopes used here are [non-sensitive](https://developers.google.com/workspace/drive/api/guides/api-specific-auth).

## Sign-in

1. Listen on `http://127.0.0.1:<port>/callback`, open `https://accounts.google.com/o/oauth2/v2/auth` with PKCE (S256), `state` and `access_type=offline`.
   - `sign_in`: `openid email profile`, `prompt=select_account`.
   - `connect`: **all four scopes again**, `prompt=consent`, and `login_hint` if somebody is signed in. [Incremental authorization is not supported for installed apps](https://developers.google.com/identity/protocols/oauth2/native-app), so `include_granted_scopes` is not used.
2. The callback must carry our `state` and `iss=https://accounts.google.com`, which [Google's metadata](https://accounts.google.com/.well-known/openid-configuration) promises.
3. Exchange the code at `https://oauth2.googleapis.com/token`. A code works once, so this is never repeated.
4. Read `scope` of the answer. The user [can untick Drive](https://developers.google.com/identity/protocols/oauth2/resources/granular-permissions): then the sign-in counts, `drive` is `Off`, and `connect` fails with `DriveRefused`.
5. Ask `https://openidconnect.googleapis.com/v1/userinfo` for `sub`, `name` and `email`. An ID token straight from Google [could be trusted without checking its signature](https://developers.google.com/identity/openid-connect/openid-connect), too, but would need a JWT parser. `sub` identifies the account, never the e-mail address.
6. Keep the new tokens, unless the same account already has ones that include Drive and the new ones do not.

**Renewal** happens 60 seconds before the end, one at a time, and once after a 401. `invalid_grant` makes `drive` `Ended` and keeps the account, so that the app can say who has to connect again. This happens when the user takes the access back at Google, after six months without use, or after 100 newer sign-ins ([reasons](https://developers.google.com/identity/protocols/oauth2)).

**Disconnecting:** Google's revoke address ends [all scopes and all tokens of the user for the whole project](https://developers.google.com/identity/protocols/oauth2/native-app), so also the sync on the user's other devices. That is why it is a choice:

| | `ThisDevice` | `Everywhere` |
|---|---|---|
| `disconnect` | Forgets the tokens here and keeps the account. Google is not asked | Revokes, then the same |
| `sign_out` | Forgets tokens and account here | Revokes, then the same |

Staying signed in needs no token: only Drive uses one, and `Everywhere` needs one to revoke. If `Everywhere` cannot reach Google, the tokens are gone here and `revoked` is false: the app then points to the user's Google account. Files in Drive stay in all cases. A cancelled sign-in and `OtherAccount` do not revoke either, for the same reason.

## Token storage

One entry through `secrets`, under the account `https://accounts.google.com`:

```json
{"v":1,"sub":"…","name":"…","email":"…","client":"<client id>","drive":"off|on|ended","access":"…","refresh":"…","expires_s":0}
```

`access` and `refresh` are empty after `disconnect`. An entry of another version, or a damaged one, counts as signed out. Tokens of another `client` do not work with this one: `drive` becomes `ended`. Without a keyring the entry lies in memory and `kept` says so. The client secret, the code, the verifier and upload sessions are never stored.

## Files in Drive

- **Folders:** the app folder carries `appProperties` `bloodlabel=root` and is found by that, so the user may rename or move it. Names are not unique in Drive, so two devices could make it at the same time: after making one the package looks again, uses the oldest and puts its own empty one into the bin. `made: true` tells the sync that the folder is new, so an empty list then does not mean that everything was deleted.
- **Making something without doubles:** the id is [asked for first](https://developers.google.com/workspace/drive/api/reference/rest/v3/files/generateIds) and sent along. After a lost answer the same request is sent again, and 409 means that it had worked.
- **List:** one query over all files the app may see (`trashed = false`, [1000 per page](https://developers.google.com/workspace/drive/api/reference/rest/v3/files/list)), then the tree is built from `parents`. A failed page or `incompleteSearch` fails the whole call, because a partial list would look like deletions.
- **Upload:** always [resumable](https://developers.google.com/workspace/drive/api/guides/manage-uploads). SHA-256 of the file, POST (new) or PATCH (replace) for a session address, then pieces of 8 MiB (a multiple of 256 KiB) read with `std.sys.Fs.read_at`. After every piece the `Range` of the 308 says where to go on, never our own count. After a broken connection `Content-Range: bytes */<size>` asks how far Google is. At the end Google's checksum must equal ours. `Replace` checks `was` before the first and before the last piece; Drive has no locking, so a small gap stays, and Google keeps the older content as a revision for a while. The file keeps its local `modifiedTime`. Tried with 220 MB and a local server: the content arrived whole, with 34 MB of memory at the peak.
- **Going on after a failed call:** sessions stay in memory, so calling `upload` again with the same file and place continues. After a restart of the app the upload starts anew, because a session address works without a token and must not lie on the disk. A 404 (Google keeps a session for a week) starts a new one.
- **Download:** to a path the caller chooses. If a shorter file is there, it goes on with `Range: bytes=N-` and writes with `write_all` in 64 KiB pieces. At the end SHA-256 of the whole file must match (`md5Checksum` if Google has no [SHA-256](https://developers.google.com/workspace/drive/api/reference/rest/v3/files)). The caller moves the finished file into the library under its lock.
- **Trouble:** a broken connection, 429, 5xx and [`rateLimitExceeded`, `userRateLimitExceeded`](https://developers.google.com/workspace/drive/api/guides/handle-errors) are tried again after 1, 2, 4, 8 and 16 seconds plus up to one random second. Progress resets the count. `storageQuotaExceeded` ends at once with `DriveFull`. `stop` closes only this package's requests, not those of `suno` and `writer`.

## The fake Google

`drive_fake` answers on 127.0.0.1 and keeps contents in a temporary folder. It is strict, so that a mistake shows here and not at Google. It has its own server, because the one of `suno_fake` reads whole requests as text. It must answer `Expect: 100-continue`, which libcurl sends with each piece.

| Answers | Refuses |
|---|---|
| Consent page, `token`, `revoke`, `userinfo` | Wrong verifier, redirect address, client or secret, a code used twice, a token without the scope |
| `files`: list with pages, metadata, `generateIds`, make a folder, bin, `alt=media` with `Range` | An unknown or missing parent, an id used twice (409), any DELETE |
| `upload`: start, piece, question for the state | A piece that is no multiple of 256 KiB, starts at the wrong byte or is too long |

- **Visits** in the browser: `Agree`, `UntickDrive`, `Deny`, `OtherAccount`, `WrongStateFirst`, `WrongIss`, `NoIss`, `Never`, `NoBrowser`.
- **Broken connections:** before the work, after the work without an answer, in the middle of a sent piece, in the middle of an answer, silence, less kept than was sent (a smaller `Range`), session gone.
- **Refused and expired tokens:** short life, 401 for the next call, `invalid_grant`, `invalid_client`, everything revoked, no `refresh_token` in the answer. **Limits:** Drive full from a given size on, at the start and in the middle; both rate limit reasons and 429; 500 and 503.
- **Strange answers:** no JSON, too large, redirect, session address on another host, damaged content in a download, `incompleteSearch`, two app folders.

`seen()` lists the requests with `has_token` and `has_secret` only, so that a failing test prints neither. Tests check that no error, state or file outside the keyring contains one. One test sends and fetches 200 MB with several breaks.

## Threats

| Threat | Countermeasure |
|---|---|
| Another program or website calls the callback | `state` (32 random bytes, compared in constant time), exact `Host`, path and method, `iss`, one use, 5 minutes, listening on 127.0.0.1 only |
| Another program catches the code | PKCE: the verifier never leaves the app |
| Somebody reads or changes the traffic | libcurl checks certificate and host name; TLS 1.2 or newer; `check.sh` allows no option about certificates; redirects are not followed |
| A token goes to the wrong server | Fixed addresses. Tokens go only to `www.googleapis.com` and `openidconnect.googleapis.com`; code, secret and refresh token only to `oauth2.googleapis.com`. A session address must be `https://www.googleapis.com/upload/` |
| Secrets in logs, errors or files | `std.Redacted`, no `.Stdio` in `drive`, no text from Google in errors, `Account` prints nothing personal, upload sessions only in memory |
| Client id or secret in the repository | The file lies outside it. `.gitignore` and the pre-push hook know `client_secret*.json` and the form of the secret; `check.sh` gets a search for the form of client ids |
| Names or ids from Drive lead out of a folder | Ids may have only letters, digits, `-` and `_`. Names are data: the sync must check them before it uses one as a file name |
| The wrong account is connected and mixes two libraries | `login_hint`, comparison of `sub`, `OtherAccount` |
| A bug deletes the user's files | No DELETE in `http.c`; bin only; `was`; whole lists only; `made` |

**Not protected:** a program of the same user can read an open keyring, the app's memory and the client file. Blood's SHA-256 is not audited: here it is used for PKCE and against damage, not against an attacker. Files in Drive are readable by Google. Someone with the client file can make an app that calls itself BloodLabel, but gets no access without the user's consent.

## Only a real account shows

Whether Google accepts the path `/callback`, sends `iss` and really needs the secret; what the consent screen with an unticked box sends back; whether `prompt=consent` shows the boxes again; whether new files have `sha256Checksum` at once; whether a list shows a new folder at once; how fast revoking works; real rate limits and a full Drive. `drive_try real` goes through the first ones step by step and puts its test files into the bin.

## Pull requests

Each one passes `./check.sh` alone. Only the first touches `suno/` and `writer/`.

1. **Done. `refactor`: move HTTPS and the callback into `web`.** No change in behaviour. `suno/`, `writer/`, `workspace.blood`, `check.sh`, `docs/architecture.md`.
2. **`feat(drive)`: sign in, connect, disconnect, sign out.** Client file, state, tokens, the sign-in half of the fake, `drive_try`, the new line of the page, setup at Google in this document.
3. **`feat(drive)`: folders, list and bin.** PUT and PATCH in `http.c`, waiting after rate limits, the file half of the fake.
4. **`feat(drive)`: upload and download.** Resuming, checksums, full Drive, the 200 MB test, a tour in `drive_try`. After this the owner tries it with a real account.
