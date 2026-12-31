#include "manalink.h"
void amass(int player, int card, int amount){
	int count = count_subtype(player, -1, SUBTYPE_ARMY);
	if( count == 1 ){
		int c;
		for (c = 0; c < active_cards_count[player]; ++c)
			if (in_play(player, c) && is_what(player, c, TYPE_CREATURE) && has_subtype(player, c, SUBTYPE_ARMY))
				add_1_1_counters(player, card, player, c, amount);
	}
	else if( count > 1 ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.required_subtype = SUBTYPE_ARMY;
		td.allowed_controller = td.preferred_controller = player;
		td.allow_cancel = 0;
		if( can_target(&td) && new_pick_target(&td, "Select target Army you control.", 0, GS_LITERAL_PROMPT) )
			add_1_1_counters(player, card, get_card_instance(player, card)->targets[0].player, get_card_instance(player, card)->targets[0].card, amount);
	}
	else{
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_ZOMBIE_ARMY, &token);
		token.action = TOKEN_ACTION_ADD_COUNTERS;
		token.action_argument = amount;
		generate_token(&token);
	}
	return;
}

static int war_god_eternal(int player, int card, event_t event){
	leaves_play(player, card, event, 1, 0);
	int kc;
	card_instance_t* inst;
	if( event == EVENT_LEAVES_PLAY_ABILITY && (kc = (inst = get_card_instance(player, card))->kill_code) ){
		int owner, position, iid;
		if ( ((kc < KILL_EXILE && find_in_owners_graveyard(player, card, &owner, &position)) || (kc == KILL_EXILE && ((position = find_iid_in_rfg((owner = get_owner(player, card)), (iid = inst->original_internal_card_id)))>= 0))) && ( do_dialog(player, player, card, -1, -1, " Put into library\n Pass", 0) ==  0 )){
			if( kc < KILL_EXILE ){
				iid = get_grave(owner)[position];
				obliterate_card_in_grave(owner, position);
			}
			else{
				remove_card_from_rfg_by_position(owner, position);
			}
			put_iid_under_the_first_x_cards_of_library(owner, iid, 2);
		}
	}
	return 0;
}

	/*
	CARD_ID_AHN_CROP_INVADER	19801
	Ahn-Crop Invader	|2|R
	Creature - Zombie Minotaur Warrior 2/2
	As long as it's your turn, ~ has first strike.
	|1, Sacrifice another creature: ~ gets +2/+0 until end of turn.
	*/

	/*
	CARD_ID_AID_THE_FALLEN	19802
	Aid the Fallen	|1|B
	Sorcery
	Choose one or both -
	* Return target creature card from your graveyard to your hand.
	* Return target planeswalker card from your graveyard to your hand.
	*/

int card_ajani_the_greathearted(int player, int card, event_t event){
	/*
	CARD_ID_AJANI_THE_GREATHEARTED	19803
	Ajani, the Greathearted	|2|G|W
	Legendary Planeswalker - Ajani (5)
	Creatures you control have vigilance.
	+1: You gain 3 life.
	-2: Put a +1/+1 counter on each creature you control and a loyalty counter on each other planeswalker you control.
	*/
	check_legend_rule(player, card, event);

	boost_subtype(player, card, event, -1, 0,0, 0, SP_KEYWORD_VIGILANCE, BCT_CONTROLLER_ONLY | BCT_INCLUDE_SELF);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	enum{
		CHOICE_LIFE = 1,
		CHOICE_COUNTERS_TO_ALL,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Gain 3 life", 									1, 	5, 		+1,
							"Add counters", 	1, 	10, 	-2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_LIFE ){
			gain_life(player, 3);
		}

		if( choice == CHOICE_COUNTERS_TO_ALL){
			int k;
			for(k=active_cards_count[player]-1; k>-1; k--){
				if( in_play(player, k) ){
					if( is_what(player, k, TYPE_CREATURE) ){
						add_1_1_counter(player, card, player, k);
					}
					if( is_planeswalker(player, k) && k!= instance->parent_card ){
						add_counter(player, card, player, k, COUNTER_LOYALTY);
					}
				}
			}
		}
	}

	return planeswalker(player, card, event, 5);
}

int card_angraths_rampage(int player, int card, event_t event){
	/*
	CARD_ID_ANGRATHS_RAMPAGE	19804
	Angrath's Rampage	|B|R
	Sorcery
	Choose one -
	* Target player sacrifices an artifact.
	* Target player sacrifices a creature.
	* Target player sacrifices a planeswalker.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance( player, card );

	enum{
		CHOICE_ARTIFACT = 1,
		CHOICE_CREATURE,
		CHOICE_PLANESWALKER
	};

	if( event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Target sacrifices an artifact", 1, 5,
								"Target sacrifices a creature", 1, 5,
								"Target sacrifices a planeswalker", 1, 5);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_PLAYER", 1, NULL);
	}

	if( event == EVENT_RESOLVE_SPELL){
		if( valid_target(&td) ){
			type_t type; 
			if( instance->info_slot == CHOICE_ARTIFACT )
				type = TYPE_ARTIFACT;
			else if( instance->info_slot == CHOICE_CREATURE )
				type = TYPE_CREATURE;
			else
				type = TARGET_TYPE_PLANESWALKER;

			char typetext[100], prompt[200];
			if (ai_is_speculating == 1)
				prompt[0] = 0;
			else
				scnprintf(prompt, 200, "Select a %s to_sacrifice.", type_text(typetext, 100, type, 0));

			test_definition_t test;
			new_default_test_definition(&test, type, prompt);
			new_sacrifice(player, card, instance->targets[0].player, SAC_CAUSED|SAC_NO_CANCEL, &test);

		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_angrath_captain_of_chaos(int player, int card, event_t event){
	/*
	CARD_ID_ANGRATH_CAPTAIN_OF_CHAOS	19805
	Angrath, Captain of Chaos	|2|BR|BR
	Legendary Planeswalker - Angrath (5)
	Creatures you control have menace.
	-2: Amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);
	boost_subtype(player, card, event, -1, 0,0, 0,SP_KEYWORD_MENACE, BCT_INCLUDE_SELF | BCT_CONTROLLER_ONLY);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Amass 2", 1, 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		amass(player, card, 2);
	}

	return planeswalker(player, card, event, 5);
}

int card_arboreal_grazer(int player, int card, event_t event){
	/*
	CARD_ID_ARBOREAL_GRAZER	19806
	Arboreal Grazer	|G
	Creature - Beast 0/3
	Reach
	When ~ enters the battlefield, you may put a land card from your hand onto the battlefield tapped.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_AI(player));

	if( event == EVENT_ETB_ABILITY ){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_LAND, "Select a land card.");
		test.zone = TARGET_ZONE_HAND;
		if( check_battlefield_for_special_card(player, card, player, 0, &test) ){
			new_global_tutor(player, player, TUTOR_FROM_HAND, TUTOR_PLAY_TAPPED, 0, AI_MAX_VALUE, &test);
		}
	}

	return 0;
}

	/*
	CARD_ID_ARLINNS_WOLF	19807 => 0x200f962 card_outland_boar
	Arlinn's Wolf	|2|G
	Creature - Wolf 3/2
	~ can't be blocked by creatures with power 2 or less.
	*/

int card_arlinn_voice_of_the_pack(int player, int card, event_t event){
	/*
	CARD_ID_ARLINN_VOICE_OF_THE_PACK	19808
	Arlinn, Voice of the Pack	|4|G|G
	Legendary Planeswalker - Arlinn (7)
	Each creature you control that's a Wolf or a Werewolf enters the battlefield with an additional +1/+1 counter on it.
	-2: Create a 2/2 |Sgreen Wolf creature token.
	*/
	check_legend_rule(player, card, event);

	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		if( event == EVENT_CAST_SPELL || event == EVENT_ENTERING_THE_BATTLEFIELD_AS_CLONE ){
			if( affected_card_controller == player ){

				test_definition_t test;
				default_test_definition(&test, TYPE_CREATURE);
				test.subtype = SUBTYPE_WOLF;
				test.sub2 = SUBTYPE_WEREWOLF;
				test.subtype_flag = F2_MULTISUBTYPE;
				if( new_make_test_in_play(affected_card_controller, affected_card, -1, &test) ){
					enters_the_battlefield_with_counters(affected_card_controller, affected_card, event, COUNTER_P1_P1, 1);
				}
			}
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 7);
	}

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Create a Wolf", 1, 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		generate_token_by_id(player, card, CARD_ID_WOLF);
	}

	return planeswalker(player, card, event, 7);
}

int card_ashioks_skulker(int player, int card, event_t event){
	/*
	CARD_ID_ASHIOKS_SKULKER	19809
	Ashiok's Skulker	|4|U
	Creature - Nightmare 3/5
	|3|U: ~ can't be blocked this turn.
	*/
	return generic_shade(player, card, event, 0, MANACOST_XU(3, 1), 0, 0, 0, SP_KEYWORD_UNBLOCKABLE);
}

int card_ashiok_dream_render(int player, int card, event_t event){
	/*
	CARD_ID_ASHIOK_DREAM_RENDER	19810
	Ashiok, Dream Render	|1|UB|UB
	Legendary Planeswalker - Ashiok (5)
	Spells and abilities your opponents control can't cause their controller to search their library.
	-1: Target player puts the top four cards of their library into their graveyard. Then exile each opponent's graveyard.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Mill 4, then exile opp's graveyard", can_target(&td), 5, -1);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_PLAYER", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		mill(instance->targets[0].player, 4);
		rfg_whole_graveyard(1-player);
	}

	return planeswalker(player, card, event, 5);
}

	/*
	CARD_ID_AVEN_ETERNAL	19811
	Aven Eternal	|2|U
	Creature - Zombie Bird Warrior 2/2
	Flying
	When ~ enters the battlefield, amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_AWAKENING_OF_VITU_GHAZI	19812
	Awakening of Vitu-Ghazi	|3|G|G
	Instant
	Put nine +1/+1 counters on target land you control. It becomes a legendary 0/0 Elemental creature with haste named Vitu-Ghazi. It's still a land.
	*/

	/*
	CARD_ID_BAND_TOGETHER	19813
	Band Together	|2|G
	Instant
	Up to two target creatures you control each deal damage equal to their power to another target creature.
	*/

	/*
	CARD_ID_BANEHOUND	19814 => 0x200778f card_rakdos_ragemutt
	Banehound	|B
	Creature - Nightmare Hound 1/1
	Lifelink, haste
	*/

int card_battlefield_promotion(int player, int card, event_t event){
	/*
	CARD_ID_BATTLEFIELD_PROMOTION	19815
	Battlefield Promotion	|1|W
	Instant
	Put a +1/+1 counter on target creature. That creature gains first strike until end of turn. You gain 2 life.
	*/
	if (!IS_GS_EVENT(player, card, event)){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = player;

	if (event == EVENT_RESOLVE_SPELL){
		if (valid_target(&td)){
			card_instance_t* inst = get_card_instance(player, card);
			pump_ability_until_eot(player, card, inst->targets[0].player, inst->targets[0].card,
								   0, 0, KEYWORD_FIRST_STRIKE, SP_KEYWORD_0);
			add_1_1_counter(player, card, inst->targets[0].player, inst->targets[0].card);
			gain_life(player, 2);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_CREATURE", 1, NULL);
}

	/*
	CARD_ID_BIOESSENCE_HYDRA	19816
	Bioessence Hydra	|3|G|U
	Creature - Hydra Mutant 4/4
	Trample
	~ enters the battlefield with a +1/+1 counter on it for each loyalty counter on planeswalkers you control.
	Whenever one or more loyalty counters are put on planeswalkers you control, put that many +1/+1 counters on ~.
	*/

int card_blast_zone(int player, int card, event_t event){
	/*
	CARD_ID_BLAST_ZONE	19817
	Blast Zone	""
	Land
	~ enters the battlefield with a charge counter on it.
	|T: Add |C.
	|X|X, |T: Put X charge counters on ~.
	|3, |T, Sacrifice ~: Destroy each nonland permanent with converted mana cost equal to the number of charge counters on ~.
	*/
	enters_the_battlefield_with_counters(player, card, event, COUNTER_CHARGE, 1);

	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	enum{
		CHOICE_MANA = 1,
		CHOICE_COUNTERS,
		CHOICE_DETONATE
	};

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_ACTIVATE ){
		instance->info_slot = 0;
		int choice = CHOICE_MANA;
		if( ! paying_mana() ){
			int abil_counter = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL);
			int abil_detonate = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED | GAA_SACRIFICE_ME, MANACOST_X(4), 0, NULL, NULL);
			choice = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE,
							"Produce mana", 1, 8,
							"Add charge counter", abil_counter, 1,
							"Detonate", abil_detonate, 1);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}
		instance->info_slot = choice;
		if( choice == CHOICE_MANA ){
			return mana_producer(player, card, event);
		}
		if( choice == CHOICE_COUNTERS ){
			int cta = choose_a_number(player, "Add how many counters?", round_down_value(has_mana(player, COLOR_ANY, 1)-1));
			if( cta > -1 ){
				add_state(player, card, STATE_TAPPED);
				tapped_for_mana_color = -1;
			}
			else{
				spell_fizzled = 1;
			}
			if( charge_mana_for_activated_ability(player, card, MANACOST_X(2*cta)) ){
				add_state(player, card, STATE_TAPPED);
				tapped_for_mana_color = -1;
				instance->targets[9].card = cta;
			}
			else{
				remove_state(player, card, STATE_TAPPED);
				spell_fizzled = 1;
			}
			if( ai_is_speculating == 1 ){
				int most_common = get_most_common_cmc_nonland(1-player);
				int counters = count_counters(player, card, COUNTER_CHARGE);
				/* Moderately high modifier to increase towards most common.  If at most common or higher, and the AI doesn't want to sacrifice (perhaps it has better
				* permanents at that cmc), then tiny modifier for more counters so it increases until it finds a cmc it's willing to sacrifice at. */
				ai_modifier += (player == AI ? 1 : -1) * (counters <= most_common ? 32 : 4) * counters;
			}
			tapped_for_mana_color = -1;
		}
		if( choice == CHOICE_DETONATE ){
			add_state(player, card, STATE_TAPPED);
			if( !generic_activated_ability(player, card, event, GAA_SACRIFICE_ME, MANACOST_X(3), 0, NULL, NULL) ){
				remove_state(player, card, STATE_TAPPED);
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot == CHOICE_COUNTERS ){
			add_counters(player, card, instance->parent_controller, instance->parent_card, COUNTER_CHARGE, instance->targets[9].card);
		}
		if( instance->info_slot == CHOICE_DETONATE ){
			test_definition_t test;
			default_test_definition(&test, TYPE_LAND);
			test.type_flag = DOESNT_MATCH;
			test.cmc = count_counters(player, card, COUNTER_CHARGE);
			new_manipulate_all(player, card, ANYBODY, &test, ACT_KILL_DESTROY);
		}
	}

	return 0;
}

	/*
	CARD_ID_BLEEDING_EDGE	19818
	Bleeding Edge	|1|B|B
	Sorcery
	Up to one target creature gets -2/-2 until end of turn. Amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_BLINDBLAST	19819
	Blindblast	|2|R
	Instant
	~ deals 1 damage to target creature. That creature can't block this turn.
	Draw a card.
	*/

	/*
	CARD_ID_BLOOM_HULK	19820
	Bloom Hulk	|3|G
	Creature - Plant Elemental 4/4
	When ~ enters the battlefield, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

int card_bolass_citadel(int player, int card, event_t event){
	/*
	CARD_ID_BOLASS_CITADEL	19821
	Bolas's Citadel	|3|B|B|B
	Legendary Artifact
	You may look at the top card of your library any time.
	You may play the top card of your library. If you cast a spell this way, pay life equal to its converted mana cost rather than pay its mana cost.
	|T, Sacrifice ten nonland permanents: Each opponent loses 10 life.
	*/
	if( ! IS_GAA_EVENT(event) ){
		return 0;
	}

	test_definition_t test;
	new_default_test_definition(&test, TYPE_LAND, "Select an nonland permanent to sacrifice.");
	test.qty = 10;
	test.type_flag = DOESNT_MATCH;

	if( event == EVENT_CAN_ACTIVATE ){
		int iid = deck_ptr[player][0];
		if( !IS_AI(player) && iid != -1 && can_legally_play_iid_now(player, iid, event) < 99 )
			return 1;
		if( iid != -1 && (is_what(-1, iid, TYPE_LAND) || can_pay_life_as_cost_for_spells_or_activated_abilities(player, get_cmc_by_internal_id(iid))) )
			return can_legally_play_iid_now(player, iid, event);

		return( (generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL) && new_can_sacrifice_as_cost(player, card, &test)) );
	}

	enum{
		CHOICE_REVEAL = 1,
		CHOICE_PLAY,
		CHOICE_SACLIFE
	};

	if( event == EVENT_ACTIVATE ){
		int iid = deck_ptr[player][0];
		int ab1 = !IS_AI(player) && deck_ptr[player][0] != -1;
		int ab2 = deck_ptr[player][0] != -1 && (is_what(-1, iid, TYPE_LAND) || can_pay_life_as_cost_for_spells_or_activated_abilities(player, get_cmc_by_internal_id(iid))) && can_legally_play_iid_now(player, deck_ptr[player][0], event);
		int ab3 = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL) && new_can_sacrifice_as_cost(player, card, &test);
		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1,
							"Check top card of deck", ab1, 0,
							"Play top card", ab2, 10,
							"Sac 10 nonland permanents", ab3, 10);
		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_REVEAL ){
			show_deck( player, deck_ptr[player], 1, "Here's the top card of your deck", 0, str_Done );
			spell_fizzled = 1;
		}
		if( choice == CHOICE_PLAY ){
			lose_life(player, get_cmc_by_internal_id(iid));
			play_card_in_deck_for_free(player, player, 0);
			cant_be_responded_to = 1;
			spell_fizzled = 1;
		}
		if( choice == CHOICE_SACLIFE ){
			if( generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST0, 0, NULL, NULL) ){
				int sac[10] = {0};
				int good = 1;
				test.qty = 1;
				int i;
				for(i=0; i<10; i++){
					sac[i] = new_sacrifice(player, card, player, SAC_AS_COST | SAC_JUST_MARK | SAC_RETURN_CHOICE, &test);
					if( ! sac[i] ){
						remove_state(player, card, STATE_TAPPED);
						good = 0;
						cancel = 1;
						break;
					}
				}
				for(i=0; i<10; i++){
					if( sac[i] ){
						spell_fizzled = 1;
					//	remove_state(player, card, STATE_TAPPED);
						state_untargettable(BYTE2(sac[i]), BYTE3(sac[i]), 0);
					}
				}
				if( good ){
					for(i=0; i<10; i++){
						if( sac[i] ){
							kill_card(BYTE2(sac[i]), BYTE3(sac[i]), KILL_SACRIFICE);
						}
					}
				}
			}
		}
	}

	if( event == EVENT_RESOLVE_ACTIVATION )
		if( get_card_instance(player, card)->info_slot == CHOICE_SACLIFE )
			lose_life(1-player, 10);

	return 0;
}

	/*
	CARD_ID_BOLT_BEND	19822
	Bolt Bend	|3|R
	Instant
	This spell costs |3 less to cast if you control a creature with power 4 or greater.
	Change the target of target spell or ability with a single target.
	*/

	/*
	CARD_ID_BOND_OF_DISCIPLINE	19823
	Bond of Discipline	|4|W
	Sorcery
	Tap all creatures your opponents control. Creatures you control gain lifelink until end of turn.
	*/

	/*
	CARD_ID_BOND_OF_FLOURISHING	19824
	Bond of Flourishing	|1|G
	Sorcery
	Look at the top three cards of your library. You may reveal a permanent card from among them and put it into your hand. Put the rest on the bottom of your library in any order. You gain 3 life.
	*/

	/*
	CARD_ID_BOND_OF_INSIGHT	19825
	Bond of Insight	|3|U
	Sorcery
	Each player puts the top four cards of their library into their graveyard. Return up to two instant and/or sorcery cards from your graveyard to your hand. Exile ~.
	*/

	/*
	CARD_ID_BOND_OF_PASSION	19826
	Bond of Passion	|4|R|R
	Sorcery
	Gain control of target creature until end of turn. Untap that creature. It gains haste until end of turn. ~ deals 2 damage to any other target.
	*/

	/*
	CARD_ID_BOND_OF_REVIVAL	19827
	Bond of Revival	|4|B
	Sorcery
	Return target creature card from your graveyard to the battlefield. It gains haste until your next turn.
	*/

	/*
	CARD_ID_BULWARK_GIANT	19828 => 0x200f33b card_arborback_stomper
	Bulwark Giant	|5|W
	Creature - Giant Soldier 3/6
	When ~ enters the battlefield, you gain 5 life.
	*/

	/*
	CARD_ID_BURNING_PROPHET	19829
	Burning Prophet	|1|R
	Creature - Human Wizard 1/3
	Whenever you cast a noncreature spell, ~ gets +1/+0 until end of turn, then scry 1.
	*/

	/*
	CARD_ID_CALLOUS_DISMISSAL	19830
	Callous Dismissal	|1|U
	Sorcery
	Return target nonland permanent to its owner's hand.
	Amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

int card_casualties_of_war(int player, int card, event_t event){
	/*
	CARD_ID_CASUALTIES_OF_WAR	19831
	Casualties of War	|2|B|B|G|G
	Sorcery
	Choose one or more -
	* Destroy target artifact.
	* Destroy target creature.
	* Destroy target enchantment.
	* Destroy target land.
	* Destroy target planeswalker.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_ENCHANTMENT);

	target_definition_t td3;
	default_target_definition(player, card, &td3, TYPE_LAND);

	target_definition_t td4;
	default_target_definition(player, card, &td4, TARGET_TYPE_PLANESWALKER);

	card_instance_t *instance = get_card_instance(player, card);


	if( event == EVENT_CAN_CAST && (can_target(&td) || can_target(&td1) || can_target(&td2)|| can_target(&td3) || can_target(&td4)) ){
		return basic_spell(player, card, event);
	}

	if(event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		int i;
		for(i=0; i<10; i++){
			instance->targets[i].player = instance->targets[i].card = -1;
		}
		if( can_target(&td) ){
			if( new_pick_target(&td, "TARGET_ARTIFACT", 0, 0) ){
				state_untargettable(instance->targets[0].player, instance->targets[0].card, 1);
				int pos = instance->number_of_targets+4;
				instance->targets[pos].player = 1<<0;
			}
		}
		if( can_target(&td1) ){
			if( new_pick_target(&td1, "TARGET_CREATURE", -1, 0) ){
				int tt = instance->number_of_targets-1;
				state_untargettable(instance->targets[tt].player, instance->targets[tt].card, 1);
				int pos = instance->number_of_targets+4;
				instance->targets[pos].player = 1<<1;
			}
		}
		if( can_target(&td2) ){
			if( new_pick_target(&td2, "TARGET_ENCHANTMENT", -1, 0) ){
				int pos = instance->number_of_targets+4;
				instance->targets[pos].player = 1<<2;
			}
		}
		if( can_target(&td3) ){
			if( new_pick_target(&td3, "TARGET_LAND", -1, 0) ){
				int pos = instance->number_of_targets+4;
				instance->targets[pos].player = 1<<3;
			}
		}
		if( can_target(&td4) ){
			if( new_pick_target(&td4, "TARGET_PLANESWALKER", -1, 0) ){
				int pos = instance->number_of_targets+4;
				instance->targets[pos].player = 1<<4;
			}
		}
		for(i=0; i<5; i++){
			if( instance->targets[i].player != -1 && instance->targets[i].card != -1 ){
				state_untargettable(instance->targets[i].player, instance->targets[i].card, 0);
			}
		}
		if( instance->number_of_targets == 0 ){
			spell_fizzled = 1;
		}
	}
	if(event == EVENT_RESOLVE_SPELL ){
		int i;
		for(i=0; i<instance->number_of_targets; i++){
			int good = 0;
			if( instance->targets[i+5].player > -1 ){
				if( (instance->targets[i+5].player & (1<<0)) && validate_target(player, card, &td, i) ){
					good = 1;
				}
				if( (instance->targets[i+5].player & (1<<1)) && validate_target(player, card, &td1, i) ){
					good = 1;
				}
				if( (instance->targets[i+5].player & (1<<2)) && validate_target(player, card, &td2, i) ){
					good = 1;
				}
				if( (instance->targets[i+5].player & (1<<3)) && validate_target(player, card, &td3, i) ){
					good = 1;
				}
				if( (instance->targets[i+5].player & (1<<4)) && validate_target(player, card, &td4, i) ){
					good = 1;
				}
				if( good ){
					kill_card(instance->targets[i].player, instance->targets[i].card, KILL_DESTROY);
				}
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

	/*
	CARD_ID_CENTAUR_NURTURER	19832
	Centaur Nurturer	|3|G
	Creature - Centaur Druid 2/4
	When ~ enters the battlefield, you gain 3 life.
	|T: Add one mana of any color.
	*/

	/*
	CARD_ID_CHAINWHIP_CYCLOPS	19833 (== Siegebreaker Giant from Core Set 2019 and Lambholt Harrier from Midnight Hunt, but neither of those are in)
	Chainwhip Cyclops	|4|R
	Creature - Cyclops Warrior 4/4
	|3|R: Target creature can't block this turn.
	*/

	/*
	CARD_ID_CHALLENGER_TROLL	19834
	Challenger Troll	|4|G
	Creature - Troll 6/5
	Each creature you control with power 4 or greater can't be blocked by more than one creature.
	*/

	/*
	CARD_ID_CHANDRAS_TRIUMPH	19835
	Chandra's Triumph	|1|R
	Instant
	~ deals 3 damage to target creature or planeswalker an opponent controls. ~ deals 5 damage instead if you control a Chandra planeswalker.
	*/

int card_chandra_fire_artisan(int player, int card, event_t event){
	/*
	CARD_ID_CHANDRA_FIRE_ARTISAN	19836
	Chandra, Fire Artisan	|2|R|R
	Legendary Planeswalker - Chandra (4)
	Whenever one or more loyalty counters are removed from ~, she deals that much damage to target opponent or planeswalker.
	+1: Exile the top card of your library. You may play it this turn.
	-7: Exile the top seven cards of your library. You may play them this turn.
	*/
	check_legend_rule(player, card, event);
	if( event == EVENT_COUNTERS && affect_me(player, card) && counters_added < 0 ){
		target_definition_t td;
		opponent_or_pw_target_definition(player, card, &td);
		if( can_target(&td) && new_pick_target(&td, "TARGET_OPPONENT_OR_PLANESWALKER", 0, 1) )
			damage_target0(player, card, -counters_added);
	}
	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	enum{
		CHOICE_ONE = 1,
		CHOICE_SEVEN,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Exile one card", 			1, 	5, 		+1,
							"Exile seven cards", 	1, 	10, 	-7);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_ONE ){
			int iid = deck_ptr[player][0];
			if( iid != -1)
			{
				rfg_top_card_of_deck(player);
				create_may_play_card_from_exile_effect(player, card, player, cards_data[iid].id, MPCFE_UNTIL_EOT);
			}
		}

		if( choice == CHOICE_SEVEN){
			int i;
			for(i=0; i<7;i++){
				int iid = deck_ptr[player][0];
				if( iid != -1)
				{
					rfg_top_card_of_deck(player);
					create_may_play_card_from_exile_effect(player, card, player, cards_data[iid].id, MPCFE_UNTIL_EOT);
				}
			}
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_CHARITY_EXTRACTOR	19837 => 0x200415c card_child_of_night
	Charity Extractor	|3|B
	Creature - Human Knight 1/5
	Lifelink
	*/

	/*
	CARD_ID_CHARMED_STRAY	19838
	Charmed Stray	|W
	Creature - Cat 1/1
	Lifelink
	When ~ enters the battlefield, put a +1/+1 counter on each other creature you control named ~.
	*/

int card_command_the_dreadhorde(int player, int card, event_t event){
	/*
	CARD_ID_COMMAND_THE_DREADHORDE	19839
	Command the Dreadhorde	|4|B|B
	Sorcery
	Choose any number of target creature and/or planeswalker cards in graveyards. ~ deals damage to you equal to the total converted mana cost of those cards. Put them onto the battlefield under your control.
	*/
	if(!IS_GS_EVENT(player, card, event))
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( (count_graveyard_by_type(player, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER) || count_graveyard_by_type(1-player, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER)) && (! graveyard_has_shroud(player) || ! graveyard_has_shroud(1-player)) ){
			instance->info_slot = 0;
			test_definition_t test;
			new_default_test_definition(&test, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER, "Select any number of creature and/or planeswalker cards.");
			int i, dc, num_chosen = 0, max_targ = count_graveyard_by_type(2, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
			if( max_targ > 10 )
				max_targ = 10;

			APNAP(p, {
				if( count_graveyard_by_type(p, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER) ){
					dc = select_multiple_cards_from_graveyard(player, p, 0, AI_MAX_VALUE, &test, max_targ - num_chosen, &instance->targets[num_chosen]);
					for(i=num_chosen;i<(num_chosen+dc);i++){
						if( instance->targets[i].player > -1 )
							instance->info_slot += get_cmc_by_internal_id(instance->targets[i].card);
					}
					num_chosen += dc;
					if( p==current_turn )
						SET_BYTE1(instance->info_slot) = dc;
				}
			};);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		damage_player(player, BYTE0(instance->info_slot), player, card);
		int i, dc = BYTE1(instance->info_slot);
		for(i=0;i<dc;i++){
			int selected = validate_target_from_grave(player, card, current_turn, i);
			if( selected != -1 ){
				reanimate_permanent(player, card, current_turn, selected, REANIMATE_DEFAULT);
			}
		}
		for(i=dc;i<9;i++){
			int selected = validate_target_from_grave(player, card, 1-current_turn, i);
			if( selected != -1 ){
				reanimate_permanent(player, card, 1-current_turn, selected, REANIMATE_DEFAULT);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

	/*
	CARD_ID_COMMENCE_THE_ENDGAME	19840
	Commence the Endgame	|4|U|U
	Instant
	This spell can't be countered.
	Draw two cards, then amass X, where X is the number of cards in your hand. (Put X +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_CONTENTIOUS_PLAN	19841	->scars_of_mirrodin.c -> Steady Progress
	Contentious Plan	|1|U
	Sorcery
	Proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	Draw a card.
	*/

	/*
	CARD_ID_COURAGE_IN_CRISIS	19842
	Courage in Crisis	|2|G
	Sorcery
	Put a +1/+1 counter on target creature, then proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

static int cruel_celebrant_effect(int player, int card, event_t event){

	//In case something is copying this and then reverts to its original form.
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->damage_target_player > -1 ){
			if( get_id(instance->damage_target_player, instance->damage_target_card) != CARD_ID_CRUEL_CELEBRANT ){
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
				//Will trigger also if this is not a creature when it goes into the graveyard;
				if( ! is_what(p, c, TYPE_CREATURE) ){
					count_for_gfp_ability(player, card, event, player, TYPE_PERMANENT, NULL);
				}
				instance->damage_target_player = instance->damage_target_card = -1;
				remove_status(player, card, STATUS_INVISIBLE_FX);
				if( instance->targets[11].player < 0 ){
					instance->targets[11].player = 0;
				}
				SET_BYTE2(instance->targets[11].player) = 1;
			}
			count_for_gfp_ability(player, card, event, player, TYPE_CREATURE, NULL);
		}
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( result && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		int num = MAX(0, BYTE0(result));
		for (; num > 0; --num){	// so things triggering on losing or gaining life see multiple instances
			lose_life(1-player, 1);
			gain_life(player, 1);
		}
		kill_card(player, card, KILL_EXILE);
	}

	if( event == EVENT_CLEANUP && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}
int card_cruel_celebrant(int player, int card, event_t event){
	/*
	CARD_ID_CRUEL_CELEBRANT	19843
	Cruel Celebrant	|W|B
	Creature - Vampire 1/2
	Whenever ~ or another creature or planeswalker you control dies, each opponent loses 1 life and you gain 1 life.
	*/
	if( is_humiliated(player, card, AL_TRIG) ){
		return 0;
	}

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int found = 0;
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) ){
				card_instance_t *inst = get_card_instance(player, c);
				if( inst->info_slot_fn == cruel_celebrant_effect ){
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
			int legacy = create_targetted_legacy_effect(player, card, &cruel_celebrant_effect, player, card);
			card_instance_t *inst = get_card_instance(player, legacy);
			inst->targets[0].player = player;
			inst->targets[0].card = card;
			inst->number_of_targets = 1;
			add_status(player, legacy, STATUS_INVISIBLE_FX);
		}
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		count_for_gfp_ability(player, card, event, player, TYPE_CREATURE, NULL);
	}

	if( get_card_instance(player, card)->kill_code <= 0 ){
		int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
		if( result ){
			int num = MAX(0, BYTE0(result));
			for (; num > 0; --num){	// so things triggering on losing or gaining life see multiple instances
				lose_life(1-player, 1);
				gain_life(player, 1);
			}
		}
	}

  return 0;
}

	/*
	CARD_ID_CRUSH_DISSENT	19844
	Crush Dissent	|3|U
	Instant
	Counter target spell unless its controller pays |2.
	Amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_CYCLOPS_ELECTROMANCER	19845 => 0x200ff1b card_warfire_javelineer
	Cyclops Electromancer	|4|R
	Creature - Cyclops Wizard 4/2
	When ~ enters the battlefield, it deals X damage to target creature an opponent controls, where X is the number of instant and sorcery cards in your graveyard.
	*/

	/*
	CARD_ID_DAVRIELS_SHADOWFUGUE	19846 => 0x2005dae card_mental_agony
	Davriel's Shadowfugue	|3|B
	Sorcery
	Target player discards two cards and loses 2 life.
	*/

int card_davriel_rogue_shadowmage(int player, int card, event_t event){
	/*
	CARD_ID_DAVRIEL_ROGUE_SHADOWMAGE	19847
	Davriel, Rogue Shadowmage	|2|B
	Legendary Planeswalker - Davriel (3)
	At the beginning of each opponent's upkeep, if that player has one or fewer cards in hand, ~ deals 2 damage to them.
	-1: Target player discards a card.
	*/
	check_legend_rule(player, card, event);

	if( event == EVENT_RESOLVE_SPELL ){
		get_card_instance(player, card)->targets[1].player = 1-player;
	}

	if( get_card_instance(player, card)->targets[1].player > -1 ){
		upkeep_trigger_ability(player, card, event, get_card_instance(player, card)->targets[0].player);

		if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
			int af_player = get_card_instance(player, card)->targets[1].player;
			if( hand_count[af_player] <= 1 ){
				damage_player(af_player, 2, player, card);
			}
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 3);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Target player discards", can_target(&td), 5, -1);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_PLAYER", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		discard(instance->targets[0].player, DISC_CAUSED, player);
	}

	return planeswalker(player, card, event, 3);
}

int card_deathsprout(int player, int card, event_t event){
	/*
	CARD_ID_DEATHSPROUT	19848
	Deathsprout	|1|B|B|G
	Instant
	Destroy target creature. Search your library for a basic land card, put it onto the battlefield tapped, then shuffle your library.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td1) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
			tutor_basic_land(player, 1, 1);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, &td1, "TARGET_CREATURE", 1, NULL);
}

	/*
	CARD_ID_DELIVER_UNTO_EVIL	19849
	Deliver Unto Evil	|2|B
	Sorcery
	Choose up to four target cards in your graveyard. If you control a Bolas planeswalker, return those cards to your hand. Otherwise, an opponent chooses two of them. Leave the chosen cards in your graveyard and put the rest into your hand.
	Exile ~.
	*/

int card_despark(int player, int card, event_t event){
	/*
	CARD_ID_DESPARK	19850
	Despark	|W|B
	Instant
	Exile target permanent with converted mana cost 4 or greater.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.special = TARGET_SPECIAL_CMC_GREATER_OR_EQUAL;
	td.extra = 4;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td, "Select target permanent with converted mana cost 4 or greater.", 1, NULL);
}

	/*
	CARD_ID_DESPERATE_LUNGE	19851
	Desperate Lunge	|1|W
	Instant
	Target creature gets +2/+2 and gains flying until end of turn. You gain 2 life.
	*/

	/*
	CARD_ID_DEVOURING_HELLION	19852
	Devouring Hellion	|2|R
	Creature - Hellion 2/2
	As ~ enters the battlefield, you may sacrifice any number of creatures and/or planeswalkers. If you do, it enters with twice that many +1/+1 counters on it.
	*/

	/*
	CARD_ID_DIABOLICAL_SALVATION	19853
	Diabolical Salvation	|2|R|R|R|R
	Instant
	Split second
	Create four 4/4 |Sred Devil creature tokens with haste and "When this creature dies, create a Treasure token." Sacrifice the Devil tokens at the beginning of the next end step.
	*/

	/*
	CARD_ID_DIVINE_ARROW	19854 => 0x200deb4 card_gideons_reproach
	Divine Arrow	|1|W
	Instant
	~ deals 4 damage to target attacking or blocking creature.
	*/

int card_domris_ambush(int player, int card, event_t event){
	/*
	CARD_ID_DOMRIS_AMBUSH	19855
	Domri's Ambush	|R|G
	Sorcery
	Put a +1/+1 counter on target creature you control. Then that creature deals damage equal to its power to target creature or planeswalker you don't control.
	*/
  if (event == EVENT_CHECK_PUMP && can_play_iid(player, event, get_card_instance(player, card)->internal_card_id))
	{
	  pumpable_power[player] += 1;
	  pumpable_toughness[player] += 1;
	}

  if (!IS_CASTING(player, card, event))
	return 0;

  target_definition_t td_control;
  default_target_definition(player, card, &td_control, TYPE_CREATURE);
  td_control.allowed_controller = td_control.preferred_controller = player;

  target_definition_t td_dont;
  default_target_definition(player, card, &td_dont, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
  td_dont.allowed_controller = td_dont.preferred_controller = 1-player;

  if (event == EVENT_CAN_CAST)
	return can_target(&td_control) && can_target(&td_dont);

  card_instance_t* inst = get_card_instance(player, card);

  if (event == EVENT_CAST_SPELL && affect_me(player, card))
	{
	  inst->number_of_targets = 0;
	  if (new_pick_target(&td_control, "ASHNODS_BATTLEGEAR", 0, 1))
		new_pick_target(&td_dont, "Select target creature or planeswalker you don't control.", 1, 1 | GS_LITERAL_PROMPT);
	}

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (validate_target(player, card, &td_control, 0))
		{
		  add_1_1_counter(player, card, inst->targets[0].player, inst->targets[0].card);
		  if (validate_target(player, card, &td_dont, 1))
			damage_creature(inst->targets[1].player, inst->targets[1].card,
							get_power(inst->targets[0].player, inst->targets[0].card),
							inst->targets[0].player, inst->targets[0].card);
		}

	  kill_card(player, card, KILL_DESTROY);
	}

  return 0;
}
int insist_until_eot(int player, int card, event_t event){
	if( event == EVENT_CAST_SPELL && ! affect_me(player, card) && affected_card_controller == player ){
		if( is_what(affected_card_controller, affected_card, TYPE_CREATURE) ){
			state_untargettable(affected_card_controller, affected_card, 1);
		}
	}
	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me( player, card ) &&
		reason_for_trigger_controller == affected_card_controller
	  ){
		if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && check_state(trigger_cause_controller, trigger_cause, STATE_CANNOT_TARGET) ){
			if(event == EVENT_TRIGGER){
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					state_untargettable(trigger_cause_controller, trigger_cause, 0);
			}
		}
	}

	if( eot_trigger(player, card, event) ){
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}
int card_domri_anarch_of_bolas(int player, int card, event_t event){
	/*
	CARD_ID_DOMRI_ANARCH_OF_BOLAS	19856
	Domri, Anarch of Bolas	|1|R|G
	Legendary Planeswalker - Domri (3)
	Creatures you control get +1/+0.
	+1: Add |R or |G. Creature spells you cast this turn can't be countered.
	-2: Target creature you control fights target creature you don't control.
	*/
	check_legend_rule(player, card, event);

	boost_subtype(player, card, event, -1, 1, 0, 0, 0, BCT_CONTROLLER_ONLY | BCT_INCLUDE_SELF);

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_COUNT_MANA && affect_me(player, card) && instance->targets[9].card > 0 )
		declare_mana_available_hex(player, COLOR_TEST_GREEN | COLOR_TEST_RED, 1);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 3);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = player;
	td.preferred_controller = player;

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);
	td1.allowed_controller = 1-player;
	td1.preferred_controller = 1-player;

	enum{
		CHOICE_MANA_INSIST = 1,
		CHOICE_FIGHT,
	};

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Mana & uncounterable", 	1, 										5, 	+1,
							"Fight!", 					can_target(&td) && can_target(&td1), 	7, 	-2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_MANA_INSIST ){
			produce_mana_any_combination_of_colors(player, COLOR_TEST_GREEN | COLOR_TEST_RED, 1, NULL);
			tapped_for_mana_color = -2;
			create_legacy_effect(player, card, &insist_until_eot);
		}
		if( choice == CHOICE_FIGHT ){
			instance->number_of_targets = 0;
			if( new_pick_target(&td, "Select target creature you control.", 0, 1 | GS_LITERAL_PROMPT) ){
				new_pick_target(&td1, "Select target creature opponent controls.", 1, 1 | GS_LITERAL_PROMPT);
			}
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_FIGHT){
			if( validate_target(player, card, &td, 0) && validate_target(player, card, &td1, 1) ){
				fight(instance->targets[0].player, instance->targets[0].card, instance->targets[1].player, instance->targets[1].card);
			}
		}
	}

	return planeswalker(player, card, event, 3);
}

int card_dovins_veto(int player, int card, event_t event){
	/*
	CARD_ID_DOVINS_VETO	19857
	Dovin's Veto	|W|U
	Instant
	This spell can't be countered.
	Counter target noncreature spell.
	*/
	cannot_be_countered(player, card, event);

	return card_negate(player, card, event);
}

static int effect_prevent_damage_to_or_from_until_my_next_turn(int player, int card, event_t event){
  card_instance_t* damage = damage_being_prevented(event), *instance;
	if(damage && (instance = get_card_instance(player, card)) &&
		((damage->damage_source_card == instance->damage_target_card && damage->damage_source_player == instance->damage_target_player)
		  || (damage->damage_target_card == instance->damage_target_card && damage->damage_target_player == instance->damage_target_player)))
	{
		int amount = damage->info_slot;
		prevent_damage(affected_card_controller, affected_card, amount);
	}

	if (event == EVENT_BEGIN_TURN && current_turn == player)
		kill_card(player, card, KILL_EXILE);

	return 0;
}
int card_dovin_hand_of_control(int player, int card, event_t event){
	/*
	CARD_ID_DOVIN_HAND_OF_CONTROL	19858
	Dovin, Hand of Control	|2|WU
	Legendary Planeswalker - Dovin (5)
	Artifact, instant, and sorcery spells your opponents cast cost |1 more to cast.
	-1: Until your next turn, prevent all damage that would be dealt to and dealt by target permanent an opponent controls.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	if( event == EVENT_MODIFY_COST_GLOBAL && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		if( affected_card_controller == 1-player && is_what(affected_card_controller, affected_card, TYPE_ARTIFACT | TYPE_SPELL) &&
			! is_what(affected_card_controller, affected_card, TYPE_LAND) )
		{
			COST_COLORLESS ++;
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.allowed_controller = 1-player;
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Prevent damage", can_target(&td), 5, -1);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "Select target permanent an opponent controls.", 0, 1 | GS_LITERAL_PROMPT);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if (valid_target(&td)){
			alternate_legacy_text(1, instance->parent_controller, create_targetted_legacy_effect(player, card, &effect_prevent_damage_to_or_from_until_my_next_turn, instance->targets[0].player, instance->targets[0].card));
			if (IS_AI(player) && is_what(instance->targets[0].player, instance->targets[0].card, TYPE_CREATURE))
				ai_modifier += get_power(instance->targets[0].player, instance->targets[0].card) * 12;
		}
	}

	return planeswalker(player, card, event, 5);
}

int card_dreadhorde_arcanist(int player, int card, event_t event){
	/*
	CARD_ID_DREADHORDE_ARCANIST	19859
	Dreadhorde Arcanist	|1|R
	Creature - Zombie Wizard 1/3
	Trample
	Whenever ~ attacks, you may cast target instant or sorcery card with converted mana cost less than or equal to ~'s power from your graveyard without paying its mana cost. If that card would be put into your graveyard this turn, exile it instead.
	*/
	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_AI(player), 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		char buffer[75];
		scnprintf(buffer, 75, " Select an instant or sorcery card with converted mana cost %d or less.", (get_power(player, card)+1));

		test_definition_t test;
		new_default_test_definition(&test, TYPE_SPELL, buffer);
		test.cmc = get_power(player, card)+1;
		test.cmc_flag = F5_CMC_LESSER_THAN_VALUE;

		if( new_special_count_grave(player, &test) ){
			int selected = new_select_a_card(player, player, TUTOR_FROM_GRAVE, 0, AI_MAX_VALUE, -1, &test);
			if( selected != -1 ){
				play_card_in_grave_for_free_and_exile_it(player, player, selected);
			}
		}
	}
	return 0;
}

int card_dreadhorde_butcher(int player, int card, event_t event){
	/*
	CARD_ID_DREADHORDE_BUTCHER	19860
	Dreadhorde Butcher	|B|R
	Creature - Zombie Warrior 1/1
	Haste
	Whenever ~ deals combat damage to a player or planeswalker, put a +1/+1 counter on ~.
	When ~ dies, it deals damage equal to its power to any target.
	*/
	haste(player, card, event);

	if (damage_dealt_by_me(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_MAY_DAMAGE_PLANESWALKER)){
		add_1_1_counter(player, card, player, card);
	}

	if( this_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		td.allow_cancel = 0;

		card_instance_t *instance = get_card_instance(player, card);
		if( can_target(&td) && pick_target(&td, "TARGET_ANY") ){
			damage_target_creature_or_player(instance->targets[0].player, instance->targets[0].card, get_power(player, card), player, card);
		}
	}

	return 0;
}

int card_dreadhorde_invasion(int player, int card, event_t event){
	/*
	CARD_ID_DREADHORDE_INVASION	19861
	Dreadhorde Invasion	|1|B
	Enchantment
	At the beginning of your upkeep, you lose 1 life and amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	Whenever a Zombie token you control with power 6 or greater attacks, it gains lifelink until end of turn.
	*/
	upkeep_trigger_ability(player, card, event, player);

	if (event == EVENT_UPKEEP_TRIGGER_ABILITY){
		lose_life(player, 1);
		amass(player, card, 1);
	}

	if( event == EVENT_DECLARE_ATTACKERS ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		this_test.subtype = SUBTYPE_ZOMBIE;
		this_test.type_flag = F1_IS_TOKEN;
		this_test.power = 5;
		this_test.power_flag = F5_POWER_GREATER_THAN_VALUE;
		store_attackers(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY | DAT_TRACK, player, -1, &this_test);
	}

	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 1);
	if ( event == EVENT_DAT_ABILITY )
	{
		card_instance_t* instance = get_card_instance(player, card);
		int amt = instance->info_slot;
		unsigned char* attackers = (unsigned char*)(&instance->targets[2].player);
		for (--amt; amt >= 0; --amt){
			if (in_play(current_turn, attackers[amt])){
				pump_ability_until_eot(player, card, current_turn, attackers[amt], 0, 0, 0, SP_KEYWORD_LIFELINK);
			}
		}
	}

	return global_enchantment(player, card, event);
}

	/*
	CARD_ID_DREADHORDE_TWINS	19862
	Dreadhorde Twins	|3|R
	Creature - Zombie Jackal Warrior 2/2
	When ~ enters the battlefield, amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	Zombie tokens you control have trample.
	*/

	/*
	CARD_ID_DREADMALKIN	19863
	Dreadmalkin	|B
	Creature - Zombie Cat 1/1
	Menace (This creature can't be blocked except by two or more creatures.)
	|2|B, Sacrifice another creature or planeswalker: Put two +1/+1 counters on ~.
	*/

	/*
	CARD_ID_DUSKMANTLE_OPERATIVE	19864
	Duskmantle Operative	|1|B
	Creature - Human Rogue 2/2
	~ can't be blocked by creatures with power 4 or greater.
	*/

int card_elite_guardmage(int player, int card, event_t event){
	/*
	CARD_ID_ELITE_GUARDMAGE	19865
	Elite Guardmage	|2|W|U
	Creature - Human Wizard 2/3
	Flying
	When ~ enters the battlefield, you gain 3 life and draw a card.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		gain_life(player, 3);
		draw_a_card(player);
	}
	return 0;
}

static int vivien_enable_flash_land(int player, int card, event_t event)
{
  card_instance_t *instance;
  int result;
  target_definition_t td;

  if (event == EVENT_CLEANUP)
  {
    kill_card(player, card, KILL_EXILE);
    return 0;
  }
  if ((1U < (unsigned int)event - (unsigned int)EVENT_RESOLVE_ACTIVATION) &&
      (event != EVENT_ACTIVATE))
  {
    return 0;
  }
  instance = get_card_instance(player, card);
  base_target_definition(player, card, &td, instance->targets[2].player);
  td.illegal_type = instance->targets[2].card;
  td.preferred_controller = player;
  td.allowed_controller = player;
  td.zone = TARGET_ZONE_HAND;
  result = can_play_cards_as_though_they_had_flash(
      player, card, event, &td, (const char *)target_load_pointer(&instance->targets[3]), instance->targets[4].player);
  return result;
}
int card_emergence_zone(int player, int card, event_t event)
{
  /* Emergence Zone	""
   * Land
   * |T: Add |C.
   * |1, |T, Sacrifice this land: You may cast spells this turn as though they had flash. */

  enum
  {
    CHOICE_MANA = 1,
    CHOICE_FLASH = 2
  };

  int mode_or_result;
  int can_flash;
  int tap_check;
  card_instance_t *instance;
  unsigned int can_mana_or_result;
  bool not_can_activate;
  bool not_activate;
  target_definition_t td;
  not_can_activate = event != EVENT_CAN_ACTIVATE;
  not_activate = event != EVENT_ACTIVATE;
  if ((event != EVENT_RESOLVE_ACTIVATION) && (not_activate && not_can_activate))
  {
    return mana_producer(player, card, event);
  }
  base_target_definition(player, card, &td, 0xff);
  td.illegal_type = TYPE_LAND;
  td.preferred_controller = player;
  td.allowed_controller = player;
  td.zone = TARGET_ZONE_HAND;
  if (paying_mana() == 0)
  {
    mode_or_result = can_target(&td);
    can_flash = generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, 9, 3, 0, 0, 0, 0, 0, 0,
                                          NULL, NULL);
    tap_check = is_tapped(player, card);
    if ((tap_check == 0) && (tap_check = is_animated_and_sick(player, card), tap_check == 0))
    {
      tap_check = can_produce_mana(player, card);
      can_mana_or_result = (unsigned int)(tap_check != 0);
    }
    else
    {
      can_mana_or_result = 0;
    }
    mode_or_result =
        dialog_impl(player, card, event, "Add 1", can_mana_or_result, 0xffffffff, "Flash",
                    can_flash, -(unsigned int)(mode_or_result == 0) | 1, 0, 0, 0, 0);
    if (event == EVENT_CAN_ACTIVATE)
    {
      return mode_or_result;
    }
    if (not_activate && not_can_activate)
    {
      if (mode_or_result != CHOICE_FLASH)
      {
        return 0;
      }
      mode_or_result = create_legacy_activate(player, card, vivien_enable_flash_land);
      if (mode_or_result == -1)
      {
        return 0;
      }
      instance = get_card_instance(player, mode_or_result);
      instance->targets[2].card = 1;
      target_store_pointer(&instance->targets[3], (intptr_t)"SELECT_CARD");
      instance->targets[4].player = 0;
      if (stack_size < 1)
      {
        return 0;
      }
      allow_response_to_activation(player, card);
      return 0;
    }
    if (mode_or_result != CHOICE_MANA)
    {
      if (mode_or_result != CHOICE_FLASH)
      {
        return 0;
      }
      add_state(player, card, 0x10);
      generic_activated_ability(player, card, event, 8, 2, 0, 0, 0, 0, 0, 0, NULL, NULL);
      if (spell_fizzled == 1)
      {
        remove_state(player, card, 0x10);
      }
      tapped_for_mana_color = -1;
      return 0;
    }
  }
  else
  {
    if (event == EVENT_CAN_ACTIVATE)
    {
      mode_or_result = is_tapped(player, card);
      if ((mode_or_result == 0) &&
          (mode_or_result = is_animated_and_sick(player, card), mode_or_result == 0))
      {
        mode_or_result = can_produce_mana(player, card);
        can_mana_or_result = (unsigned int)(mode_or_result != 0);
      }
      else
      {
        can_mana_or_result = 0;
      }
      return can_mana_or_result;
    }
    if (not_activate && not_can_activate)
    {
      return 0;
    }
  }
  mana_producer(player, card, event);
  return 0;
}

	/*
	CARD_ID_ENFORCER_GRIFFIN	19867 => 0x401000 vanilla
	Enforcer Griffin	|4|W
	Creature - Griffin 3/4
	Flying
	*/

int card_enter_the_god_eternals(int player, int card, event_t event){
	/*
	CARD_ID_ENTER_THE_GOD_ETERNALS	19868
	Enter the God-Eternals	|2|U|U|B
	Sorcery
	~ deals 4 damage to target creature and you gain life equal to the damage dealt this way. Target player puts the top four cards of their library into their graveyard. Amass 4. (Put four +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );

	target_definition_t td1;
	default_target_definition(player, card, &td1, TARGET_TYPE_PLANESWALKER);
	td1.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_CAN_CAST ){
		if( generic_spell(player, card, event, GS_CAN_TARGET, &td, NULL, 1, NULL) ){
			return can_target(&td1);
		}
	}

	if(event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		if( pick_target(&td, "TARGET_CREATURE") ){
			new_pick_target(&td1, "TARGET_PLAYER_OR_PLANESWALKER", 1, 1);
		}
	}

	if(event == EVENT_RESOLVE_SPELL){
		int valid = 0;
		if( valid_target(&td) ){
			damage_target0(player, card, 4);
			gain_life(player, 4);
			valid++;
		}
		if( validate_target(player, card, &td1, 1) ){
			mill(instance->targets[1].player, 4);
			valid++;
		}
		if( valid ){
			amass(player, card, 4);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_erratic_visionary(int player, int card, event_t event){
	/*
	CARD_ID_ERRATIC_VISIONARY	19869
	Erratic Visionary	|1|U
	Creature - Human Wizard 1/3
	|1|U, |T: Draw a card, then discard a card.
	*/
	if (event == EVENT_RESOLVE_ACTIVATION){
		draw_cards(player, 1);
		discard(player, 0, player);
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED, MANACOST_XU(1, 1), 0, NULL, NULL);
}

	/*
	CARD_ID_ETERNAL_SKYLORD	19870
	Eternal Skylord	|4|U
	Creature - Zombie Wizard 3/3
	When ~ enters the battlefield, amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	Zombie tokens you control have flying.
	*/

	/*
	CARD_ID_ETERNAL_TASKMASTER	19871
	Eternal Taskmaster	|1|B
	Creature - Zombie 2/3
	~ enters the battlefield tapped.
	Whenever ~ attacks, you may pay |2|B. If you do, return target creature card from your graveyard to your hand.
	*/

int card_evolution_sage(int player, int card, event_t event){
	/*
	CARD_ID_EVOLUTION_SAGE	19872
	Evolution Sage	|2|G
	Creature - Elf Druid 3/2
	Whenever a land enters the battlefield under your control, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/
	landfall(player, card, event);
	if( event == EVENT_ETB_ABILITY )
		proliferate(player, card);

	return 0;
}

int card_fblthp_the_lost(int player, int card, event_t event){
	/*
	CARD_ID_FBLTHP_THE_LOST	19873
	Fblthp, the Lost	|1|U
	Legendary Creature - Homunculus 1/1
	When ~ enters the battlefield, draw a card. If it entered from your library or was cast from your library, draw two cards instead.
	When ~ becomes the target of a spell, shuffle ~ into its owner's library.
	*/
	check_legend_rule(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY )
		draw_cards(player, check_special_flags(player, card, SF_PLAYED_FROM_DECK) ? 2 : 1);

	if( becomes_target_of_spell(player, card, event, player, card, ANYBODY, RESOLVE_TRIGGER_MANDATORY) && in_play(player, card) && !is_humiliated(player, card, AL_TRIG) )
		shuffle_into_library(player, card);

	return 0;
}

	/*
	CARD_ID_FEATHER_THE_REDEEMED	19874
	Feather, the Redeemed	|R|W|W
	Legendary Creature - Angel 3/4
	Flying
	Whenever you cast an instant or sorcery spell that targets a creature you control, exile that card instead of putting it into your graveyard as it resolves. If you do, return it to your hand at the beginning of the next end step.
	*/

int card_finale_of_devastation(int player, int card, event_t event){
	/*
	CARD_ID_FINALE_OF_DEVASTATION	19875
	Finale of Devastation	|X|G|G
	Sorcery
	Search your library and/or graveyard for a creature card with converted mana cost X or less and put it onto the battlefield. If you search your library this way, shuffle it. If X is 10 or more, creatures you control get +X/+X and gain haste until end of turn.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_RESOLVE_SPELL ){
		int is = instance->info_slot;
		char buffer[100];
		scnprintf(buffer, 100, "Select a creature card with CMC %d or less", is);
		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE, buffer);
		test.cmc = is+1;
		test.cmc_flag = F5_CMC_LESSER_THAN_VALUE;
		int result = -1;
		if( new_special_count_grave(player, &test) ){
			result = new_global_tutor(player, player, TUTOR_FROM_GRAVE, TUTOR_PLAY, 0, AI_MAX_CMC, &test);
		}
		if( result <= -1 ){
			result = new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_MAX_CMC, &test);
		}
		if( is >= 10 ){
			pump_subtype_until_eot(player, card, player, -1, is, is, 0, SP_KEYWORD_HASTE);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
}

int card_finale_of_eternity(int player, int card, event_t event){
	/*
	CARD_ID_FINALE_OF_ETERNITY	19876
	Finale of Eternity	|X|B|B
	Sorcery
	Destroy up to three target creatures with toughness X or less. If X is 10 or more, return all creature cards from your graveyard to the battlefield.
	*/

	if(!IS_GS_EVENT(player, card, event))
		return 0;

	card_instance_t *instance = get_card_instance( player, card );

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.toughness_requirement = x_value | TARGET_PT_LESSER_OR_EQUAL;
	td.allow_cancel = 2;

	if( event == EVENT_RESOLVE_SPELL ){
		td.toughness_requirement = instance->info_slot | TARGET_PT_LESSER_OR_EQUAL;
		int i;
		for(i=0; i<instance->number_of_targets; i++){
			if( validate_target(player, card, &td, i) ){
				kill_card(instance->targets[i].player, instance->targets[i].card, KILL_DESTROY);
			}
		}
		if( instance->info_slot >= 10 ){
			test_definition_t test;
			default_test_definition(&test, TYPE_CREATURE);
			new_reanimate_all(player, card, player, &test, REANIMATE_DEFAULT);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_X_SPELL | GS_OPTIONAL_TARGET, &td, "TARGET_CREATURE", 3, NULL);
}

int card_finale_of_glory(int player, int card, event_t event){
	/*
	CARD_ID_FINALE_OF_GLORY	19877
	Finale of Glory	|X|W|W
	Sorcery
	Create X 2/2 |Swhite Soldier creature tokens with vigilance. If X is 10 or more, also create X 4/4 |Swhite Angel creature tokens with flying and vigilance.
	*/
	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_SOLDIER, &token);
		token.qty = instance->info_slot;
		token.s_key_plus = SP_KEYWORD_VIGILANCE;
		generate_token(&token);
		if( instance->info_slot >= 10 ){
			default_token_definition(player, card, CARD_ID_ANGEL, &token);
			token.qty = instance->info_slot;
			token.s_key_plus = SP_KEYWORD_VIGILANCE;
			generate_token(&token);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
}

int real_play_spell_for_free(int player, int card, int special_flags);
int card_finale_of_promise(int player, int card, event_t event){
	/*
	CARD_ID_FINALE_OF_PROMISE	19878
	Finale of Promise	|X|R|R
	Sorcery
	You may cast up to one target instant card and/or up to one target sorcery card from your graveyard each with converted mana cost X or less without paying their mana costs. If a card cast this way would be put into your graveyard this turn, exile it instead. If X is 10 or more, copy each of those spells twice. You may choose new targets for the copies.
	*/
	if(!IS_GS_EVENT(player, card, event))
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	char buffer_i[100];
	scnprintf(buffer_i, 100, "Select an instant card with cmc %d or less", x_value);
	test_definition_t test_i;
	new_default_test_definition(&test_i, TYPE_INSTANT | TYPE_INTERRUPT, buffer_i);

	char buffer_s[100];
	scnprintf(buffer_s, 100, "Select a sorcery card with cmc %d or less", x_value);
	test_definition_t test_s;
	new_default_test_definition(&test_s, TYPE_SORCERY, buffer_s);

	if( event == EVENT_CAN_CAST ){
		if( generic_spell(player, card, event, GS_GRAVE_RECYCLER | GS_X_SPELL, NULL, NULL, 1, &test_i) )
			return 1;
		return generic_spell(player, card, event, GS_GRAVE_RECYCLER | GS_X_SPELL, NULL, NULL, 1, &test_s);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 1, NULL);

		test_i.cmc = x_value + 1;
		test_i.cmc_flag = F5_CMC_LESSER_THAN_VALUE;
		test_s.cmc = x_value + 1;
		test_s.cmc_flag = F5_CMC_LESSER_THAN_VALUE;

		if( new_special_count_grave(player, &test_i) ){
			int selected = new_select_a_card(player, player, TUTOR_FROM_GRAVE, 0, AI_MAX_CMC, -1, &test_i);
			if( selected != -1 ){
				instance->targets[0].player = selected;
				instance->targets[0].card = turn_card_in_grave_face_down(player, selected);
			}
		}
		if( new_special_count_grave(player, &test_s) ){
			int selected = new_select_a_card(player, player, TUTOR_FROM_GRAVE, 0, AI_MAX_CMC, -1, &test_s);
			if( selected != -1 ){
				instance->targets[1].player = selected;
				instance->targets[1].card = get_grave(player)[selected];
			}
		}

		if( instance->targets[0].player != -1 ){
			turn_card_in_grave_face_up(player, instance->targets[0].player, instance->targets[0].card);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int card_added = -1, iid0 = instance->targets[0].card, iid1 = instance->targets[1].card;

		if( iid0 != -1 && can_legally_play_iid(player, iid0) ){
			remove_card_from_grave(player, instance->targets[0].player);
			card_added = add_card_to_hand(player, iid0);
			if( real_play_spell_for_free(player, card_added, (SF_EXILE_ON_RESOLUTION | SF_PLAYED_FROM_GRAVE)) ){
				if( instance->info_slot >= 10 ){
					copy_spell(player, cards_data[iid0].id);
					copy_spell(player, cards_data[iid0].id);
				}
			}
			else{
				obliterate_card(player, card_added);
				card_added = -1;
			}
		}
		if( iid1 != -1 && can_legally_play_iid(player, iid1) ){
			remove_card_from_grave(player, instance->targets[1].player);
			card_added = add_card_to_hand(player, iid1);
			if( real_play_spell_for_free(player, card_added, (SF_EXILE_ON_RESOLUTION | SF_PLAYED_FROM_GRAVE)) ){
				if( instance->info_slot >= 10 ){
					copy_spell(player, cards_data[iid1].id);
					copy_spell(player, cards_data[iid1].id);
				}
			}
			else{
				obliterate_card(player, card_added);
				card_added = -1;
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int card_finale_of_revelation(int player, int card, event_t event){
	/*
	CARD_ID_FINALE_OF_REVELATION	19879
	Finale of Revelation	|X|U|U
	Sorcery
	Draw X cards. If X is 10 or more, instead shuffle your graveyard into your library, draw X cards, untap up to five lands, and you have no maximum hand size for the rest of the game.
	Exile ~.
	*/
	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL ){
		if( instance->info_slot < 10 )
			draw_cards(player, instance->info_slot);
		else{
			reshuffle_grave_into_deck(player, 0);
			draw_cards(player, instance->info_slot);
			untap_lands(player, card, 5);
			create_legacy_effect(player, card, &card_spellbook);
		}
		kill_card(player, card, KILL_EXILE);
	}

	return generic_spell(player, card, event, GS_X_SPELL, NULL, NULL, 0, NULL);
}

int card_firemind_vessel(int player, int card, event_t event){
	/*
	CARD_ID_FIREMIND_VESSEL	19880
	Firemind Vessel	|4
	Artifact
	~ enters the battlefield tapped.
	|T: Add two mana of different colors.
	*/
	if( !(is_humiliated(player, card, AL_TRIG)) )
		comes_into_play_tapped(player, card, event);
	return artifact_mana_all_different_colors(player, card, event, 2, 0);
}

int card_flux_channeler(int player, int card, event_t event){
	/*
	CARD_ID_FLUX_CHANNELER	19881
	Flux Channeler	|2|U
	Creature - Human Wizard 2/2
	Whenever you cast a noncreature spell, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/
	prowess_mode(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_SP_ABILITY ){
		proliferate(player, card);
	}
	return 0;
}

	/*
	CARD_ID_FORCED_LANDING	19882
	Forced Landing	|1|G
	Instant
	Put target creature with flying on the bottom of its owner's library.
	*/

int card_gideon_blackblade(int player, int card, event_t event){
	/*
	CARD_ID_GIDEON_BLACKBLADE	19883
	Gideon Blackblade	|1|W|W
	Legendary Planeswalker - Gideon (4)
	As long as it's your turn, ~ is a 4/4 Human Soldier creature with indestructible that's still a planeswalker.
	Prevent all damage that would be dealt to ~ during your turn.
	+1: Up to one other target creature you control gains your choice of vigilance, lifelink, or indestructible until end of turn.
	-6: Exile target nonland permanent.
	*/
	check_legend_rule(player, card, event);

	if( (event == EVENT_CAN_SKIP_TURN || event == EVENT_RESOLVE_SPELL) && current_turn == player ){
	//	card_instance_t* inst = get_card_instance(player, card);
	//	int p = inst->parent_controller, c = inst->parent_card;
		if (in_play(player, card)){
			get_card_instance(player, prevent_all_damage_to_target(player, card, player, card, 1))->token_status |= STATUS_INVISIBLE_FX;
			animate_self(player, card, 4,4, 0,SP_KEYWORD_INDESTRUCTIBLE, 0, 0);
		}
	}
	has_subtype_if_animated_self(player, card, event, SUBTYPE_HUMAN);
	has_subtype_if_animated_self(player, card, event, SUBTYPE_SOLDIER);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);
	td1.allowed_controller = td1.preferred_controller = player;
	td1.allow_cancel = 1;

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_PERMANENT);
	td2.illegal_type = TYPE_LAND;

	enum{
		CHOICE_ABILITY = 1,
		CHOICE_EXILE,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td1) && (count_counters(player, card, COUNTER_LOYALTY) < 6 ||  !can_target(&td2)) )
			return 0;


	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Pump a creature you control", 		1, 					5, 		+1,
							"Exile target nonland permanent", 	can_target(&td2), 	10, 	-6);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_ABILITY )
			if( can_target(&td1) )
				new_pick_target(&td1, "TARGET_CREATURE_YOU_CONTROL", 0, 0);

		if( choice == CHOICE_EXILE )
			if( can_target(&td2) )
				new_pick_target(&td2, "TARGET_NONLAND_PERMANENT", 0, 1);
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_ABILITY ){
			if( valid_target(&td1) ){
				int p1 = 5*(!is_tapped(instance->targets[0].player, instance->targets[0].card) && current_phase <= PHASE_MAIN1 );
				int ac = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE,
									"Vigilance", 1, p1,
									"Lifelink", 5, 1,
									"Indestructible", 5, 1);
				int ability = ac == 1 ? SP_KEYWORD_VIGILANCE : (ac == 2 ? SP_KEYWORD_LIFELINK : SP_KEYWORD_INDESTRUCTIBLE);
				pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 0, 0, 0, ability);
			}
		}

		if( choice == CHOICE_EXILE){
			if( valid_target(&td2) )
				kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_GIDEONS_BATTLE_CRY	19884
	Gideon's Battle Cry	|2|W|W
	Sorcery
	Put a +1/+1 counter on each creature you control. You may search your library and/or graveyard for a card named Gideon, the Oathsworn, reveal it, and put it into your hand. If you search your library this way, shuffle it.
	*/

	/*
	CARD_ID_GIDEONS_COMPANY	19885
	Gideon's Company	|3|W
	Creature - Human Soldier 3/3
	Whenever you gain life, put two +1/+1 counters on ~.
	|3|W: Put a loyalty counter on target Gideon planeswalker.
	*/

	/*
	CARD_ID_GIDEONS_SACRIFICE	19886
	Gideon's Sacrifice	|W
	Instant
	Choose a creature or planeswalker you control. All damage that would be dealt this turn to you and permanents you control is dealt to the chosen permanent instead (if it's still on the battlefield).
	*/

	/*
	CARD_ID_GIDEONS_TRIUMPH	19887
	Gideon's Triumph	|1|W
	Instant
	Target opponent sacrifices a creature that attacked or blocked this turn. If you control a Gideon planeswalker, that player sacrifices two of those creatures instead.
	*/

	/*
	CARD_ID_GIDEON_THE_OATHSWORN	19888
	Gideon, the Oathsworn	|4|W|W
	Legendary Planeswalker - Gideon (4)
	Whenever you attack with two or more non-~ creatures, put a +1/+1 counter on each of those creatures.
	+2: Until end of turn, ~ becomes a 5/5 |Swhite Soldier creature that's still a planeswalker. Prevent all damage that would be dealt to him this turn. (He can't attack if he was cast this turn.)
	-9: Exile ~ and each creature your opponents control.
	*/

int card_gleaming_overseer(int player, int card, event_t event){
	/*
	CARD_ID_GLEAMING_OVERSEER	19889
	Gleaming Overseer	|1|U|B
	Creature - Zombie Wizard 1/4
	When ~ enters the battlefield, amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	Zombie tokens you control have hexproof and menace.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY )
		amass(player, card, 1);

	if( event == EVENT_ABILITIES && affected_card_controller == player && has_subtype(affected_card_controller, affected_card, SUBTYPE_ZOMBIE) && is_token(affected_card_controller, affected_card) ){
		hexproof(affected_card_controller, affected_card, event);
		menace(affected_card_controller, affected_card, event);
	}

	return 0;
}

	/*
	CARD_ID_GOBLIN_ASSAILANT	19890
	Goblin Assailant	|1|R
	Creature - Goblin Warrior 2/2
	*/

	/*
	CARD_ID_GOBLIN_ASSAULT_TEAM	19891
	Goblin Assault Team	|3|R
	Creature - Goblin Warrior 4/1
	Haste
	When ~ dies, put a +1/+1 counter on target creature you control.
	*/

int card_god_eternal_bontu(int player, int card, event_t event){
	/*
	CARD_ID_GOD_ETERNAL_BONTU	19892
	God-Eternal Bontu	|3|B|B
	Legendary Creature - Zombie God 5/6
	Menace
	When ~ enters the battlefield, sacrifice any number of other permanents, then draw that many cards.
	When ~ dies or is put into exile from the battlefield, you may put it into its owner's library third from the top.
	*/
	check_legend_rule(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if (event == EVENT_ETB_ABILITY){
		test_definition_t test;
		new_default_test_definition(&test, TYPE_PERMANENT, "");
		test.not_me = 1;

		card_instance_t* instance = get_card_instance(player, card);
		instance->state |= STATE_OUBLIETTED;	// so it isn't destroyed after each sacrifice

		int n = 0;
		while (new_sacrifice(player, card, player, SAC_DONE, &test))
			++n;

		instance->state &= ~STATE_OUBLIETTED;
		draw_cards(player, n);
	}

	return war_god_eternal(player, card, event);
}

static int has_mana_to_cast_iid_minus_two(int player, event_t event, int iid){	//copied, of course, from has_mana_to_cast_iid
  /****************************************************************************************************************
  * Any further special cases for specific cards are unacceptable in this function and will be reverted on sight. *
  ****************************************************************************************************************/
  int csvid = cards_data[iid].id;
  if(csvid==CARD_ID_REAPER_KING)return can_cast_reaper_king(player,-1,event);

  card_ptr_t* cp = cards_ptr[csvid];
  int orig_cless = cp->req.req_colorless;
  if (orig_cless == 40)
	orig_cless = 0;

  int cless = get_updated_casting_cost(player, -1, iid, event, orig_cless) - 2;
  if( cless < 0 ){
	  cless = 0;
  }
  if(csvid==CARD_ID_KARADOR_GHOST_CHIEFTAIN){cless-=count_graveyard_by_type(player,TYPE_CREATURE);if(cless<0)cless=0;}
  int is_artifact = cards_data[iid].type & TYPE_ARTIFACT;
  if (is_phyrexian(csvid))
	return has_phyrexian_mana(player, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red, cp->req.req_white, is_artifact);
  else if (is_normal_hybrid(cp))
	{
	  int c1 = get_colors_for_hybrid(-1, iid, 0, 0);
	  int c2 = get_colors_for_hybrid(-1, iid, c1, 0);
	  return has_mana_hybrid(player, get_number_of_hybrid_mana(-1, iid, 0, 0), c1, c2, cless);
	}
  else if (is_monocolor_hybrid(cp))
	{
	  int c1 = get_color_for_monocolored_hybrid(-1, iid);
	  return has_mana_for_monocolor_hybrid(player, get_number_of_monocolored_hybrid_mana(-1, iid, 0), c1,  0);
	}
#if 0
  else if (is_mixed_hybrid(cp))
	{
	  // I can't bring myself to care.
	}
#endif
  else if (is_artifact)
	return has_mana_multi_a(player, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red, cp->req.req_white);
  else
	return has_mana_multi(player, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red, cp->req.req_white);
}
int charge_mana_from_id_minus_two(int player/*to_charge*/, int card/*to_charge_for - optional; set to -1 to omit*/, event_t event, int csvid){	//as above
  /****************************************************************************************************************
  * Any further special cases for specific cards are unacceptable in this function and will be reverted on sight. *
  ****************************************************************************************************************/

  if (csvid < 0)
	csvid = get_id(player, card);

  int iid;
  if (card == -1)
	iid = get_internal_card_id_from_csv_id(csvid);
  else
	{
	  iid = get_card_instance(player, card)->internal_card_id;
	  ASSERT(cards_data[iid].id == csvid);
	}

  if(csvid==CARD_ID_REAPER_KING){int y=card>-1?card:add_card_to_hand(player,iid);int z=casting_reaper_king(player,y,event);if(card<0)obliterate_card(player,y);return z;}

  card_ptr_t* cp = cards_ptr[csvid];
  int orig_cless = cp->req.req_colorless;
  if (orig_cless == 40)
	orig_cless = 0;

  int is_artifact = cards_data[iid].type & TYPE_ARTIFACT;
  int rval;
  int card_added = -1;

#define ADD_CARD()													\
  if (card < 0)														\
	{																\
	  card = card_added = add_card_to_hand(player, iid);			\
	  get_card_instance(player, card)->state |= STATE_INVISIBLE;	\
	  --hand_count[player];											\
	}

  if (is_phyrexian(csvid))
	{
	  // This both accounts for changed casting cost itself, and needs a real card.
	  ADD_CARD();
	  int cless = orig_cless - 2;
	  if( cless < 0 )
		cless = 0;
	  rval = charge_phyrexian_mana(player, card, event, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red, cp->req.req_white, is_artifact);
	}
  else
	{
	  int cless;
	  if (card >= 0)
		cless = get_updated_casting_cost(player, card, -1, event, orig_cless);
	  else
		cless = get_updated_casting_cost(player, -1, iid, event, orig_cless);

	  cless -= 2;
	  if( cless < 0 )
		cless = 0;

	  if (is_normal_hybrid(cp))
		{
		  ADD_CARD();
		  int c1 = get_colors_for_hybrid(player, card, 0, 0);
		  int c2 = get_colors_for_hybrid(player, card, c1, 0);
		  rval = charge_mana_hybrid(player, card, get_number_of_hybrid_mana(player, card, 0, 0), c1, c2, cless);
		}
	  else if (is_monocolor_hybrid(cp))
		{
		  ADD_CARD();
		  int c1 = get_color_for_monocolored_hybrid(player, card);
		  rval = charge_mana_for_monocolor_hybrid(player, card, get_number_of_monocolored_hybrid_mana(player, card, 0), c1, cless);
		}
#if 0
	  else if (is_mixed_hybrid(cp))
		{
		  // I still can't bring myself to care.
		}
#endif
	  else
		{
		  if (csvid==CARD_ID_KARADOR_GHOST_CHIEFTAIN){cless-=count_graveyard_by_type(player,TYPE_CREATURE);if(cless<0)cless=0;}

		  int charge_x = 0;
		  if (cards_data[iid].cc[1] == 255)	// a more reliable check than orig_cless == 40; cards that naughtily charge X themselves set orig_cless == 40 so X appears in displayed mana cost but cc[1] == 0 so it's not charged by the engine
			{
			  if (cless == 0)
				cless = -1;	// can just do it in the initial mana call
			  else
				charge_x = 1;
			}

		  rval = charge_mana_multi_a(player, is_artifact ? 0 : cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red, cp->req.req_white, is_artifact ? cless : 0);

		  if (rval && charge_x)
			rval = charge_mana_multi_a(player, is_artifact ? 0 : -1, 0,0,0,0,0, is_artifact ? -1 : 0);
		}
	}

  if (card_added >= 0)
	obliterate_card(player, card_added);

  return rval;
}
int card_god_eternal_kefnet(int player, int card, event_t event){
	/*
	CARD_ID_GOD_ETERNAL_KEFNET	19893
	God-Eternal Kefnet	|2|U|U
	Legendary Creature - Zombie God 4/5
	Flying
	You may reveal the first card you draw each turn as you draw it. Whenever you reveal an instant or sorcery card this way, copy that card and you may cast the copy. That copy costs |2 less to cast.
	When ~ dies or is put into exile from the battlefield, you may put it into its owner's library third from the top.
	*/
	check_legend_rule(player, card, event);
	if( trigger_condition == TRIGGER_REPLACE_CARD_DRAW && cards_drawn_this_turn[player] < 1 && affect_me(player, card) &&
			reason_for_trigger_controller == player && trigger_cause_controller == player && !suppress_draw && deck_ptr[player][0] != -1 && !(is_humiliated(player, card, AL_TRIG)) ){

		if(event == EVENT_TRIGGER){
			event_result |= RESOLVE_TRIGGER_AI(player);
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			APNAP(p, {show_deck(p, deck_ptr[player], 1, "God-Eternal Kefnet reveals:", 0, str_Done );};);
			get_card_instance(player, card)->info_slot = deck_ptr[player][0];
		}
	}

	if( trigger_condition == TRIGGER_CARD_DRAWN && cards_drawn_this_turn[player] == 1 && (cards_data[get_card_instance(player, card)->info_slot].type & TYPE_SPELL && !(cards_data[get_card_instance(player, card)->info_slot].type & TYPE_CREATURE)) && affect_me(player, card) &&
			reason_for_trigger_controller == player && trigger_cause_controller == player && !suppress_draw && !is_humiliated(player, card, AL_TRIG) ){
		if(event == EVENT_TRIGGER){
			event_result |= RESOLVE_TRIGGER_MANDATORY;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			int iid = get_card_instance(player, card)->info_slot;
			if( has_mana_to_cast_iid_minus_two(player, event, iid) ){
				int choice = DIALOG(player, card, EVENT_RESOLVE_ACTIVATION, DLG_RANDOM, DLG_NO_STORAGE, DLG_SMALLCARD_ID(iid),
									"Copy top card", 	1, 10);
				if( choice == 1 && charge_mana_from_id_minus_two(player, -1, event, cards_data[iid].id) ){
					copy_spell(player, cards_data[iid].id);
				}
			}
			get_card_instance(player, card)->info_slot = 0;
		}
	}

	if( event == EVENT_CLEANUP )
		get_card_instance(player, card)->info_slot = 0;

	return war_god_eternal(player, card, event);
}

int card_god_eternal_oketra(int player, int card, event_t event){
	/*
	CARD_ID_GOD_ETERNAL_OKETRA	19894
	God-Eternal Oketra	|3|W|W
	Legendary Creature - Zombie God 3/6
	Double strike
	Whenever you cast a creature spell, create a 4/4 |Sblack Zombie Warrior creature token with vigilance.
	When ~ dies or is put into exile from the battlefield, you may put it into its owner's library third from the top.
	*/
	check_legend_rule(player, card, event);

	sp_ability_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_CREATURE, NULL, player, card);	

	if( event == EVENT_SP_ABILITY ){ 
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_ZOMBIE_WARRIOR, &token);
		token.pow = token.tou = 4;
		token.s_key_plus = SP_KEYWORD_VIGILANCE;
		generate_token(&token);
	}

	return war_god_eternal(player, card, event);
}

int card_god_eternal_rhonas(int player, int card, event_t event){
	/*
	CARD_ID_GOD_ETERNAL_RHONAS	19895
	God-Eternal Rhonas	|3|G|G
	Legendary Creature - Zombie God 5/5
	Deathtouch
	When ~ enters the battlefield, double the power of each other creature you control until end of turn. Those creatures gain vigilance until end of turn.
	When ~ dies or is put into exile from the battlefield, you may put it into its owner's library third from the top.
	*/
	check_legend_rule(player, card, event);
	deathtouch(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		int c;
		for(c=0;c<active_cards_count[player];c++)
			if( in_play(player, c) && is_what(player, c, TYPE_CREATURE) && c != card )
				pump_ability_until_eot(player, card, player, c, get_power(player, c), 0, 0, SP_KEYWORD_VIGILANCE);
	}
	return war_god_eternal(player, card, event);
}

	/*
	CARD_ID_GOD_PHARAOHS_STATUE	19896
	God-Pharaoh's Statue	|6
	Legendary Artifact
	Spells your opponents cast cost |2 more to cast.
	At the beginning of your end step, each opponent loses 1 life.
	*/

	/*
	CARD_ID_GRATEFUL_APPARITION	19897
	Grateful Apparition	|1|W
	Creature - Spirit 1/1
	Flying
	Whenever ~ deals combat damage to a player or planeswalker, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

	/*
	CARD_ID_GRIM_INITIATE	19898
	Grim Initiate	|R
	Creature - Zombie Warrior 1/1
	First strike
	When ~ dies, amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

int card_guild_globe(int player, int card, event_t event){
	/*
	CARD_ID_GUILD_GLOBE	19899
	Guild Globe	|2
	Artifact
	When ~ enters the battlefield, draw a card.
	|2, |T, Sacrifice ~: Add two mana of different colors.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if ( event == EVENT_ETB_ABILITY)
		draw_a_card(player);

	if( event == EVENT_COUNT_MANA && affect_me(player, card) ){
		if( mana_producer(player, card, EVENT_CAN_ACTIVATE) ){
			if( can_sacrifice_this_as_cost(player, card) && has_mana(player, COLOR_ANY, 2) ){
				declare_mana_available_any_combination_of_colors(player, COLOR_TEST_ANY_COLORED, 2);	//sort of...
			}
		}
	}

	if( event == EVENT_CAN_ACTIVATE ){
		if( mana_producer(player, card, event) ){
			if( can_sacrifice_this_as_cost(player, card) && has_mana(player, COLOR_ANY, 2) ){
				return 1;
			}
		}
	}

	if( event == EVENT_ACTIVATE ){
		if( charge_mana_for_activated_ability(player, card, MANACOST_X(2)) ){
			produce_mana_tapped_all_different_colors(player, card, COLOR_TEST_ANY_COLORED, 2, NULL);
			kill_card(player, card, KILL_SACRIFICE);
		}
	}

	return 0;
}

	/*
	CARD_ID_GUILDPACT_INFORMANT	19900
	Guildpact Informant	|2|U
	Creature - Faerie Rogue 1/1
	Flying
	Whenever ~ deals combat damage to a player or planeswalker, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

	/*
	CARD_ID_HEARTFIRE	19901
	Heartfire	|1|R
	Instant
	As an additional cost to cast this spell, sacrifice a creature or planeswalker.
	~ deals 4 damage to any target.
	*/

int card_heartwarming_redemption(int player, int card, event_t event){
	/*
	CARD_ID_HEARTWARMING_REDEMPTION	19902
	Heartwarming Redemption	|2|R|W
	Instant
	Discard all the cards in your hand, then draw that many cards plus one. You gain life equal to the number of cards in your hand.
	*/
	if(!IS_GS_EVENT(player, card, event))
		return 0;
	if( event == EVENT_RESOLVE_SPELL ){
		int amount = hand_count[player]+1;
		discard_all(player);
		draw_cards(player, amount);
		gain_life(player, hand_count[player]);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

	/*
	CARD_ID_HERALD_OF_THE_DREADHORDE	19903
	Herald of the Dreadhorde	|3|B
	Creature - Zombie Warrior 3/2
	When ~ dies, amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_HONOR_THE_GOD_PHARAOH	19904
	Honor the God-Pharaoh	|2|R
	Sorcery
	As an additional cost to cast this spell, discard a card.
	Draw two cards. Amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

int card_huatlis_raptor(int player, int card, event_t event){
	/*
	CARD_ID_HUATLIS_RAPTOR	19905
	Huatli's Raptor	|G|W
	Creature - Dinosaur 2/3
	Vigilance
	When ~ enters the battlefield, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/
	vigilance(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY )
		proliferate(player, card);

	return 0;
}

int card_huatli_the_suns_heart(int player, int card, event_t event){
	/*
	CARD_ID_HUATLI_THE_SUNS_HEART	19906
	Huatli, the Sun's Heart	|2|GW
	Legendary Planeswalker - Huatli (7)
	Each creature you control assigns combat damage equal to its toughness rather than its power.
	-3: You gain life equal to the greatest toughness among creatures you control.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 7);
	}

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( count_counters(player, card, COUNTER_LOYALTY) < 3 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Gain life", 1, 5, -3);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		gain_life(player, check_battlefield_for_special_card(player, card, player, CBFSC_GET_MAX_TOU, &this_test));
	}

	return planeswalker(player, card, event, 7);
}

int card_ignite_the_beacon(int player, int card, event_t event){
	/*
	CARD_ID_IGNITE_THE_BEACON	19907
	Ignite the Beacon	|4|W
	Instant
	Search your library for up to two planeswalker cards, reveal them, put them into your hand, then shuffle your library.
	*/
	if( !IS_GS_EVENT(player, card, event) )
		return 0;

	if (event == EVENT_RESOLVE_SPELL){
		test_definition_t this_test;
		new_default_test_definition(&this_test, TARGET_TYPE_PLANESWALKER, "Select a planeswalker card.");
		this_test.qty = 2;
		new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_HAND, 0, AI_MAX_VALUE, &this_test);

		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

int bounce_at_eot(int player, int card, event_t event){

	if( get_card_instance(player, card)->damage_target_player > -1 ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		if( trigger_condition == TRIGGER_EOT && affect_me(player, card) && reason_for_trigger_controller == player ){
			if( instance->targets[1].player > 0 ){
				instance->targets[1].player--;
			}
			else{
				if(event == EVENT_TRIGGER){
					event_result |= RESOLVE_TRIGGER_MANDATORY;
				}
				else if(event == EVENT_RESOLVE_TRIGGER){
						if( ! check_state(p, c, STATE_OUBLIETTED) ){
							bounce_permanent(p, c);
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
int card_ilharg_the_raze_boar(int player, int card, event_t event){
	/*
	CARD_ID_ILHARG_THE_RAZE_BOAR	19908
	Ilharg, the Raze-Boar	|3|R|R
	Legendary Creature - Boar God 6/6
	Trample
	Whenever ~ attacks, you may put a creature card from your hand onto the battlefield tapped and attacking. Return that creature to your hand at the beginning of the next end step.
	When ~ dies or is put into exile from the battlefield, you may put it into its owner's library third from the top.
	*/
	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_AI(player), 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE, "Select a creature card");
		test.zone = TARGET_ZONE_HAND;

		if( check_battlefield_for_special_card(player, card, player, CBFSC_CHECK_ONLY, &test) ){
			int result = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MAX_CMC, -1, &test);
			if( result ){
				add_state(player, result, STATE_TAPPED | STATE_ATTACKING);
				int legacy = create_targetted_legacy_effect(player, card, &bounce_at_eot, player, result);
				if( current_phase == PHASE_DISCARD && legacy > -1 ){
					get_card_instance(player, legacy)->targets[1].player = 1;
				}
				put_into_play(player, result);
			}
		}
	}
	return war_god_eternal(player, card, event);
}

	/*
	CARD_ID_INTERPLANAR_BEACON	19909
	Interplanar Beacon	""
	Land
	Whenever you cast a planeswalker spell, you gain 1 life.
	|T: Add |C.
	|1, |T: Add two mana of different colors. Spend this mana only to cast planeswalker spells.
	*/

	/*
	CARD_ID_INVADE_THE_CITY	19910
	Invade the City	|1|U|R
	Sorcery
	Amass X, where X is the number of instant and sorcery cards in your graveyard. (Put X +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_INVADING_MANTICORE	19911
	Invading Manticore	|5|R
	Creature - Zombie Manticore 4/5
	When ~ enters the battlefield, amass 2. (Put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_INZERVA_MASTER_OF_INSIGHTS	19912
	Inzerva, Master of Insights	|1|2U|2R
	Legendary Planeswalker - Inzerva (4)
	+2: Draw two cards, then discard a card.
	-2: Look at the top two cards of each other player's library, then put any number of them on the bottom of that library and the rest on top in any order. Scry 2.
	-4: You get an emblem with "Your opponents play with their hands revealed" and "Whenever an opponent draws a card, this emblem deals 1 damage to them."
	*/

	/*
	CARD_ID_INZERVA_MASTER_OF_INSIGHTS_EMBLEM	19913
	Inzerva, Master of Insights Emblem	""(null-expansion)
	Emblem - Inzerva
	Your opponents play with their hands revealed.
	Whenever an opponent draws a card, this emblem deals 1 damage to them.
	*/

	/*
	CARD_ID_IRON_BULLY	19914
	Iron Bully	|3
	Artifact Creature - Golem 1/1
	Menace (This creature can't be blocked except by two or more creatures.)
	When ~ enters the battlefield, put a +1/+1 counter on target creature.
	*/

	/*
	CARD_ID_IRONCLAD_KROVOD	19915
	Ironclad Krovod	|3|W
	Creature - Beast 2/5
	*/

	/*
	CARD_ID_JACES_PROJECTION	19916
	Jace's Projection	|2|U|U
	Creature - Wizard Illusion 2/2
	Whenever you draw a card, put a +1/+1 counter on ~.
	|3|U: Put a loyalty counter on target Jace planeswalker.
	*/

	/*
	CARD_ID_JACES_RUSE	19917
	Jace's Ruse	|3|U|U
	Sorcery
	Return up to two target creatures to their owner's hand. You may search your library and/or graveyard for a card named Jace, Arcane Strategist, reveal it, and put it into your hand. If you search your library this way, shuffle it.
	*/

	/*
	CARD_ID_JACES_TRIUMPH	19918
	Jace's Triumph	|2|U
	Sorcery
	Draw two cards. If you control a Jace planeswalker, draw three cards instead.
	*/

	/*
	CARD_ID_JACE_ARCANE_STRATEGIST	19919
	Jace, Arcane Strategist	|4|U|U
	Legendary Planeswalker - Jace (4)
	Whenever you draw your second card each turn, put a +1/+1 counter on target creature you control.
	+1: Draw a card.
	-7: Creatures you control can't be blocked this turn.
	*/

int card_jace_wielder_of_mysteries(int player, int card, event_t event){
	/*
	CARD_ID_JACE_WIELDER_OF_MYSTERIES	19920
	Jace, Wielder of Mysteries	|1|U|U|U
	Legendary Planeswalker - Jace (4)
	If you would draw a card while your library has no cards in it, you win the game instead.
	+1: Target player puts the top two cards of their library into their graveyard. Draw a card.
	-8: Draw seven cards. Then if your library has no cards in it, you win the game.
	*/
	check_legend_rule(player, card, event);
	if( trigger_condition == TRIGGER_REPLACE_CARD_DRAW && affect_me(player, card) &&
		reason_for_trigger_controller == player && !suppress_draw && ! is_humiliated(player, card, AL_STATIC) ){
		int trig = 0;
		int * deck = deck_ptr[player];
		if( deck[0] == -1 ){
			trig = 1;
		}
		if( trig == 1 ){
			if(event == EVENT_TRIGGER){
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					lose_the_game(1-player);
					suppress_draw = 1;
			}
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;
	td.allow_cancel = 1;

	enum{
		CHOICE_MILL_DRAW = 1,
		CHOICE_DRAW_SEVEN,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Mill 3 and draw", 	1, 	5, 		+1,
							"Draw 7", 			1, 	20, 	-8);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_PLAYER", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_MILL_DRAW ){
			mill(instance->targets[0].player, 2);
			draw_a_card(player);
		}

		if( choice == CHOICE_DRAW_SEVEN){
			draw_cards(player, 7);
			if( deck_ptr[player][0] == -1 )
				lose_the_game(1-player);
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_JAYAS_GREETING	19921
	Jaya's Greeting	|1|R
	Instant
	~ deals 3 damage to target creature. Scry 1.
	*/

int card_jaya_venerated_firemage(int player, int card, event_t event){
	/*
	CARD_ID_JAYA_VENERATED_FIREMAGE	19922
	Jaya, Venerated Firemage	|4|R
	Legendary Planeswalker - Jaya (5)
	If another |Sred source you control would deal damage to a permanent or player, it deals that much damage plus 1 to that permanent or player instead.
	-2: ~ deals 2 damage to any target.
	*/
	card_instance_t* damage = damage_being_dealt(event);
	if (damage
		&& damage->damage_source_player == player
		&& damage->damage_source_card != card
		&& (damage->initial_color & get_sleighted_color_test(player, card, COLOR_TEST_RED))
		&& !is_humiliated(player, card, AL_STATIC))
			damage->info_slot += 1;

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) || count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Deal 2 damage", can_target(&td), 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_ANY", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) )
			damage_target0(player, card, 2);
	}

	return planeswalker(player, card, event, 5);
}

static const char* has_a_counter_and_not_mana_src(int who_chooses, int player, int card, int source_player, int source_card){
	if( count_counters(player, card, -1) && !(cards_data[get_internal_card_id_from_csv_id(get_id(player, card))].extra_ability & EA_MANA_SOURCE) && !is_humiliated(player, card, AL_MANA) )
		return NULL;

	return "Must have a counter.";
}
static int effect_yanggu_mana(int player, int card, event_t event){
	//Tap for mana targ def
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = td.preferred_controller = player;
	td.allow_cancel = 2;
	td.illegal_state = TARGET_STATE_TAPPED | TARGET_STATE_SUMMONING_SICK;
	td.illegal_abilities = 0;
	td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
  td.extra = target_predicate_extra(has_a_counter_and_not_mana_src);
  if (event == EVENT_COUNT_MANA && affect_me(player, card) && !is_humiliated(player, card, AL_STATIC)){
		// This is inaccurate when one of the tappable permanents can itself produce mana, since it will declare mana too.  There's no good solution.
		int count = target_available(player, card, &td);
		if (count > 0){
			declare_mana_available_hex(player, COLOR_TEST_ANY_COLORED, count);
		}
	}

	if(!IS_GAA_EVENT(event))
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE && !(is_humiliated(instance->damage_target_player, instance->damage_target_card, AL_STATIC)) )
		return 	can_target(&td);

	if( event == EVENT_ACTIVATE ){
		if( pick_target(&td, "TARGET_CREATURE") ){
			instance->number_of_targets = 1;
			produce_mana_tapped_any_combination_of_colors_impl(instance->targets[0].player, instance->targets[0].card, COLOR_TEST_ANY_COLORED, 1, NULL, 0);
		}
		cancel = 1;
		return 0;
	}

	return 0;
}
int card_jiang_yanggu_wildcrafter(int player, int card, event_t event){
	/*
	CARD_ID_JIANG_YANGGU_WILDCRAFTER	19923
	Jiang Yanggu, Wildcrafter	|2|G
	Legendary Planeswalker - Yanggu (3)
	Each creature you control with a +1/+1 counter on it has "|T: Add one mana of any color."
	-1: Put a +1/+1 counter on target creature.
	*/
	check_legend_rule(player, card, event);

	if (event == EVENT_RESOLVE_SPELL){
		create_targetted_legacy_activate(player, card, effect_yanggu_mana, player, card);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 3);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if (event == EVENT_CAN_ACTIVATE){
		if( !can_target(&td) )
			return 0;
		//else fall through to planeswalker()
	}

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Add a +1/+1 counter", can_target(&td), 5, -1);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_CREATURE", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td))
			add_1_1_counter(player, card, instance->targets[0].player, instance->targets[0].card);
	}

	return planeswalker(player, card, event, 3);
}

int card_karns_bastion(int player, int card, event_t event){
	/*
	CARD_ID_KARNS_BASTION	19924
	Karn's Bastion	""
	Land
	|T: Add |C.
	|4, |T: Proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/
	if( ! IS_GAA_EVENT(event) || event == EVENT_CAN_ACTIVATE ){
		return mana_producer(player, card, event);
	}

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_ACTIVATE ){
		int choice = instance->info_slot = 0;
		if( !paying_mana() && generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_UNTAPPED, MANACOST_X(4), 0, NULL, NULL) ){
			choice = do_dialog(player, player, card, -1, -1, " Generate mana\n Proliferate\n Cancel", 1);
		}

		if( choice == 0){
			return mana_producer(player, card, event);
		}

		if( choice == 1 ){
			add_state(player, card, STATE_TAPPED);
			if( charge_mana_for_activated_ability(player, card, MANACOST_X(4)) ){
				instance->info_slot = 1;
			}
			else{
				remove_state(player, card, STATE_TAPPED);
			}
			tapped_for_mana_color = -1;
		}
	}
	if( event == EVENT_RESOLVE_ACTIVATION ){
		if( instance->info_slot > 0 ){
			proliferate(player, card);
		}
	}

	return 0;
}

int card_karn_the_great_creator(int player, int card, event_t event){
	/*
	CARD_ID_KARN_THE_GREAT_CREATOR	19925
	Karn, the Great Creator	|4
	Legendary Planeswalker - Karn (5)
	Activated abilities of artifacts your opponents control can't be activated.
	+1: Until your next turn, up to one target noncreature artifact becomes an artifact creature with power and toughness each equal to its converted mana cost.
	-2: You may choose an artifact card you own from outside the game or in exile, reveal that card, and put it into your hand.
	*/
	check_legend_rule(player, card, event);

	if( in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		test_definition_t test;
		default_test_definition(&test, TYPE_ARTIFACT);
		remove_abilities_by_test(1-player, event, &test, AL_ALL_ACT);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT );
	td.preferred_controller = player;
	td.illegal_type = TYPE_CREATURE;

	enum{
		CHOICE_ANIMATE = 1,
		CHOICE_WISH,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Animate an artifact", 		1, 	5, 		+1,
							"Wish for an artifact", 	1, 	10, 	-2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_ANIMATE ){
			if( can_target(&td) ){
				new_pick_target(&td, "Select target noncreature artifact.", 0, GS_LITERAL_PROMPT);
			}
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_ANIMATE ){
			int pt = get_cmc(instance->targets[0].player, instance->targets[0].card);
			int legacy = turn_into_creature(instance->parent_controller, instance->parent_card,
											instance->targets[0].player, instance->targets[0].card,
											8, pt, pt);
			get_card_instance(player, legacy)->targets[4].player = instance->parent_controller;
		}

		if( choice == CHOICE_WISH){
			int result = -1;
			if( count_rfg_by_type(player, TYPE_ARTIFACT) ){
				test_definition_t this_test;
				default_test_definition(&this_test, TYPE_ARTIFACT);
				result = new_global_tutor(player, player, TUTOR_FROM_RFG, TUTOR_HAND, 0, AI_MAX_VALUE, &this_test);
			}
			if( result <= -1 ){
				test_definition_t test;
				default_test_definition(&test, TYPE_ARTIFACT);
				generic_wish_effect(player, card, &test, CARD_ID_ARCBOUND_RAVAGER);
			}
		}
	}

	return planeswalker(player, card, event, 5);
}

int card_kasminas_transmutation(int player, int card, event_t event){
	/*
	CARD_ID_KASMINAS_TRANSMUTATION	19926
	Kasmina's Transmutation	|1|U
	Enchantment - Aura
	Enchant creature
	Enchanted creature loses all abilities and has base power and toughness 1/1.
	*/
	attached_set_pt(player, card, event, 1, 1);
	disable_attached(player, card, event, AL_ALL);

	int rv = aura(player, card, event, NULL, NULL);
	disabling_aura_ai(player, card, event);

	return rv;
}

	/*
	CARD_ID_KASMINA_ENIGMATIC_MENTOR	19927
	Kasmina, Enigmatic Mentor	|3|U
	Legendary Planeswalker - Kasmina (5)
	Spells your opponents cast that target a creature or planeswalker you control cost |2 more to cast.
	-2: Create a 2/2 |Sblue Wizard creature token. Draw a card, then discard a card.
	*/
static int is_this_dying_or_being_exiled(int player, int card){
	//AKA will go into a graveyard from play, this should be checked only during EVENT_GRAVEYARD_FROM_PLAY to be realiable
	if( in_play(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->kill_code >= KILL_BURY && instance->kill_code <= KILL_EXILE ){
			return 1;
		}
	}
	return 0;
}
static int kayas_ghostform_effect(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);

	if( resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		seek_grave_for_id_to_reanimate(player, card, instance->targets[0].player, cards_data[instance->targets[0].card].id,
										REANIMATE_DEFAULT);
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}
int card_kayas_ghostform(int player, int card, event_t event){
	/*
	CARD_ID_KAYAS_GHOSTFORM	19928
	Kaya's Ghostform	|B
	Enchantment - Aura
	Enchant creature or planeswalker you control
	When enchanted permanent dies or is put into exile, return that card to the battlefield under your control.
	*/

	card_instance_t *instance = get_card_instance(player, card);

	if( in_play(player, card) && instance->damage_target_player != -1 ){
		if(event == EVENT_GRAVEYARD_FROM_PLAY){
			if( affect_me( instance->damage_target_player, instance->damage_target_card) && !check_for_death_trigger_removal(affected_card_controller, affected_card) ){
				if( is_this_dying_or_being_exiled(instance->damage_target_player, instance->damage_target_card) ){
					int legacy = create_legacy_effect(player, card, &kayas_ghostform_effect);
					card_instance_t *leg = get_card_instance(player, legacy);
					leg->targets[0].player = get_owner(instance->damage_target_player, instance->damage_target_card);
					leg->targets[0].card = get_original_internal_card_id(instance->damage_target_player, instance->damage_target_card);
					leg->targets[11].player = 1; // For "resolve_gfp_ability"
				}
			}
		}
	}

	if( ! IS_AURA_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
	td.allowed_controller = player;

	return targeted_aura_custom_prompt(player, card, event, &td, "Select target creature or planeswalker you control.");
}

int card_kaya_bane_of_the_dead(int player, int card, event_t event){
	/*
	CARD_ID_KAYA_BANE_OF_THE_DEAD	19929
	Kaya, Bane of the Dead	|3|WB|WB|WB
	Legendary Planeswalker - Kaya (7)
	Your opponents and permanents your opponents control with hexproof can be the targets of spells and abilities you control as though they didn't have hexproof.
	-3: Exile target creature.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	if (event == EVENT_ABILITIES && affected_card_controller == 1-player && is_what(affected_card_controller, affected_card, TYPE_PERMANENT)
			&& !is_humiliated(player, card, AL_STATIC))
		set_special_flags(affected_card_controller, affected_card, SF_HEXPROOF_OVERRIDE);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 7);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		if( !can_target(&td) || count_counters(player, card, COUNTER_LOYALTY) < 3 )
			return 0;
	}

	if (event == EVENT_ACTIVATE){

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_DISPLAY_FOR_AI, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Exile target creature.", can_target(&td), 5, -3);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_CREATURE", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
		}
	}

	return planeswalker(player, card, event, 7);
}

	/*
	CARD_ID_KIORAS_DAMBREAKER	19930
	Kiora's Dambreaker	|5|U
	Creature - Leviathan 5/6
	When ~ enters the battlefield, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

int card_kiora_behemoth_beckoner(int player, int card, event_t event){
	/*
	CARD_ID_KIORA_BEHEMOTH_BECKONER	19931
	Kiora, Behemoth Beckoner	|2|GU
	Legendary Planeswalker - Kiora (7)
	Whenever a creature with power 4 or greater enters the battlefield under your control, draw a card.
	-1: Untap target permanent.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) && reason_for_trigger_controller == player ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		this_test.power = 3;
		this_test.power_flag = F5_POWER_GREATER_THAN_VALUE;

		etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &this_test, player, card);
	}

	if( event == EVENT_ETB_ABILITY && is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) ){	//pws have their own etb ability
		draw_cards(player, 1);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 7);
	}

	card_instance_t* instance = get_card_instance(player, card);

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT );
	td.allow_cancel = 1;

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Untap a permanent", can_target(&td), 5, -1);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_PERMANENT", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td))
			untap_card(instance->targets[0].player, instance->targets[0].card);
	}

	return planeswalker(player, card, event, 7);
}

	/*
	CARD_ID_KRAUL_STINGER	19932 => 0x2005bdd card_deadly_recluse
	Kraul Stinger	|2|G
	Creature - Insect Assassin 2/2
	Deathtouch
	*/

int card_krenko_tin_street_kingpin(int player, int card, event_t event){
	/*
	CARD_ID_KRENKO_TIN_STREET_KINGPIN	19933
	Krenko, Tin Street Kingpin	|2|R
	Legendary Creature - Goblin 1/2
	Whenever ~ attacks, put a +1/+1 counter on it, then create a number of 1/1 |Sred Goblin creature tokens equal to ~'s power.
	*/
	check_legend_rule(player, card, event);
	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		add_1_1_counter(player, card, player, card);
		generate_tokens_by_id(player, card, CARD_ID_GOBLIN, get_power(player, card));
	}
	return 0;
}

	/*
	CARD_ID_KRONCH_WRANGLER	19934
	Kronch Wrangler	|1|G
	Creature - Human Warrior 2/1
	Trample
	Whenever a creature with power 4 or greater enters the battlefield under your control, put a +1/+1 counter on ~.
	*/

int card_law_rune_enforcer(int player, int card, event_t event){
	/*
	CARD_ID_LAW_RUNE_ENFORCER	19935
	Law-Rune Enforcer	|W
	Creature - Human Soldier 1/2
	|1, |T: Tap target creature with converted mana cost 2 or greater.
	*/
	if(!IS_GAA_EVENT(event))
		return 0;

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.special = TARGET_SPECIAL_CMC_GREATER_OR_EQUAL;
	td.extra = 2;

	if( event == EVENT_RESOLVE_ACTIVATION )
		tap_card(get_card_instance(player, card)->targets[0].player, get_card_instance(player, card)->targets[0].card);

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_CAN_TARGET, MANACOST_X(1), 0, &td, "TARGET_CREATURE");
}

	/*
	CARD_ID_LAZOTEP_BEHEMOTH	19936
	Lazotep Behemoth	|4|B
	Creature - Zombie Hippo 5/4
	*/

static int lazotep_plating_effect(int player, int card, event_t event){
	if( event == EVENT_STATIC_EFFECTS )
		player_bits[player] |= PB_PLAYER_HAS_HEXPROOF;

	if( eot_trigger(player, card, event) )
		kill_card(player, card, KILL_EXILE);

	return 0;
}
int card_lazotep_plating(int player, int card, event_t event){
	/*
	CARD_ID_LAZOTEP_PLATING	19937
	Lazotep Plating	|1|U
	Instant
	Amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	You and permanents you control gain hexproof until end of turn. (You and they can't be the targets of spells or abilities your opponents control.)
	*/
	if(!IS_GS_EVENT(player, card, event))
		return 0;

	if(event == EVENT_RESOLVE_SPELL ){
		amass(player, card, 1);
		int c;
		for (c = 0; c < active_cards_count[player]; ++c){
			if (in_play(player, c) && is_what(player, c, TYPE_PERMANENT)){
				pump_ability_until_eot(player, card, player, c, 0, 0, 0, SP_KEYWORD_HEXPROOF);
			}
		}
		create_legacy_effect(player, card, &lazotep_plating_effect);
		kill_card(player, card, KILL_DESTROY);
	}
	return basic_spell(player, card, event);
}

int card_lazotep_reaver(int player, int card, event_t event){
	/*
	CARD_ID_LAZOTEP_REAVER	19938
	Lazotep Reaver	|1|B
	Creature - Zombie Beast 1/2
	When ~ enters the battlefield, amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if (event == EVENT_ETB_ABILITY)
		amass(player, card, 1);

	return 0;
}

int card_leyline_prowler(int player, int card, event_t event){
	/*
	CARD_ID_LEYLINE_PROWLER	19939
	Leyline Prowler	|1|B|G
	Creature - Nightmare Beast 2/3
	Deathtouch, lifelink
	|T: Add one mana of any color.
	*/
	deathtouch(player, card, event);
	lifelink(player, card, event);
	return mana_producing_creature_all_one_color(player, card, event, 0, COLOR_TEST_ANY_COLORED, 1);
}

	/*
	CARD_ID_LILIANAS_TRIUMPH	19940
	Liliana's Triumph	|1|B
	Instant
	Each opponent sacrifices a creature. If you control a Liliana planeswalker, each opponent also discards a card.
	*/

int not_marked(int iid, intptr_t markedptr, int player, int card);
static int liliana_dreadhorde_general_effect(int player, int card, event_t event){

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->damage_target_player > -1 ){
			if( get_id(instance->damage_target_player, instance->damage_target_card) != CARD_ID_LILIANA_DREADHORDE_GENERAL ){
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
				count_for_gfp_ability(player, card, event, player, TYPE_CREATURE, NULL);
			}
		}
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( result && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		int amount = BYTE0(result);
		draw_cards(player, amount);
		kill_card(player, card, KILL_EXILE);
	}

	if( event == EVENT_CLEANUP && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}
int card_liliana_dreadhorde_general(int player, int card, event_t event){
	/*
	CARD_ID_LILIANA_DREADHORDE_GENERAL	19941
	Liliana, Dreadhorde General	|4|B|B
	Legendary Planeswalker - Liliana (6)
	Whenever a creature you control dies, draw a card.
	+1: Create a 2/2 |Sblack Zombie creature token.
	-4: Each player sacrifices two creatures.
	-9: Each opponent chooses a permanent they control of each permanent type and sacrifices the rest.
	*/
	check_legend_rule(player, card, event);

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int found = 0;
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) ){
				card_instance_t *inst = get_card_instance(player, c);
				if( inst->info_slot_fn == liliana_dreadhorde_general_effect ){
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
			int legacy = create_targetted_legacy_effect(player, card, &liliana_dreadhorde_general_effect, player, card);
			card_instance_t *inst = get_card_instance(player, legacy);
			inst->targets[0].player = player;
			inst->targets[0].card = card;
			inst->number_of_targets = 1;
			add_status(player, legacy, STATUS_INVISIBLE_FX);
		}
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		count_for_gfp_ability(player, card, event, player, TYPE_CREATURE, 0);
	}

	if( get_card_instance(player, card)->kill_code <= 0 ){
		int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
		if( result ){
			int amount = BYTE0(result);
			draw_cards(player, amount);
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 6);
	}

	enum{
		CHOICE_TOKEN = 1,
		CHOICE_SAC,
		CHOICE_CATACLYSM,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Create a Zombie", 								1, 		5, 																+1,
							"Each player sacs", 						1,		5, 																-4,
							"Opponent chooses & sacs", 	1, 		count_permanents_by_type(1-player, TYPE_PERMANENT), 			-9);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_TOKEN ){
			generate_token_by_id(player, card, CARD_ID_ZOMBIE);
		}

		if( choice == CHOICE_SAC ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to sacrifice.");
			test.qty = 2;
			APNAP(p, { new_sacrifice(player, card, p, SAC_CAUSED | SAC_NO_CANCEL, &test); };);
		}

		if( choice == CHOICE_CATACLYSM ){
			char marked[2][151];
			memset(marked, 0, sizeof(marked));
			target_definition_t td;
			default_target_definition(player, card, &td, 0);
			td.allowed_controller = 1-player;
			td.who_chooses = 1-player;
			td.allow_cancel = 0;
			td.illegal_abilities = 0;

			type_t types[] = { TYPE_ARTIFACT, TYPE_CREATURE, TYPE_ENCHANTMENT, TYPE_LAND, TARGET_TYPE_PLANESWALKER };
			const char* prompts[] = { "TARGET_ARTIFACT", "TARGET_CREATURE", "TARGET_ENCHANTMENT", "TARGET_LAND", "TARGET_PLANESWALKER"};

			int i, c;
			for (i = 0; i < 5; ++i){
				td.required_type = types[i];
				if (can_target(&td) && new_pick_target(&td, prompts[i], 0, 0)){
					c = instance->targets[0].card;
					marked[1-player][c] = 1;
					card_instance_t* aff = get_card_instance(1-player, c);

					// It's legal to choose the same permanent for more than one type, but don't let the AI
					aff->state |= STATE_TARGETTED;
					if (1-player == AI || ai_is_speculating == 1){
						aff->state |= STATE_CANNOT_TARGET;
					}
				}
			}
			td.required_type = TYPE_PERMANENT;
			td.required_subtype = SUBTYPE_TRIBAL;
			if (can_target(&td) && new_pick_target(&td, "Select a tribal card", 0, GS_LITERAL_PROMPT)){
				c = instance->targets[0].card;
				marked[1-player][c] = 1;
				card_instance_t* aff = get_card_instance(1-player, c);

				// It's legal to choose the same permanent for more than one type, but don't let the AI
				aff->state |= STATE_TARGETTED;
				if (1-player == AI || ai_is_speculating == 1){
					aff->state |= STATE_CANNOT_TARGET;
				}
			}

			for (c = 0; c < active_cards_count[1-player]; ++c){
				if (marked[1-player][c]){
					// In particular, don't leave the cannot-target markers in place while sacrificing, or they interfere with leave-play triggers
					get_card_instance(1-player, c)->state &= ~(STATE_TARGETTED | STATE_CANNOT_TARGET);
				}
			}
			if( can_sacrifice(player, 1-player, 1, TYPE_PERMANENT, 0) ){
				test_definition_t this_test;
				default_test_definition(&this_test, TYPE_PERMANENT);
				this_test.special_selection_function = &not_marked;
				this_test.value_for_special_selection_function = (intptr_t)marked;
				new_manipulate_all(player, card, 1-player, &this_test, ACT_KILL_SACRIFICE);
			}
		}

	}

	return planeswalker(player, card, event, 6);
}

	/*
	CARD_ID_LIVING_TWISTER	19942
	Living Twister	|R|R|G
	Creature - Elemental 2/5
	|1|R, Discard a land card: ~ deals 2 damage to any target.
	|G: Return a tapped land you control to its owner's hand.
	*/

	/*
	CARD_ID_LOXODON_SERGEANT	19943
	Loxodon Sergeant	|3|W
	Creature - Elephant Soldier 3/3
	Vigilance
	When ~ enters the battlefield, other creatures you control gain vigilance until end of turn.
	*/

	/*
	CARD_ID_MODO_THE_GNARLED_ORACLE	19944
	M'Odo, the Gnarled Oracle	|B|U|G
	Legendary Creature - Zombie Elf Wizard 0/3
	Eminence - |X, Discard a card: Target player reveals cards from the top of their library until they reveal a creature card with converted mana cost X or less. Put that card onto the batlefield under your control, then that player shuffles the rest into their library. Activate this ability only if ~ is on the battlefield or in the command zone.
	*/

	/*
	CARD_ID_MAKESHIFT_BATTALION	19945
	Makeshift Battalion	|2|W
	Creature - Human Soldier 3/2
	Whenever ~ and at least two other creatures attack, put a +1/+1 counter on ~.
	*/

int card_mana_geode(int player, int card, event_t event){
	/*
	CARD_ID_MANA_GEODE	19946
	Mana Geode	|3
	Artifact
	When ~ enters the battlefield, scry 1.
	|T: Add one mana of any color.
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY )
		scry(player, 1);
	return artifact_mana_all_one_color(player, card, event, 1, 0);
}

	/*
	CARD_ID_MARTYR_FOR_THE_CAUSE	19947 => 0x20044c2 card_core_prowler
	Martyr for the Cause	|1|W
	Creature - Human Soldier 2/2
	When ~ dies, proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

static int massacre_girl_legacy(int player, int card, event_t event){
	if( event == EVENT_GRAVEYARD_FROM_PLAY )
		count_for_gfp_ability(player, card, event, ANYBODY, TYPE_CREATURE, 0);

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( result ){
		card_instance_t* instance = get_card_instance(player, card);
		int c, mgp = instance->targets[1].player, mgc = instance->targets[1].card;
		APNAP(p, {
			for(c=0;c<active_cards_count[p];c++){
				if( in_play(p, c) && !is_this_dying(p, c) && is_what(p, c, TYPE_CREATURE) && !( p == mgp && c == mgc) ){
					if( mgp != -1 && mgc != -1 && in_play(mgp, mgc) )
						pump_until_eot_merge_previous(mgp, mgc, p, c, -result, -result);
					else
						pump_until_eot_merge_previous(player, card, p, c, -result, -result);
				}
			}
		};);
	}

	if( eot_trigger(player, card, event) )
		kill_card(player, card, KILL_EXILE);

	return 0;
}
int card_massacre_girl(int player, int card, event_t event){
	/*
	CARD_ID_MASSACRE_GIRL	19948
	Massacre Girl	|3|B|B
	Legendary Creature - Human Assassin 4/4
	Menace
	When ~ enters the battlefield, each other creature gets -1/-1 until end of turn. Whenever a creature dies this turn, each creature other than ~ gets -1/-1 until end of turn.
	*/
	check_legend_rule(player, card, event);
	menace(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		int c, legacy = create_legacy_effect(player, card, &massacre_girl_legacy);
		ASSERT(legacy != -1);
		get_card_instance(player, legacy)->targets[1].player = player;
		get_card_instance(player, legacy)->targets[1].card = card;
		add_status(player, legacy, STATUS_INVISIBLE_FX);
		APNAP(p, {
				for(c=0;c<active_cards_count[p];c++){
					if( in_play(p, c) && is_what(p, c, TYPE_CREATURE) && !( p == player && c == card) ){
						pump_until_eot_merge_previous(player, card, p, c, -1, -1);
					}
				}
		};);
	}

	return 0;
}

static int mayhem_devil_effect(int player, int card, event_t event){

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->damage_target_player > -1 ){
			if( get_id(instance->damage_target_player, instance->damage_target_card) != CARD_ID_MAYHEM_DEVIL ){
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
						return 0;
					}
				}
				if( kill_code == KILL_SACRIFICE ){
					count_for_gfp_ability(player, card, event, ANYBODY, TYPE_PERMANENT, NULL);
				}
			}
		}
	}

	int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( result && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		int amount = BYTE0(result);
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		td.allow_cancel = 0;
		while( amount ){
			if( can_target(&td) && pick_target(&td, "TARGET_ANY") ){
				damage_target0(player, card, 1);
			}
			get_card_instance(player, card)->number_of_targets = 0;
			amount--;
		}
		kill_card(player, card, KILL_EXILE);
	}

	if( event == EVENT_CLEANUP && ! check_status(player, card, STATUS_INVISIBLE_FX) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}
int card_mayhem_devil(int player, int card, event_t event){
	/*
	CARD_ID_MAYHEM_DEVIL	19949
	Mayhem Devil	|1|B|R
	Creature - Devil 3/3
	Whenever a player sacrifices a permanent, ~ deals 1 damage to any target.
	*/
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		int found = 0;
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) ){
				card_instance_t *inst = get_card_instance(player, c);
				if( inst->info_slot_fn == mayhem_devil_effect ){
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
			int legacy = create_targetted_legacy_effect(player, card, &mayhem_devil_effect, player, card);
			card_instance_t *inst = get_card_instance(player, legacy);
			inst->targets[0].player = player;
			inst->targets[0].card = card;
			inst->number_of_targets = 1;
			add_status(player, legacy, STATUS_INVISIBLE_FX);
		}
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		if( get_card_instance(affected_card_controller, affected_card)->kill_code == KILL_SACRIFICE )
		{
			count_for_gfp_ability(player, card, event, ANYBODY, TYPE_PERMANENT, NULL);
		}
	}

	if( get_card_instance(player, card)->kill_code <= 0 ){
		int result = resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
		if( result ){
			int amount = BYTE0(result);
			target_definition_t td;
			default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
			td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
			td.allow_cancel = 0;
			while( amount ){
				if( can_target(&td) && pick_target(&td, "TARGET_ANY") ){
					damage_target0(player, card, 1);
				}
				get_card_instance(player, card)->number_of_targets = 0;
				amount--;
			}
		}
	}

	return 0;
}

int card_merfolk_skydiver(int player, int card, event_t event){
	/*
	CARD_ID_MERFOLK_SKYDIVER	19950
	Merfolk Skydiver	|G|U
	Creature - Merfolk Mutant 1/1
	Flying
	When ~ enters the battlefield, put a +1/+1 counter on target creature you control.
	|3|G|U: Proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.allow_cancel = 0;
		td.preferred_controller = player;

		card_instance_t *instance = get_card_instance(player, card);

		if( can_target(&td) && pick_target(&td, "TARGET_CREATURE") ){
			add_1_1_counter(player, card, instance->targets[0].player, instance->targets[0].card);
		}
		instance->number_of_targets = 0;
	}

	if(!IS_GAA_EVENT(event))
		return 0;

	if( event == EVENT_RESOLVE_ACTIVATION )
		proliferate(player, card);

	return generic_activated_ability(player, card, event, 0, MANACOST_XGU(3, 1, 1), 0, NULL, NULL);
}

	/*
	CARD_ID_MIZZIUM_TANK	19951
	Mizzium Tank	|1|R|R
	Artifact - Vehicle 3/2
	Trample
	Whenever you cast a noncreature spell, ~ becomes an artifact creature and gets +1/+1 until end of turn.
	Crew 1 (Tap any number of creatures you control with total power 1 or more: This Vehicle becomes an artifact creature until end of turn.)
	*/

	/*
	CARD_ID_MOBILIZED_DISTRICT	19952
	Mobilized District	""
	Land
	|T: Add |C.
	|4: ~ becomes a 3/3 Citizen creature with vigilance until end of turn. It's still a land. This ability costs |1 less to activate for each legendary creature and planeswalker you control.
	*/

	/*
	CARD_ID_MOWU_LOYAL_COMPANION	19953	-> Bartel Runeaxe
	Mowu, Loyal Companion	|3|G
	Legendary Creature - Hound 3/3
	Vigilance, trample
	If one or more +1/+1 counters would be put on ~, that many plus one +1/+1 counters are put on it instead.
	*/

	/*
	CARD_ID_NAGA_ETERNAL	19954
	Naga Eternal	|2|U
	Creature - Zombie Naga 3/2
	*/

	/*
	CARD_ID_NAHIRIS_STONEBLADES	19955
	Nahiri's Stoneblades	|1|R
	Instant
	Up to two target creatures each get +2/+0 until end of turn.
	*/

int card_nahiri_storm_of_stone(int player, int card, event_t event){
	/*
	CARD_ID_NAHIRI_STORM_OF_STONE	19956
	Nahiri, Storm of Stone	|2|RW|RW
	Legendary Planeswalker - Nahiri (6)
	As long as it's your turn, creatures you control have first strike and equip abilities you activate cost |1 less to activate.
	-X: ~ deals X damage to target tapped creature.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);
	if( current_turn == player )
		boost_subtype(player, card, event, -1, 0,0, KEYWORD_FIRST_STRIKE, 0, BCT_CONTROLLER_ONLY | BCT_INCLUDE_SELF);

	if( event == EVENT_ETB_ABILITY ){
		draw_cards(player, 1);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 6);
	}

	card_instance_t* instance = get_card_instance(player, card);

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.required_state = TARGET_STATE_TAPPED;
	if( player == AI ){
		td.toughness_requirement = count_counters(player, card, COUNTER_LOYALTY) | TARGET_PT_LESSER_OR_EQUAL;
	}
	td.allow_cancel = 1;

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Damage a creature", can_target(&td), 5, 0);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			int counters_to_remove = 0;
			if( pick_target(&td, "ROYAL_ASSASSIN") ){
				counters_to_remove = MIN(count_counters(player, card, COUNTER_LOYALTY), get_toughness(instance->targets[0].player, instance->targets[0].card));
				if( player == HUMAN ){
					counters_to_remove = choose_a_number(player, "Pay how much Loyalty?", counters_to_remove);
				}
			}
			if( spell_fizzled != 1 ){
				if( counters_to_remove < 1 || counters_to_remove > count_counters(player, card, COUNTER_LOYALTY) ){
					spell_fizzled = 1;
				}
				else{
					remove_counters(player, card, player, card, COUNTER_LOYALTY, counters_to_remove);
					instance->targets[1].player = counters_to_remove;
				}
			}
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			damage_target0(player, card, instance->targets[1].player);
		}
	}

	return planeswalker(player, card, event, 6);
}


int card_narsets_reversal(int player, int card, event_t event){
	/*
	CARD_ID_NARSETS_REVERSAL	19957
	Narset's Reversal	|U|U
	Instant
	Copy target instant or sorcery spell, then return it to its owner's hand. You may choose new targets for the copy.
	*/
	if( event == EVENT_RESOLVE_SPELL ){
		if( counterspell_validate(player, card, NULL, 0) ){
			card_instance_t *instance = get_card_instance(player, card);
			if( pre_counterspell(player, card, instance->targets[0].player, instance->targets[0].card) ){
				copy_spell_from_stack(player, instance->targets[0].player, instance->targets[0].card);
				bounce_permanent(instance->targets[0].player, instance->targets[0].card);
			}
			else{
				kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_COUNTERSPELL, NULL, NULL, 1, NULL);
}

int card_narset_parter_of_veils(int player, int card, event_t event){
	/*
	CARD_ID_NARSET_PARTER_OF_VEILS	19958
	Narset, Parter of Veils	|1|U|U
	Legendary Planeswalker - Narset (5)
	Each opponent can't draw more than one card each turn.
	-2: Look at the top four cards of your library. You may reveal a noncreature, nonland card from among them and put it into your hand. Put the rest on the bottom of your library in a random order.
	*/
	check_legend_rule(player, card, event);

	if( cards_drawn_this_turn[1-player] > 0 && trigger_condition == TRIGGER_REPLACE_CARD_DRAW && affect_me(player, card) && reason_for_trigger_controller == 1-player )
		suppress_draw = 1;

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	test_definition_t test;
	new_default_test_definition(&test, TYPE_CREATURE | TYPE_LAND, "Select a nonland, noncreature card.");
	test.type_flag = DOESNT_MATCH;

	card_instance_t* instance = get_card_instance(player, card);

	if (event == EVENT_CAN_ACTIVATE){
		if( count_counters(player, card, COUNTER_LOYALTY) < 2 ){
			return 0;
		}
	}

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Look at top 4", 1, 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		reveal_top_cards_of_library_and_choose(player, card, player, 4, 0, TUTOR_HAND, 1, TUTOR_BOTTOM_OF_DECK_RANDOM, 0, &test);
	}

	return planeswalker(player, card, event, 5);
}

int card_neheb_dreadhorde_champion(int player, int card, event_t event){
	/*
	CARD_ID_NEHEB_DREADHORDE_CHAMPION	19959
	Neheb, Dreadhorde Champion	|2|R|R
	Legendary Creature - Zombie Minotaur Warrior 5/4
	Trample
	Whenever ~ deals combat damage to a player or planeswalker, you may discard any number of cards. If you do, draw that many cards and add that much |R. Until end of turn, you don't lose this mana as steps and phases end.
	*/
	check_legend_rule(player, card, event);
	if (damage_dealt_by_me(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_MAY_DAMAGE_PLANESWALKER)){
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_ANY, "Select a card to discard.");
		this_test.zone = TARGET_ZONE_HAND;
		int count = hand_count[player];
		int amount = 0;
		while( count > 0 ){
				int result = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &this_test);
				if( result != -1 ){
					discard_card(player, result);
					amount++;
					count--;
				}
				else{
					break;
				}
		}
		draw_cards(player, amount);
		produce_mana(player, COLOR_RED, amount);
		mana_doesnt_drain_until_eot(player, COLOR_RED, amount);
	}

	return 0;
}

int card_neoform(int player, int card, event_t event){
	/*
	CARD_ID_NEOFORM	19960
	Neoform	|G|U
	Sorcery
	As an additional cost to cast this spell, sacrifice a creature.
	Search your library for a creature card with converted mana cost equal to 1 plus the sacrificed creature's converted mana cost, put that card onto the battlefield with an additional +1/+1 counter on it, then shuffle your library.
	*/
	if( event == EVENT_CAN_CAST ){
		return generic_spell(player, card, event, GS_SAC_CREATURE_AS_COST, NULL, NULL, 1, NULL);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			test_definition_t test;
			new_default_test_definition(&test, TYPE_CREATURE, "Select a creature to sacrifice.");
			int sac = new_sacrifice(player, card, player, SAC_JUST_MARK|SAC_AS_COST|SAC_RETURN_CHOICE, &test);
			if (!sac){
				cancel = 1;
				return 0;
			}
			get_card_instance(player, card)->info_slot = get_cmc(BYTE2(sac), BYTE3(sac))+1;
			kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
		}
	}


	if( event == EVENT_RESOLVE_SPELL ){
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.cmc = get_card_instance(player, card)->info_slot;
		scnprintf(test.message, 100, "Select a creature card with CMC %d.", get_card_instance(player, card)->info_slot);
		int card_added = new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_MAX_CMC, &test);
		if( card_added > -1 ){
			++hack_silent_counters;
			add_1_1_counter(player, card, player, card_added);
			--hack_silent_counters;
		}
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int card_nicol_bolas_dragon_god(int player, int card, event_t event){
	/*
	CARD_ID_NICOL_BOLAS_DRAGON_GOD	19961
	Nicol Bolas, Dragon-God	|U|B|B|B|R
	Legendary Planeswalker - Bolas (4)
	~ has all loyalty abilities of all other planeswalkers on the battlefield.
	+1: You draw a card. Each opponent exiles a card from their hand or a permanent they control.
	-3: Destroy target creature or planeswalker.
	-8: Each opponent who doesn't control a legendary creature or planeswalker loses the game.
	*/
	check_legend_rule(player, card, event);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	if( event == EVENT_CAN_ACTIVATE ){
		int p, c;
		for (p = 0; p <= 1; ++p){
			for(c = 0; c < active_cards_count[p]; c++){
				if( in_play(p, c) && is_what(p, c, TARGET_TYPE_PLANESWALKER) && get_id(p, c) != CARD_ID_NICOL_BOLAS_DRAGON_GOD ){
					int iid = get_card_instance(p, c)->internal_card_id;
					CardFunction ptFunction = cards_data[iid].code_pointer;
					int act = ptFunction(player, card, EVENT_CAN_ACTIVATE);
					if( act == 99 ){
						return 99;
					}
				}
			}
		}
		return planeswalker(player, card, event, 4);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);

	card_instance_t* instance = get_card_instance(player, card);

	enum{
		CHOICE_IMITATE = 1,
		CHOICE_DRAW_EXILE,
		CHOICE_DESTROY,
		CHOICE_ULTIMATE,
	};

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int ab1 = 0;
		int p, c;
		player_bits[0] |= PB_CAN_USE_PW_ABILITIES_AS_INSTANT;
		player_bits[1] |= PB_CAN_USE_PW_ABILITIES_AS_INSTANT;
		for (p = 0; p <= 1; ++p){
			for(c = 0; c < active_cards_count[p]; c++){
				if( in_play(p, c) && is_planeswalker(p, c) && get_id(p, c) != CARD_ID_NICOL_BOLAS_DRAGON_GOD ){
					int iid = get_card_instance(p, c)->internal_card_id;
					CardFunction ptFunction = cards_data[iid].code_pointer;
					int act = ptFunction(player, card, EVENT_CAN_ACTIVATE);
					if( act ){
						ab1 = act;
						break;
					}
				}
			}
		}
		player_bits[0] &= ~PB_CAN_USE_PW_ABILITIES_AS_INSTANT;
		player_bits[1] &= ~PB_CAN_USE_PW_ABILITIES_AS_INSTANT;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER, DLG_NO_STORAGE,
							"Use another pw's ability", 			ab1,				10,		0,
							"Draw and opp chooses", 	1, 					5, 		+1,
							"Destroy", 			can_target(&td), 	10, 	-3,
							"Opp needs a hero", 		1, 					20, 	-8);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_IMITATE ){
			instance->number_of_targets = 0;
			int activable[14]; //It could be higher, but oh well...
			memset(activable, 0, sizeof(activable));
			int ac = 0;
			int oldpb0 = player_bits[0];
			int oldpb1 = player_bits[1];
			player_bits[0] |= PB_CAN_USE_PW_ABILITIES_AS_INSTANT;
			player_bits[1] |= PB_CAN_USE_PW_ABILITIES_AS_INSTANT;
			for (p = 0; p <= 1; ++p){
				for(c = 0; c < active_cards_count[p] && ac < 15; c++){
					if( in_play(p, c) && is_planeswalker(p, c) && get_id(p, c) != CARD_ID_NICOL_BOLAS_DRAGON_GOD ){
						int iid = get_card_instance(p, c)->internal_card_id;
						CardFunction ptFunction = cards_data[iid].code_pointer;
						if( ptFunction(player, card, EVENT_CAN_ACTIVATE) ){
							activable[ac] = iid;
							ac++;
						}
					}
				}
			}
			player_bits[0] = oldpb0;
			player_bits[1] = oldpb1;
			if( ! ac ){
				spell_fizzled = 1;
				return 0;
			}
			int choice2 = DIALOG(player, card, event, DLG_RANDOM, DLG_NO_STORAGE, DLG_OMIT_ILLEGAL, DLG_NO_DISPLAY_FOR_AI,
								get_card_name_by_id(cards_data[activable[0]].id), activable[0], 1,
								get_card_name_by_id(cards_data[activable[1]].id), activable[1], 1,
								get_card_name_by_id(cards_data[activable[2]].id), activable[2], 1,
								get_card_name_by_id(cards_data[activable[3]].id), activable[3], 1,
								get_card_name_by_id(cards_data[activable[4]].id), activable[4], 1,
								get_card_name_by_id(cards_data[activable[5]].id), activable[5], 1,
								get_card_name_by_id(cards_data[activable[6]].id), activable[6], 1,
								get_card_name_by_id(cards_data[activable[7]].id), activable[7], 1,
								get_card_name_by_id(cards_data[activable[8]].id), activable[8], 1,
								get_card_name_by_id(cards_data[activable[9]].id), activable[9], 1,
								get_card_name_by_id(cards_data[activable[10]].id), activable[10], 1,
								get_card_name_by_id(cards_data[activable[11]].id), activable[11], 1,
								get_card_name_by_id(cards_data[activable[12]].id), activable[12], 1,
								get_card_name_by_id(cards_data[activable[13]].id), activable[13], 1);
			if( ! choice2 ){
				spell_fizzled = 1;
				return 0;
			}
			// pay the costs for the selected card
			CardFunction ptFunction = cards_data[ activable[choice2-1] ].code_pointer;
			ptFunction(player, card, EVENT_ACTIVATE);
			if( spell_fizzled != 1 ){
				get_card_instance(player, card)->eot_toughness = activable[choice2-1];
				instance->targets[9].card++;	//will be decremented twice, once by itself, and once by the other card
			}
		}

		if( choice == CHOICE_DESTROY ){
			new_pick_target(&td, "TARGET_CREATURE_OR_PLANESWALKER", 0, 1);
		}

		instance->unk52 = choice;	// Have to squirrel data away all over card_instance_t to maintain compatibility with the other pws
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->unk52;

		if( choice == CHOICE_IMITATE ){
			int int_id = get_card_instance(player, card)->eot_toughness;
			CardFunction ptFunction = cards_data[int_id].code_pointer;
			ptFunction(player, card, EVENT_RESOLVE_ACTIVATION);
		}

		if( choice == CHOICE_DRAW_EXILE ){
			draw_a_card(player);
		/*	int ai_choice = 0;
			if( hand_count[1-player] ){
				ai_choice = 0;
			}
			else if( can_sacrifice(player, 1-player, 1, TYPE_PERMANENT, 0) ){
				ai_choice = 1;
			} */
			int choice2 = DIALOG(player, card, event, DLG_NO_STORAGE, DLG_NO_CANCEL, DLG_WHO_CHOOSES(1-player), DLG_NO_DISPLAY_FOR_AI, DLG_AUTOCHOOSE_IF_1, DLG_OMIT_ILLEGAL,
									"Discard a card", hand_count[1-player], 10,
									"Sac a permanent", can_sacrifice(player, 1-player, 1, TYPE_PERMANENT, 0), 5,
									"Do nothing",	!hand_count[1-player] && !can_sacrifice(player, 1-player, 1, TYPE_PERMANENT, 0), 0);
		//	do_dialog(1-player, player, card, -1, -1, " Discard a card\n Sac a permanent", ai_choice);
			if( choice2 == 1 ){
				discard(1-player, 0, player);
			}
			if( choice2 == 2 ){
				impose_sacrifice(player, card, 1-player, 1, TYPE_PERMANENT, 0, 0, 0, 0, 0, 0, 0, -1, 0);
			}
		}

		if( choice == CHOICE_DESTROY ){
			if( valid_target(&td) )
				kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}

		if( choice == CHOICE_ULTIMATE ){
			int die = 1;
			int c = active_cards_count[1-player]-1;
			while( c > -1 ){
				if( in_play(1-player, c) ){
					if( is_what(1-player, c, TARGET_TYPE_PLANESWALKER) || (is_what(1-player, c, TYPE_CREATURE) && is_legendary(1-player, c)) ){
						die = 0;
						break;
					}
				}
				c--;
			}
			if( die )
				lose_the_game(1-player);
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_NISSAS_TRIUMPH	19962
	Nissa's Triumph	|G|G
	Sorcery
	Search your library for up to two basic |H2Forest cards. If you control a Nissa planeswalker, instead search your library for up to three land cards. Reveal those cards, put them into your hand, then shuffle your library.
	*/

int card_nissa_who_shakes_the_world(int player, int card, event_t event){
	/*
	CARD_ID_NISSA_WHO_SHAKES_THE_WORLD	19963
	Nissa, Who Shakes the World	|3|G|G
	Legendary Planeswalker - Nissa (5)
	Whenever you tap |Ha Forest for mana, add an additional |G.
	+1: Put three +1/+1 counters on up to one target noncreature land you control. Untap it. It becomes a 0/0 Elemental creature with vigilance and haste that's still a land.
	-8: You get an emblem with "Lands you control have indestructible." Search your library for any number of |H2Forest cards, put them onto the battlefield tapped, then shuffle your library.
	*/
	check_legend_rule(player, card, event);

	if ((event == EVENT_COUNT_MANA || event == EVENT_TAP_CARD) && is_what(affected_card_controller, affected_card, TYPE_LAND)
		&& affected_card_controller == player && has_subtype(affected_card_controller, affected_card, get_hacked_subtype(player, card, SUBTYPE_FOREST)) && ! is_humiliated(player, card, AL_TRIG)){
		// See comments in card_mana_flare().

		if (!in_play(player, card)){
			return 0;
		}

		if (event == EVENT_COUNT_MANA){
			if (is_tapped(affected_card_controller, affected_card) || is_animated_and_sick(affected_card_controller, affected_card)
				|| !can_produce_mana(affected_card_controller, affected_card) ){
				return 0;
			}

			declare_mana_available(affected_card_controller, COLOR_GREEN, 1);
		} else {	// event == EVENT_TAP_CARD
			if (tapped_for_mana_color >= 0){
				/* Triggers even if the land produced no mana so long as it was tapped for a mana ability (such as a Tolarian Academy that somehow became a
				 * forest too, with no artifacts in play), by analogy with the ruling for Overabundance.  Differs from Mana Flare since that "adds one
				 * mana... of any type that land produced". */
				produce_mana(affected_card_controller, COLOR_GREEN, 1);
			}
		}
	}
	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td_land;
	default_target_definition(player, card, &td_land, TYPE_LAND);
	td_land.illegal_type = TYPE_CREATURE;
	td_land.allowed_controller = td_land.preferred_controller = player;

	enum{
		CHOICE_AWAKEN = 1,
		CHOICE_FORESTS,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Awaken", 		1,	5, 		+1,
							"Indestructible forests",	1,					10, 	-8);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_AWAKEN && can_target(&td_land) ){
			new_pick_target(&td_land, "Select target noncreature land.", 0, 0 | GS_LITERAL_PROMPT);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_AWAKEN ){
			if( validate_target(player, card, &td_land, 0) ){
				add_1_1_counters(instance->parent_controller, instance->parent_card, instance->targets[0].player, instance->targets[0].card, 3);
				untap_card(instance->targets[0].player, instance->targets[0].card);
				int legacy = animate_other(instance->parent_controller, instance->parent_card, instance->targets[0].player, instance->targets[0].card, 0,0, 0, SP_KEYWORD_VIGILANCE | SP_KEYWORD_HASTE, 0, 1);
				get_card_instance(player, legacy)->targets[9].card = SUBTYPE_ELEMENTAL;
			}
		}

		if( choice == CHOICE_FORESTS){
			generate_token_by_id(player, card, CARD_ID_NISSA_WHO_SHAKES_THE_WORLD_EMBLEM);
			test_definition_t this_test;
			new_default_test_definition(&this_test, TYPE_LAND, get_hacked_land_text(player, card, "Select %a card.", SUBTYPE_FOREST));
			this_test.subtype = get_hacked_subtype(player, card, SUBTYPE_FOREST);
			this_test.qty = count_deck_by_type(player, TYPE_LAND);
			new_global_tutor(player, player, TUTOR_FROM_DECK, TUTOR_PLAY_TAPPED, 0, AI_MAX_VALUE, &this_test);
		}
	}

	return planeswalker(player, card, event, 5);
}
int card_nissa_who_shakes_the_world_emblem(int player, int card, event_t event){
	/*
	CARD_ID_NISSA_WHO_SHAKES_THE_WORLD_EMBLEM	19964
	Nissa, Who Shakes the World Emblem	""(null-expansion)
	Emblem - Nissa
	Lands you control have indestructible.
	*/
	if (event == EVENT_ABILITIES && affected_card_controller == player && is_what(affected_card_controller, affected_card, TYPE_LAND))
		indestructible(affected_card_controller, affected_card, event);

	return 0;
}

static int colors_to_guilds(int iid){	//this could probably be done with some fancy bit magic, but let's keep it simple
	color_test_t colors = cards_data[iid].color;
	if( num_bits_set(colors) != 2 )
		return 0;
	if( colors == (COLOR_TEST_BLUE | COLOR_TEST_WHITE) )
		return 1<<0;
	if( colors == (COLOR_TEST_BLUE | COLOR_TEST_BLACK) )
		return 1<<1;
	if( colors == (COLOR_TEST_BLACK | COLOR_TEST_RED) )
		return 1<<2;
	if( colors == (COLOR_TEST_GREEN | COLOR_TEST_RED) )
		return 1<<3;
	if( colors == (COLOR_TEST_GREEN | COLOR_TEST_WHITE) )
		return 1<<4;
	if( colors == (COLOR_TEST_WHITE | COLOR_TEST_BLACK) )
		return 1<<5;
	if( colors == (COLOR_TEST_BLACK | COLOR_TEST_GREEN) )
		return 1<<6;
	if( colors == (COLOR_TEST_GREEN | COLOR_TEST_BLUE) )
		return 1<<7;
	if( colors == (COLOR_TEST_BLUE | COLOR_TEST_RED) )
		return 1<<8;
	if( colors == (COLOR_TEST_RED | COLOR_TEST_WHITE) )
		return 1<<9;
	return 0;
}
static int not_selected(int iid, intptr_t chosen, int unused1, int unused2){
	return (colors_to_guilds(iid) > 0) && !( colors_to_guilds(iid) & chosen );
}
int card_niv_mizzet_reborn(int player, int card, event_t event){
	/*
	CARD_ID_NIV_MIZZET_REBORN	19965
	Niv-Mizzet Reborn	|W|U|B|R|G
	Legendary Creature - Dragon Avatar 6/6
	Flying
	When ~ enters the battlefield, reveal the top ten cards of your library. For each color pair, choose a card that's exactly those colors from among them. Put the chosen cards into your hand and the rest on the bottom of your library in a random order.
	*/
	check_legend_rule(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);
	if( event == EVENT_ETB_ABILITY ){
		int max = MIN(count_deck(player), 10);
		if( max ){
			APNAP(p, {show_deck(p, deck_ptr[player], max, "Cards revealed by Niv-Mizzet Reborn", 0, str_Done );};);
			int deck_copy[max];
			int i;
			for(i=0; i<max; i++){
				deck_copy[i] = deck_ptr[player][0];
				remove_card_from_deck(player, 0);
			}
			int amount = max;
			int chosen = 0;
			char msg[100];
			scnprintf(msg, 100, "Select a card from a Guild you haven't chosen", max);
			test_definition_t test;
			new_default_test_definition(&test, TYPE_ANY, msg);
			while( amount ){
				test.special_selection_function = &not_selected;
				test.value_for_special_selection_function = (int)chosen;
				int selected = select_card_from_zone(player, player, deck_copy, amount, 0, AI_MAX_VALUE, -1, &test);
				if( selected == -1 ){
					break;
				}
				add_card_to_hand(player, deck_copy[selected]);
				chosen |= colors_to_guilds(deck_copy[selected]);
				for(i=selected; i<(amount-1); i++){
					deck_copy[i] = deck_copy[i+1];
				}
				amount--;
			}
			if( amount ){
				for(i=0; i<amount; i++){
					raw_put_iid_on_top_of_deck(player, deck_copy[i]);
				}
				put_top_x_on_bottom_in_random_order(player, amount);
			}
		}
	}

	return 0;
}

	/*
	CARD_ID_NO_ESCAPE	19966
	No Escape	|2|U
	Instant
	Counter target creature or planeswalker spell. If that spell is countered this way, exile it instead of putting it into its owner's graveyard.
	Scry 1.
	*/

int card_oath_of_kaya(int player, int card, event_t event){
	/*
	CARD_ID_OATH_OF_KAYA	19967
	Oath of Kaya	|1|W|B
	Legendary Enchantment
	When ~ enters the battlefield, it deals 3 damage to any target and you gain 3 life.
	Whenever an opponent attacks a planeswalker you control with one or more creatures, ~ deals 2 damage to that player and you gain 2 life.
	*/
	check_legend_rule(player, card, event);

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
		td.allow_cancel = 0;
		if( can_target(&td) && pick_target(&td, "TARGET_ANY") ){
			damage_target0(player, card, 3);
		}
		gain_life(player, 3);
	}

	store_attackers(player, card, event, DAT_ATTACKS_PLANESWALKER, 1-player, -1, NULL);
	dat_ability(player, card, event, DAT_ATTACKS_PLANESWALKER | RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		damage_player(1-player, 2, player, card);
		gain_life(player, 2);
	}

	return global_enchantment(player, card, event);
}

	/*
	CARD_ID_OB_NIXILISS_CRUELTY	19968
	Ob Nixilis's Cruelty	|2|B
	Instant
	Target creature gets -5/-5 until end of turn. If that creature would die this turn, exile it instead.
	*/

int card_ob_nixilis_the_hate_twisted(int player, int card, event_t event){
	/*
	CARD_ID_OB_NIXILIS_THE_HATE_TWISTED	19969
	Ob Nixilis, the Hate-Twisted	|3|B|B
	Legendary Planeswalker - Nixilis (5)
	Whenever an opponent draws a card, ~ deals 1 damage to that player.
	-2: Destroy target creature. Its controller draws two cards.
	*/
	check_legend_rule(player, card, event);
	if (card_drawn_trigger(player, card, event, 1-player, RESOLVE_TRIGGER_MANDATORY)){
		damage_player(1-player, 1, player, card);
	}
	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) || count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Destroy a creature", can_target(&td), 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_CREATURE", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
			draw_cards(instance->targets[0].player, 2);
		}
	}

	return planeswalker(player, card, event, 5);
}

int card_paradise_druid(int player, int card, event_t event){
	/*
	CARD_ID_PARADISE_DRUID	19970
	Paradise Druid	|1|G
	Creature - Elf Druid 2/1
	~ has hexproof as long as it's untapped.(It can't be the target of spells or abilities your opponents control.)
	|T: Add one mana of any color.
	*/

	if (event == EVENT_ABILITIES && affect_me(player, card) && !is_tapped(player, card))
		hexproof(player, card, event);

	return mana_producing_creature_all_one_color(player, card, event, 5, COLOR_TEST_ANY_COLORED, 1);
}

int card_parhelion_ii(int player, int card, event_t event){
	/*
	CARD_ID_PARHELION_II	19971
	Parhelion II	|6|W|W
	Legendary Artifact - Vehicle 5/5
	Flying, first strike, vigilance
	Whenever ~ attacks, create two 4/4 |Swhite Angel creature tokens with flying and vigilance that are attacking.
	Crew 4 (Tap any number of creatures you control with total power 4 or more: This Vehicle becomes an artifact creature until end of turn.)
	*/
	check_legend_rule(player, card, event);
	vigilance(player, card, event);

	dat_ability(player, card, event, DAT_RESOLVE_TRIGGER_MANDATORY, 0);
	if ( event == EVENT_DAT_ABILITY )
	{
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_ANGEL, &token);
		token.qty = 2;
		token.s_key_plus = SP_KEYWORD_VIGILANCE;
		token.action = TOKEN_ACTION_ATTACKING_UNTAPPED;
		generate_token(&token);
	}

	return vehicle(player, card, event, 4);
}

int card_planewide_celebration(int player, int card, event_t event){
	/*
	CARD_ID_PLANEWIDE_CELEBRATION	19972
	Planewide Celebration	|5|G|G
	Sorcery
	Choose four. You may choose the same mode more than once.
	* Create a 2/2 Citizen creature token that's all colors.
	* Return target permanent card from your graveyard to your hand.
	* Proliferate.
	* You gain 4 life.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	enum
	{
		CHOICE_TOKEN = 1,
		CHOICE_RETURN,
		CHOICE_PROLIFERATE,
		CHOICE_GAIN_LIFE,
	};

	test_definition_t this_test;
	new_default_test_definition(&this_test, TYPE_PERMANENT, "Select a card to return to your hand.");

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		int i, aig = count_graveyard_by_type(player, TYPE_PERMANENT), cig = 0;
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			int choices[4] = {0, 0, 0, 0};
			instance->info_slot = 0;
			for(i=0; i<4; i++){
				int priority_life = 20-life[player];
				priority_life-= (choices[0] == CHOICE_GAIN_LIFE ? 5 : 0);
				priority_life-= (choices[1] == CHOICE_GAIN_LIFE ? 5 : 0);
				priority_life-= (choices[2] == CHOICE_GAIN_LIFE ? 5 : 0);
				int ab2 = generic_spell(player, card, EVENT_CAN_CAST, GS_GRAVE_RECYCLER, NULL, NULL, 1, &this_test) && aig;

				int choice = DIALOG(player, card, event, DLG_NO_STORAGE, DLG_RANDOM,
									"Generate a Citizen", 1, 5,
									"Return a permanent card from grave to hand", ab2, 10,
									"Proliferate", 1, 10,
									"Gain 4 life", 1, priority_life);

				if( ! choice ){
					spell_fizzled = 1;
					return 0;
				}
				choices[i] = choice;
				if( choice == CHOICE_RETURN ){
					aig--;
					cig++;
				}
			}
			SET_BYTE0(instance->info_slot) += choices[0];
			SET_BYTE1(instance->info_slot) += choices[1];
			SET_BYTE2(instance->info_slot) += choices[2];
			SET_BYTE3(instance->info_slot) += choices[3];
		}
		if( cig ){
			select_multiple_cards_from_graveyard(player, player, 1, AI_MAX_VALUE, &this_test, cig, &instance->targets[0]);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int target_num = 0;
		int i;
		/* If the second mode is chosen at least once, and every target permanent card is an illegal target by the time Planewide Celebration tries to resolve, the spell 
		* doesn't resolve. None of the other chosen modes happen. If only some of the targets are illegal targets but at least one is still legal, you still do as much as you 
		* can and the illegal targets aren't affected.
		* (2019-05-03) */
		for(i=0; i<4; i++){
			int choice = BYTE0(instance->info_slot);
			int good = 0, bad = 0;
			if( i == 1 ){
				choice = BYTE1(instance->info_slot);
			}
			if( i == 2 ){
				choice = BYTE2(instance->info_slot);
			}
			if( i == 3 ){
				choice = BYTE3(instance->info_slot);
			}
			if( choice == CHOICE_RETURN ){
				int selected = validate_target_from_grave(player, card, player, target_num);
				if( selected != -1 ){
					good++;
				}
				else{
					bad++;
				}
				target_num++;
			}
			if( bad && !good ){
				kill_card(player, card, KILL_DESTROY);
				return 0;
			}
		}
		target_num = 0;
		/* No matter which combination of modes you choose, you always follow the instructions of Planewide Celebration in the order they are written. If a mode is chosen more 
		* than once, you perform that mode's instruction that many times sequentially.
		* (2019-05-03) */
		for(i=0; i<4; i++){
			int choice = BYTE0(instance->info_slot);
			if( i == 1 ){
				choice = BYTE1(instance->info_slot);
			}
			if( i == 2 ){
				choice = BYTE2(instance->info_slot);
			}
			if( i == 3 ){
				choice = BYTE3(instance->info_slot);
			}
			if( choice == CHOICE_TOKEN ){
				token_generation_t token;
				default_token_definition(player, card, CARD_ID_CITIZEN, &token);
				token.pow = token.tou = 2;
				token.color_forced = COLOR_TEST_ANY_COLORED;
				token.no_sleight = 1;
				generate_token(&token);
			}
		}
		for(i=0; i<4; i++){
			int choice = BYTE0(instance->info_slot);
			if( i == 1 ){
				choice = BYTE1(instance->info_slot);
			}
			if( i == 2 ){
				choice = BYTE2(instance->info_slot);
			}
			if( i == 3 ){
				choice = BYTE3(instance->info_slot);
			}
			if( choice == CHOICE_RETURN ){
				int selected = validate_target_from_grave(player, card, player, target_num);
				if( selected != -1 ){
					from_grave_to_hand(player, selected, TUTOR_HAND);
				}
				target_num++;
			}
		}
		for(i=0; i<4; i++){
			int choice = BYTE0(instance->info_slot);
			if( i == 1 ){
				choice = BYTE1(instance->info_slot);
			}
			if( i == 2 ){
				choice = BYTE2(instance->info_slot);
			}
			if( i == 3 ){
				choice = BYTE3(instance->info_slot);
			}
			if( choice == CHOICE_PROLIFERATE ){
				proliferate(player, card);
			}
		}
		for(i=0; i<4; i++){
			int choice = BYTE0(instance->info_slot);
			if( i == 1 ){
				choice = BYTE1(instance->info_slot);
			}
			if( i == 2 ){
				choice = BYTE2(instance->info_slot);
			}
			if( i == 3 ){
				choice = BYTE3(instance->info_slot);
			}
			if( choice == CHOICE_GAIN_LIFE ){
				gain_life(player, 4);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_PLEDGE_OF_UNITY	19973
	Pledge of Unity	|1|G|W
	Instant
	Put a +1/+1 counter on each creature you control. You gain 1 life for each creature you control.
	*/

	/*
	CARD_ID_POLLENBRIGHT_DRUID	19974
	Pollenbright Druid	|1|G
	Creature - Elf Druid 1/1
	When ~ enters the battlefield, choose one -
	* Put a +1/+1 counter on target creature.
	* Proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

	/*
	CARD_ID_POUNCING_LYNX	19975
	Pouncing Lynx	|1|W
	Creature - Cat 2/1
	As long as it's your turn, ~ has first strike.
	*/

	/*
	CARD_ID_PRICE_OF_BETRAYAL	19976
	Price of Betrayal	|B
	Sorcery
	Remove up to five counters from target artifact, creature, planeswalker, or opponent.
	*/

int card_prismite(int player, int card, event_t event){
	/*
	CARD_ID_PRISMITE	19977 Used externally: Stonework Packbeast; I have no idea how to count mana properly for this thing
	Prismite	|2
	Artifact Creature - Golem 2/1
	|2: Add one mana of any color.
	*/
	//if( event == EVENT_RESOLVE_SPELL && player == AI && !(trace_mode & 2) )
	//	get_card_instance(player, card)->state |= STATE_NO_AUTO_TAPPING;	// AI will still draw mana, but reluctantly.

	if (event == EVENT_COUNT_MANA && affect_me(player, card) && can_produce_mana(player, card)){	// Taken from Celestial Prism - it seems super wrong, but let it declare up to three colored mana available at any time.
		if( has_mana_for_activated_ability(player, card, MANACOST_X(2)) ){
			if( has_mana_for_activated_ability(player, card, MANACOST_X(4)) ){
				if( has_mana_for_activated_ability(player, card, MANACOST_X(6)) ){
					declare_mana_available_hex(player, COLOR_TEST_ANY_COLORED, 3);
					declare_mana_available(player, COLOR_COLORLESS, -3);
				}
				else{
					declare_mana_available_hex(player, COLOR_TEST_ANY_COLORED, 2);
					declare_mana_available(player, COLOR_COLORLESS, -2);
				}
			}
			else{
				declare_mana_available_hex(player, COLOR_TEST_ANY_COLORED, 1);
				declare_mana_available(player, COLOR_COLORLESS, -1); // it seems to work fine in most cases( -1 instead of -2 (-2 causes issues ))
			}
		}
	}

	if( event == EVENT_CAN_ACTIVATE ){
		if( has_mana(player, COLOR_COLORLESS, 2) ){
			return can_produce_mana(player, card);
		}
	}

	if( event == EVENT_ACTIVATE ){
		if( charge_mana_for_activated_ability(player, card, MANACOST_X(2)) ){
			FORCE(produce_mana_all_one_color(player, COLOR_TEST_ANY_COLORED, 1));
			tapped_for_mana_color = -2;
		}
	}
	return 0;
}

int card_prison_realm(int player, int card, event_t event){
	/*
	CARD_ID_PRISON_REALM	19978
	Prison Realm	|2|W
	Enchantment
	When ~ enters the battlefield, exile target creature or planeswalker an opponent controls until ~ leaves the battlefield.
	When ~ enters the battlefield, scry 1.
	*/
	if (event == EVENT_CAN_CAST){
		return basic_spell(player, card, event);
	}

	return_from_oblivion(player, card, event);

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
		td.allowed_controller = 1-player;
		td.allow_cancel = 0;

		if( can_target(&td) && new_pick_target(&td, "TARGET_CREATURE_OR_PLANESWALKER", 0, 0) ){
			card_instance_t* instance = get_card_instance(player, card);
			obliviation(player, card, instance->targets[0].player, instance->targets[0].card);
		}
		else if (player == AI) {
			ai_modifier -= 48;
		}
		scry(player, 1);
	}

	return 0;
}

	/*
	CARD_ID_RAGING_KRONCH	19979
	Raging Kronch	|2|R
	Creature - Beast 4/3
	~ can't attack alone.
	*/

	/*
	CARD_ID_RALS_OUTBURST	19980
	Ral's Outburst	|2|U|R
	Instant
	~ deals 3 damage to any target. Look at the top two cards of your library. Put one of them into your hand and the other into your graveyard.
	*/

int count_type_in_hand(int player, type_t type){
	int i, count;
	for( i = count = 0; i < active_cards_count[player]; ++i)
		if( in_hand(player, i) && is_what(player, i, type) )
			++count;
	return count;
}
int doublecast_legacy(int player, int card, event_t event);
int card_ral_storm_conduit(int player, int card, event_t event){
	/*
	CARD_ID_RAL_STORM_CONDUIT	19981
	Ral, Storm Conduit	|2|U|R
	Legendary Planeswalker - Ral (4)
	Whenever you cast or copy an instant or sorcery spell, ~ deals 1 damage to target opponent or planeswalker.
	+2: Scry 1.
	-2: When you cast your next instant or sorcery spell this turn, copy that spell. You may choose new targets for the copy.
	*/
	check_legend_rule(player, card, event);

	magecraft_trigger(player, event, RESOLVE_TRIGGER_MANDATORY, TYPE_ANY, NULL, player, card);

	if( event == EVENT_SP_ABILITY ){ 
		target_definition_t td;
		opponent_or_pw_target_definition(player, card, &td);
		if( can_target(&td) && new_pick_target(&td, "TARGET_OPPONENT_OR_PLANESWALKER", 0, 1) )
			damage_target0(player, card, 1);
		get_card_instance(player, card)->number_of_targets = 0;
	}
	
	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	enum{
		CHOICE_SCRY = 1,
		CHOICE_COPY,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Scry 1", 								1, 		5, 												+2,
							"Copy your next spell", 	1, 		10*(count_type_in_hand(player, TYPE_SPELL)), -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_SCRY ){
			scry(player, 1);
		}

		if( choice == CHOICE_COPY ){
			create_legacy_effect(player, card, &doublecast_legacy);
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_RALLY_OF_WINGS	19982
	Rally of Wings	|1|W
	Instant
	Untap all creatures you control. Creatures you control with flying get +2/+2 until end of turn.
	*/

	/*
	CARD_ID_RAVNICA_AT_WAR	19983
	Ravnica at War	|3|W
	Sorcery
	Exile all multicolored permanents.
	*/

	/*
	CARD_ID_RELENTLESS_ADVANCE	19984
	Relentless Advance	|3|U
	Sorcery
	Amass 3. (Put three +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

	/*
	CARD_ID_RESCUER_SPHINX	19985
	Rescuer Sphinx	|2|U|U
	Creature - Sphinx 3/2
	Flying
	As ~ enters the battlefield, you may return a nonland permanent you control to its owner's hand. If you do, ~ enters the battlefield with a +1/+1 counter on it.
	*/

int card_return_to_nature(int player, int card, event_t event){
	/*
	CARD_ID_RETURN_TO_NATURE	19986
	Return to Nature	|1|G
	Instant
	Choose one -
	* Destroy target artifact.
	* Destroy target enchantment.
	* Exile target card from a graveyard.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT);

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_ENCHANTMENT);

	test_definition_t test;
	new_default_test_definition(&test, TYPE_ANY, "Select target card to exile.");

	card_instance_t *instance = get_card_instance(player, card);

	enum{
		CHOICE_ARTIFACT = 1,
		CHOICE_ENCHANTMENT,
		CHOICE_GRAVE
	};

	if( event == EVENT_CAN_CAST ){
		if( generic_spell(player, card, event, GS_CAN_TARGET, &td, NULL, 1, NULL) )
			return 1;
		if( generic_spell(player, card, event, GS_CAN_TARGET, &td2, NULL, 1, NULL) )
			return 1;
		return generic_spell(player, card, event, GS_GRAVE_RECYCLER_BOTH_GRAVES, NULL, NULL, 1, &test);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			int abils[4] = {0, can_target(&td), can_target(&td2), generic_spell(player, card, EVENT_CAN_CAST, GS_GRAVE_RECYCLER_BOTH_GRAVES, NULL, NULL, 1, &test)};
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Destroy target artifact", abils[1], 10,
								"Destroy target enchantment", abils[2], 10,
								"Exile target card from a graveyard", abils[3], 3);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
		}

		if( instance->info_slot == CHOICE_ARTIFACT ){
			return generic_spell(player, card, event, GS_CAN_TARGET, &td, "TARGET_ARTIFACT", 1, NULL);
		}
		if( instance->info_slot == CHOICE_ENCHANTMENT ){
			return generic_spell(player, card, event, GS_CAN_TARGET, &td2, "TARGET_ENCHANTMENT", 1, NULL);
		}
		if( instance->info_slot == CHOICE_GRAVE ){
			return generic_spell(player, card, event, GS_GRAVE_RECYCLER_BOTH_GRAVES, NULL, NULL, 1, &test);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( (instance->info_slot == CHOICE_ARTIFACT && valid_target(&td)) || (instance->info_slot == CHOICE_ENCHANTMENT && valid_target(&td2)) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
		if( instance->info_slot == CHOICE_GRAVE ){
			int selected = validate_target_from_grave_source(player, card, instance->targets[0].player, 1);
			if( selected != -1 ){
				rfg_card_from_grave(instance->targets[0].player, selected);
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

	/*
	CARD_ID_RISING_POPULACE	19987
	Rising Populace	|2|W
	Creature - Human 2/2
	Whenever another creature or planeswalker you control dies, put a +1/+1 counter on ~.
	*/

int card_roalesk_apex_hybrid(int player, int card, event_t event){
	/*
	CARD_ID_ROALESK_APEX_HYBRID	19988
	Roalesk, Apex Hybrid	|2|G|G|U
	Legendary Creature - Human Mutant 4/5
	Flying, trample
	When ~ enters the battlefield, put two +1/+1 counters on another target creature you control.
	When ~ dies, proliferate, then proliferate again. (Choose any number of permanents and/or players, then give each another counter of each kind already there. Then do it again.)
	*/
	check_legend_rule(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		target_definition_t td;
		default_target_definition(player, card, &td, TYPE_CREATURE);
		td.allow_cancel = 0;
		td.allowed_controller = td.preferred_controller = player;
		td.special = TARGET_SPECIAL_NOT_ME;

		card_instance_t *instance = get_card_instance(player, card);

		if( can_target(&td) && pick_target(&td, "TARGET_CREATURE") ){
			add_1_1_counters(player, card, instance->targets[0].player, instance->targets[0].card, 2);
		}
		instance->number_of_targets = 0;
	}

	if( this_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		proliferate(player, card);
		proliferate(player, card);
	}

	return 0;
}

	/*
	CARD_ID_ROLE_REVERSAL	19989	-> fate_reforged.c -> Shifting Loyalties
	Role Reversal	|U|U|R
	Sorcery
	Exchange control of two target permanents that share a permanent type.
	*/

	/*
	CARD_ID_RUBBLEBELT_RIOTERS	19990
	Rubblebelt Rioters	|1|R|G
	Creature - Human Berserker 0/4
	Haste
	Whenever ~ attacks, it gets +X/+0 until end of turn, where X is the greatest power among creatures you control.
	*/

	/*
	CARD_ID_SAHEELIS_SILVERWING	19991
	Saheeli's Silverwing	|4
	Artifact Creature - Drake 2/3
	Flying
	When ~ enters the battlefield, look at the top card of target opponent's library.
	*/

int card_saheeli_sublime_artificer(int player, int card, event_t event){
	/*
	CARD_ID_SAHEELI_SUBLIME_ARTIFICER	19992
	Saheeli, Sublime Artificer	|1|UR|UR
	Legendary Planeswalker - Saheeli (5)
	Whenever you cast a noncreature spell, create a 1/1 colorless Servo artifact creature token.
	-2: Target artifact you control becomes a copy of another target artifact or creature you control until end of turn, except it's an artifact in addition to its other types.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	prowess_mode(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_SP_ABILITY )
		generate_token_by_id(player, card, CARD_ID_SERVO);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT );
	td.allowed_controller = player;
	td.allow_cancel = 1;

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_ARTIFACT | TYPE_CREATURE );
	td2.allowed_controller = player;
	td2.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) || !can_target(&td2) || count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Copy artifact or creature", can_target(&td) && can_target(&td2), 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			if( new_pick_target(&td, "TARGET_ARTIFACT", 0, 1) )
				new_pick_target(&td2, "PUTREFY", 1, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		shapeshift_target(player, card, instance->targets[0].player, instance->targets[0].card, instance->targets[1].player, instance->targets[1].card, SHAPESHIFT_UNTIL_EOT | SHAPESHIFT_ADD_ARTIFACT);
	}

	return planeswalker(player, card, event, 5);
}

	/*
	CARD_ID_SAMUTS_SPRINT	19993
	Samut's Sprint	|R
	Instant
	Target creature gets +2/+1 and gains haste until end of turn. Scry 1.
	*/

int card_samut_tyrant_smasher(int player, int card, event_t event){
	/*
	CARD_ID_SAMUT_TYRANT_SMASHER	19994
	Samut, Tyrant Smasher	|2|RG|RG
	Legendary Planeswalker - Samut (5)
	Creatures you control have haste.
	-1: Target creature gets +2/+1 and gains haste until end of turn. Scry 1.
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	boost_subtype(player, card, event, -1, 0,0, 0, SP_KEYWORD_HASTE, BCT_CONTROLLER_ONLY | BCT_INCLUDE_SELF);

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	card_instance_t* instance = get_card_instance(player, card);

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.preferred_controller = player;
	td.allow_cancel = 1;

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Boost a creature", can_target(&td), 5, -1);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "TARGET_CREATURE", 0, 1);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, 2, 1, 0, SP_KEYWORD_HASTE);
		scry(player, 1);
	}

	return planeswalker(player, card, event, 5);
}

int card_sarkhan_the_masterless(int player, int card, event_t event){
	/*
	CARD_ID_SARKHAN_THE_MASTERLESS	19995
	Sarkhan the Masterless	|3|R|R
	Legendary Planeswalker - Sarkhan (5)
	Whenever a creature attacks you or a planeswalker you control, each Dragon you control deals 1 damage to that creature.
	+1: Until end of turn, each planeswalker you control becomes a 4/4 |Sred Dragon creature and gains flying.
	-3: Create a 4/4 |Sred Dragon creature token with flying.
	*/
	check_legend_rule(player, card, event);

	if( event == EVENT_CHECK_PUMP && current_turn == 1-player && current_phase <= PHASE_DECLARE_ATTACKERS ){
		pumpable_toughness[current_turn] -= count_subtype(player, TYPE_CREATURE, SUBTYPE_DRAGON);
	}

	store_attackers(player, card, event, DAT_TRACK, 1-player, -1, NULL);
	dat_ability(player, card, event, DAT_TRACK | RESOLVE_TRIGGER_MANDATORY, 1);
	if ( event == EVENT_DAT_ABILITY )
	{
		card_instance_t* instance = get_card_instance(player, card);
		unsigned char* attackers = (unsigned char*)(&instance->targets[2].player);
		int amt = instance->info_slot;
		for (--amt; amt >= 0; --amt)
			if (in_play(current_turn, attackers[amt])){
				int c;
				for(c=active_cards_count[player]-1; c>-1; c--){
					if( in_play(player, c) && is_what(player, c, TYPE_CREATURE) &&
						( has_subtype(player, c, SUBTYPE_DRAGON) ) )
					{
						damage_creature(current_turn, attackers[amt], 1, player, c);
					}
				}
			}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	enum{
		CHOICE_MUTATE = 1,
		CHOICE_TOKEN,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"PWs become dragons", 		1, 	5, 	+1,
							"Create a dragon token", 	1, 	5, 	-3);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_MUTATE ){
			int c;
			for(c=0;c<active_cards_count[player];c++){
				if( in_play(player, c) && is_what(player, c, TARGET_TYPE_PLANESWALKER) ){
					int legacy = animate_other(player, card, player, c, 4, 4, KEYWORD_FLYING, 0, COLOR_TEST_RED, 0);
					get_card_instance(player, legacy)->targets[9].card = SUBTYPE_DRAGON;
				}
			}
		}

		if( choice == CHOICE_TOKEN){
			token_generation_t token;
			default_token_definition(player, card, CARD_ID_DRAGON, &token);
			token.pow = token.tou = 4;
			generate_token(&token);
		}
	}

	return planeswalker(player, card, event, 5);
}

	/*
	CARD_ID_SARKHANS_CATHARSIS	19996 => 0x200be93 card_lava_axe
	Sarkhan's Catharsis	|4|R
	Instant
	~ deals 5 damage to target player or planeswalker.
	*/

	/*
	CARD_ID_SHRIEKDIVER	19997 => 0x200fc8c card_blighted_bat
	Shriekdiver	|2|B
	Creature - Zombie Bird Warrior 2/1
	Flying
	|1: ~ gains haste until end of turn.
	*/

	/*
	CARD_ID_SILENT_SUBMERSIBLE	19998
	Silent Submersible	|U|U
	Artifact - Vehicle 2/3
	Whenever ~ deals combat damage to a player or planeswalker, draw a card.
	Crew 2 (Tap any number of creatures you control with total power 2 or more: This Vehicle becomes an artifact creature until end of turn.)
	*/

int card_single_combat(int player, int card, event_t event){
	/*
	CARD_ID_SINGLE_COMBAT	19999
	Single Combat	|3|W|W
	Sorcery
	Each player chooses a creature or planeswalker they control, then sacrifices the rest. Players can't cast creature or planeswalker spells until the end of your next turn.
	*/
	if(!IS_GS_EVENT(player, card, event))
		return 0;
	if( event == EVENT_RESOLVE_SPELL ){
		card_instance_t *instance = get_card_instance(player, card);
		APNAP(p, {
					if( can_sacrifice(player, p, 1, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER, 0) ){
						target_definition_t td;
						default_target_definition(player, card, &td, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
						td.allowed_controller = p;
						td.who_chooses = p;
						td.illegal_abilities = 0;

						if( can_target(&td) && new_pick_target(&td, "Select a creature or planeswalker to keep.", p, GS_LITERAL_PROMPT) ){
							state_untargettable(instance->targets[p].player, instance->targets[p].card, 1);
						}
					}

					int legacy = target_player_cant_cast_type(player, card, p, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
					get_card_instance(player, legacy)->targets[2].player = current_turn == player ? 2 : 1;
		};);

		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
		new_manipulate_all(player, card, 2, &this_test, ACT_KILL_SACRIFICE);

		int i;
		for (i = 0; i <= 1; i++){
			if( instance->targets[i].player != -1 && instance->targets[i].card != -1)
				state_untargettable(instance->targets[i].player, instance->targets[i].card, 0);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_SKY_THEATER_STRIX	20000
	Sky Theater Strix	|1|U
	Creature - Bird 1/2
	Flying
	Whenever you cast a noncreature spell, ~ gets +1/+0 until end of turn.
	*/

	/*
	CARD_ID_SNARESPINNER	20001 => 0x200caf0 card_netcaster_spider
	Snarespinner	|1|G
	Creature - Spider 1/3
	Reach
	Whenever ~ blocks a creature with flying, ~ gets +2/+0 until end of turn.
	*/

	/*
	CARD_ID_SOLAR_BLAZE	20002 => 0x2005197 card_wave_of_reckoning
	Solar Blaze	|2|R|W
	Sorcery
	Each creature deals damage to itself equal to its power.
	*/

int card_sorin_vengeful_bloodlord(int player, int card, event_t event){
	/*
	CARD_ID_SORIN_VENGEFUL_BLOODLORD	20003
	Sorin, Vengeful Bloodlord	|2|W|B
	Legendary Planeswalker - Sorin (4)
	As long as it's your turn, creatures and planeswalkers you control have lifelink.
	+2: ~ deals 1 damage to target player or planeswalker.
	-X: Return target creature card with converted mana cost X from your graveyard to the battlefield. That creature is a Vampire in addition to its other types.
	*/
	check_legend_rule(player, card, event);
	lifelink(player, card, event);

	if( event == EVENT_ABILITIES && current_turn == player && in_play(player, card) && affected_card_controller == player && in_play(affected_card_controller, affected_card) && (is_what(affected_card_controller, affected_card, TYPE_CREATURE) || is_planeswalker(affected_card_controller, affected_card)) && !(is_humiliated(player, card, AL_STATIC)) && !(is_humiliated(affected_card_controller, affected_card, AL_KEY)) ){
		card_instance_t* aff = get_card_instance(affected_card_controller, affected_card);
		aff->ext->sp_keywords |= SP_KEYWORD_LIFELINK;
		//lifelink(affected_card_controller, affected_card, event);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	enum{
		CHOICE_DAMAGE = 1,
		CHOICE_VAMPIRE,
	};

	target_definition_t td;
	default_target_definition(player, card, &td, TARGET_TYPE_PLANESWALKER);
	td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;

	test_definition_t test_resurrect;
	default_test_definition(&test_resurrect, TYPE_CREATURE);
	test_resurrect.cmc = count_counters(player, card, COUNTER_LOYALTY) + 1;
	test_resurrect.cmc_flag = F5_CMC_LESSER_THAN_VALUE;

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int ab2 = new_special_count_grave(player, &test_resurrect) > 0 && !graveyard_has_shroud(player);

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Deal 1 damage", 	1, 		5, 		+2,
							"Reanimate", 		ab2, 	10, 	0);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_DAMAGE )
			pick_target(&td, "TARGET_PLAYER_OR_PLANESWALKER");

		if( choice == CHOICE_VAMPIRE ){
			int loyalty_to_remove = 0;
			if( player == AI ){
				int ai_value = 0;
				int i;
				for(i=0; i<=count_counters(player, card, COUNTER_LOYALTY); i++){
					test_resurrect.cmc = i;
					int actual_value = 	new_special_count_grave(player, &test_resurrect);
					if( actual_value > ai_value ){
						ai_value = actual_value;
						loyalty_to_remove = i;
					}
				}
			}
			if( player == HUMAN ){
				loyalty_to_remove = choose_a_number(player, "Remove how much Loyalty?", count_counters(player, card, COUNTER_LOYALTY));
			}
			if( loyalty_to_remove > -1 && loyalty_to_remove <= count_counters(player, card, COUNTER_LOYALTY) ){
				remove_counters(player, card, player, card, COUNTER_LOYALTY, loyalty_to_remove);
				instance->targets[1].player = loyalty_to_remove;
			}
			else{
				spell_fizzled = 1;
			}
			test_resurrect.cmc = loyalty_to_remove + 1;
			select_target_from_grave_source(player, card, player, 0, AI_MAX_VALUE, &test_resurrect, 0);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_DAMAGE ){
			if( valid_target(&td) ){
				damage_target0(player, card, 1);
			}
		}

		if( choice == CHOICE_VAMPIRE){
			int selected = validate_target_from_grave_source(player, card, player, 0);
			if( selected > -1 ){
				int card_added = reanimate_permanent(player, card, player, selected, REANIMATE_DEFAULT);
				add_a_subtype_permanently(player, card, player, card_added, SUBTYPE_VAMPIRE);
			}
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_SOUL_DIVINER	20004
	Soul Diviner	|U|B
	Creature - Zombie Wizard 2/3
	|T, Remove a counter from an artifact, creature, land, or planeswalker you control: Draw a card.
	*/

int card_spark_double(int player, int card, event_t event){
	/*
	CARD_ID_SPARK_DOUBLE	20005
	Spark Double	|3|U
	Creature - Illusion 0/0
	You may have ~ enter the battlefield as a copy of a creature or planeswalker you control, except it enters with an additional +1/+1 counter on it if it's a creature, it enters with an additional loyalty counter on it if it's a planeswalker, and it isn't legendary if that permanent is legendary.
	*/

	target_definition_t td;
	base_target_definition(player, card, &td, TYPE_CREATURE | TARGET_TYPE_PLANESWALKER);
	enters_the_battlefield_as_copy_of_any(player, card, event, &td, "TARGET_CREATURE_OR_PLANESWALKER");
	 if (event == EVENT_RESOLVE_SPELL){
		int p = get_card_instance(player, card)->targets[0].player;
		int c = get_card_instance(player, card)->targets[0].card;
		if( p != -1 && c != -1 ){
			++hack_silent_counters;
			add_counter(player, card, player, card, is_what(p, c, TYPE_CREATURE) ? COUNTER_P1_P1 : (is_what(p, c, TARGET_TYPE_PLANESWALKER) ? COUNTER_LOYALTY : COUNTER_invalid));
			--hack_silent_counters;
		}
	}

	return 0;
}

	/*
	CARD_ID_SPARK_HARVEST	20006
	Spark Harvest	|B
	Sorcery
	As an additional cost to cast this spell, sacrifice a creature or pay |3|B.
	Destroy target creature or planeswalker.
	*/

	/*
	CARD_ID_SPARK_REAPER	20007
	Spark Reaper	|2|B
	Creature - Zombie 2/3
	|3, Sacrifice a creature or planeswalker: You gain 1 life and draw a card.
	*/

	/*
	CARD_ID_SPELLGORGER_WEIRD	20008 => 0x2010579 card_deeproot_champion
	Spellgorger Weird	|2|R
	Creature - Weird 2/2
	Whenever you cast a noncreature spell, put a +1/+1 counter on ~.
	*/

	/*
	CARD_ID_SPELLKEEPER_WEIRD	20009
	Spellkeeper Weird	|2|U
	Creature - Weird 1/4
	|2, |T, Sacrifice ~: Return target instant or sorcery card from your graveyard to your hand.
	*/

	/*
	CARD_ID_STEADY_AIM	20010
	Steady Aim	|1|G
	Instant
	Untap target creature. It gets +1/+4 and gains reach until end of turn.
	*/

	/*
	CARD_ID_STEALTH_MISSION	20011
	Stealth Mission	|2|U
	Sorcery
	Put two +1/+1 counters on target creature you control. That creature can't be blocked this turn.
	*/

	/*
	CARD_ID_STORM_THE_CITADEL	20012
	Storm the Citadel	|4|G
	Sorcery
	Until end of turn, creatures you control get +2/+2 and gain "Whenever this creature deals combat damage to a player or planeswalker, destroy target artifact or enchantment defending player controls."
	*/

	/*
	CARD_ID_STORREV_DEVKARIN_LICH	20013
	Storrev, Devkarin Lich	|1|B|B|G
	Legendary Creature - Zombie Elf Wizard 5/4
	Trample
	Whenever ~ deals combat damage to a player or planeswalker, return to your hand target creature or planeswalker card in your graveyard that wasn't put there this combat.
	*/

	/*
	CARD_ID_SUNBLADE_ANGEL	20014 => 0x200aa75 card_dawnstrike_paladin
	Sunblade Angel	|5|W
	Creature - Angel 3/3
	Flying, first strike, vigilance, lifelink
	*/

	/*
	CARD_ID_TAMIYOS_EPIPHANY	20015 => 0x200219a card_foresee
	Tamiyo's Epiphany	|3|U
	Sorcery
	Scry 4, then draw two cards.
	*/

int card_tamiyo_collector_of_tales(int player, int card, event_t event){
	/*
	CARD_ID_TAMIYO_COLLECTOR_OF_TALES	20016
	Tamiyo, Collector of Tales	|2|G|U
	Legendary Planeswalker - Tamiyo (5)
	Spells and abilities your opponents control can't cause you to discard cards or sacrifice permanents.
	+1: Choose a nonland card name, then reveal the top four cards of your library. Put all cards with the chosen name from among them into your hand and the rest into your graveyard.
	-3: Return target card from your graveyard to your hand.
	*/
	check_legend_rule(player, card, event);
	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	test_definition_t test;
	default_test_definition(&test, TYPE_ANY);
	test.ai_selection_mode = AI_MAX_VALUE;

	enum{
		CHOICE_DIG = 1,
		CHOICE_REGROWTH,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Reveal top 4", 									1, 								5, 		+1,
							"Return a card from your graveyard to your hand", 	get_grave(player)[0] != -1, 	10, 	-3);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_REGROWTH )
			generic_activated_ability_with_target_in_grave(player, card, EVENT_ACTIVATE, 0, MANACOST0, 0, NULL, NULL, 0, &test, GS_GRAVE_RECYCLER);
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_DIG ){
			// From Petra Sphinx
			int chosen, on_top = deck_ptr[player][0];
			if (!IS_AI(player)){
				test_definition_t test2;
				new_default_test_definition(&test2, TYPE_LAND, "");
				test2.type_flag = DOESNT_MATCH;
				int csvid = choose_a_card_test_ct("Choose a nonland card name.", &test, -1, ~TYPE_LAND);
				chosen = get_internal_card_id_from_csv_id(csvid);
			}else{
				chosen = get_internal_card_id_from_csv_id(CARD_ID_LABORATORY_MANIAC);	// as good a default as any
				if (on_top != -1){
					// This has to be deterministic.  Same algorithm as petra_sphinx_helper() at 0x414d30; no doubt it could be improved.
					target_t counts[501];
					memset(counts, -1, sizeof(counts));

					int i, j, highest_count = 1;
					for (i = 0; deck_ptr[player][i] != -1; ++i)
						if (!is_what(-1, deck_ptr[player][i], TYPE_LAND)){
							for (j = 0; ; ++j)
								if (counts[j].card == deck_ptr[player][i]){
									++counts[j].player;
									highest_count = MAX(highest_count, counts[j].player);
									break;
								}
								else if (counts[j].card == -1){
									counts[j].card = deck_ptr[player][i];
									counts[j].player = 1;
									break;
								}
						}

					// Now pick the topmost card in the deck whose count is at least tied for the highest
					for (i = 0; i < 501; ++i)
						if (counts[i].player == highest_count){
							chosen = counts[i].card;
							break;
						}
				}
			}
			if (player == AI || PERSON_IN_SEAT_1)
				look_at_iid(player, card, chosen, "chooses:");

			int qty = MIN(4, count_deck(player));
			if( qty ){
				APNAP(p, {show_deck(p, deck_ptr[player], qty, "Cards revealed by Tamiyo, Teller of Tales", 0, str_Done );};);
				int i;
				int remaining = qty;
				for(i=0; i<qty; i++){
					if( deck_ptr[player][i] == chosen ){
						add_card_to_hand(player, deck_ptr[player][i]);
						remove_card_from_deck(player, i);
						remaining--;
					}
				}
				if( remaining )
					mill(player, remaining);
			}
		}

		if( choice == CHOICE_REGROWTH){
			int selected = validate_target_from_grave_source(player, card, player, 0);
			if( selected != -1 ){
				from_grave_to_hand(player, selected, TUTOR_HAND);
			}
		}
	}

	return planeswalker(player, card, event, 5);
}

	/*
	CARD_ID_TEFERIS_TIME_TWIST	20017
	Teferi's Time Twist	|1|U
	Instant
	Exile target permanent you control. Return that card to the battlefield under its owner's control at the beginning of the next end step. If it enters the battlefield as a creature, it enters with an additional +1/+1 counter on it.
	*/

static int teferi_flash_effect(int player, int card, event_t event){

	if (event == EVENT_CAN_SKIP_TURN){
		if( get_card_instance(player, card)->targets[9].card > 0 )
			get_card_instance(player, card)->targets[9].card--;
		else
			kill_card(player, card, KILL_EXILE);
	}

	if (!IS_ACTIVATING(event))
		return 0;

	target_definition_t td;
	base_target_definition(player, card, &td, TYPE_SORCERY);
	td.allowed_controller = td.preferred_controller = player;
	td.zone = TARGET_ZONE_HAND;

	return can_play_cards_as_though_they_had_flash(player, card, event, &td, "Select a sorcery card", 1);
}
int card_teferi_time_raveler(int player, int card, event_t event){
	/*
	CARD_ID_TEFERI_TIME_RAVELER	20018
	Teferi, Time Raveler	|1|W|U
	Legendary Planeswalker - Teferi (4)
	Each opponent can cast spells only any time they could cast a sorcery.
	+1: Until your next turn, you may cast sorcery spells as though they had flash.
	-3: Return up to one target artifact, creature, or enchantment to its owner's hand. Draw a card.
	*/
	check_legend_rule(player, card, event);

	if( event == EVENT_MODIFY_COST_GLOBAL && affected_card_controller != player && ! is_humiliated(player, card, AL_STATIC) ){
		if( ! can_sorcery_be_played(affected_card_controller, event) ){
			infinite_casting_cost();
		}
	}
	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ARTIFACT | TYPE_CREATURE | TYPE_ENCHANTMENT);
	td.allow_cancel = 1;

	enum{
		CHOICE_FLASH = 1,
		CHOICE_BOUNCE,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Cast sorceries with flash", 	1, 	5, 							+1,
							"Bounce and draw", 				1, 	can_target(&td) ? 10 : 3, 	-3);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_BOUNCE ){
			if( can_target(&td) )
				new_pick_target(&td, "Select target artifact, creature or enchantment.", 0, 0| GS_LITERAL_PROMPT);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_FLASH ){
			get_card_instance(player, create_legacy_activate(player, card, &teferi_flash_effect))->targets[9].card = current_turn == player ? 1 : 0;
		}

		if( choice == CHOICE_BOUNCE){
			if( valid_target(&td) )
				bounce_permanent(instance->targets[0].player, instance->targets[0].card);
			draw_a_card(player);
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_TENTH_DISTRICT_LEGIONNAIRE	20019
	Tenth District Legionnaire	|R|W
	Creature - Human Soldier 2/2
	Haste
	Whenever you cast a spell that targets ~, put a +1/+1 counter on ~, then scry 1.
	*/

	/*
	CARD_ID_TEYOS_LIGHTSHIELD	20020 => 0x200f37c card_kujar_seedsculptor
	Teyo's Lightshield	|2|W
	Creature - Illusion 0/3
	When ~ enters the battlefield, put a +1/+1 counter on target creature you control.
	*/

int card_teyo_the_shieldmage(int player, int card, event_t event){
	/*
	CARD_ID_TEYO_THE_SHIELDMAGE	20021
	Teyo, the Shieldmage	|2|W
	Legendary Planeswalker - Teyo (5)
	You have hexproof. (You can't be the target of spells or abilities your opponents control.)
	-2: Create a 0/3 |Swhite Wall creature token with defender.
	*/
	check_legend_rule(player, card, event);

	if( in_play(player, card) && !is_humiliated(player, card, AL_STATIC) ){
		give_hexproof_to_player(player, card, event);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Create a wall", 1, 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_WALL, &token);
		token.pow = 0;
		token.tou = 3;
		token.color_forced = COLOR_TEST_WHITE;
		token.key_plus = KEYWORD_DEFENDER;
		generate_token(&token);
	}

	return planeswalker(player, card, event, 5);
}

int card_tezzeret_master_of_the_bridge(int player, int card, event_t event){
	/*
	CARD_ID_TEZZERET_MASTER_OF_THE_BRIDGE	20022
	Tezzeret, Master of the Bridge	|4|U|B
	Legendary Planeswalker - Tezzeret (5)
	Creature and planeswalker spells you cast have affinity for artifacts. (They cost |1 less to cast for each artifact you control.)
	+2: ~ deals X damage to each opponent, where X is the number of artifacts you control. You gain X life.
	-3: Return target artifact card from your graveyard to your hand.
	-8: Exile the top ten cards of your library. Put all artifact cards from among them onto the battlefield.
	*/
	check_legend_rule(player, card, event);

	if( event == EVENT_MODIFY_COST_GLOBAL ){
		if( affected_card_controller == player && (is_what(affected_card_controller,  affected_card, TYPE_CREATURE) ||
			is_what(affected_card_controller,  affected_card, TARGET_TYPE_PLANESWALKER)) && !is_humiliated(player, card, AL_STATIC)
		  ){
			COST_COLORLESS-=count_subtype(player, TYPE_ARTIFACT, -1);
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	enum{
		CHOICE_DAMAGE_LIFE = 1,
		CHOICE_ARCHAEOLOGY,
		CHOICE_DIG,
	};

	test_definition_t test;
	default_test_definition(&test, TYPE_ARTIFACT);

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int ab2 = new_special_count_grave(player, &test) > 0 && !graveyard_has_shroud(player);

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Damage opponent & gain life", 					1, 		10, 	+2,
							"Recur an artifact from your graveyard", 		ab2, 	10, 	-3,
							"Put into play artifacts from your library", 	1, 		20, 	-8);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

		if( choice == CHOICE_ARCHAEOLOGY ){
			if (select_target_from_grave_source(player, card, player, 0, AI_MAX_VALUE, &test, 0) == -1){
				cancel = 1;
				return 0;
			}
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_DAMAGE_LIFE ){
			int amount = count_permanents_by_type(player, TYPE_ARTIFACT);
			damage_player(1-player, amount, player, card);
			gain_life(player, amount);
		}

		if( choice == CHOICE_ARCHAEOLOGY ){
			int selected = validate_target_from_grave_source(player, card, player, 0);
			if (selected != -1)
				from_grave_to_hand(player, selected, TUTOR_HAND);
		}

		if( choice == CHOICE_DIG ){
			int qty = MIN(10, count_deck(player));
			if( qty ){
				APNAP(p, {show_deck(p, deck_ptr[player], qty, "Cards revealed by Tezzeret, Master of the Bridge", 0, str_Done );};);
				int i, iids[10], ic = 0;
				memset(iids, -1, sizeof(iids));
				for(i=0; i<qty; i++){
					if( is_what(-1, deck_ptr[player][i], TYPE_ARTIFACT) ){
						iids[ic] = deck_ptr[player][i];
						ic++;
					}
				}
				rfg_top_n_cards_of_deck(player, qty);
				for(i=0;i<ic;i++){
					int count;
					if( (count = find_iid_in_rfg(player, iids[i])) >= 0 ){
						int card_added = add_card_to_hand(player, iids[i]);
						remove_card_from_rfg_by_position(player, count);
						put_into_play(player, card_added);
					}
				}
			}
		}
	}

	return planeswalker(player, card, event, 5);
}

int card_the_elderspell(int player, int card, event_t event){
	/*
	CARD_ID_THE_ELDERSPELL	20023
	The Elderspell	|B|B
	Sorcery
	Destroy any number of target planeswalkers. Choose a planeswalker you control. Put two loyalty counters on it for each planeswalker destroyed this way.
	*/

  if (event == EVENT_RESOLVE_GENERAL_EFFECT)
	{
	  card_instance_t* inst = get_card_instance(player, card);

	  int num = 2*(LOWORD(inst->targets[10].player) + HIWORD(inst->targets[10].player));

	  target_definition_t td;
	  default_target_definition(player, card, &td, TARGET_TYPE_PLANESWALKER);
	  td.allowed_controller = player;
	  td.allow_cancel = 0;

	  if ( num && can_target(&td) && new_pick_target(&td, "TARGET_PLANESWALKER", 0, 0)){
		  add_counters(player, card, inst->targets[0].player, inst->targets[0].card, COUNTER_LOYALTY, num);
		}
	  return 0;
	}

  if (!IS_GS_EVENT(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TARGET_TYPE_PLANESWALKER);
  td.preferred_controller = ANYBODY;
  td.allow_cancel = 3;

  if (event == EVENT_RESOLVE_SPELL)
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  card_instance_t* leg = NULL;
	  int i;
	  for (i = 0; i < inst->number_of_targets; ++i)
		if (validate_target(player, card, &td, i))
		  {
			leg = legacy_permanents_destroyed_this_way_accumulate(player, card, leg, inst->targets[i].player, inst->targets[i].card);
			kill_card(inst->targets[i].player, inst->targets[i].card, KILL_DESTROY);
		  }

	  kill_card(player, card, KILL_DESTROY);
	}

  return generic_spell(player, card, event, GS_OPTIONAL_TARGET, &td, "TARGET_PLANESWALKER", 11, NULL);
}

int card_the_wanderer(int player, int card, event_t event){
	/*
	CARD_ID_THE_WANDERER	20024
	The Wanderer	|3|W
	Legendary Planeswalker (5)
	Prevent all noncombat damage that would be dealt to you and other permanents you control.
	-2: Exile target creature with power 4 or greater.
	*/
	check_legend_rule(player, card, event);

	card_instance_t* damage = noncombat_damage_being_prevented(event);
	if (damage && damage->damage_target_player == player ){
		int amount = damage->info_slot;
		prevent_damage(affected_card_controller, affected_card, amount);
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.power_requirement = 4 | TARGET_PT_GREATER_OR_EQUAL;
	td.allow_cancel = 1;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( !can_target(&td) || count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Exile target creature with power 4 or greater.", can_target(&td), 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		else{
			new_pick_target(&td, "Select target creature with power 4 or greater.", 0, 1 | GS_LITERAL_PROMPT);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		if( valid_target(&td) ){
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_EXILE);
		}
	}

	return planeswalker(player, card, event, 5);
}

	/*
	CARD_ID_THUNDER_DRAKE	20025 (== Monk of the Open Hand from Adventures in the Forgotten Realms, but that's not in)
	Thunder Drake	|3|U
	Creature - Elemental Drake 2/3
	Flying
	Whenever you cast your second spell each turn, put a +1/+1 counter on ~.
	*/

	/*
	CARD_ID_THUNDERING_CERATOK	20026
	Thundering Ceratok	|4|G
	Creature - Rhino 4/5
	Trample
	When ~ enters the battlefield, other creatures you control gain trample until end of turn.
	*/

	/*
	CARD_ID_TIBALTS_RAGER	20027
	Tibalt's Rager	|1|R
	Creature - Devil 1/2
	When ~ dies, it deals 1 damage to any target.
	|1|R: ~ gets +2/+0 until end of turn.
	*/

int card_tibalt_rakish_instigator(int player, int card, event_t event){
	/*
	CARD_ID_TIBALT_RAKISH_INSTIGATOR	20028
	Tibalt, Rakish Instigator	|2|R
	Legendary Planeswalker - Tibalt (5)
	Your opponents can't gain life.
	-2: Create a 1/1 |Sred Devil creature token with "When this creature dies, it deals 1 damage to any target."
	*/
	check_legend_rule(player, card, event);

	if( event == EVENT_STATIC_EFFECTS )
		player_bits[1-player] |= PB_CANT_GAIN_LIFE;

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE )
		if( count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Create a Devil", 1, 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}

	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_DEVIL, &token);
		token.special_infos = 66;
		generate_token(&token);
	}

	return planeswalker(player, card, event, 5);
}

int card_time_wipe(int player, int card, event_t event){
	/*
	CARD_ID_TIME_WIPE	20029
	Time Wipe	|2|W|W|U
	Sorcery
	Return a creature you control to its owner's hand, then destroy all creatures.
	*/
	if( !IS_GS_EVENT(player, card, event))
		return 0;

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = player;
	td.preferred_controller = player;
	td.illegal_abilities = 0;
	td.allow_cancel = 0;

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( can_target(&td) )
			pick_target(&td, "SELECT_A_CREATURE_YOU_CONTROL");
		return basic_spell(player, card, event);
	}

	if( event == EVENT_RESOLVE_SPELL ){

		if( valid_target(&td) )
			action_on_target(player, card, 0, ACT_BOUNCE);

		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		new_manipulate_all(player, card, ANYBODY, &this_test, ACT_KILL_DESTROY);

		kill_card(player, card, KILL_DESTROY);
	}

	return basic_spell(player, card, event);
}

	/*
	CARD_ID_TITHEBEARER_GIANT	20030 => 0x2002b77 card_phyrexian_rager
	Tithebearer Giant	|5|B
	Creature - Giant Warrior 4/5
	When ~ enters the battlefield, you draw a card and you lose 1 life.
	*/

	/*
	CARD_ID_TOLL_OF_THE_INVASION	20031
	Toll of the Invasion	|2|B
	Sorcery
	Target opponent reveals their hand. You choose a nonland card from it. That player discards that card.
	Amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/

int card_tolsimir_friend_to_wolves(int player, int card, event_t event){
	/*
	CARD_ID_TOLSIMIR_FRIEND_TO_WOLVES	20032
	Tolsimir, Friend to Wolves	|2|G|G|W
	Legendary Creature - Elf Scout 3/3
	When ~ enters the battlefield, create Voja, Friend to Elves, a legendary 3/3 |Sgreen and |Swhite Wolf creature token.
	Whenever a Wolf enters the battlefield under your control, you gain 3 life and that creature fights up to one target creature you don't control.
	*/
	check_legend_rule(player, card, event);
	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY && trigger_cause_controller == player && trigger_cause == card )
		generate_token_by_id(player, card, CARD_ID_VOJA_FRIEND_TO_ELVES);

	if( ! is_humiliated(player, card, AL_TRIG) && trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) ){
		test_definition_t test;
		default_test_definition(&test, TYPE_CREATURE);
		test.subtype = SUBTYPE_WOLF;
		etb_ability_global(player, event, RESOLVE_TRIGGER_MANDATORY, 0, &test, player, card);
	}

	if( event == EVENT_ETB_ABILITY && trigger_cause != card ){
		gain_life(player, 3);
		target_definition_t td2;
		default_target_definition(trigger_cause_controller, trigger_cause, &td2, TYPE_CREATURE);
		td2.preferred_controller = 1-player;
		td2.allowed_controller = 1-player;
		td2.allow_cancel = 1;
		td2.who_chooses = player;

		if( can_target(&td2) && new_pick_target(&td2, "TARGET_CREATURE", 0, 0) ){
			card_instance_t *inst = get_card_instance(trigger_cause_controller, trigger_cause);
			fight(trigger_cause_controller, trigger_cause, inst->targets[0].player, inst->targets[0].card);
			inst->number_of_targets = 0;
		}
	}
	return 0;
}

	/*
	CARD_ID_TOMIK_DISTINGUISHED_ADVOKIST	20033
	Tomik, Distinguished Advokist	|W|W
	Legendary Creature - Human Advisor 2/3
	Flying
	Lands on the battlefield and land cards in graveyards can't be the targets of spells or abilities your opponents control.
	Your opponents can't play land cards from graveyards.
	*/

	/*
	CARD_ID_TOPPLE_THE_STATUE	20034
	Topple the Statue	|2|W
	Instant
	Tap target permanent. If it's an artifact, destroy it.
	Draw a card.
	*/

	/*
	CARD_ID_TRUSTED_PEGASUS	20035
	Trusted Pegasus	|2|W
	Creature - Pegasus 2/2
	Flying (This creature can't be blocked except by creatures with flying or reach.)
	Whenever ~ attacks, target attacking creature without flying gains flying until end of turn.
	*/

	/*
	CARD_ID_TURRET_OGRE	20036
	Turret Ogre	|3|R
	Creature - Ogre Warrior 4/3
	Reach
	When ~ enters the battlefield, if you control another creature with power 4 or greater, ~ deals 2 damage to each opponent.
	*/

int card_tyrants_scorn(int player, int card, event_t event){
	/*
	CARD_ID_TYRANTS_SCORN	20037
	Tyrant's Scorn	|U|B
	Instant
	Choose one -
	* Destroy target creature with converted mana cost 3 or less.
	* Return target creature to its owner's hand.
	*/
	if( ! IS_GS_EVENT(player, card, event) ){
		return 0;
	}

	enum{
		CHOICE_KILL = 1,
		CHOICE_BOUNCE,
	};

	target_definition_t td1;
	default_target_definition(player, card, &td1, TYPE_CREATURE);
	td1.special = TARGET_SPECIAL_CMC_LESSER_OR_EQUAL;
	td1.extra = 3;

	target_definition_t td2;
	default_target_definition(player, card, &td2, TYPE_CREATURE);

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_CAN_CAST ){
		if( generic_spell(player, card, event, GS_CAN_TARGET, &td1, NULL, 1, NULL) )
			return 1;
		return generic_spell(player, card, event, GS_CAN_TARGET, &td2, NULL, 1, NULL);
	}

	if(	event == EVENT_CAST_SPELL && affect_me(player, card) ){
		instance->number_of_targets = 0;
		if( ! check_special_flags2(player, card, SF2_COPIED_FROM_STACK) ){
			int choice = DIALOG(player, card, event, DLG_RANDOM,
								"Destroy target creature with CMC 3 or less", can_target(&td1), 5,
								"Bounce target creature", can_target(&td2), 5);
			if( ! choice ){
				spell_fizzled = 1;
				return 0;
			}
			if( choice == CHOICE_KILL )
				return generic_spell(player, card, event, GS_CAN_TARGET | GS_LITERAL_PROMPT, &td1, "Select target creature with CMC 3 or less.", 1, NULL);
			if( choice == CHOICE_BOUNCE )
				return generic_spell(player, card, event, GS_CAN_TARGET, &td2, "TARGET_CREATURE", 1, NULL);
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int choice = instance->info_slot;

		if( choice == CHOICE_KILL && valid_target(&td1) )
			kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		if( choice == CHOICE_BOUNCE && valid_target(&td2) )
			bounce_permanent(instance->targets[0].player, instance->targets[0].card);
		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

	/*
	CARD_ID_UGINS_CONJURANT	20038
	Ugin's Conjurant	|X
	Creature - Spirit Monk 0/0
	~ enters the battlefield with X +1/+1 counters on it.
	If damage would be dealt to ~ while it has a +1/+1 counter on it, prevent that damage and remove that many +1/+1 counters from ~.
	*/

static int ugin_the_ineffable_effect(int player, int card, event_t event){

	card_instance_t* instance = get_card_instance(player, card);

	  other_leaves_play(player, card, instance->damage_target_player, instance->damage_target_card, event, 1, 0);

	  if ( event == EVENT_LEAVES_PLAY_ABILITY && instance->targets[9].card != -1){
		int iid = instance->targets[9].card;
		add_card_to_hand(player, iid);
	}

	if( !IS_GAA_EVENT(event) )
		return 0;

	if( event == EVENT_CAN_ACTIVATE )
		if( IS_AI(player) || instance->targets[9].card != -1 )
			return 0;

	if( event == EVENT_ACTIVATE && instance->targets[9].card != -1 ){
		int iid = instance->targets[9].card;
		show_deck(player, &iid, 1, "Card exiled by Ugin, the Ineffable", 0, str_OK);
		cancel = 1;
	}
	return generic_activated_ability(player, card, event, 0, MANACOST0, 0, NULL, NULL);
}
static void ugins_token_processing(token_generation_t* token, int beast, int number){
	if( deck_ptr[token->s_player][0] != -1 ){
		int legacy = create_targetted_legacy_activate(token->s_player, token->s_card, &ugin_the_ineffable_effect, token->t_player, beast);
		ASSERT(legacy != -1);
		get_card_instance(token->t_player, legacy)->targets[9].card = deck_ptr[token->s_player][0];
	}

}
int card_ugin_the_ineffable(int player, int card, event_t event){
	/*
	CARD_ID_UGIN_THE_INEFFABLE	20039
	Ugin, the Ineffable	|6
	Legendary Planeswalker - Ugin (4)
	Colorless spells you cast cost |2 less to cast.
	+1: Exile the top card of your library face down and look at it. Create a 2/2 colorless Spirit creature token. When that token leaves the battlefield, put the exiled card into your hand.
	-3: Destroy target permanent that's one or more colors.
	*/
	check_legend_rule(player, card, event);

	if (event == EVENT_MODIFY_COST_GLOBAL
			&& !(get_color_real_or_iid(event_result, affected_card_controller, affected_card) & COLOR_TEST_ANY_COLORED)
			&& !is_humiliated(player, card, AL_STATIC))
		COST_COLORLESS -= 2;

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	enum{
		CHOICE_MANIFEST = 1,
		CHOICE_DESTROY,
	};

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_PERMANENT);
	td.required_color = COLOR_TEST_ANY_COLORED;

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Create a Spirit", 				1, 	5, 		+1,
							"Destroy a colored permanent", 	1, 	10, 	-3);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_DESTROY ){
			new_pick_target(&td, "Select target permanent that's one or more colors.", 0, 1 | GS_LITERAL_PROMPT);
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_MANIFEST ){
			int to_exile = deck_ptr[player][0] != -1;
			if( to_exile )
				show_deck( player, deck_ptr[player], 1, "Here's the top card of your deck", 0, str_Done );
			token_generation_t token;
			default_token_definition(player, card, CARD_ID_SPIRIT, &token);
			token.pow = token.tou = 2;
			token.color_forced = COLOR_TEST_COLORLESS;
			token.no_sleight = 1;	//colorless isn't a color
			if( to_exile )
				token.special_code_on_generation = &ugins_token_processing;
			generate_token(&token);
			if( to_exile ){
				obliterate_top_card_of_deck(player);
				play_sound_effect(WAV_DESTROY);
			}
		}

		if( choice == CHOICE_DESTROY){
			if( valid_target(&td) )
				kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
		}
	}

	return planeswalker(player, card, event, 4);
}

int card_unlikely_aid(int player, int card, event_t event){
	/*
	CARD_ID_UNLIKELY_AID	20040
	Unlikely Aid	|1|B
	Instant
	Target creature gets +2/+0 and gains indestructible until end of turn. (Damage and effects that say "destroy" don't destroy it.)
	*/
	return vanilla_instant_pump(player, card, event, ANYBODY, player, 2, 0, 0, SP_KEYWORD_INDESTRUCTIBLE);
}

	/*
	CARD_ID_VAMPIRE_OPPORTUNIST	20041
	Vampire Opportunist	|1|B
	Creature - Vampire 2/1
	|6|B: Each opponent loses 2 life and you gain 2 life.
	*/

	/*
	CARD_ID_VITU_GHAZI	20042
	Vitu-Ghazi	""(token)
	Legendary Creature - Elemental 0/0
	Haste
	*/

int card_viviens_arkbow(int player, int card, event_t event){
	/*
	CARD_ID_VIVIENS_ARKBOW	20043
	Vivien's Arkbow	|1|G
	Legendary Artifact
	|X, |T, Discard a card: Look at the top X cards of your library. You may put a creature card with converted mana cost X or less from among them onto the battlefield. Put the rest on the bottom of your library in a random order.
	*/
	check_legend_rule(player, card, event);
	if( !IS_GAA_EVENT(event) )
		return 0;

	if( event == EVENT_RESOLVE_ACTIVATION ){
		card_instance_t* instance = get_card_instance(player, card);
		char buffer[75];
		scnprintf(buffer, 75, " Select a creature card with converted mana cost %d or less.", get_card_instance(player, card)->info_slot);
		test_definition_t test;
		new_default_test_definition(&test, TYPE_CREATURE, buffer);
		test.cmc = instance->info_slot + 1;
		test.cmc_flag = F5_CMC_LESSER_THAN_VALUE;
		reveal_top_cards_of_library_and_choose(instance->parent_controller, instance->parent_card, player, instance->info_slot, 1, TUTOR_PLAY, 0, TUTOR_BOTTOM_OF_DECK_RANDOM, 0, &test);
	}

	return generic_activated_ability(player, card, event, GAA_UNTAPPED | GAA_DISCARD, MANACOST_X(-1), 0, NULL, NULL);
}

	/*
	CARD_ID_VIVIENS_GRIZZLY	20044
	Vivien's Grizzly	|2|G
	Creature - Bear Spirit 2/3
	|3|G: Look at the top card of your library. If it's a creature or planeswalker card, you may reveal it and put it into your hand. If you don't put the card into your hand, put it on the bottom of your library.
	*/

static event_t hack_current_event = 0;	// There's a couple exe variables that look like they always hold the current event (or maybe trigger), but I'm not 100% certain of any of them.
static const char* has_mana_to_cast_target(int who_chooses, int player, int card, int targeting_player, int targeting_card){
  return has_mana_to_cast_id(who_chooses, hack_current_event, get_id(player, card)) ? NULL : "not enough mana";
}
static int fx_vigilance_reach_until_your_next_turn(int player, int card, event_t event){
  if (event == EVENT_ABILITIES)
	{
	  card_instance_t* inst = get_card_instance(player, card);
	  if (affect_me(inst->damage_target_player, inst->damage_target_card))
		{
		  vigilance(inst->damage_target_player, inst->damage_target_card, event);
		  event_result |= KEYWORD_REACH;
		}
	}

  if (event == EVENT_BEGIN_TURN && current_turn == player)
	kill_card(player, card, KILL_EXILE);

  return 0;
}
static int look_at_card(int player, int card, event_t event){
	int iid = get_card_instance(player, card)->targets[0].card;
	if( event == EVENT_CAN_ACTIVATE )
		return !IS_AI(player);
	if( event == EVENT_ACTIVATE ){
		show_deck(player, &iid, 1, "Face-down card in exile", 0, str_OK);
		cancel = 1;
		return 0;
	}
	return 0;
}
static int vivien_flash_ability(int player, int card, event_t event){
	hack_current_event = event;

	target_definition_t td;
	base_target_definition(player, card, &td, TYPE_CREATURE);
	td.allowed_controller = td.preferred_controller = player;
	td.zone = TARGET_ZONE_HAND;
	if ((IS_AI(player) || event == EVENT_CAN_ACTIVATE) && td.extra == -1){
		td.special |= TARGET_SPECIAL_EXTRA_FUNCTION;
		td.extra = target_predicate_extra(has_mana_to_cast_target);
	}

	if(!IS_GAA_EVENT(event))
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE && !(is_humiliated(instance->damage_target_player, instance->damage_target_card, AL_STATIC)) )
		return 	can_target(&td);

	if( event == EVENT_ACTIVATE ){
		instance->number_of_targets = 0;
		if (pick_next_target_noload(&td, "Select a creature card")
		  && charge_mana_from_id(player, instance->targets[0].card, event, -1)){
			instance->number_of_targets = 0;
			play_card_in_hand_for_free(instance->targets[0].player, instance->targets[0].card);
			cant_be_responded_to = 1;	// The spell will be respondable to, but this (fake) activation won't
		}
	}

	return 0;
}
int card_vivien_champion_of_the_wilds(int player, int card, event_t event){
	/*
	CARD_ID_VIVIEN_CHAMPION_OF_THE_WILDS	20045
	Vivien, Champion of the Wilds	|2|G
	Legendary Planeswalker - Vivien (4)
	You may cast creature spells as though they had flash.
	+1: Until your next turn, up to one target creature gains vigilance and reach.
	-2: Look at the top three cards of your library. Exile one face down and put the rest on the bottom of your library in any order. For as long as it remains exiled, you may look at that card and you may cast it if it's a creature card.
	*/
	check_legend_rule(player, card, event);

	if (event == EVENT_RESOLVE_SPELL){
		alternate_legacy_text(1, player, create_targetted_legacy_activate(player, card, vivien_flash_ability, player, card));
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 4);
	}

	target_definition_t td_creature;
	default_target_definition(player, card, &td_creature, TYPE_CREATURE);
	td_creature.preferred_controller = player;


	enum{
		CHOICE_PUMP = 1,
		CHOICE_DIG,
	};

	card_instance_t *instance = get_card_instance(player, card);

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_PLANESWALKER,
							"Pump a creature", 									1, 	5, 		+1,
							"Look at the top three cards", 	1, 	10, 	-2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
		if( choice == CHOICE_PUMP ){
			instance->number_of_targets = 0;
			if (can_target(&td_creature))
				pick_target(&td_creature, "TARGET_CREATURE");
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		int choice = instance->info_slot;

		if( choice == CHOICE_PUMP ){
			if (valid_target(&td_creature)){
				alternate_legacy_text(1, player, create_targetted_legacy_effect(player, card, fx_vigilance_reach_until_your_next_turn,
																				  instance->targets[0].player, instance->targets[0].card));
				}
		}

		if( choice == CHOICE_DIG){
			int amount = MIN(3, count_deck(player));
			if( amount ){
				test_definition_t test;
				new_default_test_definition(&test, TYPE_ANY, "Select a card to exile.");
				if( player == AI ){
					test.type = TYPE_CREATURE;
				}
				test.create_minideck = amount;
				test.no_shuffle = 1;
				int selected = new_select_a_card(player, player, TUTOR_FROM_DECK, (player == HUMAN ? 1 : 0), AI_MAX_VALUE, -1, &test);
				if( selected == -1 ){
					new_default_test_definition(&test, TYPE_ANY, "Select a card to exile.");
					selected = new_select_a_card(player, player, TUTOR_FROM_DECK, 1, AI_MAX_VALUE, -1, &test);
				}
				int iid = deck_ptr[player][selected];
				rfg_card_in_deck(player, selected);
				remove_card_from_rfg(player, cards_data[iid].id);

				if( cards_data[iid].type & TYPE_CREATURE )
					alternate_legacy_text(2, player, create_may_play_card_from_exile_effect(player, card, player, cards_data[iid].id, MPCFE_FACE_DOWN));
				else{
					int leg = alternate_legacy_text(2, player, create_legacy_activate(player, card, look_at_card));
					if (leg != -1){
						card_instance_t* legacy = get_card_instance(player, leg);
						legacy->targets[0].player = player;
						legacy->targets[0].card = iid;
					}
				}
				amount--;
				if( amount ){
					put_top_x_on_bottom_in_random_order(player, amount);
				}
			}
		}
	}

	return planeswalker(player, card, event, 4);
}

	/*
	CARD_ID_VIZIER_OF_THE_SCORPION	20046
	Vizier of the Scorpion	|2|B
	Creature - Zombie Wizard 1/1
	When ~ enters the battlefield, amass 1. (Put a +1/+1 counter on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	Zombie tokens you control have deathtouch.
	*/

	/*
	CARD_ID_VOJA_FRIEND_TO_ELVES	20047
	Voja, Friend to Elves	""(token)
	Legendary Creature - Wolf 2/2
	*/

	/*
	CARD_ID_VRASKAS_FINISHER	20048
	Vraska's Finisher	|2|B
	Creature - Gorgon Assassin 3/2
	When ~ enters the battlefield, destroy target creature or planeswalker an opponent controls that was dealt damage this turn.
	*/

static int has_deathtouch(int unused, intptr_t unused2, int player, int card){
	if( check_for_special_ability(player, card, SP_KEYWORD_DEATHTOUCH)
	){
		return 1;
	}

	return 0;
}
int card_vraska_swarms_eminence(int player, int card, event_t event){
	/*
	CARD_ID_VRASKA_SWARMS_EMINENCE	20049
	Vraska, Swarm's Eminence	|2|BG|BG
	Legendary Planeswalker - Vraska (5)
	Whenever a creature you control with deathtouch deals damage to a player or planeswalker, put a +1/+1 counter on that creature.
	-2: Create a 1/1 |Sblack Assassin creature token with deathtouch and "Whenever this creature deals damage to a planeswalker, destroy that planeswalker."
	*/
	check_legend_rule(player, card, event);
	hybrid(player, card, event);

	test_definition_t test;
	default_test_definition(&test, TYPE_CREATURE);
	test.special_selection_function = &has_deathtouch;

	card_instance_t *instance = get_card_instance(player, card);

	check_damage_test(player, -1, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_MAY_DAMAGE_PLANESWALKER | DDBM_TRACE_DAMAGING_SOURCES, player, card, 0, &test);

	int amount = resolve_damage_trigger(player, card, event, DDBM_TRACE_DAMAGING_SOURCES, player, card);
	if( amount ){
		int i;
		for(i=0; i<amount; i++){
			add_1_1_counter(player, card, instance->targets[i].player, instance->targets[i].card);
		}
	}

	if( ! IS_GAA_EVENT(event) ){
		return planeswalker(player, card, event, 5);
	}

	if( event == EVENT_CAN_ACTIVATE )
		if( count_counters(player, card, COUNTER_LOYALTY) < 2 )
			return 0;

	if (event == EVENT_ACTIVATE){
		instance->info_slot = instance->number_of_targets = 0;

		int choice = DIALOG(player, card, event, DLG_RANDOM, DLG_AUTOCHOOSE_IF_1, DLG_NO_CANCEL, DLG_NO_STORAGE, DLG_PLANESWALKER,
							"Create an assassin", 1, 5, -2);

		if( ! choice ){
			spell_fizzled = 1;
			return 0;
		}
	}

	if (event == EVENT_RESOLVE_ACTIVATION ){
		token_generation_t token;
		default_token_definition(player, card, CARD_ID_ASSASSIN, &token);
		token.s_key_plus = SP_KEYWORD_DEATHTOUCH;
		token.special_infos = 67;
		generate_token(&token);
	}

	return planeswalker(player, card, event, 5);
}

int card_wall_of_runes(int player, int card, event_t event){
	/*
	CARD_ID_WALL_OF_RUNES	20050
	Wall of Runes	|U
	Creature - Wall 0/4
	Defender
	When ~ enters the battlefield, scry 1.
	*/

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if (event == EVENT_ETB_ABILITY){
		scry(player, 1);
	}

	return 0;
}

	/*
	CARD_ID_WANDERERS_STRIKE	20051
	Wanderer's Strike	|4|W
	Sorcery
	Exile target creature, then proliferate. (Choose any number of permanents and/or players, then give each another counter of each kind already there.)
	*/

	/*
	CARD_ID_WAR_SCREECHER	20052
	War Screecher	|1|W
	Creature - Bird 1/3
	Flying
	|5|W, |T: Other creatures you control get +1/+1 until end of turn.
	*/

	/*
	CARD_ID_WARDSCALE_CROCODILE	20053 => 0x2004021 card_aven_fleetwing
	Wardscale Crocodile	|4|G
	Creature - Crocodile 5/3
	Hexproof (This creature can't be the target of spells or abilities your opponents control.)
	*/

	/*
	CARD_ID_WIDESPREAD_BRUTALITY	20054
	Widespread Brutality	|1|B|R|R
	Sorcery
	Amass 2, then the Army you amassed deals damage equal to its power to each non-Army creature. (To amass 2, put two +1/+1 counters on an Army you control. If you don't control one, create a 0/0 |Sblack Zombie Army creature token first.)
	*/
