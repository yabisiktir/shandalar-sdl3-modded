#!/usr/bin/env bash
# Build the current checkout into build-android/shandalar.apk: Magic Duel and
# Shandalar for Android 7 and newer; with --bundle-assets also into
# shandalar-full.apk, which has the game data inside. Runs on macOS and Linux.
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build_dir="$repo_dir/build-android"
package=dev.shandalar
min_sdk=24
abis=${SHANDALAR_ANDROID_ABIS:-arm64-v8a}
install=0
push_data=0
bundle_assets=0

usage() {
  echo "Usage: $0 [--bundle-assets] [--install] [--push-data]"
  echo "Builds build-android/shandalar.apk, without the game data: the app asks for a"
  echo "zip of the Manalink folder when it first starts."
  echo "  --bundle-assets  also build build-android/shandalar-full.apk, which brings the"
  echo "                   game data and unpacks it at the first start"
  echo "  --install        install the APK (the full one if it was built) on the connected"
  echo "                   device or running emulator"
  echo "  --push-data      also copy the game data to it; quicker than the full APK to"
  echo "                   update the program, but slower to copy"
  echo "  SHANDALAR_ASSET_DIR         game data folder (default: ../Manalink)"
  echo "  SHANDALAR_ONLINE_RELAY       the online duel relay the app starts with (relay/)"
  echo "  SHANDALAR_EXTRA_ASSET_DIR   a Shandalar installation to take what is missing there"
  echo "                              from; Manalink's data is not enough for the adventure"
  echo "  SHANDALAR_ANDROID_ABIS      space-separated ABIs (default: arm64-v8a;"
  echo "                              also x86_64, armeabi-v7a)"
  echo "  SHANDALAR_ANDROID_KEYSTORE, SHANDALAR_ANDROID_KEYSTORE_PASS,"
  echo "  SHANDALAR_ANDROID_KEY_ALIAS signing key (default: Android's debug key)"
  echo "  ANDROID_HOME                Android SDK, with an NDK, platform and build tools"
  echo "  SHANDALAR_ANDROID_API       numeric platform API (default: newest stable installed)"
  echo "  ANDROID_SERIAL              which device, if there are several"
}
for arg in "$@"; do
  case $arg in
    --help) usage; exit 0 ;;
    --install) install=1 ;;
    --bundle-assets) bundle_assets=1 ;;
    --push-data) install=1; push_data=1 ;;
    *) echo "Unexpected argument: $arg" >&2; usage >&2; exit 2 ;;
  esac
done
if (( bundle_assets && push_data )); then
  echo "Use either --bundle-assets or --push-data." >&2
  exit 2
fi

fail() { echo "$*" >&2; exit 1; }
latest() { # newest entry of a directory, by version number
  ls -1 "$1" 2>/dev/null | sort -V | tail -1
}

sdk=${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}
for candidate in "$HOME/Library/Android/sdk" "$HOME/Android/Sdk"; do
  [[ -z $sdk && -d $candidate ]] && sdk=$candidate
done
[[ -n $sdk && -d $sdk ]] || fail "Android SDK not found: set ANDROID_HOME."
ndk=${ANDROID_NDK_HOME:-$sdk/ndk/$(latest "$sdk/ndk")}
toolchain="$ndk/build/cmake/android.toolchain.cmake"
[[ -f $toolchain ]] || fail "Android NDK not found: install one with Android Studio's SDK Manager (tested: 28.2.13676358) or set ANDROID_NDK_HOME."
build_tools_version=$(latest "$sdk/build-tools")
[[ -n $build_tools_version ]] || fail "Android build tools not found in $sdk/build-tools."
tools="$sdk/build-tools/$build_tools_version"
# A preview directory such as android-37-beta3 must never become a target codename.
target_sdk=${SHANDALAR_ANDROID_API:-}
if [[ -z $target_sdk ]]; then
  for candidate in "$sdk"/platforms/android-*; do
    [[ -f "$candidate/android.jar" && ${candidate##*/} =~ ^android-([1-9][0-9]*)$ ]] || continue
    api=${BASH_REMATCH[1]}
    if (( api > ${target_sdk:-0} )); then target_sdk=$api; fi
  done
fi
[[ $target_sdk =~ ^[1-9][0-9]*$ ]] || fail "Set SHANDALAR_ANDROID_API to an installed numeric Android API level."
platform="$sdk/platforms/android-$target_sdk"
[[ -f "$platform/android.jar" ]] || fail "Missing Android platform: $platform/android.jar"
for command in cmake ninja java javac keytool zip git python3; do
  command -v "$command" >/dev/null 2>&1 || fail "Missing required command: $command"
done

asset_dirs=()
if (( bundle_assets || push_data )); then
  asset_dirs=("${SHANDALAR_ASSET_DIR:-$repo_dir/../Manalink}")
  [[ -n ${SHANDALAR_EXTRA_ASSET_DIR:-} ]] && asset_dirs+=("$SHANDALAR_EXTRA_ASSET_DIR")
  for dir in "${asset_dirs[@]}"; do
    [[ -d $dir ]] || fail "Assets directory is missing: $dir"
  done
fi

# Uncommitted changes get a name of their own: a report only makes sense with the same code.
version=$(git -C "$repo_dir" describe --tags --always 2>/dev/null || echo dev)
changes=$(cd "$repo_dir" && { git diff HEAD; git ls-files -z --others --exclude-standard -- src | xargs -0 cat; } 2>/dev/null \
  | git hash-object --stdin 2>/dev/null | cut -c1-7)
[[ -z $changes || $changes == e69de29 ]] || version+="-$changes" # the hash of nothing

# Native libraries, one build per ABI.
apk_dir="$build_dir/apk"
rm -rf "$apk_dir"
mkdir -p "$apk_dir"
for abi in $abis; do
  native="$build_dir/$abi"
  cmake -S "$repo_dir" -B "$native" -G Ninja \
    -DCMAKE_TOOLCHAIN_FILE="$toolchain" \
    -DANDROID_ABI="$abi" \
    -DANDROID_PLATFORM="android-$min_sdk" \
    -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=Release \
    -DSHANDALAR_BUILD_FACEMAKER=OFF \
    -DSHANDALAR_BUILD_SHANDALAR=ON \
    -DSHANDALAR_BUILD_TESTS=OFF \
    -DSHANDALAR_ONLINE_SPIKE=ON \
    ${SHANDALAR_ONLINE_RELAY:+-DSHANDALAR_ONLINE_RELAY="$SHANDALAR_ONLINE_RELAY"}
  cmake --build "$native" --parallel --target shandalar magic-duel
  mkdir -p "$apk_dir/lib/$abi"
  symbols="$build_dir/symbols/$version/$abi"
  mkdir -p "$symbols"
  cp "$native/src/shandalar/libshandalar.so" "$native/src/shandalar/libmagic-duel.so" "$symbols/"
  cp "$native/src/shandalar/libshandalar.so" "$native/src/shandalar/libmagic-duel.so" \
    "$native/_deps/sdl3-build/libSDL3.so" "$apk_dir/lib/$abi/"
  strip=("$ndk"/toolchains/llvm/prebuilt/*/bin/llvm-strip)
  # The games keep their functions' names, for problem reports.
  "${strip[0]}" --strip-debug "$apk_dir/lib/$abi"/libshandalar.so "$apk_dir/lib/$abi"/libmagic-duel.so
  "${strip[0]}" --strip-unneeded "$apk_dir/lib/$abi"/libSDL3.so
  sdl_source=$(sed -n 's/^FETCHCONTENT_SOURCE_DIR_SDL3:PATH=//p' "$native/CMakeCache.txt")
  sdl_source=${sdl_source:-$native/_deps/sdl3-src}
done

# Reports from the last few builds can be read; each takes some 200 MB.
ls -1dt "$build_dir"/symbols/*/ 2>/dev/null | tail -n +5 | while IFS= read -r old; do
  rm -rf "$old"
done

# Resources, then our and SDL's Java classes.
work="$build_dir/java"
rm -rf "$work"
mkdir -p "$work/generated" "$work/classes"
version_code=$(git -C "$repo_dir" rev-list --count HEAD 2>/dev/null || echo 1)
"$tools/aapt2" compile --dir "$repo_dir/src/android/res" -o "$work/resources.zip"
"$tools/aapt2" link "$work/resources.zip" \
  --manifest "$repo_dir/src/android/AndroidManifest.xml" \
  -I "$platform/android.jar" \
  --min-sdk-version "$min_sdk" --target-sdk-version "$target_sdk" \
  --version-code "$version_code" --version-name "$version" \
  --java "$work/generated" -o "$work/base.apk"
find "$repo_dir/src/android/java" "$work/generated" \
  "$sdl_source/android-project/app/src/main/java" -name '*.java' > "$work/sources.txt"
# Paths with spaces need quoting in a javac argument file.
sed 's/.*/"&"/' "$work/sources.txt" > "$work/sources.args"
# -parameters: d8 before build tools 35 stops at unnamed ones from JDK 21+.
javac -nowarn -Xlint:-options -parameters --release 11 -encoding UTF-8 \
  -classpath "$platform/android.jar" -d "$work/classes" "@$work/sources.args"
(cd "$work/classes" && zip -qr ../classes.jar .)
"$tools/d8" --release --min-api "$min_sdk" --lib "$platform/android.jar" \
  --output "$apk_dir" "$work/classes.jar"

# Package and sign.
keystore=${SHANDALAR_ANDROID_KEYSTORE:-$HOME/.android/debug.keystore}
key_pass=${SHANDALAR_ANDROID_KEYSTORE_PASS:-android}
key_alias=${SHANDALAR_ANDROID_KEY_ALIAS:-androiddebugkey}
if [[ ! -f $keystore ]]; then
  [[ -z ${SHANDALAR_ANDROID_KEYSTORE:-} ]] || fail "Signing key not found: $keystore"
  mkdir -p "$(dirname -- "$keystore")"
  keytool -genkeypair -keystore "$keystore" -storepass android -keypass android \
    -alias androiddebugkey -keyalg RSA -keysize 2048 -validity 10000 \
    -dname "CN=Android Debug,O=Android,C=US"
fi
export SHANDALAR_KEY_PASS="$key_pass" # not on the command line, where others can see it
sign() { # unsigned.apk signed.apk
  "$tools/zipalign" -f 4 "$1" "$work/aligned.apk"
  "$tools/apksigner" sign --ks "$keystore" --ks-key-alias "$key_alias" \
    --ks-pass env:SHANDALAR_KEY_PASS --key-pass env:SHANDALAR_KEY_PASS \
    --v4-signing-enabled false --out "$2" "$work/aligned.apk"
  rm -f "$work/aligned.apk"
  echo "Built $2 ($(du -h "$2" | cut -f1 | tr -d ' '))"
}
cp "$work/base.apk" "$work/unsigned.apk"
(cd "$apk_dir" && zip -qr "$work/unsigned.apk" classes*.dex lib)
# Where problem reports go (README.md), and the version that can read their addresses.
[[ ${SHANDALAR_ONLINE_RELAY:-} =~ ^(((wss|https)://)?[A-Za-z0-9.-]+/?)?$ ]] \
  || fail "SHANDALAR_ONLINE_RELAY must look like name.example.workers.dev."
[[ ${SHANDALAR_REPORT_REPO:-} =~ ^([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)?$ ]] \
  || fail "SHANDALAR_REPORT_REPO must look like owner/name."
[[ ${SHANDALAR_REPORT_CLIENT_ID:-} =~ ^[A-Za-z0-9._-]*$ ]] \
  || fail "SHANDALAR_REPORT_CLIENT_ID must be a GitHub App's client ID."
[[ ${SHANDALAR_REPORT_TEST_SERVER:-} =~ ^(http://localhost:[0-9]+)?$ ]] \
  || fail "SHANDALAR_REPORT_TEST_SERVER must be on localhost."
mkdir -p "$work/report/assets"
printf '%s=%s\n' version "$version" repository "${SHANDALAR_REPORT_REPO:-}" \
  client "${SHANDALAR_REPORT_CLIENT_ID:-}" server "${SHANDALAR_REPORT_TEST_SERVER:-}" \
  > "$work/report/assets/report.properties"
(cd "$work/report" && zip -q "$work/unsigned.apk" assets/report.properties)
sign "$work/unsigned.apk" "$build_dir/shandalar.apk"
install_apk="$build_dir/shandalar.apk"

if (( bundle_assets )); then
  bundle="$build_dir/bundle"
  mkdir -p "$bundle/assets"
  python3 "$repo_dir/tools/pack_game_data.py" --zip "$bundle/assets/gamedata.zip" \
    --info "$bundle/assets/gamedata.properties" "${asset_dirs[@]}"
  # Stored: the zip is compressed already.
  (cd "$bundle" && zip -q0 "$work/unsigned.apk" assets/gamedata.zip assets/gamedata.properties)
  sign "$work/unsigned.apk" "$build_dir/shandalar-full.apk"
  install_apk="$build_dir/shandalar-full.apk"
fi
rm -f "$work/unsigned.apk"

if (( install )); then
  adb="$sdk/platform-tools/adb"
  "$adb" install -r "$install_apk"
fi
if (( push_data )); then
  data="/sdcard/Android/data/$package/files"
  stage="$build_dir/push"
  python3 "$repo_dir/tools/pack_game_data.py" --stage "$stage" "${asset_dirs[@]}"
  echo "Copying the game data; this takes a few minutes."
  "$adb" shell "mkdir -p $data && rm -rf $data/assets.part && mkdir $data/assets.part"
  # "adb push" may not create folders here, but the shell may.
  (cd "$stage" && find . -type d | sed "s|.*|mkdir -p '$data/assets.part/&'|") > "$work/folders.sh"
  "$adb" shell < "$work/folders.sh"
  # Not a tar through "adb shell" or "exec-in": piping this much into them can hang.
  if ! "$adb" push "$stage/." "$data/assets.part/" | tail -1; then
    rm -rf "$stage"
    "$adb" shell "rm -rf $data/assets.part" || true
    fail "Copying failed. The device needs room for the new game data beside any old one."
  fi
  rm -rf "$stage"
  # These files belong to adb's user. The app must read them and save decks; the
  # folder above keeps other apps out.
  "$adb" shell "chmod -R a+rwX $data/assets.part"
  "$adb" shell "rm -rf $data/assets && mv $data/assets.part $data/assets"
  echo "Copied to $data/assets"
fi
