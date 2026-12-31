#ifndef MANALINK_H
#define MANALINK_H

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#include "defs.h"
#ifndef _WIN32
#include <strings.h>
#define _stricmp strcasecmp
#define _strnicmp strncasecmp
#endif

int card_multiblocker_hook(int, int, event_t);
#define MANALINKEH_CARD_MULTIBLOCKER ((CardFunction)card_multiblocker_hook)
#define MANALINKEH_CARD_DUMMY ((CardFunction)card_dummy)

#ifdef __cplusplus
extern "C" {
#endif

#include <stdlib.h>
#include <stdio.h>

#define opp (1-player)

/* Existing targeting modes, using the original source names. */
typedef enum {
  TARGET_FLAG0 = 0,
  TARGET_FLAG_IGNORE_SHROUD = 1 << 0,
  TARGET_FLAG_FROM_AURA = 1 << 1,
  TARGET_FLAG_FROM_EQUIP = 1 << 2,
  TARGET_FLAG_FROM_ACTIVATION = 1 << 3,
  TARGET_FLAG_FROM_SPELL = 1 << 4
} target_flags_t;

void memset_suppress_size_warning(void* addr, int val, size_t sz);
void memcpy_suppress_size_warning(void* dest, const void* src, size_t sz);

/* Original October 2022 source convenience macros. */
#define GVC_NONE	0
#define DAT_RESOLVE_TRIGGER_AI(p_)						((declare_attackers_trigger_t)(RESOLVE_TRIGGER_AI(p_)))
#define DAT_RESOLVE_TRIGGER_CHECK_DECK_COUNT(p_, v_)	((declare_attackers_trigger_t)(RESOLVE_TRIGGER_CHECK_DECK_COUNT(p_, v_)))
#define NUM_SUBTYPES 26
#define QUERYING(val)	(event == EVENT_QUERY && attacking_card == (val))
#define PARAM_CHECK()		do { if(player < 0 || player > 2 || card < 0  || card > 150){return 0;} } while (0)
#define AFFECT_ME()			(affected_card == card && affected_card_controller == player)
#define DECL_INST()			card_instance_t* inst = get_card_instance(player, card)
#define DECL_PARENT()		card_instance_t* parent = get_card_instance(inst->parent_controller, inst->parent_card)
#define DECL_ATT()			card_instance_t* att = get_card_instance(inst->damage_target_player, inst->damage_target_card)
#define DECL_AFF()			card_instance_t* aff = get_card_instance(affected_card_controller, affected_card)

extern trigger_t trigger_condition;
extern xtrigger_t xtrigger_impl_value_dont_use_directly;
extern enable_xtrigger_flags_t enable_xtrigger_flags;
extern int replace_milled;	// for XTRIGGER_REPLACE_MILL and XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY
extern milled_t* cards_milled;	// for XTRIGGER_MILLED
extern int num_cards_milled;	// for XTRIGGER_MILLED
extern int gy_from_anywhere_pos, gy_from_anywhere_source;	// for XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY

extern card_txt_t* cards_txt;	// indexed by csvid
extern char* counter_names[COUNTER_end + 1];

extern target_t stack_cards[32];	// player/card pairs of the cards on the stack; stack_cards[0] is the leftmost; stack_cards[stack_size - 1] should always be the same as card_on_stack_controller/card_on_stack, so long as it's an actual card (card_on_stack/_controller never gets assigned for effect cards)
extern target_t stack_damage_targets[32];
extern stack_data_t stack_data[32];	// indexing same as stack_cards[].
extern int stack_phase[32];			// trigger that put the ability or card on the stack, if there was one; else the phase when it was put there.  Indexing same as stack_cards[].
extern int stack_size;				// number of cards on the stack

/* Packed card/player used by EVENT_GET_SELECTED_CARD; see original auras.c. */
#ifndef SHANDALAR
#define engine_selected_card g_ai_recorded_action
/* Host-owned labels loaded from UIStrings.txt / DIALOGBUTTONS. */
#define ENGINE_DONE_LABEL gs_done_008b40e0
#define ENGINE_OK_LABEL gs_ok_00924800
/* Original labels resolve to their MOK-annotated source owners. */
extern char gs_cardtitle_draw_a_card_008b4330[];
#define str_Cancel gs_localized_cancel
#define str_Done ENGINE_DONE_LABEL
#define str_Draw_a_card gs_cardtitle_draw_a_card_008b4330
#define str_OK ENGINE_OK_LABEL
#endif

/* Global variables */
/* October 2022 events.c globals; event-dispatch integration remains downstream. */
extern int raw_characteristic_pt;
extern int raw_base_pt;
extern char ability_tooltip_names_exe[17][50];
extern int active_cards_count[2];
extern int active_player;
extern int affected_card;

/* A rating of how much the AI wants to keep a creature untapped and blocking.  Modify it during EVENT_ATTACK_RATING and EVENT_BLOCK_RATING.  The highest values
 * set in the exe is for Time Elemental, which gets +120 in EVENT_ATTACK_RATING (so the AI keeps it untapped and not attacking) and -120 in EVENT_DEFENSE_RATING
 * (so the AI doesn't want to block with it); Ali From Cairo, which gets +24 in EVENT_ATTACK_RATING and -128 in EVENT_DEFENSE_RATING; and Backfire, which adds
 * 24*power in EVENT_ATTACK_RATING for the creature it enchants.  Royal Assassin is +48/-48.  The most combat-oriented creature whose ratings are manipulated by
 * this is Ball Lightning, at -60 in EVENT_ATTACK_RATING and +60 in EVENT_DEFENSE_RATING. */
extern int ai_defensive_modifier;

extern int ai_modifier;
extern int ante;
extern int ante_cards[2][16];
extern int artifact_count[2];
extern int damage_card;
extern int affected_card_controller;
extern int forbid_attack;
extern int debug_mode;
extern int gauntlet_round;
extern int attacking_card;
extern int attacking_card_controller;
extern int game_number;
extern int cancel;	// alias of spell_fizzled
extern int cant_be_responded_to;	// If nonzero, then the top card or effect on the stack will resolve immediately and can't be responded to.  Should not be used on mana sources; if set while paying for mana, it'll make a non-spell effect being paid for unrespondable to, too.  See also tapped_for_mana_color.
extern card_data_t cards_data[];
extern card_data_t* cards_at_7c7000[];
extern int card_on_stack_controller;
extern int card_on_stack;
extern uint16_t cards_drawn_this_turn[2];
extern card_ptr_t *cards_ptr[]; /* need better name here */
extern int creature_count[2];
extern int current_phase;
extern int current_turn;
extern int Deck[500];	// global array for interchange with deckbuilder.  Exported as "deck".
extern int *deck_ptr[];
extern int displayed_x_value;	// The amount shown in the dialog and claimed as spent when Flags:Act_Use_X is set
extern int enchantment_count[2];
extern int event_flags;	// an event_flag_t
extern int event_result;
extern game_type_t game_type;
extern int *graveyard_ptr_mutable[];	// only use directly in deck.c, and only when changing
extern int graveyard_source[2][500];
extern int next_graveyard_source_id;
extern int hand_count[2];
extern char hunting_subtypes[15000];
typedef struct
{
  int csvid;
  int numcards;
} csvid_and_numcards;
extern csvid_and_numcards initial_library[2][200];
extern int land_can_be_played;	// a land_can_be_played_t
extern int lands_played;
extern int ldoubleclicked;
extern int life[2];
extern int life_gained;	// Amount of life just gained during TRIGGER_GAIN_LIFE.
/* landsofcolor_controlled[player][color] contains the total number of all lands of the given color controlled by player.  It's possible it's meant to be the
 * total amount of mana produceable by all of player's lands, though.
 *
 * landsofcolor_controlled[player][COLOR_COLORLESS] is the total number of lands that aren't counted as a specific color, and [COLOR_ANY] keeps a count of all
 * lands.  Again, it might be intended to be colorless mana produceable and total mana produceable by lands. */
extern int landsofcolor_controlled[2][8];
/* basiclandtypes_controlled[player][color] contains the total number of lands controlled by player that are swamps/islands/forests/mountains/plains.
 * basiclandtypes_controlled[player][COLOR_COLORLESS] and [COLOR_ANY] keep a count of non-colored and total lands, respectively. */
extern int basiclandtypes_controlled[2][8];
extern int colors_of_lands_in_play[2];	// Contains a bitfield of all colors or mana at least one land that player controls can produce.  It's used only by the exe version of Fellwar Stone.
extern int raw_mana_available[2][8];	// mana declared via declare_mana_available().  Does *not* include any declared via declare_mana_available_hex(), nor any already in mana pool.
#ifdef SHANDALAR
extern int raw_mana_available_hex[2][50];	// mana declared via declare_mana_available_hex().
#else
extern int raw_mana_available_hex[2][51];	// Includes the native end marker in each player row.
#endif
extern int max_x_value;
extern int must_attack;
extern int needed_mana_colors;
extern char opponent_name[100];
extern int opponent_skill;
extern color_test_t debug_addcard_last_color;
extern type_t debug_addcard_last_type;
extern char option_PhaseStoppers[2][38];
extern player_bits_t player_bits[2];
extern PlayerCounters player_counters[2];	// never access directly - use POISON_COUNTERS(), poison(), raw_set_poison() or EXPERIENCE_COUNTERS(), add_experience(), raw_set_experience() instead
extern int pumpable_power[2];
extern int pumpable_toughness[2];
extern int reason_for_trigger_controller;
extern int *rfg_ptr[];
extern char strs_hunting_subtypenames[250][300];
extern int tapped_for_mana_color;	// Set to COLOR_COLORLESS..COLOR_ARTIFACT in the exe, or -1 for none.  In particular, it's cleared by tap_card() when called on a card with EA_MANA_SOURCE set.  Only ever compared to -1 except in Mana Flare.  If >= 0, then the current effect or card on the stack will resolve immediately and can't be responded to.  Should only be set >0 if a card is actually tapping to produce mana, not just producing mana in general; use -2 for non-respondable non-tapping mana production.  See also cant_be_responded_to.
extern int tapped_for_mana[COLOR_ARTIFACT + 1];	// If more than a single mana of a single color was tapped for, set tapped_for_mana_color to 0x100 and set the amounts in this.  Not an exe variable, but works closely with tapped_for_mana_color, which is.
extern char text_lines[249][300];
extern int total_power_of_creatures_by_color[2][8];	// 0x00739D60
extern int total_toughness_of_creatures_by_color[2][8];	// 0x0073A230
extern int trigger_cause;
extern int trigger_cause_controller;
extern int turn_count;
extern int types_of_cards_in_graveyard[2];
extern int types_of_cards_on_bf[2];
extern int spell_fizzled;	// alias of cancel
extern int suppress_draw;
extern int x_value;
extern int time_walk_flag;
extern int trace_mode;
extern uint8_t types_that_dont_untap;
extern int unknown62BCEC;
extern int mana_paid[7];	// Mana paid in the last successful call to charge_mana().
extern int mana_pool[2][8];
extern int available_slots;
extern char card_coded[30000/8];
extern int creatures_dead_this_turn;
extern int activation_card;
extern int ai_is_speculating;
extern int iid_draw_a_card;

extern uint8_t mana_doesnt_drain_from_pool[2][7];	// Should not be set directly, except to add bits MANADRAIN_DOESNT_DRAIN or MANADRAIN_BECOMES_COLORLESS during EVENT_MANA_POOL_DRAINING.
extern int16_t number_of_attackers_declared;	// valid only after an EVENT_DECLARE_ATTACKERS
extern int dword_4EF1B8;			// Used by "Time Walk" effects
extern char strs_words_to_hack[6][50][100]; //contains @WORDSTOHACK_BLACK etc.
extern char strs_words_hacked[6][50][100]; // As above, from @WORDSHACKED_BLACK on
extern int num_words_to_hack;
/* contains 1 + max for the second index of both strs_words_to_hack[][][] and strs_words_hacked[][][]
 * (so valid strings are at strs_words_to_hack[COLOR_BLACK][0][...] through strs_words_to_hack[COLOR_WHITE][num_words_to_hack - 1][...],
 * with strs_words_to_hack[0][...][...] left uninitialized) */
extern char strs_words_to_sleight[6][50][100]; //contains @WORDSTOSLEIGHT_BLACK etc.
extern char strs_words_sleighted[6][50][100]; // As above, from @WORDSLEIGHTED_BLACK on
extern int num_words_to_sleight; // 1 + max for the second index of both strs_words_to_sleight[][][] and strs_words_sleighted[][][]

/***********************************************************************************************************************************************************
 *   The first of these four globals (charge_mana_addr_of_pre_mana_pool) is NULL and the other three have the addresses of their corresponding globals     *
 * except when a card is activated from within charge_mana().  The globals they're associated with (mana_pool[player], x_value, pay_mana_xbugrw, and       *
 * max_x_value) are copied into locals and then (except for mana_pool) zeroed.                                                                             *
 *    Since the activated card needs to know which colors of mana to activate for, the pay_mana_xbugrw array is consolidated into a color_test_t value and *
 * stored in needed_colors.  Unfortunately, 1) the *amount* of each color needed is lost, and we sometimes need it (e.g., for Axebane Guardian); and       *
 * 2) before the global values are restored but after needed_colors is itself zeroed, the EVENT_TAP_CARD that Mana Flare and similar cards work through is *
 * dispatched.                                                                                                                                             *
 *    So what we do is store the addresses of the four local variables that temporarily store these globals into four *other* globals sometime before we   *
 * start calling card functions, and restore the previous values there afterwards so there's no chance they'll have stale values.  The names are           *
 * deliberately chosen to be clunky so as to discourage use except in the narrow window where they're necessary.                                           *
 ***********************************************************************************************************************************************************/
extern int (*charge_mana_addr_of_pre_mana_pool)[8];		// copy of player's mana pool before activation
extern int *charge_mana_addr_of_x_value;				// copy of x_value before activation
extern int (*charge_mana_addr_of_pay_mana_xbugrw)[8];	// copy of PAY_MANA_COLORLESS...PAY_MANA_WHITE+1 before activation
extern int *charge_mana_addr_of_max_x_value;			// copy of max_x_value before activation

extern int LEGACY_EFFECT_CUSTOM;
extern int LEGACY_EFFECT_ACTIVATED;
extern int LEGACY_EFFECT_ACTIVATED_PROTECT;
extern int LEGACY_EFFECT_PUMP;
extern int LEGACY_EFFECT_GENERIC;
extern int LEGACY_EFFECT_ITH;
extern int LEGACY_EFFECT_ALADDIN;	// iid_legacy_control
extern int LEGACY_EFFECT_ASTERISK;
extern int LEGACY_EFFECT_ASWAN;
extern int LEGACY_EFFECT_DISINTEGRATE;
extern int LEGACY_EFFECT_SORCERESS_QUEEN;
extern int LEGACY_EFFECT_STONING;
extern int LEGACY_EFFECT_TIME_WALK;

extern char COST_COLORLESS;
extern char COST_BLACK;
extern char COST_BLUE;
extern char COST_GREEN;
extern char COST_RED;
extern char COST_WHITE;
extern char MANA_COLORLESS;
extern char MANA_BLACK;
extern char MANA_BLUE;
extern char MANA_GREEN;
extern char MANA_RED;
extern char MANA_WHITE;
extern char MANA_ARTIFACT;
extern char MANA_UNKNOWN;
extern int PAY_MANA_COLORLESS;
extern int PAY_MANA_BLACK;
extern int PAY_MANA_BLUE;
extern int PAY_MANA_GREEN;
extern int PAY_MANA_RED;
extern int PAY_MANA_WHITE;
extern int PAY_MANA_ARTIFACT;

extern char* set_legacy_effect_name_addr;

#include "shandalar_host_names.h"
static inline int xtrigger_condition(void)	// Deliberately int, so it can be compared against either a trigger_t or an xtrigger_t
{
  return trigger_condition == TRIGGER_XTRIGGER ? (int)xtrigger_impl_value_dont_use_directly : (int)trigger_condition;
}
static inline const int* get_grave(int player){return graveyard_ptr_mutable[player];}


int legacy_effect_custom(int, int, event_t);
int* shandalar_network_result(void);
unsigned char* shandalar_network_packet_type(void);
int pick_creature_to_regen(target_definition_t td);
void base_target_definition(int player, int card, target_definition_t *td, int type);	// Like default_target_definition, but doesn't set illegal_abilities.
void opponent_or_pw_target_definition(int player, int card, target_definition_t* td);	// Like default_target_definition_t, but sets TARGET_TYPE_PLANESWALKER, TARGET_ZONE_CREATURE_OR_PLAYER, and TARGET_SPECIAL_OPPONENT.
extern const char* hack_prepend_prompt;	// Set this to a string to prepend it (and a colon and space) to all targeting prompts.  Set to NULL when done.
int pick_target(target_definition_t *td, const char *prompt);	// Selects a target into (td->player, td->card)->targets[0].  Loads prompt from Text.res.  Sets spell_fizzled if cancelled.
int new_pick_target(target_definition_t *td, const char *prompt, int ret_location, int sp_fizzled);	// Selects a target into (td->player, td->card)->targets[ret_location], or into the next unused slot (counting by instance->number_of_targets) if ret_location is -1.  Loads prompt from Text.res.  Sets spell_fizzled if cancelled and sp_fizzled is nonzero.
int pick_next_target_noload(target_definition_t *td, const char *prompt);	// Selects a target into (td->player, td->card)'s next unused target slot (counting by instance->number_of_targets).  prompt is used literally, not loaded from Text.res.  Sets spell_fizzled if cancelled.
int pick_up_to_n_targets(target_definition_t* td, const char* prompt, int num);	// Selects up to num targets starting from (td->player, td->card)->targets[0].  Returns actual number chosen (also in number_of_targets).  Set allow_cancel to 3 to show both Done and Cancel buttons.  Sets spell_fizzled only if the Cancel button is clicked, not if the Done button is.
int pick_up_to_n_targets_noload(target_definition_t* td, const char* prompt, int num);	// Just like pick_up_to_n_targets(), but uses prompt literally instead of loading from Text.res.
int mark_up_to_n_targets_noload(target_definition_t* td, const char* prompt, int num, char (*marked)[151]);	// Just like pick_up_to_n_targets_noload(), but doesn't change (td->player,td->card)'s number_of_targets or targets array, instead marking targets in marked[][].  If the Cancel button is pushed, returns 0 and sets cancel to 1, but leaves previously-chosen targets set in marked.  marked should be a char array[2][151] initialized to 0.  Set num to -1 to allow any number of targets.  This should only be used for non-targetted things resolving immediately after chosen, since they won't track change of control or be seen by when-this-becomes-targeted triggers.
int pick_next_target_arbitrary(target_definition_t *td, const char *prompt, int player, int card);	// Selects a target into next (player, card)'s unused target slot (counting by instance->number_of_targets), while using (td->player, td->card) as the targeting source.  Sets spell_fizzled if cancelled.
int pick_next_target_noload_arbitrary(target_definition_t *td, const char *prompt, int player, int card);	// Selects a target into next (player, card)'s unused target slot (counting by instance->number_of_targets), while using (td->player, td->card) as the targeting source.  prompt is used literally, not loaded from Text.res.  Sets spell_fizzled if cancelled.
int select_target(int player, int card, target_definition_t *td, const char *prompt, target_t *ret_location);	// Selects a target into ret_location, or (player, card)->targets[0] if NULL.  Targeting source is player/card instead of td->player/td->card.  prompt is used literally, not loaded from Text.res.  Never sets spell_fizzled.
int pick_player_duh(int player, int card, int preferred_controller, int allow_cancel);	// If duh mode is on, pick preferred_controller if he's a valid target, or else cancel if that's allowed.  Otherwise, forwards to pick_target(td, "TARGET_PLAYER").
int target_opponent(int player, int card);	// (player/card) targets 1-player in its targets[0] and returns nonzero, else returns 0.
int opponent_is_valid_target(int player, int card);	// Returns nonzero if (player/card) can target 1-player, else 0.  The difference from target_opponent() is that it doesn't assign the target, increase number_of_targets, or set cancel.
// Should be used only when actually validating an already-chosen target, i.e. during EVENT_RESOLVE_SPELL, EVENT_RESOLVE_ACTIVATION, resolution of a trigger, etc.
// Identical to validate_target(), validate_arbitrary_target(), and valid_target() respectively, but for use when choosing a target.

/* Functions in the exe */
void add_one_mana_any_color(int, int, event_t);
int another_copy_attached(int player, int card, int iid);	// returns nonzero if a card with internal_card_id iid is attached to get_card_instance(player, card)->targets[0]
int aura_ability(int, int, event_t, int);
int aura_pump(int, int, event_t, int, int);
void real_bounce_permanent(int, int);
void cannot_block_exe(int, int, event_t);
int check_hand_for_type(int, int, type_t);
void check_legend_rule(int, int, event_t);
int check_mana_multi(int);
int choose_a_card(const char *, color_test_t, type_t);
int choose_a_color_exe(int player, const char* prompt, int use_color_names_instead_of_land, int ai_choice, int color_tests);
int choose_a_number(int, const char *, int );
int coin_flip(int player, const char* dialog_title, int show_dialog_if_animation_is_off);	// Last parameter should always be 1 except during game startup
int cop2(int, int, int, int);

int damage_creature(int target_player, int target_card, int amount, int source_player, int source_card);
int damage_target0(int player, int card, int dmg);	// Convenient frontend to damage_creature().  Deals dmg damage to targets[0].player/card.  Promotes to parent if an activation card.  Does not validate.
int damage_creature_or_player(int source_player, int source_card, event_t event, int amount);	// Mostly a wrapper around damage_creature().  Also validates.  Damage is always dealt by activating_player/activating_card; the player/card given are used only in validation.  This usually isn't what you want - damage_target0 is better.  Avoid.
int damage_player(int target_player, int amount, int source_player, int source_card);	// Identical to damage_creature(target_player, -1, amount, source_player, source_card)

int declare_mana_available(int player, color_t color, int amount);
void declare_mana_available_hex(int player, color_test_t colors, int amount);
void discard_exe(int player, int random, int there_isnt_actually_a_third_argument);	// Third argument used to be "this discard can be replaced by Library of Leng", which only replaces effects, not costs or end-of-turn discard (and used to be "if a card forces you to discard", so it gets the wrong value for Mind Bomb and Cursed Rack).  It gets ignored now instead of being forwarded to discard_card_exe().
void discard(int player, int flags, int player_who_controls_effect);	// flags is a discard_flags_t
void discard_card(int player, int card);
void discard_card_exe(int player, int card);
void new_discard_card(int player, int card, int player_who_controls_effect, int flags);
void multidiscard(int player, int quantity, int random);
void new_multidiscard(int player, int quantity, int flags, int player_who_controls_effect);
void new_discard_all(int player, int player_who_controls_effect);
int dispatch_event(int player, int card, event_t event);
int do_action_with_type_in_hand(int, int, type_t, int);
int do_dialog(int who_chooses, int bigcard_player, int bigcard_card, int smallcard_player, int smallcard_card, const char* options, int ai_choice);
int draw_a_card(int player);
int draw_cards_exe(int,int);
int enchant_world(int, int, event_t);
void end_the_game(int);
int fear_exe(int, int, event_t);
void fear(int player, int card, event_t event);
int flash(int, int, event_t);
void real_gain_life(int, int);
int get_abilities(int player, int card, event_t event, int new_attacking_card);
int get_card_image_number(int csvid, int player, int card);
int get_internal_card_id_from_csv_id(int);
int get_random_creature_type(int);
int has_mana(int, color_t, int);

int internal_rand(int upperbound);	// Returns a pseudorandom number between 0 and upperbound-1 inclusive.
int remember_ai_value(int player, int value);	// What this seems to do is, during speculation, store value for later retrieval and returns it; and during actual execution, retrieve the value that was stored during the best path.  Not well understood.
int recorded_rand(int player, int upperbound);	// Like internal_rand(), but if player is the AI, stores and retrieves the choice per remember_ai_value()
int islandhome(int, int, event_t);
int is_tapped(int, int);
void kill_card(int, int, kill_t);
void kill_card_exe(int player, int card, kill_t kill_mode);


int obliterate_top_card_of_stack(void);
void put_card_or_activation_onto_stack(int player, int card, event_t event, int unknown1, int unknown2);	// unknown1 is almost always 0, occasionally player.  unknown2 always 0.  A reference to the card is put onto the stack for EVENT_RESOLVE_SPELL/EVENT_RESOLVE_TRIGGER, otherwise an activation card is created and put there instead.
int pro_black(int, int, event_t);
int produce_mana(int, int, int);
void real_lose_the_game(int);
int real_put_into_play(int, int);
int raw_put_iid_on_top_of_deck(int player, int iid);	// Put a newly-created card with internal_card_id iid on top of player's library.
int rearrange_top_3(int, int, event_t);
void redraw_libraries(void);
int regenerate(int, int, event_t, int, int);
int regenerate_green(int , int, event_t);
int regenerate_target_exe(int, int);
void remove_card_from_deck(int, int);
void remove_card_from_grave(int player, int position);
int should_ai_play(int, int);	// equivalent to in_play(); has nothing to do with ai
int show_deck(int player, const int* deck, int num_cards, const char* prompt, int suppress_done_label, const char* done_label);
int signet(int, int, event_t, int, int);
void target_player(int, int, event_t);
int type_tutor(int, int, event_t, int, int, int, int);
int urzatron_parts(int player);
void vigilance(int player, int card, event_t event);
int zombie_regen(int, int, event_t);
int card_argothian_enchantress(int , int, event_t);


int put_card_on_stack3(int, int);
void apply_challenge_puzzle_upkeep(void);
void not_dying(void);
int get_protections_from(int, int);
int oubliette_effect(int, int, int, int);
int create_a_card_type(int);
int u4585f0(int, int);
int play_sound_effect(wav_t);
int u4b6860(int, int);
void display_error_message(const char*);
int set_centerwindow_txt(const char*);
int save_or_load_data(void* data, size_t size);
extern char byte_786DD4;
int dispatch_trigger_twice_once_with_each_player_as_reason(int reason_for_trig, trigger_t trig, const char *prompt, int a4);
extern char str_Draw_a_card[64];
int dispatch_event_to_single_card(int player, int card, event_t event, int new_attacking_card_controller, int new_attacking_card);
void put_card_in_graveyard(int player, int card);
void call_sub_437E20_unless_ai_is_speculating(void);
extern int dword_60A4B0;
int TENTATIVE_wait_for_network_result(int a1, signed int a2);
int TENTATIVE_send_network_result(int a1, signed int a2);



/* Our own functions */
int add_card_to_hand(int, int);
int add_card_to_hand_exe(int player, int iid);
static inline int affect_me(int player, int card)	{ return card == affected_card && player == affected_card_controller; }
int boost_creature_type(int player, int card, event_t event, subtype_t subtype, int power, int toughness, int abilities, bct_t flags);
void boost_subtype(int player, int card, event_t event, subtype_t subtype, int power, int toughness, int abilities, int sp_abilities, bct_t flags);	// Doesn't work for special keywords that need to be active other than during EVENT_ABILITIES.
int call_card_fn(CardFunction address, card_instance_t* instance, int player, int card, event_t event);	// Puts instance into esi, then calls address(player, card, event).
int call_card_function_i(card_instance_t* instance, int player, int card, event_t event);	// A frontend for call_card_fn() where address should be computed from instance.
int call_card_function(int player, int card, event_t event);	// A frontend for call_card_fn() where both address and instance should be computed from {player,card}.
int count_graveyard(int);
extern HackForceEffectChangeSource hack_force_effect_change_source;	// If an effect is created with source hack_force_effect_change_source.from, change it to be hack_force_effect_change_source.to before sending it to the exe.
int get_power(int player, int card);
int get_toughness(int player, int card);
card_instance_t* get_card_instance(int player, int card);
card_instance_t* get_displayed_card_instance(int player, int card);
int has_creature_type(int, int, subtype_t);
int has_threshold(int player);
card_instance_t* in_play(int player, int card);	// Returns get_card_instance(player, card) if in play, else NULL.
int protection_from_black(int player, int card, event_t event);
int protection_from_red(int player, int card, event_t event);
int protection_from_blue(int player, int card, event_t event);
int protection_from_green(int player, int card, event_t event);
int protection_from_white(int player, int card, event_t event);
void unblockable(int player, int card, event_t event);

/* C functions */
int show_bottom_of_deck(int player, int* deck, int num_cards, const char* prompt, int count_in_deck);	// count_in_deck should be count_deck(player).  It can be less (to show cards from the middle of the deck, for some reason), but never more.
unsigned int num_bits_set(unsigned int v);
int select_card_from_graveyard(int, int, int, int);
void basic_upkeep(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);
void basic_upkeep_arbitrary(int triggering_player, int triggering_card, int player, int card, event_t event, int kill_mode, int colorless, int black, int blue, int green, int red, int white);	// As basic_upkeep(), but allows a different card to trigger.
int basic_upkeep_unpaid(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);	// As basic_upkeep(), but returns true if upkeep is unpaid instead of sacrificing.
int cumulative_upkeep(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);	// Returns 1 if upkeep is unpaid.
int cumulative_upkeep_arbitrary(int triggering_player, int triggering_card, int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);	// As cumulative_upkeep(), but allows a different card to trigger.
int cumulative_upkeep_hybrid(int player, int card, event_t event, int amt_colored, color_t first_color, color_t second_color, int amt_colorless);	// As cumulative_upkeep(), but charges hybrid mana.
int cumulative_upkeep_general(int player, int card, event_t event, int (*can_pay_fn)(int, int, int), int (*pay_fn)(int, int, int));	// As cumulative_upkeep(), but arbitrary functions instead of mana costs.  Both can_pay_fn() and pay_fn() should have signature int fn(int player, int card, int number_of_age_counters), and return nonzero if upkeep (can be/is) paid.
void convert_to_token(int, int);

int generate_reserved_token_by_id(int player, int csvid);	// Just like generate_token_by_id(), but returns the added token.  Only safe for non-cards, e.g. rules engine, deadbox, emblems, CARD_ID_SPECIAL_EFFECT.
int comes_into_play(int player, int card, event_t event);
int comes_into_play_mode(int player, int card, event_t event, resolve_trigger_t trigger_mode);

extern int counters_added;	// for XTRIGGER_1_1_COUNTERS
extern int hack_silent_counters;	// If greater than 0, don't play sound effects when adding counters - intended for non-game counters stored as counters, as on Rules Engine and Deadbox.  Be sure to reset it afterward.
void add_counters(int player, int card, int t_player, int t_card, counter_t type, int num);	// num must be > 0, or no effect
void add_counters_as_cost(int player, int card, counter_t type, int num);	// unaffected by doubling effects; num may be positive or negative
void add_counters_predoubled(int player, int card, int t_player, int t_card, counter_t type, int num);	// num must be > 0, or no effect.  Assumes caller has already called get_updated_counters_number().  This still accounts for putting counters on Melira's Keepers, but not onto effect cards.  Do not call for the latter.
counter_t choose_existing_counter_type(int who_chooses, int src_player, int src_card, int t_player, int t_card, cect_t mode, int smallcard_player, int smallcard_card);	// Returns COUNTER_invalid if cancelled, or if there are no counters.
void copy_counters(int player, int card, int t_player, int t_card, int src_player, int src_card, int raw);	// For each counter on {src_player, src_card}, add one of that type to {t_player, t_card}.  If raw is set, add the exact amount (even for Melira's Keepers or Melira, Sylvok Outcast, or if Doubling Season etc. are present).
int count_counters(int player, int card, counter_t type);	// use -1 to get total count
int count_counters_no_parent(int player, int card, counter_t type);	// Just like count_counters(), but if called for an activation_card, return the counters that were on th parent card as it was activated, not how many are on it now.
int count_counters_by_counter_and_card_type(int player, counter_t counter_type, type_t card_type);	// May use ANYBODY for player and/or -1 for counter_type to indicate any player's cards or any kind of counter.  Returns a total count.
void enters_the_battlefield_with_counters(int player, int card, event_t event, counter_t type, int number);
int get_counter_type_by_id(int id);

int has_any_counters(int player, counter_t counter_type, type_t type);	// May use ANYBODY for player and/or -1 for counter_type to indicate any player's cards or any kind of counter.  Stops looking after the first match.
void move_counters(int player, int card, int t_player, int t_card, int src_player, int src_card, counter_t counter_type, int number);	// Moves number of counter_type from {src_player, src_card} to {t_player, t_card}.  Moves all counters of all types if counter_type is -1; moves all of counter_type if number is -1.
void remove_all_counters(int player, int card, int t_player, int t_card, counter_t type);	// use -1 to remove all of all types
void remove_counters(int player, int card, int t_player, int t_card, counter_t type, int num);	// num must be > 0, or no effect
void poison(int player, int number_of_counters);
void raw_set_poison(int player, uint8_t new_number_of_counters);	// avoid
void add_experience(int player, int number_of_counters);
void raw_set_experience(int player, uint8_t new_number_of_counters);	// avoid

static inline void add_counter(int player, int card, int t_player, int t_card, counter_t type) { add_counters(player, card, t_player, t_card, type, 1); }
static inline void remove_counter(int player, int card, int t_player, int t_card, counter_t type) { remove_counters(player, card, t_player, t_card, type, 1); }
static inline void add_1_1_counter(int player, int card, int t_player, int t_card) { add_counters(player, card, t_player, t_card, COUNTER_P1_P1, 1); }
static inline void add_1_1_counters(int player, int card, int t_player, int t_card, int num) { add_counters(player, card, t_player, t_card, COUNTER_P1_P1, num); }
static inline void remove_1_1_counter(int player, int card, int t_player, int t_card) { remove_counters(player, card, t_player, t_card, COUNTER_P1_P1, 1); }
static inline void remove_1_1_counters(int player, int card, int t_player, int t_card, int num) { remove_counters(player, card, t_player, t_card, COUNTER_P1_P1, num); }
static inline void add_minus1_minus1_counters(int player, int card, int t_player, int t_card, int num) { add_counters(player, card, t_player, t_card, COUNTER_M1_M1, num); }
static inline int count_1_1_counters(int player, int card)				{ return count_counters(player, card, COUNTER_P1_P1); }
static inline int count_minus1_minus1_counters(int player, int card)	{ return count_counters(player, card, COUNTER_M1_M1); }

int can_sorcery_be_played(int player, event_t event);
void untap_card_no_event(int player, int card);	// Don't send EVENT_UNTAP_CARD events.  Use only if this card is untapping only as an implementation detail, e.g. it was tapped to prevent it from tapping to generate mana for its own activation cost, and the player cancelled during mana charging.
int pump_until_eot_merge_previous(int player, int card, int t_player, int t_card, int power, int toughness);	// If there's another pump_until_eot effect card originating from player/card attached to t_player/t_card, controlled by player, then add the power/toughness specified here to that effect and return it.  (If you've manually fiddled with the effect's other target settings, you're on your own; they're not checked for.)  Otherwise, create a new effect and return that instead.  In either case, set the effect's counter_power and counter_toughness so they can be seen by |n in the effect text - which must specifically have |n's in it or this'll be hopelessly confusing.
int pump_ability_until_eot_no_repeat(int player, int card, int t_player, int t_card, int ability, int sp_ability);	//Just like pump_ability_until_eot(), but can't pump power or toughness, and if the creature already has an effect card from {player,card} and has all the named keywords set, only gives the existing effect a new timestamp instead of making a new one.

int exalted(int, int, event_t, int, int);
int count_domain(int, int);
void shadow(int player, int card, event_t event);
int pick_card_from_deck(int);
int create_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t));
int create_legacy_activate(int playr, int card, int (*func_ptr)(int, int, event_t));
int create_targetted_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, int t_card);
int create_targetted_legacy_activate(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, int t_card);
int create_targetted_legacy_effect_no_repeat(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card);	// Just like create_targetted_legacy_effect(), but if there's an effect from the same source with the same func_ptr already affecting the card, just gives that a new timestamp instead.
int create_legacy_effect_for_opponent(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, int t_card);	// Creates a legacy effect from (player,card) under control of 1-player.
int create_legacy_effect_from_iid(int player, int iid, int (*func_ptr)(int, int, event_t), int target_player, int target_card);	// Creates a sourceless effect card, with name/text/image from iid.
int find_repeat_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card);	// If there's already an effect card attached to {target_player_id,target_card} with func_ptr created by {player,card}, give it a new timestamp and return it; else return -1.
int effect_follows_control_of_attachment(int player, int card, int event);	// If this effect is controlled by a different player than the card it's attached to, then transfer control and ownership of the effect.  Calling effect should return 0 if this returns true.
int create_my_legacy(int player, int card, int (*func_ptr)(int, int, event_t));
int resolve_graveyard_trigger(int, int, event_t);
void does_not_untap(int, int, event_t);
int does_not_untap_until_im_tapped(int player, int card, int, int);
int does_not_untap_effect(int player, int card, int t_player, int t_card, int mode, int turns);
void gains_doesnt_untap_while_has_a_counter_and_remove_a_counter_at_upkeep(int src_player, int src_card, int t_player, int t_card, counter_t counter_type);
int get_id(int player, int card);
int get_backup_id(int player, int card);	// Probably unsafe to just fall back to backup_internal_card_id in get_id(); something might rely on it being -1 for cards not in play.
int get_original_id(int player, int card);
int select_card_from_graveyard(int, int, int, int );
void echo(int, int, event_t, int, int, int, int, int, int);
void fading(int, int, event_t, int);
int count_graveyard_by_id(int, int);
int count_deck(int);
int count_graveyard(int);
int count_rfg(int);
void purge_rfg(int);
int count_graveyard_by_type(int player, int type);
int any_in_graveyard_by_type(int player, int type);	// Equivalent to count_graveyard_by_type(player, type) > 0, but stops when it finds the first qualifying card.
card_instance_t* has_activation_on_stack(int player, int card);	// Returns the first activation card currently on the stack controlled by player that was activated for {player,card}, or NULL if not found.
// These variants should be called instead of charge_mana()/charge_mana_multi() during EVENT_RESOLVE_TRIGGER, EVENT_RESOLVE_SPELL, and RESOLVE_ACTIVATION, so the prompt is correct.
int charge_mana_for_activated_ability_while_resolving(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);	// An unusual case - the card is worded to be an activated, not a triggered ability, but we're charging for it during resolution.
int eot_trigger(int, int, event_t);
int eot_trigger_mode(int player, int card, event_t event, int t_player, resolve_trigger_t trig_mode);
int attack_if_able(int, int, event_t);
void all_must_attack_if_able(int player, event_t event, int subtype);
int has_subtype(int, int, subtype_t);
int put_top_card_of_deck_to_bottom(int player);	// Moves the card on top of player's library to the bottom, and returns its internal_card_id (or -1 if library is empty).  Equivalent to put_card_in_deck_to_bottom(player, 0).
int put_card_in_deck_to_bottom(int player, int position);	// Moves the card at deck_ptr[player][position] to the bottom of his library, and returns its internal_card_id (or -1 if position is higher than the number of cards in the library).
void obliterate_top_card_of_grave(int);
int get_random_card(void);
int cycling(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);
int cycling_hybrid(int player, int card, event_t event, int amt_colored, color_t first_color, color_t second_color, int amt_colorless);
int cycling_special_cost(int player, int card, event_t event, int mode);	// Keeps the cycling abilities with odd activation costs in close proximity to normal cycling implementation.
int landcycling(int player, int card, event_t event, int colorless, int land_subtype1, int land_subtype2);
void comes_into_play_tapped(int, int, event_t);
void play_card_in_hand_for_free(int player, int card);
void play_card_in_hand_madness(int player, int card);
void opponent_plays_card_in_your_hand_for_free(int player, int card);
int play_card_in_deck_for_free(int player, int t_player, int deck_pos);
int play_card_in_grave_for_free(int player, int t_player, int g_pos);
int play_card_in_grave_for_free_and_exile_it(int player, int t_player, int g_pos);
int fake_play_card_in_zone_for_free(int player, int t_player, int iid, int special_flags);//For special cases, see Talent of the Telepath from Origins
int flashback_spell(int player, int g_pos);
int play_card_in_exile_for_free(int player, int t_player, int csvid);
int play_spell_for_free(int player, int csvid);
	// Lets a card watch for itself leaving play.
	// As leaves_play(), but allows a card ({triggering_player,triggering_card}) to watch for a different card ({t_player,t_card}) leaving play, not itself.
int choose_a_color(int player, int ai_choice);	// Force a color choice.
int choose_a_color_and_show_legacy(int player, int card, int ai_t_player, int ret_location);
int choose_a_land(int player, int ai_choice);	// Force a basic land type choice.
int choose_a_color_from(int player, int ai_choice, color_test_t available_colors);	// Force a color choice from this bitfield of available colors.
void mill(int target_player, int amount);
void special_mill(int player, int card, int csvid, int target, int amount);
int count_deck_by_type(int player, int type);
int can_legally_play_iid(int player, int internal_card_id);	// Can a card with this iid be played (other than mana cost and timing restrictions)?
int can_legally_play_iid_now(int player, int internal_card_id, event_t event);	// Can a card with this iid be played (other than mana cost)?
int can_legally_play_csvid(int player, int csvid);	// Can a card with this csvid be played (other than mana cost and timing restrictions)?
int can_legally_play_csvid_now(int player, int csvid, event_t event);	// Can a card with this csvid be played (other than mana cost)?
int rfg_top_card_of_deck(int player);	// Exile the top card of player's library.
int generic_wish(int, int, event_t, int, int);

int was_card_in_hand(int, int);
int evoke(int, int, event_t, int, int, int, int, int, int);
intptr_t get_setting(int);
void read_settings(void);
void set_opponent_deck(int);
void shuffle_vanguard(int, int);
void challenge_mode_upkeep(int);
int get_challenge_round(void);
int is_unlocked(int, int, event_t, int);
void apply_challenge_vanguard(void);
void set_challenge_round(void);
void apply_challenge_onslaught(void);
int get_challenge2(void);
int get_challenge3(void);
int get_challenge4(void);
int skip_your_draw_step(int, event_t);
card_instance_t* in_hand(int player, int card);
int get_turn_count(void);
int get_specific_turn_count(int player);
event_t get_actual_event(void);
int bridge_from_below(int, int, event_t );
int get_flashback(int player, int card);
int fetchland(int player, int card, event_t event, subtype_t subtype1, subtype_t subtype2, int lifecost);
int planeswalker(int, int, event_t, int);
int attacking_planeswalker(int player, int card, event_t event);
int planeswalker_its_attacking(int player, int card);	// Returns the card number of the planeswalker that creature {player,card} is currently attacking, -1 if it's attacking a player, or -2 if it was attacking a planeswalker that's no longer on the bf or has changed control.  Precondition: {player,card} is an attacking creature.
int card_exploration(int, int, event_t );
int card_dissipate(int , int, event_t);
int basic_equipment(int, int, event_t, int);
int get_sum(int, type_t);
int get_hand_sum(int, type_t);
int gain_control(int, int, int, int);
int switch_control(int, int, int, int);
int give_control(int effect_source_player, int effect_source_card, int tar_player, int tar_card);
int give_control_until_eot(int effect_source_player, int effect_source_card, int tar_player, int tar_card);
void give_control_of_self(int player, int card);
int get_cmc_by_id(int);
void landfall(int player, int card, event_t event);
void landfall_mode(int player, int card, event_t event, resolve_trigger_t trigger_mode);
int get_momir(void);
void set_challenge_round_to_0(void);
int reveal_top_card(int player, int card, event_t event);
int get_deck_color(int player, int whose_deck);	// If player == whose_deck or player is an AI (actual AI, or AI speculating for a human player), then returns a color_t of the most common color in whose_deck's library.  If player is a human and whose_deck isn't his, then always returns COLOR_BLACK.  If player is -1, then returns a color_test_t of the two most common colors in whose_deck's library.
void obliterate_card(int player, int card);
void obliterate_card_and_recycle(int player, int card);	// Obliterates card and immediately marks its slot as suitable for recycling.  Dangerous.  Should only be used if he card has never been visible to other cards and add_card_to_hand() has not been called again after this card was created.

int indes(int player, int card, event_t event);
int upkeep_trigger(int player, int card, event_t event);
int upkeep_trigger_mode(int player, int card, event_t event, resolve_trigger_t trigger_mode);
int global_enchantment(int player, int card, event_t event);
int get_color_real_or_iid(int player_or_owner, int player_or_negone, int card_or_iid);	// A shim between get_color() and get_color_by_internal_id().

void do_cascade(int player, int card, int);
int card_eureka(int, int, event_t);
int unearth(int player, event_t event, int colorless, int black, int blue, int green, int red, int white);
void devour(int player, int card, event_t event, int number);
int paying_mana(void);
int krovikan_horror(int, int, event_t);
void scrylike_effect(int player_choosing, int player_whose_library_is_seen, int number_of_cards);
void scry(int player, int number_of_cards);	// Only for cards that actually say "Scry"
void rearrange_top_x(int t_player, int who_chooses, int number);
void rearrange_bottom_x(int t_player, int who_chooses, int number);
int reanimate_permanent_with_effect(int player, int card, int target_graveyard, int selected, reanimate_mode_t action, int (*effect_fn)(int, int, event_t));	// Just like reanimate_permanent(), but attach an effect with function effect_fn to the animated permanent before putting it into play.
int reanimate_permanent_with_counter_and_effect(int player, int card, int target_graveyard, int selected, reanimate_mode_t action, counter_t counter_type, int (*effect_fn)(int, int, event_t));	// Just like reanimate_permanent_with_effect(), but also add a counter to it before putting it into play.
int count_graveyard_by_subtype(int player, subtype_t subtype);
int any_in_graveyard_by_subtype(int player, subtype_t subtype);
void increase_trap_condition(int player, int, int);
int get_trap_condition(int player, int);
void set_trap_condition(int, int, int);
void tutor_lands(int player, tutor_t destination, int num);
void tutor_basic_land(int player, int put_in_play, int tap_it);
void tutor_basic_lands(int player, tutor_t destination, int num);
void cultivate(int player);	// Tutor two basic lands, one onto bf tapped, one into hand, then shuffle
int hybrid(int player, int card, event_t event);
void double_faced_card(int player, int card, event_t event);
void transform(int player, int card);
void turn_face_down(int player, int card);	// Beware, this only works for cards that originally had morph, cards with an ixidron_legacy attached, and cards that call can_exist_while_face_down().
int morph(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);
int casting_permanent_with_morph(int player, int card, event_t event);
int can_exist_while_face_down(int player, int card, event_t event);	// A card without morph that has a turn-self-face-down ability.
int animate_self(int player, int card, int pow, int tgh, keyword_t kws_to_add, sp_keyword_t sp_kws_to_add, color_test_t color, int permanent);	// Animates {player,card} by adding TYPE_CREATURE, with characteristic power, toughness, and keywords; continuously-added sp_keywords; and continuously-overriden color (unless color is 0).  Lasts until end of turn unless permanent is nonzero.  The animated card will have token_status & STATUS_LEGACY_TYPECHANGE set while animated by this effect.  Returns a legacy effect index, but you shouldn't do anything with it except maybe give it alternate text.
int animate_other(int src_player, int src_card, int tgt_player, int tgt_card, int pow, int tgh, keyword_t kws_to_add, sp_keyword_t sp_kws_to_add, color_test_t color, int permanent);	// As per animate_self(), but works on a different card than the effect source and doesn't set STATUS_LEGACY_TYPECHANGE.
void has_subtype_if_animated_self(int player, int card, event_t event, subtype_t subt);	// {player,card} has an additional subtype subt if it animated itself via animate_self().
void has_subtypes_if_animated_self(int player, int card, event_t event, subtype_t subt1, subtype_t subt2);	// {player,card} has two additional subtypes subt1 and subt2 if it animated itself via animate_self().
int rfg_card_in_hand(int player, int card);	// Exile an arbitrary player/card.  Works for cards on the stack, in play, or oublietted, not just in hand, despite the name.
int rfg_card_in_deck(int player, int pos);	// Exile the card at position pos in player's library.
int rfg_card_from_grave(int player, int position);	// Exile the card at position grave_id in player's graveyard.
int rfg_whole_library(int player);	// Exile player's entire library.
int rfg_whole_graveyard(int player);	// Exile player's entire graveyard.
void rfg_top_n_cards_of_deck(int player, int number);	// Exile the top number cards of player's library.
int add_card_to_rfg(int player, int iid);	// Add a card with internal_card_id iid to player's exile zone.  Does not remove it from anywhere else first.  Returns its position in rfg_ptr[player].
int add_csvid_to_rfg(int player, int csvid);	// As add_card_to_rfg(), but converts the csvid to an iid first.
int remove_card_from_rfg(int player, int csvid);	// Obliterates the highest-positioned card in player's exile zone with csvid. Returns 1 if removed, else 0.
void remove_card_from_rfg_by_position(int player, int count);	// Obliterates the card at position count in player's exile zone.
int find_iid_in_rfg(int player, int iid);	// Return the highest position in player's exile zone with internal_card_id iid, or -1 if not found.
int check_rfg(int player, int csvid);	// Returns 1 if a card with csvid is in player's exile zone.
int obliterate_top_card_of_deck(int player);	// Remove the top card of player's library, without putting it anywhere else
void obliterate_top_n_cards_of_deck(int player, int number);	// Remove the top number cards of player's library, without putting them anywhere else
static inline void obliterate_card_in_grave(int player, int position){remove_card_from_grave(player, position);}	// The primary function the exe uses to remove a card from a player's graveyard.  Does not put the card anywhere else.
int is_equipment(int player, int card );
int graveyard_from_play(int player, int card, event_t event);
int duh_mode(int player);
void cannot_be_countered(int player, int card, event_t event);
int get_discard_controller(void);

void tax_attack(int player, int card, event_t event);
int skip_your_draw_step(int player, event_t event);
void activate_astral_slide(void);
int get_attack_power(int player, int card);
int metalcraft(int player, int card);
int dealt_damage_to_player(int player, int card, int parent_player, int parent_card, int event);
//int autoselect_target(int, int , int, int ,int , int , int , int ,
//    int , int , int , int ,int ,int ,int ,int ,int ,int ,int,int ,int ,int );
int from_graveyard_to_deck(int player, int, int);
void rampage(int player, int card, event_t event, int number);
void damage_all(int, int, int, int, int, int, int, int, int, int, int, int, int, int, int, int);
type_t get_type(int player, int card);	// Deals properly with flash permanents, enchanted evening, and planeswalkers.  In particular, this will return TARGET_TYPE_PLANESWALKER instead of TYPE_ENCHANTMENT if appropriate; make sure whatever you use it for can deal with that.
type_t get_type_with_iid(int player, int card, int iid);	// Just like get_type(), but the iid is already known (and possibly may not be easily determinable from just player/card, for instance if it's left play)
void discard_all(int);
void persist(int player, int card, event_t event);
int count_graveyard_by_color(int player, int);
const char* get_sleighted_color_text(int player, int card, const char* fmt, int orig_color_t);	// fmt should have exactly one %s in it to receive the color text.  Returns a pointer to a static buffer.
const char* get_sleighted_color_text2(int player, int card, const char* fmt, int orig_color_t_1, int orig_color_t_2);	// As get_sleighted_color_text(), but fmt should have exactly two %s in it.
const char* get_hacked_land_text(int player, int card, const char* fmt, /*original subtypes*/...);	// fmt should have exactly one %s, %a, or %l in it to receive the land text for each subtype provided as a variable argument.  (%a will insert a "a " or "an " before the land text as approriate; %l will make unhacked land text all lowercase, appropriate for e.g. a landwalk ability rather than a type name.)  Returns a pointer to a static buffer.  Each variable argument can be a SUBTYPE_*, HARDCODED_SUBTYPE_*, or COLOR_*.
void ally_trigger(int player, int card, event_t event, int trigger_mode /*accepts RESOLVE_TRIGGER_DUH*/);
subtype_t from_hardcodedsubtype_to_subtype(hardcoded_subtype_t hcs);	// Only needed for engine.c:effect_asterisk(), field ASTERISK_SUBTYPE_OF_INFO_SLOT.  I'm reasonably certain that only gets called from card_swarm_of_rats() at 0x4140f0, for HARDCODED_SUBTYPE_RAT; that happens to have the same value as SUBTYPE_RAT.  But no reason to risk it.

int pick_card_from_graveyard(int player, int, const char *);
int changeling_switcher(int player, int card, event_t event);
int count_subtype_in_hand(int player, subtype_t);
int count_untapped_subtype(int, int, int);
int specific_spell_played(int player, int card, event_t event, int t_player, int trigger_mode, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5);
void obliviation(int player, int card, int targ_player, int targ_card);
void return_from_oblivion(int player, int card, event_t event);
int metamorphosis(int player, int card, type_t type_to_search_for, kill_t kill_code);
int ninjutsu(int player, int card, event_t event, int, int, int, int, int, int, int);
int has_combat_damage_been_inflicted_to_opponent(int player, int card, event_t event);
int has_combat_damage_been_inflicted_to_a_player(int player, int card, event_t event);
int count_snow_permanents(int what_player, int type, int must_be_untapped);
int is_subtype_in_hand(int player, int);
int living_weapon(int player, int card, event_t event, int);
int shapeshift_target(int src_player, int src_card, int t_player, int t_card, int turn_into_player, int turn_into_card, int mode);	// Shapeshifts a single permanent.  mode is a shapeshift_t.
void shapeshift_all(int src_player, int src_card, int t_player, test_definition_t* test, int turn_into_player, int turn_into_card, int mode);	// Shapeshifts all cards matching test and controlled by t_player (or ANYBODY).
int impulse_effect(int player, int, int);
void lifelink(int player, int card, event_t event);
int is_snow_permanent(int player, int card);
int count_snow_permanents(int, int, int);
int count_free_mana(int player, int);
int count_attackers(int player);
int count_attackers_non_planeswalker(int player);
int has_mana_hybrid(int player, int, int, int, int);
int charge_mana_hybrid(int player, int card, int, int, int, int);
int has_snow_mana(int player, int, int);
int charge_snow_mana(int player, int card, int, int);
int al_cantrip(int player, int card, event_t event);
int select_a_protection(int player);
int sacrifice_at_end_of_combat(int player, int card, event_t event);
int remove_at_eot(int player, int card, event_t event);
void flanking(int player, int card, event_t event);
void granted_flanking(int s_player, int s_card, int t_player, int t_card, event_t event);
int phasing(int player, int card, event_t event);

int empty(int player, int card, event_t event);	// A permanent legacy effect that does nothing.
int empty_until_eot(int player, int card, event_t event);	// A legacy effect that does nothing except get removed at end of turn.
int total_playable_lands(int player);
void check_playable_lands(int player);
int check_playable_lands_legacy(int player, int card, event_t event);
void damage_effects(int player, int card, event_t event);
int generic_painland(int player, int card, event_t event);
void controller_sacrifices_a_creature(int player, int card);
void player_sacrifices_a_creature(int s_player, int s_card, int t_player);
int vineyard_effect(int player, int card, event_t event);
int get_dead_count(int player, int type);
void reanimate_all_dead_this_turn(int player, int);
int effect_cannot_attack(int player, int card, event_t event);	// Also suitable as part of an enchantment
int effect_cannot_attack_until_eot(int player, int card, event_t event);
int effect_defender_can_attack_until_eot(int player, int card, event_t event);
int effect_lose_defender_gain_flying_until_eot(int player, int card, event_t event);
int is_enchanted(int player, int card);
int generic_spike(int player, int card, event_t event, int);
int count_nonbasic_lands(int player);
int control_nonbasic_land(int player);
int player_reveals_x_and_discard(int, int, int, int, int, int, int, int, int, int, int, int, int, int, int);
void reshuffle_all_into_deck(int player, int);
int has_phyrexian_mana(int player, int cless, int black, int blue, int green, int red, int white, int clred_artifact);
int charge_phyrexian_mana(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white, int clred_artifact);

int recycling_land(int player, int card, event_t event, int, int, int, int, int, int, int);
void make_all_untargettable(void);
void remove_untargettable_from_all(void);
int count_untapped_nonsick_subtype(int, int, int);
int check_for_untapped_nonsick_subtype(int, int, int);
void return_all_dead_this_turn_to_hand(int player, int);
int prevent_damage_sacrificing_a_creature(int player, int card, event_t event, int);
void reveal_target_player_hand(int player);
void symbiotic_creature(int player, int card, event_t event, int token_type, int amount);
void put_on_bottom_of_deck(int player, int card);
int effect_act_of_treason(int player, int card, int, int);
int select_a_subtype(int player, int card);
int get_updated_casting_cost(int player, int card, int iid, event_t event, int cless);	// exactly one of card and iid must be >= 0.  Player must always be valid.
int true_get_updated_casting_cost(int player, int card, int iid, event_t event, int cless);
int rfg_target_permanent(int player, int card);
int check_for_ability(int player, int card, int);
extern is_protected_from_mode_t protection_mode;

int is_protected_from_me(int player, int card, int, int);	// deprecated
int pick_targets_for_multidamage(int player, int card, int, int, target_definition_t *td, const char *prompt);
void multidamage(int player, int card, int, int, target_definition_t *td);
void nobody_can_attack(int player, int card, event_t event, int t_player);
void nobody_can_attack_until_eot(int player, int card, int t_player, int except_player, int except_card);	// Only except_player/except_card, and creatures not controlled by t_player, can attack this turn.  t_player can be 2 for anybody, and except_player/except_card can be -1 to not provide an exception.
void nobody_can_attack_until_your_next_turn(int player, int card, int t_player);
int target_player_skips_his_next_attack_step(int player, int card, int t_player, int this_turn_only);
int count_planeswalkers(int player, int);
int get_special_infos(int player, int card);
int is_legendary(int player, int card);
int fog_special(int player, int card, int t_player, int flags);	// flags is a fog_special_flags_t
int fog_special2(int player, int card, int t_player, fog_special_flags_t flags, int param);	// param's meaning defined by which flags are set.
// void agyrem_eot_effect(int player);
void blink_effect(int player, int card, void (*before_etb)(int player, int card));	// Exiles {t_player,t_card} and then returns it to the battlefield under its owner's control.  If before_etb is non-null, call that function with the card just before it re-enters the battlefield.
void blink_effect_controller(int player, int card, void (*before_etb)(int player, int card)); //like blink_effect but returns to the battlefield under it's controller control.
void pandemonium_effect(int player, int card);
void popup(const char* title, const char* fmt, ...);
extern char always_prompt_for_color;	// If set to nonzero, then the color for a mana sources that can tap for more than one kind of color is always prompted for.
extern color_test_t chosen_colors;	// Color or colors activately chosen to tap for.  Won't be set if the color is overridden by e.g. Contamination.  Only set for some of the functions in produce_mana.c; inspect them before inspecting this.
void produce_mana_tapped(int player, int card, color_t color, int amount);	// Produces the specified color/amount of mana (modified by Contamination if the card is a land) and taps card.  Only produces mana if card is < 0, though it'll still set tapped_for_mana_color, so you probably don't want to do this.
void produce_mana_tapped2(int player, int card, color_t color1, int amount1, color_t color2, int amount2);	// As produce_mana_tapped(), but for two colors of mana.
void produce_mana_tapped_multi(int player, int card, int colorless, int black, int blue, int green, int red, int white);	// As produce_mana_tapped, but for arbitrary amounts of colored/unrestricted-colorless mana.
int produce_mana_tapped_all_one_color(int player, int card, color_test_t available, int num_mana);	// As produce_mana_tapped(), but num_mana all of the same color (chosen from those set in available).  Cancellable.
int produce_mana_tapped_all_one_color_with_default(int player, int card, color_test_t available, int num_mana, color_test_t default_color);	// As produce_mana_tapped_all_one_color(), but if no specific color is needed and default_color is produceable, produce that.  Cancellable.
int produce_mana_all_one_color(int player, color_test_t available, int num_mana);	// As produce_mana_tapped_x_all_one_color(), but doesn't tap card, account for Contamination, or set tapped_for_mana_color.  Cancellable.
int produce_mana_tapped_any_combination_of_colors(int player, int card, color_test_t available, int num_mana, const char* prompt);	// As produce_mana_tapped(), but num_mana of any combination of the colors set in available.  If prompt is NULL, one will be constructed on-the-fly for each choose_a_color dialog, showing amount of mana left and colors chosen so far.  Cancellable.
int produce_mana_any_combination_of_colors(int player, color_test_t available, int num_mana, const char* prompt);	// As produce_mana_tapped_any_combination_of_colors(), but doesn't tap card, account for Contamination, or set tapped_for_mana_color.  Cancellable.
void produce_mana_of_any_type_tapped_for(int player, int card, int amount);	// Produces amount of mana in any combination of the types put into tapped_for_mana_color/tapped_for_mana[].  This is the back-end function of Mana Flare and similar effects.
void produce_mana_when_subtype_is_tapped(int allowed_player, event_t event, int type, int subtype, color_t color, int amount);	// Produces amount of color mana when allowed_player taps a card of type and subtype for mana.  allowed_player may be 2 to work for both players; as usual, subtype may be 0 or -1 to ignore subtype.  This is the back-end function of High Tide and similar effects.
int single_color_test_bit_to_color(color_test_t col);	// Converts from a color_test_t with exactly one bit set to a color_t.
int wild_growth_aura(int player, int card, event_t event, int subtype, color_t color, int amount);	// An enchant land that produces a specific amount of color of mana when enchanted land is tapped for mana.
int wild_growth_aura_all_one_color(int player, int card, event_t event, int subtype, color_test_t available, int num_mana);	// As wild_growth_aura(), but produces num_mana of any one color set in available.
int wild_growth_aura_any_combination_of_colors(int player, int card, event_t event, int subtype, color_test_t available, int num_mana);	// As wild_growth_aura(), but produces num_mana of any combination of colors set in available.
int mana_producing_creature(int player, int card, event_t event, int reluctance_to_fight, color_t color, int amount);	// A generic creature that taps to produce mana, all of a single constant color.  If reluctance_to_fight is nonzero, it will tend not to attack or block if its controller controls few lands of matching color.  Higher numbers are more reluctant; Llanowar Elves and Birds of Paradise use 24.
int mana_producing_creature_multi(int player, int card, event_t event, int reluctance_to_fight, int colorless, int black, int blue, int green, int red, int white);	// As mana_producing_creature(), but produces multiple colors.  reluctance_to_fight goes by total number of lands.
int mana_producing_creature_all_one_color(int player, int card, event_t event, int reluctance_to_fight, color_test_t available, int num_mana);	// As mana_producing_creature(), but produces num_mana all of a single color in available.  reluctance_to_fight goes by total number of lands.
int sac_land(int player, int card, event_t event, int base_color, int color1, int color2);
int sac_land_tapped(int player, int card, event_t event, int base_color, int color1, int color2);
int artifact_mana_all_one_color(int player, int card, event_t event, int amount, int sac);	// A generic artifact that taps to produce mana of its mana_color.  If sac is nonzero, then sacrifices itself when activated.
int permanents_you_control_can_tap_for_mana(int player, int card, event_t event, type_t type, int32_t subtype, color_t color, int amount);	// Implements "X you control have 'T: Add Y to your mana pool.'", where Y is a specific color and amount of mana.  Set subtype to -1 if just checking for a type, as usual. (Example: Sachi, Daughter of Seshiro - X is Shamans, and Y is |G|G.)
int permanents_you_control_can_tap_for_mana_all_one_color(int player, int card, event_t event, type_t type, int32_t subtype, color_test_t available, int num_mana);	// As permanents_you_control_can_tap_for_mana(), but choice of colors set in available.  (Example: Overlaid Terrain - Lands, and 2 of COLOR_TEST_ANY_COLORED.)
int tap_a_permanent_you_control_for_mana(int player, int card, event_t event, type_t type, int32_t subtype, color_t color, int amount);	// Implements "Tap an untapped X you control: Add Y to your mana pool.", where Y is a specific color and amount of mana. (Example: Seton, Krosan Protector - X is Druid and Y is |G.)  Differs from permanents_you_control_can_tap_for_mana() in that 1. this is correct, not an approximation; and 2. it can tap summoning-sick creatures.
int get_color_of_mana_produced_by_id(int id, int info_slot, int player);
int all_lands_are_basiclandtype(int player, int card, int event, int whose_lands, int land_color, int land_subtype);	// Stores last-hacked color_test in info_slot.  No avoiding it; it's needed for get_color_of_mana_produced_by_id(), which doesn't get a card ref.
int put_into_play_a_card_from_deck(int player, int, int);
void damage_enchanted_permanent_controller_at_upkeep(int player, int card, event_t event, int dmg);
int draw_some_cards_if_you_want(int player, int card, int who_draws, int howmany);
int draw_up_to_n_cards(int player, int maximum);
int vanguard_card(int player, int card, event_t event, int, int, int);
int get_new_plane(int);
void planeswalk_to(int player, int, int);
void equip_target_creature(int equipment_controller, int equipment_card, int t_player, int t_card);
void intimidate(int player, int card, event_t event);
void force_a_subtype(int player, int card, subtype_t subtype);
void add_a_subtype(int player, int card, subtype_t subtype);
int has_forced_subtype(int player, int card);
int has_added_subtype(int player, int card);

int get_added_subtype(int player, int card);
card_instance_t* is_equipping(int player, int card);
int check_for_equipment_targets(int player, int card);
int check_for_equipment_targets_custom(int player, int card, target_definition_t *td);
void play_land_sound_effect(int player, int card);
void play_land_sound_effect_force_color(int player, int card, int colors);
int m10_lands(int player, int card, event_t event, int, int);
int boost_creature_by_color(int player, int card, event_t event, int, int, int, int, bct_t flags);
void modify_pt_and_abilities(int player, int card, event_t event, int, int, int);
void nice_creature_to_sacrifice(int player, int card);

/* Recovered three-argument API, named separately from the legacy two-argument check. */
int is_humiliated(int player, int card, ability_loss_t mode);
int is_humiliated_by_instance(card_instance_t* instance, ability_loss_t mode);
int humiliate(int src_player, int src_card, int t_player, int t_card, int mode);
int is_nice_creature_to_sacrifice(int player, int card);
int pick_creature_for_sacrifice(int player, int card, int);
void protection_from_subtype(int player, int card, event_t event, subtype_t subt);
int played_for_free(int player, int card);
void phantom_effect(int player, int card, event_t event, int requires_counter);
int is_tribal(int player, int card);
int verify_legend_rule(int player, int card, int);
int true_verify_legend_rule(int player, int card, int);
int put_into_play(int player, int card);
// For simultaneous returns, announce each entry only after the whole group is in play.
int put_into_play_deferred(int player, int card);
void announce_group_entry(int player, int card);
void blink_group(int player, const target_t* targets, int n, int under_controller);
int blink_two_targets(int player, int card, target_definition_t *td, int under_controller);
void wither(int, int, event_t);
int shares_creature_subtype(int p0, int c0, int p1, int c1);	// Returns true if {p0,c0} shares at least one creature subtype with {p1,c1}.
int deathtouch_until_eot(int player, int card, event_t event);
void effect_fof(int player, int who_chooses, int number, int put_rest_where);	// 1-who_chooses separates the top number cards of player's deck into two piles.  who_chooses picks a pile to put in player's hand.  The rest are put in put_rest_where, which must currently be TUTOR_GRAVE or TUTOR_BOTTOM_OF_DECK.
int vanilla_equipment(int player, int card, event_t event, int equip_cost, int p_plus, int t_plus, int k_plus, int k_special);
int special_count_grave(int player, int, int, int, int, int, int, int, int, int, int);
void give_haste(int player, int card);
void put_top_x_on_bottom(int player, int t_player, int remaining);
void put_top_x_on_bottom_in_random_order(int player, int amount);
	// An aura that does absolutely nothing itself.


int vanilla_aura(int player, int card, event_t event, int pref_controller);	// An aura with enchant creature that does absolutely nothing itself.
int disabling_aura(int player, int card, int event);	// A frontend to vanilla_aura() with AI settings for Pacifism-like auras.
int select_one_and_mill_the_rest(int player, int, int, int);
int select_one_and_put_the_rest_on_bottom(int player, int, int);
#define RETURN_UNDER_CONTROLLER 4
int remove_until_eot(int player, int card, int t_player, int t_card);
int remove_until_eot_grouped(int player, int card, int t_player, int t_card, int *head);
int regeneration(int player, int card, event_t event, int, int, int, int, int, int);
int regeneration_mode(void);
void regeneration_target_definition(int player, int card, target_definition_t* td, int type);
int regeneration_with_sacrifice(int player, int card, event_t event, int, int, int, int, int, int, test_definition_t* test);
int equipments_attached_to_me(int player, int card, int mode);	// mode is an equipments_attached_to_me_mode_t
int reshuffle_hand_into_deck(int player, int);
int reshuffle_grave_into_deck(int player, int);
void recalculate_rules_engine_and_deadbox(void);
int get_deadbox_card(int player);
int cip_damage_creature(int player, int card, event_t event, target_definition_t *td1, const char *prompt, int amount);
int get_base_value(int player, int card);
int target_and_divide_damage(int player, int card, target_definition_t* td /* if NULL, then defaults to any target */, const char* prompt /* if NULL, defaults to "TARGET_ANY" */, int total_damage);	// Selects total_damage targets, then deals 1 damage to each for each time it was targeted.  Returns number of different targets selected.
int divide_damage(int player, int card, target_definition_t* td /*optional*/);	// Deals 1 damage to each of {player,card}'s targets for each time it was damaged.  If td is non-null, validates.  Returns number of different valid targets.
int check_playable_permanents(int player, int, int);
int generic_shade(int player, int card, event_t event, int life_to_pay, int cless, int black, int blue, int green, int red, int white, int p_pump, int t_pump, int k_pump, int sp_key_pump);	// If p_pump >= 100, adds p_pump-100 +1/+1 counters, doesn't add power, and ignores t_pump.
int generic_shade_merge_pt(int player, int card, event_t event, int life_to_pay, int cless, int black, int blue, int green, int red, int white, int p_pump, int t_pump);	// Just like generic_shade(), but can't pump abilities or merge counters, and sends its effect through pump_until_eot_merge_previous() so they combine into a single effect card.  Requires that the card's effect text uses |n substitutions.
int generic_shade_amt_can_pump(int player, int card, int pump, int life_to_pay, int cless, int black, int blue, int green, int red, int white, int limit);	// Returns the number of times {player,card} can activate for the given life and mana cost, multiplied by pump.  If limit is >= 0, it's an additional constraint on the maximum number of times it can activate (e.g., to deal with a cost involving a sacrifice).
int generic_shade_tap(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white, int power, int toughness);	// Like generic_shade, but includes T in activation cost.  Only supports modifications to power or toughness, due to the limited card pool.
int generic_husk(int player, int card, event_t event, int type, int p_pump, int t_pump, int k_pump, int sp_key_pump);	// If p_pump >= 100, adds p_pump-100 +1/+1 counters, doesn't add power, and ignores t_pump.
int color_to_color_test(int);
void check_for_burning_vengence(int player);
int altar_equipment(int player, int card, event_t event, int, int, int, int);
int check_battlefield_for_id(int player, int);
int check_battlefield_for_targettable_id(int player, int card, int, int, int);
int store_and_trigger_graveyard_from_play(int player, int card, int event, int t_player, int trigger_mode, test_definition_t* test, int triggering_player, int triggering_card);	// Only needs to be called during EVENT_GRAVEYARD_FROM_PLAY and TRIGGER_GRAVEYARD_FROM_PLAY.  (More to the point, only need to initialize test then.)
int count_graveyard_from_play(int player, int card, int event, int, int, int, int, int, int, int, int, int, int, int);
int check_for_cip_effects_removal(int player, int card);
int not_played_from_hand(int player, int card);
int indestructible_until_eot(int player, int card, event_t event);
void update_rules_engine(int);
int generic_subtype_searcher(int player, int card, event_t event, int, int, int);
int count_auras_enchanting_me(int player, int card);
int curse(int player, int card, event_t event);
int target_player_sacrifices_a_subtype(int player, int card, int, int, int);
void human_moon_phases(int player, int card, event_t event);
void werewolf_moon_phases(int player, int card, event_t event);
static inline int morbid(void){ return creatures_dead_this_turn > 0; }
void set_starting_life_total(int player, int);
int get_starting_life_total(int player);
int has_mana_to_cast_iid(int player, event_t event, int iid);	// prefer this one to has_mana_to_cast_id() if you already have an internal_card_id
int has_mana_to_cast_id(int player, event_t event, int csvid);
int is_id_in_grave(int player, int);
int is_id_in_hand(int player, int);
int charge_mana_from_id(int player_to_charge, int card_to_charge_for/*optional; set to -1 to omit*/, event_t event, int csvid);
void remove_id_from_grave(int player, int csvid, remove_id_from_grave_t mode);
void skaabs(int player, int card, event_t event, int);
int gather_body_parts(int player, int card, int body_parts, int special);
int equipment_legacy(int player, int card, event_t event);
void unattach(int, int);
int tutor_random_permanent_from_grave(int player, int card, int t_player, int tutor_type, int type, int amount, reanimate_mode_t reanimation_mode);
int trigger_gain_life(int player, int card, event_t event, int who_gains, resolve_trigger_t trigger_mode);	// Returns the amount of life gained, which will always be at least 1.  EA_LICH must be set in event_flags for the trigger to be dispatched (so a card with Flags: Lich set in ct_all.csv must have been on the battlefield this turn, or set it manually each turn during EVENT_CAN_SKIP_TURN).
int effect_frost_titan(int player, int card, int t_player, int t_card);
void protection_from_creatures(int player, int card, event_t event);
void kill_my_legacy(int player, int card);
int must_be_blocked(int player, int card, event_t event);
void set_special_infos(int player, int card, int);
int control_basic_land(int player);
int can_draw_cards_as_cost(int player, int amount);
int draw_cards(int player, int amount);
void meddling_mage_effect(int player, int card, event_t event);
int is_phyrexian(int);
int until_eot_legacy(int player, int card, event_t event);
int everybody_must_block_me(int player, int card, event_t event);
void subtype_must_block_me(int player, int card, event_t event, subtype_t subtype, const char* prompt);
void produce_mana_from_colors(int player, int card, int);
int flip_a_coin(int player, int card);
int player_flips_a_coin(int player, int card, int who_flips);	// Returns a flip_a_coin_values
int vanilla_pump(int player, int card, event_t event, target_definition_t *td, int power, int toughness, int keyword, int sp_keyword);	// Can be used with sorceries and with any target restrictions, but the AI can't fully understand the power/toughness modifications.  td only needs to be set if IS_CASTING(player, card, event).
int vanilla_instant_pump(int player, int card, event_t event, int allowed_controller, int preferred_controller, int power, int toughness, int keyword, int sp_keyword);	// A more restricted version of generic_pump(), usable only for instants and only when there are no restrictions on targeting except for whose creature it can target; but this lets us teach the AI about the power/toughness modifications.
void shuffle(int player);
void rfg_when_damage(int player, int card, event_t event);
int vanilla_creature_pumper(int player, int card, event_t event, int, int, int, int, int, int, int, int, int, int, int, target_definition_t *td);
void vanishing(int player, int card, event_t event, int);
void affinity(int player, int card, event_t event, int, int);
int end_of_combat_trigger(int player, int card, event_t event, int trigger_mode);
void set_life_total(int player, int amount);
int lifegaining_charm(int player, int card, event_t event, int, int, int, int);
int cip_lifegain(int player, int card, event_t event, int);
int check_battlefield_for_sacrifice(int player, int, int, int, int, int, int, int, int, int, int);
int pick_special_permanent_for_sacrifice(int player, int card, int, int, int, int, int, int, int, int, int, int, int);
int pick_permanent_for_sacrifice(int player, int card, int, int);
int altar_basic(int player, int card, event_t event, int, int);
int altar_basic_activation(int player, int card, int, int);
int altar_extended(int player, int card, event_t event, int, int, int, int, int, int, int, int, int, int, int);
int nims(int player, int card, event_t event);
int damage_redirection(int player, int card, event_t event);
int generic_x_spell(int player, int card, event_t event, int, int, int);
int steal_permanent_from_target_opponent_deck(int player, int card, event_t event, test_definition_t *this_test);
int modular_legacy(int player, int card, event_t event);
int time_walk_effect(int player, int card);
int get_updated_equip_cost(int player, int card, int);
int can_activate_basic_equipment(int player, int card, event_t event, int equip_cost);
int resolve_activation_basic_equipment(int player, int card);
int resolve_activation_equipment(int player, int card, target_definition_t *td);
int activate_basic_equipment(int player, int card, int equip_cost);
int miracle(int player, int card, event_t event);
int get_rules_engine_infos(int player);
int can_pay_life(int player, int amount);
int declare_attackers_trigger(int player, int card, event_t event, declare_attackers_trigger_t mode, int attacker_player, int attacker_card);	// Stores an internal count of attackers in (player,card)->targets[1].player; returns that amount.
int declare_attackers_trigger_test(int player, int card, event_t event, declare_attackers_trigger_t mode, int attacker_player, int attacker_card, test_definition_t* test);	// As declare_attackers_trigger, but attacking cards must also pass test.
int pick_target_nonbasic_land(int player, int card, int);
int can_sacrifice_this_as_cost(int player, int card);	// The simple, common case
int can_cause_sacrifice(int player, int t_player);
int new_can_sacrifice_as_cost(int player, int card, test_definition_t* test);	// Verify that "player" could sacrifice test->qty permanents matching test for paying a cost.
int max_can_sacrifice_as_cost(int player, int card, test_definition_t* test);	// Return the maximum number of permanents that player could sacrifice matching test for paying a cost.
int sacrifice_and_report_value(int player, int card, int t_player, int flags, test_definition_t *test);

	// marked_for_sacrifice should be an array char[151].  It does not need to be initialized.  It'll get set to 1 for each permanent chosen to be sacrificed.


	// only usable with basic land subtypes; use player_sacrifices_a_permanent if you just want a land
int sacrifice(int player, int card, int t_player, int cannot_cancel, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5);	// The old interface.  Deprecated.
int undying(int player, int card, event_t event);
int is_subtype_dead(int player, int, int, int);
int charge_mana_for_double_x(int player, int color);	// Charges XX of color.  Returns total mana spent, not what X is.
int charge_mana_for_multi_x(int player, int color, int num_x);	// A generalization of charge_mana_for_double_x().  num_x==2 => charge XX.  num_x==3 => charge XXX.  etc.  Returns total mana spent, not what X is.
int charge_mana_for_x_spell(int player, int card, int num_x); // Complete native XX/XXX casting payment; returns the chosen X.
int insurrection_effect(int player, int card);
int cannot_regenerate_until_eot(int player, int card, int, int);
int damage_dealt_by_me(int player, int card, event_t event, ddbm_flags_t mode);	// Overwrites instance->targets[8].player, instance->targets[16].player, and for some modes instance->targets[1].player.
void check_damage(int source_of_damage_player, int source_of_damage_card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card);
int resolve_damage_trigger(int player, int card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card);
int damage_dealt_by_me_arbitrary(int player, int card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card);	// Just like damage_dealt_by_me(), except can specify a different triggering_player and triggering_card that highlights for the trigger and which gets its targets[1,8,16].player overwritten instead of player/card.
void whenever_i_deal_damage_to_a_player_he_discards_a_card(int player, int card, int event, ddbm_flags_t mode, int discard_is_random);	// A common case.  Uses targets[1], [8], [16].player, as usual.  DDBM_MUST_DAMAGE_PLAYER and DDBM_TRACE_DAMAGED_PLAYERS are added to mode.
int attached_creature_deals_damage(int player, int card, event_t event, ddbm_flags_t mode);	// A common case of damage_dealt_by_me_arbitrary(), this triggers on damage dealt by the card (not necessarily a creature) {player,card} is attached to.
int equipped_creature_deals_damage(int player, int card, event_t event, ddbm_flags_t mode);	// A common case of damage_dealt_by_me_arbitrary(), this triggers on damage dealt by the card {player,card} is equipping.
void choose_who_attack(int player, int card);
int sengir_vampire_trigger(int player, int card, event_t event, int);
int reveal_x_and_choose_a_card_type(int player, int card, int to_reveal, int selected_type);
int target_must_block_me(int player, int card, int t_player, int t_card, int mode);
int freeze_when_damage(int player, int card, event_t event);
int subtype_deals_damage(int player, int card, event_t event, int, int, int);
// Linkers can fold identical no-op legacy handlers to one address.
// Identify the skip effect explicitly in targets[0].card as well.
#define SKIP_UNTAP_MARKER 0x554e5441
int target_player_skips_next_untap(int player, int card, int);
int bushido(int player, int card, event_t event, int);
void splice_onto_arcane(int player, int card);
void check_for_spliced_spells(int player, int card);
int arcane_with_splice(int player, int card, int event, int (*fn)(int,int,event_t), int x, int b, int u, int g, int r, int w);	// A handy frontend to Arcane instants and sorceries that also have Splice onto Arcane.  fn() is almost a normal card function; the only difference is that it shouldn't call kill_card(player, card, KILL_DESTROY) during EVENT_RESOLVE_SPELL.  Even handier when called via the ARCANE_WITH_SPLICE macro.  If x == -10, then send EVENT_CAN_SPLICE and EVENT_SPLICE to the supplied function; it should respond only by checking for and charging the splice cost respectively, returning 1 on success or 0 on failure.  This differs from the normal EVENT_CAN_SPLICE/EVENT_SPLICE behavior.
#define ARCANE_WITH_SPLICE(spell_fn, manacost)	static int spell_fn##_impl(int player, int card, event_t event); int spell_fn(int player, int card, event_t event) { return arcane_with_splice(player, card, event, spell_fn##_impl, manacost); } static int spell_fn##_impl(int player, int card, event_t event)
int arcane(int player, int card, int event, int (*fn)(int,int,event_t));	// As arcane_with_splice, but can't be spliced itself.
#define ARCANE(spell_fn)	static int spell_fn##_impl(int player, int card, event_t event); int spell_fn(int player, int card, event_t event) { return arcane(player, card, event, spell_fn##_impl); } static int spell_fn##_impl(int player, int card, event_t event)
int soulshift(int player, int card, event_t event, int cmc, int num);
void arcane_spirit_spell_trigger(int player, int card, event_t event, int);
int attachment_granting_activated_ability(int player, int card, event_t event, int mode, int cless, int black, int blue, int green, int red, int white, uint32_t variable_costs, target_definition_t *td, const char *prompt);	// Uses targets[9] to store the player/card it was attached to at the time it was activated.  Should be called *before* the EVENT_RESOLVE_ACTIVATION handler if td is provided.
int aura_granting_activated_ability(int player, int card, event_t event, int preferred_controller, int mode, int cless, int black, int blue, int green, int red, int white, uint32_t variable_costs, target_definition_t *td, const char *prompt);	// Uses targets[9] to store the player/card it was attached to at the time it was activated.  Should be called *before* the EVENT_RESOLVE_ACTIVATION handler if td is provided.
	// Uses targets[9] to store the player/card it was attached to at the time it was activated and info_slot to store the choice made.  Returns 1 during EVENT_RESOLVE_ACTIVATION if the activated ability was selected, 0 if it was equipped.
int pick_target_permanent(target_definition_t *td);
int bounce_permanent_at_upkeep(int player, int card, event_t event, target_definition_t *td);
void get_back_your_permanents(int player, int card, type_t typ);
int card_from_list(int player, int, int, int, int, int, int, int, int, int, int, int);
int totem_armor(int player, int card, event_t event, int, int, int, int);
int devouring(int player, int card);
int has_convoked_mana(int player, int card, int, int, int);
int has_convoked_mana_extended(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white);
int has_convoked_mana_extended_generic(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white, int cmc_modifier);
int charge_convoked_mana(int player, int card, int, int, int);
int charge_convoked_mana_extended(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white);
int charge_convoked_mana_extended_generic(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white, int check_for_cc_modifier);
int cast_spell_with_convoke(int player, int card, event_t event);
int generic_spell_with_convoke(int player, int card, event_t event);


int manipulate_type(int player, int card, int p, type_t type, actions_t action);
int tutor_from_grave_to_hand_except_for_dying_card(int player, int card, int must_select, int ai_selection_mode, test_definition_t* test);
int create_id_legacy(int player, int card, int, int, int);
void exile_if_would_be_put_into_graveyard(int player, int card, int, int, int);
int can_block_me(int blocked_player, int blocked_card, int blocking_player, int blocking_card);
int gain_control_until_eot(int player, int card, int t_player, int t_card);
int locate_id(int player, int);
int negate_ability_until_eot(int player, int card, int t_player, int t_card, keyword_t keyword);	// Affects all of t_player's creatures if t_card == -1, and all creatures if t_player == 2 as well.  t_player == 2, t_card != -1 is undefined behavior.  Returns created legacy if t_player != 2 and t_card != -1 (i.e., a single creature), otherwise -1.
int bloodthirst(int player, int card, event_t event, int);
int ravnica_manachanger(int player, int card, event_t event, int, int, int, int, int);
int charge_changed_mana(int player, int card, int, int, int, int, int);
void exchange_control_of_target_permanents(int player, int card, int, int, int, int);
int maze_of_ith_effect(int player, int card, int, int);
int new_get_test_score(test_definition_t *this_test);
void activate_oran_rief_pump(int player, int card, int color);
int select_up_to_graveyard_targets(int player, int owner, int ai_mode, test_definition_t* test, int limit, target_t* targets);
int select_multiple_cards_from_graveyard(int player, int targ_player, int must_select_all /*if < 0, not enforced; but failing to select all is considered cancelling */, int ai_selection_mode, test_definition_t* this_test /*optional*/, int max_targets, target_t* ret_location);
int select_multiple_cards_from_graveyard_source(int player, int targ_player, int must_select_all, int ai_selection_mode, test_definition_t* test, int max_targets, target_t* ret_location);
void descending_insertion_sort_on_player(int number, target_t* array);	// Simple n^2 insertion sort on array[number].player, descending.  Poorly suited if number is greater than about 30.
int suspend_a_card(int player, int card, int, int, int);
int skip_next_turn(int player, int card, int);
int this_turn_is_being_skipped(void);	// Returns true if the turn about to be started will be skipped instead.  Accurate only during EVENT_CAN_SKIP_TURN (the first event of each turn).
void null_casting_cost(int player, int card);
void infinite_casting_cost(void);
int madness(int player, int card, event_t event, int, int, int, int, int, int);
int buyback(int player, int card, int, int, int, int, int, int);
int die_at_end_of_combat(int player, int card, event_t event);
int reveal_any_number_of_cards_of_selected_color(int player, int card, int);

int suspend(int player, int card, event_t event, int turns, int colorless, int black, int blue, int green, int red, int white, target_definition_t* td, const char* prompt);
int count_upkeeps(int player);
int evincars(int player, int card, event_t event, color_test_t color);
int new_select_target_from_grave(int player, int card, int t_player, select_grave_t mode, int ai_mode, test_definition_t *this_test, int ret_location);	// Chooses a card in t_player's graveyard that matches this_test.  Sets {player,card}->targets[ret_location].player to its location in the graveyard and {player,card}->targets[ret_location].card to its internal_card_id.  Returns the location, or -1 if not chosen.  If anything else removes a lower card in the graveyard before the selected card is acted upon, this will fail.  Prefer select_target_from_grave_source()/select_target_from_either_grave() and validate_target_from_grave_source() in new code.
int select_target_from_grave_source(int player, int card, int t_player, select_grave_t mode, int ai_mode, test_definition_t *this_test, int ret_location);	// Similar to new_select_target_from_grave(), but puts the graveyard_source[][] value in targets[ret_location].card instead of the internal_card_id, so the card can be found even if it moves within the graveyard by the time it's validated.  Returns the internal_card_id, or -1 and sets cancel if not chosen.
int select_target_from_either_grave(int player, int card, select_grave_t mode, int ai_mode_own_graveyard, int ai_mode_opponent_graveyard, test_definition_t* test, int ret_location_graveyard, int ret_location_card);	// Prompts for a graveyard (if both have a targetable card), then prompts for a card.  Returns -1 and sets cancel if cancelled or there's no targets.  Otherwise identical to select_target_from_grave_source().
int validate_target_from_grave(int player, int card, int whose_graveyard, int target_location);	// Checks to see if get_grave(whose_graveyard)[{player,card}->targets[target_location].player] is still {player,card}->targets[target_location].card.  This will fail if anything else removes a lower card in the graveyard in response, even if the selected card is still there.  Prefer select_target_from_grave_source()/select_target_from_either_grave() and validate_target_from_grave_source() in new code.
int validate_target_from_grave_source(int player, int card, int whose_graveyard, int target_location);	// Similar to validate_target_from_grave(), but uses the values set in select_target_from_grave_source()/select_target_from_either_grave() to find the selected card even if it's moved within its graveyard.  Returns the position within whose_graveyard's graveyard if the card is still there, else -1.
void add_spore_counters(int player, int card, event_t event);
void from_grave_to_hand(int player, int grave_position, int unused);
int from_grave_to_hand_multiple(int player, test_definition_t* test);	// Returns all cards matching test in player's graveyard to his hand.  Returns the number of matching cards.
void from_grave_to_hand_triggers(int player, int card_added);	// Runs triggers specifically looking for a card moving from graveyard to hand, like Golgari Brownscale.  Avoid calling directly; use from_grave_to_hand(), from_grave_to_hand_multiple(), or new_global_tutor() instead.
int new_get_test_score(test_definition_t *this_test);
void pump_creatures_until_eot_no_repeat(int player, int card, int t_player, int alternate_legacy_text_number, int ability, int sp_ability, test_definition_t *this_test /* optional */);	// Just like pump_creatures_until_eot(), but can't pump power or toughness, and if the creature already has an effect card from {player,card} and has all the named keywords set, only gives the existing effect a new timestamp instead of making a new one.
void pump_creatures_until_eot_merge_pt(int player, int card, int t_player, int power, int toughness, test_definition_t *this_test /* optional */);	// Just like pump_creatures_until_eot(), but can't pump abilities, and sends its effect through pump_until_eot_merge_previous() so they combine into a single effect card.  Requires that the card's effect text uses |n substitutions.
void pump_creatures_until_eot_merge_pt_alternate_legacy_text(int player, int card, int t_player, int power, int toughness, test_definition_t *this_test /* optional */, int alt_text_number);	// Just like pump_creatures_until_eot_merge_pt(), but allows an alternate legacy text number.
int slivercycling(int player, int card, event_t event);
int graft(int player, int card, event_t event, int);
int do_flashback(int player, int card, event_t, int, int, int, int, int, int);
int do_kicker(int player, int card, int, int, int, int, int, int);
int get_stormcolor_count(int player, color_t clr);	// Only honors COLOR_BLACK through COLOR_WHITE, and returns a maximum of 15.
int kicker(int player, int card, event_t event, int, int, int, int, int, int);
int kicked(int player, int card);
int force_a_subtype_until_eot(int player, int card, int, int, subtype_t subtype);
int damage_dealt_to_me_arbitrary(int player, int card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card);	// Sets triggering_player/card's targets[7].player to number of times damaged and targets[7].card to total amount of damage.  Uses targets[6] internally.  Most DDBM_* flags unimplemented.
void copy_token_definition(int player, int card, token_generation_t* token, int t_player, int t_card);	// Create a token definition that's a copy of (t_player,t_card).
int copy_token_characteristics_for_clone(int player, int card, int t_player, int t_card);
int token_characteristic_setting_effects(int player, int card, event_t event, int t_player, int t_card);	// Just like generic_token(), but supports storing the values on an effect card to set them on a different permanent.  The idea is that changing a permanent to temporarily be a copy of a token shouldn't have to overwrite all of its targets.
int effect_mana_drain(int player, int card, event_t event);
int effect_scars_of_the_veteran(int player, int card, event_t event);
	int discard_trigger(int player, int card, event_t event, int t_player, int trigger_mode, int discard_trigger_mode);	// discard_trigger_mode is a discard_trigger_t
int champion(int player, int card, event_t event, int, int);
int evoked(int player, int card);
void lorwyn_need_subtype_land(int player, int card, event_t event, subtype_t subtype);

void default_ec_definition(int target_player, int who_chooses, ec_definition_t *this_definition);
int clash(int player, int card);
int conspire(int player, int card, event_t event);
void set_pt_and_abilities(int player, int card, event_t event, int, int, int, int);
int set_pt_and_abilities_until_eot(int player, int card, int, int, int, int, int, int, int);
int hybrid_casting(int player, int card, int);
int modify_cost_for_hybrid_spells(int player, int card, event_t event, int);
int liege(int player, int card, event_t event, int, int);
int card_filter_land(int player, int card, event_t event, int, int, int, int, const char * str);
int target_me(int player, int card, int, int);
int get_number_of_hybrid_mana(int player, int card, int, int);
int get_colors_for_hybrid(int player, int card, int, int);

int get_random_card_in_hand(int player);
int can_regenerate(int player, int card);
int can_be_regenerated(int player, int card);
int regenerate_or_shield(int player, int card, int t_player, int t_card);
int can_pay_flashback(int player, int iid, event_t event, int colorless, int black, int blue, int green, int red, int white);
int pay_flashback(int player, int iid, event_t event, int colorless, int black, int blue, int green, int red, int white);
int my_base_value_by_id(int);
int my_base_value(int player, int card);
int has_flashback(int card);
void reveal_card(int source_player, int source_card, int revealed_player, int revealed_card);	// source_player/source_card are the source of the effect.  If they're unknown, put the revealed player/card there and use -1,-1 for revealed_player, revealed_card.
void reveal_card_iid(int source_player, int source_card, int revealed_iid);
void look_at_iid(int source_player, int source_card, int revealed_iid, const char* prompt);	// Identical to reveal_card_iid, but arbitrary text so you can pretend it's not a reveal
int reveal_card_optional_iid(int source_player, int source_card, int revealed_iid, const char* prompt/*optional*/);	// Gives the human a choice whether to reveal a card or not.  The AI always does.  Returns 1 if revealed.
int regenerate_target(int player, int card);
int epic_legacy(int player, int card, event_t event);
void flip_card(int player, int card);
void check_for_turned_face_up_card_interactions(int player, int card, int new_identity);
void horsemanship2(int player, int card, event_t event);
void protection_from_multicolored(int player, int card, event_t event);
void add_legacy_effect_to_all(int player, int card, int (*func_ptr)(int, int, event_t), int, test_definition_t *this_test);
void dark_confidant_effect(int player, int card, int);
int keyrune(int player, int card, event_t event, int, int, int, int, int, int, int, int, int, int, int, int);
int cantrip(int player, int card, int);
int multikicker(int player, int card, event_t event, int, int, int, int, int, int);
int do_multikicker(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);
int pariah_effect(int player, int card, event_t event, int, int);
int monolith(int player, int card, event_t event, int);
int hidden_enchantment(int player, int card, event_t event, int type, test_definition_t *this_test, int subt);
int reveal_cards_from_hand(int player, int card, test_definition_t *this_test);
int hom_clockwork(int player, int card, event_t event, int);
int unleash(int player, int card, event_t event);
int detain(int player, int card, int, int);
int mind_funeral_effect(int player, int card, int);
void battalion(int player, int card, event_t event);
int can_cast_creature_from_grave(int player, int mode, event_t event);
void populate(int player, int card);
void cipher(int player, int card);
int bloodrush(int player, int card, event_t event, int, int, int, int, int, int, int, int, int, int);
int pay_overload(int player, int card, int, int, int, int, int, int);
void extort(int player, int card, event_t event);
int creatures_cannot_block(int player, int card, test_definition_t *this_test, int);
void creature1_cant_block_creature2_until_eot(int src_player, int src_card, int t_player, int t_card, int unblockable_player, int unblockable_card);
int scavenge(int player, int card, event_t event, int, int, int, int, int, int);
int create_random_test_deck(int player, int card, int, int, int, int);
int can_cast_spell_from_grave(int player, int mode);
int annihilator(int player, int card, event_t event, int);
int check_for_id_legacy(int player, int);
void oblivion_stone_effect(void);
int get_owner(int player, int card);
void haste(int player, int card, event_t event);
void set_special_abilities(int player, int card, int, int);
int counterspell_resolve_unless_pay_x(int player, int card, target_definition_t* td /*optional*/, int target_num, int x);	// Returns 0 if didn't validate, 1 if validated but didn't pay (so spell was countered), 2 if validated and paid (so spell wasn't countered).
int resolve_counter_activated_ability(int player, int card, target_definition_t* td /*optional*/, int target_pos);	// validate_counter_activated_ability() then raw_counter_activated_ability()
int twincast(int player, int card, int event, target_definition_t* td /*optional*/, int* ret_copy /*optional*/);
int activate_twincast(int player, int card, int event, target_definition_t* td /*optional*/, int* ret_copy /*optional*/);
int dungeon_geist_effect(int player, int card, event_t event);
int choose_a_dead_this_turn(int player, int card, int, int, int, test_definition_t *this_test, int);
int lead_the_stampede_effect(int player, int card, int amount);
void cannot_block(int player, int card, event_t event);
void give_shroud_to_player(int player, int card, event_t event);
void give_hexproof_to_player(int player, int card, event_t event);
void cloning(int player, int card, int t_player, int t_card);	// Should be called only before entering or as enters the battlefield
void cloning_and_verify_legend(int player, int card, int t_player, int t_card);	// Should be called if changing types after already being in play.
void cloning_card(int player, int card, event_t event);
void enters_the_battlefield_as_copy_of(int player, int card, event_t event, int t_player, int t_card);	// t_player and t_card only need to be initialized during EVENT_RESOLVE_SPELL.
	// As enters_the_battlefield_as_copy_of(), but prompts for a target.  Returns nonzero if copies.  td only needs to be initialized during EVENT_RESOLVE_SPELL.
int enters_the_battlefield_as_copy_of_any_creature(int player, int card, event_t event);	// Common case of enters_the_battlefield_as_copy_of_any().
void get_an_additional_combat_phase(void);
void relentless_assault_effect(int player, int card);
int finest_hour_legacy(int player, int card, event_t event);
void legacy_name(char* title, int player, int card);
int alternate_legacy_text(int textnum, int player, int legacycard);	// Flags an effect card to use alternate text, set off with |#1, |#2, etc. tags in its text.  Works only on csvid 903 effects (which includes both LEGACY_EFFECT_CUSTOM and LEGACY_EFFECT_GENERIC) other than LEGACY_EFFECT_PUMP.  So it's nonfunctional with create_card_name_legacy().  Returns legacycard again.
int set_legacy_image(int player, int csvid, int legacycard);	// Sets {player,legacycard}'s image (and therefore title and text) to be csvid.  Works only on effect cards.  Returns legacycard again.
void al_pitchspell(int player, int card, event_t event, int, int);
int casting_al_pitchspell(int player, int card, event_t event, int, int);
void after_load_game(void);
void set_cost_mod_for_activated_abilities(int player, int card, int, test_definition_t *this_test);
void remove_cost_mod_for_activated_abilities(int player, int card, int, test_definition_t *this_test);
int tapsubtype_ability(int player, int card, int tap_req, target_definition_t *td);
int seal(int player, int card, event_t event, target_definition_t *td, const char *prompt);
void gain_control_until_source_is_in_play_and_tapped(int player, int card, int t_player, int t_card, gcus_t mode);
void choose_to_untap(int player, int card, event_t event);	// AI leaves tapped if in_play(targets[1])
int choosing_to_untap(int player, int card, event_t event);	// Call as if (choosing_to_untap(player, card, event)) { return should_ai_untap; }.  AI will leave tapped if that return value is 0, otherwise will untap.
int chroma(int player, int card, int clr1, int clr2);	// If card is supplied, counts *that card only*.  Usually you want -1.
int devotion(int player, int card, int clr1, int clr2);	// Exactly the same as chroma(player, -1, clr1, clr2), except sleights clr1 and clr2 unless card is -1.
int new_specific_spell_played(int player, int card, event_t event, int t_player, int trigger_mode, test_definition_t *this_test);
int basic_spell(int player, int card, event_t event);
int graveyard_has_shroud(int player);
void bounce_permanent(int, int);
int is_returning_to_hand(int player, int card);
void put_on_top_of_deck(int player, int card);
void shuffle_into_library(int player, int card);
void fight(int p1, int c1, int p2, int c2);
void spirit_link_effect(int player, int card, event_t event, int who_gains);
void arbitrary_can_block_additional(event_t event, int num_additional);	// (affected_card_controller, affected_card) can block an extra num_additional creatures.  A permanent with EA_SELECT_BLOCK ("Flags: Select Block") must be in play as blockers are chosen.
void creature_can_block_additional(int player, int card, event_t event, int num_additional);	// equivalent to if (affect_me(player, card)) arbitrary_can_block_additional(event, num_additional);
void attached_creature_can_block_additional(int player, int card, event_t event, int num_additional);	// a thin wrapper around creature_can_block_additional(instance->damage_target_player, instance->damage_target_card, event, num_additional)
int can_block_additional_until_eot(int player, int card, int t_player, int t_card, int num_additional);	// Create a legacy effect attached to (t_player, t_card) letting it block an additional num_additional creatures until end of turn.  Returns the legacy card.  Can also combine into pump_ability_until_eot effects by setting targets[5].player.
int is_unblocked(int player, int card);	// Returns 1 if {player,card} is attacking and unblocked.
int count_blockers(int player, int event);	// Returns the number of creatures player controls that are blocking anything.
int blocking(int player, int card, event_t event);	// Returns nonzero if {player,card} is blocking anything.
int count_creatures_this_is_blocking(int player, int card);	// Returns count of creatures being blocked by (player, card), dealing properly with both banding and multiblocker creatures.
void unblock_if_sole_blocker(int player, int card);
int count_my_blockers(int player, int card);	// Returns number of creatures {player,card} is blocked by, dealing properly with banding.
int is_blocking(int blocking_card, int attack_card);	// Preconditions: attack_card is controlled by current_turn; blocking_card is controlled by 1-current_turn; in_play(current_turn, attack_card)
int is_blocking_or_blocked_by(int player1, int card1, int player2, int card2);	// player1/card1 and player2/card2 are interchangeable.
void for_each_creature_blocked_by_me(int player, int card, void (*fn)(intptr_t, intptr_t, int, int), intptr_t arg1, intptr_t arg2);	// Preconditions: (player,card) is blocking; fn is a function with signature void fn(int arg1, int arg2, int blocked_controller, int blocked_card).  fn() will be called with arguments arg1, arg2, blocked_controller, blocked_card for each (blocked_controller,blocked_card) blocked by (player,card). */
void mark_each_creature_blocked_by_me(int player, int card, char (*marked)[151]);	// A simple interface to for_each_creature_blocked_by_me() handling a common case.  marked should be a char array[2][151] initialized to 0; each element of marked[blocked_controller][blocked_card] will be set to 1.
int is_multiblocker_card_copying(int player, int card, int orig_player, int orig_card);
void for_each_creature_blocking_me(int player, int card, void (*fn)(intptr_t, intptr_t, int, int), intptr_t arg1, intptr_t arg2);	// Preconditions: (player,card) is attacking; fn is a function with signature void fn(int arg1, int arg2, int blocking_controller, int blocking_card).  fn() will be called with arguments arg1, arg2, blocking_controller, blocking_card for each (blocking_controller,blocking_card) blocking (player,card). */
void mark_each_creature_blocking_me(int player, int card, char (*marked)[151]);	// A simple interface to for_each_creature_blocking_me() handling a common case.  marked should be a char array[2][151] initialized to 0; each element of marked[blocking_controller][blocking_card] will be set to 1.
int generic_licid(int player, int card, event_t event, int, int, int, int, int, int, int, int, int, int, int);
void aura_ability_for_color(int player, int card, event_t event, int, int, int, int, int);
void upkeep_trigger_ability(int player, int card, event_t event, int whose_upkeep);
void upkeep_trigger_ability_mode(int player, int card, event_t event, int whose_upkeep, resolve_trigger_t trigger_mode);
void untap_permanents_during_opponents_untap(int player, int card, type_t types, int* where_to_store);	// Untap all cards with type types controlled by player during his opponent's untap step.  Stores temporary data in where_to_store.
void separate_into_two_piles(int who_separates, const int* source_deck, int number, void* piles);	// Separates the first number cards in source_deck[] into two piles.  AI attempts to divide evenly by base_value.  Preconditions: piles is an array of int[2][number].  Elements of source_deck[] are internal_card_ids (such as from deck_ptr[], get_grave(), or rfg_ptr[]).  Postcondition: For each i in [0..number), one of piles[0][i] and piles[1][i] will be set to source_deck[i], and the other iid_draw_a_card.
int choose_between_two_piles(int chooser, int number, void* piles, int ai_selection_mode, const char* choice_txt);	// Chooses between two piles of cards each with number cards.  Preconditions: piles is an array of int[2][number].  Elements of piles[][] are internal_card_ids.  ai_selection_mode is AI_MAX_VALUE or AI_MIN_VALUE.  choice_txt is 11 chars or less.  Returns chosen pile, 0 or 1.
int raw_put_iid_on_top_of_graveyard(int player, int iid);	// Put a newly-created card with internal_card_id iid on top of player's graveyard and return its position.  Should only be used to replace cards temporarily removed as an implementation detail - doesn't run any "whenever a card is put into a graveyard" triggers.
void from_exile_to_graveyard(int player, int position_in_exile);	// Moves a card from a player's exile zone to his graveyard.
int turn_card_in_grave_face_down(int player, int position);	// Replaces the card in player's graveyard at position position to the card back image, and returns the internal_card_id that was there.  It's the caller's responsibility to turn it back with turn_card_in_grave_face_up(), using the same iid that was returned.
void turn_card_in_grave_face_up(int player, int position, int iid);	// Changes the card in player's graveyard at position position to the internal_card_id that was there.  Aborts if the current card there isn't face-down.  Please don't abuse this function to assign arbitrary values within a player's graveyard.
intptr_t exiledby_choose(int player, int card, int csvid, exiledby_choose_mode_t mode, int testarg, const char* cardtype_txt, int faceup);	// player/card: The card that exiled the cards to search for. * csvid: Csvid to display in the dialog.  Typically the same as player/card's; but must be provided since player/card may have been obliterated. * mode, testarg: Action and constraints per exiledby_choose_mode_t, documented in manalink.h. * cardtype_txt: Descriptor of cards exiled (e.g. "creature"), or NULL if arbitrary cards. * faceup: Whether the cards are exiled face-up (and thus should exist in rfg_ptr[][]) or face-down (and thus should not yet).
int* exiledby_find_any(int player, int card, int* ret_leg, int* ret_idx);	// Find the first card exiled by player/card starting at ret_leg/ret_idx.
int* exiledby_find(int player, int card, int needle, int* ret_leg, int* ret_idx);	// Find the first card exiled by player/card starting at ret_leg/ret_idx with stored value needle.
int exiledby_count(int player, int card, int owned_by);	// Returns total number of cards exiled by player/card owned by owned_by.
void exiledby_remember(int player, int card, int t_player, int iid, int* ret_leg, int* ret_idx);	// Remembers that a card with iid owned by t_player was exiled.  This doesn't actually exiled the card; if the exiled card is to be face-up, the caller should do so.
int exiledby_detach(int player, int card);	// Normally, these legacies are attached to the card that exiled them.  This is problematic when that permanent leaves the battlefield: all the attached effects will be obliterated.  This function turns the effect cards into freestanding legacies, determines a unique id, and stores that id in their targets[18].card so they can be distinguished from each other.  Returns the id.  Other functions in this package - except for exiledby_remember() - can then be called with player=(player-2), card=id to examine the legacies.  Caller will have to call exiledby_destroy_detached() later with that id, or else the legacies stay in place permanently.
void exiledby_destroy_detached(int player, int detach_id);	// Destroys all detached exiledby legacies set to detach_id.
void set_flags_when_spell_is_countered(int player, int card, int, int);
void exile_card_and_remember_it_on_exiledby(int player, int card, int t_player, int t_card);
const target_t* becomes_target_of_spell(int player, int card, event_t event, int t_player, int t_card, int controlled_by, resolve_trigger_t trigger_mode);	// When {t_player,t_card} becomes targeted by a spell controlled by controlled_by, returns the spell.  {player,card} is solely the card that highlights for the trigger.  Doesn't check is_humiliated() or in_play().
const target_t* becomes_target_of_spell_or_effect(int player, int card, event_t event, int t_player, int t_card, int controlled_by);	// When {t_player,t_card} becomes targeted by a spell or ability controlled by controlled_by, returns the spell or effect (else NULL).  {player,card} is solely the card that highlights for the trigger.  Doesn't check is_humiliated() or in_play().
const target_t* any_becomes_target(int player, int card, event_t event, int controller_of_target, int or_player, type_t targeted_type, int subtype, type_t targeting_type, int controller_of_trigger, resolve_trigger_t resolve_trigger);	// The general case.  Returns array of unique targeted_types (and players, if or_player is nonzero) controlled by controller_of_target currently being targeted by a targeting_type (TYPE_EFFECT: an effect; other types: a spell of that type being cast) controlled by controller_of_trigger, ending in a {-1,-1} entry; or NULL if none.
void counter_first_target_each_turn(int player, int card, event_t event, int all_creatures);
const target_t* any_creature_becomes_target_of_spell_or_effect(int player, int card, event_t event, int controller_of_target);	// A common case of any_becomes_target().  Returns array of unique creatures controlled by controller_of_target currently being targeted, ending in a {-1,-1} entry; or NULL if none.
int attached_creature_gains_sacrifice_when_becomes_target(int player, int card, event_t event);	// "(Creature this effect is attached to) gains 'When this creature becomes the target of a spell or ability, sacrifice it.'"
int kill_attachment_when_creature_is_targeted(int player, int card, event_t event, kill_t kill_code);	// "When enchanted creature becomes the target of a spell or ability, sacrifice/destroy/bury/exile (this aura)."
int kill_attachment_when_creature_is_targeted_by_spell(int player, int card, event_t event, kill_t kill_code);	// "When enchanted creature becomes the target of a spell, sacrifice/destroy/bury/exile (this aura)."
int get_original_internal_card_id(int player, int card);
int dispatch_event_with_initial_event_result(int new_affected_card_controller, int new_affected_card, event_t event, int initial_event_result);	// dispatch_event() forces the initial value of event_result to 0; this lets you set it arbitrarily.
int dispatch_event_with_attacker(int new_affected_card_controller, int new_affected_card, event_t event, int new_attacking_card_controller, int new_attacking_card);	// dispatch_event() forces attacking_card_controller to 1-player and attacking_card to -1; this lets you set them explicitly.  Returns the value of event_result as set by the cards' functions (before restoring event_result's previous value).
int dispatch_event_with_attacker_to_one_card(int new_affected_card_controller, int new_affected_card, event_t event, int new_attacking_card_controller, int new_attacking_card);	// Identical to dispatch_event_with_attacker(), but only sends the event to (new_affeced_card_controller,new_affected_card).  Differs from a bare call_card_function() in that it preserves affected_card_controller, affected_card, trigger_condition, event_result, etc.  Returns the value of event_result as set by the card function (before restoring event_result's previous value).
int dispatch_event_arbitrary_to_one_card(int player, int card, event_t event, int new_affected_card_controller, int new_affected_card, int new_attacking_card_controller, int new_attacking_card);	// Identical to dispatch_event_with_attacker_to_one_card(), but sends the event to an arbitrary (player, card) pair which can differ from (affected_card_controller, affected_card).
int dispatch_event_to_single_card_overriding_function(int player, int card, event_t event, int iid);	// Properly stashes globals then calls an arbitrary iid's card function for player/card (instead of that card's own one).  Returns what the function does.
int dispatch_trigger(int player, trigger_t trig, const char *prompt, int TENTATIVE_allow_response);	// Only sends the trigger with player == reason_for_trigger_controller.  Available only for backwards compatibility with exe handlers.  Avoid.
int dispatch_trigger2(int player, trigger_t trig, const char *prompt, int TENTATIVE_allow_response, int new_trigger_cause_controller, int new_trigger_cause);
int dispatch_xtrigger2(int player, xtrigger_t xtrig, const char *prompt, int TENTATIVE_allow_response, int new_trigger_cause_controller, int new_trigger_cause);
int get_color_from_remainder_text(int);
void pendrell_effect(int player, int card, event_t event, kill_t kill_mode);
int this_dies_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode);
int this_dies_trigger_for_owner(int player, int card, event_t event, resolve_trigger_t trigger_mode);	// Same as this_dies_trigger(), but the card's owner, not its controller, gets the legacy effect if card is stolen as it dies.  In particular, when this returns true, player will be the owner since it's the legacy effect, not the original card, at that point.
int attached_creature_dies_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode);
int attached_creature_dies_trigger_for_controller(int player, int card, event_t event, resolve_trigger_t trigger_mode);	// controller of attached creature, not of {player,card}, gets the trigger
int find_in_owners_graveyard(int player, int card, int* owner, int* position);	// Given a (player,card) pair of a card that has left the battlefield, searches its owner's graveyard for the underlying card.  If found, return nonzero and set *owner and *position.
int exile_from_owners_graveyard(int player, int card);	// Given a (player,card) pair of a card that has left the battlefield, searches its owner's graveyard for the underlying card.  If found, exile it and return nonzero.
int exile_permanent_and_remember_it(int player, int card, int, int, int);
int quirion_ranger_ability(int player, int card, event_t event, target_definition_t* td_bounce, const char* prompt);
int can_ante_top_card_of_library(int player);
int ante_top_card_of_library(int player);
int has_type_dead_this_turn_in_grave(int player, test_definition_t *this_test);
int good_to_put_in_grave(int player, int card);
int check_card_for_rules_engine(int);
int can_cast_reaper_king(int player, int card, event_t event);
int casting_reaper_king(int player, int card, event_t event);
int get_color_for_monocolored_hybrid(int player, int card);
int get_number_of_monocolored_hybrid_mana(int player, int card, int);
int has_mana_for_monocolor_hybrid(int player, int, int, int);
int charge_mana_for_monocolor_hybrid(int player, int card, int, int, int);
	// Translates type into text, writing at most maxlen characters into buf (including terminating NUL).  Returns buf.
int switch_power_and_toughness_until_eot(int player, int card, int t_player, int t_card);
int ivory_gargoyle_impl(int player, int card, event_t event, int x, int b, int u, int g, int r, int w);
int pestilence_impl(int player, int card, event_t event, int sac_at_eot_if_no_creatures, color_t color);
int shrouded_lore_impl(int player, int card, event_t event, color_t color);
int thirst_impl(int player, int card, event_t event, int x, int b, int u, int g, int r, int w);
int generic_creature_with_bestow(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white, int pow, int tou, int key, int s_key);
int creature_with_targeted_bestow(int player, int card, event_t event, target_definition_t *td, int colorless, int black, int blue, int green, int red, int white, int pow, int tou, int key, int s_key);
void generic_creature_with_devotion(int player, int card, event_t event, int dev_color1, int dev_color2, int amount);	// Colors are sleighted internally.
int heroic(int player, int card, event_t event);
int heroic_mode(int player, int card, event_t event, resolve_trigger_t trigger_mode);	// Same as heroic, but not necessarily RESOLVE_TRIGGER_MANDATORY.
int modular(int player, int card, event_t event, int initial_counters);
int echoing_pump(int player, int card, event_t event, int p_plus, int t_plus);
void twiddle(int player, int card, int tgtnum);	// Resolve a Twiddle-like effect.
void ai_modifier_twiddle(int player, int card, int tgtnum);	// Change ai_modifier for a Twiddle-like effect.  Should happen in EVENT_ACTIVATE or EVENT_CAST_SPELL after targetting.
card_instance_t* combat_damage_being_prevented(event_t event);	// Returns a damage card during EVENT_PREVENT_DAMAGE if it's combat damage and doing more than 0.
card_instance_t* noncombat_damage_being_prevented(event_t event);	// Returns a damage card during EVENT_PREVENT_DAMAGE if it's noncombat damage and doing more than 0.
card_instance_t* damage_being_prevented(event_t event);	// Returns a damage card during EVENT_PREVENT_DAMAGE if it's doing more than 0.
card_instance_t* combat_damage_being_dealt(event_t event);	// Returns a damage card during EVENT_DEAL_DAMAGE if it's combat damage and doing more than 0.  damage->targets[16].player will hold the damage dealt if it's determinable, even in the case of wither/infect damage; this is no more robust than the previous workarounds were.
card_instance_t* noncombat_damage_being_dealt(event_t event);	// Returns a damage card during EVENT_DEAL_DAMAGE if it's noncombat damage and doing more than 0.  damage->targets[16].player will hold the damage dealt if it's determinable, even in the case of wither/infect damage; this is no more robust than the previous workarounds were.
card_instance_t* damage_being_dealt(event_t event);	// Returns a damage card during EVENT_DEAL_DAMAGE if it's doing more than 0.  damage->targets[16].player will hold the damage dealt if it's determinable, even in the case of wither/infect damage; this is no more robust than the previous workarounds were.
int damage_is_to_planeswalker(card_instance_t* damage);	// Returns nonzero if this damage card is being dealt to a planeswalker.
int reveal_top_cards_of_library(int player, int num_cards);	// [player] reveals the top [num_cards] of his library.
	// [reveal_rest or Look at] the top [num_cards] of your library.  Choose a [test] card from among them, [reveal_chosen], and move it to [destination_chosen].  Move the rest to [destination_rest].
	// Identical to reveal_top_cards_of_library_and_choose(), but specify a type bitfield instead of a full test_definition_t.  Constructs an appropriate prompt.
void oath_of_lim_dul_lifeloss_trigger(int player, int card, int amount);
void declare_mana_available_maybe_hex(int player, color_test_t colors, int amount);	// Forwards to either declare_mana_available() or declare_mana_available_hex(), depending on whether more than one bit is set in colors.  declare_mana_available() is always preferable to declare_mana_available_hex(), which has limited slots and is much slower in has_mana(), charge_mana(), etc.  Calling declare_mana_available() directly instead of this is preferable too when the combination of colors is known.
void block(int player, int card, int player_to_block, int card_to_block);	// Makes player/card block player_to_block/card_to_block.  Doesn't check legality.
void holy_nimbus(int player, int card, event_t event, int cost);
void recalculate_all_cards_in_play(void);	// *SLOW*.  Make sure it's really needed before considering calling.


int enable_flash_land(int player, int card, event_t event, int x, int b, int u, int g, int r, int w, int required_type, int illegal_type, const char* prompt, int literal);
int effect_put_into_a_graveyard_this_way(int player, int card, event_t event);	// See effect_werewolf_ransacker() in dark_ascension.c for intended usage.
int is_normal_hybrid(card_ptr_t* cp);
int is_mixed_hybrid(card_ptr_t* cp);
void create_spell_has_flashback_legacy(int player, int card, int graveyard_pos, flashback_legacy_t mode);
void if_a_card_would_be_put_into_graveyard_from_play_exile_it_instead(int player, int card, int event, int t_player, test_definition_t* test /*optional*/);	// If test is NULL, then it defaults to all non-token cards.  Only needs to be called (and thus test only needs to be set) during EVENT_GRAVEYARD_FROM_PLAY.
int if_a_card_would_be_put_into_graveyard_from_library_do_something_instead(int player, int card, int event, int t_player, resolve_trigger_t trigger_mode, test_definition_t* test /*optional*/);	// Must set replace_milled as the very last thing after this returns true if anything is done with the card.  If test is NULL, then it defaults to all cards.  Only needs to be called (and thus test only needs to be set) if xtrigger_condition() == XTRIGGER_REPLACE_MILL.
int if_a_card_would_be_put_into_graveyard_from_anywhere_but_library_do_something_instead(int player, int card, int event, int t_player, resolve_trigger_t trigger_mode, test_definition_t* test /*optional*/);	// Must set replace_milled as the very last thing after this returns true if anything is done with the card.  If test is NULL, then it defaults to all cards.  Only needs to be called (and thus test only needs to be set) if xtrigger_condition() == XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY.
int when_a_card_is_put_into_graveyard_from_anywhere_but_library_do_something(int player, int card, int event, int t_player, resolve_trigger_t trigger_mode, test_definition_t* test /*optional*/);	// A front end to XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY.  trigger_cause_controller (whose graveyard), trigger_cause (iid of card), gy_from_anywhere_pos (tentative position), and gy_from_anywhere_source (canonical graveyard_source[][] value) are all still valid.  Only needs to be called (and thus test only needs to be set) if xtrigger_condition() == XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY.
void if_a_card_would_be_put_into_graveyard_from_anywhere_exile_it_instead(int player, int card, int event, int t_player, test_definition_t* test /*optional*/);	// A fairly common case.  If test is NULL, then it defaults to all non-token cards.  Only needs to be called (and thus test only needs to be set) during EVENT_GRAVEYARD_FROM_PLAY, XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY, and XTRIGGER_REPLACE_MILL.
int transmute(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white, int my_cmc);
int spell_return_up_to_n_target_cards_from_your_graveyard_to_your_hand(int player, int card, event_t event, int max_cards, test_definition_t* test, int dont_kill_self);	// test only needs to be defined during EVENT_CAST_SPELL.
int spell_return_one_or_two_cards_from_gy_to_hand(int player, int card, event_t event, type_t type1, type_t type2);	// Choose one or both - Return target [type1] card from your graveyard to your hand; and/or return target [type2] card from your graveyard to your hand.  Not really appropriate if type1 == type2, for which you want spell_return_up_to_n_target_cards_from_your_graveyard_to_your_hand().
	// If MPCFE_FACE_DOWN is set, the card should be obliterated instead of being put in to exile; otherwise, it should already be in exile before calling this.
int resolve_timetwister(int player, int card, event_t event);	// Does everything Timetwister does except kill the card at resolution.
int find_in_graveyard_by_source(int player, int source, int position_hint);	// Finds the card in player's graveyard whose graveyard_source[][] value is source, and returns its position or -1 if not found.  If position_hint is given, check there first.
int can_play_iid(int player, int event, int iid);
int can_activate_to_play_cards_from_graveyard(int player, int card, event_t event, type_t types);
int northern_southern_paladin(int player, int card, event_t event, color_t color);
int monstrosity(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white, int c_amount);
int is_monstrous(int player, int card);
void cannot_attack_alone(int player, int card, event_t event);
void cannot_block_alone(int player, int card, event_t event);
int exile_permanent_and_auras_attached(int player, int card, int t_player, int t_card, unsigned int mode);
int block_if_able(int player, int card, event_t event);
void force_activation_for_mana(int player, int card, color_test_t colors);	// Note that this doesn't check EVENT_CAN_ACTIVATE itself, or whether {player,card} has EA_MANA_SOURCE.
int inspired(int player, int card, event_t event);
int nightveil_specter_like_ability(int player, int card, event_t event, unsigned int flags, unsigned int cards_to_exile, unsigned int csvid_to_display);
void put_iid_under_the_first_x_cards_of_library(int player, int iid, int pos);
void put_permanent_under_the_first_x_card_of_its_owners_library(int player, int card, int pos);

int action_on_target(int player, int card, unsigned int target_number, actions_t raw_action);
int manipulate_auras_enchanting_target(int player, int card, int t_player, int t_card, test_definition_t *this_test, actions_t action);
int select_a_subtype_full_choice(int player, int card, int t_player, const int *zone, int show_legacy);
void init_subtype_text(void);
const char* raw_get_subtype_text(subtype_t subtype);	// Returns text corresponding to subtype.  Safely usable in display functions and targeting, since it doesn't call load_text().
const char* get_subtype_text(const char* fmt, subtype_t subtype);	// Any occurrence of %s or %a in fmt will be replaced by raw_get_subtype_text(subtype).  %a will also insert a "a " or "an " before the subtype's text as appropriate.  Returns a pointer to a static buffer.
int count_zone(int player, const int* zone);
int select_card_to_play_from_zone(int player, int card, event_t event, const int *zone, test_definition_t *test, int mode);
int card_drawn_trigger(int player, int card, event_t event, int who_draws, resolve_trigger_t trigger_mode);
int calc_initial_attack_rating_by_iid(int player, int iid);
void change_lands_into_new_land_type(int player, int card, event_t event, int orig_basic_land_type, int orig_basic_land_type_flag, int basic_land_type_to_become);
int land_into_new_basic_land_type(int internal_card_id_of_land_to_change, int basic_land_type_to_become);
void landhome(int player, int card, event_t event, subtype_t subtype);
int generic_suspend_legacy(int player, int card, event_t event);
int check_for_guardian_beast_protection(int t_player, int t_card);
void untap_only_one_permanent_type(int player, int card, event_t event, int affected_player, int type);
int basic_landtype_killer(int player, int card, event_t event, int basic_land_type);
void abyss_trigger(int player, int card, event_t event);	// At the beginning of each player's upkeep, destroy target nonartifact creature that player controls of his or her choice. It can't be regenerated.
void landwalk_disabling_card(int player, int card, event_t event, player_bits_t landwalk_disabled);
int play_card_in_exile_for_free_commander(int player, int t_player, int csvid, int mana_paid_for_this);
void real_counter_a_spell(int player, int card, int to_counter_player, int to_counter_card);

int already_dead(int player, int card);
int get_cost_for_propaganda_like_effect(int player, int card);
void uthden_creature(int player, int card, event_t event, int land_color);
int get_average_cmc(int player);



void volver(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white,
			int colorless2, int black2, int blue2, int green2, int red2, int white2, int kicker1_priority, int kicker2_priority);
void volver1(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white,
			int colorless2, int black2, int blue2, int green2, int red2, int white2, int kicker1_priority, int kicker2_priority);	

void permanents_enters_battlefield_tapped(int player, int card, event_t event, int t_player, int type, test_definition_t *test);

int sliver_with_shared_shade_ability(int player, int card, event_t event, int pow, int tou, int key, int s_key);
int shared_sliver_activated_ability(int player, int card, event_t event, int mode, int cless, int black, int blue, int green, int red, int white,
									uint32_t variable_costs, target_definition_t *td2, const char *prompt);
const char* sliver_to_regenerate(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);
const char* activating_sliver(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);
int karoo(int player, int card, event_t event, int color1, int color2, int ai_card);
int persist_granted(int player, int card, event_t event);
void modify_cost_for_delve(int player, int card, event_t event);
int delving(int player, int card);
int cast_spell_with_delve(int player, int card);
int delve(int player, int card, event_t event);
void whenever_a_card_is_put_into_a_graveyard_from_anywhere_exile_that_card(int player, int card, event_t event, int t_player, int type, test_definition_t *this_test);
const char* target_is_monocolored(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);
int is_plane_card(int id);
void immortal_enchantment(int player, int card, event_t event);
void for_each_creature_damaged_by_me(int player, int card, event_t event, int flags, void (*fn)(intptr_t, intptr_t, int, int), intptr_t arg1, intptr_t arg2);
void lowland_basilisk_effect(intptr_t player, intptr_t card, int t_player, int t_card);
int real_set_pt(int player, int card, int t_player, int t_card, int pow, int tou, int mode);
int set_pt_legacy(int player, int card, event_t event);
int humility_legacy(int player, int card, event_t event);
unsigned int round_down_value(unsigned int orig_value);
unsigned int round_up_value(unsigned int orig_value);
void no_more_than_x_creatures_can_attack(int player, int card, event_t event, int t_player, int max_value);
void no_more_than_x_creatures_can_block(int player, int card, event_t event, int t_player, int max_value);
int us_cycling(int player, int card, event_t event); // AKA cycling(player, card, event, MANACOST_X(2))
void tutor_multiple_card_from_hand(int who_chooses, int t_player, int who_gets_the_card, int destination, int must_select, int ai_selection_mode, test_definition_t *this_test);
void prowess_mode(int player, int card, event_t event, int mode);
void prowess(int player, int card, event_t event);
int ferocious(int player, int card);
const char* is_face_down_creature(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);
int can_block(int player, int card);
void select_blocker(int player, int card, int player_who_chooses_blockers);
void bolster(int player, int card, int num_counters);
void dash(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white);
const char* is_multicolored(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);	// targeting lambda
void menace(int player, int card, event_t event);
int fx_menace(int player, int card, event_t event);
void mana_doesnt_drain_until_eot(int player, color_t color, int amt);	// A specific amount of a specific color of mana already in player's mana pool doesn't drain until end of turn.  Unlike MANADRAIN_DOESNT_DRAIN and MANADRAIN_BECOMES_COLORLESS, this should be called immediately after adding the mana to the pool, not during EVENT_MANA_POOL_DRAINING.
void new_timestamp(int player, int card);	// Resets {player,card}'s timestamp to now.
void store_num_colors_paid_in_info_slot(int player, int card, event_t event);	// Sets {player,card}->info_slot to the number of different colors of mana paid to cast during EVENT_CAST_SPELL.  Must have the Modifies Casting Cost bit set.
int whenever_a_player_sacrifices_a_permanent(int player, int card, event_t event, int who_sacs, type_t typ, resolve_trigger_t mode);	// Uses {player, card}->targets[11].player.
card_instance_t* legacy_permanents_destroyed_this_way_accumulate(int src_player, int src_card, card_instance_t* previous_effect, int tgt_player, int tgt_card);	// Call once for each target.  previous_effect should be NULL on the first call, else the return value of the previous call to this function.  When the last target is destroyed (not counting ones that stop being destroyed for whatever reason), then the original card's function will be sent EVENT_RESOLVE_GENERAL_EFFECT, with player/card set to one of the effect cards created.  The number of targets that were destroyed will be in HIWORD(effect->eot_toughness).  The number of those that were controlled by player 0 will be in LOWORD(effect->targets[10].player), and the number that were controlled by player 1 will be in HIWORD(effect->targets[10].player).
int recruiting(int player, int card, int subtype, int cards_to_look);
void check_damage_test(int source_of_damage_player, int source_of_damage_card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card, int type /*optional*/, test_definition_t *test/*optional*/);
int can_legally_play_card_in_hand(int player, int card);
int upkeep_trigger_no_check(int player, int card, event_t event);
int echoing_spell(int player, int card, event_t event, target_definition_t *td, const char *prompt, int effect);
int echoing_effect(int player, int card, int t_player, int t_card, target_definition_t *td, int effect);
void damage_creature_and_all_the_others_with_the_same_name(int player, int card, int t_player, int t_card, int dmg);
int can_pay_life_as_cost_for_spells_or_activated_abilities(int player, int amount);
void set_x_for_x_spells(int player, int card, event_t event, int value);
int check_for_alternate_identities(int player, int card); //AKA Planeswalker legend rule
int en_kor_damage_prevention_ability(int player, int card, event_t event);
int is_suspend_legacy(int player, int card);
void spell_can_be_cast_as_instant_by_paying_2(int player, int card, event_t event);
int effect_act_of_treason_and_modify_pt_or_abilities(int player, int card, int t_player, int t_card, int pow, int tou, int key, int s_key);
int beginning_of_phase(int player, int card, event_t event, int aff_player, int aff_card, int phase);
void play_card_in_opponent_hand_by_test(int player, int card, test_definition_t *this_test);
int gain_control_permanently(int player, int t_player, int t_card);
int gain_control_permanently_no_sound(int player, int t_player, int t_card);
int disable_all_control_effects_attached_to_me(int player, int card);
int re_enable_the_most_recent_control_effect_attached_to_me(int player, int card);
int re_enable_the_other_most_recent_control_effect_attached_to_me(int player, int card, int legacy_p, int legacy_c);
int mana_battery_generic(int player, int card, event_t event, color_t color, int colorless_cost);
void if_a_creature_damaged_by_me_dies_do_something(int player, int card, event_t event, int mode);
int destroy_attached_auras_and_obliterate_card(int player, int card);
void constellation(int player, int card, event_t event);

int check_battlefield_for_name(int player, int type, int name);
int charge_generic_mana_with_colorless_only(int player, int total_amount, int amount_of_colorless_only);
int player_has_generic_and_colorless_available(int player, int generic_needed, int colorless_needed);
int effect_on_all_negate_ability_and_special_ability_legacy_attached_to_me(int player, int card, int effect);
int negate_ability_and_special_ability_until_eot(int player, int card, int t_player, int t_card, keyword_t keyword, int s_keyword);
int target_player_cant_cast_csvid(int player, int card, int t_player, int csvid);
int target_player_cant_cast_type(int player, int card, int t_player, int type);
int target_player_cant_attack(int player, int card, int t_player);
void add_flag_to_special_effect(int player, int card, int flag);
int check_for_special_effect_card(int player, int csvid);
int count_types_in_grave(int player);
int is_equipped(int player, int card);
void skulk(int player, int card, event_t event);
void life_sucking(int player, int card, int amount);
void copy_all_tokens(int player, int card, int type, test_definition_t *test);

int whenever_type_is_put_into_graveyard_from_anywhere(int player, int card, event_t event, int t_player, int type, test_definition_t *test);
void saint_traft_ability(int player, int card, event_t event, int attacker_player, int attacker_card);


void fetch_ability_tooltip_name(char* destination, int i);
void get_special_counters_name(char* dest, int csvid, int num);
void get_counter_name_by_type(char* dest, counter_t counter_type, int num);
int get_counter_type_by_instance(card_instance_t* instance);
int delirium(int player);
int when_attacks_pump_self(int player, int card, event_t event, int power, int toughness);
void add_energy(int player, int number_of_counters);
void remove_energy(int player, int number_of_counters);
void generate_custom_token_from_subtype(int player, int card, int subtype, int color, int pow, int tou, int amount);
void exchange_life_totals(int player, int t_player);
int is_suspend_only_card(int player, int card);

void get_subtypes(int player, int card, reported_subtypes_t *my_subtypes);
int get_conspiracys_hidden_name(int player, int card);
int get_conspiracys_hidden_name2(int player, int card);
void store_conspiracys_hidden_name(int player, int card, int csvid);
int you_may_spend_mana_as_though_it_were_mana_of_any_color_to_play_spell(int player, int card, event_t event, int type, test_definition_t *test);
void true_return_from_oblivion(int player, int card);
int will_of_the_council(int player, int card, char pos1_description[100], char pos2_description[100], int priorities[2]);
void etb_ability(int player, int card, event_t event, resolve_trigger_t trigger_mode); //Same as "comes_into_play", but includes the Panharmonicon case
void tragic_arrogance_effect(int player, int card, int who_chooses);
int count_player_counters(int player, player_counter_names_t type);
void add_player_counters(int player, player_counter_names_t, int amount);
void remove_player_counters(int player, player_counter_names_t, int amount);
int is_this_dying(int player, int card);
void spiny_starfish_splitting_ability(int player, int card);
void play_card_in_hand_for_free_miracle(int player, int card);
int reanimate_csvids_at_eot_legacy(int player, int card, event_t event);


int whenever_i_deal_damage_to_a_player(int player, int card, int event, ddbm_flags_t mode);
void get_back_cards_stored_in_exiledby(int player, int exby_player, int exby_card, get_back_cards_stored_in_exiledby_mode flags);
int whenever_a_player_plays_a_land(int player, int card, event_t event, int t_player, int trig_mode);
int get_total_available_lands(int player);
int ai_can_hack_card(int player, int card);
int spell_puts_up_to_x_target_cards_from_graveyard_on_top_of_deck(int player, int card, event_t event, int t_player, int max_targets,
																	test_definition_t *test, int draw_else_slowtrip);

int reanimate_test_from_any_graveyard(int player, int card, test_definition_t *test, int targeted, reanimate_mode_t mode);
int teferis_puzzle_box_effect(int s_player, int s_card, int t_player);
int gift_ungiven_impl(int player, int card, event_t event, test_definition_t *test, int must_target_opponent);
int soul_foundry_impl(int player, int card, event_t event);
int count_all_other_creatures_that_shares_a_creature_type_with_me(int player, int card, int t_player);
int x_spell_with_x_targets(int player, int card, event_t event, target_definition_t *td, const char *msg, int additional_flags);
void true_phyrexian_negator(int player, int card, event_t event);
void return_cards_exiled_by_me_to_hand(int player, int card);
void return_cards_exiled_by_me_to_play(int player, int card);
int effect_yawgmoths_will(int player, int card, event_t event);
void make_servo(int player, int card, int amount);
int vehicle(int player, int card, event_t event, int crew);
void etb_energy(int player, int card, event_t event, int amount);
void attack_trigger_with_energy(int player, int card, event_t event, int amount);

/* Cards in already coded, for re-utilization purposes */
int card_aladdin(int, int, event_t);
int card_animate_artifact(int, int, event_t);
int card_aven_fisher(int, int, event_t);
int card_aven_flock(int, int, event_t);
int card_ball_lightning(int, int, event_t);
int card_black_lotus(int, int, event_t);
int card_boomerang(int, int, event_t);
int card_braingeyser_exe(int, int, event_t);
int card_burning_sands(int player, int card, event_t event);
int card_coercion(int, int, event_t);
int card_consecrate_land(int, int, event_t);
int card_control_magic(int, int, event_t);
int card_counterspell(int, int, event_t);
int card_crusade(int, int, event_t);
int card_doublecast(int player, int card, event_t event);
int card_drudge_skeletons(int, int, event_t);
int card_evil_presence(int, int, event_t);
int card_firebreathing(int, int, event_t);
int card_fog(int, int, event_t);
int card_gust_skimmer(int player, int card, event_t event);
int card_hurr_jackal(int, int, event_t);
int card_hypnotic_specter(int, int, event_t);
int card_jokulhaups(int, int, event_t);
int card_last_gasp(int, int, event_t);
int card_lich_exe(int, int, event_t);
int card_lightning_blast(int, int, event_t);
int card_lightning_bolt(int, int, event_t);
int card_lim_duls_high_guard(int, int, event_t);
int card_living_lands(int, int, event_t);
int card_magical_hack(int, int, event_t);
int card_magical_hack_exe(int, int, event_t);
int card_mana_flare(int, int, event_t);
int card_mana_leak(int, int, event_t);
int card_memory_lapse(int, int, event_t);
int card_nantuko_shade(int player, int card, event_t event);
int card_orcish_oriflamme(int, int, event_t);
int card_pacifism(int, int, event_t);
int card_phyrexian_arena(int, int, event_t);
int card_pit_scorpion(int, int, event_t);
int card_prodigal_sorcerer(int, int, event_t);
int card_pyroclasm(int, int, event_t);
int card_raise_dead(int, int, event_t);
int card_rampant_growth(int, int, event_t);
int card_regeneration(int, int, event_t);
int card_remove_soul(int, int, event_t);
int card_rod_of_ruin(int, int, event_t);
int card_ring_of_maruf(int, int, event_t);
int card_samite_healer(int, int, event_t);
int card_shivan_dragon(int, int, event_t);
int card_shock2(int, int, event_t);
int card_sleight_of_mind(int, int, event_t);
int card_sleight_of_mind_exe(int, int, event_t);
int card_squall_drifter(int player, int card, event_t event);
int card_storm_seeker(int, int, event_t);
int card_sylvan_scrying(int, int, event_t);
int card_tawnoss_weaponry(int, int, event_t);
int card_the_rack(int, int, event_t);
int card_time_walk_exe(int, int, event_t);
int card_unsummon(int, int, event_t);
int card_warriors_honor(int, int, event_t);
int card_wrath_of_god(int, int, event_t);
int card_zombie_master_exe(int, int, event_t);
int card_ancestral_recall_exe(int, int, event_t);
int card_swords_to_plowshares_exe(int, int, event_t);
int card_sengir_vampire(int, int, event_t);
int card_daring_apprentice(int, int, event_t);
int card_timetwister(int, int, event_t);
int card_xenic_poltergeist(int, int, event_t);
int card_nekrataal(int, int, event_t);
int card_eladamris_call(int, int, event_t);
int card_animate_dead(int, int, event_t);
int card_death_ward(int, int, event_t);
int card_gilded_lotus(int, int, event_t);
int card_guardian_angel_exe(int, int, event_t);
int card_ghazban_ogre(int, int, event_t);
int card_sol_ring(int, int, event_t);
int card_icy_manipulator(int, int, event_t);
int card_mogg_fanatic(int, int, event_t);
int card_rabid_wombat(int, int, event_t);
int card_coastal_piracy(int, int, event_t);
int card_strip_mine(int, int, event_t);
int card_confiscate(int, int, event_t);
int card_flash_counter(int, int, event_t);
int card_steal_artifact(int, int, event_t);
int card_fireball_exe(int, int, event_t);
int card_disintegrate_exe(int, int, event_t);
int card_spell_blast_exe(int, int, event_t);
int card_power_sink_exe(int, int, event_t);
int card_detonate_exe(int, int, event_t);
int card_whimsy_exe(int, int, event_t);
int card_word_of_binding_exe(int, int, event_t);
int card_winter_blast_exe(int, int, event_t);
int card_alabaster_potion_exe(int, int, event_t);
int card_farmstead_exe(int, int, event_t);
int card_winter_orb(int, int, event_t);
int card_balance(int, int, event_t);
int card_merfolk_looter(int, int, event_t);
int card_kormus_bell(int, int, event_t);
int card_monstrous_growth(int, int, event_t);
int card_shatter(int, int, event_t);
int card_assembly_worker_exe(int, int, event_t);
int card_arena(int player, int card, event_t event);
int card_arrest(int player, int card, event_t event);
int card_basking_rootwalla(int, int, event_t);
int card_benevolent_unicorn(int player, int card, event_t event);
int card_cabal_coffers(int player, int card, event_t event);
int card_call_to_mind(int, int, event_t);
int card_day_of_judgment(int player, int card, event_t event);
int card_deathgazer(int player, int card, event_t event);
int card_demonic_tutor(int, int, event_t);
int card_diabolic_edict(int, int, event_t);
int card_dwarven_miner(int player, int card, event_t event);
int card_endless_cockroaches(int player, int card, event_t event);
int card_falkenrath_noble(int player, int card, event_t event);
int card_force_spike(int player, int card, event_t event);
int card_generic_noncombat_1_mana_producing_creature(int player, int card, event_t event);
int card_ghitu_war_cry(int player, int card, event_t event);
int card_goblin_shortcutter(int player, int card, event_t event);
int card_guardian_angel(int player, int card, event_t event );
int card_gush(int player, int card, event_t event);
int card_hermetic_study(int player, int card, event_t event);
int card_intimidation(int player, int card, event_t event );
int card_ivy_elemental(int player, int card, event_t event);
int card_journey_to_nowhere(int player, int card, event_t event);
int card_lowland_basilisk(int player, int card, event_t event);
int card_man_o_war(int player, int card, event_t event);
int card_master_of_diversion(int player, int card, event_t event);
int card_maze_of_ith(int player, int card, event_t event);
int card_memory_jar(int player, int card, event_t event);
int card_monk_realist(int player, int card, event_t event);
int card_negate(int player, int card, event_t event);
int card_no_mercy(int player, int card, event_t event);
int card_nomads_en_kor(int player, int card, event_t event);
int card_ogre_arsonist(int player, int card, event_t event);
int card_orchard_spirit(int player, int card, event_t event );
int card_pillar_of_flame(int player, int card, event_t event);
int card_quirion_ranger(int player, int card, event_t event);
int card_saber_ants(int player, int card, event_t event);
int card_skulking_ghost(int player, int card, event_t event);
int card_slith_predator(int player, int card, event_t event);
int card_spellbook(int player, int card, event_t event);
int card_spiketail_hatchling(int player, int card, event_t event);
int card_stealer_of_secrets(int player, int card, event_t event);
int card_thorn_elemental(int player, int card, event_t event);
int card_thorn_of_amethyst(int, int, event_t);
int card_thundermare(int player, int card, event_t event);
int card_time_walk(int, int, event_t);
int card_uktabi_orangutan(int player, int card, event_t event);
int card_urborg_tomb_of_yawgmoth(int player, int card, event_t event);
int card_wrap_in_vigor(int player, int card, event_t event);
int card_yew_spirit(int player, int card, event_t event);
int card_furnace_of_rath(int player, int card, event_t event);
int card_timberland_guide(int player, int card, event_t event);
int card_choke(int player, int card, event_t event);
int card_heavy_ballista(int player, int card, event_t event);
int card_fellwar_stone(int player, int card, event_t event);
int card_smoke(int player, int card, event_t event);
int card_shocker(int player, int card, event_t event);
int card_elvish_mystic(int player, int card, event_t event);
int card_auramancer(int player, int card, event_t event);
int card_gravedigger(int player, int card, event_t event);
int card_mana_reflection(int player, int card, event_t event);
int card_assassinate(int player, int card, event_t event);
int card_act_of_treason(int player, int card, event_t event);
int card_rakish_heir(int player, int card, event_t event);
int card_clone(int player, int card, event_t event);
int card_fervor(int player, int card, event_t event);
int card_omniscience(int player, int card, event_t event);
int card_static_orb(int player, int card, event_t event);
int card_cloudshift(int player, int card, event_t event);
int card_wall_of_brambles(int player, int card, event_t event);

void backtrace_and_abort(const char* header);
#define ASSERT(cond) do { if (!(cond)) backtrace_and_abort(__FILE__ ":" STRINGIZE(__LINE__) "\n" #cond); } while (0)

// 6 args in a row is just too many to verify correctness at a glance.
#define MANACOST_X(x)		(x), 0, 0, 0, 0, 0
#define MANACOST0			MANACOST_X(0)

#define MANACOST_XB(x,b)	(x), (b), 0, 0, 0, 0
#define  MANACOST_B(b)		MANACOST_XB(0,b)
#define MANACOST_XU(x,u)	(x), 0, (u), 0, 0, 0
#define  MANACOST_U(u)		MANACOST_XU(0,u)
#define MANACOST_XG(x,g)	(x), 0, 0, (g), 0, 0
#define  MANACOST_G(g)		MANACOST_XG(0,g)
#define MANACOST_XR(x,r)	(x), 0, 0, 0, (r), 0
#define  MANACOST_R(r)		MANACOST_XR(0,r)
#define MANACOST_XW(x,w)	(x), 0, 0, 0, 0, (w)
#define  MANACOST_W(w)		MANACOST_XW(0,w)

#define MANACOST_XBU(x,b,u)	(x), (b), (u), 0, 0, 0
#define  MANACOST_BU(  b,u)	MANACOST_XBU(0,b,u)
#define MANACOST_XUB(x,u,b)	MANACOST_XBU(x,b,u)
#define  MANACOST_UB(  u,b)	MANACOST_XUB(0,u,b)
#define MANACOST_XBG(x,b,g)	(x), (b), 0, (g), 0, 0
#define  MANACOST_BG(  b,g)	MANACOST_XBG(0,b,g)
#define MANACOST_XGB(x,g,b)	MANACOST_XBG(x,b,g)
#define  MANACOST_GB(  g,b)	MANACOST_XGB(0,g,b)
#define MANACOST_XBR(x,b,r)	(x), (b), 0, 0, (r), 0
#define  MANACOST_BR(  b,r)	MANACOST_XBR(0,b,r)
#define MANACOST_XRB(x,r,b)	MANACOST_XBR(x,b,r)
#define  MANACOST_RB(  r,b)	MANACOST_XRB(0,r,b)
#define MANACOST_XBW(x,b,w)	(x), (b), 0, 0, 0, (w)
#define  MANACOST_BW(  b,w)	MANACOST_XBW(0,b,w)
#define MANACOST_XWB(x,w,b)	MANACOST_XBW(x,b,w)
#define  MANACOST_WB(  w,b)	MANACOST_XWB(0,w,b)
#define MANACOST_XUG(x,u,g)	(x), 0, (u), (g), 0, 0
#define  MANACOST_UG(  u,g)	MANACOST_XUG(0,u,g)
#define MANACOST_XGU(x,g,u)	MANACOST_XUG(x,u,g)
#define  MANACOST_GU(  g,u)	MANACOST_XGU(0,g,u)
#define MANACOST_XUR(x,u,r)	(x), 0, (u), 0, (r), 0
#define  MANACOST_UR(  u,r)	MANACOST_XUR(0,u,r)
#define MANACOST_XRU(x,r,u)	MANACOST_XUR(x,u,r)
#define  MANACOST_RU(  r,u)	MANACOST_XRU(0,r,u)
#define MANACOST_XUW(x,u,w)	(x), 0, (u), 0, 0, (w)
#define  MANACOST_UW(  u,w)	MANACOST_XUW(0,u,w)
#define MANACOST_XWU(x,w,u)	MANACOST_XUW(x,u,w)
#define  MANACOST_WU(  w,u)	MANACOST_XWU(0,w,u)
#define MANACOST_XGR(x,g,r)	(x), 0, 0, (g), (r), 0
#define  MANACOST_GR(  g,r)	MANACOST_XGR(0,g,r)
#define MANACOST_XRG(x,r,g)	MANACOST_XGR(x,g,r)
#define  MANACOST_RG(  r,g)	MANACOST_XRG(0,r,g)
#define MANACOST_XGW(x,g,w)	(x), 0, 0, (g), 0, (w)
#define  MANACOST_GW(  g,w)	MANACOST_XGW(0,g,w)
#define MANACOST_XWG(x,w,g)	MANACOST_XGW(x,g,w)
#define  MANACOST_WG(  w,g)	MANACOST_XWG(0,w,g)
#define MANACOST_XRW(x,r,w)	(x), 0, 0, 0, (r), (w)
#define  MANACOST_RW(  r,w)	MANACOST_XRW(0,r,w)
#define MANACOST_XWR(x,w,r)	MANACOST_XRW(x,r,w)

// 3-color ally
#define MANACOST_XWUB(x,w,u,b)	(x), (b), (u), 0, 0, (w)
#define  MANACOST_WUB(  w,u,b)	MANACOST_XWUB(0,w,u,b)
#define MANACOST_XUBR(x,u,b,r)	(x), (b), (u), 0, (r), 0
#define  MANACOST_UBR(  u,b,r)	MANACOST_XUBR(0,u,b,r)
#define MANACOST_XBRG(x,b,r,g)	(x), (b), 0, (g), (r), 0
#define  MANACOST_BRG(  b,r,g)	MANACOST_XBRG(0,b,r,g)
#define MANACOST_XRGW(x,r,g,w)	(x), 0, 0, (g), (r), (w)
#define  MANACOST_RGW(  r,g,w)	MANACOST_XRGW(0,r,g,w)
#define MANACOST_XGWU(x,g,w,u)	(x), 0, (u), (g), 0, (w)
#define  MANACOST_GWU(  g,w,u)	MANACOST_XGWU(0,g,w,u)

// 3-color shard, pre-Khans of Tarkir order
#define MANACOST_XWBR(x,w,b,r)	(x), (b), 0, 0, (r), (w)
#define  MANACOST_WBR(  w,b,r)	MANACOST_XWBR(0,w,b,r)
#define MANACOST_XURG(x,u,r,g)	(x), 0,(u), (g), (r), 0
#define  MANACOST_URG(  u,r,g)	MANACOST_XURG(0,u,r,g)
#define MANACOST_XBGW(x,b,g,w)	(x), (b), 0, (g), 0, (w)
#define  MANACOST_BGW(  b,g,w)	MANACOST_XBGW(0,b,g,w)
#define MANACOST_XRWU(x,r,w,u)	(x), 0, (u), 0, (r), (w)
#define  MANACOST_RWU(  r,w,u)	MANACOST_XRWU(0,r,w,u)
#define MANACOST_XGUB(x,g,u,b)	(x), (b),(u), (g), 0, 0
#define  MANACOST_GUB(  g,u,b)	MANACOST_XGUB(0,g,u,b)

// 3-color shard, post-Khans of Tarkir order
#define MANACOST_XRWB(x,r,w,b)	(x), (b), 0, 0, (r), (w)
#define  MANACOST_RWB(  r,w,b)	MANACOST_XRWB(0,r,w,b)
#define MANACOST_XGUR(x,g,u,r)	(x), 0,(u), (g), (r), 0
#define  MANACOST_GUR(  g,u,r)	MANACOST_XGUR(0,g,u,r)
#define MANACOST_XWBG(x,w,b,g)	(x), (b), 0, (g), 0, (w)
#define  MANACOST_WBG(  w,b,g)	MANACOST_XWBG(0,w,b,g)
#define MANACOST_XURW(x,u,r,w)	(x), 0, (u), 0, (r), (w)
#define  MANACOST_URW(  u,r,w)	MANACOST_XURW(0,u,r,w)
#define MANACOST_XBGU(x,b,g,u)	(x), (b),(u), (g), 0, 0
#define  MANACOST_BGU(  b,g,u)	MANACOST_XBGU(0,b,g,u)

// Needed when a macro expects a single MANACOST macro as an argument.
#define MANACOST6(x,b,u,g,r,w) (x),(b),(u),(g),(r),(w)

// If color is an unknown color_t:
#define MANACOST_CLR(clr,amt)	(clr) == COLOR_COLORLESS ? (amt) : 0,	(clr) == COLOR_BLACK ? (amt) : 0,	(clr) == COLOR_BLUE ? (amt) : 0,	\
								(clr) == COLOR_GREEN ? (amt) : 0,		(clr) == COLOR_RED ? (amt) : 0,		(clr) == COLOR_WHITE ? (amt) : 0

// These checks are used *everywhere* and are far too verbose.
// The arguments are deliberately not parenthesized, so they're more likely to elicit compilation errors if misused.
#define CAN_ACTIVATE0(player, card)				(can_use_activated_abilities(player, card) && has_mana_for_activated_ability(player, card, MANACOST_X(0)))
#define CAN_ACTIVATE(player, card, manacost)	(can_use_activated_abilities(player, card) && has_mana_for_activated_ability(player, card, manacost))
#define CAN_TAP(player, card)					(!is_tapped(player, card) && !is_animated_and_sick(player, card))
#define CAN_TAP_FOR_MANA(player, card)			(CAN_TAP(player, card) && can_produce_mana(player, card))

#define IS_CASTING(player, card, event)	(event == EVENT_CAN_CAST || (event == EVENT_CAST_SPELL && affect_me(player, card)) || event == EVENT_RESOLVE_SPELL || event == EVENT_CAN_CHANGE_TARGET || event == EVENT_CHANGE_TARGET)
#define IS_ACTIVATING(event)			(event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE || event == EVENT_RESOLVE_ACTIVATION)
#define IS_ACTIVATING_FROM_HAND(event)	(event == EVENT_CAN_ACTIVATE_FROM_HAND || event == EVENT_ACTIVATE_FROM_HAND || event == EVENT_RESOLVE_ACTIVATION_FROM_HAND)
#define IS_CASTING_FROM_GRAVE(event)	(event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS)
#define IS_GAA_EVENT(event)				(IS_ACTIVATING(event) || event == EVENT_CLEANUP)
#define IS_GS_EVENT(player, card, event)		(IS_CASTING(player, card, event) || event == EVENT_CHANGE_TARGET || event == EVENT_CAN_CHANGE_TARGET)
#define IS_AURA_EVENT(player, card, event)		(IS_GS_EVENT(player, card, event) ||  event == EVENT_CAN_MOVE_AURA || event == EVENT_MOVE_AURA || event == EVENT_RESOLVE_MOVING_AURA || event == EVENT_POWER || event == EVENT_TOUGHNESS || event == EVENT_CHANGE_TYPE || event == EVENT_ABILITIES || event == EVENT_SET_COLOR || event == EVENT_GET_SELECTED_CARD || event == EVENT_STATIC_EFFECTS)
#define IS_DDBM_EVENT(event)			(event == EVENT_DEAL_DAMAGE || event == EVENT_GRAVEYARD_FROM_PLAY || trigger_condition == TRIGGER_DEAL_DAMAGE || event == EVENT_CHANGE_TYPE)
#define IS_SHADE_EVENT(event)			(IS_ACTIVATING(event) || event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
#define IS_GAB_EVENT(event)			(event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS || event == EVENT_RESOLVE_ACTIVATED_GRAVEYARD_ABILITY || event == EVENT_RETURN_TO_PLAY_FROM_GRAVE_MODIFIED)

int vscnprintf(char *buf, size_t size, const char* fmt, va_list args);
int scnprintf(char * buf, size_t size, const char* fmt, ...);

#define DIALOG(player, card, event...)	dialog_impl(player, card, event, NULL, NULL, NULL, NULL)
  /* Usage:
   * DIALOG(player, card, event,
   *        [any number of options and their arguments]
   *        "Choice 1", legality_1, ai_priority_1,
   *        "Choice 2", legality_2, ai_priority_2,
   *        ...
   *        "Choice 74", legality_74, ai_priority_74);
   *
   * player/card should always be the player/card of the calling card, and event the calling event.
   *
   * Handles EVENT_CAN_CAST, EVENT_CAST_SPELL, EVENT_RESOLVE_SPELL;
   * and EVENT_CAN_ACTIVATE, EVENT_ACTIVATE, and EVENT_RESOLVE_ACTIVATION.
   * You most likely only want to use it for one of the two sets; so just calling DIALOG() at the start of a function without checking event is probably wrong.
   *
   * In EVENT_CAN_CAST and EVENT_CAN_ACTIVATE, this returns 1 if there's at least one legal option (and, if it's being chosen by the AI, its priority is 1 or
   * higher), or else 0.
   *
   * In EVENT_CAST_SPELL and EVENT_ACTIVATE, this displays the dialog, using the option with the highest AI priority for ai_choice.  It'll set spell_fizzled=1
   * and return 0 if no option is legal or the player chooses "Cancel" (which is added by default).  Otherwise, it returns the index of the chosen choice, with
   * the first choice being 1.  (It also stores the choice in BYTE0 of get_card_instance(player, card)->info_slot, so you shouldn't set anything else there; you
   * shouldn't need to inspect it directly, though.  Other bytes in info_slot are untouched, though BYTE1 will be used also if DLG_CHOOSE_TWO below is set.)
   *
   * In EVENT_RESOLVE_SPELL and EVENT_RESOLVE_ACTIVATION, just returns the choice given before (and stored in info_slot).  You could also inspect info_slot
   * directly, but be aware that bytes in it not specified as changing won't have changed - so you want instance->info_slot && 0x000000FF for the normal choice
   * and, if DLG_CHOOSE_TWO is given, (instance->info_slot & 0x0000FF00)>>8 for the second choice.  Calling this again is easier.
   *
   * Options that can be given in "[any number of options and their arguments]":
   *
   * DLG_RANDOM - If more than one choice with ai_priority > 0 is legal, then makes a weighted random choice among them.
   *              E.g., with ai_priority_1 == 5, ai_priority_2 = -1, ai_priority_3 = 2, ai_priority_4 = 7, there is a 5 out of 14 (5+2+7) chance of choosing
   *              option 1; a 2 out of 14 chance of choosing option 3, and a 7 out of 14 chance of choosing option 3.  Option 2 is never chosen, since its
   *              priority is 0 or below.
   *              If there are no legal choices with priority 1 or higher (and it got here anyway, instead of returning false in EVENT_CAN_CAST), always choose
   *              the highest priority.
   *              If an option has a priority of 1 000 000 or higher, always choose that one.  (It still makes sense to use DLG_RANDOM with such an option; it
   *              might not be legal, or DLG_CHOOSE_TWO below might also be given.)
   *              If this option isn't given, choose the choice with the highest ai_priority.
   *
   * DLG_RANDOM_NO_SAVE - As DLG_RANDOM, but doesn't save the choice during speculation.  Appropriate if the choice depends on a random event.
   *
   * DLG_NO_CANCEL - No "Cancel" option is added to the end.  Also allows the dialog to be displayed if there are no choices, just header text.
   *
   * DLG_OMIT_ILLEGAL - Don't display illegal options at all, instead of greying them out.  The returned value always corresponds to the options given as
   *                    arguments, even if some of them weren't displayed.  Probably shouldn't be set unless there's a specific reason not to display an option,
   *                    and instead add a setting in config.txt so end-users can choose the default on their own.
   *
   * DLG_CHOOSE_TWO(&second_choice) - After the first choice is made, make that choice illegal and prompt for a second choice.  Return its value in
   *                                  second_choice, and store it BYTE1 of info_slot.
   *
   * DLG_SORT_RESULTS - if DLG_CHOOSE_TWO is given and the second option chosen has a lower index than the first, swap them when returning the results.  For
   *                    example, with options "Choice_A", "Choice B", "Choice C", if the player picks "Choice C" then "Choice B", return 2 and put 3 in
   *                    second_choice, just as if he'd picked "Choice B" then "Choice C".
   *
   * DLG_FULLCARD(fullcard_player, fullcard_card) - show a specific card in the left half of the dialog.  If not given, this is player/card.
   *
   * DLG_FULLCARD_ID(internal_card_id) - Shows a card with the given internal card id for the fullcard, instead of an existing card in-play/in-hand/on-stack.
   *
   * DLG_FULLCARD_CSVID(csv_id) - Just like DLG_FULLCARD_ID, except use a csv id instead of an internal card id.  DLG_FULLCARD_ID is more efficient.
   *
   * DLG_SMALLCARD(smallcard_player, smallcard_card) - show a small card in the lower right corner of the dialog.  If not given, nothing is shown.
   *
   * DLG_SMALLCARD_ID(internal_card_id) - Shows a card with the given internal card id for the smallcard, instead of an existing card in-play/in-hand/on-stack.
   *
   * DLG_SMALLCARD_CSVID(csv_id) - Just like DLG_SMALLCARD_ID, except use a csv id instead of an internal card id.  DLG_SMALLCARD_ID is more efficient.
   *
   * DLG_WHO_CHOOSES(choosing_player) - choosing_player picks the choice instead of player.
   *
   * DLG_HEADER(header_txt) - Display header_txt before the choices.
   *
   * DLG_MSG(header_txt) - Equivalent to DLG_NO_STORAGE, DLG_NO_CANCEL, and DLG_HEADER(header_txt).
   *
   * DLG_NO_STORAGE - Always display the dialog in this call, as if event were EVENT_CAST_SPELL or EVENT_CAN_ACTIVATE.  (event must be still one of the six
   *                  normally-handled events, though.)  Don't store the result in (player,card)->info_slot, and don't set spell_fizzled=1 if cancelled.  Avoid
   *                  passing this after any choices.
   *
   * DLG_STORE_IN(location) - Store the choice in location, an unsigned char*, during EVENT_CAST_SPELL/EVENT_ACTIVATE instead of BYTE0(instance->info_slot); and
   *                          retrieve it from there during EVENT_RESOLVE_SPELL/EVENT_RESOLVE_ACTIVATION.  If DLG_CHOOSE_TWO() is also set, store its result in
   *                          ((unsigned char*)location) + 1.
   *
   * DLG_MODE - Store the choice in instance->mode instead of BYTE0(instance->info_slot).
   *
   * DLG_AUTOCHOOSE_IF_1 - If only one choice is legal, choose it automatically and don't display a dialog.  Ignored for the AI or if DLG_CHOOSE_TWO.
   *
   * DLG_NO_DISPLAY_FOR_AI - If who_chooses is the AI, don't display the dialog.
   *
   * DLG_PLANESWALKER - Add another int argument after each choice's ai_priority for the choice's loyalty cost.  If fewer than that many counters are on the
   *                    card, the choice is flagged illegal (in addition to the normal legality check); and planeswalker() will add or remove that many counters
   *                    if it's chosen and spell_fizzled != 1.  Stores in SBYTE1 of targets[9].player.
   *
   * DLG_MANA(MANACOST_*(...)) - This option is placed after a ["Text", legality, priority] triplet (or a ["Text", legality, priority, loyalty] quadruplet, if
   *                             DLG_PLANESWALKER is set).  In addition to the usual legality check, player must have the specified amount of mana available
   *                             during EVENT_CAN_CAST or EVENT_CAN_ACTIVATE for this choice to be legal; and in EVENT_CAST_SPELL or EVENT_ACTIVATE, this amount
   *                             is charged if this choice is picked.  Declining to pay the mana sets spell_fizzled = 1 and returns 0 from DIALOG().  For
   *                             EVENT_CAN_ACTIVATE and EVENT_ACTIVATE, (player,card) is passed to has_mana_for_activated_ability() /
   *                             charge_mana_for_activated_ability().  x_value will contain the amount of mana paid if one of the mana costs is below zero.
   *
   *                             If DLG_WHO_CHOOSES(choosing_player) is also set, it's still player's mana that's checked and charged, not choosing_player's.
   *
   *                             DLG_CHOOSE_TWO() is only partially supported, and it's probably a bad idea.  If set, mana requirements aren't added together to
   *                             see whether DIALOG() as a whole is legal during EVENT_CAN_CAST and EVENT_CAN_ACTIVATE, but they are for charging when the
   *                             choices have been made in EVENT_CAST_SPELL and EVENT_ACTIVATE.  It's also unsafe to use a <0 cost (to charge {X}), though might
   *                             be doable if exactly one option has an {X}.
   *
   * DLG_MANA6(x,b,u,g,r,w) - Just like DLG_MANA, but specifies the 6 mana costs explicitly instead of using a MANACOST macro.
   *
   * DLG_TARGET(td, prompt) - This option is placed after a ["Text", legality, priority] triplet (or a ["Text", legality, priority, loyalty] quadruplet, if
   *                          DLG_PLANESWALKER is set).  In addition to the usual legality check, can_target(td) must return true during EVENT_CAN_CAST or
   *                          EVENT_CAN_ACTIVATE for this choice to be legal; in EVENT_CAST_SPELL or EVENT_ACTIVATE, (player,card)'s number of targets is set to
   *                          0 and pick_target(td, prompt) is called, setting choice to 0 if targetting is cancelled; and in EVENT_RESOLVE_SPELL or
   *                          EVENT_RESOLVE_ACTIVATION, choice is set to 0 if valid_target(td) fails.
   *
   *                          Unless the loyalty cost for an option is set to 999, an activated mana cost will always be charged.  The amount is usually 0, of
   *                          course, but it can be overridden by DLG_MANA() or increased by activated ability cost increasers.
   *
   *                          If DLG_WHO_CHOOSES(choosing_playre) is also set, td.who_chooses should be manually set by the caller as well (if appropriate).
   *
   *                          This doesn't work with DLG_CHOOSE_TWO().
   *
   * DLG_LITERAL_TARGET(td, prompt) - As per DLG_TARGET, but prompt is used verbatim instead of loading from Text.res.
   *
   * DLG_TAP - Placed after an option triplet/quadruplet.  Calling card must be able to tap for this choice to be legal, and it does so during EVENT_ACTIVATE
   *           (or EVENT_CAST_SPELL, though this option makes little sense in that case).
   *
   * DLG_99 - Placed after an option triplet/quadruplet.  If this option is legal during EVENT_CAN_CAST/EVENT_CAN_ACTIVATE, DIALOG() returns 99 instead of 1.
   *          If DLG_CHOOSE_TWO is also set, then only one legal option needs DLG_99 for DIALOG() as a whole to return 99.
   *
   * DLG_NO_OP - Does nothing.  May be used as an alternative to another argumentless option, e.g. (should_tap ? DLG_TAP : DLG_NO_OP).
   */

// Implementation details - do not use directly
int dialog_impl(int player, int card, event_t event, ...);
typedef enum
{
#define DLGIMPL						"\x01"
  DLGIMPL_CH						=0x01,
#define DLG_RANDOM			DLGIMPL	"\x02"
  DLGIMPL_RANDOM_CH					=0x02,
#define DLG_NO_CANCEL		DLGIMPL	"\x03"
  DLGIMPL_NO_CANCEL_CH				=0x03,
#define DLG_OMIT_ILLEGAL	DLGIMPL	"\x04"
  DLGIMPL_OMIT_ILLEGAL_CH			=0x04,
#define DLG_CHOOSE_TWO(loc)	DLGIMPL	"\x05", (loc)
  DLGIMPL_CHOOSE_TWO_CH				=0x05,
#define DLG_FULLCARD(p,c)	DLGIMPL	"\x06", (p), (c)
  DLGIMPL_FULLCARD_CH				=0x06,
#define DLG_SMALLCARD(p,c)	DLGIMPL	"\x07", (p), (c)
  DLGIMPL_SMALLCARD_CH				=0x07,
#define DLG_WHO_CHOOSES(p)	DLGIMPL	"\x08", (p)
  DLGIMPL_WHO_CHOOSES_CH			=0x08,
#define DLG_HEADER(t)		DLGIMPL	"\x09", (t)
  DLGIMPL_HEADER_CH					=0x09,
#define DLG_MSG(t)			DLG_HEADER(t), DLG_NO_STORAGE, DLG_NO_CANCEL
#define DLG_FULLCARD_ID(i)	DLGIMPL	"\x0A", (i)
  DLGIMPL_FULLCARD_ID_CH			=0x0A,
#define DLG_FULLCARD_CSVID(i)	DLGIMPL	"\x0B", (i)
  DLGIMPL_FULLCARD_CSVID_CH			=0x0B,
#define DLG_NO_STORAGE		DLGIMPL	"\x0C"
  DLGIMPL_NO_STORAGE_CH				=0x0C,
#define DLG_SORT_RESULTS	DLGIMPL	"\x0D"
  DLGIMPL_SORT_RESULTS_CH			=0x0D,
#define DLG_AUTOCHOOSE_IF_1	DLGIMPL	"\x0E"
  DLGIMPL_AUTOCHOOSE_IF_1_CH		=0x0E,
#define DLG_PLANESWALKER	DLGIMPL	"\x0F"
  DLGIMPL_PLANESWALKER_CH			=0x0F,
#define DLG_MANA(x)			DLG_MANA6(x)
#define DLG_MANA6(x,b,u,g,r,w)	DLGIMPL	"\x10", (x), (b), (u), (g), (r), (w)
  DLGIMPL_MANA_CH					=0x10,
#define DLG_SMALLCARD_ID(i)	DLGIMPL	"\x11", (i)
  DLGIMPL_SMALLCARD_ID_CH			=0x11,
#define DLG_SMALLCARD_CSVID(i)	DLGIMPL	"\x12", (i)
  DLGIMPL_SMALLCARD_CSVID_CH		=0x12,
#define DLG_STORE_IN(p)		DLGIMPL	"\x13", (p)
  DLGIMPL_STORE_IN_CH				=0x13,
#define DLG_TARGET(td, prompt)	DLGIMPL	"\x14", (td), (prompt)
  DLGIMPL_TARGET_CH					=0x14,
#define DLG_TAP				DLGIMPL	"\x15"
  DLGIMPL_TAP_CH					=0x15,
#define DLG_NO_DISPLAY_FOR_AI	DLGIMPL	"\x16"
  DLGIMPL_NO_DISPLAY_FOR_AI_CH		=0x16,
#define DLG_NO_OP			DLGIMPL	"\x17"
  DLGIMPL_NO_OP_CH					=0x17,
#define DLG_LITERAL_TARGET(td, prompt)	DLGIMPL	"\x18", (td), (prompt)
  DLGIMPL_LITERAL_TARGET_CH			=0x18,
#define DLG_99				DLGIMPL	"\x19"
  DLGIMPL_99_CH						=0x19,
#define DLG_RANDOM_NO_SAVE	DLGIMPL	"\x1A"
  DLGIMPL_RANDOM_NO_SAVE_CH			=0x1A,
#define DLG_MODE				DLGIMPL	"\x1B"
  DLGIMPL_MODE = 0x1B,
} DlgImplCh;

// C interface to std::set<void*>
typedef struct SetVoidptr_t* SetVoidptr;
int SetVoidptr_insert(SetVoidptr* s, void* val);	// Inserts val into the set described by s, creating the set first if *s is NULL.  Returns nonzero if val was inserted.

// C interface to std::sort
void sort_ArrayConstCharPtr(const char** arr, int num_elements);	// In-place textual sort on a num_elements-length array of const char*.

// C Interface to std::unordered_map<int, int>
typedef struct UnorderedMapIntInt_t* UnorderedMapIntInt;
int* UnorderedMapIntInt_fetch(UnorderedMapIntInt* m, int key);	// Returns a pointer to the value for key in the map described by m.  If key isn't in the map, returns NULL.
int* UnorderedMapIntInt_set(UnorderedMapIntInt* m, int key);	// Returns a pointer to the value for key in the map described by m, creating the map first if *m is NULL.  If key isn't in the map, inserts it first.
void UnorderedMapIntInt_delete(UnorderedMapIntInt* m);	// Destroys the map described by m.

/* Interfaces recovered from October 2022 DWARF. */
const char *not_indestructible(int who_chooses, int player, int card, int source_player, int source_card);
color_test_t basic_subtype_to_color_test(subtype_t subtype);
int blossoming_calm_effect(int player, int card, event_t event);
int bonus_round_legacy(int player, int card, event_t event);
int can_legally_target(int targeting_player, int targeting_card, target_t *targeted);
int cast_counter_triggered_ability(int player, int card, int target_pos);
int choose_player(int player, int card, int preferred_controller, int allow_cancel);
int destroy_target_blocking_creature_at_end_of_combat(int player, int card, event_t event);
int doublecast_legacy(int player, int card, event_t event);
int doublecast_legacy_mana_value_2_or_less(int player, int card, event_t event);
int effect_must_attack_on_next_combat(int player, int card, event_t event);
int garruk_cursed_huntsman_emblem(int player, int card, event_t event);
int get_aftermath(int player, int card);
int how_much_life_can_i_pay(int player);
int insist_until_eot(int player, int card, event_t event);
int jared_carthalion_effect(int player, int card, event_t event);
int jumpstart(int player, int card, event_t event, int id);
int life_total_can_change(int player);
int prosperity_legacy(int player, int card, event_t event);
int put_this_on_top_of_owners_library_at_end_of_combat(int player, int card, event_t event);
int special_count_zone(int player, const int *zone, test_definition_t *this_test);
int spiteful_sliver_legacy(int player, int card, event_t event);
int target_becomes_enchantentment_loses_ablilities(int player, int card, event_t event);
int taunt_force_attack(int player, int card, event_t event);
int triplecast_legacy_mana_value_2_or_less(int player, int card, event_t event);
int triskelion_like_creature(int player, int card, event_t event, int amount_of_starting_counters,
                             int c, int b, int u, int g, int r, int w);
extern const unsigned char lc_unaccent_map[256];
extern const int txtfx_not_found;
int txtfx(int player, int card, event_t event, card_id_t marker);
keyword_t color_to_protection(color_t color);
void adventure_transform(int player, int card, int csvid);
void mdfc_transform(int player, int card, int csvid);
void true_transform_to_csvid(int player, int card, int csvid);
#define IS_MELDED(csvid) ((csvid) == CARD_ID_BRISELA_VOICE_OF_NIGHTMARES || \
                          (csvid) == CARD_ID_CHITTERING_HOST || \
                          (csvid) == CARD_ID_HANWEIR_THE_WRITHING_TOWNSHIP)
void unmeld(int csvid, int *csvida, int *csvidb);

/* Interfaces recovered from October 2022 DWARF. */
int aftermath(int player, int card, event_t event, int colorless, int black, int blue, int green,
              int red, int white, int interrupt);
int card_copper_tablet(int player, int card, event_t event);
int card_decompose(int player, int card, event_t event);
int card_excoriate(int player, int card, event_t event);
int card_undo(int player, int card, event_t event);
int create_card_name_legacy_unattached(int player, int card, int id);
int deflect_multi_targets(int player, int card, event_t event, target_definition_t *td);
int deflect_one_target(int player, int card, event_t event, target_definition_t *td);
int enrage(int player, int card, event_t event);
int escape_spell(int player, int g_pos);
int exiledby_count_cmcs(int player, int card, int owned_by);
int fx_change_landtype(int player, int card, event_t event);
int gain_control_until_eot_haste(int player, int card, int t_player, int t_card);
int gain_control_until_eoyt(int player, int card, int t_player, int t_card);
int liutenant(int player);
int nemesis_freespell(int player, int card, int event);
int owner_of_obliviated_card(int player, int card);
int rebound(int player, int card);
int soul_burn_legacy(int player, int card, event_t event);
int source_damage_prevented(int player, int card, event_t event);
int source_deals_double_damage(int player, int card, event_t event);
int words_in_name(int player, int card);
void investigate(int player, int card, int t_player);
void nobody_can_attack_this_turn_and_next_turn(int player, int card, int t_player);
void store_num_colors_paid_in_eot_toughness0(int player, int card, event_t event);

/* Existing implementations exposed to match October 2022 shared linkage. */
int reinforce(int player, int card, event_t event, int amount_counter, int colorless, int black,
              int blue, int green, int red, int white);
void pump_when_blocked(int player, int card, event_t event, int pow_plus, int tou_plus,
                       int ability);
int real_play_spell_for_free(int player, int card, int special_flags);

/* Interfaces recovered from October 2022 DWARF. */
const char *get_color_text(int player, char *buffer, int clr);
const char *target_has_2_word_name(int who_chooses, int player, int card, int targeting_player,
                             int targeting_card);
int card_aether_chaser(int player, int card, event_t event);
int card_ajanis_pridemate(int player, int card, event_t event);
int card_archaeomancer(int player, int card, event_t event);
int card_carrion(int player, int card, event_t event);
int card_demolish(int player, int card, event_t event);
int card_into_the_void(int player, int card, event_t event);
int card_megrim(int player, int card, event_t event);
int card_morbid_plunder(int player, int card, event_t event);
int card_murder2(int player, int card, event_t event);
int card_noose_constrictor(int player, int card, event_t event);
int card_sandblast(int player, int card, event_t event);
int card_talas_explorer(int player, int card, event_t event);
int card_tangle_angler(int player, int card, event_t event);
int card_tome_scour(int player, int card, event_t event);
int card_tormods_crypt(int player, int card, event_t event);
int card_trumpet_blast(int player, int card, event_t event);
int card_viridian_acolyte(int player, int card, event_t event);
int escape(int player, int card, event_t event, int colorless, int black, int blue, int green,
           int red, int white, int num_exile);
int player_sacrifices_the_creature_with_highest_power(int player, int card, int t_player);
int yusri_effect(int player, int card, event_t event);
void attached_gets_pt(int player, int card, event_t event, int power, int toughness);
void attached_set_pt(int player, int card, event_t event, int power, int toughness);
void disabling_aura_ai(int player, int card, event_t event);
void get_protection_source(int8_t can_return_dmg, int *eff_acc, int *eff_ac);
void kill_target0(int player, int card, kill_t kill_mode);
void misc_protection(int player, int card, event_t event);
void multi_x_spell(int player, int card, event_t event, int num_x);
void negate_combat_damage_this_turn_to(int player, int card, int t_player, int t_card,
                                       int alternate_legacy_text_number);

/* Interfaces recovered from October 2022 DWARF. */
int charge_mana_from_id_minus_two(int player, int card, event_t event, int csvid);

/* Interfaces recovered from October 2022 DWARF. */
const char *black_damage_source(int who_chooses, int player, int card, int targeting_player,
                          int targeting_card);
const char *blue_damage_source(int who_chooses, int player, int card, int targeting_player,
                         int targeting_card);
const char *green_damage_source(int who_chooses, int player, int card, int targeting_player,
                          int targeting_card);
const char *red_damage_source(int who_chooses, int player, int card, int targeting_player,
                        int targeting_card);
const char *white_damage_source(int who_chooses, int player, int card, int targeting_player,
                          int targeting_card);
const char *with_shadow(int who_chooses, int player, int card, int source_player, int source_card);
int ability_decompose(int player, int card, event_t event);
int add_a_subtype_permanently(int player, int card, int t_player, int t_card, subtype_t subtype);
int add_a_subtype_until_eot(int player, int card, int t_player, int t_card, subtype_t subtype);
int add_card_to_hand_invisible(int player, int iid);
int adventure(int player, int card, event_t event, int csvid_creature);
int aether_storm_effect(int player, int card, event_t event);
int can_have_counters_placed_on_it(int player, int card);
int card_generic_combat_1_mana_producing_creature(int player, int card, event_t event);
int card_outland_boar(int player, int card, event_t event);
int card_return_to_nature(int player, int card, event_t event);
int card_steppe_lynx(int player, int card, event_t event);
int check_for_death_trigger_removal(int player, int card);
int cmc_not_in_array(int iid, intptr_t arrptr, int player, int card);
int count_basic_lands(int player, int subtype);
int count_creatures_with_p1_p1_counter(int player);
int count_iid_in_rfg(int player, int iid);
int count_permanents_you_control_but_you_dont_own(int player, int type);
int dfc_back_to_front(int csvid);
int dfc_front_to_back(int csvid);
int dread_charge_effect(int player, int card, event_t event);
int effect_squallmonger(int player, int card, event_t event);
int effect_warmonger(int player, int card, event_t event);
int enchanted_land_is_basic_land_type(int player, int card, event_t event, subtype_t subtype,
                                      int hackable, target_definition_t *td);
int etb_tapped_indestructible_land(int player, int card, event_t event);
int extra_combat_effect(int player, int card, event_t event, int untap,
                        test_definition_t *this_test, int can_repeat);
int generic_adventurer(int player, int card, event_t event, int priority_creature,
                       int priority_adventure, int csvid_adventure);
int get_toughness_sum(int player);
int gnr_locket(int player, int card, event_t event);
int grafdiggers_cages(int player, type_t type, tutor_from_t from);
int has_an_activated_ability(iid_t iid);
int helper_for_carrion_like_effects(int p, int c, int mode, int modifier_for_instant_sorceries);
int mana_doublers(int player, type_t type);
int mdfc_back(int player, int card, event_t event);
int mdfc_back_etb_tapped_land(int player, int card, event_t event);
int mdfc_back_land(int player, int card, event_t event);
int mdfc_front(int player, int card, event_t event);
int mdfc_front_conditional(int player, int card, event_t event, int can_play_front);
int mdfc_front_land(int player, int card, event_t event);
int mdfc_front_suppress_charging_mana(int player, int card, event_t event);
int notion_thief_effect(int player, int card, event_t event);
int one_or_more_p1_p1_counters_are_putted_on_me(int player, int card, event_t event);
int plain_mana_producer(int player, int card, event_t event);
int plain_mana_producer_tapped(int player, int card, event_t event);
int play_card_from_adventure(int player, int t_player, int iid);
int ris_legacy(int player, int card, event_t event);
int split_card_with_fuse(int player, int card, event_t event, int id_first_half,
                         int can_play_first_half, int priority_first_half, int id_second_half,
                         int can_play_second_half, int priority_second_half);
int split_cards_id_table(int csvid, int half_played);
#ifndef SHANDALAR
/* Native inline helper returns the first-half ID or -1, not a Boolean. */
inline int is_split_card(int csvid)
{
  return split_cards_id_table(csvid, 1);
}
#endif

int test_not_in_array(int iid, intptr_t arrptr, int player, int card);
int thriving_land(int player, int card, event_t event);
int time_of_ice_effect(int player, int card, event_t event);
int triome(int player, int card, event_t event);
int undying_legacy(int player, int card, event_t event);
int vos_legacy(int player, int card, event_t event);
void attached_is_additional_color(int player, int card, event_t event, color_test_t color);
void attached_is_additional_subtype(int player, int card, event_t event, subtype_t subtype);
void attached_is_forced_color(int player, int card, event_t event, color_test_t color);
void attached_is_forced_subtype(int player, int card, event_t event, subtype_t subtype);
void copy_all_tokens_both_players(int player, int card, int type, test_definition_t *test);
void dat_ability(int player, int card, event_t event, declare_attackers_trigger_t mode,
                 int skip_store_attackers);
void disable_attached(int player, int card, event_t event, int disabling_mode);
void protection_from_everything(int player, int card, event_t event);
void purge_add_force_a_subtype_permanently_legacy(int player, int card, int mode);
void remove_abilities(int player, int card, event_t event, ability_loss_t mode);
void set_base_pt(int newval);
void set_characteristic_pt(int newval);
void soi_need_subtype_land(int player, int card, event_t event, subtype_t subtype, subtype_t sub2);
void undeclare_attacker(int player, int card);
void ward_discard(int player, int card, event_t event);
void ward_granted(int player, int card, event_t event, int t_player, int t_card, type_t type,
                  subtype_t subtype, int flags, int cless, int black, int blue, int green, int red,
                  int white, int life_to_pay);
void ward_life(int player, int card, event_t event, int life_to_pay);
void ward_mana(int player, int card, event_t event, int cless, int black, int blue, int green,
               int red, int white);
void ward_multidiscard(int player, int card, event_t event, int number_to_discard);

typedef enum {
  WARD_0 = 0,
  WARD_DISCARD = 1 << 0,
  WARD_GRANTED_EXLUDE_SOURCE = 1 << 1
} ward_modes_t;

/* Interfaces recovered from October 2022 DWARF. */
int not_marked(int iid, intptr_t markedptr, int player, int card);
int pump_until_eot_merge_previous_alt(int player, int card, int t_player, int t_card, int power,
                                      int toughness, int alternate_txt);
int tiana_effect(int player, int card, event_t event);
void attached_gets_kw(int player, int card, event_t event, keyword_t keyword,
                      sp_keyword_t sp_keyword);

/* October 2022 source-aware counter interface; engine trigger migration is pending. */
extern int counters_added_type;


/* Interfaces recovered from October 2022 DWARF. */
int create_legacy_activate_for_opponent(int player, int card, CardFunction func_ptr, int t_player,
                                        int t_card);
int dovin_grand_arbiter_legacy(int player, int card, event_t event);
int find_attached_legacy_effect_not_full(int player, int card, CardFunction func_ptr,
                                         int target_player_id, int target_card);
int find_legacy_effect(int player, int card, CardFunction func_ptr);
int has_reminder_text(int player, int card);
int saga(int player, int card, event_t event, int chapters);
int tempered_sliver_legacy(int player, int card, event_t event);
void riot(int player, int card, event_t event);
void when_another_permanent_dies_add_counters_on_this(int player, int card, event_t event,
                                                      int permanent_type, int counter_type,
                                                      int number_of_counters);

/* Interfaces recovered from October 2022 DWARF. */
int chaos_moon_legacy_odd(int player, int card, event_t event);
int companion_effect(int player, int card, event_t event);
int damage_controller_and_you(int player, int card, event_t event);
int destroy_unless_pay_2(int player, int card, event_t event);
int explore(int player, int card, event_t event);
int gain_2_life_unless_they_pay_2(int player, int card, event_t event);
int get_power_sum_of_untapped_creatures(int player);
int glass_asp_legacy(int player, int card, event_t event);
int lose_2_life_unless_pay_2(int player, int card, event_t event);
int sabertooth_cobra_legacy(int player, int card, event_t event);
void bellowing_fiend_effect(intptr_t player, intptr_t card, int t_player, int t_card);
void death_charmer_effect(intptr_t player, intptr_t card, int t_player, int t_card);
void do_multicascade(int player, int card, int override, int amount);
void multicascade(int player, int card, event_t event, int amount);
void plague_fiend_effect(intptr_t player, intptr_t card, int t_player, int t_card);
void soul_charmer_effect(intptr_t player, intptr_t card, int t_player, int t_card);
void warp_world_effect(int player, int card, int t_player, int tutor_rest);


/* Focused October 2022 flag helper interfaces. */
void enters_the_battlefield_with_counters_fn(int player, int card, event_t event, counter_t type,
                                             CardPairFunction fn);
void put_into_play_transformed(int player, int card);

/* Interfaces recovered from October 2022 DWARF. */
int card_deeproot_champion(int player, int card, event_t event);
int effect_flame_fusillade(int player, int card, event_t event);
int the_mirari_conjecture_legacy(int player, int card, event_t event);
void magecraft_trigger(int controller_of_trigger, event_t event, int trigger_mode, type_t type,
                       test_definition_t *test, int triggering_player, int triggering_card);

/* Interfaces recovered from October 2022 DWARF. */
int adapt(int player, int card, event_t event, int number, int cl, int b, int u, int g, int r,
          int w);
int count_rfg_by_type(int player, int type);
int ee_legacy(int player, int card, event_t event);

/* Existing Monarch helpers: public in the October 2022 symbols. */
int who_is_the_monarch(void);
void you_become_the_monarch(int player);

/* October 2022 source-aware counter removal interfaces. */



/* Interfaces recovered from October 2022 DWARF. */
void minus_proliferate_auto_single_permanent_or_player(int player, int card, int p, int c);
void quarry_hauler_helper(int player, int card, int t_player, int t_card);

/* Interfaces recovered from October 2022 DWARF. */
int animate_self_remove_type(int player, int card, int pow, int tgh, type_t types_to_remove,
                             keyword_t kws_to_add, sp_keyword_t sp_kws_to_add, color_test_t color,
                             int permanent);
int animate_self_to_artifact_creature(int player, int card, int pow, int tgh, keyword_t kws_to_add,
                                      sp_keyword_t sp_kws_to_add, color_test_t color,
                                      int permanent);

/* Existing Suspend helper: public in October 2022. */
int suspend_only(int player, int card, event_t event, int turns, int colorless, int black, int blue,
                 int green, int red, int white);

/* Interfaces recovered from October 2022 DWARF. */
int card_replenish(int player, int card, event_t event);

/* Recovered by-value pair-return helper. */
target_t find_repeat_legacy_effect_alt(int player, int card, CardFunction func_ptr,
                                       int target_player_id, int target_card,
                                       int alternate_legacy_text, int whose_control);

/* Interfaces recovered from October 2022 DWARF. */
void make_txtfx(int player, int card, CardFunction fxfn, card_id_t marker, int val);

/* October 2022 split-card interface. */
int generic_split_card(int player, int card, event_t event, int id_first_half,
                            int can_play_first_half, int priority_first_half, int id_second_half,
                            int can_play_second_half, int priority_second_half);

/* Interfaces recovered from October 2022 DWARF. */
int card_frost_breath(int player, int card, event_t event);
int hybrid_split_card(int player, int card, event_t event, int card_id_first_half,
                      int can_play_first_half, int priority_first_half, int id_second_half,
                      int can_play_second_half, int priority_second_half);

/* Focused October 2022 shared helpers. */
void amass(int player, int card, int amount);
int basic_landcycling(int player, int card, event_t event, int cless, int black, int blue,
                           int green, int red, int white);
int locate_edh_card(int player);
int card_hungry_hungry_heifer(int player, int card, event_t event);
int commander_enters_the_battlefield(int edh_player, int edh_card, int commander_player, int commander_card, int commander_code);
void game_startup(void);

/* Interfaces recovered from October 2022 DWARF. */
int get_commander_id(int player, int commander_code);
int get_commander_storm_count(int player);
int put_all_commanders_from_command_zone_to(int player, int where, int *rv);
void put_commander_in_the_command_zone_from_play(int player, int card);

/* Existing Drawcardlib APIs used by recovered card predicates. */
__attribute__((dllimport)) const Rarities *get_rarity(int csvid);
__attribute__((dllimport)) const Watermark *get_watermarks(void);
__attribute__((dllimport)) border_t get_border_color(uint32_t csvid);

/* Interfaces recovered from October 2022 DWARF. */
const char *target_has_black_border(int who_chooses, int player, int card, int targeting_player,
                              int targeting_card);
const char *target_has_silver_border(int who_chooses, int player, int card, int targeting_player,
                               int targeting_card);
int test_has_border_val(int iid, intptr_t val, int player, int card);

/* Recovered October 2022 Surveil helper. */
void surveil(int player, int number);

/* Interfaces recovered from October 2022 DWARF. */
int counter_activated_ability_resolve_unless_pay_x(int player, int card, target_definition_t *td,
                                                   int target_num, int x);

/* Recovered alternate-text keyword pump. */
int pump_ability_until_eot_no_repeat_alt(int player, int card, int t_player, int t_card,
                                         int ability, int sp_ability,
                                         int alternate_legacy_text_number);

/* October 2022 card_counts column names. */
enum {
  CCOUNTS_ANCIENT_GREENWARDEN = 1,
  CCOUNTS_PANHARMONICON = 2,
  CCOUNTS_NABAN_ITERATION = 3,
  CCOUNTS_YAROK_THE_DESECRATED = 4,
  CCOUNTS_TEYSA_KARLOV = 5,
  CCOUNTS_SANCTUM_OF_ALL = 6
};

/* October 2022 per-player card-count cache (14 bytes). */
extern uint8_t card_counts[2][7];

/* October 2022 five-argument leaves-play dispatcher. */
int leaves_play(int player, int card, event_t event, int can_be_suppressed,
                     int can_be_duplicated);

/* Interfaces recovered from October 2022 DWARF. */
int attached_leaves_play(int triggering_player, int triggering_card, event_t event,
                         int can_be_suppressed, int can_be_duplicated);
int attached_leaves_play_mode(int triggering_player, int triggering_card, event_t event,
                              resolve_trigger_t mode, int can_be_suppressed, int can_be_duplicated);
int end_the_turn(int player, int card, event_t event);
int isareth_legacy(int player, int card, event_t event);
int other_leaves_play_mode(int triggering_player, int triggering_card, int t_player, int t_card,
                           event_t event, resolve_trigger_t mode, int can_be_suppressed,
                           int can_be_duplicated);
int rushed_rebirth_legacy(int player, int card, event_t event);

/* October 2022 interfaces with distinct source-compatible names. */
void cascade(int player, int card, event_t event);
int beginning_of_combat(int player, int card, event_t event, int aff_player);
int other_leaves_play(int triggering_player, int triggering_card, int t_player, int t_card,
                           event_t event, int can_be_suppressed, int can_be_duplicated);

/* Interfaces recovered from October 2022 DWARF. */
int card_disenchant(int player, int card, event_t event);
int new_creature_with_targeted_bestow(int player, int card, event_t event, target_definition_t *td,
                                      int colorless, int black, int blue, int green, int red,
                                      int white, int pow, int tou, int key, int s_key);
int new_generic_creature_with_bestow(int player, int card, event_t event, int colorless, int black,
                                     int blue, int green, int red, int white, int pow, int tou,
                                     int key, int s_key);

/* October 2022 per-player subtype modifiers outside the battlefield. */
extern subtypes_not_in_play_t added_subtypes_not_in_play[2][16];

/* October 2022 player-aware subtype lookup interfaces. */
void get_subtypes_by_csvid(int player, int csvid, reported_subtypes_t *my_subtypes);
int has_subtype_by_id(int player, int id, subtype_t subtype);

/* Interfaces recovered from October 2022 DWARF. */
int add_a_subtype_not_in_play(int player, event_t event, subtype_t subtype);
int force_a_subtype_not_in_play(int player, event_t event, subtype_t subtype);

/* October 2022 subtype comparison. */
int shares_creature_subtype_by_iid(int p0, int c0, int p1, int iid);

/* Interfaces recovered from October 2022 DWARF. */
int zendikon(int player, int card, event_t event, int pow, int tgh, color_test_t cols,
             subtype_t styp, keyword_t kws, sp_keyword_t spkws);

/* Interfaces recovered from October 2022 DWARF. */
int query(int player, int card, iid_t iid, event_query_t quer);

/* October 2022 counter-copy and dies callback interfaces. */

int effect_this_dies(int player, int card, event_t event);

/* Interfaces recovered from October 2022 DWARF. */
int this_is_exiled_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode);
int this_is_sacrificed_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode);

/* October 2022 counter movement and bounded name-exile APIs. */


int lobotomy_effect(int player, int t_player, int csvid, int max, int flags);

/* October 2022 shared token-target predicate. */
const char *target_is_token_too(int who_chooses, int player, int card, int targeting_player,
                                     int targeting_card);

/* October 2022 resource-cache interfaces. */
const char **load_text_nocopy(const char *header, int *num_lines);
const char **load_text_nocopy_from_file(const char *filename, const char *header, int *num_lines);
int load_text(const char *ignored, const char *header);
void fatal(const char *fmt, ...) __attribute__((noreturn));

/* Interfaces recovered from October 2022 DWARF. */
int party_size(int player);

/* Interfaces recovered from October 2022 DWARF. */
int card_bribery(int player, int card, event_t event);
int card_crucible_of_worlds(int player, int card, event_t event);

/* October 2022 dice interfaces; modifier caches reset during recalculation. */
extern int add_to_die_rolls[2];
extern int roll_extra_dice[2];
int network_rand(int player, int upperbound);
void descending_qsort(int number, int *array);
void descending_qsort_on_player(int number, target_t *array);

/* Interfaces recovered from October 2022 DWARF. */
int roll_2d6t_difference(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_d10t(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_d12t(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_d20t(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_d20t_nat(int player, int src_player, int src_card, int tgt_player, int tgt_card,
                  int *natural_result);
int roll_d20t_plus(int player, int plus, int src_player, int src_card, int tgt_player,
                   int tgt_card);
int roll_d4t(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_d6t(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_d8t(int player, int src_player, int src_card, int tgt_player, int tgt_card);
int roll_xd6t(int player, int x, int src_player, int src_card, int tgt_player, int tgt_card);
void roll_2d6t(int player, int src_player, int src_card, int tgt_player, int tgt_card, int *r1,
               int *r2);
#ifndef SHANDALAR
/* Original untargeted dice helpers; retain source identity in die-roll dialogs. */
static inline int roll_d4(int player, int src_player, int src_card)	{ return roll_d4t(player, src_player, src_card, -1, -1); }
static inline int roll_d8(int player, int src_player, int src_card)	{ return roll_d8t(player, src_player, src_card, -1, -1); }
static inline int roll_d10(int player, int src_player, int src_card)	{ return roll_d10t(player, src_player, src_card, -1, -1); }
static inline int roll_d12(int player, int src_player, int src_card)	{ return roll_d12t(player, src_player, src_card, -1, -1); }
static inline int roll_d20(int player, int src_player, int src_card)	{ return roll_d20t(player, src_player, src_card, -1, -1); }
static inline int roll_d20_plus(int player, int plus, int src_player, int src_card)	{ return roll_d20t_plus(player, plus, src_player, src_card, -1, -1); }
static inline int roll_d20_nat(int player, int src_player, int src_card, int* natural_result)	{ return roll_d20t_nat(player, src_player, src_card, -1, -1, natural_result); }

static inline int roll_d6(int player, int src_player, int src_card)
{
  return roll_d6t(player, src_player, src_card, -1, -1);
}

static inline void roll_2d6(int player, int src_player, int src_card, int *r1, int *r2)
{
  roll_2d6t(player, src_player, src_card, -1, -1, r1, r2);
}

static inline int roll_2d6_difference(int player, int src_player, int src_card)
{
  return roll_2d6t_difference(player, src_player, src_card, -1, -1);
}

static inline int roll_xd6(int player, int x, int src_player, int src_card)
{
  return roll_xd6t(player, x, src_player, src_card, -1, -1);
}
#endif


/* Interfaces recovered from October 2022 DWARF. */
card_instance_t *on_stack(int player, int card);
int is_being_cast(int player, int card);
void protection_from_colored_spells(int player, int card, event_t event);

/* Interfaces recovered from October 2022 DWARF. */
int resolve_counter_triggered_ability(int player, int card, target_definition_t *td,
                                      int target_pos);
int validate_counter_triggered_ability(int player, int card, target_definition_t *td,
                                       int target_pos);

/* Interfaces recovered from October 2022 DWARF. */
void devour_type(int player, int card, event_t event, int type, int number);
#ifndef SHANDALAR

/* October 2022 extension lifecycle and information interfaces. */
extern card_ext_t card_ext_buffer1;
extern card_ext_t card_ext[2][151];
extern card_ext_t card_ext_buffer2;
extern card_ext_t disp_card_ext[2][151];
extern card_ext_t card_ext_buffer3;
void memcpy_inst_and_ext(card_instance_t *dest, const card_instance_t *src);
void hook_helper_for_startduel(void);
void copy_to_display_start(void);
int copy_to_display_end(int any_changes);
int set_inst_info(card_instance_t *inst, int cid, uint32_t data, uint16_t data2);
inst_info_t inst_info(card_instance_t *inst, int cid);
int increment_data2(card_instance_t *inst, int cid);
void clear_info(card_instance_t *inst, int cid);
int store_iid(card_instance_t *inst, int16_t generating_id, int16_t stored_iid);
int retrieve_stored_iids(card_instance_t *inst, int16_t generating_id, int16_t *iids);
void clear_stored_iids(card_instance_t *inst, int16_t generating_id);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int dermotaxi_legacy(int player, int card, event_t event);
#ifndef SHANDALAR

/* October 2022 information-data increment. */
int increment_data(card_instance_t *inst, int cid);
#endif

/* Extension keyword APIs recovered from October 2022. */
#ifndef SHANDALAR
int get_special_abilities_by_instance(card_instance_t *instance);
void remove_special_ability(int player, int card, int sa);
#endif

/* Interfaces recovered from October 2022 DWARF. */
void maxblockers_1(int player, int card, event_t event);
void minblockers_3(int player, int card, event_t event);
void misc_hexproof(int player, int card, event_t event);
void squirrellink(int player, int card, event_t event);
void trample_over_planeswalkers(int player, int card, event_t event);
#ifndef SHANDALAR
void attached_gets_sp_kw2(int player, int card, event_t event, sp_keyword2_t sp_keyword2);
void special_abilities2(int player, int card, event_t event, sp_keyword2_t sp_keyword2);
#endif

/* October 2022 protection dispatch interfaces. */
#ifndef SHANDALAR
int dispatch_event_arbitrary_to_one_card_with_initial_event_result(
    int player, int card, event_t event, int new_affected_card_controller, int new_affected_card,
    int new_attacking_card_controller, int new_attacking_card, int initial_event_result);
int dispatch_event_with_attacker_and_initial_event_result(int new_affected_card_controller,
                                                          int new_affected_card, event_t event,
                                                          int new_attacking_card_controller,
                                                          int new_attacking_card,
                                                          int initial_event_result);
int has_protection_from_impl(int protected_player, int protected_card, int from_player,
                             int from_card, is_protected_from_mode_t new_protection_mode,
                             keyword_t keywords);
int is_protected_from(int protected_player, int protected_card, int from_player, int from_card,
                           is_protected_from_mode_t new_protection_mode);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int palladia_mors_legacy(int player, int card, event_t event);

/* October 2022 card-ID and live-instance keyword queries. */
#ifndef SHANDALAR
int get_special_abilities(int player, int card);
int check_for_special_ability(int player, int card, int keyword);
#endif

/* October 2022 extension-backed flag interfaces. */
#ifndef SHANDALAR
int get_special_flags_by_instance(card_instance_t *instance);
int get_special_flags(int player, int card, int type_of_special_flag);
int check_special_flags(int player, int card, int value);
void set_special_flags(int player, int card, int value);
void remove_special_flags(int player, int card, int value);
int get_special_flags2_by_instance(card_instance_t *instance);
int check_special_flags2(int player, int card, int value);
void set_special_flags2(int player, int card, int value);
void remove_special_flags2(int player, int card, int value);
int get_special_flags3_by_instance(card_instance_t *instance);
int check_special_flags3(int player, int card, int value);
void set_special_flags3(int player, int card, int value);
void remove_special_flags3(int player, int card, int value);
#endif

/* October 2022 mana modifier caches. */
#ifndef SHANDALAR
extern int mana_colors_added[2];
extern int mana_color_override[2][8];
extern int mana_quantity_override[2][8];
extern int multi_mana_transmutation[2][2];
#endif

/* October 2022 mana count pass and native list views. */
#ifndef SHANDALAR
extern int raw_mana_may_be_spent_as_color[2][11];
void count_mana(void);
#endif

/* October 2022 tapped-mana production interfaces. */
#ifndef SHANDALAR
int produce_mana_tapped_all_one_color_with_default(int player, int card,
                                                        color_test_t available, int num_mana,
                                                        color_test_t default_color);
int produce_mana_tapped_any_combination_of_colors(int player, int card, color_test_t available,
                                                       int num_mana, const char *prompt);
int produce_mana_tapped_all_one_color(int player, int card, color_test_t available,
                                           int num_mana);
void produce_mana_tapped2(int player, int card, color_t color1, int amount1, color_t color2,
                               int amount2);
void produce_mana_tapped_multi(int player, int card, int colorless, int black, int blue,
                                    int green, int red, int white);
int produce_mana_tapped_all_different_colors(int player, int card, color_test_t available,
                                                  int num_mana, const char *prompt);
int produce_mana_tapped_all_one_color_impl(int player, int card, color_test_t available,
                                           int num_mana, int mca);
int produce_mana_tapped_all_one_color_with_default_impl(int player, int card,
                                                        color_test_t available, int num_mana,
                                                        color_test_t default_color, int mca,
                                                        int contaminate);
void produce_mana_tapped_impl(int player, int card, color_t color, int amount, int mca,
                              int contaminate);
void produce_mana_tapped2_impl(int player, int card, color_t color1, int amount1, color_t color2,
                               int amount2, int mca);
void produce_mana_tapped_multi_impl(int player, int card, int colorless, int black, int blue,
                                    int green, int red, int white, int mca);
int produce_mana_tapped_any_combination_of_colors_impl(int player, int card, color_test_t available,
                                                       int num_mana, const char *prompt, int mca);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int can_autotap(int player, int card, autotap_t autotap_flags);
int card_generic_boltland(int player, int card, event_t event);
int chaos_moon_legacy(int player, int card, event_t event);
int deep_water_legacy(int player, int card, event_t event);
int mdfc_back_boltland(int player, int card, event_t event);
int multimana_producer_per_type_count(int player, int card, event_t event, int sel_type, int clr);
int pale_moon_legacy(int player, int card, event_t event);
int tempest_does_not_untap_land(int player, int card, event_t event);

/* October 2022 mana-color chooser. */
#ifndef SHANDALAR
int choose_mana_all_one_color(int player, color_test_t available, int num_mana,
                                   const char *prompt, color_test_t default_color);
#endif

/* Public 2022 life-upkeep callback interfaces; retained source bodies. */
#ifndef SHANDALAR
int can_pay_1_life_thunk(int player, int card, int number_of_age_counters);
int lose_1_life_thunk(int player, int card, int number_of_age_counters);
#endif

/* October 2022 per-player card/counterability flags. */
#ifndef SHANDALAR
enum {
  CFLAGS_MASAKO = 1,
  CFLAGS_KRRIK = 2,
  CFLAGS_GUILE = 4,
  CFLAGS_ARCHELOS = 8,
  CFLAGS_ARCHON_OF_CORONATION = 16
};
extern uint32_t card_flags[2];
extern uint8_t your_spells_cant_be_countered_by_color[2];
#endif

/* October 2022 basic-land color replacement callers. */
#ifndef SHANDALAR
int card_naked_singularity(int player, int card, event_t event);
int card_reality_twist(int player, int card, event_t event);
#endif

/* October 2022 independent game-mode state. */
#ifndef SHANDALAR
extern other_game_mode_t other_game_mode;
#endif

/* Interfaces recovered from October 2022 DWARF. */
int pre_counterspell(int player, int card, int to_counter_player, int to_counter_card);

/* Shared native singleplayer-mode import. */
extern singleplayer_mode_t singleplayer_mode;

/* October 2022 token creation interfaces. */
#ifndef SHANDALAR
extern int engine_dynamic_iid_start;
void generate_token(token_generation_t *token);
void default_token_definition(int player, int card, int id, token_generation_t *token);
void copy_token_definition(int player, int card, token_generation_t *token, int t_player,
                                int t_card);
int token_characteristic_setting_effects(int player, int card, event_t event, int t_player,
                                              int t_card);
int generic_token(int player, int card, event_t event);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int eternalize(int player, int card, event_t event, card_id_t cid, int x, int b, int u, int g,
               int r, int w);

/* Existing shared no-mana-cost predicate used by the recovered printed-cost test. */

/* October 2022 token ID/copy APIs; legacy signatures retained. */
#ifndef SHANDALAR
void copy_token(int player, int card, int tok_player, int tok_card);
int generate_token_by_id(int player, int card, int csvid);
void generate_tokens_by_id(int player, int card, int csvid, int howmany);
#endif

/* October 2022 extension subtype mutation helpers. */
#ifndef SHANDALAR
card_instance_t *update_alter_add_subtype(subtype_t subt, card_instance_t *inst);
card_instance_t *update_alter_remove_subtype(subtype_t subt, card_instance_t *inst);
card_instance_t *update_alter_remove_creature_subtypes(card_instance_t *inst);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int remove_a_subtype_permanently(int player, int card, int t_player, int t_card, subtype_t subtype);
void remove_a_subtype(int player, int card, subtype_t subtype);

/* October 2022 targeting initializers; require the separate 84-byte definition. */
#ifndef SHANDALAR
int get_protections_from(int player, int card);
void base_target_definition(int player, int card, target_definition_t *td, int type);
void default_target_definition(int player, int card, target_definition_t *td, int type);
void opponent_or_pw_target_definition(int player, int card, target_definition_t *td);
void counterspell_target_definition(int player, int card, target_definition_t *td,
                                         int type);
void counter_activated_target_definition(int player, int card, target_definition_t *td,
                                              int type);
void counter_triggered_target_definition(int player, int card, target_definition_t *td,
                                              int type);
#endif

/* October 2022 target validation/availability; require the 84-byte definition. */
#ifndef SHANDALAR
int real_validate_target(int tgt_player, int tgt_card, char *return_error_str, int who_chooses,
                              int allowed_controller, int preferred_controller, int zone,
                              int required_type, int illegal_type, int required_abilities,
                              int illegal_abilities, int required_color, int illegal_color,
                              intptr_t extra, int required_subtype, int power_requirement,
                              int toughness_requirement, int special, int required_state,
                              int illegal_state);
int real_target_available(int *return_count, int test_damage_target_or_source, int who_chooses,
                               int allowed_controller, int preferred_controller, int zone,
                               int required_type, int illegal_type, int required_abilities,
                               int illegal_abilities, int required_color, int illegal_color,
                               intptr_t extra, int required_subtype, int power_requirement,
                               int toughness_requirement, int special, int required_state,
                               int illegal_state);
int can_target(target_definition_t *td);
int target_available(int player, int card, target_definition_t *td);
int restrict_to_controllers_with_pair(int player, int card, target_definition_t *td);
int would_validate_arbitrary_target(target_definition_t *td, int tgt_player,
                                         int tgt_card);
int validate_arbitrary_target(target_definition_t *td, int tgt_player, int tgt_card);
int would_validate_target(int player, int card, target_definition_t *td,
                               int target_number);
int would_valid_target(target_definition_t *td);
int validate_target(int player, int card, target_definition_t *td, int target_number);
int valid_target(target_definition_t *td);
#endif

/* October 2022 selection/picking APIs; require the 84-byte definition. */
#ifndef SHANDALAR
int real_select_target(int who_chooses, int allowed_controller, int preferred_controller,
                            int zone, int required_type, int illegal_type, int required_abilities,
                            int illegal_abilities, int required_color, int illegal_color, intptr_t extra,
                            int required_subtype, int power_requirement, int toughness_requirement,
                            int special, int required_state, int illegal_state, const char *prompt,
                            int allow_cancel, target_t *ret_tgt);
int pick_next_target_noload_arbitrary(target_definition_t *td, const char *prompt,
                                           int player, int card);
int pick_next_target_arbitrary(target_definition_t *td, const char *prompt, int player,
                                    int card);
int choose_default_target(int player, int card, target_definition_t *td);
int select_target(int player, int card, target_definition_t *td, const char *prompt,
                       target_t *ret_location);
int pick_target(target_definition_t *td, const char *prompt);
int new_pick_target(target_definition_t *td, const char *prompt, int ret_location,
                         int mode);
int pick_next_target_noload(target_definition_t *td, const char *prompt);
int pick_up_to_n_targets_noload(target_definition_t *td, const char *prompt, int num);
int pick_up_to_n_targets(target_definition_t *td, const char *prompt, int num);
int mark_up_to_n_targets_noload(target_definition_t *td, const char *prompt, int num,
                                     char (*marked)[151]);
int autoselect_target(int player, int card, int i, int j, int k, int who_chooses,
                           int allowed_controller, int preferred_controller, int zone,
                           int required_type, int illegal_type, int required_abilities,
                           int illegal_abilities, int required_color, int illegal_color, intptr_t extra,
                           int required_subtype, int power_requirement, int toughness_requirement,
                           int special, int required_state, int illegal_state, int flags,
                           int prompt, int allow_cancel, int ret_location);
#endif

/* October 2022 test constructors and matchers; require the 216-byte definition. */
#ifndef SHANDALAR
int get_test_score(int type, int flag1, int subtype, int flag2, int color, int flag3, int id,
                        int flag4, int cc, int flag5);
int new_get_test_score(test_definition_t *this_test);
void new_default_test_definition(test_definition_t *this_test, int type, const char *msg);
void default_test_definition(test_definition_t *this_test, int type);
int new_make_test_in_play(int player, int to_examine, int test_type,
                               test_definition_t *this_test);
int make_test_in_play(int player, int to_examine, int test_type, int type, int flag1,
                           int subtype, int flag2, int color, int flag3, int id, int flag4, int cc,
                           int flag5);
int new_make_test(int player, int to_examine, int test_type,
                       test_definition_t *this_test);
int check_deck_for_test(int player, test_definition_t *test);
int make_test(int player, int to_examine, int test_type, int type, int flag1, int subtype,
                   int flag2, int color, int flag3, int id, int flag4, int cc, int flag5);
#endif

/* October 2022 graveyard/zone and counterspell consumers. */
#ifndef SHANDALAR
extern EXPANSION_t hack_show_deck_force_expansion;
extern int hack_allow_sorcery_if_rules_engine_is_only_effect;
int get_average_value_from_zone(int targ_player, const int *s_location, int zone_count,
                                     test_definition_t *this_test, int my_test, int mode);
int select_card_from_zone(int player, int targ_player, const int *s_location, int zone_count,
                               int must_select, int ai_selection_mode, int test_type,
                               test_definition_t *this_test);
int get_tutoring_denial(int player);
int new_select_a_card(int player, int targ_player, int search_location, int must_select,
                           int ai_selection_mode, int test_type, test_definition_t *this_test);
int select_a_card(int player, int targ_player, int search_location, int must_select,
                       int ai_selection_mode, int test_type, int type, int flag1, int subtype,
                       int flag2, int color, int flag3, int id, int flag4, int cc, int flag5);
int select_multiple_cards_from_graveyard(int player, int targ_player, int must_select_all,
                                              int ai_selection_mode,
                                              test_definition_t *this_test, int max_targets,
                                              target_t *ret_location);
int select_multiple_cards_from_graveyard_to_array(int player, int targ_player,
                                                       int must_select_all, int ai_selection_mode,
                                                       test_definition_t *this_test,
                                                       int max_targets, target_t *ret_location);
int new_special_count_grave(int player, test_definition_t *this_test);
int new_select_target_from_grave(int player, int card, int t_player, select_grave_t mode,
                                      int ai_mode, test_definition_t *this_test,
                                      int ret_location);
int select_target_from_grave_source(int player, int card, int t_player, select_grave_t mode,
                                         int ai_mode, test_definition_t *this_test,
                                         int ret_location);
int select_target_from_either_grave(int player, int card, select_grave_t mode,
                                         int ai_mode_own_graveyard, int ai_mode_opponent_graveyard,
                                         test_definition_t *test, int ret_location_graveyard,
                                         int ret_location_card);
int counterspell_validate(int player, int card, target_definition_t *td, int target_num);
int counterspell(int player, int card, event_t event, target_definition_t *td,
                      int target_num);
int counterspell_resolve_unless_pay_x(int player, int card, target_definition_t *td,
                                           int target_num, int x);
#endif

/* October 2022 sacrifice family; native flag and aggregate layouts. */
#ifndef SHANDALAR
int can_sacrifice_this_as_cost(int player, int card);
int new_can_sacrifice_as_cost(int player, int card, test_definition_t *test);
int max_can_sacrifice_as_cost(int player, int card, test_definition_t *test);
int can_sacrifice_as_cost(int player, int amount, int type, int flag1, int subtype, int flag2,
                               int color, int flag3, int id, int flag4, int cc, int flag5);
int can_sacrifice_type_as_cost(int player, int amount, type_t type);
int can_cause_sacrifice(int player, int t_player);
int new_can_sacrifice(int player, int card, int t_player, test_definition_t *test);
int can_sacrifice(int player, int t_player, int amount, type_t type, subtype_t subtype);
int is_nice_creature_to_sacrifice(int player, int card);
int get_best_permanent_for_sacrifice(int player, int type);
int new_get_special_permanent_for_sacrifice(int player, int card,
                                                 test_definition_t *test);
int pick_creature_for_sacrifice(int player, int card, int cannot_cancel);
int pick_permanent_for_sacrifice(int player, int card, int type, int cannot_cancel);
int pick_special_permanent_for_sacrifice(int player, int card, int cannot_cancel, int type,
                                              int flag1, int subtype, int flag2, int color,
                                              int flag3, int id, int flag4, int cc, int flag5);
int new_sacrifice(int player, int card, int t_player, sacrifice_t options,
                       test_definition_t *test);
int mark_sacrifice(int player, int card, int t_player, sacrifice_t options,
                        test_definition_t *test, char *marked_for_sacrifice);
int sacrifice(int player, int card, int t_player, int cannot_cancel, int type, int flag1,
                   int subtype, int flag2, int color, int flag3, int id, int flag4, int cc,
                   int flag5);
int controller_sacrifices_a_permanent(int player, int card, int req_type,
                                           sacrifice_t options);
int player_sacrifices_a_permanent(int src_player, int src_card, int t_player, int req_type,
                                       sacrifice_t options);
int player_sacrifices_a_hacked_land(int src_player, int src_card, int t_player,
                                         subtype_t land_subtype, sacrifice_t options);
int impose_sacrifice(int player, int card, int t_player, int amount, int type, int flag1,
                          int subtype, int flag2, int color, int flag3, int id, int flag4, int cc,
                          int flag5);
void controller_sacrifices_a_creature(int player, int card);
void player_sacrifices_a_creature(int s_player, int s_card, int t_player);
int prevent_damage_sacrificing_a_creature(int player, int card, event_t event, int mode);
int check_battlefield_for_sacrifice(int player, int type, int flag1, int subtype, int flag2,
                                         int color, int flag3, int id, int flag4, int cc,
                                         int flag5);
int can_activate_altar_basic(int player, int card, int act_mode, int type);
int altar_basic_activation(int player, int card, int act_mode, int type);
int altar_basic(int player, int card, event_t event, int act_mode, int type);
int altar_extended(int player, int card, event_t event, int act_mode, int type, int flag1,
                        int subtype, int flag2, int color, int flag3, int id, int flag4, int cmc,
                        int flag5);
int sacrifice_and_report_value(int player, int card, int t_player, int flags,
                                    test_definition_t *test);
#endif

/* October 2022 generic spell and deck display APIs. */
#ifndef SHANDALAR
int generic_spell(int player, int card, event_t event, int flags, target_definition_t *td,
                       const char *prompt, int max_targets, test_definition_t *this_test);
int show_deck(int player, const int *deck, int num_cards, const char *prompt,
                   int suppress_done_label, const char *done_label);
#endif

/* Interfaces recovered from October 2022 DWARF. */
#ifndef SHANDALAR
int aura(int player, int card, event_t event, target_definition_t *td, const char *prompt);
int aura_literal_prompt(int player, int card, event_t event, target_definition_t *td,
                        const char *prompt);
#endif
int aura_pref_controller(int player, int card, event_t event, int pref_controller, const char *prompt);

/* October 2022 battlefield tests and split ninjutsu helpers. */
#ifndef SHANDALAR
int check_battlefield_for_special_card(int player, int card, int t_player, int mode,
                                            test_definition_t *this_test);
int ninjutsu_custom_target(int player, int card, event_t event, int cless, int black, int blue,
                                int green, int red, int white, target_definition_t *td,
                                int csvid);
int ninjutsu(int player, int card, event_t event, int cless, int black, int blue, int green,
                  int red, int white, int csvid);
#endif

/* October 2022 Aura targeting and attachment APIs. */
#ifndef SHANDALAR
int attach_aura_to_target(int aura_player, int aura_card, event_t event, int t_player,
                               int t_card);
int aura_attached_to_me(int player, int card, event_t event, resolve_trigger_t trigger_mode,
                             test_definition_t *test2);
int targeted_aura(int player, int card, event_t event, target_definition_t *td,
                       const char *prompt);
int targeted_aura_custom_prompt(int player, int card, event_t event,
                                     target_definition_t *td, const char *prompt);
int disabling_targeted_aura(int player, int card, event_t event, target_definition_t *td,
                                 const char *prompt, int mode);
int aura_with_variable_pt_boost_depending_on_condition(int player, int card, event_t event,
                                                            target_definition_t *td,
                                                            test_definition_t *this_test,
                                                            int pow, int tou, int pow2, int tou2);
void put_into_play_aura_attached_to_target(int aura_player, int aura_card, int t_player,
                                                int t_card);
int gain_control_and_attach_as_aura(int player, int card, event_t event, int t_player,
                                         int t_card);
void end_of_stealing_aura_effect(int player, int card);
int generic_stealing_aura(int player, int card, event_t event, target_definition_t *td,
                               const char *prompt);
void when_enchanted_permanent_dies_return_aura_to_hand(int player, int card, event_t event);
void cannot_be_enchanted_granted(int granting_player, int granting_card, event_t event,
                                      int t_player, int t_card);
void cannot_be_enchanted(int player, int card, event_t event);
int enchant_player(int player, int card, event_t event, target_definition_t *td);
#endif

/* October 2022 ability writers and Aura pump APIs. */
#ifndef SHANDALAR
void default_pump_ability_definition(int player, int card, pump_ability_t *pump, int pow,
                                          int tou, int key, int skey);
int deathtouch(int player, int card, event_t event);
void hexproof(int player, int card, event_t event);
void indestructible(int player, int card, event_t event);
int attack_if_able(int player, int card, event_t event);
int block_if_able(int player, int card, event_t event);
void vigilance(int player, int card, event_t event);
void granted_flanking(int s_player, int s_card, int t_player, int t_card, event_t event);
void special_abilities(int player, int card, event_t event, int sp_abilities,
                            int source_player, int source_card);
void pump_attached(int player, int card, event_t event, pump_ability_t *ability_mod);
int generic_aura(int player, int card, event_t event, int pref_controller, int p_plus,
                      int t_plus, int k_plus, int k_special, int subtype, int clr, int flags);
int generic_animating_aura(int player, int card, event_t event, target_definition_t *td,
                                const char *prompt, int pow, int tou, int key, int s_key);
int generic_animating_aura_custom_prompt(int player, int card, event_t event,
                                              target_definition_t *td, const char *prompt, int pow,
                                              int tou, int key, int s_key);
int generic_animating_aura_with_added_subtype(int player, int card, event_t event,
                                                   target_definition_t *td, const char *prompt,
                                                   int pow, int tou, int key, int s_key,
                                                   subtype_t subtype);
#endif

/* Interfaces recovered from October 2022 DWARF. */
void ability_must_block_me(int player, int card, event_t event, int ability, const char *prompt);

/* October 2022 pump engine and cleanup APIs. */
#ifndef SHANDALAR
void get_sleighted_hacked_suppressed_ability(int player, int card, int t_player,
                                                  int *p_ability, int *p_sp_ability);
int pump_until_eot(int player, int card, int t_player, int t_card, int power, int toughness);
int pump_until_eot_merge_previous(int player, int card, int t_player, int t_card, int power,
                                       int toughness);
int pump_ability(int player, int card, int t_player, int t_card, pump_ability_t *pump);
int pump_ability_until_eot(int player, int card, int t_player, int t_card, int power,
                                int toughness, int ability, int sp_ability);
int can_block_additional_until_eot(int player, int card, int t_player, int t_card,
                                        int num_additional);
int pump_ability_until_eot_no_repeat(int player, int card, int t_player, int t_card,
                                          int ability, int sp_ability);
void pump_ability_by_test(int player, int card, int t_player, pump_ability_t *pump,
                               test_definition_t *this_test);
void pump_creatures_until_eot_merge_pt_alternate_legacy_text(int player, int card,
                                                                  int t_player, int power,
                                                                  int toughness,
                                                                  test_definition_t *this_test,
                                                                  int alt_text_number);
void pump_creatures_until_eot_merge_pt(int player, int card, int t_player, int power,
                                            int toughness, test_definition_t *this_test);
void pump_creatures_until_eot(int player, int card, int t_player,
                                   int alternate_legacy_text_number, int power, int toughness,
                                   int ability, int sp_ability, test_definition_t *this_test);
int pump_subtype_until_eot(int player, int card, int t_player, int subtype, int power,
                                int toughness, int ability, int sp_ability);
void pump_color_until_eot(int player, int card, int t_player, int clr, int power,
                               int toughness, int ability, int sp_ability);
void pump_creatures_until_eot_no_repeat(int player, int card, int t_player,
                                             int alternate_legacy_text_number, int ability,
                                             int sp_ability, test_definition_t *this_test);
int vanilla_pump(int player, int card, event_t event, target_definition_t *td, int power,
                      int toughness, int keyword, int sp_keyword);
int vanilla_instant_pump(int player, int card, event_t event, int allowed_controller,
                              int preferred_controller, int power, int toughness, int keyword,
                              int sp_keyword);
int legacy_effect_pump_ability_until_eot(int player, int card, event_t event);
int cannot_attack(int player, int card, event_t event);
int humiliate(int src_player, int src_card, int t_player, int t_card, int mode);
void disable_all_activated_abilities(int player, int card, int mode);
void disable_nonmana_activated_abilities(int player, int card, int mode);
int humiliate_and_set_pt_abilities(int player, int card, int t_player, int t_card, int mode,
                                        test_definition_t *hc);
int humility_legacy(int player, int card, event_t event);
void spirit_link_effect(int player, int card, event_t event, int who_gains);
void force_a_subtype(int player, int card, subtype_t subtype);
void add_a_subtype(int player, int card, subtype_t subtype);
#endif

/* October 2022 activated-ability core APIs. */
#ifndef SHANDALAR
int can_activate_loyalty_ability(int player, int card);
extern int pay_mana_xbugrwaU[8];
int granted_generic_activated_ability(int granting_player, int granting_card,
                                           int granted_to_player, int granted_to_card,
                                           event_t event, int mode, int cless, int black, int blue,
                                           int green, int red, int white, uint32_t variable_costs,
                                           target_definition_t *td, const char *prompt);
int generic_activated_ability(int player, int card, event_t event, int mode, int cless,
                                   int black, int blue, int green, int red, int white,
                                   uint32_t variable_costs, target_definition_t *td,
                                   const char *prompt);
int attachment_granting_activated_ability(int player, int card, event_t event, int mode,
                                               int cless, int black, int blue, int green, int red,
                                               int white, uint32_t variable_costs,
                                               target_definition_t *td, const char *prompt);
int equipment_granting_activated_ability(int player, int card, event_t event,
                                              const char *dialog_option, int equip_cost, int mode,
                                              int cless, int black, int blue, int green, int red,
                                              int white, uint32_t variable_costs,
                                              target_definition_t *td, const char *prompt);
// Mana abilities still receive applicable reductions, but ignore Suppression Field.
int has_mana_for_mana_ability(int player, int card, int cless, int black, int blue, int green, int red, int white);
int charge_mana_for_mana_ability(int player, int card, int cless, int black, int blue, int green, int red, int white);
int has_mana_for_activated_ability(int player, int card, int cless, int black, int blue,
                                        int green, int red, int white);
int charge_mana_for_activated_ability(int player, int card, int cless, int black, int blue,
                                           int green, int red, int white);
int charge_mana_for_activated_ability_while_resolving(int player, int card, event_t event,
                                                           int colorless, int black, int blue,
                                                           int green, int red, int white);
int can_use_activated_abilities(int player, int card);
int can_use_activated_abilities_by_instance(card_instance_t *instance);
int can_produce_mana(int player, int card);
int vanilla_creature_pumper(int player, int card, event_t event, int req_cless, int req_black,
                                 int req_blue, int req_green, int req_red, int req_white, int flags,
                                 int pow, int tou, int key, int s_key,
                                 target_definition_t *td);
int generic_shade_amt_can_pump(int player, int card, int pump, int life_to_pay, int cless,
                                    int black, int blue, int green, int red, int white, int limit);
int get_cost_mod_for_activated_abilities(int player, int card, int orig_cost, int black,
                                              int blue, int green, int red, int white);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int charge_mana_from_id_with_cost_mod(int player, int card, event_t event, int csvid, int cost_mod);
int uvilda_legacy(int player, int card, event_t event);

/* October 2022 specialized activation cost APIs. */
#ifndef SHANDALAR
int generic_activated_ability_with_sacrifice_as_cost(
    int player, int card, event_t event, generic_activated_ability_flags_t flags, int cless,
    int black, int blue, int green, int red, int white, int gvc_costs, target_definition_t *td,
    const char *prompt, type_t type, test_definition_t *test,
    sacrifice_and_report_value_flags_t sac_flags);
int generic_activated_ability_with_target_in_grave(
    int player, int card, event_t event, generic_activated_ability_flags_t flags, int cless,
    int black, int blue, int green, int red, int white, int gvc_costs, target_definition_t *td,
    const char *prompt, type_t type, test_definition_t *test, int gs_flags_for_grave_recycler);
int generic_activated_ability_with_tapsubtype_as_cost(
    int player, int card, event_t event, generic_activated_ability_flags_t flags, int cless,
    int black, int blue, int green, int red, int white, int gvc_costs, target_definition_t *td,
    const char *prompt, target_definition_t *td_subtype, int req_tap);
int select_multiple_cards_from_either_graveyard(int player, int card, select_grave_t mode,
                                                     int ai_mode_own_graveyard,
                                                     int ai_mode_opponent_graveyard,
                                                     test_definition_t *this_test,
                                                     int max_targets, target_t *ret_location);
#endif

/* October 2022 attacker and keyword APIs. */
#ifndef SHANDALAR
void store_attackers(int player, int card, event_t event, declare_attackers_trigger_t mode,
                          int attacker_player, int attacker_card, test_definition_t *test);
int resolve_declare_attackers_trigger(int player, int card, event_t event,
                                           declare_attackers_trigger_t mode);
int declare_attackers_trigger(int player, int card, event_t event,
                                   declare_attackers_trigger_t mode, int attacker_player,
                                   int attacker_card);
int declare_attackers_trigger_test(int player, int card, event_t event,
                                        declare_attackers_trigger_t mode, int attacker_player,
                                        int attacker_card, test_definition_t *test);
int when_attacks_pump_self(int player, int card, event_t event, int power, int toughness);
void support(int player, int card, int max_targets);
void battle_cry(int player, int card, event_t event);
void renown(int player, int card, event_t event, int n);
int retrace(int player, int card, event_t event, int id);
#endif

/* October 2022 entry-trigger APIs. */
#ifndef SHANDALAR
void etb_ability_global(int controller_of_trigger, event_t event, int trigger_mode,
                             type_t type, test_definition_t *test, int triggering_player,
                             int triggering_card);
void evolve(int player, int card, event_t event);
int exploit(int player, int card, event_t event);
#endif

/* October 2022 Level Up and Buddy APIs. */
#ifndef SHANDALAR
int level_up(int player, int card, event_t event, int x, int b, int u, int g, int r, int w,
                  int l1power, int l1toughness, int l2, int l2power, int l2toughness,
                  keyword_t l2key, sp_keyword_t l2sp, int l3, int l3power, int l3toughness,
                  keyword_t l3key, sp_keyword_t l3sp);
int buddy_creature(int player, int card, event_t event, subtype_t type, int cless);
#endif

/* Interfaces recovered from October 2022 DWARF. */
#ifndef SHANDALAR
int deflect_away_from_me(int player, int card, event_t event, int mode, int cless, int black,
                         int blue, int green, int red, int white, uint32_t variable_costs,
                         target_definition_t *td, int must_be_creature);
#endif

/* October 2022 protection-Aura guard API. */
#ifndef SHANDALAR
int this_effect_doesnt_remove_this(int player, int card, event_t event);
#endif

/* October 2022 Phyrexian cost APIs. */
#ifndef SHANDALAR
extern int charge_mana_called_from_pay_phyrexian_mana;
int has_phyrexian_mana(int player, int cless, int black, int blue, int green, int red,
                            int white, int clred_artifact);
int has_phyrexian_mana_for_activated_ability(int player, int card, int cless, int black,
                                                  int blue, int green, int red, int white);
int charge_phyrexian_mana(int player, int card, event_t event, int cless, int black, int blue,
                               int green, int red, int white, int clred_artifact);
int charge_phyrexian_mana_for_activated_ability(int player, int card, int cless, int black,
                                                     int blue, int green, int red, int white);
int phyrexian_casting_costs(int player, int card, event_t event, int cless, int black,
                                 int blue, int green, int red, int white, int clred_artifact);
#endif

/* October 2022 native spell-trigger API. */
#ifndef SHANDALAR
void sp_ability_trigger(int controller_of_trigger, event_t event, int trigger_mode,
                             type_t type, test_definition_t *test, int triggering_player,
                             int triggering_card);
#endif

/* October 2022 counter, legend and delayed-return helpers. */
#ifndef SHANDALAR
void increment_all_counters(int src_player, int src_card, int t_player, int t_card);
void disable_legend_rule(int player, int card, event_t event, int t_player);
int bounce_at_eot(int player, int card, event_t event);
#endif

/* October 2022 death-trigger APIs. */
#ifndef SHANDALAR
void count_for_gfp_ability_and_store_values_extra(int player, int card, int event,
                                                       int t_player, int type,
                                                       CardPairFunction extra_check, int mode,
                                                       int storage_location);
void count_for_gfp_ability_and_store_values(int player, int card, int event, int t_player,
                                                 int type, test_definition_t *this_test,
                                                 int mode, int storage_location);
void count_for_gfp_ability(int player, int card, int event, int t_player, int type,
                                test_definition_t *this_test);
int resolve_gfp_ability(int player, int card, event_t event, resolve_trigger_t trig_mode);
#endif

/* October 2022 action and copy APIs. */
#ifndef SHANDALAR
int get_updated_counters_number(int player, int card, counter_t type, int number);
int receive_network_packet(int player, int packet_type);
int send_network_packet(int player, int packet_type);
int action_on_card(int player, int card, int t_player, int t_card, actions_t raw_action);
// Sends EVENT_RESOLVE_GENERAL_EFFECT with the destruction totals after regeneration.
void destroy_all_and_count(int player, int card, int t_player, type_t types);
int new_manipulate_all(int player, int card, int t_player, test_definition_t *this_test,
                            actions_t raw_action);
int manipulate_all(int player, int card, int t_player, int type, int flag1, int subtype,
                        int flag2, int color, int flag3, int id, int flag4, int cc, int flag5,
                        actions_t action);
int get_random_permanent(int player, test_definition_t *this_test);
void shapeshift_all(int src_player, int src_card, int t_player, test_definition_t *test,
                         int turn_into_player, int turn_into_card, int mode);
int enters_the_battlefield_as_copy_of_any(int player, int card, event_t event,
                                               target_definition_t *td, const char *prompt);
#endif

/* October 2022 global tutor APIs. */
#ifndef SHANDALAR
int gain_control_impl(int player, int card);
int new_global_tutor(int player, int targ_player, int search_location, int destination,
                          int must_select, int ai_selection_mode, test_definition_t *this_test);
int global_tutor(int player, int targ_player, int search_location, int destination,
                      int must_select, int ai_selection_mode, int type, int flag1, int subtype,
                      int flag2, int color, int flag3, int id, int flag4, int cc, int flag5);
#endif

/* October 2022 specific enters-play APIs. */
#ifndef SHANDALAR
int specific_cip(int player, int card, event_t event, int t_player, int trigger_mode, int type,
                      int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4,
                      int cc, int flag5);
int new_specific_cip_global(int player, event_t event, int trigger_mode, type_t type,
                                 test_definition_t *this_test, int triggering_player,
                                 int triggering_card);
int new_specific_cip(int player, int card, event_t event, int t_player, int trigger_mode,
                          test_definition_t *this_test);
#endif

/* October 2022 life-gain and loss-prevention APIs. */
#ifndef SHANDALAR
int can_lose_the_game(int player);
int player_can_gain_life_as_cost(int player);
void gain_life(int player, int amount);
void gain_life_from_lifelink(int player, int amount);
void lose_the_game(int player);
int trigger_gain_life(int player, int card, event_t event, int who_gains,
                           resolve_trigger_t trigger_mode);
extern int life_to_lose_on_gain_life;
extern int suspend_cannot_lose_the_game;
extern int life_gain_draw_count[2];
#endif

/* October 2022 cannot-lose protection APIs. */
#ifndef SHANDALAR
void cannot_lose_the_game_for_having_less_than_0_life(int player, int card, event_t event,
                                                           int who_cant_lose);
void cannot_lose_the_game(int player, int card, event_t event, int who_cant_lose);
#endif

/* October 2022 Lichs Mastery life-loss API. */
#ifndef SHANDALAR
void lichs_mastery_lifeloss_trigger(int player, int card, int amount);
#endif

/* October 2022 native life-loss API. */
#ifndef SHANDALAR
int lose_life(int player, int amount);
#endif

/* October 2022 Oath life-loss callback API. */
#ifndef SHANDALAR
void oath_of_lim_dul_lifeloss_trigger(int player, int card, int amount);
#endif

/* Existing shared card helpers: public in October 2022. */
void converge(int player, int card, event_t event);
int is_creature_type(int new_type);
int innistrad_exile_at_end_of_combat_legacy(int player, int card, event_t event);

/* October 2022 Vow and Lace APIs. */
#ifndef SHANDALAR
int vow(int player, int card, event_t event, int pow, int tou, int key, int s_key);
int lace(int player, int card, event_t event, int color_test);
#endif

/* October 2022 delayed-effect callbacks and retained cantrip helper. */
#ifndef SHANDALAR
int last_chance_legacy(int player, int card, event_t event);
int effect_nettling_imp(int player, int card, event_t event);
int cantrip_legacy(int player, int card, event_t event);
#endif

/* October 2022 temporary-exile worker and retained transform callbacks. */
#ifndef SHANDALAR
int remove_until_upkeep_impl(int player, int card, int t_player, int t_card, int whose_upkeep,
                             int discard_cards_equal_to_toughness);
void return_to_bf_transformed_impl(int player, int card);
void exile_and_return_to_bf_transformed(int player, int card);
#endif

/* Interfaces recovered from October 2022 DWARF. */
int remove_until_upkeep(int player, int card, int t_player, int t_card, int whose_upkeep);
int remove_until_upkeep_discard_cards_equal_to_toughness(int player, int card, int t_player,
                                                         int t_card, int whose_upkeep);

/* October 2022 spell-copy APIs. */
#ifndef SHANDALAR
int copy_spell(int player, int csvid);
int copy_spell_from_stack(int player, int t_player, int t_card);
int copy_spell_from_stack_set_target0(int player, int iid, card_instance_t *copied,
                                      int target0_player, int target0_card);
#endif

/* October 2022 color and basic-land word replacement APIs. */
#ifndef SHANDALAR
void replace_all_instances_of_one_color_word_with_another(int player, int card, int t_player,
                                                               int t_card);
void replace_all_instances_of_one_basic_land_type_word_with_another(int player, int card,
                                                                         int t_player, int t_card);
#endif

/* October 2022 filter-aware Wish APIs and out-of-scope dialog boundaries. */
#ifndef SHANDALAR
int choose_a_card_test(char *prompt, test_definition_t *constraints);
int choose_a_card_iid(char *prompt, color_test_t colors, type_t types);
int choose_a_card_allow_cancel_with_defaults(char *prompt, color_test_t allowable_colors, type_t allowable_types, color_test_t initial_color, type_t initial_type);
void choose_a_card_get_last_options(color_test_t *cols, type_t *typs);
int choose_a_card_test_ct(char *prompt, test_definition_t *constraints, color_test_t colors, type_t types);
int choose_a_card_test_ct_allow_cancel(char *prompt, test_definition_t *constraints, color_test_t colors, type_t types);
int new_card_from_list(int player, int mode, test_definition_t *test);
void generic_wish_effect(int player, int card, test_definition_t *test, int ai_card);
#endif

/* October 2022 ability suppression with the native filter layout. */
#ifndef SHANDALAR
void remove_abilities_by_test(int player, event_t event, test_definition_t *test,
                                   ability_loss_t mode);
#endif

/* October 2022 library reveal and selection APIs. */
#ifndef SHANDALAR
typedef int (*library_reveal_callback_t)(int player, int card);
int reveal_top_cards_of_library_and_choose_fn_who_chooses(
    int src_player, int src_card, int t_player, int who_chooses, int num_cards, int must_select,
    tutor_t destination_chosen, int reveal_chosen,
    tutor_t destination_rest, int reveal_rest, test_definition_t *test,
    library_reveal_callback_t fn);
int reveal_top_cards_of_library_and_choose(int src_player, int src_card, int t_player,
                                                int num_cards, int must_select,
                                                tutor_t destination_chosen,
                                                int reveal_chosen,
                                                tutor_t destination_rest,
                                                int reveal_rest, test_definition_t *test);
int reveal_top_cards_of_library_and_choose_type(int src_player, int src_card, int t_player,
                                                     int num_cards, int must_select,
                                                     tutor_t destination_chosen,
                                                     int reveal_chosen,
                                                     tutor_t destination_rest,
                                                     int reveal_rest, type_t legal_types);
int reveal_top_cards_of_library_and_choose_fn(int src_player, int src_card, int t_player,
                                                   int num_cards, int must_select,
                                                   tutor_t destination_chosen,
                                                   int reveal_chosen,
                                                   tutor_t destination_rest,
                                                   int reveal_rest, test_definition_t *test,
                                                   library_reveal_callback_t fn);
int reveal_top_cards_of_library_and_choose_who_chooses(
    int src_player, int src_card, int t_player, int who_chooses, int num_cards, int must_select,
    tutor_t destination_chosen, int reveal_chosen,
    tutor_t destination_rest, int reveal_rest, test_definition_t *test);
#endif

/* October 2022 native flag-word helper interfaces. */
#ifndef SHANDALAR
int lukka_legacy(int player, int card, event_t event);
int phase_out_target_until_source_leaves_play(int s_player, int s_card, int t_player, int t_card);
void phase_in_impl(int player, int card, int sf2, int mode);
void phase_in(int player, int card);
int phase_out_impl(int player, int card, int sf2, int mode);
int phase_out(int player, int card);
#endif

/* October 2022 native legal-attacker query, verified against Magic.exe. */
#ifndef SHANDALAR
static inline int engine_any_legal_attacker(int player)
{
  extern int can_attack(int, int);
  for (int card = 0; card < active_cards_count[player]; ++card)
    if (in_play(player, card) && can_attack(player, card))
      return 1;
  return 0;
}
int general_has_partner(int csvid);
int get_partner_with_id(int csvid);
#endif

/* October 2022 haste and delayed-removal APIs, including native token callbacks. */
#ifndef SHANDALAR
int haste_and_remove_eot(int player, int card, event_t event);
int haste_and_sacrifice_eot(int player, int card, event_t event);
int haste_and_remove_at_beginning_of_next_end_step(int player, int card, int t_player,
                                                        int t_card, int kill_mode);
void haste_and_sacrifice_token_at_end_of_next_turn(token_generation_t *token, int beast,
                                                        int number);
void haste_and_remove_token_at_end_of_next_turn(token_generation_t *token, int beast,
                                                     int number);
#endif

/* October 2022 reanimation APIs and four-argument before-ETB callback. */
#ifndef SHANDALAR
typedef void (*ReanimationBeforeEtb)(int, int, int, int);
int new_reanimate_all(int player, int card, int targ_player, test_definition_t *this_test,
                           reanimate_mode_t action);
int new_reanimate_all_with_function(int player, int card, int targ_player,
                                   test_definition_t *test, reanimate_mode_t action,
                                   ReanimationBeforeEtb before_etb);
int reanimate_permanent(int player, int card, int target_graveyard, int selected,
                             reanimate_mode_t action);
int reanimate_permanent_with_effect(int player, int card, int target_graveyard, int selected,
                                         reanimate_mode_t action, CardFunction effect_fn);
int reanimate_permanent_with_counter_and_effect(int player, int card, int target_graveyard,
                                                     int selected, reanimate_mode_t action,
                                                     counter_t counter_type, CardFunction effect_fn);
int reanimate_permanent_with_function(int player, int card, int target_graveyard, int selected,
                                           reanimate_mode_t action,
                                           ReanimationBeforeEtb before_etb);
void reanimate_all(int player, int card, int targ_player, int type, int flag1, int subtype,
                        int flag2, int color, int flag3, int id, int flag4, int cc, int flag5,
                        reanimate_mode_t action);
int effect_unearth(int player, int card, event_t event);
void ereboss_titan_effect(int player);
int upkeep_trigger_mode_impl(int player, int card, event_t event,
                                  resolve_trigger_t trigger_mode, int no_check);
#endif

/* October 2022 miscellaneous protection frontends. */
#ifndef SHANDALAR
void protection_from_type(int player, int card, event_t event, type_t type);
void protection_from_colorless(int player, int card, event_t event);
void protection_from_monocolored(int player, int card, event_t event);
void cannot_be_target_of_abilities(int player, int card, event_t event);
#endif

/* October 2022 leaves-play trigger API with native test definitions. */
#ifndef SHANDALAR
int test_leaves_play_mode(int triggering_player, int triggering_card, event_t event,
                               int controller, resolve_trigger_t mode, test_definition_t *test,
                               int can_be_suppressed, int can_be_duplicated);
int test_leaves_play(int triggering_player, int triggering_card, event_t event, int controller,
                          test_definition_t *test, int can_be_suppressed,
                          int can_be_duplicated);
#endif

/* October 2022 area damage with native creature/planeswalker tests. */
#ifndef SHANDALAR
int new_damage_all(int player, int card, int targ_player, int dmg, int mode,
                        test_definition_t *this_test);
#endif

/* October 2022 native reveal and destruction-tracking APIs. */
#ifndef SHANDALAR
card_instance_t *legacy_permanents_destroyed_this_way_accumulate(
    int src_player, int src_card, card_instance_t *previous_effect, int tgt_player, int tgt_card);
int reveal_card_until_you_reveal_test(int player, int t_player, test_definition_t *test,
                                           int flags);
#endif

/* October 2022 casting-as-flash API with native target definitions. */
#ifndef SHANDALAR
int can_play_cards_as_though_they_had_flash(int player, int card, event_t event,
                                                 target_definition_t *td, const char *prompt,
                                                 int literal);
#endif

/* October 2022 shared snow-land predicate. */
#ifndef SHANDALAR
int control_a_snow_land(int player, int must_be_untapped);
#endif

/* October 2022 command-zone destination wrapper. */
#ifndef SHANDALAR
int put_commander_from_command_zone_to(int player, int where);
#endif

/* October 2022 public card callbacks and shared Windscouter entry point. */
#ifndef SHANDALAR
int bounce_at_end_of_combat(int player, int card, event_t event);
const char *damage_from_artifact_source(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);
int card_windscouter(int player, int card, event_t event);
#endif

/* October 2022 storm bookkeeping and hand-type reader APIs. */
void record_spell_cast(int player, int card);
int get_spell_cast_ordinal(int player, int card);
int get_spell_cast_total_ordinal(int player, int card);
int get_spell_cast_prior_instant_sorcery_count(int player, int card);
#ifndef SHANDALAR
void increment_storm_count(int player, int mode);
int get_specific_storm_count(int player);
int get_storm_count(void);
int get_stormcreature_count(int k);
int get_storminstantsorcery_count(int k);
int get_stormenchantment_count(int k);
int count_type_in_hand(int player, type_t type);
#endif

/* October 2022 artifact mana helpers and shared target predicates. */
#ifndef SHANDALAR
int artifact_mana_all_one_color(int player, int card, event_t event, int amount, int sac);
int artifact_mana_all_different_colors(int player, int card, event_t event, int amount,
                                            int sac);
const char *is_land_or_nonblack_creature(int who_chooses, int player, int card, int targeting_player,
                                        int targeting_card);
const char *colored_damage_source_that_damages_me(int who_chooses, int player, int card,
                                                 int targeting_player, int targeting_card);
#endif

/* October 2022 spell-cost payment and native Improvise frontend. */
#ifndef SHANDALAR
int charge_spell_cost(card_data_t *cd, int player, int card);
int improvise(int player, int card, event_t event);
#endif

/* October 2022 counter-entry and subtype-target trigger helpers. */
#ifndef SHANDALAR
const target_t *becomes_target_of_subtype_spell(int player, int card, event_t event, int t_player,
                                               int t_card, int controlled_by,
                                               resolve_trigger_t trigger_mode,
                                               int targeting_subtype);
void test_enters_the_battlefield_with_counters(int player, int card, event_t event,
                                                    int t_player, test_definition_t *test,
                                                    counter_t type, int number);
#endif

/* October 2022 EXE-owned combat-AI accumulators (32-bit lvalues). */
#ifndef SHANDALAR
#define check_abilities_power combat_eval_power
#define check_abilities_toughness combat_eval_toughness
#define check_abilities_keywords combat_eval_abilities
#endif

/* October 2022 native hand reveal and counter-based continuous boosts. */
#ifndef SHANDALAR
typedef char recovery_ec_definition_layout[(sizeof(ec_definition_t) == (sizeof(void *) == 8 ? 32 : 28) && offsetof(ec_definition_t, target_player) == 0 && offsetof(ec_definition_t, who_choses) == 4 && offsetof(ec_definition_t, effect) == 8 && offsetof(ec_definition_t, cards_to_reveal) == 12 && offsetof(ec_definition_t, qty) == 16 && offsetof(ec_definition_t, ai_selection_mode) == 20 && offsetof(ec_definition_t, special_selection_function) == 24) ? 1 : -1];
int reveal_cards_from_your_hand(int player, int card, test_definition_t *this_test);
void boost_creatures_by_counters(int player, int card, event_t event, int counter_type,
                                      int amount, int pow, int tou, int key, int s_key, bct_t flags);
int new_effect_coercion(ec_definition_t *this_definition, test_definition_t *this_test);
int exile_top_x_card_you_may_play_them(int player, int card, int howmany,
                                            test_definition_t *test, int t_player,
                                            mpcfe_mode_t flags);
#endif

/* October 2022 graveyard, sustained-pump and Suspend-target helpers. */
#ifndef SHANDALAR
void seek_grave_to_reanimate_this_turn(int player, int t_player, int selected_type,
                                            reanimate_mode_t mode);
int pump_until_source_is_in_play_and_tapped(int player, int card, int t_player, int t_card,
                                                 int pow, int tou, int key, int s_key, int mode);
int seek_grave_for_id_to_reanimate(int player, int card, int t_player, int id,
                                        reanimate_mode_t mode);
#endif

/* October 2022 Devil token, Overload and creature-mana helpers. */
#ifndef SHANDALAR
void make_devil(int s_player, int s_card, int t_player, int qty, int sleight);
int pay_overload(int player, int card, int colorless, int black, int blue, int green, int red,
                      int white);
int overload(int player, int card, event_t event, int colorless, int black, int blue,
                  int green, int red, int white);
int mana_producing_creature_all_one_color(int player, int card, event_t event,
                                               int reluctance_to_fight, color_test_t available,
                                               int num_mana);
#endif

/* October 2022 permanent-copy and exile-play helpers. */
#ifndef SHANDALAR
int copy_token_characteristics_for_clone(int player, int card, int t_player, int t_card);
int real_shapeshift_target(int src_player, int src_card, int t_player, int t_card,
                                int turn_into_player, int turn_into_card, int mode);
int effect_may_play_card_from_exile(int player, int card, event_t event);
int create_may_play_card_from_exile_effect(int player, int card, int whose_exile_zone,
                                                int csvid, mpcfe_mode_t mode);
#endif

/* October 2022 Hogaak Convoke/Delve and mana text APIs. */
#ifndef SHANDALAR
int can_cast_hogaak(int player, int card, event_t event, int from_grave);
int charge_mana_hybrid_to_hogaak_convoke(int player, int card, int number, int first_color,
                                         int second_color, int colorless);
int cast_hogaak(int player, int card, event_t event, int from_grave);
void mana_into_string(int cless, int black, int blue, int green, int red, int white,
                           test_definition_t *this_test);
int will_tap_permanent_for_convoke(int player, int card, int *clrs);
#endif

/* October 2022 counter-ability eligibility and cycling state. */
#ifndef SHANDALAR
const char *target_is_attached_to_creature(int who_chooses, int player, int card,
                                          int targeting_player, int targeting_card);
int can_counter_activated_ability(int player, int card, event_t event,
                                       target_definition_t *td);
int can_counter_triggered_ability(int player, int card, event_t event,
                                       target_definition_t *td);
extern int card_is_being_cycled;
#endif

/* October 2022 native activated-ability counter actions. */
#ifndef SHANDALAR
int cast_counter_activated_ability(int player, int card, int target_pos);
int validate_counter_activated_ability(int player, int card, target_definition_t *td,
                                            int target_pos);
void raw_counter_activated_ability(int tgt_player, int tgt_card);
int resolve_counter_activated_ability(int player, int card, target_definition_t *td,
                                           int target_pos);
void get_config_data(int config, int item, int *result);
#endif

/* October 2022 Proliferate helpers with native target layout. */
#ifndef SHANDALAR
void proliferate_auto_single_permanent_or_player(int player, int card, int p, int c);
void proliferate_manual_single_permanent_or_player(int player, int card, int p, int c,
                                                        int add_untargettable);
void proliferate(int player, int card);
#endif

/* October 2022 native multiple-X mana charging. */
#ifndef SHANDALAR
#endif

/* October 2022 native rules-text normalization. */
#ifndef SHANDALAR
void get_rules_text(char *out_buf, int player, int card, int remove_reminder_text);
#endif

/* October 2022 native Windows date, clock and delay helpers. */
#ifndef SHANDALAR
char *localtime_date(void);
int localtime_hour_minute(void);
int localtime_hour(void);
int time_in_ms(void);
void sleepms(int ms);
#endif

/* October 2022 native pack expansion identifiers and public utilities. */
#ifndef SHANDALAR
int is_valid_pack(EXPANSION_t expansion, int booster);
int pack_size(EXPANSION_t expansion, int booster);
void announce_expansion_choice(int player, int card, EXPANSION_t expansion);
#endif

/* October 2022 native weighted pack generation and self-check entry point. */
#ifndef SHANDALAR
int make_pack(EXPANSION_t expansion, int booster, int *out_csvids);
int test_packs(int run_time_test);
#endif

/* October 2022 native pack selection flags and chooser. */
#ifndef SHANDALAR
typedef enum {
  PACK_0 = 0, PACK_ALLOW_BOOSTER = 1, PACK_ALLOW_STARTER = 2, PACK_ALLOW_CANCEL = 4
} pack_flags_t;
int choose_packs(int num_packs, pack_flags_t flags, EXPANSION_t *expansions, int *is_booster);
#endif

/* October 2022 graveyard-replacement helpers with native filter layout. */
#ifndef SHANDALAR
void if_a_card_would_be_put_into_graveyard_from_play_exile_it_instead(
    int player, int card, int event, int t_player, test_definition_t *test);
int if_a_card_would_be_put_into_graveyard_from_library_do_something_instead(
    int player, int card, int event, int t_player, resolve_trigger_t trigger_mode,
    test_definition_t *test);
int if_a_card_would_be_put_into_graveyard_from_anywhere_but_library_do_something_instead(
    int player, int card, int event, int t_player, resolve_trigger_t trigger_mode,
    test_definition_t *test);
void if_a_card_would_be_put_into_graveyard_from_anywhere_exile_it_instead(
    int player, int card, int event, int t_player, test_definition_t *test);
#endif

/* October 2022 Personal Incarnation owner-controlled legacy. */
#ifndef SHANDALAR
int effect_personal_incarnation(int player, int card, event_t event);
#endif

/* October 2022 commander, expansion-viewer and fixed-mana helpers. */
#ifndef SHANDALAR
int is_commander_in_command_zone(int player);
int show_deck_force_expansion(int player, const int *deck, int num_cards, const char *prompt,
                                   int suppress_done_label, const char *done_label, EXPANSION_t expansion);
int mana_producer_fixed(int player, int card, event_t event, int base_color);
int engine_mana_producer_fixed(int player, int card, event_t event, int base_color);
#endif

/* October 2022 stack, activation, trigger-response and deck/opponent utilities. */
#ifndef SHANDALAR
int compute_and_check_casting_cost(int player, int unused, int card);
int create_legacy_activate_from_iid(int player, int iid, CardFunction func_ptr, int t_player,
                                    int t_card);
int fx_activation_906(int player, int card, event_t event);
int put_card_on_stack(int player, int card, int second_call);
int set_paying_for_spell(int paying);	// Returns the previous setting; see duel_mana.c
void produce_nonspell_mana(int player, int amount);
void limit_nonspell_mana(int player, int most);
extern int g_nonspell_mana[2];	// Colorless mana in the pool that can't be spent to cast spells
int put_card_on_stack2(int player, int card);
void allow_response_to_trigger(int player, int card);
int limit_allowed_in_deck(int csvid);
int random_rogue(void);
#endif

/* October 2022 combat legality, blocker selection and speculative stat setup. */
#ifndef SHANDALAR
int minimum_blockers(int player, int card);
int is_legal_block_impl(int blocking_player, int blocking_card, int blocked_player,
                             int blocked_card, keyword_t abils, int ignored_previously_landwalks);
int is_legal_block(int blocking_player, int blocking_card, int blocked_player,
                        int blocked_card);
void human_assign_blockers(int player);
void setup_ai_combat_data(int player);
#endif

/* October 2022 combat search and EXE-owned defending-player word. */
#ifndef SHANDALAR
#define ai_combat_defending_player ai_blocker_player
void dispatch_event_raw(event_t event);
void ai_assign_blockers(int player);
int ai_choose_attackers(int player);
#endif

/* October 2022 displayed-instance copy and legacy/keyword text helpers. */
#ifndef SHANDALAR
typedef struct inst_and_ext_t inst_and_ext_t;
int memcpy_displayed_inst_and_ext(inst_and_ext_t *dest, int player, int card);
void legacy_name_or_text(char *str, int player, int card, event_t event);
void keywords_to_str(char *dest, keyword_t keywords, sp_keyword_t spkeywords);
#endif

/* October 2022 draft orchestration and life-as-black-mana checks. */
#ifndef SHANDALAR
int card_draft(int player, int card, event_t event);
int has_mana_multi_a(int player, int colorless, int black, int blue, int green, int red,
                          int white);
int has_mana_multi(int player, int colorless, int black, int blue, int green, int red,
                        int white);
#endif

/* October 2022 complete mana-payment engine and resolving frontends. */
#ifndef SHANDALAR
int charge_mana(int player, color_t color, int amount);
int charge_mana_multi(int player, int colorless, int black, int blue, int green, int red,
                           int white);
int charge_mana_multi_a(int player, int colorless, int black, int blue, int green, int red,
                             int white, int artifact);
int charge_mana_while_resolving(int player, int card, event_t event, int charged_player,
                                     color_t color, int amount);
int charge_mana_while_resolving_csvid(int csvid, event_t event, int charged_player,
                                           color_t color, int amount);
int charge_mana_multi_while_resolving(int player, int card, event_t event, int charged_player,
                                           int colorless, int black, int blue, int green, int red,
                                           int white);
int charge_mana_multi_while_resolving_csvid(int csvid, event_t event, int charged_player,
                                                 int colorless, int black, int blue, int green,
                                                 int red, int white);
int charge_mana_hybrid_while_resolving(int player, int card, event_t event, int amt_colored,
                                            color_t first_color, color_t second_color,
                                            int amt_colorless);
#endif

/* October 2022 stack proxies, cast finalization and mana activation. */
#ifndef SHANDALAR
void put_card_or_activation_onto_stack(int player, int card, event_t event, int a4, int a5);
void recopy_card_onto_stack(int a1);
void allow_response_to_activation(int player, int card);
int finalize_activation(int player, int card);
int put_card_on_stack3(int player, int card);
int is_a_tappable_mana_source(int player, int card);
void tap_card_for_mana(int player, int card);
#endif

/* October 2022 engine state, legacy construction and mana formatting/autotapping. */
#ifndef SHANDALAR
extern int override_xx;
void count_colors_of_lands_in_play(void);
void phase_changed(int player, int new_phase);
int effect_asterisk(int player, int card, event_t event);
int create_legacy_effect_exe(int player, int card, int iid, int t_player, int t_card);
int create_legacy_effect_from_iid(int player, int iid, int (*func_ptr)(int, int, event_t),
                                       int t_player, int t_card);
void format_manacost_into_global_allpurpose_buffer(int ignored, int *mana_cost_array,
                                                        int x_so_far, int max_x);
int autotap_mana_source(int player, int card);
void reset_subtypes_from_instance(card_instance_t *inst, iid_t iid);
void reset_subtypes(card_instance_t *inst, iid_t iid);

/* Original subtype-legacy modes; distinct from generic_aura_flags_t. */
enum { ADD_SUBTYPE = 1, FORCE_SUBTYPE = 2 };
#endif

/* October 2022 turn flow, combat eligibility, display comparison and untap phasing. */
#ifndef SHANDALAR
int can_attack(int player, int card);
int card_instances_should_be_displayed_identically(card_instance_t *inst1,
                                                        card_instance_t *inst2);
int determine_start_duel_winner(void);
int is_anyone_dead(void);
int untap_phase(int player);
int upkeep_phase(int player);
int sub_495BE0(int plr);
void untap_phasing(int player, int shimmering_lands, int curse_flag);
#endif

/* October 2022 mana draining and AI phase/choice bookkeeping. */
#ifndef SHANDALAR
void mana_burn(void);
void minimize_nondraining_mana(void);
int remember_ai_value(int player, int value);
int recorded_rand(int player, int upperbound);
int check_timer_for_ai_speculation(void);
int ai_decision_phase(int player, int *phase_code_to_go_to,
                           int *becomes_second_arg_of_main_phase_and_discard_phase,
                           int *becomes_third_arg_of_main_phase);
#endif

/* October 2022 complete AI snapshots, save supplement and support helpers. */
#ifndef SHANDALAR
void backup_data_for_ai(void);
void restore_data_for_ai(void);
void backup_data_for_ai_0(void);
void restore_data_for_ai_0(void);
int save_or_load_supplement(int status);
void human_autotap_for_mana(int player, int *amt, int *unknown_v46, int unknown_v47);
int check_destroys_if_blocked(int attack_player, int attack_card, int defend_player,
                                   int defend_card);
#endif

/* October 2022 mana choice, availability, production and Wild Growth helpers. */
#ifndef SHANDALAR
void declare_mana_available_any_combination_of_colors(int player, color_test_t available,
                                                           int amount);
void produce_mana_multi(int player, int cless, int black, int blue, int green, int red,
                             int white);
int produce_mana_any_combination_of_colors(int player, color_test_t available, int num_mana,
                                                const char *prompt);
void produce_mana_when_subtype_is_tapped(int allowed_player, event_t event, int type,
                                              int subtype, color_t color, int amount);
int wild_growth_aura(int player, int card, event_t event, int subtype, color_t color,
                          int amount);
int wild_growth_aura_all_one_color(int player, int card, event_t event, int subtype,
                                        color_test_t available, int num_mana);
int wild_growth_aura_any_combination_of_colors(int player, int card, event_t event,
                                                    int subtype, color_test_t available,
                                                    int num_mana);
#endif

/* October 2022 land and creature mana sources and replacement queries. */
#ifndef SHANDALAR
int all_lands_are_basiclandtype(int player, int card, int event, int whose_lands,
                                     int land_color, int land_subtype);
int get_colors_of_mana_land_could_produce_ignoring_costs(int player, int card);
int tap_a_permanent_you_control_for_mana(int player, int card, event_t event, type_t type,
                                              int32_t subtype, color_t color, int amount);
int permanents_you_control_can_tap_for_mana_all_one_color(int player, int card, event_t event,
                                                               type_t type, int32_t subtype,
                                                               color_test_t available, int num_mana);
int permanents_you_control_can_tap_for_mana(int player, int card, event_t event, type_t type,
                                                 int32_t subtype, color_t color, int amount);
int sac_land_tapped(int player, int card, event_t event, int base_color, int color1,
                         int color2);
int two_mana_land(int player, int card, event_t event, color_t color1, color_t color2);
int mana_producing_creature_multi(int player, int card, event_t event, int reluctance_to_fight,
                                       int colorless, int black, int blue, int green, int red,
                                       int white);
int mana_producing_creature(int player, int card, event_t event, int reluctance_to_fight,
                                 color_t color, int amount);
int mana_producer(int player, int card, event_t event);
int enchanted_land_has_T_add_n_mana_of_any_one_color(int player, int card, event_t event,
                                                          int amt);
int mana_producer_tapped(int player, int card, event_t event);
int sac_land(int player, int card, event_t event, int base_color, int color1, int color2);
#endif

/* October 2022 color/subtype hacks, sleight text/masks and AI cache. */
#ifndef SHANDALAR
int get_hacked_color(int player, int card, int color);
int get_sleighted_color(int player, int card, int color);
int get_colors_to_sleight_from_text(int csvid);
int get_hacked_subtype(int player, int card, int orig_subtype);
const char *get_hacked_land_text(int player, int card, const char *fmt, ...);
int get_sleighted_protection(int player, int card, int orig_prot);
const char *get_sleighted_color_text2(int player, int card, const char *fmt,
                                           int orig_color_t_1, int orig_color_t_2);
const char *get_sleighted_color_text(int player, int card, const char *fmt, int orig_color_t);
int get_sleighted_color_test(int player, int card, int orig_color_test);
int color_to_color_test(int color);
int ai_can_sleight_card(int player, int card);
#endif

/* October 2022 color queries/changes, word scanners, counts and selectors. */
#ifndef SHANDALAR
int get_global_color_hack(int player);
int get_color(int player, int card);
int get_color_by_internal_id_no_hack(int internal_id);
int get_color_by_internal_id(int player, int internal_id);
int legacy_change_color(int player, int card, event_t event);
void change_color(int player, int card, int t_player, int t_card, color_test_t new_color,
                       change_color_t mode);
int get_hacked_walk(int player, int card, int orig_walk);
int keyword_to_color(int keyword);
int get_colors_to_hack_from_csvid(int csvid);
int is_colorless(int player, int card);
int colors_shared(int clr1, int clr2);
int has_my_colors(int player, int card, int t_player, int t_card);
int real_count_colors(int clr);
int count_colors(int player, int card);
int evaluate_colors(int color1, int color2);
int is_monocolor_hybrid(card_ptr_t *cp);
int select_a_color(int player);
#endif

/* October 2022 card names, shared-name actions, legacy naming and type text. */
#ifndef SHANDALAR
const char *get_card_name_by_id(int csvid);
const char *get_card_name_by_instance(card_instance_t *instance);
const char *get_card_or_subtype_name(int subtype_or_csvid);
int create_card_name_legacy(int player, int card, int id);
int create_hardcoded_subtype_name_legacy(int player, int card, int subtype);
int create_subtype_name_legacy(int player, int card, int subtype);
int create_legacy_name_with_rfg_check(int player, int card, int owner, int iid);
int get_card_name(int player, int card);
int has_same_name(int player, int card, int player2, int card2);
void damage_creature_and_all_the_others_with_the_same_name(int player, int card, int t_player,
                                                                int t_card, int dmg);
int tutor_card_with_the_same_name(int player, int card, int who_tutors, int t_player,
                                       int tutor_from, int tutor_to, int must_tutor);
int count_permanents_by_name(int player, type_t type, int csvid);
int ai_name_a_random_csvid(int player, int card, int t_player, type_t type,
                                test_definition_t *test);
int name_a_card(int player, int ai_player, test_definition_t *test, int mode);
int alternate_legacy_text(int textnum, int player, int legacycard);
char *type_text(char *buf, int maxlen, type_t type, type_text_t flags);
#endif

/* October 2022 tap/untap, ability disabling and AI scoring. */
#ifndef SHANDALAR
int select_permanent_to_disable(int player, int card, target_definition_t *td,
                                     const char *prompt, test_definition_t *test);
void activated_abilities_disabler_enters_bf(int player, int card, int action);
int activated_abilities_disabler(int player, int card, event_t event, int action);
void ai_modifier_for_land_untappers(int player, int card, int target_pos);
void ai_modifier_for_haste_granting_effects(int player, int card);
void ai_modifier_for_targeted_card_drawing(int player, int card, int target_pos,
                                                int cards_to_draw);
void ai_modifier_for_act_of_treason(int player, int card);
int aot_like_spell(int player, int card, event_t event, target_definition_t *td,
                        const char *msg, int additional_flags);
void ai_mod_for_tap_effects(int player, int card, int target_pos);
void ai_mod_for_untap_effects(int player, int card, int target_pos, int total_mana_spent);
void untap_only_1_permanent_per_upkeep(int player, int card, event_t event, int t_player,
                                            int type);
void untap_permanents_during_opponents_untap(int player, int card, type_t types,
                                                  int *where_to_store);
void untap_lands(int player, int card, int num_lands);
void remove_summoning_sickness(int player, int card);
void remove_from_combat(int player, int card);
#endif

/* October 2022 type changes, animation, copying and cleanup. */
#ifndef SHANDALAR
void type_uncounterable(int player, int card, event_t event, int t_player, int type,
                             test_definition_t *this_test);
int is_artifact_creature_by_internal_id(int iid, intptr_t unused1, int unused2, int unused3);
void global_type_change(int player, int card, event_t event, int t_player, int added_type,
                             test_definition_t *this_test, int pow, int tou, int key,
                             int subtype, int clr);
int type_change_legacy(int player, int card, event_t event);
int turn_into_artifact(int player, int card, int t_player, int t_card, int mode);
int turn_into_creature(int player, int card, int t_player, int t_card, int mode, int pow,
                            int tou);
int artifact_animation(int player, int card, int t_player, int t_card, int mode, int pow,
                            int tou, int abilities, int sp_abilities);
int real_land_animation2(int player, int card, int t_player, int t_card, int mode, int pow,
                              int tou, int key, int s_key, int clr);
int land_animation2(int player, int card, int t_player, int t_card, int mode, int pow, int tou,
                         int key, int s_key, int clr, test_definition_t *this_test);
void land_animation(int player, int card);
void true_transform(int player, int card);
int manland_shared(int player, int card, event_t event, int colorless, int black, int blue,
                        int green, int red, int white);
int manland_animated(int player, int card, event_t event, int colorless, int black, int blue,
                          int green, int red, int white);
int manland_normal(int player, int card, event_t event, int colorless, int black, int blue,
                        int green, int red, int white);
int shapeshift_target(int src_player, int src_card, int t_player, int t_card,
                           int turn_into_player, int turn_into_card, int mode);
#endif

/* October 2022 card type, mana-value, PT and battlefield queries. */
#ifndef SHANDALAR
int is_planeswalker(int player, int card);
int is_what(int player, int card, int test_type);
int get_base_power(int player, int card);
int get_base_power_iid(int owner, int iid);
int get_base_toughness(int player, int card);
int get_base_toughness_iid(int owner, int iid);
int get_cmc_by_internal_id(int iid);
int get_cmc(int player, int card);
int get_highest_power(int player);
int get_power_sum(int player);
int count_defenders(int player);
int count_creatures_by_toughness(int player, int pow, int mode);
int count_creatures_by_power(int player, int pow, int mode);
int get_highest_cmc_nonland(int player);
int get_highest_cmc(int player, type_t type);
int get_most_common_cmc_in_hand(int player, type_t type);
int get_most_common_cmc_nonland(int player);
int count_permanents_by_type(int player, type_t type);
int count_permanents_by_color(int player, int selected_type, int selected_color);
int count_cards_by_id(int player, int id);
int check_battlefield_for_subtype(int what_player, int type, int subtype);
int count_subtype(int what_player, int type, int subtype);
int count_shrines(int player, int card);
#endif

/* October 2022 card state, land and mana-cost helpers. */
#ifndef SHANDALAR
int is_token(int player, int card);
int is_x_spell(int player, int card);
int is_hardcoded_card(int player, int card);
int is_valid_card(int id);
int is_stolen(int player, int card);
int is_target(int player, int card, int controller_of_effect);
int is_sick(int player, int card);
int is_animated_and_sick(int player, int card);
int is_attacking(int player, int card);
card_instance_t *in_play_and_attacking(int player, int card);
int check_state(int player, int card, int state);
int check_status(int player, int card, int status);
void add_state(int player, int card, int state);
void remove_state(int player, int card, int state);
void add_status(int player, int card, int status);
void remove_status(int player, int card, int status);
void state_untargettable(int player, int card, int mode);
int tap_card(int player, int card);
void untap_card(int player, int card);
int is_creature_dead(void);
int has_dead_creature(int player);
card_instance_t *has_activation_on_stack(int player, int card);
int is_basic_land_by_id(int id);
int is_basic_land(int player, int card);
int is_mana_producer_land(int player, int card);
int has_no_mana_cost(int player, int card);
card_data_t *get_card_data(int player, int card);
#endif

/* October 2022 damage prevention and Fog helpers. */
#ifndef SHANDALAR
int no_combat_damage_this_turn(int player, int card, event_t event);
void negate_combat_damage_this_turn(int player, int card, int t_player, int t_card,
                                         int alternate_legacy_text_number);
int damage_cannot_be_prevented_until_eot_legacy(int player, int card, event_t event);
int no_damage_this_turn(int player, int card, event_t event);
int my_damage_cannot_be_prevented(int player, int card, event_t event);
int fog_effect_legacy(int player, int card, event_t event);
int activate_next_damage_shield(int player, int card, event_t event, int id);
int prevent_damage(int damage_player, int damage_card_index, int amount);
void prevent_the_next_n_damage(int player, int card, int t_player, int t_card, int amount,
                                    prevent_t flags, int redir_to_player, int redir_to_card);
int fog_effect(int player, int card);
void negate_damage_this_turn(int player, int card, int t_player, int t_card, int unused);
int prevent_all_damage_to_target(int player, int card, int t_player, int t_card, int mode);
int prevent_all_damage(int player, int card, event_t event);
void damage_target_creature_or_player(int t_player, int t_card, int amount, int source_player,
                                           int source_card);
int damage_cannot_be_prevented_until_eot(int player, int card);
void prevent_all_my_damage(int player, int card, event_t event, int flags);
int prevent_all_damage_dealt_by_target(int player, int card, int t_player, int t_card,
                                            int flags);
int prevent_damage_until_eot_legacy(int player, int card, event_t event);
int prevent_damage_until_eot(int player, int card, int t_player, int t_card, int maximum);
#endif

#ifdef __cplusplus
}
#endif


#ifdef __cplusplus
extern "C" {
#endif
#include "shandalar_exe_functions.h"
#include "shandalar_exe_globals.h"
#include "shandalar_exe_2022.h"
#ifdef __cplusplus
}
#endif
#endif
