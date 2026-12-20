#include <ctype.h>
#include <limits.h>

#include "manalink.h"
#include "../graveyard_deaths.h"
#include "../zone_actions.h"
#include "platform/file_io.h"
#include "platform/user_settings.h"

static void increase_trap_condition_impl(int player, int trap, int val, int add);

/* Shared helper declarations. */
int get_stormcolor_count(int player, color_t clr);
void increment_storm_count(int player, int mode);
int get_specific_storm_count(int player);
int get_storm_count(void);
int get_stormcreature_count(int k);

/* October 2022 independent game-mode flags. */
other_game_mode_t other_game_mode;

extern int mulligans_complete[2];

int hack_allow_sorcery_if_rules_engine_is_only_effect = 0;

static int vanguard_avatar[2][10];
static int vcount[2] = {0, 0};
static int companion[2][10];
static int ccount[2];
int companion_effect(int player, int card, event_t event);
#ifdef CARDS_IN_HAND_THIS_TURN	// unused
static int cards_in_hand_this_turn[2][100];
#endif
static intptr_t settings[SETTING_MAX_PLUS_1] = { 0 };
static event_t actual_event = -1;
static int challenge = 0;
static int rules_engine_card[2] = {-1,-1};
static int deadbox_card[2] = {-1,-1};
static int starting_life_total[2] = {20,20};
static int force_init_upkeep = 0;

/* Current targets usage
 * [0], [1], [2], [4]:	activate_cards_in_hand().  No need to exhaustively sort them out just yet.
 * [3]:					Unused, but currently set to -1 in activate_cards_in_hand()'s EVENT_ACTIVATE handler.
 * [5]-[17]:			Assigned in rules_engine_globals_t.
 * [18]:				Counter storage. */

// Storage is contiguous with Rules Engine's full targets array.
typedef struct
{
  target_t targets[5];	// For use in activate_cards_in_hand().
  uint16_t shorts_per_turn[TRAP_NUMSHORTS_SHORTS_PER_TURN];
  uint8_t unassigned1[20];	// Unassigned storage is spaced out so that values of any given size can be added without invalidating savegames.
  uint16_t shorts_persistent[TRAP_NUMSHORTS_SHORTS_PERSISTENT];
  uint8_t unassigned2[16];
  uint8_t bytes_per_turn[TRAP_NUMBYTES_BYTES_PER_TURN];
  uint8_t unassigned3[10];
  uint8_t bytes_persistent[TRAP_NUMBYTES_BYTES_PERSISTENT];
  uint8_t unassigned4[6];
  uint8_t nybbles_per_turn[TRAP_NUMBYTES_NYBBLES_PER_TURN];
  uint8_t unassigned5[5];
  uint8_t bits_per_turn[TRAP_NUMBYTES_BITS_PER_TURN];
  uint8_t unassigned6[3];
  uint8_t bits_persistent[TRAP_NUMBYTES_BITS_PERSISTENT];
  uint8_t unassigned7[3];
  target_t counters;
} PACKED rules_engine_globals_t;

STATIC_ASSERT(sizeof(rules_engine_globals_t) == sizeof(((card_instance_t*)(NULL))->targets), sizeof_rules_engine_globals_t_must_match_target_array);

intptr_t get_setting(int thing){
	return settings[thing];
}

// exe interface - no longer used
void set_draft(void){
}
void set_momir(void){
}
void set_testing(void){
}
void set_none(void){
}

int get_momir(void){
	return singleplayer_mode == SPM_MOMIR;
}

static int get_challenge(void){
	return challenge;
}

void set_challenge(int m){
	challenge = m;
	set_challenge_round_to_0();
	ante = 0;
}

static int check_deck_legality(void){
	int vintage_legal = 1;
	int legacy_legal = 1;
	int illegal_card = -1;

	int *deck = deck_ptr[HUMAN];
	int new_deck[500];
	int i;
	unsigned int j=0;
	for(i = 0; i < 500; i++){
		new_deck[i] = -1;
	}
	for(i = 0; i < 500; i++){
		if( deck[i] > -1 ){
			new_deck[i] = cards_data[ deck[i] ].id;
		}
		else{
			new_deck[i] = -1;
			j = i;
			i = 500;
		}
	}

	// deck too small
	if( count_deck(HUMAN) < 52 && gauntlet_round == 0 ){
		return 0;
	}

	uint8_t counts[available_slots + 1];
	memset(counts, 0, sizeof(counts));
	for(i = 0; i <= available_slots; ++i)
		counts[i] = 0;

	for(j = 0; j < 500; ++j)
		if( new_deck[j] >= 0 && new_deck[j] <= available_slots && counts[new_deck[j]] < 255 )
			++counts[new_deck[j]];

	int k;
	for(k = 0; k < 500; ++k){
		int csvid = new_deck[k];
		if ( csvid < 0 || new_deck[k] > available_slots || counts[csvid] <= 0 )
			continue;

		int count = counts[csvid];

		if( count > 4 ){
			int lim = limit_allowed_in_deck(csvid);
			if( count > lim ){
				int card_added = add_card_to_hand(HUMAN, get_internal_card_id_from_csv_id(csvid));
				card_instance_t *target = get_card_instance(HUMAN, card_added);
				target->state |= STATE_INVISIBLE;
				--hand_count[HUMAN];
				return card_added;
			}
		}

		if( (cards_ptr[csvid]->flags & CPF_RESTRICTED_VINTAGE) && vintage_legal && count > 1 ){
			vintage_legal = 0;
			illegal_card = csvid;
		}

		if( (cards_ptr[csvid]->flags & CPF_BANNED_VINTAGE) && vintage_legal ){
			vintage_legal = 0;
			illegal_card = csvid;
		}

		if( (cards_ptr[csvid]->flags & CPF_BANNED_LEGACY) && legacy_legal ){
			legacy_legal = 0;
			illegal_card = csvid;
		}
	}

	if( legacy_legal || vintage_legal ){
		return -1;
	}
	int card_added =  add_card_to_hand(HUMAN, get_internal_card_id_from_csv_id(illegal_card)  );
	card_instance_t *target = get_card_instance(HUMAN, card_added);
	target->state |= STATE_INVISIBLE;
	--hand_count[HUMAN];
	return card_added;
}

/* One line of config.txt, or of the player's own settings: 1 if it is known,
 * blank or a comment. */
static int parse_setting_line(const char *p)
{
  // skip whitespace
  while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')
    ++p;
  switch (*p)
  {
#define CFG(str, settingnum)                                                                       \
  if (_strnicmp(p, str ":", strlen(str ":")) == 0)                                               \
  {                                                                                                \
    settings[settingnum] = atoi(p + strlen(str ":"));                                              \
    return 1;                                                                                      \
  }
#define CFGSTR(str, settingnum)                                                                    \
  if (_strnicmp(p, str ":", strlen(str ":")) == 0)                                               \
  {                                                                                                \
    const char *q = p + strlen(str ":");                                                           \
    while (isspace(*q))                                                                            \
      ++q;                                                                                         \
    char *dup = strdup(q);                                                                         \
    char *r = dup + strlen(dup) - 1;                                                               \
    while (r > dup && isspace(*r))                                                                 \
    {                                                                                              \
      *r = 0;                                                                                      \
      --r;                                                                                         \
    }                                                                                              \
    if (*dup)                                                                                      \
      settings[settingnum] = (intptr_t)dup;                                                        \
    return 1;                                                                                      \
  }
        case '/':
        case 0:
          // Ignore blank lines and lines starting with /
          return 1;
        case 'a':
        case 'A':
          CFGSTR("AbilityIconFile", SETTING_ABILITY_ICON_FILE);
          CFG("AbilityIconMax", SETTING_ABILITY_ICON_MAX);
          CFG("AbilityIconSize", SETTING_ABILITY_ICON_SIZE);
          CFG("AiDecisionTime", SETTING_AI_DECISION_TIME);
          CFG("AiUsesRulesEngine", SETTING_AI_USES_RULES_ENGINE);
          CFG("AlphabetizeDeck", SETTING_ALPHABETIZE_DECK);
          CFG("Archenemy", SETTING_ARCHENEMY);
          CFG("AttachEquipment", SETTING_ATTACH_EQUIPMENT);
          CFG("AutoHaste", SETTING_AUTO_HASTE);
          CFG("AutoMill", SETTING_AUTO_MILL);
          CFG("AutotapArtifacts", SETTING_AUTOTAP_ARTIFACTS);
          CFG("AutotapCreatures", SETTING_AUTOTAP_CREATURES);
          break;
        case 'c':
        case 'C':
          CFG("ChallengeMode", SETTING_CHALLENGE_MODE);
          CFG("CheckDeckLegality", SETTING_CHECK_DECK_LEGALITY);
          CFG("CrippleAI", SETTING_CRIPPLE_AI);
          break;
        case 'd':
        case 'D':
          CFG("DuhMode", SETTING_DUH_MODE);
          CFG("Debug", SETTING_DEBUG);
          break;
        case 'h':
        case 'H':
          CFG("HandSize", SETTING_HAND_SIZE);
          break;
        case 'm':
        case 'M':
          CFG("ManaBurn", SETTING_MANA_BURN);
          CFG("MinPicsToRandomize", SETTING_MIN_PICS_TO_RANDOMIZE);
          break;
        case 'o':
        case 'O':
          CFG("OldPWRules", SETTING_OLD_PW_RULES);
          CFG("OpponentSkill", SETTING_OPPONENT_SKILL);
          break;
        case 'q':
        case 'Q':
          CFG("QuickStart", SETTING_QUICK_START);
          break;
        case 'r':
        case 'R':
          CFG("RulesEngine", SETTING_RULES_ENGINE);
          break;
        case 's':
        case 'S':
          CFG("SmallCardSize", SETTING_SMALLCARD_SIZE);
          CFG("SmartTarget", SETTING_SMART_TARGET);
          break;
        case 't':
        case 'T':
          CFG("TournamentMode", SETTING_TOURNAMENT_MODE);
          break;
        case 'u':
        case 'U':
          CFG("UnlimitedMana", SETTING_UNLIMITED_MANA);
          break;
        case 'v':
        case 'V':
          CFG("VerifyHandCount", SETTING_VERIFY_HAND_COUNT);
          break;
#undef CFG
#undef CFGSTR
  }
  return 0;
}

void read_settings(void)
{
  // Only read config once
  if (settings[SETTING_SETTING_FILE_READ] == 0)
  {
    settings[SETTING_SETTING_FILE_READ] = 1;

    // Default values
    settings[SETTING_ABILITY_ICON_FILE] = (intptr_t)("Abilities.pic");
    settings[SETTING_ABILITY_ICON_MAX] = 26;
    settings[SETTING_HAND_SIZE] = 8;
    settings[SETTING_MIN_PICS_TO_RANDOMIZE] = 15;
    settings[SETTING_RULES_ENGINE] = 1;
    settings[SETTING_OPPONENT_SKILL] = 3;

    // if the config file exists, then read in the config settings
    char buffer[200];
    SDL_IOStream *file = shandalar_open_file_io("config.txt", "r");
    if (file != NULL)
    {
      settings[SETTING_SETTING_FILE_READ] = 2;
      while (shandalar_io_gets(buffer, 200, file))
      {
        if (!parse_setting_line(buffer))
          popup("config.txt", "Unknown line in config.txt: \"%s\"", buffer);
      }
      shandalar_io_close(file);
    }
    /* The player's own choices from the settings screen win. Keys the
     * engine does not know belong to the host. */
    for (int i = 0; i < shandalar_user_settings_count(); ++i)
    {
      char line[300];
      snprintf(line, sizeof(line), "%s:%s", shandalar_user_settings_key(i),
               shandalar_user_settings_value(i));
      parse_setting_line(line);
    }
    opponent_skill = settings[SETTING_OPPONENT_SKILL];
  }
}

/* One "Key:value" from the settings screen, at once (for what a duel in
 * progress can take, like the card size). */
void manalinkeh_apply_setting_line(const char *line)
{
  read_settings();
  parse_setting_line(line);
}

/* "Debug" in config.txt or on the settings screen asks for the duel's debug
 * menu; challenge mode turns it off. */
int manalinkeh_debug_menu_wanted(void)
{
  read_settings();
  return settings[SETTING_DEBUG] && !settings[SETTING_CHALLENGE_MODE] && !get_challenge();
}

/* Options Magic Duel's engine asks for (see g_duel_manalink_rules). */
int manalinkeh_option_quick_start(void)
{
  read_settings();
  return get_setting(SETTING_QUICK_START);
}

int manalinkeh_option_hand_size(void)
{
  read_settings();
  return get_setting(SETTING_HAND_SIZE);
}

int manalinkeh_option_opponent_skill(void)
{
  read_settings();
  return get_setting(SETTING_OPPONENT_SKILL);
}

/* After the settings screen changed something: read everything again, as at
 * the start. Only between duels; a duel adjusts some settings for itself. */
void manalinkeh_reload_settings(void)
{
  memset(settings, 0, sizeof(settings));
  read_settings();
}

static void read_and_adjust_settings(void){

	read_settings();

	opponent_skill = settings[SETTING_OPPONENT_SKILL];

	// if the challenge file exists, then add the challenge flag and remove debug modes
	if (settings[SETTING_CHALLENGE_MODE] || get_challenge()){
		settings[SETTING_CHALLENGE_MODE] = 1;
		debug_mode = 0;
		settings[SETTING_AUTO_MILL] = 0;
		settings[SETTING_UNLIMITED_MANA] = 0;
		settings[SETTING_AUTO_HASTE] = 0;
		settings[SETTING_QUICK_START] = 0;
		settings[SETTING_CRIPPLE_AI] = 0;
		settings[SETTING_DEBUG] = 0;
	} else {
		// Set exe debug mode
		if (settings[SETTING_DEBUG]){
			debug_mode = 1;
			trace_mode = 0;
		}
		// if we are testing, turn on crippleAI, autohaste, unlimited mana, and
		// quickstart and automill
		if (singleplayer_mode == SPM_TESTING){
			force_init_upkeep = 1;
			settings[SETTING_AUTO_MILL] = 1;
			settings[SETTING_UNLIMITED_MANA] = 1;
			settings[SETTING_AUTO_HASTE] = 1;
			settings[SETTING_QUICK_START] = 1;
			settings[SETTING_CRIPPLE_AI] = 1;
		}
	}

	/* Make sure rules_engine_card and deadbox_card globals are correct.  They need to be reset at each new game and each loaded game, since their placement
	 * will vary on how many times you mulligan and whether they were added midgame by a Wish card or such. */
	int p, c;
	for (p = 0; p <= 1; ++p){
		rules_engine_card[p] = -1;
		deadbox_card[p] = -1;
		for (c = 0; c < 150; ++c){
			if (in_play(p, c)){
				int csvid = get_id(p, c);
				if (csvid == CARD_ID_RULES_ENGINE){
					rules_engine_card[p] = c;
				}
				if (csvid == CARD_ID_DEADBOX){
					deadbox_card[p] = c;
				}
			}
		}
	}
}

static UnorderedMapIntInt card_image_numbers = NULL;

int get_card_image_number(int csvid, int player, int card)
{
  // 0x468160

  // This surely belongs somewhere else.  But so do settings.

  if (__builtin_expect(csvid < 0 || player < 0 || card < 0, 0))
	return 0;

  if (csvid >= 0xffff || !cards_ptr[csvid])	// a freed card type
	return 0;

  int num_pics = cards_ptr[csvid]->num_pics;
  if (__builtin_expect(num_pics <= 1, 1))
	return 0;

  if (__builtin_expect(num_pics < settings[SETTING_MIN_PICS_TO_RANDOMIZE], 1))
	return (card + player) % num_pics;

  int key = (LOWORD(csvid) << 16) | (BYTE0(player) << 8) | BYTE0(card);
  int* prev_value = UnorderedMapIntInt_fetch(&card_image_numbers, key);
  if (__builtin_expect(prev_value != NULL, 1))
	return *prev_value;

  return *(UnorderedMapIntInt_set(&card_image_numbers, key)) = internal_rand(num_pics);

  /* card_image_numbers should likely be cleared when loading a save game or when starting a new one, but the earliest existing injection at game start happens
   * after cards are drawn. */
}

void pregame(void){

	/* This called after *every card drawn* during the initial draw.
	 * There isn't really much of a better place to put it; any earlier and libraries won't have been initialized. */

	hack_allow_sorcery_if_rules_engine_is_only_effect = 0;

	// reset defaults for debug menu add card to hand/bf
	debug_addcard_last_color = COLOR_TEST_ANY;
	debug_addcard_last_type = TYPE_ANY;

	if (game_type != GAMETYPE_SOLO_DUEL){
		singleplayer_mode = 0;	// Seems to be handled by the dialog code already, but I can't find it, and no reason to risk not clearing it.
		other_game_mode = 0;
	}
	int i;
	for (i = 0; i < 50; ++i){
		is_unlocked(0, 0, 0, i);
	}
	// Check for vanguard avatars and companions in the deck or already drawn
	int p, c;
	for (p = 0; p < 2; ++p){
		if( vcount[p] == 0 ){
			mulligans_complete[p] = 0;
			int *deck = deck_ptr[p];
			for (i = 0; i < 500 && deck[i] != -1; i++){
				if (cards_data[deck[i]].cc[2] == 3){
					int csvid = cards_data[deck[i]].id;
					if (csvid == CARD_ID_AVATAR_MOMIR_VIG){
						singleplayer_mode = SPM_MOMIR;
					}
					if (csvid == CARD_ID_ELDER_DRAGON_HIGHLANDER){
						other_game_mode |= OGM_EDH;
					}
					if( vcount[p] < 10 ){
						vanguard_avatar[p][vcount[p]] = csvid;
						vcount[p]++;
					}
				}
			}
			for (c = 0; c < active_cards_count[p]; ++c){
				card_instance_t* instance = get_card_instance(p, c);
				if (instance->internal_card_id >= 0 && cards_data[instance->internal_card_id].cc[2] == 3){
					int csvid = cards_data[instance->internal_card_id].id;
					if (csvid == CARD_ID_AVATAR_MOMIR_VIG){
						singleplayer_mode = SPM_MOMIR;
					}
					if (csvid == CARD_ID_ELDER_DRAGON_HIGHLANDER){
						other_game_mode |= OGM_EDH;
					}
					if( vcount[p] < 10 ){
						vanguard_avatar[p][vcount[p]] = csvid;
						vcount[p]++;
					}
				}
			}
		}
		if( ccount[p] == 0 ){
			int *deck = deck_ptr[p];
			for (i = 0; i < 500 && deck[i] != -1; i++){
				if( query(-1, -1, deck[i], QUERY_COMPANION) ){
					if( ccount[p] < 10 ){
						int k;
						for(k = 0;k<=ccount[p];k++){
							if(companion[p][k] == deck[i]){
								continue;
							}
						}
						companion[p][ccount[p]] = deck[i];
						ccount[p]++;
					}
				}
			}
			for (c = 0; c < active_cards_count[p]; ++c){
				if( p == AI && ccount[p] ){
					break;
				}
				card_instance_t* instance = get_card_instance(p, c);
				if( query(p, c, instance->internal_card_id, QUERY_COMPANION) ){
					if( ccount[p] < 10 ){
						int k;
						for(k = 0;k<=ccount[p];k++){
							if(companion[p][k] == instance->internal_card_id){
								continue;
							}
						}
						companion[p][ccount[p]] = instance->internal_card_id;
						ccount[p]++;
					}
				}
			}
		}
	}


	// if the draft file exists, then add the draft avatar
	if (singleplayer_mode == SPM_DRAFT){
		vanguard_avatar[HUMAN][0] = CARD_ID_DRAFT;
		vcount[HUMAN] = 1;
		vcount[AI] = 0;
	}
	else if (singleplayer_mode == SPM_MOMIR){
		vanguard_avatar[HUMAN][0] = CARD_ID_AVATAR_MOMIR_VIG;
		vcount[HUMAN] = 1;
		vanguard_avatar[AI][0] = CARD_ID_AVATAR_MOMIR_VIG;
		vcount[AI] = 1;
	}

	settings[SETTING_GAMESTART_SETTINGS_APPLIED] = 0;
	read_and_adjust_settings();

	if( vcount[AI] == 0 && get_setting(SETTING_ARCHENEMY) && !get_setting(SETTING_CHALLENGE_MODE)){
		int draft_found = 0;
		int k;
		for(k=0; k<10; k++){
			if( vanguard_avatar[HUMAN][k] == CARD_ID_DRAFT ){
				draft_found++;
				break;
			}
		}
		if( ! draft_found ){
			vanguard_avatar[AI][0] = CARD_ID_ARCHENEMY;
			vcount[AI] = 1;
		}
	}
}

void after_load_game(void)
{
	hack_allow_sorcery_if_rules_engine_is_only_effect = 0;

	// reset defaults for debug menu add card to hand/bf
	debug_addcard_last_color = COLOR_TEST_ANY;
	debug_addcard_last_type = TYPE_ANY;

	// Not strictly correct if the game was saved in turn one, but wouldn't have worked anyway since the other settings were off, too.
	// ...I think.  Challenge setting might get forced on, in which case, challenge_mode_upkeep() should still be called (once).
	// On yet a third hand, if that's true, it was *always* getting called the first turn after a load, which was even worse.
	settings[SETTING_GAMESTART_SETTINGS_APPLIED] = 1;

	read_and_adjust_settings();
}

int quick_start(void){

	if( vcount[HUMAN] ){
		return 1;
	}

	return get_setting(SETTING_QUICK_START);
}

// Has a code pointer assigned, but if the exe calls it, I can't find it.
int fake_random(int num){
	return 0;
}

int is_hidden_agenda(int csvid){
	switch( csvid ){
			case CARD_ID_CONSPIRACY_BRAGOS_FAVOR:
			case CARD_ID_CONSPIRACY_DOUBLE_STROKE:
			case CARD_ID_CONSPIRACY_IMMEDIATE_ACTION:
			case CARD_ID_CONSPIRACY_ITERATIVE_ANALYSIS:
			case CARD_ID_CONSPIRACY_MUZZIOS_PREPARATIONS:
			case CARD_ID_CONSPIRACY_SECRET_SUMMONING:
			case CARD_ID_CONSPIRACY_SECRETS_OF_PARADISE:
			case CARD_ID_CONSPIRACY_UNEXPECTED_POTENTIAL:
			case CARD_ID_CONSPIRACY_ADRIANAS_VALOR:
			case CARD_ID_CONSPIRACY_ASSEMBLE_THE_RANK_AND_VILE:
			case CARD_ID_CONSPIRACY_ECHOING_BOON:
			case CARD_ID_CONSPIRACY_HIRED_HEIST:
			case CARD_ID_CONSPIRACY_INCENDIARY_DISSENT:
			case CARD_ID_CONSPIRACY_NATURAL_UNITY:
			case CARD_ID_CONSPIRACY_SUMMONERS_BOND:
				return 1;
			default:
				return 0;
	}
	return 0;
}

static void vanguard_check(void){
	// put the vanguard avatars into play and select companion
	int p;
	for(p=0;p<2;p++){
		if( ! get_setting(SETTING_CHALLENGE_MODE) ){
			int k;
			for(k=0; k<vcount[p]; k++){
				if( vanguard_avatar[p][k] != -1 ){
					if( ! is_hidden_agenda(vanguard_avatar[p][k]) ){
						int card_added = add_card_to_hand(p, get_internal_card_id_from_csv_id(vanguard_avatar[p][k]));
						put_into_play(p, card_added);
						vanguard_avatar[p][k] = -1;
					}
					else{
						int card_added = add_card_to_hand(p, get_internal_card_id_from_csv_id(CARD_ID_CONSPIRACY_HIDDEN_AGENDA));
						card_instance_t *instance= get_card_instance(p, card_added);
						instance->targets[13].player = CARD_ID_CONSPIRACY_HIDDEN_AGENDA ;
						instance->targets[13].card = vanguard_avatar[p][k];
						put_into_play(p, card_added);
						vanguard_avatar[p][k] = -1;
					}
				}
			}
			vcount[p] = 0;
		}
		else{
			if( p == 0 ){
				apply_challenge_vanguard();
			}
		}
		if( ccount[p] ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_ANY, "Select your companion.");
			int selected = select_card_from_zone(p, p, companion[p], ccount[p], 0, AI_MAX_CMC, -1, &test);
			if( selected != -1 ){
				int iid = companion[p][selected];
				create_legacy_activate_from_iid(p, iid, &companion_effect, -1, -1);
				int i, deck = 0;
				for (i = 0; i < 500 && deck_ptr[p][i] != -1; i++){
					if( deck_ptr[p][i] == iid ){
						remove_card_from_deck(p, i);
						deck = 1;
						break;
					}
				}
				if( !deck ){
					for (i = 0; i < active_cards_count[p]; ++i){
						if( get_original_internal_card_id(p, i) == iid ){
							int hand = in_hand(p, i) != NULL;
							obliterate_card(p, i);
							if(hand){
								add_card_to_hand(p, deck_ptr[p][0]);	// Can't draw_a_card() yet
								remove_card_from_deck(p, 0);
							}
							break;
						}
					}
				}
			}
			ccount[p] = 0;
		}
	}
}

// Perform any upkeep triggers for cards in the graveyard
static void resolve_graveyard_upkeep_triggers(int player, int card, event_t event ){
	card_instance_t *instance= get_card_instance(player, card);
	if( current_turn == player ){

		// if any abilities were found, do the upkeep trigger
		if(trigger_condition == TRIGGER_UPKEEP && affect_me(player, card) && reason_for_trigger_controller == player){
			int grave_count = count_graveyard(player);
			const int *graveyard = get_grave(player);
			int i = 0;
			int ability_found = 0;
			int c1 = count_upkeeps(player);
			while(i<grave_count && ability_found != 1){
					card_data_t* card_d = &cards_data[ graveyard[i] ];
					if( card_d->id == CARD_ID_DEATH_SPARK ){
						if( graveyard[i+1] != -1 && (cards_data[ graveyard[i+1] ].type & TYPE_CREATURE) ){
							ability_found = 1;
						}
					}
					else if( card_d->cc[2] == 5 || card_d->id == CARD_ID_ETERNAL_DRAGON || ( player == AI && card_d->id == CARD_ID_NIM_DEVOURER) ||
							( player == AI && card_d->id == CARD_ID_NECROSAVANT) || ( player == AI && card_d->id == CARD_ID_UNDEAD_GLADIATOR)
						 ){
							ability_found = 1;
					}
					i++;
			}
			if( ability_found && c1 > 0){
				if(event == EVENT_TRIGGER){
					event_result |= 2;
				}
				else if(event == EVENT_RESOLVE_TRIGGER){
						while( c1 > 0 ){
							i = grave_count-1;
							while( i > -1 ){
								card_data_t* card_d = &cards_data[ graveyard[i] ];
								if( card_d->id != CARD_ID_DEATH_SPARK ){
									if( card_d->cc[2] == 5 || card_d->id == CARD_ID_ETERNAL_DRAGON ||
										( player == AI && card_d->id == CARD_ID_NIM_DEVOURER) ||
										( player == AI && card_d->id == CARD_ID_NECROSAVANT)
									  ){
										// put a copy of the card into your hand
										int card_added =  add_card_to_hand(player, graveyard[i] );

										instance->number_of_targets = 1;
										card_instance_t *target = get_card_instance(player, card_added);
										target->state |= STATE_INVISIBLE;
										--hand_count[player];

										CardFunction ptFunction = card_d->code_pointer;
										int result = ptFunction(player, card_added, EVENT_GRAVEYARD_ABILITY_UPKEEP);
										if( result == -1 ){ // this card is removed
											remove_card_from_grave(player, i);
										}
										else if( result == -2 ){ // -2 means no card is removed
											obliterate_card_and_recycle(player, card_added);
										}
										else{  // another card was removed
											obliterate_card_and_recycle(player, card_added);
											remove_card_from_grave(player, result);
										}
									}
								}

								else{
										if( graveyard[i+1] != -1 && (cards_data[ graveyard[i+1] ].type & TYPE_CREATURE) ){
											int card_added =  add_card_to_hand(player, graveyard[i] );
											card_instance_t *target = get_card_instance(player, card_added);
											target->state |= STATE_INVISIBLE;
											--hand_count[player];

											CardFunction ptFunction = card_d->code_pointer;
											int result = ptFunction(player, card_added, EVENT_GRAVEYARD_ABILITY_UPKEEP);
											if( result == -1 ){ // this card is removed
												remove_card_from_grave(player, i);
											}
											else if( result == -2 ){ // -2 means no card is removed
													obliterate_card_and_recycle(player, card_added);
											}
											else{  // another card was removed
												obliterate_card_and_recycle(player, card_added);
												remove_card_from_grave(player, result);
											}
										}
								}
								i--;
							}
							c1--;
						}
				}
			}
		}
	}
}

static int has_dredge(const card_data_t* data){
	// Necroplasm's legacy record lacks the dredge classification.
	return data->cc[2] == 6 || data->id == CARD_ID_NECROPLASM;
}

static void resolve_dredge_triggers(int player, int card, event_t event ){
	int i;

	// Check for dredge
	if(trigger_condition == TRIGGER_REPLACE_CARD_DRAW && affect_me(player, card) && reason_for_trigger_controller == player && !suppress_draw){
		// see if there are any cards to dredge
		int grave_count = count_graveyard(player);
		const int *graveyard = get_grave(player);
		int ability_found = 0;
		char buffer[500];
		int pos = scnprintf(buffer, 500, "Dredge:\n Pass\n" );
		for(i=0;i<grave_count;i++){
			card_data_t* card_d = &cards_data[ graveyard[i] ];
			if( has_dredge(card_d) ){
				CardFunction ptFunction = card_d->code_pointer;
				int result = ptFunction(player, 0, EVENT_DREDGE);
				if( count_deck(player) >= result ){
					ability_found = 1;
					card_ptr_t* c = cards_ptr[ card_d->id ];
					pos += scnprintf(buffer + pos, 500-pos, " %s (%d)\n", c->name, result );
				}
			}
		}

		if( ability_found ){
			if(event == EVENT_TRIGGER){
				event_result |= 2;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
				int choice = do_dialog(player, player, card, -1, -1, buffer, 1);
				if( choice != 0 ){
				   int valid = 0;
				   for(i=0;i<grave_count;i++){
						card_data_t* card_d = &cards_data[ graveyard[i] ];
						if( has_dredge(card_d) ){
							CardFunction ptFunction = card_d->code_pointer;
							int result = ptFunction(player, 0, EVENT_DREDGE);
							if( count_deck(player) >= result && ++valid == choice ){
								from_grave_to_hand(player, i, TUTOR_HAND);
								mill( player, result );
								suppress_draw = 1;
							}
						}
					}
				}
			}
		}
	}
}
/*
static int is_unearth(const card_data_t* cd)
{
	* Unearth.  (cc[2] == 9 or Viscera Dragger), is type creature, and is not any of:
   * Carrionette
   * Champion of Stray Souls
   * Chronosavant
   * Firewing Phoenix
   * Gangrenous Goliath
   * Glory
   * Gravecrawler
   * Jarad, Golgari Lich Lord
   * Masked Admirers
   * Necrosavant
   * Rot Farm Skeleton
   * Salvage Titan
   * Sekki, Seasons' Guide
   * Shard Phoenix
   * Skaab Ruinator
   * Tymaret, the Murder King
   * Worldheart Phoenix
   *
   * Why in the bloody blue blazes are all of those *and* unearth *and* flashback *and* planeswalkers all sharing cc[2]==9?
   * There's 256 possible values and we've used only 20 of them.
   */
/*
  if (cd->cc[2] != 9 && cd->id != CARD_ID_VISCERA_DRAGGER)
	return 0;

  if (!(cd->type & TYPE_CREATURE))
	return 0;

  switch (cd->id)
	{
	  case CARD_ID_CHRONOSAVANT:
	  case CARD_ID_FIREWING_PHOENIX:
	  case CARD_ID_GANGRENOUS_GOLIATH:
	  case CARD_ID_GLORY:
	  case CARD_ID_GRAVECRAWLER:
	  case CARD_ID_JARAD_GOLGARI_LICH_LORD:
	  case CARD_ID_MASKED_ADMIRERS:
	  case CARD_ID_NECROSAVANT:
	  case CARD_ID_ROT_FARM_SKELETON:
	  case CARD_ID_SALVAGE_TITAN:
	  case CARD_ID_SEKKI_SEASONS_GUIDE:
	  case CARD_ID_SHARD_PHOENIX:
	  case CARD_ID_SKAAB_RUINATOR:
	  case CARD_ID_TYMARET_THE_MURDER_KING:
	  case CARD_ID_WORLDHEART_PHOENIX:
		return 0;
	}

  return 1;
}
*/


int get_flashback(int player, int card){
	if( check_special_flags(player, card, SF_FLASHBACK) ){
		return 1;
	}
	return 0;
}

#ifdef CARDS_IN_HAND_THIS_TURN	// unused
static int was_card_in_hand(int player, int card){
	return 1; // comment out this code since track_hand is so slow
	int i=0;
	while( cards_in_hand_this_turn[player][i] != -1){
		if( cards_in_hand_this_turn[player][i++] == card ){
			return 1;
		}
	}
	return 0;
}
#endif

#ifdef CARDS_IN_HAND_THIS_TURN	// unused
static void track_hand(int player, int card, event_t event ){
	int i;
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY && player == HUMAN){
		for(i=0;i<100;i++){
			cards_in_hand_this_turn[HUMAN][i] = -1;
			cards_in_hand_this_turn[AI][i] = -1;
		}
	}

	int p;
	for (p=0;p<2;p++){
		for(i=0;i<active_cards_count[p]; i++){
			card_instance_t *card_instance = get_card_instance(p, i);
			if( ! ( card_instance->state & STATE_INVISIBLE ) && ! ( card_instance->state & STATE_IN_PLAY )  ){
				int j=0;
				while( cards_in_hand_this_turn[p][j] != -1 && j < 100 ){
					if( cards_in_hand_this_turn[p][j] == i ){
						break;
					}
					j++;
				}
				cards_in_hand_this_turn[p][j] = i;
			}
		}
	}

	if( event == EVENT_CLEANUP ){
		for(i=0;i<100;i++){
			cards_in_hand_this_turn[HUMAN][i] = -1;
			cards_in_hand_this_turn[AI][i] = -1;
		}
	}
}
#endif

static int get_rules_engine_card(int player){
	return rules_engine_card[player];
}

static void reset_storm_count(int player, int card){
	if (player != HUMAN){	// Human rules engine clears both
		return;
	}

	target_definition_t td;
	base_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_subtype = SUBTYPE_WEREWOLF;

	if( can_target(&td) ){
		// This reset the storm count for both players and set the "moon phases" for werewolves
		int human_count = get_specific_storm_count(HUMAN);
		int ai_count = get_specific_storm_count(AI);

		int i;
		for(i=0; i<2; i++){
			int count = 0;
			while(count < active_cards_count[i]){
					if( in_play(i, count) ){
						card_instance_t *instance= get_card_instance(i, count);
						if( has_subtype(i, count, SUBTYPE_WEREWOLF) && instance->targets[9].card != 66 ){
							instance->targets[8].player = human_count;
							instance->targets[8].card = ai_count;
							instance->targets[9].card = 66;
						}
						if( get_id(i, count) == CARD_ID_RULES_ENGINE ){
							set_trap_condition(i, TRAP_STORM_BLACK, 0);
							set_trap_condition(i, TRAP_STORM_BLUE, 0);
							set_trap_condition(i, TRAP_STORM_GREEN, 0);
							set_trap_condition(i, TRAP_STORM_RED, 0);
							set_trap_condition(i, TRAP_STORM_WHITE, 0);
							remove_all_counters(player, card, i, count, COUNTER_VORTEX);
							remove_all_counters(player, card, i, count, COUNTER_BLOOD);
							remove_all_counters(player, card, i, count, COUNTER_CHARGE);
							remove_all_counters(player, card, i, count, COUNTER_DEVOTION);
						}
					}
					count++;
			}
		}
	}
	else{
		int p, crd;
		for (p = 0; p <= 1; ++p){
			if ((crd = get_rules_engine_card(p)) >= 0){
				set_trap_condition(p, TRAP_STORM_BLACK, 0);
				set_trap_condition(p, TRAP_STORM_BLUE, 0);
				set_trap_condition(p, TRAP_STORM_GREEN, 0);
				set_trap_condition(p, TRAP_STORM_RED, 0);
				set_trap_condition(p, TRAP_STORM_WHITE, 0);
				remove_all_counters(player, card, p, crd, COUNTER_VORTEX);
				remove_all_counters(player, card, p, crd, COUNTER_BLOOD);
				remove_all_counters(player, card, p, crd, COUNTER_CHARGE);
				remove_all_counters(player, card, p, crd, COUNTER_DEVOTION);
			}
		}
	}
}

void record_spell_cast(int player, int card)
{
  enum
  {
    TRAP_NONCREATURES_PLAYED = 0x408
  };
  int engine_card = rules_engine_card[HUMAN];
  if (engine_card < 0 || !(get_card_instance(HUMAN, engine_card)->info_slot & REF_STORM_COUNT))
    return;

  if (!check_special_flags(player, card, SF_NOT_CAST))
  {
    card_instance_t *played = get_card_instance(player, card);
    uint8_t types = cards_data[played->internal_card_id].type;
    if (!(types & TYPE_LAND))
    {
      // These records live only through this spell's cast-trigger dispatch.
      // Nested casts must not change the original spell's ordinal or its
      // number of preceding instants and sorceries.
      set_inst_info(played, CARD_ID_THOUSAND_YEAR_STORM, get_storminstantsorcery_count(player), 0);
      int mode;
      if (types & TYPE_CREATURE)
        mode = STORM_CREATURE;
      else
      {
        increase_trap_condition_impl(player, TRAP_NONCREATURES_PLAYED, 1, 1);
        mode = 0;
      }
      if (types & TYPE_ENCHANTMENT)
        mode |= STORM_ENCHANTMENT;
      if ((types & TYPE_SPELL) && !(types & TYPE_CREATURE))
        mode |= STORM_INSTANT_SORCERY;
      if (get_id(player, card) == CARD_ID_PEER_THROUGH_DEPTHS)
        increase_trap_condition_impl(player, TRAP_PEER_THROUGH_DEPTHS, 1, 1);
      if (get_id(player, card) == CARD_ID_REACH_THROUGH_MISTS)
        increase_trap_condition_impl(player, TRAP_REACH_THROUGH_MISTS, 1, 1);
      unsigned int colors = get_color(player, card);
      increment_storm_count(player, mode | (colors & COLOR_TEST_ANY_COLORED));
      set_inst_info(played, CARD_ID_RULES_ENGINE, get_specific_storm_count(player), 0);
      set_inst_info(played, CARD_ID_ERAYO_SORATAMI_ASCENDANT, get_storm_count(), 0);
    }
  }
}

static int read_cast_history(int player, int card, int key)
{
  card_instance_t *spell = get_card_instance(player, card);
  for (int i = 0; i < 6; ++i)
    if (spell->ext->inst_info_data[i].id == key)
      return spell->ext->inst_info_data[i].data;
  return 0;
}

int get_spell_cast_ordinal(int player, int card)
{
  return read_cast_history(player, card, CARD_ID_RULES_ENGINE);
}

int get_spell_cast_total_ordinal(int player, int card)
{
  return read_cast_history(player, card, CARD_ID_ERAYO_SORATAMI_ASCENDANT);
}

int get_spell_cast_prior_instant_sorcery_count(int player, int card)
{
  return read_cast_history(player, card, CARD_ID_THOUSAND_YEAR_STORM);
}

static void keep_storm_count(int player, int card, event_t event)
{
  if (player == HUMAN && event == EVENT_CAN_SKIP_TURN)
    reset_storm_count(player, card);
}

#if 0	// unused
int get_turn_count(void)
{
  return get_trap_condition(HUMAN, TRAP_TURN_COUNT) + get_trap_condition(AI, TRAP_TURN_COUNT);
}
#endif

int get_specific_turn_count(int player){
  return get_trap_condition(player, TRAP_TURN_COUNT);
}

event_t get_actual_event(void){
	return actual_event;
}

static void parse_grave_for_centaur_vinecrasher(int player, int card){
	const int *grave = get_grave(player);
	int count = count_graveyard(player)-1;
	while( count > -1 ){
			if( has_mana(player, COLOR_GREEN, 2) && cards_data[grave[count]].id == CARD_ID_CENTAUR_VINECRASHER  ){
				int choice = do_dialog(player, player, card, -1, -1, " Return Centaur Vinecrasher to your hand\n Do not return", 0);
				if( choice == 0 ){
					charge_mana(player, COLOR_GREEN, 2);
					if( spell_fizzled != 1 ){
						add_card_to_hand(player, grave[count]);
						remove_card_from_grave(player, count);
					}
				}
			}
			count--;
	}
}

static int prized_amalgam_legacy(int player, int card, event_t event){

	if( eot_trigger(player, card, event) ){
		seek_grave_for_id_to_reanimate(player, card, player, CARD_ID_PRIZED_AMALGAM, REANIMATE_TAP);
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

	enum{
		GC_BLOODGHAST = 		1<<0,
		GC_VENGEVINE =	 		1<<1,
		GC_WONDER =		 		1<<2,
		GC_SWORD_OF_THE_MEEK =	1<<3,
		GC_DEARLY_DEPARTED =	1<<4,
		GC_CHANDRAS_PHOENIX =	1<<5,
		GC_BLOOD_SPEAKER =	 	1<<6,
		GC_SOSUKES_SUMMONS =	1<<7,
		GC_VEILBORN_GHOUL =	 	1<<8,
		GC_NETHER_TRAITOR =	 	1<<9,
		GC_MASKED_ADMIRERS =	1<<10,
		GC_AUNTIES_SNITCH =		1<<11,
		GC_REACH_OF_BRANCHES =	1<<12,
		GC_BRAWN =				1<<13,
		GC_FILTH =				1<<14,
		GC_VALOR =				1<<15,
		GC_BLADEWINGS_THRALL =	1<<16,
		GC_DRAGON_ENCHANTMENTS =1<<17,
		GC_RECOVER =			1<<18,
		GC_PYREWILD_SHAMAN =	1<<19,
		GC_ANGER =				1<<20,
		GC_AKOUM_FIREBIRD =		1<<21,
		GC_CENTAUR_VINECRASHER =1<<22,
		GC_KOZILEKS_RETURN =	1<<23,
		GC_PRIZED_AMALGAM =		1<<24,
		GC_OVALCHASE_DAREDEVIL= 1<<25,
 GC_DARK_INTIMATIONS = 1<<26,
 GC_BONEYARD_SCOURGE = 1<<27,
 GC_GATE_COLOSSUS = 1<<28,
 GC_ARCLIGHT_PHOENIX = 1<<29,
 GC_DEATHLESS_KNIGHT = 1<<30,
 GC_PUNISHING_FIRE = (int)(1U<<31),
	};

int companion_effect(int player, int card, event_t event){
	if( event == EVENT_CAN_ACTIVATE )
		return can_sorcery_be_played(player, event) && has_mana(player, COLOR_COLORLESS, 3);
	if( event == EVENT_ACTIVATE )
		if( charge_mana(player, COLOR_COLORLESS, 3) )
			if( spell_fizzled != 1 ){
				add_card_to_hand(player, get_internal_card_id_from_csv_id(get_card_instance(player, card)->display_pic_csv_id));
				kill_card(player, card, KILL_EXILE);
			}
	return 0;
}

static void resolve_graveyard_eot_triggers(int player, int card, event_t event ){
	card_instance_t *instance= get_card_instance(player, card);
	if( current_turn == player ){

		// if any abilities were found, do the upkeep trigger
		if(eot_trigger(player, card, event)){
			int grave_count = count_graveyard(player);
			const int *graveyard = get_grave(player);
			int i = 0;
			int ability_found = 0;
			while(i<grave_count && ability_found != 1){
					card_data_t* card_d = &cards_data[ graveyard[i] ];
					if( card_d->cc[2] == 28 ){
							ability_found = 1;
							break;
					}
					i++;
			}
			if( ability_found ){
				if(event == EVENT_TRIGGER){
					event_result |= 2;
				}
				else if(event == EVENT_RESOLVE_TRIGGER){
					i = grave_count-1;
					while( i > -1 ){
						card_data_t* card_d = &cards_data[ graveyard[i] ];
						if( card_d->cc[2] == 28 ){
							// put a copy of the card into your hand
							int card_added =  add_card_to_hand(player, graveyard[i] );

							instance->number_of_targets = 1;
							card_instance_t *target = get_card_instance(player, card_added);
							target->state |= STATE_INVISIBLE;
							--hand_count[player];

							CardFunction ptFunction = card_d->code_pointer;
							int result = ptFunction(player, card_added, EVENT_GRAVEYARD_ABILITY_EOT);
							if( result == -1 ){ // this card is removed
								remove_card_from_grave(player, i);
							}
							else if( result == -2 ){ // -2 means no card is removed
								obliterate_card_and_recycle(player, card_added);
							}
							else{  // another card was removed
								obliterate_card_and_recycle(player, card_added);
								remove_card_from_grave(player, result);
							}
						}
						i--;
					}
				}
			}
		}
	}
}

int get_aftermath(int player, int card){
	return get_flashback(player, card);
}

int card_coa_special_effect(int player, int card, event_t event);

static int get_graveyard_counts(int player){

	int ids[] = {   CARD_ID_BLOODGHAST, //0
					CARD_ID_VENGEVINE, //1
					CARD_ID_WONDER, //2
					CARD_ID_SWORD_OF_THE_MEEK, //3
					CARD_ID_DEARLY_DEPARTED, //4
					CARD_ID_CHANDRAS_PHOENIX, //5
					CARD_ID_BLOOD_SPEAKER, //6
					CARD_ID_SOSUKES_SUMMONS, //7
					CARD_ID_VEILBORN_GHOUL, //8
					CARD_ID_NETHER_TRAITOR,//9
					CARD_ID_MASKED_ADMIRERS,//10
					CARD_ID_AUNTIES_SNITCH,//11
					CARD_ID_REACH_OF_BRANCHES,//12
					CARD_ID_BRAWN,//13
					CARD_ID_FILTH, //14
					CARD_ID_VALOR, //15
					CARD_ID_BLADEWINGS_THRALL, //16
					-1, //17
					-1, //18
					CARD_ID_PYREWILD_SHAMAN, // 19
					CARD_ID_ANGER,	// 20
					CARD_ID_AKOUM_FIREBIRD,	// 21
					CARD_ID_CENTAUR_VINECRASHER, //22
					CARD_ID_KOZILEKS_RETURN, //23
					CARD_ID_PRIZED_AMALGAM, //24
					CARD_ID_OVALCHASE_DAREDEVIL, //25
					CARD_ID_DARK_INTIMATIONS, //26
					CARD_ID_BONEYARD_SCOURGE, //27
					CARD_ID_GATE_COLOSSUS, //28
					CARD_ID_ARCLIGHT_PHOENIX, //29
					CARD_ID_DEATHLESS_KNIGHT, //30
					CARD_ID_PUNISHING_FIRE //31
	};

	int result = 0;
	const int *grave = get_grave(player);
	int count = 0;
	while( grave[count] != -1 ){
			card_data_t* card_d = &cards_data[ grave[count] ];
			if( card_d->cc[2] == 18 ){
				result |= GC_DRAGON_ENCHANTMENTS;
			}
			if( card_d->cc[2] == 20 ){
				result |= GC_RECOVER;
			}
			unsigned int k;
			for(k=0; k<(sizeof(ids)/sizeof(ids[0])); k++){
				if( card_d->id == ids[k] ){
					result |= 1<<k;
					break;
				}
			}
			count++;
	}
	return result;
}

static void static_graveyard_abilities(int player, int card, event_t event){

	// Avoid searching the entire graveyard unless we'll be doing something with this event or trigger.
	/*
	switch (event){
		case EVENT_ABILITIES:
		case EVENT_GRAVEYARD_FROM_PLAY:
			break;
		case EVENT_CLEANUP:
			get_card_instance(player, card)->targets[1].player = 0;
			return;
		default:	// not a handled event.
			switch (trigger_condition){
				case TRIGGER_COMES_INTO_PLAY:
				case TRIGGER_DEAL_DAMAGE:
				case TRIGGER_SPELL_CAST:
				case TRIGGER_GRAVEYARD_FROM_PLAY:
					break;
				default:	// not a handled event or trigger
					return;
			}
	}

	// look for cards in graveyard that have static abilities
	card_instance_t *instance = get_card_instance(player, card);
	int i=0;
	const int *graveyard = get_grave(player);
	if( graveyard[0] == -1 ){
		return;
	}



	int counts[GC_last] = {0};

	int graveyard_count = count_graveyard(player);
	for (i = 0; i < graveyard_count; ++i){
		card_data_t* card_d = &cards_data[ graveyard[i] ];
		if( card_d->cc[2] == 18 ){
			counts[GC_DRAGON_ENCHANTMENTS]++;
		}
		if( card_d->cc[2] == 20 ){
			counts[GC_RECOVER]++;
		}
		unsigned int k;
		for(k=0; k<(sizeof(ids)/sizeof(ids[0])); k++){
			if( card_d->id == ids[k] ){
				counts[k]++;
				break;
			}
		}
	}
	*/

	if( player_bits[player] & PB_GY_ABILITIES_DISABLED )
		return;

	enum{
		GT_CIP_BLOODGHAST 				= 1<<0,
		GT_CIP_SWORD_OF_THE_MEEK		= 1<<1,
		GT_CIP_DEARLY_DEPARTED			= 1<<2,
		GT_CIP_BLOOD_SPEAKER			= 1<<3,
		GT_CIP_SOSUKES_SUMMONS			= 1<<4,
		GT_CIP_VEILBORN_GHOUL			= 1<<5,
		GT_CIP_REACH_OF_BRANCHES		= 1<<6,
		GT_CIP_BLADEWINGS_THRALL		= 1<<7,
		GT_CIP_DRAGON_ENCHANTMENTS		= 1<<8,
		GT_CIP_AKOUM_FIREBIRD			= 1<<9,
		GT_CIP_PRIZED_AMALGAM			= 1<<10,
		GT_CIP_OVALCHASE_DAREDEVIL		= 1<<11,
		GT_CIP_GATE_COLOSSUS			= 1<<12,
	};

	// Cards that will do something when they're in a graveyard and something else enters the battlefiedl.
	// Example: Bloodghast, Sword of the Meek
	if(	trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me( player, card ) &&
		reason_for_trigger_controller == player && trigger_cause_controller == player )
	{
		int grave_counts = get_graveyard_counts(player);
		int trig_mode = 0;
		if( (grave_counts & GC_BLOODGHAST) && is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
			trig_mode |= GT_CIP_BLOODGHAST;
		}
		if( (grave_counts & GC_SWORD_OF_THE_MEEK) &&
			get_power(trigger_cause_controller, trigger_cause) == 1 && get_toughness(trigger_cause_controller, trigger_cause) == 1)
		{
			trig_mode |= GT_CIP_SWORD_OF_THE_MEEK;
		}
		if( (grave_counts & GC_DEARLY_DEPARTED) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && 
			has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_HUMAN) )
		{
			trig_mode |= GT_CIP_DEARLY_DEPARTED;
		}
		if( (grave_counts & GC_BLOOD_SPEAKER) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_PERMANENT) && 
			has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_DEMON))
		{
			trig_mode |= GT_CIP_BLOOD_SPEAKER;
		}
		if( (grave_counts & GC_SOSUKES_SUMMONS) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_SNAKE) &&
			! is_token(trigger_cause_controller, trigger_cause))
		{
			trig_mode |= GT_CIP_SOSUKES_SUMMONS;
		}
		if( (grave_counts & GC_VEILBORN_GHOUL) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) && 
			has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_SWAMP))
		{
			trig_mode |= GT_CIP_VEILBORN_GHOUL;
		}
		if( (grave_counts & GC_REACH_OF_BRANCHES) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) && 
			has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_FOREST))
		{
			trig_mode |= GT_CIP_REACH_OF_BRANCHES;
		}
		if( (grave_counts & GC_BLADEWINGS_THRALL) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_PERMANENT) && 
			has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_DRAGON))
		{
			trig_mode |= GT_CIP_BLADEWINGS_THRALL;
		}
		if( (grave_counts & GC_DRAGON_ENCHANTMENTS) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && get_cmc(trigger_cause_controller, trigger_cause) > 5)
		{
			trig_mode |= GT_CIP_DRAGON_ENCHANTMENTS;
		}
		if( (grave_counts & GC_AKOUM_FIREBIRD) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) && has_mana_multi(player, MANACOST_XR(4,2)))
		{
			trig_mode |= GT_CIP_AKOUM_FIREBIRD;
		}
		if( (grave_counts & GC_PRIZED_AMALGAM) &&
			is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) &&
			check_special_flags3(trigger_cause_controller, trigger_cause, SF3_REANIMATED) &&
			get_owner(trigger_cause_controller, trigger_cause) == player )
		{
			trig_mode |= GT_CIP_PRIZED_AMALGAM;
		}
		if( (grave_counts & GC_OVALCHASE_DAREDEVIL) && is_what(trigger_cause_controller, trigger_cause, TYPE_ARTIFACT) )
		{
			trig_mode |= GT_CIP_OVALCHASE_DAREDEVIL;
		}
		if( (grave_counts & GC_GATE_COLOSSUS) && has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_GATE) )
		{
			trig_mode |= GT_CIP_GATE_COLOSSUS;
		}
		if( trig_mode ){
			int otp = trigger_cause_controller;
			int otc = trigger_cause;
			if(event == EVENT_TRIGGER){
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					const int *graveyard = get_grave(player);
					int count;
					for ( count = count_graveyard(player)-1; count >= 0; --count){
							int csvid = cards_data[graveyard[count]].id;
							switch( csvid ){
									case CARD_ID_BLOODGHAST:
									{
										if( trig_mode & GT_CIP_BLOODGHAST ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Bloodghast to play\n Do not return", 0);
											}
											if( choice == 0 ){
												reanimate_permanent(player, card, player, count, REANIMATE_DEFAULT);
											}
										}
										break;
									}

									case CARD_ID_SWORD_OF_THE_MEEK:
									{
										if( trig_mode & GT_CIP_SWORD_OF_THE_MEEK ){
											if( duh_mode(player) || do_dialog(player, player, card, -1, -1, " Return Sword of the Meek	to play\n Pass", 0) == 0 ){
												int sword = reanimate_permanent(player, card, player, count, REANIMATE_DEFAULT);
												equip_target_creature(player, sword, otp, otc);
											}
										}
										break;
									}

									case CARD_ID_DEARLY_DEPARTED:
									{
										if( trig_mode & GT_CIP_DEARLY_DEPARTED ){
											add_1_1_counter(otp, otc, otp, otc);
										}
										break;
									}

									case CARD_ID_BLOOD_SPEAKER:
									{
										if( trig_mode & GT_CIP_BLOOD_SPEAKER ){
											add_card_to_hand(player, graveyard[count] );
											remove_card_from_grave(player, count);
										}
										break;
									}

									case CARD_ID_SOSUKES_SUMMONS:
									{
										if( trig_mode & GT_CIP_SOSUKES_SUMMONS ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Sosuke's Summons to hand\n Do not return", 0);
											}
											if( choice == 0 ){
												add_card_to_hand(player, graveyard[count] );
												remove_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_VEILBORN_GHOUL:
									{
										if( trig_mode & GT_CIP_VEILBORN_GHOUL ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Veilborn Ghoul to hand\n Do not return", 0);
											}
											if( choice == 0 ){
												add_card_to_hand(player, graveyard[count] );
												remove_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_REACH_OF_BRANCHES:
									{
										if( trig_mode & GT_CIP_REACH_OF_BRANCHES ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Reach of Branches to hand\n Do not return", 0);
											}
											if( choice == 0 ){
												add_card_to_hand(player, graveyard[count] );
												remove_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_BLADEWINGS_THRALL :
									{
										if( trig_mode & GT_CIP_BLADEWINGS_THRALL ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Bladewing's Thrall to play\n Do not return", 0);
											}
											if( choice == 0 ){
												int card_added = add_card_to_hand(player, graveyard[count] );
												remove_card_from_grave(player, count);
												put_into_play(player, card_added);
											}
										}
										break;
									}

									case CARD_ID_AKOUM_FIREBIRD:
									{
										if( trig_mode & GT_CIP_AKOUM_FIREBIRD ){
											if( do_dialog(player, player, card, -1, -1, " Return Akoum Firebird to bf\n Decline", 0) == 0 &&
												charge_mana_multi_while_resolving_csvid(CARD_ID_AKOUM_FIREBIRD, event, player, MANACOST_XR(4,2))
											  ){
												reanimate_permanent(player, card, player, count, REANIMATE_DEFAULT);
											}
										}
										break;
									}

									case CARD_ID_PRIZED_AMALGAM:
									{
										if( trig_mode & GT_CIP_PRIZED_AMALGAM ){
											create_legacy_effect(player, card, &prized_amalgam_legacy);
										}
										break;
									}

									case CARD_ID_OVALCHASE_DAREDEVIL :
									{
										if( trig_mode & GT_CIP_OVALCHASE_DAREDEVIL ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Ovalchase Daredevil to play\n Do not return", 0);
											}
											if( choice == 0 ){
												int card_added = add_card_to_hand(player, graveyard[count] );
												remove_card_from_grave(player, count);
												put_into_play(player, card_added);
											}
										}
										break;
									}

									case CARD_ID_GATE_COLOSSUS :
									{
										if( trig_mode & GT_CIP_GATE_COLOSSUS ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Put Gate Colossus on top of your library\n Leave in grave", 0);
											}
											if( choice == 0 ){
												from_graveyard_to_deck(player, count, 1);
											}
										}
										break;
									}
									default:
										break;
							}

							if( cards_data[graveyard[count]].cc[2] == 18 && (trig_mode & GT_CIP_DRAGON_ENCHANTMENTS) ){
								char buffer[100];
								card_ptr_t* c = cards_ptr[ cards_data[graveyard[count]].id ];
								scnprintf(buffer, 100, " Return %s to bf\n Decline", c->name);
								int choice = 0;
								if( duh_mode(player) == 0  ){
									choice = do_dialog(player, player, card, -1, -1, buffer, 0);
								}
								if( choice == 0 ){
									int card_added = add_card_to_hand(player, graveyard[count] );
									remove_card_from_grave(player, count);
									put_into_play_aura_attached_to_target(player, card_added, trigger_cause_controller, trigger_cause);
								}
							}
					}
			}
		}
	}

	enum{
		GT_SC_VENGEVINE 		= 1<<0,
		GT_SC_MASKED_ADMIRERS 	= 1<<1,
		GT_SC_KOZILEKS_RETURN 	= 1<<2,
		GT_SC_PRIZED_AMALGAM 	= 1<<3,
		GT_SC_DARK_INTIMATIONS	= 1<<4,
	};

	// Cards that will do something when they're in a graveyard and someone plays a specific spell.
	// Example: Vengevine, Masked Admirers
	if(trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) && player == reason_for_trigger_controller ){
		int trig = 0;
		int grave_counts = get_graveyard_counts(player);
		if( ! is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
			if( player == trigger_cause_controller && is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) ){
				if( (grave_counts & GC_VENGEVINE) && get_stormcreature_count(player) == 1 ){
					trig |= GT_SC_VENGEVINE;
				}
				if( (grave_counts & GC_MASKED_ADMIRERS) && has_mana(player, COLOR_GREEN, 2) ){
					trig |= GT_SC_MASKED_ADMIRERS;
				}
				if( (grave_counts & GC_PRIZED_AMALGAM) && check_special_flags(trigger_cause_controller, trigger_cause, SF_PLAYED_FROM_GRAVE) ){
					trig |= GT_SC_PRIZED_AMALGAM;
				}
				if( (grave_counts & GC_KOZILEKS_RETURN) && has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_ELDRAZI) && get_cmc(trigger_cause_controller, trigger_cause) >= 7 ){
					trig |= GT_SC_KOZILEKS_RETURN;
				}
			}
			if( (grave_counts & GC_DARK_INTIMATIONS) && has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_BOLAS) && is_what(trigger_cause_controller, trigger_cause, TARGET_TYPE_PLANESWALKER) ){
				trig |= GT_SC_DARK_INTIMATIONS;
			}
		}
		if( trig ){
			if(event == EVENT_TRIGGER){
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					const int *graveyard = get_grave(player);
					int count;
					for ( count = count_graveyard(player)-1; count >= 0; --count){
							int csvid = cards_data[graveyard[count]].id;
							switch( csvid ){
									case CARD_ID_VENGEVINE:
									{
										if( trig & GT_SC_VENGEVINE ){
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1, " Return Vengevine to play\n Do not return", 0);
											}
											if( choice == 0 ){
												reanimate_permanent(player, card, player, count, REANIMATE_DEFAULT);
											}
										}
										break;
									}

									case CARD_ID_MASKED_ADMIRERS:
									{
										if( trig & GT_SC_MASKED_ADMIRERS && has_mana(player, COLOR_GREEN, 2) )
										{
											int choice = 0;
											if( duh_mode(player) == 0  ){
												choice = do_dialog(player, player, card, -1, -1,  " Return Masked Admirers to hand\n Do not return", 0);
											}
											if( choice == 0 ){
												charge_mana(player, COLOR_GREEN, 2);
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count] );
													remove_card_from_grave(player, count);
												}
											}
										}
										break;
									}

									case CARD_ID_KOZILEKS_RETURN:
									{
										if( trig & GT_SC_KOZILEKS_RETURN ){
											int card_added = add_card_to_hand(player, graveyard[count] );
											add_state(player, card_added, STATE_INVISIBLE);

											int ai_choice = 0;
											test_definition_t this_test;
											default_test_definition(&this_test, TYPE_CREATURE);
											this_test.toughness = 6;
											this_test.toughness_flag = F5_TOUGHNESS_LESSER_THAN_VALUE;
											//Kozilek's Return has Devoid				this_test.keyword = KEYWORD_PROT_RED;
											if( check_battlefield_for_special_card(player, card, player, CBFSC_GET_COUNT, &this_test) >
												check_battlefield_for_special_card(player, card, 1-player, CBFSC_GET_COUNT, &this_test) )
											{
												ai_choice = 1;
											}
											int	choice = do_dialog(player, player, card, -1, -1,  " Exile Kozilek's Return\n Decline", ai_choice);
											if( choice == 0 ){
												remove_card_from_grave(player, count);
												new_damage_all(player, card_added, 2, 5, NDA_ALL_CREATURES, NULL);
												rfg_card_in_hand(player, card_added);
											}
											else{
												obliterate_card(player, card_added);
												hand_count[player]--;
											}
										}
										break;
									}

									case CARD_ID_PRIZED_AMALGAM:
									{
										if( trig & GT_SC_PRIZED_AMALGAM ){
											create_legacy_effect(player, card, &prized_amalgam_legacy);
										}
										break;
									}

									case CARD_ID_DARK_INTIMATIONS:
									{
										if ( trig & GT_SC_DARK_INTIMATIONS ){
											/* It would be better to create a legacy that came into play, which then incremented counters, but it doesn't etb fast enough to do so, so just add a counter to Bolas
											int legacy = create_legacy_effect(player, card, &dark_intimations_legacy);
											card_instance_t *inst = get_card_instance(player, legacy);
											inst->targets[0].card = CARD_ID_DARK_INTIMATIONS;
											add_status(player, legacy, STATUS_INVISIBLE_FX);*/
											add_counter(player, card, trigger_cause_controller, trigger_cause, COUNTER_LOYALTY);
											rfg_card_from_grave(player, count);
										}
										break;
									}

									default:
										break;
							}
					}
			}
		}
	}

	// Cards that will give an ability to creatures in play when they're in a graveyard.
	// Example: Wonder, Anger
	if( event == EVENT_ABILITIES && affected_card_controller == player ){
		if( in_play(affected_card_controller, affected_card) && is_what(affected_card_controller, affected_card, TYPE_CREATURE)  ){
			int grave_counts = get_graveyard_counts(player);
			if( (grave_counts & GC_WONDER) && check_battlefield_for_subtype(player, TYPE_LAND, SUBTYPE_ISLAND) ){
				event_result |= KEYWORD_FLYING;
			}
			if( (grave_counts & GC_BRAWN) && check_battlefield_for_subtype(player, TYPE_LAND, SUBTYPE_FOREST) ){
				event_result |= KEYWORD_TRAMPLE;
			}
			if( (grave_counts & GC_FILTH) && check_battlefield_for_subtype(player, TYPE_LAND, SUBTYPE_SWAMP) ){
				event_result |= KEYWORD_SWAMPWALK;
			}
			if( (grave_counts & GC_VALOR) && check_battlefield_for_subtype(player, TYPE_LAND, SUBTYPE_PLAINS) ){
				event_result |= KEYWORD_FIRST_STRIKE;
			}
			if( (grave_counts & GC_ANGER) && check_battlefield_for_subtype(player, TYPE_LAND, SUBTYPE_MOUNTAIN) ){
				haste(affected_card_controller, affected_card, event);
			}
		}
	}

	enum{
		GT_DT_CHANDRAS_PHOENIX	= 1<<0,
		GT_DT_AUNTIES_SNITCH	= 1<<1,
		GT_DT_PYREWILD_SHAMAN	= 1<<2,
	};

	// Cards that will do something when they're in a graveyard and damage is dealt.
	// Example: Chandra's Phoenix, Pyrewild Shaman
	if( trigger_condition == TRIGGER_DEAL_DAMAGE && affect_me(player, card) && reason_for_trigger_controller == player ){
		int mode = 0;
		int grave_counts = get_graveyard_counts(player);
		if( get_trap_condition(player, TRAP_CHANDRAS_PHOENIX) && (grave_counts & GC_CHANDRAS_PHOENIX) ){
			mode |= GT_DT_CHANDRAS_PHOENIX;
		}
		if( (get_trap_condition(player, TRAP_PROWL_ROGUE) || get_trap_condition(player, TRAP_PROWL_GOBLIN)) && 
			(grave_counts & GC_AUNTIES_SNITCH) )
		{
			mode |= GT_DT_AUNTIES_SNITCH;
		}
		if( get_trap_condition(1-player, TRAP_DAMAGED_BY_CREATURE) && has_mana(player, COLOR_COLORLESS, 3) &&
			(grave_counts & GC_PYREWILD_SHAMAN) )
		{
			mode |= GT_DT_PYREWILD_SHAMAN;
		}
		if( mode ){
			if(event == EVENT_TRIGGER){
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					const int *graveyard = get_grave(player);
					int count;
					for ( count = count_graveyard(player)-1; count >= 0; --count){
							int csvid = cards_data[graveyard[count]].id;
							switch( csvid ){
									case CARD_ID_CHANDRAS_PHOENIX:
									{
										if( mode & GT_DT_CHANDRAS_PHOENIX ){
											add_card_to_hand(player, graveyard[count] );
											remove_card_from_grave(player, count);
										}
										break;
									}

									case CARD_ID_AUNTIES_SNITCH:
									{
										if( mode & GT_DT_AUNTIES_SNITCH ){
											int choice = 0;
											if( ! duh_mode(player) ){
												choice = do_dialog(player, player, card, -1, -1, " Return Auntie's Snitch\n Pass", 0);
											}
											if( choice == 0 ){
												add_card_to_hand(player, graveyard[count] );
												remove_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_PYREWILD_SHAMAN:
									{
										if( (mode & GT_DT_PYREWILD_SHAMAN) && has_mana(player, COLOR_COLORLESS, 3) ){
											int choice = 0;
											if( ! duh_mode(player) ){
												choice = do_dialog(player, player, card, -1, -1, " Return Pyrewild Shaman\n Pass", 0);
											}
											if( choice == 0 && charge_mana_while_resolving_csvid(CARD_ID_PYREWILD_SHAMAN, EVENT_RESOLVE_TRIGGER, player, COLOR_COLORLESS, 3) ){
												add_card_to_hand(player, graveyard[count]);
												remove_card_from_grave(player, count);
											}
										}
										break;
									}

									default:
										break;

							}
					}
					set_trap_condition(player, TRAP_CHANDRAS_PHOENIX, 0);
			}
		}
	}

	// Nether Traitor + Recover et al. - Cards that will do something when they're in a graveyard and someone plays a specific spell.
	enum
	{
		GTA_CREATURE_YOU_CONTROL_DIED = 1<<0,
	};

	if( event == EVENT_GRAVEYARD_FROM_PLAY && !check_for_death_trigger_removal(affected_card_controller, affected_card) ){
		card_instance_t *affected = get_card_instance(affected_card_controller, affected_card);
		if( affected->kill_code > 0 && affected->kill_code < KILL_EXILE &&
			! check_special_flags2(affected_card_controller, affected_card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE)
		  ){
			int grave_counts = get_graveyard_counts(player);
			if( grave_counts & (GC_NETHER_TRAITOR | GC_RECOVER) ){
				if( affected_card_controller == player ){
					if( in_play(affected_card_controller, affected_card) &&
						is_what(affected_card_controller, affected_card, TYPE_CREATURE) )
					{
						if( get_card_instance(player, card)->targets[1].player < 0 ){
							get_card_instance(player, card)->targets[1].player = 0;
						}
						get_card_instance(player, card)->targets[1].player |= GTA_CREATURE_YOU_CONTROL_DIED;
					}
				}
			}
			if( grave_counts & (GC_BONEYARD_SCOURGE) ){
				if( affected_card_controller == player ){
					if( in_play(affected_card_controller, affected_card) &&
						is_what(affected_card_controller, affected_card, TYPE_CREATURE) &&
						has_subtype(affected_card_controller, affected_card, SUBTYPE_DRAGON) )
					{
						if( get_card_instance(player, card)->targets[1].player < 0 ){
							get_card_instance(player, card)->targets[1].player = 0;
						}
						get_card_instance(player, card)->targets[1].player |= GTA_CREATURE_YOU_CONTROL_DIED;
					}
				}
			}
		}
	}

	if( get_card_instance(player, card)->targets[1].player > 0 && trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && 
		affect_me(player, card) && player == reason_for_trigger_controller)
	{
		int mode = get_card_instance(player, card)->targets[1].player;
		if(event == EVENT_TRIGGER){
			event_result |= RESOLVE_TRIGGER_MANDATORY;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
					const int *graveyard = get_grave(player);
					int count;
					for ( count = count_graveyard(player)-1; count >= 0; --count){
							int csvid = cards_data[graveyard[count]].id;
							switch( csvid ){
									case CARD_ID_NETHER_TRAITOR:
									{
										if( (mode & GTA_CREATURE_YOU_CONTROL_DIED) && has_mana(player, COLOR_BLACK, 1) ){
											int choice = do_dialog(player, player, card, -1, -1, " Return Nether Traitor to play\n Do not return", 0);
											if( choice == 0 ){
												charge_mana(player, COLOR_BLACK, 1);
												if( spell_fizzled != 1 ){
													reanimate_permanent(player, -1, player, count, REANIMATE_DEFAULT);
												}
											}
										}
										break;
									}

									case CARD_ID_CONTROVERT:
									{
										if( has_mana_multi(player, MANACOST_XU(2, 2)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED)  ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Controvert to your hand\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_XU(2, 2));
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count]);
													remove_card_from_grave(player, count);
													kill = 0;
												}
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_GARZAS_ASSASSIN:
									{
										if( can_pay_life(player, ((life[player]+1)/2)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED) ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Garza's Assassin to your hand\n Do not return", 0);
											if( choice == 0 ){
												lose_life(player, ((life[player]+1)/2));
												add_card_to_hand(player, graveyard[count]);
												remove_card_from_grave(player, count);
												kill = 0;
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_GRIM_HARVEST:
									{
										if( has_mana_multi(player, MANACOST_XB(2, 1)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED) ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Grim Harvest to your hand\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_XB(2, 1));
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count]);
													remove_card_from_grave(player, count);
													kill = 0;
												}
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_ICEFALL:
									{
										if( has_mana_multi(player, MANACOST_R(2)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED) ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Icefall to your hand\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_R(2));
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count]);
													remove_card_from_grave(player, count);
													kill = 0;
												}
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_KROVIKAN_ROT :
									{
										if( has_mana_multi(player, MANACOST_XB(1, 2)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED) ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Krovikan Rot to your hand\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_XB(1, 2));
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count]);
													remove_card_from_grave(player, count);
													kill = 0;
												}
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_RESIZE:
									{
										if( has_mana_multi(player, MANACOST_XG(1, 1)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED) ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Resize to your hand\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_XG(1, 1));
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count]);
													remove_card_from_grave(player, count);
													kill = 0;
												}
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}


									case CARD_ID_SUNS_BOUNTY:
									{
										if( has_mana_multi(player, MANACOST_XW(1, 1)) && (mode & GTA_CREATURE_YOU_CONTROL_DIED) ){
											int kill = 1;
											int choice = do_dialog(player, player, card, -1, -1, " Return Sun's Bounty to your hand\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_XW(1, 1));
												if( spell_fizzled != 1 ){
													add_card_to_hand(player, graveyard[count]);
													remove_card_from_grave(player, count);
													kill = 0;
												}
											}
											if( kill == 1){
												rfg_card_from_grave(player, count);
											}
										}
										break;
									}

									case CARD_ID_BONEYARD_SCOURGE:
									{
										if( (mode & GTA_CREATURE_YOU_CONTROL_DIED) && has_mana_multi(player, MANACOST_XB(1, 1)) ){
											int choice = do_dialog(player, player, card, -1, -1, " Return Boneyard Scourge to play\n Do not return", 0);
											if( choice == 0 ){
												charge_mana_multi(player, MANACOST_XB(1, 1));
												if( spell_fizzled != 1 ){
													reanimate_permanent(player, -1, player, count, REANIMATE_DEFAULT);
												}
											}
										}
										break;
									}

									default:
										break;

							}
					}
					get_card_instance(player, card)->targets[1].player = 0;
		}
		else if(event == EVENT_END_TRIGGER){
				get_card_instance(player, card)->targets[1].player = 0;
		}
	}

	// Centaur Vinecrasher
	enable_xtrigger_flags |= ENABLE_XTRIGGER_MILLED;
	if (xtrigger_condition() == XTRIGGER_MILLED && affect_me(player, card) && reason_for_trigger_controller == player)
	{
		int grave_counts = get_graveyard_counts(player);
		if( grave_counts & GC_CENTAUR_VINECRASHER ){
			if (event != EVENT_TRIGGER && event != EVENT_RESOLVE_TRIGGER){
				return;
			}

			int k, num_lands = 0;
			for (k = 0; k < num_cards_milled; ++k){
				if (is_what(-1, cards_milled[k].internal_card_id, TYPE_LAND))
				{
					if (event == EVENT_TRIGGER)
					{
						event_result |= RESOLVE_TRIGGER_MANDATORY;
						return;
					}
					if (event == EVENT_RESOLVE_TRIGGER){
						++num_lands;
					}
				}
			}
			if (num_lands){
				parse_grave_for_centaur_vinecrasher(player, card);
			}
		}
	}

	// Centaur Vinecrasher
	enable_xtrigger_flags |= ENABLE_XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY;
	if (xtrigger_condition() == XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY){
		int grave_counts = get_graveyard_counts(player);
		if( grave_counts & GC_CENTAUR_VINECRASHER ){
			test_definition_t test;
			default_test_definition(&test, TYPE_LAND);
			if (when_a_card_is_put_into_graveyard_from_anywhere_but_library_do_something(player, card, event, player, RESOLVE_TRIGGER_MANDATORY, &test)){
				parse_grave_for_centaur_vinecrasher(player, card);
			}
		}
	}

	// Arclight Phoenix
	if( beginning_of_combat(player, card, event, player) && get_storminstantsorcery_count(player) >= 3 ){
		int grave_counts = get_graveyard_counts(player);
		if( grave_counts & GC_ARCLIGHT_PHOENIX ){
			const int *graveyard = get_grave(player);
			int count;
			for ( count = count_graveyard(player)-1; count >= 0; --count){
				int csvid = cards_data[graveyard[count]].id;
				if( csvid == CARD_ID_ARCLIGHT_PHOENIX ){
					reanimate_permanent(player, card, player, count, REANIMATE_DEFAULT);
				}
			}
		}
	}
	// Lifegain Triggers
	enum{
		GT_LG_DEATHLESS_KNIGHT	= 1<<0,
		GT_LG_PUNISHING_FIRE	= 1<<1,
	};
	if( trigger_condition == TRIGGER_GAIN_LIFE && affect_me(player, card) && reason_for_trigger_controller == player ){
		int mode = 0;
		int grave_counts = get_graveyard_counts(player);
		if( grave_counts & GC_DEATHLESS_KNIGHT && trigger_cause_controller == player && get_trap_condition(player, TRAP_LIFE_GAINED) == 0 ){
			mode |= GT_LG_DEATHLESS_KNIGHT;
		}
		if( grave_counts & GC_PUNISHING_FIRE && trigger_cause_controller != player && has_mana(player, COLOR_RED, 1) ){
			mode |= GT_LG_PUNISHING_FIRE;
		}
		if( mode ){
			if( event == EVENT_TRIGGER )
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			if( event == EVENT_RESOLVE_TRIGGER ){
				const int *graveyard = get_grave(player);
				int count;
				for ( count = count_graveyard(player)-1; count >= 0; --count){
					int csvid = cards_data[graveyard[count]].id;
					switch( csvid ){
							case CARD_ID_DEATHLESS_KNIGHT:
							{
								if( mode & GT_LG_DEATHLESS_KNIGHT ){
									from_grave_to_hand(player, count, -1);
								}
								continue;
							}
							case CARD_ID_PUNISHING_FIRE:
							{
								if( mode & GT_LG_PUNISHING_FIRE && has_mana(player, COLOR_RED, 1) ){	// Deliberately check mana each time
									int card_added = add_card_to_hand(player, graveyard[count]);
									add_state(player, card_added, STATE_INVISIBLE);
									hand_count[player]--;
									int choice = do_dialog(player, player, card_added, -1, -1, " Get back Punishing Fire\n Pass", 0);
									if( choice == 0 ){
										charge_mana(player, COLOR_RED, 1);
										if( spell_fizzled != 1 ){
											from_grave_to_hand(player, count, -1);
										}
									}
									obliterate_card(player, card_added);
								}
								continue;
							}
							default: continue;
					}
				}
			}
		}
	}
}

static void keep_turn_count(int player, int card, event_t event)
{
  if (event == EVENT_BEGIN_TURN && current_turn == player)
	increase_trap_condition(player, TRAP_TURN_COUNT, 1);
}

static int initial_upkeep_triggers(int player, int card, event_t event ){

	if( player == HUMAN && ! get_trap_condition(HUMAN, TRAP_FIRST_TURN_UPKEEP) && upkeep_trigger(player, card, event) ){
		int i;

		// deal with serum powder
		if( player == HUMAN ){

			int p = HUMAN;
			int choice = 1;
			int serum_found = 1;
			if( ! is_unlocked(player, card, event, 7) ){ serum_found = 0; }
			while( serum_found == 1 ){
				serum_found = 0;
				for(i=0;i<active_cards_count[p];i++){
					if( in_hand(p, i) && get_id(p, i ) == CARD_ID_SERUM_POWDER ){
						choice = do_dialog(p, p, i, -1, -1, " Take Serum Powder Mulligan\n Keep Hand", 0);
						serum_found = 1;
						break;
					}
				}
				if( serum_found == 0 || choice == 1 ){
					break;
				}

				int hand_size = 0;
				for(i=0;i<active_cards_count[player];i++){
					if( in_hand(player, i) ){
						hand_size++;
						kill_card(player, i, KILL_EXILE);
					}
				}

				// proceed with normal mulliganning
				int cards = hand_size;
				while(cards > 0 ){
					// draw the appropriate number of cards
					shuffle_vanguard(player, 1);
					draw_cards(player, cards);

					// allow the choice to mulligan
					choice = do_dialog(player, player, card, -1, -1, " Keep\n Mulligan", 0);
					if( choice == 1 ){
						cards--;
					}
					else{
						break;
					}

					// put your hand back into the deck
					for (i = 0; i < active_cards_count[p]; ++i){
						if (in_hand(player, i)){
							put_on_top_of_deck(player, i);
						}
					}
				}
			}


		}
		for(i=0; i<2; i++){
			// leylines and chancellors
			int count = active_cards_count[i]-1;
			while( count > -1 ){
					if( in_hand(i, count) ){
						int id = get_id(i, count );
						if( id == CARD_ID_LEYLINE_OF_THE_VOID ||
						   id == CARD_ID_LEYLINE_OF_SANCTITY ||
						   id == CARD_ID_LEYLINE_OF_PUNISHMENT ||
						   id == CARD_ID_LEYLINE_OF_VITALITY ||
						   id == CARD_ID_LEYLINE_OF_SINGULARITY ||
						   id == CARD_ID_LEYLINE_OF_LIGHTNING ||
						   id == CARD_ID_LEYLINE_OF_THE_MEEK ||
						   id == CARD_ID_LEYLINE_OF_LIFEFORCE ||
						   id == CARD_ID_LEYLINE_OF_ANTICIPATION ||
						   id == CARD_ID_LEYLINE_OF_ABUNDANCE ||
						   id == CARD_ID_LEYLINE_OF_COMBUSTION
						 ){
							card_ptr_t* c_me = cards_ptr[ id ];
							char buffer[100];
							snprintf(buffer, 100, " Put %s into play\n Leave it in hand", c_me->name);
							int choice2 = do_dialog(i, i, count, -1, -1, buffer, 0);
							if( choice2 == 0 ){
							   put_into_play(i, count);
							}
						}
						if( id == CARD_ID_CHANCELLOR_OF_THE_ANNEX ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Chancellor of the Annex\n Pass", 0);
							if( choice2 == 0 ){
								int leg = create_legacy_effect(i, count, card_coa_special_effect);
								set_special_infos(i, leg, 66);
							}
						}
						if( id == CARD_ID_CHANCELLOR_OF_THE_DROSS ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Chancellor of the Dross\n Pass", 0);
							if( choice2 == 0 ){
								lose_life(1-i, 3);
								gain_life(i, 3);
							}
						}
						if( id == CARD_ID_CHANCELLOR_OF_THE_FORGE ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Chancellor of the Forge\n Pass", 0);
							if( choice2 == 0 ){
								token_generation_t token;
								default_token_definition(player, card, CARD_ID_GOBLIN, &token);
								token.t_player = i;
								token.s_key_plus = SP_KEYWORD_HASTE;
								generate_token(&token);
							}
						}
						if( id == CARD_ID_CHANCELLOR_OF_THE_SPIRES ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Chancellor of the Spires\n Pass", 0);
							if( choice2 == 0 ){
								mill(1-i, 7);
							}
						}
						if( id == CARD_ID_CHANCELLOR_OF_THE_TANGLE ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Chancellor of the Tangle\n Pass", 0);
							if( choice2 == 0 ){
								increase_trap_condition(i, TRAP_COT_FLAG, 1);
								/*
								int legacy_card = create_legacy_effect(i, count, &effect_mana_drain );
								card_instance_t *legacy = get_card_instance(i, legacy_card);
								legacy->targets[0].player = PHASE_MAIN1;
								legacy->targets[1].card = CARD_ID_CHANCELLOR_OF_THE_TANGLE;
								*/
							}
						}
						if( id == CARD_ID_GEMSTONE_CAVERNS && hand_count[player] > 1 ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Gemstone Caverns\n Pass", 0);
							if( choice2 == 0 ){
								target_definition_t td;
								default_target_definition(i, count, &td, TYPE_ANY);
								td.zone = TARGET_ZONE_HAND;
								td.allowed_controller = i;
								td.preferred_controller = i;
								td.who_chooses = i;
								td.illegal_abilities = 0;

								card_instance_t *instance2 = get_card_instance(i, count);

								state_untargettable(i, count, 1);

								if( pick_target(&td, "TARGET_CARD") ){
									instance2->number_of_targets = 1;
									rfg_card_in_hand(instance2->targets[0].player, instance2->targets[0].card);
									put_into_play(i, count);
									add_counter(i, count, i, count, COUNTER_LUCK);
								}

								state_untargettable(i, count, 0);
							}
						}
						if( id == CARD_ID_PROVIDENCE ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Providence\n Pass", 0);
							if( choice2 == 0 ){
								set_life_total(i, 26);
							}
						}
						if( id == CARD_ID_SPHINX_OF_FORESIGHT ){
							int choice2 = do_dialog(i, i, count, -1, -1, " Reveal Sphinx of Foresight\n Pass", 0);
							if( choice2 == 0 ){
								scry(player, 3);
							}
						}
					}
					count--;
			}
		}
		increase_trap_condition(HUMAN, TRAP_FIRST_TURN_UPKEEP, 1);
	}

	// deal with challenges
	if( get_setting(SETTING_CHALLENGE_MODE) ){
		if( (get_challenge3() == 5 || get_challenge4() == 0 || get_challenge4() == 1 ||(gauntlet_round >= 29 && gauntlet_round < 40) || (gauntlet_round >= 59)) && current_turn == HUMAN ){
			if( player == HUMAN && upkeep_trigger(player, card, event) ){
				if( get_challenge4() == 0 || get_challenge4() == 1 || (gauntlet_round >= 29 && gauntlet_round < 40) ||
					(gauntlet_round >= 59 && gauntlet_round < 70) || get_challenge3() == 5
				  ){
					apply_challenge_onslaught();
				}
				else if(gauntlet_round >= 70){
						apply_challenge_puzzle_upkeep();
				}
			}
		}
	}


	if( get_setting(SETTING_GAMESTART_SETTINGS_APPLIED) == 0 && ( get_setting(SETTING_AUTO_MILL) || get_setting(SETTING_CRIPPLE_AI) || get_setting(SETTING_CHECK_DECK_LEGALITY) || get_setting(SETTING_CHALLENGE_MODE)) ){
		if( player == HUMAN && trigger_condition == TRIGGER_UPKEEP && affect_me(player, card) ){
			if(event == EVENT_TRIGGER){
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
				if (ai_is_speculating != 1){
					settings[SETTING_GAMESTART_SETTINGS_APPLIED] = 1;
					force_init_upkeep = 0;
				}
				if(get_setting(SETTING_AUTO_MILL) ){
					if( count_deck(HUMAN) > 30 ){
						mill(HUMAN, 30);
						mill(AI, 30);
					}
				}
				if( get_setting(SETTING_CRIPPLE_AI) ){
					// put every card back into the deck
					int count = 0;
					while( count < active_cards_count[AI]){
						if(! in_play(AI, count) ){
							put_on_top_of_deck(AI, count);
						}
						count++;
					}
				}
				if(( get_setting(SETTING_CHECK_DECK_LEGALITY) || get_setting(SETTING_CHALLENGE_MODE) ) && get_challenge_round() != 19){
					int illegal_card = check_deck_legality();
					if ( illegal_card > -1 && POISON_COUNTERS(HUMAN) == 0){
						//gain_life(HUMAN, get_challenge_round());
						if( get_setting(SETTING_CHALLENGE_MODE) ){
							lose_the_game(HUMAN);
						}
						else{
							do_dialog(HUMAN, HUMAN, illegal_card, -1, -1, "Your deck is not legal.", 0);
							lose_the_game(HUMAN);
						}

					}
				}
				if( get_setting(SETTING_CHALLENGE_MODE) ){
					debug_mode = 0;
					challenge_mode_upkeep(0);
				}
			}
		}
	}

	if( event == EVENT_PHASE_CHANGED && current_turn == player && current_phase == PHASE_MAIN1 && get_trap_condition(player, TRAP_COT_FLAG) > 0 ){
		produce_mana(player, COLOR_GREEN, get_trap_condition(player, TRAP_COT_FLAG));
		set_trap_condition(player, TRAP_COT_FLAG, 0);
	}

	return 0;
}

static int count_cards_actually_in_hand(int player){
	int c, total = 0;
	for (c = 0; c < active_cards_count[player]; ++c){
		if (in_hand(player, c)
			&& !(cards_data[get_card_instance(player, c)->internal_card_id].type & TYPE_EFFECT)){	// e.g. "draw a card"
			++total;
		}
	}
	return total;
}

static void debug_settings(int player, int card, event_t event){
	// if we are in challenge mode, make sure all the debug settings are off
	if( get_setting(SETTING_CHALLENGE_MODE) ){
		if( debug_mode == 1 || get_setting(SETTING_AUTO_MILL) || get_setting(SETTING_UNLIMITED_MANA) || get_setting(SETTING_AUTO_HASTE) || get_setting(SETTING_CRIPPLE_AI) || game_number > 0 ){
			do_dialog(HUMAN, player, card, -1, -1, "Invalid Settings", 0);
			lose_the_game(HUMAN);
		}

		if( gauntlet_round < 30 && (( gauntlet_round - get_challenge_round() > 1)  || ( get_challenge_round() - gauntlet_round > 1))  ){
			char buffer[100];
			snprintf(buffer, 100, " gauntlet: %d, challenge: %d", gauntlet_round , get_challenge_round());
			do_dialog(HUMAN, player, card, -1, -1, buffer, 0);
			lose_the_game(HUMAN);
		}

		/*
		if(  count_cards_by_id(HUMAN, CARD_ID_RULES_ENGINE) == 0 && current_phase > PHASE_UPKEEP){
			do_dialog(HUMAN, player, card, -1, -1, "No rules engine", 0);
			lose_the_game(HUMAN);
		}
		*/
	}

	// give each play unlimited mana
	if( get_setting(SETTING_UNLIMITED_MANA) == 1 ){
		int p, c;
		for(p=0;p<2;p++){
			for(c=0;c<6;c++){
				if( ! has_mana(p, c, 10) ) {
					produce_mana(p, c, 10);
				}
			}
		}
	}

	// give all creatures haste
	if( get_setting(SETTING_AUTO_HASTE) ){
		haste(affected_card_controller, affected_card, event);
	}

	if( get_setting(SETTING_VERIFY_HAND_COUNT)
		&& event == EVENT_STATIC_EFFECTS
		&& current_phase != PHASE_DRAW){	// the draw-a-card legacy is sometimes considered to be in hand by the exe, sometimes not - just avoid the issue
		get_card_instance(player, card)->info_slot |= REF_LEYLINES;	// so TRAP_FIRST_TURN_UPKEEP is updated
		if (get_trap_condition(HUMAN, TRAP_FIRST_TURN_UPKEEP)){	// to avoid the false positive at start of game
			int actually_in_hand = count_cards_actually_in_hand(player);
			if (actually_in_hand != hand_count[player]){
				if (ai_is_speculating != 1){
					popup("Rules Engine", "Rules Engine detected hand count inconsistency for %s\nhand_count[%d]=%d\ncount_cards_actually_in_hand(%d)=%d",
						  player == 0 ? "human" : "ai", player, hand_count[player], player, actually_in_hand);
				}
				hand_count[player] = actually_in_hand;
			}
		}
	}
}

static int effect_challenge3(int player, int card, event_t event ){
	if( eot_trigger(player, card, event) ){
		life[HUMAN]=0;
	}
	return 0;
}

static int gauntlet_settings(int player, int card, event_t event ){
	if( ! get_setting(SETTING_CHALLENGE_MODE) ){
		return 0;
	}

	// during the pit challenge, legends have shroud
	if( get_challenge4() == 1 && event == EVENT_ABILITIES ){
		if( has_creature_type(affected_card_controller, affected_card, SUBTYPE_LEGEND ) ){
			event_result |= KEYWORD_SHROUD;
		}
	}

	// during the enchanted challenge, enchantments are indestructible
	if( get_challenge4() == 6 ){
		int c=0;
		for(c=0;c< active_cards_count[AI];c++){
			card_data_t* card_d = get_card_data(AI, c);
			if((card_d->type & TYPE_ENCHANTMENT) && in_play(AI, c)){
				indestructible(AI, c, event);
			}
		}
	}

	// if we won the enchanted challenge, your enchantments are indestructible
	if( event == EVENT_GRAVEYARD_FROM_PLAY && is_unlocked(HUMAN, card, event, 36) ){
		int c=0;
		for(c=0;c< active_cards_count[HUMAN];c++){
			card_data_t* card_d = get_card_data(HUMAN, c);
			if((card_d->type & TYPE_ENCHANTMENT) && in_play(HUMAN, c)){
				indestructible(HUMAN, c, event);
			}
		}
	}

	if( (( gauntlet_round >= 71 && gauntlet_round <= 80 ) || get_challenge2() == 1 ) && player == HUMAN){
		skip_your_draw_step(player, event);
	}

	if( get_challenge2() == 3 ){
		if(event == EVENT_MODIFY_COST_GLOBAL && player == HUMAN && affected_card_controller == player
		   && get_trap_condition(player, TRAP_CHALLENGE_EPIC) && !is_what(affected_card_controller, affected_card, TYPE_LAND)){
			infinite_casting_cost();
		}

		// keep track of spells played
		if(trigger_condition == TRIGGER_SPELL_CAST && event == EVENT_END_TRIGGER && affect_me(player, card)
		   && player == reason_for_trigger_controller && player == HUMAN && player == trigger_cause_controller
		   && !is_what(trigger_cause_controller, trigger_cause, TYPE_LAND)){
			set_trap_condition(player, TRAP_CHALLENGE_EPIC, 1);
		}
	}

	if( get_challenge3() == 8 ){
		if(trigger_condition == TRIGGER_SPELL_CAST && event == EVENT_END_TRIGGER && affect_me(player, card)
		   && player == reason_for_trigger_controller && trigger_cause_controller == HUMAN && player == HUMAN)
		{
			card_instance_t *played= get_card_instance(trigger_cause_controller, trigger_cause);
			if( ! ( cards_data[ played->internal_card_id].type & TYPE_LAND ) ){
				create_legacy_effect(player, card, &effect_challenge3 );
			}
		}
	}
	else if( get_challenge4() == 3 ){
		if(trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card)
		   && player == reason_for_trigger_controller && trigger_cause_controller == AI && player == AI)
		{
			card_instance_t *played= get_card_instance(trigger_cause_controller, trigger_cause);
			if( ! ( cards_data[ played->internal_card_id].type & TYPE_LAND ) ){
				if(event == EVENT_TRIGGER){
					event_result |= RESOLVE_TRIGGER_MANDATORY;
				}
				else if(event == EVENT_RESOLVE_TRIGGER){
					do_cascade(trigger_cause_controller, trigger_cause, -1);
				}
			}
		}
	}

	int round = get_challenge_round() - 1;

	// end the game if the time limit for puzzle challenge is over
	if( ( gauntlet_round == 72 || gauntlet_round == 73 ) && current_turn == HUMAN && current_phase == PHASE_MAIN1 ){
		life[HUMAN]=0;
		raw_set_poison(HUMAN, 10);
	}
	else if( gauntlet_round > 70 && gauntlet_round < 81 && current_turn == HUMAN && eot_trigger(player, card, event) ){
		life[HUMAN]=0;
		raw_set_poison(HUMAN, 10);
	}

	if( round < 49 || gauntlet_round > 59 ){ return 0; }
	/*
	if(event == EVENT_MODIFY_COST_GLOBAL ){
		card_instance_t *instance = get_card_instance( affected_card_controller, affected_card);
		int type = cards_data[ instance->internal_card_id ].type;

		if( round == 49 && ( instance->card_color & COLOR_TEST_BLACK ) && ! ( type & TYPE_LAND ) && ! ( type & TYPE_ARTIFACT ) ){
			infinite_casting_cost();
		}
		else if( round == 50 && ! ( type & TYPE_LAND ) && ! ( type & TYPE_ARTIFACT )&&instance->card_color & COLOR_TEST_BLUE ){
			infinite_casting_cost();
		}
		else if( round == 51 && ! ( type & TYPE_LAND ) && ! ( type & TYPE_ARTIFACT )&&instance->card_color & COLOR_TEST_GREEN ){
			infinite_casting_cost();
		}
		else if( round == 52 && ! ( type & TYPE_LAND ) && ! ( type & TYPE_ARTIFACT )&&instance->card_color & COLOR_TEST_RED ){
			infinite_casting_cost();
		}
		else if( round == 53 && ! ( type & TYPE_LAND ) && ! ( type & TYPE_ARTIFACT )&& instance->card_color & COLOR_TEST_WHITE ){
			infinite_casting_cost();
		}
		else if( round == 54 && type & TYPE_ARTIFACT ){
			infinite_casting_cost();
		}
		else if( round == 55 && is_what(affected_card_controller, affected_card, TYPE_ENCHANTMENT | TARGET_TYPE_PLANESWALKER)){
			infinite_casting_cost();
		}
		else if( round == 56 && type & TYPE_CREATURE ){
			infinite_casting_cost();
		}
		else if( round == 57 && is_what(affected_card_controller, affected_card, TYPE_SPELL)){
			infinite_casting_cost();
		}
		else if( round == 58 && type & TYPE_LAND ){
			infinite_casting_cost();
		}
	}
	*/
	return 0;
}

static void vengeful_pharaoh_effect(int player, int card, event_t event ){

	if( trigger_condition == TRIGGER_DEAL_DAMAGE && affect_me(player, card) &&
		reason_for_trigger_controller == player && current_turn == 1-player
	  ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.required_state = TARGET_STATE_ATTACKING;
		td.allowed_controller = 1-player;
		td.preferred_controller = 1-player;
		td.illegal_abilities |= KEYWORD_PROT_BLACK | KEYWORD_PROT_CREATURES;
		td.allow_cancel = 0;

		if( can_target(&td) && (current_phase == PHASE_FIRST_STRIKE_DAMAGE || current_phase == PHASE_NORMAL_COMBAT_DAMAGE)
		  ){
			if(event == EVENT_TRIGGER){
				event_result |= 2;
			}
			else if( event == EVENT_RESOLVE_TRIGGER ){
				const int *grave = get_grave(player);
				int count = count_graveyard(player)-1;
				while( count > -1 ){
					if( cards_data[grave[count]].id == CARD_ID_VENGEFUL_PHARAOH && can_target(&td) ){
						pick_target(&td, "TARGET_CREATURE");
						card_instance_t *instance = get_card_instance(player, card);
						kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
						int card_added = add_card_to_hand(player, grave[count]);
						remove_card_from_grave(player, count);
						put_on_top_of_deck(player, card_added);
					}
					count--;
				}
			}
		}
	}

	return;
}

int check_card_for_rules_engine(int card){
	// card --> internal card id of the card to examine
	if( card < 0 ){
		return 0;
	}
	int result = 0;
	// Leylines & 'get_turn_count'
		if( cards_data[card].id == CARD_ID_SERUM_POWDER ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_THE_VOID ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_SANCTITY ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_PUNISHMENT ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_VITALITY ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_SINGULARITY ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_LIGHTNING ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_THE_MEEK ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_LIFEFORCE ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_ABUNDANCE ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_COMBUSTION ||
			cards_data[card].id == CARD_ID_LEYLINE_OF_ANTICIPATION ||
			cards_data[card].id == CARD_ID_CHANCELLOR_OF_THE_ANNEX ||
			cards_data[card].id == CARD_ID_CHANCELLOR_OF_THE_DROSS ||
			cards_data[card].id == CARD_ID_CHANCELLOR_OF_THE_FORGE ||
			cards_data[card].id == CARD_ID_CHANCELLOR_OF_THE_SPIRES ||
			cards_data[card].id == CARD_ID_CHANCELLOR_OF_THE_TANGLE ||
			cards_data[card].id == CARD_ID_GEMSTONE_CAVERNS ||
			cards_data[card].id == CARD_ID_SERRA_AVENGER ||
			cards_data[card].id == CARD_ID_PROVIDENCE ||
			cards_data[card].id == CARD_ID_SPHINX_OF_FORESIGHT
		  ){
			result |= REF_LEYLINES;
		}
	// Traps
		if( cards_data[card].id == CARD_ID_MANA_MAZE || cards_data[card].id == CARD_ID_ROCK_JOCKEY
		  || cards_data[card].id == CARD_ID_KELDON_TWILIGHT ){ result |= REF_TRAP_CONDITIONS; }
		if( cards_data[card].cc[2] == 13 || cards_data[card].id == CARD_ID_BATTERING_WURM || cards_data[card].id == CARD_ID_BLOODSCALE_PROWLER || cards_data[card].id == CARD_ID_GHOR_CLAN_SAVAGE || cards_data[card].id == CARD_ID_RABBLE_ROUSER || 
			(cards_data[card].id != CARD_ID_MINDBREAK_TRAP && cards_data[card].id != CARD_ID_RUNEFLARE_TRAP && has_subtype_by_id(-1, cards_data[card].id, SUBTYPE_TRAP)) ||
			cards_data[card].id == CARD_ID_SEARING_BLAZE ||
			cards_data[card].id == CARD_ID_BLOODCHIEF_ASCENSION ||
			cards_data[card].id == CARD_ID_PYREWILD_SHAMAN ||
			cards_data[card].id == CARD_ID_CHANDRAS_PHOENIX ||
			cards_data[card].id == CARD_ID_ARCHENEMY ||
			cards_data[card].id == CARD_ID_BLOODSOAKED_CHAMPION ||
			cards_data[card].id == CARD_ID_HOWL_OF_THE_HORDE ||
			cards_data[card].id == CARD_ID_DECOMMISSION ||
			cards_data[card].id == CARD_ID_RUINS_OF_ORAN_RIEF ||
			cards_data[card].id == CARD_ID_ORAN_RIEF_THE_VASTWOOD ||
			cards_data[card].id == CARD_ID_NOVIJEN_HEART_OF_PROGRESS ||
			cards_data[card].id == CARD_ID_HIXUS_PRISON_WARDEN ||
			cards_data[card].id == CARD_ID_TYMNA_THE_WEAVER ||
			cards_data[card].id == CARD_ID_FAIRGROUNDS_TRUMPETER ||
			cards_data[card].id == CARD_ID_HOLLOW_ONE ||
			cards_data[card].id == CARD_ID_DEATHLESS_KNIGHT ||
			cards_data[card].id == CARD_ID_LIGHTNING_PHOENIX ||
			cards_data[card].id == CARD_ID_ROWAN_SCHOLAR_OF_SPARKS ||
			cards_data[card].id == CARD_ID_REGAL_BLOODLORD ||
			cards_data[card].id == CARD_ID_RESPLENDENT_ANGEL ||
			cards_data[card].id == CARD_ID_BLOODCRAZED_GOBLIN ||
			cards_data[card].id == CARD_ID_CRESTED_SUNMARE ||
			cards_data[card].id == CARD_ID_ARCHFIEND_OF_DESPAIR ||
			cards_data[card].id == CARD_ID_RIX_MAADI_GUILDMAGE ||
			cards_data[card].id == CARD_ID_SWEET_GUM_RECLUSE
		  ){
			result |= REF_TRAP_CONDITIONS;
		}
	// Storm count
		if( cards_data[card].cc[2] == 12 ||
			cards_data[card].id == CARD_ID_MAELSTROM_NEXUS ||
			cards_data[card].id == CARD_ID_LURE_OF_PREY ||
			cards_data[card].id == CARD_ID_MOGG_CONSCRIPTS ||
			cards_data[card].id == CARD_ID_MINDS_DESIRE ||
			cards_data[card].id == CARD_ID_WING_SHARDS ||
			cards_data[card].id == CARD_ID_MINDBREAK_TRAP ||
			cards_data[card].id == CARD_ID_SIFT_THROUGH_SANDS ||
			cards_data[card].id == CARD_ID_RASHMI_ETERNITIES_CRAFTER ||
			cards_data[card].id == CARD_ID_VIAL_SMASHER_THE_FIERCE ||
			cards_data[card].id == CARD_ID_PATRICIANS_SCORN ||
			cards_data[card].id == CARD_ID_LAMBHOLT_ELDER ||
			cards_data[card].id == CARD_ID_SAGE_OF_ANCIENT_LORE ||
			cards_data[card].id == CARD_ID_VOLCANIC_TORRENT
			
		  ){
			result |= REF_STORM_COUNT;
		}
	// Dredge
		if( has_dredge(&cards_data[card]) ){
			result |= REF_DREDGE;
		}
	// Graveyard upkeep trigger
		if( cards_data[card].cc[2] == 5 ||
			cards_data[card].id == CARD_ID_DEATH_SPARK ||
			cards_data[card].id == CARD_ID_ETERNAL_DRAGON ||
			cards_data[card].id == CARD_ID_NIM_DEVOURER ||
			cards_data[card].id == CARD_ID_NECROSAVANT ||
			cards_data[card].id == CARD_ID_UNDEAD_GLADIATOR
		  ){
			result |= REF_UPKEEP_ABILITY_IN_GRAVE;
		}
	// Static / Triggered abilities in graveyard
		if( cards_data[card].cc[2] == 2 || cards_data[card].cc[2] == 20 || cards_data[card].cc[2] == 18 ||
			cards_data[card].id == CARD_ID_VENGEVINE ||
			cards_data[card].id == CARD_ID_ULAMOG_THE_INFINITE_GYRE ||
			cards_data[card].id == CARD_ID_KOZILEK_BUTCHER_OF_TRUTH ||
			cards_data[card].id == CARD_ID_EMRAKUL_THE_AEONS_TORN ||
			cards_data[card].id == CARD_ID_DARKSTEEL_COLOSSUS ||
			cards_data[card].id == CARD_ID_BLIGHTSTEEL_COLOSSUS ||
			cards_data[card].id == CARD_ID_PROGENITUS ||
			cards_data[card].id == CARD_ID_AUNTIES_SNITCH ||
			cards_data[card].id == CARD_ID_PYREWILD_SHAMAN ||
			cards_data[card].id == CARD_ID_NEXUS_OF_FATE ||
			cards_data[card].id == CARD_ID_ARCLIGHT_PHOENIX ||
			cards_data[card].id == CARD_ID_CURIOUS_OBSESSION 
		  ){
			result |= REF_CONT_AND_TRIG_ABILITY_IN_GRAVE;
		}

	// Life gain triggers in graveyard, to enable the necessary EA_LICH
		if( cards_data[card].id == CARD_ID_DEATHLESS_KNIGHT ||
			cards_data[card].id == CARD_ID_PUNISHING_FIRE
		  ){
			result |= REF_GAIN_LIFE_TRIGGER | REF_CONT_AND_TRIG_ABILITY_IN_GRAVE;
		}

		if( cards_data[card].id == CARD_ID_BRIDGE_FROM_BELOW ){
			result |= REF_BRIDGE_FROM_BELOW;
		}
		/*
		if( !(original_result & (1<<8)) ){
			if( cards_data[card].id == CARD_ID_ELSPETH_KNIGHT_ERRANT ){
				result+=256;
			}
		}
		*/
		if( cards_data[card].id == CARD_ID_KROVIKAN_HORROR ){
			result |= REF_KROVIKAN_HORROR;
		}
	// Discard trigger / Madness
		if( cards_data[card].cc[2] == 11 ||
			cards_data[card].id == CARD_ID_OBSTINATE_BALOTH ||
			cards_data[card].id == CARD_ID_WILT_LEAF_LIEGE ||
			cards_data[card].id == CARD_ID_METROGNOME ||
			cards_data[card].id == CARD_ID_LOXODON_SMITER ||
			cards_data[card].id == CARD_ID_QUAGNOTH ||
			cards_data[card].id == CARD_ID_DODECAPOD ||
			cards_data[card].id == CARD_ID_ICHOR_SLICK ||
			cards_data[card].id == CARD_ID_NULLHIDE_FEROX
		  ){
			result |= REF_DISCARD_TRIGGER_MADNESS;
		}
	// Cards with activated abilities in graveyard / hand (Cycling, Flashback, Retrace, Unearth and so on)
		if( (cards_data[card].cc[2] == 9 && !(cards_data[card].type & TYPE_ENCHANTMENT)) || //Direct comparison with TYPE_ENCHANTMENT ok here, as part of an inline call to is_planeswalker().
			cards_data[card].cc[2] == 10 || // Retrace
			cards_data[card].cc[2] == 4 || // Cycling
			cards_data[card].cc[2] == 17 || // Scavenge
			cards_data[card].cc[2] == 21 || // generic activated ability from graveyard, without 9's overloading
			cards_data[card].cc[2] == 23 || // generic activated ability from graveyard and an activation from hand
			cards_data[card].cc[2] == 24 || // Aftermath
			cards_data[card].cc[2] == 25 || // Jump-start
			cards_data[card].cc[2] == 27 || // Escape
			cards_data[card].id == CARD_ID_VISCERA_DRAGGER ||
			cards_data[card].id == CARD_ID_HAAKON_STROMGALD_SCOURGE ||
			cards_data[card].id == CARD_ID_SILENT_BLADE_ONI ||
			cards_data[card].id == CARD_ID_MARSHALING_CRY ||
			cards_data[card].id == CARD_ID_UNDEAD_GLADIATOR ||
			cards_data[card].id == CARD_ID_DRAGON_WINGS ||
			cards_data[card].id == CARD_ID_VINEWEFT ||
			cards_data[card].id == CARD_ID_GRYFFS_BOON ||
			cards_data[card].id == CARD_ID_MISTHOLLOW_GRIFFIN ||
			cards_data[card].id == CARD_ID_HOGAAK_ARISEN_NECROPOLIS ||
			cards_data[card].id == CARD_ID_ELSPETH_SUNS_NEMESIS ||
			cards_data[card].id == CARD_ID_DIHADAS_PLOY
		  ){
			result |= REF_ACTIVATED_ABILITIES_HAND_GRAVE;
		}
	// Deadbox
		if( cards_data[card].cc[2] == 14 ){
			result |= REF_DEADBOX;
		}

		if( cards_data[card].id == CARD_ID_VENGEFUL_PHARAOH ){
			result |= REF_VENGEFUL_PHARAOH;
		}
	// Miracle
		if( cards_data[card].cc[2] == 15 ){
			result |= REF_MIRACLES;
		}
	// Forecast
		if( cards_data[card].cc[2] == 16 ){
			result |= REF_FORECAST;
			result |= REF_ACTIVATED_ABILITIES_HAND_GRAVE;
		}
	// Conspire
		if( cards_data[card].cc[2] == 19 ){
			result |= REF_CONSPIRE;
		}
	// Beginning of combat effects
		if( cards_data[card].cc[2] == 22 ){
			result |= REF_BEGINNING_OF_COMBAT_EFFECTS;
		}
	// Graveyard EoT trigger
		if( cards_data[card].cc[2] == 28 ){
			result |= REF_EOT_ABILITY_IN_GRAVE;
		}
	return result;
}

static void shape_deadbox(void){
	deadbox_card[AI] = generate_reserved_token_by_id(AI, CARD_ID_DEADBOX);
	deadbox_card[HUMAN] = generate_reserved_token_by_id(HUMAN, CARD_ID_DEADBOX);
}

static void shape_rules_engine(int infos){
		int z;
		for (z = 0; z < 2; z++){
			rules_engine_card[z] = generate_reserved_token_by_id(z, CARD_ID_RULES_ENGINE); // rules engine
			card_instance_t *instance = get_card_instance(z, rules_engine_card[z]);
			instance->info_slot = infos;
			// Initialize everything from targets[5] up to end of targets array to 0
			memset(&instance->targets[5], 0, sizeof(target_t) * 14);
		}
}

static void clear_temporary_traps(card_instance_t* instance);
static void check_trap_conditions(int player, int card, event_t event);

static int check_decks_for_rules_engine(void){

	int i;
	int z;
	int result = 0;
	for(z=0; z < 2; z++){
		int *deck = deck_ptr[z];
		for(i=0; i < count_deck(z); i++ ){
			result |= check_card_for_rules_engine(deck[i]);
		}
		for (i = 0; i < active_cards_count[z]; ++i){
			result |= check_card_for_rules_engine(get_card_instance(z, i)->internal_card_id);
		}
	}
	return result;
}

void recalculate_rules_engine_and_deadbox(void)
{
  int flags = check_decks_for_rules_engine();

  if (flags & REF_DEADBOX)
	{
	  if (get_deadbox_card(HUMAN) == -1)
		shape_deadbox();
	}
  else
	{
	  int db = get_deadbox_card(HUMAN);
	  if (db != -1)
		kill_card(HUMAN, db, KILL_SACRIFICE);
	  db = get_deadbox_card(AI);
	  if (db != -1)
		kill_card(AI, db, KILL_SACRIFICE);
	  deadbox_card[HUMAN] = deadbox_card[AI] = -1;
	}

  if (flags & ~REF_DEADBOX)
	{
	  int re = get_rules_engine_card(HUMAN);
	  if (re == -1)
		shape_rules_engine(flags);
	  else
		{
		  get_card_instance(HUMAN, re)->info_slot = flags;
		  re = get_rules_engine_card(AI);
		  if (re != -1)
			get_card_instance(AI, re)->info_slot = flags;
		}
	}
  else
	{
	  int re = get_rules_engine_card(HUMAN);
	  if (re != -1)
		kill_card(HUMAN, re, KILL_SACRIFICE);
	  re = get_rules_engine_card(AI);
	  if (re != -1)
		kill_card(AI, re, KILL_SACRIFICE);
	  rules_engine_card[HUMAN] = rules_engine_card[AI] = -1;
	}
}

void update_rules_engine(int infos){
	if( infos < 1 ){
		return;
	}
	int re = get_rules_engine_card(HUMAN);
	if( re < 0 ){
		if( infos != 8192 ){
			shape_rules_engine(infos);
		}
	}
	else{
		int i;
		for(i=0; i<2; i++){
			int re_card = get_rules_engine_card(i);
			card_instance_t *instance = get_card_instance( i, re_card );
			instance->info_slot |= infos;
		}
	}
	if( infos & 8192 ){
		if( get_deadbox_card(HUMAN) == -1 ){
			shape_deadbox();
		}
	}
}

int get_rules_engine_infos(int player){
	int re = get_rules_engine_card(player);
	if( re > -1 ){
		card_instance_t *instance = get_card_instance(player,re);
		return instance->info_slot;
	}
	return 0;
}

int get_deadbox_card(int player){
	return deadbox_card[player];
}

void game_startup(void){

	memset(graveyard_source, -1, sizeof(graveyard_source));
	memset(graveyard_death_sources, -1, sizeof(graveyard_death_sources));
	graveyard_death_turn = -1;
	next_graveyard_source_id = 1;

	int re_infos = 0;

	re_infos = check_decks_for_rules_engine();

	hack_allow_sorcery_if_rules_engine_is_only_effect = 0;

	if( get_setting(SETTING_CHALLENGE_MODE) ){
		re_infos |= REF_LEYLINES; // upkeep triggers
		re_infos |= REF_GAUNTLET; // gauntlet settings
		set_challenge_round();
	}
	if( get_setting(SETTING_ARCHENEMY) ){	// Also set by the Archenemy card, if it's in a deck instead of playing via setting.
		re_infos |= REF_TRAP_CONDITIONS;
	}
	vanguard_check();

	// These options act through the Rules Engine card, which the decks alone may not call for.
	if( get_setting(SETTING_AUTO_MILL) || get_setting(SETTING_CRIPPLE_AI) || get_setting(SETTING_CHECK_DECK_LEGALITY) ||
		get_setting(SETTING_UNLIMITED_MANA) || get_setting(SETTING_AUTO_HASTE) || get_setting(SETTING_VERIFY_HAND_COUNT) ){
		re_infos |= REF_LEYLINES;
	}

	if (get_setting(SETTING_RULES_ENGINE) == 0){
		return;
	}

	if( re_infos & REF_DEADBOX ){
		shape_deadbox();
	}

	if( re_infos > 0 && re_infos != REF_DEADBOX ){
		shape_rules_engine(re_infos);
	}

	return;
}

void set_starting_life_total(int player, int amount ){
	starting_life_total[player] = life[player] = amount;
}

// Clear the per-turn trap conditions out at start of turn
int get_starting_life_total(int player){
	return starting_life_total[player];
}

static void increase_trap_condition_impl(int player, int trap, int val, int add /*otherwise set*/)
{
  if (add && val == 0)
	return;

  int rec = get_rules_engine_card(player);
  if (rec < 0)
	return;

  card_instance_t* instance = get_card_instance(player, rec);

  // Strictly speaking, this is undefined behavior, but should work on everything Manalink can.
  rules_engine_globals_t* globals = (rules_engine_globals_t*)(&instance->targets[0].player);

  int bit, idx = trap & 0xFF;

  // Uses gcc case ranges extension.  Could be done (more verbosely) with a series of if/elses, of course.
  switch (trap)
	{
	  case TRAP_MIN_SHORTS_PER_TURN ... TRAP_MAX_SHORTS_PER_TURN:
		if (add)
		  val += globals->shorts_per_turn[idx];

		if (val > USHRT_MAX)
		  val = USHRT_MAX;
		else if (val < 0)
		  val = 0;

		globals->shorts_per_turn[idx] = val;
		break;

	  case TRAP_MIN_SHORTS_PERSISTENT ... TRAP_MAX_SHORTS_PERSISTENT:
		if (add)
		  val += globals->shorts_persistent[idx];

		if (val > USHRT_MAX)
		  val = USHRT_MAX;
		else if (val < 0)
		  val = 0;

		globals->shorts_persistent[idx] = val;
		break;

	  case TRAP_MIN_BYTES_PER_TURN ... TRAP_MAX_BYTES_PER_TURN:
		if (add)
		  val += globals->bytes_per_turn[idx];

		if (val > UCHAR_MAX)
		  val = UCHAR_MAX;
		else if (val < 0)
		  val = 0;

		globals->bytes_per_turn[idx] = val;
		break;

	  case TRAP_MIN_BYTES_PERSISTENT ... TRAP_MAX_BYTES_PERSISTENT:
		if (add)
		  val += globals->bytes_persistent[idx];

		if (val > UCHAR_MAX)
		  val = UCHAR_MAX;
		else if (val < 0)
		  val = 0;

		globals->bytes_persistent[idx] = val;
		break;

	  case TRAP_MIN_NYBBLES_PER_TURN ... TRAP_MAX_NYBBLES_PER_TURN:
		if (idx % 2 == 0)
		  {
			// low nybble
			idx /= 2;

			if (add)
			  val += globals->nybbles_per_turn[idx] & 0x0F;

			if (val > 0x0F)
			  val = 0x0F;
			else if (val < 0)
			  val = 0;

			globals->nybbles_per_turn[idx] = (globals->nybbles_per_turn[idx] & ~0x0F) | val;
		  }
		else
		  {
			// high nybble
			idx /= 2;

			if (add)
			  val += (globals->nybbles_per_turn[idx] & 0xF0) >> 4;

			if (val > 0x0F)
			  val = 0x0F;
			else if (val < 0)
			  val = 0;

			globals->nybbles_per_turn[idx] = (globals->nybbles_per_turn[idx] & ~0xF0) | (val << 4);
		  }
		break;

	  case TRAP_MIN_BITS_PER_TURN ... TRAP_MAX_BITS_PER_TURN:
		bit = idx % 8;
		idx /= 8;

		if (val > 0)
		  globals->bits_per_turn[idx] |= 1 << bit;
		else
		  globals->bits_per_turn[idx] &= ~(1 << bit);
		break;

	  case TRAP_MIN_BITS_PERSISTENT ... TRAP_MAX_BITS_PERSISTENT:
		bit = idx % 8;
		idx /= 8;

		if (val > 0)
		  globals->bits_persistent[idx] |= 1 << bit;
		else
		  globals->bits_persistent[idx] &= ~(1 << bit);
		break;
	}
}

int get_trap_condition(int player, int trap)
{
  int rec = get_rules_engine_card(player);
  if (rec < 0)
	return 0;

  card_instance_t* instance = get_card_instance(player, rec);

  // Strictly speaking, this is undefined behavior, but should work on everything Manalink can.
  rules_engine_globals_t* globals = (rules_engine_globals_t*)(&instance->targets[0].player);

  int bit, idx = trap & 0xFF;

  // Uses gcc case ranges extension.  Could be done (more verbosely) with a series of if/elses, of course.
  switch (trap)
	{
	  case TRAP_MIN_SHORTS_PER_TURN ... TRAP_MAX_SHORTS_PER_TURN:
		return globals->shorts_per_turn[idx];

	  case TRAP_MIN_SHORTS_PERSISTENT ... TRAP_MAX_SHORTS_PERSISTENT:
		return globals->shorts_persistent[idx];

	  case TRAP_MIN_BYTES_PER_TURN ... TRAP_MAX_BYTES_PER_TURN:
		return globals->bytes_per_turn[idx];

	  case TRAP_MIN_BYTES_PERSISTENT ... TRAP_MAX_BYTES_PERSISTENT:
		return globals->bytes_persistent[idx];

	  case TRAP_MIN_NYBBLES_PER_TURN ... TRAP_MAX_NYBBLES_PER_TURN:
		if (idx % 2 == 0)
		  {
			// low nybble
			idx /= 2;

			return globals->nybbles_per_turn[idx] & 0x0F;
		  }
		else
		  {
			// high nybble
			idx /= 2;

			return (globals->nybbles_per_turn[idx] & 0xF0) >> 4;
		  }

	  case TRAP_MIN_BITS_PER_TURN ... TRAP_MAX_BITS_PER_TURN:
		bit = idx % 8;
		idx /= 8;

		return (globals->bits_per_turn[idx] & (1 << bit)) ? 1 : 0;

	  case TRAP_MIN_BITS_PERSISTENT ... TRAP_MAX_BITS_PERSISTENT:
		bit = idx % 8;
		idx /= 8;

		return (globals->bits_persistent[idx] & (1 << bit)) ? 1 : 0;
	}

  return 0;
}

static void clear_temporary_traps(card_instance_t* instance)
{
  // Strictly speaking, this is undefined behavior, but should work on everything Manalink can.
  rules_engine_globals_t* globals = (rules_engine_globals_t*)(&instance->targets[0].player);

  memset(globals->shorts_per_turn, 0, sizeof(globals->shorts_per_turn));
  memset(globals->bytes_per_turn, 0, sizeof(globals->bytes_per_turn));
  memset(globals->nybbles_per_turn, 0, sizeof(globals->nybbles_per_turn));
  memset(globals->bits_per_turn, 0, sizeof(globals->bits_per_turn));
}

static void check_trap_conditions(int player, int card, event_t event){

	if( player != HUMAN ){ return; }

	// Oran Rief the Vastwood + Novijen, Heart of Progress + Hixus, Prison Warden
	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && event == EVENT_TRIGGER && is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) ){
		set_special_flags(trigger_cause_controller, trigger_cause, SF_JUST_CAME_INTO_PLAY);
	}

	// how many unblocked creatures
	int i, p = current_turn;
	if( event == EVENT_DECLARE_BLOCKERS ){
		for(i=0;i<active_cards_count[p];i++){
			if( is_unblocked(p, i) ){
				increase_trap_condition(current_turn, TRAP_UNBLOCKED_CREATURES, 1);
			}
		}
	}

	// was life gained?
	// handled in "gain_life" in "functions.c"

	// how many Zubera died this turn?
	if( event == EVENT_GRAVEYARD_FROM_PLAY && in_play(affected_card_controller, affected_card) ){
		int kill_code = get_card_instance(affected_card_controller, affected_card)->kill_code;
		if( kill_code >= KILL_DESTROY && kill_code < KILL_EXILE ){
			if( has_subtype(affected_card_controller, affected_card, SUBTYPE_ZUBERA) ){
				increase_trap_condition(affected_card_controller, TRAP_DEAD_ZUBERA_COUNT, 1);
			}
			if( get_id(affected_card_controller, affected_card) == CARD_ID_CLUE && kill_code == KILL_SACRIFICE ){
				increase_trap_condition(affected_card_controller, TRAP_CLUES_SACRIFICED, 1);
			}
		}
	}

	if(event == EVENT_DECLARE_BLOCKERS){
		int count = 0;
		while(count < active_cards_count[current_turn]){
			if( is_what(current_turn, count, TYPE_CREATURE) && is_attacking(current_turn, count)  ){
				set_trap_condition(current_turn, TRAP_RAID, 1);

				if( has_subtype(current_turn, count, SUBTYPE_ROGUE) ){
					set_trap_condition(current_turn, TRAP_ATTACKED_ROGUE, 1);
					break;
				}
			}
			count++;
		}
	}

#if 0
	/* Nothing currently checks TRAP_NUMBER_OF_ATTACKING_CREATURES (byte), and TRAP_NEMESIS_TRAP (bit) is inaccurate - the card's mana cost decreases if a white
	 * creature is currently attacking, not if one attacked this turn; and something may well have already destroyed it. */

	// how many creatures are attacking?
	if(event == EVENT_DECLARE_BLOCKERS){
		int count = 0;
		while(count < active_cards_count[current_turn]){
			if( is_what(current_turn, count, TYPE_CREATURE) && is_attacking(current_turn, count)  ){
				increase_trap_condition(current_turn, TRAP_NUMBER_OF_ATTACKING_CREATURES, 1);
				if( get_color(current_turn, count) & COLOR_TEST_WHITE ){
					increase_trap_condition(player, TRAP_NEMESIS_TRAP, 1);
					increase_trap_condition(1-player, TRAP_NEMESIS_TRAP, 1);
				}
			}
			count++;
		}
	}
	else{
		set_trap_condition(current_turn, TRAP_NUMBER_OF_ATTACKING_CREATURES, 0);
		set_trap_condition(1-current_turn, TRAP_NUMBER_OF_ATTACKING_CREATURES, 0);
	}
#endif

	// Count this land after both players have checked for earlier entries.
	// The human rules object receives EVENT_END_TRIGGER once per player.
	if( event == EVENT_END_TRIGGER && trigger_condition == TRIGGER_COMES_INTO_PLAY &&
		reason_for_trigger_controller == 1-current_turn && is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
		increase_trap_condition(trigger_cause_controller, TRAP_LANDS_PLAYED, 1);
	}

	// did an artifact / creature / land come into play?
	if(event == EVENT_END_TRIGGER && trigger_condition == TRIGGER_COMES_INTO_PLAY && reason_for_trigger_controller == affected_card_controller){
		if( is_what(trigger_cause_controller, trigger_cause, TYPE_ARTIFACT) ){
			increase_trap_condition(trigger_cause_controller, TRAP_ARTIFACTS_PLAYED, 1);
		}
		if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) ){
			increase_trap_condition(trigger_cause_controller, TRAP_CREATURES_PLAYED, 1);
			if( get_color(trigger_cause_controller, trigger_cause) & COLOR_TEST_GREEN ){
				increase_trap_condition(trigger_cause_controller, TRAP_PERMAFROST_TRAP, 1);
			}
		}
		if( is_planeswalker(trigger_cause_controller, trigger_cause) ){
			increase_trap_condition(trigger_cause_controller, TRAP_PLANESWALKERS_PLAYED, 1);
		}
	}

	if (event == EVENT_END_TRIGGER && trigger_condition == TRIGGER_DISCARD && reason_for_trigger_controller == affected_card_controller){
		increase_trap_condition(trigger_cause_controller, TRAP_DISCARDED_CARDS, 1);
	}

	if(trigger_condition == TRIGGER_LEAVE_PLAY && is_what(trigger_cause_controller, trigger_cause, TYPE_PERMANENT)){
		set_trap_condition(trigger_cause_controller, TRAP_REVOLT, 1);
	}

	if( event == EVENT_CLEANUP ){
		remove_special_flags(2, -1, SF_JUST_CAME_INTO_PLAY);
	}
}

void increase_trap_condition(int player, int trap, int amount)
{
  increase_trap_condition_impl(player, trap, amount, 1);
}

void set_trap_condition(int player, int trap, int value)
{
  increase_trap_condition_impl(player, trap, value, 0);
}


static void beginning_of_combat_effects(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_PHASE_CHANGED && current_phase == PHASE_DECLARE_ATTACKERS && instance->targets[1].player != 1 && in_play(player, card)){
		instance->targets[1].player = 1;
		if( current_turn == player && ferocious(player, card) ){
			const int *grave = get_grave(player);
			int count = count_graveyard(player)-1;
			while( count > -1 ){
					if( cards_data[grave[count]].id == CARD_ID_FLAMEWAKE_PHOENIX && has_mana(player, COLOR_RED, 1) ){
						if( do_dialog(player, player, card, -1, -1, " Return Flamewake Phoenix to play\n Pass", 0) == 0 ){
							charge_mana(player, COLOR_RED, 1);
							if( spell_fizzled != 1 ){
								reanimate_permanent(player, card, player, count, REANIMATE_DEFAULT);
							}
						}
					}
					count--;
			}
		}
	}

	if(event == EVENT_PHASE_CHANGED && current_phase != PHASE_DECLARE_ATTACKERS){
		instance->targets[1].player = 0;
	}
}


int card_rules_engine(int player, int card, event_t event ){
	card_instance_t *instance = get_card_instance(player,card);

	if( event == EVENT_CLEANUP ){
		int i;
		for(i=0; i<2; i++){
			remove_special_flags2(i, -1, SF2_HAS_DAMAGED_PLAYER0);
			remove_special_flags2(i, -1, SF2_HAS_DAMAGED_PLAYER1);
		}
		// clear_temporary_traps(instance);
		set_trap_condition(current_turn, TRAP_TURN_IS_EXTRA, 0);
		int p, c;
		int found = 0;
		for (p = 0; p <= 1; ++p)
			for (c = 0; c < active_cards_count[p]; ++c)
			if (in_play(p, c)){
				card_instance_t* inst = get_card_instance(p, c);
				if (inst->internal_card_id == LEGACY_EFFECT_CUSTOM && (/*inst->info_slot_fn == timewalk_legacy ||*/ inst->token_status & STATUS_TIMEWALK) && inst->targets[0].player == current_turn)
					found = 1;
			}
		if( time_walk_flag == current_turn || found ){
			set_trap_condition(current_turn, TRAP_TURN_IS_EXTRA, 1);
		}
	}

	// (I'd think this should be during EVENT_CLEANUP, but it's harmless to preserve the original behavior and delay until EVENT_CAN_SKIP_TURN of next turn)
	//^Not true, since events checked at eot will be cleared too early. (eg. slightlymagic.net/forum/viewtopic.php?f=86&t=30010) However, TRAP_TURN_IS_EXTRA must be cleared then, so has been set to clear there
	if (event == EVENT_CAN_SKIP_TURN){
		clear_temporary_traps(instance);
	}

	debug_settings(player, card, event);
	if ((instance->info_slot & REF_LEYLINES) || force_init_upkeep){
		initial_upkeep_triggers(player, card, event);            // 1
		keep_turn_count(player, card, event);                    // same as above
	}
	if( instance->info_slot & REF_TRAP_CONDITIONS ){
		check_trap_conditions(player, card, event);                   // 2
	}
	if( instance->info_slot & REF_STORM_COUNT ){
		keep_storm_count(player, card, event);                   // 4
	}
	if( instance->info_slot & REF_GAUNTLET ){
		gauntlet_settings(player, card, event);                  // 8
		//apply_challenge_10_to_1(player, card, event);
	}
	if( instance->info_slot & REF_DREDGE ){
		resolve_dredge_triggers(player, card, event);            // 16
	}
	if( instance->info_slot & REF_UPKEEP_ABILITY_IN_GRAVE ){
		resolve_graveyard_upkeep_triggers(player, card, event);  // 32
	}
	if( instance->info_slot & REF_CONT_AND_TRIG_ABILITY_IN_GRAVE ){
		static_graveyard_abilities(player, card, event);         // 64
	}
	if( instance->info_slot & REF_BRIDGE_FROM_BELOW ){
		bridge_from_below(player, card, event);                  // 128
	}
	if( instance->info_slot & REF_GAIN_LIFE_TRIGGER){
			event_flags |= EA_LICH;                              //256
	}
	if( instance->info_slot & REF_KROVIKAN_HORROR ){
		krovikan_horror(player, card, event);                    // 512
	}

	#if 0
	if( instance->info_slot & REF_DISCARD_TRIGGER_MADNESS ){
		discard_triggers(player, card, event);                   // 1024
	}
	#endif

	// (1<<13) --> Deabox
	if( instance->info_slot & REF_VENGEFUL_PHARAOH ){
		vengeful_pharaoh_effect(player, card, event);                 // 16384
	}
	if( instance->info_slot & REF_MIRACLES ){
		miracle(player, card, event);
	}
	// (1<<16) --> Forecast
	// (1<<17) --> Scavenge
	// (1<<18) --> Onslaught's auras auto-returning from grave
	if( instance->info_slot & REF_CONSPIRE ){
		conspire(player, card, event);
	}
	// (1<<20) --> Recover
	if( instance->info_slot & REF_EOT_ABILITY_IN_GRAVE ){
		resolve_graveyard_eot_triggers(player, card, event);
	}
	if( instance->info_slot & REF_BEGINNING_OF_COMBAT_EFFECTS ){
		beginning_of_combat_effects(player, card, event);
	}
	if( instance->info_slot & REF_ACTIVATED_ABILITIES_HAND_GRAVE ){
		return zone_actions(player, card, event, -1, -1);           // 4096
	}

	return 0;
}

/* October 2022 storm backing-state layout checks. */
STATIC_ASSERT(sizeof(rules_engine_card) == 8, storm_native_card_slots);
STATIC_ASSERT(sizeof(rules_engine_globals_t) == 152, storm_native_globals_bytes);
STATIC_ASSERT(offsetof(rules_engine_globals_t, targets) == 0, storm_native_offset_targets);
STATIC_ASSERT(offsetof(rules_engine_globals_t, shorts_per_turn) == 40, storm_native_offset_shorts_per_turn);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned1) == 48, storm_native_offset_unassigned1);
STATIC_ASSERT(offsetof(rules_engine_globals_t, shorts_persistent) == 68, storm_native_offset_shorts_persistent);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned2) == 70, storm_native_offset_unassigned2);
STATIC_ASSERT(offsetof(rules_engine_globals_t, bytes_per_turn) == 86, storm_native_offset_bytes_per_turn);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned3) == 102, storm_native_offset_unassigned3);
STATIC_ASSERT(offsetof(rules_engine_globals_t, bytes_persistent) == 112, storm_native_offset_bytes_persistent);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned4) == 114, storm_native_offset_unassigned4);
STATIC_ASSERT(offsetof(rules_engine_globals_t, nybbles_per_turn) == 120, storm_native_offset_nybbles_per_turn);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned5) == 128, storm_native_offset_unassigned5);
STATIC_ASSERT(offsetof(rules_engine_globals_t, bits_per_turn) == 133, storm_native_offset_bits_per_turn);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned6) == 137, storm_native_offset_unassigned6);
STATIC_ASSERT(offsetof(rules_engine_globals_t, bits_persistent) == 140, storm_native_offset_bits_persistent);
STATIC_ASSERT(offsetof(rules_engine_globals_t, unassigned7) == 141, storm_native_offset_unassigned7);
STATIC_ASSERT(offsetof(rules_engine_globals_t, counters) == 144, storm_native_offset_counters);
STATIC_ASSERT(COUNTER_BLOOD == 19, storm_native_COUNTER_BLOOD);
STATIC_ASSERT(COUNTER_DEVOTION == 32, storm_native_COUNTER_DEVOTION);
STATIC_ASSERT(COUNTER_VORTEX == 38, storm_native_COUNTER_VORTEX);
STATIC_ASSERT(COUNTER_CHARGE == 123, storm_native_COUNTER_CHARGE);
STATIC_ASSERT(sizeof(storm_mode_t) == 4, storm_native_mode_bytes);
STATIC_ASSERT(STORM_CREATURE == 64, storm_canonical_creature_mode);

int limit_allowed_in_deck(int csvid)
{
  /* This only needs to deal with basic lands and with explicit limits on the card, i.e. not restrictions/bans.
   *
   * A couple places assume that no card will have rules text saying it has a limit of exactly four.
   *
   * check_deck_legality() assumes no card will have rules text saying it has a limit of less than four, either -
   * it doesn't even call this unless there's more than four copies. */

  static int unlimited_list[] =
	{
	  // basic lands
	  CARD_ID_FOREST, CARD_ID_ISLAND, CARD_ID_MOUNTAIN, CARD_ID_PLAINS, CARD_ID_SWAMP,
	  CARD_ID_SNOW_COVERED_FOREST, CARD_ID_SNOW_COVERED_ISLAND, CARD_ID_SNOW_COVERED_MOUNTAIN, CARD_ID_SNOW_COVERED_PLAINS, CARD_ID_SNOW_COVERED_SWAMP,
	  CARD_ID_BARRYS_LAND,
	  CARD_ID_WASTES,
	  // other unlimited
	  CARD_ID_DRAGONS_APPROACH,
	  CARD_ID_PERSISTENT_PETITIONERS,
	  CARD_ID_RAT_COLONY,
	  CARD_ID_RELENTLESS_RATS,
	  CARD_ID_SHADOWBORN_APOSTLE
	};

  unsigned int i;
  for (i = 0; i < sizeof(unlimited_list) / sizeof(int); ++i)
	if (unlimited_list[i] == csvid)
	  return 5000;

  if (csvid == CARD_ID_SEVEN_DWARVES)
	return 7;

  return 4;
}


int random_rogue(void)
{
  extern int shandalar_select_random_rogue(int difficulty);
  read_and_adjust_settings();
  return shandalar_select_random_rogue(opponent_skill);
}


void increment_storm_count(int player, int mode){
	// increment the storm count and stormcreature count if it's the case
	int rec = get_rules_engine_card(player);
	if( rec == -1 ){
		return;
	}
	++hack_silent_counters;
	add_counter(player, rec, player, rec, COUNTER_VORTEX);
	increase_trap_condition(player, TRAP_SPELL_COUNT, 1);
	if( mode & STORM_CREATURE ){
		add_counter(player, rec, player, rec, COUNTER_BLOOD);
	}
	if( mode & STORM_ENCHANTMENT ){
		add_counter(player, rec, player, rec, COUNTER_DEVOTION);
	}
	if( mode & STORM_INSTANT_SORCERY ){
		add_counter(player, rec, player, rec, COUNTER_CHARGE);
	}
	--hack_silent_counters;

	if (mode & COLOR_TEST_BLACK){
		increase_trap_condition(player, TRAP_STORM_BLACK, 1);
	}
	if (mode & COLOR_TEST_BLUE){
		increase_trap_condition(player, TRAP_STORM_BLUE, 1);
	}
	if (mode & COLOR_TEST_GREEN){
		increase_trap_condition(player, TRAP_STORM_GREEN, 1);
	}
	if (mode & COLOR_TEST_RED){
		increase_trap_condition(player, TRAP_STORM_RED, 1);
	}
	if (mode & COLOR_TEST_WHITE){
		increase_trap_condition(player, TRAP_STORM_WHITE, 1);
	}
}


int get_specific_storm_count(int player){

	int rec = get_rules_engine_card(player);
	if( rec == -1 ){
		return 0;
	}
	return count_counters(player, rec, COUNTER_VORTEX);
}


int get_storm_count(void){
	int total = get_specific_storm_count(AI)+get_specific_storm_count(HUMAN);
	return total;
}


int get_stormcreature_count(int k){
	int rec = get_rules_engine_card(k);
	if( rec == -1 ){
		return 0;
	}
	return count_counters(k, rec, COUNTER_BLOOD);
}


int get_storminstantsorcery_count(int k){
	int rec = get_rules_engine_card(k);
	if( rec == -1 ){
		return 0;
	}
	return count_counters(k, rec, COUNTER_CHARGE);
}




int get_stormenchantment_count(int k){
	int rec = get_rules_engine_card(k);
	if( rec == -1 ){
		return 0;
	}
	return count_counters(k, rec, COUNTER_DEVOTION);
}


int get_stormcolor_count(int player, color_t clr)
{
  if (clr >= COLOR_BLACK && clr <= COLOR_WHITE)
	return get_trap_condition(player, (TRAP_STORM_BLACK - COLOR_BLACK) + clr);
  else
	return 0;
}


#define DUEL_RULE_STATE(X) X(vanguard_avatar) X(vcount) X(companion) X(ccount) X(settings) X(actual_event) X(challenge) X(rules_engine_card) X(deadbox_card) X(starting_life_total) X(force_init_upkeep) X(hack_allow_sorcery_if_rules_engine_is_only_effect) X(other_game_mode)

/* SDL host helper retained during the 2022 migration. */
void duel_rules_snapshot_capture(void *destination) {
  unsigned char *p=destination;
#define FIELD(v) memcpy(p,&v,sizeof(v)); p+=sizeof(v);
  DUEL_RULE_STATE(FIELD)
#undef FIELD
}

/* SDL host helper retained during the 2022 migration. */
void duel_rules_initialize_headless(void) {
  memset(settings,0,sizeof(settings));
  settings[SETTING_SETTING_FILE_READ]=1;
  settings[SETTING_RULES_ENGINE]=1;
  settings[SETTING_AI_USES_RULES_ENGINE]=1;
  settings[SETTING_HAND_SIZE]=7;
  settings[SETTING_MIN_PICS_TO_RANDOMIZE]=15;
}

/* SDL host helper retained during the 2022 migration. */
void duel_rules_snapshot_restore(const void *source) {
  const unsigned char *p=source;
  /* SETTING_ABILITY_ICON_FILE holds a string pointer. One from a save game
   * belongs to the process that wrote it: keep this process's own. */
  intptr_t ability_icon_file;
  read_settings();
  ability_icon_file = settings[SETTING_ABILITY_ICON_FILE];
#define FIELD(v) memcpy(&v,p,sizeof(v)); p+=sizeof(v);
  DUEL_RULE_STATE(FIELD)
#undef FIELD
  settings[SETTING_ABILITY_ICON_FILE] = ability_icon_file;
}

/* SDL host helper retained during the 2022 migration. */
size_t duel_rules_snapshot_size(void) {
  size_t n=0;
#define FIELD(v) n+=sizeof(v);
  DUEL_RULE_STATE(FIELD)
#undef FIELD
  return n;
}
