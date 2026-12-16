#!/usr/bin/env python3
"""Name the code in a problem report: turns "libmagic-duel.so+0x2f129c" (Android)
and "MagicDuel+0x2f129c" (iOS) lines into functions and source lines.

    tools/read_report.py report.txt        (or paste the report into its input)

build-android.sh and build-ios.sh keep what this needs for the last few builds,
in build-android/symbols/VERSION/ABI and build-ios/symbols/VERSION."""
import os
import pathlib
import re
import subprocess
import sys

REPO = pathlib.Path(__file__).resolve().parent.parent


def find_tool():
    sdk = pathlib.Path(os.environ.get("ANDROID_HOME", pathlib.Path.home() / "Library/Android/sdk"))
    ndk = os.environ.get("ANDROID_NDK_HOME")
    folders = [pathlib.Path(ndk)] if ndk else sorted((sdk / "ndk").glob("*"), reverse=True)
    for folder in folders:
        for tool in folder.glob("toolchains/llvm/prebuilt/*/bin/llvm-addr2line"):
            return tool
    sys.exit("llvm-addr2line not found: set ANDROID_NDK_HOME.")


def main():
    if len(sys.argv) > 2 or sys.argv[1:] in (["-h"], ["--help"]):
        sys.exit(__doc__)
    text = pathlib.Path(sys.argv[1]).read_text(errors="replace") if len(sys.argv) == 2 else sys.stdin.read()
    version = re.search(r"^version: (\S+)", text, re.M)
    ios = re.search(r"^ios: ", text, re.M)
    abi = re.search(r"^device: .*, (arm64-v8a|armeabi-v7a|x86_64|x86)\s*$", text, re.M)
    # Both end up in a path, and the report may come from anyone.
    if not version or not (abi or ios) or not re.fullmatch(r"[A-Za-z0-9._-]+", version[1]) or version[1].startswith("."):
        sys.exit("This has no version and device in it.")
    if ios:
        symbols = REPO / "build-ios" / "symbols" / version[1]
        dwarf = symbols / "MagicDuel.app.dSYM" / "Contents" / "Resources" / "DWARF" / "MagicDuel"
        if not dwarf.is_file():
            sys.exit(f"The symbols of {version[1]} are gone; they were in {symbols}.")
    else:
        symbols = REPO / "build-android" / "symbols" / version[1] / abi[1]
        if not symbols.is_dir():
            sys.exit(f"The symbols of {version[1]} for {abi[1]} are gone; they were in {symbols}.")
        tool = find_tool()
    first = True
    for line in text.splitlines():
        frame = re.fullmatch(r"\s*(libmagic-duel\.so|libshandalar\.so|MagicDuel)\+0x([0-9a-f]+)(?: \S+)?\s*", line)
        if not frame:
            first = first or line.strip() == "stack:"
            print(line)
            continue
        # All but the first are return addresses, one instruction past the call.
        address = int(frame[2], 16) - (0 if first else 1)
        first = False
        if ios:
            # Offsets count from the Mach-O header, which is loaded at 0x100000000.
            base = 0x100000000
            result = subprocess.run(["xcrun", "atos", "-i", "-o", dwarf, "-l", hex(base), hex(base + address)],
                                    capture_output=True, text=True, check=True).stdout.split("\n")
            print("  " + ", in ".join(place for place in result if place.strip()))
            continue
        result = subprocess.run([tool, "-f", "-C", "-i", "-s", "-e", symbols / frame[1], hex(address)],
                                capture_output=True, text=True, check=True).stdout.splitlines()
        print("  " + ", in ".join(f"{name} ({place})" for name, place in zip(result[::2], result[1::2])))


if __name__ == "__main__":
    main()
