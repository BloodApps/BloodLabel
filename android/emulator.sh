#!/usr/bin/env bash
# Boots one emulator, runs each of the given test scripts in it and stops it again. Fails when one
# of them fails, after all have run. The APKs of the tests must be built before:
#
#   android/emulator.sh android/tls-test/run.sh android/vault-test/run.sh
#
# Needs ANDROID_HOME with the command-line tools, and KVM. The image is x86-64 Android 11 with
# Google APIs: it runs arm64 libraries by translation, and Blood builds no x86-64 Android library.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${ANDROID_HOME:?set it to the Android SDK}"
[ "$#" -gt 0 ] || { echo "usage: $0 <test script>..." >&2; exit 2; }
[ -w /dev/kvm ] || { echo "/dev/kvm is not writable: the emulator needs KVM" >&2; exit 1; }

image="system-images;android-30;google_apis;x86_64"
out="$PWD/build/emulator"
tools="$ANDROID_HOME/cmdline-tools/latest/bin"
export PATH="$ANDROID_HOME/platform-tools:$PATH"
export ANDROID_SERIAL=emulator-5554
export ANDROID_AVD_HOME="$out/avd"
mkdir -p "$ANDROID_AVD_HOME"

# `yes` ends with a broken pipe, which must not count as a failure.
set +o pipefail
yes | "$tools/sdkmanager" --install platform-tools emulator "$image" >"$out/sdkmanager.log" ||
  { tail -50 "$out/sdkmanager.log" >&2; exit 1; }
set -o pipefail
echo no | "$tools/avdmanager" create avd --force -n bltest -k "$image"

emulator=
finish() {
  status=$?
  if [ "$status" != 0 ] && [ -n "$emulator" ]; then
    echo "----- emulator log -----"; tail -50 "$out/emulator.log" || true
  fi
  if [ -n "$emulator" ]; then kill "$emulator" 2>/dev/null || true; fi
}
trap finish EXIT
"$ANDROID_HOME/emulator/emulator" -avd bltest -port 5554 -no-window -no-audio \
  -no-boot-anim -no-snapshot -gpu swiftshader_indirect >"$out/emulator.log" 2>&1 &
emulator=$!

echo "Waiting for the emulator to boot"
SECONDS=0
until [ "$(timeout 10 adb shell getprop sys.boot_completed 2>/dev/null | tr -d '\r')" = 1 ]; do
  kill -0 "$emulator" 2>/dev/null || { echo "The emulator stopped" >&2; exit 1; }
  [ "$SECONDS" -lt 600 ] || { echo "The emulator did not boot in 10 minutes" >&2; exit 1; }
  sleep 5
done

failed=
for test in "$@"; do
  echo "----- $test -----"
  "$test" || failed="$failed $test"
done
[ -z "$failed" ] || { echo "Failed:$failed" >&2; exit 1; }
