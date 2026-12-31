/* The Touch duel screen: another arrangement of the duel's windows, for phones
 * and tablets. The phases run across the top, the players and the enlarged card
 * stand in a column on the left, and your hand lies along the bottom. The
 * setting "DuelScreen" chooses it, and "TouchHand" how the hand shows. */
#ifndef MAGIC_DUEL_TOUCH_H
#define MAGIC_DUEL_TOUCH_H

#include <windows.h>

enum {
  DUEL_TOUCH_HAND_HALF = 0,  /* whole card faces, the lower part below the edge */
  DUEL_TOUCH_HAND_FULL = 1,  /* whole card faces */
  DUEL_TOUCH_HAND_TILES = 2  /* art and name, as cards in play */
};

#define DUEL_TOUCH_TIMER 0x544f /* the hand window's, while a card is raised */

/* The settings, as they are now. */
int duel_touch_wanted(void);
int duel_touch_hand_style(void);

/* What the duel screen was last laid out as. */
int duel_touch_active(void);

/* Places every window of the duel window, main; instead of the classic layouts. */
void duel_touch_layout(HWND main);
/* Before a classic layout: puts back what Touch moved. */
void duel_touch_leave(void);

/* ---- Your hand -------------------------------------------------------------- */

/* The window is your hand, on the Touch screen. */
int duel_touch_is_hand(HWND hand);
void duel_touch_hand_layout(HWND hand);
void duel_touch_hand_paint(HWND hand);
/* The opponent's hand stays in the top right corner of the board. */
void duel_touch_place_other_hand(HWND hand);
void duel_touch_hand_timer(HWND hand);
/* The pointer is over this card: a half-tucked one stands up. */
void duel_touch_hover(HWND card);
/* The card is drawn as a whole face here; *shown is the part of it in sight,
 * above the screen's edge and left of the next card. */
int duel_touch_card_face(HWND card, RECT *shown);

/* ---- Cards in play ----------------------------------------------------------- */

/* Arranges one side's cards afresh: after a card arrives or leaves. */
void duel_touch_arrange(HWND territory);

/* ---- The other windows ------------------------------------------------------- */

/* The height the phase bar takes at the top; 0 on the classic screen. */
int duel_touch_bar_height(void);
/* Where the tab of a minimised window goes, for a picture of that size: side 0
 * for the spell chain, 1 for the attack. 0 on the classic screen, which stands
 * it in the phase column. */
int duel_touch_tab_rect(int side, int picture_width, int picture_height, RECT *rect);
/* Where the prompt with Done goes; 0 on the classic screen. */
int duel_touch_prompt_rect(RECT *rect);
/* The player whose stops the phase bar shows, and its last cell, which shows
 * the other's. */
int duel_touch_phase_player(void);
void duel_touch_show_other_stops(void);

#endif
