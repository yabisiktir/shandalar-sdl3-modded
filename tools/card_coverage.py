"""Report implemented cards per paper set from Scryfall Default Cards."""
import argparse
import csv
import hashlib
from pathlib import Path
import re
import struct
import sys

from import_printings import read_cards, records
from printing_names import ALIASES, key


TABLE = Path(__file__).resolve().parents[1] / "src/magic/src/carddata.c"


def implemented_cards(database, table=TABLE):
    """Yield (CSV ID, Cards.dat name) for every playable card."""
    source = table.read_text(encoding="utf-8")
    data = database.read_bytes()
    digest = re.search(r"Cards.dat SHA256: (\w+)", source)
    if not digest or digest[1].lower() != hashlib.sha256(data).hexdigest():
        raise ValueError("Cards.dat does not match the hash in carddata.c")
    metadata = {}
    names = read_cards(database, metadata)
    count, size = struct.unpack_from("<II", data)
    offset = 8 + count * 0x98 + size
    length, = struct.unpack_from("<I", data, offset)
    coded = data[offset + 4:offset + 4 + length]
    if len(coded) != length or length > (count + 7) // 8:
        raise ValueError("Invalid Cards.dat coded bitmap")

    found = False
    for line in source.splitlines():
        if not line.startswith("  { "):
            continue
        # import_carddata_exe emits quoted names and a nested three-byte cost.
        fields = next(csv.reader([line.partition(" }, /*")[0][4:]], skipinitialspace=True))
        if len(fields) != 21:
            raise ValueError(f"Unexpected carddata.c row: {line}")
        cid, kind, handler = fields[2], int(fields[3]), fields[13]
        if cid == "-1" or not (kind & 0x7f) or handler == "NULL":
            continue
        expansion, card_type = metadata[cid]
        if expansion in (0, 0x1000) or not 0 < card_type <= 9 or card_type == 8 or fields[8] == "3 }":
            continue
        # As in campaign_card_pool.c, vanilla cards can use card_dummy.
        byte, bit = divmod(int(cid), 8)
        if handler == "card_dummy" and (byte >= length or not coded[byte] & (1 << bit)):
            continue
        found = True
        yield int(cid), names[cid]
    if not found:
        raise ValueError("No implemented cards found in carddata.c")


def implemented(database, table=TABLE):
    return {key(ALIASES.get(name, name)) for _, name in implemented_cards(database, table)}


def coverage(cards, known, printings=False, sets=()):
    groups = {}
    for card in cards:
        code = card["set"].upper()
        if sets and code not in sets:
            continue
        if "paper" not in card["games"] or card.get("oversized"):
            continue
        if card["layout"] in {"token", "double_faced_token", "emblem", "art_series",
                              "scheme", "planar", "vanguard", "dungeon", "reversible_card"}:
            continue
        name = key(card["name"])
        faces = card.get("card_faces")
        matched = name in known or bool(faces and key(faces[0]["name"]) in known)
        identity = card["collector_number"] if printings else card.get("oracle_id") or name
        entries = groups.setdefault((code, card["set_name"]), {})
        entries[identity] = matched or entries.get(identity, False)
    for (code, title), entries in sorted(groups.items()):
        done, total = sum(entries.values()), len(entries)
        yield code, title, done, total, total - done, f"{done / total:.1%}"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("database", type=Path, help="Cards.dat matching the generated engine table")
    parser.add_argument("bulk", type=Path, help="Default Cards JSON or JSONL, optionally gzipped")
    parser.add_argument("--set", action="append", type=str.upper, help="limit to a set code (repeatable)")
    parser.add_argument("--printings", action="store_true", help="count distinct collector numbers per set")
    parser.add_argument("--csv", type=Path, help="write UTF-8 CSV instead of a terminal table")
    args = parser.parse_args()
    try:
        rows = list(coverage(records(args.bulk), implemented(args.database), args.printings, args.set))
        if not rows:
            parser.error("No matching paper cards found")
        header = ("Set", "Name", "Implemented", "Printed", "Missing", "Coverage")
        if args.csv:
            with args.csv.open("w", newline="", encoding="utf-8") as stream:
                csv.writer(stream).writerows([header, *rows])
        else:
            sys.stdout.reconfigure(errors="replace")
            for code, title, *counts in [header, *rows]:
                print(f"{code:<7} {counts[0]:>11} {counts[1]:>7} {counts[2]:>7} {counts[3]:>8}  {title}")
    except (OSError, ValueError, KeyError, struct.error) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
