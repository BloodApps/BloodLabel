# HTTPS

The app talks to servers through the service `web.Transport` (`web/transport.blood`). It has two layers, which keep the same promises:

| Layer | Package | How | Used by |
|---|---|---|---|
| `Transport.Curl` | `web` | The system's libcurl, through `web/http.c` | The desktop app |
| `web.tls.Blood` | `web.tls` | Blood's own TLS (`tls.awslc`) and an HTTP/1.1 client in Blood | Android, once Suno and Drive are wired in there |

The desktop app is to move to `web.tls` too ([#346](https://github.com/BloodApps/BloodLabel/issues/346)); then libcurl is no longer needed.

## What both promise

- Only `https://`. Plain HTTP only to `127.0.0.1`, for tests.
- The certificate and the name in it are checked. There is no switch that turns this off.
- A redirect is never followed: the caller gets the answer as it is.
- A request is sent once. Once bytes of it may have left, a failure is `Lost`, never `NotSent`, and nothing tries again.
- No address, header or body is written into a log or an error.

## How `web.tls` differs from libcurl

- **TLS 1.3 only.** All servers the app talks to speak it: `api.suno.com`, `suno.com`, `cdn1.suno.ai`, `accounts.google.com`, `oauth2.googleapis.com`, `openidconnect.googleapis.com`, `www.googleapis.com` and `api.anthropic.com` (checked 2027-01-01).
- **No proxy.** `HTTPS_PROXY` and the proxy settings of the system are not read.
- **Looking up a name and connecting cannot be interrupted** in the middle of one attempt: `stop_all` and `close` take effect right after it.
- **Memory.** The headers of a request are overwritten once they were sent; other copies of a request are not wiped the way `web/http.c` wipes its own.

## Certificates on Android

The system's certificates are read from `/apex/com.android.conscrypt/cacerts` (Android 14 and newer) or `/system/etc/security/cacerts`.

- A certificate that the user **added** in Android's settings is **not** trusted by this connection.
- A system certificate that the user **switched off** in Android's settings is **still trusted**: Android records this in a folder apps do not read, and Blood does not ask Android about it. This comes from reading Blood 0.0.30's `std/sys/tls_roots.blood`; it has not been tried on a phone.

## Tests

- `web/tls/transport_tests.blood` and `web/tls/certificate_tests.blood` run on the computer: against a local server, also one with Blood's TLS and certificates that `openssl` makes (wrong name, unknown authority, expired; a connection that breaks after the request).
- `android/tls-test/` runs in an Android emulator in CI: it asks a public site with the certificates of the system, and a server of `openssl` for the refused certificates and the redirect. The emulator runs the arm64 build by translation, and Blood 0.0.30 then cannot open Android's certificate folder ([anomalyco/blood#3381](https://github.com/anomalyco/blood/issues/3381)); the test answers Blood's question about the processor itself (`web/tls/probe/translated.c`). The app does not have this fix: **on such an emulator its HTTPS would fail**, and on a real phone it should not, which has not been tried yet.
