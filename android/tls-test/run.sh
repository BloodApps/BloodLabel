#!/usr/bin/env bash
# Starts two TLS servers and an emulator, installs the APK of build.sh and checks what the probe
# logged. Needs ANDROID_HOME with the command-line tools, KVM, openssl and a way to google.com.
#
# The image is x86-64 Android 11 with Google APIs: it runs arm64 libraries by translation,
# and Blood builds no x86-64 Android library.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${ANDROID_HOME:?set it to the Android SDK}"

image="system-images;android-30;google_apis;x86_64"
app=org.bloodapps.bloodlabel.tlstest
out="$PWD/build/android-tls"

[ -f "$out/test.apk" ] || { echo "$out/test.apk is missing: run android/tls-test/build.sh first" >&2; exit 1; }
[ -w /dev/kvm ] || { echo "/dev/kvm is not writable: the emulator needs KVM" >&2; exit 1; }

# openssl serves each file as a whole HTTP answer and logs `FILE:<name>` for each request.
www="$out/www"
mkdir -p "$www"
printf 'HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nok' >"$www/ok"
printf 'HTTP/1.1 302 Found\r\nLocation: https://10.0.2.2:8443/second\r\nContent-Length: 0\r\n\r\n' >"$www/redirect"
cp "$www/ok" "$www/second"
started=
emulator=
finish() {
  status=$?
  if [ "$status" != 0 ] && [ -n "$emulator" ]; then
    echo "----- emulator log -----"; tail -50 "$out/emulator.log" || true
    echo "----- crashes -----"; timeout 30 adb logcat -d -b crash || true
    echo "----- test -----"; timeout 30 adb logcat -d -s bltls || true
    echo "----- servers -----"; tail -50 "$out/server-8443.log" "$out/server-8444.log" || true
  fi
  for pid in $started $emulator; do kill "$pid" 2>/dev/null || true; done
}
trap finish EXIT
for server in "8443 good" "8444 other"; do
  port=${server% *} name=${server#* }
  (cd "$www" && exec openssl s_server -accept "$port" -tls1_3 -HTTP \
    -cert "$out/certs/$name.pem" -key "$out/certs/$name.key" </dev/null >"$out/server-$port.log" 2>&1) &
  started="$started $!"
done

tools="$ANDROID_HOME/cmdline-tools/latest/bin"
export PATH="$ANDROID_HOME/platform-tools:$PATH"
export ANDROID_SERIAL=emulator-5554
export ANDROID_AVD_HOME="$out/avd"

# `yes` ends with a broken pipe, which must not count as a failure.
set +o pipefail
yes | "$tools/sdkmanager" --install platform-tools emulator "$image" >"$out/sdkmanager.log" ||
  { tail -50 "$out/sdkmanager.log" >&2; exit 1; }
set -o pipefail
mkdir -p "$ANDROID_AVD_HOME"
echo no | "$tools/avdmanager" create avd --force -n bltls -k "$image"
"$ANDROID_HOME/emulator/emulator" -avd bltls -port 5554 -no-window -no-audio \
  -no-boot-anim -no-snapshot -gpu swiftshader_indirect >"$out/emulator.log" 2>&1 &
emulator=$!

echo "Waiting for the emulator to boot"
SECONDS=0
until [ "$(timeout 10 adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ]; do
  kill -0 "$emulator" 2>/dev/null || { echo "The emulator stopped" >&2; exit 1; }
  [ "$SECONDS" -lt 600 ] || { echo "The emulator did not boot in 10 minutes" >&2; exit 1; }
  sleep 5
done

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
