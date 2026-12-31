#include "manalink.h"

int attach_aura_to_target(int aura_player, int aura_card, event_t event, int t_player, int t_card){
	if( ! check_for_guardian_beast_protection(t_player, t_card) ){
		if( event == EVENT_RESOLVE_SPELL ){
			set_special_flags(aura_player, aura_card, SF_CORRECTLY_RESOLVED);
		}
		card_instance_t* instance = get_card_instance(aura_player, aura_card);
		instance->damage_target_player = t_player;
		instance->damage_target_card = t_card;
		return 1;
	}
	return 0;
}

int aura_attached_to_me(int player, int card, event_t event, resolve_trigger_t trigger_mode, test_definition_t *test2){
	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me( player, card ) && reason_for_trigger_controller == player &&
		!is_humiliated(player, card, AL_TRIG)
	  ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_ENCHANTMENT);
		this_test.subtype = SUBTYPE_AURA;
		if( new_make_test_in_play(trigger_cause_controller, trigger_cause, -1, &this_test) ){
			card_instance_t *aura = get_card_instance(trigger_cause_controller, trigger_cause);
			if( aura->damage_target_player == player && aura->damage_target_card == card ){
				if( test2 == NULL || (test2 != NULL && new_make_test_in_play(trigger_cause_controller, trigger_cause, -1, test2)) ){
					if(event == EVENT_TRIGGER){
						event_result |= trigger_mode;
					}
					else if(event == EVENT_RESOLVE_TRIGGER){
							return 1;
					}
				}
			}
		}
	}

	return 0;
}

void attached_gets_pt(int player, int card, event_t event, int power, int toughness){

	if( event == EVENT_POWER || event == EVENT_TOUGHNESS ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;

		if( event == EVENT_POWER && affect_me(p, c) ){
			event_result += power;
		}

		if( event == EVENT_TOUGHNESS && affect_me(p, c) ){
			event_result += toughness;
		}
	}
}

// Set to < 0 to change just one of p/t
void attached_set_pt(int player, int card, event_t event, int power, int toughness){
	if( event == EVENT_POWER || event == EVENT_TOUGHNESS ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;

		if( event == EVENT_POWER && affect_me(p, c) && power >= 0 ){
			set_base_pt(power);
		}

		if( event == EVENT_TOUGHNESS && affect_me(p, c) && toughness >= 0){
			set_base_pt(toughness);
		}
	}
}

void get_sleighted_hacked_suppressed_ability(int player, int card, int t_player, int* p_ability, int* p_sp_ability);
void attached_gets_kw(int player, int card, event_t event, keyword_t keyword, sp_keyword_t sp_keyword){

	if( event == EVENT_ABILITIES ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;

		if( affect_me(p, c) ){
			get_sleighted_hacked_suppressed_ability(player, card, p, &keyword, &sp_keyword);
			event_result |= keyword;
		}
	}
	if( sp_keyword ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;

		special_abilities(p, c, event, sp_keyword, player, card);
	}
}

void attached_gets_sp_kw2(int player, int card, event_t event, sp_keyword2_t sp_keyword2){
	if( event == EVENT_ABILITIES ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		if( sp_keyword2 ){
			if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
				return;

			int p = inst->damage_target_player, c = inst->damage_target_card;

			special_abilities2(p, c, event, sp_keyword2);
		}
	}
}

#define IS_PUMP_ATTACHED_EVENT(player, card, event)	((event == EVENT_RESOLVE_SPELL && has_subtype(player, card, SUBTYPE_AURA)) || event == EVENT_EQUIPMENT_ATTACHED)

void disable_attached(int player, int card, event_t event, int disabling_mode){

	if( event == EVENT_ABILITIES || IS_PUMP_ATTACHED_EVENT(player, card, event)){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;
		if( (event == EVENT_ABILITIES && affect_me(p, c)) || IS_PUMP_ATTACHED_EVENT(player, card, event) ){
			remove_abilities(p, c, event, disabling_mode);
		}
	}
}

void attached_is_additional_subtype(int player, int card, event_t event, subtype_t subtype){
	if( event == EVENT_CHANGE_TYPE || IS_PUMP_ATTACHED_EVENT(player, card, event) ){

		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) || subtype <= SUBTYPE_INVALID )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;

		add_a_subtype(p, c, subtype);
		if( subtype == SUBTYPE_LEGEND ){
			verify_legend_rule(p, c, get_card_name(p, c));
		}
	}
}

void attached_is_forced_subtype(int player, int card, event_t event, subtype_t subtype){
	if( event == EVENT_CHANGE_TYPE || IS_PUMP_ATTACHED_EVENT(player, card, event) ){

		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) || subtype <= SUBTYPE_INVALID )
			return;

		int p = inst->damage_target_player, c = inst->damage_target_card;

		force_a_subtype(p, c, subtype);
		if( subtype == SUBTYPE_LEGEND ){
			verify_legend_rule(p, c, get_card_name(p, c));
		}
	}
}

void attached_is_additional_color(int player, int card, event_t event, color_test_t color){
	if( event == EVENT_SET_COLOR || IS_PUMP_ATTACHED_EVENT(player, card, event) ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		if( in_play(player, card) && inst->damage_target_card >= 0 ){
			int p = inst->damage_target_player, c = inst->damage_target_card;
			if( (event == EVENT_SET_COLOR && affect_me(p, c)) || IS_PUMP_ATTACHED_EVENT(player, card, event) ){
				event_result |= get_sleighted_color_test(player, card, color);
			}
		}
	}
}

void attached_is_forced_color(int player, int card, event_t event, color_test_t color){
	if( event == EVENT_SET_COLOR || IS_PUMP_ATTACHED_EVENT(player, card, event) ){
		card_instance_t* inst = in_play(player, card);

		if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
			return;

		if( in_play(player, card) && inst->damage_target_card >= 0 ){
			int p = inst->damage_target_player, c = inst->damage_target_card;
			if( (event == EVENT_SET_COLOR && affect_me(p, c)) || IS_PUMP_ATTACHED_EVENT(player, card, event) ){
				event_result = get_sleighted_color_test(player, card, color);
			}
		}
	}
}

#undef IS_PUMP_ATTACHED_EVENT

// if this returns 1, return 0 immediately; don't pass through to  aura(), its derivatives, or mix-ins
int this_effect_doesnt_remove_this(int player, int card, event_t event){
static target_t recalculating_ward = {-1, -1};

	card_instance_t* inst;
	if (event == EVENT_STATIC_EFFECTS && (inst = in_play(player, card)) && inst->damage_target_player != -1){
		// Recalculate abilities without this card before checking target legality
		if (recalculating_ward.card != card){
			card_instance_t* ench = in_play(inst->damage_target_player, inst->damage_target_card);
			if (!ench){
				kill_card(player, card, KILL_STATE_BASED_ACTION);
				return 1;
			}
			recalculating_ward.player = player;
			recalculating_ward.card = card;
			int p = inst->damage_target_player, c = inst->damage_target_card;

			ench->regen_status |= KEYWORD_RECALC_ABILITIES;
			get_abilities(p, c, EVENT_ABILITIES, -1);
			target_definition_t td;
			default_target_definition(player, card, &td, TYPE_CREATURE);
			td.flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
			int valid = validate_arbitrary_target(&td, p, c);

			recalculating_ward.player = -1;
			recalculating_ward.card = -1;

			ench->regen_status |= KEYWORD_RECALC_ABILITIES;

			if (valid)
				get_abilities(p, c, EVENT_ABILITIES, -1);
			else
				kill_card(player, card, KILL_STATE_BASED_ACTION);
		}
		return 1;
	}
	if (event == EVENT_ABILITIES && recalculating_ward.player == player && recalculating_ward.card == card){
		return 1;
	}

	return 0;
}

void pump_attached(int player, int card, event_t event, pump_ability_t *ability_mod){

	card_instance_t* inst = in_play(player, card);
  if (!inst) return;

	if( event == EVENT_RESOLVE_SPELL && has_subtype(player, card, SUBTYPE_AURA)){
		if (player == AI && !PERSON_IN_SEAT_1){
			int p_plus = ability_mod->pow_mod;
			int t_plus = ability_mod->tou_mod;
			keyword_t k_plus = ability_mod->key_mod;
			sp_keyword_t k_special = ability_mod->skey_mod;
			// Discourage the AI to enchant a creature which cannot attack or block
			if( p_plus > 0 || t_plus > 0 || k_plus || (k_special && k_special != SP_KEYWORD_CANNOT_BLOCK) ){
				card_instance_t* tgt_inst = get_card_instance(inst->targets[0].player, inst->targets[0].card);
				if( (get_special_abilities_by_instance(tgt_inst) & SP_KEYWORD_CANNOT_BLOCK) &&
					((tgt_inst->regen_status & KEYWORD_DEFENDER) && !(tgt_inst->token_status & STATUS_WALL_CAN_ATTACK)) )
				{
					ai_modifier -= 24;
				}
			}
		}
	}

	if( !inst || inst->damage_target_card < 0 || is_humiliated(player, card, AL_STATIC) )
		return;

	if( !is_what(inst->damage_target_player, inst->damage_target_card, TYPE_CREATURE) )
		return;

	pump_ability_t default_ability_mod;
	if( !ability_mod ){
		default_pump_ability_definition(player, card, &default_ability_mod, 0, 0, 0, 0);
		ability_mod = &default_ability_mod;
	}

	if( ability_mod->pow_mod || ability_mod->tou_mod ){
		int flags = ability_mod->paue_flags;
		if( flags & PAUE_FORCE_PT ){
			attached_set_pt(player, card, event, ability_mod->pow_mod, ability_mod->tou_mod);
		}
		else{
			attached_gets_pt(player, card, event, ability_mod->pow_mod, ability_mod->tou_mod);
		}
	}
	if( ability_mod->key_mod || ability_mod->skey_mod )
		attached_gets_kw(player, card, event, ability_mod->key_mod, ability_mod->skey_mod);

	if( ability_mod->disabling_mode )
		disable_attached(player, card, event, ability_mod->disabling_mode);

	if( ability_mod->color != COLOR_TEST_0 ){
		int flags = ability_mod->paue_flags;
		if( flags & PAUE_FORCE_COLOR ){
			attached_is_forced_color(player, card, event, ability_mod->color);
		}
		else{
			attached_is_additional_color(player, card, event, ability_mod->color);
		}
	}

	if( ability_mod->subtype != SUBTYPE_INVALID ){
		int flags = ability_mod->paue_flags;
		int subtype = ability_mod->subtype;
		if( flags & PAUE_FORCE_SUBTYPE ){
			attached_is_forced_subtype(player, card, event, subtype);
		}
		else if( flags & PAUE_ADD_SUBTYPE ){
			attached_is_additional_subtype(player, card, event, subtype);
		}
	}

	if( ability_mod->can_block_additional_creatures ){
		event_flags |= EA_SELECT_BLOCK;
		attached_creature_can_block_additional(player, card, event, ability_mod->can_block_additional_creatures);
	}
}

static int aura_impl(int player, int card, event_t event, target_definition_t *td, const char* prompt, int literal_prompt){

	if( !IS_AURA_EVENT(player, card, event) )
		return 0;

	card_instance_t* instance = get_card_instance(player, card);

	target_definition_t td_default;
	if (!td){
		default_target_definition(player, card, &td_default, TYPE_CREATURE);
		td = &td_default;
	}

	if( !literal_prompt && prompt == NULL ){
		prompt = "TARGET_CREATURE";
	}

	if( check_special_flags3(player, card, SF3_IN_PLAY_DIRECTLY) ){ //In case an Aura enters the battlefield directly from exile, graveyard or library.
		td->illegal_abilities &= ~KEYWORD_SHROUD;
	}

	if( event == EVENT_CAN_CAST || event == EVENT_CHANGE_TARGET || event == EVENT_CAN_CHANGE_TARGET ){
		return generic_spell(player, card, event, GS_CAN_TARGET | GS_AURA, td, prompt, 1, NULL);
	}

	if (event == EVENT_CAST_SPELL && affect_me(player, card)){
		// Don't prompt for a target if one's been forced onto the card before putting it into play
		if( check_special_flags(player, card, SF_TARGETS_ALREADY_SET) ||
			(instance->damage_target_player >= 0 && instance->damage_target_card >= 0 )
		  ){
			instance->targets[0].player = instance->damage_target_player;
			instance->targets[0].card = instance->damage_target_card;
			instance->number_of_targets = 1;
			remove_special_flags(player, card, SF_TARGETS_ALREADY_SET);
		}
		else{
			generic_spell(player, card, event, GS_CAN_TARGET | GS_AURA | (literal_prompt ? GS_LITERAL_PROMPT : 0), td, prompt, 1, NULL);
		}
		if (player == AI && !PERSON_IN_SEAT_1){
			ai_modifier += (instance->targets[0].player == td->preferred_controller) ? 24 : -24;
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		int good = 0;
		// Specifically avoid validating target if one's been forced onto the card before putting it into play
		if( instance->damage_target_player >= 0 && instance->damage_target_card >= 0 ){
			good = 1;
		}
		if( ! good ){
			if( valid_target(td) ){
				good = 1;
				//Dealing with the only two cases of "can't be the target of Aura spells"
				if( ! is_humiliated(instance->targets[0].player, instance->targets[0].card, AL_STATIC) ){
					int this_csvid = get_id(instance->targets[0].player, instance->targets[0].card);
					if( this_csvid == CARD_ID_TETSUO_UMEZAWA || this_csvid == CARD_ID_BARTEL_RUNEAXE ){
						good = 0;
					}
				}
			}
		}
		if( good ){
			good = attach_aura_to_target(player, card, event, instance->targets[0].player, instance->targets[0].card);
		}
		if( good ){
			remove_special_flags3(player, card, SF3_IN_PLAY_DIRECTLY);
		}
		else{
			kill_card(player, card, KILL_STATE_BASED_ACTION);
			cancel = 1;
		}
		instance->number_of_targets = 0;
		if( good )
			return 1;
	}

	if( in_play(player, card) && instance->damage_target_player > -1 && instance->damage_target_card > -1 ){

		if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
			td->preferred_controller = td->allowed_controller;
			td->flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
			int this_csvid = get_id(instance->damage_target_player, instance->damage_target_card);
			if( ! validate_arbitrary_target(td, instance->damage_target_player, instance->damage_target_card) ||
					(! is_humiliated(instance->damage_target_player, instance->damage_target_card, AL_STATIC) &&
					(this_csvid == CARD_ID_TETSUO_UMEZAWA || this_csvid == CARD_ID_BARTEL_RUNEAXE))
			){
				kill_card(player, card, KILL_STATE_BASED_ACTION);
			}
		}

		if( event == EVENT_CAN_MOVE_AURA ){
			target_definition_t *td1;
			td1 = td;
			td1->preferred_controller = ANYBODY;

			if( ! check_special_flags(player, card, SF_MOVE_AURA_LEGAL_TARGET) ){
				td1->flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
			}
			if( check_special_flags(player, card, SF_MOVE_AURA_SAME_CONTROLLER) ){
				td1->allowed_controller = instance->damage_target_player;
				td1->preferred_controller = instance->damage_target_player;
			}
			if( check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) || 
				check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P1) )
			{
				td1->required_type = get_type(instance->damage_target_player, instance->damage_target_card);
			}
			/* The current attachment need not remain legal after control changes.
			 * Count destinations directly instead of assuming it is one match. */
			int p = instance->damage_target_player, c = instance->damage_target_card;
			int was_untargettable = check_state(p, c, STATE_CANNOT_TARGET);
			state_untargettable(p, c, 1);
			int available = can_target(td1);
			if( !was_untargettable ){ state_untargettable(p, c, 0); }
			return available;
		}

		if( event == EVENT_MOVE_AURA ){
			state_untargettable(instance->damage_target_player, instance->damage_target_card, 1);
			target_definition_t *td1;
			td1 = td;
			td1->preferred_controller = ANYBODY;

			if( ! check_special_flags(player, card, SF_MOVE_AURA_LEGAL_TARGET) ){
				td1->flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
			}
			if( check_special_flags(player, card, SF_MOVE_AURA_SAME_CONTROLLER) ){
				td1->allowed_controller = instance->damage_target_player;
				td1->preferred_controller = instance->damage_target_player;
			}
			if( check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) || 
				check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P1) )
			{
				td1->required_type = get_type(instance->damage_target_player, instance->damage_target_card);
				td1->who_chooses = check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) ? 0 : 1;
			}
			int result = 0;
			if( check_special_flags(player, card, SF_TARGETS_ALREADY_SET) ){
				result = validate_target(player, card, td1, 0);
			}
			else{
				result = new_pick_target(td1, prompt, 0, literal_prompt ? GS_LITERAL_PROMPT : 0);
			}
			state_untargettable(instance->damage_target_player, instance->damage_target_card, 0);
			return result;
		}

		if( event == EVENT_RESOLVE_MOVING_AURA ){
			target_definition_t *td1;
			td1 = td;
			if( ! check_special_flags(player, card, SF_MOVE_AURA_LEGAL_TARGET) ){
				td1->flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
			}
			if( check_special_flags(player, card, SF_MOVE_AURA_SAME_CONTROLLER) ){
				td1->allowed_controller = instance->damage_target_player;
				td1->preferred_controller = instance->damage_target_player;
			}
			if( check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) || 
				check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P1) )
			{
				td1->required_type = get_type(instance->damage_target_player, instance->damage_target_card);
				td1->who_chooses = check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) ? 0 : 1;
			}
			if( valid_target(td1) && attach_aura_to_target(player, card, event, instance->targets[0].player, instance->targets[0].card) ){
				return 1;
			}
		}
	}

	if (event == EVENT_GET_SELECTED_CARD){
		g_ai_recorded_action = instance->damage_target_card | (instance->damage_target_player << 8);
	}

	return 0;
}

int aura(int player, int card, event_t event, target_definition_t *td, const char* prompt){
	if( !IS_AURA_EVENT(player, card, event) )
		return 0;
	return aura_impl(player, card, event, td, prompt, 0);
}

int aura_literal_prompt(int player, int card, event_t event, target_definition_t *td, const char* prompt){
	if( !IS_AURA_EVENT(player, card, event) )
		return 0;
	return aura_impl(player, card, event, td, prompt, 1);
}

int aura_pref_controller(int player, int card, event_t event, int pref_controller, const char* prompt){
	if( !IS_AURA_EVENT(player, card, event) )
		return 0;

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = pref_controller;
	return aura_impl(player, card, event, &td, prompt, 0);
}

// Includes AI for preferred_controller == 1-player; call only after aura(), but still need to return aura()'s return value
void disabling_aura_ai(int player, int card, event_t event){
	if (player != AI || PERSON_IN_SEAT_1)
		return;

	if (event == EVENT_CAST_SPELL && affect_me(player, card) && cancel != 1)	// after vanilla_aura()
	{
		card_instance_t* instance = get_card_instance(player, card);
		card_instance_t* tgt_inst = get_card_instance(instance->targets[0].player, instance->targets[0].card);

		ai_modifier += (instance->targets[0].player == 1-player) ? 24 : -24;

		if ((tgt_inst->regen_status & KEYWORD_DEFENDER) && !(tgt_inst->token_status & STATUS_WALL_CAN_ATTACK))
			ai_modifier -= 48;

		if (instance->damage_target_player < 0 && instance->damage_target_card < 0
			&& another_copy_attached(player, card, get_card_instance(player, card)->internal_card_id))
			ai_modifier -= 96;
	}

	if (event == EVENT_SHOULD_AI_PLAY)
	{
		card_instance_t* instance = get_card_instance(player, card);
		if (instance->damage_target_player == HUMAN)
			ai_modifier += get_card_instance(instance->damage_target_player, instance->damage_target_card)->attack_rating / 2;
	}
}

// For backward compatability; these now all (eventually) forward to aura_impl()
static int generic_aura_impl(int player, int card, event_t event, target_definition_t *td, const char* prompt, int p_plus, int t_plus, int k_plus, 
						int k_special, int subtype, int clr, int flags )
{
	pump_ability_t ability_mod;
	default_pump_ability_definition(player, card, &ability_mod, p_plus, t_plus, k_plus, k_special);
	ability_mod.subtype = subtype;
	ability_mod.color = clr;
	if( flags & GA_ADD_SUBTYPE )
		ability_mod.paue_flags |= PAUE_ADD_SUBTYPE;
	if( flags & GA_FORCE_SUBTYPE )
		ability_mod.paue_flags |= PAUE_FORCE_SUBTYPE;
	if( flags & GA_FORCE_COLOR )
		ability_mod.paue_flags |= PAUE_FORCE_COLOR;
	if(	flags & GA_FORBID_NONMANA_ACTIVATED_ABILITIES )
		ability_mod.disabling_mode |= AL_NM_ACT;
	if( flags & GA_FORBID_HUMILIATE )
		ability_mod.disabling_mode |= AL_ALL;
	if( flags & GA_FORBID_ALL_ACTIVATED_ABILITIES )
		ability_mod.disabling_mode |= AL_ALL_ACT;

	pump_attached(player, card, event, &ability_mod);
	return aura(player, card, event, td, prompt);
}

int generic_aura(int player, int card, event_t event, int pref_controller, int p_plus, int t_plus, int k_plus, int k_special, int subtype, int clr, int flags ){
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = pref_controller;
	return generic_aura_impl(player, card, event, &td, "TARGET_CREATURE", p_plus, t_plus, k_plus, k_special, subtype, clr, flags);
}

static int targeted_aura_impl(int player, int card, event_t event, target_definition_t* td, const char* prompt, int custom_prompt, int flags /*formerly disabling_mode*/){

	card_instance_t* instance = get_card_instance(player, card);
	if( in_play(player, card) && instance->damage_target_player > -1 ){
		if( event == EVENT_ABILITIES ){
			if( affect_me(instance->damage_target_player, instance->damage_target_card) ){

				ability_loss_t disabling_mode = 0;
				if(	flags & GA_FORBID_NONMANA_ACTIVATED_ABILITIES )
					disabling_mode |= AL_NM_ACT;
				if( flags & GA_FORBID_HUMILIATE )
					disabling_mode |= AL_ALL;
				if( flags & GA_FORBID_ALL_ACTIVATED_ABILITIES )
					disabling_mode |= AL_ALL_ACT;

				remove_abilities(instance->damage_target_player, instance->damage_target_card, event, disabling_mode);
			}
		}
	}

	return aura_impl(player, card, event, td, prompt, custom_prompt);
}

int targeted_aura(int player, int card, event_t event, target_definition_t* td, const char* prompt){
	return targeted_aura_impl(player, card, event, td, prompt, 0, 0);
}

int targeted_aura_custom_prompt(int player, int card, event_t event, target_definition_t* td, const char* prompt){
	return targeted_aura_impl(player, card, event, td, prompt, 1, 0);
}

int disabling_targeted_aura(int player, int card, event_t event, target_definition_t* td, const char* prompt, int mode){

	int rval = targeted_aura_impl(player, card, event, td, prompt, 1, mode);

	disabling_aura_ai(player, card, event);

	return rval;
}

// An aura with enchant creature that does absolutely nothing itself.
int vanilla_aura(int player, int card, event_t event, int pref_controller){
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	td.preferred_controller = pref_controller;

	return aura(player, card, event, &td, "TARGET_CREATURE");
}

// A frontend to vanilla_aura() with AI settings for Pacifism-like auras.
int disabling_aura(int player, int card, int event)
{
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE);
	return disabling_targeted_aura(player, card, event, &td, "Select target creature.", 0);
}

int aura_with_variable_pt_boost_depending_on_condition(int player, int card, event_t event, target_definition_t *td, test_definition_t *this_test, int pow, int tou, int pow2, int tou2){

	card_instance_t *instance = get_card_instance(player, card);

	if( in_play(player, card) && instance->damage_target_player > -1 ){
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		if( event == EVENT_POWER && affect_me(p, c) ){
			int plus = new_make_test_in_play(p, c, -1, this_test) ? pow : pow2;
			event_result+=plus;
		}

		if( event == EVENT_TOUGHNESS && affect_me(p, c) ){
			int plus = new_make_test_in_play(p, c, -1, this_test) ? tou : tou2;
			event_result+=plus;
		}
	}
	return targeted_aura(player, card, event, td, "TARGET_CREATURE");
}
// End backward compatability section

int count_auras_enchanting_me(int player, int card){
	card_instance_t* aura;
	int result = 0;
	int i, count;
	for (i = 0; i < 2; i++){
		for (count = 0; count < active_cards_count[i]; ++count){
			if( (aura = in_play(i, count)) && is_what(i, count, TYPE_ENCHANTMENT) && has_subtype(i, count, SUBTYPE_AURA) &&
				aura->damage_target_player == player && aura->damage_target_card == card
			  ){
				result++;
			}
		}
	}
	return result;
}

static int is_enchanted_impl(int player, int card, int subtype){	//inlined in future_sight::target_is_already_enchanted(), for Daybreak Coronet
	card_instance_t* aura;
	int i, count;
	for (i = 0; i < 2; i++){
		for (count = 0; count < active_cards_count[i]; ++count){
			if( (aura = in_play(i, count)) && is_what(i, count, TYPE_ENCHANTMENT) && has_subtype(i, count, SUBTYPE_AURA) &&
				aura->damage_target_player == player && aura->damage_target_card == card
			  ){
				int result = 1;
				if( subtype > 0 && ! has_subtype(i, count, subtype) ){
					result = 0;
				}
				if( result ){
					return 1;
				}
			}
		}
	}
	return 0;
}

int is_enchanted(int player, int card){
	return is_enchanted_impl(player, card, 0);
}

void put_into_play_aura_attached_to_target(int aura_player, int aura_card, int t_player, int t_card){
	// aura_card have to be in hand
	set_special_flags(aura_player, aura_card, SF_TARGETS_ALREADY_SET);
	card_instance_t *aura = get_card_instance(aura_player, aura_card);
	aura->targets[0].player = t_player;
	aura->targets[0].card = t_card;
	aura->number_of_targets = 1;
	aura->damage_target_player = t_player;
	aura->damage_target_card = t_card;
	put_into_play(aura_player, aura_card);
}

/* Uses targets[9] to store the player/card it was attached to at the time it was activated.  Should be called *before* the EVENT_RESOLVE_ACTIVATION handler if
 * td is provided. */
int aura_granting_activated_ability(int player, int card, event_t event, int preferred_controller, int mode,
									int cless, int black, int blue, int green, int red, int white,
									uint32_t variable_costs, target_definition_t *td, const char *prompt)
{
  int rval = attachment_granting_activated_ability(player, card, event, mode, cless, black, blue, green, red, white, variable_costs, td, prompt);
  return rval ? rval : vanilla_aura(player, card, event, preferred_controller);
}

int gain_control_and_attach_as_aura(int player, int card, event_t event, int t_player, int t_card){

	int flag = player != t_player ? 1 : 0;
	if( check_special_flags3(t_player, t_card, SF3_IS_STEALING_AURA) ){
		card_instance_t *instance = get_card_instance(t_player, t_card);
		flag = player != instance->damage_target_player ? 1 : 0;
		int result = gain_control_permanently(player, instance->damage_target_player, instance->damage_target_card);
		if( result > -1 ){
			if( event == EVENT_RESOLVE_SPELL ){
				set_special_flags3(player, card, SF3_IS_STEALING_AURA);
			}
			if( flag ){
				add_state(player, card, STATE_POWER_STRUGGLE);
			}
			else{
				if( check_state(player, card, STATE_POWER_STRUGGLE) ){
					remove_state(player, card, STATE_POWER_STRUGGLE);
				}
			}
			result = gain_control_permanently_no_sound(player, t_player, t_card);
			return attach_aura_to_target(player, card, event, player, result);
		}
	}
	else{
		int result = gain_control_permanently(player, t_player, t_card);
		if( result > -1 ){
			if( event == EVENT_RESOLVE_SPELL ){
				set_special_flags3(player, card, SF3_IS_STEALING_AURA);
			}
			if( flag ){
				add_state(player, card, STATE_POWER_STRUGGLE);
			}
			else{
				if( check_state(player, card, STATE_POWER_STRUGGLE) ){
					remove_state(player, card, STATE_POWER_STRUGGLE);
				}
			}
			return attach_aura_to_target(player, card, event, player, result);
		}
	}

	return 0;
}

static int is_enchanted_by_another_stealing_aura(int player, int card, int orig_aura_player, int orig_aura_card){
	card_instance_t* aura;
	int i, count;
	for( i = 0; i < 2; i++ ){
		for( count = 0; count < active_cards_count[i]; ++count ){
			if( (aura = in_play(i, count)) && is_what(i, count, TYPE_ENCHANTMENT) && has_subtype(i, count, SUBTYPE_AURA) ){
				if( !( i == orig_aura_player && count == orig_aura_card ) ){
					if( aura->damage_target_player == player && aura->damage_target_card == card &&
						check_special_flags3(i, count, SF3_IS_STEALING_AURA)
					  ){
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

void end_of_stealing_aura_effect(int player, int card){
	// Usually called when aura leaves play, but not only (See Frenzied Fugue in Commander 2016)
	card_instance_t *instance = get_card_instance(player, card);
	if( check_state(player, card, STATE_POWER_STRUGGLE) && in_play(instance->damage_target_player, instance->damage_target_card)){
		if( ! check_special_flags3(instance->damage_target_player, instance->damage_target_card, SF3_IS_STEALING_AURA) ){
			if( ! is_enchanted_by_another_stealing_aura(instance->damage_target_player, instance->damage_target_card, player, card) ){
				re_enable_the_most_recent_control_effect_attached_to_me(instance->damage_target_player, instance->damage_target_card);
			}
			gain_control_permanently_no_sound(1-instance->damage_target_player, instance->damage_target_player, instance->damage_target_card);
		}
		else{
			card_instance_t *aura = get_card_instance(instance->damage_target_player, instance->damage_target_card);
			gain_control_permanently_no_sound(1-aura->damage_target_player, aura->damage_target_player, aura->damage_target_card);
			gain_control_permanently_no_sound(1-instance->damage_target_player, instance->damage_target_player, instance->damage_target_card);
		}
	}
}

int generic_stealing_aura(int player, int card, event_t event, target_definition_t *td, const char *prompt){

	if( player < 0 || card < 0 ){
		return 0;
	}

	if( event == EVENT_STATIC_EFFECTS && in_play(player, card) && check_special_flags3(player, card, SF3_IS_STEALING_AURA) ){
		card_instance_t *aura = get_card_instance(player, card);
		if( aura->damage_target_player < 0 || aura->damage_target_card < 0 ||
			!in_play(aura->damage_target_player, aura->damage_target_card) ){
			kill_card(player, card, KILL_STATE_BASED_ACTION);
			return 0;
		}
	}

	if(event == EVENT_RESOLVE_SPELL){
		card_instance_t *instance = get_card_instance(player, card);
		if( valid_target(td) ){
			gain_control_and_attach_as_aura(player, card, event, instance->targets[0].player, instance->targets[0].card);
		}
		else{
			kill_card(player, card, KILL_SACRIFICE);
		}
	}

	if( event == EVENT_CAN_MOVE_AURA || event == EVENT_MOVE_AURA ){
		return targeted_aura(player, card, event, td, prompt);
	}

	if( event == EVENT_RESOLVE_MOVING_AURA ){
		if( !check_special_flags(player, card, SF_MOVE_AURA_LEGAL_TARGET) ){
			td->flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
		}
		if( valid_target(td) ){
			end_of_stealing_aura_effect(player, card);
			card_instance_t *instance = get_card_instance(player, card);
			gain_control_and_attach_as_aura(player, card, event, instance->targets[0].player, instance->targets[0].card);
		}
	}

	leaves_play(player, card, event, 0, 0);

	if( event == EVENT_LEAVES_PLAY_ABILITY && check_special_flags(player, card, SF_CORRECTLY_RESOLVED) ){
		end_of_stealing_aura_effect(player, card);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET | GS_AURA, td, prompt, 1, NULL);
}

static int generic_animating_aura_impl(int player, int card, event_t event, target_definition_t *td, const char *prompt, int pow, int tou, int key, int s_key, int custom_prompt, subtype_t added_subtype){

	if( get_card_instance(player, card)->damage_target_player > -1 && in_play(player, card) && ! is_humiliated(player, card, AL_STATIC) ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		if( affect_me(p, c) ){
			switch( event ){
					case EVENT_ABILITIES:
					{
						event_result |= key;
						special_abilities(p, c, event, s_key, player, card);
						break;
					}
					case EVENT_POWER:
					{
						if( pow > 0 ){
							set_base_pt(pow);
						}
						break;
					}
					case EVENT_TOUGHNESS:
					{
						if( tou > 0 ){
							set_base_pt(tou);
						}
						break;
					}
					case EVENT_CHANGE_TYPE:
					{
						if( ! is_what(-1, event_result, TYPE_CREATURE) ){
							if( instance->dummy3 < 1 ){
								int newtype = create_a_card_type(event_result);
								cards_at_7c7000[newtype]->type |= (cards_data[event_result].type | TYPE_CREATURE);
								if( pow != 0 ){
									cards_at_7c7000[newtype]->power = (pow == -1 ? get_cmc(p, c) : pow);
								}
								if( tou != 0 ){
									cards_at_7c7000[newtype]->toughness = (tou == -1 ? get_cmc(p, c) : tou);
								}
								instance->dummy3 = newtype;
								add_status(p, c, STATUS_ANIMATED);
							}
							event_result = instance->dummy3;
						}
						else{
							remove_status(p, c, STATUS_ANIMATED);
						}
						if( added_subtype > 0 ){
							add_a_subtype(instance->targets[0].player, instance->targets[0].card, added_subtype);
						}
						break;
					}
					case EVENT_RESOLVE_MOVING_AURA:
					{
						target_definition_t *td1;
						td1 = td;
						if( ! check_special_flags(player, card, SF_MOVE_AURA_LEGAL_TARGET) ){
							td1->flags |= TARGET_FLAG_IGNORE_SHROUD | TARGET_FLAG_FROM_AURA;
						}
						if( check_special_flags(player, card, SF_MOVE_AURA_SAME_CONTROLLER) ){
							td1->allowed_controller = instance->damage_target_player;
							td1->preferred_controller = instance->damage_target_player;
						}
						if( check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) || 
							check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P1) )
						{
							td1->required_type = get_type(instance->damage_target_player, instance->damage_target_card);
							td1->who_chooses = check_special_flags3(player, card, SF3_ENCHANTMENT_ALTERATION_P0) ? 0 : 1;
						}
						if( valid_target(td1) ){
							if( attach_aura_to_target(player, card, event, instance->targets[0].player, instance->targets[0].card) ){
								instance->dummy3 = 0;
							}
						}
						return 0; //Or it will fall through the default "targeted_aura"
					}
					default:
						break;
			}
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(td) ){
			card_instance_t *instance = get_card_instance(player, card);
			if( !attach_aura_to_target(player, card, event, instance->targets[0].player, instance->targets[0].card) ){
				kill_card(player, card, KILL_STATE_BASED_ACTION);
			}
		}
		else{
			kill_card(player, card, KILL_STATE_BASED_ACTION);
		}
		return 0;
	}

	if( custom_prompt ){
		return targeted_aura_custom_prompt(player, card, event, td, prompt);
	}
	return targeted_aura(player, card, event, td, prompt);
}

int generic_animating_aura(int player, int card, event_t event, target_definition_t *td, const char *prompt, int pow, int tou, int key, int s_key){
	return generic_animating_aura_impl(player, card, event, td, prompt, pow, tou, key, s_key, 0, 0);
}

int generic_animating_aura_custom_prompt(int player, int card, event_t event, target_definition_t *td, const char *prompt, int pow, int tou, int key, int s_key){
	return generic_animating_aura_impl(player, card, event, td, prompt, pow, tou, key, s_key, 1, 0);
}

int generic_animating_aura_with_added_subtype(int player, int card, event_t event, target_definition_t *td, const char *prompt, int pow, int tou, int key, int s_key, subtype_t subtype){
	return generic_animating_aura_impl(player, card, event, td, prompt, pow, tou, key, s_key, 1, subtype);
}

static int when_enchanted_permanent_dies_return_aura_to_hand_legacy(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	if( resolve_gfp_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY) ){
		seek_grave_for_id_to_reanimate(player, card, instance->targets[0].player, cards_data[instance->targets[0].card].id, REANIMATE_RETURN_TO_HAND);
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

void when_enchanted_permanent_dies_return_aura_to_hand(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	if( in_play(player, card) && instance->damage_target_player != - 1 ){
		int t_player = instance->damage_target_player;
		int t_card = instance->damage_target_card;

		if( event == EVENT_GRAVEYARD_FROM_PLAY ){
			if( affect_me(t_player, t_card) && in_play(t_player, t_card) ){
				card_instance_t *land = get_card_instance(t_player, t_card);
				if( land->kill_code > 0 && land->kill_code < KILL_EXILE ){
					set_special_flags3(player, card, SF3_ENCHANTED_PERMANENT_DYING);
				}
			}
			if( affect_me(player, card) && in_play(player, card) ){
				if( instance->kill_code > 0 && instance->kill_code < KILL_EXILE ){
					if( check_special_flags3(player, card, SF3_ENCHANTED_PERMANENT_DYING) ){
						int legacy = create_legacy_effect(player, card, &when_enchanted_permanent_dies_return_aura_to_hand_legacy);
						get_card_instance(player, legacy)->targets[0].player = get_owner(player, card);
						get_card_instance(player, legacy)->targets[0].card = get_original_internal_card_id(player, card);
						get_card_instance(player, legacy)->targets[11].player = 66;
					}
				}
			}
		}
	}
}

void cannot_be_enchanted_granted(int granting_player, int granting_card, event_t event, int t_player, int t_card){
	if( granting_player == -1 )
	misc_protection(t_player, t_card, event);
	else
		special_abilities2(t_player, t_card, event, SP_KEYWORD2_GRANTED_PROT_MISC);
	if( event == EVENT_PROT_MISC && affect_me(t_player, t_card) &&
			(BYTE3(event_result) == IPF_ATTACH_AURA || (BYTE3(event_result) == IPF_TARGET && has_subtype(attacking_card_controller, attacking_card, SUBTYPE_AURA))) &&
			(granting_player == -1 || !(attacking_card_controller == granting_player && attacking_card == granting_card)) )
		event_result |= 1;
}

void cannot_be_enchanted(int player, int card, event_t event){
	cannot_be_enchanted_granted(-1, -1, event, player, card);
}

int enchant_player(int player, int card, event_t event, target_definition_t *td){

	card_instance_t *instance = get_card_instance(player, card);
	td->flags |= TARGET_FLAG_FROM_AURA;

	if( event == EVENT_SHOULD_AI_PLAY ){
		return should_ai_play(player, card);
	}

	if( event == EVENT_CAN_CAST ){
		return can_target(td);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if( ! check_special_flags(player, card, SF_TARGETS_ALREADY_SET) ){
			load_text(0, "TARGET_PLAYER");
			int result = select_target(td->player, td->card, td, text_lines[0], NULL);
			if( ! result ){
				spell_fizzled = 1;
			}
		}
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( ! valid_target(td) ){
			kill_card(player, card, KILL_SACRIFICE);
		}
		else{
			instance->targets[4] = instance->targets[0];
			instance->damage_target_player = instance->targets[0].player;
		}
	}

	return 0;
}
