#!/usr/bin/env bash
# Builds build/android/BloodLabel-test.apk, for a phone with a 64-bit ARM processor and Android 9 or
# newer. Needs the Android SDK and NDK (ANDROID_HOME, ANDROID_NDK_HOME) and a JDK.
# `./android/build.sh --check` only type-checks for Android and needs none of them.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
out="$root/build/android"
ws="$out/ws"

blood=$(BLOOD_NO_WINDOW=1 ./setup.sh)
export PATH="$blood:$PATH"

# A copy of the workspace with the package of this folder and `ui.android` added, so that the
# desktop build stays as it is.
rm -rf "$out"
mkdir -p "$ws/build"
git ls-files -z | tar --null -T - -cf - | tar -xf - -C "$ws"
cp -R build/deps "$ws/build/deps"

# `ui.android` from the same commit as `ui`.
commit=$(sed -n 's/^commit=//p' ui.sh)
git init -q "$out/ui-src"
(
  cd "$out/ui-src"
  git sparse-checkout set --no-cone /pkg/ui/android/
  git fetch -q --depth 1 --filter=blob:none https://github.com/anomalyco/blood "$commit"
  git -c advice.detachedHead=false checkout -q "$commit"
)
cp -R "$out/ui-src/pkg/ui/android" "$ws/build/deps/ui/android"
rm -rf "$out/ui-src"
# Its tests, which are not built here, ask for packages of Blood that this workspace does not list.
sed -i '/^    test_deps: \[/,/^    \]/d' "$ws/build/deps/ui/android/package.blood"

sed -i 's|"build/deps/controls"\]|"build/deps/controls", "build/deps/ui/android", "android", "android/suno"]|' "$ws/workspace.blood"
grep -q '"build/deps/ui/android", "android", "android/suno"' "$ws/workspace.blood" || { echo "workspace.blood has changed; update android/build.sh" >&2; exit 1; }
# Android has pthread inside libc and no library of that name.
sed -i 's/libs: \["dl", "pthread"\]/libs: ["dl"]/' "$ws"/{app,secrets,sound}/package.blood

# The host in C that comes with `ui.android`, laid out as its README says.
ui="$ws/build/deps/ui"
mkdir -p "$ws/android/android" "$ws/android/mac"
cp -R "$ui/android/AndroidApp.h" "$ui/android/host" "$ws/android/android/"
cp "$ui"/{ui_host_abi.h,ui_host_abi_gen.h,ui_clips.h,ui_icons.h} "$ws/android/"
cp "$ui/mac/ui_types.h" "$ws/android/mac/"
patch -s -p1 -d "$ws/android/android/host" < android/host.patch

cd "$ws"
if [ "${1:-}" = --check ]; then
  blood build phone.main --emit ir --target android-arm64 -o "$out/app.ll"
  exit
fi

sdk=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}
ndk=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}
tools=$(printf '%s\n' "$sdk"/build-tools/* | sort -V | tail -1)
jar=$(printf '%s\n' "$sdk"/platforms/android-*/android.jar | sort -V | tail -1)
llvm="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin"

mkdir -p "$out/apk/lib/arm64-v8a" "$out/apk/assets/fonts"
so="$out/apk/lib/arm64-v8a/libapp.so"
blood build phone.main --emit cdylib --target android-arm64 -o "$so"
"$llvm/llvm-strip" --strip-unneeded "$so"
# A symbol that no library of Android has would only show as a crash at the start on the phone. So
# every symbol the file asks for must be in one of the libraries it names, as Android 9 has them.
sysroot="$ndk/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/28"
"$llvm/llvm-readelf" -d "$so" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | while read -r lib; do
  "$llvm/llvm-nm" -D --defined-only "$sysroot/$lib"
done | awk '{ sub(/@.*/, "", $NF); print $NF }' | sort -u > "$out/provided"
"$llvm/llvm-nm" -D --undefined-only "$so" | awk '$(NF-1) == "U" { sub(/@.*/, "", $NF); print $NF }' | sort -u > "$out/wanted"
if [ -n "$(comm -23 "$out/wanted" "$out/provided")" ]; then
  echo "libapp.so asks for symbols that Android 9 does not have:" >&2
  comm -23 "$out/wanted" "$out/provided" >&2
  exit 1
fi
"$llvm/llvm-nm" -D --defined-only "$so" | grep -q ' ANativeActivity_onCreate$' || { echo "libapp.so has no entry for Android" >&2; exit 1; }

cp "$root"/app/fonts/* "$out/apk/assets/fonts/"
# The icon of the app and how its window looks.
"$tools/aapt2" compile --dir "$root/android/res" -o "$out/apk/res.zip"
"$tools/aapt2" link -I "$jar" --manifest "$root/android/AndroidManifest.xml" -A "$out/apk/assets" -0 ttf -o "$out/apk/base.apk" "$out/apk/res.zip"
(cd "$out/apk" && zip -q -r base.apk lib)
"$tools/zipalign" -p -f 4 "$out/apk/base.apk" "$out/apk/aligned.apk"
# A key that is made for this build and thrown away: a test build is not published. So a newer test
# build can only be installed after the older one was removed.
keytool -genkeypair -keystore "$out/apk/throwaway.keystore" -storepass android -keypass android \
  -alias test -keyalg RSA -keysize 2048 -validity 365 -dname "CN=BloodLabel test" >/dev/null 2>&1
"$tools/apksigner" sign --ks "$out/apk/throwaway.keystore" --ks-pass pass:android --out "$out/BloodLabel-test.apk" "$out/apk/aligned.apk"
rm "$out/apk/throwaway.keystore"
"$tools/apksigner" verify "$out/BloodLabel-test.apk"
ls -l "$out/BloodLabel-test.apk"
