#!/bin/sh
# Builds the Android app: the Blood library for arm64, the Java shell, and one signed APK.
# usage: phone/build.sh [OUT.apk]        (default out/Orlok.apk)
#
# Needs Blood on PATH, a JDK, the Android SDK in ANDROID_HOME (a platform and build tools) and the NDK in
# ANDROID_NDK_HOME. GitHub's Ubuntu runners have all of them. Without a keystore in ORLOK_KEYSTORE it signs with a
# key of its own, made once in out/, which is fine for trying it and not for a release.
set -eu
cd "$(dirname "$0")/.."
apk=${1:-out/Orlok.apk}
sdk=${ANDROID_HOME:?set ANDROID_HOME to the Android SDK}
: "${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to the Android NDK}"
export ANDROID_NDK_HOME
platform=$(ls -d "$sdk"/platforms/android-* | sort -V | tail -1)
tools=$(ls -d "$sdk"/build-tools/* | sort -V | tail -1)
jar=$platform/android.jar
app=phone/app
work=out/phone
rm -rf "$work"
mkdir -p "$work/lib/arm64-v8a" "$work/res/mipmap-mdpi" "$work/res/mipmap-xxxhdpi" "$work/assets/fonts" "$work/classes" "$work/gen" "$work/dex"

step() { printf '\n== %s\n' "$*"; "$@"; }

step blood pkg fetch # the packages in package.lock, checked against their hashes
step blood build phone.app.main --emit cdylib --target android-arm64 -o "$work/lib/arm64-v8a/liborlok.so"

# The launcher's own icon and type.
cp -R "$app/res/." "$work/res/"
cp assets/icon/linux/hicolor/48x48/apps/orlok.png "$work/res/mipmap-mdpi/ic_launcher.png"
cp assets/icon/linux/hicolor/256x256/apps/orlok.png "$work/res/mipmap-xxxhdpi/ic_launcher.png"
cp assets/fonts/JetBrainsMono-*.ttf "$work/assets/fonts/"

step "$tools/aapt2" compile --dir "$work/res" -o "$work/res.zip"
# Fonts stay uncompressed, so that Android can open them where they are.
step "$tools/aapt2" link -I "$jar" --manifest "$app/AndroidManifest.xml" -A "$work/assets" -0 ttf --java "$work/gen" -o "$work/unsigned.apk" "$work/res.zip"

find "$app/java" "$work/gen" -name '*.java' > "$work/sources.txt"
step javac -nowarn -encoding UTF-8 --release 11 -classpath "$jar" -d "$work/classes" @"$work/sources.txt"
step "$tools/d8" --release --min-api 28 --lib "$jar" --output "$work/dex" $(find "$work/classes" -name '*.class')

# The library goes in uncompressed and aligned, so that Android maps it straight from the APK.
(cd "$work/dex" && zip -q "../unsigned.apk" classes.dex)
(cd "$work" && zip -q -0 unsigned.apk lib/arm64-v8a/liborlok.so)
step "$tools/zipalign" -f -p 4 "$work/unsigned.apk" "$work/aligned.apk"

store=${ORLOK_KEYSTORE:-out/orlok-debug.keystore}
pass=${ORLOK_KEYSTORE_PASS:-android}
if [ ! -f "$store" ]; then
    keytool -genkeypair -keystore "$store" -storepass "$pass" -keypass "$pass" -alias orlok -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Orlok" >/dev/null 2>&1
fi
mkdir -p "$(dirname "$apk")"
step "$tools/apksigner" sign --ks "$store" --ks-pass "pass:$pass" --out "$apk" "$work/aligned.apk"
echo "$apk"
