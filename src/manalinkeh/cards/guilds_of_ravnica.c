#include "manalink.h"
	//Functions

void surveil(int player, int number){
	int to_look = MIN(count_deck(player), number);
	if( to_look ){
		int added[to_look];
		int ac = 0;
		while( to_look ){
				test_definition_t this_test;
				new_default_test_definition(&this_test, TYPE_ANY, "Select a card to put into your graveyard");
				this_test.create_minideck = to_look;
				int selected = new_select_a_card(player, player, TUTOR_FROM_DECK, 0, AI_MIN_VALUE, -1, &this_test);
				if( selected != -1 ){
					added[ac] = deck_ptr[player][selected];
					remove_card_from_deck(player, selected);
					ac++;
					to_look--;
				}
				else{
					break;
				}
		}
		if( ac ){
			int i;
			for(i=0; i<ac; i++){
				int card_added = add_card_to_hand(player, added[i]);
				put_on_top_of_deck(player, card_added);
			}
			mill(player, ac);
		}
		if( to_look ){
			rearrange_top_x(player, player, to_look);
		}
	}
	if( number > 0 )
		dispatch_event(player, -1, EVENT_SURVEIL);
	return;
}

int jumpstart(int player, int card, event_t event, int id){

	if( event == EVENT_GRAVEYARD_ABILITY && has_mana_to_cast_id(player, event, id)){
		if( hand_count[player] ){
			if( can_legally_play_iid_now(player, get_internal_card_id_from_csv_id(id) , event) ){
				return GA_PLAYABLE_FROM_GRAVE;
			}
		}
	}

	if( event == EVENT_PAY_FLASHBACK_COSTS ){
		charge_mana_from_id(player, -1, event, id);
		if( spell_fizzled != 1 ){
			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_ANY, "Select a card to discard.");
			int selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &this_test);
			if( selected != -1 ){
				discard_card(player, selected);
				return GAPAID_EXILE;
			}
			else{
				spell_fizzled = 1;
			}
		}
	}
	return 0;
}

int gnr_locket(int player, int card, event_t event)
{
  enum
  {
    CHOICE_MANA = 1,
    CHOICE_DRAW = 2
  };

  unsigned char mana_colors;
  int color_or_cost;
  card_instance_t *instance;
  unsigned int color_bit;
  int color_or_available;
  bool speculating;
  int second_color;
  int first_color;

  if ((event != EVENT_CAN_ACTIVATE) &&
      (((event == EVENT_ACTIVATE || (event == EVENT_RESOLVE_ACTIVATION)) ||
        (event == EVENT_CLEANUP))))
  {
    color_or_cost = 1;
    instance = get_card_instance(player, card);
    second_color = -1;
    first_color = -1;
    mana_colors = instance->mana_color;
    do
    {
      color_bit = color_to_color_test(color_or_cost);
      color_or_available = first_color;
      if (((mana_colors & 0x3e & color_bit) != 0) &&
          (color_or_available = color_or_cost, first_color != -1))
      {
        second_color = color_or_cost;
        color_or_available = first_color;
      }
      first_color = color_or_available;
      color_or_cost = color_or_cost + 1;
    } while (color_or_cost <= COLOR_WHITE);
    if (event != EVENT_ACTIVATE)
    {
      if (event != EVENT_RESOLVE_ACTIVATION)
      {
        return 0;
      }
      if (instance->info_slot != CHOICE_DRAW)
      {
        return 0;
      }
      draw_cards(player, 2);
      return 0;
    }
    color_or_cost = get_cost_mod_for_activated_abilities(player, card, 0, 0, 0, 0, 0, 0);
    color_or_available = 0;
    if (!paying_mana() &&
        generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_SACRIFICE_ME,
                                  MANACOST0, 0, NULL, NULL))
    {
      // The same Locket cannot both pay {T} and supply one of the hybrid
      // symbols. Query the pool and other sources with it excluded.
      add_state(player, card, STATE_TAPPED);
      count_mana();
      color_or_available = has_mana_hybrid(player, 4, first_color, second_color, color_or_cost);
      remove_state(player, card, STATE_TAPPED);
      count_mana();
    }
    if (color_or_available)
    {
      speculating = ai_is_speculating == 1;
      instance->info_slot = CHOICE_DRAW;
      bool draw_mode = speculating || (player == 1 && !PERSON_IN_SEAT_1);
      if (!draw_mode)
      {
        if (!dialog_impl(player, card, EVENT_ACTIVATE, DLG_RANDOM, "Get mana", 1, 1, "Draw 2 cards",
                         1, 1, 0, 0, 0, 0))
        {
          spell_fizzled = 1;
          return 0;
        }
        if (instance->info_slot == CHOICE_DRAW)
          draw_mode = true;
        else if (instance->info_slot != CHOICE_MANA)
          return 0;
      }
      if (draw_mode)
      {
        instance->state = instance->state | 0x10;
        count_mana(); // Enumerate only payment bundles still available after tapping.
        if (charge_mana_hybrid(player, card, 4, first_color, second_color, color_or_cost) != 0)
        {
          // The hybrid payment already included the activation's cost modifiers.
          generic_activated_ability(player, card, EVENT_ACTIVATE,
                                    GAA_SACRIFICE_ME | GAA_DO_NOT_RECALCULATE_ACTIVATION_COST,
                                    MANACOST0, 0, NULL, NULL);
        }
        if (spell_fizzled == 1)
        {
          untap_card_no_event(player, card);
          count_mana();
        }
        tapped_for_mana_color = -1;
        return 0;
      }
    }
    else
    {
      instance->info_slot = CHOICE_MANA;
    }
    event = EVENT_ACTIVATE;
  }

  return mana_producer(player, card, event);
}

static void mentor(int player, int card, event_t event){
	//Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.required_state = TARGET_STATE_ATTACKING;
		td.power_requirement = (get_power(player, card) - 1) | TARGET_PT_LESSER_OR_EQUAL;
		td.allow_cancel = 0;

		card_instance_t *instance = get_card_instance(player, card);

		instance->number_of_targets = 0;

		char buffer[75];
		scnprintf(buffer, 75, " Choose target attacking creature with power %d or less.", (get_power(player, card)-1));
		if( can_target(&td) && new_pick_target(&td, buffer, 0, GS_LITERAL_PROMPT) ){
			add_1_1_counter(player, card, instance->targets[0].player, instance->targets[0].card);
		}
	}
	return;
}

int hybrid_split_card(int player, int card, event_t event, int card_id_first_half, int can_play_first_half, int priority_first_half,
						int id_second_half, int can_play_second_half, int priority_second_half/*, int mcolor_hybrid*/
  ){
	modify_cost_for_hybrid_spells(player, card, event, 0);
	return generic_split_card(player, card, event, card_id_first_half, can_play_first_half, priority_first_half, id_second_half, can_play_second_half, priority_second_half);
}

	/*
	CARD_ID_AFFECTIONATE_INDRIK	19278 => 0x200ede6 card_somberwald_stag
	Affectionate Indrik	|5|G
	Creature - Beast 4/4
	When ~ enters the battlefield, you may have it fight target creature you don't control. (Each deals damage equal to its power to the other.)
	*/

int card_arboretum_elemental(int player, int card, event_t event){
	/*
	CARD_ID_ARBORETUM_ELEMENTAL	19279
	Arboretum Elemental	|7|G|G
	Creature - Elemental 7/5
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Hexproof (This creature can't be the target of spells or abilities your opponents control.)
	*/
	hexproof(player, card, event);
	return generic_spell_with_convoke(player, card, event);
}

	/*
	CARD_ID_ARCLIGHT_PHOENIX	19280
	Arclight Phoenix	|3|R
	Creature - Phoenix 3/2
	Flying, haste
	At the beginning of combat on your turn, if you've cast three or more instant and sorcery spells this turn, return ~ from your graveyard to the battlefield.
	*/

	/*
	CARD_ID_ARTFUL_TAKEDOWN	19281
	Artful Takedown	|2|U|B
	Instant
	Choose one or both -
	* Tap target creature.
	* Target creature gets -2/-4 until end of turn.
	*/

int card_assassins_trophy(int player, int card, event_t event){
	/*
	CARD_ID_ASSASSINS_TROPHY	19282
	Assassin's Trophy	|B|G
	Instant
	Destroy target permanent an opponent controls. Its controller may search their library for a basic land card, put it onto the battlefield, then shuffle their library.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.allowed_controller = 1-player;

	card_instance_t *instance = get_card_instance( player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
			int choice = 0;
			if( instance->targets[0].player != AI ){
				choice = do_dialog(instance->targets[0].player, player, card, -1, -1, " Search a basic land\n Pass", 0);
			}
			if( choice == 0 ){
				test_definition_t this_test;
				new_default_test_definition(&this_test, TYPE_LAND, "Select a basic land card.");
				this_test.subtype = SUBTYPE_BASIC;
				new_global_tutor(instance->targets[0].player, instance->targets[0].player, TUTOR_FROM_DECK, TUTOR_PLAY, 0,
								AI_FIRST_FOUND, &this_test);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td, "Select target permanent an opponent controls.", 1, NULL);
}

	/*
	CARD_ID_ASSEMBLE	19283
	Assemble	|4|G|W(null-expansion)
	Instant
	Create three 2/2 |Sgreen and |Swhite Elf Knight creature tokens with vigilance.
	*/

	/*
	CARD_ID_ASSURE	19284
	Assure	|GW|GW(null-expansion)
	Instant
	Put a +1/+1 counter on target creature. That creature gains indestructible until end of turn.
	*/

	/*
	CARD_ID_ASSURE_ASSEMBLE	19285
	Assure // Assemble	|GW|GW|/|4|G|W
	Instant // Instant
	Put a +1/+1 counter on target creature. That creature gains indestructible until end of turn.
	//
	Create three 2/2 |Sgreen and |Swhite Elf Knight creature tokens with vigilance.
	*/

	/*
	CARD_ID_ATTENDANT_OF_VRASKA	19286
	Attendant of Vraska	|1|B|G
	Creature - Zombie Soldier 3/3
	When ~ dies, if you control a Vraska planeswalker, you gain life equal to ~'s power.
	*/

int card_aurelia_exemplar_of_justice(int player, int card, event_t event){
	/*
	CARD_ID_AURELIA_EXEMPLAR_OF_JUSTICE	19287
	Aurelia, Exemplar of Justice	|2|R|W
	Legendary Creature - Angel 2/5
	Flying
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	At the beginning of combat on your turn, choose up to one target creature you control. Until end of turn, that creature gets +2/+0, gains trample if it's |Sred, and gains vigilance if it's |Swhite.
	*/
	check_legend_rule(player, card, event);
	mentor(player, card, event);

	if( beginning_of_combat(player, card, event, player) ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.allowed_controller = player;
		td.allow_cancel = 2;
		if( can_target(&td) && new_pick_target(&td, "TARGET_CREATURE_YOU_CONTROL", 0, 0) ){
			card_instance_t* instance = get_card_instance(player, card);
			color_test_t colors = get_color(instance->targets[0].player, instance->targets[0].card);
			pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 2, 0, colors & COLOR_TEST_RED ? KEYWORD_TRAMPLE : 0, colors & COLOR_TEST_WHITE ? SP_KEYWORD_VIGILANCE : 0);
		}
	}

	return 0;
}

int card_barging_sergeant(int player, int card, event_t event){
	/*
	CARD_ID_BARGING_SERGEANT	19288
	Barging Sergeant	|4|R
	Creature - Minotaur Soldier 4/2
	Haste
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	*/
	haste(player, card, event);
	mentor(player, card, event);
	return 0;
}


	/*
	CARD_ID_BARRIER_OF_BONES	19289
	Barrier of Bones	|B
	Creature - Skeleton Wall 0/3
	Defender
	When ~ enters the battlefield, surveil 1. (Look at the top card of your library. You may put that card into your graveyard.)
	*/

	/*
	CARD_ID_BARTIZAN_BATS	19290 => 0x401000 vanilla
	Bartizan Bats	|3|B
	Creature - Bat 3/1
	Flying (This creature can't be blocked except by creatures with flying or reach.)
	*/

int card_beacon_bolt(int player, int card, event_t event){
	/*
	CARD_ID_BEACON_BOLT	19291
	Beacon Bolt	|1|U|R
	Sorcery
	~ deals damage to target creature equal to the total number of instant and sorcery cards you own in exile and in your graveyard.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_BEACON_BOLT);

	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	if( event == EVENT_CAN_CAST )
		return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);

	if( event == EVENT_RESOLVE_SPELL ){
		int amt = count_rfg_by_type(player, TYPE_SPELL) + count_graveyard_by_type(player, TYPE_SPELL);
		damage_target0(player, card, amt);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

	/*
	CARD_ID_BEAMSPLITTER_MAGE	19292
	Beamsplitter Mage	|U|R
	Creature - Vedalken Wizard 2/2
	Whenever you cast an instant or sorcery spell that targets only ~, if you control one or more other creatures that spell could target, choose one of those creatures. Copy that spell. The copy targets the chosen creature.
	*/

int card_beast_whisperer(int player, int card, event_t event){
	/*
	CARD_ID_BEAST_WHISPERER	19293
	Beast Whisperer	|2|G|G
	Creature - Elf Druid 2/3
	Whenever you cast a creature spell, draw a card.
	*/

	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_CREATURE, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){		
		draw_cards(player, 1);
	}

	return 0;
}

int card_blade_instructor(int player, int card, event_t event){
	/*
	CARD_ID_BLADE_INSTRUCTOR	19295
	Blade Instructor	|2|W
	Creature - Human Soldier 3/1
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	*/
	mentor(player, card, event);
	return 0;
}

	/*
	CARD_ID_BLOOD_OPERATIVE	19296
	Blood Operative	|1|B|B
	Creature - Vampire Assassin 3/1
	Lifelink
	When ~ enters the battlefield, you may exile target card from a graveyard.
	Whenever you surveil, if ~ is in your graveyard, you may pay 3 life. If you do, return ~ to your hand.
	*/

	/*
	CARD_ID_BOOK_DEVOURER	19297
	Book Devourer	|5|R
	Creature - Beast 4/5
	Trample
	Whenever ~ deals combat damage to a player, you may discard all the cards in your hand. If you do, draw that many cards.
	*/

int card_boros_challenger(int player, int card, event_t event){
	/*
	CARD_ID_BOROS_CHALLENGER	19298
	Boros Challenger	|R|W
	Creature - Human Soldier 2/3
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	|2|R|W: ~ gets +1/+1 until end of turn.
	*/
	mentor(player, card, event);
	return generic_shade(player, card, event, 0, MANACOST_XRW(2,1,1), 1, 1, 0, 0);
}

	/*
	CARD_ID_BOROS_LOCKET	19299
	Boros Locket	|3
	Artifact
	|T: Add |R or |W.
	|RW|RW|RW|RW, |T, Sacrifice ~: Draw two cards.
	*/

	/*
	CARD_ID_BOUNTY_AGENT	19300
	Bounty Agent	|1|W
	Creature - Human Soldier 2/2
	Vigilance
	|T, Sacrifice ~: Destroy target legendary permanent that's an artifact, creature, or enchantment.
	*/

	/*
	CARD_ID_BOUNTY_OF_MIGHT	19301
	Bounty of Might	|4|G|G
	Instant
	Target creature gets +3/+3 until end of turn.
	Target creature gets +3/+3 until end of turn.
	Target creature gets +3/+3 until end of turn.
	*/

	/*
	CARD_ID_BURGLAR_RAT	19302 => 0x200ccee card_lilianas_specter
	Burglar Rat	|1|B
	Creature - Rat 1/1
	When ~ enters the battlefield, each opponent discards a card.
	*/

int card_camaraderie(int player, int card, event_t event){
	/*
	CARD_ID_CAMARADERIE	19303
	Camaraderie	|4|G|W
	Sorcery
	You gain X life and draw X cards, where X is the number of creatures you control. Creatures you control get +1/+1 until end of turn.
	*/
	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	if( event == EVENT_RESOLVE_SPELL ){
		int amount = count_permanents_by_type(player, TYPE_CREATURE);
		gain_life(player, amount);
		draw_cards(player, amount);
		pump_creatures_until_eot_merge_pt(player, card, player, 1,1, NULL);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

	/*
	CARD_ID_CANDLELIGHT_VIGIL	19304
	Candlelight Vigil	|3|W
	Enchantment - Aura
	Enchant creature
	Enchanted creature gets +3/+2 and has vigilance.
	*/

	/*
	CARD_ID_CAPTURE_SPHERE	19305 => 0x200485f card_claustrophobia
	Capture Sphere	|3|U
	Enchantment - Aura
	Flash
	Enchant creature
	When ~ enters the battlefield, tap enchanted creature.
	Enchanted creature doesn't untap during its controller's untap step.
	*/

	/*
	CARD_ID_CENTAUR_PEACEMAKER	19306
	Centaur Peacemaker	|1|G|W
	Creature - Centaur Cleric 3/3
	When ~ enters the battlefield, each player gains 4 life.
	*/

	/*
	CARD_ID_CHAMBER_SENTRY	19307
	Chamber Sentry	|X
	Artifact Creature - Construct 0/0
	~ enters the battlefield with a +1/+1 counter on it for each color of mana spent to cast it.
	|X, |T, Remove X +1/+1 counters from ~: It deals X damage to any target.
	|W|U|B|R|G: Return ~ from your graveyard to your hand.
	*/

int card_chance_for_glory(int player, int card, event_t event){
	/*
	CARD_ID_CHANCE_FOR_GLORY	19308
	Chance for Glory	|1|R|W
	Instant
	Creatures you control gain indestructible. Take an extra turn after this one. At the beginning of that turn's end step, you lose the game.
	*/
	if( event == EVENT_RESOLVE_SPELL ){
		pump_creatures_until_eot(player, card, player, 1, 0, 0, 0, SP_KEYWORD_INDESTRUCTIBLE | SP_KEYWORD_DOES_NOT_END_AT_EOT, NULL);
		int legacy = time_walk_effect(player, card);
		if( legacy >= 0 ){
			get_card_instance(player, legacy)->targets[1].player = 1;
			alternate_legacy_text(2, player, legacy);
		}
		kill_card(player, card, KILL_DESTROY);
		return 0;
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_CHARNEL_TROLL	19309
	Charnel Troll	|1|B|G
	Creature - Troll 4/4
	Trample
	At the beginning of your upkeep, exile a creature card from your graveyard. If you do, put a +1/+1 counter on ~. Otherwise, sacrifice it.
	|B|G, Discard a creature card: Put a +1/+1 counter on ~.
	*/

int card_chemisters_insight(int player, int card, event_t event){
	/*
	CARD_ID_CHEMISTERS_INSIGHT	19310
	Chemister's Insight	|3|U
	Instant
	Draw two cards.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_CHEMISTERS_INSIGHT);

	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	if(event == EVENT_RESOLVE_SPELL){
		draw_cards(player, 2);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_circuitous_route(int player, int card, event_t event){
	/*
	CARD_ID_CIRCUITOUS_ROUTE	19311
	Circuitous Route	|3|G
	Sorcery
	Search your library for up to two basic land cards and/or Gate cards, put them onto the battlefield tapped, then shuffle your library.
	*/

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += (get_total_available_lands(player) < 6 ? 48 : -24);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_LAND, "Choose a basic land card or Gate card.");
		test.subtype = SUBTYPE_BASIC;
		test.sub2 = SUBTYPE_GATE;
		test.subtype_flag = F2_MULTISUBTYPE;
		test.qty = 2;
		test.no_shuffle = 1;
		new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_PLAY_TAPPED, 0, AI_MAX_VALUE, &test);
		shuffle(player);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_CITYWATCH_SPHINX	19312
	Citywatch Sphinx	|5|U
	Creature - Sphinx 5/4
	Flying
	When ~ dies, surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

	/*
	CARD_ID_CITYWIDE_BUST	19313
	Citywide Bust	|1|W|W
	Sorcery
	Destroy all creatures with toughness 4 or greater.
	*/

	/*
	CARD_ID_COLLAR_THE_CULPRIT	19314 (== Sungold Barrage in Midnight Hunt, but that's not in)
	Collar the Culprit	|3|W
	Instant
	Destroy target creature with toughness 4 or greater.
	*/

	/*
	CARD_ID_COMMAND_THE_STORM	19315
	Command the Storm	|4|R
	Instant
	~ deals 5 damage to target creature.
	*/

	/*
	CARD_ID_CONCLAVE_CAVALIER	19316
	Conclave Cavalier	|G|G|W|W
	Creature - Centaur Knight 4/4
	Vigilance
	When ~ dies, create two 2/2 |Sgreen and |Swhite Elf Knight creature tokens with vigilance.
	*/

	/*
	CARD_ID_CONCLAVE_GUILDMAGE	19317
	Conclave Guildmage	|G|W
	Creature - Elf Cleric 2/2
	|G, |T: Creatures you control gain trample until end of turn.
	|5|W, |T: Create a 2/2 |Sgreen and |Swhite Elf Knight creature token with vigilance.
	*/

int card_conclave_tribunal(int player, int card, event_t event){
	/*
	CARD_ID_CONCLAVE_TRIBUNAL	19318
	Conclave Tribunal	|3|W
	Enchantment
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	When ~ enters the battlefield, exile target nonland permanent an opponent controls until ~ leaves the battlefield.
	*/
	return_from_oblivion(player, card, event);
	generic_spell_with_convoke(player, card, event);

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

  if (event == EVENT_ETB_ABILITY){
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_PERMANENT);
	  td.illegal_type = TYPE_LAND;
	  td.allowed_controller = 1-player;

	  if (can_target(&td)
		  && new_pick_target(&td, "Select target nonland permanent an opponent controls.", 0, GS_LITERAL_PROMPT))
		{
		  card_instance_t* inst = get_card_instance(player, card);
		  obliviation(player, card, inst->targets[0].player, inst->targets[0].card);
		  inst->number_of_targets = 0;
		}
	}

	return global_enchantment(player, card, event);
}

	/*
	CARD_ID_CONCOCT	19319
	Concoct	|3|U|B(null-expansion)
	Sorcery
	Surveil 3, then return a creature card from your graveyard to the battlefield.
	*/

	/*
	CARD_ID_CONNIVE	19320
	Connive	|2|UB|UB(null-expansion)
	Sorcery
	Gain control of target creature with power 2 or less.
	*/

	/*
	CARD_ID_CONNIVE_CONCOCT	19321
	Connive // Concoct	|2|UB|UB|/|3|U|B
	Sorcery // Sorcery
	Gain control of target creature with power 2 or less.
	//
	Surveil 3, then return a creature card from your graveyard to the battlefield.
	*/

	/*
	CARD_ID_COSMOTRONIC_WAVE	19322
	Cosmotronic Wave	|3|R
	Sorcery
	~ deals 1 damage to each creature your opponents control. Creatures your opponents control can't block this turn.
	*/

int card_crackling_drake(int player, int card, event_t event){
	/*
	CARD_ID_CRACKLING_DRAKE	19323
	Crackling Drake	|U|U|R|R
	Creature - Drake 100/4
	Flying
	~'s power is equal to the total number of instant and sorcery cards you own in exile and in your graveyard.
	When ~ enters the battlefield, draw a card.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY )
		draw_a_card(player);

	if(event == EVENT_POWER && affect_me(player, card)){
		set_characteristic_pt(count_rfg_by_type(player, TYPE_SPELL) + count_graveyard_by_type(player, TYPE_SPELL));
	}

	return 0;
}

int card_creeping_chill(int player, int card, event_t event){
	/*
	CARD_ID_CREEPING_CHILL	19324
	Creeping Chill	|3|B
	Sorcery
	~ deals 3 damage to each opponent and you gain 3 life.
	When ~ is put into your graveyard from your library, you may exile it. If you do, ~ deals 3 damage to each opponent and you gain 3 life.
	*/
	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		damage_player(1-player, 3, player, card);
		gain_life(player, 3);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_crush_contraband(int player, int card, event_t event){
	/*
	CARD_ID_CRUSH_CONTRABAND	19325
	Crush Contraband	|3|W
	Instant
	Choose one or both -
	* Exile target artifact.
	* Exile target enchantment.
	*/
	if (IS_GS_EVENT(player, card, event)){
		target_definition_t td_a;
		default_target_definition(player, card, &td_a, TYPE_ARTIFACT);

		target_definition_t td_e;
		default_target_definition(player, card, &td_e, TYPE_ENCHANTMENT);

		int can_art, can_opp_art, can_ench, can_opp_ench;
		if (event == EVENT_RESOLVE_SPELL)
			can_art = 0, can_opp_art = 0, can_ench = 0, can_opp_ench = 0;
		else{
			can_art = can_target(&td_a);
			can_ench = can_target(&td_e);
			if (player != AI || !can_art)
				can_opp_art = 0;
			else{
				target_definition_t td_opp_a;
				default_target_definition(player, card, &td_opp_a, TYPE_ARTIFACT);
				td_opp_a.allowed_controller = 1-player;
				can_opp_art = can_target(&td_opp_a);
			}
			if (player != AI || !can_ench)
				can_opp_ench = 0;
			else{
				target_definition_t td_opp_e;
				default_target_definition(player, card, &td_opp_e, TYPE_ENCHANTMENT);
				td_opp_e.allowed_controller = 1-player;
				can_opp_ench = can_target(&td_opp_e);
			}
		}

		enum
		{
		CHOICE_ARTIFACT = 1,
		CHOICE_ENCHANTMENT = 2,
		CHOICE_BOTH = 3,
		} choice = DIALOG(player, card, event, DLG_RANDOM,
						"Exile artifact", can_art, can_opp_art ? 5 : 1,
						"Exile enchantment", can_ench, can_opp_ench ? 5 : 1,
						"Both", can_art && can_ench, can_opp_art && can_opp_ench ? 25 : 3);

		if (event == EVENT_CAN_CAST)
			return choice;
		else if (event == EVENT_CAST_SPELL && affect_me(player, card)){
			card_instance_t* instance = get_card_instance(player, card);
			instance->number_of_targets = 0;

			if (choice & CHOICE_ARTIFACT){
				new_pick_target(&td_a, "TARGET_ARTIFACT", 0, 1);
			}

			if (choice & CHOICE_ENCHANTMENT)
				new_pick_target(&td_e, "TARGET_ENCHANTMENT", (choice & CHOICE_ARTIFACT) ? 1 : 0, 1);	//it has to do this because of how validate_target() works if targ_number > number_of_targets-1
		}
	  else {	// EVENT_RESOLVE_SPELL
			card_instance_t* instance = get_card_instance(player, card);

			if( (choice & CHOICE_ARTIFACT) && validate_target(player, card, &td_a, 0) )
			{
			  kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
			}
			if ((choice & CHOICE_ENCHANTMENT) && validate_target(player, card, &td_e, (choice & CHOICE_ARTIFACT) ? 1 : 0))	//as above
			{
			  kill_card(instance->targets[(choice & CHOICE_ARTIFACT) ? 1 : 0].player, instance->targets[(choice & CHOICE_ARTIFACT) ? 1 : 0].card, KILL_EXILE);	//as above
			}
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return 0;
}

	/*
	CARD_ID_DARKBLADE_AGENT	19326
	Darkblade Agent	|1|U|B
	Creature - Human Assassin 2/3
	As long as you've surveilled this turn, ~ has deathtouch and "Whenever this creature deals combat damage to a player, you draw a card."
	*/

int card_dawn_of_hope(int player, int card, event_t event){
	/*
	CARD_ID_DAWN_OF_HOPE	19327
	Dawn of Hope	|1|W
	Enchantment
	Whenever you gain life, you may pay |2. If you do, draw a card.
	|3|W: Create a 1/1 |Swhite Soldier creature token with lifelink.
	*/
	if (trigger_gain_life(player, card, event, player, RESOLVE_TRIGGER_AI(player))){
		if( has_mana(player, COLOR_ANY, 2) && charge_mana_while_resolving(player, card, EVENT_RESOLVE_TRIGGER, player, COLOR_ANY, 2) ){
			draw_cards(player, 1);
		}
	}
	if( !IS_GAA_EVENT(event) )
		return global_enchantment(player, card, event);
	if( event == EVENT_RESOLVE_ACTIVATION ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SOLDIER, &token);
		token.s_key_plus = SP_KEYWORD_LIFELINK;
		generate_token(&token);
	}
	return generic_activated_ability(player, card, event, 0, MANACOST_XW(3,1), 0, NULL, NULL);
}

	/*
	CARD_ID_DAZZLING_LIGHTS	19328
	Dazzling Lights	|U
	Instant
	Target creature gets -3/-0 until end of turn.
	Surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

	/*
	CARD_ID_DEADLY_VISIT	19329
	Deadly Visit	|3|B|B
	Sorcery
	Destroy target creature.
	Surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

int card_deafening_clarion(int player, int card, event_t event){
	/*
	CARD_ID_DEAFENING_CLARION	19330
	Deafening Clarion	|1|R|W
	Sorcery
	Choose one or both -
	* ~ deals 3 damage to each creature.
	* Creatures you control gain lifelink until end of turn.
	*/
	if (IS_CASTING(player, card, event)){
		enum
		{
		CHOICE_DAMAGE = 1,
		CHOICE_LIFELINK = 2,
		CHOICE_BOTH = 3,
		} choice = DIALOG(player, card, event, DLG_RANDOM,
						"Damage all creatures", 1, 5,
						"Your creatures gain lifelink", 1, 5,
						"Both", 1, 7);

		if (event == EVENT_CAN_CAST)
			return choice;
		else if (event == EVENT_CAST_SPELL && affect_me(player, card)){
			return basic_spell(player, card, event);
		}
		else{	// EVENT_RESOLVE_SPELL
			if( choice & CHOICE_DAMAGE ){
				test_definition_t test;
				default_test_definition(&test, TYPE_CREATURE);
				new_damage_all(player, card, ANYBODY, 3, NDA_ALL_CREATURES, &test);
			}

			if( choice & CHOICE_LIFELINK )
				pump_subtype_until_eot(player, card, player, -1, 0, 0, 0, SP_KEYWORD_LIFELINK);

			kill_card(player, card, KILL_DESTROY);
		}
	}

	return 0;
}

	/*
	CARD_ID_DEMOTION	19331
	Demotion	|W
	Enchantment - Aura
	Enchant creature
	Enchanted creature can't block, and its activated abilities can't be activated.
	*/

	/*
	CARD_ID_DEVIOUS_COVER_UP	19332
	Devious Cover-Up	|2|U|U
	Instant
	Counter target spell. If that spell is countered this way, exile it instead of putting it into its owner's graveyard. You may shuffle up to four target cards from your graveyard into your library.
	*/

	/*
	CARD_ID_DEVKARIN_DISSIDENT	19333
	Devkarin Dissident	|1|G
	Creature - Elf Warrior 2/2
	|4|G: ~ gets +2/+2 until end of turn.
	*/

	/*
	CARD_ID_DIMIR_INFORMANT	19334
	Dimir Informant	|2|U
	Creature - Human Rogue 1/4
	When ~ enters the battlefield, surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

	/*
	CARD_ID_DIMIR_LOCKET	19335
	Dimir Locket	|3
	Artifact
	|T: Add |U or |B.
	|UB|UB|UB|UB, |T, Sacrifice ~: Draw two cards.
	*/

	/*
	CARD_ID_DIMIR_SPYBUG	19336
	Dimir Spybug	|U|B
	Creature - Insect 1/1
	Flying
	Menace (This creature can't be blocked except by two or more creatures.)
	Whenever you surveil, put a +1/+1 counter on ~.
	*/

int card_direct_current(int player, int card, event_t event)
{
  /* Direct Current	|1|R|R
   * Sorcery
   * ~ deals 2 damage to any target.
   * Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.) */

  target_definition_t td;
  if ((event == EVENT_GRAVEYARD_ABILITY) || (event == EVENT_PAY_FLASHBACK_COSTS))
  {
    return jumpstart(player, card, event, 0x4b89);
  }
  if (event == EVENT_CAN_CAST)
  {
    default_target_definition(player, card, &td, 2);
    td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
    return generic_spell(player, card, EVENT_CAN_CAST, 1, &td, "TARGET_ANY", 1, NULL);
  }
  if (event == EVENT_CAST_SPELL)
  {
    if (card != affected_card)
    {
      return 0;
    }
    if (player != affected_card_controller)
    {
      return 0;
    }
  }
  else
  {
    if ((event == EVENT_RESOLVE_SPELL) || (event == EVENT_CAN_CHANGE_TARGET))
    {
      default_target_definition(player, card, &td, 2);
      td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
      if (event == EVENT_RESOLVE_SPELL)
      {
        if (valid_target(&td))
          damage_target0(player, card, 2);
        kill_card(player, card, KILL_DESTROY);
      }
      return generic_spell(player, card, event, 1, &td, "TARGET_ANY", 1, NULL);
    }
    if (event != EVENT_CHANGE_TARGET)
    {
      return 0;
    }
  }
  default_target_definition(player, card, &td, 2);
  td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
  return generic_spell(player, card, event, 1, &td, "TARGET_ANY", 1, NULL);
}

	/*
	CARD_ID_DISCOVERY	19338
	Discovery	|1|UB(null-expansion)
	Sorcery
	Surveil 2, then draw a card. (To surveil 2, look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

int card_discovery_dispersal(int player, int card, event_t event){
	/*
	CARD_ID_DISCOVERY_DISPERSAL	19339
	Discovery // Dispersal	|1|UB|/|3|U|B
	Sorcery // Instant
	Surveil 2, then draw a card. (To surveil 2, look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	//
	Each opponent returns a nonland permanent they control with the highest converted mana cost among permanents they control to its owner's hand, then discards a card.
	*/

	if( ! IS_GS_EVENT(player, card, event) ){
		return hybrid_split_card(player, card, event, CARD_ID_DISCOVERY, can_sorcery_be_played(player, event), 6, CARD_ID_DISPERSAL, 1, 10);
	}

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & 1) ){
			surveil(player, 2);
			draw_a_card(player);
		}
		if( (instance->info_slot & 2) ){
			instance->targets[0].player = instance->targets[0].card = -1;
			int max_t = -1;
			int count = active_cards_count[1-player]-1;
			int doubles_count = 1;
			while( count > -1 ){
					if( in_play(1-player, count) && is_what(1-player, count, TYPE_CREATURE) ){
						if( get_cmc(1-player, count) > max_t ){
							instance->targets[0].player = 1-player;
							instance->targets[0].card = count;
							doubles_count = 1;
							max_t = get_cmc(1-player, count);
						}
						else if( get_cmc(1-player, count) == max_t ){
								doubles_count++;
						}
					}
					count--;
			}
			if( doubles_count > 1 ){
				target_definition_t td;
				default_target_definition(player, card, &td, TYPE_CREATURE);
				td.allowed_controller = 1-player;
				td.preferred_controller = 1-player;
				td.who_chooses = 1-player	;
				td.illegal_abilities = 0;
				td.allow_cancel = 0;
				td.extra = max_t;
				td.special = TARGET_SPECIAL_CMC_GREATER_OR_EQUAL;
				char msg[100];
				scnprintf(msg, 100, "Select a creature you control with CMC %d.", max_t);
				instance->number_of_targets = 0;
				new_pick_target(&td, msg, 0, GS_LITERAL_PROMPT);
			}

			if( instance->targets[0].player != -1 && instance->targets[0].card != -1 ){
				bounce_permanent(instance->targets[0].player, instance->targets[0].card);
			}
			discard(1-player, 0, player);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return hybrid_split_card(player, card, event, CARD_ID_DISCOVERY, can_sorcery_be_played(player, event), 6, CARD_ID_DISPERSAL, 1, 10);
}

int card_disinformation_campaign(int player, int card, event_t event){
	/*
	CARD_ID_DISINFORMATION_CAMPAIGN	19340
	Disinformation Campaign	|1|U|B
	Enchantment
	When ~ enters the battlefield, you draw a card and each opponent discards a card.
	Whenever you surveil, return ~ to its owner's hand.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if (event == EVENT_ETB_ABILITY){
		draw_a_card(player);
		discard(1-player, DISC_CAUSED, player);
	}
	if( event == EVENT_SURVEIL && affected_card_controller == player && !is_humiliated(player, card, AL_TRIG) )
		bounce_permanent(player, card);

	return global_enchantment(player, card, event);
}

	/*
	CARD_ID_DISPERSAL	19341
	Dispersal	|3|U|B(null-expansion)
	Instant
	Each opponent returns a nonland permanent they control with the highest converted mana cost among permanents they control to its owner's hand, then discards a card.
	*/

	/*
	CARD_ID_DISTRICT_GUIDE	19342 => 0x2007690 card_gatecreeper_vine
	District Guide	|2|G
	Creature - Elf Scout 2/2
	When ~ enters the battlefield, you may search your library for a basic land card or Gate card, reveal it, put it into your hand, then shuffle your library.
	*/

	/*
	CARD_ID_DIVINE_VISITATION	19343
	Divine Visitation	|3|W|W
	Enchantment
	If one or more creature tokens would be created under your control, that many 4/4 |Swhite Angel creature tokens with flying and vigilance are created instead.
	*/

int card_doom_whisperer(int player, int card, event_t event){
	/*
	CARD_ID_DOOM_WHISPERER	19344
	Doom Whisperer	|3|B|B
	Creature - Nightmare Demon 6/6
	Flying, trample
	Pay 2 life: Surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/
	if( !IS_GAA_EVENT(event) )
		return 0;

	if( event == EVENT_RESOLVE_ACTIVATION )
		surveil(player, 2);

	return generic_activated_ability(player, card, event, 0, MANACOST0, 2, NULL, NULL);
}

	/*
	CARD_ID_DOUSER_OF_LIGHTS	19345
	Douser of Lights	|4|B
	Creature - Horror 4/5
	*/

	/*
	CARD_ID_DREAM_EATER	19346
	Dream Eater	|4|U|U
	Creature - Nightmare Sphinx 4/3
	Flash
	Flying
	When ~ enters the battlefield, surveil 4. When you do, you may return target nonland permanent an opponent controls to its owner's hand. (To surveil 4, look at the top four cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

	/*
	CARD_ID_DROWNED_SECRETS	19347
	Drowned Secrets	|1|U
	Enchantment
	Whenever you cast a |Sblue spell, target player puts the top two cards of their library into their graveyard.
	*/

int card_electrostatic_field(int player, int card, event_t event){
	/*
	CARD_ID_ELECTROSTATIC_FIELD	19348
	Electrostatic Field	|1|R
	Creature - Wall 0/4
	Defender
	Whenever you cast an instant or sorcery spell, ~ deals 1 damage to each opponent.
	*/
	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_SPELL, NULL, player, card);	

	if( event == EVENT_SP_ABILITY )
		damage_player(1-player, 1, player, card);

	return 0;
}

	/*
	CARD_ID_ELF_KNIGHT	19349
	Elf Knight	""(token)
	Creature - Elf Knight 2/2
	Vigilance
	*/

int card_emmara_soul_of_the_accord(int player, int card, event_t event){
	/*
	CARD_ID_EMMARA_SOUL_OF_THE_ACCORD	19350
	Emmara, Soul of the Accord	|G|W
	Legendary Creature - Elf Cleric 2/2
	Whenever ~ becomes tapped, create a 1/1 |Swhite Soldier creature token with lifelink.
	*/
	check_legend_rule(player, card, event);
	if( event == EVENT_TAP_CARD && affect_me(player, card) && ! is_humiliated(player, card, AL_TRIG) ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SOLDIER, &token);
		token.s_key_plus = SP_KEYWORD_LIFELINK;
		generate_token(&token);
	}
	return 0;
}

	/*
	CARD_ID_ENHANCED_SURVEILLANCE	19351
	Enhanced Surveillance	|1|U
	Enchantment
	You may look at an additional two cards each time you surveil.
	Exile ~: Shuffle your graveyard into your library.
	*/

	/*
	CARD_ID_ERRATIC_CYCLOPS	19352
	Erratic Cyclops	|3|R
	Creature - Cyclops Shaman 0/8
	Trample
	Whenever you cast an instant or sorcery spell, ~ gets +X/+0 until end of turn, where X is that spell's converted mana cost.
	*/

	/*
	CARD_ID_ERSTWHILE_TROOPER	19353
	Erstwhile Trooper	|1|B|G
	Creature - Zombie Soldier 2/2
	Discard a creature card: ~ gets +2/+2 and gains trample until end of turn. Activate this ability only once each turn.
	*/

	/*
	CARD_ID_ETRATA_THE_SILENCER	19354
	Etrata, the Silencer	|2|U|B
	Legendary Creature - Vampire Assassin 3/5
	~ can't be blocked.
	Whenever ~ deals combat damage to a player, exile target creature that player controls and put a hit counter on that card. That player loses the game if they own three or more exiled cards with hit counters on them. ~'s owner shuffles ~ into their library.
	*/

	/*
	CARD_ID_EXPANSION	19355
	Expansion	|UR|UR(null-expansion)
	Instant
	Copy target instant or sorcery spell with converted mana cost 4 or less. You may choose new targets for the copy.
	*/

int card_expansion_explosion(int player, int card, event_t event){
	/*
	CARD_ID_EXPANSION_EXPLOSION	19356
	Expansion // Explosion	|UR|UR|/|X|U|U|R|R
	Instant // Instant
	Copy target instant or sorcery spell with converted mana cost 4 or less. You may choose new targets for the copy.
	//
	Explosion deals X damage to any target. Target player draws X cards.
	*/
	target_definition_t td_spell;
	counterspell_target_definition(player, card, &td_spell, TYPE_INSTANT | TYPE_SORCERY);
	td_spell.extra = 4;
	td_spell.special |= TARGET_SPECIAL_CMC_LESSER_OR_EQUAL;

	target_definition_t td_any;
	default_target_definition(player, card, &td_any, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td_any.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	target_definition_t td_player;
	default_target_definition(player, card, &td_player, 0);
	td_player.zone = TARGET_ZONE_PLAYERS;

	if( event == EVENT_PLAY_FIRST_HALF ){
		return twincast(player, card, EVENT_CAST_SPELL, &td_spell, 0);
	}

	if( event == EVENT_PLAY_SECOND_HALF ){
		new_pick_target(&td_any, "Select target for damage", 0, 1 | GS_LITERAL_PROMPT);
		new_pick_target(&td_player, "Select target player to draw cards", 1, 1 | GS_LITERAL_PROMPT);
		return generic_spell(player, card, EVENT_CAST_SPELL, GS_X_SPELL, NULL, NULL, 0, NULL);
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return hybrid_split_card(player, card, event, CARD_ID_EXPANSION, counterspell(player, card, EVENT_CAN_CAST, &td_spell, 0), 5, CARD_ID_EXPLOSION, can_target(&td_any), 8);
	}

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & 1) ){
			twincast(player, card, event, &td_spell, 0);
		}
		if( (instance->info_slot & 2) && (validate_target(player, card, &td_any, 0) || validate_target(player, card, &td_player, 1)) ){
			damage_target0(player, card, x_value);
			draw_cards(instance->targets[1].player, x_value);
		}
		kill_card(player, card, KILL_DESTROY);
	}

		return hybrid_split_card(player, card, event, CARD_ID_EXPANSION, counterspell(player, card, EVENT_CAN_CAST, &td_spell, 0), 5, CARD_ID_EXPLOSION, can_target(&td_any), 8);
}

int card_experimental_frenzy(int player, int card, event_t event){
	/*
	CARD_ID_EXPERIMENTAL_FRENZY	19357
	Experimental Frenzy	|3|R
	Enchantment
	You may look at the top card of your library any time.
	You may play the top card of your library.
	You can't play cards from your hand.
	|3|R: Destroy ~.
	*/
	if( event == EVENT_MODIFY_COST_GLOBAL )
		if( affected_card_controller == player && in_hand(affected_card_controller, affected_card) && !check_state(affected_card_controller, affected_card, STATE_INVISIBLE) )
			infinite_casting_cost();

	if(!IS_GAA_EVENT(event))
		return global_enchantment(player, card, event);

	if( event == EVENT_CAN_ACTIVATE ){
		int rv, iid = deck_ptr[player][0];
		if (iid != -1 && has_mana_to_cast_iid(player, event, iid) && (rv = can_legally_play_iid_now(player, iid, event)) && !ai_is_speculating)
			return rv;

		return (deck_ptr[player][0] != -1 || generic_activated_ability(player, card, event, 0, MANACOST_X(3), 0, NULL, NULL)) && has_activation_on_stack(player, card) == NULL;
	}

	enum{
		CHOICE_REVEAL = 1,
		CHOICE_PLAY,
		CHOICE_DESTROY
	};

	if( event == EVENT_ACTIVATE ){
		int ab1 = !IS_AI(player) && deck_ptr[player][0] != -1;
		int ab2 = deck_ptr[player][0] != -1 && can_legally_play_iid_now(player, deck_ptr[player][0], event) && has_mana_to_cast_iid(player, event, deck_ptr[player][0]) && has_activation_on_stack(player, card) == NULL;
		int ab3 = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, 0, MANACOST_XR(3,1), 0, NULL, NULL);
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Check top card of deck", ab1, 0,
							"Play top card", ab2, 10,
							"Destroy Experimental Frenzy", ab3, ab2 ? -10 : 5);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_REVEAL ){
			show_deck( player, deck_ptr[player], 1, "Here's the top card of your deck", 0, str_Done );
			spell_fizzled = 1;
		}
		if( choice == CHOICE_PLAY ){
			if( charge_mana_from_id(player, -1, event, cards_data[deck_ptr[player][0]].id) ){
				play_card_in_deck_for_free(player, player, 0);
				cant_be_responded_to = 1;
			}
		}
		if( choice == CHOICE_DESTROY )
			return generic_activated_ability(player, card, event, 0, MANACOST_XR(3,1), 0, NULL, NULL);
	}

	if( event == EVENT_RESOLVE_ACTIVATION )
		if( get_card_instance(player, card)->info_slot == CHOICE_DESTROY )
			kill_card(get_card_instance(player, card)->parent_controller, get_card_instance(player, card)->parent_card, KILL_DESTROY);

	return 0;
}

	/*
	CARD_ID_EXPLOSION	19358
	Explosion	|X|U|U|R|R(null-expansion)
	Instant
	~ deals X damage to any target. Target player draws X cards.
	*/

	/*
	CARD_ID_FEARLESS_HALBERDIER	19359
	Fearless Halberdier	|2|R
	Creature - Human Warrior 3/2
	*/

	/*
	CARD_ID_FINALITY	19360
	Finality	|4|B|G(null-expansion)
	Sorcery
	You may put two +1/+1 counters on a creature you control. Then all creatures get -4/-4 until end of turn.
	*/

	/*
	CARD_ID_FIND	19361
	Find	|BG|BG(null-expansion)
	Sorcery
	Return up to two target creature cards from your graveyard to your hand.
	*/

int card_find_finality(int player, int card, event_t event){
	/*
	CARD_ID_FIND_FINALITY	19362
	Find // Finality	|BG|BG|/|4|B|G
	Sorcery // Sorcery
	Return up to two target creature cards from your graveyard to your hand.
	//
	You may put two +1/+1 counters on a creature you control. Then all creatures get -4/-4 until end of turn.
	*/
	test_definition_t test;
	new_default_test_definition(&test, TYPE_CREATURE, "Select up to two target creature cards.");

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = player;
	td.illegal_abilities = 0;
	td.allow_cancel = 2;

	if( event == EVENT_PLAY_FIRST_HALF ){
		return spell_return_up_to_n_target_cards_from_your_graveyard_to_your_hand(player, card, EVENT_CAST_SPELL, 2, &test, 0);
	}

	if( event == EVENT_PLAY_SECOND_HALF ){
		new_pick_target(&td, "SELECT_A_CREATURE_YOU_CONTROL", 0, 0);
		return 0;
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return hybrid_split_card(player, card, event, CARD_ID_FIND, spell_return_up_to_n_target_cards_from_your_graveyard_to_your_hand(player, card, EVENT_CAN_CAST, 2, &test, 0), 10, CARD_ID_FINALITY, 1, 8);
	}

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & 1) ){
			spell_return_up_to_n_target_cards_from_your_graveyard_to_your_hand(player, card, event, 2, &test, 0);
		}
		if( (instance->info_slot & 2) ){
			if(valid_target(&td))
				add_1_1_counters(player, card, instance->targets[0].player, instance->targets[0].card, 2);
			APNAP(p,{ pump_subtype_until_eot(player, card, p, -1, -4, -4, 0, 0); };);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return hybrid_split_card(player, card, event, CARD_ID_FIND, spell_return_up_to_n_target_cards_from_your_graveyard_to_your_hand(player, card, EVENT_CAN_CAST, 2, &test, 0), 10, CARD_ID_FINALITY, 1, 8);
}

	/*
	CARD_ID_FIRE_URCHIN	19363
	Fire Urchin	|1|R
	Creature - Elemental 1/3
	Trample
	Whenever you cast an instant or sorcery spell, ~ gets +1/+0 until end of turn.
	*/

int card_fireminds_research(int player, int card, event_t event){
	/*
	CARD_ID_FIREMINDS_RESEARCH	19364
	Firemind's Research	|U|R
	Enchantment
	Whenever you cast an instant or sorcery spell, put a charge counter on ~.
	|1|U, Remove two charge counters from ~: Draw a card.
	|1|R, Remove five charge counters from ~: It deals 5 damage to any target.
	*/
	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_SPELL, NULL, player, card);	

	if( event == EVENT_SP_ABILITY )		
		add_counter(player, card, player, card, COUNTER_CHARGE);

	if( ! IS_GAA_EVENT(event) ){
		return global_enchantment(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_DRAW = 1,
		CHOICE_DAMAGE
	};

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, 0, MANACOST_XU(1,1), GVC_COUNTERS(COUNTER_CHARGE, 2), NULL, NULL) )
			return 1;
		return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XR(1,1), GVC_COUNTERS(COUNTER_CHARGE, 5), &td, "TARGET_ANY");
	}

	if( event == EVENT_ACTIVATE ){
		int can_draw = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, 0, MANACOST_XU(1,1), GVC_COUNTERS(COUNTER_CHARGE, 2), NULL, NULL);
		int can_damage = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_CAN_TARGET, MANACOST_XR(1,1), GVC_COUNTERS(COUNTER_CHARGE, 5), &td, "TARGET_ANY");
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"Draw a card", can_draw, 5,
							"Deal 5 damage", can_damage, 10);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_DRAW ){
			return generic_activated_ability(player, card, event, 0, MANACOST_XU(1,1), GVC_COUNTERS(COUNTER_CHARGE, 2), NULL, NULL);
		}
		if( choice == CHOICE_DAMAGE ){
			return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XR(1,1), GVC_COUNTERS(COUNTER_CHARGE, 5), &td, "TARGET_ANY");
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_DRAW ){
			draw_a_card(player);
		}

		if( instance->info_slot == CHOICE_DAMAGE && valid_target(&td) ){
			damage_target0(player, card, 5);
		}
	}

	return 0;
}

	/*
	CARD_ID_FLIGHT_OF_EQUENAUTS	19365 => 0x2006646 card_autochthon_wurm
	Flight of Equenauts	|7|W
	Creature - Human Knight 4/5
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Flying
	*/

	/*
	CARD_ID_FLOURISH	19366
	Flourish	|4|G|W(null-expansion)
	Sorcery
	Creatures you control get +2/+2 until end of turn.
	*/

	/*
	CARD_ID_FLOWER	19367
	Flower	|GW(null-expansion)
	Sorcery
	Search your library for a basic |H2Forest or |H2Plains card, reveal it, put it into your hand, then shuffle your library.
	*/

static int is_basic_land_by_internal_id(int iid, intptr_t unused, int unused1, int unused2){
	return is_basic_land_by_id(cards_data[iid].id);
}
int card_flower_flourish(int player, int card, event_t event){
	/*
	CARD_ID_FLOWER_FLOURISH	19368
	Flower // Flourish	|GW|/|4|G|W
	Sorcery // Sorcery
	Search your library for a basic |H2Forest or |H2Plains card, reveal it, put it into your hand, then shuffle your library.
	//
	Creatures you control get +2/+2 until end of turn.
	*/
	test_definition_t this_test;
	new_default_test_definition(&this_test, TYPE_LAND,
								get_hacked_land_text(player, card, "Select a basic %s or %s card.", SUBTYPE_FOREST, SUBTYPE_PLAINS));
	this_test.subtype = get_hacked_subtype(player, card, SUBTYPE_FOREST);
	this_test.sub2 = get_hacked_subtype(player, card, SUBTYPE_PLAINS);
	this_test.subtype_flag = F2_MULTISUBTYPE;
	this_test.special_selection_function = &is_basic_land_by_internal_id;

	if( ! IS_GS_EVENT(player, card, event) ){
		return hybrid_split_card(player, card, event, CARD_ID_FLOWER, 1, 10, CARD_ID_FLOURISH, 1, 8);
	}

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & 1) ){
			new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 0, AI_MAX_VALUE, &this_test);
		}
		if( (instance->info_slot & 2) ){
			pump_subtype_until_eot(player, card, player, -1, 2, 2, 0, 0);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return hybrid_split_card(player, card, event, CARD_ID_FLOWER, 1, 10, CARD_ID_FLOURISH, 1, 8);
}

	/*
	CARD_ID_FRESH_FACED_RECRUIT	19369
	Fresh-Faced Recruit	|1|RW
	Creature - Human Soldier 2/1
	As long as it's your turn, ~ has first strike.
	*/

	/*
	CARD_ID_GARRISON_SERGEANT	19370
	Garrison Sergeant	|3|R|W
	Creature - Viashino Soldier 3/3
	~ has double strike as long as you control a Gate.
	*/

	/*
	CARD_ID_GATEKEEPER_GARGOYLE	19371
	Gatekeeper Gargoyle	|6
	Artifact Creature - Gargoyle 3/3
	Flying
	~ enters the battlefield with a +1/+1 counter on it for each Gate you control.
	*/

	/*
	CARD_ID_GATEWAY_PLAZA	19372 -> Transguild Promenade
	Gateway Plaza	""
	Land - Gate
	~ enters the battlefield tapped.
	When ~ enters the battlefield, sacrifice it unless you pay |1.
	|T: Add one mana of any color.
	*/

	/*
	CARD_ID_GENEROUS_STRAY	19373 => 0x2003c4d card_carven_caryatid
	Generous Stray	|2|G
	Creature - Cat 1/2
	When ~ enters the battlefield, draw a card.
	*/

	/*
	CARD_ID_GIRD_FOR_BATTLE	19374 => 0x200e67a card_lead_by_example
	Gird for Battle	|W
	Sorcery
	Put a +1/+1 counter on each of up to two target creatures.
	*/

	/*
	CARD_ID_GLAIVE_OF_THE_GUILDPACT	19375
	Glaive of the Guildpact	|2
	Artifact - Equipment
	Equipped creature gets +1/+0 for each Gate you control and has vigilance and menace. (A creature with menace can't be blocked except by two or more creatures.)
	Equip |3 (|3: Attach to target creature you control. Equip only as a sorcery.)
	*/

int card_glowspore_shaman(int player, int card, event_t event){
	/*
	CARD_ID_GLOWSPORE_SHAMAN	19376
	Glowspore Shaman	|B|G
	Creature - Elf Shaman 3/1
	When ~ enters the battlefield, put the top three cards of your library into your graveyard. You may put a land card from your graveyard on top of your library.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		mill(player, 3);
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_LAND, "Select a land card.");
		if( new_special_count_grave(player, &this_test) ){
			new_global_tutor(player, player, TUTOR_FROM_GRAVE_NOTARGET, TUTOR_DECK, 0, AI_MAX_VALUE, &this_test);
		}
	}

	return 0;
}

	/*
	CARD_ID_GOBLIN_BANNERET	19377
	Goblin Banneret	|R
	Creature - Goblin Soldier 1/1
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	|1|R: ~ gets +2/+0 until end of turn.
	*/

int card_goblin_cratermaker(int player, int card, event_t event){
	/*
	CARD_ID_GOBLIN_CRATERMAKER	19378
	Goblin Cratermaker	|1|R
	Creature - Goblin Warrior 2/2
	|1, Sacrifice ~: Choose one -
	* ~ deals 2 damage to target creature.
	* Destroy target colorless nonland permanent.
	*/

	if(!IS_GAA_EVENT(event))
		return 0;

	enum{
		CHOICE_DAMAGE = 1,
		CHOICE_DESTROY
	};

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_PERMANENT);
	td2.illegal_type = TYPE_LAND;
	td2.illegal_color = COLOR_TEST_ANY_COLORED;

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_X(1), 0, &td1, 0) )
			return 1;
		return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_X(1), 0, &td2, 0);
	}

	if( event == EVENT_ACTIVATE ){
 		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"2 damage to target creature", generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_X(1), 0, &td1, 0), 5,
							"Destroy a colorless nonland permanent", generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_X(1), 0, &td2, 0), 5);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_DAMAGE )
			return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_X(1), 0, &td1, "TARGET_CREATURE");
		if( choice == CHOICE_DESTROY )
			return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET | GAA_LITERAL_PROMPT, MANACOST_X(1), 0, &td2, "Select target colorless nonland permanent.");
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t* inst = get_card_instance(player, card);
		int choice = inst->info_slot;
		if( choice == CHOICE_DAMAGE )
			if(valid_target(&td1))
				damage_target0(player, card, 2);
		if( choice == CHOICE_DESTROY )
			if( valid_target(&td2) )
			kill_target0(player, card, KILL_DESTROY);
	}

	return 0;
}

	/*
	CARD_ID_GOBLIN_LOCKSMITH	19379
	Goblin Locksmith	|1|R
	Creature - Goblin Rogue 2/1
	Whenever ~ attacks, creatures with defender can't block this turn.
	*/

int card_golgari_findbroker(int player, int card, event_t event){
	/*
	CARD_ID_GOLGARI_FINDBROKER	19380
	Golgari Findbroker	|B|B|G|G
	Creature - Elf Shaman 3/4
	When ~ enters the battlefield, return target permanent card from your graveyard to your hand.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_PERMANENT, "Select target permanent card.");
		if( new_special_count_grave(player, &this_test) && ! graveyard_has_shroud(player) ){
			new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_HAND, 1, AI_MAX_VALUE, &this_test);
		}
	}

	return 0;
}

	/*
	CARD_ID_GOLGARI_LOCKET	19381
	Golgari Locket	|3
	Artifact
	|T: Add |B or |G.
	|BG|BG|BG|BG, |T, Sacrifice ~: Draw two cards.
	*/

	/*
	CARD_ID_GOLGARI_RAIDERS	19382
	Golgari Raiders	|3|G
	Creature - Elf Warrior 0/0
	Haste
	Undergrowth - ~ enters the battlefield with a +1/+1 counter on it for each creature card in your graveyard.
	*/

	/*
	CARD_ID_GRAPPLING_SUNDEW	19383
	Grappling Sundew	|1|G
	Creature - Plant 0/4
	Defender, reach
	|4|G: ~ gains indestructible until end of turn. (Damage and effects that say "destroy" don't destroy this creature.)
	*/

	/*
	CARD_ID_GRAVITIC_PUNCH	19384
	Gravitic Punch	|3|R
	Sorcery
	Target creature you control deals damage equal to its power to target player.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/

	/*
	CARD_ID_GRUESOME_MENAGERIE	19385
	Gruesome Menagerie	|3|B|B
	Sorcery
	Choose a creature card with converted mana cost 1 in your graveyard, then do the same for creature cards with converted mana costs 2 and 3. Return those cards to the battlefield.
	*/

int card_guild_summit(int player, int card, event_t event){
	/*
	CARD_ID_GUILD_SUMMIT	19386
	Guild Summit	|2|U
	Enchantment
	When ~ enters the battlefield, you may tap any number of untapped Gates you control. Draw a card for each Gate tapped this way.
	Whenever a Gate enters the battlefield under your control, draw a card.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_AI(player));
	if( event == EVENT_ETB_ABILITY && trigger_cause_controller == player && trigger_cause == card ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_PERMANENT);
		td.required_subtype = SUBTYPE_GATE;
		td.allowed_controller = td.preferred_controller = player;
		td.illegal_abilities = 0;
		td.illegal_state = TARGET_STATE_TAPPED;
		td.allow_cancel = 3;

		int count = 0;
		while( can_target(&td) ){
				if( new_pick_target(&td, "Choose an untapped Gate to tap", 0, GS_LITERAL_PROMPT) ){
					tap_card( get_card_instance(player, card)->targets[0].player, get_card_instance(player, card)->targets[0].card );
					count++;
				}
				else{
					break;
				}
		}
		if(count)
			draw_cards(player, count);
	}

	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_PERMANENT);
		this_test.subtype = SUBTYPE_GATE;

		etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &this_test, player, card);
	}

	if( event == EVENT_ETB_ABILITY && trigger_cause != card ){
		draw_cards(player, 1);
	}

	return global_enchantment(player, card, event);
}

	/*
	CARD_ID_GUILDMAGES_FORUM	19387
	Guildmages' Forum	""
	Land
	|T: Add |C.
	|1, |T: Add one mana of any color. If that mana is spent on a multicolored creature spell, that creature enters the battlefield with an additional +1/+1 counter on it.
	*/

	/*
	CARD_ID_HAAZDA_MARSHAL	19388
	Haazda Marshal	|W
	Creature - Human Soldier 1/1
	Whenever ~ and at least two other creatures attack, create a 1/1 |Swhite Soldier creature token with lifelink.
	*/

	/*
	CARD_ID_HAMMER_DROPPER	19389 => card_blade_instructor
	Hammer Dropper	|2|R|W
	Creature - Giant Soldier 5/2
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	*/

	/*
	CARD_ID_HATCHERY_SPIDER	19390
	Hatchery Spider	|5|G|G
	Creature - Spider 5/7
	Reach
	Undergrowth - When you cast this spell, reveal the top X cards of your library, where X is the number of creature cards in your graveyard. You may put a |Sgreen permanent card with converted mana cost X or less from among them onto the battlefield. Put the rest on the bottom of your library in a random order.
	*/

	/*
	CARD_ID_HEALERS_HAWK	19391
	Healer's Hawk	|W
	Creature - Bird 1/1
	Flying, lifelink
	*/

	/*
	CARD_ID_HELLKITE_WHELP	19392
	Hellkite Whelp	|4|R
	Creature - Dragon 3/3
	Flying
	Whenever ~ attacks, it deals 1 damage to target creature defending player controls.
	*/

	/*
	CARD_ID_HIRED_POISONER	19393 => 0x2005bdd card_deadly_recluse
	Hired Poisoner	|B
	Creature - Human Assassin 1/1
	Deathtouch
	*/

	/*
	CARD_ID_HOUSE_GUILDMAGE	19394
	House Guildmage	|U|B
	Creature - Human Wizard 2/2
	|1|U, |T: Target creature doesn't untap during its controller's next untap step.
	|2|B, |T: Surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

int card_hunted_witness(int player, int card, event_t event){
	/*
	CARD_ID_HUNTED_WITNESS	19395
	Hunted Witness	|W
	Creature - Human 1/1
	When ~ dies, create a 1/1 |Swhite Soldier creature token with lifelink.
	*/
	if( this_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SOLDIER, &token);
		token.s_key_plus = SP_KEYWORD_LIFELINK;
		generate_token(&token);
	}

	return 0;
}

	/*
	CARD_ID_HYPOTHESIZZLE	19396
	Hypothesizzle	|3|U|R
	Instant
	Draw two cards. Then you may discard a nonland card. When you do, ~ deals 4 damage to target creature.
	*/

int card_impervious_greatwurm(int player, int card, event_t event){
	/*
	CARD_ID_IMPERVIOUS_GREATWURM	19397
	Impervious Greatwurm	|7|G|G|G
	Creature - Wurm 16/16
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Indestructible
	*/
	indestructible(player, card, event);
	return generic_spell_with_convoke(player, card, event);
}

	/*
	CARD_ID_INESCAPABLE_BLAZE	19398
	Inescapable Blaze	|4|R|R
	Instant
	This spell can't be countered.
	~ deals 6 damage to any target.
	*/

int card_inspiring_unicorn(int player, int card, event_t event){
	/*
	CARD_ID_INSPIRING_UNICORN	19399
	Inspiring Unicorn	|2|W|W
	Creature - Unicorn 2/2
	Whenever ~ attacks, creatures you control get +1/+1 until end of turn.
	*/

	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		pump_creatures_until_eot(player, card, player, 0, 1,1, 0,0, NULL);
	}
	return 0;
}

	/*
	CARD_ID_INTEGRITY	19400
	Integrity	|RW(null-expansion)
	Instant
	Target creature gets +2/+2 until end of turn.
	*/

	/*
	CARD_ID_INTEGRITY_INTERVENTION	19401
	Integrity // Intervention	|RW|/|2|R|W
	Instant // Instant
	Target creature gets +2/+2 until end of turn.
	//
	Intervention deals 3 damage to any target and you gain 3 life.
	*/

	/*
	CARD_ID_INTERVENTION	19402
	Intervention	|2|R|W(null-expansion)
	Instant
	~ deals 3 damage to any target and you gain 3 life.
	*/

	/*
	CARD_ID_INTRUSIVE_PACKBEAST	19403
	Intrusive Packbeast	|4|W
	Creature - Beast 3/3
	Vigilance
	When ~ enters the battlefield, tap up to two target creatures your opponents control.
	*/

	/*
	CARD_ID_INVENT	19404
	Invent	|4|U|R(null-expansion)
	Instant
	Search your library for an instant card and/or a sorcery card, reveal them, put them into your hand, then shuffle your library.
	*/

	/*
	CARD_ID_INVERT	19405
	Invert	|UR(null-expansion)
	Instant
	Switch the power and toughness of each of up to two target creatures until end of turn.
	*/

int card_invert_invent(int player, int card, event_t event){
	/*
	CARD_ID_INVERT_INVENT	19406
	Invert // Invent	|UR|/|4|U|R
	Instant // Instant
	Switch the power and toughness of each of up to two target creatures until end of turn.
	//
	Search your library for an instant card and/or a sorcery card, reveal them, put them into your hand, then shuffle your library.
	*/
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allow_cancel = 3;

	test_definition_t test_instant;
	new_default_test_definition(&test_instant, TYPE_INSTANT, "Select an instant card.");
	test_instant.no_shuffle = 1;

	test_definition_t test_sorcery;
	new_default_test_definition(&test_sorcery, TYPE_SORCERY, "Select a sorcery card.");

	if( event == EVENT_PLAY_FIRST_HALF ){
		return generic_spell(player, card, EVENT_CAST_SPELL, GS_OPTIONAL_TARGET, &td, "TARGET_CREATURE", 2, NULL);
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return hybrid_split_card(player, card, event, CARD_ID_INVERT, can_target(&td), 8, CARD_ID_INVENT, 1, 10);
	}

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & 1) ){
			card_instance_t* inst = get_card_instance(player, card);
			int i;
			for (i = 0; i < inst->number_of_targets; ++i)
				if (validate_target(player, card, &td, i))
					switch_power_and_toughness_until_eot(player, card, instance->targets[i].player, instance->targets[i].card);
		}
		if( (instance->info_slot & 2) ){
			new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 0, AI_MAX_VALUE, &test_instant);
			new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 0, AI_MAX_VALUE, &test_sorcery);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return hybrid_split_card(player, card, event, CARD_ID_INVERT, can_target(&td), 8, CARD_ID_INVENT, 1, 10);
}

int card_ionize(int player, int card, event_t event){
	/*
	CARD_ID_IONIZE	19407
	Ionize	|1|U|R
	Instant
	Counter target spell. ~ deals 2 damage to that spell's controller.
	*/
	target_definition_t td;
	counterspell_target_definition(player, card, &td, TYPE_ANY);

	if( event == EVENT_CAN_CAST ){
		td.illegal_abilities = 0;
		return counterspell(player, card, event, NULL, 0);
	}

	if (event == EVENT_RESOLVE_SPELL) {
		card_instance_t* instance = get_card_instance(player, card);
		if (counterspell_validate(player, card, &td, 0)){
			real_counter_a_spell(player, card, instance->targets[0].player, instance->targets[0].card);
		}
		damage_player(instance->targets[0].player, 2, player, card);
		instance->number_of_targets = 0;
		kill_card(player, card, KILL_DESTROY);
	}

	return counterspell(player, card, event, NULL, 0);
}

int card_izoni_thousand_eyed(int player, int card, event_t event){
	/*
	CARD_ID_IZONI_THOUSAND_EYED	19408
	Izoni, Thousand-Eyed	|2|B|B|G|G
	Legendary Creature - Elf Shaman 2/3
	Undergrowth - When ~ enters the battlefield, create a 1/1 |Sblack and |Sgreen Insect creature token for each creature card in your graveyard.
	|B|G, Sacrifice another creature: You gain 1 life and draw a card.
	*/
	check_legend_rule(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
		if( event == EVENT_ETB_ABILITY ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_INSECT, &token);
		token.color_forced = COLOR_TEST_BLACK | COLOR_TEST_GREEN;
		token.qty = count_graveyard_by_type(player, TYPE_CREATURE);
		generate_token(&token);
	}
	if(!IS_GAA_EVENT(event))
		return 0;

	if( event == EVENT_RESOLVE_ACTIVATION ){
		gain_life(player, 1);
		draw_a_card(player);
	}
	return generic_activated_ability(player, card, event, GAA_SACRIFICE_CREATURE | GAA_NOT_ME_AS_TARGET, MANACOST_BG(1,1), 0, NULL, NULL);
}

	/*
	CARD_ID_IZZET_LOCKET	19409
	Izzet Locket	|3
	Artifact
	|T: Add |U or |R.
	|UR|UR|UR|UR, |T, Sacrifice ~: Draw two cards.
	*/

	/*
	CARD_ID_JOIN_SHIELDS	19410
	Join Shields	|3|G|W
	Instant
	Untap all creatures you control. They gain hexproof and indestructible until end of turn. (They can't be the targets of spells or abilities your opponents control. Damage and effects that say "destroy" don't destroy them.)
	*/

	/*
	CARD_ID_JUSTICE_STRIKE	19411 --> Repentance	0x200a070
	Justice Strike	|R|W
	Instant
	Target creature deals damage to itself equal to its power.
	*/

int card_knight_of_autumn(int player, int card, event_t event){
	/*
	CARD_ID_KNIGHT_OF_AUTUMN	19412
	Knight of Autumn	|1|G|W
	Creature - Dryad Knight 2/1
	When ~ enters the battlefield, choose one -
	* Put two +1/+1 counters on ~.
	* Destroy target artifact or enchantment.
	* You gain 4 life.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_ENCHANTMENT | TYPE_ARTIFACT);
		td.allow_cancel = 0;

		int choice = DIALOG(player, card, EVENT_ACTIVATE, DLG_RANDOM,
								"Add two +1/+1 counters",				1,					5,
								"Destroy an artifact or enchantment",	can_target(&td),	8,
								"Gain 4 life",							1,					3);
		switch(choice){
			case 1:
				add_1_1_counters(player, card, player, card, 2);
				break;
			case 2:
				if( can_target(&td) && pick_target(&td, "DISENCHANT") )
					action_on_target(player, card, 0, ACT_KILL_DESTROY);
				break;
			case 3:
				gain_life(player, 4);
				break;
			default: break;
		}
	}
	return 0;
}

	/*
	CARD_ID_KRAUL_FORAGERS	19413
	Kraul Foragers	|4|G
	Creature - Insect Scout 4/4
	Undergrowth - When ~ enters the battlefield, you gain 1 life for each creature card in your graveyard.
	*/

int card_kraul_harpooner(int player, int card, event_t event){
	/*
	CARD_ID_KRAUL_HARPOONER	19414
	Kraul Harpooner	|1|G
	Creature - Insect Warrior 3/2
	Reach
	Undergrowth - When ~ enters the battlefield, choose up to one target creature with flying you don't control. ~ gets +X/+0 until end of turn, where X is the number of creature cards in your graveyard, then you may have ~ fight that creature.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.allowed_controller = 1-player;
		td.required_abilities = KEYWORD_FLYING;
		td.allow_cancel = 2;
		pump_until_eot(player, card, player, card, count_graveyard_by_type(player, TYPE_CREATURE), 0);
		if( can_target(&td) && new_pick_target(&td, "Choose up to one target creature with flying you don't control.", 0, GS_LITERAL_PROMPT) )
			fight(player, card, get_card_instance(player, card)->targets[0].player, get_card_instance(player, card)->targets[0].card);
	}
	return 0;
}

	/*
	CARD_ID_KRAUL_RAIDER	19415 => 0x2009977 card_ripscale_predators
	Kraul Raider	|2|B
	Creature - Insect Warrior 2/3
	Menace (This creature can't be blocked except by two or more creatures.)
	*/

	/*
	CARD_ID_KRAUL_SWARM	19416
	Kraul Swarm	|4|B
	Creature - Insect Warrior 4/1
	Flying
	|2|B, Discard a creature card: Return ~ from your graveyard to your hand.
	*/

int card_lava_coil(int player, int card, event_t event){
	/*
	CARD_ID_LAVA_COIL	19417
	Lava Coil	|1|R
	Sorcery
	~ deals 4 damage to target creature. If that creature would die this turn, exile it instead.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );

	if( event == EVENT_RESOLVE_SPELL){
		if( valid_target(&td) ){
			card_instance_t* instance = get_card_instance(player, card);
			exile_if_would_be_put_into_graveyard(player, card, instance->targets[0].player, instance->targets[0].card, 1);
			damage_target0(player, card, 4);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}
	/*
	CARD_ID_LAZAV_THE_MULTIFARIOUS	19418
	Lazav, the Multifarious	|U|B
	Legendary Creature - Shapeshifter 1/3
	When ~ enters the battlefield, surveil 1. (Look at the top card of your library. You may put it into your graveyard.)
	|X: ~ becomes a copy of target creature card in your graveyard with converted mana cost X, except its name is ~, it's legendary in addition to its other types, and it has this ability.
	*/

	/*
	CARD_ID_LEAGUE_GUILDMAGE	19419
	League Guildmage	|U|R
	Creature - Human Wizard 2/2
	|3|U, |T: Draw a card.
	|X|R, |T: Copy target instant or sorcery spell you control with converted mana cost X. You may choose new targets for the copy.
	*/

	/*
	CARD_ID_LEAPFROG	19420
	Leapfrog	|2|U
	Creature - Frog 3/1
	~ has flying as long as you've cast an instant or sorcery spell this turn.
	*/

	/*
	CARD_ID_LEDEV_CHAMPION	19421
	Ledev Champion	|1|G|W
	Creature - Elf Knight 2/2
	Whenever ~ attacks, you may tap any number of untapped creatures you control. ~ gets +1/+1 until end of turn for each creature tapped this way.
	|3|G|W: Create a 1/1 |Swhite Soldier creature token with lifelink.
	*/

	/*
	CARD_ID_LEDEV_GUARDIAN	19422 => 0x2006646 card_autochthon_wurm
	Ledev Guardian	|3|W
	Creature - Human Knight 2/4
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	*/

	/*
	CARD_ID_LEGION_GUILDMAGE	19423
	Legion Guildmage	|R|W
	Creature - Human Wizard 2/2
	|5|R, |T: ~ deals 3 damage to each opponent.
	|2|W, |T: Tap another target creature.
	*/
static void haste_and_must_attack_until_eot(token_generation_t* token, int beast, int number){
	pump_ability_until_eot(token->s_player, token->s_card, token->t_player, beast, 0, 0, 0, SP_KEYWORD_HASTE | SP_KEYWORD_MUST_ATTACK);
	return;
}
int card_legion_warboss(int player, int card, event_t event){
	/*
	CARD_ID_LEGION_WARBOSS	19424
	Legion Warboss	|2|R
	Creature - Goblin Soldier 2/2
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	At the beginning of combat on your turn, create a 1/1 |Sred Goblin creature token. That token gains haste until end of turn and attacks this combat if able.
	*/
	mentor(player, card, event);

	if( beginning_of_combat(player, card, event, player) ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_GOBLIN, &token);

		if( !(player_has_legal_attacker(player)) )	//any_can_attack
			token.action = TOKEN_ACTION_ATTACKING;

		token.special_code_on_generation = &haste_and_must_attack_until_eot;
		generate_token(&token);
	}

	return 0;
}

	/*
	CARD_ID_LIGHT_OF_THE_LEGION	19425
	Light of the Legion	|4|W|W
	Creature - Angel 5/5
	Flying
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	When ~ dies, put a +1/+1 counter on each |Swhite creature you control.
	*/

	/*
	CARD_ID_LOTLETH_GIANT	19426
	Lotleth Giant	|6|B
	Creature - Zombie Giant 6/5
	Undergrowth - When ~ enters the battlefield, it deals 1 damage to target opponent for each creature card in your graveyard.
	*/

	/*
	CARD_ID_LOXODON_RESTORER	19427
	Loxodon Restorer	|4|W|W
	Creature - Elephant Cleric 3/4
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	When ~ enters the battlefield, you gain 4 life.
	*/

int card_march_of_the_multitudes(int player, int card, event_t event){
	/*
	CARD_ID_MARCH_OF_THE_MULTITUDES	19428
	March of the Multitudes	|X|G|W|W
	Instant
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Create X 1/1 |Swhite Soldier creature tokens with lifelink.
	*/
	if( event == EVENT_MODIFY_COST){
		card_ptr_t* c = cards_ptr[ get_id(player, card)  ];
		if( has_convoked_mana_extended(player, card, event, c->req.req_colorless, c->req.req_black, c->req.req_blue, c->req.req_green, c->req.req_red, c->req.req_white) == 2 ){
			null_casting_cost(player, card);
			get_card_instance( player, card )->targets[1].player = 1;
		}
		else{
			get_card_instance( player, card )->targets[1].player = 0;
		}
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
	}

	if(event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			instance->info_slot = 0;
			return 0;
		}
		if( played_for_free(player, card) || is_token(player, card) ){
			instance->info_slot = 0;
			return 0;
		}
		if( instance->targets[1].player == 1 ){
			if( charge_convoked_mana_extended(player, card, event, MANACOST_GW(1,2)) ){
				int result = charge_convoked_mana_extended_generic(player, card, event, MANACOST_X(-1), 0);
				if( result & (1<<31) ){
					result &= ~(1<<31);
				}
				instance->info_slot = result;
				x_value = instance->info_slot;
			}
		}
		else{
			instance->info_slot = x_value;
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		x_value = 0;
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SOLDIER, &token);
		token.s_key_plus = SP_KEYWORD_LIFELINK;
		token.qty = instance->info_slot;
		generate_token(&token);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_mausoleum_secrets(int player, int card, event_t event){
	/*
	CARD_ID_MAUSOLEUM_SECRETS	19429
	Mausoleum Secrets	|1|B
	Instant
	Undergrowth - Search your library for a |Sblack card with converted mana cost less than or equal to the number of creature cards in your graveyard, reveal it, put it into your hand, then shuffle your library.
	*/
	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += (count_graveyard_by_type(player, TYPE_CREATURE) * 12);
	}
	if(event == EVENT_RESOLVE_SPELL ){
		int amount = count_graveyard_by_type(player, TYPE_CREATURE);
		test_definition_t test;
		default_test_definition(&test, TYPE_ANY);
		test.color = get_sleighted_color_test(player, card, COLOR_TEST_BLACK);
		scnprintf(test.message, 100, "Select a %s card with CMC %d or less.", get_sleighted_color_text(player, card, "%s", COLOR_BLACK), amount);
		test.cmc = amount+1;
		test.cmc_flag = F5_CMC_LESSER_THAN_VALUE;
		new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 0, AI_MAX_VALUE, &test);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_maximize_altitude(int player, int card, event_t event){
	/*
	CARD_ID_MAXIMIZE_ALTITUDE	19430
	Maximize Altitude	|U
	Sorcery
	Target creature gets +1/+1 and gains flying until end of turn.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_MAXIMIZE_ALTITUDE);
	return vanilla_instant_pump(player, card, event, ANYBODY, player, 1, 1, KEYWORD_FLYING, 0);
}

int card_maximize_velocity(int player, int card, event_t event){
	/*
	CARD_ID_MAXIMIZE_VELOCITY	19431
	Maximize Velocity	|R
	Sorcery
	Target creature gets +1/+1 and gains haste until end of turn.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_MAXIMIZE_VELOCITY);
	return vanilla_instant_pump(player, card, event, ANYBODY, player, 1, 1, 0, SP_KEYWORD_HASTE);
}

	/*
	CARD_ID_MEPHITIC_VAPORS	19432
	Mephitic Vapors	|2|B
	Sorcery
	All creatures get -1/-1 until end of turn.
	Surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

static int midnight_reaper_effect(int player, int card, event_t event){

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->damage_target_player > -1 ){
			if( get_id(instance->damage_target_player, instance->damage_target_card) != CARD_ID_MIDNIGHT_REAPER ){
				kill_card(player, card, KILL_EXILE);
			}
		}
	}

	if( get_card_instance(player, card)->damage_target_player > -1 && effect_follows_control_of_attachment(player, card, event) ){
		return 0;
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		card_instance_t *instance = get_card_instance(player, card);
		if( in_play(affected_card_controller, affected_card) ){
			int kill_code = get_card_instance(affected_card_controller, affected_card)->kill_code;
			if( kill_code ){
				if( instance->damage_target_player > -1 ){
					int p = instance->damage_target_player;
					int c = instance->damage_target_card;
					if( affect_me(p, c) ){
						instance->damage_target_player = instance->damage_target_card = -1;
						remove_status(player, card, STATUS_INVISIBLE_FX);
						if( instance->targets[11].player < 0 ){
							instance->targets[11].player = 0;
						}
						SET_BYTE1(instance->targets[11].player) = 1;
					}
				}
				test_definition_t test;
				default_test_definition(&test, TYPE_CREATURE);
				test.type_flag = F1_NO_TOKEN;
				count_for_gfp_ability(player, card, event, player, 0, &test);
			}
		}
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( result && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		int amount = BYTE0(result);
		for (int i = 0; i < amount; ++i){
			damage_player(player, 1, player, card);
		}
		draw_cards(player, amount);
		kill_card(player, card, KILL_EXILE);
	}

	if( event == EVENT_CLEANUP && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}
int card_midnight_reaper(int player, int card, event_t event){
	/*
	CARD_ID_MIDNIGHT_REAPER	19433
	Midnight Reaper	|2|B
	Creature - Zombie Knight 3/2
	Whenever a nontoken creature you control dies, ~ deals 1 damage to you and you draw a card.
	*/
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int found = 0;
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) ){
				card_instance_t *inst = get_card_instance(player, c);
				if( inst->info_slot_fn == midnight_reaper_effect){
					if( (inst->damage_target_player == player && inst->damage_target_card == card) ||
						(inst->targets[0].player == player && inst->targets[0].card == card) )
					{
						found = 1;
						break;
					}
				}
			}
		}
		if( ! found ){
			int legacy = create_targetted_legacy_effect(player, card, &midnight_reaper_effect, player, card);
			card_instance_t *inst = get_card_instance(player, legacy);
			inst->targets[0].player = player;
			inst->targets[0].card = card;
			inst->number_of_targets = 1;
			add_status(player, legacy, STATUS_INVISIBLE_FX);
		}
	}


	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.type_flag = F1_NO_TOKEN;

		count_for_gfp_ability(player, card, event, player, 0, &test);
	}

	if( get_card_instance(player, card)->kill_code <= 0 ){
		int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
		if( result ){
			int amount = BYTE0(result);
			damage_player(player, amount, player, card);
			draw_cards(player, amount);
		}
	}

	return global_enchantment(player, card, event);
}

int card_mission_briefing(int player, int card, event_t event){
	/*
	CARD_ID_MISSION_BRIEFING	19434
	Mission Briefing	|U|U
	Instant
	Surveil 2, then choose an instant or sorcery card in your graveyard. You may cast that card this turn. If that card would be put into your graveyard this turn, exile it instead. (To surveil 2, look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/
	if( event == EVENT_RESOLVE_SPELL ){
		surveil(player, 2);
		if( count_graveyard_by_type(player, TYPE_SPELL) ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_SPELL, "Select target instant or sorcery card.");
			int selected = new_select_a_card(player, player, TUTOR_FROM_GRAVE, 1, AI_MAX_VALUE, -1, &test);
			if( selected > -1 ){
				create_spell_has_flashback_legacy(player, card, selected, 0);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

static int mnemonic_betrayal_legacy(int player, int card, event_t event){
	if( eot_trigger(player, card, event) ){
		int c, pos = -1;
		card_instance_t* leg_inst;
		for ( c = active_cards_count[player] - 1; c > -1 ; c-- ) {
			if( (leg_inst = in_play(player, c)) != NULL && is_what(player, c, TYPE_EFFECT) ){
				if( leg_inst->targets[9].player == CARD_ID_MNEMONIC_BETRAYAL ){
					if( (pos = find_iid_in_rfg(1-player, leg_inst->targets[9].card)) > -1 ){
						from_exile_to_graveyard(1-player, pos);
						kill_card(player, c, KILL_EXILE);
					}
				}
			}
		}
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}
int card_mnemonic_betrayal(int player, int card, event_t event){
	/*
	CARD_ID_MNEMONIC_BETRAYAL	19435
	Mnemonic Betrayal	|1|U|B
	Sorcery
	Exile all cards from all opponents' graveyards. You may cast those cards this turn, and you may spend mana as though it were mana of any type to cast those spells. At the beginning of the next end step, if any of those cards remain exiled, return them to their owners' graveyards.
	Exile ~.
	*/
	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	if( event == EVENT_RESOLVE_SPELL ){
	//	exile_top_x_card_you_may_play_them(player, card, 7, &this_test, player, MPCFE_UNTIL_EOT);
		if( count_graveyard(1-player) ){
			const int *grave = get_grave(1-player);
			int grave_pos;
			for (grave_pos = 0; grave_pos < 500 && grave[grave_pos] != -1; ++grave_pos){
				int legacy;
				if( !(cards_data[grave[grave_pos]].type & TYPE_LAND) ){
					legacy = create_may_play_card_from_exile_effect(player, card, 1-player, cards_data[grave[grave_pos]].id, MPCFE_FOR_CMC);
					set_legacy_image(player, cards_data[grave[grave_pos]].id, legacy);
					get_card_instance(player, legacy)->targets[9].player = get_id(player, card);
					get_card_instance(player, legacy)->targets[9].card = grave[grave_pos];
				}
				else{
					legacy = create_legacy_effect(player, card, &empty);
					set_legacy_image(player, cards_data[grave[grave_pos]].id, legacy);
					get_card_instance(player, legacy)->targets[9].player = get_id(player, card);
					get_card_instance(player, legacy)->targets[9].card = grave[grave_pos];
				}
			}
			rfg_whole_graveyard(1-player);
			create_legacy_effect(player, card, &mnemonic_betrayal_legacy);
		}
		kill_card(player, card, KILL_EXILE);
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_MOLDERHULK	19436
	Molderhulk	|7|B|G
	Creature - Fungus Zombie 6/6
	Undergrowth - This spell costs |1 less to cast for each creature card in your graveyard.
	When ~ enters the battlefield, return target land card from your graveyard to the battlefield.
	*/

	/*
	CARD_ID_MOODMARK_PAINTER	19437
	Moodmark Painter	|2|B|B
	Creature - Human Shaman 2/3
	Undergrowth - When ~ enters the battlefield, target creature gains menace and gets +X/+0 until end of turn, where X is the number of creature cards in your graveyard. (It can't be blocked except by two or more creatures.)
	*/

int card_murmuring_mystic(int player, int card, event_t event){
	/*
	CARD_ID_MURMURING_MYSTIC	19438
	Murmuring Mystic	|3|U
	Creature - Human Wizard 1/5
	Whenever you cast an instant or sorcery spell, create a 1/1 |Sblue Bird Illusion creature token with flying.
	*/
	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_SPELL, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
		generate_token_by_id(player, card, CARD_ID_BIRD_ILLUSION);
	}

	return 0;
}

	/*
	CARD_ID_MUSE_DRAKE	19439 => 0x2003c4d card_carven_caryatid
	Muse Drake	|3|U
	Creature - Drake 1/3
	Flying
	When ~ enters the battlefield, draw a card.
	*/

	/*
	CARD_ID_NECROTIC_WOUND	19440
	Necrotic Wound	|B
	Instant
	Undergrowth - Target creature gets -X/-X until end of turn, where X is the number of creature cards in your graveyard. If that creature would die this turn, exile it instead.
	*/

	/*
	CARD_ID_NEVER_HAPPENED	19441
	Never Happened	|2|B
	Sorcery
	Target opponent reveals their hand. You choose a nonland card from that player's graveyard or hand and exile it.
	*/

int card_nightveil_predator(int player, int card, event_t event){
	/*
	CARD_ID_NIGHTVEIL_PREDATOR	19442
	Nightveil Predator	|U|U|B|B
	Creature - Vampire 3/3
	Flying, deathtouch
	Hexproof (This creature can't be the target of spells or abilities your opponents control.)
	*/
	deathtouch(player, card, event);
	hexproof(player, card, event);
	return 0;
}

	/*
	CARD_ID_NIGHTVEIL_SPRITE	19443
	Nightveil Sprite	|1|U
	Creature - Faerie Rogue 1/2
	Flying
	Whenever ~ attacks, surveil 1. (Look at the top card of your library. You may put that card into your graveyard.)
	*/

int card_niv_mizzet_parun(int player, int card, event_t event){
	/*
	CARD_ID_NIV_MIZZET_PARUN	19444
	99et, Parun	|U|U|U|R|R|R
	Legendary Creature - Dragon Wizard 5/5
	This spell can't be countered.
	Flying
	Whenever you draw a card, ~ deals 1 damage to any target.
	Whenever a player casts an instant or sorcery spell, you draw a card.
	*/
	check_legend_rule(player, card, event);
	cannot_be_countered(player, card, event);

	if (card_drawn_trigger(player, card, event, player, RESOLVE_TRIGGER_MANDATORY)){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		td.allow_cancel = 0;

		card_instance_t *instance = get_card_instance( player, card);
		instance->number_of_targets = 0;

		if (can_target(&td) && pick_target(&td, "TARGET_ANY")){
			damage_target0(player, card, 1);
		}
	}

	sp_ability_trigger(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, TYPE_SPELL, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
		draw_a_card(player);
	}

	return 0;
}

int card_notion_rain(int player, int card, event_t event){
	/*
	CARD_ID_NOTION_RAIN	19445
	Notion Rain	|1|U|B
	Sorcery
	Surveil 2, then draw two cards. ~ deals 2 damage to you. (To surveil 2, look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/
	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	if( event == EVENT_RESOLVE_SPELL ){
		surveil(player, 2);
		draw_cards(player, 2);
		damage_player(player, 2, player, card);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

static int effect_nullhide_ferox(int player, int card, event_t event ){

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->targets[0].player > -1 ){
			if( get_id(instance->targets[0].player, instance->targets[0].card) != CARD_ID_NULLHIDE_FEROX ){
				kill_card(player, card, KILL_EXILE);
			}
			if( ! in_play(instance->targets[0].player, instance->targets[0].card) ){
				kill_card(player, card, KILL_EXILE);
			}
		}
	}

	if( get_card_instance(player, card)->targets[0].player != -1 ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->targets[0].player;
		int c = instance->targets[0].card;

		if( event == EVENT_CAN_ACTIVATE ){
			if( can_use_activated_abilities(p, c) ){
				int cless = get_cost_mod_for_activated_abilities(p, c, MANACOST_X(2));
				if( has_mana_multi(player, MANACOST_X(cless)) ){
					return 1;
				}
			}
		}

		if( event == EVENT_ACTIVATE ){
			int cless = get_cost_mod_for_activated_abilities(p, c, MANACOST_X(2));
			charge_mana_multi(player, MANACOST_X(cless));
		}

		if( event == EVENT_RESOLVE_ACTIVATION ){
			humiliate_and_set_pt_abilities(player, card, p, c, HUMILIATE_UNTIL_EOT, NULL);
		}
	}

	return 0;
}
int card_nullhide_ferox(int player, int card, event_t event){
	/*
	CARD_ID_NULLHIDE_FEROX	19446
	Nullhide Ferox	|2|G|G
	Creature - Beast 6/6
	Hexproof
	You can't cast noncreature spells.
	|2: ~ loses all abilities until end of turn. Any player may activate this ability.
	If a spell or ability an opponent controls causes you to discard ~, put it onto the battlefield instead of putting it into your graveyard.
	*/
	hexproof(player, card, event);
	if( event == EVENT_MODIFY_COST_GLOBAL && !(is_humiliated(player, card, AL_STATIC)) ){
		if( affected_card_controller == player && ! is_what(affected_card_controller, affected_card, TYPE_CREATURE | TYPE_LAND) ){
			infinite_casting_cost();
		}
	}

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int p;
		int c;
		int found = 0;
		for(p=0; p<2; p++){
			for(c=0; c <= active_cards_count[p]; c++){
				if( in_play(p, c) && is_what(p, c, TYPE_EFFECT) ){
					card_instance_t *inst = get_card_instance(p, c);
					if( inst->info_slot_fn == effect_nullhide_ferox ){
						if( (inst->targets[0].player == player && inst->targets[0].card == card) )
						{
							if( p == player ){
								kill_card(p, c, KILL_EXILE);
							}
							else{
								found = 1;
								if( p == 1 ){
									break;
								}
							}
						}
					}
				}
			}
		}
		if( ! found ){
			int fake = add_card_to_hand(1-player, instance->internal_card_id);
			int legacy = create_legacy_activate(1-player, fake, &effect_nullhide_ferox);
			card_instance_t *leg = get_card_instance(1-player, legacy);
			leg->targets[0].player = player;
			leg->targets[0].card = card;
			leg->number_of_targets = 1;
			obliterate_card(1-player, fake);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		humiliate_and_set_pt_abilities(player, card, instance->parent_controller, instance->parent_card, HUMILIATE_UNTIL_EOT, NULL);
	}
	if( is_humiliated(player, card, AL_TRIG) && eot_trigger(player, card, event) )
		humiliate(player, card, player, card, 0);

	return generic_activated_ability(player, card, event, 0, MANACOST_X(2), 0, NULL, NULL);
}

	/*
	CARD_ID_OCHRAN_ASSASSIN	19447
	Ochran Assassin	|1|B|G
	Creature - Elf Assassin 1/1
	Deathtouch
	All creatures able to block ~ do so.
	*/

	/*
	CARD_ID_OMNISPELL_ADEPT	19448
	Omnispell Adept	|4|U
	Creature - Human Wizard 3/4
	|2|U, |T: You may cast an instant or sorcery card from your hand without paying its mana cost.
	*/

	/*
	CARD_ID_ORNERY_GOBLIN	19449 => Ashmouth Hound 0x200481e
	Ornery Goblin	|1|R
	Creature - Goblin Warrior 2/1
	Whenever ~ blocks or becomes blocked by a creature, ~ deals 1 damage to that creature.
	*/

	/*
	CARD_ID_PACKS_FAVOR	19450
	Pack's Favor	|2|G
	Instant
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Target creature gets +3/+3 until end of turn.
	*/

int card_parhelion_patrol(int player, int card, event_t event){
	/*
	CARD_ID_PARHELION_PATROL	19451
	Parhelion Patrol	|3|W
	Creature - Human Knight 2/3
	Flying, vigilance
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	*/
	vigilance(player, card, event);
	mentor(player, card, event);
	return 0;
}

	/*
	CARD_ID_PASSWALL_ADEPT	19452 => 0x200ca91 card_amphin_pathmage
	Passwall Adept	|1|U
	Creature - Human Wizard 1/3
	|2|U: Target creature can't be blocked this turn.
	*/

	/*
	CARD_ID_PAUSE_FOR_REFLECTION	19453
	Pause for Reflection	|2|G
	Instant
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Prevent all combat damage that would be dealt this turn.
	*/

int card_pelt_collector(int player, int card, event_t event){
	/*
	CARD_ID_PELT_COLLECTOR	19454
	Pelt Collector	|G
	Creature - Elf Warrior 1/1
	Whenever another creature you control enters the battlefield or dies, if that creature's power is greater than ~'s, put a +1/+1 counter on ~.
	As long as ~ has three or more +1/+1 counters on it, it has trample.
	*/
	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) ){
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.power = get_power(player, card);
		test.power_flag = F5_POWER_GREATER_THAN_VALUE;
		test.not_me = 1;

		etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}

	if( event == EVENT_ETB_ABILITY ){
		add_1_1_counter(player, card, player, card);
	}
	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		if( is_this_dying(affected_card_controller, affected_card) && affected_card_controller == player && affected_card != card && is_what(affected_card_controller, affected_card, TYPE_CREATURE) && get_power(affected_card_controller, affected_card) > get_power(player, card) && !check_for_death_trigger_removal(affected_card_controller, affected_card) ){
			/* As Pelt Collector's first ability resolves, if the entering creature's power is no longer greater than Pelt Collector's power,
			* or if Pelt Collector's power has been raised to greater than or equal to the power of the creature that died, Pelt Collector
			* doesn't get a +1/+1 counter. Notably, this means that if Pelt Collector is still a 1/1 creature and two 2/2 creatures die,
			* it only gets one +1/+1 counter as the first triggered ability resolves, and it will be too big to get a counter as the second
			* triggered ability resolves. (2018-10-05) */
			card_instance_t* instance = get_card_instance(player, card);
			int pos = 0; 
			if( instance->targets[11].player < 0 )
				instance->targets[11].player = 0;
			SET_BYTE0(instance->targets[11].player)++;
			while( pos <= 20 ){
				if( pos <= 9 && instance->targets[pos].player == -1 ){
					instance->targets[pos].player = get_power(affected_card_controller, affected_card);
					break;
				}
				else if( pos > 9 && instance->targets[pos-10].card == -1 ){
					instance->targets[pos-10].card = get_power(affected_card_controller, affected_card);
					break;
				}
				pos++;
			}
		}
	}

	if( resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		card_instance_t* instance = get_card_instance(player, card);
		int amount = BYTE0(instance->targets[11].card);
		int pos = 0, array[amount];

		//load powers into array
		while( pos < amount ){
			if( pos <= 9 ){
				array[pos] = instance->targets[pos].player;
			}
			else if( pos > 9 ){
				array[pos] = instance->targets[pos-10].card;
			}
			else{
				break;
			}
			pos++;
		}

		// sort array
		int i, j, temp, n = (sizeof(array) / sizeof(array[0]));
		if( amount > 1 ){
			for (i = 0; i < n; i++) {     
				for (j = i+1; j < n; j++){
					if(array[i] > array[j]){
						temp = array[i];
						array[i] = array[j];
						array[j] = temp;
					}
				}
			}
		}

		//compare power to powers of dead crits in ascending order, and recalc at each time
		pos = 0;
		while( pos < amount ){
			int power = get_power(player, card);
			if( power < array[pos] ){
				add_1_1_counter(player, card, player, card);
				power++;
			}
			pos++;
		}

		//clear your targets array
		instance->targets[11].card = 0;
		for(i=0;i<9;i++){
			instance->targets[i].player = -1;
			instance->targets[i].card = -1;
		}
	}

	if( event == EVENT_ABILITIES && !is_humiliated(player, card, AL_STATIC) )
		if(count_counters(player, card, COUNTER_P1_P1) >= 3)
			event_result |= KEYWORD_TRAMPLE;

	return 0;
}

	/*
	CARD_ID_PILFERING_IMP	19455
	Pilfering Imp	|B
	Creature - Imp 1/1
	Flying
	|1|B, |T, Sacrifice ~: Target opponent reveals their hand. You choose a nonland card from it. That player discards that card. Activate this ability only any time you could cast a sorcery.
	*/

	/*
	CARD_ID_PISTON_FIST_CYCLOPS	19456
	Piston-Fist Cyclops	|1|UR|UR
	Creature - Cyclops 4/3
	Defender
	As long as you've cast an instant or sorcery spell this turn, ~ can attack as though it didn't have defender.
	*/

int card_pitiless_gorgon(int player, int card, event_t event){
	/*
	CARD_ID_PITILESS_GORGON	19457
	Pitiless Gorgon	|1|BG|BG
	Creature - Gorgon 2/2
	Deathtouch
	*/
	deathtouch(player, card, event);
	return hybrid(player, card, event);
}

int card_plaguecrafter(int player, int card, event_t event){
	/*
	CARD_ID_PLAGUECRAFTER	19458
	Plaguecrafter	|2|B
	Creature - Human Shaman 3/2
	When ~ enters the battlefield, each player sacrifices a creature or planeswalker. Each player who can't discards a card.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER, "Select a creature or planeswalker to sacrifice.");
		int sac[2] = {0,0};
		APNAP(p,{
					sac[p] = new_sacrifice(player, card, p, SAC_NO_CANCEL | SAC_CAUSED, &test);
		};);
		APNAP(p,{
					if( !sac[p] ){
						discard(p, DISC_CAUSED, player);
					}
		};);
	}
	return 0;
}

int card_portcullis_vine(int player, int card, event_t event){
	/*
	CARD_ID_PORTCULLIS_VINE	19459
	Portcullis Vine	|G
	Creature - Plant Wall 0/3
	Defender
	|2, |T, Sacrifice a creature with defender: Draw a card.
	*/
	if(!IS_GAA_EVENT(event))
		return 0;

	test_definition_t test;
	new_default_test_definition(&test, TYPE_CREATURE, "Select a creature with defender to sacrifice.");
	test.keyword = KEYWORD_DEFENDER;

	if( event == EVENT_RESOLVE_ACTIVATION )
		draw_a_card(player);

	return generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED | GAA_LITERAL_PROMPT, MANACOST_X(2), 0, NULL, "Select a creature with defender to sacrifice.", -1, &test, 0);
}

	/*
	CARD_ID_PRECISION_BOLT	19460 => 0x200c078 card_lightning_bolt
	Precision Bolt	|2|R
	Sorcery
	~ deals 3 damage to any target.
	*/

	/*
	CARD_ID_PRICE_OF_FAME	19461
	Price of Fame	|3|B
	Instant
	This spell costs |2 less to cast if it targets a legendary creature.
	Destroy target creature.
	Surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

int card_quasiduplicate(int player, int card, event_t event){
	/*
	CARD_ID_QUASIDUPLICATE	19462
	Quasiduplicate	|1|U|U
	Sorcery
	Create a token that's a copy of target creature you control.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_QUASIDUPLICATE);

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = player;
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL){
		if( valid_target(&td) ){
			copy_token(player, card, player, instance->targets[0].card);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE_YOU_CONTROL", 1, NULL);
}

int card_radical_idea(int player, int card, event_t event){
	/*
	CARD_ID_RADICAL_IDEA	19463
	Radical Idea	|1|U
	Instant
	Draw a card.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_RADICAL_IDEA);

	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	if(event == EVENT_RESOLVE_SPELL){
		draw_a_card(player);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_RALS_DISPERSAL	19464
	Ral's Dispersal	|3|U|U
	Instant
	Return target creature to its owner's hand. You may search your library and/or graveyard for a card named Ral, Caller of Storms, reveal it, and put it into your hand. If you search your library this way, shuffle it.
	*/

	/*
	CARD_ID_RALS_STATICASTER	19465
	Ral's Staticaster	|2|U|R
	Creature - Viashino Wizard 3/3
	Trample (This creature can deal excess combat damage to the player or planeswalker it's attacking.)
	Whenever ~ attacks, if you control a Ral planeswalker, ~ gets +1/+0 for each card in your hand until end of turn.
	*/

	/*
	CARD_ID_RAL_CALLER_OF_STORMS	19466
	Ral, Caller of Storms	|4|U|R
	Legendary Planeswalker - Ral (4)
	+1: Draw a card.
	-2: ~ deals 3 damage divided as you choose among one, two, or three targets.
	-7: Draw seven cards. ~ deals 7 damage to each creature your opponents control.
	*/

int card_ral_izzet_viceroy(int player, int card, event_t event){
	/*
	CARD_ID_RAL_IZZET_VICEROY	19467
	Ral, Izzet Viceroy	|3|U|R
	Legendary Planeswalker - Ral (5)
	+1: Look at the top two cards of your library. Put one of them into your hand and the other into your graveyard.
	-3: ~ deals damage to target creature equal to the total number of instant and sorcery cards you own in exile and in your graveyard.
	-8: You get an emblem with "Whenever you cast an instant or sorcery spell, this emblem deals 4 damage to any target and you draw two cards."
	*/

	check_legend_rule(player, card, event);

	if (IS_ACTIVATING(event)){

		card_instance_t* instance = get_card_instance(player, card);

		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);

		enum{
			CHOICE_LOOK_2_CARDS = 1,
			CHOICE_DAMAGE,
			CHOICE_EMBLEM
		}
		choice = DIALOG(player, card, event,
						DLG_RANDOM, DLG_PLANESWALKER,
						"Check the first two cards of your deck", 1, 5, 1,
						"Damage target creature", can_target(&td), count_counters(player, card, COUNTER_LOYALTY) > 3 ? 15 : 1, -3,
						"Emblem", 1, count_counters(player, card, COUNTER_LOYALTY) > 8 ? 20 : 1, -8);

	  if (event == EVENT_CAN_ACTIVATE)
		{
		  if (!choice)
			return 0;
		}
	  else if (event == EVENT_ACTIVATE)
		{
		  instance->number_of_targets = 0;
		  switch (choice)
			{
			  case CHOICE_LOOK_2_CARDS:
					break;

			  case CHOICE_DAMAGE:
					new_pick_target(&td, "TARGET_CREATURE", 0, 1);
					break;

			  case CHOICE_EMBLEM:
					break;
			}
		}
	  else// event == EVENT_RESOLVE_ACTIVATION
		switch (choice)
		  {
			case CHOICE_LOOK_2_CARDS:
				{
					select_one_and_mill_the_rest(player, player, 2, TYPE_ANY);
				}
				break;

			case CHOICE_DAMAGE:
				{
					if( valid_target(&td) ){
						int amt = count_rfg_by_type(player, TYPE_SPELL) + count_graveyard_by_type(player, TYPE_SPELL);
						damage_target0(player, card, amt);
					}
				}
				break;

			case CHOICE_EMBLEM:
				{
					generate_token_by_id(player, card, CARD_ID_RAL_IZZET_VICEROY_EMBLEM);
				}

			  break;
		  }
	}

	return planeswalker(player, card, event, 5);
}
int card_ral_izzet_viceroy_emblem(int player, int card, event_t event){
	/*
	CARD_ID_RAL_IZZET_VICEROY_EMBLEM	19468
	Ral, Izzet Viceroy Emblem	""(null-expansion)
	Emblem - Ral
	Whenever you cast an instant or sorcery spell, this emblem deals 4 damage to any target and you draw two cards.
	*/
	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_SPELL, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		td.allow_cancel = 0;

		if( can_target(&td) && new_pick_target(&td, "TARGET_ANY", 0, 0) ){ 
			damage_target0(player, card, 4);
			draw_cards(player, 2);
		}
		get_card_instance(player, card)->number_of_targets = 0;
	}

	return 0;
}

	/*
	CARD_ID_RAMPAGING_MONUMENT	19469
	Rampaging Monument	|4
	Artifact Creature - Cleric 0/0
	Trample
	~ enters the battlefield with three +1/+1 counters on it.
	Whenever you cast a multicolored spell, put a +1/+1 counter on ~.
	*/

	/*
	CARD_ID_RESPONSE	19470
	Response	|RW|RW(null-expansion)
	Instant
	~ deals 5 damage to target attacking or blocking creature.
	*/

int card_response_resurgence(int player, int card, event_t event){
	/*
	CARD_ID_RESPONSE_RESURGENCE	19471
	Response // Resurgence	|RW|RW|/|3|R|W
	Instant // Sorcery
	Response deals 5 damage to target attacking or blocking creature.
	//
	Creatures you control gain first strike and vigilance until end of turn. After this main phase, there is an additional combat phase followed by an additional main phase.
	*/
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_IN_COMBAT;

	if( event == EVENT_PLAY_FIRST_HALF ){
			return generic_spell(player, card, EVENT_CAST_SPELL, GS_CAN_TARGET, &td, "TARGET_ATTACKING_BLOCKING_CREATURE", 1, NULL);
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return hybrid_split_card(player, card, event, CARD_ID_RESPONSE, can_target(&td), 5, CARD_ID_RESURGENCE, can_sorcery_be_played(player, event), 8);
	}

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & 1) ){
			if (valid_target(&td))
				damage_target0(player, card, 5);
		}
		if( (instance->info_slot & 2) ){
			pump_subtype_until_eot(player, card, player, -1, 0, 0, KEYWORD_FIRST_STRIKE, SP_KEYWORD_VIGILANCE);
			extra_combat_effect(player, card, event, 0, NULL, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return hybrid_split_card(player, card, event, CARD_ID_RESPONSE, can_target(&td), 5, CARD_ID_RESURGENCE, can_sorcery_be_played(player, event), 8);
}

	/*
	CARD_ID_RESURGENCE	19472
	Resurgence	|3|R|W(null-expansion)
	Sorcery
	Creatures you control gain first strike and vigilance until end of turn. After this main phase, there is an additional combat phase followed by an additional main phase.
	*/

	/*
	CARD_ID_RHIZOME_LURCHER	19473
	Rhizome Lurcher	|2|B|G
	Creature - Fungus Zombie 2/2
	Undergrowth - ~ enters the battlefield with a number of +1/+1 counters on it equal to the number of creature cards in your graveyard.
	*/

int card_risk_factor(int player, int card, event_t event){
	/*
	CARD_ID_RISK_FACTOR	19474
	Risk Factor	|2|R
	Instant
	Target opponent may have ~ deal 4 damage to them. If that player doesn't, you draw three cards.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/
	if (IS_CASTING_FROM_GRAVE(event))
		return jumpstart(player, card, event, CARD_ID_RISK_FACTOR);

	if(!IS_GS_EVENT(player, card, event))
		return 0;

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.allowed_controller = 1-player;

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			card_instance_t* instance = get_card_instance(player, card);
			int ai_choice = 1;
			if ( life[1-player] > 10 ){
				ai_choice = 0;
			}

			int choice = do_dialog(instance->targets[0].player, player, card, -1, -1, " Take 4 damage\n Opponent draws 3", ai_choice);

			if( choice == 0 ){
				damage_player(instance->targets[0].player, 4, player, card);
			}
			if( choice == 1 ){
				draw_cards(player, 3);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_OPPONENT", 1, NULL);
}

int card_ritual_of_soot(int player, int card, event_t event){
	/*
	CARD_ID_RITUAL_OF_SOOT	19475
	Ritual of Soot	|2|B|B
	Sorcery
	Destroy all creatures with converted mana cost 3 or less.
	*/
	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.cmc = 4;
		test.cmc_flag = F5_CMC_LESSER_THAN_VALUE;
		new_manipulate_all(player, card, 2, &test, ACT_KILL_DESTROY);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

	/*
	CARD_ID_ROC_CHARGER	19476
	Roc Charger	|2|W
	Creature - Bird 1/3
	Flying
	Whenever ~ attacks, target attacking creature without flying gains flying until end of turn.
	*/

	/*
	CARD_ID_ROSEMANE_CENTAUR	19477 => 0x2006970 card_guardian_of_vitu_ghazi
	Rosemane Centaur	|3|G|W
	Creature - Centaur Soldier 4/4
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Vigilance
	*/

	/*
	CARD_ID_RUBBLEBELT_BOAR	19478 => 0x200445e card_vulshok_heartstoker
	Rubblebelt Boar	|3|R
	Creature - Boar 3/3
	When ~ enters the battlefield, target creature gets +2/+0 until end of turn.
	*/

int card_runaway_steam_kin(int player, int card, event_t event){
	/*
	CARD_ID_RUNAWAY_STEAM_KIN	19479
	Runaway Steam-Kin	|1|R
	Creature - Elemental 1/1
	Whenever you cast a |Sred spell, if ~ has fewer than three +1/+1 counters on it, put a +1/+1 counter on ~.
	Remove three +1/+1 counters from ~: Add |R|R|R.
	*/
	if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) && count_counters(player, card, COUNTER_P1_P1) < 3 ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ANY);
		test.color = get_sleighted_color_test(player, card, COLOR_TEST_RED);
		sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);	
	}


	if( event == EVENT_SP_ABILITY ){
		add_1_1_counter(player, card, player, card);
	}

	if( event == EVENT_COUNT_MANA && affect_me(player, card) && can_produce_mana(player, card) && count_1_1_counters(player, card) >= 3){
		declare_mana_available(player, COLOR_RED, (3*(count_1_1_counters(player, card)/3)));
	}

	if( !IS_GAA_EVENT(event) )
		return 0;

	if( event == EVENT_CAN_ACTIVATE )
		return ( can_produce_mana(player, card) && generic_activated_ability(player, card, event, 0, MANACOST0, GVC_COUNTERS(COUNTER_P1_P1, 3), NULL, NULL) );

	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST0, GVC_COUNTERS(COUNTER_P1_P1, 3), NULL, NULL);
		tapped_for_mana_color = -2;
	}

	if( event == EVENT_RESOLVE_ACTIVATION )
		produce_mana(player, COLOR_RED, 3);

	return 0;
}

int card_selective_snare(int player, int card, event_t event){
	/*
	CARD_ID_SELECTIVE_SNARE	19480
	Selective Snare	|X|U
	Sorcery
	Return X target creatures of the creature type of your choice to their owner's hand.
	*/

	if(!IS_GS_EVENT(player, card, event))
		return 0;

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL ){
		instance->targets[17].card = select_a_subtype(player, card);
		td.required_subtype = instance->targets[17].card;
		instance->number_of_targets--;
		//fall through
	}

	if( event == EVENT_RESOLVE_SPELL ){
		td.required_subtype = instance->targets[17].card;
		int i;
		for (i = 0; i < instance->number_of_targets; i++){
			if( validate_target(player, card, &td, i) ){
				bounce_permanent(instance->targets[i].player, instance->targets[i].card);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return x_spell_with_x_targets(player, card, event, &td, "TARGET_CREATURE", 0);
}


	/*
	CARD_ID_SELESNYA_LOCKET	19481
	Selesnya Locket	|3
	Artifact
	|T: Add |G or |W.
	|GW|GW|GW|GW, |T, Sacrifice ~: Draw two cards.
	*/

	/*
	CARD_ID_SEVERED_STRANDS	19482
	Severed Strands	|1|B
	Sorcery
	As an additional cost to cast this spell, sacrifice a creature.
	You gain life equal to the sacrificed creature's toughness. Destroy target creature an opponent controls.
	*/

	/*
	CARD_ID_SILENT_DART	19483
	Silent Dart	|1
	Artifact
	|4, |T, Sacrifice ~: It deals 3 damage to target creature.
	*/

int card_sinister_sabotage(int player, int card, event_t event){
	/*
	CARD_ID_SINISTER_SABOTAGE	19484
	Sinister Sabotage	|1|U|U
	Instant
	Counter target spell.
	Surveil 1. (Look at the top card of your library. You may put that card into your graveyard.)
	*/
	if( event == EVENT_RESOLVE_SPELL ){
		if( counterspell_validate(player, card, NULL, 0) ){
			card_instance_t *instance = get_card_instance(player, card);
			real_counter_a_spell(player, card, instance->targets[0].player, instance->targets[0].card);
			surveil(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_COUNTERSPELL, NULL, NULL, 0, NULL);
}

	/*
	CARD_ID_SKYLINE_SCOUT	19485
	Skyline Scout	|1|W
	Creature - Human Scout 2/1
	Whenever ~ attacks, you may pay |1|W. If you do, it gains flying until end of turn.
	*/

	/*
	CARD_ID_SMELT_WARD_MINOTAUR	19486
	Smelt-Ward Minotaur	|2|R
	Creature - Minotaur Warrior 2/3
	Whenever you cast an instant or sorcery spell, target creature an opponent controls can't block this turn.
	*/

	/*
	CARD_ID_SONIC_ASSAULT	19487
	Sonic Assault	|1|U|R
	Instant
	Tap target creature. ~ deals 2 damage to that creature's controller.
	Jump-start (You may cast this card from your graveyard by discarding a card in addition to paying its other costs. Then exile this card.)
	*/

	/*
	CARD_ID_SPINAL_CENTIPEDE	19488 => 0x200f255 card_lawless_broker
	Spinal Centipede	|2|B
	Creature - Insect 3/2
	When ~ dies, put a +1/+1 counter on target creature you control.
	*/

	/*
	CARD_ID_SPROUTING_RENEWAL	19489
	Sprouting Renewal	|2|G
	Sorcery
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	Choose one -
	* Create a 2/2 |Sgreen and |Swhite Elf Knight creature token with vigilance.
	* Destroy target artifact or enchantment.
	*/

	/*
	CARD_ID_STATUE	19490
	Statue	|2|B|G(null-expansion)
	Instant
	Destroy target artifact, creature, or enchantment.
	*/

	/*
	CARD_ID_STATUS	19491
	Status	|BG(null-expansion)
	Instant
	Target creature gets +1/+1 and gains deathtouch until end of turn.
	*/

	/*
	CARD_ID_STATUS_STATUE	19492
	Status // Statue	|BG|/|2|B|G
	Instant // Instant
	Target creature gets +1/+1 and gains deathtouch until end of turn.
	//
	Destroy target artifact, creature, or enchantment.
	*/

	/*
	CARD_ID_STREET_RIOT	19493
	Street Riot	|4|R
	Enchantment
	As long as it's your turn, creatures you control get +1/+0 and have trample.
	*/

	/*
	CARD_ID_SUMALA_WOODSHAPER	19494
	Sumala Woodshaper	|2|G|W
	Creature - Elf Druid 2/1
	When ~ enters the battlefield, look at the top four cards of your library. You may reveal a creature or enchantment card from among them and put it into your hand. Put the rest on the bottom of your library in a random order.
	*/

	/*
	CARD_ID_SUNHOME_STALWART	19495 => card_blade_instructor
	Sunhome Stalwart	|1|W
	Creature - Human Soldier 2/2
	First strike
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	*/

	/*
	CARD_ID_SWARM_GUILDMAGE	19496
	Swarm Guildmage	|B|G
	Creature - Elf Shaman 2/2
	|4|B, |T: Creatures you control get +1/+0 and gain menace until end of turn. (They can't be blocked except by two or more creatures.)
	|1|G, |T: You gain 2 life.
	*/

	/*
	CARD_ID_SWATHCUTTER_GIANT	19497
	Swathcutter Giant	|4|R|W
	Creature - Giant Soldier 5/5
	Vigilance
	Whenever ~ attacks, it deals 1 damage to each creature defending player controls.
	*/

	/*
	CARD_ID_SWIFTBLADE_VINDICATOR	19498 => 0x200c122 card_serra_angel
	Swiftblade Vindicator	|R|W
	Creature - Human Soldier 1/1
	Double strike, vigilance, trample
	*/

	/*
	CARD_ID_SWORN_COMPANIONS	19499
	Sworn Companions	|2|W
	Sorcery
	Create two 1/1 |Swhite Soldier creature tokens with lifelink.
	*/

	/*
	CARD_ID_TAJIC_LEGIONS_EDGE	19500
	Tajic, Legion's Edge	|1|R|W
	Legendary Creature - Human Soldier 3/2
	Haste
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	Prevent all noncombat damage that would be dealt to other creatures you control.
	|R|W: ~ gains first strike until end of turn.
	*/

	/*
	CARD_ID_TAKE_HEART	19501
	Take Heart	|W
	Instant
	Target creature gets +2/+2 until end of turn. You gain 1 life for each attacking creature you control.
	*/

	/*
	CARD_ID_TENTH_DISTRICT_GUARD	19502
	Tenth District Guard	|1|W
	Creature - Human Soldier 2/2
	When ~ enters the battlefield, target creature gets +0/+1 until end of turn.
	*/

int card_thief_of_sanity(int player, int card, event_t event){
	/*
	CARD_ID_THIEF_OF_SANITY	19503
	Thief of Sanity	|1|U|B
	Creature - Specter 2/2
	Flying
	Whenever ~ deals combat damage to a player, look at the top three cards of that player's library, exile one of them face down, then put the rest into their graveyard. You may look at and cast that card for as long as it remains exiled, and you may spend mana as though it were mana of any type to cast that spell.
	*/
	if( damage_dealt_by_me(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_MUST_BE_COMBAT_DAMAGE ) ){
		card_instance_t* instance = get_card_instance(player, card);
		int times_damaged[2] = { BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player) };
		instance->targets[1].player = 0;
		APNAP(p,{
					if( times_damaged[p] ){
						int amount = MIN(3, count_deck(p));
						if( amount ){
							test_definition_t test;
							new_default_test_definition(&test, TYPE_ANY, "Select a card to exile.");
							if( player == AI ){
								test.type = TYPE_LAND;
								test.type_flag = DOESNT_MATCH;
							}
							test.create_minideck = amount;
							test.no_shuffle = 1;
							int selected = new_select_a_card(player, p, TUTOR_FROM_DECK, (player == HUMAN ? 1 : 0), AI_MAX_VALUE, -1, &test);
							if( selected == -1 ){
								new_default_test_definition(&test, TYPE_ANY, "Select a card to exile.");
								selected = new_select_a_card(player, p, TUTOR_FROM_DECK, 1, AI_MAX_VALUE, -1, &test);
							}
							int iid = deck_ptr[p][selected];
							rfg_card_in_deck(p, selected);
							remove_card_from_rfg(p, cards_data[iid].id);
							create_may_play_card_from_exile_effect(player, card, p, cards_data[iid].id, MPCFE_FACE_DOWN | MPCFE_FOR_CMC);
							amount--;
							if( amount ){
								mill(p, amount);
							}
						}
						times_damaged[p]--;
					}
				};
		);
	}
	return 0;
}

int card_thought_erasure(int player, int card, event_t event){
	/*
	CARD_ID_THOUGHT_ERASURE	19504
	Thought Erasure	|U|B
	Sorcery
	Target opponent reveals their hand. You choose a nonland card from it. That player discards that card.
	Surveil 1. (Look at the top card of your library. You may put it into your graveyard.)
	*/

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			ec_definition_t ec;
			default_ec_definition(instance->targets[0].player, player, &ec);

			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_LAND, "Select a nonland card.");
			this_test.type_flag = DOESNT_MATCH;
			new_effect_coercion(&ec, &this_test);
			surveil(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_ONLY_TARGET_OPPONENT, &td, NULL, 1, NULL);
}
	/*
	CARD_ID_THOUGHTBOUND_PHANTASM	19505
	Thoughtbound Phantasm	|U
	Creature - Spirit 2/2
	Defender
	Whenever you surveil, put a +1/+1 counter on ~.
	As long as ~ has three or more +1/+1 counters on it, it can attack as though it didn't have defender.
	*/

int card_thousand_year_storm(int player, int card, event_t event){
	/*
	CARD_ID_THOUSAND_YEAR_STORM	19506
	Thousand-Year Storm	|4|U|R
	Enchantment
	Whenever you cast an instant or sorcery spell, copy it for each other instant and sorcery spell you've cast before it this turn. You may choose new targets for the copies.
	*/
	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_SPELL, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){		
		int i;
		for(i=0; i<get_spell_cast_prior_instant_sorcery_count(trigger_cause_controller, trigger_cause);i++){
			copy_spell_from_stack(player, trigger_cause_controller, trigger_cause);
		}
	}

	return global_enchantment(player, card, event);
}

	/*
	CARD_ID_TORCH_COURIER	19507
	Torch Courier	|R
	Creature - Goblin 1/1
	Haste
	Sacrifice ~: Another target creature gains haste until end of turn.
	*/

int card_trostani_discordant(int player, int card, event_t event){
	/*
	CARD_ID_TROSTANI_DISCORDANT	19508
	Trostani Discordant	|3|G|W
	Legendary Creature - Dryad 1/4
	Other creatures you control get +1/+1.
	When ~ enters the battlefield, create two 1/1 |Swhite Soldier creature tokens with lifelink.
	At the beginning of your end step, each player gains control of all creatures they own.
	*/
	check_legend_rule(player, card, event);
	boost_creature_type(player, card, event, -1, 1, 1, 0, BCT_CONTROLLER_ONLY);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SOLDIER, &token);
		token.s_key_plus = SP_KEYWORD_LIFELINK;
		token.qty = 2;
		generate_token(&token);
	}
	if (current_turn == player && eot_trigger(player, card, event)){
		APNAP(p, {get_back_your_permanents(p, -1, TYPE_CREATURE);};);
	}
	return 0;
}

	/*
	CARD_ID_TRUEFIRE_CAPTAIN	19509
	Truefire Captain	|R|R|W|W
	Creature - Human Knight 4/3
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	Whenever ~ is dealt damage, it deals that much damage to target player.
	*/

	/*
	CARD_ID_UNDERCITY_NECROLISK	19510
	Undercity Necrolisk	|3|B
	Creature - Zombie Lizard 3/3
	|1, Sacrifice another creature: Put a +1/+1 counter on ~. It gains menace until end of turn. Activate this ability only any time you could cast a sorcery. (It can't be blocked except by two or more creatures.)
	*/

	/*
	CARD_ID_UNDERCITY_UPRISING	19511
	Undercity Uprising	|2|B|G
	Sorcery
	Creatures you control gain deathtouch until end of turn. Then target creature you control fights target creature you don't control. (Each deals damage equal to its power to the other.)
	*/

int card_underrealm_lich(int player, int card, event_t event){
	/*
	CARD_ID_UNDERREALM_LICH	19512
	Underrealm Lich	|3|B|G
	Creature - Zombie Elf Shaman 4/3
	If you would draw a card, instead look at the top three cards of your library, then put one into your hand and the rest into your graveyard.
	Pay 4 life: ~ gains indestructible until end of turn. Tap it.
	*/

	if( trigger_condition == TRIGGER_REPLACE_CARD_DRAW && affect_me(player, card) && !suppress_draw ){
		if( reason_for_trigger_controller == player ){
			if(event == EVENT_TRIGGER){
				event_result |= 2u;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					int amount = count_deck(player) < 3 ? count_deck(player) : 3;
					if( amount ){
						test_definition_t this_test;
						default_test_definition(&this_test, TYPE_ANY);
						this_test.create_minideck = 3;
						this_test.no_shuffle = 1;
						new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 1, AI_MAX_VALUE, &this_test);
						amount--;
						if( amount > 0 ){
							 mill(player, amount);
						}
					}
					suppress_draw = 1;
			}
		}
	}
	if( event == EVENT_RESOLVE_ACTIVATION ){
		int p = get_card_instance(player, card)->parent_controller;
		int c = get_card_instance(player, card)->parent_card;
		pump_ability_until_eot(p, c, p, c, 0, 0, 0, SP_KEYWORD_INDESTRUCTIBLE);
		tap_card(p, c);
		if( check_for_special_ability(p, c, SP_KEYWORD_INDESTRUCTIBLE) )
			ai_modifier -= 48;
		if( is_this_dying(p, c) && !check_for_special_ability(p, c, SP_KEYWORD_INDESTRUCTIBLE) )
			ai_modifier += 2*(life[player]-5);
	}
	return generic_activated_ability(player, card, event, 0, MANACOST0, 4, NULL, NULL);

}

	/*
	CARD_ID_UNEXPLAINED_DISAPPEARANCE	19513
	Unexplained Disappearance	|1|U
	Instant
	Return target creature to its owner's hand.
	Surveil 1. (Look at the top card of your library. You may put that card into your graveyard.)
	*/

int card_unmoored_ego(int player, int card, event_t event){
	/*
	CARD_ID_UNMOORED_EGO	19514
	Unmoored Ego	|1|U|B
	Sorcery
	Choose a card name. Search target opponent's graveyard, hand, and library for up to four cards with that name and exile them. That player shuffles their library, then draws a card for each card exiled from their hand this way.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.allowed_controller = 1-player;

	card_instance_t *instance = get_card_instance( player, card );

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int csvid = -1;
			int amount = 0;
			if( player == AI ){
				int turns = 0;
				int count = internal_rand(count_deck(instance->targets[0].player));
				while( turns < 2 ){
						int iid = deck_ptr[instance->targets[0].player][count];
						if( iid != -1 ){
							if( ! has_subtype_by_id(player, cards_data[iid].id, SUBTYPE_BASIC) ){
								csvid = cards_data[iid].id;
								break;
							}
							count++;
						}
						else{
							count = 0;
							turns++;
						}
				}
			}
			else{
				test_definition_t test;
				new_default_test_definition(&test, TYPE_ANY, "Choose a card name.");
				csvid = new_card_from_list(player, 3, &test);
			}
			if( csvid > -1 ){
				amount = lobotomy_effect(player, instance->targets[0].player, csvid, 4, LOBOTOMY_REPORT_ONLY_EXILED_FROM_HAND);
			}
			draw_cards(instance->targets[0].player, amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

	/*
	CARD_ID_URBAN_UTOPIA	19515 => 0x2005e26 card_abundant_growth
	Urban Utopia	|1|G
	Enchantment - Aura
	Enchant land
	When ~ enters the battlefield, draw a card.
	Enchanted land has "|T: Add one mana of any color."
	*/

	/*
	CARD_ID_VEDALKEN_MESMERIST	19516
	Vedalken Mesmerist	|1|U
	Creature - Vedalken Wizard 2/1
	Whenever ~ attacks, target creature an opponent controls gets -2/-0 until end of turn.
	*/

	/*
	CARD_ID_VEILED_SHADE	19517 => 0x2007929 card_ghostly_changeling
	Veiled Shade	|2|B
	Creature - Shade 2/2
	|1|B: ~ gets +1/+1 until end of turn.
	*/

int card_venerated_loxodon(int player, int card, event_t event){
	/*
	CARD_ID_VENERATED_LOXODON	19518
	Venerated Loxodon	|4|W
	Creature - Elephant Cleric 4/4
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	When ~ enters the battlefield, put a +1/+1 counter on each creature that convoked it.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		int i;
		for(i=0;i<18;i++){
			if( get_card_instance(player, card)->targets[i].card > -1 ){
				add_1_1_counter(player, card, player, get_card_instance(player, card)->targets[i].card);
				get_card_instance(player, card)->targets[i].card = -1;
			}
		}
	}

	return generic_spell_with_convoke(player, card, event);
}

	/*
	CARD_ID_VERNADI_SHIELDMATE	19519 => 0x2001187 card_wilt_leaf_cavaliers
	Vernadi Shieldmate	|1|GW
	Creature - Human Soldier 2/2
	Vigilance
	*/

	/*
	CARD_ID_VICIOUS_RUMORS	19520
	Vicious Rumors	|B
	Sorcery
	~ deals 1 damage to each opponent. Each opponent discards a card, then puts the top card of their library into their graveyard. You gain 1 life.
	*/

	/*
	CARD_ID_VIGORSPORE_WURM	19521
	Vigorspore Wurm	|5|G
	Creature - Wurm 6/4
	Undergrowth - When ~ enters the battlefield, target creature gains vigilance and gets +X/+X until end of turn, where X is the number of creature cards in your graveyard.
	~ can't be blocked by more than one creature.
	*/

	/*
	CARD_ID_VIVID_REVIVAL	19522
	Vivid Revival	|4|G
	Sorcery
	Return up to three target multicolored cards from your graveyard to your hand. Exile ~.
	*/

	/*
	CARD_ID_VRASKAS_STONEGLARE	19523
	Vraska's Stoneglare	|4|B|G
	Sorcery
	Destroy target creature. You gain life equal to its toughness. You may search your library and/or graveyard for a card named Vraska, Regal Gorgon, reveal it, and put it into your hand. If you search your library this way, shuffle it.
	*/

int card_vraska_golgari_queen(int player, int card, event_t event){
	/*
	CARD_ID_VRASKA_GOLGARI_QUEEN	19524
	Vraska, Golgari Queen	|2|B|G
	Legendary Planeswalker - Vraska (4)
	+2: You may sacrifice another permanent. If you do, you gain 1 life and draw a card.
	-3: Destroy target nonland permanent with converted mana cost 3 or less.
	-9: You get an emblem with "Whenever a creature you control deals combat damage to a player, that player loses the game."
	*/

	check_legend_rule(player, card, event);

	if (!IS_ACTIVATING(event))
		return planeswalker(player, card, event, 4);

	card_instance_t* instance = get_card_instance(player, card);

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.special = TARGET_SPECIAL_CMC_LESSER_OR_EQUAL;
	td.extra = 3;
	td.illegal_type = TYPE_LAND;

	enum{
		CHOICE_SAC = 1,
		CHOICE_DESTROY,
		CHOICE_EMBLEM
	}
	choice = DIALOG(player, card, event,
					DLG_RANDOM, DLG_PLANESWALKER,
					"Sac to draw and gain life", 1, 5, 2,
					"Destroy target nonland", can_target(&td), count_counters(player, card, COUNTER_LOYALTY) > 3 ? 15 : 1, -3,
					"Emblem", 1, 20, -9);

  if (event == EVENT_CAN_ACTIVATE)
	{
	  if (!choice)
		return 0;
	}
  else if (event == EVENT_ACTIVATE)
	{
	  instance->number_of_targets = 0;
	  switch (choice)
		{
		  case CHOICE_SAC:
				break;

		  case CHOICE_DESTROY:
				new_pick_target(&td, "Select target nonland permanent with converted mana cost 3 or less.", 0, 1 | GS_LITERAL_PROMPT);
				break;

		  case CHOICE_EMBLEM:
				break;
		}
	}
  else	// event == EVENT_RESOLVE_ACTIVATION
	{
	  switch (choice)
		{
		  case CHOICE_SAC:
			{
				test_definition_t test;
				new_default_test_definition(&test, TYPE_PERMANENT, "Select a permanent to sacrifice.");
				test.not_me = 1;

				if( new_sacrifice(player, card, player, SAC_DONE, &test) ){
					gain_life(player, 1);
					draw_a_card(player);
				}
			}
			break;

		  case CHOICE_DESTROY:
			{
				if( valid_target(&td) ){
					kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
				}
			}
			break;

		  case CHOICE_EMBLEM:
			{
				generate_token_by_id(player, card, CARD_ID_VRASKA_GOLGARI_QUEEN_EMBLEM);
			}

		  break;
		}
	}
  return planeswalker(player, card, event, 4);
}
int card_vraska_golgari_queen_emblem(int player, int card, event_t event){
	/*
	CARD_ID_VRASKA_GOLGARI_QUEEN_EMBLEM	19525
	Vraska, Golgari Queen Emblem	""(null-expansion)
	Emblem - Vraska
	Whenever a creature you control deals combat damage to a player, that player loses the game.
	*/
	test_definition_t test;
	default_test_definition(&test, TYPE_CREATURE);
	check_damage_test(player, -1, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_MUST_BE_COMBAT_DAMAGE,
						player, card, 0, &test);

	if( resolve_damage_trigger(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_MUST_BE_COMBAT_DAMAGE,
								player, card) )
	{
		card_instance_t* instance = get_card_instance(player, card);
		int num[2] = { BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player) };
		instance->targets[1].player = 0;
		while( num[0] ){
			lose_the_game(0);
			num[0]--;
		}
		while( num[1] ){
			lose_the_game(1);
			num[1]--;
		}
	}
	return 0;
}

	/*
	CARD_ID_VRASKA_REGAL_GORGON	19526
	Vraska, Regal Gorgon	|5|B|G
	Legendary Planeswalker - Vraska (5)
	+2: Put a +1/+1 counter on up to one target creature. That creature gains menace until end of turn.
	-3: Destroy target creature.
	-10: For each creature card in your graveyard, put a +1/+1 counter on each creature you control.
	*/

	/*
	CARD_ID_WAND_OF_VERTEBRAE	19527
	Wand of Vertebrae	|1
	Artifact
	|T: Put the top card of your library into your graveyard.
	|2, |T, Exile ~: Shuffle up to five target cards from your graveyard into your library.
	*/

	/*
	CARD_ID_WARY_OKAPI	19528 => 0x200c122 card_serra_angel
	Wary Okapi	|2|G
	Creature - Antelope 3/2
	Vigilance
	*/

	/*
	CARD_ID_WATCHER_IN_THE_MIST	19529
	Watcher in the Mist	|3|U|U
	Creature - Spirit 3/4
	Flying
	When ~ enters the battlefield, surveil 2. (Look at the top two cards of your library, then put any number of them into your graveyard and the rest on top of your library in any order.)
	*/

	/*
	CARD_ID_WHISPER_AGENT	19530
	Whisper Agent	|1|UB|UB
	Creature - Human Rogue 3/2
	Flash
	When ~ enters the battlefield, surveil 1. (Look at the top card of your library. You may put it into your graveyard.)
	*/

	/*
	CARD_ID_WHISPERING_SNITCH	19531
	Whispering Snitch	|1|B
	Creature - Vampire Rogue 1/3
	Whenever you surveil for the first time each turn, ~ deals 1 damage to each opponent and you gain 1 life.
	*/

	/*
	CARD_ID_WILD_CERATOK	19532
	Wild Ceratok	|3|G
	Creature - Rhino 4/3
	*/

	/*
	CARD_ID_WISHCOIN_CRAB	19533
	Wishcoin Crab	|3|U
	Creature - Crab 2/5
	*/

	/*
	CARD_ID_WOJEK_BODYGUARD	19534
	Wojek Bodyguard	|2|R
	Creature - Human Soldier 3/3
	Mentor (Whenever this creature attacks, put a +1/+1 counter on target attacking creature with lesser power.)
	~ can't attack or block alone.
	*/

	/*
	CARD_ID_WORLDSOUL_COLOSSUS	19535
	Worldsoul Colossus	|X|G|W
	Creature - Elemental 0/0
	Convoke (Your creatures can help cast this spell. Each creature you tap while casting this spell pays for |1 or one mana of that creature's color.)
	~ enters the battlefield with X +1/+1 counters on it.
	*/
