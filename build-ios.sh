#!/usr/bin/env bash
# Build Magic Duel for iPhone and iPad (iOS 15 and newer) into
# build-ios/MagicDuel.app, signed with your Apple ID's team; with --install
# also put it on the connected iPhone or iPad. Runs on macOS with Xcode.
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
build_dir="$repo_dir/build-ios"
team=${SHANDALAR_IOS_TEAM:-}
bundle_id=${SHANDALAR_IOS_BUNDLE_ID:-}
device=${SHANDALAR_IOS_DEVICE:-}
install=0
bundle_assets=0
simulator=0
ipa=0

usage() {
  echo "Usage: $0 [--team ID] [--bundle-assets] [--install] [--simulator | --ipa]"
  echo "Builds build-ios/MagicDuel.app, without the game data: the app asks for the"
  echo "Manalink folder when it first starts, or finds it where Files or Finder put it."
  echo "  --team ID        Apple developer team that signs the app (default: the only one"
  echo "                   signed in to Xcode, under Settings > Accounts; a free Apple ID works)"
  echo "  --bundle-assets  bring the game data along in the app (about 1 GB more)"
  echo "  --install        install the app on the connected iPhone or iPad"
  echo "  --simulator      build for the iOS Simulator instead, unsigned"
  echo "  --ipa            build build-ios/MagicDuel.ipa, unsigned, for an app that signs"
  echo "                   or runs it itself (LiveContainer, SideStore, AltStore); no team"
  echo "  SHANDALAR_ASSET_DIR      game data folder (default: ../Manalink)"
  echo "  SHANDALAR_EXTRA_ASSET_DIR  with --bundle-assets, a Shandalar installation to take"
  echo "                           what is missing there, such as the adventure's decks"
  echo "  SHANDALAR_IOS_BUNDLE_ID  the app's identifier (default: dev.shandalar.magicduel.TEAM;"
  echo "                           a free team's must be unique across all Apple IDs)"
  echo "  SHANDALAR_IOS_DEVICE     which device to install on, if several are connected"
  echo "  SHANDALAR_ONLINE_RELAY   the online duel relay the app starts with (relay/);"
  echo "                           without one, players enter it in the app"
  echo "  SHANDALAR_REPORT_REPO, SHANDALAR_REPORT_CLIENT_ID  where problem reports go,"
  echo "                           as for build-android.sh: src/android/REPORTS.md"
}
while (( $# )); do
  case $1 in
    --help) usage; exit 0 ;;
    --team) [[ $# -ge 2 ]] || { usage >&2; exit 2; }; team=$2; shift ;;
    --team=*) team=${1#--team=} ;;
    --install) install=1 ;;
    --bundle-assets) bundle_assets=1 ;;
    --simulator) simulator=1 ;;
    --ipa) ipa=1 ;;
    *) echo "Unexpected argument: $1" >&2; usage >&2; exit 2 ;;
  esac
  shift
done
if (( simulator && install )); then
  echo "--install is for a real iPhone or iPad; run the Simulator build from Xcode or simctl." >&2
  exit 2
fi
if (( ipa && (simulator || install) )); then
  echo "--ipa goes alone: the IPA is installed by LiveContainer or the like." >&2
  exit 2
fi

fail() { echo "$*" >&2; exit 1; }
[[ $(uname) == Darwin ]] || fail "iOS builds need a Mac with Xcode."
for command in cmake xcodebuild xcrun git python3 rsync; do
  command -v "$command" >/dev/null 2>&1 || fail "Missing required command: $command"
done
xcrun --sdk iphoneos --show-sdk-path >/dev/null 2>&1 \
  || fail "Xcode's iOS SDK is missing: install Xcode, then run 'sudo xcode-select -s /Applications/Xcode.app'."

if (( ! simulator && ! ipa )) && [[ -z $team ]]; then
  # Xcode lists the teams of the accounts signed in to it.
  teams=$(defaults read com.apple.dt.Xcode IDEProvisioningTeams 2>/dev/null \
    | sed -n 's/^ *teamID = \([A-Z0-9]*\);$/\1/p' | sort -u)
  case $(printf '%s' "$teams" | grep -c .) in
    1) team=$teams ;;
    0) fail "No signing team: sign in with your Apple ID in Xcode (Settings > Accounts), then run this again." ;;
    *) fail "Several teams are signed in to Xcode; choose one with --team:"$'\n'"$teams" ;;
  esac
fi
[[ -z $team || $team =~ ^[A-Z0-9]{10}$ ]] || fail "A team ID looks like ABCDE12345: $team"
[[ -n $bundle_id ]] || bundle_id="dev.shandalar.magicduel${team:+.$(tr 'A-Z' 'a-z' <<<"$team")}"
[[ $bundle_id =~ ^[A-Za-z0-9.-]+$ ]] || fail "SHANDALAR_IOS_BUNDLE_ID may hold letters, digits, dots and hyphens."

[[ ${SHANDALAR_ONLINE_RELAY:-} =~ ^(((wss|https)://)?[A-Za-z0-9.-]+/?)?$ ]] \
  || fail "SHANDALAR_ONLINE_RELAY must look like name.example.workers.dev."
[[ ${SHANDALAR_REPORT_REPO:-} =~ ^([A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+)?$ ]] \
  || fail "SHANDALAR_REPORT_REPO must look like owner/name."
[[ ${SHANDALAR_REPORT_CLIENT_ID:-} =~ ^[A-Za-z0-9._-]*$ ]] \
  || fail "SHANDALAR_REPORT_CLIENT_ID must be a GitHub App's client ID."
[[ ${SHANDALAR_REPORT_TEST_SERVER:-} =~ ^(http://localhost:[0-9]+)?$ ]] \
  || fail "SHANDALAR_REPORT_TEST_SERVER must be on localhost."

# Uncommitted changes get a name of their own, as in build-android.sh.
version=$(git -C "$repo_dir" describe --tags --always 2>/dev/null || echo dev)
changes=$(cd "$repo_dir" && { git diff HEAD; git ls-files -z --others --exclude-standard -- src | xargs -0 cat; } 2>/dev/null \
  | git hash-object --stdin 2>/dev/null | cut -c1-7)
[[ -z $changes || $changes == e69de29 ]] || version+="-$changes" # the hash of nothing
build_number=$(git -C "$repo_dir" rev-list --count HEAD 2>/dev/null || echo 1)
short_version=$(sed -n 's/^v\{0,1\}\([0-9][0-9]*\(\.[0-9][0-9]*\)\{0,2\}\).*/\1/p' <<<"$version")
[[ -n $short_version ]] || short_version=1.0

assets=""
if (( bundle_assets )); then
  source_dir=${SHANDALAR_ASSET_DIR:-$repo_dir/../Manalink}
  [[ -d $source_dir ]] || fail "Assets directory is missing: $source_dir"
  asset_dirs=("$source_dir")
  if [[ -n ${SHANDALAR_EXTRA_ASSET_DIR:-} ]]; then
    [[ -d $SHANDALAR_EXTRA_ASSET_DIR ]] || fail "Assets directory is missing: $SHANDALAR_EXTRA_ASSET_DIR"
    asset_dirs+=("$SHANDALAR_EXTRA_ASSET_DIR")
  fi
  assets="$build_dir/assets"
  echo "Gathering the game data from $source_dir"
  rm -rf "$assets.part"
  python3 "$repo_dir/tools/pack_game_data.py" --stage "$assets.part" "${asset_dirs[@]}"
  rm -rf "$assets"
  mv "$assets.part" "$assets"
fi

cmake -S "$repo_dir" -B "$build_dir" -G Xcode \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DSHANDALAR_BUILD_FACEMAKER=OFF \
  -DSHANDALAR_BUILD_SHANDALAR=ON \
  -DSHANDALAR_BUILD_TESTS=OFF \
  -DSHANDALAR_BUILD_DUEL_TESTS=OFF \
  -DSHANDALAR_IOS_TEAM="$team" \
  -DSHANDALAR_IOS_BUNDLE_ID="$bundle_id" \
  -DSHANDALAR_IOS_VERSION="$version" \
  -DSHANDALAR_IOS_BUILD="$build_number" \
  -DSHANDALAR_IOS_SHORT_VERSION="$short_version" \
  -DSHANDALAR_IOS_ASSETS="$assets" \
  -DSHANDALAR_REPORT_REPO="${SHANDALAR_REPORT_REPO:-}" \
  -DSHANDALAR_REPORT_CLIENT_ID="${SHANDALAR_REPORT_CLIENT_ID:-}" \
  -DSHANDALAR_REPORT_TEST_SERVER="${SHANDALAR_REPORT_TEST_SERVER:-}" \
  -DSHANDALAR_ONLINE_SPIKE=ON \
  ${SHANDALAR_ONLINE_RELAY:+-DSHANDALAR_ONLINE_RELAY="$SHANDALAR_ONLINE_RELAY"} \
  >/dev/null

project=$(ls -d "$build_dir"/*.xcodeproj | head -1)
if (( simulator )); then
  xcodebuild -project "$project" -target magic-duel -configuration Release \
    -sdk iphonesimulator -arch arm64 CODE_SIGNING_ALLOWED=NO -quiet
  app="$build_dir/src/shandalar/Release-iphonesimulator/MagicDuel.app"
  echo "Built $app"
  echo "To run it: xcrun simctl install booted \"$app\" && xcrun simctl launch booted $bundle_id"
  exit 0
fi

if (( ipa )); then
  xcodebuild -project "$project" -target magic-duel -configuration Release \
    -sdk iphoneos CODE_SIGNING_ALLOWED=NO -quiet
  app="$build_dir/src/shandalar/Release-iphoneos/MagicDuel.app"
  rm -rf "$build_dir/ipa" "$build_dir/MagicDuel.ipa"
  mkdir -p "$build_dir/ipa/Payload"
  cp -cR "$app" "$build_dir/ipa/Payload/" 2>/dev/null || ditto "$app" "$build_dir/ipa/Payload/MagicDuel.app" # clones on APFS
  if (( bundle_assets )); then
    rm -rf "$build_dir/ipa/Payload/MagicDuel.app/assets"
    cp -cR "$assets" "$build_dir/ipa/Payload/MagicDuel.app/assets" 2>/dev/null \
      || ditto "$assets" "$build_dir/ipa/Payload/MagicDuel.app/assets"
  fi
  # Stored, not compressed, when the game data is inside: it is mostly
  # compressed already, and LiveContainer unpacks it faster.
  (cd "$build_dir/ipa" && zip -qry $( (( bundle_assets )) && echo -0) "$build_dir/MagicDuel.ipa" Payload)
  rm -rf "$build_dir/ipa"
  symbols="$build_dir/symbols/$version"
  mkdir -p "$symbols"
  cp "$app/MagicDuel" "$symbols/"
  dsym="$build_dir/src/shandalar/Release-iphoneos/MagicDuel.app.dSYM"
  [[ -d $dsym ]] && rsync -a --delete "$dsym/" "$symbols/MagicDuel.app.dSYM/"
  echo "Built $build_dir/MagicDuel.ipa ($(du -h "$build_dir/MagicDuel.ipa" | cut -f1)), version $version"
  exit 0
fi

# Xcode makes the signing certificate and the profile itself; a free team's
# profile names the devices it may run on, so register the connected one.
xcodebuild -project "$project" -target magic-duel -configuration Release \
  -sdk iphoneos -allowProvisioningUpdates -allowProvisioningDeviceRegistration -quiet
app="$build_dir/src/shandalar/Release-iphoneos/MagicDuel.app"
rm -rf "$build_dir/MagicDuel.app"
ditto "$app" "$build_dir/MagicDuel.app"
echo "Built $build_dir/MagicDuel.app ($(du -sh "$app" | cut -f1)), version $version"
# Function names for problem reports, as build-android.sh keeps them.
symbols="$build_dir/symbols/$version"
mkdir -p "$symbols"
cp "$app/MagicDuel" "$symbols/"
dsym="$build_dir/src/shandalar/Release-iphoneos/MagicDuel.app.dSYM"
[[ -d $dsym ]] && rsync -a --delete "$dsym/" "$symbols/MagicDuel.app.dSYM/"
ls -1t "$build_dir/symbols" | tail -n +5 | while read -r old; do rm -rf "$build_dir/symbols/$old"; done

if (( install )); then
  if [[ -z $device ]]; then
    list=$(mktemp)
    xcrun devicectl list devices --json-output "$list" >/dev/null 2>&1 || true
    device=$(python3 - "$list" <<'EOF'
import json, sys
devices = json.load(open(sys.argv[1])).get("result", {}).get("devices", [])
found = [d["hardwareProperties"]["udid"] for d in devices
         if d.get("hardwareProperties", {}).get("reality") == "physical"
         and d.get("connectionProperties", {}).get("tunnelState") != "unavailable"]
print(found[0] if len(found) == 1 else "")
EOF
)
    rm -f "$list"
    [[ -n $device ]] || fail "Connect one iPhone or iPad (and unlock it), or name it with SHANDALAR_IOS_DEVICE."
  fi
  xcrun devicectl device install app --device "$device" "$app"
  echo "Installed. The first time: on the device, Settings > General > VPN & Device Management,"
  echo "trust your Apple ID; Developer Mode must be on too (Settings > Privacy & Security)."
fi
