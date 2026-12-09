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

## License

Original contributions to Shandalar SDL3 are licensed under the [MIT License](LICENSE), to the extent the contributors hold rights in them. This grant does not cover the original game's assets or trademarks; their rights remain with their respective owners. Third-party code retains its own licenses.
