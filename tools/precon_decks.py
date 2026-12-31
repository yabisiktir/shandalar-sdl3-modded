"""List, check and build preconstructed decks from the game's card database.

Deck lists come from decks_v2.json of
https://github.com/taw/magic-preconstructed-decks-data.
"""
import argparse
import csv
import json
import os
from pathlib import Path
import re
import sys
import unicodedata

from card_coverage import TABLE, implemented_cards
from printing_names import ALIASES


ROOT = Path(__file__).resolve().parents[1]
DATA = ROOT / "out/precon-data/decks_v2.json"
DATA_URL = ("https://raw.githubusercontent.com/taw/magic-preconstructed-decks-data/"
            "master/decks_v2.json")
GAME = os.environ.get("SHANDALAR_GAME_DIR", "~/Downloads/Manalink")

# Sets, land packs and promo bundles rather than decks someone could play.
NOT_DECK_TYPES = {"Bundle Land Pack"}
# Extra sections the .dck format cannot express.
UNSUPPORTED = ("sideboard", "planarDeck", "schemeDeck")
# The Load Deck dialog matches the first line, ";name", against the file name,
# and reads at most 29 characters of it.
NAME_LIMIT = 29


def normalize(name):
    name = name.casefold().replace("æ", "ae").replace("’", "'")
    name = name.replace("®", "").replace("\ufffd", "")
    return "".join(c for c in unicodedata.normalize("NFKD", name)
                   if not unicodedata.combining(c))


def card_index(database, table=TABLE):
    """Map normalized names to (CSV ID, Cards.dat name), lowest ID first."""
    index = {}
    for cid, name in sorted(implemented_cards(database, table)):
        for alias in (name, ALIASES.get(name, name)):
            index.setdefault(normalize(alias), (cid, name))
    return index


def find_card(index, name):
    found = index.get(normalize(name))
    # Flip and double-faced cards are stored under their front face. A split
    # card is one physical card, so it has to match by its full name.
    return found or (index.get(normalize(name.split(" // ")[0])) if " // " in name else None)


def is_deck(deck):
    return deck.get("category") != "box" and deck["type"] not in NOT_DECK_TYPES


def load_decks(path, before):
    if not path.is_file():
        sys.exit(f"Deck data not found: {path}\nDownload it with:\n"
                 f"  curl -fL --create-dirs -o '{path}' {DATA_URL}")
    decks = json.loads(path.read_text(encoding="utf-8"))
    decks = [d for d in decks if d.get("release_date") and d["release_date"] < before]
    decks.sort(key=lambda d: (d["release_date"], d["set_code"], d["name"]))
    assign_names(decks)
    return decks


def assign_names(decks):
    """Give each deck a short, unique, file-safe name that stays the same."""
    used = set()
    for deck in decks:
        text = f"{deck['set_code'].upper()} {deck['name']}"
        text = text.replace("Æ", "Ae").replace(" // ", " - ").replace("&", "and")
        text = unicodedata.normalize("NFKD", text).encode("ascii", "ignore").decode()
        text = " ".join(re.sub(r'[<>:"/\\|?*;.]', " ", text).split())
        name, number = text[:NAME_LIMIT].rstrip(), 1
        while name.casefold() in used:
            number += 1
            suffix = f" {number}"
            name = text[:NAME_LIMIT - len(suffix)].rstrip() + suffix
        used.add(name.casefold())
        deck["id"] = name


def resolve(deck, index):
    """Return (deck lines as {CSV ID: [count, name]}, missing {name: count})."""
    cards, missing = {}, {}
    for section in ("commander", "cards"):
        for card in deck.get(section) or []:
            found = find_card(index, card["name"])
            if found:
                cards.setdefault(found[0], [0, found[1]])[0] += card["count"]
            else:
                missing[card["name"]] = missing.get(card["name"], 0) + card["count"]
    return cards, missing


def missing_sideboard(deck, index):
    return sorted({c["name"] for c in deck.get("sideboard") or []
                   if not find_card(index, c["name"])})


def sdl_only_ids(path=ROOT / "tools/carddata_null_handlers.json"):
    """Cards this repository implements that the 2022 Magic.exe has no code for."""
    return {int(cid) for cid in json.loads(path.read_text(encoding="utf-8"))["cards"]}


def render(deck, cards, missing):
    notes = [f"{deck['name']}, {deck['type']} from {deck['set_name']}."]
    if deck.get("commander"):
        notes.append("Commander: " + ", ".join(c["name"] for c in deck["commander"]) + ".")
    if missing:
        notes.append(f"INCOMPLETE, {sum(missing.values())} cards missing.")
    header = [deck["id"], deck["type"][:19], "Wizards of the Coast", "",
              "/".join(reversed(deck["release_date"].split("-"))), "1", "4th Edition",
              " ".join(notes)[:399]]
    lines = [";" + line for line in header] + [""]
    lines += [f".{cid}\t{count}\t{name}" for cid, (count, name) in cards.items()]
    return ("\r\n".join(lines) + "\r\n").encode("cp1252", errors="replace")


def matching(decks, args):
    chosen = [d for d in decks if args.all_products or is_deck(d)]
    if args.type:
        wanted = [t.casefold() for t in args.type]
        chosen = [d for d in chosen if any(t in d["type"].casefold() for t in wanted)]
    if args.set:
        codes = {s.casefold() for s in args.set}
        chosen = [d for d in chosen if d["set_code"].casefold() in codes]
    return chosen


def pick(decks, query):
    """Find one deck by ID, exact name or unambiguous part of its ID."""
    text = query.casefold()
    for match in (lambda d: d["id"].casefold() == text,
                  lambda d: d["name"].casefold() == text,
                  lambda d: text in f"{d['set_code']} {d['name']}".casefold()):
        found = [d for d in decks if match(d)]
        if len(found) == 1:
            return found[0]
        if found:
            options = "\n".join(f"  {d['id']}  ({d['type']}, {d['release_date']})"
                                for d in found[:30])
            sys.exit(f"'{query}' matches {len(found)} decks, use one of these IDs:\n{options}")
    sys.exit(f"No deck matches '{query}'. Try: list {query}")


def status(cards, missing):
    return f"missing {sum(missing.values())}" if missing else "ok"


def command_list(decks, index, args):
    rows = []
    for deck in matching(decks, args):
        if args.search and args.search.casefold() not in (
                f"{deck['id']} {deck['name']} {deck['set_name']}".casefold()):
            continue
        cards, missing = resolve(deck, index)
        if (args.buildable and missing) or (args.incomplete and not missing):
            continue
        rows.append((deck, cards, missing))

    if args.csv:
        with open(args.csv, "w", newline="", encoding="utf-8") as stream:
            out = csv.writer(stream)
            out.writerow(["id", "name", "type", "set_code", "set_name", "release_date",
                          "cards", "missing_cards", "missing", "missing_sideboard"])
            for deck, cards, missing in rows:
                total = sum(c for c, _ in cards.values()) + sum(missing.values())
                out.writerow([deck["id"], deck["name"], deck["type"], deck["set_code"],
                              deck["set_name"], deck["release_date"], total,
                              sum(missing.values()),
                              "; ".join(f"{n} x{c}" for n, c in missing.items()),
                              "; ".join(missing_sideboard(deck, index))])
        print(f"Wrote {len(rows)} decks to {args.csv}")
    else:
        for deck, cards, missing in rows:
            print(f"{deck['release_date']}  {deck['id']:<{NAME_LIMIT}}  "
                  f"{deck['type']:<32}  {status(cards, missing)}")
    complete = sum(not m for _, _, m in rows)
    print(f"{len(rows)} decks, {complete} buildable in full, {len(rows) - complete} missing cards")


def command_check(decks, index, args):
    incomplete = False
    for query in args.deck:
        deck = pick(decks, query)
        cards, missing = resolve(deck, index)
        total = sum(c for c, _ in cards.values())
        print(f"{deck['id']}: {deck['name']} ({deck['type']}, {deck['set_name']}, "
              f"{deck['release_date']})")
        print(f"  {total} of {total + sum(missing.values())} cards available")
        for name, count in missing.items():
            print(f"  missing: {count} {name}")
        side = missing_sideboard(deck, index)
        if side:
            print("  missing from sideboard: " + ", ".join(side))
        sdl_only = [name for cid, (_, name) in cards.items() if cid in sdl_only_ids()]
        if sdl_only:
            print("  only works in the SDL3 programs, not Magic.exe: " + ", ".join(sdl_only))
        left_out = [s for s in UNSUPPORTED if deck.get(s)]
        if left_out:
            print("  not written to the deck file: " + ", ".join(left_out))
        incomplete |= bool(missing)
    return int(incomplete)


def command_build(decks, index, args):
    if bool(args.deck) == args.all:
        sys.exit("Name the decks to build, or use --all (with --type/--set to narrow it).")
    if (args.type or args.set) and not args.all:
        sys.exit("--type and --set only apply with --all.")
    chosen = matching(decks, args) if args.all else [pick(decks, q) for q in args.deck]
    output = args.output or args.game_dir / "PlayDeck"
    if not args.output and not output.is_dir():
        sys.exit(f"No PlayDeck folder in {args.game_dir}; set --game-dir or --output.")
    output.mkdir(parents=True, exist_ok=True)
    existing = {p.name.casefold(): p for p in output.iterdir()}
    written = skipped = kept = 0
    for deck in chosen:
        cards, missing = resolve(deck, index)
        if (missing and not args.partial) or not cards:
            skipped += 1
            if not args.all:
                listed = ", ".join(f"{c} {n}" for n, c in missing.items())
                print(f"Skipped {deck['id']}, missing: {listed} (--partial builds without them)")
            continue
        path = existing.get(f"{deck['id']}.dck".casefold(), output / f"{deck['id']}.dck")
        content = render(deck, cards, missing)
        if path.exists() and path.read_bytes() != content and not args.force:
            kept += 1
            print(f"Kept the existing, different {path} (--force replaces it)")
            continue
        path.write_bytes(content)
        written += 1
        if not args.all:
            print(f"Wrote {path}" + (f" without {sum(missing.values())} cards" if missing else ""))
    print(f"{written} written to {output}, {skipped} skipped for missing cards, "
          f"{kept} existing files kept")
    return int(not args.all and bool(skipped or kept))


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--game-dir", type=Path, default=Path(GAME).expanduser(),
                        help="folder with Cards.dat and PlayDeck (or SHANDALAR_GAME_DIR)")
    parser.add_argument("--data", type=Path, default=DATA, help="decks_v2.json")
    parser.add_argument("--before", default="2015-01-01", help="release date limit")
    filters = argparse.ArgumentParser(add_help=False)
    filters.add_argument("--type", action="append", help="part of a deck type, repeatable")
    filters.add_argument("--set", action="append", help="set code, repeatable")
    filters.add_argument("--all-products", action="store_true",
                         help="include land packs, box sets and other non-decks")
    commands = parser.add_subparsers(dest="command", required=True)

    sub = commands.add_parser("list", parents=[filters], help="list decks and their status")
    sub.add_argument("search", nargs="?", help="part of a deck or set name")
    sub.add_argument("--buildable", action="store_true")
    sub.add_argument("--incomplete", action="store_true")
    sub.add_argument("--csv", type=Path, help="write a spreadsheet instead of printing")
    sub.set_defaults(run=command_list)

    sub = commands.add_parser("check", help="show the cards a deck is missing")
    sub.add_argument("deck", nargs="+")
    sub.set_defaults(run=command_check)

    sub = commands.add_parser("build", parents=[filters], help="write .dck files")
    sub.add_argument("deck", nargs="*")
    sub.add_argument("--all", action="store_true")
    sub.add_argument("--partial", action="store_true", help="build without missing cards")
    sub.add_argument("--force", action="store_true", help="replace different existing files")
    sub.add_argument("--output", type=Path, help="default: PlayDeck in the game folder")
    sub.set_defaults(run=command_build)

    args = parser.parse_args(argv)
    decks = load_decks(args.data, args.before)
    index = card_index(args.game_dir / "Cards.dat")
    return args.run(decks, index, args)


if __name__ == "__main__":
    sys.exit(main())
