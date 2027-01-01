# The Touch duel screen

A second arrangement of the duel screen, made for phones and tablets and usable
with a mouse. The rules, the cards and the opponent are the same as on the
Classic screen; only where things are, and how your hand is drawn, differ.
Classic stays the default.

## Turning it on

Open **Settings**, page **Display**, and set **Duel screen** to **Touch**.

* During a duel: tap the **≡** button in a corner of the board (or right-click
  the board; hold on a phone) and choose **Settings...**. The screen changes at
  once, and you can switch back the same way.
* In Magic Duel's menus: the gear next to the window buttons.

The choice applies to Magic Duel and to duels in the Shandalar adventure.

## What is where

```text
+--------------+------------------------------------------------+---------+
| Opponent:    |  Phases of the turn                            |  Yours  |
| life, deck,  +------------------------------------------------+---------+
| graveyard,   |  Opponent: lands      other permanents   [their hand: 7] |
| mana         |  Opponent: creatures            planeswalkers            |
+--------------+-------------------- [spell] [attack] --------------------+
| Enlarged     |  You: creatures                 planeswalkers            |
| card         |  You: lands                    other permanents       ≡  |
+--------------+----------------------------------------------------------+
| You          |                                                          |
+--------------+  Your hand                                               |
| Prompt, Done |                                                          |
+--------------+----------------------------------------------------------+
```

`[spell]` and `[attack]` appear only while one of those windows is minimised.

### The column on the left

The opponent's life, deck, graveyard and mana are at the top and yours lower
down. Between them is the enlarged card: it shows whatever card the pointer is
over, or that you last touched.

At the bottom are the prompt and its buttons. **Space** or **Enter** presses
**Done**, and **Escape** cancels when there is a Cancel button.

### The bar across the top

It shows the phases of one player's turn, left to right: untap, upkeep, draw,
main phase, combat, second main phase, discard and cleanup. The current phase is
lit. It follows whoever is taking their turn; the last cell reads **Yours** or
**Theirs**, and tapping it shows the other player's phases instead.

* Tap a phase to make the game always stop there. A red dot marks it; tap again
  to remove it.
* Right-click a phase (hold on a phone) for **Run to this phase**, **Mark this
  phase to always stop** and help.

During combat the same place shows the steps of the attack.

### The board

Each side has two rows, with creatures nearest the middle:

| Row | From the left | From the right |
| --- | --- | --- |
| Front, by the middle | Creatures | Planeswalkers |
| Back | Lands | Other permanents |

Lands, planeswalkers and other permanents of one name stand together. When a row
gets crowded, cards of the same name stack first, and only then does everything
close up; one group never covers another. Auras hang on their card (equipment
does too with **Equipment hangs on its creature** turned on), and a land that
becomes a creature stays with the lands.

The game places the cards itself, so a card you drag aside goes back the next
time that side is rearranged. The **Card size** setting still applies, but cards
are never so large that the two rows would not fit.

### Your hand

**Hand on the Touch screen**, under the Duel screen setting, has three styles:

| Style | What you see | Room for the board |
| --- | --- | --- |
| **Half-tucked** (default) | The top of each card; the rest is below the edge. The card under the pointer or finger stands up in full. | Most |
| **Art tiles** | Art and name, like the cards in play. | Slightly less |
| **Full cards** | Every card in full. | Least |

All your cards are shown, so **Cards shown in the hand** does not apply here.
With many cards they first get a little smaller, then overlap.

Tap or click a card to play it. Press and hold to read it without playing it.
A card you can play has its name in yellow; orange means you must use it.

The opponent's hand stays in the top right corner of the board.

### Minimised attacks and spell chains

Minimising the attack or spell chain window leaves a small tab on the line
between the two sides: the spell chain's left of the centre, the attack's right
of it. Tap the tab to bring the window back.

## Limits

* The screen is designed for landscape.
* It was built and checked on a Mac. Touch gestures on a real phone or tablet,
  and an Android build, have not been checked yet (31 December 2026).

## For developers

The Touch screen is the Classic screen's own windows in other places, so the
engine hears the same clicks. Keep it that way: change where a window goes or
how it is drawn, not what it sends.

| File in `src/magic/src` | What it does for Touch |
| --- | --- |
| `duel_touch.c`, `duel_touch.h` | Layout, the hand, rows on the board, where the minimised tabs go |
| `duel_engine_main_wndproc.c` | Chooses Touch or Classic at every layout |
| `duel_engine_handclass_wndproc.c`, `duel_engine_cardclass_wndproc.c` | Hand layout and hover, whole card faces in the hand |
| `duel_engine_territory_wndproc.c` | Rearranges a side when a card arrives or leaves |
| `duel_engine_phasedisplay_wndproc.c`, `duel_engine_attackphasedisplay_wndproc.c` | The phase bars laid out sideways |
| `duel_engine_manasummary_wndproc.c` | Mana in one row |
| `duel_ui_support.c`, `duel_engine_telluserclass_wndproc.c` | The prompt and its large buttons |

The settings are in `src/shandalar/src/settings_ui.cpp` and saved in
`settings.txt` as `DuelScreen` (0 Classic, 1 Touch) and `TouchHand` (0
half-tucked, 1 full cards, 2 art tiles). A card raised above the hand's strip
needs the port's `WS_EX_SHANDALAR_UNCLIPPED` style, or its parent would clip it.

Sizes are worked out from the screen's height, written as parts of 768 pixels
(`height * 72 / 768` for the phase bar), so check a change at more than one
size. `SHANDALAR_DUEL_RESOLUTION=1432x768` sets the size,
`SHANDALAR_DEBUG_CAPTURE_DIR` saves pictures of the screen and
`SHANDALAR_DEBUG_INPUT` plays back clicks; `src/shandalar/src/sdl_main.c` reads
the last two.
