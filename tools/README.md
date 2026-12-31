# Asset conversion tools

This directory contains utilities for preparing original game assets for the
SDL3 ports.

## `import_carddata.py`

Rebuilds `src/magic/src/carddata.c` and its count/effect-ID header from the
semicolon-separated `ct_all.csv` and `Manalink.csv` in a supplied directory:

```powershell
python tools/import_carddata.py "C:\Manalink\test build 12-1-2020"
```

The importer preserves internal card order, joins full names to CSV IDs and AI
values, packs the engine flags, and resolves DLL addresses through
`src/manalinkeh/ManalinkEh.asm`. Original executable addresses are mapped in
`carddata_legacy_handlers.json`. Unrecognized names or addresses stop the
import. Zero addresses are uncoded and excluded from the playable engine table;
vanilla cards use `card_dummy`.
The sixteen sentinel records remain available for runtime card copies.

`carddata_handler_overrides.json` records reviewed recoveries of existing compiled
handlers whose source CSV address is still `0x00401000` (`card_dummy`). Each
override pins the full name, CSVID, source address, handler and review reason.
The importer fails if an overridden source record changes or disappears, rather
than silently overriding a newer binding. Four cost-based handlers also restore
bit 0 of `new_field`, which enables their normal `EVENT_MODIFY_COST` dispatch.
Both generated files record the override manifest hash. Registry wiring checks
run under the duel suite's `binding` label; Oracle behavior tests remain separate.

Run importer regression checks with:

```powershell
python -m unittest discover -s tools -p test_import_carddata.py
```

`carddata_campaign_metadata.json` retains expansion eligibility and the
campaign-only extra flags from the original Shandalar table at `0x594208`,
keyed by CSV ID. Manalink's copies of these fields are unused and usually zero;
importing those zeros would leave the campaign without eligible starter lands.
The importer merges this metadata without changing card order or handlers.
Campaign cards must fit the adventure deck's 14-bit ID field; bits 14 and 15
remain the market and selection flags.

## `import_carddata_exe.py`

The active October 2022 registry is extracted from the `.cards` PE section:

```powershell
python -X utf8 tools/import_carddata_exe.py "G:\Manalink-3_0-Oct-2022_Hotfix\Magic.exe"
python -m unittest discover -s tools -p test_import_carddata_exe.py
```

`carddata_null_handlers.json` records new source handlers and recovered handlers
for mod-deck cards that had a null binding in the October 2022 executable. Entries
pin the CSV ID, full name and original internal ID. Regeneration rejects entries
whose identity or original null binding changed, and records the manifest hash in
the generated files. New functions belong in their set's `src/manalinkeh/cards/`
file; functions without historical veneers also need an entry in
`src/manalinkeh/internal_symbols.txt` for the static host's symbol namespace.
For new ordinary cycling cards, `cycling: true` also restores the missing
`cc[2]` hand-ability category (4), allowing the rules engine to discover their
cycling ability. The importer requires the original category to be zero.
`madness: true` restores category 11 for madness; it cannot be combined with
`cycling`. `modify_cost: true` restores the card's own cost-modification dispatch
bit, used for casting restrictions such as Rock Jockey's.
`force_attack: true` restores `EA_FORCE_ATTACK` event discovery for a new
handler with an attacks-if-able ability. The handler still checks its own
conditions, such as threshold; the importer rejects an already-set source flag.
`play_cost: true` similarly restores `EA_PLAY_COST` so a new handler receives
global spell-cost events, including casting prohibitions such as Llawan's.
Per-card behavior cases live in `src/magic/tests/duel/data/cases/cards/`.

The matching `Cards.dat` defaults to the executable's directory. The importer
preserves original internal IDs and zero handlers, maps recovered addresses to
static C handlers, merges campaign metadata, and inserts two host effect rows
before the sixteen dynamic slots. It writes the C table and generated header;
it never patches the input executable. The older CSV importer remains available
for reproducing the 2020 table and is not the current regeneration path.

Both importers correct the activation flags for Chromatic Sphere and the five
Odyssey Eggs. Their activated effects draw cards, so the August 2026 change to
[rule 605.1a](https://magic.wizards.com/en/news/announcements/the-hobbit-update-bulletin)
makes them nonmana abilities. They use the stack and are unavailable during mana
payment. Chromatic Star and Terrarion retain their mana-source flags because
their card draws are separate triggered abilities.

Both importers also mark Urborg, Tomb of Yawgmoth as a mana source. Its own
Swamp effect grants its mana ability, which must be available during payment
and resolve immediately. Other activation flags remain intact.

`carddata_2022_corrections.json` records the reviewed Skyclave Basilica repair:
CSVID 21990, original IID 21922, `0x42012f4a` becomes `0x02012f4a`
(`mdfc_back_etb_tapped_land`). The handler was recovered; the source table had an
extra pointer bit. It also corrects Lurching Rotbeast (CSVID 17171, IID 17265)
from `0x0200f76e` (Barkhide Mauler's cycling {2}) to `0x0200f7a0` (its existing
cycling {B} handler). Import fails if the executable hash, card identity, original
pointer, or corrected veneer differs. Generated provenance records the input
hashes and the ignored extraction audit retains the original record bytes.
Campaign card IDs still must fit the adventure deck's 14-bit ID field.


## `convert_statwin_assets.ps1`

Converts the original Statwin media into the `Statwin_SDL` layout consumed by
the SDL3 implementation and its asset test.

## `convert_wavs_to_ima_adpcm.ps1`

Recursively converts WAV assets to IMA ADPCM while preserving their paths.

## Card coverage by set

Run from the repository root with the matching Cards.dat and a local Scryfall
[Default Cards](https://scryfall.com/docs/api/bulk-data) export. The tool reads
the same JSON or JSONL (optionally gzipped) as import_printings.py, including
the printing-data/default-cards.jsonl.gz cache from build_printing_indexes.sh.

```powershell
python tools/card_coverage.py out/ci-check/assets/cards.dat out/default-cards.jsonl.gz --set LEA --set ICE
python tools/card_coverage.py out/ci-check/assets/cards.dat out/default-cards.jsonl.gz --csv out/card-coverage.csv
python -m unittest discover -s tools -p test_card_coverage.py
```

By default each paper set counts distinct Oracle IDs (falling back to names).
Use `--printings` to count collector numbers instead. A reprint counts in
every set where it appears. Digital-only cards, tokens, emblems, art cards,
oversized cards and supplemental layouts such as schemes and planes are excluded.

Implementation is estimated from the generated carddata.c bindings and
Cards.dat coded bitmap using the campaign's card checks without the adventure
save ID limit or campaign configuration. The database hash must match the
generated table. Matching uses full names, known aliases and front faces.
A match does not verify rules behavior, and unrecognized names count as missing.

## Preconstructed decks

`precon_decks.py` lists the preconstructed decks released before 2015, checks
each against the implemented cards in `Cards.dat`, and writes `.dck` files into
the game's `PlayDeck` folder. Deck lists come from
[magic-preconstructed-decks-data](https://github.com/taw/magic-preconstructed-decks-data),
which is downloaded separately:

```bash
curl -fL --create-dirs -o out/precon-data/decks_v2.json https://raw.githubusercontent.com/taw/magic-preconstructed-decks-data/master/decks_v2.json
```

The game folder defaults to `~/Downloads/Manalink`; set `SHANDALAR_GAME_DIR` or
pass `--game-dir` before the command.

```bash
python3 tools/precon_decks.py list --type "theme deck" --buildable
python3 tools/precon_decks.py list elves
python3 tools/precon_decks.py check "DD1 Elves"
python3 tools/precon_decks.py build "TMP Deep Freeze"
python3 tools/precon_decks.py build "DD1 Elves" --partial
python3 tools/precon_decks.py build --all --set TMP
python3 tools/precon_decks.py list --csv out/precon-data/precon_decks_pre2015.csv
```

`build` keeps any existing file that differs unless `--force` is given. The
`.dck` format has no sideboard, planar deck or scheme deck, so those are left
out, and a commander is an ordinary card in the deck. A card counting as
implemented does not verify its rules behavior.
