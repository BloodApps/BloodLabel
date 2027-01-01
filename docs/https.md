# HTTPS

The app talks to servers through the service `web.Transport` (`web/transport.blood`). The package `web.tls` provides it with an HTTP/1.1 client in Blood and Blood's own TLS (`tls.awslc`, which is AWS-LC built into the program), on the desktop and on Android. No library of the system is needed for HTTPS.

A program that provides `std.sys.Host` adds `web.tls.Client`; any other program provides `web.tls.Blood`.

## What it promises

- Only `https://`. Plain HTTP only to `127.0.0.1`, for tests.
- The certificate and the name in it are checked. The app has no switch that turns this off. Tests trust an authority of their own instead of the certificates of the system, and `check.sh` refuses that outside the tests of `web/tls` and `web/tls/probe`.
- A redirect is never followed: the caller gets the answer as it is.
- A request is sent once. Once bytes of it may have left, a failure is `Lost`, never `NotSent`, and nothing tries again.
- No address, header or body is written into a log or an error.

## What it cannot do

Until 2027-01-01 the desktop app sent its requests with the system's libcurl. The client in Blood differs from it:

- **TLS 1.3 only.** All servers the app talks to speak it: `api.suno.com`, `suno.com`, `cdn1.suno.ai`, `accounts.google.com`, `oauth2.googleapis.com`, `openidconnect.googleapis.com`, `www.googleapis.com` and `api.anthropic.com` (checked 2027-01-01).
- **No proxy.** `HTTPS_PROXY` and the proxy settings of the system are not read.
- **Looking up a name cannot be interrupted.** `stop_all`, `close`, `connect_ms` and `total_ms` are looked at again when the resolver of the system has answered or given up. Waiting for a connection can be interrupted.
- **One connection for each request**, which says `Connection: close`. The addresses of a server are tried one after another, each with its share of `connect_ms`.
- **Addresses are read strictly.** One with a character that a standard address has to write with `%`, such as `"`, `|` or `{`, is refused as `BadAddress`; libcurl sent it as it was.
- **A refusal can get lost.** An answer that arrives while the request is still going out is read, and after a refusal (a status of 300 or more) nothing more is sent. But when a server refuses a long upload and closes the connection at once, its answer can be lost; the request then ends with `Lost`.
- **Memory.** The headers of a request are overwritten once they were sent; other copies of a request are not wiped.

## Certificates on Android

The app uses this connection for Suno there, on the worker of `app.phone`, see [suno.md](suno.md#on-a-phone).

The system's certificates are read from `/apex/com.android.conscrypt/cacerts` (Android 14 and newer) or `/system/etc/security/cacerts`.

- A certificate that the user **added** in Android's settings is **not** trusted by this connection.
- A system certificate that the user **switched off** in Android's settings is **still trusted**: Android records this in a folder apps do not read, and Blood does not ask Android about it. This comes from reading Blood 0.0.30's `std/sys/tls_roots.blood`; it has not been tried on a phone.

## Tests

- `web/tls/*_tests.blood` run on the computer: against a local server, also one with Blood's TLS and certificates that `openssl` makes (wrong name, unknown authority, expired; a connection that breaks after the request; an answer that arrives early).
- `android/tls-test/` runs in an Android emulator in CI: it asks a public site with the certificates of the system, and a server of `openssl` for the refused certificates and the redirect. The emulator runs the arm64 build by translation, and Blood 0.0.30 then cannot open Android's certificate folder ([anomalyco/blood#3381](https://github.com/anomalyco/blood/issues/3381)); the test answers Blood's question about the processor itself (`web/tls/probe/translated.c`). The app does not have this fix: **on such an emulator its HTTPS would fail**, and on a real phone it should not, which has not been tried yet. The emulator runs Android 11, so no test reads the certificate folder of Android 14 and newer.
