#!/usr/bin/env python3
"""Pack the game data for Android: only files the games read, and none of the
player's own (saves, player names, settings, logs).

With several folders, files in an earlier one win, so a Manalink folder can be
completed with what Shandalar's adventure needs from another installation.

  pack_game_data.py --zip OUT.zip --info OUT.properties FOLDER [FOLDER ...]
  pack_game_data.py --stage OUT_FOLDER FOLDER [FOLDER ...]
  pack_game_data.py --list FOLDER [FOLDER ...]
"""
import argparse
import hashlib
import os
import shutil
import zipfile
from pathlib import Path

# Programs, their backups, scripts and the like are left out by having no
# place here, whatever they are called.
EXTENSIONS = {
    ".avi", ".bmp", ".cat", ".csv", ".cv", ".dat", ".dck", ".hlp", ".ini", ".jat",
    ".jpeg", ".jpg", ".pcx", ".pic", ".png", ".res", ".spr", ".tr", ".ttf", ".txt",
    ".wav", ".webp",
}
# The portrait maker's parts (FaceArt/fb1 ...) and the draft's card lists.
NO_EXTENSION = ("faceart/fb", "draftsets")
# Already compressed; deflating them again only takes time.
STORED = {".avi", ".jpeg", ".jpg", ".png", ".webp"}
PICTURES = {".bmp", ".jpeg", ".jpg", ".pic", ".png", ".webp"}
PERSONAL_FOLDERS = {"savegame", "screennames"}
PERSONAL_FILES = {
    "activename.dat", "assertfile.txt", "dump.txt", "face.pic", "facemostrecent.txt",
    "registry.ini", "trace.txt",
}
# Folders of a Shandalar installation that only complete another folder.
# Installations collect many more: old versions, mods, alternative decks.
EXTRA_FOLDERS = {
    "cardart", "cardartmanalink", "csv", "dbart", "decks", "duelart", "duelsounds", "exp1art",
    "faceart", "faces", "playface", "shellart", "sound", "statwin",
}


def game_files(root, extra):
    for folder, folders, names in os.walk(root):
        relative = Path(folder).relative_to(root)
        folders[:] = sorted(
            name for name in folders
            if not name.startswith(".") and not name.lower().endswith(".app")
            and name.lower() not in PERSONAL_FOLDERS
            and not (extra and folder == str(root) and name.lower() not in EXTRA_FOLDERS))
        for name in sorted(names):
            path = Path(folder) / name
            known = (path.suffix.lower() in EXTENSIONS if path.suffix else
                     (relative / name).as_posix().lower().startswith(NO_EXTENSION))
            # The Scryfall index, without which no card art is downloaded.
            known = known or name.lower() == "printings.bin"
            if (name.startswith(".") or not known
                    or name.lower() in PERSONAL_FILES or path.is_symlink()):
                continue
            yield (relative / name).as_posix(), path


def picture_name(name):
    stem, extension = os.path.splitext(name.lower())
    return stem if extension in PICTURES else None


def collect(roots):
    files = {}
    pictures = set()  # of the folders before; the games try several formats
    folders = {}  # one spelling per folder: Android's storage may tell case apart
    for index, root in enumerate(roots):
        pictures.update(filter(None, map(picture_name, files)))
        for name, path in game_files(root, index > 0):
            if name.lower() in files or picture_name(name) in pictures:
                continue
            parts = name.split("/")
            for depth in range(1, len(parts)):
                key = "/".join(parts[:depth]).lower()
                parts[depth - 1] = folders.setdefault(key, parts[depth - 1])
            files[name.lower()] = ("/".join(parts), path)
    if "cards.dat" not in files:
        raise SystemExit(f"No Cards.dat in {', '.join(map(str, roots))}")
    return [files[key] for key in sorted(files)]


def fingerprint(files):
    digest = hashlib.sha256()
    for name, path in files:
        status = path.stat()
        digest.update(f"{name}\0{status.st_size}\0{status.st_mtime_ns}\n".encode())
    return digest.hexdigest()[:16]


def write_zip(files, output, info):
    identity = fingerprint(files)
    size = sum(path.stat().st_size for _, path in files)
    text = f"id={identity}\nfiles={len(files)}\nbytes={size}\n"
    if output.is_file() and info.is_file() and info.read_text() == text:
        print(f"{output} is up to date")
        return
    info.unlink(missing_ok=True)
    partial = output.with_name(output.name + ".part")
    with zipfile.ZipFile(partial, "w") as archive:
        for name, path in files:
            stored = path.suffix.lower() in STORED
            entry = zipfile.ZipInfo(name)  # a fixed date: the contents decide the bytes
            entry.compress_type = zipfile.ZIP_STORED if stored else zipfile.ZIP_DEFLATED
            entry.external_attr = 0o644 << 16
            archive.writestr(entry, path.read_bytes())
    partial.replace(output)
    info.write_text(text)
    print(f"Packed {len(files)} files, {size >> 20} MB, into {output} ({output.stat().st_size >> 20} MB)")


def stage(files, output):
    """Hard links where possible, so that this takes no space."""
    if output.exists():
        shutil.rmtree(output)
    for name, path in files:
        target = output / name
        target.parent.mkdir(parents=True, exist_ok=True)
        try:
            os.link(path, target)
        except OSError:  # another disk
            shutil.copyfile(path, target)
    print(f"Staged {len(files)} files")


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("folders", nargs="+", type=Path)
    what = parser.add_mutually_exclusive_group(required=True)
    what.add_argument("--zip", type=Path)
    what.add_argument("--stage", type=Path)
    what.add_argument("--list", action="store_true")
    parser.add_argument("--info", type=Path)
    args = parser.parse_args()
    if args.zip and not args.info:
        parser.error("--zip needs --info")
    for folder in args.folders:
        if not folder.is_dir():
            parser.error(f"Not a folder: {folder}")
    files = collect(args.folders)
    if args.list:
        print("\n".join(name for name, _ in files))
    elif args.stage:
        stage(files, args.stage)
    else:
        write_zip(files, args.zip, args.info)


if __name__ == "__main__":
    main()
