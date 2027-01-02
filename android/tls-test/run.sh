#!/usr/bin/env bash
# Starts two TLS servers, installs the APK of build.sh and checks what the probe logged. Runs in
# the emulator that android/emulator.sh booted. Needs openssl and a way to google.com.
set -euo pipefail
cd "$(dirname "$0")/../.."

app=org.bloodapps.bloodlabel.tlstest
out="$PWD/build/android-tls"

[ -f "$out/test.apk" ] || { echo "$out/test.apk is missing: run android/tls-test/build.sh first" >&2; exit 1; }
[ "$(timeout 30 adb get-state 2>/dev/null)" = device ] ||
  { echo "No emulator: run this through android/emulator.sh" >&2; exit 1; }

# openssl serves each file as a whole HTTP answer and logs `FILE:<name>` for each request.
www="$out/www"
mkdir -p "$www"
printf 'HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok' >"$www/ok"
printf 'HTTP/1.1 302 Found\r\nLocation: https://10.0.2.2:8443/second\r\nContent-Length: 0\r\n\r\n' >"$www/redirect"
cp "$www/ok" "$www/second"
started=
finish() {
  status=$?
  if [ "$status" != 0 ]; then
    echo "----- crashes -----"; timeout 30 adb logcat -d -b crash || true
    echo "----- test -----"; timeout 30 adb logcat -d -s bltls || true
    echo "----- servers -----"; tail -50 "$out/server-8443.log" "$out/server-8444.log" || true
  fi
  for pid in $started; do kill "$pid" 2>/dev/null || true; done
}
trap finish EXIT
for server in "8443 good" "8444 other"; do
  port=${server% *} name=${server#* }
  (cd "$www" && exec openssl s_server -accept "$port" -tls1_3 -HTTP \
    -cert "$out/certs/$name.pem" -key "$out/certs/$name.key" </dev/null >"$out/server-$port.log" 2>&1) &
  started="$started $!"
done

# Right after the boot the emulator may have no network yet. Wait until Android has seen that one
# of its networks reaches the internet, and try the test also when that never shows.
SECONDS=0
until state=$(timeout 30 adb shell dumpsys connectivity 2>/dev/null) &&
  grep -qE 'lastValidated\{true\}|NetworkAgentInfo.*[&: ]VALIDATED' <<<"$state"; do
  [ "$SECONDS" -lt 120 ] || break
  sleep 2
done
echo "Waited ${SECONDS}s for the network"

timeout 180 adb install "$out/test.apk"
timeout 30 adb logcat -c
timeout 60 adb shell am start -n "$app/android.app.NativeActivity"

SECONDS=0
until log=$(timeout 30 adb logcat -d -v raw -s bltls | tr -d '\r'); grep -qx done <<<"$log"; do
  [ "$SECONDS" -lt 240 ] || { echo "The test gave no answer in 4 minutes" >&2; exit 1; }
  sleep 2
done

expected='public=204
untrusted=refused
trusted=200
wrong_name=refused
redirect=302
done'
got=$(grep -E '^(public|untrusted|trusted|wrong_name|redirect|trap)=|^done$' <<<"$log" || true)
if [ "$got" != "$expected" ]; then
  printf 'Expected:\n%s\nGot:\n%s\n' "$expected" "$got" >&2
  exit 1
fi
printf '%s\n' "$got"

# The redirect was asked for once and not followed.
redirects=$(grep -c '^FILE:redirect' "$out/server-8443.log" || true)
followed=$(grep -c '^FILE:second' "$out/server-8443.log" || true)
[ "$redirects" = 1 ] && [ "$followed" = 0 ] ||
  { echo "The server was asked $redirects times for the redirect and $followed times for its target" >&2; exit 1; }
echo "HTTPS on Android works"
