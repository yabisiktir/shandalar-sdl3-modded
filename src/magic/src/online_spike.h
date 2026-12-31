/* Spike for online duels (docs/online-duels-scope.md, phase 0). The host runs
 * the duel and sends the guest what the duel screen is drawn from; the guest
 * draws it without running the rules. When the engine needs a decision from
 * the guest's seat, the host sends the question, the guest answers it with the
 * game's own prompts, and the answer goes back into the engine. Built only
 * with SHANDALAR_ONLINE_SPIKE. */
#ifndef SHANDALAR_ONLINE_SPIKE_H
#define SHANDALAR_ONLINE_SPIKE_H

#include "magic/src/game_support.h"

/* At the start of a duel: opens the link if one was asked for. */
void online_spike_begin(void);
int online_spike_is_guest(void);
/* Host: before anything is shown that the guest should see. Returns once the
 * guest has joined, or the computer is to play instead. */
void online_spike_wait_for_guest(void);
/* The guest's whole duel: draws what arrives until the host ends it. */
int online_spike_run_guest(void);
/* Waits for the guest's choice. 1 to mulligan, 0 to keep, -1 with no guest,
 * leaving the decision where it was. */
int online_spike_ask_mulligan(void);
/* After the duel screen's state is refreshed: the host sends it on. */
void online_spike_publish(void);
void online_spike_end(void);
/* Host: the person here cast or used this card. The guest is shown it, as
 * the host is shown what the other side does. */
void online_spike_announce(int player, int card, int activated);

/* Host: whether a connected guest decides for this seat right now. Never while
 * the computer is only trying moves out. */
int online_spike_remote_seat(int seat);
/* Each asks the guest and waits. If the guest is lost, they return what
 * cancels or what the computer would have chosen. */
int online_spike_ask_select(const target_selection_request_t *request, target_selection_result_t *result);
int online_spike_ask_dialog(int bigcard_player, int bigcard_card, int smallcard_player, int smallcard_card,
                            const char *prompt, int fallback);
int online_spike_ask_number(const char *prompt, int maximum);
int online_spike_ask_color(const char *prompt, int color_names, int fallback, unsigned int available);
int online_spike_ask_card(const int *cards, const int *allowed, int count, const char *prompt, int allow_cancel,
                          const char *title);
int online_spike_ask_library(const int *cards, int count, const char *title, int require_selection,
                             const char *prompt);
int online_spike_ask_damage_card(const int *cards, const int *damage, int count, const char *title,
                                 int allow_cancel, const char *prompt);

#endif
