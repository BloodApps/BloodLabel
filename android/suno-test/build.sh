#!/usr/bin/env bash
# Builds build/android-suno/test.apk: the probe of this folder with its host in C, for the emulator.
# Needs ANDROID_HOME, ANDROID_NDK_HOME and a JDK, on x86-64 Linux.
# `./android/suno-test/build.sh --check` needs none of them: it runs the tests of android/suno/, which
# is in no workspace but the one made here, and type-checks the probe for Android. check.sh calls it.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
out="$root/build/android-suno"
ws="$out/ws"

blood=$(BLOOD_NO_WINDOW=1 ./setup.sh)
export PATH="$blood:$PATH"

rm -rf "$out"
lib="$out/apk/lib/arm64-v8a"
mkdir -p "$ws/build" "$lib"

# A copy of the workspace, as in android/build.sh: Android has pthread inside libc and no library of
# that name, and the desktop build stays as it is.
git ls-files -co --exclude-standard -z | tar --null -T - -cf - | tar -xf - -C "$ws"
cp -R build/deps "$ws/build/deps"
sed -i 's|"build/deps/controls"\]|"build/deps/controls", "android/suno", "android/suno-test"]|' "$ws/workspace.blood"
grep -q '"android/suno-test"\]' "$ws/workspace.blood" || { echo "workspace.blood has changed; update android/suno-test/build.sh" >&2; exit 1; }
sed -i 's/libs: \["dl", "pthread"\]/libs: ["dl"]/' "$ws"/{app,secrets,sound}/package.blood
# What the emulator needs for files and certificates, see translated.c, and what the package `app`
# asks for and Android 11 lacks. Blood takes no C from outside the folder of a package.
cp web/tls/probe/translated.c android/compat.c "$ws/android/suno-test/"

cd "$ws"
if [ "${1:-}" = --check ]; then
  blood test phone.suno
  blood lint phone.suno phone.probe
  blood build phone.probe.probe --emit ir --target android-arm64 -o "$out/probe.ll"
  exit
fi

: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
ndk=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}
blood build phone.probe.probe --emit cdylib --target android-arm64 -o "$lib/libapp.so"
llvm="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin"
exported=$("$llvm/llvm-nm" -D --defined-only "$lib/libapp.so")
grep -q ' ANativeActivity_onCreate$' <<<"$exported" || { echo "libapp.so has no entry for Android" >&2; exit 1; }
# Without this a function of the pages that host.c does not name would only show as an app that does
# not start. android/build.sh checks the whole list for the app.
wanted=$("$llvm/llvm-nm" -D --undefined-only "$lib/libapp.so")
if grep -E ' (blood|bl|bloodlabel)_' <<<"$wanted"; then echo "libapp.so lacks these functions; see host.c" >&2; exit 1; fi

"$root/android/apk.sh" "$root/android/suno-test/AndroidManifest.xml" "$out/apk" "$out/test.apk"
