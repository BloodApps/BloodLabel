#!/usr/bin/env bash
# Packs the APK of a test in the emulator and signs it with a key that is made for this build and
# thrown away.
#
#   android/apk.sh <AndroidManifest.xml> <folder that holds lib/> <out.apk>
#
# The paths are absolute. Needs ANDROID_HOME and a JDK.
set -euo pipefail
manifest=$1 content=$2 apk=$3
sdk=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}
tools=$(printf '%s\n' "$sdk"/build-tools/* | sort -V | tail -1)
jar=$(printf '%s\n' "$sdk"/platforms/android-*/android.jar | sort -V | tail -1)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

"$tools/aapt2" link -I "$jar" --manifest "$manifest" -o "$work/unaligned.apk"
(cd "$content" && zip -q -r "$work/unaligned.apk" lib)
"$tools/zipalign" -p -f 4 "$work/unaligned.apk" "$work/aligned.apk"
keytool -genkeypair -keystore "$work/throwaway.keystore" -storepass android -keypass android \
  -alias test -keyalg RSA -keysize 2048 -validity 30 -dname "CN=BloodLabel test" >/dev/null 2>&1
"$tools/apksigner" sign --ks "$work/throwaway.keystore" --ks-pass pass:android --out "$apk" "$work/aligned.apk"
"$tools/apksigner" verify "$apk"
echo "Built $apk"
