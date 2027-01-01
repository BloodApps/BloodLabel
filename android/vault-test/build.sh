#!/usr/bin/env bash
# Builds build/android-vault/test.apk: secrets/phone/probe, the probe of the Keystore with its host
# in C, for the emulator. Needs ANDROID_HOME, ANDROID_NDK_HOME and a JDK, on x86-64 Linux.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
out="$root/build/android-vault"
ws="$out/ws"

: "${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}"
ndk=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}
blood=$(BLOOD_NO_WINDOW=1 ./setup.sh)
export PATH="$blood:$PATH"

rm -rf "$out"
lib="$out/apk/lib/arm64-v8a"
mkdir -p "$ws/build" "$lib"

# A copy of the workspace, as in android/build.sh: Android has pthread inside libc and no library of
# that name, and the desktop build stays as it is.
git ls-files -co --exclude-standard -z | tar --null -T - -cf - | tar -xf - -C "$ws"
cp -R build/deps "$ws/build/deps"
sed -i 's/libs: \["dl", "pthread"\]/libs: ["dl"]/' "$ws"/secrets/package.blood
(cd "$ws" && blood build secrets.phone.probe.probe --emit cdylib --target android-arm64 -o "$lib/libapp.so")
exported=$("$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-nm" -D --defined-only "$lib/libapp.so")
grep -q ' ANativeActivity_onCreate$' <<<"$exported" || { echo "libapp.so has no entry for Android" >&2; exit 1; }

"$root/android/apk.sh" "$root/android/vault-test/AndroidManifest.xml" "$out/apk" "$out/test.apk"
