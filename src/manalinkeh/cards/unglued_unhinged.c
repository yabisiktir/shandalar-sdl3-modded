#include "manalink.h"

/*********
 * utils *
 *********/

/* Translates a cp1252 character to the corresponding lowercase character without an accent.  Nonletters stay
 * nonletters, and letters (mostly) stay letters.  Ligatures retain case, but are encoded: capital ash (AE) becomes
 * 198; lowercase ash (ae) becomes 230; and there's others for oe, thorn, and eszet.  This is concerned with card
 * names, so it misses some potential translations like 153=>TM. */
const unsigned char lc_unaccent_map[256] =
  {
	0,   1,   2,   3,   4,   5,   6,   7,   8,   9,   10,  11,  12,  13,  14,  15,
	16,  17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,
	' ', '!', '"', '#', '$', '%', '&', '\'','(', ')', '*', '+', ',', '-', '.', '/',
	'0', '1', '2', '3', '4', '5', '6', '7', '8', '9', ':', ';', '<', '=', '>', '?',
	'@', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
	'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', '[', '\\',']', '^', '_',
	'`', 'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',
	'p', 'q', 'r', 's', 't', 'u', 'v', 'w', 'x', 'y', 'z', '{', '|', '}', '~', 127,
	128, 129, ',', 'f', 132, 133, 134, 135, '^', '%', 's', '<', 140, 141, 'z', 143,
	144, '\'','\'','"', '"', 149, '-', '-', '~', 153, 's', '>', 156, 157, 'z', 'y',
	'_', '!', '$', '$', '$', '$', '|', '%', '"', '@', '^', '<', '~', '-', '@', '~',
	'^', '+', '2', '3', '\'','u', '&', '.', ',', '1', '^', '>', '1', '2', '3', '?',
	'a', 'a', 'a', 'a', 'a', 'a', 198, 'c', 'e', 'e', 'e', 'e', 'i', 'i', 'i', 'i',
	'd', 'n', 'o', 'o', 'o', 'o', 'o', '*', 'o', 'u', 'u', 'u', 'u', 'y', 222, 223,
	'a', 'a', 'a', 'a', 'a', 'a', 230, 'c', 'e', 'e', 'e', 'e', 'i', 'i', 'i', 'i',
	'd', 'n', 'o', 'o', 'o', 'o', 'o', '/', 'o', 'u', 'u', 'u', 'u', 'y', 254, 'y'
  };

#define LAPOS		"\221"
#define RAPOS		"\222"
#define LQUOTE		"\223"
#define RQUOTE		"\224"
#define ENDASH		"\226"
#define EMDASH		"\227"

void
get_rules_text(char* out_buf, int player, int card, int remove_reminder_text)
{
  /* Face-down creatures shouldn't have any text at all.  The fronts of DFC and meld cards and tops of flip cards have
   * their backs/bottoms spliced into the rules text.  And some tokens override their rules text.  This all needs to
   * be removed. */

  int csvid = get_id(player, card);

  // Face-down creature
  if (csvid == CARD_ID_FACE_DOWN_CREATURE)
    {
	  out_buf[0] = 0;
      return;
    }

  const char* orig_rules = cards_ptr[csvid]->rules_text;
  char rules[strlen(orig_rules) + 1];
  strcpy(rules, orig_rules);
  char* pos;

  // It's appalling that there's no canonical way in Manalink to find out if a card is part of a dfc or similar card.

  // OK, if it's a flip card, the rules tetx will contain "\n--FLIP--\n".
  if ((pos = strstr(rules, "\n--FLIP--\n")))
	*pos = 0;

  // If it's a dfc, it'll contain "\n(" followed by the following card's name and then either " - " or ")".
  char dfcbackpat1[300], dfcbackpat2[300];
  strcpy(dfcbackpat1, "\n(");
  strcat(dfcbackpat1, cards_ptr[csvid + 1]->name);
  strcpy(dfcbackpat2, dfcbackpat1);
  strcat(dfcbackpat1, " - ");
  strcat(dfcbackpat2, ")");

  if ((pos = strstr(rules, dfcbackpat1)))
	*pos = 0;
  if ((pos = strstr(rules, dfcbackpat2)))
	*pos = 0;

  // Copy to out_buf.

  /* None of the cards that care about rules text are materially affected by any combination of sleighted or hacked
   * text, but we *do* have to remove the markers - |S |H |H1 |H2 - and markers for mana and similar glyphs.  The
   * latter are:
   *
   * Normal mana: |B |U |G |R |W
   * Hybrid mana: |UB and any other combination of two different colors (including reverses like |BU but not e.g. |UU)
   * One-digit generic mana: |0 through |9
   * Two-digit generic mana through 20: |10 through |20
   * Monocolor hybrid mana: |2B |2U |2G |2R |2W
   * Phyrexian mana: |PB |PU |PG |PR |PW
   * |X (x mana) |I (snow mana) |A (chaos) |C (colorless mana) |T (tap) |Q (untap) |E (energy) |L (planeswalker)
   *
   * || is a special case; it gets changed to a single |.
   *
   * |/ is a special case; it gets changed to a glyph of "or".  Translate it to "or" for completeness' sake, even
   * though it only appears in mana text, not rules text.
   *
   * | followed by anything else is unchanged. */

  /* If we're removing reminder text and see a '(', stop copying until the next ')'.
   *
   * There's no need to worry about nested parentheses:
   * 1. The only cards that do that nest parens are Punctuate, Rocket-Powered Turbo Slug, and Just Desserts.
   * 2. The only cards that need to remove reminder text are Kindly Cognician and capital offense.
   * 2a. Kindly Cognician is * looking for "artifact' or "contraption" which none of these cards mention either way.
   * 2b. capital offense can only look at creatures.
   * 2b1.Punctuate and Just Desserts can never become creatures.
   * 2b2. Rocket-Powered Turbo Slug *is* a creature, but there are no capital letters between its close parens
   *      (they're in fact adjacent), so leaving the second one in place won't affect capital offense. */
  const char* rulesp = rules;
  while (1)
	switch (*(out_buf++) = *(rulesp++))
	  {
		case '\0':
		  return;

		case '(':
		  if (remove_reminder_text)
			{
			  *--out_buf = '\0';	// overwrite the ( we just copied

			  rulesp = strchr(rulesp, ')');
			  if (!rulesp)	// no matching )
				return;

			  ++rulesp;	// skip the ) we just found
			}
		  break;

		case '|':
		  switch (*rulesp)
			{
			  // markers that can only be a single character long
			  case 'S': case 'X': case 'I': case 'A': case 'C': case 'T': case 'Q': case 'E': case 'L':
			  case '0': case '3': case '4': case '5': case '6': case '7': case '8': case '9':
				*--out_buf = '\0';
				++rulesp;
				break;

				// |H |H1 |H2
			  case 'H':
				*--out_buf = '\0';
				++rulesp;
				if (*rulesp == '1' || *rulesp == '2')
				  ++rulesp;
				break;

				// |1 |10 |11 |12 |13 |14 |15 |16 |17 |18 |19
			  case '1':
				*--out_buf = '\0';
				++rulesp;
				if (*rulesp >= '0' && *rulesp <= '9')
				  ++rulesp;
				break;

				// |2 |20 |2B |2U |2G |2R |2W
			  case '2':
				*--out_buf = '\0';
				++rulesp;
				if (strchr("0BUGRW", *rulesp))
				  ++rulesp;
				break;

				// |PB |PU |PG |PR |PW
			  case 'P':
				if (strchr("BUGRW", rulesp[1]))
				  {
					*--out_buf = '\0';
					rulesp += 2;
				  }
				break;

			  case 'B': case 'U': case 'G': case 'R': case 'W':
				*--out_buf = '\0';
				rulesp += (rulesp[1] != rulesp[0] && strchr("BUGRW", rulesp[1])) ? 2 : 1;
				break;

			  case '/':
				out_buf[-1] = 'o';
				out_buf[0] = 'r';
				++rulesp;
				break;

			  case '|':
				++rulesp;
				break;
			}
		  break;
	  }
}

int has_reminder_text(int player, int card)
{
  card_ptr_t* cp = cards_ptr[get_id(player, card)];
  return cp->rules_text && strchr(cp->rules_text, '(');
}

static int roll_d6_shim(int player, int card) { return roll_d6(player, player, card); }

int test_has_border_val(int iid, intptr_t val, int player, int card)
{
  return get_border_color(cards_data[iid].id) == (border_t)val;
}

/* Makes or updates an effect card attached to {player,card}, keyed to LOWORD({player, card}->targets[5].player).
 * Should be called whenever that value changes. */
void make_txtfx(int player, int card, CardFunction fxfn, card_id_t marker, int val)
{
  card_instance_t* inst = get_card_instance(player, card);

  inst->targets[5].player = (marker << 16) | LOWORD(val);

  target_t fxt = find_repeat_legacy_effect_alt(player, card, fxfn, player, card, -1, ANYBODY);
  if (fxt.player >= 0)
	get_card_instance(fxt.player, fxt.card)->targets[18].card++;
  else
	{
	  int leg = create_targetted_legacy_effect(player, card, fxfn, player, card);
	  if (leg >= 0)
		get_card_instance(player, leg)->eot_toughness = EVENT_SET_LEGACY_EFFECT_NAME;
	}
}

const int txtfx_not_found = 0x7FFFFFFF;
/* Should be called by a txtfx's implementation function.  Returns txtfx_not_found if event isn't
 * EVENT_SET_LEGACY_EFFECT_NAME or if the object it's attached to's targets[5].player has been mangled, otherwise its
 * value.  Caller should respond to other values by writing desired title text to set_legacy_effect_name_addr. */
int txtfx(int player, int card, event_t event, card_id_t marker)
{
  if (event == EVENT_SET_LEGACY_EFFECT_NAME)
	{
	  card_instance_t* inst = get_displayed_card_instance(player, card);
	  card_instance_t* att = get_displayed_card_instance(inst->damage_target_player, inst->damage_target_card);
	  if (HIWORD(att->targets[5].player) == marker)
		return LOWORD(att->targets[5].player);
	}
  return txtfx_not_found;
}

static int
words_in_name_by_csvid(int csvid)
{
  /* Number of words in a permanent is, to a close degree, one plus the number of spaces in its name that aren't
   * followed by a slash.  Special-case the two artificially-shortened unset cards with ridiculously-long names (even
   * though one isn't a permanent), "Rumors of My Death . . ." (which gets confused by the MTG practice of putting
   * spaces within ellipses), and ______ (which should be 0).
   *
   * Planes, Vanguards, and Conspiracies will be badly off because of their asterisks and other Manalink artifacts in
   * their names, but they're not permanents, which is the only thing cards calling function this care about. */

  if (csvid < 0)
    return 0;

  switch (csvid)
    {
      case CARD_ID:											return 0;
      case CARD_ID_OUR_MARKET_RESEARCH_SHOWS_THAT_PLAYERS:	return 25;
      case CARD_ID_RUMORS_OF_MY_DEATH:						return 4;
      case CARD_ID_THE_ULTIMATE_NIGHTMARE_OF_WOTC:			return 10;
      default:												break;
    }

  int words = 1;
  const char* str;
  for (str = get_card_name_by_id(csvid); str && *str; ++str)
    if (str[0] == ' ' && str[1] != '/')
      ++words;

  return words;
}

int
words_in_name(int player, int card)
{
  return words_in_name_by_csvid(get_card_name(player, card));
}

/***********
 * Unglued *
 ***********/

/* Charm School	|2|W
 * Enchantment
 * As ~ enters the battlefield, choose a color and balance ~ on your head.
 * Prevent all damage that would be dealt to you by sources of the chosen color.
 * When ~ falls off your head, sacrifice ~. */

int card_the_cheese_stands_alone(int player, int card, event_t event)
{
  /* The Cheese Stands Alone	|4|W|W
   * Enchantment
   * When you control no permanents other than ~ and have no cards in hand, you win the game. */

  if (event == EVENT_STATIC_EFFECTS && in_play(player, card) && !is_humiliated(player, card, AL_TRIG)
	  && hand_count[player] <= 0)
	{
	  int c;
	  for (c = 0; c < active_cards_count[player]; ++c)
		if (c != card && in_play(player, c) && is_what(player, c, TYPE_PERMANENT))
		  return 0;
	  lose_the_game(1-player);
	}

  return global_enchantment(player, card, event);
}

/* Double Dip	|4|W
 * Instant
 * Choose another player. You gain 5 life. At the beginning of the first upkeep in your next game with that player, you gain 5 life. */

/* Get a Life	|W
 * Instant
 * Target player and each of that player's teammates exchange life totals. */

/* I'm Rubber, You're Glue	|W|W
 * Enchantment
 * When you speak in non-rhyming sentences, sacrifice ~.
 * Say "I'm rubber, you're glue. Everything bounces off me and sticks to you": Change the target of target spell or ability that targets only you. */

/* Knight of the Hokey Pokey	|W|W
 * Creature - Knight 2/2
 * First strike
 * |1|W, Do the Hokey Pokey: Prevent all damage a source of your choice would deal to ~ this turn. (To do the Hokey Pokey, put your right foot in. Put your right foot out. Put your right foot in. Shake it all about. Repeat this process for your left foot, right arm, left arm, and whole self.) */

/* Lexivore	|3|W
 * Creature - Beast 2/3
 * Whenever ~ deals damage to a player, destroy target permanent other than ~ with the most lines of text in its text box. (If two or more cards are tied, target any one of them.) */

/* Look at Me, I'm the DCI	|5|W|W
 * Sorcery
 * Ban a card other than a basic land card for the rest of the match. (All cards with that name in any zone or sideboard are removed from the match.) */

/* Mesa Chicken	|W|W
 * Creature - Chicken 2/2
 * Stand up, Flap your arms, Cluck like a chicken: ~ gains flying until end of turn. */

/* Miss Demeanor	|3|W
 * Creature - Lady of Proper Etiquette 3/1
 * Flying, first strike
 * At the beginning of each other player's upkeep, you may compliment that player on their game play. If you don't, sacrifice ~. */

int card_once_more_with_feeling(int player, int card, event_t event)
{
  /* Once More with Feeling	|W|W|W|W
   * Sorcery
   * Exile all permanents and all cards from all graveyards. Each player shuffles their hand into their library, then draws seven cards. Each player's life total becomes 10. Exile ~.
   * DCI ruling - A deck can have only one card named ~. */

  if (event == EVENT_CAST_SPELL && affect_me(player, card))
	ai_modifier += 24 * (2 - hand_count[AI]);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  test_definition_t test;
	  default_test_definition(&test, TYPE_PERMANENT);
	  new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_EXILE);

	  APNAP(p, rfg_whole_graveyard(p));

	  // separately, as per resolve_timetwister()
	  APNAP(p, reshuffle_hand_into_deck(p, 1));
	  APNAP(p, shuffle(p));

	  APNAP(p, draw_cards(p, 7));

	  APNAP(p, set_life_total(p, 10));

	  kill_card(player, card, KILL_EXILE);
	}

  return basic_spell(player, card, event);
}

/* Prismatic Wardrobe	|W
 * Sorcery
 * Destroy target nonartifact, nonland permanent that doesn't share a color with clothing worn by its controller. */

/* Sex Appeal	|W
 * Instant
 * Prevent the next 3 damage that would be dealt this turn to any number of targets, divided as you choose. If there are more people in the room of a different gender than you are as you cast this spell, prevent the next 6 damage this way instead. */

/* Bureaucracy	|3|U|U
 * Enchantment
 * Pursuant to subsection 3.1(4) of Richard's Rules of Order, at the beginning of the upkeep of each participant in this game of the Magic: The Gathering(R) trading card game (hereafter known as "PLAYER"), that PLAYER performs all actions in the sequence of previously added actions (hereafter known as "ACTION QUEUE"), in the order those actions were added, then adds another action to the end of the ACTION QUEUE. All actions must be simple physical or verbal actions that a player can perform while sitting in a chair, without jeopardizing the health and security of said PLAYER.
 * When any PLAYER does not perform all the prescribed actions in the correct order, sacrifice ~ and said PLAYER discards their complement of cards in hand (hereafter known as "HAND"). */

/* Censorship	|U
 * Enchantment
 * As ~ enters the battlefield, choose a word.
 * Whenever a player says the chosen word, ~ deals 2 damage to that player. */

/* Checks and Balances	|2|U
 * Enchantment
 * Cast this spell only if there are three or more players in the game.
 * Whenever a player casts a spell, each of that player's opponents may discard a card. If they do, counter that spell. */

/* Chicken a la King	|1|U|U
 * Creature - Chicken 2/2
 * Whenever a 6 is rolled on a six-sided die, put a +1/+1 counter on each Chicken. (You may roll dice only when instructed to.)
 * Tap an untapped Chicken you control: Roll a six-sided die. */

/* Clambassadors	|3|U
 * Creature - Clamfolk 4/4
 * Whenever ~ deals damage to a player, choose an artifact, creature, or land you control. That player gains control of that permanent. */

/* Clam-I-Am	|2|U
 * Creature - Clamfolk 2/2
 * If you roll a 3 on a six-sided die, you may reroll that die. */

/* Clam Session	|1|U|U
 * Creature - Clamfolk 2/5
 * As ~ enters the battlefield, choose a word.
 * At the beginning of your upkeep, you may sing at least six words of a song, at least one of which is the chosen word. If you don't, sacrifice ~. You can't repeat a song. */

/* Common Courtesy	|2|U|U
 * Enchantment
 * Whenever a player casts a spell without asking your permission while casting it, counter that spell.
 * When a player asks you permission to cast a spell and you refuse, counter that spell and sacrifice ~. */

/* Denied!	|U
 * Instant
 * Choose a card name, then target spell's controller reveals their hand. If a card with the chosen name is revealed this way, counter that spell. */

/* Double Take	|3|U|U
 * Instant
 * Choose another player. You draw two cards. At the beginning of the first upkeep in your next game with that player, you draw two cards. */

int card_fowl_play(int player, int card, event_t event)
{
  /* Fowl Play	|2|U
   * Enchantment - Aura
   * Enchant creature
   * Enchanted creature loses all abilities and is a Bird creature with base power and toughness 1/1. */

  attached_set_pt(player, card, event, 1, 1);
  attached_is_forced_subtype(player, card, event, SUBTYPE_BIRD);
  disable_attached(player, card, event, AL_ALL);

  int rv = aura(player, card, event, NULL, NULL);
  disabling_aura_ai(player, card, event);
  return rv;
}

/* Free-for-All	|3|U
 * Enchantment
 * When ~ enters the battlefield, exile all creatures face down.
 * At the beginning of each player's upkeep, that player chooses a card exiled with ~ at random and puts it onto the battlefield.
 * When ~ leaves the battlefield, put all cards exiled with it into their owners' graveyards. */

/* Psychic Network	|U
 * Enchantment
 * Each player plays with the top card of their library held against their forehead, revealed to each other player. */

/* Sorry	|U|U
 * Enchantment
 * Before any player casts a spell with the same name as a card in any graveyard, that player may say "sorry." If they don't, any other player may say "sorry" as the spell is being cast. When another player says "sorry" this way, counter the spell.
 * Whenever a player says "sorry" at any other time, ~ deals 2 damage to that player. */

/* B.F.M. (Big Furry Monster)	|B|B|B|B|B|B|B|B|B|B|B|B|B|B|B
 * Creature - The Biggest, Baddest, Nastiest,
 * You must cast both B.F.M. cards to put
 * leaves the battlefield, sacrifice the other.
 * B.F.M. can't be blocked except by three or
 * //
 * Scariest Creature You'll Ever See 99/99
 * B.F.M. onto the battlefield. If one B.F.M. card
 * more creatures. */

/* Deadhead	|3|B
 * Creature - Zombie 3/3
 * |0: Return ~ from your graveyard to the battlefield. Activate this ability only if an opponent isn't touching their hand (of cards). */

/* Double Cross	|3|B|B
 * Sorcery
 * Choose another player. Look at that player's hand and choose a card other than a basic land card from it. They discard that card. At the beginning of the first upkeep in your next game with that player, look at that player's hand and choose a card other than a basic land card from it. They discard that card. */

/* Handcuffs	|3|B|B
 * Enchantment
 * As ~ enters the battlefield, choose a player.
 * When the chosen player's hands aren't touching each other, sacrifice ~ and that player sacrifices three permanents. */

/* Infernal Spawn of Evil	|6|B|B|B
 * Creature - Beast 7/7
 * Flying, first strike
 * |1|B, Reveal ~ from your hand, Say "It's coming!": ~ deals 1 damage to target opponent or planeswalker. Activate this ability only during your upkeep and only once each turn. */

int card_jumbo_imp(int player, int card, event_t event)
{
  /* Jumbo Imp	|2|B
   * Creature - Imp 0/0
   * Flying
   * As ~ enters the battlefield, roll a six-sided die. ~ enters the battlefield with a number of +1/+1 counters on it equal to the result.
   * At the beginning of your upkeep, roll a six-sided die and put a number of +1/+1 counters on ~ equal to the result.
   * At the beginning of your end step, roll a six-sided die and remove a number of +1/+1 counters from ~ equal to the result. */

  enters_the_battlefield_with_counters_fn(player, card, event, COUNTER_P1_P1, &roll_d6_shim);

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	add_1_1_counters(player, card, player, card, roll_d6(player, player, card));

  if (current_turn == player && eot_trigger(player, card, event))
	remove_1_1_counters(player, card, player, card, roll_d6(player, player, card));

  return 0;
}

int card_organ_harvest(int player, int card, event_t event)
{
  /* Organ Harvest	|B
   * Sorcery
   * Your team may sacrifice any number of creatures. For each creature sacrificed this way, you add |B|B. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_CREATURE, "");
	  test.qty = active_cards_count[player];

	  produce_mana(player, COLOR_BLACK, 2 * new_sacrifice(player, card, player, SAC_DONE|SAC_NO_CANCEL, &test));

	  kill_card(player, card, KILL_DESTROY);
	}

  return basic_spell(player, card, event);
}

/* Ow	|B
 * Enchantment
 * Whenever a creature deals damage to a player, that player may say "~" once for each permanent named ~. If the player doesn't, ~ deals 1 damage to them. */

int card_poultrygeist(int player, int card, event_t event)
{
  /* Poultrygeist	|2|B
   * Creature - Bird Spirit 1/1
   * Flying
   * Whenever a creature dies, you may roll a six-sided die. If you roll a 1, sacrifice ~. Otherwise, put a +1/+1 counter on ~. */

  if (event == EVENT_GRAVEYARD_FROM_PLAY)
	count_for_gfp_ability(player, card, event, ANYBODY, TYPE_CREATURE, NULL);

  // You can really only accept or decline all of the optional triggers, not some of them?  Sheesh.
  int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_AI(player));
  if (result)
	for (; result > 0; --result)
	  {
		int rolled_1 = roll_d6(player, player, card) == 1;
		if (in_play(player, card))
		  {
			if (rolled_1)
			  kill_card(player, card, KILL_SACRIFICE);
			else
			  add_1_1_counter(player, card, player, card);
		  }
	  }

  return 0;
}

int card_temp_of_the_damned(int player, int card, event_t event)
{
  /* Temp of the Damned	|2|B
   * Creature - Zombie 3/3
   * As ~ enters the battlefield, roll a six-sided die. ~ enters the battlefield with a number of funk counters on it equal to the result.
   * At the beginning of your upkeep, remove a funk counter from ~. If you can't, sacrifice it. */

  enters_the_battlefield_with_counters_fn(player, card, event, COUNTER_FUNK, &roll_d6_shim);

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	{
	  if (count_counters(player, card, COUNTER_FUNK))
		remove_counter(player, card, player, card, COUNTER_FUNK);
	  else
		kill_card(player, card, KILL_SACRIFICE);
	}

  return 0;
}

/* Volrath's Motion Sensor	|B
 * Enchantment - Aura
 * Enchant player
 * As ~ enters the battlefield, choose one of enchanted player's hands. That player balances ~ on the back of that hand.
 * When ~ falls off the chosen hand, sacrifice ~ and enchanted player loses 3 life. */

/* Burning Cinder Fury of Crimson Chaos Fire	|3|R
 * Enchantment
 * Whenever any player taps a permanent, that player choose one of their opponents. The chosen player gains control of that permanent at the beginning of the next end step.
 * At the beginning of each player's end step, if that player didn't tap any nonland permanents that turn, ~ deals 3 damage to that player. */

int card_chicken_egg(int player, int card, event_t event)
{
  /* Chicken Egg	|1|R
   * Creature - Egg 0/1
   * At the beginning of your upkeep, roll a six-sided die. If you roll a 6, sacrifice ~ and create a 4/4 |Sred Giant Bird creature token. */

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY && roll_d6(player, player, card) == 6)
	{
	  kill_card(player, card, KILL_SACRIFICE);
	  generate_token_by_id(player, card, CARD_ID_GIANT_BIRD);
	}

  return 0;
}

/* Double Deal	|4|R
 * Sorcery
 * Choose another player. ~ deals 3 damage to that player. At the beginning of the first upkeep in your next game with that player, ~ deals 3 damage to the player. */

/* Goblin Bookie	|R
 * Creature - Goblin 1/1
 * |R, |T: Reflip any coin or reroll any die. (Activate this ability only any time it makes sense.) */

/* Goblin Bowling Team	|3|R
 * Creature - Goblin 1/1
 * If ~ would deal damage to a permanent or player, it deals that much damage plus the result of a six-sided die roll to that permanent or player instead. */

int card_goblin_tutor(int player, int card, event_t event){
	/* Goblin Tutor	|R	0x20013fd
	 * Instant
	 * Roll a six-sided die. If you roll a 1, ~ has no effect. Otherwise, search your library for the indicated card, reveal it, put it into your hand, then shuffle your library.
	 * 2 - A card named ~
	 * 3 - An enchantment card
	 * 4 - An artifact card
	 * 5 - A creature card
	 * 6 - An instant or sorcery card */

	if(event == EVENT_RESOLVE_SPELL){
		test_definition_t test;
		int roll = roll_d6(player, player, card);
		if( roll == 2 ){
			new_default_test_definition(&test, TYPE_ANY, "Select a Goblin Tutor card.");
			test.id = CARD_ID_GOBLIN_TUTOR;
		}
		else if( roll == 3 ){
			new_default_test_definition(&test, TYPE_ENCHANTMENT, "Select an enchantment card.");
		}
		else if( roll == 4 ){
			new_default_test_definition(&test, TYPE_ARTIFACT, "Select an artifact card.");
		}
		else if( roll == 5 ){
			new_default_test_definition(&test, TYPE_CREATURE, "Select an creature card.");
		}
		else if( roll == 6 ){
			new_default_test_definition(&test, TYPE_SPELL, "Select an instant or sorcery card.");
		}

		if( roll != 1 ){
			int ai_mode = roll == 2 ? AI_FIRST_FOUND : AI_MAX_VALUE;
			new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 0, ai_mode, &test);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

/* Hurloon Wrangler	|2|R
 * Creature - Minotaur 2/2
 * Denimwalk (This creature can't be blocked as long as defending player is wearing denim.) */

/* Jalum Grifter	|3|R|R
 * Legendary Creature - Devil 3/5
 * |1|R, |T: Shuffle ~ and two lands you control face down. Target opponent chooses one of those cards. Turn the cards face up. If they chose ~, sacrifice it. Otherwise, destroy target permanent. */

int card_krazy_kow(int player, int card, event_t event)
{
  /* Krazy Kow	|3|R
   * Creature - Cow 3/3
   * At the beginning of your upkeep, roll a six-sided die. If you roll a 1, sacrifice ~ and it deals 3 damage to each creature and each player. */

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY && roll_d6(player, player, card) == 1)
	{
	  kill_card(player, card, KILL_SACRIFICE);
	  new_damage_all(player, card, ANYBODY, 3, NDA_ALL_CREATURES | NDA_PLAYER_TOO, NULL);
	}

  return 0;
}

/* Landfill	|4|R
 * Sorcery
 * Choose a land type. Exile all lands you control of that type. Drop those cards, one at a time, onto the playing area from a height of at least one foot. Destroy each permanent completely covered by those cards. Then return the cards you dropped to the battlefield tapped. */

/* Ricochet	|R
 * Enchantment
 * Whenever a player casts a spell that targets a single player, each player rolls a six-sided die. Change the target of that spell to the player with the lowest result. Reroll to break ties, if necessary. */

static int fx_spark_fiend(int player, int card, event_t event)
{
  int val = txtfx(player, card, event, CARD_ID_SPARK_FIEND);
  if (val != txtfx_not_found)
	{
	  if (val == CARD_ID_NEVERMORE)
		strcpy(set_legacy_effect_name_addr, "Don't roll");
	  else
		sprintf(set_legacy_effect_name_addr, "%d", val);
	}
  return 0;
}
int card_spark_fiend(int player, int card, event_t event)
{
  /* Spark Fiend	|4|R
   * Creature - Beast 5/6
   * When ~ enters the battlefield, roll two six-sided dice. If you rolled 2, 3, or 12, sacrifice ~. If you rolled 7 or 11, don't roll dice for ~ during any of your following upkeeps. If you rolled any other total, note that total.
   * At the beginning of your upkeep, roll two six-sided dice. If you rolled 7, sacrifice ~. If you roll the noted total, don't roll dice for ~ during any of your following upkeeps. Otherwise, do nothing. */

  /* I'm liberalizing this a little so that both "don't roll dice for ~ during any of your following upkeeps" is no
   * longer player-specific. */
  etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
  if (event == EVENT_ETB_ABILITY)
	{
	  int rolled = roll_xd6(player, 2, player, card);
	  if (rolled == 2 || rolled == 3 || rolled == 12)
		kill_card(player, card, KILL_SACRIFICE);
	  else
		{
		  if (rolled == 7 || rolled == 11)
			rolled = CARD_ID_NEVERMORE;

		  make_txtfx(player, card, fx_spark_fiend, CARD_ID_SPARK_FIEND, rolled);
		}
	}

  /* Appalling that there's no way to conditionally suppress the trigger.  Well, I suppose this technically could be
   * read that it triggers anyway and just does nothing, like this horrid interface accidentally forces me to do. */
  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int point;
	  if (HIWORD(inst->targets[5].player) != CARD_ID_SPARK_FIEND)	// never set, or was overwritten with garbage
		{
		  roll_xd6(player, 2, player, card);
		  return 0;
		}
	  else
		{
		  point = LOWORD(inst->targets[5].player);
		  if (point == CARD_ID_NEVERMORE)
			return 0;	// don't roll
		}

	  int rolled = roll_xd6(player, 2, player, card);
	  if (rolled == 7)
		kill_card(player, card, KILL_SACRIFICE);
	  else if (rolled == point)
		make_txtfx(player, card, fx_spark_fiend, CARD_ID_SPARK_FIEND, CARD_ID_NEVERMORE);
	}

  return 0;
}

int card_strategy_schmategy(int player, int card, event_t event)
{
  /* Strategy, Schmategy	|1|R
   * Sorcery
   * Roll a six-sided die. ~ has the indicated effect.
   * 1 - Do nothing.
   * 2 - Destroy all artifacts.
   * 3 - Destroy all lands.
   * 4 - ~ deals 3 damage to each creature and each player.
   * 5 - Each player discards their hand and draws seven cards.
   * 6 - Repeat this process two more times. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  test_definition_t test;
	  int times = 1;
	  while (--times > 0)
		switch (roll_d6(player, player, card))
		  {
			case 1:
			  break;

			case 2:
			  default_test_definition(&test, TYPE_ARTIFACT);
			  new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_DESTROY);
			  break;

			case 3:
			  default_test_definition(&test, TYPE_LAND);
			  new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_DESTROY);
			  break;

			case 4:
			  new_damage_all(player, card, ANYBODY, 3, NDA_ALL_CREATURES | NDA_PLAYER_TOO, NULL);
			  break;

			case 5:
			  APNAP(p,
					discard_all(p);
					draw_cards(p, 7));
			  break;

			case 6:
			  times += 2;
		  }
	}

  return basic_spell(player, card, event);
}

/* The Ultimate Nightmare of WOTC	|X|R|R
 * Sorcery
 * The Ultimate Nightmare of Wizards of the Coast(R) Customer Service deals X damage to each of Y target creatures and Z target players or planeswalkers. */

/* Cardboard Carapace	|5|G
 * Enchantment - Aura
 * Enchant creature
 * For each other card named ~ you have with you outside the game, enchanted creature gets +1/+1. */

/* Double Play	|3|G|G
 * Sorcery
 * Choose another player. Search your library for a basic land card, put it onto the battlefield, then shuffle your library. At the beginning of the first upkeep in your next game with that player, search your library for a basic land card, put it onto the battlefield, then shuffle your library. */

int card_elvish_impersonators(int player, int card, event_t event)
{
  /* Elvish Impersonators	|3|G
   * Creature - Elves 100/100
   * As ~ enters the battlefield, roll a six-sided die twice. Its base power becomes the first result and its base toughness becomes the second result. */

  /* 2/29/2020: The two die rolls are separate and sequential. If you want to reroll the first die, you must do so
   * before you roll the second die. */

  if (event == EVENT_RESOLVE_SPELL)
	{
      int pow = roll_d6(player, player, card);
      int tgh = roll_d6(player, player, card);
	  card_instance_t* inst = get_card_instance(player, card);
	  inst->targets[5].player = (CARD_ID_ELVISH_IMPERSONATORS << 16) | (int16_t)(pow);
	  inst->targets[5].card = (CARD_ID_ELVISH_IMPERSONATORS << 16) | (int16_t)(tgh);
    }

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(player, card))
    {
	  if (card == -1)	// card off the bf
		return 0;

	  card_instance_t* inst = get_card_instance(player, card);
	  int val = event == EVENT_POWER ? inst->targets[5].player : inst->targets[5].card;
	  set_characteristic_pt(HIWORD(val) == CARD_ID_ELVISH_IMPERSONATORS ? LOWORD(val) : 0);
    }

  return 0;
}

int card_flock_of_rabid_sheep(int player, int card, event_t event)
{
  /* Flock of Rabid Sheep	|X|G|G
   * Sorcery
   * Flip X coins. For each flip you win, create a 2/2 |Sgreen Sheep creature token named Rabid Sheep. */

  /* If and when someone complains that it's not named "Rabid Sheep", then we make a Rabid Sheep token just for them.
   * Until then, I can't bring myself to care. */
  if (event == EVENT_RESOLVE_SPELL)
	{
	  int wins = 0, x = get_card_instance(player, card)->info_slot;
	  for (; x > 0; --x)
		if (flip_a_coin(player, card))
		  ++wins;

	  if (wins)
		{
		  token_generation_t token;
		  default_token_definition(player, card, CARD_ID_SHEEP, &token);
		  token.pow = token.tou = 2;
		  token.qty = wins;

		  generate_token(&token);
		}

	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
}

/* Free-Range Chicken	|3|G
 * Creature - Chicken 3/3
 * |1|G: Roll two six-sided dice. If both results are the same, ~ gets +X/+X until end of turn, where X is that result. If the total of those results is equal to any other total you have rolled this turn for ~, sacrifice it. (For example, if you roll two 3s, ~ gets +3/+3. If you roll a total of 6 for ~ later that turn, sacrifice it.) */

/* Gerrymandering	|2|G
 * Sorcery
 * Exile all lands. Give each player a number of those cards chosen at random equal to the number of those cards the player controlled. Each player returns those cards to the battlefield under their control. */

/* Ghazban Ogress	|G
 * Creature - Ogre 2/2
 * When ~ enters the battlefield, if one player has won more Magic games that day than any other player, that player gains control of ~. */

int card_growth_spurt(int player, int card, event_t event)
{
  /* Growth Spurt	|1|G
   * Instant
   * Roll a six-sided die. Target creature gets +X/+X until end of turn, where X is the result. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_CREATURE);
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);
		  int x = roll_d6t(player, player, card, inst->targets[0].player, inst->targets[0].card);
		  pump_until_eot(player, card, inst->targets[0].player, inst->targets[0].card, x, x);
		}
	  kill_card(player, card, KILL_DESTROY);
	  return 0;	// don't use vanilla_instant_pump's resolution
	}

  return vanilla_instant_pump(player, card, event, ANYBODY, player, 4, 4, 0, 0);
}

/* Gus	|2|G
 * Creature - Gus 2/2
 * ~ enters the battlefield with a +1/+1 counter on it for each Magic game you have lost to one of your opponents since you last won a game against them. */

static const char* target_must_have_counters(int who_chooses, int player, int card,
											 int targeting_player, int targeting_card)
{
  return count_counters(player, card, -1) ? NULL : "must have counters";
}
int card_hungry_hungry_heifer(int player, int card, event_t event)
{
  /* Hungry Hungry Heifer	|2|G
   * Creature - Cow 3/3
   * At the beginning of your upkeep, you may remove a counter from a permanent you control. If you don't, sacrifice ~. */

  upkeep_trigger_ability(player, card, event, player);

  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	{
	  target_definition_t td;
	  base_target_definition(player, card, &td, TYPE_PERMANENT);
	  td.preferred_controller = player;
	  td.allowed_controller = player;
	  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
	  td.extra = target_predicate_extra(target_must_have_counters);

	  card_instance_t* instance = get_card_instance(player, card);
	  instance->number_of_targets = 0;
	  if (can_target(&td) && pick_target(&td, "TARGET_PERMANENT"))
		{
		  instance->number_of_targets = 0;
		  counter_t typ = choose_existing_counter_type(player, player, card, instance->targets[0].player, instance->targets[0].card,
													   CECT_HUMAN_CAN_CANCEL | CECT_REMOVE | CECT_CONSIDER_ALL, -1, -1);
		  if (typ != COUNTER_invalid)
			{
			  remove_counter(player, card, instance->targets[0].player, instance->targets[0].card, typ);
			  return 0;
			}
		}

	  kill_card(player, card, KILL_SACRIFICE);
	}

  return 0;
}

/* Incoming!	|4|G|G|G|G
 * Sorcery
 * Each player searches their library for any number of artifact, creature, enchantment, and/or land cards, puts them onto the battlefield, then shuffles their library. */

/* Mine, Mine, Mine!	|4|G|G
 * Enchantment
 * When Mine, Mine, Mine! enters the battlefield, each player puts their library into their hand.
 * Players have no maximum hand size and don't lose the game for drawing from an empty library.
 * Each player can't cast more than one spell each turn.
 * When Mine, Mine, Mine! leaves the battlefield, each player shuffles their hand and graveyard into their library. */

/* Squirrel Farm	|2|G
 * Enchantment
 * |1|G: Reveal a card in your hand, covering the artist credit. Target opponent guesses the artist. If they guess wrong, create a 1/1 |Sgreen Squirrel creature token. */

int card_team_spirit(int player, int card, event_t event)
{
  /* Team Spirit	|2|G
   * Instant
   * Creatures target player's team controls get +1/+1 until end of turn. */

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, 0);
  td.zone = TARGET_ZONE_PLAYERS;
  td.preferred_controller = player;

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (valid_target(&td))
		pump_subtype_until_eot(player, card, get_card_instance(player, card)->targets[0].player, -1, 1, 1, 0, 0);

	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_timmy_power_gamer(int player, int card, event_t event)
{
  /* Timmy, Power Gamer	|2|G|G
   * Legendary Creature - Human Gamer 1/1
   * |4: You may put a creature card from your hand onto the battlefield. */

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_CREATURE, "Select a creature card.");
	  new_global_tutor(player, player, TUTOR_FROM_HAND, TUTOR_PLAY, 0, AI_MAX_CMC, &test);
	}

  return generic_activated_ability(player, card, event, 0, MANACOST_X(4), 0, NULL, NULL);
}

/* Ashnod's Coupon	|0
 * Artifact
 * |T, Sacrifice ~: Target player gets you target drink. You pay any costs for the drink. */

/* Blacker Lotus	|0
 * Artifact
 * |T: Tear ~ into pieces. Add four mana of any one color. Remove the pieces from the game. */

/* Bronze Calendar	|4
 * Artifact
 * Spells you cast cost |1 less to cast.
 * You must speak in a voice other than your normal voice.
 * When you speak in your normal voice, sacrifice ~. */

/* Chaos Confetti	|4
 * Artifact
 * |4, |T: Tear ~ into pieces. Throw the pieces onto the battlefield from a distance of at least five feet. Destroy each permanent that a piece touches. Remove the pieces from the game. */

/* Clay Pigeon	|3
 * Artifact Creature - Bird 1/1
 * Flying
 * |1, Throw ~ into the air at least two feet above your head while seated: If you catch ~ with one hand, prevent all damage a source of your choice would deal to you this turn and tap ~. Otherwise, sacrifice it. */

/* Giant Fan	|4
 * Artifact
 * |2, |T: Move a counter from one permanent onto another. If the second permanent refers to any kind of counter, the moved counter becomes one of those counters. Otherwise, it becomes a +1/+1 counter. */

int card_jack_in_the_mox(int player, int card, event_t event)
{
  /* Jack-in-the-Mox	|0
   * Artifact
   * |T: Roll a six-sided die. This ability has the indicated effect.
   * 1 - Sacrifice ~ and you lose 5 life.
   * 2 - Add |W.
   * 3 - Add |U.
   * 4 - Add |B.
   * 5 - Add |R.
   * 6 - Add |G. */

  if (event == EVENT_ACTIVATE)
	{
	  get_card_instance(player, card)->state |= STATE_TAPPED;
	  color_t col = COLOR_COLORLESS;
	  switch (roll_d6(player, player, card))
		{
		  case 1:
			lose_life(player, 5);
			kill_card(player, card, KILL_SACRIFICE);
			break;

		  case 2:	col = COLOR_WHITE;	break;
		  case 3:	col = COLOR_BLUE;	break;
		  case 4:	col = COLOR_BLACK;	break;
		  case 5:	col = COLOR_RED;	break;
		  case 6:	col = COLOR_GREEN;	break;
		  default:	break;
		}

	  if (col == COLOR_COLORLESS || !can_produce_mana(player, card))
		tapped_for_mana_color = -2;
	  else
		produce_mana_tapped(player, card, col, 1);

	  return 0;
	}

  return mana_producer(player, card, event);
}

/* Jester's Sombrero	|2
 * Artifact
 * |2, |T, Sacrifice ~: Look at target player's sideboard, choose three cards from it, and remove those cards from the match. */

/* Mirror Mirror	|7
 * Artifact
 * ~ enters the battlefield tapped.
 * |7, |T, Sacrifice ~: Choose target player. At the beginning of the next end step, exchange life totals with that player, exchange control of all permanents you and that player control, and exchange cards in your hands, cards in your libraries, and cards in your graveyards. */

static int
rock_paper_scissors(int player, int card, event_t event, int beaten)
{
  if (event == EVENT_ABILITIES
	  && get_card_name(affected_card_controller, affected_card) == beaten
	  && in_play(player, card)
	  && is_what(affected_card_controller, affected_card, TYPE_CREATURE)
	  && !is_humiliated(player, card, AL_STATIC))
	{
	  cannot_attack(affected_card_controller, affected_card, event);
	  cannot_block(affected_card_controller, affected_card, event);
	}
  return 0;
}

int card_paper_tiger(int player, int card, event_t event)
{
  /* Paper Tiger	|4
   * Artifact Creature - Cat 4/3
   * Creatures named Rock Lobster can't attack or block. */

  return rock_paper_scissors(player, card, event, CARD_ID_ROCK_LOBSTER);
}

int card_rock_lobster(int player, int card, event_t event)
{
  /* Rock Lobster	|4
   * Artifact Creature - Lobster 4/3
   * Creatures named Scissors Lizard can't attack or block. */

  return rock_paper_scissors(player, card, event, CARD_ID_SCISSORS_LIZARD);
}

int card_scissors_lizard(int player, int card, event_t event)
{
  /* Scissors Lizard	|4
   * Artifact Creature - Lizard 4/3
   * Creatures named Paper Tiger can't attack or block. */

  return rock_paper_scissors(player, card, event, CARD_ID_PAPER_TIGER);
}

int card_spatula_of_the_ages(int player, int card, event_t event)
{
  /* Spatula of the Ages	|4
   * Artifact
   * |4, |T, Sacrifice ~: You may put a silver-bordered permanent card from your hand onto the battlefield. */

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_PERMANENT, "Select a silver-bordered permanent card.");
	  test.special_selection_function = &test_has_border_val;
	  test.value_for_special_selection_function = BORDER_SILVER;
	  new_global_tutor(player, player, TUTOR_FROM_HAND, TUTOR_PLAY, 0, AI_MAX_CMC, &test);
	}

  return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_SACRIFICE_ME, MANACOST_X(4),
								   0, NULL, NULL);
}

/* Urza's Contact Lenses	|0
 * Artifact
 * ~ enters the battlefield tapped.
 * ~ doesn't untap during your untap step.
 * As long as ~ is untapped, all players play with their hands revealed.
 * Clap your hands twice: You may tap or untap ~. */

int card_urzas_science_fair_project(int player, int card, event_t event)
{
  /* Urza's Science Fair Project	|6
   * Artifact Creature - Construct 4/4
   * |2: Roll a six-sided die. ~ gets the indicated result.
   * 1 - It gets -2/-2 until end of turn.
   * 2 - Prevent all combat damage it would deal this turn.
   * 3 - It gains vigilance until end of turn.
   * 4 - It gains first strike until end of turn.
   * 5 - It gains flying until end of turn.
   * 6 - It gets +2/+2 until end of turn. */

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  int rolled = roll_d6(player, player, card);

	  card_instance_t* inst = get_card_instance(player, card);
	  target_t par;
	  par.player = inst->parent_controller;
	  par.card = inst->parent_card;
	  if (!in_play(par.player, par.card))
		return 0;

	  switch (rolled)
		{
		  case 1:
			pump_until_eot_merge_previous_alt(player, card, par.player, par.card, -2, -2, 1);
			break;

		  case 2:
			negate_combat_damage_this_turn(player, card, par.player, par.card, 2);
			break;

		  case 3:
			pump_ability_until_eot_no_repeat_alt(player, card, par.player, par.card, 0, SP_KEYWORD_VIGILANCE, 3);
			break;

		  case 4:
			pump_ability_until_eot_no_repeat_alt(player, card, par.player, par.card, KEYWORD_FIRST_STRIKE, 0, 4);
			break;

		  case 5:
			pump_ability_until_eot_no_repeat_alt(player, card, par.player, par.card, KEYWORD_FLYING, 0, 5);
			break;

		  case 6:
			pump_until_eot_merge_previous_alt(player, card, par.player, par.card, 2, 2, 1);
			break;
		}
	}

  return generic_activated_ability(player, card, event, 0, MANACOST_X(2), 0, NULL, NULL);
}

// Plains, Island, Swamp, Mountain, Forest.

/************
 * Unhinged *
 ************/


/* Atinlay Igpay	|5|W
 * Eaturecray - Igpay
 * Oubleday ikestray
 * Enwhay ouyay eakspay ay onnay-igpay-atinlay ordway, acrificesay ~. */

int card_awol(int player, int card, event_t event)
{
  /* AWOL	|2|W
   * Instant
   * Exile target attacking creature. Then remove it from the game. Then put it into the absolutely-removed-from-the-freaking-game-forever zone. */

  // game effects: exile, then if it's a card in exile, obliterate it

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);
  td.required_state = TARGET_STATE_ATTACKING;

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);

		  if (is_token(inst->targets[0].player, inst->targets[0].card))	// will be removed from exile anyway
			kill_card(inst->targets[0].player, inst->targets[0].card, KILL_EXILE);
		  else
			{
			  int owner = get_owner(inst->targets[0].player, inst->targets[0].card);
			  int iid = get_original_internal_card_id(inst->targets[0].player, inst->targets[0].card);
			  int csvid = cards_data[iid].id, csvids[2], meld;
			  if ((meld = IS_MELDED(csvid)))
				{
				  unmeld(csvid, &csvids[0], &csvids[1]);
				  csvid = csvids[0];
				}
			  kill_card(inst->targets[0].player, inst->targets[0].card, KILL_EXILE);
			  /* This assumes the exile was successful, which (until WOTC prints a card that replaces exiling or
			   * leaving the battlefield) it always will be. */
			  remove_card_from_rfg(owner, csvid);
			  if (meld)
				{
				  remove_card_from_rfg(owner, csvids[1]);
				}
			}
		}
	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ATTACKING_CREATURE", 1, NULL);
}

/* Bosom Buddy	|3|W
 * Creature - Elephant Townsfolk 1/4
 * Whenever you cast a spell, you may gain 1/2 life for each word in that spell's name. */

/* Cardpecker	|1|W
 * Creature - Bird 301/1
 * Flying
 * Gotcha - If an opponent touches the table with their hand, you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Cheap Ass	|1|W
 * Creature - Donkey Townsfolk 1/303
 * Spells you cast cost {1/2} less to cast. */

/* Circle of Protection: Art	|1|W
 * Enchantment
 * As ~ enters the battlefield, choose an artist.
 * |1|W: The next time a source of your choice with art by the chosen artist would deal damage to you this turn, prevent that damage.
 * |1|W: Return ~ to its owner's hand. */

/* Collector Protector	|3|W|W
 * Creature - Human Gamer 2/5
 * |W, Give an opponent a nonland card you own from outside the game: Prevent the next 1 damage that would be dealt to you or ~ this turn. */

/* Drawn Together	|2|W|W
 * Enchantment
 * As ~ enters the battlefield, choose an artist.
 * Creatures with art by the chosen artist get +2/+2. */

/* Emcee	|2|W
 * Creature - Human Rogue 0/1
 * Whenever another creature enters the battlefield, you may stand up and say in a deep, booming voice, "Presenting . . . " and that creature's name. If you do, put a +1/+1 counter on that creature. */

/* Erase (Not the Urza's Legacy One)	|2|W
 * Instant
 * If you control two or more |Swhite permanents that share an artist, you may cast Erase (Not the Urza's Legacy One) without paying its mana cost.
 * Exile target enchantment. */

/* Fascist Art Director	|1|W|W
 * Creature - Human Horror 2/2
 * |W|W: ~ gains protection from the artist of your choice until end of turn. */

/* First Come, First Served	|1|W
 * Enchantment
 * Each attacking or blocking creature with the lowest collector number among attacking or blocking creatures has first strike. */

/* Frankie Peanuts	|2|W|W
 * Legendary Creature - Elephant Rogue 2/3
 * At the beginning of your upkeep, you may ask target player a yes-or-no question. If you do, that player answers the question truthfully and abides by that answer if able until end of turn. */

/* Head to Head	|W
 * Instant
 * You and target opponent play Seven Questions with the top card of that player's library. If you win, prevent all damage that would be dealt this turn by a source of your choice. (To play Seven Questions, that player looks at the card, then you ask up to six yes-or-no questions about the card that they answer truthfully. You guess the card's name-that's question seven-then the player reveals the card.) */

/* Ladies' Knight	|3|W
 * Creature - Human Knight 2/2
 * Flying
 * Spells cast by players wearing at least one item of women's clothing cost |1 less to cast. (You can define women's clothing as you see fit. Be reasonable.) */

/* Little Girl	{HW}
 * Creature - Human Child 300/300 */

/* Look at Me, I'm R&D	|2|W
 * Enchantment
 * As ~ enters the battlefield, choose a number and a second number one higher or one lower than the first number.
 * All instances of the first chosen number in the full text of each permanent, spell, and card in any zone are changed to the second chosen number. */

/* Man of Measure	|1|W|W
 * Creature - Human Knight 2/2
 * As long as you're shorter than an opponent, ~ gets +0/+1 and has first strike.
 * As long as you're taller than an opponent, ~ gets +1/+0. */

/* Save Life	|W
 * Instant
 * Choose one -
 * * Target player gains 21/2 life.
 * * Prevent the next 21/2 damage that would be dealt to target creature this turn.
 * Gotcha - If an opponent says "save" or "life," you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Standing Army	|2|W|W
 * Creature - Human Soldier 2/4
 * As long as you're standing, ~ has vigilance. */

/* Staying Power	|2|W
 * Enchantment
 * "Until end of turn" and "this turn" effects don't end. */

int card_wordmail(int player, int card, event_t event)
{
  /* Wordmail	|W
   * Enchantment - Aura
   * Enchant creature
   * Enchanted creature gets +1/+1 for each word in its name. */

  card_instance_t* inst;
  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS)
	  && (inst = in_play(player, card))
	  && !is_humiliated(player, card, AL_STATIC)
	  && affect_me(inst->damage_target_player, inst->damage_target_card))
	event_result += words_in_name(inst->damage_target_player, inst->damage_target_card);

  if (!IS_AURA_EVENT(player, card, event))
	return 0;

  return vanilla_aura(player, card, event, player);
}

/* _____	|1|U
 * Creature - Shapeshifter 1/1
 * |1: This card's name becomes the card name of your choice. Activate this ability anywhere, anytime. */

/* Ambiguity	|2|U|U
 * Enchantment
 * Whenever a player plays a spell that counters a spell that has been played or a player plays a spell that comes into play with counters, that player may counter the next spell played or put an additional counter on a permanent that has already been played, but not countered. */

/* Artful Looter	|2|U
 * Creature - Human Wizard 1/2
 * |T: Draw a card, then discard a card.
 * Whenever a permanent that shares an artist with another permanent you control enters the battlefield, untap ~. */

/* Avatar of Me	|2|U|U
 * Creature - Avatar 100/100
 * This spell costs |1 more to cast for each ten years you've been alive.
 * ~'s power is equal to your height in feet and its toughness is equal to your American shoe size. Round to the nearest 1/2.
 * ~ is the color of your eyes. */

/* Brushstroke Paintermage	|3|U
 * Creature - Human Wizard 2/3
 * |T: Target permanent's artist becomes the artist of your choice until end of turn. */

/* Bursting Beebles	|2|U
 * Creature - Beeble 2/2
 * ~ can't be blocked as long as defending player controls two or more nonland permanents that share an artist. */

/* Carnivorous Death-Parrot	|1|U
 * Creature - Bird 2/2
 * Flying
 * At the beginning of your upkeep, sacrifice ~ unless you say its flavor text. */

/* Cheatyface	|U|U|U
 * Creature - Efreet 2/2
 * If ~ is in your hand, you may sneak ~ onto the battlefield. If an opponent catches you right away, that player may exile ~.
 * Flying */

const char* target_has_2_word_name(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
  return words_in_name(player, card) == 2 ? NULL : "two-word name";
}
int card_double_header(int player, int card, event_t event)
{
  /* Double Header	|3|U|U
   * Creature - Drake 2/3
   * Flying
   * When ~ enters the battlefield, you may return target permanent with a two-word name to its owner's hand. */

  etb_ability(player, card, event, RESOLVE_TRIGGER_AI(player));
  if (event == EVENT_ETB_ABILITY)
	{
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_PERMANENT);
	  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
	  td.extra = target_predicate_extra(target_has_2_word_name);

	  card_instance_t* inst = get_card_instance(player, card);

	  if (can_target(&td)
		  && new_pick_target(&td, "Select target permanent with a two-word name.", 0, GS_LITERAL_PROMPT))
		bounce_permanent(inst->targets[0].player, inst->targets[0].card);

	  inst->number_of_targets = 0;
	}

  return 0;
}

/* Flaccify	|2|U
 * Instant
 * Counter target spell unless its controller pays |3{1/2}. */

/* Framed!	|1|U
 * Instant
 * Choose an artist. Tap all untapped permanents with art by that artist or untap all tapped permanents with art by that artist. */

/* Greater Morphling	|6|U|U
 * Creature - Shapeshifter 5/5
 * |2: ~ gains your choice of banding, bushido 1, double strike, fear, flying, first strike, haste, landwalk of your choice, protection from a color of your choice, provoke, rampage 1, shadow, or trample until end of turn.
 * |2: ~ becomes the colors of your choice until end of turn.
 * |2: ~ becomes the creature type of your choice until end of turn.
 * |2: ~'s expansion symbol becomes the symbol of your choice until end of turn.
 * |2: ~'s art becomes by the artist of your choice until end of turn.
 * |2: ~ gets +2/-2 or -2/+2 until end of turn.
 * |2: Untap ~. */

int card_johnny_combo_player(int player, int card, event_t event)
{
  /* Johnny, Combo Player	|2|U|U
   * Legendary Creature - Human Gamer 1/1
   * |4: Search your library for a card, put that card into your hand, then shuffle. */

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_ANY, "Select a card.");
	  new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 1, AI_MAX_VALUE, &test);
	}

  return generic_activated_ability(player, card, event, 0, MANACOST_X(4), 0, NULL, NULL);
}

/* Loose Lips	|U
 * Enchantment - Aura
 * Enchant creature
 * As ~ enters the battlefield, choose a sentence with eight or fewer words.
 * Enchanted creature has flying.
 * Whenever enchanted creature deals damage to an opponent, that player may say the chosen sentence. If they don't, you draw two cards. */

/* Magical Hacker	|1|U
 * Creature - Human Gamer 1/2
 * |U: Change the text of target spell or permanent by replacing all instances of + with -, and vice versa, until end of turn. */

int card_mise(int player, int card, event_t event)
{
  /* Mise	|U
   * Instant
   * Choose a nonland card name, then reveal the top card of your library. If that card has the chosen name, you draw three cards. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  int csvid_chosen, iid_on_top = deck_ptr[player][0];
	  if (!IS_AI(player))
		{
		  test_definition_t test;
		  new_default_test_definition(&test, TYPE_LAND, "");
		  test.type_flag = DOESNT_MATCH;
		  csvid_chosen = choose_a_card_test_ct("Choose a nonland card name.", &test, -1, ~TYPE_LAND);
		}
	  else
		{
		  if (iid_on_top == -1 || is_what(-1, iid_on_top, TYPE_LAND))
			csvid_chosen = CARD_ID_LABORATORY_MANIAC;
		  else
			csvid_chosen = cards_data[iid_on_top].id;	// What a filthy cheater.
		}

	  if (player == AI || PERSON_IN_SEAT_1)
		look_at_iid(player, card, get_internal_card_id_from_csv_id(csvid_chosen), "chooses:");

	  if (iid_on_top != -1)
		{
		  reveal_card_iid(player, card, iid_on_top);
		  if (cards_data[iid_on_top].id == csvid_chosen)
			draw_cards(player, 3);
		}

	  kill_card(player, card, KILL_DESTROY);
	}

  return basic_spell(player, card, event);
}

/* Moniker Mage	|2|U
 * Creature - Human Wizard 2/2
 * |U, Say your middle name: ~ gains shroud until end of turn.
 * |U, Say an opponent's middle name: ~ gains flying until end of turn. */

/* Mouth to Mouth	|3|U
 * Sorcery
 * Choose target opponent and target creature they control. You and that player have a breath-holding contest. If you win, you gain control of that creature. */

static int
num_letters_permanents_names_include(int player)
{
  char letter[26] = {0};

  int c, i;
  card_instance_t* inst;
  for (c = 0; c < active_cards_count[player]; ++c)
	if ((inst = in_play(player, c)) && is_what(player, c, TYPE_PERMANENT))
	  {
		// Now here are two intuitively-named functions.
		int csvid = get_card_name(player, c);
		const char* name = get_card_name_by_id(csvid);

		for (i = 0; name[i]; ++i)
		  {
			unsigned char ltr = lc_unaccent_map[(unsigned char)name[i]];
			if (ltr == 198 || ltr == 230)
			  {
				letter['a' - 'a'] = 1;
				letter['e' - 'a'] = 1;
			  }
			else if (ltr >= 'a' && ltr <= 'z')
			  letter[ltr - 'a'] = 1;
		  }
	  }

  int n = 0;
  for (i = 0; i < 26; ++i)
    if (letter[i])
      ++n;
  return n;
}
int card_now_i_know_my_abcs(int player, int card, event_t event)
{
  /* Now I Know My ABC's	|1|U|U
   * Enchantment
   * At the beginning of your upkeep, if you control permanents with names that include all twenty-six letters of the English alphabet, you win the game. */

  if (trigger_condition == TRIGGER_UPKEEP && (event == EVENT_TRIGGER || event == EVENT_RESOLVE_TRIGGER)
	  && current_turn == player
	  && num_letters_permanents_names_include(player) >= 26	// relatively expensive
	  && upkeep_trigger(player, card, event))
	lose_the_game(1-player);

  if (event == EVENT_SHOULD_AI_PLAY && current_phase == PHASE_DISCARD)
    {
      int n = num_letters_permanents_names_include(player) - 10;	// note this includes 11 by itself
      if (n > 0)
        ai_modifier += (player == AI ? 1 : -1) * n * n;
    }

  return global_enchantment(player, card, event);
}

/* Number Crunch	|2|U
 * Instant
 * Return target permanent to its owner's hand.
 * Gotcha - If an opponent says a number, you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Question Elemental?	|2|U|U
 * Creature - Elemental? 3/4
 * Did you know this creature has flying?
 * Are you aware that any time you say something that isn't a question, when a player points out this fact first, they gain control of Question Elemental? */

/* Richard Garfield, Ph.D.	|3|U|U
 * Legendary Creature - Human Designer 2/2
 * You may play cards as though they were other cards of your choice with the same mana cost. You can't choose the same card twice. (Mana cost includes color.) */

/* Smart Ass	|2|U
 * Creature - Donkey Wizard 302/1
 * Whenever ~ attacks, choose a card name. If defending player has no cards with the chosen name in their hand, they may reveal their hand. If they don't reveal their hand, ~ can't be blocked this turn. */

/* Spell Counter	|2|U|U
 * Instant
 * Counter target spell.
 * Gotcha - If an opponent says "spell" or "counter," you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Topsy Turvy	|2|U
 * Enchantment
 * The phases of each player's turn are reversed. (The phases are, in reverse order, ending, postcombat main, combat, precombat main, and beginning.)
 * As long as there are more than two players in the game, the turn order is reversed. */

/* Aesthetic Consultation	|B
 * Instant
 * Choose an artist. Exile the top six cards of your library, then reveal cards from the top of your library until you reveal a card with art by the chosen artist. Put that card in your hand and exile all other cards revealed this way. */

/* Bad Ass	|2|B|B
 * Creature - Donkey Zombie 303/1
 * |1|B, Growl: Regenerate ~. */

static int
three_nonland_permanents_start_with_same_letter(void)
{
  int letter[26] = {0};
  int p, c;
  for (p = 0; p <= 1; ++p)
    for (c = 0; c < active_cards_count[p]; ++c)
      if (in_play(p, c) && !is_what(p, c, TYPE_LAND) && is_what(p, c, TYPE_PERMANENT))
		{
		  int csvid = get_card_name(p, c);
		  const char* name = get_card_name_by_id(csvid);

		  unsigned char ltr = lc_unaccent_map[(unsigned char)name[0]];
		  if (ltr == 198 || ltr == 230)
			{
			  if (++letter['a' - 'a'] >= 3
				  || ++letter['e' - 'a'] >= 3)
				return 1;
			}
		  else if (ltr >= 'a' && ltr <= 'z'
				   && ++letter[ltr - 'a'] >= 3)
			return 1;
		}
  return 0;
}
int card_bloodletter(int player, int card, event_t event)
{
  /* Bloodletter	|2|B
   * Creature - Zombie 2/3
   * When the names of three or more nonland permanents begin with the same letter, sacrifice ~. If you do, it deals 2 damage to each creature and each player. */

  if (event == EVENT_STATIC_EFFECTS && in_play(player, card) && !is_humiliated(player, card, AL_TRIG)
	  && three_nonland_permanents_start_with_same_letter()
	  && can_sacrifice_this_as_cost(player, card))	// it's not always true, and it's a cost - 118.12
	{
	  kill_card(player, card, KILL_SACRIFICE);
	  new_damage_all(player, card, ANYBODY, 2, NDA_ALL_CREATURES | NDA_PLAYER_TOO, NULL);
	}

  return 0;
}

int card_booster_tutor(int player, int card, event_t event)
{
  /* Booster Tutor	|B
   * Instant
   * Open a sealed Magic booster pack, reveal the cards, and put one of those cards into your hand. (Remove that card from your deck before beginning a new game.) */

  if (event == EVENT_RESOLVE_SPELL)
  {
    EXPANSION_t expansion = (EXPANSION_t)-1;
    if (ai_is_speculating == 1 || (player == 1 && PERSON_IN_SEAT_1 == 0))
    {
      expansion = EXPANSION_ARABIAN_NIGHTS;
      announce_expansion_choice(player, card, expansion);
    }
    else if ((trace_mode & 2) != 0 && player != 0)
    {
      TENTATIVE_wait_for_network_result(1, 26);
      expansion = dblword_628C10;
      announce_expansion_choice(player, card, expansion);
    }
    else
    {
      choose_packs(1, PACK_ALLOW_BOOSTER, &expansion, NULL);
      if ((trace_mode & 2) != 0)
      {
        dblword_628C10 = expansion;
        byte_628C0C = 26;
        TENTATIVE_send_network_result(0, 26);
      }
    }
    if (is_valid_pack(expansion, 1))
    {
      int capacity = pack_size(expansion, 1);
      int csvids[capacity];
      int iids[capacity];
      int num_csvids = make_pack(expansion, 1, csvids);
      for (int i = 0; i < num_csvids; ++i)
        iids[i] = get_internal_card_id_from_csv_id(csvids[i]);
      if (num_csvids == 0)
      {
        kill_card(player, card, KILL_DESTROY);
        return 0;
      }
      if (ai_is_speculating != 1 && player == 1)
        show_deck(0, iids, num_csvids, "Booster contents", 0, gs_done_008b40e0);
      test_definition_t test;
      _Static_assert(sizeof(test) == (sizeof(void *) == 8 ? 232 : 216), "native Booster Tutor filter");
      default_test_definition(&test, 0xff);
      int selected;
      do
      {
        selected = select_card_from_zone(player, player, iids, num_csvids, 1, 1, -1, &test);
      } while (selected < 0 || selected >= num_csvids);
      int added = add_card_to_hand(player, iids[selected]);
      if (player == 1)
        reveal_card(1, card, 1, added);
    }
    kill_card(player, card, 2);
  }
  return basic_spell(player, card, event);
}

static const char* target_has_reminder_text(int who_chooses, int player, int card,
											int targeting_player, int targeting_card)
{
  return has_reminder_text(player, card) ? NULL : "reminder text";
}
int card_duh(int player, int card, event_t event)
{
  /* Duh	|B
   * Instant
   * Destroy target creature with reminder text. (Reminder text is any italicized text in parentheses that explains rules you already know.) */

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);
  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
  td.extra = target_predicate_extra(target_has_reminder_text);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (valid_target(&td))
		kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);

	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_CAN_TARGET|GS_LITERAL_PROMPT, &td, "Select target creature with reminder text.", 1, NULL);
}

/* Enter the Dungeon	|B|B
 * Sorcery
 * Players play a Magic subgame under the table, starting at 5 life and using their libraries as their decks. The winner searches their library for two cards, puts those cards into their hand, then shuffles their library. */

/* Eye to Eye	|2|B
 * Instant
 * You and target creature's controller have a staring contest. If you win, destroy that creature. */

int card_the_fallen_apart(int player, int card, event_t event)
{
  /* The Fallen Apart	|2|B|B
   * Creature - Zombie 4/4
   * ~ enters the battlefield with two arms and two legs.
   * Whenever damage is dealt to ~, remove an arm or a leg from it.
   * ~ can't attack if it has no legs and can't block if it has no arms. */

  if (event == EVENT_RESOLVE_SPELL)
	get_card_instance(player, card)->targets[5].card = (CARD_ID_THE_FALLEN_APART << 16) | (2 << 8) | 2;

  card_instance_t* inst;

  if (!is_humiliated(player, card, AL_TRIG)
	  && damage_dealt_to_me_arbitrary(player, card, event, 0, player, card))
	{
	  inst = get_card_instance(player, card);
	  if (HIWORD(inst->targets[5].card) != CARD_ID_THE_FALLEN_APART)
		return 0;

	  int arms = SBYTE1(inst->targets[5].card);
	  int legs = SBYTE0(inst->targets[5].card);

	  if (arms > 0 || legs > 0)
		{
		  char limbs[600];
		  if (ai_is_speculating == 1)
			limbs[0] = 0;
		  else
			sprintf(limbs, "%d arm%s, %d leg%s", arms, arms == 1 ? "" : "s", legs, legs == 1 ? "" : "s");

		  int remove_leg = DIALOG(player, card, EVENT_CAST_SPELL,
								  DLG_RANDOM, DLG_NO_STORAGE, DLG_NO_CANCEL, DLG_HEADER(limbs),
								  "Remove arm", arms > 0, arms > 1 ? 1000 : 1,
								  "Remove leg", legs > 0, legs > 1 ? 1000 : 1);

		  if (!remove_leg && arms > 0)
			--arms;
		  if (remove_leg && legs > 0)
			--legs;

		  inst->targets[5].card = (CARD_ID_THE_FALLEN_APART << 16) | (arms << 8) | legs;
		}
	}

  if (event == EVENT_ABILITIES && affect_me(player, card) && (inst = in_play(player, card))
	  && !is_humiliated(player, card, AL_STATIC))
	{
	  int arms, legs;
	  if (HIWORD(inst->targets[5].card) != CARD_ID_THE_FALLEN_APART)
		arms = legs = 0;
	  else
		{
		  arms = SBYTE1(inst->targets[5].card);
		  legs = SBYTE0(inst->targets[5].card);
		}

	  if (legs <= 0)
		cannot_attack(player, card, event);
	  if (arms <= 0)
		cannot_block(player, card, event);
	}

  return 0;
}

/* Farewell to Arms	|1|B|B
 * Enchantment
 * As ~ enters the battlefield, choose a hand attached to an opponent's arm.
 * When the chosen hand isn't behind its owner's back, sacrifice ~. If you do, that player discards their hand . . . of cards. (The lawyers wouldn't let us do it the other way.) */

/* Infernal Spawn of Infernal Spawn of Evil	|8|B|B
 * Creature - Demon Child 8/8
 * Flying, first strike, trample
 * Once each turn, while you're searching your library, you may pay |1|B, reveal ~ from your library and say "I'm coming, too!" If you do, ~ deals 2 damage to a player of your choice. */

/* Kill! Destroy!	|1|B|B
 * Instant
 * Destroy target non|Sblack creature.
 * Gotcha - If an opponent says "kill" or "destroy," you may say "Gotcha!" When you do, return Kill! Destroy! from your graveyard to your hand. */

/* Mother of Goons	|2|B
 * Creature - Human Cleric 3/2
 * Whenever a creature an opponent controls dies, sacrifice ~ unless you insult that creature. */

/* Necro-Impotence	|B|B|B
 * Enchantment
 * Skip your untap step.
 * At the beginning of your upkeep, you may pay X life. If you do, untap X permanents.
 * Pay 1/2 life: Exile the top card of your library face down. Put that card into your hand at the beginning of the next end step. */

/* Persecute Artist	|1|B|B
 * Sorcery
 * Choose an artist other than Rebecca Guay. Target player reveals their hand and discards all nonland cards with art by the chosen artist. */

/* Phyrexian Librarian	|3|B
 * Creature - Horror 3/3
 * Flying, trample
 * At the beginning of your upkeep, exile the top card of your library and balance it on your body.
 * When a balanced card falls or touches another balanced card, sacrifice ~. */

/* Stop That	|B
 * Instant
 * Target player discards a card.
 * Gotcha - If an opponent audibly flicks the cards in their hand, you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Tainted Monkey	|1|B
 * Creature - Monkey 1/1
 * |T: Choose a word. Target player puts the top card of their library into their graveyard. If that card has the chosen word in its text box, that player loses 3 life. */

/* Vile Bile	|1|B
 * Creature - Ooze 302/302
 * Whenever a player's skin or fingernail touches ~, that player loses 2 life. */

/* Wet Willie of the Damned	|2|B|B
 * Sorcery
 * ~ deals 21/2 damage to any target and you gain 21/2 life. */

/* When Fluffy Bunnies Attack	|3|B
 * Instant
 * Target creature gets -X/-X until end of turn, where X is the number of times the letter of your choice appears in that creature's name. */

/* Working Stiff	|1|B
 * Creature - Mummy 2/2
 * As ~ enters the battlefield, straighten your arms.
 * When you bend an elbow, sacrifice ~. */

/* Zombie Fanboy	|2|B
 * Creature - Zombie Gamer 1/1
 * As ~ enters the battlefield, choose an artist.
 * Whenever a permanent with art by the chosen artist is put into a graveyard, put two +1/+1 counters on ~. */

/* Zzzyxas's Abyss	|1|B|B
 * Enchantment
 * At the beginning of your upkeep, destroy all nonland permanents with the first name alphabetically among nonland permanents. */

/* Assquatch	|4|R
 * Creature - Donkey 303/303
 * Each other Donkey gets +11/2/+11/2.
 * Whenever another Donkey enters the battlefield, untap target creature and gain control of it until end of turn. That creature gains haste until end of turn. */

/* Blast from the Past	|2|R
 * Instant
 * Madness |R, cycling |1|R, kicker |2|R, flashback |3|R, buyback |4|R
 * ~ deals 2 damage to any target. If this spell was kicked, create a 1/1 |Sred Goblin creature token. */

/* Curse of the Fire Penguin	|4|R|R
 * Enchantment - Aura
 * Enchant creature
 * ~ consumes and confuses enchanted creature.
 * -----
 * Creature - Penguin
 * Trample
 * When this creature dies, return ~ to the battlefield.
 * 6/5 */

/* Deal Damage	|2|R|R
 * Instant
 * ~ deals 4 damage to any target.
 * Gotcha - If an opponent says "deal" or "damage," you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Dumb Ass	|2|R
 * Creature - Donkey Barbarian 303/2
 * At the beginning of your upkeep, flip a coin. If you lose the flip, target opponent chooses whether ~ attacks this turn. */

/* Face to Face	|1|R
 * Sorcery
 * You and target opponent play a best two-out-of-three Rock, Paper, Scissors match. If you win, ~ deals 5 damage to that player. */

/* Frazzled Editor	|1|R
 * Creature - Human Bureaucrat 2/2
 * Protection from wordy (Something is wordy if it has four or more lines of rules text.) */

/* Goblin Mime	|1|R
 * Creature - Goblin Mime 2/2
 * When you speak, sacrifice ~. */

int card_goblin_secret_agent(int player, int card, event_t event)
{
  /* Goblin Secret Agent	|2|R
   * Creature - Goblin Rogue 2/2
   * First strike
   * At the beginning of your upkeep, reveal a card from your hand at random. */

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	{
	  int indices[151];
	  int num_in_hand = 0;
	  int c;
	  for (c = 0; c < active_cards_count[player]; ++c)
		if (in_hand(player, c))
		  indices[num_in_hand++] = c;

	  if (num_in_hand > 0)
		{
		  c = indices[network_rand(player, num_in_hand)];
		  reveal_card(player, card, player, c);
		}
	}

  return 0;
}

/* Goblin S.W.A.T. Team	|3|R
 * Creature - Goblin Warrior 2/2
 * Say "~": Put a +1/+1 counter on ~ unless an opponent swats the table within five seconds. Activate this ability only once each turn. */

/* Mana Flair	|1|R
 * Instant
 * Add |R for each nonland permanent with art by the artist of your choice. */

/* Mons's Goblin Waiters	|R
 * Creature - Goblin Waiter 1/1
 * Sacrifice a creature or land: Add |HR. */

/* Orcish Paratroopers	|2|R
 * Creature - Orc Paratrooper 4/4
 * When ~ enters the battlefield, flip it from a height of at least one foot. Sacrifice ~ unless it turns over completely at least once during the flip and lands face up. */

int card_punctuate(int player, int card, event_t event)
{
  /* Punctuate	|3|R
   * Instant
   * ~ deals damage to target creature equal to half the number of punctuation marks in that creature's text box. (The punctuation marks are ! ? , ; : - -- ( ) / " " ' ' & .) */

  /* I'm not including the bullet for modes, even though it's now used in rules text but wasn't when Punctuate was
   * printed, since it's not in the reminder text, and WOTC didn't give this card an update during the unset Oracle
   * update that was supposed to come out with Unstable.  I'm also omitting normal hyphens - that is, not en-dashes or
   * em-dashes, but -'s - since they're used for minus signs, and plus signs aren't included. */

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);

		  char rules[3000];
		  get_rules_text(rules, inst->targets[0].player, inst->targets[0].card, 0);

		  const char* pos = rules;
		  int punc = 0;
		  while ((pos = strpbrk(pos, "!?,;:" ENDASH EMDASH "()/\"" RQUOTE LQUOTE "'" LAPOS RAPOS "&.")))
			{
			  ++pos;
			  ++punc;
			}

		  damage_creature(inst->targets[0].player, inst->targets[0].card, punc / 2, player, card);
		}
	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

/* Pygmy Giant	|1|R|R
 * Creature - Giant 0/2
 * |R, |T, Sacrifice a creature: ~ deals X damage to target creature, where X is a number in the sacrificed creature's text box. */

/* Red-Hot Hottie	|2|R|R
 * Creature - Elemental 2/5
 * Whenever ~ deals damage to a creature, put a third-degree-burn counter on that creature. It gains "At the beginning of each end step, sacrifice this creature unless you scream 'Aaah!' at the top of your lungs." */

/* Rocket-Powered Turbo Slug	|3|R
 * Creature - Slug 3/1
 * Super haste (This may attack the turn before you cast it. (You may put this card from your hand onto the battlefield tapped and attacking during your declare attackers step. If you do, you lose the game at the beginning of your next turn's end step unless you pay this card's mana cost during that turn.)) */

/* Saute	|1|R|R
 * Instant
 * ~ deals 31/2 damage to any target. */

/* Six-y Beast	|3|R
 * Creature - Beast 0/0
 * As ~ enters the battlefield, you secretly put six or fewer +1/+1 counters on it, then an opponent guesses the number of counters. If that player guesses right, sacrifice ~ after it enters the battlefield. */

/* Touch and Go	|3|R
 * Sorcery
 * Destroy target land.
 * Gotcha - If an opponent touches their face, you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Yet Another AEther Vortex	|3|R|R
 * Enchantment
 * All creatures have haste.
 * Players play with the top card of their libraries revealed.
 * Noninstant, nonsorcery cards on top of a library are on the battlefield under their owner's control in addition to being in that library. */

/* B-I-N-G-O	|1|G
 * Creature - Hound 1/1
 * Trample
 * Whenever a player casts a spell, put a chip counter on its converted mana cost.
 * ~ gets +9/+9 for each set of three numbers in a row with chip counters on them. */

/* Creature Guy	|3|G
 * Creature - Beast 3/3
 * Gotcha - If an opponent says "creature" or "guy," you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

int card_elvish_house_party(int player, int card, event_t event)
{
  /* Elvish House Party	|4|G|G
   * Creature - Elf Rogue 100/100
   * ~'s power and toughness are each equal to the current hour, using the twelve-hour system. */

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(player, card)
	  && !is_humiliated(player, card, AL_STATIC))
	{
	  int hour = localtime_hour() % 12;
      if (hour == 0)
		hour = 12;

      set_characteristic_pt(hour);
	}

  return 0;
}

/* Fat Ass	|4|G
 * Creature - Donkey Shaman 2/303
 * ~ gets +2/+2 and has trample as long as you're eating. (Gum isn't food. We checked.) */

/* Form of the Squirrel	|G
 * Enchantment
 * As ~ enters the battlefield, create a 1/1 |Sgreen Squirrel creature token. You lose the game when that creature leaves the battlefield.
 * Creatures can't attack you.
 * You have shroud.
 * You can't cast spells. */

/* Fraction Jackson	|2|G
 * Creature - Human Hero 1/301
 * |G, |T: Return target card with a 1/2 on it from your graveyard to your hand. */

/* Gluetius Maximus	|3|G|G
 * Creature - Beast 5/5
 * As ~ enters the battlefield, an opponent chooses one of your fingers. (Thumbs are fingers, too.)
 * When the chosen finger isn't touching ~, sacrifice ~. */

/* Granny's Payback	|7|G
 * Sorcery
 * You gain life equal to your age. */

/* Graphic Violence	|2|G
 * Instant
 * All creatures with art by the artist of your choice get +2/+2 and gain trample until end of turn. */

/* Keeper of the Sacred Word	|2|G
 * Creature - Human Druid 2/3
 * As ~ enters the battlefield, choose a word.
 * Whenever an opponent says the chosen word, ~ gets +3/+3 until end of turn. */

/* Land Aid '04	|G|G
 * Sorcery
 * Search your library for a basic land card, put that card onto the battlefield tapped, then shuffle your library. If you sang a song the whole time you were searching and shuffling, you may untap that land. */

/* Laughing Hyena	|1|G
 * Creature - Hyena 2/2
 * Gotcha - If an opponent laughs, you may say "Gotcha!" When you do, return ~ from your graveyard to your hand. */

/* Monkey Monkey Monkey	|3|G
 * Creature - Monkey 1/1
 * As ~ enters the battlefield, choose a letter.
 * ~ gets +1/+1 for each nonland permanent whose name begins with the chosen letter. */

/* Name Dropping	|1|G
 * Enchantment
 * Gotcha - If an opponent says a word that's in the name of a card in your graveyard, you may say "Gotcha!" When you do, return that card to your hand. */

/* Old Fogey	|G|G
 * Summon Dinosaur
 * Phasing, cumulative upkeep |1, echo |G|G, fading 3, bands with other Dinosaurs, protection from Homarids, snow-covered |H2plainswalk, flanking, rampage 2 */

/* Our Market Research Shows That Players	|1|G|G
 * Creature - Elemental 2/2
 * Art rampage 2 (Whenever this creature becomes blocked by a creature, it gets +2/+2 for each creature in the blocker's art beyond the first.) */

/* Remodel	|2|G
 * Instant
 * If you control two or more |Sgreen permanents that share an artist, you may cast this spell without paying its mana cost.
 * Exile target artifact. */

int card_shoe_tree(int player, int card, event_t event)
{
  /* Shoe Tree	|4|G
   * Creature - Treefolk 3/3
   * ~ enters the battlefield with up to two shoe counters on it. Use your shoes as counters.
   * ~ gets +1/+1 for each shoe counter on it. */

  // No option to choose fewer counters.  Oh well.
  enters_the_battlefield_with_counters(player, card, event, COUNTER_SHOE, 2);

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(player, card)
	  && !is_humiliated(player, card, AL_STATIC))
	event_result += count_counters(player, card, COUNTER_SHOE);

  return 0;
}

/* Side to Side	|2|G
 * Instant
 * You and target opponent arm-wrestle. If you win, create a 3/3 |Sgreen Ape creature token. */

/* S.N.O.T.	|G
 * Creature - Ooze 400/400
 * You may have S.N.O.T. enter the battlefield stuck to another creature named S.N.O.T. If you do, all those creatures form a single creature.
 * S.N.O.T.'s power and toughness are each equal to the square of the number of cards named S.N.O.T. stuck together to form it. (One is a 1/1, two are a 4/4, three are a 9/9, and four are a 16/16. If you manage to get -1 ~s stuck together, it's a 1/1.) */

/* Stone-Cold Basilisk	|4|G
 * Creature - Basilisk 302/5
 * Whenever ~ blocks or becomes blocked by a creature with fewer letters in its name, destroy that creature at end of combat. (Punctuation and spaces aren't letters.)
 * Whenever an opponent reads ~, that player is turned to stone until end of turn. Stoned players can't attack, block, cast spells, or activate abilities. */

/* Supersize	|1|G
 * Instant
 * Target creature gets +31/2/+31/2 until end of turn. */

int card_symbol_status(int player, int card, event_t event)
{
  /* Symbol Status	|2|G|G
   * Sorcery
   * Create a 1/1 colorless Expansion-Symbol creature token for each different expansion symbol among permanents you control. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  char expansions[EXPANSION_LAST + 1] = {0};
	  int any_expansion_symbols;
	  get_config_data(-1 /*base cfg*/, 1 /*fullcard_expansion_visible*/, &any_expansion_symbols);
	  if (any_expansion_symbols)
		{
		  int no_early_core_sets;
		  get_config_data(3 /*classic*/, 2 /*fullcard_expansion_no_early_core_sets*/, &no_early_core_sets);

		  int p, c;
		  for (p = 0; p <= 1; ++p)
			for (c = 0; c < active_cards_count[p]; ++c)
			  if (in_play(p, c) && is_what(p, c, TYPE_PERMANENT))
				{
				  int exp = get_rarity(get_id(p, c))->default_expansion;
				  if (exp >= 0 && exp <= EXPANSION_LAST)
					expansions[exp] = 1;
				}

		   if (no_early_core_sets)
		     expansions[EXPANSION_LIMITED_EDITION_ALPHA]
		       = expansions[EXPANSION_LIMITED_EDITION_BETA]
		       = expansions[EXPANSION_UNLIMITED_EDITION]
		       = expansions[EXPANSION_REVISED_EDITION]
		       = expansions[EXPANSION_FOURTH_EDITION]
		       = expansions[EXPANSION_FIFTH_EDITION] = 0;

		   int i, x = 0;
		   for (i = 1; i <= EXPANSION_LAST; ++i)
		     if (expansions[i])
		       ++x;

		   if (x > 0)
			 generate_tokens_by_id(player, card, CARD_ID_EXPANSION_SYMBOL, x);
		}

	  kill_card(player, card, KILL_DESTROY);
	}

  return basic_spell(player, card, event);
}

int card_uktabi_kong(int player, int card, event_t event)
{
  /* Uktabi Kong	|5|G|G|G
   * Creature - Ape 8/8
   * Trample
   * When ~ enters the battlefield, destroy all artifacts.
   * Tap two untapped Apes you control: Create a 1/1 |Sgreen Ape creature token. */

  etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
  if (event == EVENT_ETB_ABILITY)
	{
	  test_definition_t test;
	  default_test_definition(&test, TYPE_ARTIFACT);
	  new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_DESTROY);
	}

  if (!IS_GAA_EVENT(event))
	return 0;

  target_definition_t td;
  base_target_definition(player, card, &td, TYPE_PERMANENT);
  td.illegal_state = TARGET_STATE_TAPPED;
  td.required_subtype = SUBTYPE_APE;
  td.preferred_controller = td.allowed_controller = player;

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  token_generation_t token;
	  default_token_definition(player, card, CARD_ID_APE, &token);
	  token.pow = token.tou = 1;

	  generate_token(&token);
	}

  return generic_activated_ability_with_tapsubtype_as_cost(player, card, event, 0, MANACOST0, 0, NULL, NULL, &td, 2);
}

/* "Ach! Hans, Run!"	|2|R|R|G|G
 * Enchantment
 * At the beginning of your upkeep, you may say "Ach! Hans, run! It's the . . ." and the name of a creature card. If you do, search your library for a card with that name, put it onto the battlefield, then shuffle your library. That creature gains haste. Exile it at the beginning of the next end step. */

const char* target_has_silver_border(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
  return get_border_color(get_id(player, card)) == BORDER_SILVER ? NULL : "silver-bordered";
}
int card_ass_whuppin(int player, int card, event_t event)
{
  /* Ass Whuppin'	|1|W|B
   * Sorcery
   * Destroy target silver-bordered permanent in any game you can see from your seat. */

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_PERMANENT);
  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
  td.extra = target_predicate_extra(target_has_silver_border);
  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);
		  kill_card(inst->targets[0].player, inst->targets[0].card, KILL_DESTROY);
		}
	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td,
					   "Select target silver-bordered permanent.", 1, NULL);
}

/* Meddling Kids	|2|W|U
 * Creature - Human Child 2/3
 * As ~ enters the battlefield, choose a word with four or more letters.
 * Spells with the chosen word in their text box can't be cast. */

static int test_rare_or_mythic(int iid, intptr_t val, int player, int card)
{
  int rar = get_rarity(cards_data[iid].id)->default_rarity;
  return rar == RARE || rar == MYTHIC;
}
int card_rare_b_gone(int player, int card, event_t event)
{
  /* Rare-B-Gone	|2|B|R
   * Sorcery
   * Each player sacrifices all permanents that are rare or mythic rare, then each player reveals their hand and discards all cards that are rare or mythic rare. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  test_definition_t test;
	  default_test_definition(&test, TYPE_PERMANENT);
	  test.special_selection_function = &test_rare_or_mythic;
	  new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_SACRIFICE);

	  // new_effect_coercion is a fucking garbage fire
	  ec_definition_t hoop_to_jump_through;
	  default_ec_definition(0, player, &hoop_to_jump_through);
	  hoop_to_jump_through.effect = EC_ALL_WHICH_MATCH_CRITERIA | EC_DISCARD;
	  /* don't touch the shiny, candy-colored ec_definition_t::special_selection_function, which absolutely nothing
	   * reads; have to use a test_definition_t, too.  I guess an ACT_DISCARD argument for the similarly-bloated but
	   * at least mostly working new_manipulate_all() would be too easy. */
	  test.type = TYPE_ANY;
	  APNAP(p,
			hoop_to_jump_through.target_player = p;
			new_effect_coercion(&hoop_to_jump_through, &test));	// sure hope he didn't have more than 50 cards

	  kill_card(player, card, KILL_DESTROY);
	}

  return basic_spell(player, card, event);
}

/* Who // What // When // Where // Why	|X|W|/|2|R|/|2|U|/|3|B|/|1|G
 * Instant
 * Target player gains X life.
 * //
 * Destroy target artifact.
 * //
 * Counter target creature spell.
 * //
 * Destroy target land.
 * //
 * Destroy target enchantment. */

/* Gleemax	|1|0|0|0|0|0|0
 * Legendary Artifact
 * You choose all targets for all spells and abilities. */

/* Letter Bomb	|6
 * Artifact
 * When ~ enters the battlefield, sign it and shuffle it into target player's library. That player reveals each card they draw until they draw ~. When that player draws ~, it deals 191/2 damage to them. */

int card_mana_screw(int player, int card, event_t event)
{
  /* Mana Screw	|1
   * Artifact
   * |1: Flip a coin. If you win the flip, add |C|C. Activate only as an instant. */

  if (event == EVENT_CAN_ACTIVATE && !(land_can_be_played & LCBP_CHARGING_MANA))
	return generic_activated_ability(player, card, event, GAA_MANA_ABILITY, MANACOST_X(1), 0, NULL, NULL);

  if (event == EVENT_ACTIVATE)
	{
	  generic_activated_ability(player, card, event, GAA_MANA_ABILITY, MANACOST_X(1), 0, NULL, NULL);
	  if (cancel != 1)
		{
		  if (flip_a_coin(player, card))
			produce_mana(player, COLOR_COLORLESS, 2);
		  tapped_for_mana_color = -2;
		}
	}

  return 0;
}

/* Mox Lotus	|15
 * Artifact
 * |T: Add |+oo.
 * |1|0|0: Add one mana of any color. */

/* My First Tome	|3
 * Artifact
 * |1, |T: Say the flavor text on a card in your hand. Target opponent guesses that card's name. You may reveal that card. If you do and they guessed wrong, you draw a card. */

/* Pointy Finger of Doom	|4
 * Artifact
 * |3, |T: Spin ~ in the middle of the table so that it rotates completely at least once, then destroy the closest permanent the finger points to. */

/* Rod of Spanking	|1
 * Artifact
 * |2, |T: ~ deals 1 damage to target player. Then untap ~ unless that player says "Thank you, sir. May I have another?" */

/* Time Machine	|5
 * Artifact
 * |T: Exile ~ and target nontoken creature you own. Return them to the battlefield at the beginning of your upkeep on your turn X in the next game you play with one of your opponents in this game, where X is the converted mana cost of the exiled creature. */

static int fx_togglodyte(int player, int card, event_t event)
{
  int val = txtfx(player, card, event, CARD_ID_TOGGLODYTE);
  if (val != txtfx_not_found)
	strcpy(set_legacy_effect_name_addr, val ? "On" : "Off");
  return 0;
}
int card_togglodyte(int player, int card, event_t event)
{
  /* Togglodyte	|3
   * Artifact Creature - Golem 4/4
   * ~ enters the battlefield turned on.
   * Whenever a player casts a spell, toggle ~'s ON/OFF switch.
   * As long as ~ is turned off, it can't attack or block, and prevent all damage it would deal. */

  if (event == EVENT_RESOLVE_SPELL)
	make_txtfx(player, card, fx_togglodyte, CARD_ID_TOGGLODYTE, 1);

  if (new_specific_spell_played(player, card, event, ANYBODY, RESOLVE_TRIGGER_MANDATORY, NULL))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int oldval = HIWORD(inst->targets[5].player) == CARD_ID_TOGGLODYTE ? LOWORD(inst->targets[5].player) : 0;
	  make_txtfx(player, card, fx_togglodyte, CARD_ID_TOGGLODYTE, !oldval);
	}

  if (event == EVENT_ABILITIES && affect_me(player, card) && !is_humiliated(player, card, AL_STATIC))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  if (HIWORD(inst->targets[5].player) == CARD_ID_TOGGLODYTE && !LOWORD(inst->targets[5].player))
		{
		  cannot_attack(player, card, event);
		  cannot_block(player, card, event);
		}
	}

  card_instance_t* dmg = combat_damage_being_prevented(event);
  if (dmg && dmg->damage_source_player == player && dmg->damage_source_card == card
	  && !is_humiliated(player, card, AL_STATIC))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  if (HIWORD(inst->targets[5].player) == CARD_ID_TOGGLODYTE && !LOWORD(inst->targets[5].player))
		prevent_damage(affected_card_controller, affected_card, -1);
	}

  return 0;
}

/* Toy Boat	|3
 * Artifact Creature - Ship 3/3
 * Cumulative upkeep-Say "~" quickly. (At the beginning of your upkeep, put an age counter on ~, then sacrifice it unless you say "~" once for each age counter on it-without pausing between or fumbling it.) */

/* Urza's Hot Tub	|2
 * Artifact
 * |2, Discard a card: Search your library for a card that shares a complete word in its name with the discarded card, reveal it, put it into your hand, then shuffle your library. */

/* Water Gun Balloon Game	|2
 * Artifact
 * As ~ enters the battlefield, each player puts a pop counter on a 0.
 * Whenever a player casts a spell, move that player's pop counter up 1.
 * Whenever a player's pop counter hits 5, that player creates a 5/5 pink Giant Teddy Bear creature token and resets all pop counters to 0. */

// No Giant Teddy Bear token.  Sorry.

/* World-Bottling Kit	|5
 * Artifact
 * |5, Sacrifice ~: Choose a Magic set. Exile all permanents with that set's expansion symbol except for basic lands. */

/* City of Ass	""
 * Land
 * ~ enters the battlefield tapped.
 * |T: Add one and one-half mana of any one color. */

/* R&D's Secret Lair	""
 * Legendary Land
 * Play cards as written. Ignore all errata.
 * |T: Add |C. (This mana is still added to your mana pool.) */

// Plains, Island, Swamp, Mountain, Forest.

/* Super Secret Tech	|3
 * Artifact
 * Premium spells cost |1 less to cast.
 * Premium creatures get +1/+1. */
