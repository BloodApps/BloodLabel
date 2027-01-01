# Google sign-in and Google Drive

**State:** signing in, connecting and disconnecting, folders, the list, the bin, upload and download exist in the package `drive` (#133). The app offers all of it in Settings (#142), but nobody has tried the app with a real account yet. "Tried" means tried in a scratch copy with Blood 0.0.26 and the system's libcurl. Google's pages were read on 2026-12-31.

The user signs in with Google in the system browser and can then connect Google Drive. The app may then see only files it made itself (`drive.file`), in a visible folder `BloodLabel`. The sync (#138) and the screens (#142) use the package `drive` and nothing below it. Phones are a task of their own: Google does not accept a 127.0.0.1 callback for Android clients.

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
| `drive` (exists) | Sign-in at Google, tokens, folders, the list of files, upload and download | `[.Clock, .Fs, .Net, .Process, .Random]`: `.Fs` for the client file and the files that go up and down, the rest passed on from `web`; tests also `[.Env, .Scheduler]` |
| `drive_fake` (exists, `drive/fake`) | The fake Google | `[.Clock, .Net, .Process, .Random, .Scheduler]` |
| `drive_try` (exists, `drive/try`) | Tries it by hand | as `drive_fake`, and `[.Env, .Fs, .Stdio]` |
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

`stop_all` ends the requests of every package, for example when `suno.Suno.stop` calls it. Requests with `own_stop` are left alone. `drive` sets it for all of its requests and ends them itself, so that `suno` cannot make it lose a code or a renewal. An app that closes must therefore call `drive.Drive.stop`, too (#142). `suno` and `drive` translate these errors into their own. `whole_answer` is the second half of `exchange`: `drive` uses it because it needs the number of its request, to end only its own. The caller of `wait_for_code` opens the listener. Reading events, sessions and Suno's metadata stayed in `suno`. `Request.post` became `Request.method`, with `.Get` and `.Post`.

**`app/` did not change.** Blood has no alias for a service, but a `bundle` may contain a service or a bundle of another package. These lines in `suno/requests.blood` keep the names that `app/` uses:

```blood
pub bundle Curl = { web.Curl }
pub bundle Browser = { web.Browser }
pub bundle Browser.System = { web.Browser.System }
pub fn Browser.open(url: str) -> bool needs { web.Browser } { web.Browser.open(url) }
```

`app` needs no `Dep` on `web` because it has an `ffi` section of its own; `suno_try`, which has none, needs one. A bundle cannot be implemented by a `layer`, so `suno_fake.Visitor` and the tests of `suno` implement `web.Browser`. #142 can remove the four lines when it changes `app/` anyway: then `suno.Curl` and `suno.Browser` become `web.…` in `app/main.blood` (`main`, `run`), `app/suno_link.blood` (4 functions) and the tests of `app/` that name them, and `app/package.blood` gets `Dep { name: "web", allow_ffi: true, … }`.

**With #130:** Git carries its change of `suno/http.c` over to `web/http.c` by itself (tried). Its `android/build.sh` lists the packages whose `pthread` it removes: `{app,secrets,sound,suno}` must become `{app,secrets,sound,web}`. Whoever merges second does that. `"build/deps/controls"` must stay the last member in `workspace.blood`, because the script looks for it.

**PUT and PATCH** are chosen in `http.c` by a flag and never by text from the caller, through the option `CUSTOMREQUEST` (10036). There is no DELETE, so this app cannot delete anything for good. Upload and download need nothing else there: the answer's headers (`Location`, `Range`) already arrive in `Head`, and a large file goes in pieces that fit in memory.

**The page in the browser** is shared as it is. Its headings fit both sign-ins. As it is shown before the tokens arrive, it does not promise success: "Du kannst dieses Fenster schliessen. BloodLabel zeigt dir, ob alles geklappt hat." and "You can close this window. BloodLabel shows you whether everything worked."

## Interface of `drive`

A program provides `{ web.Curl, web.Browser.System, secrets.Host, drive.Drive.Live(drive.Site.google(client_files)) }`. Tests use `drive.Site.local(port, client_files)`. The types and errors are described in `drive/drive.blood`.

| Function of `drive.Drive` | What it does |
|---|---|
| `state()` | Who is signed in and how the latest attempt goes. Never waits: not for the network, not for the keyring |
| `load()` | Reads the client file and the keyring. The others do it, too |
| `sign_in()` | Up to 5 minutes in the browser |
| `connect()` | The same with Drive; also works when signed out |
| `check()` | Reads the keyring again, asks Drive whether the connection still works, and renews the token if needed |
| `disconnect(reach)` | Ends the connection to Drive and stays signed in |
| `sign_out(reach)` | Forgets the account, too |
| `app_folder()` | Finds the folder `BloodLabel` by its mark, or makes it. `SeveralAppFolders`: there is more than one |
| `folder(parent, name)` | Finds a folder in another one by its exact name, or makes it. `NotFound`: the other one is missing or in the bin |
| `list()` | Everything below the app folder, whole or not at all. `NotFound`: there is no app folder. `SeveralAppFolders`: there is more than one |
| `bin(id)` | Moves a file or a folder to Drive's bin, where Google keeps it for 30 days. Not the app folder: `NotAllowed` |
| `bin_unchanged(id, was)` | Like `bin` for a file, but only while it still has the SHA-256 `was`, else `Changed`. A change in the instant between the look and the move is not seen |
| `gone(id)` | Whether a file that `list` no longer shows is in the bin or deleted, and not only out of sight |
| `upload(path, to, told)` | Sends a file into a folder (`New`) or in place of another content (`Replace`). `told` gets the bytes that Google has so far |
| `download(file, path, told)` | Fetches the content of an entry of `list` and checks it. Only then it takes the place of what lies at `path`. Goes on with a part that is there |
| `stop_sign_in()` | Ends a sign-in, whether it waits for the user or for Google |
| `stop()` | Ends every waiting call of this package, for closing the app |

Everything but `state` and the two `stop` functions waits, so call it in a background task. Several calls may run at once. The modal of #142 can poll `state()`: `attempt.number` rises with each attempt, and `attempt.step` ends as `Worked` or `Failed { why }`. The texts for the errors are the app's, in English and German, as for `suno.Error`.

| `Error` | When |
|---|---|
| `NotSetUp`, `SignedOut`, `NotConnected` | No usable client file; nobody signed in; Drive is `Off` or `Ended` |
| `SignInRefused`, `SignInTimedOut`, `AlreadySigningIn` | As in `suno` |
| `DriveRefused`, `OtherAccount` | Signed in, but the box for Drive was unticked; `connect` came back with another account, nothing changed |
| `NoLibrary`, `Offline`, `Tls`, `TimedOut`, `Lost`, `Stopped`, `BadAnswer`, `Server { status }` | As in `suno` |
| `RateLimited { wait_s }` | Too many calls, also after waiting |
| `NotAllowed` | Google refuses although Drive is connected, for example because the project has no Drive API. Also when the app folder should go into the bin |
| `DriveFull` | `storageQuotaExceeded` |
| `NotFound` | 404: there is no such file, or the app may not see it. Also when the folder for something new is in the bin |
| `SeveralAppFolders` | More than one folder has the mark. If it does not pass by itself, the user has to move all but one into the bin |
| `Changed` | `Replace.was` does not match, Google has no SHA-256 to compare it with, or the local file changed while it was sent. Nothing was replaced. With `New` also: an earlier call sent the file, and now it has other content, probably from another device. That stays: list again |
| `Damaged` | The checksum is wrong. A download is gone, a new file is in Drive's bin. After `Replace` the file has a wrong content, or another device was faster: list again |
| `LocalFile` | The local file cannot be read or written, for example because the disk is full, or another download to the same `path` is running |
| `Refused { status }` | Any other refusal, only its number. Google's words are not passed on |

No value contains a token, a code or a session address. `Show` prints neither the account nor `InBrowser.url`. That address contains the client id, `state` and `login_hint`: show it, do not log it.

## The client file

The app passes a list of paths and `drive` reads the first that exists, so that #14 can add a place inside the installed app. `drive.client_file` gives the first: `bloodlabel/google-client.json` in the folder for settings (`$XDG_CONFIG_HOME` or `~/.config`), next to `settings.json`. It is the file Google offers for a client of type "Desktop app": `{"installed": {"client_id": "…", "client_secret": "…", …}}`.

- Only `client_id` and `client_secret` are read, at most 16 KiB. The addresses are fixed in the code, so a changed file cannot send a code or a token elsewhere.
- **Without the file** `access` is `NotSetUp { why: .Missing }`, `sign_in` and `connect` fail with `NotSetUp`, nothing is sent, and the rest of the app works. `load` and `sign_in` look again, so no restart is needed. A `web` client is `NotDesktop`. `invalid_client` from Google is `Refused`.
- Google calls the secret [optional](https://developers.google.com/identity/protocols/oauth2/native-app) for the code and for renewals, but developers report [`client_secret is missing`](https://discuss.google.dev/t/desktop-oauth-pkce-exchange-returns-invalid-request-after-successful-loopback-callback-with-no-client-secret/390526) for desktop clients. So it is sent in both requests if the file has one. Google does not treat it as confidential in such apps; PKCE protects the sign-in.

## Setup at Google

Once, by whoever runs the app or passes it on (#134). Google's pages were read, not tried, so names of buttons may differ.

1. Make a project in the [Google Cloud console](https://console.cloud.google.com/) and enable the "Google Drive API" in it (APIs & Services, Library).
2. Open [Branding](https://console.developers.google.com/auth/branding) and choose Get Started. Enter the name of the app and an address for support, which users see.
3. As the audience choose **External**. Do not choose "Personal": then [only the account that made the project can sign in, and it can never become External](https://support.google.com/cloud/answer/15549945?hl=en). Enter a contact address, agree and create.
4. Under [Data Access](https://console.developers.google.com/auth/scopes) add the scopes `openid`, `.../auth/userinfo.email`, `.../auth/userinfo.profile` and `.../auth/drive.file`. All are [non-sensitive](https://developers.google.com/workspace/drive/api/guides/api-specific-auth).
5. Under [Audience](https://console.developers.google.com/auth/audience) publish the app, so that its status is "In production". With the status "Testing" only listed test users can sign in, and every connection to Drive [ends after 7 days](https://developers.google.com/identity/protocols/oauth2).
6. Under Clients create a client of the type **Desktop app** and download its JSON file at once: the secret can be downloaded [only when the client is made](https://support.google.com/cloud/answer/15549257?hl=en). A client that nobody uses for six months is deleted.
7. Move the file to `~/.config/bloodlabel/google-client.json` and let only yourself read it (`chmod 600`). It must never get into the repository, an issue or a chat.
8. Try it: `blood build drive_try.main -o build/bin/drive_try`, then `build/bin/drive_try real` with `sign-in`, `connect`, `check` and `files`. Without `real` it makes a tour against the fake Google and needs no file.

## Sign-in

1. Listen on `http://127.0.0.1:<port>/callback`, open `https://accounts.google.com/o/oauth2/v2/auth` with PKCE (S256), `state` and `access_type=offline`.
   - `sign_in`: `openid email profile`, `prompt=select_account`.
   - `connect`: **all four scopes again**, `prompt=consent`, and `login_hint` if somebody is signed in. The hint is the account number (`sub`) and not the e-mail address, because other programs on the computer can see the address that a browser is started with. [Incremental authorization is not supported for installed apps](https://developers.google.com/identity/protocols/oauth2/native-app), so `include_granted_scopes` is not used.
2. The callback must carry our `state` and `iss=https://accounts.google.com`, which [Google's metadata](https://accounts.google.com/.well-known/openid-configuration) promises.
3. Exchange the code at `https://oauth2.googleapis.com/token`. A code works once, so this is never repeated.
4. Read `scope` of the answer. The user [can untick Drive](https://developers.google.com/identity/protocols/oauth2/resources/granular-permissions): then the sign-in counts, `drive` is `Off`, and `connect` fails with `DriveRefused`.
5. Ask `https://openidconnect.googleapis.com/v1/userinfo` for `sub`, `name` and `email`. An ID token straight from Google [could be trusted without checking its signature](https://developers.google.com/identity/openid-connect/openid-connect), too, but would need a JWT parser. `sub` identifies the account, never the e-mail address.
6. Keep the new tokens, unless the same account already has ones that include Drive and the new ones do not.

**Renewal** happens 60 seconds before the end, one at a time, and once after a 401. `invalid_grant` makes `drive` `Ended` and keeps the account, so that the app can say who has to connect again. A sign-in without Drive does not change `Ended`. If Google sent no refresh token, the connection ends with the access token. `invalid_grant` comes when the user takes the access back at Google, after six months without use, or after 100 newer sign-ins ([reasons](https://developers.google.com/identity/protocols/oauth2)).

**Disconnecting:** Google's revoke address ends a token and, if it is an access token, [the refresh token that belongs to it](https://developers.google.com/identity/protocols/oauth2/native-app). This package expects that it ends all access of the user for the whole project, so also the sync on the other devices. Google's page does not say so clearly, and only a real account shows it. That is why it is a choice:

| | `ThisDevice` | `Everywhere` |
|---|---|---|
| `disconnect` | Forgets the tokens here and keeps the account. Google is not asked | The same, then revokes |
| `sign_out` | Forgets tokens and account here | The same, then revokes |

Staying signed in needs no token: only Drive uses one, and `Everywhere` needs one to revoke. The tokens are gone here before Google is asked, so an app that closes during a slow answer is still signed out at its next start. If `Everywhere` cannot reach Google, `revoked` is false: the app then points to the user's Google account. Any answer to the revocation other than 200 also gives `revoked: false`, even "already invalid". Both functions end a waiting sign-in, too, so that it cannot sign in again afterwards, and every other call of this package except another revocation: those fail with `Stopped`, and nobody has to wait for a slow renewal. Work for an account also ends when another one signs in, here or in a second copy of the app. Files in Drive stay in all cases. A cancelled sign-in and `OtherAccount` do not revoke either, for the same reason.

## Token storage

One entry through `secrets`, under the account `https://accounts.google.com`:

```json
{"v":1,"sub":"…","name":"…","email":"…","client":"<client id>","drive":"off|on|ended","access":"…","refresh":"…","expires_s":0}
```

`access` and `refresh` are empty after `disconnect`. An entry of another version, or a damaged one, counts as signed out. Tokens of another `client` do not work with this one: `drive` becomes `ended`. Without a keyring the entry lies in memory and `kept` says so. The client secret, the code and the verifier are never stored. `load`, `check`, both kinds of sign-in, `disconnect` and `sign_out` read the entry again and take over what a second copy of the app has changed. Other calls do that when their token has to be renewed.

If the keyring is locked during `sign_out`, the entry stays there and `Parted.keyring` and `Access.SignedOut` say why. The app remembers that it is unwanted and removes it as soon as the keyring can be read again, unless a newer sign-in is there. Two gaps are open: if somebody signs in while the keyring is still locked, the old entry can stay; and if the keyring was never readable, or the account was only in memory, the app cannot tell a newer entry from the old one and removes it, too. If the app ends before that, the next start finds the old entry. After `disconnect` with a locked keyring, the entry without tokens lies in memory only, and the next start finds the old one, too.

## Files in Drive

- **Folders:** the app folder carries `appProperties` `bloodlabel=root` and is found by that, so the user may rename or move it. Names are not unique in Drive, so two devices could make it at the same time: after making one the package looks again, uses the oldest and puts its own empty one into the bin. `folder` does the same with name and parent. Google does not promise that its question for a name distinguishes `KISS` from `Kiss`, so the answers are compared again. Google also makes folders in a folder that is in the bin, so the parent is looked at first. `upload` does that, too. If Google stores another name than the one asked for, `folder` moves the new folder into the bin and fails with `BadAnswer`.
- **More than one app folder**, because the user took an older one out of the bin or two devices are making it right now: `app_folder` and `list` fail with `SeveralAppFolders`. With one of the two, everything in the other would look deleted, and a union would have two files for one path. The app asks the user to move one into the bin.
- **What the sync (#138) must remember:** the id of the app folder that it synced last. Any other id is a new, empty Drive for it: nothing was deleted there, and everything goes up. `made` is only a hint. It is also false when another device made the folder a moment ago, or an earlier call that failed afterwards, and then an empty list does not mean that everything was deleted.
- **What the sync (#138) must compare:** `upload` opens the file once. If another file takes its name meanwhile, by a rename, the old content goes up and the call succeeds. So the sync compares the SHA-256 of the returned entry with the file that is at `path` afterwards, and uploads again if they differ. After `Damaged` from a `Replace` the content in Drive is wrong or comes from another device, and the local file is good: the sync must not fetch the one from Drive over it. It lists again, keeps the local file, and decides anew.
- **Bin:** a folder takes along everything in it, also what `list` cannot show, for example files that the user put there without the app. The app folder itself is refused.
- **Making something without doubles:** the id is [asked for first](https://developers.google.com/workspace/drive/api/reference/rest/v3/files/generateIds) and sent along. After a lost answer the same request is sent again, and 409 means that it had worked.
- **List:** one query over all files the app may see (`trashed = false`, [1000 per page](https://developers.google.com/workspace/drive/api/reference/rest/v3/files/list)), then the tree is built from `parents`. A failed page or `incompleteSearch` fails the whole call, because a partial list would look like deletions. Documents of Google itself have no content and are left out. A file that the user moved into a folder which the app did not make is missing, too, because the app may not see that folder: the sync (#138) must not simply take a missing file for a deleted one.
- **Upload:** only a regular file, no folder, link or pipe (`LocalFile`). Always [resumable](https://developers.google.com/workspace/drive/api/guides/manage-uploads). SHA-256 of the file, POST (new) or PATCH (replace) for a session address, then pieces of 8 MiB (a multiple of 256 KiB) read with `std.sys.Fs.read_at`. After every piece the `Range` of the 308 says where to go on, never our own count. After a broken connection `Content-Range: bytes */<size>` asks how far Google is. At the end Google's checksum must equal ours. If a session is gone, or Google refuses a piece for another reason than a full Drive, the upload begins again, at most five times. `Replace` checks `was` before the first and before the last piece; Drive has no locking, so a small gap stays, and Google keeps the older content as a revision for a while. The file keeps its local `modifiedTime`. Only the current piece is in memory. The pieces carry no token, because the address of the session is enough. If somebody signs in with another account meanwhile, the upload ends with `Stopped`.
- **Going on after a failed call:** sessions stay in memory, so calling `upload` again with the same file and place continues, also after `stop`. The id of a new file stays until the upload is through with its checksum, or the file is in the bin, so that a failure after the last piece makes no second file. Wrong content goes into the bin only if this call sent the end of it, or if its checksum is that of the damaged content which an earlier call could not move there. Any other content counts as a newer version of another device: it stays, the id is forgotten, and the call fails with `Changed`. That is also so for content damaged on its way if the call that sent it could not look at it afterwards; then a damaged file stays in Drive. Drive has no locks: a version that another device writes between the last piece and the bin request can still go into the bin, from where it can be restored. `disconnect` forgets the addresses and `sign_out` the ids, too. After a restart of the app the upload starts anew, because a session address works without a token and must not lie on the disk. A 404 (Google keeps a session for a week) starts a new one.
- **Download:** to a path the caller chooses. The content goes to `<path>.part`, in steps of 64 KiB. If a part is there, it goes on with `Range: bytes=N-`. At the end the part is read again from the disk: its size and the SHA-256 of all of it must match, and only then it is renamed to `path`, where it replaces the old file. After every failure `path` is as it was, without a file if there was none. The part stays for the next call, except after `Damaged`: then it is removed, and the next call begins anew. A part of something else is only noticed at the end, so use a place of its own for each content. A lock (`flock`) on the part makes a second download to the same `path` fail with `LocalFile`, also one of another copy of the app. A folder, link or pipe at `path` is refused with `LocalFile` before anything is fetched. If Google has no [SHA-256](https://developers.google.com/workspace/drive/api/reference/rest/v3/files), `md5Checksum` counts. The caller moves the finished file into the library under its lock.
- **Trouble:** a broken connection, silence, 429, 5xx and [`rateLimitExceeded`, `userRateLimitExceeded`](https://developers.google.com/workspace/drive/api/guides/handle-errors) are tried again after 1, 2, 4, 8 and 16 seconds plus up to one random second, or after the time in `Retry-After`. If that is more than a minute, the call ends at once with `RateLimited`. Everything sent this way can be sent twice without harm. `check` and the sign-in do not wait: a renewal is repeated once after a broken connection. `storageQuotaExceeded` ends at once with `DriveFull`. In a transfer every progress resets the count, and a request ends after a minute in which no byte moves (libcurl notices it a few seconds later). `stop` closes only this package's requests, not those of `suno` and `writer`.

## The fake Google

`drive_fake` answers on 127.0.0.1. It is strict, so that a mistake shows here and not at Google. It has its own server, because the one of `suno_fake` reads whole requests as text.

| Answers | Refuses |
|---|---|
| Consent page, `token`, `revoke`, `userinfo`, `about` of Drive | Wrong verifier, redirect address, client or secret, a code used twice, a token without the scope |
| `files`: list with questions and pages, metadata, `generateIds`, make a folder, bin | A question it does not know, a list without `incompleteSearch`, an unknown parent, an id that was never given out (400) or used twice (409), any DELETE |
| Upload: start, pieces, question for the state. `alt=media` with `Range` | A piece with a token, that is no multiple of 256 KiB, begins at the wrong byte or is too long; a start without size, type or time |

- **Visits** in the browser: `Agree`, `UntickDrive`, `Deny`, `OtherAccount`, `WrongStateFirst`, `WrongIss`, `NoIss`, `Never`, `NoBrowser`.
- **Broken connections:** before the work, after the work without an answer, in the middle of an answer, silence.
- **Refused and expired tokens:** short life, expired at once, `invalid_grant` because everything was revoked, `invalid_client`, no `refresh_token` in the answer. Any status with a reason, for example 401, 429 or 503.
- **Transfers:** a break inside a piece or a download, less kept than was sent, sessions that are gone or lead to another server, a full Drive at the start or in the middle, damaged content, only MD5 or no checksum, no `Range`, another part than the wanted one.
- **Strange answers:** no JSON, too large, redirect, `incompleteSearch`.
- **Other devices and the user:** `add` and `change_file` put, rename, move, overwrite and bin files; `Rival` makes the same folder at the same moment. Lists can be late (`HideNew`, `ShowBin`) and pages can overlap. Questions for a name ignore capital letters.

`seen()` lists the requests with `has_token` and `has_secret` only, so that a failing test prints neither. Tests check that no error, state or file outside the keyring contains one, nor the address of an upload. Contents lie in memory. One test sends and fetches 200 MB with real files, pieces of 8 MiB and several breaks.

## Threats

| Threat | Countermeasure |
|---|---|
| Another program or website calls the callback | `state` (32 random bytes, compared in constant time), exact `Host`, path and method, `iss`, one use, 5 minutes, listening on 127.0.0.1 only |
| Another program catches the code | PKCE: the verifier never leaves the app |
| Somebody reads or changes the traffic | libcurl checks certificate and host name; TLS 1.2 or newer; `check.sh` allows no option about certificates; redirects are not followed |
| A token goes to the wrong server | Fixed addresses. Tokens go only to `www.googleapis.com` and `openidconnect.googleapis.com`; code, secret and refresh token only to `oauth2.googleapis.com`. The address of an upload must begin with `https://www.googleapis.com/upload/` |
| Secrets in logs, errors or files | `std.Redacted`, no `.Stdio` in `drive`, no text from Google in errors, `Account` prints nothing personal, `InBrowser` hides its address. Whoever has the address of an upload can write into it, so it is only in memory, in `Redacted`, and forgotten after `disconnect` and `sign_out` |
| Client id or secret in the repository | The file lies outside it. `.gitignore` knows `client_secret*.json` and `google-client*.json`, the pre-push hook the form of the secret, and `check.sh` searches for the form of client ids |
| Names or ids from Drive lead out of a folder | Ids may have only letters, digits, `-` and `_`. Names are data: the sync must check them before it uses one as a file name |
| The wrong account is connected and mixes two libraries | `login_hint`, comparison of `sub`, `OtherAccount` |
| A bug deletes the user's files | No DELETE in `http.c`; bin only; whole lists only; `SeveralAppFolders`; the app folder cannot go into the bin; the sync remembers the id of the app folder; `was` |

**Not protected:** the address that opens the browser, with `state`, the client id and `login_hint`, is in the list of processes, which other users of the computer can read. Whoever reads it during a sign-in can end it, or make it finish with another account, but gets no tokens of the user. `connect` refuses another account when somebody is signed in; otherwise the app must show which account it is. A program of the same user can read an open keyring, the app's memory and the client file. Blood's SHA-256 is not audited: here it is used for PKCE and against damage, not against an attacker. Files in Drive are readable by Google. Someone with the client file can make an app that calls itself BloodLabel, but gets no access without the user's consent.

## Only a real account shows

Whether Google accepts the path `/callback`, sends `iss` and really needs the secret; what the consent screen with an unticked box sends back; whether `prompt=consent` shows the boxes again; whether new files have `sha256Checksum` at once; how an empty file is finished; whether a list shows a new folder at once; whether revoking ends all access of the user for the whole project, also on other devices, and how fast; real rate limits and a full Drive. `drive_try real` shows the ones about signing in, and with `files` it sends 20 MB of nonsense, fetches it and puts it into the bin.

## Pull requests

Each one passes `./check.sh` alone. Only the first touches `suno/` and `writer/`.

1. **Done. `refactor`: move HTTPS and the callback into `web`.** No change in behaviour. `suno/`, `writer/`, `workspace.blood`, `check.sh`, `docs/architecture.md`.
2. **Done. `feat(drive)`: sign in, connect, disconnect, sign out.** Client file, state, tokens, the sign-in half of the fake, `drive_try`, the new line of the page, setup at Google in this document.
3. **Done. `feat(drive)`: folders, list and bin.** PUT and PATCH in `http.c`, waiting after rate limits, the errors for files, the file half of the fake.
4. **Done. `feat(drive)`: upload and download.** Resuming, checksums, full Drive, the 200 MB test, a tour in `drive_try`. After this it has to be tried with a real account.
