#include "manalink.h"

/*********
 * utils *
 *********/

// From unglued_unhinged.c:
void get_rules_text(char* out_buf, int player, int card, int remove_reminder_text);
int has_reminder_text(int player, int card);
extern const unsigned char lc_unaccent_map[256];
int test_has_border_val(int iid, intptr_t val, int player, int card);
void make_txtfx(int player, int card, CardFunction fxfn, card_id_t marker, int val);
int txtfx(int player, int card, event_t event, card_id_t marker);
extern const int txtfx_not_found;
int words_in_name(int player, int card);

static const Watermark* watermarks = NULL;

static int
do_dialog_lots_of_choices(int player, int src_player, int src_card, const char** choices, int num_choices)
{
  // This should really be part of do_dialog()
  char buf[3000];
#define PAGE_SIZE	10
  int offset = 0;
  for (;;)
    {
      char* p = buf;
      p += sprintf(p, " (More)");
	  int i;
      for (i = 0; i < PAGE_SIZE && offset + i < num_choices; ++i)
		p += sprintf(p, "\n %s", choices[offset + i]);

      int choice = do_dialog(player, src_player, src_card, -1, -1, buf, 0);
      if (choice == 0)
		{
		  offset += PAGE_SIZE;
		  if (offset >= num_choices)
			offset = 0;
		}
      else
		return offset + choice - 1;
	}
#undef PAGE_SIZE
}

static char
choose_a_consonant_not_nrst(int player, int src_player, int src_card)
{
  const char* choices[17] = { "B","C","D","F","G","H","J","K","L","M","P","Q","V","W","X","Y","Z" };
  const int num_choices = 17;
  ASSERT(choices[16][0] == 'Z');

  int choice;
  if (IS_AI(player))
	{
	  choice = recorded_rand(player, num_choices);
	  if (ai_is_speculating != 1)
		{
		  char buf[300];
		  sprintf(buf, " %s\n", choices[choice]);
		  do_dialog(player, src_player, src_card, -1, -1, buf, 0);
		}
	  return choices[choice][0];
	}

  choice = do_dialog_lots_of_choices(player, src_player, src_card, choices, num_choices);
  return choices[choice][0];
}

static watermark_t
choose_a_watermark(int player, int src_player, int src_card)
{
  /* Assemble list of real (i.e., saturating) watermarks - basic lands' symbols, for example, aren't watermarks for
   * the purposes of watermarks-matter cards, even though they're implemented like watermarks internally */
  if (!watermarks)
	watermarks = get_watermarks();
  int idxs[256];
  int i, num_idxs = 0;
  for (i = 0; i < 255; ++i)
    if (watermarks[i].name && watermarks[i].saturation)
      idxs[num_idxs++] = i;

  if (num_idxs <= 0)
    return WMARK_NONE;

  int choice;
  if (IS_AI(player))
    {
	  choice = recorded_rand(player, num_idxs);
	  if (ai_is_speculating != 1)
		{
		  char buf[300];
		  sprintf(buf, " %s\n", watermarks[idxs[choice]].disp);
		  do_dialog(player, src_player, src_card, -1, -1, buf, 0);
		}
      return (watermark_t)(idxs[choice]);
    }

  const char* choices[num_idxs];
  for (i = 0; i < num_idxs; ++i)
	choices[i] = watermarks[idxs[i]].disp;
  choice = do_dialog_lots_of_choices(player, src_player, src_card, choices, num_idxs);
  return (watermark_t)(idxs[choice]);
}

static int fx_0(int player, int card, event_t event)
{
  // effect card that does nothing except be a place to display effect title/text
  return 0;
}

static watermark_t get_watermark_by_iid(int iid)
{
  int csvid = cards_data[iid].id;
  watermark_t wm = (watermark_t)(get_rarity(csvid)->watermark);
  if (wm == WMARK_NONE)
	return wm;

  // basic land symbols and the Conspiracy symbol aren't watermarks
  if (!watermarks)
	watermarks = get_watermarks();
  if (watermarks[wm].saturation == 0)
	wm = WMARK_NONE;
  return wm;
}

static watermark_t get_watermark(card_instance_t* inst)
{
  int iid = inst->internal_card_id;
  if (iid < 0)
	iid = inst->backup_internal_card_id;
  return get_watermark_by_iid(iid);
}

static int is_dark_outdoors(void)
{
  // arbitrarily calling this from 6:30pm to 5:30am localtime.

  int hm = localtime_hour_minute();
  int hour = HIWORD(hm);
  int minute = LOWORD(hm);
  if (hour == 5)
	return minute < 30;
  if (hour == 18)
	return minute >= 30;
  return hour < 5 || hour > 18;
}

static int test_has_watermark_val(int iid, intptr_t val, int player, int card)
{
  return get_watermark_by_iid(iid) == (watermark_t)val;
}

static int test_words_in_name_val(int iid, intptr_t val, int player, int card)
{
  return words_in_name(player, card) == val;
}

/*********
 * White *
 *********/

/* Adorable // Kitten	|W
 * Host Creature - Cat 1/1
 * When this creature enters the battlefield,
 * //
 * roll a six-sided die. You gain life equal to the result. */

/* Aerial Toastmaster	|3|W
 * Artifact Creature - Cyborg Rigger 3/2
 * Flying
 * |3|W, Sacrifice another artifact: ~ assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Amateur Auteur	|1|W => card_kami_of_ancient_law
 * Creature - Human 2/2
 * Sacrifice ~: Destroy target enchantment. */

/* By Gnome Means	|2|W
 * Enchantment
 * |1|W, Remove a counter from a permanent you control: Create a 1/1 colorless Gnome artifact creature token.
 * |1|W, Sacrifice an artifact: Choose any kind of counter a printed card refers to, then put one of that counter on target permanent. */

/* Chivalrous Chevalier	|4|W
 * Artifact Creature - Cyborg Knight 3/3
 * Flying
 * When ~ enters the battlefield, return a creature you control to its owner's hand unless you compliment an opponent. */

/* Do-It-Yourself Seraph	|4|W|W
 * Artifact Creature - Cyborg Angel 4/4
 * Flying
 * Whenever ~ attacks, you may search your library for an artifact card, exile it, then shuffle your library.
 * ~ has the text box of each card exiled with ~ in addition to its own. */

/* Gimme Five	|W
 * Instant
 * You gain 1 life for each person who high-fives you in the next thirty seconds. Each player in a silver-bordered game who high-fives you gains 1 life. (Offer high fives. Don't hit people.) */

int card_go_to_jail(int player, int card, event_t event)
{
  /* GO TO JAIL	|W
   * Enchantment
   * When ~ enters the battlefield, exile target creature an opponent controls until ~ leaves the battlefield.
   * At the beginning of the upkeep of the exiled card's owner, that player rolls two six-sided dice. If they roll doubles, sacrifice ~. */

  return_from_oblivion(player, card, event);

  etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
  if (event == EVENT_ETB_ABILITY)
	{
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_CREATURE);
	  td.allowed_controller = 1-player;
	  td.allow_cancel = 0;

	  card_instance_t* inst = get_card_instance(player, card);
	  if (can_target(&td) && new_pick_target(&td, "TARGET_CREATURE", 0, 0))
		obliviation(player, card, inst->targets[0].player, inst->targets[0].card);
	  inst->number_of_targets = 0;
	}

  if (trigger_condition == TRIGGER_UPKEEP && (event == EVENT_TRIGGER || event == EVENT_RESOLVE_TRIGGER))
	upkeep_trigger_ability(player, card, event, owner_of_obliviated_card(player, card));
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	{
	  int r[2];
	  roll_2d6(current_turn, player, card, &r[0], &r[1]);
	  if (r[0] == r[1])
		kill_card(player, card, KILL_SACRIFICE);
	}

  return global_enchantment(player, card, event);;
}

/* Half-Kitten, Half-	""
 * Creature - Cat 1/2
 * Whenever you're dealt damage,
 * Augment |2|W (|2|W, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Humming-	""
 * Creature - Bird 2/3
 * Flying
 * Whenever you attack with two or more creatures,
 * Augment |3|W (|3|W, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Jackknight	|1|W
 * Artifact Creature - Cyborg Knight 1/1
 * Whenever another artifact enters the battlefield under your control, put a +1/+1 counter on ~. If that artifact is a Contraption, ~ gains lifelink until end of turn. */

/* Knight of the Kitchen Sink A	|W|W
 * Artifact Creature - Cyborg Knight 2/2
 * First strike, protection from black borders (Nothing with a black border can block, target, deal damage to, or attach to this creature.) */

/* Knight of the Kitchen Sink B	|W|W
 * Artifact Creature - Cyborg Knight 2/2
 * First strike, protection from even collector numbers (Nothing with an even collector number can block, target, deal damage to, or attach to this creature.) */

/* Knight of the Kitchen Sink C	|W|W
 * Artifact Creature - Cyborg Knight 2/2
 * First strike, protection from loose lips (Nothing with an open mouth in its artwork can block, target, deal damage to, or attach to this creature.) */

/* Knight of the Kitchen Sink D	|W|W
 * Artifact Creature - Cyborg Knight 2/2
 * First strike, protection from odd collector numbers (Nothing with an odd collector number can block, target, deal damage to, or attach to this creature.) */

/* Knight of the Kitchen Sink E	|W|W
 * Artifact Creature - Cyborg Knight 2/2
 * First strike, protection from two-word names (Nothing with exactly two words in its name can block, target, deal damage to, or attach to this creature. Hyphenated words are one word.) */

/* Knight of the Kitchen Sink F	|W|W
 * Artifact Creature - Cyborg Knight 2/2
 * First strike, protection from watermarks (Nothing with a watermark can block, target, deal damage to, or attach to this creature.) */

int card_knight_of_the_widget(int player, int card, event_t event)
{
  /* Knight of the Widget	|2|W
   * Artifact Creature - Cyborg Knight 100/100
   * Vigilance
   * ~'s power and toughness are each equal to the number of Order of the Widget watermarks among permanents you control. */

  vigilance(player, card, event);

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(player, card) && player != -1
	  && !is_humiliated(player, card, AL_STATIC))
	{
	  int c, widgets = 0;
	  card_instance_t* inst;
	  for (c = 0; c < active_cards_count[player]; ++c)
		if ((inst = in_play(player, c))
			&& get_watermark(inst) == WMARK_ORDER_OF_THE_WIDGET
			&& is_what(player, c, TYPE_PERMANENT))
		  ++widgets;

	  set_characteristic_pt(widgets);
	}

  return 0;
}

/* Midlife Upgrade	|3|W
 * Sorcery
 * As an additional cost to cast this spell, sacrifice X Contraptions.
 * Assemble X plus one Contraptions. (To assemble a Contraption, put the top card of your Contraption deck face up onto one of your sprockets.) */

static int test_words_in_name_mod_val(int iid, intptr_t val, int player, int card)
{
  return words_in_name(player, card) % 2 == val;
}
int card_oddly_uneven(int player, int card, event_t event)
{
  /* Oddly Uneven	|3|W|W
   * Sorcery
   * Choose one -
   * * Destroy each creature with an odd number of words in its name. (Hyphenated words are one word.)
   * * Destroy each creature with an even number of words in its name. */

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  enum
  {
	CHOICE_ODD = 1,
	CHOICE_EVEN = 2
  } choice = DIALOG(player, card, event, DLG_RANDOM,
					"Odd", 1, 1,
					"Even", 1, 1);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  test_definition_t test;
	  default_test_definition(&test, TYPE_CREATURE);
	  test.special_selection_function = &test_words_in_name_mod_val;
	  test.value_for_special_selection_function = choice == CHOICE_ODD ? 1 : 0;
	  new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_DESTROY);

	  kill_card(player, card, KILL_DESTROY);
	}

  return basic_spell(player, card, event);
}

static const char* target_hasnt_reminder_text(int who_chooses, int player, int card,
											  int targeting_player, int targeting_card)
{
  return !has_reminder_text(player, card) ? NULL : "reminder text";
}
int card_old_guard(int player, int card, event_t event)
{
  /* Old Guard	|1|W
   * Artifact Creature - Cyborg Soldier 2/1
   * |W, |T: Tap target creature without reminder text. (Reminder text is still any italicized text in parentheses that explains rules you already know.) */

  if (!IS_GAA_EVENT(event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);
  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
  td.extra = target_predicate_extra(target_hasnt_reminder_text);

  if (event == EVENT_RESOLVE_ACTIVATION && valid_target(&td))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  tap_card(inst->targets[0].player, inst->targets[0].card);
	}

  return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_W(1), 0,
								   &td, "TARGET_CREATURE");
}

/* Ordinary // Pony	|2|W
 * Host Creature - Horse 2/3
 * When this creature enters the battlefield,
 * //
 * you may exile target non-Horse creature you control that wasn't put onto the battlefield with this ability this turn, then return it to the battlefield under its owner's control. */

/* Rhino-	""
 * Creature - Rhino 1/4
 * Whenever this creature blocks,
 * Augment |3|W (|3|W, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Riveting Rigger	|2|W
 * Artifact Creature - Cyborg Rigger 2/2
 * When ~ enters the battlefield, you may sacrifice another artifact. If you do, put two +1/+1 counters on ~ and it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Rules Lawyer	|3|W|W
 * Artifact Creature - Cyborg Advisor 1/1
 * State-based actions don't apply to you or other permanents you control. (You don't lose the game due to having 0 or less life or drawing from an empty library. Your creatures aren't destroyed due to damage or deathtouch and aren't put into a graveyard due to having 0 or less toughness. Your planeswalkers aren't put into a graveyard if they have 0 loyalty. You don't put a legendary permanent into a graveyard if you control two with the same name. Counters aren't removed from your permanents due to game rules. Permanents you control attached or combined illegally remain on the battlefield. For complete rules and regulations, see rule 704.) */

/* Sacrifice Play	|2|W
 * Instant
 * A person outside the game chooses an attacking or blocking creature target opponent controls. That player sacrifices that creature. */

/* Shaggy // Camel	|3|W
 * Host Creature - Camel 3/3
 * When this creature enters the battlefield,
 * //
 * creatures you control get +1/+1 until end of turn. */

/* Side Quest	|W
 * Sorcery
 * Target player in a silver-bordered game you can see from your seat gains control of target creature you control until your next turn. At the beginning of your next upkeep, put two +1/+1 counters on that creature. (A creature is on the battlefield of only the game its controller is playing.) */

/* Success!	|W
 * Instant
 * Target creature gets +2/+2 until end of turn. If it's a host or has augment, it gains lifelink until end of turn. */

/* Teacher's Pet	|1|W
 * Creature - Cat Bird Scientist 2/1
 * |2|W, Sacrifice ~: Search your library for a card with augment, combine it with target host you control, then shuffle your library. */

/********
 * Blue *
 ********/

/* Animate Library	|4|U|U
 * Enchantment - Aura
 * Enchant your library
 * Enchanted library is an artifact creature on the battlefield with power and toughness each equal to the number of cards in it. It's still a library.
 * If enchanted library would leave the battlefield, exile ~ instead. */

/* Blurry Beeble	|U
 * Artifact Creature - Cyborg Beeble 1/1
 * Blurry (This creature can be blocked only if defending player was wearing glasses as it was cast.)
 * Whenever ~ deals combat damage to a player, you may draw a card. If you do, discard a card. */

/* Chipper Chopper	|3|U
 * Artifact Creature - Cyborg Rigger 1/1
 * Flying
 * When ~ enters the battlefield, you may sacrifice another artifact. If you do, put two +1/+1 counters on ~ and it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Clocknapper	|3|U|U
 * Creature - Human Spy 2/2
 * When ~ enters the battlefield, choose beginning phase, precombat main phase, combat phase, postcombat main phase, or ending phase. Steal that phase from target player during their next turn. (That phase occurs as though it's your turn instead.) */

/* Crafty // Octopus	|2|U
 * Host Creature - Octopus Rigger 1/3
 * When this creature enters the battlefield,
 * //
 * this creature assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

int card_crow_storm(int player, int card, event_t event)
{
  /* Crow Storm	|2|U
   * Sorcery
   * Create a 1/2 |Sblue Bird creature token with flying named Storm Crow.
   * Storm (When you cast this spell, copy it for each spell cast before it this turn.) */

  if (event == EVENT_QUERY){ return attacking_card == QUERY_STORM; }
  if (event == EVENT_RESOLVE_SPELL)
  {
    generate_token_by_id(player, card, CARD_ID_STORM_CROW);
    kill_card(player, card, KILL_DESTROY);
  }
  return basic_spell(player, card, event);
}

/* Defective Detective	|2|U
 * Creature - Human Spy 2/1
 * ~ can't be blocked.
 * When ~ enters the battlefield, a person outside the game looks at target opponent's hand and chooses a card from it. That player reveals that card. */

/* Five-Finger Discount	|4|U|U
 * Sorcery
 * Put target nonland permanent into your hand. You may spend mana as though it were mana of any color the next time you cast that card. */

/* Graveyard Busybody	|4|U|U
 * Creature - Human Spy 100/100
 * All graveyards are also your graveyards.
 * ~'s power and toughness are each equal to the number of cards with flavor text in your graveyards. */

/* Half-Shark, Half-	""
 * Creature - Fish 3/3
 * At the beginning of your upkeep,
 * Augment |5|U (|5|U, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Incite Insight	|X|U|U
 * Sorcery
 * Assemble X Contraptions. (To assemble a Contraption, put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Kindly Cognician	|1|U
 * Artifact Creature - Cyborg Artificer 1/3
 * Spells you cast that refer to artifacts or Contraptions in their rules text cost |1 less to cast. */

/* Magic Word	|2|U
 * Enchantment - Aura
 * Enchant creature
 * As ~ enters the battlefield, choose a word.
 * Whisper the chosen word: Tap enchanted creature. */

/* Mer // Man	|4|U
 * Host Creature - Human Fish 3/3
 * When this creature enters the battlefield,
 * //
 * you may draw a card. */

/* More or Less	|U
 * Instant
 * Add or subtract 1 or one from a number or number word on target spell or permanent until end of turn. */

/* Novellamental	|1|U => card_skywinder_drake
 * Creature - Elemental 2/1
 * Flying
 * ~ can block only creatures with flying. */

/* Numbing // Jellyfish	|3|U
 * Host Creature - Jellyfish 2/3
 * When this creature enters the battlefield,
 * //
 * roll a six-sided die. Target player puts the top X cards of their library into their graveyard, where X is the result. */

/* S.N.E.A.K. Dispatcher	|1|U
 * Creature - Human Spy 2/1
 * |2|U, |T: Look at the top card of target player's library. If it has an Agents of S.N.E.A.K. watermark, you may reveal it and put it into your hand. Otherwise, put it on the top or bottom of its owner's library. */

/* Socketed Sprocketer	|U
 * Artifact Creature - Cyborg Knight 1/1
 * |T: Uninstall all results from ~, then roll a six-sided die. Install the result on ~. (Put the die on this card.)
 * You may uninstall a result from ~ to use it for a die you rolled.
 * Uninstall a 6 from ~: Draw a card. */

/* Spell Suck	|2|U|U
 * Instant
 * Counter target spell, then assemble a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Spy Eye	|2|U|U
 * Creature - Eye Spy 1/3
 * Flying
 * Whenever ~ deals combat damage to a player, you may draw a card from that player's library. */

/* Suspicious Nanny	|4|U
 * Creature - Human Spy Rigger 3/4
 * Whenever ~ deals combat damage to a player, it reassembles target Contraption that player controls. (Gain control of it and move it onto one of your sprockets.) */

int card_time_out(int player, int card, event_t event)
{
  /* Time Out	|4|U
   * Instant
   * Roll a six-sided die. Put target nonland permanent into its owner's library just beneath the top X cards of that library, where X is the result. */

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);
		  int x = roll_d6t(player, player, card, inst->targets[0].player, inst->targets[0].card);
		  put_permanent_under_the_first_x_card_of_its_owners_library(inst->targets[0].player, inst->targets[0].card,
																	 x);
		}
	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

/* Very Cryptic Command A	|1|U|U|U
 * Instant
 * Choose two -
 * * Switch target creature's power and toughness until end of turn.
 * * Target creature can't be blocked this turn.
 * * Draw a card. If that card's art is by Wayne England, you may reveal it and draw another card.
 * * Assemble a Contraption. */

int card_very_cryptic_command_b(int player, int card, event_t event)
{
  /* Very Cryptic Command B	|1|U|U|U
   * Instant
   * Choose two -
   * * Untap two target permanents.
   * * Tap each permanent target player controls with exactly one word in its name.
   * * Discard all the cards in your hand, then draw that many cards.
   * * Return target instant or sorcery card from your graveyard to your hand. */

  // the boilerplate, it burrrns

  if (!IS_CASTING(player, card, event))
	return 0;

  target_definition_t td_permanent;
  default_target_definition(player, card, &td_permanent, TYPE_PERMANENT);
  td_permanent.preferred_controller = player;
  int can_untap = target_available(player, card, &td_permanent) >= 2;

  target_definition_t td_player;
  default_target_definition(player, card, &td_player, 0);
  td_player.zone = TARGET_ZONE_PLAYERS;
  int can_tap = can_target(&td_player);

  test_definition_t test_instant_sorcery;
  new_default_test_definition(&test_instant_sorcery, TYPE_SPELL, "Select target instant or sorcery card.");
  int can_raise = new_special_count_grave(player, &test_instant_sorcery) > 0 && !graveyard_has_shroud(player);

  typedef enum
  {
	CHOICE_UNTAP = 1,
	CHOICE_TAP = 2,
	CHOICE_DISCARD_DRAW = 3,
	CHOICE_RAISE = 4
  } CommandChoices;

  CommandChoices choices[2];
  choices[0] = DIALOG(player, card, event,
					  DLG_CHOOSE_TWO(&choices[1]), DLG_SORT_RESULTS, DLG_RANDOM,
					  "Untap",				can_untap,	1,
					  "Tap",				can_tap,	1,
					  "Discard, draw",		1,			1,
					  "Graveyard to hand",	can_raise,	1);

  if (event == EVENT_CAN_CAST)
	return choices[0] != 0;

  card_instance_t* inst = get_card_instance(player, card);
  if (event == EVENT_CAST_SPELL && affect_me(player, card))
	{
	  inst->number_of_targets = 0;
	  int choice, tgt = 0;
	  for (choice = 0; choice < 2 && cancel != 1; ++choice)
		switch (choices[choice])
		  {
			case CHOICE_UNTAP:
			  // pick_up_to_n_targets() forces a start at targets[0]; fortunately, that's always the right place
			  pick_up_to_n_targets(&td_permanent, "TARGET_PERMANENT", 2);
			  tgt += 2;
			  break;

			case CHOICE_TAP:
			  new_pick_target(&td_player, "TARGET_PLAYER", tgt++, 1);
			  break;

			case CHOICE_DISCARD_DRAW:
			  break;

			case CHOICE_RAISE:
			  select_target_from_grave_source(player, card, player, 0, AI_MAX_CMC, &test_instant_sorcery, tgt++);
			  break;
		  }
	}

  if (event == EVENT_RESOLVE_SPELL)
	{
	  // only one non-targeted choice, so at least one target must be valid
	  int choice, tgt = 0, valid_tgts = 0, i;
	  for (choice = 0; choice < 2; ++choice)
		switch (choices[choice])
		  {
			case CHOICE_UNTAP:
			  for (i = 0; i < 2; ++i)
				if (validate_target(player, card, &td_permanent, tgt))
				  ++valid_tgts;
				else
				  inst->targets[tgt + i].player = -1;
			  tgt += 2;
			  break;

			case CHOICE_TAP:
			  if (validate_target(player, card, &td_player, tgt))
				++valid_tgts;
			  else
				inst->targets[tgt].player = -1;
			  ++tgt;
			  break;

			case CHOICE_DISCARD_DRAW:
			  break;

			case CHOICE_RAISE:
			  if (validate_target_from_grave_source(player, card, player, tgt) >= 0)
				++valid_tgts;
			  else
				inst->targets[tgt].player = -1;
			  ++tgt;
			  break;
		  }

	  if (valid_tgts < 1)
		cancel = 1;
	  else
		for (choice = tgt = 0; choice < 2; ++choice)
		  switch (choices[choice])
			{
			  case CHOICE_UNTAP:
				for (i = 0; i < 2; ++i)
				  if (inst->targets[tgt + i].player >= 0)
					untap_card(inst->targets[tgt + i].player, inst->targets[tgt + i].card);
				tgt += 2;
				break;

			  case CHOICE_TAP:
				if (inst->targets[tgt].player >= 0)
				  {
					test_definition_t test;
					default_test_definition(&test, TYPE_PERMANENT);
					test.special_selection_function = &test_words_in_name_val;
					test.value_for_special_selection_function = 1;
					new_manipulate_all(player, card, inst->targets[tgt].player, &test, ACT_TAP);
				  }
				++tgt;
				break;

			  case CHOICE_DISCARD_DRAW:
				i = hand_count[player];
				discard_all(player);
				draw_cards(player, i);
				break;

			  case CHOICE_RAISE:
				if (inst->targets[tgt].player >= 0)
				  {
					// re-validate, in case one of the other modes caused its position to change
					int pos = validate_target_from_grave_source(player, card, player, tgt);
					if (pos >= 0)
					  from_grave_to_hand(player, pos, 0);
				  }
				++tgt;
				break;
			}

	  kill_card(player, card, KILL_DESTROY);
	}

  return 0;
}

/* Very Cryptic Command C	|1|U|U|U
 * Instant
 * Choose two -
 * * Draw a card from an opponent's library.
 * * Copy target instant or sorcery spell. You may choose new targets for the copy.
 * * Until end of turn, target creature loses all abilities and becomes a |Sblue Frog with base power and toughness 1/1.
 * * Create a 1/1 colorless Gnome artifact creature token. */

/* Very Cryptic Command D	|1|U|U|U
 * Instant
 * Choose two -
 * * Return target permanent to its controller's hand.
 * * Draw two cards, then discard a card.
 * * Change the target of target spell with a single target.
 * * Turn over target nontoken creature. */

const char* target_has_black_border(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
  return get_border_color(get_id(player, card)) == BORDER_BLACK ? NULL : "black-bordered";
}
static int test_has_any_watermark(int iid, intptr_t val, int player, int card)
{
  return get_watermark(get_card_instance(player, card)) != WMARK_NONE;
}
int card_very_cryptic_command_e(int player, int card, event_t event)
{
  /* Very Cryptic Command E	|1|U|U|U
   * Instant
   * Choose two -
   * * Counter target black-bordered spell.
   * * Return target creature to its owner's hand.
   * * Untap each permanent you control with a watermark.
   * * Roll two six-sided dice. Target player mills X cards, where X is the total of those results. */

  // the boilerplate, it stilllll burns

  if (!IS_CASTING(player, card, event))
	return 0;

  target_definition_t td_spell;
  counterspell_target_definition(player, card, &td_spell, 0);
  td_spell.special = TARGET_SPECIAL_EXTRA_FUNCTION;
  td_spell.extra = target_predicate_extra(target_has_black_border);
  int can_counter = counterspell(player, card, EVENT_CAN_CAST, &td_spell, -1);

  target_definition_t td_creature;
  default_target_definition(player, card, &td_creature, TYPE_CREATURE);
  int can_bounce = can_target(&td_creature);

  target_definition_t td_player;
  default_target_definition(player, card, &td_player, 0);
  td_player.zone = TARGET_ZONE_PLAYERS;
  int can_mill = can_target(&td_player);

  typedef enum
  {
	CHOICE_COUNTER = 1,
	CHOICE_BOUNCE = 2,
	CHOICE_UNTAP = 3,
	CHOICE_MILL = 4
  } CommandChoices;

  CommandChoices choices[2];
  choices[0] = DIALOG(player, card, event,
					  DLG_CHOOSE_TWO(&choices[1]), DLG_SORT_RESULTS, DLG_RANDOM,
					  "Counter spell",		can_counter,	1,
					  "Creature to hand",	can_bounce,		1,
					  "Untap permanents",	1,				1,
					  "Mill",				can_mill,		1);

  if (event == EVENT_CAN_CAST)
	return choices[0] <= 0 ? 0 : can_counter ? 99 : 1;

  card_instance_t* inst = get_card_instance(player, card);
  if (event == EVENT_CAST_SPELL && affect_me(player, card))
	{
	  if (player == AI)
		ai_modifier -= 84;

	  inst->number_of_targets = 0;
	  int choice, tgt = 0;
	  for (choice = 0; choice < 2 && cancel != 1; ++choice)
		switch (choices[choice])
		  {
			case CHOICE_COUNTER:
			  counterspell(player, card, event, &td_spell, tgt++);
			  break;

			case CHOICE_BOUNCE:
			  new_pick_target(&td_creature, "TARGET_CREATURE", tgt++, 1);
			  break;

			case CHOICE_UNTAP:
			  break;

			case CHOICE_MILL:
			  new_pick_target(&td_player, "TARGET_PLAYER", tgt++, 1);
			  break;
		  }
	}

  if (event == EVENT_RESOLVE_SPELL)
	{
	  // only one non-targeted choice, so at least one target must be valid
	  int choice, tgt = 0, valid_tgts = 0;
	  for (choice = 0; choice < 2; ++choice)
		switch (choices[choice])
		  {
			case CHOICE_COUNTER:
			  if (counterspell_validate(player, card, &td_spell, tgt))
				++valid_tgts;
			  else
				inst->targets[tgt].player = -1;
			  ++tgt;
			  break;

			case CHOICE_BOUNCE:
			  if (validate_target(player, card, &td_creature, tgt))
				++valid_tgts;
			  else
				inst->targets[tgt].player = -1;
			  ++tgt;
			  break;

			case CHOICE_UNTAP:
			  break;

			case CHOICE_MILL:
			  if (validate_target(player, card, &td_player, tgt))
				++valid_tgts;
			  else
				inst->targets[tgt].player = -1;
			  ++tgt;
			  break;
		  }

	  if (valid_tgts < 1)
		cancel = 1;
	  else
		for (choice = tgt = 0; choice < 2; ++choice)
		  switch (choices[choice])
			{
			  case CHOICE_COUNTER:
				if (inst->targets[tgt].player >= 0)
				  real_counter_a_spell(player, card, inst->targets[tgt].player, inst->targets[tgt].card);
				++tgt;
				break;

			  case CHOICE_BOUNCE:
				if (inst->targets[tgt].player >= 0)
				  bounce_permanent(inst->targets[tgt].player, inst->targets[tgt].card);
				++tgt;
				break;

			  case CHOICE_UNTAP:
				{
				  test_definition_t test;
				  default_test_definition(&test, TYPE_PERMANENT);
				  test.special_selection_function = &test_has_any_watermark;
				  new_manipulate_all(player, card, player, &test, ACT_UNTAP);
				}
				break;

			  case CHOICE_MILL:
				{
				  // correct to roll even if target is invalid
				  int tot = roll_xd6t(player, 2, player, card, inst->targets[tgt].player, -1);
				  if (inst->targets[tgt].player >= 0)
					mill(inst->targets[tgt].player, tot);
				  ++tgt;
				}
				break;
			}

	  kill_card(player, card, KILL_DESTROY);
	}

  return 0;
}

/* Very Cryptic Command F	|1|U|U|U
 * Instant
 * Choose two -
 * * Scry 3.
 * * Create a 2/2 |Sblack Rogue creature token with menace.
 * * Add or subtract 1 or one from a number or number word on target spell or permanent until end of turn.
 * * Return all artifacts target player controls to their owner's hand. */

/* Wall of Fortune	|1|U
 * Artifact Creature - Wall 0/4
 * Defender
 * You may tap an untapped Wall you control to have any player reroll a die that player rolled. */

/*********
 * Black *
 ********/

/* Big Boa // Constrictor	|3|B
 * Host Creature - Snake 1/2
 * When this creature enters the battlefield,
 * //
 * roll a six-sided die. Target opponent loses life equal to the result. */

int card_capital_offense(int player, int card, event_t event)
{
  /* capital offense	|2|B|B
   * instant
   * target creature gets -x/-x until end of turn, where x is the number of times a capital letter appears in its rules text. (ignore reminder text and flavor text.) */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_CREATURE);
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);
		  char rules[3000];
		  get_rules_text(rules, inst->targets[0].player, inst->targets[0].card, 1);

		  /* No non-ascii capital letter currently appears in a card's rules text, unless you count (R) in
		   * Bureaucracy; The Ultimate Nightmare of Wizards of the Coast; Grimlock, Dinobot Leader; or Nerf War.  I'm
		   * arbitrarily calling that "not a letter". */
		  const char* p;
		  int x = 0;
		  for (p = rules; *p; ++p)
			if (*p >= 'A' && *p <= 'Z')
			  ++x;

		  if (x > 0)
			pump_until_eot(player, card, inst->targets[0].player, inst->targets[0].card, -x, -x);
		}
	  kill_card(player, card, KILL_DESTROY);
	  return 0;	// don't use vanilla_instant_pump's resolution
	}

  // -1/-1 is an arbitrary guess for the combat AI.
  return vanilla_instant_pump(player, card, event, ANYBODY, 1-player, -1, -1, 0, 0);
}

/* Dirty // Rat	|1|B
 * Host Creature - Rat 1/1
 * When this creature enters the battlefield,
 * //
 * target opponent discards a card. */

/* Extremely Slow Zombie	|1|B
 * Creature - Zombie 3/3
 * Last strike (This creature deals combat damage after creatures without last strike.) */

/* Finders, Keepers	|5|B
 * Sorcery
 * Destroy target creature, then assemble a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Hangman	|B
 * Creature - Human Villain 1/1
 * As ~ enters the battlefield, secretly note a word with six to eight letters.
 * |1: Target player who doesn't control ~ guesses the noted word or an unguessed letter in that word. If they guess wrong, put a +1/+1 counter on ~. Any player may activate this ability.
 * When a player guesses the noted word or all of its letters, sacrifice ~. */

/* Hazmat Suit (Used)	|3|B
 * Enchantment - Aura
 * Enchant creature
 * Enchanted creature gets +2/+1 and has menace.
 * Whenever a player's skin or fingernail touches enchanted creature, that player loses 2 life. */

/* Hoisted Hireling	|2|B
 * Creature - Zombie 2/1
 * ~ has flying as long as it's being held above the battlefield. */

int card_inhumaniac(int player, int card, event_t event)
{
  /* Inhumaniac	|1|B
   * Creature - Brainiac 1/1
   * At the beginning of your upkeep, roll a six-sided die. On a 3 or 4, put a +1/+1 counter on ~. On a 5 or higher, put two +1/+1 counters on it. On a 1, remove all +1/+1 counters from ~. */

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	{
	  int r = roll_d6(player, player, card);
	  if (r == 3 || r == 4)
		add_1_1_counter(player, card, player, card);
	  if (r >= 5)
		add_1_1_counters(player, card, player, card, 2);
	  if (r == 1)
		remove_all_counters(player, card, player, card, COUNTER_P1_P1);
	}

  return 0;
}

/* Masterful Ninja	|2|B
 * Creature - Troll Ninja 1/1
 * Haste
 * Reveal ~ from your hand: ~ is on the battlefield and in your hand until end of turn.
 * |1|B: ~ gets +1/+1 until end of turn. */

/* Ninja	""
 * Creature - Ninja 1/0
 * You may activate ~'s augment ability any time you could cast an instant.
 * Whenever this creature deals combat damage to a player,
 * Augment |2|B (|2|B, Reveal this card from your hand: Combine it with target host. Augment only as-oh, nevermind.) */

int card_old_fashioned_vampire(int player, int card, event_t event)
{
  /* Old-Fashioned Vampire	|3|B|B
   * Creature - Vampyre 3/3
   * Flying
   * ~ gets +2/+2 and has deathtouch as long as it's dark outdoors. */

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS || event == EVENT_ABILITIES)
	  && is_dark_outdoors() && !is_humiliated(player, card, AL_STATIC))
	{
	  if (event == EVENT_ABILITIES)
		deathtouch(player, card, event);
	  else
		event_result += 2;
	}

  return 0;
}

/* Over My Dead Bodies	|4|B|B
 * Enchantment
 * Creature cards in graveyards can attack and block as though they were on the battlefield, can block or be blocked only by creature cards in graveyards, are Zombies in addition to their other types, and have undeathtouch. (If they would deal damage to a creature card, exile that creature card instead.)
 * Creature cards in your graveyard have haste. */

/* Overt Operative	|3|B
 * Creature - Human Ninja Rigger 2/3
 * Menace
 * Whenever ~ deals combat damage to a player, it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

static const char* target_has_league_watermark(int who_chooses, int player, int card,
											   int targeting_player, int targeting_card)
{
  return get_watermark(get_card_instance(player, card)) == WMARK_LEAGUE_OF_DASTARDLY_DOOM ? NULL : "watermark";
}
int card_rumors_of_my_death(int player, int card, event_t event)
{
  /* "Rumors of My Death . . ."	|2|B
   * Enchantment
   * |3|B, Exile a permanent you control with a League of Dastardly Doom watermark: Return a permanent card with a League of Dastardly Doom watermark from your graveyard to the battlefield. */

  /* generic_activated_ability() is both monolithic and *still* inadequate - no option for an "exile a permanent" cost
   * (or even the more-common "sacrifice a permanent" other than "sacrifice a creature"!) and no room in its interface
   * to add one.  No provision to target cards in a graveyard, either.  So here it's a glorified mana charger. */

  if (!IS_GAA_EVENT(event))
	return global_enchantment(player, card, event);

  target_definition_t td;
  base_target_definition(player, card, &td, TYPE_PERMANENT);
  td.allowed_controller = td.preferred_controller = player;
  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
  td.extra = target_predicate_extra(target_has_league_watermark);

  test_definition_t test;
  new_default_test_definition(&test, TYPE_PERMANENT,
							  "Select target permanent card with a League of Dastardly Doom watermark.");
  test.special_selection_function = &test_has_watermark_val;
  test.value_for_special_selection_function = WMARK_LEAGUE_OF_DASTARDLY_DOOM;

  if (event == EVENT_CAN_ACTIVATE)
	// At least we can use it to check for the existence of the exilee here.
	return (generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XB(3, 1), 0, &td, NULL)
			&& new_special_count_grave(player, &test) > 0	// new *and* special!
			&& !graveyard_has_shroud(player));

  if (event == EVENT_ACTIVATE)
	{
	  generic_activated_ability(player, card, event, 0, MANACOST_XB(3, 1), 0, NULL, NULL);
	  if (cancel == 1)
		return 0;

	  target_t sel;
	  if (!select_target(player, card-1000, &td,
						 "Select a permanent you control with a League of Dastardly Doom watermark.", &sel))
		{
		  cancel = 1;
		  return 0;
		}

	  select_target_from_grave_source(player, card, player, 0, AI_MAX_CMC, &test, 0);
	  if (cancel == 1)
		return 0;

	  kill_card(sel.player, sel.card, KILL_EXILE);
	}

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  int pos = validate_target_from_grave_source(player, card, player, 0);
	  if (pos < 0)
		cancel = 1;
	  else
		reanimate_permanent(player, card, player, pos, REANIMATE_DEFAULT);
	}

  return 0;
}

/* Skull Saucer	|4|B|B
 * Creature - Zombie Head 4/1
 * Flying
 * When ~ enters the battlefield, destroy target creature and put your head on the table. Sacrifice ~ when your head stops touching the table. */

int card_sly_spy_a(int player, int card, event_t event)
{
  /* Sly Spy A	|2|B
   * Creature - Human Spy 2/2
   * Whenever Sly Spy deals combat damage to a player, that player reveals their hand. You choose a card from it with the longest name. That player discards that card. */

  if (damage_dealt_by_me(player, card, event,
						 DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_MUST_BE_COMBAT_DAMAGE))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int times_damaged[2] = { BYTE0(inst->targets[1].player), BYTE1(inst->targets[1].player) };
	  inst->targets[1].player = 0;
	  APNAP(p,
			int i;
			for (i = 0; i < times_damaged[p]; ++i)
			  {
				// find longest name in p's hand
				int c, l, max_len = -1;
				for (c = 0; c < active_cards_count[p]; ++c)
				  if (in_hand(p, c))
					{
					  l = words_in_name(p, c);
					  if (l > max_len)
						max_len = l;
					}

				if (max_len >= 0)
				  {
					ec_definition_t ec;
					default_ec_definition(p, player, &ec);
					ec.effect = EC_DISCARD;

					test_definition_t test;
					new_default_test_definition(&test, TYPE_ANY, "");
					test.special_selection_function = &test_words_in_name_val;
					test.value_for_special_selection_function = max_len;
					sprintf(test.message, "Select a card with %d word%s in its name.",
							max_len, max_len == 1 ? "" : "s");

					new_effect_coercion(&ec, &test);
				  }
			  });
	}

  return 0;
}

/* Sly Spy B	|2|B
 * Creature - Human Spy 2/2
 * Whenever Sly Spy deals combat damage to a player, you may destroy target creature facing left in its art. (Creatures without faces don't face anywhere.) */

/* Sly Spy C	|2|B
 * Creature - Human Spy 2/2
 * Whenever Sly Spy deals combat damage to a player, that player loses a finger until Sly Spy leaves the battlefield. (The finger is chosen by its owner and can't roll dice or touch cards.) */

/* Sly Spy D	|2|B
 * Creature - Human Spy 2/2
 * Whenever Sly Spy deals combat damage to a player, you may destroy target creature facing right in its art. (Creatures without faces don't face anywhere.) */

/* Sly Spy E	|2|B
 * Creature - Human Spy 2/2
 * Whenever Sly Spy deals combat damage to a player, that player reveals the top card of their library. Put that card into your hand and you lose life equal to its converted mana cost. */

int card_sly_spy_f(int player, int card, event_t event)
{
  /* Sly Spy F	|2|B
   * Creature - Human Spy 2/2
   * Whenever Sly Spy deals combat damage to a player, roll a six-sided die. That player loses life equal to the result. */

  if (damage_dealt_by_me(player, card, event,
						 DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_MUST_BE_COMBAT_DAMAGE))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int times_damaged[2] = { BYTE0(inst->targets[1].player), BYTE1(inst->targets[1].player) };
	  inst->targets[1].player = 0;
	  APNAP(p,
			int i;
			for (i = 0; i < times_damaged[p]; ++i)
			  lose_life(p, roll_d6t(player, player, card, p, -1)));
	}

  return 0;
}

/* Snickering Squirrel	|B
 * Creature - Squirrel Advisor 1/1
 * You may tap ~ to increase the result of a die any player rolled by 1. */

static int test_has_been_banned_or_restricted(int iid, intptr_t val, int player, int card)
{
  return !!(cards_ptr[cards_data[iid].id]->flags & CPF_EVER_BANNED_OR_RESTRICTED);
}
int card_spike_tournament_grinder(int player, int card, event_t event)
{
  /* Spike, Tournament Grinder	|2|PB|PB
   * Legendary Creature - Human Gamer 1/1
   * |PB|PB|PB|PB: Reveal a card you own from outside the game that has been banned or restricted in a Constructed format and put it into your hand. */

  phyrexian_casting_costs(player, card, event, MANACOST_XB(2, 2), 0);

  if (event == EVENT_CAN_ACTIVATE
	  && has_phyrexian_mana_for_activated_ability(player, card, MANACOST_B(4)))
	return generic_activated_ability(player, card, event, GAA_DO_NOT_RECALCULATE_ACTIVATION_COST, MANACOST0,
									 0, NULL, NULL);

  if (event == EVENT_ACTIVATE
	  && charge_phyrexian_mana_for_activated_ability(player, card, MANACOST_B(4)))
	return generic_activated_ability(player, card, event, GAA_DO_NOT_RECALCULATE_ACTIVATION_COST, MANACOST0,
									 0, NULL, NULL);

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_ANY,
								  "Select a card that has been banned or restricted in a Constructed format.");
	  test.special_selection_function = &test_has_been_banned_or_restricted;
	  generic_wish_effect(player, card, &test, CARD_ID_CONTRACT_FROM_BELOW);
	}

  return 0;
}

int card_squirrel_powered_scheme(int player, int card, event_t event)
{
  /* Squirrel-Powered Scheme	|2|B
   * Enchantment
   * Increase the result of each die you roll by 2. */

  if (event == EVENT_STATIC_EFFECTS && !is_humiliated(player, card, AL_STATIC))
	add_to_die_rolls[player] += 2;
  return 0;
}

/* Steady-Handed Mook	|2|B
 * Creature - Human Rigger 1/1
 * Deathtouch
 * When ~ enters the battlefield, it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Stinging // Scorpion	|4|B
 * Host Creature - Scorpion 3/2
 * When this creature enters the battlefield,
 * //
 * target creature an opponent controls gets -1/-1 until end of turn. */

/* Subcontract	|B
 * Sorcery
 * A person outside the game looks at target opponent's hand and chooses a nonland card from it. That player discards that card. */

/* Summon the Pack	|7|B
 * Sorcery
 * Open a sealed Magic booster pack, reveal the cards, and put all creature cards revealed this way onto the battlefield under your control. They're Zombies in addition to their other types. (Remove those cards from your deck before beginning a new game.) */

/* Zombified	""
 * Creature - Zombie 2/2
 * |4|B: Combine ~ from your graveyard with target host.
 * |2|B, Exile a creature card from your graveyard:
 * Augment |4|B (|4|B, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/*******
 * Red *
 *******/

/* The Big Idea	|4|R|R
 * Legendary Creature - Brainiac Villain 4/4
 * |2|BR|BR, |T: Roll a six-sided die. Create a number of 1/1 |Sred Brainiac creature tokens equal to the result.
 * Tap three untapped Brainiacs you control: The next time you would roll a six-sided die, instead roll two six-sided dice and use the total of those results. */

int card_box_of_free_range_goblins(int player, int card, event_t event)
{
  /* Box of Free-Range Goblins	|4|R|R
   * Sorcery
   * Roll a six-sided die. Create a number of 1/1 |Sred Goblin creature tokens equal to the result. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  generate_tokens_by_id(player, card, CARD_ID_GOBLIN, roll_d6(player, player, card));
	  kill_card(player, card, KILL_DESTROY);
	}

  return basic_spell(player, card, event);
}

/* Bumbling // Pangolin	|3|R
 * Host Creature - Pangolin Beast 2/2
 * When this creature enters the battlefield,
 * //
 * you may destroy target artifact. */

/* Common // Iguana	|1|R
 * Host Creature - Lizard 1/3
 * When this creature enters the battlefield,
 * //
 * you may discard a card. If you do, draw a card. */

/* The Countdown Is at One	|3|R|R
 * Sorcery
 * Players play a Magic subgame, starting at 1 life and using their libraries as their decks. For the rest of the main game, if a source would deal damage to a player who didn't win the subgame, it deals double that damage to that player instead. */

/* Feisty // Stegosaurus	|4|R
 * Host Creature - Dinosaur 2/1
 * When this creature enters the battlefield,
 * //
 * roll a six-sided die. This creature deals damage equal to the result to target creature an opponent controls. */

/* Garbage Elemental A	|4|R
 * Creature - Elemental 2/4
 * Frenzy 2 (Whenever this creature attacks and isn't blocked, it gets +2/+0 until end of turn.)
 * Garbage Elemental can't be blocked by wordy creatures. (A creature is wordy if it has four or more lines of rules text.) */

/* Garbage Elemental B	|4|R
 * Creature - Elemental Rigger 3/1
 * When Garbage Elemental enters the battlefield, it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.)
 * Undying (When this creature dies, if it had no +1/+1 counters on it, return it to the battlefield under its owner's control with a +1/+1 counter on it.) */

int card_garbage_elemental_c(int player, int card, event_t event)
{
  /* Garbage Elemental C	|4|R
   * Creature - Elemental 3/2
   * Battle cry
   * When Garbage Elemental enters the battlefield, roll two six-sided dice. Create a number of 1/1 |Sred Goblin creature tokens equal to the difference between those results. */

  battle_cry(player, card, event);

  etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
  if (event == EVENT_ETB_ABILITY)
	generate_tokens_by_id(player, card, CARD_ID_GOBLIN, roll_2d6_difference(player, player, card));
  return 0;
}

int card_garbage_elemental_d(int player, int card, event_t event)
{
  /* Garbage Elemental D	|4|R
   * Creature - Elemental 3/3
   * Cascade
   * When Garbage Elemental enters the battlefield, roll a six-sided die. Garbage Elemental deals damage equal to the result to target opponent or planeswalker. */

  cascade(player, card, event);

  etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
  if (event == EVENT_ETB_ABILITY)
	{
	  target_definition_t td;
	  opponent_or_pw_target_definition(player, card, &td);

	  default_target_definition(player, card, &td, TYPE_CREATURE);
	  td.allowed_controller = 1-player;
	  td.allow_cancel = 0;

	  card_instance_t* inst = get_card_instance(player, card);
	  if (can_target(&td) && new_pick_target(&td, "TARGET_CREATURE", 0, 0))
		{
		  int r = roll_d6t(player, player, card, inst->targets[0].player, inst->targets[0].card);
		  damage_creature(inst->targets[0].player, inst->targets[0].card, r, player, card);
		}
	  inst->number_of_targets = 0;
	}

  return 0;
}

/* Garbage Elemental E	|4|R
 * Creature - Elemental 4/3
 * Unleash (You may have this creature enter the battlefield with a +1/+1 counter on it. It can't block as long as it has a +1/+1 counter on it.)
 * Each creature you control with any kind of counter on it has art menace. (They can't be blocked except by creatures with two or more visible figures in their art.) */

/* Garbage Elemental F	|4|R
 * Creature - Elemental 6/5
 * Last strike (This creature deals combat damage after creatures without last strike.)
 * Battalion - Whenever Garbage Elemental and at least two other creatures attack, target creature can't block this turn. */

/* Goblin Haberdasher	|2|R
 * Creature - Goblin Hatificer 2/2
 * Menace (This creature can't be blocked except by two or more creatures.)
 * Other creatures you control wearing hats in their art have menace. */

/* Half-Orc, Half-	""
 * Creature - Orc Warrior 3/1
 * Trample
 * At the beginning of each end step, if an opponent was dealt damage this turn,
 * Augment |1|R|R (|1|R|R, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

int card_hammer_helper(int player, int card, event_t event)
{
  /* Hammer Helper	|3|R
   * Sorcery
   * Gain control of target creature until end of turn. Untap that creature and roll a six-sided die. Until end of turn, it gains haste and gets +X/+0, where X is the result. */

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (valid_target(&td))
		{
		  card_instance_t* inst = get_card_instance(player, card);
		  int x = roll_d6t(player, player, card, inst->targets[0].player, inst->targets[0].card);
		  effect_act_of_treason_and_modify_pt_or_abilities(player, card,
														   inst->targets[0].player, inst->targets[0].card,
														   x, 0, 0, 0);
		}
	  kill_card(player, card, KILL_DESTROY);
	  return 0;
	}

  return aot_like_spell(player, card, event, &td, "TARGET_CREATURE", 0);
}

/* Hammer Jammer	|3|R
 * Creature - Goblin Warrior 0/0
 * As ~ enters the battlefield, roll a six-sided die. ~ enters the battlefield with a number of +1/+1 counters on it equal to the result.
 * Whenever you roll a die, remove all +1/+1 counters from ~, then put a number of +1/+1 counters on it equal to the result. */

int card_hammer_boomtacular(int player, int card, event_t event)
{
  /* Hammerfest Boomtacular	|3|R|R
   * Enchantment
   * Whenever you cast a spell with a Goblin Explosioneers watermark, ~ deals 2 damage to any target. */

	if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) ){
	  test_definition_t test;
	  default_test_definition(&test, TYPE_ANY);
	  test.special_selection_function = &test_has_watermark_val;
	  test.value_for_special_selection_function = WMARK_GOBLIN_EXPLOSIONEERS;
		sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);	
	}

	if( event == EVENT_SP_ABILITY ){ 
		  target_definition_t td;
		  default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		  td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		  td.allow_cancel = 0;

		  card_instance_t* inst = get_card_instance(player, card);
		  if (can_target(&td) && new_pick_target(&td, "TARGET_ANY", 0, 0))
			damage_creature(inst->targets[0].player, inst->targets[0].card, 2, player, card);
		  inst->number_of_targets = 0;
	}

  return global_enchantment(player, card, event);
}

/* Infinity Elemental	|4|R|R|R
 * Creature - Elemental 100/5
 * (This creature has INFINITE POWER.) */

/* It That Gets Left Hanging	|5|R
 * Creature - Elemental Horror 5/4
 * When ~ enters the battlefield, ask a person outside the game to high-five you. If they won't, ~ gains haste until end of turn. */

/* Just Desserts	|1|R
 * Instant
 * ~ deals pi damage to target creature. (Pi is the ratio of a circle's circumference to its diameter. (It's a smidgen more than 3.)) */

int card_painiac(int player, int card, event_t event)
{
  /* Painiac	|2|R
   * Creature - Brainiac 0/3
   * At the beginning of your upkeep, roll a six-sided die. ~ gets +X/+0 until end of turn, where X is the result. */

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	pump_until_eot_merge_previous(player, card, player, card, roll_d6(player, player, card), 0);
  return 0;
}

/* Party Crasher	|4|R
 * Creature - Goblin Berserker 3/3
 * Haste
 * You can attack with ~ once each combat during each opponent's turn. */

/* Steamflogger Boss	|3|R
 * Creature - Goblin Rigger 3/3
 * Other Riggers you control get +1/+0 and have haste.
 * If a Rigger you control would assemble a Contraption, it assembles two Contraptions instead. */

/* Steamflogger of the Month	|3|R|R
 * Creature - Goblin Rigger 3/3
 * When ~ enters the battlefield, it assembles a Contraption for each Contraption you control. (To assemble a Contraption, put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Steamflogger Temp	|1|R
 * Creature - Goblin Rigger 2/1
 * |6, |T: ~ assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Steamfloggery	|4|R|R
 * Instant
 * Roll a six-sided die. Assemble a number of Contraptions equal to the result. (To assemble a Contraption, put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Super-Duper Death Ray	|2|R
 * Instant
 * Trample (This spell can deal excess damage to its target's controller.)
 * ~ deals 4 damage to target creature. */

/* Target Minotaur	|1|R => card_jeskai_windscout
 * Creature - Minotaur Warrior 2/1
 * Prowess */

/* Three-Headed Goblin	|3|R|R
 * Creature - Goblin Mutant 3/3
 * Triple strike (This creature deals first-strike, regular, and last-strike combat damage.) */

/* Work a Double	|2|R|R
 * Sorcery
 * Assemble two Contraptions. (Put the top card of your Contraption deck face up onto one of your sprockets. Then repeat this process.) */

/* Wrench-Rigger	|R
 * Creature - Goblin Rigger 1/1
 * When ~ enters the battlefield, it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/*********
 * Green *
 *********/

/* As Luck Would Have It	|G
 * Enchantment
 * Hexproof
 * Whenever you roll a die, put a number of luck counters on ~ equal to the result. Then if there are 100 or more luck counters on ~, you win the game. (Count both rolls if you reroll a die.) */

/* Beast in Show	|4|G|G => 0x401000
 * Creature - Beast 6/4
 * Trample */

/* Chittering Doom	|3|G
 * Enchantment
 * Whenever you roll a 4 or higher on a die, create a 1/1 |Sgreen Squirrel creature token. */

/* Clever Combo	|1|G
 * Sorcery
 * Search your library for a host card or a card with augment, reveal it, put it into your hand, then shuffle your library. */

int card_druid_of_the_sacred_beaker(int player, int card, event_t event)
{
  /* Druid of the Sacred Beaker	|2|G
   * Creature - Deer Bird Ape Druid 2/2
   * |T: Add |G for each Crossbreed Labs watermark among permanents you control. */

  int c, amt = 0;
  card_instance_t* inst;
  if ((event == EVENT_COUNT_MANA && affect_me(player, card))
	  || event == EVENT_ACTIVATE
	  || (event == EVENT_CAN_ACTIVATE && player == AI))
	for (c = 0; c < active_cards_count[player]; ++c)
	  if ((inst = in_play(player, c))
		  && get_watermark(inst) == WMARK_CROSSBREED_LABS
		  && is_what(player, c, TYPE_PERMANENT))
		++amt;

  return mana_producing_creature(player, card, event, 64, COLOR_GREEN, amt);
}

/* Eager // Beaver	|2|G
 * Host Creature - Beaver 3/2
 * When this creature enters the battlefield,
 * //
 * you may untap target permanent. */

int card_earl_of_squirrel(int player, int card, event_t event)
{
  /* Earl of Squirrel	|4|G|G
   * Creature - Squirrel Noble Advisor 4/4
   * Squirrellink (Damage dealt by this creature also causes you to create that many 1/1 green Squirrel creature tokens.)
   * Creature tokens you control are Squirrels in addition to their other creature types.
   * Other Squirrels you control get +1/+1. */

  squirrellink(player, card, event);

  if (event == EVENT_CHANGE_TYPE
	  && affected_card_controller == player
	  && is_token(affected_card_controller, affected_card)
	  && is_what(affected_card_controller, affected_card, TYPE_CREATURE)
	  && !is_humiliated(player, card, AL_STATIC))
	add_a_subtype(affected_card_controller, affected_card, SUBTYPE_SQUIRREL);

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS)
	  && affected_card_controller == player
	  && !affect_me(player, card)
	  && has_subtype(affected_card_controller, affected_card, SUBTYPE_SQUIRREL)
	  && !is_humiliated(player, card, AL_STATIC))
	event_result += 1;

  return 0;
}

/* First Pick	|3|G
 * Instant
 * Destroy target artifact or enchantment. Assemble a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Ground Pounder	|1|G
 * Creature - Goblin Warrior 2/2
 * |3|G: Roll a six-sided die. ~ gets +X/+X until end of turn, where X is the result.
 * Whenever you roll a 5 or higher on a die, ~ gains trample until end of turn. */

/* Half-Squirrel, Half-	""
 * Creature - Squirrel -1/0
 * Whenever a nontoken creature enters the battlefield,
 * Augment |G (|G, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */


static int roll_xd6_shim(int player, int card)
{
  return roll_xd6(player, get_card_instance(player, card)->info_slot, player, card);
}
int card_hydradoodle(int player, int card, event_t event)
{
  /* Hydradoodle	|X|X|G|G
   * Creature - Hydra Dog 0/0
   * As ~ enters the battlefield, roll X six-sided dice. ~ enters the battlefield with a number of +1/+1 counters on it equal to the total of those results.
   * Reach, trample */


  multi_x_spell(player, card, event, 2);
  enters_the_battlefield_with_counters_fn(player, card, event, COUNTER_P1_P1, &roll_xd6_shim);

  return 0;
}

#define CHOICE_FLAVORFUL	1
#define CHOICE_BLAND		2
static int test_ineffable_blessing_a(int iid, intptr_t val, int player, int card)
{
  const char* flavor = cards_ptr[cards_data[iid].id]->flavor_text;
  return (val == CHOICE_FLAVORFUL) == (flavor && *flavor);
}
int card_ineffable_blessing_a(int player, int card, event_t event)
{
  /* Ineffable Blessing A	|1|G
   * Enchantment
   * As Ineffable Blessing enters the battlefield, choose Flavorful or Bland.
   * * Flavorful - Whenever a creature with flavor text enters the battlefield under your control, draw a card.
   * * Bland - Whenever a creature without flavor text enters the battlefield under your control, draw a card. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  /* I supposed this could be weighted toward how many creatures with and without flavor text the AI has in its
	   * hand and/or library, but meh. */
	  int choice = DIALOG(player, card, event,
						  DLG_RANDOM, DLG_NO_STORAGE, DLG_NO_CANCEL,
						  "Flavorful",	1, 1,
						  "Bland",		1, 1);
	  card_instance_t* inst = get_card_instance(player, card);
	  inst->targets[5].player = (CARD_ID_INEFFABLE_BLESSING_A << 16) | choice;
	  alternate_legacy_text(choice, player, create_targetted_legacy_effect(player, card, fx_0, player, card));
	}

  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && (event == EVENT_TRIGGER || event == EVENT_RESOLVE_TRIGGER))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int choice = LOWORD(inst->targets[5].player);
	  if (!(HIWORD(inst->targets[5].player) == CARD_ID_INEFFABLE_BLESSING_A
			&& (choice == CHOICE_FLAVORFUL || choice == CHOICE_BLAND)))
		return 0;

	  test_definition_t test;
	  default_test_definition(&test, TYPE_CREATURE);
	  test.special_selection_function = &test_ineffable_blessing_a;
	  test.value_for_special_selection_function = choice;

	  etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}
  if (event == EVENT_ETB_ABILITY)
	draw_a_card(player);

  return global_enchantment(player, card, event);
}
#undef CHOICE_FLAVORFUL
#undef CHOICE_BLAND

/* Ineffable Blessing B	|1|G
 * Enchantment
 * As Ineffable Blessing enters the battlefield, choose an artist.
 * Whenever a creature with art by the chosen artist enters the battlefield under your control, draw a card. */

int card_ineffable_blessing_c(int player, int card, event_t event)
{
  /* Ineffable Blessing C	|1|G
   * Enchantment
   * As Ineffable Blessing enters the battlefield, choose white-bordered or silver-bordered.
   * Whenever a creature with the chosen border enters the battlefield under your control, draw a card. */

  // These happen to have the same underlying numbers as the choices.  How's about that.
  // (If that changes, then all that needs to be different here is the assignment to targets[5].player)
  STATIC_ASSERT(BORDER_WHITE == 1, BORDER_WHITE_equal_to_1);
  STATIC_ASSERT(BORDER_SILVER == 2, BORDER_SILVER_equal_to_2);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  /* I supposed this could be weighted toward how many white- and silver-bordered creatures the AI has in its hand
	   * and/or library, but again meh. */
	  int choice = DIALOG(player, card, event,
						  DLG_RANDOM, DLG_NO_STORAGE, DLG_NO_CANCEL,
						  "White-bordered",		1, 1,
						  "Silver-bordered",	1, 1);
	  card_instance_t* inst = get_card_instance(player, card);
	  inst->targets[5].player = (CARD_ID_INEFFABLE_BLESSING_C << 16) | choice;
	  alternate_legacy_text(choice, player, create_targetted_legacy_effect(player, card, fx_0, player, card));
	}

  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && (event == EVENT_TRIGGER || event == EVENT_RESOLVE_TRIGGER))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int choice = LOWORD(inst->targets[5].player);
	  if (!(HIWORD(inst->targets[5].player) == CARD_ID_INEFFABLE_BLESSING_C
			&& (choice == BORDER_WHITE || choice == BORDER_SILVER)))
		return 0;

	  test_definition_t test;
	  default_test_definition(&test, TYPE_CREATURE);
	  test.special_selection_function = &test_has_border_val;
	  test.value_for_special_selection_function = choice;

	  etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}
  if (event == EVENT_ETB_ABILITY)
	draw_a_card(player);

  return global_enchantment(player, card, event);
}

static int test_has_rarity_val(int iid, intptr_t val, int player, int card)
{
  int csvid = cards_data[iid].id;
  const Rarities* rar = get_rarity(csvid);
  return rar->default_rarity == val;
}
int card_ineffable_blessing_d(int player, int card, event_t event)
{
  /* Ineffable Blessing D	|1|G
   * Enchantment
   * As Ineffable Blessing enters the battlefield, choose a rarity.
   * Whenever a creature with the chosen rarity enters the battlefield under your control, draw a card. */

  // These - again! - happen to have the same underlying numbers as the choices.
  // (And again, if that changes, then all that needs to be different here is the assignment to targets[5].player)
  STATIC_ASSERT(COMMON == 1, COMMON_equal_to_1);
  STATIC_ASSERT(UNCOMMON == 2, UNCOMMON_equal_to_2);
  STATIC_ASSERT(RARE == 3, RARE_equal_to_3);
  STATIC_ASSERT(MYTHIC == 4, MYTHIC_equal_to_4);

  STATIC_ASSERT(COMMON < UNCOMMON && COMMON < RARE && COMMON < MYTHIC, COMMON_lt_UNCOMMON_and_RARE_and_MYTHIC);
  STATIC_ASSERT(MYTHIC > RARE && MYTHIC > UNCOMMON, MYTHIC_gt_UNCOMMON_and_RARE);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  /* I supposed this could be weighted toward how many creatures of each rarity the AI has in its hand and/or
	   * library, but yet again meh. */
	  int choice = DIALOG(player, card, event,
						  DLG_RANDOM, DLG_NO_STORAGE, DLG_NO_CANCEL,
						  "Common",			1, 1,
						  "Uncommon",		1, 1,
						  "Rare",			1, 1,
						  "Mythic Rare",	1, 1);
	  card_instance_t* inst = get_card_instance(player, card);
	  inst->targets[5].player = (CARD_ID_INEFFABLE_BLESSING_D << 16) | choice;
	  alternate_legacy_text(choice, player, create_targetted_legacy_effect(player, card, fx_0, player, card));
	}

  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && (event == EVENT_TRIGGER || event == EVENT_RESOLVE_TRIGGER))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int choice = LOWORD(inst->targets[5].player);
	  if (!(HIWORD(inst->targets[5].player) == CARD_ID_INEFFABLE_BLESSING_D
			&& (choice < COMMON || choice > MYTHIC)))
		return 0;

	  test_definition_t test;
	  default_test_definition(&test, TYPE_CREATURE);
	  test.special_selection_function = &test_has_rarity_val;
	  test.value_for_special_selection_function = choice;

	  etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}
  if (event == EVENT_ETB_ABILITY)
	draw_a_card(player);

  return global_enchantment(player, card, event);
}

/* Ineffable Blessing E	|1|G
 * Enchantment
 * As Ineffable Blessing enters the battlefield, choose odd or even.
 * Whenever a creature with a collector number of the chosen value enters the battlefield under your control, draw a card. */

static int fx_ineffable_blessing_f(int player, int card, event_t event)
{
  int val = txtfx(player, card, event, CARD_ID_INEFFABLE_BLESSING_F);
  if (val != txtfx_not_found)
	sprintf(set_legacy_effect_name_addr, "%d", val);
  return 0;
}
int card_ineffable_blessing_f(int player, int card, event_t event)
{
  /* Ineffable Blessing F	|1|G
   * Enchantment
   * As Ineffable Blessing enters the battlefield, choose a number.
   * Whenever a creature with exactly the chosen number of words in its name enters the battlefield under your control, draw a card. (Hyphenated words are one word.) */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  /* I supposed this could be weighted toward how many creatures of each word length the AI has in its hand and/or
	   * library, but meh, I tell you, meh! */
	  int number;
	  if (IS_AI(player))
		number = recorded_rand(player, 5) + 1;
	  else
		number = choose_a_number(player, "Choose a number.", 4095);

	  make_txtfx(player, card, fx_ineffable_blessing_f, CARD_ID_INEFFABLE_BLESSING_F, number);
	}

  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && (event == EVENT_TRIGGER || event == EVENT_RESOLVE_TRIGGER))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  int choice = LOWORD(inst->targets[5].player);
	  if (HIWORD(inst->targets[5].player) != CARD_ID_INEFFABLE_BLESSING_F)
		return 0;

	  test_definition_t test;
	  default_test_definition(&test, TYPE_CREATURE);
	  test.special_selection_function = &test_words_in_name_val;
	  test.value_for_special_selection_function = choice;

	  etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}
  if (event == EVENT_ETB_ABILITY)
	draw_a_card(player);

  return global_enchantment(player, card, event);
}

/* Joyride Rigger	|3|G
 * Creature - Goblin Rigger 3/3
 * When ~ enters the battlefield, it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Monkey-	""
 * Creature - Monkey 2/2
 * Whenever a nontoken creature you control dies,
 * Augment |2|G (|2|G, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Mother // Kangaroo	|4|G
 * Host Creature - Kangaroo 1/1
 * When this creature enters the battlefield,
 * //
 * roll a six-sided die. Put a number of +1/+1 counters on this creature equal to the result. */

/* Multi-Headed	""
 * Creature - Hydra 4/4
 * At the beginning of each end step, if you rolled a die this turn,
 * Augment |4|G (|4|G, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Really Epic Punch	|1|G
 * Sorcery
 * Target creature you control gets +2/+2 if it's a host or has augment. Then it fights target creature you don't control. */

/* Selfie Preservation	|1|G
 * Sorcery
 * Search your library for a basic land card and reveal it. If there's a tree in its art, put it onto the battlefield tapped. Otherwise, put it into your hand. Then shuffle your library. */

/* Serpentine	""
 * Creature - Wurm 3/3
 * Whenever a land enters the battlefield under your control,
 * Augment |2|G (|2|G, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Shellephant	|1|G|G
 * Creature - Turtle and/or Elephant 100/100
 * |0: Choose one. You may activate this ability while ~ is in any zone.
 * * ~ has base power and toughness 1/4.
 * * ~ has base power and toughness 3/3. */

/* Slaying Mantis	|5|G|G
 * Creature - Insect Wrestler 6/6
 * Just a second (As long as this spell is on the stack, players can't move cards on the battlefield.)
 * ~ enters the battlefield by being thrown from a distance of at least three feet.
 * When ~ enters the battlefield, it fights each creature an opponent controls that it touched as it entered. */

/* Squirrel Dealer	|G
 * Creature - Raccoon Lizard Bird 1/1
 * When ~ enters the battlefield, ask a person outside the game "Do you like Squirrels?" If they do, create a 1/1 |Sgreen Squirrel creature token. */

/* Steamflogger Service Rep	|2|G
 * Creature - Goblin Rigger 1/1
 * Whenever another Goblin enters the battlefield under your control, you may pay |1. If you do, ~ assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Wild // Crocodile	|1|G
 * Host Creature - Crocodile 1/1
 * When this creature enters the battlefield,
 * //
 * search your library for a basic land card, reveal it, put it into your hand, then shuffle your library. */

/* Willing Test Subject	|2|G
 * Creature - Spider Monkey Scientist 2/2
 * Reach
 * Whenever you roll a 4 or higher on a die, put a +1/+1 counter on ~.
 * |6: Roll a six-sided die. */

/********
 * Gold *
 ********/

/* Baron Von Count	|1|B|R
 * Legendary Creature - Human Villain 3/3
 * ~ enters the battlefield with a doom counter on "5."
 * Whenever you cast a spell with the indicated numeral in its mana cost, text box, power, or toughness, move the doom counter one numeral to the left.
 * When the doom counter moves from "1," destroy target player and put that doom counter on "5." */

/* Better Than One	|G|W
 * Sorcery
 * A person outside the game becomes your teammate. (Choose any number of cards in your hand, on top of your library, or on the battlefield under your control. Those cards become your teammate's hand, library, and permanents, respectively.) */

/* Cramped Bunker	|4|R|G
 * Enchantment
 * At the beginning of each opponent's upkeep, that player moves a permanent they control to touch ~ and no other permanents. If the player can't, destroy each permanent they control that isn't touching ~, then sacrifice it. */

/* Dr. Julius Jumblemorph	|2|G|W
 * Legendary Creature 4/4
 * ~ is every creature type (even if this card isn't on the battlefield).
 * Whenever a host enters the battlefield under your control, you may search your library and/or graveyard for a card with augment and combine it with that host. If you search your library this way, shuffle it. */

/* The Grand Calcutron	|W|U
 * Legendary Artifact
 * When ~ enters the battlefield, each player's hand becomes a program (an ordered row of revealed cards).
 * Players can only play the first card of their program.
 * If a card would be put into a player's hand from anywhere, that player reveals it and places it anywhere within their program instead.
 * At the beginning of each player's end step, if that player's program has fewer than five cards, they draw cards equal to the difference. */

/* Grusilda, Monster Masher	|3|B|R
 * Legendary Creature - Zombie Villain 4/4
 * Combined, enchanted, and equipped creatures you control have menace.
 * |3|B|R, |T: Put two target creature cards from graveyards onto the battlefield combined into one creature under your control. (Its power is equal to their total power, its toughness is equal to their total toughness, and it has their names, mana costs, types, text boxes, etc.) */

int card_hot_fix(int player, int card, event_t event)
{
  /* Hot Fix	|4|W|U
   * Sorcery
   * You have ten seconds to look at and rearrange the cards in your library. At the end of those ten seconds, if you're touching one or more of those cards, shuffle your library. */

  if (event != EVENT_RESOLVE_SPELL)
    return basic_spell(player, card, event);
  int32_t started = 0;
  bool offline_ai_rearranged = false;
  if (ai_is_speculating == 1)
    rearrange_top_x(player, player, 500);
  else if (player == 1 && PERSON_IN_SEAT_1 == 0)
  {
    rearrange_top_x(1, 1, 500);
    offline_ai_rearranged = true;
  }
  else
  {
    started = time_in_ms();
    rearrange_top_x(player, player, 500);
  }
  int speculating_after_rearrange = ai_is_speculating;
  uint32_t needs_shuffle = 0;
  if (!offline_ai_rearranged || speculating_after_rearrange != 1)
  {
    if (speculating_after_rearrange == 1 || (player == 1 && PERSON_IN_SEAT_1 == 0))
      needs_shuffle = started < -10000;
    else
    {
      int32_t ended = time_in_ms();
      needs_shuffle = (int32_t)((uint32_t)ended - (uint32_t)started) > 10000;
    }
  }
  if ((trace_mode & 2) != 0)
  {
    if (player == 1)
    {
      TENTATIVE_wait_for_network_result(1, 28);
      needs_shuffle = (*shandalar_target_pair_packet_value());
    }
    else
    {
      (*shandalar_target_pair_packet_value()) = needs_shuffle;
      (*shandalar_target_pair_packet_type()) = 28;
      TENTATIVE_send_network_result(0, 28);
    }
  }
  if (needs_shuffle)
    shuffle(player);
  kill_card(player, card, KILL_DESTROY);
  return basic_spell(player, card, event);
}

/* Ol' Buzzbark	|X|R|G
 * Legendary Creature - Goblin Warrior 3/3
 * When ~ enters the battlefield, roll X six-sided dice onto the battlefield from a height of at least X inches. For each die, put a number of +1/+1 counters equal to the result on each creature you control that die is touching. For each die, ~ deals damage equal to the result to each creature an opponent controls that die is touching. */

/* Phoebe, Head of S.N.E.A.K.	|1|U|B
 * Legendary Creature - Human Spy 2/3
 * ~, Head of S.N.E.A.K. can't be blocked by creatures with flavor text.
 * |2|U|B: ~ permanently steals target creature's text box. (That creature loses all rules text, flavor text, and watermarks. This creature gains them.) */

/* Urza, Academy Headmaster	|W|U|B|R|G
 * Legendary Planeswalker - Urza (4)
 * +1: Head to AskUrza.com and click +1.
 * -1: Head to AskUrza.com and click -1.
 * -6: Head to AskUrza.com and click -6. */

/* X	|U|B
 * Legendary Creature - Human Spy 2/2
 * As long as ~ is in ~'s owner's opponent's hand, ~'s owner may cast ~ and activate ~'s abilities. That opponent can't cast ~ and plays with their hand revealed.
 * |U|B, |T: Put ~ into target opponent's hand.
 * |3|U|B: You may play a card in the same hand as ~ without paying its mana cost. */

/**********
 * Hybrid *
 **********/

/* Mary O'Kill	|5|BR
 * Legendary Creature - Human Villain 5/5
 * |1|BR: Switch a Killbot or ~ in your hand with one on the battlefield. (If a creature is tapped, the switched creature is tapped. The same is true for untapped, attacking, blocking, enchanted, equipped, and targeted. Any counters on a creature are on the switched creature instead.) */

/************
 * Artifact *
 ************/

/* Angelic // Rocket	|8
 * Artifact Host Creature - Angel 4/4
 * Flying
 * //
 * When this creature enters the battlefield,
 * //
 * you may destroy target nonland permanent. */

int card_border_guardian(int player, int card, event_t event)
{
  /* Border Guardian	|4
   * Artifact Creature - Knight 1/1
   * Whenever you cast a silver-bordered spell, put a +1/+1 counter on ~.
   * Whenever you cast a black-bordered spell, ~ can't be blocked this turn.
   * Whenever you cast a white-bordered spell, ~ gains double strike until end of turn. */

	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ANY, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
		switch (get_border_color(get_id(trigger_cause_controller, trigger_cause)))
		{
			case BORDER_SILVER:
				add_1_1_counter(player, card, player, card);
				break;

			case BORDER_BLACK:
				pump_ability_until_eot_no_repeat_alt(player, card, player, card, 0, SP_KEYWORD_UNBLOCKABLE, 1);
				break;

			case BORDER_WHITE:
				pump_ability_until_eot_no_repeat_alt(player, card, player, card, KEYWORD_DOUBLE_STRIKE, 0, 2);
				break;
		}
	}

  return 0;
}

/* Buzzing Whack-a-Doodle	|4
 * Artifact
 * As ~ enters the battlefield, you and an opponent each secretly choose Whack or Doodle. Then those choices are revealed. If the choices match, ~ has that ability. Otherwise, it has Buzz.
 * * Whack - |T: Target player loses 2 life.
 * * Doodle - |T: You gain 3 life.
 * * Buzz - |2, |T: Draw a card. */

/* Clock of DOOOOOOOOOOOOM!	|4
 * Artifact
 * |4, |T: Move the CRANK! counter to your Contraption deck's next sprocket and crank any number of that sprocket's Contraptions. */

/* Cogmentor	|1
 * Artifact Creature - Gnome Rigger 1/1
 * Flying
 * |4: Reassemble target Contraption you control. (Move it onto another one of your sprockets.) */

/* Contraption Cannon	|4
 * Artifact
 * |2, Sacrifice ~: It deals damage to any target equal to the number of Contraptions you control. */

/* Curious Killbot	|2 => 0x401000
 * Artifact Creature - Killbot 2/1 */

/* Delighted Killbot	|2 => 0x401000
 * Artifact Creature - Killbot 2/1 */

/* Despondent Killbot	|2 => 0x401000
 * Artifact Creature - Killbot 2/1 */

/* Enraged Killbot	|2 => 0x401000
 * Artifact Creature - Killbot 2/1 */

/* Entirely Normal Armchair	""
 * Artifact
 * During your turn, if ~ is in your hand, you may hide it on the battlefield.
 * |0: Return ~ to its owner's hand. Only any opponent may activate this ability and only if they see ~.
 * |2, Sacrifice ~: Destroy target attacking creature. */

/* Everythingamajig A	|5
 * Artifact
 * |2, |T: Move a counter from one permanent onto another. If the second permanent refers to any kind of counter, the moved counter becomes one of those counters. Otherwise, it becomes a +1/+1 counter.
 * |3, |T: Put a +1/+1 counter on target creature.
 * |4, |T: Proliferate. (You choose any number of permanents and/or players with counters on them, then give each another counter of a kind already there.) */

int card_everythingamajig_b(int player, int card, event_t event)
{
  /* Everythingamajig B	|5
   * Artifact
   * |2, |T: Draw a card. Activate only if you have no cards in hand.
   * |8, |T: You gain 10 life.
   * |4, |T, Sacrifice Everythingamajig: You may put a silver-bordered permanent card from your hand onto the battlefield. */

  if (!IS_ACTIVATING(event))
	return 0;

  int can_draw = hand_count[player] <= 0;
  int can_h2bf = can_sacrifice_this_as_cost(player, card);

  enum
  {
	CHOICE_DRAW = 1,
	CHOICE_LIFE = 2,
	CHOICE_HAND_TO_BF = 3
  } choice = DIALOG(player, card, event,
					DLG_RANDOM,
					"Draw",					can_draw,	1,	DLG_MANA(MANACOST_X(2)), DLG_TAP,
					"Gain life",			1,			1,	DLG_MANA(MANACOST_X(8)), DLG_TAP,
					"Hand to battlefield",	can_h2bf,	1,	DLG_MANA(MANACOST_X(4)), DLG_TAP);

  if (event == EVENT_CAN_ACTIVATE)
	return can_use_activated_abilities(player, card) && choice;

  if (event == EVENT_ACTIVATE && choice == CHOICE_HAND_TO_BF)
	kill_card(player, card, KILL_SACRIFICE);

  if (event == EVENT_RESOLVE_ACTIVATION)
	switch (choice)
	  {
		case CHOICE_DRAW:
		  draw_a_card(player);
		  break;

		case CHOICE_LIFE:
		  gain_life(player, 10);
		  break;

		case CHOICE_HAND_TO_BF:
		  {
			test_definition_t test;
			new_default_test_definition(&test, TYPE_PERMANENT, "Select a silver-bordered permanent card.");
			test.special_selection_function = &test_has_border_val;
			test.value_for_special_selection_function = BORDER_SILVER;
			new_global_tutor(player, player, TUTOR_FROM_HAND, TUTOR_PLAY, 0, AI_MAX_CMC, &test);
		  }
		  break;
	  }

  return 0;
}

int card_everythingamajig_c(int player, int card, event_t event)
{
  /* Everythingamajig C	|5
   * Artifact
   * |1: Flip a coin. If you win the flip, add |C|C. Activate only as an instant.
   * |3, |T: Target player discards a card. Activate only during your turn.
   * |X: Everythingamajig becomes an X/X Construct artifact creature until end of turn. */

  if (!IS_ACTIVATING(event))
	return 0;

  int can_disc = current_turn == player;

  target_definition_t td;
  default_target_definition(player, card, &td, 0);
  td.zone = TARGET_ZONE_PLAYERS;

  card_instance_t* inst = get_card_instance(player, card);

  enum
  {
	CHOICE_MANA = 1,
	CHOICE_DISCARD = 2,
	CHOICE_ANIMATE = 3
  } choice = DIALOG(player, card, event,
					DLG_RANDOM, DLG_STORE_IN(&inst->targets[5].card),
					"Mana",					1,			1,	DLG_MANA(MANACOST_X(1)),
					"Discard",				can_disc,	1,	DLG_MANA(MANACOST_X(3)), DLG_TAP,
															DLG_TARGET(&td, "TARGET_PLAYER"),
					"Becomes Construct",	1,			1,	DLG_MANA(MANACOST_X(-1)));

  if (event == EVENT_CAN_ACTIVATE)
	return !(land_can_be_played & LCBP_CHARGING_MANA) && can_use_activated_abilities(player, card) && choice;

  if (event == EVENT_ACTIVATE)
	switch (choice)
	  {
		case CHOICE_MANA:
		  if (flip_a_coin(player, card))
			produce_mana(player, COLOR_COLORLESS, 2);
		  tapped_for_mana_color = -2;
		  break;

		case CHOICE_DISCARD:
		  break;

		case CHOICE_ANIMATE:
		  inst->info_slot = x_value;
		  break;
	  }

  if (event == EVENT_RESOLVE_ACTIVATION)
	switch (choice)
	  {
		case CHOICE_MANA:
		  break;

		case CHOICE_DISCARD:
		  discard(inst->targets[0].player, 0, player);
		  break;

		case CHOICE_ANIMATE:
		  artifact_animation(player, card, inst->parent_controller, inst->parent_card, 1,
							 inst->info_slot, inst->info_slot, 0, 0);
		  break;
	  }

  return 0;
}

/* Everythingamajig D	|6
 * Artifact
 * |T: Add one mana of any color.
 * |1, |T: Say the flavor text on a card in your hand. Target opponent guesses that card's name. You may reveal that card. If you do and your opponent guessed wrong, draw a card.
 * |8, |T: Everythingamajig deals 12 damage to target creature. */

/* Everythingamajig E	|5
 * Artifact
 * Sacrifice a land: You gain 2 life.
 * Sacrifice a creature: Add |C|C.
 * |2, Discard a card: Search your library for a card that shares a complete word in its name with the name of the discarded card, reveal it, put it into your hand, then shuffle your library. */

/* Everythingamajig F	|8
 * Artifact
 * |1, |T: Scry 2.
 * |1, |T, Pay 1 life: Create a 0/1 |Swhite Goat creature token.
 * |7, |T, Sacrifice Everythingamajig: Choose target player. At the beginning of the next end step, exchange life totals with that player, exchange control of all permanents you and that player control, and exchange cards in your hands, cards in your libraries, and cards in your graveyards. */

/* Gnome-Made // Engine	|4
 * Artifact Host Creature - Construct 2/2
 * When this creature enters the battlefield,
 * //
 * create a 1/1 colorless Gnome artifact creature token. */

/* Handy Dandy Clone Machine	|3
 * Artifact
 * |2, |T: Create a 2/2 colorless Homunculus creature token. It must be represented by a unique hand and two fingers at all times, or it ceases to exist. */

/* Kindslaver	|5
 * Legendary Artifact
 * |5, |T, Sacrifice ~: A person outside the game controls target player during that player's next turn. Neither player may advise that person until the end of that turn. */

/* Krark's Other Thumb	|2
 * Legendary Artifact
 * If you would roll a die, instead roll two of those dice and ignore one of those results. */

/* Labro // Bot	|5
 * Artifact Host Creature - Hound 3/3
 * When this creature enters the battlefield,
 * //
 * return target host card or card with augment from your graveyard to your hand. */

/* Lobe Lobber	|2
 * Artifact - Equipment
 * Equipped creature has "|T: This creature deals 1 damage to target player or planeswalker. Roll a six-sided die. On a 5 or higher, untap it."
 * Equip |2 */

/* Mad Science Fair Project	|3
 * Artifact
 * |T: Roll a six-sided die. On a 3 or lower, target player adds |C. Otherwise, that player adds one mana of any color they choose. */

/* Modular Monstrosity	|7
 * Artifact Creature - Construct 3/3
 * Whenever an opponent casts a spell, you have five seconds to choose a keyword you haven't chosen for a card named ~ today that's been printed on a creature card. If you do, ~ gains that ability. Otherwise, ~ loses all keyword abilities. */

/* Proper Laboratory Attire	|1
 * Artifact - Equipment
 * Equipped creature gets +2/+1 and has protection from die rolls. (Nothing that lets a player roll a die can block, target, deal damage to, or attach to equipped creature.)
 * Equip |2 */

/* Robo-	""
 * Artifact Creature - Construct 1/1
 * At the beginning of each end step, if an artifact entered the battlefield under your control this turn,
 * Augment |2 (|2, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Split Screen	|4
 * Artifact
 * When ~ enters the battlefield, shuffle your library and deal it into four libraries. If anything refers to your library, choose one of your libraries for it.
 * Play with your libraries' top cards revealed.
 * When ~ leaves the battlefield, shuffle your libraries together. */

static int fx_staff_of_the_letter_magus(int player, int card, event_t event)
{
  int val = txtfx(player, card, event, CARD_ID_STAFF_OF_THE_LETTER_MAGUS);
  if (val != txtfx_not_found && val >= 'B' && val <= 'Z' && !strchr("AEIOUNRST", val))
	sprintf(set_legacy_effect_name_addr, "%c", (char)val);
  return 0;
}
int card_staff_of_the_letter_magus(int player, int card, event_t event)
{
  /* Staff of the Letter Magus	|3
   * Artifact
   * As ~ enters the battlefield, choose a consonant other than N, R, S, or T.
   * Whenever a player casts a spell, you gain 1 life for each time the chosen letter appears in that spell's name. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  char consonant = choose_a_consonant_not_nrst(player, player, card);
	  make_txtfx(player, card, fx_staff_of_the_letter_magus, CARD_ID_STAFF_OF_THE_LETTER_MAGUS, consonant);
	}

	sp_ability_trigger(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ANY, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
	  card_instance_t* inst = get_card_instance(player, card);
	  int choice = LOWORD(inst->targets[5].player);
	  if (!(HIWORD(inst->targets[5].player) == CARD_ID_STAFF_OF_THE_LETTER_MAGUS
			&& choice >= 'B' && choice <= 'Z' && !strchr("AEIOUNRST", choice)))
		return 0;

	  char ch = choice - 'A' + 'a';

	  int csvid = get_card_name(trigger_cause_controller, trigger_cause);
	  const char* name;
	  switch (csvid)
		{
		  /* As in words_in_name_by_csvid(), special-case the two unset cards with such prohibitively long names that
		   * they had to be shortened.  Vanguards and Conspiracies will be off because of the silly formatting in
		   * their Manalink names, but they're not castable anyway. */
		  case CARD_ID_OUR_MARKET_RESEARCH_SHOWS_THAT_PLAYERS:
			name = ("Our Market Research Shows That Players Like Really Long Card Names So We Made this Card to Have"
					" the Absolute Longest Card Name Ever Elemental");
			break;

		  case CARD_ID_THE_ULTIMATE_NIGHTMARE_OF_WOTC:
			// I'm calling the Registered Trademark symbol here a non-letter.  R is an illegal choice anyway.
			name = "The Ultimate Nightmare of Wizards of the Coast Customer Service";
			break;

		  default:
			name = get_card_name_by_id(csvid);
			break;
		}

	  int lif = 0;
	  const char* p;
	  for (p = name; *p; ++p)
		{
		  unsigned char q = lc_unaccent_map[(unsigned char)(*p)];
		  switch (q)
			{
			  //case 140:	q = 'o';	break;	// capital OE - o and e both illegal
			  //case 156:	q = 'o';	break;	// lowercase oe - o and e both illegal
			  //case 198:	q = 'a';	break;	// capital ash - a and e both illegal
			  //case 230:	q = 'a';	break;	// lowercase ash - a and e both illegal
			  case 222:	// capital thorn - treat as "TH"
			  case 254:	// lowercase thorn - treat as "th"
				if (ch == 't' || ch == 'h')
				  ++lif;
				break;

			  case 223:	// eszet - treat as "ss"
				if (ch == 's')
				  lif += 2;
				break;

			  default:
				if (q == ch && q >= 'a' && q <= 'z')
				  ++lif;
				break;
			}
		}

	  if (lif > 0)
		gain_life(player, lif);
	}

  return 0;
}

static int fx_stamp_of_approval(int player, int card, event_t event)
{
  int val = txtfx(player, card, event, CARD_ID_STAMP_OF_APPROVAL);
  if (val != txtfx_not_found && val >= 0 && val <= 255 && val != WMARK_NONE)
	{
	  ASSERT(watermarks);
	  strcpy(set_legacy_effect_name_addr, watermarks[val].disp);
	}
  return 0;
}
int card_stamp_of_approval(int player, int card, event_t event)
{
  /* Stamp of Approval	|3
   * Artifact
   * As ~ enters the battlefield, choose a watermark.
   * Creatures you control with the chosen watermark get +1/+1. */

  if (event == EVENT_RESOLVE_SPELL)
	{
	  watermark_t wm = choose_a_watermark(player, player, card);
	  if (wm != WMARK_NONE)
		make_txtfx(player, card, fx_stamp_of_approval, CARD_ID_STAMP_OF_APPROVAL, wm);
	}

  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS)
	  && affected_card_controller == player
	  && is_what(affected_card_controller, affected_card, TYPE_CREATURE)
	  && !is_humiliated(player, card, AL_STATIC))
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  watermark_t wm = (watermark_t)(LOWORD(inst->targets[5].player));
	  if (HIWORD(inst->targets[5].player) == CARD_ID_STAMP_OF_APPROVAL
		  && wm >= 0 && wm <= 255 && wm != WMARK_NONE
		  && get_watermark(get_card_instance(affected_card_controller, affected_card)) == wm)
		event_result += 1;
	}

  return 0;
}

/* Steam-Powered	""
 * Artifact Creature - Construct 0/4
 * |5:
 * Augment |4 (|4, Reveal this card from your hand: Combine it with target host. Augment only as a sorcery.) */

/* Steel Squirrel	|2
 * Artifact Creature - Squirrel 1/1
 * Whenever you roll a 5 or higher on a die, ~ gets +X/+X until end of turn, where X is the result.
 * |6: Roll a six-sided die. */

/* Sword of Dungeons & Dragons	|3
 * Artifact - Equipment
 * Equipped creature gets +2/+2 and has protection from Rogues and from Clerics.
 * Whenever equipped creature deals combat damage to a player, create a 4/4 gold Dragon creature token with flying and roll a d20 (a twenty-sided die). If you roll a 20, repeat this process.
 * Equip |2 */

/* Voracious // Vacuum	|3
 * Artifact Host Creature - Construct 1/1
 * When this creature enters the battlefield,
 * //
 * put a +1/+1 counter on target creature. */

/********
 * Land *
 ********/

/* Secret Base A	""(Order of the Widget watermark)
 * Land
 * |T: Add |C.
 * |T: Add one mana of any color. Spend this mana only to cast a spell that shares a watermark with Secret Base. */

/* Secret Base B	""(Agents of S.N.E.A.K watermark)
 * Land
 * |T: Add |C.
 * |T: Add one mana of any color. Spend this mana only to cast a spell that shares a watermark with Secret Base. */

/* Secret Base C	""(League of Dastardly Doom watermark)
 * Land
 * |T: Add |C.
 * |T: Add one mana of any color. Spend this mana only to cast a spell that shares a watermark with Secret Base. */

/* Secret Base D	""(Goblin Explosioneers watermark)
 * Land
 * |T: Add |C.
 * |T: Add one mana of any color. Spend this mana only to cast a spell that shares a watermark with Secret Base. */

/* Secret Base E	""(Crossbreed Labs watermark)
 * Land
 * |T: Add |C.
 * |T: Add one mana of any color. Spend this mana only to cast a spell that shares a watermark with Secret Base. */

/* Watermarket	""
 * Land
 * |T: Add |C|C. Spend this mana only to cast spells with watermarks. */

/***************
 * Contraption *
 ***************/

/* Accessories to Murder	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets +X/+0 until end of turn, where X is the number of creatures you control. */

/* Applied Aeronautics	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature gets +1/+0, gains flying, and becomes an artifact in addition to its other types. */

/* Arms Depot	""
 * Artifact - Contraption
 * Whenever you crank ~, put two +1/+1 counters on target creature. */

/* Auto-Key	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature becomes an artifact in addition to its other types and gains "|T: You gain 3 life." */

/* Bee-Bee Gun	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature gains "|2: This creature fights another target creature." */

/* Boomflinger	""
 * Artifact - Contraption
 * Whenever you crank ~, roll two six-sided dice. ~ deals damage to target player or planeswalker equal to the difference between those results. */

/* Buzz Buggy	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets +2/+0 and gains trample until end of turn. */

/* Deadly Poison Sampler	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature gains "Whenever this creature deals combat damage to a player, destroy target creature that player controls." */

/* Dictation Quillograph	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature gains "Whenever this creature deals combat damage to a player, you may draw a card. If you do, discard a card." */

/* Dispatch Dispensary	""
 * Artifact - Contraption
 * Whenever you crank ~, create a 2/2 |Sblack Rogue creature token with menace. */

/* Division Table	""
 * Artifact - Contraption
 * Whenever you crank ~, target player loses 2 life. */

/* Dogsnail Engine	""
 * Artifact - Contraption
 * Whenever you crank ~, target player gains life equal to the greatest power among creatures you control. */

/* Dual Doomsuits	""
 * Artifact - Contraption
 * Whenever you crank ~, each time a source you control would deal damage this turn, it deals double that damage instead. */

/* Duplication Device	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature becomes a copy of any creature on the battlefield, except it's an artifact in addition to its other types. */

/* Faerie Aerie	""
 * Artifact - Contraption
 * Whenever you crank ~, create two 1/1 |Sblue Faerie Spy creature tokens with flying, haste, and "Whenever this creature deals combat damage to a player, draw a card." Exile them at the beginning of the next end step. */

/* Genetic Recombinator	""
 * Artifact - Contraption
 * Whenever you crank ~, up to two target creatures each get +2/+2 until end of turn. */

/* Gift Horse	""
 * Artifact - Contraption
 * Whenever you crank ~, roll two six-sided dice. Create a number of 1/1 |Sred Goblin creature tokens equal to the difference between those results. */

/* Gnomeball Machine	""
 * Artifact - Contraption
 * Whenever you crank ~, create two 1/1 colorless Gnome artifact creature tokens. */

/* Goblin Slingshot	""
 * Artifact - Contraption
 * Whenever you crank ~, creatures you control get +2/+0 and gain trample until end of turn. */

/* Guest List	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets -X/-X until end of turn, where X is the number of creature cards in its controller's graveyard. */

/* Hard Hat Area	""
 * Artifact - Contraption
 * Whenever you crank ~, roll two six-sided dice. ~ assembles a number of Contraptions equal to the difference between those results. (To assemble a Contraption, put the top card of your Contraption deck face up onto one of your sprockets.) */

/* Head Banger	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature must be blocked this turn if able. */

/* Hypnotic Swirly Disc	""
 * Artifact - Contraption
 * Whenever you crank ~, target player puts the top X cards of their library into their graveyard, where X is the number of creatures you control. */

/* Inflation Station	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets +3/+3 until end of turn. */

/* Insufferable Syphon	""
 * Artifact - Contraption
 * Whenever you crank ~, target player discards a card. */

/* Jamming Device	""
 * Artifact - Contraption
 * Whenever you crank ~, creatures target player controls get -1/-1 until end of turn. */

/* Lackey Recycler	""
 * Artifact - Contraption
 * Whenever you crank ~, put target creature card from your graveyard on top of your library. */

/* Mandatory Friendship Shackles	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets -1/-1 until end of turn. */

/* Neural Network	""
 * Artifact - Contraption
 * Whenever you crank ~, gain control of target creature an opponent controls with power less than or equal to the number of creature cards in its controller's graveyard until end of turn. Untap that creature. It gains haste until end of turn. */

/* Oaken Power Suit	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets +X/+X until end of turn, where X is the greatest power among creatures you control. */

/* Optical Optimizer	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature becomes an artifact in addition to its other types and gains "|T: Draw a card." */

/* Pet Project	""
 * Artifact - Contraption
 * Whenever you crank ~, put target creature card from an opponent's graveyard onto the battlefield under your control. */

/* Quick-Stick Lick Trick	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gets +1/+1 and gains lifelink until end of turn. */

/* Rapid Prototyper	""
 * Artifact - Contraption
 * Whenever you crank ~, create an X/X colorless Construct artifact creature token, where X is the number of artifacts you control. */

/* Record Store	""
 * Artifact - Contraption
 * Whenever you crank ~, look at the top X cards of your library, where X is the number of artifacts you control. Put one of those cards into your hand and the rest on the bottom of your library in a random order. */

/* Refibrillator	""
 * Artifact - Contraption
 * Whenever you crank ~, return target creature card from your graveyard to your hand. */

/* Sap Sucker	""
 * Artifact - Contraption
 * Whenever you crank ~, add |G. Until end of turn, you don't lose this mana as steps and phases end. */

/* Sundering Fork	""
 * Artifact - Contraption
 * Whenever you crank ~, destroy target artifact. */

/* Targeting Rocket	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature blocks this turn if able. */

/* Thud-for-Duds	""
 * Artifact - Contraption
 * Whenever you crank ~, roll two six-sided dice. ~ deals damage to target creature equal to the difference between those results. */

/* Top-Secret Tunnel	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature can't be blocked this turn. */

/* Tread Mill	""
 * Artifact - Contraption
 * Whenever you crank ~, until end of turn, target creature gets +1/+2, gains vigilance, and becomes an artifact in addition to its other types. */

/* Turbo-Thwacking Auto-Hammer	""
 * Artifact - Contraption
 * Whenever you crank ~, target creature gains double strike until end of turn. */

/* Twiddlestick Charger	""
 * Artifact - Contraption
 * Whenever you crank ~, tap or untap target creature. */

/* Widget Contraption	""
 * Artifact - Contraption
 * Whenever you crank ~, it assembles a Contraption. (Put the top card of your Contraption deck face up onto one of your sprockets.) */

// Plains, Island, Swamp, Mountain, Forest.
