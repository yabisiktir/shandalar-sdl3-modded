#include "manalink.h"

// Global functions

static const char* not_already_dying(int who_chooses, int player, int card, int source_player, int source_card)
{
	if(get_card_instance(player, card)->kill_code < KILL_BURY){
		return NULL;
	}
	return "already dying";
}

int modular(int player, int card, event_t event, int initial_counters){

	enters_the_battlefield_with_counters(player, card, event, COUNTER_P1_P1, initial_counters);

	if (event == EVENT_ABILITIES && affect_me(player, card) && !is_humiliated(player, card, AL_KEY)){
		set_special_flags(player, card, SF_MODULAR);
	}

	if( this_dies_trigger(player, card, event, 2) ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.preferred_controller = player;
		td.special = TARGET_SPECIAL_NOT_ME | TARGET_SPECIAL_ARTIFACT_CREATURE | TARGET_SPECIAL_EXTRA_FUNCTION;
    td.extra = target_predicate_extra(not_already_dying);

    card_instance_t *instance = get_card_instance(player, card);
		

		if( can_target(&td) && select_target(player, card, &td, "Select target artifact creature", &(instance->targets[0])) ){
			int amount = count_1_1_counters(player, card) + count_cards_by_id(player, CARD_ID_ZABAZ_THE_GLIMMERWASP);
			add_1_1_counters(player, card, instance->targets[0].player, instance->targets[0].card, amount);
		}
	}

	return 0;
}

int echoing_effect(int player, int card, int t_player, int t_card, target_definition_t *td, int effect){
	int marked[2][151] = {{0}};
	int result = 0;
	if( get_card_name(t_player, t_card) != -1 ){
		CYCLE_ALL_CARDS(p, c,{
								if( in_play(p, c) && is_what(p, c, td->required_type) && has_same_name(t_player, t_card, p, c) ){
									marked[p][c] = 1;
								}
							};

		);
	}
	else{
		//Targeting a card with no name (a face-down creature, maybe)
		marked[t_player][t_card] = 1;
	}

	APNAP(p,{
				int c;
				for(c=150; c>-1; c--){
					if( marked[p][c] ){
						result+=action_on_card(player, card, p, c, effect);
					}
				}
			}
	);

	return result;
}

int echoing_spell(int player, int card, event_t event, target_definition_t *td, const char *prompt, int effect){

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(td) ){
			card_instance_t *instance = get_card_instance(player, card);
			echoing_effect(player, card, instance->targets[0].player, instance->targets[0].card, td, effect);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, td, prompt, 1, NULL);
}

int echoing_pump(int player, int card, event_t event, int p_plus, int t_plus){
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	if( p_plus > 0 ){
		td.preferred_controller = player;
	}

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			if( get_card_name(instance->targets[0].player, instance->targets[0].card) != -1 ){
				APNAP(p,{
							int c = active_cards_count[p]-1;
							while( c > -1 ){
								if( in_play(p, c) && is_what(p, c, TYPE_CREATURE) &&
									has_same_name(instance->targets[0].player, instance->targets[0].card, p, c) )
								{
									pump_until_eot(player, card, p, c, p_plus, t_plus);
								}
								c--;
							};
						};
				);
			}
			else{ //Targeting a creature with no name (a face-down creature, maybe)
				pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, p_plus, t_plus);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

// Cards

int card_ageless_entity(int player, int card, event_t event){
	/* CARD_ID_AGELESS_ENTITY	6842
	 * Ageless Entity	|3|G|G
	 * Creature - Elemental 4/4
	 * Whenever you gain life, put that many +1/+1 counters on ~. */
	int amount;
	if( (amount = trigger_gain_life(player, card, event, player, RESOLVE_TRIGGER_MANDATORY)) && in_play(player, card) ){
		add_1_1_counters(player, card, player, card, amount);
	}
	return 0;
}

int card_angels_feather2(int player, int card, event_t event){
	/* CARD_ID_ANGELS_FEATHER	1733
	Angel's Feather	|2
	Artifact
	Whenever a player casts a |Swhite spell, you may gain 1 life. */

	return lifegaining_charm(player, card, event, 2, COLOR_TEST_WHITE, 1+duh_mode(player), 0);
}

int card_arcbound_bruiser(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_BRUISER	6844
	Arcbound Bruiser	|5
	Artifact Creature - Golem 0/0
	Modular 3 (This enters the battlefield with three +1/+1 counters on it. When it dies, you may put its +1/+1 counters on target artifact creature.) */

  return modular(player, card, event, 3);
}

int card_arcbound_crusher(int player, int card, event_t event)
{
	  /* Arcbound Crusher	|4
	   * Artifact Creature - Juggernaut 0/0
	   * Trample
	   * Whenever another artifact enters the battlefield, put a +1/+1 counter on ~.
	   * Modular 1 */

	if (trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card))
	{
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);
		test.not_me = 1;

		etb_ability_global(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}

	if( event == EVENT_ETB_ABILITY ){
		add_1_1_counter(player, card, player, card);
	}

	return modular(player, card, event, 1);
}

int card_arcbound_fiend(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_FIEND	6846
	Arcbound Fiend	|6
	Artifact Creature - Horror 0/0
	Fear (This creature can't be blocked except by artifact creatures and/or black creatures.)
	At the beginning of your upkeep, you may move a +1/+1 counter from target creature onto ~.
	Modular 3 (This enters the battlefield with three +1/+1 counters on it. When it dies, you may put its +1/+1 counters on target artifact creature.) */

    fear(player, card, event);
	upkeep_trigger_ability_mode(player, card, event, player, RESOLVE_TRIGGER_AI(player));

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		target_definition_t td;
	    default_target_definition(player, card, &td, TYPE_CREATURE);

        if (IS_AI(player)){
		     td.special = TARGET_SPECIAL_REQUIRES_COUNTER | TARGET_SPECIAL_NOT_ME;
		     td.extra = COUNTER_P1_P1;
	    }
		card_instance_t* instance = get_card_instance(player, card);
		if(can_target(&td) && pick_target(&td, "TARGET_CREATURE")){
		    move_counters(player, card, player, card, instance->targets[0].player, instance->targets[0].card, COUNTER_P1_P1, 1);
		}
	}

  return modular(player, card, event, 3);
}

int card_arcbound_lancer(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_LANCER	6848
	Arcbound Lancer	|7
	Artifact Creature - Beast 0/0
	First strike
	Modular 4 (This enters the battlefield with four +1/+1 counters on it. When it dies, you may put its +1/+1 counters on target artifact creature.) */

  return modular(player, card, event, 4);
}
int card_arcbound_worker(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_WORKER	6854
	Arcbound Worker	|1
	Artifact Creature - Construct 0/0
	Modular 1 (This enters the battlefield with a +1/+1 counter on it. When it dies, you may put its +1/+1 counters on target artifact creature.)*/

	return modular(player, card, event, 1);
}

int card_arcbound_hybrid(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_HYBRID	6847
	Arcbound Hybrid	|4
	Artifact Creature - Beast 0/0
	Haste
	Modular 2 (This enters the battlefield with two +1/+1 counters on it. When it dies, you may put its +1/+1 counters on target artifact creature.)*/

	haste(player, card, event);
	return modular(player, card, event, 2);
}

int card_arcbound_overseer(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_OVERSEER	6849
	Arcbound Overseer	|8
	Artifact Creature - Golem 0/0
	At the beginning of your upkeep, put a +1/+1 counter on each creature with modular you control.
	Modular 6 (This enters the battlefield with six +1/+1 counters on it. When it dies, you may put its +1/+1 counters on target artifact creature.)*/

	upkeep_trigger_ability(player, card, event, player);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		int count = active_cards_count[player]-1;
		while( count > -1 ){
				if( in_play(player, count) && is_what(player, count, TYPE_CREATURE) && is_what(player, count, TYPE_ARTIFACT) ){
					if( check_special_flags(player, count, SF_MODULAR) ){
						add_1_1_counter(player, card, player, count);
					}
				}
				count--;
		}
	}

	return modular(player, card, event, 6);
}

int card_arcbound_ravager(int player, int card, event_t event){
	/* Arcbound Ravager	|2
	 * Artifact Creature - Beast 0/0
	 * Sacrifice an artifact: Put a +1/+1 counter on ~.
	 * Modular 1 */
	modular(player, card, event, 1);
	return generic_husk(player, card, event, TYPE_ARTIFACT, 101, 1, 0, 0);
}

int card_arcbound_reclaimer(int player, int card, event_t event){
	/* CARD_ID_ARCBOUND_RECLAIMER	6851
	Arcbound Reclaimer	|4
	Artifact Creature - Golem 0/0
	Remove a +1/+1 counter from ~: Put target artifact card from your graveyard on top of your library.
	Modular 2 */

	if( IS_GAA_EVENT(event) ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);

		if( event == EVENT_RESOLVE_ACTIVATION ){
			int selected = validate_target_from_grave_source(player, card, player, 0);
			if( selected != -1 ){
				from_graveyard_to_deck(player, selected, 1);
			}
		}
		return generic_activated_ability_with_target_in_grave(player, card, event, 0, MANACOST0, GVC_COUNTER(COUNTER_P1_P1), NULL, NULL,
																0, &test, GS_GRAVE_RECYCLER);
	}

	return modular(player, card, event, 2);
}

int card_arcbound_slith(int player, int card, event_t event){
	/*
	Arcbound Slith |2
	Artifact Creature - Slith 0/0
	Whenever ~ deals combat damage to a player, put a +1/+1 counter on it.
	Modular 1 (This enters the battlefield with a +1/+1 counter on it. When it dies, you may put its +1/+1 counters on target artifact creature.)
	*/
	int result = whenever_i_deal_damage_to_a_player(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE);
	if( result ){
		int amount = BYTE0(result) + BYTE1(result);
		add_1_1_counters(player, card, player, card, amount);
	}
	return modular(player, card, event, 1);
}

// Arcbound Stinger -> Arcbound Worker

int card_aether_snap(int player, int card, event_t event){

	/* AEther Snap	|3|B|B
	 * Sorcery
	 * Remove all counters from all permanents and exile all tokens. */

	if( event == EVENT_RESOLVE_SPELL ){
		int marked[2][151] = {{0}};
		CYCLE_ALL_CARDS(p, c,{
								if( in_play(p, c) && is_what(p, c, TYPE_PERMANENT) ){
									if( count_counters(p, c, COUNTER_invalid) ){
										marked[p][c] = 1;
									}
									if( is_token(p, c) ){
										marked[p][c] |= 2;
									}
								}
							};

		);
		APNAP(p,{
					int c;
					for(c=150; c>-1; c--){
						if( marked[p][c] & 1 ){
							remove_all_counters(player, card, p, c, -1);
						}
						if( marked[p][c] & 2 ){
							kill_card(p, c, KILL_EXILE);
						}
					}
				}
		);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_auriok_glaivemaster(int player, int card, event_t event){
	/* CARD_ID_AURIOK_GLAIVEMASTER	6857
	Auriok Glaivemaster	|W
	Creature - Human Soldier 1/1
	As long as ~ is equipped, it gets +1/+1 and has first strike. */

	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		if( (event == EVENT_ABILITIES || event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(player, card) &&
			equipments_attached_to_me(player, card, EATM_CHECK)
		  ){
			if( event == EVENT_POWER || event == EVENT_TOUGHNESS ){
				event_result++;
			}
			if( event == EVENT_ABILITIES ){
				event_result |= KEYWORD_FIRST_STRIKE;
			}
		}
	}

	return 0;
}

int card_barbed_lighting(int player, int card, event_t event){
	/* Barbed Lightning	|2|R	0x20055d4
	 * Instant
	 * Choose one -
	 * * ~ deals 3 damage to target creature.
	 * * ~ deals 3 damage to target player or planeswalker.
	 * Entwine |2 */
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);

	target_definition_t td2;
	default_target_definition(player, card, &td2, TARGET_TYPE_PLANESWALKER);
	td2.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_DAMAGE_CREATURE = 1,
		CHOICE_DAMAGE_PLAYER,
		CHOICE_ENTWINE
	};

	if( event == EVENT_CAN_CAST ){
		if( generic_spell(player, card, event, GS_CAN_TARGET, &td, NULL, 1, NULL) ){
			return 1;
		}
		return generic_spell(player, card, event, GS_CAN_TARGET, &td2, NULL, 1, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			instance->info_slot = 0;
			int abils[4] = {
				            0,
							generic_spell(player, card, EVENT_CAN_CAST, GS_CAN_TARGET, &td, NULL, 1, NULL),
							generic_spell(player, card, EVENT_CAN_CAST, GS_CAN_TARGET, &td2, NULL, 1, NULL),
							has_mana(player, COLOR_ANY, 2) && (generic_spell(player, card, EVENT_CAN_CAST, GS_CAN_TARGET, &td, NULL, 1, NULL) &&
							generic_spell(player, card, EVENT_CAN_CAST, GS_CAN_TARGET, &td2, NULL, 1, NULL))
			};
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Damage creature",	abils[1], 5,
								"Damage player",	abils[2], life[1-player] <=6 ? 10 : 1,
								"Entwine",			abils[3] , 15);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			if( choice == CHOICE_ENTWINE ){
				charge_mana(player, COLOR_ANY, 2);
				if( spell_fizzled == 1 ){
					return 0;
				}
			}
		}
		int base_target = 0;
		if( instance->info_slot & CHOICE_DAMAGE_CREATURE ){
			if( pick_target(&td, "TARGET_CREATURE") ){
				base_target++;
			}
		}
		if( instance->info_slot & CHOICE_DAMAGE_PLAYER ){
			new_pick_target(&td2, "TARGET_PLAYER_OR_PLANESWALKER", base_target, 1);
		}
	}

	if(event == EVENT_RESOLVE_SPELL ){
		if( instance->info_slot == CHOICE_ENTWINE ){
			if( validate_target(player, card, &td, 0) ){
				damage_target0(player, card, 3);
			}
			if( validate_target(player, card, &td2, 1) ){
				damage_creature(instance->targets[1].player, instance->targets[1].card, 3, player, card);
			}
		}
		else{
			if( (instance->info_slot & CHOICE_DAMAGE_CREATURE) && validate_target(player, card, &td, 0) ){
				damage_target0(player, card, 3);
			}
			if( (instance->info_slot & CHOICE_DAMAGE_PLAYER) && validate_target(player, card, &td2, 0) ){
				damage_target0(player, card, 3);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_blinkmoth_nexus(int player, int card, event_t event){
	/* CARD_ID_BLINKMOTH_NEXUS	6860
	Blinkmoth Nexus	""
	Land
	|T: Add |C to your mana pool.
	|1: ~ becomes a 1/1 Blinkmoth artifact creature with flying until end of turn. It's still a land.
	|1, |T: Target Blinkmoth creature gets +1/+1 until end of turn. */

	// Used externally
	card_instance_t *instance = get_card_instance(player, card);

	double_faced_card(player, card, event);

	if (event == EVENT_COUNT_MANA && affect_me(player, card)){
		if (!is_tapped(player, card) && !is_animated_and_sick(player, card) && instance->targets[1].player != 66){
			return mana_producer(player, card, event);
		}
	} else if (event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE || event == EVENT_RESOLVE_ACTIVATION){
		if (event == EVENT_CAN_ACTIVATE && instance->targets[1].player == 66){
			return 0;
		}
		if (paying_mana()){
			return mana_producer(player, card, event);
		}

		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.preferred_controller = player;
		td.required_subtype = SUBTYPE_BLINKMOTH;

		int can_generate_mana = (!is_tapped(player, card) && !is_animated_and_sick(player, card)
								 && instance->targets[1].player != 66 && can_produce_mana(player, card));
		int ai_priority_generate_mana = -1;

		// The computer does not pay with this land (below), so its mana must not count either, or it tries forever.
		int can_animate = can_use_activated_abilities(player, card) &&
						  has_mana_for_activated_ability(player, card, MANACOST_X(1 + (player == AI && can_generate_mana)));
		int ai_priority_animate = (is_what(player, card, TYPE_CREATURE)
								   || (current_turn == player && current_phase > PHASE_MAIN1)
								   || (current_turn != player && current_phase != PHASE_BEFORE_BLOCKING)) ? 0 : 2;

		int can_pump = (can_use_activated_abilities(player, card) && has_mana_for_activated_ability(player, card, MANACOST_X(2))
						&& !is_tapped(player, card) && !is_animated_and_sick(player, card) && can_target(&td));
		int ai_priority_pump = current_phase == PHASE_AFTER_BLOCKING ? 3 : 1;

		int choice = DIALOG(player, card, event,
							"Generate mana", can_generate_mana, ai_priority_generate_mana,
							"Animate", can_animate, ai_priority_animate,
							"Pump a Blinkmoth", can_pump, ai_priority_pump);

		if (event == EVENT_CAN_ACTIVATE){
			return choice;
		} else if (event == EVENT_ACTIVATE){
			if (choice == 1){
				return mana_producer(player, card, event);
			} else if (choice == 2){
				if (player == AI){
					instance->targets[1].player = 66;
				}
				charge_mana_for_activated_ability(player, card, MANACOST_X(1));
				instance->targets[1].player = 0;
			} else if (choice == 3){
				instance->targets[1].player = 66;
				instance->number_of_targets = 0;
				if (charge_mana_for_activated_ability(player, card, MANACOST_X(1)) && pick_target(&td, "TARGET_CREATURE")){
					tap_card(player, card);
				}
				instance->targets[1].player = 0;
			}
		} else {	// event == EVENT_RESOLVE_ACTIVATION
			if (choice == 2 && instance->targets[13].player == instance->targets[13].card){
				land_animation(player, instance->parent_card);
			} else if (choice == 3 && valid_target(&td)){
				pump_until_eot(player, instance->parent_card, instance->targets[0].player, instance->targets[0].card, 1, 1);
			}
		}
	} else {
		return mana_producer(player, card, event);
	}
	return 0;
}

int card_blinkmoth_nexus_animated(int player, int card, event_t event){
	/* CARD_ID_BLINKMOTH	6861
	Blinkmoth	""(token)
	Land Artifact Creature - Blinkmoth 1/1
	~ becomes a 1/1 ~ artifact creature with flying until end of turn. It's still a land.
	|T: Add |C to your mana pool.
	|1, |T: Target ~ creature gets +1/+1 until end of turn. */

	card_instance_t *instance = get_card_instance(player, card);
	if( eot_trigger(player, card, event ) ){
		land_animation(player, card);
	}
	else if( event == EVENT_SET_COLOR && affect_me(player, card) ){
			event_result = cards_data[ instance->internal_card_id ].color ;
	}
	return card_blinkmoth_nexus(player, card, event);
}

int card_carry_away(int player, int card, event_t event){
	/*
	Carry Away English
	Enchantment - Aura, UU (2)
	Enchant Equipment
	When ~ enters the battlefield, unattach enchanted Equipment.
	You control enchanted Equipment.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		card_instance_t *instance = get_card_instance( player, card);
		unattach(instance->damage_target_player, instance->damage_target_card);
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);
	td.required_subtype = SUBTYPE_EQUIPMENT;

	return generic_stealing_aura(player, card, event, &td, "TARGET_EQUIPMENT");
}

int card_chimeric_egg(int player, int card, event_t event){
	/* Chimeric Egg	|3
	 * Artifact
	 * Whenever an opponent casts a nonartifact spell, put a charge counter on ~.
	 * Remove three charge counters from ~: ~ becomes a 6/6 Construct artifact creature with trample until end of turn. */

	if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);
		test.type_flag = DOESNT_MATCH;

		sp_ability_trigger(1-player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ANY, &test, player, card);	

		if( event == EVENT_SP_ABILITY ){ 
			add_counter(player, card, player, card, COUNTER_CHARGE);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t *instance= get_card_instance(player, card);
		int pp = instance->parent_controller, pc = instance->parent_card;
		card_instance_t *parent = get_card_instance(pp, pc);
		int legacy = artifact_animation(pp, pc, pp, pc, 1, 6, 6, KEYWORD_TRAMPLE, 0);
		get_card_instance(player, legacy)->targets[9].card = SUBTYPE_CONSTRUCT;
		parent->targets[1].player = 0;
	}

	return generic_activated_ability(player, card, event, GAA_TYPE_CHANGE, MANACOST0, GVC_COUNTERS(COUNTER_CHARGE, 3), NULL, NULL);
}

int card_chittering_rats(int player, int card, event_t event){
	/* CARD_ID_CHITTERING_RATS	6865
	Chittering Rats	|1|B|B
	Creature - Rat 2/2
	When ~ enters the battlefield, target opponent puts a card from his or her hand on top of his or her library. */

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.zone = TARGET_ZONE_PLAYERS;

		if( would_validate_arbitrary_target(&td, 1-player, -1)  ){
			test_definition_t this_test;
			default_test_definition(&this_test, TYPE_ANY);

			ec_definition_t this_definition;
			default_ec_definition(1-player, 1-player, &this_definition);
			this_definition.ai_selection_mode = AI_MIN_CMC;
			this_definition.effect = EC_PUT_ON_TOP;
			new_effect_coercion(&this_definition, &this_test);
		}
	}

	return 0;
}

int card_chromescale_drake(int player, int card, event_t event){
	/* CARD_ID_CHROMESCALE_DRAKE	6866
	Chromescale Drake	|6|U|U|U
	Creature - Drake 3/4
	Affinity for artifacts (This spell costs |1 less to cast for each artifact you control.)
	Flying
	When ~ enters the battlefield, reveal the top three cards of your library.
	Put all artifact cards revealed this way into your hand and the rest into your graveyard. */

	affinity(player, card, event, TYPE_ARTIFACT, -1);

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		int *deck = deck_ptr[player];
		int amount = 3;
		if( count_deck(player) < amount ){
			amount = count_deck(player);
		}
		if( amount > 0 ){
			show_deck( HUMAN, deck, amount, "Here's the first 3 card of deck", 0, str_Done );
			int i;
			for(i=0; i<amount; i++){
				if( is_what(-1, deck[0], TYPE_ARTIFACT) ){
					add_card_to_hand(player, deck[0]);
					remove_card_from_deck(player, 0);
				}
				else{
					mill(player, 1);
				}
			}
		}
	}
	return 0;
}

static const char* target_must_natively_use_charge_counters(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
  return get_counter_type_by_id(get_id(player, card)) == COUNTER_CHARGE ? NULL : "must use charge counters";
}

int card_coretapper(int player, int card, event_t event)
{
  /* Coretapper	|2
   * Artifact Creature - Myr 1/1
   * |T: Put a charge counter on target artifact.
   * Sacrifice ~: Put two charge counters on target artifact. */

  if (IS_ACTIVATING(event))
	{
	  if (event == EVENT_CAN_ACTIVATE && !can_use_activated_abilities(player, card))
		return 0;

	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_ARTIFACT);
	  td.preferred_controller = player;
	  if (IS_AI(player))
		{
		  td.extra = target_predicate_extra(target_must_natively_use_charge_counters);
		  td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
		}

	  target_definition_t td_sac = td;	// struct copy
	  td_sac.special |= TARGET_SPECIAL_NOT_ME;

	  enum
	  {
		CHOICE_TAP = 1,
		CHOICE_SAC
	  } choice = DIALOG(player, card, event,
						"Tap for 1 charge counter", 1, 3, DLG_MANA(MANACOST0), DLG_TAP, DLG_TARGET(&td, "TARGET_ARTIFACT"),
						"Sacrifice for 2 charge counters", can_sacrifice_this_as_cost(player, card), 1, DLG_MANA(MANACOST0), DLG_TARGET(&td, "TARGET_ARTIFACT"));

	  if (event == EVENT_CAN_ACTIVATE)
		return choice;
	  else if (event == EVENT_ACTIVATE)
		switch (choice)
		  {
			case CHOICE_TAP:
			  if (current_turn == 1-player && current_phase == PHASE_DISCARD)
				ai_modifier += 256;
			  break;

			case CHOICE_SAC:
			  ai_modifier -= 128;
			  kill_card(player, card, KILL_SACRIFICE);
			  break;
		  }
	  else	// EVENT_RESOLVE_ACTIVATION
		{
		  card_instance_t* instance = get_card_instance(player, card);
		  add_counters(player, card, instance->targets[0].player, instance->targets[0].card, COUNTER_CHARGE, choice == CHOICE_TAP ? 1 : 2);
		}
	}

  return 0;
}

int card_darksteel_citadel(int player, int card, event_t event)
{
  // 0x1204026

  /* Darksteel Citadel	""
   * Artifact Land
   * ~ is indestructible.
   * |T: Add |1 to your mana pool. */

  indestructible(player, card, event);
  return plain_mana_producer(player, card, event);
}

int card_darksteel_colossus(int player, int card, event_t event)
{
  /* Darksteel Colossus	|11
   * Artifact Creature - Golem 11/11
   * Trample
   * ~ is indestructible.
   * If ~ would be put into a graveyard from anywhere, reveal ~ and shuffle it into its owner's library instead. */

  // Last ability handled in special_mill() and raw_put_iid_on_top_of_graveyard_with_triggers().

  indestructible(player, card, event);
  return 0;
}

int card_darksteel_forge(int player, int card, event_t event)
{
  /* Darksteel Forge	|9
   * Artifact
   * Artifacts you control are indestructible. */

  if (event == EVENT_ABILITIES && affected_card_controller == player && is_what(affected_card_controller, affected_card, TYPE_ARTIFACT)
	  && in_play(player, card) && !is_humiliated(player, card, AL_STATIC))
	indestructible(affected_card_controller, affected_card, event);

  return 0;
}

int card_darksteel_ingot(int player, int card, event_t event)
{
	/* CARD_ID_DARKSTEEL_INGOT	1561
	Darksteel Ingot	|3
	Artifact
	Indestructible
	|T: Add one mana of any color to your mana pool. */

  // 0x1202996
  indestructible(player, card, event);
  return artifact_mana_all_one_color(player, card, event, 1, 0);
}

int card_darksteel_pendant(int player, int card, event_t event){
	/* CARD_ID_DARKSTEEL_PENDANT	6874
	Darksteel Pendant	|2
	Artifact
	Indestructible (Effects that say "destroy" don't destroy this artifact.)
	|1, |T: Scry 1. (Look at the top card of your library. You may put that card on the bottom of your library.) */

	indestructible(player, card, event);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		scry(player, 1);
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_NONSICK, MANACOST_X(1), 0, NULL, NULL);
}

int card_darksteel_reactor(int player, int card, event_t event){

	/* Darksteel Reactor	|4
	 * Artifact
	 * ~ is indestructible.
	 * At the beginning of your upkeep, you may put a charge counter on ~.
	 * When ~ has twenty or more charge counters on it, you win the game. */

	indestructible(player, card, event);

	upkeep_trigger_ability_mode(player, card, event, player, RESOLVE_TRIGGER_DUH);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		add_counter(player, card, player, card, COUNTER_CHARGE);
	}

	if (event == EVENT_STATIC_EFFECTS && count_counters(player, card, COUNTER_CHARGE) >= 20 && ! is_humiliated(player, card, AL_STATIC)){
		lose_the_game(1-player);
	}

	return 0;
}

int card_death_cloud(int player, int card, event_t event){
	/* CARD_ID_DEATH_CLOUD	6876
	Death Cloud	|X|B|B|B
	Sorcery
	Each player loses X life, discards X cards, sacrifices X creatures, then sacrifices X lands. */

	if( event == EVENT_RESOLVE_SPELL ){
		int amount = get_card_instance(player, card)->info_slot;
		APNAP(p,{
					lose_life(p, amount);
					new_multidiscard(p, amount, 0, player);

					test_definition_t test;
					new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to sacrifice.");
					test.qty = amount;
					new_sacrifice(player, card, p, SAC_NO_CANCEL | SAC_CAUSED, &test);

					new_default_test_definition(&test, TYPE_LAND, "Select a land to sacrifice.");
					test.qty = amount;
					new_sacrifice(player, card, p, SAC_NO_CANCEL | SAC_CAUSED, &test);
				};
		);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
}

int card_demons_horn2(int player, int card, event_t event){
	/* CARD_ID_DEMONS_HORN	1735
	Demon's Horn	|2
	Artifact
	Whenever a player casts a |Sblack spell, you may gain 1 life. */

	return lifegaining_charm(player, card, event, 2, COLOR_TEST_BLACK, 1+duh_mode(player), 0);
}

int card_dismantle(int player, int card, event_t event){
	/* Dismantle	|2|R
	 * Sorcery
	 * Destroy target artifact. If that artifact had counters on it, put that many +1/+1 counters or charge counters
	 * on an artifact you control. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);
	td.preferred_controller = ANYBODY;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ARTIFACT", 1, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ARTIFACT", 1, NULL);
		if( spell_fizzled != 1 ){
			int t_player = instance->targets[0].player;
			int t_card = instance->targets[0].card;
			if( t_player == player ){
				if( get_id(t_player, t_card) == CARD_ID_DARKSTEEL_REACTOR ){
					ai_modifier += count_counters(t_player, t_card, COUNTER_invalid)*5;
				}
				else{
					ai_modifier -= 25;
				}
			}
			else{
				if( get_id(t_player, t_card) == CARD_ID_DARKSTEEL_REACTOR ){
					target_definition_t td2;
					default_target_definition(player, card, &td2, TYPE_ARTIFACT);
					td2.allowed_controller = td2.preferred_controller = player;
					if( can_target(&td2) ){
						ai_modifier += count_counters(t_player, t_card, COUNTER_invalid)*5;
					}
					else{
						ai_modifier -= 25;
					}
				}
				else{
					ai_modifier += 10;
				}
			}
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){

			int cplus = count_counters(instance->targets[0].player, instance->targets[0].card, -1);

			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);

			td.allowed_controller = player;
			td.preferred_controller = player;
			td.allow_cancel = 0;

			if( cplus > 0 && can_target(&td) ){
				int ai_choice = 0;
				if (IS_AI(player)){
					// If can target an artifact creature, choose +1/+1 counters.
					td.special = TARGET_SPECIAL_ARTIFACT_CREATURE;

					if (!can_target(&td)){
						ai_choice = 1;

						// If can target an artifact that uses charge counters, pick it
						td.extra = target_predicate_extra(target_must_natively_use_charge_counters);
						td.special = TARGET_SPECIAL_EXTRA_FUNCTION;

						if (!can_target(&td)){
							// Otherwise, any artifact
							td.extra = 0;
							td.special = 0;
						}
					}
				}
				int choice = do_dialog(player, player, card, -1, -1, " Add +1/+1 counters\n Add charge counters", ai_choice);
				pick_target(&td, "TARGET_ARTIFACT");
				if( choice == 0 ){
					add_1_1_counters(player, card, instance->targets[0].player, instance->targets[0].card, cplus);
				}
				else{
					add_counters(player, card, instance->targets[0].player, instance->targets[0].card, COUNTER_CHARGE, cplus);
				}
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ARTIFACT", 1, NULL);
}

int card_dragons_claw2(int player, int card, event_t event){
	/* CARD_ID_DRAGONS_CLAW	1736
	Dragon's Claw	|2
	Artifact
	Whenever a player casts a |Sred spell, you may gain 1 life. */

	return lifegaining_charm(player, card, event, 2, COLOR_TEST_RED, 1+duh_mode(player), 0);
}

int card_dross_golem(int player, int card, event_t event){
	/* CARD_ID_DROSS_GOLEM	6881
	Dross Golem	|5
	Artifact Creature - Golem 3/2
	Affinity for |H1Swamps (This spell costs |1 less to cast for each |H2Swamp you control.)
	Fear (This creature can't be blocked except by artifact creatures and/or black creatures.) */

	affinity(player, card, event, TYPE_LAND, SUBTYPE_SWAMP);

	fear(player, card, event);

	return 0;
}

int card_eater_of_days(int player, int card, event_t event){
	/* CARD_ID_EATER_OF_DAYS	6882
	Eater of Days	|4
	Artifact Creature - Leviathan 9/8
	Flying, trample
	When ~ enters the battlefield, you skip your next two turns. */

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		skip_next_turn(player, card, player);
		skip_next_turn(player, card, player);
	}

	return 0;
}

int card_echoing_calm(int player, int card, event_t event){
	/* CARD_ID_ECHOING_CALM	6883
	Echoing Calm	|1|W
	Instant
	Destroy target enchantment and all other enchantments with the same name as that enchantment. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ENCHANTMENT);

	return echoing_spell(player, card, event, &td, "TARGET_ENCHANTMENT", KILL_DESTROY);
}

int card_echoing_courage(int player, int card, event_t event){
	/* CARD_ID_ECHOING_COURAGE	6884
	Echoing Courage	|1|G
	Instant
	Target creature and all other creatures with the same name as that creature get +2/+2 until end of turn. */

	return echoing_pump(player, card, event, 2, 2);
}

int card_echoing_decay(int player, int card, event_t event){
	/* CARD_ID_ECHOING_DECAY	6885
	Echoing Decay	|1|B
	Instant
	Target creature and all other creatures with the same name as that creature get -2/-2 until end of turn. */

	return echoing_pump(player, card, event, -2, -2);
}

int card_echoing_ruin(int player, int card, event_t event){
	/* CARD_ID_ECHOING_RUIN	6886
	Echoing Ruin	|1|R
	Sorcery
	Destroy target artifact and all other artifacts with the same name as that artifact. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);

	return echoing_spell(player, card, event, &td, "TARGET_ARTIFACT", KILL_DESTROY);
}

int card_echoing_truth(int player, int card, event_t event){
	/* CARD_ID_ECHOING_TRUTH	6887
	Echoing Truth	|1|U
	Instant
	Return target nonland permanent and all other permanents with the same name as that permanent to their owners' hands. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.illegal_type = TYPE_LAND;

	if( event == EVENT_CAN_CAST || (event == EVENT_CAST_SPELL && affect_me(player, card)) ){
		return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td, "Select target nonland permanent.", 1, NULL);
	}

	if( event == EVENT_RESOLVE_SPELL ){
		return echoing_spell(player, card, event, &td, NULL, ACT_BOUNCE);
	}

	return 0;
}

int card_essence_drain(int player, int card, event_t event){
	/* Dark Nourishment	|4|B	0x2006768
	 * Instant
	 * ~ deals 3 damage to any target. You gain 3 life. */
	/* Essence Drain	|4|B	0x2006768
	 * Sorcery
	 * ~ deals 3 damage to any target and you gain 3 life. */
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			damage_target0(player, card, 3);
			gain_life(player, 3);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ANY", 1, NULL);
}


int card_fangren_firstborn(int player, int card, event_t event)
{
  /* Fangren Firstborn	|1|G|G|G
   * Creature - Beast 4/2
   * Whenever ~ attacks, put a +1/+1 counter on each attacking creature. */

	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_CREATURE, "");
	  test.state = STATE_ATTACKING;
	  new_manipulate_all(player, card, player, &test, ACT_ADD_COUNTERS(COUNTER_P1_P1, 1));
	}

  return 0;
}

int card_flamebreak(int player, int card, event_t event)
{
	/* CARD_ID_FLAMEBREAK	6892
	Flamebreak	|R|R|R
	Sorcery
	~ deals 3 damage to each creature without flying and each player. Creatures dealt damage this way can't be regenerated this turn. */

	if (event == EVENT_RESOLVE_SPELL){
	  test_definition_t test;
	  new_default_test_definition(&test, TYPE_CREATURE, "");
	  test.keyword = KEYWORD_FLYING;
	  test.keyword_flag = DOESNT_MATCH;
	  new_damage_all(player, card, ANYBODY, 3, NDA_PLAYER_TOO|NDA_CANT_REGENERATE_IF_DEALT_DAMAGE_THIS_WAY, &test);

	  kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_furnace_dragon(int player, int card, event_t event){
	/* CARD_ID_FURNACE_DRAGON	6893
	Furnace Dragon	|6|R|R|R
	Creature - Dragon 5/5
	Affinity for artifacts (This spell costs |1 less to cast for each artifact you control.)
	Flying
	When ~ enters the battlefield, if you cast it from your hand, exile all artifacts. */

	affinity(player, card, event, TYPE_ARTIFACT, -1);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		get_card_instance(player, card)->info_slot = not_played_from_hand(player, card);
	}

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		if( get_card_instance(player, card)->info_slot != 1 ){
			test_definition_t test;
			default_test_definition(&test, TYPE_ARTIFACT);
			new_manipulate_all(player, card, 2, &test, ACT_KILL_EXILE);
		}
	}

	return 0;
}

int card_gemini_engine(int player, int card, event_t event){
	/* CARD_ID_GEMINI_ENGINE	6894
	Gemini Engine	|6
	Artifact Creature - Construct 3/4
	Whenever ~ attacks, create a colorless Construct artifact creature token named Twin that's attacking.
	Its power is equal to ~'s power and its toughness is equal to ~'s toughness. Sacrifice the token at end of combat. */

	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_TWIN, &token);
		token.pow = get_power(player, card);
		token.tou = get_toughness(player, card);
		token.action = TOKEN_ACTION_ATTACKING;
		token.legacy = 1;
		token.special_code_for_legacy = sacrifice_at_end_of_combat;
		generate_token(&token);
	}

	return 0;
}

int card_genesis_chamber(int player, int card, event_t event){
	/* Genesis Chamber	|2
	 * Artifact
	 * Whenever a nontoken creature enters the battlefield, if ~ is untapped, that creature's controller puts a
	 * 1/1 colorless Myr artifact creature token onto the battlefield. */

	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) ){
		if( ! is_tapped(player, card) ){
			test_definition_t test;
			default_test_definition(&test, TYPE_CREATURE);
			test.type_flag = F1_NO_TOKEN;

			etb_ability_global(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
		}
	}

	if( event == EVENT_ETB_ABILITY ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_MYR, &token);
		token.t_player = trigger_cause_controller;
		generate_token(&token);
	}

	return 0;
}

int card_geths_grimoire(int player, int card, event_t event){
	/* CARD_ID_GETHS_GRIMOIRE	6896
	Geth's Grimoire	|4
	Artifact
	Whenever an opponent discards a card, you may draw a card. */

	if( ! is_humiliated(player, card, AL_TRIG) && discard_trigger(player, card, event, 1-player, RESOLVE_TRIGGER_AI(player), 0) ){
		draw_cards(player, 1);
	}

	return 0;
}

int card_greater_harvester(int player, int card, event_t event){
	/*
	Greater Harvester |2|B|B|B
	Creature - Horror 5/6
	At the beginning of your upkeep, sacrifice a permanent.
	Whenever ~ deals combat damage to a player, that player sacrifices two permanents.
	*/
	upkeep_trigger_ability(player, card, event, player);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_PERMANENT, "Select a permanent to sacrifice.");
		new_sacrifice(player, card, player, SAC_NO_CANCEL | SAC_CAUSED, &test);
	}

	if (damage_dealt_by_me(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | DDBM_MUST_BE_COMBAT_DAMAGE))
	{
		test_definition_t test;
		new_default_test_definition(&test, TYPE_PERMANENT, "Select a permanent to sacrifice.");
        test.qty = 2;

		card_instance_t* instance = get_card_instance(player, card);
		int times_damaged[2] = {BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player)};
		instance->targets[1].player = 0;
		APNAP(p,{
					if( times_damaged[p] ){
						new_sacrifice(player, card, p, SAC_NO_CANCEL | SAC_CAUSED, &test);
					}
				}
		);
	}

	return 0;
}

static const char* damage_from_spell(int who_chooses, int player, int card, int unused_source_player, int unused_source_card){
	card_instance_t *instance = get_card_instance(player, card);
	if( instance->internal_card_id == damage_card ){
		if( is_what(instance->damage_source_player, instance->damage_source_card, TYPE_SPELL) &&
			! is_what(instance->damage_source_player, instance->damage_source_card, TYPE_PERMANENT)
		  ){
			return NULL;
		}
	}

	return "must be damage dealt by a Spell card.";
}

int card_hallow2(int player, int card, event_t event){
/* CARD_ID_HALLOW	6900
Hallow	|W
Instant
Prevent all damage target spell would deal this turn. You gain life equal to the damage prevented this way. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_EFFECT);
	td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
	td.extra = target_predicate_extra(damage_from_spell);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			card_instance_t *target = get_card_instance(instance->targets[0].player, instance->targets[0].card);
			int amount = target->info_slot;
			gain_life(player, amount);
			prevent_damage(instance->targets[0].player, instance->targets[0].card, amount);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET|GS_DAMAGE_PREVENTION|GS_LITERAL_PROMPT,
						&td, "Select target damage card generated by a Spell card.", 1, NULL);
}


int card_grimclaw_bat(int player, int card, event_t event){
	/* CARD_ID_GRIMCLAW_BATS	6899
	Grimclaw Bats	|1|B
	Creature - Bat 1/1
	Flying
	|B, Pay 1 life: ~ gets +1/+1 until end of turn. */

	return generic_shade(player, card, event, 1, MANACOST_B(1), 1, 1, 0, 0);
}

int card_heartseeker(int player, int card, event_t event){
	/* Heartseeker	|4
	 * Artifact - Equipment
	 * Equipped creature gets +2/+1 and has "|T, Unattach ~: Destroy target creature."
	 * Equip |5 */

	if( is_equipping(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( (event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(instance->damage_target_player, instance->damage_target_card) ){
			event_result += (event == EVENT_POWER) ? 2 : 1;
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	card_instance_t *instance = get_card_instance(player, card);

	target_definition_t td;
	if( is_equipping(player, card) ){
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;
		default_target_definition(p, c, &td, TYPE_CREATURE);
	}

	enum{
		CHOICE_EQUIP = 1,
		CHOICE_UNATTACH_KILL,
	};

	if( event == EVENT_CAN_ACTIVATE ){
		if( is_equipping(player, card) ){
			int p = instance->damage_target_player;
			int c = instance->damage_target_card;
			if( generic_activated_ability(p, c, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL) ){
				return 1;
			}
		}
		return basic_equipment(player, card, event, 5);
	}

	if( event == EVENT_ACTIVATE ){
		int abils[3] = {0, can_activate_basic_equipment(player, card, event, 5), 0};
		int p = -1, c = -1;
		if( is_equipping(player, card) ){
			p = instance->damage_target_player;
			c = instance->damage_target_card;

			abils[2] = generic_activated_ability(p, c, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL);
		}
		int priority_kill = (current_turn == player && current_phase < PHASE_DECLARE_ATTACKERS) ||
							(current_turn == 1-player && current_phase == PHASE_AFTER_BLOCKING) ? 10 : 1;
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"Equip", 						abils[1], 5,
							"Tap, unattach and kill", 		abils[2], priority_kill);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_EQUIP ){
			return basic_equipment(player, card, event, 5);
		}
		if( choice == CHOICE_UNATTACH_KILL ){
			p = instance->damage_target_player;
			c = instance->damage_target_card;
			generic_activated_ability(p, c, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_CREATURE");
			if( spell_fizzled != 1 ){
				instance->targets[1].player = p;
				instance->targets[1].card = c;
				card_instance_t *creature = get_card_instance(p, c);
				instance->targets[0].player = creature->targets[0].player;
				instance->targets[0].card = creature->targets[0].card;
				unattach(player, card);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;
		if( choice == CHOICE_EQUIP ){
			return basic_equipment(player, card, event, 5);
		}
		if( choice == CHOICE_UNATTACH_KILL ){
			target_definition_t td2;
			int p = instance->targets[1].player;
			int c = instance->targets[1].card;
			card_instance_t *creature = get_card_instance(p, c);
			default_target_definition(p, c, &td2, TYPE_CREATURE);
			creature->targets[0].player = instance->targets[0].player;
			creature->targets[0].card = instance->targets[0].card;
			if( validate_target(p, c, &td2, 0) ){
				action_on_target(p, c, 0, ACT_KILL_DESTROY);
			}
		}
	}

	return 0;
}

int card_karstoderm(int player, int card, event_t event){
	/* CARD_ID_KARSTODERM	6905
	Karstoderm	|2|G|G
	Creature - Beast 0/0
	~ enters the battlefield with five +1/+1 counters on it.
	Whenever an artifact enters the battlefield, remove a +1/+1 counter from ~. */

	enters_the_battlefield_with_counters(player, card, event, COUNTER_P1_P1, 5);

	etb_ability_global(ANYBODY, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ARTIFACT, NULL, player, card);

	if( event == EVENT_ETB_ABILITY ){
		remove_1_1_counter(player, card, player, card);
	}

	return 0;
}

int card_krakens_eye2(int player, int card, event_t event){
	/* CARD_ID_KRAKENS_EYE	1734
	Kraken's Eye	|2
	Artifact
	Whenever a player casts a |Sblue spell, you may gain 1 life. */

	return lifegaining_charm(player, card, event, 2, COLOR_TEST_BLUE, 1+duh_mode(player), 0);
}

int card_krark_clan_stoker(int player, int card, event_t event)
{
/* CARD_ID_KRARK_CLAN_STOKER	6906
Krark-Clan Stoker	|2|R
Creature - Goblin Shaman 2/2
|T, Sacrifice an artifact: Add |R|R to your mana pool. */

	if( event == EVENT_CAN_ACTIVATE ){
		return generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED | GAA_MANA_ABILITY, MANACOST0, 0, NULL, NULL,
																TYPE_ARTIFACT, NULL, 0);
	}

	if (event == EVENT_ACTIVATE ){
		generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED | GAA_MANA_ABILITY, MANACOST0, 0, NULL, NULL,
														TYPE_ARTIFACT, NULL, 0);
		if( spell_fizzled != 1 ){
			produce_mana_tapped(player, card, COLOR_RED, 2);
		}
	}

	if( event == EVENT_COUNT_MANA && affect_me(player, card) ){
		if( generic_activated_ability_with_sacrifice_as_cost(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_MANA_ABILITY, MANACOST0, 0, NULL, NULL,
															TYPE_ARTIFACT, NULL, 0) && can_produce_mana(player, card) )
		{
			declare_mana_available(player, COLOR_RED, 2);
		}
	}

	return 0;
}

int card_last_word(int player, int card, event_t event){
	/* CARD_ID_LAST_WORD	6907
	Last Word	|2|U|U
	Instant
	~ can't be countered by spells or abilities.
	Counter target spell. */

	cannot_be_countered(player, card, event);

	return card_counterspell(player, card, event);
}

int card_leonin_battlemage(int player, int card, event_t event){
	/* Leonin Battlemage	|3|W
	 * Creature - Cat Wizard 2/3
	 * |T: Target creature gets +1/+1 until end of turn.
	 * Whenever you cast a spell, you may untap ~. */

	sp_ability_trigger(player, event, RESOLVE_TRIGGER_AI(player), TYPE_ANY, NULL, player, card);

	if( event == EVENT_SP_ABILITY ){
		untap_card(player, card);
	}

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	return vanilla_creature_pumper(player, card, event, MANACOST0, GAA_UNTAPPED | GAA_NONSICK, 1, 1, 0, 0, &td);
}

int card_leonin_bola(int player, int card, event_t event){

	/* Leonin Bola	|1
	 * Artifact - Equipment
	 * Equipped creature has "|T, Unattach ~: Tap target creature."
	 * Equip |1 */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	card_instance_t *instance = get_card_instance(player, card);

	target_definition_t td;
	if( is_equipping(player, card) ){
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;
		default_target_definition(p, c, &td, TYPE_CREATURE);
	}

	enum{
		CHOICE_EQUIP = 1,
		CHOICE_UNATTACH_TAP,
	};

	if( event == EVENT_CAN_ACTIVATE ){
		if( is_equipping(player, card) ){
			int p = instance->damage_target_player;
			int c = instance->damage_target_card;
			if( generic_activated_ability(p, c, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL) ){
				return 1;
			}
		}
		return basic_equipment(player, card, event, 1);
	}

	if( event == EVENT_ACTIVATE ){
		int abils[3] = {0, can_activate_basic_equipment(player, card, event, 1), 0};
		int p = -1, c = -1;
		if( is_equipping(player, card) ){
			p = instance->damage_target_player;
			c = instance->damage_target_card;

			abils[2] = generic_activated_ability(p, c, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL);
		}
		int priority_tap = (current_phase > PHASE_DECLARE_ATTACKERS) ? 15 : 1;
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"Equip", 						abils[1], 10,
							"Tap, unattach & tap target", 		abils[2], priority_tap);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_EQUIP ){
			return basic_equipment(player, card, event, 1);
		}
		if( choice == CHOICE_UNATTACH_TAP ){
			p = instance->damage_target_player;
			c = instance->damage_target_card;
			generic_activated_ability(p, c, event, GAA_UNTAPPED | GAA_CAN_TARGET | GAA_LITERAL_PROMPT, MANACOST0, 0, &td, "Select target creature to tap.");
			if( spell_fizzled != 1 ){
				instance->targets[1].player = p;
				instance->targets[1].card = c;
				card_instance_t *creature = get_card_instance(p, c);
				instance->targets[0].player = creature->targets[0].player;
				instance->targets[0].card = creature->targets[0].card;
				unattach(player, card);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;
		if( choice == CHOICE_EQUIP ){
			return basic_equipment(player, card, event, 1);
		}
		if( choice == CHOICE_UNATTACH_TAP ){
			target_definition_t td2;
			int p = instance->targets[1].player;
			int c = instance->targets[1].card;
			card_instance_t *creature = get_card_instance(p, c);
			default_target_definition(p, c, &td2, TYPE_CREATURE);
			creature->targets[0].player = instance->targets[0].player;
			creature->targets[0].card = instance->targets[0].card;
			if( validate_target(p, c, &td2, 0) ){
				action_on_target(p, c, 0, ACT_TAP);
			}
		}
	}

	return 0;
}

int card_lichs_tomb(int player, int card, event_t event){
	/* CARD_ID_LICHS_TOMB	6911
	Lich's Tomb	|4
	Artifact
	You don't lose the game for having 0 or less life.
	Whenever you lose life, sacrifice a permanent for each 1 life you lost. (Damage causes loss of life.) */

	cannot_lose_the_game_for_having_less_than_0_life(player, card, event, player);

	return 0;
}

int card_machinate(int player, int card, event_t event){
	/* CARD_ID_MACHINATE	6913
	Machinate	|1|U|U
	Instant
	Look at the top X cards of your library, where X is the number of artifacts you control.
	Put one of those cards into your hand and the rest on the bottom of your library in any order. */

	if( event == EVENT_RESOLVE_SPELL ){
		int amount = count_permanents_by_type(player, TYPE_ARTIFACT);
		impulse_effect(player, amount, 0);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_wurms_tooth2(int player, int card, event_t event){
	/* CARD_ID_WURMS_TOOTH	1737
	Wurm's Tooth	|2
	Artifact
	Whenever a player casts a |Sgreen spell, you may gain 1 life. */

	return lifegaining_charm(player, card, event, 2, COLOR_TEST_GREEN, 1+duh_mode(player), 0);
}

int card_memnarch(int player, int card, event_t event){
	/*
	Memnarch |7

	Legendary Artifact Creature - Wizard 4/5

	{1}{U}{U}: Target permanent becomes an artifact in addition to its other types. (This effect lasts indefinitely.)

	{3}{U}: Gain control of target artifact. (This effect lasts indefinitely.)
	*/
	check_legend_rule(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.illegal_type = TYPE_ARTIFACT;

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_ARTIFACT);

	card_instance_t *instance= get_card_instance(player, card);

	enum{
		CHOICE_TURN_INTO_ARTIFACT = 1,
		CHOICE_STEAL_ARTIFACT
	};

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XU(1, 2), 0, &td, NULL) ){
			return 1;
		}
		return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XU(3, 1), 0, &td1, NULL);
	}

	if( event == EVENT_ACTIVATE ){
		instance->info_slot = instance->number_of_targets = 0;
		int abils[3] = {
						0,
						generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_CAN_TARGET, MANACOST_XU(1, 2), 0, &td, NULL),
						generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_CAN_TARGET, MANACOST_XU(3, 1), 0, &td1, NULL)
		};
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"Turn target into artifact", 	abils[1], current_turn == player ? 1 : 5,
							"Steal an artifact", 			abils[2], current_turn == player ? 5 : 1);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_TURN_INTO_ARTIFACT ){
			return generic_activated_ability(player, card, event, GAA_CAN_TARGET | GAA_LITERAL_PROMPT, MANACOST_XU(1, 2), 0,
											&td, "Select target nonartifact permanent.");
		}
		if( choice == CHOICE_STEAL_ARTIFACT ){
			return generic_activated_ability(player, card, event, GAA_CAN_TARGET, MANACOST_XU(3, 1), 0, &td1, "TARGET_ARTIFACT");
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_TURN_INTO_ARTIFACT && valid_target(&td) ){
			turn_into_artifact(instance->parent_controller, instance->parent_card, instance->targets[0].player, instance->targets[0].card, 0);
		}
		if( instance->info_slot == CHOICE_STEAL_ARTIFACT && valid_target(&td1) ){
			gain_control_permanently(player, instance->targets[0].player, instance->targets[0].card);
		}
	}

	return 0;
}

int card_mephitic_ooze(int player, int card, event_t event){
	/*
	Mephitic Ooze |4|B
	Creature - Ooze 0/5, 4B (5)
	~ gets +1/+0 for each artifact you control.
	Whenever ~ deals combat damage to a creature, destroy that creature. The creature can't be regenerated.
	*/
	deathtouch(player, card, event);

	return nims(player, card, event);
}

int card_mirrodins_core(int player, int card, event_t event)
{
  /* Mirrodin's Core	""
   * Land
   * |T: Add |1 to your mana pool.
   * |T: Put a charge counter on ~.
   * |T, Remove a charge counter from ~: Add one mana of any color to your mana pool. */

  if (event == EVENT_CHANGE_TYPE)
	get_card_instance(player, card)->info_slot = count_counters(player, card, COUNTER_CHARGE) > 0 ? COLOR_TEST_ANY : COLOR_TEST_COLORLESS;

  if (event == EVENT_RESOLVE_SPELL)
	play_land_sound_effect_force_color(player, card, COLOR_TEST_COLORLESS);

  if (IS_ACTIVATING(event))
	{
	  card_instance_t* instance = get_card_instance(player, card);

	  int can_tap = CAN_TAP(player, card);
	  int can_produce = can_produce_mana(player, card);

	  enum
	  {
		CHOICE_MANA = 1,
		CHOICE_CHARGE = 2
	  } choice;

	  if (paying_mana() && can_produce)
		choice = CHOICE_MANA;
	  else
		choice = DIALOG(player, card, event,
						DLG_STORE_IN(&instance->targets[1].player),
						"Add mana", can_tap && can_produce, paying_mana() ? 3 : -1,
						"Add charge counter", can_tap && CAN_ACTIVATE0(player, card), 1);

	  if (event == EVENT_CAN_ACTIVATE)
		return choice;
	  else if (event == EVENT_ACTIVATE)
		switch (choice)
		  {
			case CHOICE_MANA:
			  if (count_counters(player, card, COUNTER_CHARGE) <= 0)
				produce_mana_tapped(player, card, COLOR_COLORLESS, 1);
			  else if (produce_mana_tapped_all_one_color_impl(player, card, COLOR_TEST_ANY, 1, 0) && !(chosen_colors & (COLOR_TEST_COLORLESS | mana_colors_added[player])))
				remove_counter(player, card, player, card, COUNTER_CHARGE);
			  break;

			case CHOICE_CHARGE:
			  instance->state |= STATE_TAPPED;
			  if (charge_mana_for_activated_ability(player, card, MANACOST_X(0)))
				tapped_for_mana_color = -1;
			  else
				untap_card_no_event(player, card);
			  tapped_for_mana_color = -1;
			  break;
		  }
	  else	// EVENT_RESOLVE_ACTIVATION
		if (choice == CHOICE_CHARGE)
		  add_counter(player, card, player, card, COUNTER_CHARGE);
	}

  if (event == EVENT_COUNT_MANA && affect_me(player, card) && CAN_TAP_FOR_MANA(player, card))
	{
	  if (count_counters(player, card, COUNTER_CHARGE) > 0)
		declare_mana_available_hex(player, COLOR_TEST_ANY, 1);
	  else
		declare_mana_available(player, COLOR_COLORLESS | mana_colors_added[player], 1);
	}

  return 0;
}

int card_murderous_spoils(int player, int card, event_t event){

	/* Murderous Spoils	|5|B
	 * Instant
	 * Destroy target non|Sblack creature. It can't be regenerated. You gain control of all Equipment that was attached to it. */

	if (!IS_GS_EVENT(player, card, event)){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.illegal_color = get_sleighted_color_test(player, card, COLOR_TEST_BLACK);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			int i;
			for(i=0; i<2; i++){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
						if( i != player && in_play(i, count) && is_what(i, count, TYPE_ARTIFACT) && has_subtype(i, count, SUBTYPE_EQUIPMENT) ){
							card_instance_t *this = get_card_instance( i, count );
							if( this->damage_target_player == instance->targets[0].player && this->damage_target_card == instance->targets[0].card ){
								gain_control_permanently(player, i, count);
							}
						}
						count--;
				}
			}
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_BURY);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td,
						 get_sleighted_color_text(player, card, "Select target non%s creature.", COLOR_BLACK),
						 1, NULL);
}

int card_mycosynth_lattice(int player, int card, event_t event)
{
  /* Mycosynth Lattice	|6
   * Artifact
   * All permanents are artifacts in addition to their other types.
   * All cards that aren't on the battlefield, spells, and permanents are colorless.
   * Players may spend mana as though it were mana of any color. */

  if ( event == EVENT_CHANGE_TYPE && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) && in_play(affected_card_controller, affected_card) && is_what(affected_card_controller, affected_card, TYPE_PERMANENT)){
	set_special_flags2(affected_card_controller, affected_card, SF2_MYCOSYNTH_LATTICE);
	}

  if (event == EVENT_SET_COLOR)
	event_result = COLOR_TEST_COLORLESS;
  leaves_play(player, card, event, 0, 0);
  if( event == EVENT_LEAVES_PLAY_ABILITY ){
	  test_definition_t this_test;
	  default_test_definition(&this_test, TYPE_ANY);
	  this_test.id = get_id(player, card);
	  this_test.not_me = 1;
	  if( ! check_battlefield_for_special_card(player, card, 2, 0, &this_test) ){
		  remove_special_flags2(2, -1, SF2_MYCOSYNTH_LATTICE);
	  }
  }


  if (event == EVENT_MODIFY_COST_GLOBAL && !is_what(affected_card_controller, affected_card, TYPE_LAND))
	{
	  /* Would be much better to use the Sunglasses of Urza functionality to directly allow mana to be spent as if it were any type, but that can only hold ten
	   * different values and we'd need 25.  (colorless to each of 5, and each of 5 to each of the other 4).  It's referenced in a surprising number of places
	   * in the exe, so not terribly easy to replace it, or make either the from or to colors be bitfields instead of an index. */

	  // Only change casting costs once; so if this isn't the first Mycosynth Lattice in play, do nothing.
	  card_instance_t* inst;
	  int p, c;
	  for (p = 0; p <= 1; ++p)
		for (c = 0; c < active_cards_count[p]; ++c)
		  if (c == card && p == player)
			goto not_found;
		  else if ((inst = in_play(p, c)) && cards_data[inst->internal_card_id].id == CARD_ID_MYCOSYNTH_LATTICE)
			return 0;

	not_found:;
	  card_ptr_t* cp = cards_ptr[get_id(affected_card_controller, affected_card)];
	  int amount = 0;

	  if (cp->req.req_black < 15)
		amount += cp->req.req_black;
	  COST_BLACK -= cp->req.req_black;

	  if (cp->req.req_blue < 15)
		amount += cp->req.req_blue;
	  COST_BLUE -= cp->req.req_blue;

	  if (cp->req.req_green < 15)
		amount += cp->req.req_green;
	  COST_GREEN -= cp->req.req_green;

	  if (cp->req.req_red < 15)
		amount += cp->req.req_red;
	  COST_RED -= cp->req.req_red;

	  if (cp->req.req_white < 15)
		amount += cp->req.req_white;
	  COST_WHITE -= cp->req.req_white;

	  COST_COLORLESS += amount;
	}

  return 0;
}

int card_myr_matrix(int player, int card, event_t event){
	/* Myr Matrix	|5
	 * Artifact
	 * Indestructible
	 * Myr creatures get +1/+1.
	 * |5: Put a 1/1 colorless Myr artifact creature token onto the battlefield. */

	indestructible(player, card, event);

	if( IS_GAA_EVENT(event) ){
		card_instance_t *instance = get_card_instance( player, card);

		if( event == EVENT_RESOLVE_ACTIVATION ){
			generate_token_by_id(instance->parent_controller, instance->parent_card, CARD_ID_MYR);
		}

		return generic_activated_ability(player, card, event, 0, MANACOST_X(5), 0, NULL, NULL);
	}

	return boost_creature_type(player, card, event, SUBTYPE_MYR, 1, 1, 0, BCT_INCLUDE_SELF);
}

int card_myr_moonvessel(int player, int card, event_t event){
	/* CARD_ID_MYR_MOONVESSEL	6923
	Myr Moonvessel	|1
	Artifact Creature - Myr 1/1
	When ~ dies, add |C to your mana pool. */

	if( this_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		produce_mana(player, COLOR_COLORLESS, 1);
	}
	return 0;
}


int card_nemesis_mask(int player, int card, event_t event)
{
	/* CARD_ID_NEMESIS_MASK	6924
	Nemesis Mask	|3
	Artifact - Equipment
	All creatures able to block equipped creature do so.
	Equip |3 (|3: Attach to target creature you control. Equip only as a sorcery.
	This card enters the battlefield unattached and stays on the battlefield if the creature leaves.) */

  return vanilla_equipment(player, card, event, 3, 0, 0, 0, SP_KEYWORD_LURE);
}

int card_nourish(int player, int card, event_t event){
	/* CARD_ID_NOURISH	6928
	Nourish	|G|G
	Instant
	You gain 6 life. */

	if( event == EVENT_RESOLVE_SPELL ){
		gain_life(player, 6);
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_nim_abomination(int player, int card, event_t event){
	/* CARD_ID_NIM_ABOMINATION	6927
	Nim Abomination	|2|B
	Creature - Zombie 3/4
	At the beginning of your end step, if ~ is untapped, you lose 3 life. */

	if( ! is_tapped(player, card) && current_turn == player && ! is_humiliated(player, card, AL_TRIG) && eot_trigger(player, card, event) ){
		lose_life(player, 3);
	}
	return 0;
}

int card_oxidda_golem(int player, int card, event_t event){
	/* CARD_ID_OXIDDA_GOLEM	6929
	Oxidda Golem	|6
	Artifact Creature - Golem 3/2
	Affinity for |H1Mountains (This spell costs |1 less to cast for each |H2Mountain you control.)
	Haste */

	haste(player, card, event);

	affinity(player, card, event, TYPE_LAND, SUBTYPE_MOUNTAIN);

	return 0;
}

int card_oxidize(int player, int card, event_t event ){
	/*
	  Oxidize |G
	  Instant
	  Destroy target artifact. It can't be regenerated.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_BURY);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ARTIFACT", 1, NULL);
}

int card_panoptic_mirror(int player, int card, event_t event){
	/*
	  Panoptic Mirror |5
	  Artifact
	  Imprint - {X}, {T}: You may exile an instant or sorcery card with converted mana cost X from your hand.
	  At the beginning of your upkeep, you may copy a card exiled with ~. If you do, you may cast the copy without paying its mana cost.
	*/

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL) ){
			if( player == HUMAN ){
				return 1;
			}
			else{
				int i;
				for(i=0; i<active_cards_count[player]; i++){
					if( in_hand(player, i) && is_what(player, i, TYPE_SPELL) ){
						if( has_mana_for_activated_ability(player, card, MANACOST_X(get_cmc(player, i))) ){
							return 1;
						}
					}
				}
			}
		}
	}

	if( event == EVENT_ACTIVATE ){
		if( player == HUMAN ){
			return generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST_X(-1), 0, NULL, NULL);
		}
		else{
			test_definition_t this_test;
			default_test_definition(&this_test, TYPE_SPELL);
			this_test.type_flag = F1_NO_CREATURE;

			int imprintable[hand_count[player]];
			int ic = 0;
			int i;
			for(i=0; i<active_cards_count[player]; i++){
				if( in_hand(player, i) && is_what(player, i, TYPE_SPELL) ){
					if( has_mana_for_activated_ability(player, card, MANACOST_X(get_cmc(player, i))) ){
						imprintable[ic] = get_card_instance(player, i)->internal_card_id;
						ic++;
					}
				}
			}
			int selected = select_card_from_zone(player, player, imprintable, ic, 0, AI_MAX_CMC, -1, &this_test);
			if( selected != -1 ){
				if( charge_mana_for_activated_ability(player, card, MANACOST_X(get_cmc(player, i))) ){
					instance->info_slot = get_cmc(player, selected);
					tap_card(player, card);
				}
				else{
					spell_fizzled = 1;
				}
			}
			else{
				spell_fizzled = 1;
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		char msg[100] = "Select a card to exile.";
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_SPELL, msg);
		this_test.type_flag = F1_NO_CREATURE;
		this_test.cmc = instance->info_slot;
		int selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MAX_CMC, -1, &this_test);
		if( selected != -1 ){
			card_instance_t *parent = get_card_instance(instance->parent_controller, instance->parent_card);
			int i = 0;
			while( i < 10 ){
					if( parent->targets[i].player == -1 ){
						int iid = get_original_internal_card_id(instance->parent_controller, selected);
						parent->targets[i].player = iid;
						create_card_name_legacy(instance->parent_controller, instance->parent_card, cards_data[iid].id);
						rfg_card_in_hand(instance->parent_controller, selected);
						break;
					}
					if( parent->targets[i].card == -1 ){
						int iid = get_original_internal_card_id(instance->parent_controller, selected);
						parent->targets[i].card = iid;
						create_card_name_legacy(instance->parent_controller, instance->parent_card, cards_data[iid].id);
						rfg_card_in_hand(instance->parent_controller, selected);
						break;
					}
					i++;
			}
		}
	}

	if( current_turn == player && trigger_condition == TRIGGER_UPKEEP && affect_me(player, card) && reason_for_trigger_controller == player ){
		int trig = 0;
		int k;
		for(k=0; k<10; k++){
			int result = instance->targets[k].player;
			if( result == -1 ){
				break;
			}
			if( check_rfg(player, cards_data[result].id) && can_legally_play_iid(player, result) ){
				trig = 1;
				break;
			}
			result = instance->targets[k].card;
			if( result == -1 ){
				break;
			}
			if( check_rfg(player, cards_data[result].id) && can_legally_play_iid(player, result) ){
				trig = 1;
				break;
			}
		}

		upkeep_trigger_ability_mode(player, card, event, player, trig ? RESOLVE_TRIGGER_AI(player) : 0);
	}

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		int playable[20];
		int pc = 0;
		int k;
		for(k=0; k<10; k++){
			int result = instance->targets[k].player;
			if( result == -1 ){
				break;
			}
			if( check_rfg(player, cards_data[result].id) && can_legally_play_iid(player, result) ){
				playable[pc] = result;
				pc++;
			}
			result = instance->targets[k].card;
			if( result == -1 ){
				break;
			}
			if( check_rfg(player, cards_data[result].id) && can_legally_play_iid(player, result) ){
				playable[pc] = result;
				pc++;
			}
		}
		char msg[100] = "Select a spell to copy.";
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_SPELL, msg);
		int selected = select_card_from_zone(player, player, playable, pc, 0, AI_MAX_CMC, -1, &this_test);
		if( selected != -1 ){
			copy_spell(player, cards_data[playable[selected]].id);
		}
	}

	return 0;
}

int card_pristine_angel(int player, int card, event_t event){
	/* CARD_ID_PRISTINE_ANGEL	6931
	Pristine Angel	|4|W|W
	Creature - Angel 4/4
	Flying
	As long as ~ is untapped, it has protection from artifacts and from all colors.
	Whenever you cast a spell, you may untap ~. */

	sp_ability_trigger(player, event, RESOLVE_TRIGGER_AI(player), TYPE_ANY, NULL, player, card);

	if( event == EVENT_SP_ABILITY ){
		untap_card(player, card);
	}

	if( ! is_tapped(player, card) ){
		modify_pt_and_abilities(player, card, event, 0, 0, KEYWORD_PRISTINE);
	}

	return 0;
}

int card_pteron_ghost(int player, int card, event_t event){
  /* Pteron |1|W
   * Creature � Spirit 1/1
   * Flying
   * Sacrifice Pteron Ghost: Regenerate target artifact. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	regeneration_target_definition(player, card, &td, TYPE_CREATURE );
	td.required_type = TYPE_ARTIFACT;


	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) && in_play(instance->targets[0].player, instance->targets[0].card) ){
			regenerate_or_shield(player, card, instance->targets[0].player, instance->targets[0].card );
		}
	}

	return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET | regeneration_mode() | GAA_LITERAL_PROMPT,
									MANACOST0, 0, &td, "Select target artifact to regenerate.");
}

int card_pulse_of_the_dross(int player, int card, event_t event){
	/* CARD_ID_PULSE_OF_THE_DROSS	6934
	Pulse of the Dross	|1|B|B
	Sorcery
	Target player reveals three cards from his or her hand and you choose one of them. That player discards that card.
	Then if that player has more cards in hand than you, return ~ to its owner's hand. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
			if( valid_target(&td) ){
				ec_definition_t ec;
				default_ec_definition(instance->targets[0].player, player, &ec);
				ec.cards_to_reveal = 3;

				test_definition_t this_test;
				default_test_definition(&this_test, TYPE_ANY);
				new_effect_coercion(&ec, &this_test);
			}
			if( hand_count[instance->targets[0].player] > hand_count[player] ){
				bounce_permanent(player, card);
			}
			else{
				kill_card(player, card, KILL_DESTROY);
			}
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
}

int card_pulse_of_the_fields(int player, int card, event_t event){
	/* CARD_ID_PULSE_OF_THE_FIELDS	6935
	Pulse of the Fields	|1|W|W
	Instant
	You gain 4 life. Then if an opponent has more life than you, return ~ to its owner's hand. */

	if( event == EVENT_RESOLVE_SPELL ){
		gain_life(player, 4);
		if( life[1-player] > life[player] ){
			bounce_permanent(player, card);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_pulse_of_the_forge(int player, int card, event_t event){
	/* Pulse of the Forge	|1|R|R	0x20054fd
	 * Instant
	 * ~ deals 4 damage to target player or planeswalker. Then if that player or that planeswalker's controller has more life than you, return ~ to its owner's hand. */
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	if( event == EVENT_RESOLVE_SPELL ){
		card_instance_t *instance = get_card_instance(player, card);
		int target = instance->targets[0].player;
		damage_target0(player, card, 4);
		process_damage_prevention();
		if( life[player] < life[target] && ! is_token(player, card) ){
			bounce_permanent(player, card);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}
	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER_OR_PLANESWALKER", 1, NULL);
}

int card_pulse_of_the_grid(int player, int card, event_t event){
	/* CARD_ID_PULSE_OF_THE_GRID	6937
	Pulse of the Grid	|1|U|U
	Instant
	Draw two cards, then discard a card. Then if an opponent has more cards in hand than you, return ~ to its owner's hand. */

	if( event == EVENT_RESOLVE_SPELL ){
		draw_cards(player, 2);
		discard(player, 0, player);
		if( hand_count[1-player] > hand_count[player] ){
			bounce_permanent(player, card);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_pulse_of_the_tangle(int player, int card, event_t event){
	/* Pulse of the Tangle	|1|G|G
	 * Sorcery
	 * Put a 3/3 |Sgreen Beast creature token onto the battlefield. Then if an opponent controls more creatures than you, return ~ to its owner's hand. */

	if( event == EVENT_RESOLVE_SPELL ){
		generate_token_by_id(player, card, CARD_ID_BEAST);
		if( count_permanents_by_type(1-player, TYPE_CREATURE) > count_permanents_by_type(player, TYPE_CREATURE) ){
			bounce_permanent(player, card);
		}
		else{
			kill_card(player, card, KILL_DESTROY);
		}
	}

	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

int card_windscouter(int player, int card, event_t event);
int card_quicksilver_behemoth(int player, int card, event_t event){
	/* CARD_ID_QUICKSILVER_BEHEMOTH	6940
	Quicksilver Behemoth	|6|U
	Creature - Beast 4/5
	Affinity for artifacts (This spell costs |1 less to cast for each artifact you control.)
	When ~ attacks or blocks, return it to its owner's hand at end of combat. (Return it only if it's on the battlefield.) */

	affinity(player, card, event, TYPE_ARTIFACT, -1);
	return card_windscouter(player, card, event);
}

int card_razor_golem(int player, int card, event_t event){
	/* CARD_ID_RAZOR_GOLEM	6941
	Razor Golem	|6
	Artifact Creature - Golem 3/4
	Affinity for |H1Plains (This spell costs |1 less to cast for each |H2Plains you control.)
	Vigilance */

	vigilance(player, card, event);

	affinity(player, card, event, TYPE_LAND, SUBTYPE_PLAINS);

	return 0;
}

int card_reap_and_sow(int player, int card, event_t event){
	/* CARD_ID_REAP_AND_SOW	6942
	Reap and Sow	|3|G
	Sorcery
	Choose one -
	* Destroy target land.
	* Search your library for a land card, put that card onto the battlefield, then shuffle your library.
	Entwine |1|G (Choose both if you pay the entwine cost.) */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);

	card_instance_t *instance = get_card_instance(player, card);;

	if(event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			instance->info_slot = 0;
			int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE,
						  "Kill a land", can_target(&td), 10,
						  "Tutor a land", 1, 15-(3*count_subtype(player, TYPE_LAND, -1)),
						  "Entwine", has_mana_multi(player, MANACOST_XG(1, 1)), 20);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			instance->info_slot = choice;
		}
		if( instance->info_slot == 3 && ! played_for_free(player, card) && ! is_token(player, card)){
			charge_mana_multi(player, MANACOST_XG(1, 1));
		}
		if( instance->info_slot & 1 ){
			instance->number_of_targets = 0;
			pick_target(&td, "TARGET_LAND");
		}
	}
	if(event == EVENT_RESOLVE_SPELL ){
		if( instance->info_slot & 1 ){
			if(validate_target(player, card, &td, 0)){
				kill_card( instance->targets[0].player, instance->targets[0].card, KILL_DESTROY );
			}
		}
		if( instance->info_slot & 2 ){
			char buffer[100];
			scnprintf(buffer, 100, "Select a land card");
			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_LAND, buffer);
			new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_MAX_VALUE, &this_test);
		}
		kill_card(player, card, KILL_SACRIFICE);
	}

	return 0;
}

int card_reshape(int player, int card, event_t event){
	/* CARD_ID_RESHAPE	6944
	Reshape	|X|U|U
	Sorcery
	As an additional cost to cast ~, sacrifice an artifact.
	Search your library for an artifact card with converted mana cost X or less and put it onto the battlefield. Then shuffle your library. */

	if( event == EVENT_CAN_CAST && generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL) ){
		return can_sacrifice_as_cost(player, 1,  TYPE_ARTIFACT, 0, 0, 0, 0, 0, 0, 0, -1, 0);
	}

	if(event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( controller_sacrifices_a_permanent(player, card, TYPE_ARTIFACT, 0) ){
			set_x_for_x_spells(player, card, event, x_value);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);
		scnprintf(test.message, 100, "Select an artifact card with CMC %d or less.", get_card_instance(player, card)->info_slot);
		test.cmc = get_card_instance(player, card)->info_slot + 1;
		test.cmc_flag = F5_CMC_LESSER_THAN_VALUE;
		new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_MAX_VALUE, &test);

		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_retract(int player, int card, event_t event){
	/* CARD_ID_RETRACT	6945
	Retract	|U
	Instant
	Return all artifacts you control to their owner's hand. */

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);
		new_manipulate_all(player, card, player, &test, ACT_BOUNCE);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

// ritual of restoration --> reconstruction

int card_savage_beating(int player, int card, event_t event){
	/* CARD_ID_SAVAGE_BEATING	6948
	Savage Beating	|3|R|R
	Instant
	Cast ~ only during your turn and only during combat.
	Choose one -
	* Creatures you control gain double strike until end of turn.
	* Untap all creatures you control. After this phase, there is an additional combat phase.
	Entwine |1|R (Choose both if you pay the entwine cost.) */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	enum{
		CHOICE_DOUBLE_STRIKE = 1,
		CHOICE_ANOTHER_COMBAT_PHASE,
		CHOICE_ENTWINE
	};


	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST && current_turn == player && current_phase > PHASE_MAIN1 && current_phase < PHASE_MAIN2 ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( !check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Double Strike to all", 1, 5,
								"Untap all and another combat", 1, 1,
								"Entwine", has_mana_multi(player, MANACOST_XR(1, 1)), 10);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			if( choice == CHOICE_ENTWINE ){
				charge_mana_multi(player, MANACOST_XR(1, 1));
			}
		}
	}

	if(event == EVENT_RESOLVE_SPELL ){
		if( instance->info_slot & CHOICE_DOUBLE_STRIKE ){
			pump_subtype_until_eot(player, card, player, -1, 0, 0, KEYWORD_DOUBLE_STRIKE, 0);
		}
		if( instance->info_slot & CHOICE_ANOTHER_COMBAT_PHASE ){
			extra_combat_effect(player, card, event, 1, NULL, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_second_sight(int player, int card, event_t event){
	/* CARD_ID_SECOND_SIGHT	6952
	Second Sight	|2|U
	Instant
	Choose one -
	* Look at the top five cards of target opponent's library, then put them back in any order.
	* Look at the top five cards of your library, then put them back in any order.
	Entwine |U (Choose both if you pay the entwine cost.) */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	enum{
		CHOICE_REARRANGE_OP = 1,
		CHOICE_REARRANGE_YOUR,
		CHOICE_ENTWINE,
	};

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		if( !check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			instance->info_slot = 0;
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Rearrange opponent's deck", would_validate_arbitrary_target(&td, 1-player, -1), 2,
								"Rearrange your deck", 1, 1,
								"Entwine", has_mana(player, COLOR_BLUE, 1), 3);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			instance->info_slot = choice;
			if( choice == CHOICE_ENTWINE ){
				charge_mana(player, COLOR_BLUE, 1);
			}
		}
		if( instance->info_slot & CHOICE_REARRANGE_OP ){
			instance->targets[0].player = 1-player;
			instance->targets[0].card = -1;
			instance->number_of_targets = 1;
		}
	}

	if(event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot & CHOICE_REARRANGE_OP) && valid_target(&td) ){
			rearrange_top_x(1-player, player, 5);
		}
		if( instance->info_slot & CHOICE_REARRANGE_YOUR  ){
			rearrange_top_x(player, player, 5);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_serum_powder(int player, int card, event_t event){
	/* CARD_ID_SERUM_POWDER	6953
	Serum Powder	|3
	Artifact
	|T: Add |C to your mana pool.
	Any time you could mulligan and ~ is in your hand, you may exile all the cards from your hand, then draw that many cards.
	(You can do this in addition to taking mulligans.) */

	if( ! is_unlocked(player, card, event, 7) ){ return 0; }

	return plain_mana_producer(player, card, event);
}

int card_shield_of_kaldra(int player, int card, event_t event){
	/* CARD_ID_SHIELD_OF_KALDRA	6954
	Shield of Kaldra	|4
	Legendary Artifact - Equipment
	Equipment named Sword of Kaldra, ~, and Helm of Kaldra have indestructible.
	Equipped creature has indestructible. (Damage and effects that say "destroy" don't destroy it.)
	Equip |4 */

	check_legend_rule(player, card, event);

	if( in_play(player, card) && event == EVENT_ABILITIES && ! is_humiliated(player, card, AL_STATIC) ){
		int id = get_id(affected_card_controller, affected_card);
		if( id == CARD_ID_SWORD_OF_KALDRA || id == CARD_ID_SHIELD_OF_KALDRA || id == CARD_ID_HELM_OF_KALDRA ){
			indestructible(affected_card_controller, affected_card, event);
		}
	}

	return vanilla_equipment(player, card, event, 4, 0, 0, 0, SP_KEYWORD_INDESTRUCTIBLE);
}

static int shriveling_rot_legacy(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		OPT_ALL_DAMAGE_IS_DEADLY = 1,
		OPT_DEAD_WILL_DRAIN_LIFE,
	};

	if( instance->targets[0].player & OPT_ALL_DAMAGE_IS_DEADLY ){
		damage_effects(player, card, event);
	}

	if( (instance->targets[0].player & OPT_DEAD_WILL_DRAIN_LIFE) ){
		count_for_gfp_ability_and_store_values(player, card, event, player, TYPE_CREATURE, NULL, GFPC_STORE_TOUGHNESS, 1);
		count_for_gfp_ability_and_store_values(player, card, event, 1-player, TYPE_CREATURE, NULL, GFPC_STORE_TOUGHNESS, 2);

		if( resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
			if( instance->targets[1].player > 0 ){
				lose_life(player, instance->targets[1].player);
				instance->targets[1].player = 0;
			}
			if( instance->targets[2].player > 0 ){
				lose_life(1-player, instance->targets[2].player);
				instance->targets[2].player = 0;
			}
		}
	}

	if( event == EVENT_CLEANUP ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int card_shriveling_rot(int player, int card, event_t event){
	/*
	Shriveling Rot |2|B|B
	Instant
	Choose one -
	* Until end of turn, whenever a creature is dealt damage, destroy it.
	* Until end of turn, whenever a creature dies, that creature's controller loses life equal to its toughness.
	Entwine {2}{B} (Choose both if you pay the entwine cost.)
	*/

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	enum{
		OPT_ALL_DAMAGE_IS_DEADLY = 1,
		OPT_DEAD_WILL_DRAIN_LIFE,
		OPT_ENTWINE
	};

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE,
						"All damage is deadly", 1, 2,
						"Dead will drain life", 1, 1,
						"Entwine", has_mana_multi(player, MANACOST_XB(2, 1)), 3);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			if( choice == OPT_ENTWINE ){
				charge_mana_multi(player, MANACOST_XB(2, 1));
			}
			if( spell_fizzled != 1 ){
				instance->info_slot = choice;
			}
		}
	}

	if(event == EVENT_RESOLVE_SPELL ){
		int legacy = create_legacy_effect(player, card, &shriveling_rot_legacy);
		card_instance_t *leg = get_card_instance(player, legacy);
		leg->targets[0].player = instance->info_slot;
		if( instance->info_slot & OPT_ALL_DAMAGE_IS_DEADLY ){
			leg->targets[2].card = get_id(player, card);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_skullclamp(int player, int card, event_t event){
	/* CARD_ID_SKULLCLAMP	6957
	Skullclamp	|1
	Artifact - Equipment
	Equipped creature gets +1/-1.
	Whenever equipped creature dies, draw two cards.
	Equip |1 */

	if( attached_creature_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		draw_cards(player, 2);
	}

	return vanilla_equipment(player, card, event, 1, 1, -1, 0, 0);
}

int card_slobad_goblin_tinkerer(int player, int card, event_t event){
	/* CARD_ID_SLOBAD_GOBLIN_TINKERER	6958
	Slobad, Goblin Tinkerer	|1|R
	Legendary Creature - Goblin Artificer 1/2
	Sacrifice an artifact: Target artifact gains indestructible until end of turn. */
	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);

	test_definition_t test;
	new_default_test_definition(&test, TYPE_ARTIFACT, "Select an artifact to sacrifice.");

	if( event == EVENT_RESOLVE_ACTIVATION){
		card_instance_t *instance = get_card_instance(player, card);
		if( valid_target(&td) ){
		pump_ability_until_eot(instance->parent_controller, instance->parent_card, instance->targets[0].player, instance->targets[0].card,
								0, 0, 0, SP_KEYWORD_INDESTRUCTIBLE);
		}
	}

	return generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_CAN_TARGET, MANACOST0, 0,
															&td, "TARGET_ARTIFACT", 0, &test, 0);
}

int card_soulscour(int player, int card, event_t event){
	/* CARD_ID_SOULSCOUR	6959
	Soulscour	|7|W|W|W
	Sorcery
	Destroy all nonartifact permanents. */

	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);
		test.type_flag = DOESNT_MATCH;
		new_manipulate_all(player, card, 2, &test, ACT_KILL_DESTROY);
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int card_spawning_pit(int player, int card, event_t event){
	/* CARD_ID_SPAWNING_PIT	6960
	Spawning Pit	|2
	Artifact
	Sacrifice a creature: Put a charge counter on ~.
	|1, Remove two charge counters from ~: Create a 2/2 colorless Spawn artifact creature token.*/

if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	enum{
		CHOICE_CHARGE_COUNTER = 1,
		CHOICE_TOKEN
	};
	test_definition_t test;
	new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to acrifice.");

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability_with_sacrifice_as_cost(player, card, event,0, MANACOST0, 0, NULL, NULL, 0, &test, 0) ){
			return 1;
		}
		return generic_activated_ability(player, card, event, 0, MANACOST_X(1), GVC_COUNTERS(COUNTER_CHARGE, 2), NULL, NULL);
	}

	if( event == EVENT_ACTIVATE ){
		int ab1 = generic_activated_ability_with_sacrifice_as_cost(player, card, EVENT_CAN_ACTIVATE,0, MANACOST0, 0, NULL, NULL, 0, &test, 0);
		int ab2 = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, 0, MANACOST_X(1), GVC_COUNTERS(COUNTER_CHARGE, 2), NULL, NULL);

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Put a charge counter", 	 ab1, 5,
							"Create Token", 	             ab2, 10);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_CHARGE_COUNTER  ){
			generic_activated_ability_with_sacrifice_as_cost(player, card, event,0, MANACOST0, 0, NULL, NULL, 0, &test, 0);
		}

		if( choice == CHOICE_TOKEN ){
			generic_activated_ability(player, card, event, 0, MANACOST_X(1), GVC_COUNTERS(COUNTER_CHARGE, 2), NULL, NULL);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_CHARGE_COUNTER ){
			add_counter(player, card, player, card, COUNTER_CHARGE);
		}
		if( instance->info_slot == CHOICE_TOKEN ){
			generate_token_by_id(instance->parent_controller, instance->parent_card, CARD_ID_SPAWN);
		}
	}

	return 0;
}

int card_specters_shroud(int player, int card, event_t event)
{
  /* Specter's Shroud	|2
   * Artifact - Equipment
   * Equipped creature gets +1/+0.
   * Whenever equipped creature deals combat damage to a player, that player discards a card.
   * Equip |1 */

	if (equipped_creature_deals_damage(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE|DDBM_MUST_DAMAGE_PLAYER|DDBM_TRACE_DAMAGED_PLAYERS))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int times_damaged[2] = { BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player) };
	  instance->targets[1].player = 0;
	  int p;
	  for (p = 0; p <= 1; ++p)
		for (; times_damaged[p] > 0; --times_damaged[p])
		  {
			discard(p, 0, player);
		  }
	}
    /*	if( is_equipping(player, card) ){
		card_instance_t* instance = in_play(player, card);
		whenever_i_deal_damage_to_a_player_he_discards_a_card(instance->damage_target_player, instance->damage_target_card, event,
																DDBM_MUST_BE_COMBAT_DAMAGE, 0);
	}*/

  return vanilla_equipment(player, card, event, 1, 1, 0, 0, 0);
}

int card_spellbinder(int player, int card, event_t event){

	/* Spellbinder	|3
	 * Artifact - Equipment
	 * Imprint - When ~ enters the battlefield, you may exile an instant card from your hand.
	 * Whenever equipped creature deals combat damage to a player, you may copy the exiled card. If you do, you may cast the copy without paying its mana cost.
	 * Equip |4 */
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		card_instance_t *instance = get_card_instance(player, card);

		test_definition_t test;
		new_default_test_definition(&test, TYPE_INSTANT | TYPE_INTERRUPT, "Select an Instant card to imprint.");
		int result = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MAX_CMC, -1, &test);
		int id = -1;
		if( result > -1 ){
			id = get_id(player, result);
			rfg_card_in_hand(player, result);
		}
		instance->targets[2].card = id;
		if( id > -1 ){
			create_card_name_legacy(player, card, id);
		}
	}

	int packets;
	if( get_card_instance(player, card)->targets[2].card > -1 &&
		(packets = equipped_creature_deals_damage(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE|DDBM_MUST_DAMAGE_PLAYER|
													DDBM_TRIGGER_OPTIONAL)) )
	{
		for (; packets > 0; --packets){
			copy_spell(player, get_card_instance(player, card)->targets[2].card);
		}
	}

	return vanilla_equipment(player, card, event, 4, 0, 0, 0, 0);
}

int card_spire_golem(int player, int card, event_t event){
	/* CARD_ID_SPIRE_GOLEM	6964
	Spire Golem	|6
	Artifact Creature - Golem 2/4
	Affinity for |H1Islands (This spell costs |1 less to cast for each |H2Island you control.)
	Flying */

	affinity(player, card, event, TYPE_LAND, SUBTYPE_ISLAND);

	return 0;
}

int card_stand_together(int player, int card, event_t event){
	/* CARD_ID_STAND_TOGETHER	6965
	Stand Together	|3|G|G
	Instant
	Put two +1/+1 counters on target creature and two +1/+1 counters on another target creature. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		int i;
		for(i=0; i<2; i++){
			if( validate_target(player, card, &td, i) ){
				add_1_1_counters(player, card, instance->targets[i].player, instance->targets[i].card, 2);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 2, NULL);
}

int card_stir_the_pride(int player, int card, event_t event){
	/* CARD_ID_STIR_THE_PRIDE	6967
	Stir the Pride	|4|W
	Instant
	Choose one -
	* Creatures you control get +2/+2 until end of turn.
	* Until end of turn, creatures you control gain "Whenever this creature deals damage, you gain that much life."
	Entwine |1|W (Choose both if you pay the entwine cost.) */

	if( event == EVENT_CAN_CAST ){
		return basic_spell(player, card, event);
	}

	if (event == EVENT_RESOLVE_SPELL || (event == EVENT_CAST_SPELL && affect_me(player, card))){
		int choice = DIALOG(player, card, event,
							"+2/+2", 1, 10,	// Choice 1
							"Spirit Link", 1, life[player] >= 10 ? 5 : 15,	// Choice 2.  If can't entwine, pick this only if life is under 10.
							"Entwine", has_mana_multi(player, MANACOST_XW(1,1)), 20);	// Choice 3.  If can entwine, do so.

		if (event == EVENT_CAST_SPELL && affect_me(player, card)){
			if (choice == 3){
				charge_mana_multi(player, MANACOST_XW(1,1));
			}
		} else {	// event == EVENT_RESOLVE_SPELL
			int c, pump = (choice & 1) ? 2 : 0;
			for (c = active_cards_count[player] - 1; c >= 0; --c){
				if (in_play(player, c) && is_what(player, c, TYPE_CREATURE)){
					int legacy = pump_ability_until_eot(player, card, player, c, pump, pump, 0, 0);
					if (choice & 2){
						card_instance_t* leg = get_card_instance(player, legacy);
						if (leg->targets[4].card == -1){
							leg->targets[4].card = 0;
						}
						leg->targets[4].card |= 3;
					}
				}
			}

			kill_card(player, card, KILL_DESTROY);
		}
	}

	return 0;
}

int card_sundering_titan(int player, int card, event_t event){
	/* CARD_ID_SUNDERING_TITAN	6968
	Sundering Titan	|8
	Artifact Creature - Golem 7/10
	When ~ enters the battlefield or leaves the battlefield, choose a land of each basic land type, then destroy those lands. */

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	leaves_play(player, card, event, 1, 1);
	if( event == EVENT_ETB_ABILITY || event == EVENT_LEAVES_PLAY_ABILITY ){
		card_instance_t *instance = get_card_instance(player, card);
		// target each land
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_LAND);
		td.allow_cancel = 0;

		int trgs = 0;

		td.required_subtype = SUBTYPE_SWAMP;
		if( target_available(player, card, &td) ){
			if( select_target(player, card, &td, "Choose a Swamp", &(instance->targets[trgs])) ){
				trgs++;
			}
		}

		td.required_subtype = SUBTYPE_ISLAND;
		if( target_available(player, card, &td) ){
			if( select_target(player, card, &td, "Choose an Island", &(instance->targets[trgs])) ){
				trgs++;
			}
		}

		td.required_subtype = SUBTYPE_FOREST;
		if( target_available(player, card, &td) ){
			if( select_target(player, card, &td, "Choose a Forest", &(instance->targets[trgs])) ){
				trgs++;
			}
		}


		td.required_subtype = SUBTYPE_MOUNTAIN;
		if( target_available(player, card, &td) ){
			if( select_target(player, card, &td, "Choose a Mountain", &(instance->targets[trgs])) ){
				trgs++;
			}
		}


		td.required_subtype = SUBTYPE_PLAINS;
		if( target_available(player, card, &td) ){
			if( select_target(player, card, &td, "Choose a Plains", &(instance->targets[trgs])) ){
				trgs++;
			}
		}

		// Now destroy each land
		int i;
		for(i=0;i<trgs;i++){
			if( instance->targets[i].player != -1 && in_play( instance->targets[i].player, instance->targets[i].card ) ){
				kill_card( instance->targets[i].player, instance->targets[i].card, KILL_DESTROY );
			}
		}
		instance->number_of_targets = 0;
	}

	return 0;
}

int card_surestrike_trident(int player, int card, event_t event){
	/* Surestrike Trident	|2	0x2005872
	 * Artifact - Equipment
	 * Equipped creature has first strike and "|T, Unattach ~: This creature deals damage equal to its power to target player or planeswalker."
	 * Equip |4 */
	if( is_equipping(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		modify_pt_and_abilities(instance->damage_target_player, instance->damage_target_card, event, 0, 0, KEYWORD_FIRST_STRIKE);
	}

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	card_instance_t *instance = get_card_instance(player, card);

	target_definition_t td;
	if( is_equipping(player, card) ){
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;
		default_target_definition(p, c, &td, TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
	}

	enum{
		CHOICE_EQUIP = 1,
		CHOICE_UNATTACH_DAMAGE,
	};

	if( event == EVENT_CAN_ACTIVATE ){
		if( is_equipping(player, card) ){
			int p = instance->damage_target_player;
			int c = instance->damage_target_card;
			if( generic_activated_ability(p, c, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL) ){
				return 1;
			}
		}
		return basic_equipment(player, card, event, 4);
	}

	if( event == EVENT_ACTIVATE ){
		int abils[3] = {0, can_activate_basic_equipment(player, card, event, 4), 0};
		int p = -1;
		int c = -1;
		if( is_equipping(player, card) ){
			p = instance->damage_target_player;
			c = instance->damage_target_card;
			abils[2] = generic_activated_ability(p, c, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL);
		}

		int priority_tap = (current_turn == player && current_phase < PHASE_DECLARE_ATTACKERS) ||
							(current_turn == 1-player && current_phase == PHASE_AFTER_BLOCKING) ? 10 : 1;
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							"Equip", 							abils[1], 5,
							"Tap, unattach and damage target", 	abils[2], priority_tap);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_EQUIP ){
			return basic_equipment(player, card, event, 4);
		}
		if( choice == CHOICE_UNATTACH_DAMAGE ){
			generic_activated_ability(p, c, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, "TARGET_PLAYER_OR_PLANESWALKER");
			if( spell_fizzled != -1 ){
				instance->targets[1].player = instance->damage_target_player;
				instance->targets[1].card = instance->damage_target_card;
				unattach(player, card);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;
		if( choice == CHOICE_EQUIP ){
			return basic_equipment(player, card, event, 4);
		}
		if( choice == CHOICE_UNATTACH_DAMAGE ){
			target_definition_t td2;
			int p = instance->targets[1].player;
			int c = instance->targets[1].card;
			default_target_definition(p, c, &td2, TARGET_TYPE_PLANESWALKER);
			td2.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
			if( validate_target(p, c, &td2, 0) ){
				card_instance_t *eq = get_card_instance(p, c);
				damage_creature(eq->targets[0].player, eq->targets[0].card, get_power(p, c), p, c);
			}
		}
	}

	return 0;
}

int card_sword_of_light_and_shadow(int player, int card, event_t event)
{
    /* Sword of Light and Shadow	|3
     * Artifact - Equipment
     * Equipped creature gets +2/+2 and has protection from |Swhite and from |Sblack.
     * Whenever equipped creature deals combat damage to a player, you gain 3 life and you may return up to one target creature card from your graveyard to your
     * hand.
     * Equip |2 */
	int packets;
	if ((packets = equipped_creature_deals_damage(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE|DDBM_MUST_DAMAGE_PLAYER)))
	{
		for (; packets > 0; --packets)
		{
			gain_life(player, 3);
			if (any_in_graveyard_by_type(player, TYPE_CREATURE))
			global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_HAND, 0, 1, TYPE_CREATURE, 0, 0, 0, 0, 0, 0, 0, -1, 0);
		}
	}

	return vanilla_equipment(player, card, event, 2, 2, 2, (get_sleighted_protection(player, card, KEYWORD_PROT_BLACK) |
							get_sleighted_protection(player, card, KEYWORD_PROT_WHITE)), 0);
}

int card_sword_of_fire_and_ice(int player, int card, event_t event)
{
	/* Sword of Fire and Ice	|3	0x200144d
	 * Artifact - Equipment
	 * Equipped creature gets +2/+2 and has protection from |Sred and from |Sblue.
	 * Whenever equipped creature deals combat damage to a player, ~ deals 2 damage to any target and you draw a card.
	 * Equip |2 */
	int packets;
	if ((packets = equipped_creature_deals_damage(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE|DDBM_MUST_DAMAGE_PLAYER)))
	{
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		td.allow_cancel = 0;

		card_instance_t* instance = get_card_instance(player, card);

		for (; packets > 0; --packets)
		{
			instance->number_of_targets = 0;
			if (can_target(&td) && pick_target(&td, "TARGET_ANY"))
				damage_target0(player, card, 2);
			draw_a_card(player);
		}

	}

	return vanilla_equipment(player, card, event, 2, 2, 2, (get_sleighted_protection(player, card, KEYWORD_PROT_BLUE) |
							get_sleighted_protection(player, card, KEYWORD_PROT_RED)), 0);
}

int card_talon_of_pain(int player, int card, event_t event){
	/* Talon of Pain	|4	0x2005877
	 * Artifact
	 * Whenever a source you control other than ~ deals damage to an opponent, put a charge counter on ~.
	 * |X, |T, Remove X charge counters from ~: ~ deals X damage to any target. */
	card_instance_t* damage = damage_being_dealt(event);
	if (damage &&
		damage->damage_source_player == player && damage->damage_source_card != card &&
		damage->damage_target_player == 1-player && damage->damage_target_card == -1 &&
		! damage_is_to_planeswalker(damage) )
	{
		add_counter(player, card, player, card, COUNTER_CHARGE);
	}

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	if( event == EVENT_CAN_ACTIVATE ){
		return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST0, 0, &td, NULL);
	}

	if( event == EVENT_ACTIVATE ){
		int amount = count_counters(player, card, COUNTER_CHARGE);
		if( ! amount ){
			ai_modifier-=25;
		}
		if( charge_mana_for_activated_ability(player, card, MANACOST0) ){
			while( ! has_mana(player, COLOR_ANY, amount) ){
					amount--;
			}
			if( ! amount ){
				ai_modifier-=25;
			}
			if( player == HUMAN ){
				amount = choose_a_number(player, "How many charge counters will you remove?", amount);
				if( amount > count_counters(player, card, COUNTER_CHARGE) || amount < 0 ){
					spell_fizzled = 1;
					return 0;
				}
			}
			charge_mana(player, COLOR_ANY, amount);
			if( spell_fizzled != 1 ){
				if (can_target(&td) && pick_target(&td, "TARGET_ANY")){
				get_card_instance(player, card)->info_slot = amount;
				remove_counters(player, card, player, card, COUNTER_CHARGE, amount);
				}
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			damage_target0(player, card, get_card_instance(player, card)->info_slot);
		}
	}

	return 0;
}

int card_tangle_golem(int player, int card, event_t event){
	/* CARD_ID_TANGLE_GOLEM	6974
	Tangle Golem	|7
	Artifact Creature - Golem 5/4
	Affinity for |H1Forests (This spell costs |1 less to cast for each |H2Forest you control.) */

	affinity(player, card, event, TYPE_LAND, SUBTYPE_FOREST);

	return 0;
}

int card_test_of_faith(int player, int card, event_t event){
	/* CARD_ID_TEST_OF_FAITH	6980
	Test of Faith	|1|W
	Instant
	Prevent the next 3 damage that would be dealt to target creature this turn. For each 1 damage prevented this way, put a +1/+1 counter on that creature. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td)  ){
			prevent_the_next_n_damage(player, card, instance->targets[0].player, instance->targets[0].card, 3, PREVENT_ADD_1_1_COUNTER, 0, 0);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_thought_dissector(int player, int card, event_t event){
	/*
	Thought Dissector |4
	Artifact
	{X}, {T}: Target opponent reveals cards from the top of his or her library until an artifact card or X cards are revealed,
				whichever comes first. If an artifact card is revealed this way, put it onto the battlefield under your control and
				sacrifice ~. Put the rest of the revealed cards into that player's graveyard.
	*/
	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			test_definition_t test;
			default_test_definition(&test, TYPE_ARTIFACT);
			SET_BYTE0(test.qty) = 1; // Stops whenever you find one artifact
			SET_BYTE1(test.qty) = instance->info_slot; // Reveal up to "info_slot" cards
			int result = reveal_card_until_you_reveal_test(player, instance->targets[0].player, &test, RCUYRT_REVEAL_UP_TO_X | RCUYRT_OPPONENT_REVEAL |
															RCUYRT_PUT_TEST_INTO_PLAY | RCUYRT_MILL_REST | RCUYRT_RETURN_ADDED_CARD);
			if( result >= 0 ){
				kill_card(instance->parent_controller, instance->parent_card, KILL_SACRIFICE);
			}
		}
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_ONLY_TARGET_OPPONENT, MANACOST_X(-1), 0,
									&td, "TARGET_PLAYER");
}

int card_thunderstaff(int player, int card, event_t event)
{
	/*
	Thunderstaff |3
	Artifact
	As long as ~ is untapped, if a creature would deal combat damage to you, prevent 1 of that damage.
	{2}, {T}: Attacking creatures get +1/+0 until end of turn.
	*/
	card_instance_t* damage = combat_damage_being_prevented(event);
	if( damage && !is_tapped(player, card) && !is_humiliated(player, card, AL_STATIC) && (damage->targets[3].player & TYPE_CREATURE) &&
		damage->damage_target_player == player && damage->damage_target_card == -1 && !damage_is_to_planeswalker(damage) )
	{
		prevent_damage(affected_card_controller, affected_card, 1);
	}

	if (event == EVENT_RESOLVE_ACTIVATION)
	{
		card_instance_t *instance = get_card_instance(player, card);

		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE, "");
		test.state = STATE_ATTACKING;
		pump_creatures_until_eot(instance->parent_controller, instance->parent_card, current_turn, 0, 1, 0, 0, 0, &test);
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST_X(2), 0, NULL, NULL);
}

extern int dont_account_for_trinisphere;
int card_trinisphere(int player, int card, event_t event){
  /* Trinisphere	|3
   * Artifact
   * As long as this artifact is untapped, each spell that would cost less than three mana to cast costs three mana to cast. (Additional mana in the cost may be paid with any color of mana or colorless mana. For example, a spell that would cost |1|B to cast costs |2|B to cast instead.) */

	if( ! is_tapped(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		if( event == EVENT_MODIFY_COST_GLOBAL && ! is_what(affected_card_controller, affected_card, TYPE_LAND) ){
			++dont_account_for_trinisphere;
			int cless = get_updated_casting_cost(affected_card_controller, affected_card, -1, event, -1);
			--dont_account_for_trinisphere;
			card_ptr_t* c = cards_ptr[ get_id(affected_card_controller, affected_card)  ];
			int cmc = cless + c->req.req_black + c->req.req_blue + c->req.req_green + c->req.req_red + c->req.req_white;
			if( cmc < 3 ){
				COST_COLORLESS += 3 - cmc;
			}
		}
	}
	return 0;
}

int card_turn_the_table(int player, int card, event_t event){
	/* CARD_ID_TURN_THE_TABLES	6984
	Turn the Tables	|3|W|W
	Instant
	All combat damage that would be dealt to you this turn is dealt to target attacking creature instead. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_ATTACKING;

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td)  ){
			int legacy = create_legacy_effect(player, card, &damage_redirection);
			card_instance_t *leg = get_card_instance(player, legacy);
			leg->targets[0].player = player;
			leg->targets[0].card = -1;
			leg->targets[1] = instance->targets[0];
			instance->number_of_targets = 2;
			leg->targets[2].player = 1;
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

int card_vex(int player, int card, event_t event){
	/* CARD_ID_VEX	6988
	Vex	|2|U
	Instant
	Counter target spell. That spell's controller may draw a card. */

	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	counterspell_target_definition(player, card, &td, 0);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if (counterspell_validate(player, card, &td, 0)){
			real_counter_a_spell(player, card, instance->targets[0].player, instance->targets[0].card);
			draw_some_cards_if_you_want(player, card, instance->targets[0].player, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_COUNTERSPELL, &td, NULL, 0, NULL);
}

int card_viridian_acolyte(int player, int card, event_t event)
{
	/* Viridian Acolyte |G
	Creature - Elf Shaman 1/1
	|1, |T: Add one mana of any color to your mana pool. */
	// Also code for: Helionaut (Apocalypse) and Mana Cylix (Planeshift) and used externally

	if (event == EVENT_COUNT_MANA && affect_me(player, card) && CAN_TAP_FOR_MANA(player, card)){
		if( has_mana(player, COLOR_ANY, 1) ){
			declare_mana_available_hex(player, COLOR_TEST_ANY_COLORED, 1);
			declare_mana_available(player, COLOR_COLORLESS, -1); // it seems to work fine in most cases
		}
	}

	if( event == EVENT_CAN_ACTIVATE ){
		if( CAN_TAP_FOR_MANA(player, card) && has_mana(player, COLOR_ANY, 1) && get_card_instance(player, card)->targets[1].player != 1 ){
			return 1;
		}
	}
    // this way AI uses it for all colors correctly even in upkeep. if you change it make sure AI uses the card tapping lands without other activate abilities.
	if( event == EVENT_ACTIVATE ){
		card_instance_t* instance = get_card_instance(player, card);
		int choice = choose_mana_all_one_color(player, COLOR_TEST_ANY_COLORED, 1, "What kind of mana?", COLOR_TEST_COLORLESS);
		if (choice == -1){
			cancel = 1;
			return 0;
		}
		instance->targets[1].player = 1;
		charge_mana(player, COLOR_ANY, 1);
		instance->targets[1].player = 0;
		if (cancel == 1){
			return 0;
		}
		color_t color = choice;
		produce_mana_tapped(player, card, color, 1);
	 }

  return 0;
}

int card_viridian_zealot(int player, int card, event_t event){
	/* CARD_ID_VIRIDIAN_ZEALOT	6990
	Viridian Zealot	|G|G
	Creature - Elf Warrior 2/1
	|1|G, Sacrifice ~: Destroy target artifact or enchantment. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT | TYPE_ENCHANTMENT);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
	}

	return generic_activated_ability(player, card, event, GAA_SACRIFICE_ME | GAA_CAN_TARGET, MANACOST_XG(1, 1), 0, &td, "DISENCHANT");
}

int card_voltaic_construct(int player, int card, event_t event){
	/* CARD_ID_VOLTAIC_CONSTRUCT	6991
	Voltaic Construct	|4
	Artifact Creature - Golem Construct 2/2
	|2: Untap target artifact creature. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);
	td.preferred_controller = player;
	td.special = TARGET_SPECIAL_ARTIFACT_CREATURE;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			untap_card(instance->targets[0].player, instance->targets[0].card);
		}
	}

	return generic_activated_ability(player, card, event, GAA_CAN_TARGET | GAA_LITERAL_PROMPT, MANACOST_X(2), 0,
									&td, "Select target artifact creature.");
}

int card_vulshok_morningstar(int player, int card, event_t event){
	/* CARD_ID_VULSHOK_MORNINGSTAR	6992
	Vulshok Morningstar	|2
	Artifact - Equipment
	Equipped creature gets +2/+2.
	Equip |2 (|2: Attach to target creature you control. Equip only as a sorcery.) */

	return vanilla_equipment(player, card, event, 2, 2, 2, 0, 0);
}

int card_vulshok_war_boar(int player, int card, event_t event){
	/* CARD_ID_VULSHOK_WAR_BOAR	6993
	Vulshok War Boar	|2|R|R
	Creature - Boar Beast 5/5
	When ~ enters the battlefield, sacrifice it unless you sacrifice an artifact. */

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ARTIFACT, "Select an artifact to sacrifice.");
		if( player == AI && ! new_can_sacrifice(player, card, player, &test) ){
			ai_modifier-=100;
		}
	}

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_ARTIFACT, "Select an artifact to sacrifice.");
		int sac = new_sacrifice(player, card, player, SAC_JUST_MARK|SAC_RETURN_CHOICE, &test);
		if (!sac){
			kill_card(player, card, KILL_SACRIFICE);
		}
		else{
			kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
		}
	}

	return 0;
}

int card_wand_of_the_elements(int player, int card, event_t event){
	/* Wand of the Elements	|4
	 * Artifact
	 * |T, Sacrifice |Han Island: Put a 2/2 |Sblue Elemental creature token with flying onto the battlefield.
	 * |T, Sacrifice |Ha Mountain: Put a 3/3 |Sred Elemental creature token onto the battlefield. */

	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	enum{
		CHOICE_SAC_ISLAND = 1,
		CHOICE_SAC_MOUNTAIN
	};

	test_definition_t test;
	new_default_test_definition(&test, TYPE_PERMANENT, get_hacked_land_text(player, card, "Select an %s to sacrifice.", SUBTYPE_ISLAND));
	test.subtype = get_hacked_subtype(player, card, SUBTYPE_ISLAND);

	test_definition_t test2;
	new_default_test_definition(&test2, TYPE_PERMANENT, get_hacked_land_text(player, card, "Select a %s to sacrifice.", SUBTYPE_MOUNTAIN));
	test2.subtype = get_hacked_subtype(player, card, SUBTYPE_MOUNTAIN);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		if( generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL, 0, &test, 0) ){
			return 1;
		}
		if( generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL, 0, &test2, 0) ){
			return 1;
		}
	}

	if( event == EVENT_ACTIVATE ){
		int abils[3] = {
						0,
						generic_activated_ability_with_sacrifice_as_cost(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED, MANACOST0, 0,
																		NULL, NULL, 0, &test, 0),
						generic_activated_ability_with_sacrifice_as_cost(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED, MANACOST0, 0,
																		NULL, NULL, 0, &test2, 0)
		};
		int choice = DIALOG(player, card, event, DLG_RANDOM,
							get_hacked_land_text(player, card, "Sacrifice an %s", SUBTYPE_ISLAND), 	abils[1], 10,
							get_hacked_land_text(player, card, "Sacrifice a %s", SUBTYPE_MOUNTAIN), 	abils[2], 5);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_SAC_ISLAND ){
			return generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL, 0,
																	&test, 0);
		}
		if( choice == CHOICE_SAC_MOUNTAIN ){
			return generic_activated_ability_with_sacrifice_as_cost(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL, 0,
																	&test2, 0);
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_ELEMENTAL, &token);
		if( instance->info_slot == CHOICE_SAC_ISLAND ){
			token.pow = 2;
			token.tou = 2;
			token.key_plus = KEYWORD_FLYING;
			token.color_forced = COLOR_TEST_BLUE;
		}
		if( instance->info_slot == CHOICE_SAC_MOUNTAIN ){
			token.pow = 3;
			token.tou = 3;
			token.color_forced = COLOR_TEST_RED;
		}
		generate_token(&token);
	}

	return 0;
}

int card_well_of_lost_dreams(int player, int card, event_t event){
	/* CARD_ID_WELL_OF_LOST_DREAMS	6995
	 * Well of Lost Dreams	|4
	 * Artifact
	 * Whenever you gain life, you may pay |X, where X is less than or equal to the amount of life you gained. If you do, draw X cards. */
	int amount;
	if( (amount = trigger_gain_life(player, card, event, player, RESOLVE_TRIGGER_MANDATORY)) && in_play(player, card) && has_mana(player, COLOR_COLORLESS, 1)){
		int choice = do_dialog(player, player, card, -1, -1, " Activate the Well\n Pass", 0);
		if( choice == 0 ){
			int old_max_x_value = max_x_value;
			int old_x_value = x_value;
			max_x_value = amount;
			if (charge_mana_while_resolving(player, card, EVENT_RESOLVE_TRIGGER, player, COLOR_COLORLESS, -1)){
				draw_cards(player, x_value);
			}
			max_x_value = old_max_x_value;
			x_value = old_x_value;
		}
	}
	return 0;
}