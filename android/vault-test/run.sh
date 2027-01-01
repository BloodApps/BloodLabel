#!/usr/bin/env bash
# Installs the APK of build.sh, starts the app once for each step of secrets/phone/probe and checks
# what it logged, what lies in its files and that no log holds a secret. Runs in the emulator that
# android/emulator.sh booted.
set -euo pipefail
cd "$(dirname "$0")/../.."

app=org.bloodapps.bloodlabel.vaulttest
out="$PWD/build/android-vault"
# Every secret of the probe starts like this. The values are invented.
secret=fake-vault-secret
# The name of the key of the probe's first account, as secrets/phone/vault.c makes it.
alias=bloodlabel.secrets.$(printf %s fake-vault-account | sha256sum | cut -d' ' -f1)

[ -f "$out/test.apk" ] || { echo "$out/test.apk is missing: run android/vault-test/build.sh first" >&2; exit 1; }
[ "$(timeout 30 adb get-state 2>/dev/null)" = device ] ||
  { echo "No emulator: run this through android/emulator.sh" >&2; exit 1; }

# Every log buffer of every step.
log="$out/logcat.txt"
: >"$log"
finish() {
  if [ "$?" != 0 ]; then
    timeout 30 adb logcat -b all -d >>"$log" 2>/dev/null || true
    echo "----- log of the test -----"; grep -aE "blvault|$app|JNI DETECTED|DEBUG *:" "$log" | tail -80 || true
  fi
}
trap finish EXIT

fail() { echo "$*" >&2; exit 1; }

# Runs a command as the app, in its data folder. The command holds no single quote.
in_app() { timeout 60 adb shell "run-as $app sh -c '$1'" | tr -d '\r'; }

# Starts the app anew for one step and compares its answers. `logcat -c` does not always empty the
# log of the emulator, so a mark goes into it before the app starts: only what follows counts. A
# third argument is the key that the step `spoiled` changes.
run="$$-$(date +%s)"
runs=0
step() {
  runs=$((runs + 1))
  mark="run-$run-$runs-$1"
  timeout 30 adb shell am force-stop "$app"
  in_app "mkdir -p files && echo $1 >files/step && echo ${3:-} >>files/step && echo $mark >files/mark"
  timeout 30 adb shell log -t blvault "$mark"
  timeout 60 adb shell am start -n "$app/android.app.NativeActivity"
  SECONDS=0
  until got=$(timeout 30 adb logcat -d -v raw -s blvault | tr -d '\r' | sed -n "/^$mark\$/,\$p" | tail -n +2); grep -qx 'done' <<<"$got"; do
    [ "$SECONDS" -lt 180 ] || fail "The step $1 gave no answer in 3 minutes"
    sleep 2
  done
  timeout 60 adb logcat -b all -d >>"$log"
  got=$(grep -v '^--------- ' <<<"$got")
  want="$2
thread=as_before
done"
  [ "$got" = "$want" ] || fail "$(printf 'Step %s. Expected:\n%s\nGot:\n%s' "$1" "$want" "$got")"
  echo "step $1: as expected"
}

# The names of the sealed files, and whatever else lies beside them.
sealed_files() { in_app "ls -A no_backup/secrets"; }

# Two files of sealed secrets and nothing else, and no file of the app holds a secret.
check_files() {
  names=$(sealed_files)
  [ "$(wc -l <<<"$names")" = 2 ] && [ "$(grep -cE '^[0-9a-f]{64}\.sealed$' <<<"$names")" = 2 ] ||
    fail "$(printf 'Expected two sealed files, got:\n%s' "$names")"
  timeout 60 adb exec-out "run-as $app sh -c 'find . -type f -exec cat {} +'" >"$out/files.bin"
  # The mark of the last step lies in a file, so an error text in place of the files does not pass.
  grep -aq "$mark" "$out/files.bin" || fail "The files of the app could not be read"
  ! grep -aq "$secret" "$out/files.bin" || fail "A file of the app holds a secret as it is"
}

timeout 60 adb uninstall "$app" >/dev/null 2>&1 || true
timeout 180 adb install "$out/test.apk"
# Android checks the JNI calls of a debuggable app. Asked for here as well, so that it does not
# depend on that alone.
timeout 30 adb shell setprop debug.checkjni 1
timeout 30 adb logcat -G 16M

step keep 'before=none
keep=kept
other_keep=kept
find=same
other=same
fresh_iv=yes
own=same
stranger=none
unknown_version=none
garbage=none
empty=none
tasks_keep=kept
tasks_find=same
tasks_forget=done
folder=no_backup
files=2'
check_files

# `step` stops the app first: the secrets come from the files and the Keystore.
step restart 'find=same
other=same'
check_files

# One file gets a byte too many, the other another version.
read -r first second <<<"$(sealed_files | tr '\n' ' ')"
in_app "printf x >>no_backup/secrets/$first"
in_app "printf x | dd of=no_backup/secrets/$second conv=notrunc bs=1 2>/dev/null"
step damaged 'find=none
other=none
keep=kept
other_keep=kept
find_again=same'
check_files

# A key that Android refuses to encrypt with: the next save replaces it.
step spoiled 'spoiled=yes
find=none
keep=kept
find_again=same' "$alias"
check_files

step drop 'lose_key=done
find_without_key=none
other_keeps_its_key=same
keep=kept
find_again=same
own_before=same
forget=done
other_forget=done
find_after=none
other_after=none
key_after=none
other_key_after=none
files=0'
names=$(sealed_files)
[ -z "$names" ] || fail "$(printf 'Files are left after forget:\n%s' "$names")"

grep -aq blvault "$log" || fail "The log of the test is missing"
! grep -aq "$secret" "$log" || fail "A log holds a secret"
! grep -aq 'JNI DETECTED ERROR' "$log" || fail "CheckJNI found an error"
! grep -aqF ">>> $app <<<" "$log" || fail "The app crashed"
echo "Keeping secrets on Android works"
