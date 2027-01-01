#!/usr/bin/env bash
# Builds build/android-tls/test.apk: the probe of web/tls/probe and a host in C, for the emulator.
# Also makes the certificates of the run, which run.sh serves. Needs ANDROID_HOME,
# ANDROID_NDK_HOME, a JDK and openssl, on x86-64 Linux.
set -euo pipefail
cd "$(dirname "$0")/../.."
root=$PWD
out="$root/build/android-tls"
ws="$out/ws"

sdk=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}
ndk=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}
blood=$(BLOOD_NO_WINDOW=1 ./setup.sh)
export PATH="$blood:$PATH"

rm -rf "$out"
lib="$out/apk/lib/arm64-v8a"
mkdir -p "$ws/build" "$lib" "$out/certs"

# An authority that lives for this run, and two certificates of it: one for the computer as the
# emulator sees it, one for another name.
cd "$out/certs"
key() { openssl req -newkey ec -pkeyopt ec_paramgen_curve:P-256 -nodes -keyout "$1.key" "${@:2}" 2>/dev/null; }
key ca -x509 -days 2 -subj "/CN=BloodLabel test authority" -out ca.pem
for leaf in "good IP:10.0.2.2" "other DNS:other.example"; do
  name=${leaf% *}
  key "$name" -subj "/CN=test server" -addext "subjectAltName=${leaf#* }" -out "$name.csr"
  openssl x509 -req -in "$name.csr" -CA ca.pem -CAkey ca.key -CAcreateserial -days 2 \
    -copy_extensions copy -out "$name.pem" 2>/dev/null
done
{ echo 'static const char CA[] ='; sed 's/.*/"&\\n"/' ca.pem; echo ';'; } >"$out/ca.h"

# A copy of the workspace, as in android/build.sh: Android has pthread inside libc and no library of
# that name, and the desktop build stays as it is.
cd "$root"
git ls-files -co --exclude-standard -z | tar --null -T - -cf - | tar -xf - -C "$ws"
cp -R build/deps "$ws/build/deps"
sed -i 's/libs: \["dl", "pthread"\]/libs: ["dl"]/' "$ws"/web/package.blood
(cd "$ws" && blood build web.tls.probe.probe --emit cdylib --target android-arm64 \
  --emit-header "$out/probe.h" -o "$lib/libapp.so")

llvm="$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin"
"$llvm/aarch64-linux-android28-clang" -shared -fPIC -Wall -Wextra -Werror -I"$out" android/tls-test/host.c \
  -L"$lib" -lapp -llog -landroid -Wl,--no-undefined -o "$lib/libhost.so"

tools=$(printf '%s\n' "$sdk"/build-tools/* | sort -V | tail -1)
jar=$(printf '%s\n' "$sdk"/platforms/android-*/android.jar | sort -V | tail -1)
"$tools/aapt2" link -I "$jar" --manifest android/tls-test/AndroidManifest.xml -o "$out/unaligned.apk"
(cd "$out/apk" && zip -q -r ../unaligned.apk lib)
"$tools/zipalign" -p -f 4 "$out/unaligned.apk" "$out/aligned.apk"
# A key that is made for this build and thrown away.
keytool -genkeypair -keystore "$out/throwaway.keystore" -storepass android -keypass android \
  -alias test -keyalg RSA -keysize 2048 -validity 30 -dname "CN=BloodLabel test" >/dev/null 2>&1
"$tools/apksigner" sign --ks "$out/throwaway.keystore" --ks-pass pass:android --out "$out/test.apk" "$out/aligned.apk"
rm "$out/throwaway.keystore"
"$tools/apksigner" verify "$out/test.apk"
echo "Built $out/test.apk"
