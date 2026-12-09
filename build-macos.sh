#!/usr/bin/env bash
# Build the current checkout into Shandalar.app and Magic Duel.app for macOS
# (Apple Silicon or Intel).
set -euo pipefail

repo_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)
asset_dir=${SHANDALAR_ASSET_DIR:-$repo_dir/../Manalink}
build_dir="$repo_dir/build-macos"
bundle_assets=0

usage() {
  echo "Usage: SHANDALAR_ASSET_DIR=/path/to/assets $0 [--bundle-assets]"
  echo "Builds Shandalar.app and Magic Duel.app in the repository root."
  echo "  SHANDALAR_ASSET_DIR  game data folder (default: ../Manalink)"
  echo "  SHANDALAR_MACOS_ARCH  e.g. arm64, x86_64 or \"arm64;x86_64\" (default: this Mac)"
  echo "  --bundle-assets      copy the game data into each app instead of"
  echo "                       pointing the apps at SHANDALAR_ASSET_DIR"
}
for arg in "$@"; do
  case $arg in
    --help) usage; exit 0 ;;
    --bundle-assets) bundle_assets=1 ;;
    *) echo "Unexpected argument: $arg" >&2; usage >&2; exit 2 ;;
  esac
done

for command in cmake ninja clang python3 sips; do
  if ! command -v "$command" >/dev/null 2>&1; then
    echo "Missing required command: $command (brew install cmake ninja; xcode-select --install)" >&2
    exit 1
  fi
done
if [[ ! -d $asset_dir ]]; then
  echo "Assets directory is missing: $asset_dir" >&2
  exit 1
fi
asset_dir=$(cd -- "$asset_dir" && pwd)
# The original engine builds file paths in fixed 128-byte buffers.
if (( ${#asset_dir} > 80 )); then
  echo "Warning: asset path is ${#asset_dir} characters; paths over ~80 may crash the game." >&2
fi

cmake_args=(
  -DCMAKE_BUILD_TYPE=Release
  -DSHANDALAR_MODDED_ASSET_DIR="$asset_dir"
  -DSHANDALAR_BUILD_FACEMAKER=OFF
  -DSHANDALAR_BUILD_SHANDALAR=ON
  -DSHANDALAR_BUILD_DECK=OFF
  -DSHANDALAR_BUILD_TESTS=OFF
)
if [[ -n ${SHANDALAR_MACOS_ARCH:-} ]]; then
  cmake_args+=(-DCMAKE_OSX_ARCHITECTURES="$SHANDALAR_MACOS_ARCH")
fi
cmake -S "$repo_dir" -B "$build_dir" -G Ninja "${cmake_args[@]}"
cmake --build "$build_dir" --parallel --target shandalar_app magic-duel_app

for app_name in "Shandalar" "Magic Duel"; do
  output_app="$repo_dir/$app_name.app"
  rm -rf -- "$output_app"
  cp -R "$build_dir/src/shandalar/$app_name.app" "$output_app"
  if (( bundle_assets )); then
    # -c makes APFS copy-on-write clones, so bundling uses no extra disk space.
    mkdir -p "$output_app/Contents/Resources/assets"
    cp -cR "$asset_dir/." "$output_app/Contents/Resources/assets/" 2>/dev/null ||
      cp -R "$asset_dir/." "$output_app/Contents/Resources/assets/"
  fi
  # Unsigned local builds still need an ad-hoc signature to run on Apple Silicon.
  codesign --force --deep --sign - "$output_app" >/dev/null 2>&1 || true
  echo "Built: $output_app ($(lipo -archs "$output_app/Contents/MacOS/"*-bin))"
done
