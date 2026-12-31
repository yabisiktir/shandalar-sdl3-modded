#include "manalink.h"

static const char *steam_vines_surviving_land(int who, int p, int c, int cp, int cc){
 (void)who; (void)cp; (void)cc;
 return get_card_instance(p, c)->kill_code ? "land is leaving the battlefield" : NULL;
}

static int miner_no_lands(int player, int card, event_t event){
 card_instance_t *instance = get_card_instance(player, card);
 if( event == EVENT_CAN_PLAY_LAND && affected_card_controller == instance->targets[1].player ){ event_result |= 1; }
 if( event == EVENT_CLEANUP ){ kill_card(player, card, KILL_EXILE); }
 return 0;
}

static const char *is_attached_to_permanent(int who, int p, int c, int cp, int cc){
 (void)who; (void)cp; (void)cc;
 if( p < 0 || p > 1 || c < 0 || c >= active_cards_count[p] ){ return "must be attached to a permanent"; }
 card_instance_t *a = get_card_instance(p, c);
 return a->damage_target_player >= 0 && a->damage_target_card >= 0 && in_play(a->damage_target_player, a->damage_target_card)
  ? NULL : "must be attached to a permanent";
}


static int spiritualize_effect(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	spirit_link_effect(instance->damage_target_player, instance->damage_target_card, event, player);
	if( event == EVENT_CLEANUP ){ kill_card(player, card, KILL_EXILE); }
	return 0;
}

static int antelope_plains_effect(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	if( !in_play(instance->damage_source_player, instance->damage_source_card) ){
		if( event == EVENT_STATIC_EFFECTS ){ kill_card(player, card, KILL_EXILE); }
		return 0;
	}
	if( event == EVENT_CHANGE_TYPE && affect_me(instance->damage_target_player, instance->damage_target_card) && event_result >= 0 ){
		if( event_result != instance->targets[2].card ){
			if( event_result != instance->targets[2].player || instance->targets[2].card < 0 ){
				instance->targets[2].player = event_result;
				instance->targets[2].card = land_into_new_basic_land_type(event_result, instance->targets[1].card);
			}
			if( instance->targets[2].card >= 0 ){ event_result = instance->targets[2].card; }
		}
	}
	return 0;
}


static void odyssey_reveal_and_mill_chosen(int player, int card, int library_player, int number, int to_mill){
	int count = reveal_top_cards_of_library(library_player, number);
	int chosen[2], num_chosen = 0;
	test_definition_t test;
	new_default_test_definition(&test, TYPE_ANY, "Select a revealed card to put into the graveyard.");
	while( num_chosen < to_mill && count > 0 ){
		int selected = select_card_from_zone(player, library_player, deck_ptr[library_player], count, 1, AI_MAX_VALUE, -1, &test);
		if( selected < 0 ){ break; }
		chosen[num_chosen++] = deck_ptr[library_player][selected];
		remove_card_from_deck(library_player, selected);
		--count;
	}
	/* The spell/trigger controller also orders the cards that stay on top. */
	if( count > 1 ){ rearrange_top_x(library_player, player, count); }
	for( int i = num_chosen-1; i >= 0; --i ){
		int added = add_card_to_hand(library_player, chosen[i]);
		put_on_top_of_deck(library_player, added);
	}
	mill(library_player, num_chosen);
}

static int odyssey_choose_two_grave_cost(int player, int excluded_position, int selected[2]){
	int count = count_graveyard(player);
	int choices[count > 0 ? count : 1];
	for( int i = 0; i < count; ++i ){ choices[i] = i == excluded_position ? iid_draw_a_card : get_grave(player)[i]; }
	test_definition_t test;
	new_default_test_definition(&test, TYPE_ANY, "Select a card to exile as a cost.");
	test.id = cards_data[iid_draw_a_card].id;
	test.id_flag = DOESNT_MATCH;
	for( int i = 0; i < 2; ++i ){
		selected[i] = select_card_from_zone(player, player, choices, count, 0, AI_MIN_VALUE, -1, &test);
		if( selected[i] < 0 ){ spell_fizzled = 1; return 0; }
		choices[selected[i]] = iid_draw_a_card;
	}
	if( selected[0] < selected[1] ){ SWAP(selected[0], selected[1]); }
	return 1;
}


static int dreamwinder_island_until_eot(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	int subtype = instance->targets[1].card;
	if( event == EVENT_CHANGE_TYPE && affect_me(instance->damage_target_player, instance->damage_target_card)
		&& in_play(instance->damage_target_player, instance->damage_target_card)
		&& (subtype == SUBTYPE_FOREST || subtype == SUBTYPE_PLAINS || subtype == SUBTYPE_ISLAND)
		&& event_result >= 0 ){
		/* Artifact and animated lands need a dynamic type. Reuse it rather than
		 * spending another type slot every time characteristics are queried. */
		if( event_result != instance->targets[2].card ){
			if( event_result != instance->targets[2].player || instance->targets[2].card < 0 ){
				instance->targets[2].player = event_result;
				instance->targets[2].card = land_into_new_basic_land_type(event_result, subtype);
			}
			if( instance->targets[2].card >= 0 ){ event_result = instance->targets[2].card; }
		}
	}
	if( event == EVENT_CLEANUP ){ kill_card(player, card, KILL_REMOVE); }
	return 0;
}


// Functions
static void goyf(int player, int card, event_t event, type_t type){

	if( (event == EVENT_POWER || event == EVENT_TOUGHNESS) && player != -1 && affect_me(player, card) ){
		int amount = count_graveyard_by_type(0, type) + count_graveyard_by_type(1, type);
		set_characteristic_pt(amount);
	}
}

int can_pay_flashback(int player, int iid, event_t event, int colorless, int black, int blue, int green, int red, int white){
	int cless = get_updated_casting_cost(player, -1, iid, event, colorless);
	cless-=(2*count_cards_by_id(player, CARD_ID_CATALYST_STONE));
	cless+=(2*count_cards_by_id(1-player, CARD_ID_CATALYST_STONE));
	if( cless < 0 ){
		cless = 0;
	}
	int previous = set_paying_for_spell(1);
	int result = has_mana_multi(player, cless, black, blue, green, red, white) ? 1 : 0;
	set_paying_for_spell(previous);
	return result;
}

int pay_flashback(int player, int iid, event_t event, int colorless, int black, int blue, int green, int red, int white){
	int orig_colorless = colorless;
	int cless = get_updated_casting_cost(player, -1, iid, event, colorless);
	cless-=(2*count_cards_by_id(player, CARD_ID_CATALYST_STONE));
	cless+=(2*count_cards_by_id(1-player, CARD_ID_CATALYST_STONE));
	if( cless < 0 ){
		cless = 0;
	}
	charge_mana_multi(player, cless, black, blue, green, red, white);
	if( orig_colorless == -1 ){
		charge_mana(player, COLOR_COLORLESS, -1);
	}
	if( spell_fizzled != 1 ){
		return GAPAID_EXILE;
	}
	return 0;
}

int do_flashback(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white){
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_GRAVEYARD_ABILITY &&
		can_pay_flashback(player, get_internal_card_id_from_csv_id(get_id(player, card)), event, colorless, black, blue, green, red, white) )
	{
		if( can_legally_play_iid_now(player, get_internal_card_id_from_csv_id(get_id(player, card)), event) ){
			if( cards_data[get_internal_card_id_from_csv_id(get_id(player, card))].type & TYPE_INTERRUPT ){
				return GA_INTERRUPT_ABILITY | GA_PLAYABLE_FROM_GRAVE;
			}
			return GA_PLAYABLE_FROM_GRAVE;
		}
	}
	if( event == EVENT_PAY_FLASHBACK_COSTS ){
		if( cards_data[get_internal_card_id_from_csv_id(get_id(player, card))].type & TYPE_INTERRUPT ){
			instance->targets[0].player = card_on_stack_controller;
			instance->targets[0].card = card_on_stack;
			instance->number_of_targets = 1;
		}
		return pay_flashback(player, get_internal_card_id_from_csv_id(get_id(player, card)), event, colorless, black, blue, green, red, white);
	}
	return 0;
}

static int od_land(int player, int card, event_t event, int color1, int color2){
    //|1, |T: Add |color1|color2 to your mana pool
	if( event == EVENT_RESOLVE_SPELL ){
		play_land_sound_effect(player, card);
	}

	if( event == EVENT_CAN_ACTIVATE && ! is_tapped(player, card) && (has_mana(player, COLOR_COLORLESS, 1) || mana_colors_added[player]) &&
		get_card_instance(player, card)->targets[1].player != 66
	  ){
		return can_produce_mana(player, card);
	}

	if(event == EVENT_ACTIVATE ){
		if( is_what(player, card, TYPE_LAND) && mana_colors_added[player]){
			int choice = 0;
			if( has_mana(player, COLOR_COLORLESS, 2) )
				choice = do_dialog(player, player, card, -1, -1, " Basic land ability\n Double Mana ability\n Cancel", 1);
			if(choice == 0){
				produce_mana_tapped_all_one_color(player, card, mana_colors_added[player], 1);
				return  0;
			}
			else if( choice == 1){
				goto cont;
			}
			else if( choice == 2){
				cancel = 1;
				return 0;
			}
		}
		else {
			cont:
			{
			get_card_instance(player, card)->targets[1].player = 66;
			charge_mana(player, COLOR_COLORLESS, 1);
			if( spell_fizzled != 1 ){
				produce_mana_tapped2_impl(player, card, color1, 1, color2, 1, 0);//mca=0 since it was checked above
			}
			get_card_instance(player, card)->targets[1].player = 0;
		}}
	}

	if( event == EVENT_COUNT_MANA && affect_me(player, card) ){
		if( ! is_tapped(player, card) && has_mana(player, COLOR_COLORLESS, 1) && get_card_instance(player, card)->targets[1].player != 66 &&
			can_produce_mana(player, card) )
		{
			if( multi_mana_transmutation[player][0] && check_battlefield_for_id(player, CARD_ID_MANA_REFLECTION) && is_what(player, card, TYPE_LAND) ){
				declare_mana_available_maybe_hex(player, multi_mana_transmutation[player][0] | mana_colors_added[player], multi_mana_transmutation[player][1]);
			}
			else if (check_special_flags2(player, card, SF2_CONTAMINATION) && card >= 0){
				int amount1 = 1, amount2 = 1;
				if( mana_quantity_override[player][color1] > -1 || mana_quantity_override[player][color2] > -1 ){
					amount1 = mana_quantity_override[player][color1];
					amount2 = 0;
				}
				declare_mana_available(player, mana_color_override[player][color1], amount1);
				declare_mana_available(player, mana_color_override[player][color2], amount2);
			}
			else{
				declare_mana_available(player, COLOR_COLORLESS, -1);
				declare_mana_available(player, color1, 1);
				declare_mana_available(player, color2, 1);
			}
		}
		else if(mana_colors_added[player] && ! is_tapped(player, card) && can_produce_mana(player, card))
			declare_mana_available_maybe_hex(player, mana_colors_added[player], 1);
	}

	return 0;
}

static int od_egg(int player, int card, event_t event, int color1, int color2){
	// Drawing makes this a nonmana ability (CR 605.1a).  Only its costs
	// happen during activation; both mana and the draw wait for resolution.
	if( event == EVENT_RESOLVE_ACTIVATION ){
		produce_mana(player, color1, 1);
		produce_mana(player, color2, 1);
		draw_cards(player, 1);
	}
	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_SACRIFICE_ME, MANACOST_X(2), 0, NULL, NULL);
}

static void od_shrine(int player, int card, event_t event){

	if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) ){
		int csvid = get_card_name(trigger_cause_controller, trigger_cause);
		int amount = count_graveyard_by_id(ANYBODY, csvid);
		dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
		if( amount )
			sp_ability_trigger(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ANY, NULL, player, card);
	}
}

static void threshold_mod_for_pt_and_abilitie(int player, int card, event_t event, int pow, int tou, int key, int s_key){
	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) && has_threshold(player)  ){
		if( (event == EVENT_POWER || event == EVENT_TOUGHNESS || event == EVENT_ABILITIES) && affect_me(player, card) ){
			switch( event ){
					case EVENT_POWER:
						event_result += pow;
						break;
					case EVENT_TOUGHNESS:
						event_result += tou;
						break;
					case EVENT_ABILITIES:
					{
						special_abilities(player, card, event, s_key, player, card);
						event_result |= key;
						break;
					}
					default:
						break;
			}
		}
	}
}

static int discard_multiple_cards_at_once(int player, int card, int ai_max){
	int hand_copy[2][MAX(1, active_cards_count[player])];
	int hcc = 0;
	for(int c = 0; c < active_cards_count[player]; ++c){
		if( in_hand(player, c) ){
			hand_copy[0][hcc] = get_card_instance(player, c)->internal_card_id;
			hand_copy[1][hcc++] = c;
		}
	}

	test_definition_t this_test;
	new_default_test_definition(&this_test, TYPE_ANY, "Select a card to discard.");
	this_test.id = cards_data[iid_draw_a_card].id;
	this_test.id_flag = DOESNT_MATCH;
	int amount = 0;
	while( amount < hcc ){
			int selected = select_card_from_zone(player, player, hand_copy[0], hcc, 0, AI_MIN_VALUE, -1, &this_test);
			if( selected != -1  ){
				hand_copy[0][selected] = iid_draw_a_card;
				amount++;
				if( IS_AI(player) && amount == ai_max ){
					break;
				}
			}
			else{
				break;
			}
	}
	int i;
	for(i=0; i<hcc; i++){
		if( hand_copy[0][i] == iid_draw_a_card ){
			new_discard_card(player, hand_copy[1][i], player, 0);
		}
	}
	return amount;
}

// Cards

int card_aboshan_cephalid_emperor(int player, int card, event_t event){
	/*
	Aboshan, Cephalid Emperor |4|U|U
	Legendary Creature - Cephalid 3/3
	Tap an untapped Cephalid you control: Tap target permanent.
	{U}{U}{U}: Tap all creatures without flying.
	*/

    check_legend_rule(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_PERMANENT);
	td1.allowed_controller = player;
	td1.preferred_controller = player;
	td1.required_subtype = SUBTYPE_CEPHALID;
	td1.illegal_abilities = 0;
	td1.illegal_state = TARGET_STATE_TAPPED;

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_TAP_PERMANENT = 1,
		CHOICE_TAP_ALL_NONFLYERS
	};

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, 0, MANACOST_U(3), 0, NULL, NULL) ){
			return 1;
		}
		if( can_target(&td1) ){
			if( generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST0, 0, &td, NULL) ){
				return 1;
			}
		}
	}

	if(event == EVENT_ACTIVATE ){
		int abils[3] = {
						0,
						generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, 0, MANACOST_U(3), 0, NULL, NULL),
						can_target(&td1) &&
						generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_CAN_TARGET, MANACOST0, 0, &td, NULL) ? 1 : 0
		};
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Tap target permanent", abils[2], current_turn == player ? 10 : 1,
							"Tap all nonflying creatures", abils[1], current_turn != player ? 10 : 1);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_TAP_PERMANENT ){
			if( new_pick_target(&td1, "Select an untapped Cephalid you control.", 0, 1 | GS_LITERAL_PROMPT) ){
				int ceph = instance->targets[0].card;
				generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PERMANENT");
				if( spell_fizzled != 1 ){
					tap_card(player, ceph);
				}
			}
		}
		if( choice == CHOICE_TAP_ALL_NONFLYERS ){
			return generic_activated_ability(player, card, event, 0, MANACOST_U(3), 0, NULL, NULL);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_TAP_PERMANENT && valid_target(&td) ){
			tap_card(instance->targets[0].player, instance->targets[0].card);
		}
		if( instance->info_slot == CHOICE_TAP_ALL_NONFLYERS ){
			test_definition_t this_test2;
			default_test_definition(&this_test2, TYPE_CREATURE);
			this_test2.keyword = KEYWORD_FLYING;
			this_test2.keyword_flag = 1;
			new_manipulate_all(player, card, 2, &this_test2, ACT_TAP);
		}
	}

	return 0;
}

static const char* instant_or_sorcery_is_damaging_me(int who_chooses, int player, int card, int unused_source_player, int unused_source_card)
{
	card_instance_t *instance = get_card_instance(player, card);
	if(	instance->internal_card_id == damage_card ){
		if( instance->targets[3].player & TYPE_SPELL ){
			if( instance->damage_target_player == who_chooses && instance->damage_target_card == -1 &&
				! damage_is_to_planeswalker(instance) )
			{
				return NULL;
			}
		}
	}
	return "must be damage from Instant or Sorcey dealt to you";
}

int card_aboshan_s_desire(int player, int card, event_t event){
	/* CARD_ID_ABOSHANS_DESIRE	5461
	Aboshan's Desire	{U}
	Enchantment — Aura
	Enchant creature
	Enchanted creature has flying.
	Threshold — Enchanted creature has shroud as long as there are seven or more cards in your graveyard. (It can't be the target of spells or abilities.) */

	return generic_aura(player, card, event, player, 0, 0, KEYWORD_FLYING | (has_threshold(player) ? KEYWORD_SHROUD : 0), 0, 0, 0, 0);
}

int card_aegis_of_honor(int player, int card, event_t event){
	/*
	Aegis of Honor |W
	Enchantment
	{1}: The next time an instant or sorcery spell would deal damage to you this turn, that spell deals that damage to its controller instead.
	*/
	if( ! IS_GAA_EVENT(event) ){
		return global_enchantment(player, card, event);
	}

	if( !(land_can_be_played & LCBP_DAMAGE_PREVENTION) ){
		return activate_next_damage_shield(player, card, event, CARD_ID_AEGIS_OF_HONOR);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.extra = target_predicate_extra(instant_or_sorcery_is_damaging_me);
	td.special = TARGET_SPECIAL_EXTRA_FUNCTION;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if (valid_target(&td)){
			card_instance_t *dmg = get_card_instance(instance->targets[0].player, instance->targets[0].card);
			dmg->damage_target_player = dmg->damage_source_player;
		}
	}

	return generic_activated_ability(player, card, event, GAA_DAMAGE_PREVENTION | GAA_CAN_TARGET, MANACOST_X(1), 0, &td, "TARGET_DAMAGE");
}

int card_aether_burst(int player, int card, event_t event){
	/* AEther Burst	|1|U
	 * Instant
	 * Return up to X target creatures to their owners' hands, where X is one plus the number of cards named ~ in all graveyards as you cast ~. */

	if (!IS_CASTING(player, card, event)){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );

	int max_targ = 1 + count_graveyard_by_id(ANYBODY, get_id(player, card));

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		int i;
		for(i=0;i<instance->number_of_targets; i++){
			if( validate_target(player, card, &td, i) ){
				bounce_permanent(instance->targets[i].player, instance->targets[i].card);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_OPTIONAL_TARGET, &td, "TARGET_CREATURE", max_targ , NULL);
}

int card_afflict(int player, int card, event_t event){
	/* CARD_ID_AFFLICT	5465
	Afflict	|2|B
	Instant
	Target creature gets -1/-1 until end of turn. Draw a card. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, -1, -1);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_amugaba(int player, int card, event_t event){
	/* CARD_ID_AMUGABA	5466
	Amugaba	{5}{U}{U}
	Creature — Illusion
	Flying
	{2}{U}, Discard a card: Return this creature to its owner's hand. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		bounce_permanent(instance->parent_controller, instance->parent_card);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_XU(2, 1), 0, NULL, NULL);
}

int card_ancestral_tribute(int player, int card, event_t event){
	/* CARD_ID_ANCESTRAL_TRIBUTE	5467
	Ancestral Tribute	|5|W|W
	Sorcery
	You gain 2 life for each card in your graveyard.
	Flashback |9|W|W|W (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		gain_life(player, count_graveyard(player)*2);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return do_flashback(player, card, event, MANACOST_XW(9, 3));
}

int card_animal_boneyard(int player, int card, event_t event){
	/* CARD_ID_ANIMAL_BONEYARD	5468
	Animal Boneyard	|2|W
	Enchantment - Aura
	Enchant land
	Enchanted land has "|T, Sacrifice a creature: You gain life equal to the sacrificed creature's toughness." */

	if( in_play(player, card) && get_card_instance(player, card)->damage_target_player != -1 ){
		card_instance_t *instance = get_card_instance(player, card);

		int t_player = instance->damage_target_player;
		int t_card = instance->damage_target_card;

		if( event == EVENT_CAN_ACTIVATE ){
			return generic_activated_ability(t_player, t_card, event, GAA_UNTAPPED | GAA_SACRIFICE_CREATURE, MANACOST0, 0, NULL, NULL);
		}

		if( event == EVENT_ACTIVATE ){
			if( life[t_player] < 6 ){
				ai_modifier += 48;
			}
			test_definition_t test;
			new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to sacrifice.");
			int sac = new_sacrifice(t_player, t_card, t_player, SAC_JUST_MARK|SAC_AS_COST|SAC_RETURN_CHOICE, &test);
			if (!sac){
				cancel = 1;
				return 0;
			}
			generic_activated_ability(t_player, t_card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL);
			if( spell_fizzled != 1 ){
				instance->targets[9].player = t_player;
				instance->info_slot = get_toughness(BYTE2(sac), BYTE3(sac));
				kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
			}
			else{
				state_untargettable(BYTE2(sac), BYTE3(sac), 0);
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t* instance = get_card_instance(player, card);
		gain_life(instance->targets[9].player, instance->info_slot);
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	td.preferred_controller = player;

	return targeted_aura_custom_prompt(player, card, event, &td, "Select target land.");
}

int card_ashen_firebeast(int player, int card, event_t event){
	/* CARD_ID_ASHEN_FIREBEAST	5469
	Ashen Firebeast	{6}{R}{R}
	Creature — Elemental Beast
	{1}{R}: This creature deals 1 damage to each creature without flying. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.keyword = KEYWORD_FLYING;
		test.keyword_flag = DOESNT_MATCH;
		new_damage_all(instance->parent_controller, instance->parent_card, ANYBODY, 1, NDA_ALL_CREATURES, &test);
	}
	return generic_activated_ability(player, card, event, 0, MANACOST_XR(1, 1), 0, NULL, NULL);
}

int card_atogatog(int player, int card, event_t event){
	/* Atogatog	|W|U|B|R|G
	 * Legendary Creature - Atog 5/5
	 * Sacrifice an Atog creature: ~ gets +X/+X until end of turn, where X is the sacrificed creature's power. */

	check_legend_rule(player, card, event);

	if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST){
		/* Greatly simplifying.  Assumes that the other atogs can't pump themselves first, and that if Atogatog's activated ability's cost has increased from 0,
		 * it only needs to be paid once. */

		if (!CAN_ACTIVATE0(player, card)){
			return 0;
		}

		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE, "");
		test.subtype = SUBTYPE_ATOG;
		test.subtype_flag = MATCH;
		test.power = 0;
		test.power_flag = F5_POWER_GREATER_THAN_VALUE;
		test.not_me = 1;

		if (!new_can_sacrifice_as_cost(player, 1, &test)){
			return 0;
		}

		return check_battlefield_for_special_card(player, card, player, CBFSC_GET_TOTAL_POW, &test);
	}

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	test_definition_t test;
	new_default_test_definition(&test, TYPE_CREATURE, "Select an Atog creature to sacrifice.");
	test.subtype = SUBTYPE_ATOG;

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t* instance = get_card_instance(player, card);
		return generic_shade(player, card, event, 0, MANACOST0, instance->info_slot, instance->info_slot, 0, 0);
	}

	return generic_activated_ability_with_sacrifice_as_cost(player, card, event, 0, MANACOST0, 0, NULL, NULL, 0, &test, SARV_REPORT_POWER);
}

int card_aura_graft(int player, int card, event_t event){
 if( !IS_GS_EVENT(player, card, event) ){ return 0; }
	/* CARD_ID_AURA_GRAFT	5472
	Aura Graft	{1}{U}
	Instant
	Gain control of target Aura that's attached to a permanent. Attach it to another permanent it can enchant. */

 target_definition_t td;
 default_target_definition(player, card, &td, TYPE_ENCHANTMENT);
 td.required_subtype = SUBTYPE_AURA;
 td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
 td.extra = target_predicate_extra(is_attached_to_permanent);
 if( event == EVENT_RESOLVE_SPELL ){
  if( valid_target(&td) ){
   card_instance_t *instance = get_card_instance(player, card);
   int ap = instance->targets[0].player, ac = instance->targets[0].card;
   if( ap != player ){ ac = gain_control_permanently(player, ap, ac); ap = player; }
   if( ac >= 0 && in_play(ap, ac) ){
    if( call_card_function(ap, ac, EVENT_CAN_MOVE_AURA) && call_card_function(ap, ac, EVENT_MOVE_AURA) ){
     call_card_function(ap, ac, EVENT_RESOLVE_MOVING_AURA);
    }
   }
  }
  kill_card(player, card, KILL_DESTROY);
 }
 return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_AURA", 1, NULL);
}

int card_auramancer(int player, int card, event_t event){
	/* CARD_ID_AURAMANCER	5473
	Auramancer	|2|W
	Creature - Human Wizard 2/2
	When ~ enters the battlefield, you may return target enchantment card from your graveyard to your hand. */

	// Used externally
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ENCHANTMENT, "Select target enchantment card.");
		if( count_graveyard_by_type(player, TYPE_ENCHANTMENT) && ! graveyard_has_shroud(player) ){
			new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_HAND, 0, AI_MAX_VALUE, &test);
		}
	}

	return 0;
}

int card_aven_archer(int player, int card, event_t event){
	/* CARD_ID_AVEN_ARCHER	5474
	Aven Archer	{3}{W}{W}
	Creature — Bird Soldier Archer
	Flying
	{2}{W}, {T}: This creature deals 2 damage to target attacking or blocking creature. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_IN_COMBAT;
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		damage_target0(player, card, 2);
	}
	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_XW(2, 1), 0, &td, "TARGET_ATTACKING_BLOCKING_CREATURE");
}

int card_aven_shrine(int player, int card, event_t event){
	/* CARD_ID_AVEN_SHRINE	5475
	Aven Shrine	|1|W|W
	Enchantment
	Whenever a player casts a spell, that player gains X life, where X is the number of cards in all graveyards with the same name as that spell.*/

	od_shrine(player, card, event);
	if( event == EVENT_SP_ABILITY ){ 
		int csvid = get_card_name(trigger_cause_controller, trigger_cause);
		int result = count_graveyard_by_id(ANYBODY, csvid);
		gain_life(trigger_cause_controller, result);
	}

	return global_enchantment(player, card, event);
}

int card_aven_fisher(int player, int card, event_t event){
	/*
	  Aven Fisher |3|U
	  Creature - Bird Soldier 2/2
	  Flying (This creature can't be blocked except by creatures with flying or reach.)
	  When ~ dies, you may draw a card.
	*/
	if( this_dies_trigger(player, card, event, RESOLVE_TRIGGER_DUH) ){
		draw_cards(player, 1);
	}

	return 0;
}

int card_aven_flock(int player, int card, event_t event){//code for Honor Guard, Capashen Templar, Kjeldoran Outrider, Moonwing Moth, Wall of Faith.
	/*
	  Aven Flock |4|W
	  Creature - Bird Soldier 2/3
	  Flying (This creature can't be blocked except by creatures with flying or reach.)
	  {W}: ~ gets +0/+1 until end of turn.
	*/
	return generic_shade_merge_pt(player, card, event, 0, MANACOST_W(1), 0, 1);
}

int card_aven_windreader(int player, int card, event_t event){
	/* CARD_ID_AVEN_WINDREADER	5477
	Aven Windreader	{3}{U}{U}
	Creature — Bird Soldier Wizard
	Flying (This creature can't be blocked except by creatures with flying or reach.)
	{1}{U}: Target player reveals the top card of their library. */

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		reveal_top_cards_of_library(get_card_instance(player, card)->targets[0].player, 1);
	}
	return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XU(1, 1), 0, &td, "TARGET_PLAYER");
}

int card_balancing_act(int player, int card, event_t event){
	/* CARD_ID_BALANCING_ACT	5478
	Balancing Act	|2|W|W
	Sorcery
	Each player chooses a number of permanents he or she controls equal to the number of permanents controlled by the player who controls the fewest,
	  then sacrifices the rest. Each player discards cards the same way. */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int my_p = count_subtype(player, TYPE_PERMANENT, -1);
		int his_p = count_subtype(1-player, TYPE_PERMANENT, -1);
		if( my_p != his_p ){
			test_definition_t test;
			default_test_definition(&test, TYPE_PERMANENT);
			char msg[100];
			int diff = my_p > his_p ? my_p - his_p : his_p - my_p;
			test.qty = diff;
			if( diff > 1 ){
				scnprintf(msg, 100, "Select %d permanents to sacrifice.", diff);
			}
			else{
				scnprintf(msg, 100, "Select a permanent to sacrifice.");
			}
			int who_will_sacrifice = my_p > his_p ? player : 1-player;
			new_sacrifice(player, card, who_will_sacrifice, SAC_CAUSED | SAC_NO_CANCEL, &test);
		}
		my_p = hand_count[player];
		his_p = hand_count[1-player];
		if( my_p != his_p ){
			int diff = my_p > his_p ? my_p - his_p : his_p - my_p;
			int who_will_discard = my_p > his_p ? player : 1-player;
			new_multidiscard(who_will_discard, diff, 0, player);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_balshan_beguiler(int player, int card, event_t event){
	/* CARD_ID_BALSHAN_BEGUILER	5479
	Balshan Beguiler	{2}{U}
	Creature — Human Wizard
	Whenever this creature deals combat damage to a player, that player reveals the top two cards of their library. You choose one of those cards and put it into their graveyard. */

	if( damage_dealt_by_me(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE | DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS) ){
		card_instance_t *instance = get_card_instance(player, card);
		int hits[2] = {BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player)};
		instance->targets[1].player = 0;
		for( int p = 0; p < 2; ++p ){
			while( hits[p]-- > 0 ){
				odyssey_reveal_and_mill_chosen(player, card, p, 2, 1);
			}
		}
	}
	return 0;
}

int card_balshan_griffin(int player, int card, event_t event){
	/* CARD_ID_BALSHAN_GRIFFIN	5480
	Balshan Griffin	{3}{U}{U}
	Creature — Griffin
	Flying
	{1}{U}, Discard a card: Return this creature to its owner's hand. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		bounce_permanent(instance->parent_controller, instance->parent_card);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_XU(1, 1), 0, NULL, NULL);
}

int card_bamboozle(int player, int card, event_t event){
	/* CARD_ID_BAMBOOZLE	5481
	Bamboozle	{2}{U}
	Sorcery
	Target player reveals the top four cards of their library. You choose two of those cards and put them into that player's graveyard. Put the rest on top of their library in any order. */

	if( !IS_GS_EVENT(player, card, event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			odyssey_reveal_and_mill_chosen(player, card, get_card_instance(player, card)->targets[0].player, 4, 2);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_barbarian_lunatic(int player, int card, event_t event){
	/* CARD_ID_BARBARIAN_LUNATIC	5482
	Barbarian Lunatic	{2}{R}
	Creature — Human Barbarian
	{2}{R}, Sacrifice this creature: It deals 2 damage to target creature. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		damage_target0(player, card, 2);
	}
	return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_XR(2, 1), 0, &td, "TARGET_CREATURE");
}

int card_barbarian_ring(int player, int card, event_t event){
	/* Barbarian Ring	""	0x2001443
	 * Land
	 * |T: Add |R. ~ deals 1 damage to you.
	 * Threshold - |R, |T, Sacrifice ~: It deals 2 damage to any target. Activate this ability only if seven or more cards are in your graveyard. */
	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_MANA = 1,
		CHOICE_SAC_DAMAGE
	};

	if( event == EVENT_ACTIVATE ){
		int choice = CHOICE_MANA;
		if( ! paying_mana() && has_threshold(player) &&
			generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_R(2), 0, &td, NULL) )
		{
			choice = CHOICE_SAC_DAMAGE;
		}
		instance->info_slot = choice;
		if( choice == CHOICE_SAC_DAMAGE && ! IS_AI(player) ){
			choice = DIALOG(player, card, event, DLG_RANDOM,
							"Get mana", 1, 1,
							"Sac & damage", 1, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		if( choice == CHOICE_MANA ){
			mana_producer(player, card, event);
			if( !(mana_colors_added[player] & color_to_color_test(tapped_for_mana_color) ) )//colors that can be added without damage; Contamination et al. would be unchanged
				damage_player(player, 1, player, card);
		}
		if( choice == CHOICE_SAC_DAMAGE ){
			add_state(player, card, STATE_TAPPED);
			generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_R(1), 0,
										&td, "TARGET_ANY");
			if( spell_fizzled == 1 ){
				remove_state(player, card, STATE_TAPPED);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_SAC_DAMAGE && valid_target(&td) ){
			damage_target0(player, card, 2);
		}
	}

	return 0;
}

int card_bash_to_bits(int player, int card, event_t event){
	/* Bash to Bits	|3|R
	 * Instant
	 * Destroy target artifact.
	 * Flashback |4|R|R */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XR(4, 2));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE );
		}
		else{
			kill_card(player, card, KILL_DESTROY );
		}
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ARTIFACT", 1, NULL);
}

int card_battle_of_wits(int player, int card, event_t event)
{
  /* Battle of Wits	|3|U|U
   * Enchantment
   * At the beginning of your upkeep, if you have 200 or more cards in your library, you win the game. */

  if (trigger_condition == TRIGGER_UPKEEP && player == current_turn && affect_me(player, card)
	  && count_deck(player) >= 200 && upkeep_trigger(player, card, event))
	lose_the_game(1-player);

  if (event == EVENT_SHOULD_AI_PLAY && count_deck(player) >= 200)
	lose_the_game(1-player);

  return global_enchantment(player, card, event);
}

int card_battle_strain(int player, int card, event_t event){
	/* CARD_ID_BATTLE_STRAIN	5485
	Battle Strain	|1|R
	Enchantment
	Whenever a creature blocks, ~ deals 1 damage to that creature's controller. */

	if( event == EVENT_DECLARE_BLOCKERS && ! is_humiliated(player, card, AL_TRIG) ){
		int i;
		for(i = active_cards_count[1-current_turn]-1; i > -1; i--){
			if( in_play(1-current_turn, i) && is_what(1-current_turn, i, TYPE_CREATURE) && blocking(1-current_turn, i, event) ){
				damage_player(1-current_turn, 1, player, card);
			}
		}
	}

	return global_enchantment(player, card, event);
}

int card_bearscape(int player, int card, event_t event){
	/* Bearscape	|1|G|G
	 * Enchantment
	 * |1|G, Exile two cards from your graveyard: Put a 2/2 |Sgreen Bear creature token onto the battlefield. */

	if( event == EVENT_CAN_ACTIVATE && count_graveyard(player) > 1 ){
		return generic_activated_ability(player, card, event, 0, MANACOST_XG(1, 1), 0, NULL, NULL);
	}

	if(event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST_XG(1, 1), 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			char msg[100] = "Select a card to exile.";
			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_ANY, msg);
			if( new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_RFG, 0, AI_MIN_VALUE, &this_test) > -1 ){
				new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_RFG, 1, AI_MIN_VALUE, &this_test);
			}
			else{
				spell_fizzled = 1;
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);

		token_generation_t token;
		default_token_definition(instance->parent_controller, instance->parent_card, CARD_ID_BEAR, &token);
		token.pow = token.tou = 2;
		token.color_forced = COLOR_TEST_GREEN;
		generate_token(&token);
	}

	return global_enchantment(player, card, event);
}

int card_beast_attack(int player, int card, event_t event){
	/* CARD_ID_BEAST_ATTACK	5488
	Beast Attack	|2|G|G|G
	Instant
	Create a 4/4 |Sgreen Beast creature token.
	Flashback |2|G|G|G (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_BEAST, &token);
		token.pow = token.tou = 4;
		generate_token(&token);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return do_flashback(player, card, event, MANACOST_XG(2, 3));
}

	/* CARD_ID_BELOVED_CHAPLAIN	5489	-> Vanilla
	Beloved Chaplain	|1|W
	Creature - Human Cleric 1/1
	Protection from creatures */

int card_bomb_squad(int player, int card, event_t event)
{
  /* Bomb Squad	|3|R
   * Creature - Dwarf 1/1
   * |T: Put a fuse counter on target creature.
   * At the beginning of your upkeep, put a fuse counter on each creature with a fuse counter on it.
   * Whenever a creature has four or more fuse counters on it, remove all fuse counters from it and destroy it. That creature deals 4 damage to its
   *   controller. */

  int p, c, counters;

  upkeep_trigger_ability(player, card, event, player);
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	for (p = 0; p <= 1; ++p)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (in_play(p, c) && is_what(p, c, TYPE_CREATURE) && count_counters(p, c, COUNTER_FUSE))
		  add_counter(player, card, p, c, COUNTER_FUSE);

  if (event == EVENT_STATIC_EFFECTS || event == EVENT_SHOULD_AI_PLAY)
	for (p = 0; p <= 1; ++p)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (in_play(p, c) && is_what(p, c, TYPE_CREATURE) && (counters = count_counters(p, c, COUNTER_FUSE)))
		  {
			if (counters >= 4)
			  {
				remove_all_counters(player, card, p, c, COUNTER_FUSE);
				damage_player(p, 4, p, c);
				kill_card(p, c, KILL_DESTROY);
			  }
			else if (event == EVENT_SHOULD_AI_PLAY)
			  ai_modifier += (p == AI ? -16 : 16) * counters;
		  }

  if (!IS_GAA_EVENT(event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);

  if( event == EVENT_ACTIVATE )
	  ai_modifier += (current_turn == 1-player ? 48 : 24);

  if (event == EVENT_RESOLVE_ACTIVATION && valid_target(&td))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  add_counter(player, card, instance->targets[0].player, instance->targets[0].card, COUNTER_FUSE);
	}

  return generic_activated_ability(player, card, event, GAA_UNTAPPED|GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
}

int card_braids_cabal_minion(int player, int card, event_t event){
	/* CARD_ID_BRAIDS_CABAL_MINION	5495
	Braids, Cabal Minion	|2|B|B
	Legendary Creature - Human Minion 2/2
	At the beginning of each player's upkeep, that player sacrifices an artifact, creature, or land. */

	check_legend_rule(player, card, event);

	upkeep_trigger_ability(player, card, event, 2);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ARTIFACT | TYPE_CREATURE | TYPE_LAND, "Select an artifact, creature, or land to sacrifice.");
		new_sacrifice(player, card, current_turn, SAC_CAUSED | SAC_NO_CANCEL, &test);
	}

	return 0;
}

static int burning_sands_effect(int player, int card, event_t event){

	//In case something is copying this and then reverts to its original form.
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->damage_target_player > -1 ){
			if( get_id(instance->damage_target_player, instance->damage_target_card) != CARD_ID_BURNING_SANDS ){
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
						SET_BYTE2(instance->targets[11].player) = 1;
					}
				}
				count_for_gfp_ability_and_store_values(player, card, event, ANYBODY, TYPE_CREATURE, NULL, GFPC_TRACK_CONTROLLER, 0);
			}
		}
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( result && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		int creatures_dead_by_owner[2] = {BYTE0(result), BYTE1(result)};
		test_definition_t test;
		default_test_definition(&test, TYPE_LAND);
		APNAP(p,{
					if( creatures_dead_by_owner[p] ){
						test.qty = creatures_dead_by_owner[p];
						new_sacrifice(player, card, p, SAC_CAUSED | SAC_NO_CANCEL, &test);
					}
				}
		);
		kill_card(player, card, KILL_EXILE);
	}

	if( event == EVENT_CLEANUP && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int card_burning_sands(int player, int card, event_t event)
{
    /* Burning Sands	|3|R|R	0x200d734
     * Enchantment
     * Whenever a creature dies, that creature's controller sacrifices a land. */
	// Used externally
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int found = 0;
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) ){
				card_instance_t *inst = get_card_instance(player, c);
				if( inst->info_slot_fn == burning_sands_effect ){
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
			int legacy = create_targetted_legacy_effect(player, card, &burning_sands_effect, player, card);
			card_instance_t *inst = get_card_instance(player, legacy);
			inst->targets[0].player = player;
			inst->targets[0].card = card;
			inst->number_of_targets = 1;
			add_status(player, legacy, STATUS_INVISIBLE_FX);
		}
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		count_for_gfp_ability_and_store_values(player, card, event, ANYBODY, TYPE_CREATURE, NULL, GFPC_TRACK_CONTROLLER, 0);
	}

	if( get_card_instance(player, card)->kill_code <= 0 ){
		int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
		if( result ){
			int creatures_dead_by_owner[2] = {BYTE0(result), BYTE1(result)};
			test_definition_t test;
			new_default_test_definition(&test, TYPE_LAND, "Select a land to sacrifice.");
			APNAP(p,{
						if( creatures_dead_by_owner[p] ){
							test.qty = creatures_dead_by_owner[p];
							new_sacrifice(player, card, p, SAC_CAUSED | SAC_NO_CANCEL, &test);
						}
					}
			);
		}
	}

	return global_enchantment(player, card, event);
}

int card_cabal_inquisitor(int player, int card, event_t event){
	/* CARD_ID_CABAL_INQUISITOR	5497
	Cabal Inquisitor	{1}{B}
	Creature — Human Minion
	Threshold — {1}{B}, {T}, Exile two cards from your graveyard: Target player discards a card. Activate only as a sorcery and only if there are seven or more cards in your graveyard. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	int flags = GAA_UNTAPPED | GAA_CAN_TARGET | GAA_CAN_SORCERY_BE_PLAYED;
	if( event == EVENT_CAN_ACTIVATE ){
		return has_threshold(player) && generic_activated_ability(player, card, event, flags, MANACOST_XB(1, 1), 0, &td, NULL);
	}
	if( event == EVENT_ACTIVATE ){
		int selected[2];
		if( !odyssey_choose_two_grave_cost(player, -1, selected) ){ return 0; }
		generic_activated_ability(player, card, event, flags, MANACOST_XB(1, 1), 0, &td, "TARGET_PLAYER");
		if( !spell_fizzled ){ for( int i = 0; i < 2; ++i ){ rfg_card_from_grave(player, selected[i]); } }
	}
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){ discard(get_card_instance(player, card)->targets[0].player, 0, player); }
	return 0;
}

int card_cabal_patriarch(int player, int card, event_t event){
	/*
	Cabal Patriarch |3|B|B|B
	Legendary Creature - Human Wizard 5/5
	{2}{B}, Sacrifice a creature: Target creature gets -2/-2 until end of turn.
	{2}{B}, Exile a creature card from your graveyard: Target creature gets -2/-2 until end of turn.
	*/
	check_legend_rule(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	test_definition_t test;
	default_test_definition(&test, TYPE_CREATURE);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XB(2, 1), 0, &td, NULL) ){
			if( can_sacrifice_type_as_cost(player, 1, TYPE_CREATURE) || count_graveyard_by_type(player, TYPE_CREATURE) ){
				return 1;
			}
		}
	}

	if(event == EVENT_ACTIVATE ){
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"Sac a creature", can_sacrifice_type_as_cost(player, 1, TYPE_CREATURE), 1,
							"Exile a creature card", count_graveyard_by_type(player, TYPE_CREATURE), 5);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		int sac = -1;
		if( choice == 1 ){
			scnprintf(test.message, 100, "Select a creature to sacrifice.");
			sac = new_sacrifice(player, card, player, SAC_JUST_MARK|SAC_AS_COST|SAC_RETURN_CHOICE, &test);
			if( ! sac ){
				spell_fizzled = 1;
				return 0;
			}
			state_untargettable(BYTE2(sac), BYTE3(sac), 0);
		}
		if( choice == 2 ){
			scnprintf(test.message, 100, "Select a creature card to exile.");
			sac = new_select_a_card(player, player, TUTOR_FROM_GRAVE, 0, AI_MIN_VALUE, -1, &test);
			if( ! sac ){
				spell_fizzled = 1;
				return 0;
			}
		}
		generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XB(2, 1), 0, &td, "TARGET_CREATURE");
		if( spell_fizzled != 1 ){
			if( choice == 1 ){
				kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
			}
			if( choice == 2 ){
				rfg_card_from_grave(player, sac);
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			pump_until_eot_merge_previous(instance->parent_controller, instance->parent_card,
											instance->targets[0].player, instance->targets[0].card, -2, -2);
		}
	}

	return 0;
}

int card_cabal_pit(int player, int card, event_t event){
	/* Cabal Pit	""
	 * Land
	 * |T: Add |B to your mana pool. ~ deals 1 damage to you.
	 * Threshold - |B, |T, Sacrifice ~: Target creature gets -2/-2 until end of turn. Activate this ability only if seven or more cards are in your graveyard. */

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_MANA = 1,
		CHOICE_SAC_WEAKEN
	};

	if( event == EVENT_ACTIVATE ){
		int choice = CHOICE_MANA;
		if( ! paying_mana() && has_threshold(player) &&
			generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_B(2), 0, &td, NULL) )
		{
			choice = CHOICE_SAC_WEAKEN;
		}
		instance->info_slot = choice;
		if( choice == CHOICE_SAC_WEAKEN && ! IS_AI(player) ){
			choice = DIALOG(player, card, event, DLG_RANDOM,
							"Get mana", 1, 1,
							"Sac & weaken creature", 1, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		if( choice == CHOICE_MANA ){
			mana_producer(player, card, event);
			if( !(mana_colors_added[player] & color_to_color_test(tapped_for_mana_color) ) )//colors that can be added without damage; Contamination et al. would be unchanged
				damage_player(player, 1, player, card);
		}
		if( choice == CHOICE_SAC_WEAKEN ){
			add_state(player, card, STATE_TAPPED);
			generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_B(1), 0,
										&td, "TARGET_CREATURE");
			if( spell_fizzled == 1 ){
				remove_state(player, card, STATE_TAPPED);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_SAC_WEAKEN && valid_target(&td) ){
			pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, -2, -2);
		}
	}

	return 0;
}

int card_cabal_shrine(int player, int card, event_t event){
	/* CARD_ID_CABAL_SHRINE	5500
	Cabal Shrine	|1|B|B
	Enchantment
	Whenever a player casts a spell, that player discards X cards, where X is the number of cards in all graveyards with the same name as that spell.*/

	od_shrine(player, card, event);
	if( event == EVENT_SP_ABILITY ){ 
		int csvid = get_card_name(trigger_cause_controller, trigger_cause);
		int result = count_graveyard_by_id(ANYBODY, csvid);
		new_multidiscard(trigger_cause_controller, result, 0, player);
	}

	return global_enchantment(player, card, event);
}

int card_call_of_the_herd(int player, int card, event_t event){
	/* Call of the Herd	|2|G
	 * Sorcery
	 * Put a 3/3 |Sgreen Elephant creature token onto the battlefield.
	 * Flashback |3|G */

	 if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if(event == EVENT_RESOLVE_SPELL ){
		generate_token_by_id(player, card, CARD_ID_ELEPHANT);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return do_flashback(player, card, event, MANACOST_XG(3, 1));
}

int card_cantivore(int player, int card, event_t event){
	/* Cantivore	|1|W|W
	 * Creature - Lhurgoyf 100/100
	 * Vigilance
	 * ~'s power and toughness are each equal to the number of enchantment cards in all graveyards. */

	vigilance(player, card, event);
	goyf(player, card, event, TYPE_ENCHANTMENT);
	return 0;
}

// catalyst stone --> vanilla

int card_careful_study(int player, int card, event_t event){
	/*
	Careful Study |U
	Sorcery
	Draw two cards, then discard two cards.
	*/
	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += 48;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		draw_cards(player, 2);
		multidiscard(player, 2, 0);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_caustic_tar(int player, int card, event_t event){
	/*
	Caustic Tar |4|B|B
	Enchantment - Aura
	Enchant land
	Enchanted land has "{T}: Target player loses 3 life."
	*/
	if( in_play(player, card) && get_card_instance(player, card)->damage_target_player != -1 ){
		card_instance_t *instance = get_card_instance(player, card);

		int t_player = instance->damage_target_player;
		int t_card = instance->damage_target_card;

		target_definition_t td1;
		default_target_definition(t_player, t_card, &td1, 0);
		td1.zone = TARGET_ZONE_PLAYERS;

		if( event == EVENT_CAN_ACTIVATE ){
			return generic_activated_ability(t_player, t_card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td1, NULL);
		}

		if( event == EVENT_ACTIVATE ){
			ai_modifier += (current_turn == 1-player ? 48 : -48);
			instance->number_of_targets = 0;
			generic_activated_ability(t_player, t_card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL);
			if( spell_fizzled != 1 ){
				if( select_target(player, card, &td1, "Select target player.", &(instance->targets[0])) ){
					instance->info_slot = get_protections_from(t_player, t_card);
					instance->number_of_targets = 1;
				}
				else{
					spell_fizzled = 1;
					remove_state(t_player, t_card, STATE_TAPPED);
				}
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);

		target_definition_t td1;
		base_target_definition(player, card, &td1, 0);
		td1.zone = TARGET_ZONE_PLAYERS;
		td1.allowed_controller = ANYBODY;
		td1.preferred_controller = 1-player;
		td1.illegal_abilities = instance->info_slot;
		if( validate_target(player, card, &td1, 0) ){
			lose_life(instance->targets[0].player, 3);
		}
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	td.preferred_controller = player;
	td.allowed_controller = ANYBODY;

	return targeted_aura_custom_prompt(player, card, event, &td, "Select target land.");
}

int card_cease_fire(int player, int card, event_t event){
	/* CARD_ID_CEASE_FIRE	5505
	Cease-Fire	{2}{W}
	Instant
	Target player can't cast creature spells this turn.
	Draw a card. */

	if( !IS_GS_EVENT(player, card, event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			target_player_cant_cast_type(player, card, get_card_instance(player, card)->targets[0].player, TYPE_CREATURE);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_centaur_garden(int player, int card, event_t event){
	/* Centaur Garden	""
	 * Land
	 * |T: Add |G to your mana pool. ~ deals 1 damage to you.
	 * Threshold - |G, |T, Sacrifice ~: Target creature gets +3/+3 until end of turn. Activate this ability only if seven or more cards are in your graveyard. */

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_MANA = 1,
		CHOICE_SAC_PUMP
	};

	if( event == EVENT_ACTIVATE ){
		int choice = CHOICE_MANA;
		if( ! paying_mana() && has_threshold(player) &&
			generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_G(2), 0, &td, NULL) )
		{
			choice = CHOICE_SAC_PUMP;
		}
		instance->info_slot = choice;
		if( choice == CHOICE_SAC_PUMP && ! IS_AI(player) ){
			choice = DIALOG(player, card, event, DLG_RANDOM,
							"Get mana", 1, 1,
							"Sac & pump creature", 1, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		if( choice == CHOICE_MANA ){
			mana_producer(player, card, event);
			if( !(mana_colors_added[player] & color_to_color_test(tapped_for_mana_color) ) )//colors that can be added without damage; Contamination et al. would be unchanged
				damage_player(player, 1, player, card);
		}
		if( choice == CHOICE_SAC_PUMP ){
			add_state(player, card, STATE_TAPPED);
			generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_G(1), 0,
										&td, "TARGET_CREATURE");
			if( spell_fizzled == 1 ){
				remove_state(player, card, STATE_TAPPED);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_SAC_PUMP && valid_target(&td) ){
			pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 3, 3);
		}
	}

	return 0;
}

int card_cephalid_broker(int player, int card, event_t event){
	/* CARD_ID_CEPHALID_BROKER	5507
	Cephalid Broker	|3|U
	Creature - Cephalid 2/2
	|T: Target player draws two cards, then discards two cards. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = ANYBODY;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PLAYER");
		if( spell_fizzled != 1 ){
			ai_modifier_for_targeted_card_drawing(player, card, 0, 2);
		}
		return 0;
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			draw_cards(instance->targets[0].player, 2);
			new_multidiscard(instance->targets[0].player, 2, 0, player);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PLAYER");
}

int card_cephalid_coliseum(int player, int card, event_t event){
	/* CARD_ID_CEPHALID_COLISEUM	5508
	Cephalid Coliseum	""
	Land
	|T: Add |U to your mana pool. ~ deals 1 damage to you.
	Threshold - |U, |T, Sacrifice ~: Target player draws three cards, then discards three cards. Activate this ability only if seven or more cards are in your graveyard.*/

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = ANYBODY;

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_MANA = 1,
		CHOICE_SAC_DRAW
	};

	if( event == EVENT_ACTIVATE ){
		int choice = CHOICE_MANA;
		if( ! paying_mana() && has_threshold(player) &&
			generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_U(2), 0, &td, NULL) )
		{
			choice = CHOICE_SAC_DRAW;
		}
		instance->info_slot = choice;
		if( choice == CHOICE_SAC_DRAW && ! IS_AI(player) ){
			choice = DIALOG(player, card, event, DLG_RANDOM,
							"Get mana", 1, 1,
							"Sac & draw", 1, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		if( choice == CHOICE_MANA ){
			mana_producer(player, card, event);
			if( !(mana_colors_added[player] & color_to_color_test(tapped_for_mana_color) ) )//colors that can be added without damage; Contamination et al. would be unchanged
				damage_player(player, 1, player, card);
		}
		if( choice == CHOICE_SAC_DRAW ){
			add_state(player, card, STATE_TAPPED);
			generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_U(1), 0,
										&td, "TARGET_CREATURE_OR_PLAYER");
			ai_modifier_for_targeted_card_drawing(player, card, 0, 3);
			if( spell_fizzled == 1 ){
				remove_state(player, card, STATE_TAPPED);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_SAC_DRAW ){
			if( valid_target(&td) ){
				draw_cards(instance->targets[0].player, 3);
				new_multidiscard(instance->targets[0].player, 3, 0, player);
			}
		}
	}

	return 0;
}

int card_cephalid_looter(int player, int card, event_t event){
	/* CARD_ID_CEPHALID_LOOTER	5509
	Cephalid Looter	|2|U
	Creature - Cephalid Rogue 2/1
	|T: Target player draws a card, then discards a card. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = ANYBODY;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PLAYER");
		if( spell_fizzled != 1 ){
			ai_modifier_for_targeted_card_drawing(player, card, 0, 1);
		}
		return 0;
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			draw_cards(instance->targets[0].player, 1);
			new_multidiscard(instance->targets[0].player, 1, 0, player);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PLAYER");
}

int card_cephalid_retainer(int player, int card, event_t event){
	/* CARD_ID_CEPHALID_RETAINER	5510
	Cephalid Retainer	|2|U|U
	Creature - Cephalid 2/3
	|U|U: Tap target creature without flying. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.illegal_abilities |= KEYWORD_FLYING;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			tap_card(instance->targets[0].player, instance->targets[0].card);
		}
	}

	return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_U(2), 0, &td, "TARGET_CREATURE");
}

int card_cephalid_scout(int player, int card, event_t event){
	/* CARD_ID_CEPHALID_SCOUT	5511
	Cephalid Scout	{1}{U}
	Creature — Octopus Wizard Scout
	Flying
	{2}{U}, Sacrifice a land: Draw a card. */

	if( ! IS_GAA_EVENT(event) ){ return 0; }
	if( event == EVENT_RESOLVE_ACTIVATION ){ draw_cards(player, 1); }
	test_definition_t test;
	new_default_test_definition(&test, TYPE_LAND, "Select a land to sacrifice.");
	return generic_activated_ability_with_sacrifice_as_cost(player, card, event, 0, MANACOST_XU(2, 1), 0, NULL, NULL, 0, &test, 0);
}

int card_cephalid_shrine(int player, int card, event_t event){
	/* CARD_ID_CEPHALID_SHRINE	5512
	Cephalid Shrine	|1|U|U
	Enchantment
	Whenever a player casts a spell, counter that spell unless that player pays |X, where X is the number of cards in all graveyards with the same name as the spell.*/

	od_shrine(player, card, event);
	if( event == EVENT_SP_ABILITY ){ 
		int csvid = get_card_name(trigger_cause_controller, trigger_cause);
		int result = count_graveyard_by_id(ANYBODY, csvid);
		int kill = 1;
		if( has_mana(trigger_cause_controller, COLOR_ANY, result) &&
			charge_mana_while_resolving(player, card, EVENT_RESOLVE_TRIGGER, trigger_cause_controller, COLOR_ANY, result) )
		{
			kill = 0;
		}
		if( kill ){
			real_counter_a_spell(player, card, trigger_cause_controller, trigger_cause);
		}
	}

	return global_enchantment(player, card, event);
}

int card_chainflinger(int player, int card, event_t event){
	/* CARD_ID_CHAINFLINGER	5513
	Chainflinger	{3}{R}
	Creature — Beast
	{1}{R}, {T}: This creature deals 1 damage to any target.
	Threshold — {2}{R}, {T}: This creature deals 2 damage to any target. Activate only if there are seven or more cards in your graveyard. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	if( event == EVENT_CAN_ACTIVATE && !can_use_activated_abilities(player, card) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
	int choice = DIALOG(player, card, event, DLG_RANDOM,
		"Deal 1 damage", 1, 1, DLG_MANA(MANACOST_XR(1, 1)), DLG_TAP, DLG_TARGET(&td, "TARGET_ANY"),
		"Deal 2 damage", has_threshold(player), 2, DLG_MANA(MANACOST_XR(2, 1)), DLG_TAP, DLG_TARGET(&td, "TARGET_ANY"));
	if( event == EVENT_CAN_ACTIVATE ){ return choice; }
	if( event == EVENT_RESOLVE_ACTIVATION && choice && valid_target(&td) ){
		damage_target0(player, card, choice == 1 ? 1 : 2);
	}
	return 0;
}

int card_chamber_of_manipulation(int player, int card, event_t event){

	/* Chamber of Manipulation	|2|U|U
	 * Enchantment - Aura
	 * Enchant land
	 * Enchanted land has "|T, Discard a card: Gain control of target creature until end of turn." */

	if( in_play(player, card) && get_card_instance(player, card)->damage_target_player != -1 ){
		card_instance_t *instance = get_card_instance(player, card);

		int t_player = instance->damage_target_player;
		int t_card = instance->damage_target_card;

		target_definition_t td1;
		default_target_definition(t_player, t_card, &td1, TYPE_CREATURE);

		if( event == EVENT_CAN_ACTIVATE ){
			return generic_activated_ability(t_player, t_card, event, GAA_UNTAPPED | GAA_CAN_TARGET | GAA_DISCARD, MANACOST0, 0, &td1, NULL);
		}

		if( event == EVENT_ACTIVATE ){
			instance->number_of_targets = 0;
			generic_activated_ability(t_player, t_card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL);
			if( spell_fizzled != 1 ){
				if( select_target(player, card, &td1, "Select target creature.", &(instance->targets[0])) ){
					instance->info_slot = get_protections_from(t_player, t_card);
					instance->number_of_targets = 1;
					discard(player, 0, player);
				}
				else{
					spell_fizzled = 1;
					remove_state(t_player, t_card, STATE_TAPPED);
				}
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);

		target_definition_t td1;
		default_target_definition(player, card, &td1, 0);
		td1.illegal_abilities = instance->info_slot;

		if( validate_target(player, card, &td1, 0) ){
			gain_control_until_eot(instance->parent_controller, instance->parent_card,
									instance->targets[0].player, instance->targets[0].card);
		}
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	td.preferred_controller = player;
	td.allowed_controller = player;

	return targeted_aura_custom_prompt(player, card, event, &td, "Select target land you control.");
}

int card_chance_encounter(int player, int card, event_t event){
	/* Chance Encounter	|2|R|R
	 * Enchantment
	 * Whenever you win a coin flip, put a luck counter on ~.
	 * At the beginning of your upkeep, if ~ has ten or more luck counters on it, you win the game. */

	if( event == EVENT_COIN_FLIP_WON_OR_LOST && affected_card_controller == player && affected_card == 1)
		add_counter(player, card, player, card, COUNTER_LUCK);

	// Another upkeep trigger can supply the tenth counter before ours is polled.
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_PHASE_CHANGED && current_phase == PHASE_BEGIN_UPKEEP ){
		instance->info_slot = current_turn == player && count_counters(player, card, COUNTER_LUCK) >= 10;
	}
	if( current_turn == player && instance->info_slot && upkeep_trigger(player, card, event) ){
		if( count_counters(player, card, COUNTER_LUCK) >= 10 ){
			lose_the_game(1-player);
		}
	}

	if (event == EVENT_SHOULD_AI_PLAY){
		int counters = count_counters(player, card, COUNTER_LUCK);
		if (player == AI){
			ai_modifier += counters * counters * counters;
		} else if (counters >= 7){
			ai_modifier -= counters * counters * counters;
		}
	}

	return global_enchantment(player, card, event);
}

int card_charmed_pendant(int player, int card, event_t event){
	/* CARD_ID_CHARMED_PENDANT	5516
	Charmed Pendant	|4
	Artifact
	|T, Put the top card of your library into your graveyard: For each colored mana symbol in that card's mana cost, add one mana of that color to your mana pool.
	Activate this ability only any time you could cast an instant. (For example, if the card's mana cost is |3|U|U|B, you add |U|U|B to your mana pool.)*/

	if( event == EVENT_CAN_ACTIVATE ){
		if( can_use_activated_abilities(player, card) && ! is_tapped(player, card) && ! is_animated_and_sick(player, card) ){
			if( deck_ptr[player][0] > -1 ){
				return 1;
			}
		}
	}

	if(event == EVENT_ACTIVATE ){
		ai_modifier += 48;
		card_ptr_t* c = cards_ptr[ cards_data[deck_ptr[player][0]].id ];
		// Unimplemented: Ruling 11/1/2005: If you flip over a hybrid card, you get one of either color mana, not both, for each mana symbol.
		produce_mana_tapped_multi(player, card, 0, c->req.req_black, c->req.req_blue, c->req.req_green, c->req.req_red, c->req.req_white);
		mill(player, 1);
	}

	return 0;
}

int card_chatter_of_squirrel(int player, int card, event_t event){
	/* Chatter of the Squirrel	|G
	 * Sorcery
	 * Put a 1/1 |Sgreen Squirrel creature token onto the battlefield.
	 * Flashback |1|G */

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		generate_token_by_id(player, card, CARD_ID_SQUIRREL);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return do_flashback(player, card, event, MANACOST_XG(1, 1));
}

int card_childhood_horror(int player, int card, event_t event){
	/* CARD_ID_CHILDHOOD_HORROR	5518
	Childhood Horror	|3|B
	Creature - Horror 2/2
	Flying
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +2/+2 and can't block. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 2, 2, 0, SP_KEYWORD_CANNOT_BLOCK);

	return 0;
}

int card_chlorophant(int player, int card, event_t event){
	/* CARD_ID_CHLOROPHANT	5519
	Chlorophant	|G|G|G
	Creature - Elemental 1/1
	At the beginning of your upkeep, you may put a +1/+1 counter on ~.
	Threshold - As long as seven or more cards are in your graveyard, ~ has "At the beginning of your upkeep, you may put another +1/+1 counter on ~."*/

	upkeep_trigger_ability_mode(player, card, event, player, RESOLVE_TRIGGER_DUH);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		int cnters = 1;
		if( has_threshold(player) ){
			cnters++;
		}
		add_1_1_counters(player, card, player, card, cnters);
	}

	return 0;
}

int card_coffin_purge(int player, int card, event_t event){
	/* CARD_ID_COFFIN_PURGE	5520
	Coffin Purge	|B
	Instant
	Exile target card from a graveyard.
	Flashback |B (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_B(1));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	test_definition_t test;
	new_default_test_definition(&test, TYPE_ANY, "Select target card to exile.");

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		int selected = validate_target_from_grave_source(player, card, instance->targets[0].player, 1);
		if( selected != -1 ){
			rfg_card_from_grave(instance->targets[0].player, selected);
		}
		kill_card(player, card, get_flashback(player, card) ? KILL_EXILE : KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_GRAVE_RECYCLER_BOTH_GRAVES, NULL, NULL, 1, &test);
}

int card_cognivore(int player, int card, event_t event){
	/* CARD_ID_COGNIVORE	5521
	Cognivore	|6|U|U
	Creature - Lhurgoyf 100/100
	Flying
	~'s power and toughness are each equal to the number of instant cards in all graveyards. */

	goyf(player, card, event, TYPE_INSTANT | TYPE_INTERRUPT);
	return 0;
}

int card_concentrate(int player, int card, event_t event){
	/*
	  Concentrate |2|U|U
	  Sorcery
	  Draw three cards.
	*/

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += (count_subtype(player, TYPE_LAND, -1)*8);
	}

	if(event == EVENT_RESOLVE_SPELL){
		draw_cards(player, 3);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_confessor(int player, int card, event_t event){
	/* CARD_ID_CONFESSOR	5522
	Confessor	|W
	Creature - Human Cleric 1/1
	Whenever a player discards a card, you may gain 1 life. */

	if( discard_trigger(player, card, event, 2, RESOLVE_TRIGGER_DUH, 0) ){
		gain_life(player, 1);
	}

	return 0;
}

int card_crashing_centaur(int player, int card, event_t event){
	/* CARD_ID_CRASHING_CENTAUR	5523
	Crashing Centaur	{4}{G}{G}
	Creature — Centaur
	{G}, Discard a card: This creature gains trample until end of turn.
	Threshold — As long as there are seven or more cards in your graveyard, this creature gets +2/+2 and has shroud. (It can't be the target of spells or abilities.) */

	threshold_mod_for_pt_and_abilitie(player, card, event, 2, 2, KEYWORD_SHROUD, 0);
	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 0, 0, KEYWORD_TRAMPLE, 0);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_G(1), 0, NULL, NULL);
}

int card_crystal_quarry(int player, int card, event_t event){
	/* CARD_ID_CRYSTAL_QUARRY	5525
	Crystal Quarry	""
	Land
	|T: Add |C to your mana pool.
	|5, |T: Add |W|U|B|R|G to your mana pool. */

	if( event == EVENT_ACTIVATE ){
		int choice = 1;
		if( ! paying_mana() ){
			choice = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE, DLG_AUTOCHOOSE_IF_1,
							"Get 1", 1, 5,
							"Get WUBRG", has_mana(player, COLOR_ANY, 6), 10);
		}
		if( choice == 1 ){
			produce_mana_tapped(player, card, COLOR_COLORLESS, 1);
		}

		if( choice == 2 ){
			add_state(player, card, STATE_TAPPED);
			charge_mana(player, COLOR_ANY, 5);
			if( spell_fizzled != 1 ){
				produce_mana_tapped_multi(player, card, 0, 1, 1, 1, 1, 1);
			}
			else{
				remove_state(player, card, STATE_TAPPED);
			}
			tapped_for_mana_color = -1;
		}
		return 0;
	}

	return mana_producer(player, card, event);
}

int card_cultural_exchanges(int player, int card, event_t event){
	/*
	Cultural Exchange |4|U|U
	Sorcery
	Choose any number of creatures target player controls. Choose the same number of creatures another target player controls.
	Those players exchange control of those creatures. (This effect lasts indefinitely.)
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = player;
	td.preferred_controller = player;
	td.illegal_abilities = 0;
	td.allow_cancel = 2; //"Done" button.

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_CREATURE);
	td2.allowed_controller = 1-player;
	td2.preferred_controller = 1-player;
	td2.illegal_abilities = 0;
	td2.allow_cancel = 0;

	target_definition_t td3;
	default_target_definition(player, card, &td3, 0);
	td3.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST ){
		if( would_validate_arbitrary_target(&td3, player, -1) && would_validate_arbitrary_target(&td3, 1-player, -1) ){
			return basic_spell(player, card, event);
		}
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->targets[0].player = player;
		instance->targets[0].card = -1;
		instance->targets[1].player = 1-player;
		instance->targets[1].card = -1;
		instance->number_of_targets = 2;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td3, 0) && validate_target(player, card, &td3, 1) ){
			int marked[2][151] = {{0}};
			int max = 0;
			while( max < target_available(player, card, &td2) ){
					if( new_pick_target(&td, "Select a creature you control.", 0, GS_LITERAL_PROMPT) ){
						marked[player][instance->targets[0].card] = 1;
						add_state(player, instance->targets[0].card, STATE_TARGETTED);
						max++;
					}
					else{
						break;
					}
			}
			while( max ){
					if( new_pick_target(&td2, "Select a creature you opponent controls.", 0, GS_LITERAL_PROMPT) ){
						marked[1-player][instance->targets[0].card] = 1;
						add_state(1-player, instance->targets[0].card, STATE_TARGETTED);
						max--;
					}
			}
			APNAP(p,{
						int c;
						for( c=active_cards_count[p]-1; c > -1; c-- ){
							if( in_play(p, c) && marked[p][c] ){
								remove_state(p, c, STATE_TARGETTED);
								gain_control_permanently(1-p, p, c);
							}
						}
					}
			);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_cursed_monstrosity(int player, int card, event_t event){
	/* CARD_ID_CURSED_MONSTROSITY	5527
	Cursed Monstrosity	{4}{B}
	Creature — Horror
	Flying
	Whenever this creature becomes the target of a spell or ability, sacrifice it unless you discard a land card. */

	if( in_play(player, card) && !is_humiliated(player, card, AL_TRIG)
		&& becomes_target_of_spell_or_effect(player, card, event, player, card, ANYBODY) ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_LAND, "Select a land card to discard, or cancel to sacrifice this creature.");
		test.zone = TARGET_ZONE_HAND;
		int selected = -1;
		if( check_battlefield_for_special_card(player, card, player, CBFSC_CHECK_ONLY, &test) ){
			selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &test);
		}
		if( selected >= 0 ){ discard_card(player, selected); }
		else{ kill_card(player, card, KILL_SACRIFICE); }
	}
	return 0;
}

int card_darkwater_catacombs(int player, int card, event_t event){
	/* CARD_ID_DARKWATER_CATACOMBS	5528
	Darkwater Catacombs	""
	Land
	|1, |T: Add |U|B to your mana pool. */

	return od_land(player, card, event, COLOR_BLACK, COLOR_BLUE);
}

int card_darkwater_egg(int player, int card, event_t event){
	/* CARD_ID_DARKWATER_EGG	5529
	Darkwater Egg	|1
	Artifact
	|2, |T, Sacrifice ~: Add |U|B to your mana pool. Draw a card. */

	return od_egg(player, card, event, COLOR_BLACK, COLOR_BLUE);
}

int card_decimate(int player, int card, event_t event){
	/* CARD_ID_DECIMATE	5531
	Decimate	|2|R|G
	Sorcery
	Destroy target artifact, target creature, target enchantment, and target land. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td_artifact;
	default_target_definition(player, card, &td_artifact, TYPE_ARTIFACT );

	target_definition_t td_creature;
	default_target_definition(player, card, &td_creature, TYPE_CREATURE );

	target_definition_t td_enchantment;
	default_target_definition(player, card, &td_enchantment, TYPE_ENCHANTMENT );

	target_definition_t td_land;
	default_target_definition(player, card, &td_land, TYPE_LAND );

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST && can_target(&td_artifact) && can_target(&td_creature) && can_target(&td_enchantment) ){
		return generic_spell(player, card, event, GS_CAN_TARGET, &td_land, NULL, 1, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		if( pick_target(&td_artifact, "TARGET_ARTIFACT")
			&& new_pick_target(&td_creature, "TARGET_CREATURE", 1, 1)
			&& new_pick_target(&td_enchantment, "TARGET_ENCHANTMENT", 2, 1) )
		{
			new_pick_target(&td_land, "TARGET_LAND", 3, 1);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td_artifact, 0) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		if( validate_target(player, card, &td_creature, 1) ){
			kill_card(instance->targets[1].player, instance->targets[1].card, KILL_DESTROY);
		}
		if( validate_target(player, card, &td_enchantment, 2) ){
			kill_card(instance->targets[2].player, instance->targets[2].card, KILL_DESTROY);
		}
		if( validate_target(player, card, &td_land, 3) ){
			kill_card(instance->targets[3].player, instance->targets[3].card, KILL_DESTROY);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int ability_decompose(int player, int card, event_t event)
{
  target_definition_t td;
  base_target_definition(player, card, &td, 0);
  td.zone = TARGET_ZONE_PLAYERS;

  card_instance_t* instance = get_card_instance(player, card);

  if (event == EVENT_CAN_ACTIVATE)
	return can_target(&td);

  if (event == EVENT_ACTIVATE
	  && pick_target(&td, "TARGET_GRAVEYARD"))
	{
	  instance->number_of_targets = 0;
	  select_up_to_graveyard_targets(player, instance->targets[0].player, player == instance->targets[0].player ? AI_MIN_VALUE : AI_MAX_VALUE,
										   NULL, 3, &instance->targets[1]);
	}

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  int i, any_exiled = 0, num_targets = 0;
	  for (i = 1; i <= 3; ++i)
		if (instance->targets[i].player != -1)
		  {
			++num_targets;
			int selected = validate_target_from_grave_source(player, card, instance->targets[0].player, i);
			if (selected != -1)
			  {
				rfg_card_from_grave(instance->targets[0].player, selected);
				any_exiled = 1;
			  }
		  }

	  if (num_targets > 0 && !any_exiled)
		spell_fizzled = 1;
	}

  return 0;
}

int card_decompose(int player, int card, event_t event)
{
  /* Decompose	|1|B
   * Sorcery
   * Exile up to three target cards from a single graveyard. */
  // Used externally
  if (!IS_CASTING(player, card, event))
	return 0;

  if (event == EVENT_CAN_CAST)
	return ability_decompose(player, card, EVENT_CAN_ACTIVATE);
  if (event == EVENT_CAST_SPELL && affect_me(player, card))
	return ability_decompose(player, card, EVENT_ACTIVATE);
  if (event == EVENT_RESOLVE_SPELL)
	{
	  ability_decompose(player, card, EVENT_RESOLVE_ACTIVATION);
	  kill_card(player, card, KILL_DESTROY);
	}

  return 0;
}

int card_dedicated_martyr(int player, int card, event_t event){
	/* CARD_ID_DEDICATED_MARTYR	5533
	Dedicated Martyr	|W
	Creature - Human Cleric 1/1
	|W, Sacrifice ~: You gain 3 life. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		gain_life(player, 3);
	}

	return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME, MANACOST_W(1), 0, NULL, NULL);
}

int card_delaying_shield(int player, int card, event_t event){
	/* Delaying Shield	|3|W
	 * Enchantment
	 * If damage would be dealt to you, put that many delay counters on ~ instead.
	 * At the beginning of your upkeep, remove all delay counters from ~. For each delay counter removed this way, you lose 1 life unless
	 *		you pay |1|W. */

	if( event == EVENT_PREVENT_DAMAGE && ! is_humiliated(player, card, AL_TRIG) ){
		card_instance_t *source = get_card_instance(affected_card_controller, affected_card);
		if( damage_card == source->internal_card_id && source->info_slot > 0 ){
			if( source->damage_target_player == player && source->damage_target_card == -1 ){
				add_counters(player, card, player, card, COUNTER_DELAY, source->info_slot);
				source->info_slot = 0;
			}
		}
	}

	upkeep_trigger_ability(player, card, event, player);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		int count = count_counters(player, card, COUNTER_DELAY);
		int paid = 0;
		while( count > 0 ){
				if( has_mana_multi(player, MANACOST_XW(1, 1)) ){
					charge_mana_multi(player, MANACOST_XW(1, 1));
					if( spell_fizzled != 1 ){
						paid++;
					}
				}
				else{
					break;
				}
				count--;
		}
		int ltl = count_counters(player, card, COUNTER_DELAY) - paid;
		lose_life(player, ltl);
		remove_all_counters(player, card, player, card, COUNTER_DELAY);
	}

	return global_enchantment(player, card, event);
}

int card_deluge(int player, int card, event_t event){
	/* CARD_ID_DELUGE	5536
	Deluge	{2}{U}
	Instant
	Tap all creatures without flying. */

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.keyword = KEYWORD_FLYING;
		test.keyword_flag = DOESNT_MATCH;
		new_manipulate_all(player, card, ANYBODY, &test, ACT_TAP);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

int card_dematerialize(int player, int card, event_t event){
	/* CARD_ID_DEMATERIALIZE	5537
	Dematerialize	|3|U
	Sorcery
	Return target permanent to its owner's hand.
	Flashback |5|U|U (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XU(5, 2));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT );

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td, 0) ){
			bounce_permanent(instance->targets[0].player, instance->targets[0].card);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PERMANENT", 1, NULL);
}

int card_demolish(int player, int card, event_t event ){
	/*
	  Demolish |3|R
	  Sorcery
	  Destroy target artifact or land.
	*/

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT | TYPE_LAND);

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td, "Select target artifact or land.", 1, NULL);
}

int card_demoralize(int player, int card, event_t event){
	/* Demoralize	|2|R
	 * Instant
	 * All creatures gain menace until end of turn.
	 * Threshold - If seven or more cards are in your graveyard, creatures can't block this turn. */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) )
		ai_modifier += (count_subtype(player, TYPE_CREATURE, -1) * (has_threshold(player) ? 8 : 4));

	if( event == EVENT_RESOLVE_SPELL ){
		int s_key = has_threshold(player) ? SP_KEYWORD_CANNOT_BLOCK : SP_KEYWORD_MENACE;
		pump_subtype_until_eot(player, card, ANYBODY, -1, 0, 0, 0, s_key);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_deserted_temple(int player, int card, event_t event){
	/* CARD_ID_DESERTED_TEMPLE	5539
	Deserted Temple	""
	Land
	|T: Add |C to your mana pool.
	|1, |T: Untap target land. */

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance( player, card );

	enum{
		CHOICE_MANA = 1,
		CHOICE_UNTAP
	};

	if( event == EVENT_ACTIVATE ){
		instance->number_of_targets = 0;
		int choice = CHOICE_MANA;
		if( ! paying_mana() &&
			generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_X(2), 0, &td, NULL))
		{
			choice = CHOICE_UNTAP;
		}
		instance->info_slot = choice;
		if( choice == CHOICE_UNTAP && ! IS_AI(player) ){
			choice = DIALOG(player, card, event, DLG_RANDOM,
							"Get mana", 1, 1,
							"Untap land", 1, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}

		if( choice == CHOICE_MANA ){
			return mana_producer(player, card, event);
		}

		if( choice == CHOICE_UNTAP ){
			add_state(player, card, STATE_TAPPED);
			generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_X(1), 0, &td, "TARGET_LAND");
			if( spell_fizzled == 1 ){
				remove_state(player, card, STATE_TAPPED);
			}
			tapped_for_mana_color = -1;
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_UNTAP ){
			if( valid_target(&td) ){
				untap_card( instance->targets[0].player, instance->targets[0].card );
			}
		}
	}

	return 0;
}

int card_devoted_caretaker(int player, int card, event_t event){
	/* CARD_ID_DEVOTED_CARETAKER	5540
	Devoted Caretaker	|W
	Creature - Human Cleric 1/2
	|W, |T: Target permanent you control gains protection from instant spells and from sorcery spells until end of turn. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			pump_ability_until_eot(instance->parent_controller, instance->parent_card,
									instance->targets[0].player, instance->targets[0].card, 0, 0,
									KEYWORD_PROT_INSTANTS + KEYWORD_PROT_SORCERIES, 0);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_W(1), 0, &td, "TARGET_CREATURE");
}

int card_diligent_farmhand(int player, int card, event_t event){

	/* Diligent Farmhand	|G
	 * Creature - Human Druid 1/1
	 * |1|G, Sacrifice ~: Search your library for a basic land card and put that card onto the battlefield tapped. Then shuffle your library.
	 * If ~ is in a graveyard, effects from spells named Muscle Burst count it as a card named Muscle Burst. */

	if( event == EVENT_ACTIVATE ){
		if( current_turn == 1-player && count_subtype(player, TYPE_LAND, -1) <= 3 ){
			ai_modifier += (count_subtype(player, TYPE_CREATURE, -1) * 8);
		}
		card_instance_t *instance = get_card_instance(player, card);
		if( check_state(player, card, STATE_BLOCKING) && instance->blocking != 255 ){
			if( get_power(1-player, instance->blocking) >= get_toughness(player, card) &&
				get_toughness(1-player, instance->blocking) > get_power(player, card) )
			{
				ai_modifier += 96;
			}

		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		tutor_basic_lands(player, TUTOR_PLAY_TAPPED, 1);
	}

	return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME, MANACOST_XG(1, 1), 0, NULL, NULL);
}

int card_dirty_wererat(int player, int card, event_t event){
	/* CARD_ID_DIRTY_WERERAT	5542
	Dirty Wererat	|3|B
	Creature - Human Rat Minion 2/3
	|B, Discard a card: Regenerate ~.
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +2/+2 and can't block. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 2, 2, 0, SP_KEYWORD_CANNOT_BLOCK);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance( player, card );
		if( can_regenerate(instance->parent_controller, instance->parent_card) ){
			regenerate_target(instance->parent_controller, instance->parent_card);
		}
	}

	return generic_activated_ability(player, card, event, GAA_DISCARD | GAA_REGENERATION, MANACOST_B(1), 0, NULL, NULL);
}

int card_divine_sacrament(int player, int card, event_t event){
	/* CARD_ID_DIVINE_SACRAMENT	5544
	Divine Sacrament	|1|W|W
	Enchantment
	|SWhite creatures get +1/+1.
	Threshold - |SWhite creatures get an additional +1/+1 as long as seven or more cards are in your graveyard. */

	if( event == EVENT_POWER || event == EVENT_TOUGHNESS ){
		int amt = has_threshold(player) ? 2 : 1;
		boost_creature_by_color(player, card, event, COLOR_TEST_WHITE, amt, amt, 0, BCT_INCLUDE_SELF);
	}

	return global_enchantment(player, card, event);
}

// druid lyrist --> elvish lirist

// dwarvern grunt --> vanilla

static const char* dogged_hunter_token_target(int who_chooses, int player, int card, int source_player, int source_card){
	return is_token(player, card) ? NULL : "Select a creature token.";
}

int card_dogged_hunter(int player, int card, event_t event){
	/* CARD_ID_DOGGED_HUNTER	5545
	Dogged Hunter	{2}{W}
	Creature — Human Nomad
	{T}: Destroy target creature token. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
	td.extra = target_predicate_extra(dogged_hunter_token_target);
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		card_instance_t *instance = get_card_instance(player, card);
		kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
	}
	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
}

int card_dreamwinder(int player, int card, event_t event){
	/* CARD_ID_DREAMWINDER	5546
	Dreamwinder	{3}{U}
	Creature — Serpent
	This creature can't attack unless defending player controls an Island.
	{U}, Sacrifice an Island: Target land becomes an Island until end of turn. */

	if( event == EVENT_ATTACK_LEGALITY && affect_me(player, card) && !is_humiliated(player, card, AL_STATIC)
		&& !check_battlefield_for_subtype(1-player, TYPE_LAND, get_hacked_subtype(player, card, SUBTYPE_ISLAND)) ){
		event_result = 1;
	}
	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	test_definition_t test;
	new_default_test_definition(&test, TYPE_LAND, "Select an Island to sacrifice.");
	test.subtype = get_hacked_subtype(player, card, SUBTYPE_ISLAND);
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		card_instance_t *instance = get_card_instance(player, card);
		int legacy = create_targetted_legacy_effect(player, instance->parent_card, &dreamwinder_island_until_eot, instance->targets[0].player, instance->targets[0].card);
		get_card_instance(player, legacy)->targets[1].card = get_hacked_subtype(player, instance->parent_card, SUBTYPE_ISLAND);
	}
	return generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_CAN_TARGET, MANACOST_U(1), 0, &td, "TARGET_LAND", 0, &test, 0);
}

int card_druid_s_call(int player, int card, event_t event){
	/* CARD_ID_DRUIDS_CALL	5548
	Druid's Call	{1}{G}
	Enchantment — Aura
	Enchant creature
	Whenever enchanted creature is dealt damage, its controller creates that many 1/1 green Squirrel creature tokens. */

	card_instance_t *instance = get_card_instance(player, card);
	if( instance->damage_target_card >= 0 && damage_dealt_to_me_arbitrary(instance->damage_target_player, instance->damage_target_card, event, 0, player, card) ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SQUIRREL, &token);
		token.t_player = instance->damage_target_player;
		token.qty = instance->targets[7].card;
		token.pow = token.tou = 1;
		token.color_forced = COLOR_TEST_GREEN;
		generate_token(&token);
	}
	return vanilla_aura(player, card, event, player);
}

int card_dwarven_recruiter(int player, int card, event_t event){
	/* CARD_ID_DWARVEN_RECRUITER	5550
	Dwarven Recruiter	|2|R
	Creature - Dwarf 2/2
	When ~ enters the battlefield, search your library for any number of Dwarf cards and reveal those cards.
	Shuffle your library, then put them on top of it in any order. */

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		test_definition_t this_test;
		new_default_test_definition(&this_test, 0, "Select a Dwarf card.");
		this_test.subtype = SUBTYPE_DWARF;
		this_test.qty = 100;
		new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND_AND_MARK, 0, AI_MAX_VALUE, &this_test);

		int tutored = 0;
		int i;
		for(i=active_cards_count[player]-1; i > -1; i--){
			if( in_hand(player, i) && check_state(player, i, STATE_TARGETTED) ){
				put_on_top_of_deck(player, i);
				tutored++;
			}
		}
		if( tutored > 1 ){
			rearrange_top_x(player, player, tutored);
		}
	}

	return 0;
}

int card_dwarven_shrine(int player, int card, event_t event){
	/* CARD_ID_DWARVEN_SHRINE	5551
	Dwarven Shrine	|1|R|R
	Enchantment
	Whenever a player casts a spell, ~ deals X damage to that player, where X is twice the number of cards in all graveyards with the same name as that spell.*/

	od_shrine(player, card, event);
	if( event == EVENT_SP_ABILITY ){ 
		int csvid = get_card_name(trigger_cause_controller, trigger_cause);
		int result = count_graveyard_by_id(ANYBODY, csvid);
		damage_player(trigger_cause_controller,  2*result, player, card);
	}

	return global_enchantment(player, card, event);
}

int card_dwarven_strike_force(int player, int card, event_t event){
	/* CARD_ID_DWARVEN_STRIKE_FORCE	5552
	Dwarven Strike Force	{4}{R}
	Creature — Dwarf Berserker
	Discard a card at random: This creature gains first strike and haste until end of turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 0, 0, KEYWORD_FIRST_STRIKE, SP_KEYWORD_HASTE);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD_RANDOM, MANACOST0, 0, NULL, NULL);
}

int card_earnest_fellowship(int player, int card, event_t event){
	/* CARD_ID_EARNEST_FELLOWSHIP	5553
	Earnest Fellowship	|1|W
	Enchantment
	Each creature has protection from its colors. */

	if( event == EVENT_ABILITIES && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		if( is_what(affected_card_controller, affected_card, TYPE_CREATURE) ){
			int clr = get_color(affected_card_controller, affected_card);
			int i;
			for(i=1; i<6; i++){
				if( clr & (1<<i) ){
					event_result |= (1<<(10+i));
				}
			}
		}
	}

	return global_enchantment(player, card, event);
}

int card_earth_rift(int player, int card, event_t event){
	/* CARD_ID_EARTH_RIFT	5554
	Earth Rift	|3|R
	Sorcery
	Destroy target land.
	Flashback |5|R|R (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XR(5, 2));
	}


	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND );

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td, 0) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_LAND", 1, NULL);

}

int card_elephants_ambush(int player, int card, event_t event){
	/* Elephant Ambush	|2|G|G
	 * Instant
	 * Put a 3/3 |Sgreen Elephant creature token onto the battlefield.
	 * Flashback |6|G|G */

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}
	if( event == EVENT_RESOLVE_SPELL ){
		generate_token_by_id(player, card, CARD_ID_ELEPHANT);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}
	return do_flashback(player, card, event, MANACOST_XG(6, 2));
}

static int engulfing_flames_legacy(int player, int card, event_t event){

	if( event == EVENT_CLEANUP ){
		card_instance_t *instance = get_card_instance(player, card);
		remove_status(instance->damage_target_player, instance->damage_target_card, STATUS_CANNOT_REGENERATE);
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int card_engulfing_flames(int player, int card, event_t event){
	/* CARD_ID_ENGULFING_FLAMES	5558
	Engulfing Flames	|R
	Instant
	~ deals 1 damage to target creature. It can't be regenerated this turn.
	Flashback |3|R (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XR(3, 1));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td, 0) ){
			add_status(instance->targets[0].player, instance->targets[0].card, STATUS_CANNOT_REGENERATE);
			create_targetted_legacy_effect(player, card, &engulfing_flames_legacy, instance->targets[0].player, instance->targets[0].card);
			damage_creature(instance->targets[0].player, instance->targets[0].card, 1, player, card);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_entomb2(int player, int card, event_t event){
	/* CARD_ID_ENTOMB	1526
	Entomb	|B
	Instant
	Search your library for a card and put that card into your graveyard. Then shuffle your library. */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += 96;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_ANY, "Select a card to put into your graveyard.");
		new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_GRAVE, 1, AI_GOOD_TO_PUT_IN_GRAVE, &this_test);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_epicenter(int player, int card, event_t event){
	/* CARD_ID_EPICENTER	5559
	Epicenter	|4|R
	Sorcery
	Target player sacrifices a land.
	Threshold - Each player sacrifices all lands he or she controls instead if seven or more cards are in your graveyard. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( ! has_threshold(player) ){
			if( valid_target(&td) ){
				player_sacrifices_a_permanent(player, card, instance->targets[0].player, TYPE_LAND, SAC_CAUSED | SAC_NO_CANCEL);
			}
		}
		else{
			APNAP(p,{
						if( can_cause_sacrifice(player, p) ){
							int c;
							for(c=active_cards_count[p]-1; c > -1; c--){
								if( in_play(p, c) && is_what(p, c, TYPE_LAND) && ! check_special_flags2(p, c, SF2_CANNOT_BE_SACRIFICED) ){
									kill_card(p, c, KILL_SACRIFICE);
								}
							}
						}
					}
			);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_escape_artist(int player, int card, event_t event){
	/* CARD_ID_ESCAPE_ARTIST	5560
	Escape Artist	|1|U
	Creature - Human Wizard 1/1
	~ can't be blocked.
	|U, Discard a card: Return ~ to its owner's hand. */

	unblockable(player, card, event);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		bounce_permanent(instance->parent_controller, instance->parent_card);
	}

	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_U(1), 0, NULL, NULL);
}

int card_execute(int player, int card, event_t event){
	/*
	  Execute |2|B
	  Instant
	  Destroy target white creature. It can't be regenerated.
	  Draw a card.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_color = get_sleighted_color_test(player, card, COLOR_TEST_WHITE);

	card_instance_t *instance = get_card_instance( player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_BURY);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td,
						get_sleighted_color_text(player, card, "Select target %s creature.", COLOR_WHITE), 1, NULL);
}

int card_extract2(int player, int card, event_t event){
	/* CARD_ID_EXTRACT	5561
	Extract	|U
	Sorcery
	Search target player's library for a card and exile it. Then that player shuffles his or her library. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_ANY, "Select a card to exile.");
			new_global_tutor(player, instance->targets[0].player, TUTOR_FROM_DECK, TUTOR_RFG, 1, AI_MAX_VALUE, &this_test);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_face_of_fear(int player, int card, event_t event){
	/* CARD_ID_FACE_OF_FEAR	5562
	Face of Fear	{5}{B}
	Creature — Horror
	{2}{B}, Discard a card: This creature gains fear until end of turn. (It can't be blocked except by artifact creatures and/or black creatures.) */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 0, 0, 0, SP_KEYWORD_FEAR);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_XB(2, 1), 0, NULL, NULL);
}

int card_fervent_denial(int player, int card, event_t event){
	/* CARD_ID_FERVENT_DENIAL	5564
	Fervent Denial	|3|U|U
	Instant
	Counter target spell.
	Flashback |5|U|U (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( IS_CASTING_FROM_GRAVE(event) )
		return do_flashback(player, card, event, MANACOST_XU(5, 2));

	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	else if (event == EVENT_RESOLVE_SPELL) {
		card_instance_t* instance = get_card_instance(player, card);
		if (counterspell_validate(player, card, NULL, 0)){
			real_counter_a_spell(player, card, instance->targets[0].player, instance->targets[0].card);
		}
		instance->number_of_targets = 0;
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
		return 0;
	}
	return counterspell(player, card, event, NULL, 0);
}

int card_filthy_cur(int player, int card, event_t event){
	/* CARD_ID_FILTHY_CUR	5565
	Filthy Cur	{1}{B}
	Creature — Dog
	Whenever this creature is dealt damage, you lose that much life. */

	if( damage_dealt_to_me_arbitrary(player, card, event, 0, player, card) ){
		lose_life(player, get_card_instance(player, card)->targets[7].card);
	}
	return 0;
}

int card_firebolt(int player, int card, event_t event){
	/* Firebolt	|R	0x2008d2e
	 * Sorcery
	 * ~ deals 2 damage to any target.
	 * Flashback |4|R */
	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XR(4, 1));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER );
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td, 0) ){
			damage_target0(player, card, 2);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ANY", 1, NULL);
}

int card_flame_burst(int player, int card, event_t event){
	/* CARD_ID_FLAME_BURST	5567
	Flame Burst	|1|R
	Instant
	~ deals X damage to any target, where X is 2 plus the number of cards named ~ in all graveyards. */

	//Also the real effect of Pardic Firecat is here.
	/* CARD_ID_PARDIC_FIRECAT	5645
	Pardic Firecat	|3|R
	Creature - Elemental Cat 2/3
	Haste
	If ~ is in a graveyard, effects from spells named Flame Burst count it as a card named Flame Burst. */

	if (!IS_GS_EVENT(player, card, event)){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int amount= 2 + count_graveyard_by_id(ANYBODY, get_id(player, card)) + count_graveyard_by_id(ANYBODY, CARD_ID_PARDIC_FIRECAT);
			damage_target0(player, card, amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ANY", 1, NULL);
}

int card_fledgling_imp(int player, int card, event_t event){
	/* CARD_ID_FLEDGLING_IMP	5568
	Fledgling Imp	{2}{B}
	Creature — Imp
	{B}, Discard a card: This creature gains flying until end of turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 0, 0, KEYWORD_FLYING, 0);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_B(1), 0, NULL, NULL);
}

int card_frenetic_ogre(int player, int card, event_t event){
	/* CARD_ID_FRENETIC_OGRE	5569
	Frenetic Ogre	{4}{R}
	Creature — Ogre
	{R}, Discard a card at random: This creature gets +3/+0 until end of turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 3, 0);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD_RANDOM, MANACOST_R(1), 0, NULL, NULL);
}

int card_frightcrawler(int player, int card, event_t event){
	/* CARD_ID_FRIGHTCRAWLER	5570
	Frightcrawler	|1|B
	Creature - Horror 1/1
	Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +2/+2 and can't block. */

	fear(player, card, event);

	threshold_mod_for_pt_and_abilitie(player, card, event, 2, 2, 0, SP_KEYWORD_CANNOT_BLOCK);

	return 0;
}

int card_ghastly_demise(int player, int card, event_t event){
	/*
	Ghastly Demise |B
	Instant
	Destroy target nonblack creature if its toughness is less than or equal to the number of cards in your graveyard.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.illegal_color = get_sleighted_color_test(player, card, COLOR_TEST_BLACK);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		generic_spell(player, card, event, GS_CAN_TARGET, &td,
						get_sleighted_color_text(player, card, "Select target non%s creature.", COLOR_BLACK), 1, NULL);
		if( spell_fizzled != 1 ){
			if( get_toughness(instance->targets[0].player, instance->targets[0].card) > count_graveyard(player) ){
				ai_modifier -= 96;
			}
		}
		return 0;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td, 0) ){
			if( get_toughness(instance->targets[0].player, instance->targets[0].card) <= count_graveyard(player) ){
				kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td,
						get_sleighted_color_text(player, card, "Select target non%s creature.", COLOR_BLACK), 1, NULL);
}

int card_gorilla_titan(int player, int card, event_t event){
	/* CARD_ID_GORILLA_TITAN	1706
	Gorilla Titan	|3|G|G
	Creature - Ape 4/4
	Trample
	~ gets +4/+4 as long as there are no cards in your graveyard. */

	if(event == EVENT_POWER || event == EVENT_TOUGHNESS){
		if( affect_me(player, card) && count_graveyard(player) == 0 && ! is_humiliated(player, card, AL_STATIC) ){
			event_result += 4;
		}
	}
	return 0;
}

int card_graceful_antelope(int player, int card, event_t event){
	/* CARD_ID_GRACEFUL_ANTELOPE	5572
	Graceful Antelope	{2}{W}{W}
	Creature — Antelope
	Plainswalk (This creature can't be blocked as long as defending player controls a Plains.)
	Whenever this creature deals combat damage to a player, you may have target land become a Plains until this creature leaves the battlefield. */

	if( damage_dealt_by_me(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE | DDBM_MUST_DAMAGE_PLAYER | DDBM_TRIGGER_OPTIONAL) ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_LAND);
		if( can_target(&td) && pick_target(&td, "TARGET_LAND") ){
			card_instance_t *instance = get_card_instance(player, card);
			int legacy = create_targetted_legacy_effect(player, card, antelope_plains_effect, instance->targets[0].player, instance->targets[0].card);
			get_card_instance(player, legacy)->targets[1].card = get_hacked_subtype(player, card, SUBTYPE_PLAINS);
		}
	}
	return 0;
}

int card_gravestorm(int player, int card, event_t event){
	/* CARD_ID_GRAVESTORM	5573
	Gravestorm	|B|B|B
	Enchantment
	At the beginning of your upkeep, target opponent may exile a card from his or her graveyard. If that player doesn't, you may draw a card. */

	upkeep_trigger_ability(player, card, event, player);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		int will_draw = 1;
		if( count_graveyard(1-player) > 0 ){
			char msg[100] = "Select a card to exile.";
			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_ANY, msg);
			if( new_global_tutor(1-player, 1-player, TUTOR_FROM_GRAVE, TUTOR_RFG, 0, AI_MIN_VALUE, &this_test) > -1 ){
				will_draw = 0;
			}
		}
		if( will_draw == 1 ){
			draw_cards(player, 1);
		}
	}

	return global_enchantment(player, card, event);
}

int card_ground_seal(int player, int card, event_t event){
	/* CARD_ID_GROUND_SEAL	5574
	Ground Seal	|1|G
	Enchantment
	When ~ enters the battlefield, draw a card.
	Cards in graveyards can't be the targets of spells or abilities. */

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		draw_cards(player, 1);
	}

	return global_enchantment(player, card, event);
}

int card_hallowed_healer(int player, int card, event_t event){
	/* Hallowed Healer	|2|W	0x2008d42
	 * Creature - Human Cleric 1/1
	 * |T: Prevent the next 2 damage that would be dealt to any target this turn.
	 * Threshold - |T: Prevent the next 4 damage that would be dealt to any target this turn. Activate this ability only if seven or more cards are in your graveyard. */
	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.extra = damage_card;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_ACTIVATE ){
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Prevent 2 damage", 1, 1,
							"Prevent 4 damage", has_threshold(player), 5);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			prevent_damage(instance->targets[0].player, instance->targets[0].card, 2*instance->info_slot);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET | GAA_DAMAGE_PREVENTION, MANACOST0, 0,
									&td, "TARGET_DAMAGE");
}

int card_haunting_echoes(int player, int card, event_t event){
	/*
	Haunting Echoes |3|B|B
	Sorcery
	Exile all cards from target player's graveyard other than basic land cards. For each card exiled this way, search that player's library
	  for all cards with the same name as that card and exile them. Then that player shuffles his or her library.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance( player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += (count_graveyard(1-player)*4);
	}


	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int exiled[500];
			int ec = 0;
			int count = count_graveyard(instance->targets[0].player)-1;
			while( count > -1 ){
					int iid = get_grave(instance->targets[0].player)[count];
					if( ! is_basic_land_by_id( cards_data[ iid ].id ) ){
						rfg_card_from_grave(instance->targets[0].player, count);
						if( ec == 0 ){
							exiled[ec] = iid;
							ec++;
						}
						else{
							int i;
							int found = 0;
							for(i=0; i<ec; i++){
								if( exiled[i] == iid ){
									found = 1;
									break;
								}
							}
							if( ! found ){
								exiled[ec] = iid;
								ec++;
							}
						}
					}
					count--;
			}
			int choice = 0;
			if( player == HUMAN ){
				choice = do_dialog(player, player, card, -1, -1, " Remove All Matches\n Manually Pick Cards", 0);
			}
			if( choice == 0 ){
				count = count_deck(instance->targets[0].player)-1;
				while( count > -1 ){
						int i;
						int found = 0;
						for(i=0; i<ec; i++){
							if( deck_ptr[instance->targets[0].player][count] == exiled[i] ){
								found = 1;
								break;
							}
						}
						if( found ){
							rfg_card_in_deck(instance->targets[0].player, count);
						}
						count--;
				}
				show_deck( player, deck_ptr[instance->targets[0].player], count_deck(instance->targets[0].player),
						"Cards Remaining in Deck", 0, gs_done_008b40e0 );
			}
			else{
				int i;
				for(i=0; i<ec; i++){
					int csvid = cards_data[exiled[i]].id;
					test_definition_t test;
					default_test_definition(&test, TYPE_ANY);
					scnprintf(test.message, 100, "Select a card named %s to exile.", cards_ptr[csvid]->name);
					test.id = csvid;
					test.no_shuffle = 1;
					test.qty = count_deck(instance->targets[0].player);
					new_global_tutor(player, instance->targets[0].player, TUTOR_FROM_DECK, TUTOR_RFG, 0, AI_FIRST_FOUND, &test);
				}
			}
			shuffle(instance->targets[0].player);
		}
		kill_card( player, card, KILL_DESTROY );
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_holistic_wisdom(int player, int card, event_t event){
	/*
	Holistic Wisdom |1|G|G
	Enchantment
	{2}, Exile a card from your hand: Return target card from your graveyard to your hand if it shares a card type with the card exiled this way.
		(Artifact, creature, enchantment, instant, land, planeswalker, sorcery, and tribal are card types.)
	*/
	if( ! IS_GAA_EVENT(event) ){
		return global_enchantment(player, card, event);
	}

	test_definition_t this_test;
	new_default_test_definition(&this_test, TYPE_ANY, "Select a card to exile.");

	test_definition_t this_test2;
	new_default_test_definition(&this_test2, TYPE_ANY, "Select target card.");

	if( event == EVENT_CAN_ACTIVATE ){
		if( hand_count[player] ){
			return generic_activated_ability_with_target_in_grave(player, card, event, 0, MANACOST_X(2), 0, NULL, NULL,
																	0, &this_test2, GS_GRAVE_RECYCLER);
		}
	}

	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST_X(2), 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			int selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &this_test);
			if( selected == -1 ){
				spell_fizzled = 1;
				return 0;
			}
			if( IS_AI(player) ){
				this_test2.type = get_type(player, selected);
			}
			int sel2 = select_target_from_grave_source(player, card, player, 0, AI_MAX_VALUE, &this_test, 0);
			if( sel2 == -1 ){
				spell_fizzled = 1;
				return 0;
			}
			int hand_value = get_base_value(player, selected);
			int grave_value = get_base_value(-1, sel2);
			ai_modifier += ((grave_value - hand_value) * 2);
			get_card_instance(player, card)->targets[1].card = get_type(player, selected);
			rfg_card_in_hand(player, selected);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		int selected = validate_target_from_grave_source(player, card, player, 0);
		if( selected != -1 && (cards_data[get_grave(player)[selected]].type & get_card_instance(player, card)->targets[1].card & TYPE_NONEFFECT) ){
			add_card_to_hand(player, get_grave(player)[selected]);
			remove_card_from_grave(player, selected);
		}
	}

	return 0;
}

int card_infected_vermin(int player, int card, event_t event){
	/*
	Infected Vermin |2|B
	Creature - Rat 1/1
	{2}{B}: Infected Vermin deals 1 damage to each creature and each player.
	Threshold - {3}{B}: ~ deals 3 damage to each creature and each player.
		Activate this ability only if seven or more cards are in your graveyard.
	*/
	if( event == EVENT_CAN_ACTIVATE ){
		return generic_activated_ability(player, card, event, 0, MANACOST_XB(2, 1), 0, NULL, NULL);
	}

	if(event == EVENT_ACTIVATE ){
		int ab2 = has_threshold(player) && has_mana_for_activated_ability(player, card, MANACOST_XB(3, 1)) ? 1 : 0;
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"1 Damage to all", 1, 1,
							"3 Damages to all", ab2, 5);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == 1 ){
			return generic_activated_ability(player, card, event, 0, MANACOST_XB(2, 1), 0, NULL, NULL);
		}
		if( choice == 2 ){
			return generic_activated_ability(player, card, event, 0, MANACOST_XB(3, 1), 0, NULL, NULL);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		int dmg = (instance->info_slot * 2)-1;
		new_damage_all(instance->parent_controller, instance->parent_card, ANYBODY, dmg, NDA_ALL_CREATURES | NDA_PLAYER_TOO, NULL);
	}

	return 0;
}

int card_innocent_blood(int player, int card, event_t event){
	/* CARD_ID_INNOCENT_BLOOD	5584
	Innocent Blood	|B
	Sorcery
	Each player sacrifices a creature. */

	if( event == EVENT_CAN_CAST ){
		return 1;
	}
	else if(event == EVENT_RESOLVE_SPELL ){
			impose_sacrifice(player, card, player, 1, TYPE_CREATURE, 0, 0, 0, 0, 0, 0, 0, -1, 0);
			impose_sacrifice(player, card, 1-player, 1, TYPE_CREATURE, 0, 0, 0, 0, 0, 0, 0, -1, 0);
			kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_ivy_elemental(int player, int card, event_t event){
	/* Ivy Elemental	|X|G
	 * Creature - Elemental 0/0
	 * ~ enters the battlefield with X +1/+1 counters on it. */
	// Used externally
	if( event == EVENT_CAST_SPELL && affect_me(player, card) && ! is_token(player, card) ){
		generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
		enters_the_battlefield_with_counters(player, card, event, COUNTER_P1_P1, get_card_instance(player, card)->info_slot);
	}

	return 0;
}

int card_kamahls_desire(int player, int card, event_t event){
	/* CARD_ID_KAMAHLS_DESIRE	5587
	Kamahl's Desire	|1|R
	Enchantment - Aura
	Enchant creature
	Enchanted creature has first strike.
	Threshold - Enchanted creature gets +3/+0 as long as seven or more cards are in your graveyard. */

	int pump = 0;
	if( has_threshold(player) ){
		pump = 3;
	}
	return generic_aura(player, card, event, player, pump, 0, KEYWORD_FIRST_STRIKE, 0, 0, 0, 0);
}

int card_kamahl_pit_fighter(int player, int card, event_t event){
	/* Kamahl, Pit Fighter	|4|R|R	0x2008d56
	 * Legendary Creature - Human Barbarian 6/1
	 * Haste
	 * |T: ~ deals 3 damage to any target. */
	check_legend_rule(player, card, event);

	haste(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			damage_target0(player, card, 3);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_ANY");
}

int card_kirtars_desire(int player, int card, event_t event){
	/* CARD_ID_KIRTARS_DESIRE	5590
	Kirtar's Desire	|W
	Enchantment - Aura
	Enchant creature
	Enchanted creature can't attack.
	Threshold - Enchanted creature can't block as long as seven or more cards are in your graveyard. */

	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) && get_card_instance(player, card)->damage_target_player > -1 ){
		card_instance_t *instance = get_card_instance(player, card);

		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		effect_cannot_attack(player, card, event);

		if( event == EVENT_ABILITIES && affect_me(p, c) && has_threshold(player) ){
			cannot_block(p, c, event);
		}
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	return disabling_aura(player, card, event);
}

int card_kirtars_wrath(int player, int card, event_t event){
	/* Kirtar's Wrath	|4|W|W
	 * Sorcery
	 * Destroy all creatures. They can't be regenerated.
	 * Threshold - If seven or more cards are in your graveyard, instead destroy all creatures, then put two 1/1 |Swhite Spirit creature
	 *		tokens with flying onto the battlefield. Creatures destroyed this way can't be regenerated. */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		new_manipulate_all(player, card, 2, &this_test, ACT_KILL_BURY);

		if( has_threshold(player) ){
			token_generation_t token;
			default_token_definition(player, card, CARD_ID_SPIRIT, &token);
			token.qty = 2;
			token.key_plus = KEYWORD_FLYING;
			token.color_forced = COLOR_TEST_WHITE;
			generate_token(&token);
		}

		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_krosan_archer(int player, int card, event_t event){
	/* CARD_ID_KROSAN_ARCHER	5592
	Krosan Archer	{3}{G}
	Creature — Centaur Archer
	Reach (This creature can block creatures with flying.)
	{G}, Discard a card: This creature gets +0/+2 until end of turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 0, 2, 0, 0);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_G(1), 0, NULL, NULL);
}

int card_krosan_avenger(int player, int card, event_t event){
	/* CARD_ID_KROSAN_AVENGER	5593
	Krosan Avenger	|2|G
	Creature - Human Druid 3/1
	Trample
	Threshold - |1|G: Regenerate ~. Activate this ability only if seven or more cards are in your graveyard. */

	if( has_threshold(player) ){
		return regeneration(player, card, event, MANACOST_XG(1, 1));
	}
	return 0;
}

int card_krosan_beast(int player, int card, event_t event){
	/* CARD_ID_KROSAN_BEAST	5594
	Krosan Beast	|3|G
	Creature - Squirrel Beast 1/1
	Threshold - ~ gets +7/+7 as long as seven or more cards are in your graveyard. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 7, 7, 0, 0);
	return 0;
}

int card_laquatus_creativity(int player, int card, event_t event){
	/* CARD_ID_LAQUATUSS_CREATIVITY	5595
	Laquatus's Creativity	|4|U
	Sorcery
	Target player draws cards equal to the number of cards in his or her hand, then discards that many cards. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = ANYBODY;

	card_instance_t *instance = get_card_instance( player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
		if( spell_fizzled != 1 ){
			ai_modifier_for_targeted_card_drawing(player, card, 0, hand_count[instance->targets[0].player]);
		}
		return 0;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int amount = hand_count[instance->targets[0].player];
			draw_cards(instance->targets[0].player, amount);
			new_multidiscard(instance->targets[0].player, amount, 0, player);
		}
		kill_card( player, card, KILL_DESTROY );
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_last_rites(int player, int card, event_t event){

	/* Last Rites	|2|B
	 * Sorcery
	 * Discard any number of cards. Target player reveals his or her hand, then you choose a nonland card from it for each card discarded this way. That player
	 *   discards those cards. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int amount = discard_multiple_cards_at_once(player, card, 2);
			while( hand_count[instance->targets[0].player] > 0 && amount > 0 ){
					test_definition_t this_test;
					new_default_test_definition(&this_test, TYPE_LAND, "Select a nonland card.");
					this_test.type_flag = 1;

					ec_definition_t this_definition;
					default_ec_definition(instance->targets[0].player, player, &this_definition);
					this_definition.effect = EC_DISCARD;

					new_effect_coercion(&this_definition, &this_test);
					amount--;
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_limestone_golem(int player, int card, event_t event){
	/* CARD_ID_LIMESTONE_GOLEM	5601
	Limestone Golem	{6}
	Artifact Creature — Golem
	{2}, Sacrifice this creature: Target player draws a card. */

	if( ! IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = player;
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		draw_cards(get_card_instance(player, card)->targets[0].player, 1);
	}
	return generic_activated_ability(player, card, event, GAA_CAN_TARGET | GAA_SACRIFICE_ME, MANACOST_X(2), 0, &td, "TARGET_PLAYER");
}

int card_liutenant_kirtar(int player, int card, event_t event){
		/* CARD_ID_LIEUTENANT_KIRTAR	5599
		Lieutenant Kirtar	|1|W|W
		Legendary Creature - Bird Soldier 2/2
		Flying
		|1|W, Sacrifice ~: Exile target attacking creature. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_ATTACKING;

	card_instance_t *instance = get_card_instance(player, card);

	check_legend_rule(player, card, event);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
		}
	}

	return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET | GAA_LITERAL_PROMPT, MANACOST_XW(1, 1), 0,
									&td, "Select target attacking creature.");
}

int card_life_burst(int player, int card, event_t event){
	/* Life Burst	|1|W
	 * Instant
	 * Target player gains 4 life, then gains 4 life for each card named ~ in each graveyard. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			gain_life(instance->targets[0].player, 4);
			int amount = 4 * count_graveyard_by_id(2, get_id(player, card));
			gain_life(instance->targets[0].player, amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);

}

int card_lithatog(int player, int card, event_t event){
	/* Lithatog	|1|R|G
	 * Creature - Atog 1/2
	 * Sacrifice an artifact: ~ gets +1/+1 until end of turn.
	 * Sacrifice a land: ~ gets +1/+1 until end of turn. */
	return generic_husk(player, card, event, TYPE_LAND | TYPE_ARTIFACT, 1, 1, 0, 0);
}

int card_luminous_guardian(int player, int card, event_t event)
{
	/* CARD_ID_LUMINOUS_GUARDIAN	5604
	Luminous Guardian	|3|W
	Creature - Human Nomad 1/4
	|W: ~ gets +0/+1 until end of turn.
	|2: ~ can block an additional creature this turn. */

  if (event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE || event == EVENT_RESOLVE_ACTIVATION)
	{
	  int choice = DIALOG(player, card, event,
						  DLG_AUTOCHOOSE_IF_1,
						  "+0/+1", has_mana_for_activated_ability(player, card, MANACOST_W(1)), 1,
						  "Block an additional creature", has_mana_for_activated_ability(player, card, MANACOST_X(2)), 0);	// Never activate for the AI, since it doesn't ever multiblock unless forced to by Blaze of Glory :(

	  if (event == EVENT_CAN_ACTIVATE)
		return choice && can_use_activated_abilities(player, card);

	  if (event == EVENT_ACTIVATE)
		{
		  if (choice == 1)
			charge_mana_for_activated_ability(player, card, MANACOST_W(1));
		  else if (choice == 2)
			charge_mana_for_activated_ability(player, card, MANACOST_X(2));
		}

	  if (event == EVENT_RESOLVE_ACTIVATION)
		{
		  card_instance_t* instance = get_card_instance(player, card);
		  if (choice == 1)
			alternate_legacy_text(1, instance->parent_controller, pump_ability_until_eot(player, card, instance->parent_controller, instance->parent_card, 0, 1, 0, 0));
		  else if (choice == 2)
			alternate_legacy_text(2, instance->parent_controller, can_block_additional_until_eot(player, card, instance->parent_controller, instance->parent_card, 1));
		}
	}

  return 0;
}

int card_mad_dog(int player, int card, event_t event){
	/* CARD_ID_MAD_DOG	5605
	Mad Dog	{1}{R}
	Creature — Dog
	At the beginning of your end step, if this creature didn't attack or come under your control this turn, sacrifice it. */

 card_instance_t *instance = get_card_instance(player, card);
 if( current_turn == player && instance->ext->turn_etb != (int16_t)turn_count
   && !(instance->state & (STATE_ATTACKED | STATE_ATTACKING)) && eot_trigger(player, card, event) ){
  kill_card(player, card, KILL_SACRIFICE);
 }
 return 0;
}

int card_magma_vein(int player, int card, event_t event){
	/* CARD_ID_MAGMA_VEIN	5606
	Magma Vein	|2|R
	Enchantment
	|R, Sacrifice a land: ~ deals 1 damage to each creature without flying. */

	if( ! IS_GAA_EVENT(event) ){
		return global_enchantment(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;

	if( event == EVENT_CAN_ACTIVATE ){
		if( can_sacrifice_type_as_cost(player, 1, TYPE_LAND) ){
			return generic_activated_ability(player, card, event, 0, MANACOST_R(1), 0, NULL, NULL);
		}
	}

	if(event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST_R(1), 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_LAND, "Select a land to sacrifice.");
			if( !new_sacrifice(player, card, player, SAC_AS_COST, &test) ){
				cancel = 1;
				return 0;
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);

		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		this_test.keyword = KEYWORD_FLYING;
		this_test.keyword_flag = 1;
		new_damage_all(instance->parent_controller, instance->parent_card, ANYBODY, 1, 0, &this_test);
	}

	return 0;
}

int card_magnivore(int player, int card, event_t event){
	/* Magnivore	|2|R|R
	 * Creature - Lhurgoyf 100/100
	 * Haste
	 * ~'s power and toughness are each equal to the number of sorcery cards in all graveyards. */

	haste(player, card, event);
	goyf(player, card, event, TYPE_SORCERY);
	return 0;
}

int card_malevolent_awakening(int player, int card, event_t event){
	/*
	  Malevolent Awakening |1|B|B
	  Enchantment
	  {1}{B}{B}, Sacrifice a creature: Return target creature card from your graveyard to your hand.
	*/
	if( event == EVENT_CAN_ACTIVATE ){
		int result = generic_activated_ability(player, card, event, GAA_SACRIFICE_CREATURE, MANACOST_XB(1, 2), 0, NULL, NULL);
		if( result && count_graveyard_by_type(player, TYPE_CREATURE) && ! graveyard_has_shroud(2) ){
			return 1;
		}
	}

	if(event == EVENT_ACTIVATE ){
		charge_mana_for_activated_ability(player, card, MANACOST_XB(1, 2));
		if( spell_fizzled != 1 ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to sacrifice.");
			int sac = new_sacrifice(player, card, player, SAC_JUST_MARK|SAC_AS_COST|SAC_RETURN_CHOICE, &test);
			if (!sac){
				spell_fizzled = 1;
				return 0;
			}
			new_default_test_definition(&test, TYPE_CREATURE, "Select a creature card.");
			if( select_target_from_grave_source(player, card, player, 0, AI_MAX_VALUE, &test, 0) != -1 ){
				kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
			}
			else{
				state_untargettable(BYTE2(sac), BYTE3(sac), 0);
				spell_fizzled = 1;
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		int selected = validate_target_from_grave_source(player, card, player, 0);
		if( selected != -1 ){
			from_grave_to_hand(player, selected, TUTOR_HAND);
		}
	}

	return global_enchantment(player, card, event);
}

int card_master_apothecary(int player, int card, event_t event){
	/* Master Apothecary	|W|W|W	0x2008d92
	 * Creature - Human Cleric 2/2
	 * Tap an untapped Cleric you control: Prevent the next 2 damage that would be dealt to any target this turn. */
	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.extra = damage_card;

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);
	td1.allowed_controller = player;
	td1.preferred_controller = player;
	td1.illegal_abilities = 0;
	td1.illegal_state = TARGET_STATE_TAPPED;
	td1.required_subtype = SUBTYPE_CLERIC;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE && can_target(&td1) ){
		return generic_activated_ability(player, card, event, GAA_DAMAGE_PREVENTION | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL);
	}
	if( event == EVENT_ACTIVATE ){
		if( new_pick_target(&td1, "Select an untapped Cleric you control.", 0, 1 | GS_LITERAL_PROMPT) ){
			int ctt = instance->targets[0].card;
			generic_activated_ability(player, card, event, GAA_DAMAGE_PREVENTION | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_DAMAGE");
			if( spell_fizzled != 1 ){
				tap_card(player, ctt);
			}
		}
	}
	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			prevent_damage(instance->targets[0].player, instance->targets[0].card, 2);
		}
	}

	return 0;
}

int card_metamorphic_wurm(int player, int card, event_t event){
	/* CARD_ID_METAMORPHIC_WURM	5610
	Metamorphic Wurm	{3}{G}{G}
	Creature — Elephant Wurm
	Threshold — This creature gets +4/+4 as long as there are seven or more cards in your graveyard. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 4, 4, 0, 0);
	return 0;
}

int card_millikin(int player, int card, event_t event){
	/* CARD_ID_MILLIKIN	5611
	Millikin	|2
	Artifact Creature - Construct 0/1
	|T, Put the top card of your library into your graveyard: Add |C. */

	if( event == EVENT_CAN_ACTIVATE || (event == EVENT_COUNT_MANA && affect_me(player, card)) ){
		if( deck_ptr[player][0] == -1 || !CAN_TAP_FOR_MANA(player, card) ){
			return 0;
		}
	}

	if( event == EVENT_ACTIVATE ){
		mana_producer(player, card, event);
		if( spell_fizzled != 1 ){
			mill(player, 1);
		}
		return 0;
	}

	return mana_producer(player, card, event);
}

int card_mind_burst(int player, int card, event_t event){
	/* Mind Burst	|1|B
	 * Sorcery
	 * Target player discards X cards, where X is one plus the number of cards named ~ in all graveyards. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int amount = 1 + count_graveyard_by_id(2, get_id(player, card));
			new_multidiscard(instance->targets[0].player, amount, 0, player);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_mindslicer(int player, int card, event_t event){
	/* CARD_ID_MINDSLICER	5613
	Mindslicer	|2|B|B
	Creature - Horror 4/3
	When ~ dies, each player discards their hand. */

	if( this_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		APNAP(p, {new_discard_all(p, player);};);
	}

	return 0;
}

int card_minotaur_explorer(int player, int card, event_t event){
	/* CARD_ID_MINOTAUR_EXPLORER	5615
	Minotaur Explorer	|1|R
	Creature - Minotaur Scout 3/3
	When ~ enters the battlefield, sacrifice it unless you discard a card at random. */

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		int choice = 1;
		if( hand_count[player] > 0 ){
			choice = do_dialog(player, player, card, -1, -1, " Discard\n Sacrifice", 0);
		}
		if (choice == 0){
			discard(player, DISC_RANDOM, player);
		}
		else{
			kill_card(player, card, KILL_SACRIFICE);
		}
	}

	return 0;
}

int card_mirari2(int player, int card, event_t event){
	/*
	Mirari |5
	Legendary Artifact
	Whenever you cast an instant or sorcery spell, you may pay {3}. If you do, copy that spell. You may choose new targets for the copy.
	*/
	check_legend_rule(player, card, event);

	sp_ability_trigger(player, event, RESOLVE_TRIGGER_AI(player), TYPE_SPELL, NULL, player, card);

	if( event == EVENT_SP_ABILITY ){
		if( has_mana(player, COLOR_ANY, 3) && charge_mana_while_resolving(player, card, EVENT_RESOLVE_TRIGGER, player, COLOR_ANY, 3) ){
			copy_spell_from_stack(player, trigger_cause_controller, trigger_cause);
		}
	}

	return 0;
}

int card_molten_influence(int player, int card, event_t event){
	/* CARD_ID_MOLTEN_INFLUENCE	5617
	Molten Influence	|1|R
	Instant
	Counter target instant or sorcery spell unless its controller has ~ deal 4 damage to them. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	counterspell_target_definition(player, card, &td, TYPE_SPELL);

	if (event == EVENT_RESOLVE_SPELL){
		if (counterspell_validate(player, card, &td, 0)){
			card_instance_t* instance = get_card_instance(player, card);
			int ai_choice = 0;
			if (life[instance->targets[0].player]-4 < 6){
				ai_choice = 1;
			}
			int choice = do_dialog(instance->targets[0].player, player, card, -1, -1, " Take 4 damage\n Let Molten Influence counter the spell", ai_choice);
			if (choice == 0){
				damage_player(instance->targets[0].player, 4, player, card);
			}
			else{
				kill_card(instance->targets[0].player, instance->targets[0].card, KILL_BURY);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_COUNTERSPELL, &td, NULL, 1, NULL);
}

int card_moments_peace(int player, int card, event_t event){
	/* Moment's Peace	|1|G
	 * Instant
	 * Prevent all combat damage that would be dealt this turn.
	 * Flashback |2|G */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XG(2, 1));
	}

	return card_fog(player, card, event);
}

int card_mortivore(int player, int card, event_t event){
	/* Mortivore	|2|B|B
	 * Creature - Lhurgoyf 100/100
	 * ~'s power and toughness are each equal to the number of creature cards in all graveyards.
	 * |B: Regenerate ~. */

	goyf(player, card, event, TYPE_CREATURE);

	return regeneration(player, card, event, MANACOST_B(1));
}

int card_mossfire_egg(int player, int card, event_t event){
	/* CARD_ID_MOSSFIRE_EGG	5622
	Mossfire Egg	|1
	Artifact
	|2, |T, Sacrifice ~: Add |R|G. Draw a card. */

	return od_egg(player, card, event, COLOR_GREEN, COLOR_RED);
}

int card_mossfire_valley(int player, int card, event_t event){
	/* CARD_ID_MOSSFIRE_VALLEY	5623
	Mossfire Valley	""
	Land
	|1, |T: Add |R|G. */

	return od_land(player, card, event, COLOR_GREEN, COLOR_RED);
}

int card_mudhole(int player, int card, event_t event){
	/* CARD_ID_MUDHOLE	5624
	Mudhole	{2}{R}
	Instant
	Target player exiles all land cards from their graveyard. */

	if( ! IS_GS_EVENT(player, card, event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = 1-player;
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int p = instance->targets[0].player;
			for( int i = count_graveyard(p)-1; i >= 0; --i ){
				if( is_what(-1, get_grave(p)[i], TYPE_LAND) ){ rfg_card_from_grave(p, i); }
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_muscle_burst(int player, int card, event_t event){
	/* Muscle Burst	|1|G
	 * Instant
	 * Target creature gets +X/+X until end of turn, where X is 3 plus the number of cards named ~ in all graveyards. */

	if( event == EVENT_CHECK_PUMP ){
		int amount = 3 + count_graveyard_by_id(ANYBODY, get_id(player, card)) + count_graveyard_by_id(ANYBODY, CARD_ID_DILIGENT_FARMHAND);
		return vanilla_instant_pump(player, card, event, ANYBODY, player, amount, amount, 0, 0);
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int amount = 3 + count_graveyard_by_id(ANYBODY, get_id(player, card)) +
						count_graveyard_by_id(ANYBODY, CARD_ID_DILIGENT_FARMHAND);
			pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, amount, amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_mystic_crusader(int player, int card, event_t event){
	/* CARD_ID_MYSTIC_CRUSADER	5626
	Mystic Crusader	|1|W|W
	Creature - Human Nomad Mystic 2/1
	Protection from |Sblack and from |Sred
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +1/+1 and has flying. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 1, 1, KEYWORD_FLYING, 0);
	return 0;
}

int card_mystic_enforcer(int player, int card, event_t event){
	/* CARD_ID_MYSTIC_ENFORCER	5627
	Mystic Enforcer	|2|G|W
	Creature - Human Nomad Mystic 3/3
	Protection from |Sblack
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +3/+3 and has flying. */

	if( ! is_unlocked(player, card, event, 1) ){ return 0; }
	threshold_mod_for_pt_and_abilitie(player, card, event, 3, 3, KEYWORD_FLYING, 0);
	return 0;
}

int card_mystic_penitent(int player, int card, event_t event){
	/* CARD_ID_MYSTIC_PENITENT	5628
	Mystic Penitent	|W
	Creature - Human Nomad Mystic 1/1
	Vigilance
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +1/+1 and has flying. */

	vigilance(player, card, event);
	threshold_mod_for_pt_and_abilitie(player, card, event, 1, 1, KEYWORD_FLYING, 0);
	return 0;
}

int card_mystic_visionary(int player, int card, event_t event){
	/* CARD_ID_MYSTIC_VISIONARY	5629
	Mystic Visionary	|1|W
	Creature - Human Nomad Mystic 2/1
	Threshold - ~ has flying as long as seven or more cards are in your graveyard. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 0, 0, KEYWORD_FLYING, 0);
	return 0;
}

// mystic visionary, mystic zealot --> mystic crusader

int card_nantuko_disciple(int player, int card, event_t event){
	/* CARD_ID_NANTUKO_DISCIPLE	1094
	Nantuko Disciple	|3|G
	Creature - Insect Druid 2/2
	|G, |T: Target creature gets +2/+2 until end of turn. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			pump_until_eot(player, instance->parent_card, instance->targets[0].player, instance->targets[0].card, 2, 2);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_G(1), 0, &td, "TARGET_CREATURE");
}

int card_nantuko_elder(int player, int card, event_t event){
	/* CARD_ID_NANTUKO_ELDER	5631
	Nantuko Elder	|2|G
	Creature - Insect Druid 1/2
	|T: Add |C|G. */

	return mana_producing_creature_multi(player, card, event, 12, MANACOST_XG(1, 1));
}

int card_nantuko_mentor(int player, int card, event_t event){
	/* CARD_ID_NANTUKO_MENTOR	5632
	Nantuko Mentor	|2|G
	Creature - Insect Druid 1/1
	|2|G, |T: Target creature gets +X/+X until end of turn, where X is that creature's power. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			int amount = get_power(instance->targets[0].player, instance->targets[0].card);
			pump_until_eot(player, instance->parent_card, instance->targets[0].player, instance->targets[0].card, amount, amount);
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_XG(2, 1), 0, &td, "TARGET_CREATURE");
}

int card_nantuko_shrine(int player, int card, event_t event){
	/* Nantuko Shrine	|1|G|G
	 * Enchantment
	 * Whenever a player casts a spell, that player puts X 1/1 |Sgreen Squirrel creature tokens onto the battlefield,
	   where X is the number of cards in all graveyards with the same name as that spell. */

	od_shrine(player, card, event);
	if( event == EVENT_SP_ABILITY ){ 
		int csvid = get_card_name(trigger_cause_controller, trigger_cause);
		int result = count_graveyard_by_id(ANYBODY, csvid);

		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SQUIRREL, &token);
		token.t_player = trigger_cause_controller;
		token.qty = result;
		generate_token(&token);
	}

	return global_enchantment(player, card, event);
}

int card_need_for_speed(int player, int card, event_t event){
	/* CARD_ID_NEED_FOR_SPEED	5634
	Need for Speed	|R
	Enchantment
	Sacrifice a land: Target creature gains haste until end of turn. */

	if( ! IS_GAA_EVENT(event) ){
		return global_enchantment(player, card, event);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		if( can_sacrifice_type_as_cost(player, 1, TYPE_LAND) ){
			return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST0, 0, &td, NULL);
		}
	}

	if(event == EVENT_ACTIVATE ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_LAND, "Select a land to sacrifice.");
		int sac = new_sacrifice(player, card, player, SAC_JUST_MARK|SAC_AS_COST|SAC_RETURN_CHOICE, &test);
		if (!sac){
			cancel = 1;
			return 0;
		}
		generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
		if( spell_fizzled != 1 ){
			kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
			if( check_state(instance->targets[0].player, instance->targets[0].card, STATE_SUMMONSICK_BOTH) ){
				ai_modifier += 24;
				if( current_turn == player && current_phase < PHASE_DECLARE_ATTACKERS ){
					ai_modifier += 24;
				}
			}
			else{
				ai_modifier -= 48;
			}
		}
		else{
			state_untargettable(BYTE2(sac), BYTE3(sac), 0);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td)  ){
			pump_ability_until_eot(instance->parent_controller, instance->parent_card,
									instance->targets[0].player, instance->targets[0].card, 0, 0, 0, SP_KEYWORD_HASTE);
		}
	}

	return 0;
}

int card_nefarious_lich(int player, int card, event_t event ){
	/*
	Nefarious Lich |B|B|B|B
	Enchantment
	If damage would be dealt to you, exile that many cards from your graveyard instead. If you can't, you lose the game.
	If you would gain life, draw that many cards instead.
	When ~ leaves the battlefield, you lose the game.
	*/
	if( xtrigger_condition() == XTRIGGER_REPLACE_GAIN_LIFE && affect_me(player, card) &&
			reason_for_trigger_controller == player && trigger_cause_controller == player && life_gained >= 0 && !is_humiliated(player, card, AL_TRIG) ){
		if (event == EVENT_TRIGGER)
			event_result |= RESOLVE_TRIGGER_MANDATORY;
		if (event == EVENT_RESOLVE_TRIGGER){
			draw_cards(player, life_gained);
			life_gained = 0;
		}
	}

	if( event == EVENT_PREVENT_DAMAGE && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		card_instance_t *damage= get_card_instance( affected_card_controller, affected_card);
		if( damage->internal_card_id == damage_card ){
			if( damage->damage_target_card == -1 && damage->damage_target_player == player && ! damage_is_to_planeswalker(damage) ){
				test_definition_t test;
				default_test_definition(&test, TYPE_ANY);
				while( damage->info_slot && get_grave(player)[0] != -1 ){
						scnprintf(test.message, 100, "Select a card to exile (%d damage to prevent).", damage->info_slot);
						new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_RFG, 1, AI_MIN_VALUE, &test);
						damage->info_slot--;
				}
				if( damage->info_slot ){
					lose_the_game(player);
				}
			}
		}
	}

	leaves_play(player, card, event, 1, 1);

	if( event == EVENT_LEAVES_PLAY_ABILITY ){
		lose_the_game(player);
	}

	return global_enchantment(player, card, event);
}

int card_new_frontiers(int player, int card, event_t event){
	/* New Frontiers	|X|G
	 * Sorcery
	 * Each player may search his or her library for up to X basic land cards and put them onto the battlefield tapped.
	 * Then each player who searched his or her library this way shuffles it. */

	if( event == EVENT_RESOLVE_SPELL ){
		int amount = get_card_instance(player, card)->info_slot;
		if( amount > 0 ){
			char options[100];
			scnprintf(options, 100, "Tutor up to %d basic lands\n Decline", amount);
			APNAP(p,{
						if (do_dialog(p, player, card, -1, -1, options, 0) == 0){
							tutor_basic_lands(p, TUTOR_PLAY_TAPPED, amount);
						}
					}
			);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
}

int card_nimble_mongoose(int player, int card, event_t event){
	/* CARD_ID_NIMBLE_MONGOOSE	5637
	Nimble Mongoose	|G
	Creature - Mongoose 1/1
	Shroud (This creature can't be the target of spells or abilities.)
	Threshold - ~ gets +2/+2 as long as seven or more cards are in your graveyard. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 2, 2, 0, 0);
	return 0;
}

int card_nomad_decoy(int player, int card, event_t event){
	/* CARD_ID_NOMAD_DECOY	5638
	Nomad Decoy	|2|W
	Creature - Human Nomad 1/2
	|W, |T: Tap target creature.
	Threshold - |W|W, |T: Tap two target creatures. Activate this ability only if seven or more cards are in your graveyard. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_W(1), 0, &td, NULL);
	}

	if(event == EVENT_ACTIVATE ){
		int ab2 = has_threshold(player) && target_available(player, card, &td) >= 2 &&
					has_mana_for_activated_ability(player, card, MANACOST_W(2)) ? 1 : 0;
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Tap 1 creature", 1, 1,
							"Tap 2 creatures", ab2, 1);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_W(choice), 0, &td, "TARGET_CREATURE");
		if( spell_fizzled != 1 ){
			if( choice == 2 ){
				state_untargettable(instance->targets[0].player, instance->targets[0].card, 1);
				if( ! new_pick_target(&td, "TARGET_CREATURE", 1, 1) ){
					remove_state(player, card, STATE_TAPPED);
				}
				state_untargettable(instance->targets[0].player, instance->targets[0].card, 0);
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		int i;
		for(i=0; i<instance->number_of_targets; i++){
			if( validate_target(player, card, &td, i) ){
				tap_card(instance->targets[i].player, instance->targets[i].card);
			}
		}
	}

	return 0;
}

int card_nomad_stadium(int player, int card, event_t event){
	/* Nomad Stadium	""
	 * Land
	 * |T: Add |W to your mana pool. ~ deals 1 damage to you.
	 * Threshold - |W, |T, Sacrifice ~: You gain 4 life. Activate this ability only if seven or more cards are in your graveyard. */

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_MANA = 1,
		CHOICE_SAC_DAMAGE
	};

	if( event == EVENT_ACTIVATE ){
		int choice = CHOICE_MANA;
		if( ! paying_mana() && has_threshold(player) &&
			generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME, MANACOST_W(2), 0, NULL, NULL) )
		{
			choice = CHOICE_SAC_DAMAGE;
		}
		instance->info_slot = choice;
		if( choice == CHOICE_SAC_DAMAGE && ! IS_AI(player) ){
			choice = DIALOG(player, card, event, DLG_RANDOM,
							"Get mana", 1, 1,
							"Sac & gain life", 1, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		if( choice == CHOICE_MANA ){
			mana_producer(player, card, event);
			if( !(mana_colors_added[player] & color_to_color_test(tapped_for_mana_color) ) )//colors that can be added without damage; Contamination et al. would be unchanged
				damage_player(player, 1, player, card);
		}
		if( choice == CHOICE_SAC_DAMAGE ){
			add_state(player, card, STATE_TAPPED);
			generic_activated_ability(player, card, event, GAA_SACRIFICE_ME, MANACOST_W(1), 0, NULL, NULL);
			if( spell_fizzled == 1 ){
				remove_state(player, card, STATE_TAPPED);
			}
			tapped_for_mana_color = -1;
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_SAC_DAMAGE ){
			gain_life(player, 4);
		}
	}

	return 0;
}

int card_nut_collector(int player, int card, event_t event){
	/* Nut Collector	|5|G
	 * Creature - Human Druid 1/1
	 * At the beginning of your upkeep, you may put a 1/1 |Sgreen Squirrel creature token onto the battlefield.
	 * Threshold - Squirrel creatures get +2/+2 as long as seven or more cards are in your graveyard. */

	upkeep_trigger_ability_mode(player, card, event, player, RESOLVE_TRIGGER_AI(player));

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		generate_token_by_id(player, card, CARD_ID_SQUIRREL);
	}

	if( (event == EVENT_POWER || event == EVENT_TOUGHNESS) && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) &&
		has_threshold(player) )
	{
		boost_creature_type(player, card, event, SUBTYPE_SQUIRREL, 2, 2, 0, BCT_INCLUDE_SELF);
	}

	return 0;
}

int card_otarian_juggernaut(int player, int card, event_t event){
	/* CARD_ID_OTARIAN_JUGGERNAUT	5642
	Otarian Juggernaut	{4}
	Artifact Creature — Juggernaut
	This creature can't be blocked by Walls.
	Threshold — As long as there are seven or more cards in your graveyard, this creature gets +3/+0 and attacks each combat if able. */

	if( in_play(player, card) && !is_humiliated(player, card, AL_STATIC) ){
		if( has_threshold(player) ){
			modify_pt_and_abilities(player, card, event, 3, 0, 0);
			attack_if_able(player, card, event);
		}
		if( event == EVENT_BLOCK_LEGALITY && player == attacking_card_controller && card == attacking_card
			&& has_subtype(affected_card_controller, affected_card, SUBTYPE_WALL) ){
			event_result = 1;
		}
	}
	return 0;
}

int card_overeager_apprentice(int player, int card, event_t event){
	/* CARD_ID_OVEREAGER_APPRENTICE	5643
	Overeager Apprentice	|2|B
	Creature - Human Minion 1/2
	Discard a card, Sacrifice ~: Add |B|B|B. */

	if( event == EVENT_CAN_ACTIVATE ){
		if( can_produce_mana(player, card) && hand_count[player] > 0 ){
			return can_sacrifice_this_as_cost(player, card);
		}
	}

	if(event == EVENT_ACTIVATE ){
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_ANY, "Select a card to discard");
		int selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &this_test);
		if( selected != -1 ){
			discard_card(player, selected);
			produce_mana(player, COLOR_BLACK, 3);
			tapped_for_mana_color = -2;
			kill_card(player, card, KILL_SACRIFICE);
		}
		else{
			spell_fizzled = 1;
		}
	}

	if( event == EVENT_COUNT_MANA && affect_me(player, card) ){
		if( can_produce_mana(player, card) && hand_count[player] > 0 && can_sacrifice_this_as_cost(player, card) ){
			declare_mana_available(player, COLOR_BLACK, 3);
		}
	}

	return 0;
}

int card_pardic_miner(int player, int card, event_t event){
	/* CARD_ID_PARDIC_MINER	5646
	Pardic Miner	{1}{R}
	Creature — Dwarf
	Sacrifice this creature: Target player can't play lands this turn. */

 target_definition_t td;
 default_target_definition(player, card, &td, 0);
 td.zone = TARGET_ZONE_PLAYERS;
 if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
  card_instance_t *instance = get_card_instance(player, card);
  int legacy = create_legacy_effect(player, instance->parent_card, miner_no_lands);
  get_card_instance(player, legacy)->targets[1].player = instance->targets[0].player;
 }
 return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PLAYER");
}

int card_pardic_swordsmith(int player, int card, event_t event){
	/* CARD_ID_PARDIC_SWORDSMITH	5647
	Pardic Swordsmith	{2}{R}
	Creature — Dwarf
	{R}, Discard a card at random: This creature gets +2/+0 until end of turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 2, 0, 0, 0);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD_RANDOM, MANACOST_R(1), 0, NULL, NULL);
}

int card_patriarch_s_desire(int player, int card, event_t event){
	/* CARD_ID_PATRIARCHS_DESIRE	5648
	Patriarch's Desire	{3}{B}
	Enchantment — Aura
	Enchant creature
	Enchanted creature gets +2/-2.
	Threshold — Enchanted creature gets an additional +2/-2 as long as there are seven or more cards in your graveyard. */

	int amount = has_threshold(player) ? 4 : 2;
	return generic_aura(player, card, event, 1-player, amount, -amount, 0, 0, 0, 0, 0);
}

int card_patrol_hound(int player, int card, event_t event){
	/* CARD_ID_PATROL_HOUND	5649
	Patrol Hound	|1|W
	Creature - Hound 2/2
	Discard a card: ~ gains first strike until end of turn. */

	if( event == EVENT_CHECK_ABILITIES && affect_me(player, card) && generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_DISCARD, MANACOST0, 0, NULL, NULL) )
		check_abilities_keywords |= KEYWORD_FIRST_STRIKE;

	if( event == EVENT_RESOLVE_ACTIVATION ){
		return generic_shade(player, card, event, 0, MANACOST0, 0, 0, KEYWORD_FIRST_STRIKE, 0);
	}

	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST0, 0, NULL, NULL);
}

int card_patron_wizard(int player, int card, event_t event){
	/* Patron Wizard	|U|U|U
	 * Creature - Human Wizard 2/2
	 * Tap an untapped Wizard you control: Counter target spell unless its controller pays |1. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_CREATURE);
	td2.allowed_controller = player;
	td2.preferred_controller = player;
	td2.illegal_abilities = 0;
	td2.illegal_state = TARGET_STATE_TAPPED;
	td2.required_subtype = SUBTYPE_WIZARD;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE && can_target(&td2) ){
		return generic_activated_ability(player, card, event, GAA_SPELL_ON_STACK, MANACOST0, 0, NULL, NULL);
	}

	if( event == EVENT_ACTIVATE ){
		if( new_pick_target(&td2, "Select an untapped Wizard you control.", 0, 1 | GS_LITERAL_PROMPT) ){
			int wtt = instance->targets[0].card;
			generic_activated_ability(player, card, event, GAA_SPELL_ON_STACK, MANACOST0, 0, NULL, NULL);
			if( spell_fizzled != 1 ){
				tap_card(player, wtt);
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		counterspell_resolve_unless_pay_x(player, card, NULL, 0, 1);
	}

	return 0;
}

int card_peek(int player, int card, event_t event){
	/* Peek	|U
	 * Instant
	 * Look at target player's hand.
	 * Draw a card. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += 96;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			reveal_target_player_hand(instance->targets[0].player);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_petrified_field(int player, int card, event_t event){
	/* CARD_ID_PETRIFIED_FIELD	5654
	Petrified Field	""
	Land
	|T: Add |C.
	|T, Sacrifice ~: Return target land card from your graveyard to your hand. */

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE){
		return mana_producer(player, card, event);
	}

	test_definition_t test;
	new_default_test_definition(&test, TYPE_LAND, "Select a land card.");

	card_instance_t *instance = get_card_instance( player, card );

	enum{
		CHOICE_MANA = 1,
		CHOICE_RETURN_LAND
	};

	if( event == EVENT_ACTIVATE ){
		int choice = CHOICE_MANA;
		if( ! paying_mana() &&
			generic_activated_ability_with_target_in_grave(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_SACRIFICE_ME, MANACOST0, 0, NULL, NULL,
															0, &test, GS_GRAVE_RECYCLER) )
		{
			choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Get mana", 1, 1,
							"Return a land from grave", 1, 5);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}

		if( choice == CHOICE_MANA ){
			return mana_producer(player, card, event);
		}

		if( choice == CHOICE_RETURN_LAND ){
			return generic_activated_ability_with_target_in_grave(player, card, event, GAA_UNTAPPED | GAA_SACRIFICE_ME, MANACOST0, 0,
																	NULL, NULL, 0, &test, GS_GRAVE_RECYCLER);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_RETURN_LAND ){
			int selected = validate_target_from_grave_source(player, card, player, 0);
			if( selected != -1 ){
				from_grave_to_hand(player, selected, TUTOR_HAND);
			}
		}
	}

	return 0;
}

int card_phantatog(int player, int card, event_t event){

	/* Phantatog	|1|W|U
	 * Creature - Atog 1/2
	 * Sacrifice an enchantment: ~ gets +1/+1 until end of turn.
	 * Discard a card: ~ gets +1/+1 until end of turn. */

	if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ENCHANTMENT, "");

		int num_can_sac = max_can_sacrifice_as_cost(player, card, &test);
		int num_can_discard = hand_count[player];
		int num_times_can_activate = MAX(0, num_can_sac) + MAX(0, num_can_discard);
		if (num_times_can_activate <= 0){
			return 0;
		}

		return generic_shade_amt_can_pump(player, card, 1, 0, MANACOST0, num_times_can_activate);
	}

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL) ){
			if( hand_count[player] > 0 || can_sacrifice_type_as_cost(player, 1, TYPE_ENCHANTMENT) ){
				return 1;
			}
		}
	}

	if(event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			int choice = 0;
			if( hand_count[player] > 0 ){
				if( can_sacrifice_type_as_cost(player, 1, TYPE_ENCHANTMENT) ){
					choice = do_dialog(player, player, card, -1, -1, " Discard\n Sac an enchantment\n Cancel", 1);
				}
			}
			if( choice == 0 ){
				discard(player, 0, player);
			}
			else if( choice == 1 ){
				controller_sacrifices_a_permanent(player, card, TYPE_ENCHANTMENT, SAC_AS_COST);
			}
			else{
				spell_fizzled = 1;
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->parent_controller, c = instance->parent_card;
		if (in_play(p, c)){
			pump_until_eot_merge_previous(p, c, p, c, 1, 1);
		}
	}

	return 0;
}

int card_pianna_nomad_captain(int player, int card, event_t event)
{
	/* CARD_ID_PIANNA_NOMAD_CAPTAIN	5657
	Pianna, Nomad Captain	|1|W|W
	Legendary Creature - Human Nomad 2/2
	Whenever ~ attacks, attacking creatures get +1/+1 until end of turn. */

  check_legend_rule(player, card, event);

  // Whenever ~ attacks, attacking creatures get +1/+1 until end of turn.
	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_CREATURE, "");
	  test.state = STATE_ATTACKING;
	  pump_creatures_until_eot(player, card, current_turn, 0, 1, 1, 0, 0, &test);
	}

  return 0;
}

int card_piper_s_melody(int player, int card, event_t event){
	/* CARD_ID_PIPERS_MELODY	5660
	Piper's Melody	{G}
	Sorcery
	Shuffle any number of target creature cards from your graveyard into your library. */

	if( !IS_GS_EVENT(player, card, event) ){ return 0; }
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_CAN_CAST ){ return 1; }
	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE, "Select creature cards to shuffle into your library.");
		instance->info_slot = select_multiple_cards_from_graveyard_source(player, player, 0, AI_MAX_VALUE, &test, 19, &instance->targets[0]);
	}
	if( event == EVENT_RESOLVE_SPELL ){
		int valid = 0;
		for( int i = 0; i < instance->info_slot; ++i ){
			int selected = validate_target_from_grave_source(player, card, player, i);
			if( selected >= 0 ){ from_graveyard_to_deck(player, selected, 2); ++valid; }
		}
		if( instance->info_slot == 0 || valid ){ shuffle(player); }
		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_predict(int player, int card, event_t event){
	/* CARD_ID_PREDICT	5661
	Predict	|1|U
	Instant
	Choose a card name, then target player mills a card. If a card with the chosen name was milled this way, you draw two cards. Otherwise, you draw a card. */

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int csvid = -1;
			test_definition_t test;
			new_default_test_definition(&test, TYPE_ANY, "Choose a card name.");
			if( IS_AI(player) ){
				csvid = ai_name_a_random_csvid(player, card, 1-player, 0, &test);
			}
			else{
				csvid = new_card_from_list(player, 3, &test);
			}
			if( csvid > -1 ){
			    card_instance_t* instance = get_card_instance(player, card);
				int *deck = deck_ptr[instance->targets[0].player];
				if( deck[0] != -1 ){
					int iid = deck[0];
					mill(instance->targets[0].player, 1);
					if( has_same_name(-1, csvid, -1, cards_data[iid].id) ){
						draw_cards(player, 2);
					}
					else{
						 draw_a_card(player);
					}
				}
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_price_of_glory(int player, int card, event_t event){
	/* CARD_ID_PRICE_OF_GLORY	5662
	Price of Glory	|2|R
	Enchantment
	Whenever a player taps a land for mana, if it's not that player's turn, destroy that land. */

 if( in_play(player, card) && event == EVENT_TAP_CARD && tapped_for_mana_color >= 0 && current_turn != affected_card_controller
		&& is_what(affected_card_controller, affected_card, TYPE_LAND) && ! is_humiliated(player, card, AL_TRIG)
	  ){
		kill_card(affected_card_controller, affected_card, KILL_DESTROY);
	}

	return global_enchantment(player, card, event);
}

int card_primal_frenzy(int player, int card, event_t event){
	/*
	  Primal Frenzy |G
	  Enchantment - Aura
	  Enchant creature
	  Enchanted creature has trample.
	*/
	return generic_aura(player, card, event, player, 0, 0, KEYWORD_TRAMPLE, 0, 0, 0, 0);
}

int card_psychatog(int player, int card, event_t event){

	/* Psychatog	|1|U|B
	 * Creature - Atog 1/2
	 * Discard a card: ~ gets +1/+1 until end of turn.
	 * Exile two cards from your graveyard: ~ gets +1/+1 until end of turn. */

	if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST){
		int num_can_discard = hand_count[player];
		int num_times_can_exile = count_graveyard(player) / 2;
		int num_times_can_activate = MAX(0, num_can_discard) + MAX(0, num_times_can_exile);
		if (num_times_can_activate <= 0){
			return 0;
		}

		return generic_shade_amt_can_pump(player, card, 1, 0, MANACOST0, num_times_can_activate);
	}

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL) ){
			if( hand_count[player] > 0 || count_graveyard(player) > 1 ){
				return 1;
			}
		}
	}

	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE, DLG_AUTOCHOOSE_IF_1,
								"Exile from graveyard", count_graveyard(player) > 1, 5,
								"Discard", hand_count[player] > 0, 1);

			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}

			if( choice == 1 ){
				card_instance_t *instance = get_card_instance(player, card);
				if( select_multiple_cards_from_graveyard(player, player, 1, AI_MIN_VALUE, NULL, 2, &instance->targets[0]) ){
					rfg_card_from_grave(player, instance->targets[0].player);
					rfg_card_from_grave(player, instance->targets[1].player);
				}
				else{
					spell_fizzled = 1;
				}
			}

			if( choice == 2 ){
				test_definition_t test;
				new_default_test_definition(&test, TYPE_ANY, "Select a card to discard.");
				int selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &test);
				if( selected > -1 ){
					discard_card(player, selected);
					ai_modifier += (player == AI) ? -48 : 48;
				}
				else{
					spell_fizzled = 1;
				}
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->parent_controller, c = instance->parent_card;
		if (in_play(p, c)){
			pump_until_eot_merge_previous(p, c, p, c, 1, 1);
		}
	}

	return 0;
}

int card_pulsating_illusion(int player, int card, event_t event){
	/* CARD_ID_PULSATING_ILLUSION	5665
	Pulsating Illusion	{4}{U}
	Creature — Illusion
	Flying
	Discard a card: This creature gets +4/+4 until end of turn. Activate only once each turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 4, 4);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD | GAA_ONCE_PER_TURN, MANACOST0, 0, NULL, NULL);
}

int card_puppeteer(int player, int card, event_t event)
{
	/* CARD_ID_PUPPETEER	1120   0x4110d0
	Puppeteer	|2|U
	Creature - Human Wizard 1/2
	|U, |T: You may tap or untap target creature. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = ANYBODY;

	if (event == EVENT_RESOLVE_ACTIVATION && valid_target(&td))
		twiddle(player, card, 0);

	int rval = generic_activated_ability(player, card, event, GAA_UNTAPPED|GAA_CAN_TARGET, MANACOST_U(1), 0, &td, "TARGET_CREATURE");

	if (event == EVENT_ACTIVATE && player == AI && cancel != 1)
		ai_modifier_twiddle(player, card, 0);

	return rval;
}

int card_ray_of_distortion(int player, int card, event_t event){
	/* CARD_ID_RAY_OF_DISTORTION	5668
	Ray of Distortion	|3|W
	Instant
	Destroy target artifact or enchantment.
	Flashback |4|W|W (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XW(4, 2));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT | TYPE_ENCHANTMENT );

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( validate_target(player, card, &td, 0) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "DISENCHANT", 1, NULL);
}

int card_reckless_charge(int player, int card, event_t event){
	/* Reckless Charge	|R
	 * Sorcery
	 * Target creature gets +3/+0 and gains haste until end of turn.
	 * Flashback |2|R */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XR(2, 1));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
		if( spell_fizzled != 1 ){
			if( check_state(instance->targets[0].player, instance->targets[0].card, STATE_SUMMONSICK_BOTH) ){
				ai_modifier += 24;
			}
			if( current_turn == player && current_phase < PHASE_DECLARE_ATTACKERS ){
				ai_modifier += 24;
			}
		}
		return 0;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 3, 0, 0, SP_KEYWORD_HASTE);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_recoup(int player, int card, event_t event ){
	/* CARD_ID_RECOUP	5670
	Recoup	|1|R
	Sorcery
	Target sorcery card in your graveyard gains flashback until end of turn. The flashback cost is equal to its mana cost. (Mana cost includes color.)
	Flashback |3|R (You may cast this card from your graveyard for its flashback cost. Then exile it.) */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XR(3, 1));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	test_definition_t test;
	new_default_test_definition(&test, TYPE_SORCERY, "Select target sorcery card.");

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += (count_subtype(player, TYPE_LAND, -1)*8);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int selected = validate_target_from_grave_source(player, card, player, 0);
		if( selected >= 0 ){
			create_spell_has_flashback_legacy(player, card, selected, 0);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, GS_GRAVE_RECYCLER, NULL, NULL, 1, &test);
}

int card_refresh(int player, int card, event_t event){
	/* CARD_ID_REFRESH	5671
	Refresh	{2}{G}
	Instant
	Regenerate target creature.
	Draw a card. */

	if( ! IS_GS_EVENT(player, card, event) ){ return 0; }
	target_definition_t td;
	regeneration_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			regenerate_or_shield(player, card, instance->targets[0].player, instance->targets[0].card);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET | (regeneration_mode() ? GS_REGENERATION : 0), &td, "TARGET_CREATURE", 1, NULL);
}

int card_repentant_vampire(int player, int card, event_t event){

	/* Repentant Vampire	|3|B|B
	 * Creature - Vampire 3/3
	 * Flying
	 * Whenever a creature dealt damage by ~ this turn dies, put a +1/+1 counter on ~.
	 * Threshold - As long as seven or more cards are in your graveyard, ~ is |Swhite and has "|T: Destroy target |Sblack creature." */

	if( sengir_vampire_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		card_instance_t* instance = get_card_instance(player, card);
		int amount = instance->targets[11].card;
		instance->targets[11].card = 0;
		add_1_1_counters(player, card, player, card, amount);
	}

	if( event == EVENT_SET_COLOR && affect_me(player, card) && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		if( has_threshold(player) ){
			event_result = get_sleighted_color_test(player, card, COLOR_TEST_WHITE);
		}
	}

	if (!IS_GAA_EVENT(event) && event != EVENT_SET_COLOR){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_color = get_sleighted_color_test(player, card, COLOR_TEST_BLACK);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			card_instance_t* instance = get_card_instance(player, card);
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
	}

	if( has_threshold(player) ){
		return generic_activated_ability(player, card, event, GAA_UNTAPPED|GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
	}
	return 0;
}

int card_resilient_wanderer(int player, int card, event_t event){
	/* CARD_ID_RESILIENT_WANDERER	5674
	Resilient Wanderer	{2}{W}{W}
	Creature — Human Nomad
	First strike
	Discard a card: This creature gains protection from the color of your choice until end of turn. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		pump_ability_until_eot(player, instance->parent_card, instance->parent_controller, instance->parent_card, 0, 0, select_a_protection(player), 0);
	}
	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST0, 0, NULL, NULL);
}

int card_rites_of_initiation(int player, int card, event_t event){
	/* CARD_ID_RITES_OF_INITIATION	5675
	Rites of Initiation	|R
	Instant
	Discard any number of cards at random. Creatures you control get +1/+0 until end of turn for each card discarded this way. */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += (count_subtype(player, TYPE_CREATURE, -1)*8);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int amount = discard_multiple_cards_at_once(player, card, hand_count[player]/2);
		pump_subtype_until_eot(player, card, player, -1, amount, 0, 0, 0);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_rites_of_refusal(int player, int card, event_t event){
	/* Rites of Refusal	|1|U
	 * Instant
	 * Discard any number of cards. Counter target spell unless its controller pays |3 for each card discarded this way. */

	if(event == EVENT_RESOLVE_SPELL ){
		if( counterspell_validate(player, card, NULL, 0) ){
			int amount = discard_multiple_cards_at_once(player, card, 2);
			counterspell_resolve_unless_pay_x(player, card, NULL, 0, 3*amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_COUNTERSPELL, NULL, NULL, 1, NULL);
}

int card_rites_of_spring(int player, int card, event_t event){
	/* Rites of Spring	|1|G
	 * Sorcery
	 * Discard any number of cards. Search your library for that many basic land cards, reveal those cards, and put them into your hand.
	 *  Then shuffle your library. */

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += MIN(hand_count[player]*8, (56-(get_total_available_lands(player)*8)));
	}

	if(event == EVENT_RESOLVE_SPELL ){
		int amount = discard_multiple_cards_at_once(player, card, (4-get_total_available_lands(player)));
		if( amount == 0 ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_ANY, "Your deck.");
			new_select_a_card(player, player, TUTOR_FROM_DECK, 0, AI_FIRST_FOUND, -1, &test);
			shuffle(player);
		}
		else{
			tutor_basic_lands(player, TUTOR_HAND, amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_roar_of_the_wurm(int player, int card, event_t event){
	/* Roar of the Wurm	|6|G
	 * Sorcery
	 * Put a 6/6 |Sgreen Wurm creature token onto the battlefield.
	 * Flashback |3|G */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if(event == EVENT_RESOLVE_SPELL){
		generate_token_by_id(player, card, CARD_ID_WURM);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return do_flashback(player, card, event, MANACOST_XG(3, 1));
}

int card_rotting_giant(int player, int card, event_t event){
	/* CARD_ID_ROTTING_GIANT	5679
	Rotting Giant	|1|B
	Creature - Zombie Giant 3/3
	Whenever ~ attacks or blocks, sacrifice it unless you exile a card from your graveyard. */

	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY || (blocking(player, card, event) && ! is_humiliated(player, card, AL_TRIG)) )
	{
		if( ! check_special_flags2(player, card, SF2_CANNOT_BE_SACRIFICED) ){
			test_definition_t this_test;
			new_default_test_definition(&this_test, 0, "Select a card to exile.");
			if( get_grave(player)[0] == -1 || new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_RFG, 0, AI_MIN_VALUE, &this_test) <= -1)
				kill_card(player, card, KILL_SACRIFICE);
		}
	}

	return 0;
}

int card_sacred_rites(int player, int card, event_t event){
	/* CARD_ID_SACRED_RITES	5680
	Sacred Rites	|W
	Instant
	Discard any number of cards. Creatures you control get +0/+1 until end of turn for each card discarded this way. */

	if( event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	if(event == EVENT_RESOLVE_SPELL ){
		int amount = discard_multiple_cards_at_once(player, card, 3);
		pump_subtype_until_eot(player, card, player, -1, 0, amount, 0, 0);
		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}

int card_sadistic_hypnotist(int player, int card, event_t event){
	/* CARD_ID_SADISTIC_HYPNOTIST	5681
	Sadistic Hypnotist	|3|B|B
	Creature - Human Minion 2/2
	Sacrifice a creature: Target player discards two cards. Activate this ability only any time you could cast a sorcery. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			new_multidiscard(instance->targets[0].player, 2, 0, player);
		}
	}

	return generic_activated_ability(player, card, event, GAA_SACRIFICE_CREATURE | GAA_CAN_TARGET | GAA_CAN_SORCERY_BE_PLAYED,
									MANACOST0, 0, &td, "TARGET_PLAYER");
}

int card_sandstone_deadfall(int player, int card, event_t event){
	/* CARD_ID_SANDSTONE_DEADFALL	5682
	Sandstone Deadfall	{3}
	Artifact
	{T}, Sacrifice two lands and this artifact: Destroy target attacking creature. */

 if( !IS_GAA_EVENT(event) ){ return basic_spell(player, card, event); }
 target_definition_t td;
 default_target_definition(player, card, &td, TYPE_CREATURE);
 td.required_state = TARGET_STATE_ATTACKING;
 test_definition_t test;
 new_default_test_definition(&test, TYPE_LAND, "Select two lands to sacrifice.");
 test.qty = 2;
 if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
  card_instance_t *instance = get_card_instance(player, card);
  kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
 }
 if( event == EVENT_CAN_ACTIVATE ){
  return new_can_sacrifice_as_cost(player, card, &test) && can_sacrifice_this_as_cost(player, card)
   && generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
 }
 if( event == EVENT_ACTIVATE ){
  /* Commit the tap and sacrifices only after all cost choices succeed. */
  generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
  if( spell_fizzled != 1 ){
   char marked[151];
   if( !mark_sacrifice(player, card, player, SAC_JUST_MARK | SAC_AS_COST | SAC_ALL_OR_NONE, &test, marked) ){
    spell_fizzled = 1;
   } else{
    tap_card(player, card);
    for( int c = 0; c < active_cards_count[player]; ++c ){
     if( marked[c] ){
      state_untargettable(player, c, 0);
      kill_card(player, c, KILL_SACRIFICE);
     }
    }
    kill_card(player, card, KILL_SACRIFICE);
   }
  }
 }
 return 0;
}

int card_sarcatog(int player, int card, event_t event){

	/* Sarcatog	|1|B|R
	 * Creature - Atog 1/2
	 * Exile two cards from your graveyard: ~ gets +1/+1 until end of turn.
	 * Sacrifice an artifact: ~ gets +1/+1 until end of turn. */

	if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ARTIFACT, "");
		test.not_me = 1;

		int num_can_sac = max_can_sacrifice_as_cost(player, card, &test);
		int num_times_can_exile = count_graveyard(player) / 2;
		int num_times_can_activate = MAX(0, num_can_sac) + MAX(0, num_times_can_exile);
		if (num_times_can_activate <= 0){
			return 0;
		}

		return generic_shade_amt_can_pump(player, card, 1, 0, MANACOST0, num_times_can_activate);
	}

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL) ){
			if( count_graveyard(player) > 1 ){
				return 1;
			}
			return can_sacrifice_type_as_cost(player, 1, TYPE_ARTIFACT);
		}
	}

	if(event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Exile from graveyard", count_graveyard(player) > 1, 5,
								"Sac an artifact", can_sacrifice_type_as_cost(player, 1, TYPE_ARTIFACT), 1);

			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			if( choice == 1 ){
				char msg[100] = "Select a card to exile.";
				test_definition_t this_test;
				new_default_test_definition(&this_test, TYPE_ANY, msg);
				if( new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_RFG, 0, AI_MIN_VALUE, &this_test) > -1 ){
					new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_RFG, 1, AI_MIN_VALUE, &this_test);
				}
				else{
					spell_fizzled = 1;
				}
			}
			if( choice == 2 ){
				test_definition_t test;
				new_default_test_definition(&test, TYPE_ARTIFACT, "Select an artifact to sacrifice.");
				if( !new_sacrifice(player, card, player, SAC_AS_COST, &test) ){
					cancel = 1;
				}
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t* instance = get_card_instance(player, card);
		int p = instance->parent_controller, c = instance->parent_card;
		if (in_play(p, c)){
			pump_until_eot_merge_previous(p, c, p, c, 1, 1);
		}
	}

	return 0;
}

int card_savage_firecat(int player, int card, event_t event){
	/* CARD_ID_SAVAGE_FIRECAT	5684
	Savage Firecat	{3}{R}{R}
	Creature — Elemental Cat
	Trample
	This creature enters with seven +1/+1 counters on it.
	Whenever you tap a land for mana, remove a +1/+1 counter from this creature. */

	if( event == EVENT_RESOLVE_SPELL ){ add_1_1_counters(player, card, player, card, 7); }
	if( event == EVENT_TAP_CARD && affected_card_controller == player && in_play(player, card)
		&& is_what(affected_card_controller, affected_card, TYPE_LAND) && tapped_for_mana_color >= 0 && !is_humiliated(player, card, AL_TRIG) ){
		remove_1_1_counter(player, card, player, card);
	}
	return 0;
}

int card_screams_of_the_damned(int player, int card, event_t event){
	/* CARD_ID_SCREAMS_OF_THE_DAMNED	5686
	Screams of the Damned	{3}{B}{B}
	Enchantment
	{1}{B}, Exile a card from your graveyard: This enchantment deals 1 damage to each creature and each player. */

	if( !IS_GAA_EVENT(event) ){ return global_enchantment(player, card, event); }
	if( event == EVENT_CAN_ACTIVATE && count_graveyard(player) == 0 ){ return 0; }
	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST_XB(1, 1), 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_ANY, "Select a card in your graveyard to exile.");
			if( new_global_tutor(player, player, TUTOR_FROM_GRAVE_NOTARGET, TUTOR_RFG, 0, AI_MIN_VALUE, &test) < 0 ){ spell_fizzled = 1; }
		}
		return 0;
	}
	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		new_damage_all(player, instance->parent_card, ANYBODY, 1, NDA_ALL_CREATURES | NDA_PLAYER_TOO, NULL);
	}
	return generic_activated_ability(player, card, event, 0, MANACOST_XB(1, 1), 0, NULL, NULL);
}

int card_second_thoughts(int player, int card, event_t event){
	/* CARD_ID_SECOND_THOUGHTS	5688
	Second Thoughts	{4}{W}
	Instant
	Exile target attacking creature.
	Draw a card. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_ATTACKING;
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_REMOVE);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ATTACKING_CREATURE", 1, NULL);
}

int card_seize_the_day(int player, int card, event_t event){
	/*Seize the Day
	Sorcery
	Untap target creature. After this main phase, there is an additional combat phase followed by an additional main phase.
	Flashback {2}{R}(You may cast this card from your graveyard for its flashback cost. Then exile it.)*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.allowed_controller = player;

	if( event == EVENT_CAN_CAST ||(event == EVENT_CAST_SPELL && affect_me(player, card)) ){
		return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		untap_card(get_card_instance(player, card)->targets[0].player, get_card_instance(player, card)->targets[0].card);
		extra_combat_effect(player, card, event, 0, NULL, 1);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return do_flashback(player, card, event, MANACOST_XR(2, 1));
}

int card_setons_desire(int player, int card, event_t event){
	/* CARD_ID_SETONS_DESIRE	5690
	Seton's Desire	|2|G
	Enchantment - Aura
	Enchant creature
	Enchanted creature gets +2/+2.
	Threshold - As long as seven or more cards are in your graveyard, all creatures able to block enchanted creature do so. */

	int pump = 0;
	if( has_threshold(player) ){
		pump = SP_KEYWORD_LURE;
	}

	return generic_aura(player, card, event, player, 2, 2, 0, pump, 0, 0, 0);
}

int card_seton_krosan_protector(int player, int card, event_t event){
	/* CARD_ID_SETON_KROSAN_PROTECTOR	5691
	Seton, Krosan Protector	|G|G|G
	Legendary Creature - Centaur Druid 2/2
	Tap an untapped Druid you control: Add |G to your mana pool. */

	check_legend_rule(player, card, event);
	return tap_a_permanent_you_control_for_mana(player, card, event, TYPE_PERMANENT, SUBTYPE_DRUID, COLOR_GREEN, 1);
}

int card_shadowblood_ridge(int player, int card, event_t event){
	/* CARD_ID_SHADOWBLOOD_RIDGE	5693
	Shadowblood Ridge	""
	Land
	|1, |T: Add |B|R to your mana pool. */

	return od_land(player, card, event, COLOR_BLACK, COLOR_RED);
}

int card_shadowblood_egg(int player, int card, event_t event){
	/* CARD_ID_SHADOWBLOOD_EGG	5692
	Shadowblood Egg	|1
	Artifact
	|2, |T, Sacrifice ~: Add |B|R to your mana pool. Draw a card. */

	return od_egg(player, card, event, COLOR_BLACK, COLOR_RED);
}

int card_shadowmage_infiltrator(int player, int card, event_t event){
	/* Shadowmage Infiltrator	|1|U|B
	 * Creature - Human Wizard 1/3
	 * Fear
	 * Whenever ~ deals combat damage to a player, you may draw a card. */

	fear(player, card, event);

	int result = whenever_i_deal_damage_to_a_player(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE | DDBM_TRIGGER_OPTIONAL);
	if( result ){
		int amount = BYTE0(result)+BYTE1(result);
		draw_cards(player, amount);
	}

	return 0;
}

int card_shelter2(int player, int card, event_t event){
	/* CARD_ID_SHELTER	5694
	Shelter	|1|W
	Instant
	Target creature you control gains protection from the color of your choice until end of turn.
	Draw a card. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.preferred_controller = player;
    td.allowed_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL){
		if( valid_target(&td) ){
			int key = select_a_protection(player) | KEYWORD_RECALC_SET_COLOR;
			pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 0, 0, key, 0);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE_YOU_CONTROL", 1, NULL);
}

static int shifty_doppelganger_legacy(int player, int card, event_t event){

	if( get_card_instance(player, card)->damage_target_player > -1 ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		haste(p, c, event);

		if( trigger_condition == TRIGGER_EOT && affect_me(player, card) && reason_for_trigger_controller == player ){
			if( instance->targets[2].player > 0 ){
				instance->targets[2].player--;
			}
			else{
				if(event == EVENT_TRIGGER){
					event_result |= RESOLVE_TRIGGER_MANDATORY;
				}
				else if(event == EVENT_RESOLVE_TRIGGER){
						if( ! check_state(p, c, STATE_OUBLIETTED) ){
							state_untargettable(p, c, 1);
							int owner = instance->targets[1].player;
							int iid = instance->targets[1].card;
							int csvid = cards_data[iid].id, csvids[2];
							int meld = IS_MELDED(csvid);
							if( meld ){
								unmeld(csvid, &csvids[0], &csvids[1]);
								iid = get_internal_card_id_from_csv_id(csvids[0]);
								csvid = csvids[0];
							}
							if( check_rfg(owner, csvid) ){
								int card_added = add_card_to_hand(owner, iid);
								remove_card_from_rfg(owner, csvid);
								put_into_play(owner, card_added);
							}
							if( meld ){
								iid = get_internal_card_id_from_csv_id(csvids[1]);
								if( check_rfg(owner, csvids[1]) ){
									int card_added = add_card_to_hand(owner, iid);
									remove_card_from_rfg(owner, csvids[1]);
									put_into_play(owner, card_added);
								}
							}
							kill_card(p, c, KILL_SACRIFICE);
						}
						else{
							kill_card(player, card, KILL_EXILE);
						}
				}
			}
		}
	}

	return 0;
}

int card_shifty_doppelganger(int player, int card, event_t event){
	/*
	Shifty Doppelganger |2|U
	Creature - Shapeshifter 1/1
	{3}{U}, Exile ~: You may put a creature card from your hand onto the battlefield.
	If you do, that creature gains haste until end of turn. At the beginning of the next end step, sacrifice that creature.
	If you do, return ~ to the battlefield.
	*/
	if( event == EVENT_CAN_ACTIVATE ){
		return generic_activated_ability(player, card, event, 0, MANACOST_XU(3, 1), 0, NULL, NULL);
	}

	if(event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST_XU(3, 1), 0, NULL, NULL);
		if( spell_fizzled != 1 ){
			if( IS_AI(player) ){
				test_definition_t this_test;
				default_test_definition(&this_test, TYPE_CREATURE);
				int result = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MAX_CMC, -1, &this_test);
				if( get_cmc(player, result) > 4 ){
					if( (current_turn == player && current_phase < PHASE_DECLARE_ATTACKERS) ||
						(current_turn == 1-player && current_phase == PHASE_DISCARD) )
					{
						ai_modifier += 96;
					}
				}
			}
			card_instance_t *instance = get_card_instance(player, card);
			instance->targets[1].player = get_owner(player, card);
			instance->targets[1].card = get_original_internal_card_id(player, card);
			kill_card(player, card, KILL_EXILE);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_CREATURE, "Select a creature to put into play.");
		int result = new_global_tutor(player, player, TUTOR_FROM_HAND, TUTOR_PLAY, 0, AI_MAX_CMC, &this_test);
		if( result > -1 ){
			int legacy = create_targetted_legacy_effect(player, card, &shifty_doppelganger_legacy, player, result);
			card_instance_t *leg = get_card_instance(player, legacy);
			if( current_phase == PHASE_DISCARD ){
				leg->targets[2].player = 1;
			}
			card_instance_t *instance = get_card_instance(player, card);
			leg->targets[1] = instance->targets[1];
		}
	}

	return 0;
}

int card_shower_of_coals(int player, int card, event_t event){
	/* Shower of Coals	|3|R|R	0x2008e64
	 * Sorcery
	 * ~ deals 2 damage to each of up to three targets.
	 * Threshold - ~ deals 4 damage to each of those permanents and/or players instead if seven or more cards are in your graveyard. */
	if (!IS_CASTING(player, card, event)){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER );
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		int i;
		int dmg = 2;
		if( has_threshold(player) ){
			dmg = 4;
		}
		for(i=0;i<instance->number_of_targets; i++){
			if( validate_target(player, card, &td, i) ){
				damage_creature(instance->targets[i].player, instance->targets[i].card, dmg, player, card);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_OPTIONAL_TARGET, &td, "TARGET_ANY", 3, NULL);
}

int card_simplify(int player, int card, event_t event){
	/* CARD_ID_SIMPLIFY	5697
	Simplify	{G}
	Sorcery
	Each player sacrifices an enchantment of their choice. */

	if( event == EVENT_RESOLVE_SPELL ){
		/* Resolve in active-player/nonactive-player order. */
		impose_sacrifice(player, card, current_turn, 1, TYPE_ENCHANTMENT, 0, 0, 0, 0, 0, 0, 0, -1, 0);
		impose_sacrifice(player, card, 1-current_turn, 1, TYPE_ENCHANTMENT, 0, 0, 0, 0, 0, 0, 0, -1, 0);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

int card_skeletal_scrying(int player, int card, event_t event){
	/*
	Skeletal Scrying |X|B
	Instant
	As an additional cost to cast Skeletal Scrying, exile X cards from your graveyard.
	You draw X cards and you lose X life.
	*/

	if( event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			card_instance_t *instance = get_card_instance(player, card);
			instance->info_slot = 0;
			set_special_flags2(player, card, SF2_X_SPELL);
			int diff = true_get_updated_casting_cost(player, card, -1, event, -1);
			int max_mana = has_mana(player, COLOR_ANY, 1) - diff;
			int max = MIN(count_graveyard(player), max_mana);
			target_t to_exile[151];
			if( IS_AI(player) ){
				while( life[player] - max < 6 && max > 0){
					max--;
				}
			}
			CLAMP(max, 0, 150);
			if( max > 0 ){
				char buffer[50];
				if( IS_AI(player) ){
					buffer[0] = 0;
				}
				else{
					sprintf(buffer, " Select up to %d cards to exile.", max);
				}
				test_definition_t this_test;
				new_default_test_definition(&this_test, TYPE_ANY, buffer);
				int trc = select_multiple_cards_from_graveyard_to_array(player, player, 0, AI_MIN_VALUE, &this_test, max, &to_exile[0]);
				charge_mana(player, COLOR_COLORLESS, MAX(0, trc + diff));
				if( spell_fizzled != 1 ){
					int i;
					for(i=0; i<trc; i++){
						rfg_card_from_grave(player, to_exile[i].player);
					}
					instance->info_slot = trc;
				}
			}
			if( instance->info_slot < 2 ){
				ai_modifier -= 96;
			}
			else{
				ai_modifier += (instance->info_slot * 8);
			}
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		card_instance_t *instance = get_card_instance(player, card);
		draw_cards(player, instance->info_slot);
		lose_life(player, instance->info_slot);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_skycloud_expanse(int player, int card, event_t event){
	/* CARD_ID_SKYCLOUD_EXPANSE	5701
	Skycloud Expanse	""
	Land
	|1, |T: Add |W|U to your mana pool. */

	return od_land(player, card, event, COLOR_BLUE, COLOR_WHITE);
}

int card_skycloud_eGG(int player, int card, event_t event){
	/* CARD_ID_SKYCLOUD_EGG	5700
	Skycloud Egg	|1
	Artifact
	|2, |T, Sacrifice ~: Add |W|U to your mana pool. Draw a card. */

	return od_egg(player, card, event, COLOR_BLUE, COLOR_WHITE);
}

int card_skyshooter(int player, int card, event_t event){
	/* CARD_ID_SKYSHOOTER	5702
	Skyshooter	{1}{G}
	Creature — Centaur Archer
	Reach (This creature can block creatures with flying.)
	{T}, Sacrifice this creature: Destroy target attacking or blocking creature with flying. */

	if( ! IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_IN_COMBAT;
	td.required_abilities = KEYWORD_FLYING;
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		card_instance_t *instance = get_card_instance(player, card);
		kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
	}
	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_ATTACKING_BLOCKING_CREATURE");
}

int card_soulcatcher(int player, int card, event_t event){
	/* CARD_ID_SOULCATCHER	5703
	Soulcatcher	|1|W
	Creature - Bird Soldier 1/1
	Flying
	Whenever a creature with flying dies, put a +1/+1 counter on ~. */

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		this_test.keyword = KEYWORD_FLYING;
		count_for_gfp_ability(player, card, event, ANYBODY, 0, &this_test);
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( result ){
		int amount = BYTE0(result);
		add_1_1_counters(player, card, player, card, amount);
	}

	return 0;
}

int card_spark_mage(int player, int card, event_t event){
	/* CARD_ID_SPARK_MAGE	5704
	Spark Mage	|R
	Creature - Dwarf Wizard 1/1
	Whenever ~ deals combat damage to a player, you may have ~ deal 1 damage to target creature that player controls. */

	int result = whenever_i_deal_damage_to_a_player(player, card, event, DDBM_TRIGGER_OPTIONAL | DDBM_MUST_BE_COMBAT_DAMAGE);
	if( result ){
		int times_damage[2] = {BYTE0(result), BYTE1(result)};
		APNAP(p,{
					if( times_damage[p] ){
						target_definition_t td;
						default_target_definition(player, card, &td, TYPE_CREATURE );
						td.allowed_controller = td.preferred_controller = p;
						card_instance_t *instance = get_card_instance(player, card);
						if( p == player ){
							if( new_pick_target(&td, "Select target creature you control.", 0, 0) ){
								damage_target0(player, card, 1);
							}
						}
						else{
							if( new_pick_target(&td, "Select target creature you opponent controls.", 0, 0) ){
								damage_target0(player, card, 1);
							}
						}
						instance->number_of_targets = 0;
					}
				}
		);
	}

	return 0;
}

int card_spellbane_centaur(int player, int card, event_t event){
	/* CARD_ID_SPELLBANE_CENTAUR	5705
	Spellbane Centaur	|2|G
	Creature - Centaur 3/2
	Creatures you control can't be the targets of |Sblue spells or abilities from |Sblue sources. */

	if( event == EVENT_ABILITIES && is_what(affected_card_controller, affected_card, TYPE_CREATURE) && affected_card_controller == player )
	special_abilities2(affected_card_controller, affected_card, event, SP_KEYWORD2_GRANTED_PROT_MISC);

	card_instance_t* inst;
	if( event == EVENT_PROT_MISC && (inst = get_card_instance(affected_card_controller, affected_card)) && affect_me(affected_card_controller, affected_card)
		&& is_what(affected_card_controller, affected_card, TYPE_CREATURE) && affected_card_controller == player
		&& BYTE3(event_result) == IPF_TARGET )
	{
		if( get_color(attacking_card_controller, attacking_card) & get_sleighted_color_test(player, card, COLOR_TEST_BLUE) )
		{
			event_result |= 1;
		}
	}
	return 0;
}

int card_spiritualize(int player, int card, event_t event){
	/* CARD_ID_SPIRITUALIZE	5711
	Spiritualize	{2}{W}
	Instant
	Until end of turn, whenever target creature deals damage, you gain that much life.
	Draw a card. */

	if( !IS_GS_EVENT(player, card, event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			card_instance_t *instance = get_card_instance(player, card);
			create_targetted_legacy_effect(player, card, spiritualize_effect, instance->targets[0].player, instance->targets[0].card);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_squirrel_mob(int player, int card, event_t event){
	/* CARD_ID_SQUIRREL_MOB	5713
	Squirrel Mob	|1|G|G
	Creature - Squirrel 2/2
	~ gets +1/+1 for each other Squirrel on the battlefield. */

	if( (event == EVENT_POWER ||  event == EVENT_TOUGHNESS) && affect_me(player, card) && in_play(player, card) &&
		! is_humiliated(player, card, AL_STATIC) )
	{
		test_definition_t test;
		default_test_definition(&test, TYPE_PERMANENT);
		test.subtype = SUBTYPE_SQUIRREL;
		test.not_me = 1;
		event_result += check_battlefield_for_special_card(player, card, ANYBODY, CBFSC_GET_COUNT, &test);
	}

	return 0;
}

int card_squirrel_nest(int player, int card, event_t event){
	/* Squirrel Nest	|1|G|G
	 * Enchantment - Aura
	 * Enchant land
	 * Enchanted land has "|T: Put a 1/1 |Sgreen Squirrel creature token onto the battlefield." */

	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) && get_card_instance(player, card)->damage_target_player > -1 ){
		card_instance_t *instance = get_card_instance(player, card);

		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		if( event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE ){
			return granted_generic_activated_ability(player, card, p, c, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SQUIRREL, &token);
		generate_token(&token);
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND );
	td.preferred_controller = player;

	return targeted_aura_custom_prompt(player, card, event, &td, "Select target land.");
}

int card_stalking_bloodsucker(int player, int card, event_t event){
	/* CARD_ID_STALKING_BLOODSUCKER	5715
	Stalking Bloodsucker	|4|B|B
	Creature - Vampire 4/4
	Flying
	|1|B, Discard a card: ~ gets +2/+2 until end of turn. */

	if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
	{
		return generic_shade_amt_can_pump(player, card, 2, 0, MANACOST_XB(1, 1), hand_count[player]);
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		return generic_shade(player, card, event, 0,  MANACOST_XB(1, 1), 2, 2, 0, 0);
	}

	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST_XB(1, 1), 0, NULL, NULL);
}

int card_standstill(int player, int card, event_t event){
	/* CARD_ID_STANDSTILL	5716
	Standstill	|1|U
	Enchantment
	When a player casts a spell, sacrifice ~. If you do, each of that player's opponents draws three cards. */

	if( new_specific_spell_played(player, card, event, ANYBODY, RESOLVE_TRIGGER_MANDATORY, NULL) ){
	    kill_card(player, card, KILL_SACRIFICE);
		draw_cards(1-trigger_cause_controller, 3);
	}

	return global_enchantment(player, card, event);
}

int card_steam_vines(int player, int card, event_t event){
	/* CARD_ID_STEAM_VINES	5717
	Steam Vines	{1}{R}{R}
	Enchantment — Aura
	Enchant land
	When enchanted land becomes tapped, destroy it and this Aura deals 1 damage to that land's controller. That player attaches this Aura to a land of their choice. */

 card_instance_t *instance = get_card_instance(player, card);
 if( in_play(player, card) && !is_humiliated(player, card, AL_TRIG)
   && trigger_condition == TRIGGER_TAP_CARD && affect_me(player, card)
   && trigger_cause_controller == instance->damage_target_player && trigger_cause == instance->damage_target_card ){
  if( event == EVENT_TRIGGER ){ event_result |= RESOLVE_TRIGGER_MANDATORY; }
  if( event == EVENT_RESOLVE_TRIGGER ){
   int lp = instance->damage_target_player, lc = instance->damage_target_card;
   /* Unattach before destroying the land so the Aura survives its host's death. */
   instance->damage_target_player = instance->damage_target_card = -1;
   kill_card(lp, lc, KILL_DESTROY);
   damage_player(lp, 1, player, card);
   target_definition_t next;
   default_target_definition(player, card, &next, TYPE_LAND);
   next.flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
   next.special = TARGET_SPECIAL_EXTRA_FUNCTION;
   next.extra = target_predicate_extra(steam_vines_surviving_land);
   next.who_chooses = lp;
   next.allow_cancel = 0;
   if( can_target(&next) && pick_target(&next, "TARGET_LAND") ){
    attach_aura_to_target(player, card, EVENT_RESOLVE_MOVING_AURA, instance->targets[0].player, instance->targets[0].card);
   } else{ kill_card(player, card, KILL_STATE_BASED_ACTION); }
  }
 }
 if( !IS_AURA_EVENT(player, card, event) ){ return 0; }
 target_definition_t td;
 default_target_definition(player, card, &td, TYPE_LAND);
 return aura(player, card, event, &td, "TARGET_LAND");
}

int card_steamclaw(int player, int card, event_t event){
	/* CARD_ID_STEAMCLAW	5718
	Steamclaw	{2}
	Artifact
	{3}, {T}: Exile target card from a graveyard.
	{1}, Sacrifice this artifact: Exile target card from a graveyard. */

	if( !IS_GAA_EVENT(event) ){ return basic_spell(player, card, event); }
	test_definition_t test;
	new_default_test_definition(&test, TYPE_ANY, "Select target card to exile.");
	int tap = generic_activated_ability_with_target_in_grave(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED, MANACOST_X(3), 0, NULL, NULL, 0, &test, GS_GRAVE_RECYCLER_BOTH_GRAVES);
	int sac = generic_activated_ability_with_target_in_grave(player, card, EVENT_CAN_ACTIVATE, GAA_SACRIFICE_ME, MANACOST_X(1), 0, NULL, NULL, 0, &test, GS_GRAVE_RECYCLER_BOTH_GRAVES);
	int choice = DIALOG(player, card, event, DLG_RANDOM, "Tap to exile", tap, 2, "Sacrifice to exile", sac, 1);
	if( event == EVENT_CAN_ACTIVATE ){ return choice; }
	if( event == EVENT_ACTIVATE && choice ){
		generic_activated_ability_with_target_in_grave(player, card, event, choice == 1 ? GAA_UNTAPPED : GAA_SACRIFICE_ME,
			MANACOST_X(choice == 1 ? 3 : 1), 0, NULL, NULL, 0, &test, GS_GRAVE_RECYCLER_BOTH_GRAVES);
		get_card_instance(player, card)->info_slot = choice;
	}
	if( event == EVENT_RESOLVE_ACTIVATION && choice ){
		card_instance_t *instance = get_card_instance(player, card);
		int owner = instance->targets[0].player;
		int selected = validate_target_from_grave_source(player, card, owner, 1);
		if( selected >= 0 ){ rfg_card_from_grave(owner, selected); }
	}
	return 0;
}

int card_still_life(int player, int card, event_t event){
	/* CARD_ID_STILL_LIFE	5719
	Still Life	{1}{G}{G}
	Enchantment
	{G}{G}: This enchantment becomes a 4/3 Centaur creature in addition to its other types until end of turn. */

	has_subtype_if_animated_self(player, card, event, SUBTYPE_CENTAUR);
	if( !IS_GAA_EVENT(event) ){ return global_enchantment(player, card, event); }
	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		animate_self(instance->parent_controller, instance->parent_card, 4, 3, 0, 0, 0, 0);
	}
	return generic_activated_ability(player, card, event, 0, MANACOST_G(2), 0, NULL, NULL);
}

int card_stone_tongue_basilisk(int player, int card, event_t event){
	/* CARD_ID_STONE_TONGUE_BASILISK	5720
	Stone-Tongue Basilisk	|4|G|G|G
	Creature - Basilisk 4/5
	Whenever ~ deals combat damage to a creature, destroy that creature at end of combat.
	Threshold - As long as seven or more cards are in your graveyard, all creatures able to block ~ do so. */

	if( ! is_humiliated(player, card, AL_STATIC) ){
		if (trigger_condition == TRIGGER_MUST_BLOCK && has_threshold(player)){
			everybody_must_block_me(player, card, event);
		}
	}

	if( ! is_humiliated(player, card, AL_TRIG) ){
		if (event == EVENT_CHANGE_TYPE && affect_me(player, card) ){
			card_instance_t* instance = get_card_instance(player, card);
			instance->destroys_if_blocked |= DIFB_DESTROYS_UNPROTECTED;
		}

		for_each_creature_damaged_by_me(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE, &lowland_basilisk_effect, player, card);
	}

	return 0;
}

int card_sungrass_prairie(int player, int card, event_t event){
	/* CARD_ID_SUNGRASS_PRAIRIE	5722
	Sungrass Prairie	""
	Land
	|1, |T: Add |G|W to your mana pool. */

	return od_land(player, card, event, COLOR_GREEN, COLOR_WHITE);
}

int card_sungrass_egg(int player, int card, event_t event){
	/* CARD_ID_SUNGRASS_EGG	5721
	Sungrass Egg	|1
	Artifact
	|2, |T, Sacrifice ~: Add |G|W to your mana pool. Draw a card. */

	return od_egg(player, card, event, COLOR_GREEN, COLOR_WHITE);
}

int card_sylvan_might(int player, int card, event_t event){
	/* Sylvan Might	|1|G
	 * Instant
	 * Target creature gets +2/+2 and gains trample until end of turn.
	 * Flashback |2|G|G */

	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_XG(2, 2));
	}

	if( event == EVENT_RESOLVE_SPELL ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE );
		td.preferred_controller = player;

		card_instance_t *instance = get_card_instance(player, card);

		if( valid_target(&td) ){
			pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 2, 2, KEYWORD_TRAMPLE, 0);
		}
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
		return 0;
	}

	return vanilla_instant_pump(player, card, event, ANYBODY, player, 2, 2, KEYWORD_TRAMPLE, 0);
}

int card_syncopate(int player, int card, event_t event){
	/* Syncopate	|X|U
	 * Instant
	 * Counter target spell unless its controller pays |X. If that spell is countered this way, exile it instead of putting it into its owner's graveyard. */

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		// That - sign is there for a reason.
		counterspell_resolve_unless_pay_x(player, card, NULL, -KILL_EXILE, instance->info_slot);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_COUNTERSPELL | GS_X_SPELL, NULL, NULL, 1, NULL);
}


int card_tainted_pact(int player, int card, event_t event){
	/*
	Tainted Pact |1|B
	Instant
	Exile the top card of your library. You may put that card into your hand unless it has the same name as another card exiled this way.
	Repeat this process until you put a card into your hand or you exile two cards with the same name, whichever comes first.
	*/
	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( deck_ptr[player][0] != -1 ){
			int exiled[count_deck(player)];
			int ec = 0;
			int stop = -1;
			while( deck_ptr[player][0] != -1 ){
					exiled[ec] = deck_ptr[player][0];
					rfg_top_card_of_deck(player);
					ec++;
					if( ec > 1 ){
						int iid = exiled[ec-1];
						int i;
						for(i=1; i<ec; i++){
							if( exiled[i] == iid ){
								goto end;
							}
						}
					}
					if( IS_AI(player) && (has_subtype_by_id(player, cards_data[exiled[ec-1]].id, SUBTYPE_BASIC) || ec >= internal_rand(10)+1) )
					{
						stop = 1;
						break;
					}
					stop = show_deck( player, exiled, ec, "Click on a card to stop", 0, gs_done_008b40e0 );
					if( stop > -1 ){
						break;
					}
			}
			end:
				show_deck(1-player, exiled, ec, "Cards exile by Tainted Pact.", 0, gs_done_008b40e0 );
				if( stop > -1 ){
					add_card_to_hand(player, exiled[ec-1]);
					remove_card_from_rfg(player, cards_data[exiled[ec-1]].id);
				}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_tarnished_citadel(int player, int card, event_t event){
	/* CARD_ID_TARNISHED_CITADEL	5726
	Tarnished Citadel
	Land
	{T}: Add {C}.
	{T}: Add one mana of any color. This land deals 3 damage to you. */

	if( event == EVENT_ACTIVATE ){
		int color = choose_mana_all_one_color(player, COLOR_TEST_ANY, 1, "What kind of mana?", COLOR_TEST_COLORLESS);
		if( spell_fizzled == 1 || color < 0 ){ spell_fizzled = 1; return 0; }
		/* Remember which ability was used before mana replacement effects. */
		int painful = color != COLOR_COLORLESS && !(mana_colors_added[player] & color_to_color_test(color));
		produce_mana_tapped_impl(player, card, color, 1, 0, 1);
		if( painful ){ damage_player(player, 3, player, card); }
		return 0;
	}
	return mana_producer(player, card, event);
}

int card_tattoo_ward(int player, int card, event_t event){
	/* CARD_ID_TATTOO_WARD	5727
	Tattoo Ward	{2}{W}
	Enchantment — Aura
	Enchant creature
	Enchanted creature gets +1/+1 and has protection from enchantments. This effect doesn't remove this Aura.
	Sacrifice this Aura: Destroy target enchantment. */

	/* The old protection-from-enchantments bit is now shroud.  Use the
	 * miscellaneous protection path, exempting only this Aura's attachment. */
	attached_gets_sp_kw2(player, card, event, SP_KEYWORD2_GRANTED_PROT_MISC);
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_PROT_MISC && in_play(player, card) && !is_humiliated(player, card, AL_STATIC)
		&& affect_me(instance->damage_target_player, instance->damage_target_card)
		&& !(BYTE3(event_result) == IPF_ATTACH_AURA && attacking_card_controller == player && attacking_card == card)
		&& (BYTE3(event_result) == IPF_QUERY || is_what(attacking_card_controller, attacking_card, TYPE_ENCHANTMENT)) ){
		event_result |= 1;
	}
	if( IS_GAA_EVENT(event) ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_ENCHANTMENT);
		if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
			card_instance_t *instance = get_card_instance(player, card);
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		return generic_activated_ability(player, card, event, GAA_CAN_TARGET | GAA_SACRIFICE_ME, MANACOST0, 0, &td, "TARGET_ENCHANTMENT");
	}
	return generic_aura(player, card, event, player, 1, 1, 0, 0, 0, 0, 0);
}

int card_terravore(int player, int card, event_t event){
	/* Terravore	|1|G|G
	 * Creature - Lhurgoyf 100/100
	 * Trample
	 * ~'s power and toughness are each equal to the number of land cards in all graveyards. */
	goyf(player, card, event, TYPE_LAND);
	return 0;
}

int card_testament_of_faith(int player, int card, event_t event){
	/* CARD_ID_TESTAMENT_OF_FAITH	5729
	Testament of Faith	{W}
	Enchantment
	{X}: This enchantment becomes an X/X Wall creature with defender in addition to its other types until end of turn. */

	has_subtype_if_animated_self(player, card, event, SUBTYPE_WALL);
	if( !IS_GAA_EVENT(event) ){ return global_enchantment(player, card, event); }
	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, 0, MANACOST_X(-1), 0, NULL, NULL);
		if( spell_fizzled != 1 ){ get_card_instance(player, card)->info_slot = x_value; }
		return 0;
	}
	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		animate_self(instance->parent_controller, instance->parent_card, instance->info_slot, instance->info_slot, KEYWORD_DEFENDER, 0, 0, 0);
	}
	return generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL);
}

int card_thaumatog(int player, int card, event_t event){
	/* Thaumatog	|1|G|W
	 * Creature - Atog 1/2
	 * Sacrifice a land: ~ gets +1/+1 until end of turn.
	 * Sacrifice an enchantment: ~ gets +1/+1 until end of turn. */
	return generic_husk(player, card, event, TYPE_LAND | TYPE_ENCHANTMENT, 1, 1, 0, 0);
}

int card_thermal_blast(int player, int card, event_t event){
	/* CARD_ID_THERMAL_BLAST	5731
	Thermal Blast	{4}{R}
	Instant
	Thermal Blast deals 3 damage to target creature.
	Threshold â€” Thermal Blast deals 5 damage instead if there are seven or more cards in your graveyard. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			damage_target0(player, card, has_threshold(player) ? 5 : 3);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_think_tank(int player, int card, event_t event){
	/* CARD_ID_THINK_TANK	5732
	Think Tank	|2|U
	Enchantment
	At the beginning of your upkeep, look at the top card of your library. You may put that card into your graveyard. */

	upkeep_trigger_ability(player, card, event, player);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		int *deck = deck_ptr[player];
		if( deck[0] != -1 ){
			if( show_deck( player, deck, 1, "Put this card into your graveyard ?", 0, gs_done_008b40e0 ) != -1 ){
				mill(player, 1);
			}
		}
	}

	return global_enchantment(player, card, event);
}

int card_thought_devourer(int player, int card, event_t event){
	/* CARD_ID_THOUGHT_DEVOURER	5733
	Thought Devourer	|2|U|U
	Creature - Beast 4/4
	Flying
	Your maximum hand size is reduced by four. */

	if( event == EVENT_MAX_HAND_SIZE && current_turn == player && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		event_result-=4;
	}
	return 0;
}

int card_thought_eater(int player, int card, event_t event){
	/* CARD_ID_THOUGHT_EATER	5734
	Thought Eater	|1|U
	Creature - Beast 2/2
	Flying
	Your maximum hand size is reduced by three. */

	if( event == EVENT_MAX_HAND_SIZE && current_turn == player && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC)  ){
		event_result-=3;
	}
	return 0;
}

int card_thought_nibbler(int player, int card, event_t event){
	/* CARD_ID_THOUGHT_NIBBLER	5735
	Thought Nibbler	|U
	Creature - Beast 1/1
	Flying
	Your maximum hand size is reduced by two. */

	if( event == EVENT_MAX_HAND_SIZE && current_turn == player && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		event_result-=2;
	}
	return 0;
}

int card_time_stretch(int player, int card, event_t event)
{
  /* Time Stretch	|8|U|U
   * Sorcery
   * Target player takes two extra turns after this one. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.preferred_controller = player;

	if (event == EVENT_CAN_CAST)
		return can_target(&td);

	if (event == EVENT_CAST_SPELL && affect_me(player, card))
		pick_target(&td, "TARGET_PLAYER");

	if (event == EVENT_RESOLVE_SPELL)
	{
		card_instance_t* instance = get_card_instance(player, card);
		if (valid_target(&td))
		{
			if( instance->targets[0].player == player ){
				time_walk_effect(player, card);
				time_walk_effect(player, card);
			}
			else{
				int fake = add_card_to_hand(instance->targets[0].player, get_original_internal_card_id(player, card));
				time_walk_effect(instance->targets[0].player, fake);
				time_walk_effect(instance->targets[0].player, fake);
				obliterate_card(instance->targets[0].player, fake);
			}
		}

		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_tireless_tribe(int player, int card, event_t event){
	/* CARD_ID_TIRELESS_TRIBE	5737
	Tireless Tribe	|W
	Creature - Human Nomad 1/1
	Discard a card: ~ gets +0/+4 until end of turn. */

	if (event == EVENT_TOU_BOOST)
	{
		return generic_shade_amt_can_pump(player, card, 4, 0, MANACOST0, hand_count[player]);
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
	  card_instance_t* inst = get_card_instance(player, card);
	  if (in_play(inst->parent_controller, inst->parent_card))
		pump_until_eot_merge_previous(player, card, inst->parent_controller, inst->parent_card, 0, 4);
	}

	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST0, 0, NULL, NULL);
}

int card_traumatize(int player, int card, event_t event){
	/* CARD_ID_TRAUMATIZE	5740
	Traumatize	|3|U|U
	Sorcery
	Target player puts the top half of his or her library, rounded down, into his or her graveyard. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		ai_modifier += 96;
	}

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			mill( instance->targets[0].player, count_deck(instance->targets[0].player) / 2 );
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_tremble(int player, int card, event_t event){
	/* CARD_ID_TREMBLE	5743
	Tremble	{1}{R}
	Sorcery
	Each player sacrifices a land of their choice. */

	if( event == EVENT_RESOLVE_SPELL ){
		impose_sacrifice(player, card, current_turn, 1, TYPE_LAND, 0, 0, 0, 0, 0, 0, 0, -1, 0);
		impose_sacrifice(player, card, 1-current_turn, 1, TYPE_LAND, 0, 0, 0, 0, 0, 0, 0, -1, 0);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

int card_twigwalker(int player, int card, event_t event){
	/* CARD_ID_TWIGWALKER	5744
	Twigwalker	{2}{G}
	Creature — Insect
	{1}{G}, Sacrifice this creature: Two target creatures each get +2/+2 until end of turn. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;
	if( event == EVENT_CAN_ACTIVATE ){
		return target_available(player, card, &td) >= 2 && generic_activated_ability(player, card, event, GAA_SACRIFICE_ME, MANACOST_XG(1, 1), 0, NULL, NULL);
	}
	if( event == EVENT_ACTIVATE ){
		if( pick_up_to_n_targets(&td, "TARGET_CREATURE", 2) != 2 ){ spell_fizzled = 1; return 0; }
		generic_activated_ability(player, card, event, GAA_SACRIFICE_ME, MANACOST_XG(1, 1), 0, NULL, NULL);
	}
	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		for( int i = 0; i < 2; ++i ){
			if( validate_target(player, card, &td, i) ){ pump_until_eot(player, instance->parent_card, instance->targets[i].player, instance->targets[i].card, 2, 2); }
		}
	}
	return 0;
}

int card_unifying_theory(int player, int card, event_t event){

	/* Unifying Theory	|1|U
	 * Enchantment
	 * Whenever a player casts a spell, that player may pay |2. If the player does, he or she draws a card. */

	sp_ability_trigger(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ANY, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
		if( has_mana(trigger_cause_controller, COLOR_ANY, 2) &&
			charge_mana_while_resolving(player, card, EVENT_RESOLVE_TRIGGER, trigger_cause_controller, COLOR_ANY, 2) )
		{
			draw_a_card(trigger_cause_controller);
		}
	}

	return global_enchantment(player, card, event);
}

int card_upheaval(int player, int card, event_t event){
	/* CARD_ID_UPHEAVAL	1532
	Upheaval	|4|U|U
	Sorcery
	Return all permanents to their owners' hands. */

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_PERMANENT);
		new_manipulate_all(player, card, 2, &test, ACT_BOUNCE);

		kill_card(player, card, KILL_SACRIFICE);
	}

	return basic_spell(player, card, event);
}

int card_vampiric_dragon(int player, int card, event_t event){
	/* CARD_ID_VAMPIRIC_DRAGON	5746
	Vampiric Dragon	|6|B|R
	Creature - Vampire Dragon 5/5
	Flying
	Whenever a creature dealt damage by ~ this turn dies, put a +1/+1 counter on ~.
	|1|R: ~ deals 1 damage to target creature. */

	if( sengir_vampire_trigger(player, card, event, 2) ){
		card_instance_t *instance = get_card_instance(player, card);
		int amount = instance->targets[11].card;
		instance->targets[11].card = 0;
		add_1_1_counters(player, card, player, card, amount);
	}

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			damage_target0(player, card, 1);
		}
	}

	return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XR(1, 1), 0, &td, "TARGET_CREATURE");
}

static int verdant_succession_effect(int player, int card, event_t event){

	//In case something is copying this and then reverts to its original form.
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->damage_target_player > -1 ){
			if( get_id(instance->damage_target_player, instance->damage_target_card) != CARD_ID_VERDANT_SUCCESSION ){
				kill_card(player, card, KILL_EXILE);
			}
		}
	}

	if( get_card_instance(player, card)->damage_target_player > -1 && effect_follows_control_of_attachment(player, card, event) ){
		return 0;
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		card_instance_t *instance= get_card_instance(player, card);
		if( in_play(affected_card_controller, affected_card) && is_this_dying(affected_card_controller, affected_card) )
		{
			int p = instance->damage_target_player;
			int c = instance->damage_target_card;
			if( affect_me(p, c) ){
				instance->damage_target_player = instance->damage_target_card = -1;
				remove_status(player, card, STATUS_INVISIBLE_FX);
				if( instance->targets[11].player < 0 ){
					instance->targets[11].player = 0;
				}
				SET_BYTE2(instance->targets[11].player) = 1;
			}
			test_definition_t this_test;
			default_test_definition(&this_test, TYPE_CREATURE);
			this_test.type_flag = F1_NO_TOKEN;
			this_test.color = get_sleighted_color_test(player, card, COLOR_TEST_GREEN);
			count_for_gfp_ability_and_store_values(player, card, event, ANYBODY, 0, &this_test, GFPC_TRACK_DEAD_CREATURES, 1);
		}
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( result && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		card_instance_t *instance= get_card_instance(player, card);

		int added[9][2];
		int ac = 0;
		int k;
		for(k=1; k<10; k++){
			if( instance->targets[k].player != -1 ){
				added[ac][0] = instance->targets[k].player;
				added[ac][1] = get_card_name(-1, instance->targets[k].card);
				instance->targets[k].player = instance->targets[k].card = -1;
				ac++;
			}
		}
		if( ac ){
			int i;
			for(i=0;i<ac;i++){
				int amount = 1+card_counts[player][CCOUNTS_TEYSA_KARLOV];
				while(amount){
					int id = added[i][1];
					char msg[100];
					if( id == -1 ){ // A card with no name, probably a face-down card.
						scnprintf(msg, 100, "You won't be able to tutor any card as you're searching for a card with no name.");
					}
					else{
						scnprintf(msg, 100, "Select a card named %s", cards_ptr[ id ]->name);
					}
					test_definition_t this_test;
					new_default_test_definition(&this_test, TYPE_ANY, msg);
					this_test.id = id;
					new_global_tutor(added[i][0], added[i][0], TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_FIRST_FOUND, &this_test);
					amount--;
				}
			}
		}
		kill_card(player, card, KILL_EXILE);
	}

	if( event == EVENT_CLEANUP && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}
int card_verdant_succession(int player, int card, event_t event){
	/* CARD_ID_VERDANT_SUCCESSION	5747
	Verdant Succession	|4|G
	Enchantment
	Whenever a |Sgreen nontoken creature dies, that creature's controller may search his or her library for a card with the same name as that creature
	  and put it onto the battlefield. If that player does, he or she shuffles his or her library. */

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int found = 0;
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) ){
				card_instance_t *inst = get_card_instance(player, c);
				if( inst->info_slot_fn == verdant_succession_effect ){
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
			int legacy = create_targetted_legacy_effect(player, card, &verdant_succession_effect, player, card);
			card_instance_t *inst = get_card_instance(player, legacy);
			inst->targets[0].player = player;
			inst->targets[0].card = card;
			inst->number_of_targets = 1;
			add_status(player, legacy, STATUS_INVISIBLE_FX);
		}
	}

	if( ! is_humiliated(player, card, AL_TRIG) ){
		if( event == EVENT_GRAVEYARD_FROM_PLAY ){
			test_definition_t this_test;
			default_test_definition(&this_test, TYPE_CREATURE);
			this_test.type_flag = F1_NO_TOKEN;
			this_test.color = get_sleighted_color_test(player, card, COLOR_TEST_GREEN);
			count_for_gfp_ability_and_store_values(player, card, event, ANYBODY, 0, &this_test, GFPC_TRACK_DEAD_CREATURES, 0);
		}

		if( resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
			card_instance_t *instance= get_card_instance(player, card);

			int added[10][2];
			int ac = 0;
			int k;
			for(k=0; k<10; k++){
				if( instance->targets[k].player != -1 ){
					added[ac][0] = instance->targets[k].player;
					added[ac][1] = get_card_name(-1, instance->targets[k].card);
					instance->targets[k].player = instance->targets[k].card = -1;
					ac++;
				}
			}
			if( ac ){
				int i;
				for(i=0;i<ac;i++){
					int amount = 1+card_counts[player][CCOUNTS_TEYSA_KARLOV];
					while(amount){
						int id = added[i][1];
						char msg[100];
						if( id == -1 ){ // A card with no name, probably a face-down card.
							scnprintf(msg, 100, "You won't be able to tutor any card as you're searching for a card with no name.");
						}
						else{
							scnprintf(msg, 100, "Select a card named %s", cards_ptr[ id ]->name);
						}
						test_definition_t this_test;
						new_default_test_definition(&this_test, TYPE_ANY, msg);
						this_test.id = id;
						new_global_tutor(added[i][0], added[i][0], TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_FIRST_FOUND, &this_test);
						amount--;
					}
				}
			}
		}
	}

	return global_enchantment(player, card, event);
}

int card_vivify(int player, int card, event_t event){
	/* CARD_ID_VIVIFY	5748
	Vivify	{2}{G}
	Instant
	Target land becomes a 3/3 creature until end of turn. It's still a land.
	Draw a card. */

	if( !IS_GS_EVENT(player, card, event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			card_instance_t *instance = get_card_instance(player, card);
			animate_other(player, card, instance->targets[0].player, instance->targets[0].card, 3, 3, 0, 0, 0, 0);
			draw_cards(player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_LAND", 1, NULL);
}

int card_volley_of_boulders(int player, int card, event_t event){
	/* Volley of Boulders	|8|R	0x2008ed7
	 * Sorcery
	 * ~ deals 6 damage divided as you choose among any number of targets.
	 * Flashback |R|R|R|R|R|R */
	if( event == EVENT_GRAVEYARD_ABILITY || event == EVENT_PAY_FLASHBACK_COSTS ){
		return do_flashback(player, card, event, MANACOST_R(6));
	}

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER );
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, GS_CAN_TARGET, &td, NULL, 1, NULL);
	}

	if( (event == EVENT_CAST_SPELL && affect_me(player, card)) || event == EVENT_CHANGE_TARGET){
		instance->number_of_targets = 0;
		int i;
		for(i=0; i<6; i++){
			if( new_pick_target(&td, "TARGET_ANY", i, 1) ){
				if( instance->targets[i].card != -1 ){
					add_state(instance->targets[i].player, instance->targets[i].card, STATE_TARGETTED);
				}
			}
			else{
				break;
			}
		}
		for(i=0; i<instance->number_of_targets; i++){
			if( instance->targets[i].card != -1 ){
				add_state(instance->targets[i].player, instance->targets[i].card, STATE_TARGETTED);
			}
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		divide_damage(player, card, &td);
		if( get_flashback(player, card) ){
			kill_card(player, card, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return 0;
}

int card_wayward_angel(int player, int card, event_t event){
	/* CARD_ID_WAYWARD_ANGEL	5751
	Wayward Angel	|4|W|W
	Creature - Angel Horror 4/4
	Flying, vigilance
	Threshold - As long as seven or more cards are in your graveyard, ~ gets +3/+3, is |Sblack, has trample, and has "At the beginning of your upkeep, sacrifice a creature." */

	vigilance(player, card, event);
	threshold_mod_for_pt_and_abilitie(player, card, event, 3, 3, KEYWORD_TRAMPLE, 0);

	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) && has_threshold(player) ){
		if( event == EVENT_SET_COLOR && affect_me(player, card) ){
			event_result = COLOR_TEST_BLACK;
		}

		upkeep_trigger_ability(player, card, event, player);

		if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to sacrifice.");
			new_sacrifice(player, card, player, SAC_CAUSED | SAC_NO_CANCEL, &test);
		}
	}

	return 0;
}

int card_werebear(int player, int card, event_t event){
	/* CARD_ID_WEREBEAR	5752
	Werebear	|1|G
	Creature - Human Bear Druid 1/1
	|T: Add |G to your mana pool.
	Threshold - ~ gets +3/+3 as long as seven or more cards are in your graveyard. */

	threshold_mod_for_pt_and_abilitie(player, card, event, 3, 3, 0, 0);
	return mana_producing_creature(player, card, event, has_threshold(player) ? 0 : 24, COLOR_GREEN, 1);
}

int card_whipkeeper(int player, int card, event_t event){
	/* CARD_ID_WHIPKEEPER	5753
	Whipkeeper	{2}{R}{R}
	Creature — Dwarf
	{T}: This creature deals damage to target creature equal to the damage already dealt to it this turn. */

	if( ! IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		card_instance_t *instance = get_card_instance(player, card);
		int amount = get_card_instance(instance->targets[0].player, instance->targets[0].card)->damage_on_card;
		damage_target0(player, card, amount);
	}
	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
}

int card_wild_mongrel(int player, int card, event_t event){
	/* CARD_ID_WILD_MONGREL	5755
	Wild Mongrel	|1|G
	Creature - Hound 2/2
	Discard a card: ~ gets +1/+1 and becomes the color of your choice until end of turn. */

	if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
	{
		return generic_shade_amt_can_pump(player, card, 1, 0, MANACOST0, hand_count[player]);
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		change_color(instance->parent_controller, instance->parent_card, instance->parent_controller, instance->parent_card,
					1<<choose_a_color(player, get_deck_color(player, 1-player)),
					CHANGE_COLOR_SET|CHANGE_COLOR_END_AT_EOT|CHANGE_COLOR_NO_SLEIGHT);
		return generic_shade_merge_pt(player, card, event, 0,  MANACOST0, 1, 1);
	}

	return generic_activated_ability(player, card, event, GAA_DISCARD, MANACOST0, 0, NULL, NULL);
}

int card_words_of_wisdom(int player, int card, event_t event){
	/* CARD_ID_WORDS_OF_WISDOM	5757
	Words of Wisdom	|1|U
	Instant
	You draw two cards, then each other player draws a card. */

	if( event == EVENT_RESOLVE_SPELL ){
		draw_cards(player, 2);
		draw_cards(1-player, 1);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_zombie_assassin(int player, int card, event_t event){
	/* CARD_ID_ZOMBIE_ASSASSIN	5758
	Zombie Assassin	{4}{B}
	Creature — Zombie Assassin
	{T}, Exile two cards from your graveyard and this creature: Destroy target nonblack creature. It can't be regenerated. */

	if( !IS_GAA_EVENT(event) ){ return 0; }
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.illegal_color = get_sleighted_color_test(player, card, COLOR_TEST_BLACK);
	int flags = GAA_UNTAPPED | GAA_CAN_TARGET | GAA_RFG_ME;
	if( event == EVENT_CAN_ACTIVATE ){
		return count_graveyard(player) >= 2 && generic_activated_ability(player, card, event, flags, MANACOST0, 0, &td, NULL);
	}
	if( event == EVENT_ACTIVATE ){
		int selected[2];
		if( !odyssey_choose_two_grave_cost(player, -1, selected) ){ return 0; }
		generic_activated_ability(player, card, event, flags, MANACOST0, 0, &td, "TARGET_NONBLACK_CREATURE");
		if( !spell_fizzled ){ for( int i = 0; i < 2; ++i ){ rfg_card_from_grave(player, selected[i]); } }
	}
	if( event == EVENT_RESOLVE_ACTIVATION && valid_target(&td) ){
		card_instance_t *instance = get_card_instance(player, card);
		kill_card(instance->targets[0].player, instance->targets[0].card, KILL_BURY);
	}
	return 0;
}

int card_zombie_cannibal(int player, int card, event_t event){
	/* CARD_ID_ZOMBIE_CANNIBAL	5759
	Zombie Cannibal	{B}
	Creature — Zombie
	Whenever this creature deals combat damage to a player, you may exile target card from that player's graveyard. */

	if( damage_dealt_by_me(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE | DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_TRIGGER_OPTIONAL) ){
		card_instance_t *instance = get_card_instance(player, card);
		int hits[2] = {BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player)};
		instance->targets[1].player = 0;
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ANY, "Select target card to exile.");
		for( int p = 0; p < 2; ++p ){
			while( hits[p]-- > 0 && count_graveyard(p) && !graveyard_has_shroud(p) ){
				if( select_target_from_grave_source(player, card, p, SFG_NO_SPELL_FIZZLED, AI_MAX_VALUE, &test, 0) >= 0 ){
					int selected = validate_target_from_grave_source(player, card, p, 0);
					if( selected >= 0 ){ rfg_card_from_grave(p, selected); }
				}
			}
		}
	}
	return 0;
}

int card_zombie_infestation(int player, int card, event_t event){
	/* Zombie Infestation	|1|B
	 * Enchantment
	 * Discard two cards: Put a 2/2 |Sblack Zombie creature token onto the battlefield. */

	if( event == EVENT_CAN_ACTIVATE && hand_count[player] > 1 ){
		return generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL);
	}

	if(event == EVENT_ACTIVATE ){
		if( charge_mana_for_activated_ability(player, card, MANACOST0) ){
			new_multidiscard(player, 2, 0, player);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance = get_card_instance(player, card);
		generate_token_by_id(instance->parent_controller, instance->parent_card, CARD_ID_ZOMBIE);
	}

	return global_enchantment(player, card, event);
}

int card_zoologist(int player, int card, event_t event){
	/* CARD_ID_ZOOLOGIST	5761
	Zoologist	|3|G
	Creature - Human Druid 1/2
	|3|G, |T: Reveal the top card of your library. If it's a creature card, put it onto the battlefield. Otherwise, put it into your graveyard. */

	if( event == EVENT_RESOLVE_ACTIVATION ){
		int *deck = deck_ptr[player];
		if( deck[0] != -1 ){
			show_deck( player, deck, 1, "Here's the first card of deck", 0, gs_done_008b40e0 );
			if( is_what(-1, deck[0], TYPE_CREATURE) ){
				put_into_play_a_card_from_deck(player, player, 0);
			}
			else{
				mill(player, 1);
			}
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST_XG(3, 1), 0, NULL, NULL);
}
