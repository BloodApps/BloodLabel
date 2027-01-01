#!/usr/bin/env bash
# Installs the APK of build.sh, starts the app once for each step of probe.blood and checks what it
# logged, which browser address Android was asked for and that no log holds a code or a token. Runs in
# the emulator that android/emulator.sh booted. Suno itself is never asked: the probe brings a fake.
set -euo pipefail
cd "$(dirname "$0")/../.."

app=org.bloodapps.bloodlabel.sunotest
out="$PWD/build/android-suno"

[ -f "$out/test.apk" ] || { echo "$out/test.apk is missing: run android/suno-test/build.sh first" >&2; exit 1; }
[ "$(timeout 30 adb get-state 2>/dev/null)" = device ] ||
  { echo "No emulator: run this through android/emulator.sh" >&2; exit 1; }

# Every log buffer of every step.
log="$out/logcat.txt"
: >"$log"
forward=
finish() {
  if [ "$?" != 0 ]; then
    timeout 30 adb logcat -b all -d >>"$log" 2>/dev/null || true
    echo "----- log of the test -----"; grep -aE "blsuno|bloodlabel|JNI DETECTED|DEBUG *:" "$log" | tail -80 || true
  fi
  [ -z "$forward" ] || timeout 30 adb forward --remove "tcp:$forward" >/dev/null 2>&1 || true
}
trap finish EXIT

fail() { echo "$*" >&2; exit 1; }

# Runs a command as the app, in its data folder. The command holds no single quote.
in_app() { timeout 60 adb shell "run-as $app sh -c '$1'" | tr -d '\r'; }

# Starts the app anew for one step. `logcat -c` does not always empty the log of the emulator, so a
# mark goes into it before the app starts: only what follows counts.
run="$$-$(date +%s)"
start() {
  mark="run-$run-$1"
  timeout 30 adb shell am force-stop "$app"
  in_app "mkdir -p files && rm -f files/callback && echo $1 >files/step"
  timeout 30 adb shell log -t blsuno "$mark"
  timeout 60 adb shell am start -n "$app/android.app.NativeActivity"
}

answers() {
  timeout 30 adb logcat -d -v raw -s blsuno | tr -d '\r' | sed -n "/^$mark\$/,\$p" | tail -n +2 | grep -v '^--------- ' || true
}

# Waits until the step is done and compares its answers.
check() {
  SECONDS=0
  until got=$(answers); grep -qx 'done' <<<"$got"; do
    [ "$SECONDS" -lt 180 ] || fail "$(printf 'The step %s did not end in 3 minutes. Got:\n%s' "$1" "$got")"
    sleep 2
  done
  timeout 60 adb logcat -b all -d >>"$log"
  # Depends on the emulator, so it only informs.
  grep '^note=' <<<"$got" || true
  got=$(grep -v '^note=' <<<"$got")
  want="$2
thread=as_before
done"
  [ "$got" = "$want" ] || fail "$(printf 'Step %s. Expected:\n%s\nGot:\n%s' "$1" "$want" "$got")"
  echo "step $1: as expected"
}

# The probe has stopped its own process and left the address that the browser comes back to. Calls
# it as a browser would, and lets the process go on only after longer than a caller may take once it
# is heard (5 seconds).
come_back() {
  SECONDS=0
  until pid=$(timeout 30 adb shell pidof "$app" | tr -d '\r') && [ -n "$pid" ] &&
    status=$(in_app "cat /proc/$pid/status") && grep -q '^State:[[:space:]]*T' <<<"$status"; do
    # It ended without sleeping: `check` shows what came instead.
    if grep -qx 'done' <<<"$(answers)"; then return; fi
    [ "$SECONDS" -lt 180 ] || fail "The app did not go to sleep in 3 minutes"
    sleep 1
  done
  # Never printed: it holds a code, if an invented one.
  callback=$(in_app "cat files/callback")
  [[ "$callback" =~ ^http://127\.0\.0\.1:([0-9]+)(/.*[?\&]state=([^\&]+).*)$ ]] || fail "The app left no address to come back to"
  port=${BASH_REMATCH[1]} path=${BASH_REMATCH[2]} state=${BASH_REMATCH[3]}
  forward=$(timeout 30 adb forward tcp:0 "tcp:$port" | tr -d '\r')
  curl -s -m 90 --noproxy '*' -o /dev/null -w '%{http_code}' -H "Host: 127.0.0.1:$port" "http://127.0.0.1:$forward$path" >"$out/page" &
  browser=$!
  sleep 7
  in_app "kill -CONT $pid" || timeout 30 adb shell su 0 kill -CONT "$pid"
  wait "$browser" || true
  [ "$(cat "$out/page")" = 200 ] || fail "The browser got no page after the app slept: $(cat "$out/page")"
}

timeout 60 adb uninstall "$app" >/dev/null 2>&1 || true
timeout 180 adb install "$out/test.apk"
# Android checks the JNI calls of a debuggable app. Asked for here as well, so that it does not
# depend on that alone.
timeout 30 adb shell setprop debug.checkjni 1
timeout 30 adb logcat -G 16M

state=
start work
come_back
check work 'https=204
cancelled=signed_out cancelled
refused=signed_out refused
fake_page=not_opened
slept=signed_in no_message
next_activity=signed_in
fresh=signed_in
credits=500
sign_out=done
fresh_after=signed_out'
[ -n "$state" ] || fail "The app never slept"
! grep -aq 'worker trap=' "$log" || fail "The worker trapped"

start broken
check broken 'no_server=signed_out offline
no_worker=signed_out failed'
grep -aqE 'bloodlabel *: worker trap=4' "$log" || fail "The log does not name the trap of the worker"

# A trap in a task that the worker forked ends the worker as well.
start fault
check fault 'waits=yes
fault=signed_out failed
worker=ended'
start fault_sign_in
check fault_sign_in 'fault=signed_out failed
worker=ended'
[ "$(grep -aoE '^.*bloodlabel *: worker trap=4' "$log" | sort -u | wc -l)" -ge 3 ] || fail "The log does not name the trap of each worker"

start links
check links 'c_link=not_opened
plain=not_opened
intent=not_opened
file=not_opened
newline=not_opened
link=asked'
# Android logs each activity that an app asks for, with who asked. Of the addresses only the https one
# may have come that far.
uid=$(in_app "id -u")
asked=$(timeout 60 adb logcat -b main,system -d | tr -d '\r' | sed -n "/blsuno *: $mark\$/,\$p" | grep -E "START u[0-9]+ .* from uid $uid( |\$)" || true)
[ "$(wc -l <<<"$asked")" = 1 ] && grep -q 'act=android.intent.action.VIEW .*dat=https://example.com/' <<<"$asked" ||
  fail "$(printf 'Expected one https address for the browser, got:\n%s' "$asked")"
grep -qF 'cat=[android.intent.category.BROWSABLE]' <<<"$asked" || fail "The address did not go to a browser only"

grep -aq blsuno "$log" || fail "The log of the test is missing"
# In the address for the browser, see probe.blood.
! grep -aqF fake-state-of-the-browser-test "$log" || fail "A log holds an address with its state"
! grep -aqE 'fake-(code|access|refresh|client)-' "$log" || fail "A log holds a code or a token"
! grep -aqF -e "$state" "$log" || fail "A log holds the state of a sign-in"
! grep -aq 'JNI DETECTED ERROR' "$log" || fail "CheckJNI found an error"
! grep -aqF ">>> $app <<<" "$log" || fail "The app crashed"
echo "Signing in on a thread of its own on Android works"
