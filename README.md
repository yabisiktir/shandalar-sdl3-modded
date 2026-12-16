# Shandalar SDL3
A port of the 1997 video game [Magic: the Gathering](https://en.wikipedia.org/wiki/Magic:_The_Gathering_(1997_video_game)) by MicroProse (Version 1.3, English).  With integrated mod support and new cards integrated from the fan "Manalink 3" project.

This repository does **not** contain any game assets. An existing copy of the game is required.

Play in your browser [here](https://mods.shandalar.dev/)

Based off the original SDL3 port [here](https://github.com/rlerrr/shandalar-sdl3)

Incorporates a reconstructed source tree of the Manalink 3 project from [here](https://github.com/rlerrr/manalink3-src)

## Building
Batch files are available for building the currently tested toolchains.  They expect their respective toolchains to be installed at their default locations.

* `clang.bat` Builds a monolithic 32bit .exe using LLVM and MSVC's STL.
* `clang64.bat` Builds a monolithic x86-64 .exe using LLVM and MSVC's STL.
* `msvc64.bat` Builds a monolithic x86-64 .exe using Visual Studio 2026.
* `emscripten.bat` Builds a 32bit WebAssembly binary.  This is batteries-not-included, so a harness is needed to also serve assets properly.  Currently requires `emsdk_env.bat` to be ran in advance.
* `build-macos.sh` Builds `Shandalar.app` and `Magic Duel.app` (Apple Silicon or Intel) in the repository root.  Uses game data from `../Manalink` by default (set `SHANDALAR_ASSET_DIR`, or pass `--bundle-assets` to copy it into the apps).  Requires the Xcode command line tools, CMake 3.24+, Ninja and Python 3.
* `build-android.sh` Builds `build-android/shandalar.apk` with both games, for Android 7 or newer (arm64 by default; set `SHANDALAR_ANDROID_ABIS` for others).  That APK asks for a zip of the Manalink folder when it first starts.  `--bundle-assets` also builds `shandalar-full.apk`, which brings the game data from `../Manalink` (or `SHANDALAR_ASSET_DIR`) and unpacks it at the first start.  Magic Duel needs only Manalink's files; for Shandalar set `SHANDALAR_EXTRA_ASSET_DIR` to a Shandalar installation, whose `decks`, `Faces` and others are added.  `--install` puts the APK on the connected device or emulator, and `--push-data` copies the game data there instead of bundling it.  Tap to click, hold to right-click, drag to drag, swipe to scroll, pinch to zoom and move two fingers to look around; Back is Escape.  Sliding a finger over the hand shows each card without playing it, and in Shandalar's world holding a finger down keeps walking.  Requires the Android SDK with an NDK (tested: 28.2.13676358), a JDK, CMake 3.24+, Ninja and Python 3.
* `build-ios.sh` Builds Magic Duel for iPhone and iPad (iOS 15 or newer) into `build-ios/MagicDuel.app`, signed with the Apple ID signed in to Xcode (Settings > Accounts; a free Apple ID works, but its apps stop starting after 7 days until built and installed again).  `--install` puts it on the connected iPhone or iPad; the first time, trust your Apple ID on the device under Settings > General > VPN & Device Management, with Developer Mode on.  The app looks for the Manalink folder in its own folder, where the Files app (On My iPhone > Magic Duel) or Finder (the device > Files) can copy it, or asks for the folder or a zip of it.  `--bundle-assets` brings the data along instead (about 1 GB more).  Touch works as on Android; swiping in from the left edge is Escape.  Shandalar's adventure is not in the iOS version yet.  `--simulator` builds for the iOS Simulator, unsigned.  `--ipa` builds `build-ios/MagicDuel.ipa` unsigned and needs no Apple ID, for LiveContainer (or SideStore, AltStore) to sign and run; in LiveContainer, turn on "Fix File Picker" for the app if choosing the game data's folder or zip does nothing.  Requires Xcode with its iOS SDK, CMake 3.24+ and Python 3.
* Problem reports (Android and iOS): when a game crashes or freezes, or the player chooses "Report a problem...", the app offers to file a GitHub issue in the player's name; the same problem again goes to the issue it already has.  `SHANDALAR_REPORT_REPO=owner/name SHANDALAR_REPORT_CLIENT_ID=Iv... ./build-android.sh` (or `./build-ios.sh`) sets where; see `src/android/REPORTS.md`.  Without these, players can only share the report's text.  `tools/read_report.py` finds the source lines of a report from one of the last few builds.

## License

Original contributions to Shandalar SDL3 are licensed under the [MIT License](LICENSE), to the extent the contributors hold rights in them. This grant does not cover the original game's assets or trademarks; their rights remain with their respective owners. Third-party code retains its own licenses.
