#include "manalink.h"
#include "../restricted_mana.h"
#include "../zone_actions.h"
#include "../base_characteristics.h"
static int get_updated_casting_cost_with_cost_mod(int player, int card, int iid, event_t event, int cless, int cost_mod);
static void disable_legend_rule_impl(int t_player);
static int create_targetted_legacy_effect_replace(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card);
#include "../damage_prevention.h"
#include "magic/src/duel_host.h"
#include <limits.h>

int can_pay_life_impl(int player, int amount, int flags);

/* Shared helper declarations. */
static card_instance_t *find_obliviation_legacy(int player, int card, int *out_player,
                                                int *out_card, int *out_iid, int *out_owner);
int is_what(int player, int card, int test_type);
int is_token(int player, int card);
int get_special_flags(int player, int card, int type_of_special_flag);
int check_special_flags(int player, int card, int value);
int check_special_flags2(int player, int card, int value);
int check_special_flags3(int player, int card, int value);
void set_special_flags(int player, int card, int value);
void set_special_flags2(int player, int card, int value);
void set_special_flags3(int player, int card, int value);
void remove_special_flags(int player, int card, int value);
void remove_special_flags2(int player, int card, int value);
void remove_special_flags3(int player, int card, int value);
int get_special_flags_by_instance(card_instance_t *instance);
int get_special_flags2_by_instance(card_instance_t *instance);
int get_special_flags3_by_instance(card_instance_t *instance);
int pump_ability_until_eot(int player, int card, int t_player, int t_card, int power,
                                int toughness, int ability, int sp_ability);
int resolve_gfp_ability(int player, int card, event_t event, resolve_trigger_t trig_mode);
void gain_life(int player, int amount);
int has_mana_multi_a(int player, int colorless, int black, int blue, int green, int red,
                          int white);
int has_mana_multi(int player, int colorless, int black, int blue, int green, int red,
                        int white);
int get_global_color_hack(int player);
int get_color(int player, int card);
int get_color_by_internal_id_no_hack(int internal_id);
int get_color_by_internal_id(int player, int internal_id);
int get_color_real_or_iid(int player_or_owner, int player_or_negone, int card_or_iid);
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
int get_deck_color(int player, int whose_deck);
int choose_a_color(int player, int ai_choice);
int choose_a_color_from(int player, int ai_choice, color_test_t available_colors);
int select_a_color(int player);
int is_planeswalker(int player, int card);
type_t get_type_with_iid(int player, int card, int iid);
type_t get_type(int player, int card);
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
void untap_card_no_event(int player, int card);
int is_creature_dead(void);
int has_dead_creature(int player);
card_instance_t *has_activation_on_stack(int player, int card);
int is_basic_land_by_id(int id);
int is_basic_land(int player, int card);
int is_mana_producer_land(int player, int card);
int no_combat_damage_this_turn(int player, int card, event_t event);
void negate_combat_damage_this_turn(int player, int card, int t_player, int t_card,
                                         int alternate_legacy_text_number);
int my_damage_cannot_be_prevented(int player, int card, event_t event);
int prevent_damage(int damage_player, int damage_card_index, int amount);
void prevent_the_next_n_damage(int player, int card, int t_player, int t_card, int amount,
                                    prevent_t flags, int redir_to_player, int redir_to_card);
int fog_special2(int player, int card, int t_player, fog_special_flags_t flags, int param);
int fog_special(int player, int card, int t_player, int flags);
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
int prevent_damage_until_eot(int player, int card, int t_player, int t_card, int maximum);
void raw_counter_activated_ability(int tgt_player, int tgt_card);
int charge_mana_hybrid_while_resolving(int player, int card, event_t event, int amt_colored,
                                            color_t first_color, color_t second_color,
                                            int amt_colorless);
int get_hacked_color(int player, int card, int color);
int get_sleighted_color(int player, int card, int color);
int get_colors_to_sleight_from_text(int csvid);
int get_hacked_subtype(int player, int card, int orig_subtype);
int get_sleighted_protection(int player, int card, int orig_prot);
int legacy_change_color(int player, int card, event_t event);
static int get_colors_to_hack_from_type_text(int csvid);
static int get_colors_to_hack_from_rules_text(int csvid);
const char *get_card_name_by_instance(card_instance_t *instance);
const char *get_card_or_subtype_name(int subtype_or_csvid);
static int subtype_name_legacy(int player, int card, event_t event);
static int legacy_name_with_rfg_check(int player, int card, event_t event);
int get_card_name(int player, int card);
int has_same_name(int player, int card, int player2, int card2);
int count_permanents_by_name(int player, type_t type, int csvid);
void ai_modifier_for_land_untappers(int player, int card, int target_pos);
void ai_modifier_for_haste_granting_effects(int player, int card);
void ai_modifier_twiddle(int player, int card, int tgtnum);
int choosing_to_untap(int player, int card, event_t event);
void remove_from_combat(int player, int card);
int is_artifact_creature_by_internal_id(int iid, intptr_t unused1, int unused2, int unused3);
void land_animation(int player, int card);
void true_transform(int player, int card);
int create_legacy_name_with_rfg_check(int player, int card, int owner, int iid);
int create_subtype_name_legacy(int player, int card, int subtype);
int create_card_name_legacy(int player, int card, int id);
int create_hardcoded_subtype_name_legacy(int player, int card, int subtype);
void default_pump_ability_definition(int player, int card, pump_ability_t *pump, int pow,
                                          int tou, int key, int skey);
int pump_ability(int player, int card, int t_player, int t_card, pump_ability_t *pump);
void pump_ability_by_test(int player, int card, int t_player, pump_ability_t *pump,
                               test_definition_t *this_test);
static int pump_ability_until_eot_with_precomputed_sleight_hack_suppress(
    int player, int card, int t_player, int t_card, pump_ability_t *pump);
int legacy_effect_pump_ability_until_eot(int player, int card, event_t event);
static void sp_ability_trigger_impl(int controller_of_trigger, event_t event, int trigger_mode,
                                         type_t type, test_definition_t *test,
                                         int triggering_player, int triggering_card,
                                         int allow_copies);
void sp_ability_trigger(int controller_of_trigger, event_t event, int trigger_mode,
                             type_t type, test_definition_t *test, int triggering_player,
                             int triggering_card);
int can_counter_triggered_ability(int player, int card, event_t event,
                                       target_definition_t *td);
int test_leaves_play(int triggering_player, int triggering_card, event_t event, int controller,
                          test_definition_t *test, int can_be_suppressed,
                          int can_be_duplicated);
int test_leaves_play_mode(int triggering_player, int triggering_card, event_t event,
                               int controller, resolve_trigger_t mode, test_definition_t *test,
                               int can_be_suppressed, int can_be_duplicated);
void etb_ability_global(int controller_of_trigger, event_t event, int trigger_mode,
                             type_t type, test_definition_t *test, int triggering_player,
                             int triggering_card);
static int new_specific_cip_impl(int controller_of_trigger, event_t event, int trigger_mode,
                                      type_t type, test_definition_t *test,
                                      int triggering_player, int triggering_card);
int new_specific_cip_global(int player, event_t event, int trigger_mode, type_t type,
                                 test_definition_t *this_test, int triggering_player,
                                 int triggering_card);
int new_specific_cip(int player, int card, event_t event, int t_player, int trigger_mode,
                          test_definition_t *this_test);
int new_card_from_list(int player, int mode, test_definition_t *test);
void haste_and_sacrifice_token_at_end_of_next_turn(token_generation_t *token, int beast,
                                                        int number);
void haste_and_remove_token_at_end_of_next_turn(token_generation_t *token, int beast,
                                                     int number);
int reveal_cards_from_your_hand(int player, int card, test_definition_t *this_test);
void mana_into_string(int cless, int black, int blue, int green, int red, int white,
                           test_definition_t *this_test);
int ai_name_a_random_csvid(int player, int card, int t_player, type_t type,
                                test_definition_t *test);
int name_a_card(int player, int ai_player, test_definition_t *test, int mode);
int select_permanent_to_disable(int player, int card, target_definition_t *td,
                                     const char *prompt, test_definition_t *test);
int counterspell_validate(int player, int card, target_definition_t *td, int target_num);
int counterspell(int player, int card, event_t event, target_definition_t *td,
                      int target_num);
void untap_lands(int player, int card, int num_lands);
int charge_mana_multi(int player, int colorless, int black, int blue, int green, int red,
                           int white);
int charge_mana_multi_a(int player, int colorless, int black, int blue, int green, int red,
                             int white, int artifact);
int has_mana_for_activated_ability(int player, int card, int cless, int black, int blue,
                                        int green, int red, int white);
int charge_mana_for_activated_ability(int player, int card, int cless, int black, int blue,
                                           int green, int red, int white);
int charge_mana_for_activated_ability_while_resolving(int player, int card, event_t event,
                                                           int colorless, int black, int blue,
                                                           int green, int red, int white);
int get_cost_mod_for_activated_abilities(int player, int card, int orig_cost, int black,
                                              int blue, int green, int red, int white);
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
int charge_mana_for_multi_x(int player, int color, int num_x);
int charge_mana_for_double_x(int player, int color);
int get_sleighted_color_test(int player, int card, int orig_color_test);
void etb_ability(int player, int card, event_t event, resolve_trigger_t trigger_mode);
void get_sleighted_hacked_suppressed_ability(int player, int card, int t_player,
                                                  int *p_ability, int *p_sp_ability);
int pump_ability_until_eot_no_repeat(int player, int card, int t_player, int t_card,
                                          int ability, int sp_ability);
int generic_activated_ability(int player, int card, event_t event, int mode, int cless,
                                   int black, int blue, int green, int red, int white,
                                   uint32_t variable_costs, target_definition_t *td,
                                   const char *prompt);
int granted_generic_activated_ability(int granting_player, int granting_card,
                                           int granted_to_player, int granted_to_card,
                                           event_t event, int mode, int cless, int black, int blue,
                                           int green, int red, int white, uint32_t variable_costs,
                                           target_definition_t *td, const char *prompt);
int attachment_granting_activated_ability(int player, int card, event_t event, int mode,
                                               int cless, int black, int blue, int green, int red,
                                               int white, uint32_t variable_costs,
                                               target_definition_t *td, const char *prompt);
int pump_until_eot(int player, int card, int t_player, int t_card, int power, int toughness);
int upkeep_trigger_mode_impl(int player, int card, event_t event,
                                  resolve_trigger_t trigger_mode, int no_check);
void count_for_gfp_ability_and_store_values(int player, int card, int event, int t_player,
                                                 int type, test_definition_t *this_test,
                                                 int mode, int storage_location);
int reveal_card_until_you_reveal_test(int player, int t_player, test_definition_t *test,
                                           int flags);
void cloning_and_verify_legend(int player, int card, int t_player, int t_card);
void ai_mod_for_untap_effects(int player, int card, int target_pos, int total_mana_spent);
int pump_until_eot_merge_previous(int player, int card, int t_player, int t_card, int power,
                                       int toughness);
int pump_subtype_until_eot(int player, int card, int t_player, int subtype, int power,
                                int toughness, int ability, int sp_ability);
void pump_creatures_until_eot(int player, int card, int t_player,
                                   int alternate_legacy_text_number, int power, int toughness,
                                   int ability, int sp_ability, test_definition_t *this_test);
void count_for_gfp_ability(int player, int card, int event, int t_player, int type,
                                test_definition_t *this_test);
int trigger_gain_life(int player, int card, event_t event, int who_gains,
                           resolve_trigger_t trigger_mode);
int lose_life(int player, int amount);
int cast_counter_activated_ability(int player, int card, int target_pos);
int validate_counter_activated_ability(int player, int card, target_definition_t *td,
                                            int target_pos);
int resolve_counter_activated_ability(int player, int card, target_definition_t *td,
                                           int target_pos);
int can_counter_activated_ability(int player, int card, event_t event,
                                       target_definition_t *td);
int can_block_additional_until_eot(int player, int card, int t_player, int t_card,
                                        int num_additional);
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
int cannot_attack(int player, int card, event_t event);
void pump_creatures_until_eot_merge_pt(int player, int card, int t_player, int power,
                                            int toughness, test_definition_t *this_test);
void pump_creatures_until_eot_merge_pt_alternate_legacy_text(int player, int card,
                                                                  int t_player, int power,
                                                                  int toughness,
                                                                  test_definition_t *this_test,
                                                                  int alt_text_number);
void remove_summoning_sickness(int player, int card);
void twiddle(int player, int card, int tgtnum);
void ai_mod_for_tap_effects(int player, int card, int target_pos);
void ai_modifier_for_targeted_card_drawing(int player, int card, int target_pos,
                                                int cards_to_draw);
void ai_modifier_for_act_of_treason(int player, int card);
static int effect_pump_until_eot(int player, int card, event_t event);
static int reanimate_permanent_impl(int player, int card, int target_graveyard, int selected,
                                  reanimate_mode_t action, counter_t counter_type,
                                  CardFunction effect_fn, ReanimationBeforeEtb before_etb);
int new_reanimate_all(int player, int card, int targ_player, test_definition_t *this_test,
                           reanimate_mode_t action);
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
const char *get_sleighted_color_text2(int player, int card, const char *fmt,
                                           int orig_color_t_1, int orig_color_t_2);
const char *get_sleighted_color_text(int player, int card, const char *fmt, int orig_color_t);
const char *get_card_name_by_id(int csvid);
int generic_spell(int player, int card, event_t event, int flags, target_definition_t *td,
                       const char *prompt, int max_targets, test_definition_t *this_test);
int specific_cip(int player, int card, event_t event, int t_player, int trigger_mode, int type,
                      int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4,
                      int cc, int flag5);
static int haste_and_kill_at_eot(int player, int card, event_t event, int kill_mode);
int haste_and_remove_eot(int player, int card, event_t event);
int haste_and_sacrifice_eot(int player, int card, event_t event);
static int generic_haste_and_kill_at_eot_legacy(int player, int card, event_t event);
int haste_and_remove_at_beginning_of_next_end_step(int player, int card, int t_player,
                                                        int t_card, int kill_mode);
static int haste_and_exile_your_upkeep(int player, int card, event_t event);
int effect_unearth(int player, int card, event_t event);
void ereboss_titan_effect(int player);
int aot_like_spell(int player, int card, event_t event, target_definition_t *td,
                        const char *msg, int additional_flags);
void global_type_change(int player, int card, event_t event, int t_player, int added_type,
                             test_definition_t *this_test, int pow, int tou, int key,
                             int subtype, int clr);
void type_uncounterable(int player, int card, event_t event, int t_player, int type,
                             test_definition_t *this_test);
int type_change_legacy(int player, int card, event_t event);
int turn_into_artifact(int player, int card, int t_player, int t_card, int mode);
int turn_into_creature(int player, int card, int t_player, int t_card, int mode, int pow,
                            int tou);
int artifact_animation(int player, int card, int t_player, int t_card, int mode, int pow,
                            int tou, int abilities, int sp_abilities);
static int global_type_animation_legacy(int player, int card, event_t event);
int real_land_animation2(int player, int card, int t_player, int t_card, int mode, int pow,
                              int tou, int key, int s_key, int clr);
int land_animation2(int player, int card, int t_player, int t_card, int mode, int pow, int tou,
                         int key, int s_key, int clr, test_definition_t *this_test);
int card_generic_animated_land(int player, int card, event_t event);
int manland_shared(int player, int card, event_t event, int colorless, int black, int blue,
                        int green, int red, int white);
int manland_animated(int player, int card, event_t event, int colorless, int black, int blue,
                          int green, int red, int white);
int manland_normal(int player, int card, event_t event, int colorless, int black, int blue,
                        int green, int red, int white);
void cloning(int player, int card, int t_player, int t_card);
int enters_the_battlefield_as_copy_of_any_creature(int player, int card, event_t event);
int shapeshift_target(int src_player, int src_card, int t_player, int t_card,
                           int turn_into_player, int turn_into_card, int mode);
int real_shapeshift_target(int src_player, int src_card, int t_player, int t_card,
                                int turn_into_player, int turn_into_card, int mode);
static int shapeshift_target_effect(int player, int card, event_t event);
void shapeshift_all(int src_player, int src_card, int t_player, test_definition_t *test,
                         int turn_into_player, int turn_into_card, int mode);
void untap_only_1_permanent_per_upkeep(int player, int card, event_t event, int t_player,
                                            int type);
void untap_permanents_during_opponents_untap(int player, int card, type_t types,
                                                  int *where_to_store);
void choose_to_untap(int player, int card, event_t event);
void activated_abilities_disabler_enters_bf(int player, int card, int action);
int activated_abilities_disabler(int player, int card, event_t event, int action);
static const char *has_activated_ability(int who_chooses, int player, int card, int unused_source_player, int unused_source_card);
int tutor_card_with_the_same_name(int player, int card, int who_tutors, int t_player,
                                       int tutor_from, int tutor_to, int must_tutor);
void lose_the_game(int player);
void cannot_lose_the_game(int player, int card, event_t event, int who_cant_lose);
void cannot_lose_the_game_for_having_less_than_0_life(int player, int card, event_t event,
                                                           int who_cant_lose);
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
const char *get_hacked_land_text(int player, int card, const char *fmt, ...);
int effect_this_dies(int player, int card, event_t event);
int vanilla_creature_pumper(int player, int card, event_t event, int req_cless, int req_black,
                                 int req_blue, int req_green, int req_red, int req_white, int flags,
                                 int pow, int tou, int key, int s_key, target_definition_t *td);
int generic_shade_amt_can_pump(int player, int card, int pump, int life_to_pay, int cless,
                                    int black, int blue, int green, int red, int white, int limit);
int when_attacks_pump_self(int player, int card, event_t event, int power, int toughness);
int can_lose_the_game(int player);
static int fx_permanents_destroyed_this_way_accumulate(int player, int card, event_t event);
card_instance_t *legacy_permanents_destroyed_this_way_accumulate(
    int src_player, int src_card, card_instance_t *previous_effect, int tgt_player, int tgt_card);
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
int color_to_color_test(int color);
void damage_creature_and_all_the_others_with_the_same_name(int player, int card, int t_player,
                                                                int t_card, int dmg);
int alternate_legacy_text(int textnum, int player, int legacycard);
static int get_pt_for_creature_with_variable_pt(int player, int iid, event_t event);
static int split_cards_cmc_table_by_id(int csvid, int half_played);
static int prevent_all_damage_dealt_by_target_legacy(int player, int card, event_t event);
int damage_cannot_be_prevented_until_eot_legacy(int player, int card, event_t event);
int no_damage_this_turn(int player, int card, event_t event);
static int prevent_all_damage_to_target_legacy(int player, int card, event_t event);
int fog_effect_legacy(int player, int card, event_t event);
static int effect_prevent_the_next_n_damage(int player, int card, event_t event);
int prevent_damage_until_eot_legacy(int player, int card, event_t event);
int equipment_granting_activated_ability(int player, int card, event_t event,
                                              const char *dialog_option, int equip_cost, int mode,
                                              int cless, int black, int blue, int green, int red,
                                              int white, uint32_t variable_costs,
                                              target_definition_t *td, const char *prompt);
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
static void count_for_gfp_ability_and_store_values_impl(int player, int card, int event,
                                                             int t_player, int type,
                                                             test_definition_t *this_test,
                                                             CardPairFunction extra_check, int mode,
                                                             int storage_location);
void count_for_gfp_ability_and_store_values_extra(int player, int card, int event,
                                                       int t_player, int type,
                                                       CardPairFunction extra_check, int mode,
                                                       int storage_location);
int enters_the_battlefield_as_copy_of_any(int player, int card, event_t event,
                                               target_definition_t *td, const char *prompt);
static const char *has_mana_to_cast_target(int who_chooses, int player, int card,
                                         int targeting_player, int targeting_card);
int can_play_cards_as_though_they_had_flash(int player, int card, event_t event,
                                                 target_definition_t *td, const char *prompt,
                                                 int literal);
static int discard_card_by_int_id(int player, int int_crd_id, int effect,
                                     test_definition_t *this_test, int source_of_effect);
int new_effect_coercion(ec_definition_t *this_definition, test_definition_t *this_test);
int exile_top_x_card_you_may_play_them(int player, int card, int howmany,
                                            test_definition_t *test, int t_player,
                                            mpcfe_mode_t flags);
char *type_text(char *buf, int maxlen, type_t type, type_text_t flags);
static void cannot_lose_the_game_impl(int player, int card, event_t event, int who_cant_lose,
                                       int for_life, int for_poison, int for_draw_on_empty_deck);
int beginning_of_combat(int player, int card, event_t event, int aff_player);
static int this_dies_trigger_impl(int player, int card, event_t event,
                                       resolve_trigger_t trigger_mode, int who_gets_trigger,
                                       int attached, int required_kill_code);
int lobotomy_effect(int player, int t_player, int csvid, int max, int flags);
void replace_all_instances_of_one_color_word_with_another(int player, int card, int t_player,
                                                               int t_card);
void replace_all_instances_of_one_basic_land_type_word_with_another(int player, int card,
                                                                         int t_player, int t_card);
int other_leaves_play(int triggering_player, int triggering_card, int t_player, int t_card,
                           event_t event, int can_be_suppressed, int can_be_duplicated);
int leaves_play(int player, int card, event_t event, int can_be_suppressed,
                     int can_be_duplicated);

#include <windows.h>

/* Private callback used by the deflection helpers below. */
static const char* has_only_1_target_and_could_legally_change_target(int who_chooses, int player, int card, int source_player, int source_card);

int discard_controller = 0;

unsigned int num_bits_set(unsigned int v){
  // From Bit Twiddling Hacks, http://graphics.stanford.edu/~seander/bithacks.html#CountBitsSetParallel
  v = v - ((v >> 1) & 0x55555555);                              // reuse input as temporary
  v = (v & 0x33333333) + ((v >> 2) & 0x33333333);               // temp
  return (((v + (v >> 4)) & 0xF0F0F0F) * 0x1010101) >> 24;      // count
}

// Allows use of memset() into an address we know is large enough, but the compiler thinks isn't.
void memset_suppress_size_warning(void* addr, int val, size_t sz)
{
	memset(addr, val, sz);
}

// Allows use of memcpy() into an address we know is large enough, but the compiler thinks isn't.
void memcpy_suppress_size_warning(void* dest, const void* src, size_t sz)
{
	memcpy(dest, src, sz);
}

int get_attack_power(int player, int card){
	card_instance_t* inst;
	int i;
	for(i=0; i<2; i++){
		int count;
		for( count = 0; count < active_cards_count[i]; ++count ){
				if( (inst = in_play(i, count)) ){
					switch(cards_data[inst->internal_card_id].id){
						case CARD_ID_ARCADES_THE_STRATEGIST:
							if(!check_for_ability(player, card, KEYWORD_DEFENDER))
								break;
							// else fall through
						case CARD_ID_ASSAULT_FORMATION:
						case CARD_ID_HIGH_ALERT:
						case CARD_ID_THE_GREAT_FOREST:
						case CARD_ID_CONSPIRACY_WEIGHT_ADVANTAGE:
						case CARD_ID_HUATLI_THE_SUNS_HEART:
							if(i != player){
								break;
							}
							// else fall through
						case CARD_ID_DORAN_THE_SIEGE_TOWER:
							if(!(is_humiliated(i, count, AL_STATIC))){
								return get_toughness(player, card);
							}
							break;
					}
				}
		}
	}
	return get_power(player, card);
}

int get_discard_controller(void){
	return discard_controller;
}

void set_discard_flag(int player, int card){
	raw_set_poison(HUMAN, 3);
   // raw_set_poison(AI, 1+card);
   // life[AI] = 20+event;
   life[AI] = reason_for_trigger_controller;
   life[HUMAN] = card_on_stack_controller;
	discard_controller = player;
	return;
}

int duh_mode(int player){
	return IS_AI(player) || get_setting(SETTING_DUH_MODE);
}

int dealt_damage_to_player(int player, int card, int parent_player, int parent_card, int event){
	//card_instance_t *instance = get_card_instance(player, card);
	if( event == EVENT_DEAL_DAMAGE ){
		card_instance_t *damage= get_card_instance( affected_card_controller, affected_card);
		card_instance_t *parent_instance = get_card_instance(parent_player, parent_card);
		if( damage->internal_card_id == damage_card ){
			if( damage->damage_target_card == -1 && damage->damage_source_player == player ){
				if(  damage->damage_source_card == card && damage->info_slot > 0 ){
					parent_instance->targets[16].player = damage->info_slot;
				}
			}
		}
	}

	card_instance_t *parent_instance = get_card_instance(parent_player, parent_card);
	if( trigger_condition == TRIGGER_DEAL_DAMAGE && affect_me(parent_player, parent_card) &&
		reason_for_trigger_controller == parent_player && parent_instance->targets[16].player > 0 ){
		if(event == EVENT_TRIGGER){
			event_result |= 2;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				parent_instance->targets[16].player = 0;
				return 1;
		}
	}
	return 0;
}

int has_combat_damage_been_inflicted_to_opponent(int player, int card, event_t event){
	return damage_dealt_by_me(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE|DDBM_MUST_DAMAGE_OPPONENT);
}

int has_combat_damage_been_inflicted_to_a_player(int player, int card, event_t event){
	return damage_dealt_by_me(player, card, event, DDBM_MUST_BE_COMBAT_DAMAGE|DDBM_MUST_DAMAGE_PLAYER);
}

int deathtouch_until_eot(int player, int card, event_t event){

	if (event == EVENT_ABILITIES){
		card_instance_t *instance = get_card_instance( player, card );
		deathtouch(instance->targets[0].player, instance->targets[0].card, event);
	}

	if( eot_trigger(player, card, event) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int get_sum(int player, type_t type){
	int p = player;
	int count = 0;
	int sum = 0;
	while (count < active_cards_count[p]){
		if (in_play(p, count) && is_what(p, count, type)){
			sum += count;	// This doesn't do what you probably think it does.
		}
		count++;
	}
	return sum;
}

int get_hand_sum(int player, type_t type){
	int p = player;
	int count = 0;
	int sum = 0;
	while (count < active_cards_count[p]){
		if (in_hand(p, count) && is_what(p, count, type)){
			sum += count;	// This doesn't do what you probably think it does.
		}
		count++;
	}
	return sum;
}

static int id_updater_for_reveal_top_card_legacy(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	if( instance->damage_target_player > -1 ){
		card_instance_t *leg = get_card_instance(instance->damage_target_player, instance->damage_target_card);
		if( leg->damage_target_player > -1 ){
			int* deck = deck_ptr[leg->damage_target_player];
			if( deck[0] != -1 ){
				leg->info_slot = -cards_data[deck[0]].id-1;
			}
		}
	}
	return 0;
}

int reveal_top_card(int player, int card, event_t event){

	if( event == EVENT_RESOLVE_SPELL ){
		int* deck = deck_ptr[player];
		if( deck[0] != -1 ){
			card_data_t* card_d = &cards_data[ deck[0] ];
			int legacy = create_card_name_legacy(player, card, card_d->id );
			int leg2 = create_targetted_legacy_effect(player, card, &id_updater_for_reveal_top_card_legacy, player, legacy);
			add_status(player, leg2, STATUS_INVISIBLE_FX);
		}
	}

	return 0;
}

int reveal_top_card_both_player(int player, int card, event_t event){

  card_instance_t *instance = get_card_instance(player, card);
  int p;

  if (event == EVENT_RESOLVE_SPELL)
	for (p = 0; p <= 1; ++p)
	  {
		instance->targets[p].player = player;
		if (deck_ptr[p][0] == -1)
		  instance->targets[p].card = -1;
		else
		  instance->targets[p].card = create_card_name_legacy(player, card, cards_data[deck_ptr[p][0]].id);
	  }

  if (affect_me(player, card) && instance->targets[0].player >= 0)
	{
	  for (p = 0; p <= 1; ++p)
		if (instance->targets[p].card == -1)
		  {
			if (deck_ptr[p][0] != -1)	// was empty, now has a card
			instance->targets[p].card = create_card_name_legacy(instance->targets[p].player, card, cards_data[deck_ptr[p][0]].id);
		  }
		else
		  {
			if (deck_ptr[p][0] == -1)	// had a card, now empty
			  {
				kill_card(instance->targets[p].player, instance->targets[p].card, KILL_EXILE);
				instance->targets[p].card = -1;
			  }
			else	// had a card, still does
			  {
				card_instance_t* legacy = get_card_instance(instance->targets[p].player, instance->targets[p].card);
				int csvid = cards_data[deck_ptr[p][0]].id;
				legacy->info_slot = -csvid - 1;	// update csvid if it's different
			  }
		  }
	}

	return 0;
}

int get_random_card(void){
	int i;
	int crd = -1;
	for(i=0; i<100; i++){
		crd+=100*internal_rand(16);
	}
	if( crd > (available_slots-1) ){
		crd -= (available_slots-1);
	}

	if( is_valid_card(crd) ){
		return crd;
	}
	else{
		while(1){
			crd++;
			if( is_valid_card(crd) ){
				return crd;
			}
		}
	}
	return -1;
}

// Can a card with this iid be played (other than mana cost and timing restrictions)?
int can_legally_play_iid(int player, int internal_card_id)
{
  card_data_t* card_d = &cards_data[internal_card_id];

  // Lands can only be played once per turn, and only during your turn.
  if ((card_d->type & TYPE_LAND)
	  && ((land_can_be_played & LCBP_LAND_HAS_BEEN_PLAYED) || (current_turn != player)))
	return 0;

  // Instants, interrupts, sorceries, and enchantments (including permanents with flash and planeswalkers) must return true from EVENT_CAN_CAST.
  if (card_d->type & (TYPE_INSTANT | TYPE_INTERRUPT | TYPE_SORCERY | TYPE_ENCHANTMENT))	// deliberately not is_what(), so flash cards returning 99 are correct
	{
	  /* Calling code pointers directly is DANGEROUS; exe and especially asm cards make assumptions about what's in each register.  One of the things needed is
	   * a valid card instance, so we have to create a card.  Besides, it's needed so targeting works right; and some especially misbehaving C cards set values
	   * on the card during EVENT_CAN_CAST. */
	  int card_added = add_card_to_hand(player, internal_card_id);
	  card_instance_t* instance = get_card_instance(player, card_added);
	  instance->state |= STATE_INVISIBLE;	--hand_count[player];
	  set_special_flags(player, card_added, SF_PLAYED_FOR_FREE);	// setting this for the sake of split cards
	  int rval = call_card_fn(card_d->code_pointer, instance, player, card_added, EVENT_CAN_CAST);
	  obliterate_card_and_recycle(player, card_added);
	  return rval;
	}

  // A (non-flash) creature, artifact, or land (when one hasn't been played, and it's your turn).
  return 1;
}

// Can a card with this iid be played (other than mana cost)?
int can_legally_play_iid_now(int player, int internal_card_id, event_t event)
{
  if ((cards_data[internal_card_id].type & (TYPE_INSTANT | TYPE_INTERRUPT))	// deliberately not is_what(), to include permanents with flash
	  || can_sorcery_be_played(player, event))
	return can_legally_play_iid(player, internal_card_id);
  else
	return 0;
}

// Can a card with this csvid be played (other than mana cost and timing restrictions)?
int can_legally_play_csvid(int player, int csvid)
{
  return can_legally_play_iid(player, get_internal_card_id_from_csv_id(csvid));
}

// Can a card with this csvid be played (other than mana cost)?
int can_legally_play_csvid_now(int player, int csvid, event_t event)
{
  return can_legally_play_iid_now(player, get_internal_card_id_from_csv_id(csvid), event);
}

int can_legally_play_card_in_hand(int player, int card)
{
  card_data_t* card_d = &cards_data[get_card_instance(player, card)->internal_card_id];

  // Lands can only be played once per turn, and only during your turn.
  if ((card_d->type & TYPE_LAND)
	  && ((land_can_be_played & LCBP_LAND_HAS_BEEN_PLAYED) || (current_turn != player)))
	return 0;

  // Instants, interrupts, sorceries, and enchantments (including permanents with flash and planeswalkers) must return true from EVENT_CAN_CAST.
  if (card_d->type & (TYPE_INSTANT | TYPE_INTERRUPT | TYPE_SORCERY | TYPE_ENCHANTMENT))	// deliberately not is_what(), so flash cards returning 99 are correct
	{
		return call_card_function(player, card, EVENT_CAN_CAST);
	}

  // A (non-flash) creature, artifact, or land (when one hasn't been played, and it's your turn).
  return 1;
}

static int is_aura(int player, int card ){
	if( has_subtype(player, card, SUBTYPE_AURA) ){
		return 1;
	}
	return 0;
}

/* Exiles {t_player,t_card} and then returns it to the battlefield under its owner's control.  If before_etb is non-null, call that function with the card just
 * before it re-enters the battlefield. */
void blink_effect(int t_player, int t_card, void (*before_etb)(int player, int card))
{
	if( in_play(t_player, t_card) ){
		int token = is_token(t_player, t_card);
		int iid = get_original_internal_card_id(t_player, t_card);
		int owner = get_owner(t_player, t_card);
		int csvid = cards_data[iid].id, csvids[2] = {-1, -1}, meld;
		if( (meld = IS_MELDED(csvid)) ){
			unmeld(csvid, &csvids[0], &csvids[1]);
			iid = get_internal_card_id_from_csv_id(csvids[0]);
		}
		kill_card(t_player, t_card, KILL_EXILE);
		if( ! token && is_what(-1, iid, TYPE_PERMANENT) ){
			again:;
			int card_added = add_card_to_hand(owner, iid);
			int good = 1;
			if( is_aura(owner, card_added) ){
				good = call_card_function(owner, card_added, EVENT_CAN_CAST);
				if( good ){
					set_special_flags3(owner, card_added, SF3_IN_PLAY_DIRECTLY);
				}
			}
			if( good ){
				remove_card_from_rfg(owner, cards_data[iid].id);
				if (before_etb){
					(*before_etb)(owner, card_added);
				}
				put_into_play(owner, card_added);
			}
			else{
				obliterate_card(owner, card_added);
			}
			if( meld ){
				iid = get_internal_card_id_from_csv_id(csvids[1]);
				meld = 0;
				goto again;
			}
		}
	}
}

/* Exiles {player, card} and then returns it to the battlefield under it's controllers control.  If before_etb is non-null, call that function with the card just
 * before it re-enters the battlefield. */
void blink_effect_controller(int player, int card, void (*before_etb)(int player, int card))
{
	if( in_play(player, card) ){
		int token = is_token(player, card);
		int iid = get_original_internal_card_id(player, card);
		int owner = get_owner(player, card);
		int csvid = cards_data[iid].id, csvids[2] = {-1, -1}, meld;
		if( (meld = IS_MELDED(csvid)) ){
			unmeld(csvid, &csvids[0], &csvids[1]);
			iid = get_internal_card_id_from_csv_id(csvids[0]);
		}
		kill_card(player, card, KILL_EXILE);
		if( ! token && is_what(-1, iid, TYPE_PERMANENT) ){
			again:;
			int card_added = add_card_to_hand(player, iid);
			int good = 1;
			if( is_aura(player, card_added) ){
				good = call_card_function(player, card_added, EVENT_CAN_CAST);
				if( good ){
					set_special_flags3(player, card_added, SF3_IN_PLAY_DIRECTLY);
				}
			}
			if( good ){
				remove_card_from_rfg(owner, cards_data[iid].id);
				if (before_etb){
					(*before_etb)(player, card_added);
				}
				if( owner != player ){
					if( player == AI ){
						remove_state(player, card_added, STATE_OWNED_BY_OPPONENT);
					}
					else{
						add_state(player, card_added, STATE_OWNED_BY_OPPONENT);
					}
				}
				put_into_play(player, card_added);
			}
			else{
				obliterate_card(player, card_added);
			}
			if( meld ){
				iid = get_internal_card_id_from_csv_id(csvids[1]);
				meld = 0;
				goto again;
			}
		}
	}
}

static void return_exiled_group(int player, int under_controller, target_t *exiled, int count){
	target_t entered[MAX(1, count)];
	int returned = 0;
	for(int i = 0; i < count; ++i){
		int owner = exiled[i].player, iid = exiled[i].card;
		int controller = under_controller ? player : owner;
		if( !check_rfg(owner, cards_data[iid].id) ){ continue; }
		int added = add_card_to_hand(controller, iid);
		if( added < 0 ){ continue; }
		if( controller != owner ){
			if( owner == AI ){ add_state(controller, added, STATE_OWNED_BY_OPPONENT); }
			else{ remove_state(controller, added, STATE_OWNED_BY_OPPONENT); }
		}
		if( is_aura(controller, added) && !call_card_function(controller, added, EVENT_CAN_CAST) ){
			obliterate_card(controller, added);
			continue;
		}
		remove_card_from_rfg(owner, cards_data[iid].id);
		if( put_into_play_deferred(controller, added) >= 0 ){
			entered[returned++] = (target_t){controller, added};
		}
	}
	for(int i = 0; i < returned; ++i){
		announce_group_entry(entered[i].player, entered[i].card);
	}
}

// Exile the entire group before announcing any returns. Melded permanents can each return as two cards.
void blink_group(int player, const target_t* targets, int n, int under_controller){
	target_t exiled[MAX(1, 2*n)];
	int count = 0;
	for(int i = 0; i < n; ++i){
		int p = targets[i].player, c = targets[i].card;
		if( !in_play(p, c) ){ continue; }
		int owner = get_owner(p, c);
		int iid = get_original_internal_card_id(p, c);
		if( !is_token(p, c) && is_what(-1, iid, TYPE_PERMANENT) ){
			int id = cards_data[iid].id;
			if( IS_MELDED(id) ){
				int first, second;
				unmeld(id, &first, &second);
				exiled[count++] = (target_t){owner, get_internal_card_id_from_csv_id(first)};
				iid = get_internal_card_id_from_csv_id(second);
			}
			exiled[count++] = (target_t){owner, iid};
		}
		kill_card(p, c, KILL_EXILE);
	}
	return_exiled_group(player, under_controller, exiled, count);
}

// Validate both targets before exile changes the battlefield. Each melded
// permanent can return as two cards, and tokens stay in exile only briefly.
int blink_two_targets(int player, int card, target_definition_t *td, int under_controller){
	card_instance_t *inst = get_card_instance(player, card);
	target_t targets[2];
	int n = 0;
	for(int i = 0; i < inst->number_of_targets && i < 2; ++i){
		if( validate_target(player, card, td, i) ){
			targets[n++] = inst->targets[i];
		}
	}
	if( !n ){
		return inst->number_of_targets == 0;
	}
	blink_group(player, targets, n, under_controller);
	return 1;
}

static int remove_until_eot_legacy(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	if (instance->targets[1].card && eot_trigger(player, card, event)){
		if( check_rfg(instance->targets[0].player, cards_data[instance->targets[0].card].id) ){
			int new_card = instance->targets[0].card;
			int owner = instance->targets[0].player;
			int controller = (instance->targets[1].player & RETURN_UNDER_CONTROLLER) ? player : owner;
			int card_added = add_card_to_hand(controller, new_card);
			if( controller != owner ){
				if( owner == AI ){
					add_state(controller, card_added, STATE_OWNED_BY_OPPONENT);
				} else {
					remove_state(controller, card_added, STATE_OWNED_BY_OPPONENT);
				}
			}
			int good = 1;
			if( is_aura(controller, card_added) ){
				good = call_card_function(controller, card_added, EVENT_CAN_CAST);
				if( good ){
					set_special_flags3(controller, card_added, SF3_IN_PLAY_DIRECTLY);
				}
			}
			if( good ){
				remove_card_from_rfg(owner, cards_data[instance->targets[0].card].id);
				if( (instance->targets[1].player & 1) || ((instance->targets[1].player & 2) && is_what(controller, card_added, TYPE_CREATURE)) ){
					add_1_1_counter(player, card, controller, card_added);
				}
				if( instance->targets[1].player & 2 ){
					if( is_what(controller, card_added, TARGET_TYPE_PLANESWALKER) )
						add_counters(player, card, controller, card_added, COUNTER_LOYALTY, 1);
				}
				put_into_play(controller, card_added);
				if( instance->display_pic_csv_id == CARD_ID_VANISH_INTO_MEMORY ){
					multidiscard(player, get_toughness(controller, card_added), 0);
				}
				if( instance->display_pic_csv_id == CARD_ID_NEZAHAL_PRIMAL_TIDE ){
					get_card_instance(controller, card_added)->state |= STATE_TAPPED;
				}
			}
			else{
				obliterate_card(controller, card_added);
			}
		}
		kill_card(player, card, KILL_EXILE);
	}

	// EVENT_CLEANUP is sent to all cards immediately before any TRIGGER_EOTs are
	if (event == EVENT_CLEANUP){
		instance->targets[1].card = 1;
	}
	return 0;
}

// A mass exile creates one delayed trigger. The first record owns the
// trigger and links the others by slot, keeping separate spells distinct.
static int return_group_at_eot(int player, int card, event_t event){
	card_instance_t *inst = get_card_instance(player, card);
	if( inst->targets[2].player != card ){ return 0; }
	if( event == EVENT_CLEANUP ){ inst->targets[1].card = 1; }
	if( inst->targets[1].card && eot_trigger(player, card, event) ){
		int limit = active_cards_count[player];
		target_t exiled[MAX(1, limit)];
		int count = 0;
		int slot = card;
		while( slot >= 0 && slot < limit && count < limit ){
			card_instance_t *record = get_card_instance(player, slot);
			if( record->info_slot != inst->info_slot || record->targets[2].player != card ){ break; }
			exiled[count++] = record->targets[0];
			int next = record->targets[2].card;
			if( slot != card ){ kill_card(player, slot, KILL_EXILE); }
			slot = next;
		}
		return_exiled_group(player, 0, exiled, count);
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}

int remove_until_eot(int player, int card, int t_player, int t_card){
	return remove_until_eot_grouped(player, card, t_player, t_card, NULL);
}

int remove_until_eot_grouped(int player, int card, int t_player, int t_card, int *head){
	int legacy = -1;
	if( in_play(t_player, t_card) ){
		int token = is_token(t_player, t_card);
		int iid = get_original_internal_card_id(t_player, t_card);
		int owner = get_owner(t_player, t_card);
		int csvid = cards_data[iid].id, csvids[2] = {-1, -1}, meld;
		if( (meld = IS_MELDED(csvid)) ){
			unmeld(csvid, &csvids[0], &csvids[1]);
			iid = get_internal_card_id_from_csv_id(csvids[0]);
		}
		kill_card(t_player, t_card, KILL_EXILE);
		if( ! token && is_what(-1, iid, TYPE_PERMANENT) ){
			again:;
			legacy = create_legacy_effect(player, card, head ? return_group_at_eot : remove_until_eot_legacy);
			if( legacy < 0 ){ return -1; }
			card_instance_t *leg = get_card_instance(player, legacy);
			if( head ){
				if( *head < 0 ){
					*head = legacy;
					leg->targets[2].card = -1;
				} else {
					card_instance_t *first = get_card_instance(player, *head);
					leg->targets[2].card = first->targets[2].card;
					first->targets[2].card = legacy;
				}
				leg->targets[2].player = *head;
			}
			leg->targets[0].player = owner;
			leg->targets[0].card = iid;
			leg->targets[1].player = 0;
			switch (get_id(player, card)){
				case CARD_ID_LONG_ROAD_HOME:
				case CARD_ID_OTHERWORLDLY_JOURNEY:
					leg->targets[1].player = 1;
					break;
				case CARD_ID_SEMESTERS_END:
					leg->targets[1].player = 2;
					break;
				default:
					break;
			}
			// Prevent remove-until-eot effects added during an eot effect from ending until next turn
			leg->targets[1].card = current_phase != PHASE_CLEANUP;
			if( meld ){
				iid = get_internal_card_id_from_csv_id(csvids[1]);
				meld = 0;
				goto again;
			}
		}
	}
	return legacy;
}

void obliviation(int player, int card, int targ_player, int targ_card)
{
  if (!is_token(targ_player, targ_card) && in_play(targ_player, targ_card))
	{
	  int iid = get_original_internal_card_id(targ_player, targ_card);
	  int csvid = cards_data[iid].id, csvids[2] = {-1, -1}, meld;
	  if( (meld = IS_MELDED(csvid)) ){
		  unmeld(csvid, &csvids[0], &csvids[1]);
		  iid = get_internal_card_id_from_csv_id(csvids[0]);
	  }
	  again:;
	  card_instance_t* legacy = get_card_instance(player, create_card_name_legacy(player, card, cards_data[iid].id));
	  legacy->targets[7].player = get_owner(targ_player, targ_card);
	  legacy->targets[7].card = iid;
	  if( meld ){
		  iid = get_internal_card_id_from_csv_id(csvids[1]);
		  meld = 0;
		  goto again;
	  }
	}

  kill_card(targ_player, targ_card, KILL_EXILE);
}

void true_return_from_oblivion(int player, int card){
	int p, c, iid, owner;
	while (find_obliviation_legacy(player, card, &p, &c, &iid, &owner) != NULL){
		kill_card(p, c, KILL_EXILE);
		if( check_rfg(owner, cards_data[iid].id) ){
			int card_added = add_card_to_hand(owner, iid);
			int good = 1;
			if( is_aura(owner, card_added) ){
				good = call_card_function(owner, card_added, EVENT_CAN_CAST);
				if( good ){
					set_special_flags3(owner, card_added, SF3_IN_PLAY_DIRECTLY);
				}
			}
			if( good ){
				remove_card_from_rfg(owner, cards_data[iid].id);
				put_into_play(owner, card_added);
			}
			else{
				obliterate_card(owner, card_added);
			}
		}
	}
}

void return_from_oblivion(int player, int card, event_t event){
	leaves_play(player, card, event, 1, 0);
	if (event == EVENT_LEAVES_PLAY_ABILITY){
		true_return_from_oblivion(player, card);
	}
}

int check_for_cip_effects_removal(int player, int card){
	if (is_what(player, card, TYPE_CREATURE) ){
		int i, k;
		for(i=0; i<2; i++){
			for(k=0; k<active_cards_count[i]; k++){
				if( in_play(i, k) && ! (is_humiliated(i, k, AL_STATIC)) ){
					if( get_id(i, k) == CARD_ID_TORPOR_ORB
						|| get_id(i, k) == CARD_ID_HUSHWING_GRYFF
						|| get_id(i, k) == CARD_ID_TOCATLI_HONOR_GUARD
						|| get_id(i, k) == CARD_ID_HUSHBRINGER
						){
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

int comes_into_play_mode(int player, int card, event_t event, resolve_trigger_t trigger_mode)
{
  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) && player == reason_for_trigger_controller
	  && player == trigger_cause_controller && card == trigger_cause
	  && !is_humiliated(player, card, AL_TRIG) && ! check_for_cip_effects_removal(player, card))
	{
	  if (event == EVENT_TRIGGER)
		{
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}
	  else if (event == EVENT_RESOLVE_TRIGGER)
		return 1;
	}
  return 0;
}

int comes_into_play(int player, int card, event_t event)
{
  return comes_into_play_mode(player, card, event, RESOLVE_TRIGGER_MANDATORY);
}

void comes_into_play_tapped(int player, int card, event_t event)
{
  // inlined in card_generic_som_tapland() and card_tangoland()
  // PS.  That means if you're going to put some random misplaced hack here, you should do it there too.
  if ((event == EVENT_CAST_SPELL || event == EVENT_ENTERING_THE_BATTLEFIELD_AS_CLONE) && affect_me(player, card)
	  && !check_special_flags2(player, card, SF2_FACE_DOWN_DUE_TO_MANIFEST) && !(card_flags[0] & CFLAGS_ARCHELOS) && !(card_flags[1] & CFLAGS_ARCHELOS) && !(is_humiliated(player, card, AL_TRIG)))
	get_card_instance(player, card)->state |= STATE_TAPPED;	// avoid sending event
}

// As leaves_play(), but allows a card ({triggering_player,triggering_card}) to watch for a different card ({t_player,t_card}) leaving play, not itself.

extern int hack_allow_sorcery_if_rules_engine_is_only_effect;
int can_sorcery_be_played(int player, event_t event){
	// Must be your own main phase
	if(current_turn != player || (current_phase != PHASE_MAIN1 && current_phase != PHASE_MAIN2)){
		return 0;
	}

	// If the stack is empty, good
	if (stack_size <= 0){
		return 1;
	}

	if (stack_size == 1){
		/* During EVENT_CAST_SPELL and EVENT_ACTIVATE, the card that's being cast or effect that's being activated is already on the stack.  If it's the only
		 * one on the stack, however, a sorcery was legal to play when it was put there. */
		if (event == EVENT_CAST_SPELL || event == EVENT_ACTIVATE){
			return 1;
		}

		/* Zone-action dispatchers indirectly call other handlers with their own
         * ability events. Ignore the dispatcher's sole stack entry while it
         * offers/pays an action, including the legacy Rules Engine menu. */
		if (hack_allow_sorcery_if_rules_engine_is_only_effect){
			card_instance_t* instance = get_card_instance(stack_cards[0].player, stack_cards[0].card);
			if (cards_data[instance->original_internal_card_id].id == CARD_ID_RULES_ENGINE
                || manalinkeh_is_zone_action(stack_cards[0].player, stack_cards[0].card)){
				return 1;
			}
		}
	}

	// Nope, there's actually a spell or effect on the stack.
	return 0;
}

int count_subtype_in_hand(int player, subtype_t type){

  int i;
  int count = 0;

  for(i=0; i < active_cards_count[player]; i++){
	  if( in_hand(player, i) && has_subtype(player, i, type) ){
		 count++;
	  }
  }

  return count;
}

/* Don't send EVENT_UNTAP_CARD events.  Use only if this card is untapping only as an implementation detail, e.g. it was tapped to prevent it from tapping to
 * generate mana for its own activation cost, and the player cancelled during mana charging. */

/* If there's another pump_until_eot effect card originating from player/card attached to t_player/t_card, controlled by player, then add the power/toughness
 * specified here to that effect and return it.  (If you've manually fiddled with the effect's other target settings, you're on your own; they're not checked
 * for.)  Otherwise, create a new effect and return that instead.  In either case, set the effect's counter_power and counter_toughness so they can be seen by
 * |n in the effect text - which must specifically have |n's in it or this'll be hopelessly confusing. */

/* Shared in October 2022 (COFF external); also used by recovered aura helpers. */

/* Just like pump_ability_until_eot(), but can't pump power or toughness, and if the creature already has an effect card from {player,card} and has all the
 * named keywords set, only gives the existing effect a new timestamp instead of making a new one. */

/* Just like pump_creatures_until_eot(), but can't pump power or toughness, and if the creature already has an effect card from {player,card} and has all the
 * named keywords set, only gives the existing effect a new timestamp instead of making a new one. */

// Just like pump_creatures_until_eot_merge_pt(), but allows an alternate legacy text number.

/* Just like pump_creatures_until_eot(), but can't pump abilities, and sends its effect through pump_until_eot_merge_previous() so they combine into a single
 * effect card.  Requires that the card's effect text uses |n substitutions. */

static int legacy_switch_power_and_toughness(int player, int card, event_t event)
{
  // targets[0] = permanent this is attached to (also in card_instance_t::damage_target_player/card)
  // targets[7].player = pending switch

  card_instance_t* instance = get_card_instance(player, card);
  int p = instance->damage_target_player, c = instance->damage_target_card;
  if (p < 0 || c < 0)
    return 0;
  if (effect_follows_control_of_attachment(player, card, event))
    return 0;
  card_instance_t *aff = get_card_instance(p, c);
  if (event == EVENT_CLEANUP)
  {
    if (instance->targets[7].card == 1)
    {
      aff->ext->special_flags3 ^= SF3_SWITCH_POW_TGH;
      aff->regen_status |= KEYWORD_RECALC_POWER | KEYWORD_RECALC_TOUGHNESS;
    }
    kill_card(player, card, KILL_EXILE);
    return 0;
  }
  if (instance->targets[7].card != 1)
  {
    instance->targets[7].player = 0;
    return 0;
  }
  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS) && affect_me(p, c))
	{
	  // Mark for revisit
	  instance->targets[7].player = 1;

	  // Make sure both power and toughness have been calculated
	  get_abilities(p, c, EVENT_POWER, -1);
	  get_abilities(p, c, EVENT_TOUGHNESS, -1);

	  return 0;
	}

  if (event == EVENT_CLEANUP && affect_me(player, card))
	{
	  if( check_special_flags3(p, c, SF3_SWITCH_POW_TGH) )
		{
		  remove_special_flags3(p, c, SF3_SWITCH_POW_TGH);
		}
	  else{
		  set_special_flags3(p, c, SF3_SWITCH_POW_TGH);
		}
	  aff->regen_status |= KEYWORD_RECALC_POWER | KEYWORD_RECALC_TOUGHNESS;
	  kill_card(player, card, KILL_EXILE);
	  return 0;
	}

  // Any other event
  if (instance->targets[7].player == 1)
	{
	  instance->targets[7].player = 0;

	  SWAP(aff->power, aff->toughness);
	}

  return 0;
}

int switch_power_and_toughness_until_eot(int player, int card, int t_player, int t_card)
{
  // All temporary switches on this object commute in the final P/T layer and
  // expire together.  One host-owned effect tracks their parity across sources.
  int legacy = -1;
  for (int i = 0; i < active_cards_count[t_player]; ++i)
  {
    card_instance_t *candidate = in_play(t_player, i);
    if (candidate && candidate->internal_card_id == LEGACY_EFFECT_CUSTOM
        && candidate->info_slot_fn == legacy_switch_power_and_toughness
        && candidate->damage_target_player == t_player && candidate->damage_target_card == t_card)
    {
      legacy = i;
      break;
    }
  }
  if (legacy < 0)
  {
    legacy = create_legacy_effect_from_iid(t_player, get_original_internal_card_id(player, card),
                                          legacy_switch_power_and_toughness, t_player, t_card);
    card_instance_t *created = get_card_instance(t_player, legacy);
    created->damage_source_player = player;
    created->damage_source_card = card;
    created->targets[0].player = t_player;
    created->targets[0].card = t_card;
    created->number_of_targets = 1;
  }
  card_instance_t *effect = get_card_instance(t_player, legacy);
  effect->targets[7].card = effect->targets[7].card == 1 ? 0 : 1;
  effect->targets[7].player = 0;
  card_instance_t *target = get_card_instance(t_player, t_card);
  target->ext->special_flags3 ^= SF3_SWITCH_POW_TGH;
  target->regen_status |= KEYWORD_RECALC_POWER | KEYWORD_RECALC_TOUGHNESS;
  return legacy;
}

int pick_card_from_deck(int player){

	int selected = -1;

	if( player != AI || SEAT_IS_REMOTE(1) ){
		selected = show_deck( player, deck_ptr[player], 500, "Pick a card", 0, str_Done );
	}
	else{
		 int i;
		 int *deck = deck_ptr[player];
		 int max_value = -1;
		 int count = count_deck(player);
		 int pos = internal_rand(count);
		 for(i=pos; i<count; i++){
			 card_ptr_t* c = cards_ptr[ cards_data[deck[i]].id ];
			 if( c->ai_base_value > max_value ){
				 max_value = c->ai_base_value;
				 selected = i;
			 }
		 }
	}

	return selected;
}

// Deprecated.  Used only by pattern_of_rebirth_tutor() (called from Pattern of Rebirth at 0x1203847).
int tutor(int player, int type, int (*func_ptr)(int, int),  int tutor_location  ){
	int card_added = -1;
	int i=0;
	while(i++ < 50){
		int selected = pick_card_from_deck(player);
		if( selected && selected != -1){
			int *deck = deck_ptr[player];
			if (is_what(-1, deck[selected], type)){
				card_added = add_card_to_hand(player, deck[selected] );
				remove_card_from_deck( player, selected );
				if( func_ptr(player, card_added) ){
					if( tutor_location == TUTOR_PLAY ){
						put_into_play(player, card_added);
					}
					else if( tutor_location == TUTOR_GRAVE ){
						kill_card(player, card_added, KILL_DESTROY);
					}
					break;
				}
				else{
					put_on_top_of_deck(player, card_added);
				}
			}
		}
		else{
			break;
		}
	}
	shuffle(player);
	if( tutor_location == TUTOR_DECK ){
		put_on_top_of_deck(player, card_added);
	}
	return card_added;
}

int legacy_effect_activated(int player, int card, event_t event){
	card_instance_t* instance = get_card_instance(player, card);
#ifdef MANALINKEH_STATIC
	// Wasm function pointers are table indices, including values below 4096.
	// Keep the original Nafs Asp record distinct from callback-based effects.
	if (instance->internal_card_id == LEGACY_EFFECT_ACTIVATED
		|| (instance->internal_card_id == activation_card
			&& instance->original_internal_card_id == LEGACY_EFFECT_ACTIVATED)){
		return legacy_effect_custom(player, card, event);
#else
	if (instance->info_slot > 4096){
		return ((int (*)(int, int, event_t))instance->info_slot)(player, card, event);
#endif
	} else {
		// Original Nafs Asp legagy

		if (event == EVENT_CAN_ACTIVATE){
			return has_mana(player, COLOR_ANY, 1);
		} else if (event == EVENT_ACTIVATE){
			if (affect_me(player, card) && has_mana(player, COLOR_ANY, 1)){
				charge_mana(player, COLOR_COLORLESS, 1);
			}
		}
		else if (event == EVENT_RESOLVE_ACTIVATION){
			kill_card(player, instance->parent_card, KILL_EXILE);
		}
		else if ((trigger_condition == TRIGGER_DRAW_PHASE || event == EVENT_SHOULD_AI_PLAY)
				 && affect_me(player, card)
				 && current_turn == player
				 && reason_for_trigger_controller == player
				 && get_card_instance(player, card)->info_slot == 0){
			if (event == EVENT_TRIGGER){
				event_result |= 2;
			} else if (event == EVENT_RESOLVE_TRIGGER || event == EVENT_SHOULD_AI_PLAY){
				load_text(0, "NAFS_ASP");
				do_dialog(player, player, card, -1, -1, text_lines[0], 0);
				lose_life(player, 1);
				kill_card(player, card, KILL_BURY);
			}
		} else if (event == EVENT_CLEANUP || event == EVENT_SHOULD_AI_PLAY){
			if (ai_is_speculating == 1){
				--life[player];
			}
			instance->info_slot = 0;
		}
		return 0;
	}
}

int create_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t) ){
	int result = create_legacy_effect_exe(player, card, LEGACY_EFFECT_CUSTOM, -1, -1);
	card_instance_t *instance = get_card_instance(player, result);
	instance->info_slot = (intptr_t) func_ptr;
	return result;
}

int create_legacy_activate(int player, int card, int (*func_ptr)(int, int, event_t) ){
	int result = create_legacy_effect_exe(player, card, LEGACY_EFFECT_ACTIVATED, -1, -1);
	card_instance_t *instance = get_card_instance(player, result);
	instance->info_slot = (intptr_t)func_ptr;
	return result;
}

int create_targetted_legacy_activate(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, int t_card){
	int result = create_legacy_effect_exe(player, card, LEGACY_EFFECT_ACTIVATED, t_player, t_card);
	card_instance_t *instance = get_card_instance(player, result);
	instance->info_slot = (intptr_t)func_ptr;
	return result;
}

int create_targetted_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card ){
	int result = create_legacy_effect_exe(player, card, LEGACY_EFFECT_CUSTOM, target_player_id, target_card);
	card_instance_t *instance = get_card_instance(player, result);
	instance->info_slot =  (intptr_t) func_ptr;
	instance->targets[0].player = target_player_id;
	instance->targets[0].card = target_card;
	instance->number_of_targets = 1;
	return result;
}

/* If there's already an effect card attached to {target_player_id,target_card} with func_ptr created by {player,card}, give it a new timestamp and return it;
 * else return -1. */
int find_repeat_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card){
	return find_repeat_legacy_effect_alt(player, card, func_ptr, target_player_id, target_card, -1, player).card;
}

/* Just like create_targetted_legacy_effect(), but if there's an effect from the same source with the same func_ptr already affecting the card, just gives that
 * a new timestamp instead. */
int create_targetted_legacy_effect_no_repeat(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card){
	int eff = find_repeat_legacy_effect(player, card, func_ptr, target_player_id, target_card);
	if (eff != -1){
		return eff;
	} else {
		return create_targetted_legacy_effect(player, card, func_ptr, target_player_id, target_card);
	}
}

// Creates a legacy effect from (player,card) under control of 1-player.
int create_legacy_effect_for_opponent(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, int t_card)
{
  card_instance_t *source = get_card_instance(player, card);
  // An activation's original IID is its source's last-known identity. Cloning
  // the activation IID would make the legacy factory follow a dead parent.
  int source_iid = source->internal_card_id == activation_card
                       ? source->original_internal_card_id : source->internal_card_id;
  int card_added = add_card_to_hand(1-player, source_iid);
  ASSERT(card_added != -1);
  card_instance_t* temp = get_card_instance(1-player, card_added);

  // Make sure it's neither in hand nor on battlefield when it gets obliterated
  temp->state = (temp->state | STATE_INVISIBLE) & ~STATE_IN_PLAY;
  --hand_count[1-player];

  /* So all the values on the created legacy are correct - create_legacy_effect copies card_color, mana_color, color, STATUS_SLEIGHTED, STATUS_HACKED,
   * color_id[0..5], and hack_mode[0..5] from (player,card); and sets legacy->initial_color to (player,card)->color. */
  memcpy_inst_and_ext(temp, get_card_instance(player, card));
  temp->internal_card_id = source_iid;

  // Still neither in hand nor on battlefield
  temp->state = (temp->state | STATE_INVISIBLE) & ~STATE_IN_PLAY;

  int legacy = create_legacy_effect(1-player, card_added, func_ptr);
  obliterate_card(1-player, card_added);

  // Fixup created legacy to point to original card as source
  card_instance_t* leg = get_card_instance(1-player, legacy);
  leg->damage_source_player = player;
  leg->damage_source_card = card;

  // And same art version
  leg->display_pic_num = get_card_image_number(leg->display_pic_csv_id, player, card);

  // Redundant attachment in targets[0], per create_targetted_legacy_effect()
  if (t_player >= 0)
	{
	  leg->targets[0].player = t_player;
	  leg->targets[0].card = t_card;
	  leg->number_of_targets = 1;
	}

  return legacy;
}

/* If this effect is controlled by a different player than the card it's attached to, then transfer control and ownership of the effect.  Calling effect should
 * return 0 if this returns true. */
int effect_follows_control_of_attachment(int player, int card, int event)
{
  if (event == EVENT_STATIC_EFFECTS)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int p = instance->damage_target_player, c = instance->damage_target_card;

	  if (p != player)
		{
		  // Transfer control and ownership of effect
		  int leg = create_targetted_legacy_effect(p, 0, &empty, p, c);
		  card_instance_t* legacy = get_card_instance(p, leg);
		  int old_timestamp = legacy->timestamp;
		  memcpy_inst_and_ext(legacy, instance);
		  legacy->timestamp = old_timestamp;
		  legacy->state ^= STATE_OWNED_BY_OPPONENT;
		  kill_card(player, card, KILL_EXILE);
		  return 1;
		}
	}
  return 0;
}

int create_my_legacy(int player, int card, int (*func_ptr)(int, int, event_t)){
	int result = create_legacy_effect_exe(player, card, LEGACY_EFFECT_CUSTOM, -1, -1);
	card_instance_t *instance = get_card_instance(player, result);
	instance->info_slot =  (intptr_t) func_ptr;
	instance->targets[0].player = player;
	instance->targets[0].card = card;
	instance->number_of_targets = 1;
	// add_status(player, result, STATUS_INVISIBLE_FX);
	return result;
}

void add_legacy_effect_to_all(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, test_definition_t *this_test){
	int i;
	for(i=0; i<2; i++){
		if( i == t_player || t_player == 2 ){
			int count = active_cards_count[i]-1;
			while( count > -1 ){
					if( in_play(i, count) && new_make_test_in_play(i, count, -1, this_test) ){
						int result = create_legacy_effect_exe(player, card, LEGACY_EFFECT_CUSTOM, i, count);
						card_instance_t *instance = get_card_instance(player, result);
						instance->info_slot =  (intptr_t) func_ptr;
						instance->targets[0].player = i;
						instance->targets[0].card = count;
					}
					count--;
			}
		}
	}
}

int resolve_graveyard_trigger(int player, int card, event_t event){
	card_instance_t *instance= get_card_instance(player, card);
	int good = 0;
	if( trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && player == reason_for_trigger_controller){
		if( affect_me(player, card ) ){
			if( instance->targets[11].player > 0 ){
				good = 1;
			}
		}
	}

	if( good == 1 ){
		if(event == EVENT_TRIGGER){
			//Make all trigges mandatoy for now
			event_result |= RESOLVE_TRIGGER_MANDATORY;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			return 1;
		}
	}
	return 0;
}

void does_not_untap(int player, int card, event_t event){
	if( current_phase == PHASE_UNTAP && event == EVENT_UNTAP && affect_me(player, card) ){
		card_instance_t *instance= get_card_instance(player, card);
		instance->untap_status &= ~3;
	}
}

static int effect_does_not_untap(int player, int card, event_t event ){
	/* targets[0]: Permanent this is attached to (also in card_instance_t::damage_target_player/card)
	 * targets[1]: Source of effect.
	 * targets[2].player: Number of untap steps to skip.
	 * targets[2].card: mode, per ednt_flags_t. */

	card_instance_t *instance = get_card_instance(player, card);

	int flags = instance->targets[2].card;

	int t_player = instance->damage_target_player;
	int t_card = instance->damage_target_card;

	if( flags >= 0 && (flags & EDNT_REMAIN_TAPPED_UNTIL_SOURCE_LEAVES_PLAY) &&
		(instance->targets[1].player != player || instance->targets[1].card < 0 ||
		 !in_play(player, instance->targets[1].card)) ){
		remove_special_flags2(t_player, t_card, SF2_COULD_NOT_UNTAP);
		kill_card(player, card, KILL_EXILE);
		return 0;
	}

	if( flags && (flags & EDNT_TAP_AT_END_OF_COMBAT) ){
		if( end_of_combat_trigger(player, card, event, 2) ){
			tap_card(t_player, t_card);
			instance->targets[2].card &= ~EDNT_TAP_AT_END_OF_COMBAT;
		}
	}

	if( ! flags || (flags && (flags & EDNT_CHECK_ORIGINAL_CONTROLLER) && current_turn == instance->targets[3].player) ||
		(flags && (flags & (EDNT_REMAIN_TAPPED_UNTIL_SOURCE_LEAVES_PLAY | EDNT_WONT_UNTAP_ANYMORE)))
	  ){
		does_not_untap(t_player, t_card, event);
	}

	if (event == EVENT_END_OF_UNTAP_STEP && affected_card_controller == t_player ){
		if( ! flags || (flags && !(flags & (EDNT_REMAIN_TAPPED_UNTIL_SOURCE_LEAVES_PLAY | EDNT_WONT_UNTAP_ANYMORE))) ){
			if( instance->targets[2].player > 1 ){
				--instance->targets[2].player;
			}
			else{
				remove_special_flags2(t_player, t_card, SF2_COULD_NOT_UNTAP);
				kill_card(player, card, KILL_EXILE);
			}
		}
	}

	if ( flags && (flags & EDNT_REMAIN_TAPPED_UNTIL_SOURCE_LEAVES_PLAY) && instance->targets[2].player > -1 ){
		leaves_play(instance->targets[1].player, instance->targets[1].card, event, 0, 0);
		if( event == EVENT_LEAVES_PLAY_ABILITY ){
			remove_special_flags2(t_player, t_card, SF2_COULD_NOT_UNTAP);
			kill_card(player, card, KILL_EXILE);
		}
	}
	if( event == EVENT_CARDCONTROLLED && affect_me(instance->targets[1].player, instance->targets[1].card) ){
		kill_card(player, card, KILL_EXILE);
    }

	return 0;
}

int does_not_untap_effect(int player, int card, int t_player, int t_card, int mode, int turns){
	if( mode & EDNT_TAP_TARGET ){
		tap_card(t_player, t_card);
	}
	int legacy = create_targetted_legacy_effect(player, card, &effect_does_not_untap, t_player, t_card);
	set_special_flags2(t_player, t_card, SF2_COULD_NOT_UNTAP);
	card_instance_t *instance = get_card_instance( player, legacy );

	instance->targets[1].player = player;
	instance->targets[1].card = card;
	instance->number_of_targets = 2;

	instance->targets[2].card = mode;
	instance->targets[2].player = turns;

	/*
	5/1/2007: "Your next untap..." refers to the player who controls [this permanent] when the triggered ability resolves.
	9/22/2011: If another player controls [this permanent] during your next untap step, the part of the effect that keeps it
				from untapping does nothing. It won't try to apply during a future untap step.
	*/
	instance->targets[3].player = t_player;

	return legacy;
}

static int dnuimt_legacy(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	if( instance->damage_target_player > -1 && instance->targets[1].player > -1){
		if( in_play(instance->targets[1].player, instance->targets[1].card) && is_tapped(instance->targets[1].player, instance->targets[1].card) ){
			does_not_untap(instance->damage_target_player, instance->damage_target_card, event);
		}
		else{
			kill_card(player, card, KILL_EXILE);
		}
	}

	return 0;
}

int does_not_untap_until_im_tapped(int player, int card, int t_player, int t_card){
	int legacy = create_targetted_legacy_effect(player, card, &dnuimt_legacy, t_player, t_card);
	card_instance_t *leg = get_card_instance(player, legacy);
	leg->targets[1].player = player;
	leg->targets[1].card = card;
	leg->number_of_targets = 2;
	return legacy;
}

static int ability_doesnt_untap_while_has_a_counter_and_remove_a_counter_at_upkeep(int player, int card, event_t event)
{
  /* This [permanent] doesn't untap during your untap step if it has a [type] counter on it.
   * At the beginning of your upkeep, remove a [type] counter from this [permanent]. */

  /* These abilities don't go away if the [permanent] has no [type] counters on it (and something unrelated might put more on it, making it stop tapping again);
   * but they do go away permanently if the [permanent] loses all abilities, even if it only loses abilities until end of turn. */

  /* Local data:
   * targets[1].card: counter type */

  card_instance_t* instance = get_card_instance(player, card);
  int counter_type = instance->targets[1].card;

  if (event == EVENT_UNTAP && count_counters(instance->damage_target_player, instance->damage_target_card, counter_type))
	does_not_untap(instance->damage_target_player, instance->damage_target_card, event);

  if (trigger_condition == TRIGGER_UPKEEP && affect_me(player, card)
	  && count_counters(instance->damage_target_player, instance->damage_target_card, counter_type))	// avoid annoying popup if no counters
	upkeep_trigger_ability(player, card, event, instance->damage_target_player);

  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	remove_counter(player, card, instance->damage_target_player, instance->damage_target_card, counter_type);

#if 0
  /* As written, this fires if the card is currently humiliated when the abilities are gained.  That's correct for continuous humiliation effects like Humility,
   * but not one-shot ones like Humble. */
  if (event == EVENT_STATIC_EFFECTS && is_humiliated(instance->damage_target_player, instance->damage_target_card, AL_STATIC))
	kill_card(player, card, KILL_EXILE);
#endif

  return 0;
}
void gains_doesnt_untap_while_has_a_counter_and_remove_a_counter_at_upkeep(int src_player, int src_card, int t_player, int t_card, counter_t counter_type)
{
  int legacy = create_targetted_legacy_effect(src_player, src_card, ability_doesnt_untap_while_has_a_counter_and_remove_a_counter_at_upkeep, t_player, t_card);
  get_card_instance(src_player, legacy)->targets[1].card = counter_type;
}

int select_card_from_graveyard(int player, int card, int whose_grave, int type ){
	int card_added = -1;
	while(1){
		int selected = show_deck( player, get_grave(whose_grave), 500, "Pick a card", 0, str_Done );
		if( selected != -1){
			const int *grave = get_grave(whose_grave);
			if (is_what(-1, grave[selected], type)){
				card_added =  add_card_to_hand(player, grave[selected] );

				card_instance_t *instance = get_card_instance(player, card);
				instance->targets[0].player = player;
				instance->targets[1].player = whose_grave;
				instance->targets[0].card = card_added;
				instance->number_of_targets = 1;
				instance->info_slot = selected;

				card_instance_t *target = get_card_instance(player, card_added);
				target->state |= STATE_INVISIBLE;
				--hand_count[player];

				return card_added;
			}
		}
		else{
			break;
		}
	}
	return card_added;
}

/* These variants should be called instead of charge_mana()/charge_mana_multi() during EVENT_RESOLVE_TRIGGER, EVENT_RESOLVE_SPELL, and RESOLVE_ACTIVATION, so
 * the prompt is correct. */

// An unusual case - the card is worded to be an activated, not a triggered ability, but we're charging for it during resolution.

int eot_trigger(int player, int card, event_t event){
	if(trigger_condition == TRIGGER_EOT &&  affect_me(player, card ) && reason_for_trigger_controller == player &&
		(is_what(player, card, TYPE_EFFECT) || ! (is_humiliated(player, card, AL_TRIG))) ){
		if(event == EVENT_TRIGGER){
			event_result |= 2;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			return 1;
		}
	}
	return 0;
}

int eot_trigger_mode(int player, int card, event_t event, int t_player, resolve_trigger_t trig_mode){
	if( (current_turn == t_player || t_player == ANYBODY) && trigger_condition == TRIGGER_EOT &&  affect_me(player, card ) && reason_for_trigger_controller == player &&
		(is_what(player, card, TYPE_EFFECT) || !(is_humiliated(player, card, AL_TRIG)))
	  ){
		if(event == EVENT_TRIGGER){
			event_result |= (trig_mode == RESOLVE_TRIGGER_DUH ? (duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL) : trig_mode);
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				return 1;
		}
	}
	return 0;
}

void all_must_attack_if_able(int player, event_t event, int subtype)
{
	event_flags |= EA_FORCE_ATTACK;	// just in case it's not set in ct_all.csv - it won't be for effect cards

	if( event == EVENT_MUST_ATTACK && current_turn == player && !forbid_attack ){
		int c;
		for(c=0; c<active_cards_count[player]; c++){
			if( in_play(player, c) && is_what(player, c, TYPE_CREATURE) && (subtype < 0 || has_subtype(player, c, subtype)) ){
				attack_if_able(player, c, event);
			}
		}
	}
}

int cycling(int player, int card, event_t event, int colorless, int black, int blue, int green,
            int red, int white)
{
  if (check_battlefield_for_id(player, CARD_ID_NEW_PERSPECTIVES) && hand_count[player] > 6)
    colorless = black = blue = green = red = white = 0;

  if (event == EVENT_CAN_ACTIVATE_FROM_HAND)
  {
    colorless -= (2 * count_cards_by_id(player, CARD_ID_FLUCTUATOR));
    colorless += (2 * count_cards_by_id(ANYBODY, CARD_ID_SUPPRESSION_FIELD));

    if (colorless < 0)
    {
      colorless = 0;
    }
    if (has_mana_multi(player, colorless, black, blue, green, red, white))
    {
      return 1;
    }
  }
  else if (event == EVENT_ACTIVATE_FROM_HAND)
  {
    colorless -= (2 * count_cards_by_id(player, CARD_ID_FLUCTUATOR));
    colorless += (2 * count_cards_by_id(ANYBODY, CARD_ID_SUPPRESSION_FIELD));

    if (colorless < 0)
    {
      colorless = 0;
    }

    charge_mana_multi(player, colorless, black, blue, green, red, white);
    if (spell_fizzled != 1)
    {
      card_is_being_cycled = 1;
      discard_card(player, card);
      card_is_being_cycled = 0;
      return 2;
    }
  }
  else if (event == EVENT_RESOLVE_ACTIVATION_FROM_HAND && spell_fizzled != 1)
  {
    draw_a_card(player);
  }
  return 0;
}

int cycling_hybrid(int player, int card, event_t event, int amt_colored, color_t first_color, color_t second_color, int amt_colorless)
{
  if( check_battlefield_for_id(player, CARD_ID_NEW_PERSPECTIVES) && hand_count[player] >= 7 ){
		amt_colored = first_color = second_color = amt_colorless = 0;
  }

  if (event == EVENT_CAN_ACTIVATE_FROM_HAND || event == EVENT_ACTIVATE_FROM_HAND)
	{
	  amt_colorless += 2 * count_cards_by_id(ANYBODY, CARD_ID_SUPPRESSION_FIELD);
    if (amt_colorless > 0)
		{
		  amt_colorless -= 2 * count_cards_by_id(player, CARD_ID_FLUCTUATOR);
		  amt_colorless = MAX(0, amt_colorless);
		}
	}

  if (event == EVENT_CAN_ACTIVATE_FROM_HAND)
	return has_mana_hybrid(player, amt_colored, first_color, second_color, amt_colorless) ? 1 : 0;

  if (event == EVENT_ACTIVATE_FROM_HAND && charge_mana_hybrid(player, card, amt_colored, first_color, second_color, amt_colorless))
	{
	  card_is_being_cycled = 1;
	  discard_card(player, card);
	  card_is_being_cycled = 0;
	  return 2;
	}

  if (event == EVENT_RESOLVE_ACTIVATION_FROM_HAND && spell_fizzled != 1)
	draw_a_card(player);

  return 0;
}

// Keeps the cycling abilities with odd activation costs in close proximity to normal cycling implementation.
int cycling_special_cost(int player, int card, event_t event, int mode)
{
  // Mode == 1: sacrifice a land
  // Mode == 2: pay 2 life

  int amt_colorless = 0;

  if( check_battlefield_for_id(player, CARD_ID_NEW_PERSPECTIVES) && hand_count[player] >= 7 ){
	  amt_colorless = mode = 0;
  }

  if (event == EVENT_CAN_ACTIVATE_FROM_HAND || event == EVENT_ACTIVATE_FROM_HAND)
	{
	  amt_colorless += 2 * count_cards_by_id(ANYBODY, CARD_ID_SUPPRESSION_FIELD);
    if (amt_colorless > 0)
		{
		  amt_colorless -= 2 * count_cards_by_id(player, CARD_ID_FLUCTUATOR);
		  amt_colorless = MAX(0, amt_colorless);
		}
	}

  if (event == EVENT_CAN_ACTIVATE_FROM_HAND)
	{
	  if (amt_colorless > 0 && !has_mana(player, COLOR_ANY, amt_colorless))
		return 0;

	  switch (mode)
		{
		  case 1:	return can_sacrifice_type_as_cost(player, 1, TYPE_LAND) ? 1 : 0;
		  case 2:	return can_pay_life(player, 2) ? 1 : 0;
		}

	  return 1;
	}

  if (event == EVENT_ACTIVATE_FROM_HAND)
	{
	  if (amt_colorless > 0)
		{
		  charge_mana(player, COLOR_COLORLESS, amt_colorless);
		  if (cancel == 1)
			return 0;
		}

	  switch (mode)
		{
		  case 1:
			if (!controller_sacrifices_a_permanent(player, card, TYPE_LAND, 0))
			  {
				cancel = 1;
				return 0;
			  }
			break;

		  case 2:
			lose_life(player, 2);
			break;
		}
	  card_is_being_cycled = 1;
	  discard_card(player, card);
	  card_is_being_cycled = 0;
	  return 2;
	}

  if (event == EVENT_RESOLVE_ACTIVATION_FROM_HAND && spell_fizzled != 1)
	draw_a_card(player);

  return 0;
}

int choose_a_land(int player, int ai_choice){
	int result = -1;
	while(result == -1){
		result = choose_a_color_exe(player, "Choose a basic land type", 0, ai_choice, COLOR_TEST_ANY_COLORED);
	}
	return result;
}

int upkeep_trigger_mode(int player, int card, event_t event, resolve_trigger_t trigger_mode)
{
	return upkeep_trigger_mode_impl(player, card, event, trigger_mode, 0);
}

int upkeep_trigger_no_check(int player, int card, event_t event)
{
	//This won't check for cards that skips or adds Upkeep Phases, so it should be done by the card calling this functions.
	//Useful for cards that create an effect card that will trigger on next Upkeep.
	//Example of usage: "cantrip" in "ice_age.c"
	return upkeep_trigger_mode_impl(player, card, event, RESOLVE_TRIGGER_MANDATORY, 1);
}

int upkeep_trigger(int player, int card, event_t event)
{
  return upkeep_trigger_mode_impl(player, card, event, RESOLVE_TRIGGER_MANDATORY, 0);
}

int global_enchantment(int player, int card, event_t event){
	if( event == EVENT_SHOULD_AI_PLAY ){
		ai_modifier += (player == HUMAN) ? -8 : 8;
	}
	else if( event == EVENT_CAN_CAST ){
		return 1;
	}
	return 0;
}

int enchant_world(int player, int card, event_t event)
{
  if (event == EVENT_SHOULD_AI_PLAY)
	ai_modifier += (player == HUMAN) ? -8 : 8;

  if (event == EVENT_CAN_CAST)
	return 1;

  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) && reason_for_trigger_controller == player
	  && trigger_cause_controller == player && trigger_cause == card)
	{
	  if (event == EVENT_TRIGGER)
		event_result |= RESOLVE_TRIGGER_MANDATORY;

	  if (event == EVENT_RESOLVE_TRIGGER)
		{
		  int p, c;
		  card_instance_t* inst;
		  for (p = 0; p <= 1; ++p)
			for (c = 0; c < active_cards_count[p]; ++c)
			  if ((inst = in_play(p, c)) && !(c == card && p == player) && cards_data[inst->internal_card_id].subtype == SUB_ENCHANT_WORLD)
				kill_card(p, c, KILL_STATE_BASED_ACTION);
		}
	}

  return 0;
}

static int split_cards_color_table(int player, int card){
	int csvid = player != -1 ? get_id(player, card) : cards_data[card].id;
	int half_played = get_card_instance(player, card)->info_slot;
	int result = 0;
	if( half_played ){
		switch( csvid ){
				// Invasion
				case CARD_ID_STAND_DELIVER: //Not yet coded
					result = (half_played & 1) ? COLOR_TEST_WHITE : COLOR_TEST_BLUE;
					break;
				case CARD_ID_SPITE_MALICE:
					result = (half_played & 1) ? COLOR_TEST_BLUE : COLOR_TEST_BLACK;
					break;
				case CARD_ID_PAIN_SUFFERING: //Not yet coded
					result = (half_played & 1) ? COLOR_TEST_BLACK : COLOR_TEST_RED;
					break;
				case CARD_ID_ASSAULT_BATTERY:
					result = (half_played & 1) ? COLOR_TEST_RED : COLOR_TEST_GREEN;
					break;
				case CARD_ID_WAX_WANE:
					result = (half_played & 1) ? COLOR_TEST_GREEN : COLOR_TEST_WHITE;
					break;
				// Apocalypse
				case CARD_ID_FIRE_ICE:
					result = (half_played & 1) ? COLOR_TEST_RED : COLOR_TEST_BLUE;
					break;
				case CARD_ID_ILLUSION_REALITY: //Not yet coded
					result = (half_played & 1) ? COLOR_TEST_BLUE : COLOR_TEST_GREEN;
					break;
				case CARD_ID_LIFE_DEATH:
					result = (half_played & 1) ? COLOR_TEST_GREEN : COLOR_TEST_BLACK;
					break;
				case CARD_ID_NIGHT_DAY: //Not yet coded
					result = (half_played & 1) ? COLOR_TEST_BLACK : COLOR_TEST_WHITE;
					break;
				case CARD_ID_ORDER_CHAOS:
					result = (half_played & 1) ? COLOR_TEST_WHITE : COLOR_TEST_RED;
					break;
				// Dissension
				case CARD_ID_BOUND_DETERMINED:
					result = (half_played & 1) ? COLOR_TEST_BLACK | COLOR_TEST_GREEN : COLOR_TEST_BLUE | COLOR_TEST_GREEN;
					break;
				case CARD_ID_CRIME_PUNISHMENT:
					result = (half_played & 1) ? COLOR_TEST_BLACK | COLOR_TEST_WHITE : COLOR_TEST_BLACK | COLOR_TEST_GREEN;
					break;
				case CARD_ID_HIDE_SEEK:
					result = (half_played & 1) ? COLOR_TEST_RED | COLOR_TEST_WHITE : COLOR_TEST_BLACK | COLOR_TEST_WHITE;
					break;
				case CARD_ID_HIT_RUN:
					result = (half_played & 1) ? COLOR_TEST_BLACK |  COLOR_TEST_RED : COLOR_TEST_GREEN | COLOR_TEST_RED;
					break;
				case CARD_ID_ODDS_ENDS:
					result = (half_played & 1) ? COLOR_TEST_BLUE | COLOR_TEST_RED : COLOR_TEST_RED | COLOR_TEST_WHITE;
					break;
				case CARD_ID_PURE_SIMPLE:
					result = (half_played & 1) ? COLOR_TEST_GREEN | COLOR_TEST_RED : COLOR_TEST_GREEN | COLOR_TEST_WHITE;
					break;
				case CARD_ID_RESEARCH_DEVELOPMENT:
					result = (half_played & 1) ? COLOR_TEST_BLUE | COLOR_TEST_GREEN : COLOR_TEST_BLUE | COLOR_TEST_RED;
					break;
				case CARD_ID_RISE_FALL:
					result = (half_played & 1) ? COLOR_TEST_BLACK | COLOR_TEST_BLUE : COLOR_TEST_BLACK | COLOR_TEST_RED;
					break;
				case CARD_ID_SUPPLY_DEMAND:
					result = (half_played & 1) ?COLOR_TEST_GREEN | COLOR_TEST_WHITE : COLOR_TEST_BLUE | COLOR_TEST_WHITE;
					break;
				case CARD_ID_TRIAL_ERROR:
					result = (half_played & 1) ? COLOR_TEST_BLUE | COLOR_TEST_WHITE : COLOR_TEST_BLACK | COLOR_TEST_BLUE;
					break;
				// Dragon's Maze
				case CARD_ID_ALIVE_WELL:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_GREEN | COLOR_TEST_WHITE : ((half_played & 1) ? COLOR_TEST_GREEN : COLOR_TEST_WHITE);
					break;
				case CARD_ID_ARMED_DANGEROUS:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_GREEN | COLOR_TEST_RED : ((half_played & 1) ? COLOR_TEST_RED : COLOR_TEST_GREEN);
					break;
				case CARD_ID_BECK_CALL:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLUE | COLOR_TEST_GREEN | COLOR_TEST_WHITE :
												((half_played & 1) ? COLOR_TEST_BLUE | COLOR_TEST_GREEN : COLOR_TEST_BLUE | COLOR_TEST_WHITE);
					break;
				case CARD_ID_BREAKING_ENTERING:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLUE | COLOR_TEST_BLACK | COLOR_TEST_RED :
												((half_played & 1) ? COLOR_TEST_BLUE | COLOR_TEST_BLACK : COLOR_TEST_BLACK | COLOR_TEST_RED);
					break;
				case CARD_ID_CATCH_RELEASE:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLUE | COLOR_TEST_RED | COLOR_TEST_WHITE :
												((half_played & 1) ? COLOR_TEST_BLUE | COLOR_TEST_RED : COLOR_TEST_RED | COLOR_TEST_WHITE);
					break;
				case CARD_ID_DOWN_DIRTY:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_GREEN | COLOR_TEST_BLACK : ((half_played & 1) ? COLOR_TEST_BLACK : COLOR_TEST_GREEN);
					break;
				case CARD_ID_FAR_AWAY:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLACK | COLOR_TEST_BLUE : ((half_played & 1) ? COLOR_TEST_BLUE : COLOR_TEST_BLACK);
					break;
				case CARD_ID_FLESH_BLOOD:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLACK | COLOR_TEST_GREEN | COLOR_TEST_RED :
												((half_played & 1) ? COLOR_TEST_BLACK | COLOR_TEST_GREEN : COLOR_TEST_GREEN | COLOR_TEST_RED);
					break;
				case CARD_ID_GIVE_TAKE:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLUE | COLOR_TEST_GREEN : ((half_played & 1) ? COLOR_TEST_GREEN : COLOR_TEST_BLUE);
					break;
				case CARD_ID_PROFIT_LOSS:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLACK | COLOR_TEST_WHITE : ((half_played & 1) ? COLOR_TEST_WHITE : COLOR_TEST_BLACK);
					break;
				case CARD_ID_PROTECT_SERVE:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLUE | COLOR_TEST_WHITE : ((half_played & 1) ? COLOR_TEST_WHITE : COLOR_TEST_BLUE);
					break;
				case CARD_ID_READY_WILLING:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLACK | COLOR_TEST_GREEN | COLOR_TEST_WHITE :
												((half_played & 1) ? COLOR_TEST_GREEN | COLOR_TEST_WHITE : COLOR_TEST_BLACK | COLOR_TEST_WHITE);
					break;
				case CARD_ID_TOIL_TROUBLE:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLACK | COLOR_TEST_RED : ((half_played & 1) ? COLOR_TEST_BLACK : COLOR_TEST_RED);
					break;
				case CARD_ID_TURN_BURN:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_BLUE | COLOR_TEST_RED : ((half_played & 1) ? COLOR_TEST_BLUE : COLOR_TEST_RED);
					break;
				case CARD_ID_WEAR_TEAR:
					result = (half_played & 1) && (half_played & 2) ? COLOR_TEST_WHITE | COLOR_TEST_RED : ((half_played & 1) ? COLOR_TEST_RED : COLOR_TEST_WHITE);
					break;
				//Amonkhet Block - Aftermath
				case CARD_ID_START_FINISH:
					result = (half_played == 1) ? COLOR_TEST_WHITE : (half_played == 2) ? COLOR_TEST_BLACK : COLOR_TEST_WHITE | COLOR_TEST_BLACK;
					break;
				case CARD_ID_REDUCE_RUBBLE:
					result = (half_played == 1) ? COLOR_TEST_BLUE : (half_played == 2) ? COLOR_TEST_RED : COLOR_TEST_BLUE | COLOR_TEST_RED;
					break;
				case CARD_ID_DESTINED_LEAD:
					result = (half_played == 1) ? COLOR_TEST_BLACK : (half_played == 2) ? COLOR_TEST_GREEN : COLOR_TEST_BLACK | COLOR_TEST_GREEN;
					break;
				case CARD_ID_ONWARD_VICTORY:
					result = (half_played == 1) ? COLOR_TEST_RED : (half_played == 2) ? COLOR_TEST_WHITE : COLOR_TEST_RED | COLOR_TEST_WHITE;
					break;
				case CARD_ID_SPRING_MIND:
					result = (half_played == 1) ? COLOR_TEST_GREEN : (half_played == 2) ? COLOR_TEST_BLUE : COLOR_TEST_GREEN | COLOR_TEST_BLUE;
					break;
				case CARD_ID_PREPARE_FIGHT:
					result = (half_played == 1) ? COLOR_TEST_WHITE : (half_played == 2) ? COLOR_TEST_GREEN : COLOR_TEST_WHITE | COLOR_TEST_GREEN;
					break;
				case CARD_ID_FAILURE_COMPLY:
					result = (half_played == 1) ? COLOR_TEST_BLUE : (half_played == 2) ? COLOR_TEST_WHITE : COLOR_TEST_BLUE | COLOR_TEST_WHITE;
					break;
				case CARD_ID_RAGS_RICHES:
					result = (half_played == 1) ? COLOR_TEST_BLACK : (half_played == 2) ? COLOR_TEST_BLUE : COLOR_TEST_BLACK | COLOR_TEST_BLUE;
					break;
				case CARD_ID_CUT_RIBBONS:
					result = (half_played == 1) ? COLOR_TEST_RED : (half_played == 2) ? COLOR_TEST_BLACK : COLOR_TEST_RED | COLOR_TEST_BLACK;
					break;
				case CARD_ID_HEAVEN_EARTH:
					result = (half_played == 1) ? COLOR_TEST_GREEN : (half_played == 2) ? COLOR_TEST_RED : COLOR_TEST_GREEN | COLOR_TEST_RED;
					break;
				case CARD_ID_CONSIGN_OBLIVION:
					result = (half_played == 1) ? COLOR_TEST_BLUE : (half_played == 2) ? COLOR_TEST_BLACK : COLOR_TEST_BLUE | COLOR_TEST_BLACK;;
					break;
				case CARD_ID_CLAIM_FAME:
					result = (half_played == 1) ? COLOR_TEST_BLACK : (half_played == 2) ? COLOR_TEST_RED : COLOR_TEST_BLACK | COLOR_TEST_RED;
					break;
				case CARD_ID_STRUGGLE_SURVIVE:
					result = (half_played == 1) ? COLOR_TEST_RED : (half_played == 2) ? COLOR_TEST_GREEN : COLOR_TEST_RED | COLOR_TEST_GREEN;
					break;
				case CARD_ID_APPEAL_AUTHORITY:
					result = (half_played == 1) ? COLOR_TEST_GREEN : (half_played == 2) ? COLOR_TEST_WHITE : COLOR_TEST_GREEN | COLOR_TEST_WHITE;
					break;
				case CARD_ID_LEAVE_CHANCE:
					result = (half_played == 1) ? COLOR_TEST_WHITE : (half_played == 2) ? COLOR_TEST_RED : COLOR_TEST_WHITE | COLOR_TEST_RED;
					break;
				case CARD_ID_REASON_BELIEVE:
					result = (half_played == 1) ? COLOR_TEST_BLUE : (half_played == 2) ? COLOR_TEST_GREEN : COLOR_TEST_BLUE | COLOR_TEST_GREEN;
					break;
				case CARD_ID_GRIND_DUST:
					result = (half_played == 1) ? COLOR_TEST_BLACK : (half_played == 2) ? COLOR_TEST_WHITE : COLOR_TEST_BLACK | COLOR_TEST_WHITE;
					break;
				case CARD_ID_DRIVEN_DESPAIR:
					result = (half_played == 1) ? COLOR_TEST_GREEN : (half_played == 2) ? COLOR_TEST_BLACK : COLOR_TEST_GREEN | COLOR_TEST_BLACK;
					break;
				case CARD_ID_FARM_MARKET:
					result = (half_played == 1) ? COLOR_TEST_WHITE : (half_played == 2) ? COLOR_TEST_BLUE : COLOR_TEST_WHITE | COLOR_TEST_BLUE;
					break;
				case CARD_ID_REFUSE_COOPERATE:
					result = (half_played == 1) ? COLOR_TEST_RED : (half_played == 2) ? COLOR_TEST_BLUE : COLOR_TEST_RED | COLOR_TEST_BLUE;
					break;
				// Guilds of Ravnica Block split cards are the same color on both sides
				default:
					break;
		}
	}
	return result;
}

// Use this only for checking few cards in a row, otherwise store get_global_color_hack in a variable and use get_color_by_internal_id_no_hack

// A shim between get_color() and get_color_by_internal_id().

int pick_creature_to_regen(target_definition_t td){
	if( pick_target(&td, "TARGET_CREATURE_TO_REGEN") ){
		card_instance_t *instance = get_card_instance(td.player, td.card);
		while( spell_fizzled != 1 ){
			card_instance_t *creature = get_card_instance(instance->targets[0].player, instance->targets[0].card);
			if( creature->kill_code == KILL_DESTROY && !(creature->token_status & STATUS_CANNOT_REGENERATE) ){
				break;
			}
			pick_target(&td, "TARGET_CREATURE_TO_REGEN");
		}
		if( spell_fizzled != 1 ){
			return 1;
		}
	}
	return 0;
}

static int split_cards_cmc_table(int player, int card){
	// For putting things simple, we'll always assume that the CMC we get from any other zone aside from STATE_IN_PLAY is the lesser.
	int csvid = player != -1 ? get_id(player, card) : cards_data[card].id;
	int half_played = player != -1 ? get_card_instance(player, card)->info_slot : 0;

	return split_cards_cmc_table_by_id(csvid, half_played);
}

int get_cmc_by_id(int id){

	if( has_no_mana_cost(-1, get_internal_card_id_from_csv_id(id) ) ){
	   return 0;
	}

	card_ptr_t* c = cards_ptr[ id ];

  int result = c->req.req_black + c->req.req_blue + c->req.req_green + c->req.req_red + c->req.req_white;
  int cless = c->req.req_colorless;

  if (cless == 40 ){
		cless = 0;
	}
	result+=cless;
	int result_split_card = split_cards_cmc_table_by_id(id, 0);
	return result_split_card > -1 ? result_split_card : result;
}

int paying_mana(void){
	return !unknown62BCEC || needed_mana_colors;
}

// A permanent legacy effect that does nothing.
int empty(int player, int card, event_t event){
	/* (While this sometimes has an address assigned in ManalinkEh.asm, it's not referenced by ct_all.csv or the exe; it's used as a placeholder when an address
	 * is freed.) */
	return 0;
}

// A legacy effect that does nothing except get removed at end of turn.
int empty_until_eot(int player, int card, event_t event)
{
  if (event == EVENT_CLEANUP)
	kill_card(player, card, KILL_EXILE);

  return 0;
}

// Just like reanimate_permanent(), but attach an effect with function effect_fn to the animated permanent before putting it into play.

// Just like reanimate_permanent_with_effect(), but also add a counter to it before putting it into play.

// Just like reanimate_permanent(), but call an artibtrary function on {player,card} just before it's put on the battlefield.
// (source_of_effect_player, source_of_effect_card, player_who_control_reanimated_permanent, reanimated_card)

/* The unused eight-argument predecessor was retired; native mass reanimation uses the five-argument recovered worker. */

// did this card just go to a graveyard from play?
int graveyard_from_play(int player, int card, event_t event){
	if(event == EVENT_GRAVEYARD_FROM_PLAY){
		if( affect_me( player, card) && in_play(player, card) ){
			card_instance_t *instance = get_card_instance( player, card);
			if( instance->kill_code != KILL_EXILE && instance->kill_code != 0 ){
				if( ! check_special_flags2(player, card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE) ){
					return 1;
				}
			}
		}
	}
	return 0;
}

// Should be called only before entering or as enters the battlefield

// Should be called if changing types after already being in play.

void cloning_card(int player, int card, event_t event)
{
  if (event == EVENT_CHANGE_TYPE && affect_me(player, card)
	  && !(land_can_be_played & LCBP_DURING_EVENT_CHANGE_TYPE_SECOND_PASS))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (instance->targets[12].card != -1)
		event_result = instance->targets[12].card;
	}
}

// t_player and t_card only need to be initialized during EVENT_RESOLVE_SPELL.
void enters_the_battlefield_as_copy_of(int player, int card, event_t event, int t_player, int t_card)
{
  cloning_card(player, card, event);

  if (event == EVENT_RESOLVE_SPELL && t_card >= 0)
	{
	  cloning(player, card, t_player, t_card);

	  card_instance_t* instance = get_card_instance(player, card);

	  instance->regen_status |= KEYWORD_RECALC_CHANGE_TYPE;
	  get_abilities(player, card, EVENT_CHANGE_TYPE, -1);

	  call_card_function_i(instance, player, card, EVENT_RESOLVE_SPELL);
	  dispatch_event(player, card, EVENT_ENTERING_THE_BATTLEFIELD_AS_CLONE);
	}
}

// As enters_the_battlefield_as_copy_of(), but prompts for a target.  Returns nonzero if copies.  td only needs to be initialized during EVENT_RESOLVE_SPELL.

// Common case of enters_the_battlefield_as_copy_of_any().

// Shapeshifts a single permanent.

// Shapeshifts all cards matching test and controlled by t_player (or ANYBODY).

void cannot_be_countered(int player, int card, event_t event){
	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		get_card_instance(player, card)->token_status |= STATUS_CANNOT_BE_COUNTERED;
	}
	return;
}

int get_cost_for_propaganda_like_effect(int player, int card){
	int csvid = get_id(player, card);
	int tax = 0, annex_count = 0;
	switch( csvid ){
			case CARD_ID_SPHERE_OF_SAFETY:
				tax = count_subtype(player, TYPE_ENCHANTMENT, -1);
				break;

			case CARD_ID_PROPAGANDA:
			case CARD_ID_ELEPHANT_GRASS:
			case CARD_ID_GHOSTLY_PRISON:
			case CARD_ID_WINDBORN_MUSE:
			case CARD_ID_KOSKUN_FALLS:
				tax = 2;
				break;

			case CARD_ID_BAIRD_STEWARD_OF_ARGIVE:
				tax = 1;
				break;

			case CARD_ID_ARCHANGEL_OF_TITHES:
			{
				if( ! is_tapped(player, card) ){
					tax = 1;
				}
				break;
			}

			case CARD_ID_COLLECTIVE_RESTRAINT:
				tax = count_domain(player, card);
				break;

			case CARD_ID_NORNS_ANNEX:
				annex_count = 1;
				break;

			case CARD_ID_WAR_TAX:
			{
					card_instance_t *this = get_card_instance(player, card);
					if( this->targets[1].player > 0 ){
						tax = this->targets[1].player;
					}
					break;
			}
			default:
				break;
	}

	int result = 0;
	SET_BYTE0(result)+=tax;
	SET_BYTE1(result)+=annex_count;
	return result;
}

void tax_attack(int player, int card, event_t event){

	if( trigger_condition == TRIGGER_PAY_TO_ATTACK && current_phase == PHASE_DECLARE_ATTACKERS && current_turn == 1-player &&
		forbid_attack == 0 && ! (is_humiliated(player, card, AL_STATIC))
	  ){
		if( affect_me( trigger_cause_controller, trigger_cause ) && reason_for_trigger_controller == affected_card_controller ){
			if( check_special_flags(trigger_cause_controller, trigger_cause, SF_ATTACKING_PWALKER) ){
				switch( get_id(player, card) ){
					case CARD_ID_PROPAGANDA:
					case CARD_ID_GHOSTLY_PRISON:
					case CARD_ID_WINDBORN_MUSE:
					case CARD_ID_KOSKUN_FALLS:
					case CARD_ID_ELEPHANT_GRASS:
					case CARD_ID_COLLECTIVE_RESTRAINT:
						return;
				}
			}
			int result = get_cost_for_propaganda_like_effect(player, card);
			int tax = BYTE0(result);
			int annex_count = BYTE1(result);

			if(event == EVENT_TRIGGER){
				event_result |= 2;
			}
			else if( event == EVENT_RESOLVE_TRIGGER){
					if( annex_count == 0 ){
						if( has_mana(1-player, COLOR_ANY, tax) ){
							int choice = do_dialog(1-player, player, card, -1, -1, " Pay to attack\n Don't Pay\n", 0);
							if( choice == 0 ){
								charge_mana_while_resolving(player, card, EVENT_RESOLVE_TRIGGER, 1-player, COLOR_COLORLESS, tax);
								if( spell_fizzled != 1 ){
									return;
								}
							}
						}
					}
					else{
						if( has_phyrexian_mana(1-player, MANACOST_XW(tax, annex_count), 0)){
							int choice = do_dialog(1-player, player, card, -1, -1, " Pay to attack\n Don't Pay\n", 0);
							if( choice == 0 ){
								if( charge_phyrexian_mana(1-player, card, event, MANACOST_XW(tax, annex_count), 0) ){
									return;
								}
							}
						}
					}
					forbid_attack = 1;
			}
		}
	}
}

int skip_your_draw_step(int player, event_t event){
	if(event == EVENT_CHECK_SKIP_DRAW_STEP && player == current_turn){
		event_result = 1;
	}
	return 1;
}

// fmt should have exactly one %s in it to receive the color text.  Returns a pointer to a static buffer.

// As get_sleighted_color_text(), but fmt should have exactly two %s in it.

/* fmt should have exactly one %s, %a, or %l in it to receive the land text for each subtype provided as a variable argument.  (%a will insert a "a " or "an "
 * before the land text as approriate; %l will make unhacked land text all lowercase, appropriate for e.g. a landwalk ability rather than a type name.)  Returns
 * a pointer to a static buffer.  Each variable argument can be a SUBTYPE_*, HARDCODED_SUBTYPE_*, or COLOR_*. */

// Just like get_type(), but the iid is already known (and possibly may not be easily determinable from just player/card, for instance if it's left play)

static int actually_has_a_card_in_hand(int player){
	int c;
	for (c = 0; c < active_cards_count[player]; ++c){
		if (in_hand(player, c)){
			return 1;
		}
	}
	return 0;
}

int pick_card_from_graveyard(int player, int target_graveyard, const char * message){

	return show_deck( player, get_grave(target_graveyard), 500, message, 0, str_Done );
}

int changeling_switcher(int player, int card, event_t event){

   if( event == EVENT_ABILITIES && affect_me(player, card) ){
	   event_result |= KEYWORD_CHANGELING;
   }

   return 0;
}

int generic_creature_with_activated_tapsubtype_ability(int player, int card, event_t event, subtype_t subtype, int howmany, int illegalstate1, int illegalstate2){
  card_instance_t *instance = get_card_instance(player, card);

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);
  td.allowed_controller = player;
  td.preferred_controller = player;
  td.required_subtype = subtype;
  td.illegal_abilities = 0;
  td.illegal_state = illegalstate1 | illegalstate2;
  td.allow_cancel = 0;

  target_definition_t td1;
  default_target_definition(player, card, &td1, TYPE_CREATURE);
  td1.allowed_controller = player;
  td1.preferred_controller = player;
  td1.illegal_abilities = 0;
  td1.allow_cancel = 0;
  td1.illegal_state = illegalstate1 | illegalstate2;
  td1.required_abilities = KEYWORD_CHANGELING;

  if( event == EVENT_CAN_ACTIVATE &&
	  (target_available(player, card, &td) + target_available(player, card, &td1) >= howmany)   ){
	return 1;
  }

  if( event == EVENT_ACTIVATE){
	 int stop = 0;
	 int test = 0;
	 while( stop != 1 ){
		   if( can_target(&td) && pick_target(&td, "TARGET_CREATURE") ){
			  tap_card(instance->targets[0].player, instance->targets[0].card);
			  test++;
		   }
		   else if( can_target(&td1) && pick_target(&td1, "TARGET_CREATURE") ){
				   tap_card(instance->targets[0].player, instance->targets[0].card);
				   test++;

		   }

		   if( test == howmany ){
			  stop = 1;
		   }

	}

  }

  return 0;
 }

int specific_spell_played(int player, int card, event_t event, int t_player, int trigger_mode, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5){

	if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) && player == reason_for_trigger_controller &&
		!(is_humiliated(player, card, AL_TRIG)) && (t_player == ANYBODY || trigger_cause_controller == t_player) &&
		!is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) && ! is_token(trigger_cause_controller, trigger_cause) &&
		make_test_in_play(trigger_cause_controller, trigger_cause, -1, type, flag1, subtype, flag2, color, flag3, id, flag4, cc, flag5)
	  ){
		if(event == EVENT_TRIGGER){
			if (trigger_mode == RESOLVE_TRIGGER_DUH){
				trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			card_instance_t* instance = get_card_instance(player, card);
			instance->targets[1].player = trigger_cause_controller;
			instance->targets[1].card = trigger_cause;
			return 1;
		}
	}
	return 0;
}

int new_specific_spell_played(int player, int card, event_t event, int t_player, int trigger_mode, test_definition_t* this_test/*optional*/){

	if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) && player == reason_for_trigger_controller &&
		!(is_humiliated(player, card, AL_TRIG)) && (t_player == ANYBODY || trigger_cause_controller == t_player) &&
		!is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) && ! is_token(trigger_cause_controller, trigger_cause) &&
		(!this_test || new_make_test_in_play(trigger_cause_controller, trigger_cause, -1, this_test))
	  ){
		if(event == EVENT_TRIGGER){
			if (trigger_mode == RESOLVE_TRIGGER_DUH){
				trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			card_instance_t* instance = get_card_instance(player, card);
			instance->targets[1].player = trigger_cause_controller;
			instance->targets[1].card = trigger_cause;
			return 1;
		}
	}
	return 0;
}

int metamorphosis(int player, int card, type_t selected_type, kill_t kill_code){

	kill_card(player, card, kill_code);

	test_definition_t this_test;
	default_test_definition(&this_test, selected_type);
	return reveal_card_until_you_reveal_test(player, player, &this_test, RCUYRT_PUT_TEST_INTO_PLAY | RCUYRT_SHUFFLE_REST | RCUYRT_RETURN_ADDED_CARD);
}

int impulse_effect(int player, int amount, int whattodo){
	//  whattodo = 0 --> Impulse-like effect (add the selected card to hand and put the rest on bottom)
	//  whattodo = 1 --> Impulse-like effect, but put the selected card on the top of library
	//  whattodo = 2 --> add the selected card to hand and leave the rest on the top.
	//  whattodo = 3 --> Impulse-like effect, but put the selected card on the bottom in a random order

	int *deck = deck_ptr[player];
	int card_added = -1;
	if( count_deck(player) < amount ){
		amount = count_deck(player);
	}
	if (amount <= 0){
		return 0;
	}
	if( deck[0] != -1 ){
		char msg[100] = "Select a card.";
		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_ANY, msg);
		this_test.create_minideck = amount;
		this_test.no_shuffle = 1;

		int selected = new_select_a_card(player, player, TUTOR_FROM_DECK, 1, AI_MAX_VALUE, -1, &this_test);
		card_added = add_card_to_hand(player, deck[selected]);
		remove_card_from_deck(player, selected);
		amount--;

		if( amount > 0 && whattodo != 2){
			if( whattodo == 3 )
				put_top_x_on_bottom_in_random_order(player, amount);
			else
				put_top_x_on_bottom(player, player, amount);
		}

		if( whattodo == 1){
			put_on_top_of_deck(player, card_added);
		}
	}

	return card_added;
}

int count_free_mana(int player, int type){

	int count = active_cards_count[player]-1;
	int free_mana = 0;

	while( count > -1 ){
		  if( in_play(player, count) ){
			  if( get_id(player, count) == CARD_ID_SEMBLANCE_ANVIL ){
				  card_instance_t *leg = get_card_instance(player, count);
				  if( leg->info_slot & type ){
					  free_mana+=2;
				  }
			  }
			  if( get_id(player, count) == CARD_ID_HELM_OF_AWAKENING ){
				  free_mana+=1;
			  }
		  }
		  count--;
	}

  return free_mana;
}

int count_attackers(int player)
{
  int c, result = 0;
  for (c = 0; c < active_cards_count[player]; ++c)
	if (in_play_and_attacking(player, c))
	  ++result;

  return result;
}

int count_attackers_non_planeswalker(int player)
{
  int c, result = 0;
  for (c = 0; c < active_cards_count[player]; ++c)
	if (in_play_and_attacking(player, c) && !check_special_flags(player, c, SF_ATTACKING_PWALKER))
	  ++result;

  return result;
}

/* If player == whose_deck or player is an AI (actual AI, or AI speculating for a human player), then returns a color_t of the most common color in whose_deck's
 * library.  If player is a human and whose_deck isn't his, then always returns COLOR_BLACK.  If player is -1, then returns a color_test_t of the two most
 * common colors in whose_deck's library. */

int select_a_protection(int player){

  int ai_choice = 0;

  if( player == AI ){
	 ai_choice = get_deck_color(player, 1-player);
  }

  int color = choose_a_color(player, ai_choice);
  int keyword = KEYWORD_PROT_BLACK;

  if( color == 2 ){
	 keyword = KEYWORD_PROT_BLUE;
  }
  else if( color == 3 ){
		  keyword = KEYWORD_PROT_GREEN;
  }
  else if( color == 4 ){
		  keyword = KEYWORD_PROT_RED;
  }
  else if( color == 5 ){
		  keyword = KEYWORD_PROT_WHITE;
  }

  return keyword;
}

int sacrifice_at_end_of_combat(int player, int card, event_t event)
{
	if (end_of_combat_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY)){
		card_instance_t* instance = get_card_instance(player, card);
		if( ! check_state(instance->damage_target_player, instance->damage_target_card, STATE_OUBLIETTED) ){
			kill_card(instance->damage_target_player, instance->damage_target_card, KILL_SACRIFICE);
		}
		kill_card(player, card, KILL_EXILE);
	}

  return 0;
}

int remove_at_eot(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	if( eot_trigger(player, card, event) ){
		int p = instance->targets[0].player;
		int c = instance->targets[0].card;
		if( ! check_state(p, c, STATE_OUBLIETTED) ){
			kill_card(p, c, KILL_EXILE);
		}
		else{
			kill_card(player, card, KILL_SACRIFICE);
		}
	}
	return 0;
}

int total_playable_lands(int player)
{
	int total = 1;
	CYCLE_ALL_CARDS(p, c,{
							if( in_play(p, c) && (is_what(p, c, TYPE_EFFECT) || ! is_humiliated(p, c, AL_STATIC)) ){
								int csvid = get_id(p, c);
								switch( csvid ){
									    case CARD_ID_GHIRAPUR_ORRERY:
										case CARD_ID_RITES_OF_FLOURISHING:
										case CARD_ID_STORM_CAULDRON:
											total++;
											break;
										case CARD_ID_AESI_TYRANT_OF_GYRE_STRAIT:
										case CARD_ID_DRYAD_OF_THE_ILYSIAN_GROVE:
										case CARD_ID_EXPLORATION:
										case CARD_ID_ORACLE_OF_MUL_DAYA:
										case CARD_ID_MINA_AND_DENN_WILDBORN:
										case CARD_ID_THE_GITROG_MONSTER:
										case CARD_ID_WAYWARD_SWORDTOOTH:
											total += (p == player ? 1 : 0);
											break;
										case CARD_ID_AZUSA_LOST_BUT_SEEKING:
											total += (p == player ? 2 : 0);
											break;
										case 903:
										{
											card_instance_t *inst = get_card_instance(p, c);
											if( inst->internal_card_id == LEGACY_EFFECT_CUSTOM &&
												inst->info_slot_fn == check_playable_lands_legacy )
											{
												switch (inst->display_pic_csv_id)
												{
													case CARD_ID_EXPLORE:
													case CARD_ID_KIORA_THE_CRASHING_WAVE:
													case CARD_ID_SCALE_THE_HEIGHTS:
													case CARD_ID_THIS_WORLD_BELONGS_TO_ME:
													case CARD_ID_URBAN_EVOLUTION:
														total += (p == player ? 1 : 0);
														break;
													case CARD_ID_JOURNEY_OF_DISCOVERY:
														total += (p == player ? 2 : 0);
														break;
													case CARD_ID_SUMMER_BLOOM:
														total += (p == player ? 3 : 0);
														break;
												}
											}
											break;
										}
								}
							}
						}
	);

	if (total == 1){
		player_bits[player] &= ~PB_COUNT_TOTAL_PLAYABLE_LANDS;
	}

	return total;
}

void check_playable_lands(int player)
{
	player_bits[player] |= PB_COUNT_TOTAL_PLAYABLE_LANDS;
}

int check_playable_lands_legacy(int player, int card, event_t event){

	player_bits[player] |= PB_COUNT_TOTAL_PLAYABLE_LANDS;

	if( eot_trigger(player, card, event) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int generic_painland(int player, int card, event_t event)
{
  /* |T: Add |1 to your mana pool.
   * |T: Add |C1 or |C2 to your mana pool. ~ deals 1 damage to you. */

  if (event == EVENT_CAN_ACTIVATE)
	{
	  if (IS_AI(player) && life[player] <= 1 && !(get_card_instance(player, card)->mana_color & COLOR_TEST_COLORLESS))
		return 0;
	}

  if (event == EVENT_ACTIVATE)
	{
	  color_test_t colors = (get_card_instance(player, card)->mana_color | mana_colors_added[player]);
	  if (IS_AI(player) && life[player] <= 1 && (colors & COLOR_TEST_COLORLESS))
		produce_mana_tapped_all_one_color(player, card, (COLOR_TEST_COLORLESS | mana_colors_added[player]), 1);
	  else
		{
		  produce_mana_tapped_all_one_color(player, card, colors, 1);
		  if( check_special_flags2(player, card, SF2_CONTAMINATION) ){
			int ok_colors = 0;
			color_t c;
			for (c = COLOR_COLORLESS; c <= COLOR_ARTIFACT; ++c){
				if( (COLOR_TEST_COLORLESS | mana_colors_added[player]) & c ){
					ok_colors |= color_to_color_test(mana_color_override[player][c]);
					if (chosen_colors & ~ok_colors)
						damage_player(player, 1, player, card);
				}
			}
		  }
		  else if (chosen_colors & ~(COLOR_TEST_COLORLESS|mana_colors_added[player]))
			damage_player(player, 1, player, card);
		}
	}
  else if (event == EVENT_COUNT_MANA && affect_me(player, card))
	{
	  if (CAN_TAP_FOR_MANA(player, card))
		{
			if (check_special_flags2(player, card, SF2_CONTAMINATION)){
				color_test_t colors = (get_card_instance(player, card)->mana_color|mana_colors_added[player]);
				if (IS_AI(player) && life[player] <= 1){
					if (colors & COLOR_TEST_COLORLESS)
					declare_mana_available(player, mana_color_override[player][COLOR_COLORLESS], mana_quantity_override[player][COLOR_COLORLESS] > -1 ? mana_quantity_override[player][COLOR_COLORLESS] : 1);
				}
				else{
					int mqo = 1;
					color_t c;
					for (c = COLOR_COLORLESS; c <= COLOR_ARTIFACT; ++c){
						if( colors & color_to_color_test(c) && mana_color_override[player][c] ){
							colors &= ~color_to_color_test(c);
							colors |= color_to_color_test(mana_color_override[player][c]);
							if( mana_quantity_override[player][c] > -1 )
								mqo = mana_quantity_override[player][c];
						}
					}
					declare_mana_available_hex(player, colors, mqo);
				}
			}
		  else
			{
			  color_test_t colors = (get_card_instance(player, card)->mana_color|mana_colors_added[player]);
			  if (IS_AI(player) && life[player] <= 1)
				{
				  if (colors & COLOR_TEST_COLORLESS)
					declare_mana_available(player, COLOR_COLORLESS, 1);
				}
			  else
				declare_mana_available_hex(player, colors, 1);
			}
		}
	}
  else
	return mana_producer(player, card, event);

  return 0;
}

int effect_defender_can_attack_until_eot(int player, int card, event_t event){
	if (event == EVENT_ABILITIES){
		card_instance_t* instance = get_card_instance(player, card);
		if (instance->damage_target_player >= 0){
			get_card_instance(instance->damage_target_player, instance->damage_target_card)->token_status |= STATUS_WALL_CAN_ATTACK;
		}
	}
	if (event == EVENT_CLEANUP || event == EVENT_SHOULD_AI_PLAY){
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}

// Also suitable as part of an enchantment
int effect_cannot_attack(int player, int card, event_t event)
{
  if (event == EVENT_ABILITIES && in_play(player, card))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  cannot_attack(instance->damage_target_player, instance->damage_target_card, event);
	}

	return 0;
}

int effect_cannot_attack_until_eot(int player, int card, event_t event)
{
  effect_cannot_attack(player, card, event);

  if (event == EVENT_CLEANUP || event == EVENT_SHOULD_AI_PLAY)
	kill_card(player, card, KILL_EXILE);

  return 0;
}

void enters_the_battlefield_with_counters(int player, int card, event_t event, counter_t type, int number)
{
	/* card_ivy_elemental() and no doubt plenty of others rely on this having its main effect in EVENT_CAST_SPELL.
	 * (Is there really no later time it can be done reliably?) */
	if( number > 0 && (event == EVENT_CAST_SPELL || event == EVENT_ENTERING_THE_BATTLEFIELD_AS_CLONE) && affect_me(player, card) &&
		! check_special_flags2(player, card, SF2_FACE_DOWN_DUE_TO_MANIFEST)
	  ){
		++hack_silent_counters;
		add_counters(player, card, player, card, type, number);
		--hack_silent_counters;
	}
}

int count_nonbasic_lands(int player){

	int result = 0;
	int i;
	for(i=0; i<2; i++){
		if( player == 2 || i == player ){
			int count = 0;
			while( count < active_cards_count[i] ){
				   if( in_play(i, count) && is_what(i, count, TYPE_LAND) && ! is_basic_land(i, count) ){
					   result++;
				   }
				   count++;
			}
		}
	}

	return result;
}

int control_nonbasic_land(int player){

	int count = 0;
	while( count < active_cards_count[player] ){
		   if( in_play(player, count) && is_what(player, count, TYPE_LAND) && ! is_basic_land(player, count) ){
			   return 1;
		   }
		   count++;
	}

	return 0;
}

int control_basic_land(int player){
	if( player != 2 ){
		int count = 0;
		while( count < active_cards_count[player] ){
				if( in_play(player, count) && is_what(player, count, TYPE_LAND) && is_basic_land(player, count) ){
					return 1;
				}
				count++;
		}
		return 0;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			int count = 0;
			while( count < active_cards_count[i] ){
					if( in_play(i, count) && is_what(i, count, TYPE_LAND) && is_basic_land(i, count) ){
						return 1;
					}
					count++;
			}
		}
		return 0;
	}
	return 0;
}

int check_base_value_for_ai(int card, int conf_base_value, int mode){
	// Mode = 1 -> Select the greatest
	// Mode = -1 -> Select the lowest

	if( card < 0 ){
		return 0;
	}

	int base_value = get_base_value(-1, cards_data[card].id);
	if( mode == 1 && base_value > conf_base_value ){
		return 1;
	}
	if( mode == -1 && base_value < conf_base_value ){
		return 1;
	}
	return 0;
}

int player_reveals_x_and_discard(int t_player, int who_choses, int howmany, int effect, int ai_selection_mode, int type, int flag1,
					int subtype, int flag2, int color, int flag3, int id, int flag4, int cmc, int flag5
  ){
	// The function will return the CSV ID of the discarded card, unless otherwise noted.
	// effect = 1 -> Discard
	// effect = 2 -> Exile
	// effect = 4 -> Used for Karn Liberated (AI will chosse the less AI Base value among non-permanents).
	// effect = 8 -> Select a card to play from opponent's hand. Will return the CARD value, not the CSV ID.
	// effect = 16 -> Select a creature or a planeswalker (Despise)

	test_definition_t this_test;
	default_test_definition(&this_test, type);
	this_test.type_flag = flag1;
	this_test.subtype = subtype;
	this_test.subtype_flag = flag2;
	this_test.color = color;
	this_test.color_flag = flag3;
	this_test.id = id;
	this_test.id_flag = flag4;
	this_test.cmc = cmc;
	this_test.cmc_flag = flag5;

	test_definition_t this_test2;
	default_test_definition(&this_test2, TYPE_ANY);

	int count = 0;
	int initial_index = 0;
	int hand_index = 0;
	int initial_hand[50];
	int ai_hand[50];

	if( howmany > hand_count[t_player] ){
		howmany = hand_count[t_player];
	}
	while( count < active_cards_count[t_player] ){
		   if( in_hand(t_player, count) ){
			   card_instance_t *crd = get_card_instance(t_player, count);
			   initial_hand[initial_index] = crd->internal_card_id;
			   initial_index++;
		   }
		   count++;
	}

	count = 0;
	int selected = -1;
	while( count < howmany ){
			selected = -1;
			selected = select_card_from_zone(t_player, t_player, initial_hand, initial_index, 1, AI_MIN_VALUE, -1, &this_test2);
			if( selected != -1 ){
				ai_hand[hand_index] = initial_hand[selected];
				hand_index++;
				int i;
				for(i=selected; i<(initial_index-1); i++){
					initial_hand[i] = initial_hand[i+1];
				}
				initial_index--;
				count++;
			}
	}

	int result = 0;
	selected = select_card_from_zone(who_choses, t_player, ai_hand, hand_index, 1, AI_MAX_VALUE, -1, &this_test);

	if( selected == -1 ){
		return -1;
	}

	count = active_cards_count[t_player]-1;
	while( count > -1 ){
		   if( in_hand(t_player, count) ){
			   card_instance_t *crd = get_card_instance(t_player, count);
			   if( crd->internal_card_id == ai_hand[selected] ){
				   result = get_id(t_player, count);
				   if( effect & 1 ){
					   new_discard_card(t_player, count, who_choses, 0);
				   }
				   if( effect & 2 ){
						rfg_card_in_hand(t_player, count);
				   }
				   if( effect & 32 ){
						put_on_top_of_deck(t_player, count);
				   }
				   if( effect & 4 || effect & 64 ){
					   result = count;
				   }
				   break;
			   }
		   }
		   count--;
	}

	return result;
}

void default_ec_definition(int t_player, int who_choses, ec_definition_t *this_definition){
	this_definition->target_player = t_player;
	this_definition->who_choses = who_choses;
	this_definition->effect = EC_DISCARD;
	this_definition->qty = 1;
	this_definition->cards_to_reveal = 0;
	this_definition->ai_selection_mode = AI_MAX_VALUE;
	this_definition->special_selection_function = NULL;
}

int check_battlefield_for_id(int player, int id){

	if( id < 0 ){
		return 0;
	}

	int i;
	for(i=0; i<2; i++){
		if( player == i || player == 2 ){
			int count = 0;
			while( count < active_cards_count[i] ){
					if( in_play(i, count) && get_id(i, count) == id && !(is_humiliated(i, count, AL_STATIC)) ){
						// this should be right 99% of the cases, since an "humiliated" card lose all abilities
						return 1;
					}
					count++;
			}
		}
	}

	return 0;
}

int locate_id(int player, int id){

	int i;
	for(i=0; i<2; i++){
		if( player == 2 || i == player ){
			int count = 0;
			while( count < active_cards_count[i] ){
					if( in_play(i, count) && get_id(i, count) == id ){
						return count;
					}
					count++;
			}
		}
	}
	return -1;
}

int check_battlefield_for_targettable_id(int player, int card, int t_player, int id, int mode){

	if( id == -1 ){
		return 0;
	}

	if( t_player < 2 ){
		int count = 0;
		while( count < active_cards_count[t_player] ){
			   if( in_play(t_player, count) && get_id(t_player, count) == id ){
					if( ! is_protected_from(t_player, count, player, card, IPF_TARGET) ){
						if( mode == 0 ){
							return 1;
						}
						if( mode == 1 ){
							return count;
						}
					}
			   }
			   count++;
		}
	}

	else if( player == 2 ){
			 int i;
			 for(i=0; i<2; i++){
				 int count = 0;
				 while( count < active_cards_count[i] ){
						if( in_play(i, count) && get_id(i, count) == id ){
							if( ! is_protected_from(i, count, player, card, IPF_TARGET) ){
								if( mode == 0 ){
									return 1;
								}
								if( mode == 1 ){
									return count;
								}
							}
						}
						count++;
				 }
			 }
	}

	return 0;
}

void make_all_untargettable(void){

	 int i;
	 for(i=0; i<2; i++){
		 int count = 0;
		 while( count < active_cards_count[i] ){
				if( in_play(i, count) && is_what(i, count, TYPE_CREATURE) ){
					card_instance_t *this = get_card_instance(i, count);
					this->state |= STATE_CANNOT_TARGET;
				}
				count++;
		 }
	 }
}

void remove_untargettable_from_all(void){

	 int i;
	 for(i=0; i<2; i++){
		 int count = 0;
		 while( count < active_cards_count[i] ){
				if( in_play(i, count) && is_what(i, count, TYPE_PERMANENT) ){
					card_instance_t *this = get_card_instance(i, count);
					if( this->state & STATE_CANNOT_TARGET ){
						this->state  &= ~STATE_CANNOT_TARGET;
					}
				}
				count++;
		 }
	 }
}

void nice_creature_to_sacrifice(int player, int card){

	card_instance_t *instance = get_card_instance(player, card);

	if( ! (instance->ext->sp_keywords2 & SP_KEYWORD2_CANNON_FODDER) ){
		instance->ext->sp_keywords2 |= SP_KEYWORD2_CANNON_FODDER;
	}
}

void reveal_target_player_hand(int player ){

	 if (duel_host_is_headless()) return;int cards_array[60];
	 int revealed = 0;
	 int i;
	 for(i=0;i<active_cards_count[player]; i++){
		 if( in_hand(player, i) ){
			 card_instance_t *rev_card = get_card_instance(player, i);
			 cards_array[revealed] = rev_card->internal_card_id;
			 revealed++;
		 }
	 }

	 if( revealed > 0){
		 show_deck( 1-player, cards_array, revealed, "Cards revealed", 0, str_Done );
	 }
}

void symbiotic_creature(int player, int card, event_t event, int token_type, int amount){

	nice_creature_to_sacrifice(player, card);

	if (this_dies_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY)){
		token_generation_t token;
		default_token_definition(player, card, token_type, &token);
		token.qty = amount;
		generate_token(&token);
	}
}

// AI leaves tapped if in_play(targets[1])

// Call as if (choosing_to_untap(player, card, event)) { return should_ai_untap; }.  AI will leave tapped if that return value is 0, otherwise will untap.

int pick_targets_for_multidamage(int player, int card, int max_targets, int damages, target_definition_t *td, const char *prompt){

	card_instance_t *instance = get_card_instance(player, card);

	load_text(0, prompt);
	int trgts = 0;
	if( player != AI || SEAT_IS_REMOTE(1) ){
		int players[2] = {0, 0};
		while( trgts < max_targets && can_target(td) ){
				if( select_target(player, card, td, text_lines[0], &(instance->targets[trgts])) ){
					if( instance->targets[trgts].card == -1 ){
						if( players[instance->targets[trgts].player] != 1 ){
							players[instance->targets[trgts].player] = 1;
							trgts++;
						}
						else{
							if( td->allow_cancel != 0 ){
								break;
							}
						}
					}
					else{
						state_untargettable(instance->targets[trgts].player, instance->targets[trgts].card, 1);
						trgts++;
					}
				}
				else{
					if( td->allow_cancel != 0 ){
						break;
					}
				}
		}
		int i;
		for(i=0; i<trgts; i++){
			if( instance->targets[i].card != -1 ){
				state_untargettable(instance->targets[i].player, instance->targets[i].card, 0);
			}
		}
	}
	else{
		if( td->zone == TARGET_ZONE_CREATURE_OR_PLAYER ){
			instance->targets[0].player = 1-player;
			instance->targets[0].card = -1;
			if( would_validate_target(player, card, td, 0) ){
				trgts++;
			}
		}
		int count = 0;
		while( count < active_cards_count[1-player] && trgts < max_targets ){
				if( in_play(1-player, count) && is_what(1-player, count, TYPE_CREATURE) ){
					if( ! is_protected_from(1-player, count, player, card, IPF_TARGET) &&
						get_toughness(1-player, count) <= damages
					  ){
						instance->targets[trgts].player = 1-player;
						instance->targets[trgts].card = count;
						trgts++;
					}
				}
				count++;
		}

		if( trgts < max_targets && td->allow_cancel == 0 ){
			count = 0;
			while( count < active_cards_count[1-player] && trgts < max_targets ){
					if( in_play(1-player, count) && is_what(1-player, count, TYPE_CREATURE) ){
						if( ! is_protected_from(1-player, count, player, card, IPF_TARGET) &&
							get_toughness(1-player, count) > damages
						  ){
							instance->targets[trgts].player = 1-player;
							instance->targets[trgts].card = count;
							trgts++;
						}
					}
					count++;
			}
		}

		if( trgts < max_targets && td->allow_cancel == 0 ){
			count = 0;
			while( count < active_cards_count[player] && trgts < max_targets ){
					if( in_play(player, count) && is_what(player, count, TYPE_CREATURE) ){
						if( ! is_protected_from(player, count, player, card, IPF_TARGET) &&
							get_toughness(player, count) > damages
						  ){
							instance->targets[trgts+1].player = player;
							instance->targets[trgts+1].card = count;
							trgts++;
						}
					}
					count++;
			}
		}

		if( trgts < max_targets && td->allow_cancel == 0 ){
			count = 0;
			while( count < active_cards_count[player] && trgts < max_targets ){
					if( in_play(player, count) && is_what(player, count, TYPE_CREATURE) ){
						if( ! is_protected_from(player, count, player, card, IPF_TARGET) ){
							instance->targets[trgts+1].player = player;
							instance->targets[trgts+1].card = count;
							trgts++;
						}
					}
					count++;
			}
		}
	}
	return trgts;
}

void multidamage(int player, int card, int num_targets, int damages, target_definition_t *td){
	// requires the definition of targets via the "pick_targets_for_multidamage" function

	if( num_targets < 1 ){
		return;
	}

	card_instance_t *instance = get_card_instance(player, card);

	int i;
	for(i=0; i<num_targets; i++){
		if( validate_target(player, card, td, i) ){
			damage_creature(instance->targets[i].player, instance->targets[i].card, damages, player, card);
		}
	}
}

void nobody_can_attack(int player, int card, event_t event, int t_player)
{
  if (event == EVENT_ATTACK_LEGALITY
	  && (affected_card_controller == t_player || t_player == ANYBODY))
	event_result = 1;
}

static int effect_nobody_can_attack_until_eot(int player, int card, event_t event)
{
	/* Local storage:
	* damage_target_player/damage_target_card: this card can always still attack.
	* targets[1].player: the player who can't attack.
	* targets[1].card: &1: ends at end of turn.
	*                  &2: ends after target player's next declare attackers step or second main phase.
	*                  &4: ends after target player's next declare attackers step; during discard or cleanup, changes to &2.  Suitable for assigning during combat.
	*                  &8: ends at start of controller's next turn
	*                  &16 ends at end of turn of opponents next turn (instead it should end after this and next turn have ended no matter whose turn it is)
	* targets[2].player: number of combat phases to skip (default: 1 or just leave it unset)
	*/

	event_flags |= EA_DECLARE_ATTACK;

	card_instance_t* instance = get_card_instance(player, card);

	if (event == EVENT_ATTACK_LEGALITY
		&& (affected_card_controller == instance->targets[1].player || instance->targets[1].player == ANYBODY)
		&& !affect_me(instance->damage_target_player, instance->damage_target_card))
		event_result = 1;

	if (trigger_condition == TRIGGER_LEAVE_PLAY
		&& trigger_cause_controller == instance->damage_target_player && trigger_cause == instance->damage_target_card)
		instance->damage_target_player = instance->damage_target_card = -1;	// detach (immediately)

	int end_effect = 0;
	if( event == EVENT_CLEANUP && (instance->targets[1].card & 1) )
		end_effect = 1;

	if( event == EVENT_PHASE_CHANGED && (instance->targets[1].card & 2) && current_turn == instance->targets[1].player &&
		(current_phase == PHASE_MAIN2 || current_phase == PHASE_BEFORE_BLOCKING) )
		end_effect = 1;

	if( event == EVENT_PHASE_CHANGED && (instance->targets[1].card & 4) && current_turn == instance->targets[1].player &&
		current_phase == PHASE_BEFORE_BLOCKING )
		end_effect = 1;

	if( event == EVENT_BEGIN_TURN && current_turn == player && (instance->targets[1].card & 8) )
		end_effect = 1;

	if( event == EVENT_BEGIN_TURN ){
		get_card_instance(player, card)->targets[2].card = 66;
	}

	if( event == EVENT_CLEANUP && get_card_instance(player, card)->targets[2].card == 66 && (instance->targets[1].card & 16) ){
		kill_card(player, card, KILL_EXILE);
	}

	if( end_effect )
	{
		if( instance->targets[2].player > 0 ){
			instance->targets[2].player--;
		}
		if( instance->targets[2].player <= 0 ){
			instance->targets[1].card = 0;
			kill_card(player, card, KILL_EXILE);
		}
	}

	if ((instance->targets[1].card & 4) && current_phase > PHASE_MAIN2 && current_turn == instance->targets[1].player)
	{
		instance->targets[1].card &= ~4;
		instance->targets[1].card |= 2;
	}

	return 0;
}

/* Only except_player/except_card, and creatures not controlled by t_player, can attack this turn.  t_player can be 2 for anybody, and except_player/except_card
 * can be -1 to not provide an exception. */
void nobody_can_attack_until_eot(int player, int card, int t_player, int except_player, int except_card)
{
  int leg = (except_card < 0 ? create_legacy_effect(player, card, effect_nobody_can_attack_until_eot)
			 : create_targetted_legacy_effect(player, card, effect_nobody_can_attack_until_eot, except_player, except_card));

  if (leg != -1)
	{
	  card_instance_t* legacy = get_card_instance(player, leg);
	  legacy->targets[1].player = t_player;
	  legacy->targets[1].card = 1;
	}
}

int target_player_skips_his_next_attack_step(int player, int card, int t_player, int this_turn_only)
{
	int leg = create_legacy_effect(player, card, effect_nobody_can_attack_until_eot);

	if (leg != -1)
	{
	  card_instance_t* legacy = get_card_instance(player, leg);
	  legacy->targets[1].player = t_player;
	  legacy->targets[1].card = (current_phase > PHASE_MAIN1 && current_phase < PHASE_MAIN2) ? 4 : 2;
	  if (this_turn_only)
		legacy->targets[1].card |= 1;
	}
	return leg;
}

void nobody_can_attack_until_your_next_turn(int player, int card, int t_player)
{
  int leg = create_legacy_effect(player, card, effect_nobody_can_attack_until_eot);

  if (leg != -1)
	{
	  // Not sure whether it's better or worse to always set this here than to return the legacy and let the caller muck with it.
	  alternate_legacy_text(2, player, leg);

	  card_instance_t* legacy = get_card_instance(player, leg);
	  legacy->targets[1].player = t_player;
	  legacy->targets[1].card = 8;
	}
}

int count_planeswalkers(int player, int mode){

	int result = 0;
	int count = 0;
	while( count < active_cards_count[player] ){
			if( in_play(player, count) && is_planeswalker(player, count) ){
				if( mode == 1 ){
					return 1;
				}
				result++;
			}
			count++;
	}

	return result;
}

void modify_pt_and_abilities(int player, int card, event_t event, int p_mod, int t_mod, int a_mod ){
	if (event == EVENT_CHANGE_TYPE && affect_me(player, card) &&
	    a_mod != -1 && (a_mod & KEYWORD_CHANGELING))
		add_a_subtype(player, card, SUBTYPE_ALL_CREATURES);

	if( event == EVENT_POWER && affect_me(player, card) ){
		if( p_mod > 100 ){
			event_result = (p_mod-100);
		}
		else{
			event_result += p_mod;
		}
	}

	if( event == EVENT_TOUGHNESS && affect_me(player, card) ){
		if( t_mod > 100 ){
			event_result = (t_mod-100);
		}
		else{
			event_result += t_mod;
		}
	}

	if( event == EVENT_ABILITIES && affect_me(player, card) ){
		event_result |= a_mod;
	}
}

void real_set_cost_mod_for_activated_abilities(int player, int card, int mode){
	card_instance_t *instance = get_card_instance(player, card);
	int i;
	if( instance->targets[17].card < 0 ){
		instance->targets[17].card = 0;
	}
	for(i=12+((mode-1)*4); i<12+(mode*4); i++){
		if( !( instance->targets[17].card & (1<<i)) ){
			instance->targets[17].card |= (1<<i);
			break;
		}
	}
}

void set_cost_mod_for_activated_abilities(int player, int card, int mode, test_definition_t *this_test){
	// mode = 1 --> -1 colorless mana (min 1)
	// mode = 2 --> -2 colorless mana (min 1)
	// mode = 3 --> +2 colorless mana
	// mode = 4 --> +3 colorless mana
	// mode = 5 --> +1 colorless mana
	if( card > -1 ){
		real_set_cost_mod_for_activated_abilities(player, card, mode);
	}
	else{
		int i;
		int test = new_get_test_score(this_test);
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = 0;
				while( count < active_cards_count[i] ){
						if( in_play(i, count) && new_make_test_in_play(i, count, test, this_test) ){
							real_set_cost_mod_for_activated_abilities(i, count, mode);
						}
						count++;
				}
			}
		}
	}
}

void real_remove_cost_mod_for_activated_abilities(int player, int card, int mode){
	// mode = 1 --> -1 colorless mana (min 1)
	// mode = 2 --> -2 colorless mana (min 1)
	// mode = 3 --> +2 colorless mana
	// mode = 4 --> +3 colorless mana
	card_instance_t *instance = get_card_instance(player, card);
	int i;
	if( instance->targets[17].card < 0 ){
		instance->targets[17].card = 0;
	}
	for(i=(12+(mode*4))-1; i>(12+((mode-1)*4))-1; i--){
		if( instance->targets[17].card & (1<<i) ){
			instance->targets[17].card &= ~ (1<<i);
			break;
		}
	}
}

void remove_cost_mod_for_activated_abilities(int player, int card, int mode, test_definition_t *this_test){
	// mode = 1 --> -1 colorless mana (min 1)
	// mode = 2 --> -2 colorless mana (min 1)
	// mode = 3 --> +2 colorless mana
	// mode = 4 --> +3 colorless mana
	if( card > -1 ){
		real_remove_cost_mod_for_activated_abilities(player, card, mode);
	}
	else{
		int i;
		int test = new_get_test_score(this_test);
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = 0;
				while( count < active_cards_count[i] ){
						if( in_play(i, count) && new_make_test_in_play(i, count, test, this_test) ){
							real_remove_cost_mod_for_activated_abilities(i, count, mode);
						}
						count++;
				}
			}
		}
	}
}

void phantom_effect(int player, int card, event_t event, int requires_counter){

	if( event == EVENT_PREVENT_DAMAGE && !(is_humiliated(player, card, AL_TRIG)) ){
		card_instance_t *damage= get_card_instance( affected_card_controller, affected_card);
		if( damage->internal_card_id == damage_card &&
			damage->damage_target_card == card && damage->damage_target_player == player && damage->info_slot > 0 &&
			(!requires_counter || count_1_1_counters(player, card) > 0)
          ){
			prevent_damage(affected_card_controller, affected_card, -1);
			remove_1_1_counter(player, card, player, card);
		}
	}
}

int pick_target_by_type(int player, int card, int t_type, int must_select){

	target_definition_t td;
	default_target_definition(player, card, &td, t_type);
	td.allow_cancel = 1-must_select;

	int result = 0;

	if( t_type == TYPE_CREATURE ){
		if( pick_target(&td, "TARGET_CREATURE") ){
			result = 1;
		}
	}
	else if( t_type == TYPE_LAND ){
			if( pick_target(&td, "TARGET_LAND") ){
				result = 1;
			}
	}
	else if( t_type == TYPE_ENCHANTMENT ){
			if( pick_target(&td, "TARGET_ENCHANTMENT") ){
				result = 1;
			}
	}
	else if( t_type == TYPE_ARTIFACT ){
			if( pick_target(&td, "TARGET_ARTIFACT") ){
				result = 1;
			}
	}
	else{
		if( pick_target(&td, "TARGET_PERMANENT") ){
			result = 1;
		}
	}
	return result;
}

int cip_damage_creature(int player, int card, event_t event, target_definition_t *td1, const char *prompt, int amount){

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){

		if( amount == -1 ){
			if( player != AI ){
				amount = choose_a_number(player, "Deal how much damage?", life[player]);
			}
			else{
				amount = life[player]-6;
				if( amount < 0 ){
					amount = 0;
				}
			}
		}

		if( get_id(player, card) == CARD_ID_VOLCANO_HELLION && amount > 0 ){
			int legacy = create_legacy_effect(player, card, &my_damage_cannot_be_prevented);
			card_instance_t *leg = get_card_instance(player, legacy);
			leg->targets[0].player = player;
			leg->targets[0].card = card;
		}
		load_text(0, prompt);
		card_instance_t *instance = get_card_instance(player, card);
		instance->number_of_targets = 0;
		if (can_target(td1) && select_target(player, card, td1, text_lines[0], &(instance->targets[0]))){
			damage_target0(player, card, amount);

			if (get_id(player, card) == CARD_ID_VOLCANO_HELLION){
				damage_player(player, amount, player, card);
			}
		}
	}

	return 0;
}

int get_base_value( int player, int card ){
	int id = -1;
	if( player == -1 ){
		id = cards_data[card].id;
	}
	else{
		id = get_id(player, card);
	}
	card_ptr_t* c = cards_ptr[ id ];
	/*
	if( c->ai_base_value < 1 ){
		return my_base_value_by_id(id);
	}
	*/
	return c->ai_base_value;
}

// Selects total_damage targets, then deals 1 damage to each for each time it was targeted.  Returns number of different targets selected.
int target_and_divide_damage(int player, int card, target_definition_t* td, const char* prompt, int total_damage)
{
  target_definition_t td_default;
  if (!td)
	{
	  default_target_definition(player, card, &td_default, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	  td_default.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
	  td_default.allow_cancel = 0;
	  td = &td_default;
	}

  if (!can_target(td))
	return 0;

  if (!prompt)
	prompt = "TARGET_ANY";

  int mode = 0;
  if (prompt[0] && prompt[1] >= 'a' && prompt[1] <= 'z')	// at least 2 characters, and 2nd is lowercase
	mode = GS_LITERAL_PROMPT;

  card_instance_t* inst = get_card_instance(player, card);
  inst->number_of_targets = 0;

  int i, failed = 0;;
  for (i = 0; i < total_damage; ++i)
	if (!new_pick_target(td, prompt, i, mode))
	  {
		failed = 1;
		break;
	  }
	else if (inst->targets[i].card >= 0)
	  get_card_instance(inst->targets[i].player, inst->targets[i].card)->state |= STATE_TARGETTED;

  for (i = 0; i < inst->number_of_targets; ++i)
	if (inst->targets[i].card >= 0)
	  get_card_instance(inst->targets[i].player, inst->targets[i].card)->state &= ~STATE_TARGETTED;

  if (failed)
	{
	  inst->number_of_targets = 0;
	  return 0;
	}

  inst->number_of_targets = total_damage;
  int rval = divide_damage(player, card, NULL);
  inst->number_of_targets = 0;

  return rval;
}

// Deals 1 damage to each of {player,card}'s targets for each time it was damaged.
int divide_damage(int player, int card, target_definition_t* td)
{
  card_instance_t* inst = get_card_instance(player, card);

  int i, validated = 0;
  for (i = 0; i < inst->number_of_targets; ++i)
	if (inst->targets[i].player >= 0)
	  {
		// Find any repeats of that target, so we deal the full amount of damage in one packet
		int j, dmg = 1;
		for (j = i + 1; j < inst->number_of_targets; ++j)
		  if (inst->targets[j].card == inst->targets[i].card
			  && inst->targets[j].player == inst->targets[i].player)
			{
			  inst->targets[j].player = inst->targets[j].card = -1;	// mark so it won't be processed again
			  ++dmg;
			}

		if (!td || validate_target(player, card, td, i))
		  {
			++validated;
			damage_creature(inst->targets[i].player, inst->targets[i].card, dmg, player, card);
		  }
		else
		  inst->targets[i].player = inst->targets[i].card = -1;
	  }

  return validated;
}

int check_playable_permanents(int player, int p_type, int mode){
	int count = 0;
	int max_value = -1;
	int result = -1;
	while( count < active_cards_count[player] ){
			if( in_hand(player, count) && is_what(player, count, p_type) ){
				int id = get_id(player, count);
				card_ptr_t* c = cards_ptr[ id ];
				if( has_mana_multi(player, c->req.req_colorless, c->req.req_black, c->req.req_blue, c->req.req_green,
					c->req.req_red, c->req.req_white)
				  ){
					card_instance_t *instance = get_card_instance(player, count);
					if( can_legally_play_iid(player, instance->internal_card_id) ){
						if( mode == 1 ){
							return 1;
						}
						if( c->ai_base_value > max_value ){
							max_value = c->ai_base_value;
							result = count;
						}
					}
				}
			}
			count++;
	}
	if( mode == 1 ){
		result = 0;
	}

	return result;
}

/* Returns the number of times {player,card} can activate for the given life and mana cost, multiplied by pump.  If limit is >= 0, it's an additional constraint
 * on the maximum number of times it can activate (e.g., to deal with a cost involving a sacrifice). */

// If p_pump >= 100, adds p_pump-100 +1/+1 counters, doesn't add power, and ignores t_pump.
int generic_shade(int player, int card, event_t event, int life_to_pay, int cless, int black, int blue, int green, int red, int white, int p_pump, int t_pump, int k_pump, int sp_key_pump)
{
  if (event == EVENT_CAN_ACTIVATE
	  && can_use_activated_abilities(player, card)
	  && has_mana_for_activated_ability(player, card, cless, black, blue, green, red, white)
	  && can_pay_life(player, life_to_pay))
	return 1;

  if (event == EVENT_ACTIVATE && charge_mana_for_activated_ability(player, card, cless, black, blue, green, red, white)){
	lose_life(player, life_to_pay);
	if( p_pump <= 0 && t_pump <= 0 && ((k_pump && (check_for_ability(player, card, k_pump) || has_activation_on_stack(player, card))) || (sp_key_pump && (check_for_special_ability(player, card, sp_key_pump) || has_activation_on_stack(player, card)))) )
		ai_modifier -= 55;
  }

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int p = instance->parent_controller, c = instance->parent_card;
	  if (in_play(p, c))
		{
		  if (p_pump < 100)
			pump_ability_until_eot(p, c, p, c, p_pump, t_pump, k_pump, sp_key_pump);
		  else
			{
			  int value = p_pump-100;
			  add_1_1_counters(player, card, p, c, value);

			  if (k_pump || sp_key_pump)
				  pump_ability_until_eot(p, c, p, c, 0, 0, k_pump, sp_key_pump);
			}
		}
	}

  if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
	{
	  int pump;
	  if (p_pump >= 100)
		pump = p_pump - 100;
	  else
		pump = event == EVENT_POW_BOOST ? p_pump : t_pump;

	  return generic_shade_amt_can_pump(player, card, pump, life_to_pay, cless, black, blue, green, red, white, -1);
	}

  return 0;
}

/* Just like generic_shade(), but can't pump abilities or add counters, and sends its effect through pump_until_eot_merge_previous() so they combine into a
 * single effect card.  Requires that the card's effect text uses |n substitutions. */
int generic_shade_merge_pt(int player, int card, event_t event, int life_to_pay, int cless, int black, int blue, int green, int red, int white, int p_pump, int t_pump)
{
  if (event == EVENT_CAN_ACTIVATE
	  && can_use_activated_abilities(player, card)
	  && has_mana_for_activated_ability(player, card, cless, black, blue, green, red, white)
	  && can_pay_life(player, life_to_pay))
	return 1;

  if (event == EVENT_ACTIVATE && charge_mana_for_activated_ability(player, card, cless, black, blue, green, red, white))
	lose_life(player, life_to_pay);

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int p = instance->parent_controller, c = instance->parent_card;
	  if (in_play(p, c))
		pump_until_eot_merge_previous_alt(player, card, p, c, p_pump, t_pump, 1);
	}

  if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
	return generic_shade_amt_can_pump(player, card, event == EVENT_POW_BOOST ? p_pump : t_pump, life_to_pay, cless, black, blue, green, red, white, -1);

  return 0;
}

// If p_pump >= 100, adds p_pump-100 +1/+1 counters, doesn't add power, and ignores t_pump.
int generic_husk(int player, int card, event_t event, int type, int p_pump, int t_pump, int k_pump, int sp_key_pump)
{
  /* Creature
   * Sacrifice a [card type]: ~ gets +[p_pump]/+[t_pump] and gains [k_pump] and [sp_key_pump] until end of turn. */

  if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
	{
	  int pump = event == EVENT_POW_BOOST ? p_pump : t_pump;
	  if (p_pump >= 100)
		pump = p_pump - 100;

	  if (pump <= 0)
		return 0;

	  test_definition_t test;
	  new_default_test_definition(&test, type, "");
	  test.not_me = 1;

	  int num_can_sac = max_can_sacrifice_as_cost(player, card, &test);
	  if (num_can_sac <= 0)
		return 0;

	  return generic_shade_amt_can_pump(player, card, pump, 0, MANACOST0, num_can_sac);
	}

  if (!IS_ACTIVATING(event))
	return 0;

  if (event == EVENT_CAN_ACTIVATE)
	return CAN_ACTIVATE0(player, card) && can_sacrifice_type_as_cost(player, 1, type);

  if (event == EVENT_ACTIVATE
	  && charge_mana_for_activated_ability(player, card, MANACOST0))
	{
	  int sac = controller_sacrifices_a_permanent(player, card, type, SAC_AS_COST | SAC_RETURN_CHOICE);
	  if (!sac)
		cancel = 1;
	  else if (player == AI && BYTE3(sac) == card && BYTE2(sac) == player)
		ai_modifier -= 96;
	}

  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  card_instance_t *instance = get_card_instance(player, card);
	  int p = instance->parent_controller, c = instance->parent_card;

	  if (in_play(p, c))
		{
		  if (p_pump < 100)
			{
			  if (!k_pump && !sp_key_pump	// can't merge if adding any keywords
				  && (p_pump > 0			// the legal combinations for merging
					  || (p_pump == 0 && t_pump > 0)
					  || (p_pump < 0 && t_pump == 0)))
				pump_until_eot_merge_previous(p, c, p, c, p_pump, t_pump);
			  else
				pump_ability_until_eot(p, c, p, c, p_pump, t_pump, k_pump, sp_key_pump);
			}
		  else
			{
			  add_1_1_counters(player, card, p, c, p_pump - 100);

			  if (k_pump || sp_key_pump)
				pump_ability_until_eot(p, c, p, c, 0, 0, k_pump, sp_key_pump);
			}
		}
	}

	return 0;
}

// Like generic_shade, but includes T in activation cost.  Only supports modifications to power or toughness, due to the limited card pool.
int generic_shade_tap(int player, int card, event_t event, int cless, int black, int blue, int green, int red, int white, int power, int toughness)
{
  if (event == EVENT_RESOLVE_ACTIVATION)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int p = instance->parent_controller, c = instance->parent_card;
	  if (in_play(p, c))
		pump_ability_until_eot(p, c, p, c, power, toughness, 0, 0);
	}

  if (event == EVENT_POW_BOOST || event == EVENT_TOU_BOOST)
	{
	  int pump = event == EVENT_POW_BOOST ? power : toughness;
	  if (pump > 0
		  && generic_shade_tap(player, card, EVENT_CAN_ACTIVATE, cless, black, blue, green, red, white, power, toughness))
		return pump;
	}

  return generic_activated_ability(player, card, event, GAA_UNTAPPED, cless, black, blue, green, red, white, 0, NULL, NULL);
}

// Only needs to be called during EVENT_GRAVEYARD_FROM_PLAY and TRIGGER_GRAVEYARD_FROM_PLAY.  (More to the point, only need to initialize test then.)
int store_and_trigger_graveyard_from_play(int player, int card, int event, int t_player, int trigger_mode, test_definition_t* test, int triggering_player, int triggering_card)
{
  card_instance_t* aff;
  if (event == EVENT_GRAVEYARD_FROM_PLAY && (affected_card_controller == t_player || t_player == ANYBODY)
	  && (aff = in_play(affected_card_controller, affected_card))
	  && !(test->not_me == 1 && affect_me(player, card))
	  && aff->kill_code > 0 && aff->kill_code < KILL_EXILE
	  && new_make_test_in_play(affected_card_controller, affected_card, -1, test)
	  && !check_for_death_trigger_removal(affected_card_controller, affected_card))
	{
	  card_instance_t* instance = get_card_instance(triggering_player, triggering_card);

	  if (instance->targets[11].player < 0)
		instance->targets[11].player = 0;

	  if (instance->targets[11].player < 10)
		{
		  instance->targets[instance->targets[11].player].player = affected_card_controller;
		  instance->targets[instance->targets[11].player].card = affected_card;
		  instance->targets[11].player++;
		}
	}

  if (trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && triggering_player == reason_for_trigger_controller && affect_me(triggering_player, triggering_card))
	{
	  card_instance_t* instance = get_card_instance(triggering_player, triggering_card);
	  if (instance->targets[11].player > 0)
		{
		  if (event == EVENT_TRIGGER)
			{
			  if (trigger_mode == RESOLVE_TRIGGER_DUH)
				trigger_mode = duh_mode(triggering_player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			  event_result |= trigger_mode;
			}

		  if (event == EVENT_RESOLVE_TRIGGER)
			{
			  int num = instance->targets[11].player;
			  instance->targets[11].player = 0;
			  return num;
			}

		  if (event == EVENT_END_TRIGGER)
			instance->targets[11].player = 0;
		}
	}

  return 0;
}

static int is_dying(int player, int card){
	if( ! in_play(player, card) ){
		return 0;
	}
	if( check_special_flags2(player, card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE) ){
		return 0;
	}
	int kill_code = get_card_instance(player, card)->kill_code;
	if( kill_code < KILL_BURY || kill_code > KILL_SACRIFICE ){
		return 0;
	}
	return 1;
}

int count_graveyard_from_play(int player, int card, int event, int trg, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5){

	int all_players = 0;
	int not_me = 0;
	int opt_trigger = 0;
	if( trg & 2 ){
		all_players = 1;
	}
	if( trg & 4 ){
		trg-=4;
		not_me = 1;
	}
	if( trg & 8 ){
		trg-=8;
		opt_trigger = 1;
	}

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_GRAVEYARD_FROM_PLAY && (affected_card_controller == trg || all_players == 1) ){
		if( ! in_play(affected_card_controller, affected_card) ){ return 0; }
		if( affect_me(player, card) && not_me == 1 ){ return 0; }
		if( check_for_death_trigger_removal(affected_card_controller, affected_card) ){ return 0; }
		if( make_test_in_play(affected_card_controller, affected_card, -1, type, flag1, subtype, flag2,
								color, flag3, id, flag4, cc, flag5)
		  ){
			card_instance_t *affected = get_card_instance(affected_card_controller, affected_card);
			if( affected->kill_code > 0 && affected->kill_code < 4 ){
				if( instance->targets[11].player < 0 ){
					instance->targets[11].player = 0;
				}
				instance->targets[11].player++;
				if( get_id(player, card) == CARD_ID_KRESH_THE_BLOODBRAIDED || get_id(player, card) == CARD_ID_GRAND_OSSUARY){
					if( instance->targets[1].player < 0 ){
						instance->targets[1].player = 0;
					}
					instance->targets[1].player+=get_power(affected_card_controller, affected_card);
				}
				if( instance->targets[0].card == CARD_ID_SHOWSTOPPER ){
					if( instance->targets[1].player < 2 ){
						instance->targets[1].player = 2;
					}
					int pos = instance->targets[1].player;
					if( pos < 18 ){
						instance->targets[pos].player = get_protections_from(affected_card_controller, affected_card);
					}
				}
			}
		}
	}

	if( instance->targets[11].player > 0 && trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && player == reason_for_trigger_controller &&
		affect_me(player, card )
	  ){
		if(event == EVENT_TRIGGER){
			if( opt_trigger == 1 ){
				event_result |= 1+player;
			}
			else{
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				instance->targets[11].card = instance->targets[11].player;
				instance->targets[11].player = 0;
				return 1;
		}
		else if (event == EVENT_END_TRIGGER){
				instance->targets[11].player = 0;
		}
	}
	return 0;
}

int dont_account_for_trinisphere = 0;
int havengul_lich_hack = 0;
// exactly one of card and iid must be >= 0.  Player must always be valid.
// this could return even negative values, used by Buyback and similar costs modifier.
int true_get_updated_casting_cost(int player, int card, int iid, event_t event, int orig_cless){
	// Seriously?
	/* Plus, this can't account for things like Edgewalker ("Cleric spells you cast cost |W|B less to cast.") or Jade Leech ("Green spells you cast cost G more
	 * to cast.") */
	ASSERT(player == 0 || player == 1 || !"get_updated_casting_cost() needs a real player");
	ASSERT((card < 0) != (iid < 0) && "get_updated_casting_cost() needs exactly one of card and iid to be valid");
	if (iid < 0){
		iid = get_card_instance(player, card)->internal_card_id;
	}
	if( cards_data[iid].type & TYPE_LAND ){
		return 0;
	}
	int csvid = cards_data[iid].id;
	int cless = orig_cless;

	card_ptr_t* c = cards_ptr[ csvid ];
	if( cless == -1 ){
		cless = c->req.req_colorless;
	}
	if( cless > 15 || cless == -1 ){
		cless = 0;
	}

	int trinisphere_flag = 0;
	int clr = get_color_by_internal_id(player, iid);
	int i;
	int checked_pl = 0;
	for(i=0; i<2; i++){
		card_instance_t* instance;
		int count = 0;
		while(count < active_cards_count[i] ){
			if( (instance = in_play(i, count)) && (is_what(i, count, TYPE_EFFECT) || ! (is_humiliated(i, count, AL_STATIC))) ){
				int this_csvid = get_id(i, count);
				switch( this_csvid ){
						case CARD_ID_SPECIAL_EFFECT:
						{
							int flags = instance->targets[0].card;
							if( (flags & SE_CSVID_CANT_BE_PLAYED) || (flags & SE_TYPE_CANT_BE_PLAYED) ){
								if( player == instance->targets[0].player || instance->targets[0].player == ANYBODY ){
									if( flags & SE_CSVID_CANT_BE_PLAYED ){
										if( cards_data[iid].id == instance->targets[1].player ){
											return 99;
										}
									}
									if( (flags & SE_TYPE_CANT_BE_PLAYED) && instance->targets[1].player > -1 ){
										if( is_what(-1, iid, instance->targets[1].player) ){
											return 99;
										}
									}
								}
							}
							break;
						}

						case CARD_ID_AETHER_STORM:
						{
							if( is_what(-1, iid, TYPE_CREATURE) ){
								return 99;
							}
							break;
						}

						case CARD_ID_ANGELIC_ARBITER:
						{
							if( instance->targets[1].card > 0 && (instance->targets[1].card & 1) && i != player ){
								return 99;
							}
							break;
						}

						case CARD_ID_ANIMAR_SOUL_OF_ELEMENTS:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) ){
								cless-=count_1_1_counters(i, count);
							}
							break;
						}

						case CARD_ID_ARCANE_LABORATORY:
						case CARD_ID_RULE_OF_LAW:
						{
							if( instance->targets[1].player > 0 && (instance->targets[1].player & (1+player)) ){
								return 99;
							}
							break;
						}

						case CARD_ID_ARCANE_MELEE:
						{
							if( ! is_what(-1, iid, TYPE_CREATURE) && is_what(-1, iid, TYPE_SPELL) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_AURA_OF_SILENCE:
						{
							if( i != player && is_what(-1, iid, TYPE_ARTIFACT | TYPE_ENCHANTMENT) ){
								cless+=2;
							}
							break;
						}

						case CARD_ID_BALLYRUSH_BANNERET:
						{
							if( i == player && (has_subtype_by_id(player, csvid, SUBTYPE_SOLDIER) || has_subtype_by_id(player, csvid, SUBTYPE_KITHKIN)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_BASANDRA_BATTLE_SERAPH:
						{
							if( current_phase > PHASE_MAIN1 && current_phase < PHASE_MAIN2 ){
								return 99;
							}
							break;
						}

						case CARD_ID_BONTUS_MONUMENT:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) && (clr & get_sleighted_color_test(i, count, COLOR_TEST_BLACK)) ){
							    cless--;
							}
							break;
						}

						case CARD_ID_BOSK_BANNERET:
						{
							if( i == player && (has_subtype_by_id(player, csvid, SUBTYPE_TREEFOLK) || has_subtype_by_id(player, csvid, SUBTYPE_SHAMAN)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_BRAND_OF_ILL_OMEN:
						{
							if( player == instance->damage_target_player && is_what(-1, iid, TYPE_CREATURE)){
								return 99;
							}
							break;
						}

						case CARD_ID_BRIGHTHEARTH_BANNERET:
						{
							if( i == player && (has_subtype_by_id(player, csvid, SUBTYPE_ELEMENTAL) || has_subtype_by_id(player, csvid, SUBTYPE_WARRIOR)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_CENTAUR_OMENREADER:
						{
							if( is_tapped(i, count) && i == player && is_what(-1, iid, TYPE_CREATURE) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_CLOUD_KEY:
						{
							if( instance->targets[1].card > 0 && is_what(-1, iid, instance->targets[1].card) ){
								cless--;
							}
							break;
						}

						case CARD_ID_COUNCIL_OF_THE_ABSOLUTE:
						{
							if( get_card_instance(i, count)->targets[1].card == csvid){
								if( i == player ){
									cless-=2;
								}
								else{
									return 99;
								}
							}
							break;
						}

						case CARD_ID_CURSE_OF_EXHAUSTION:
						{
							if( player == instance->targets[0].player && get_specific_storm_count(player) > 0 ){
								return 49;
							}
							break;
						}

						case CARD_ID_DEFENSE_GRID:
						{
							if( current_turn != player ){
								cless+=3;
							}
							break;
						}

						case CARD_ID_DRAGONSPEAKER_SHAMAN:
						{
							if( i == player && has_subtype_by_id(player, csvid, SUBTYPE_DRAGON) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_ELDER_DRAGON_HIGHLANDER:
						{
							if( instance->targets[5].card == iid){
								if( iid == instance->targets[2].player )
									cless += (count_counters(i, count, COUNTER_VORTEX) - count_cards_by_id(player, CARD_ID_MYTH_UNBOUND)*round_down_value(count_counters(i, count, COUNTER_VORTEX)));
								else if( iid == instance->targets[2].card )
									cless += (count_counters(i, count, COUNTER_VELOCITY) - count_cards_by_id(player, CARD_ID_MYTH_UNBOUND)*round_down_value(count_counters(i, count, COUNTER_VELOCITY)));
							}
							break;
						}

						case CARD_ID_EMERALD_MEDALLION:
						{
							if( i == player && (clr & COLOR_TEST_GREEN) ){
								cless--;
							}
							break;
						}

						case CARD_ID_ETHERIUM_SCULPTOR:
						{
							if( is_what(-1, iid, TYPE_ARTIFACT) && i == player ){
								cless--;
							}
							break;
						}

						case CARD_ID_ETHERSWORN_CANONIST:
						{
							if( ! is_what(-1, iid, TYPE_ARTIFACT) ){
								if( instance->targets[1].player > 0 && (instance->targets[1].player & (1+player)) ){
									return 99;
								}
							}
							break;
						}

						case CARD_ID_EXCLUSION_RITUAL:
						{
							if( instance->targets[1].card == csvid ){
								return 99;
							}
							break;
						}

						case CARD_ID_EYE_OF_UGIN:
						{
							if( i == player && has_subtype_by_id(player, csvid, SUBTYPE_ELDRAZI) && !(clr & COLOR_TEST_ANY_COLORED) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_FROGTOSSER_BANNERET:
						{
							if( i == player && (has_subtype_by_id(player, csvid, SUBTYPE_GOBLIN) || has_subtype_by_id(player, csvid, SUBTYPE_ROGUE)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_GADDOCK_TEEG:
						{
							if( ! is_what(-1, iid, TYPE_CREATURE) ){
								if( get_cmc_by_id(csvid) > 3 ){
									return 99;
								}
							}
							break;
						}

						case CARD_ID_GLOOM:
						{
							if( (clr & COLOR_TEST_WHITE)  ){
								cless+=3;
							}
							break;
						}

						case CARD_ID_GOBLIN_ELECTROMANCER:
						{
							if( i == player && ! is_what(-1, iid, TYPE_CREATURE) && is_what(-1, iid, TYPE_SPELL) ){
								cless--;
							}
							break;
						}

						case CARD_ID_GOBLIN_WARCHIEF:
						{
							if( i == player && has_subtype_by_id(player, csvid, SUBTYPE_GOBLIN) ){
								cless--;
							}
							break;
						}

						case CARD_ID_GRAND_ABOLISHER:
						{
							if( i != player && current_turn == i ){
								return 99;
							}
							break;
						}

						case CARD_ID_GRAND_ARBITER_AUGUSTIN_IV:
						{
							if( i == player ){
								cless--;
							}
							else{
								cless++;
							}
							break;
						}

						case CARD_ID_GRID_MONITOR:
						case CARD_ID_STEEL_GOLEM:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) ){
								return 49;
							}
							break;
						}

						case CARD_ID_HAZORETS_MONUMENT:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) && (clr & get_sleighted_color_test(i, count, COLOR_TEST_RED)) ){
							    cless--;
							}
							break;
						}

						case CARD_ID_HEARTLESS_SUMMONING:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_HELM_OF_AWAKENING:
							cless--;
							break;

						case CARD_ID_HERALD_OF_WAR:
						{
							if( i == player && (has_subtype_by_id(player, csvid, SUBTYPE_ANGEL) || has_subtype_by_id(player, csvid, SUBTYPE_HUMAN)) ){
								cless-=count_1_1_counters(i, count);
							}
							break;
						}

						case CARD_ID_HERO_OF_IROAS:
						{
							if( i == player && has_subtype(-1, iid, SUBTYPE_AURA) && ! (is_humiliated(i, count, AL_STATIC)) ){
								--cless;
							}
							break;
						}

						case CARD_ID_IN_THE_EYE_OF_CHAOS:
						{
							if( is_what(-1, iid, TYPE_INSTANT) && ! is_what(-1, iid, TYPE_CREATURE) ){
								cless+=get_cmc_by_id(csvid);
							}
							break;
						}

						case CARD_ID_IONA_SHIELD_OF_EMERIA:
						{
							if( i == 1-player && ! is_what(-1, iid, TYPE_LAND) ){
								if( clr & instance->targets[10].card ){
									return 49;
								}
							}
							break;
						}

						/* Semi-general case.  Checks against player need to be handled both here and specially in the
						 * card function; and the card function shouldn't do anything with affected_card_controller
						 * except check it with affect_me() or pass it on to functions that explicitly understand the
						 * (-1,iid) convention.  Usually this means checking EVENT_MODIFY_COST_GLOBAL first and
						 * explicitly returning at the end.
						 * Simply checking affected_card_controller == player in the card function WILL FAIL.
						 * Calling most functions that look at affected_card_controller WILL CRASH. */

						// Spells your opponents cast cost more/cost less/can't be played
						case CARD_ID_ALHAMMARRET_HIGH_ARBITER:
						case CARD_ID_LLAWAN_CEPHALID_EMPRESS:
						case CARD_ID_DRAGONLORD_DROMOKA:
						case CARD_ID_VOID_WINNOWER:
						case CARD_ID_BRISELA_VOICE_OF_NIGHTMARES:
							if (player == i){
								break;
							}
							checked_pl = 1;
							// intentionally fall through

						// Spells you cast cost more/cost less/can't be played.  See above for usage.
						case CARD_ID_ARCHENEMY:
						case CARD_ID_CONDUIT_OF_RUIN:
						case CARD_ID_DRAGONLORDS_SERVANT:
						case CARD_ID_FOUNDRY_INSPECTOR:
						case CARD_ID_GEIST_FUELED_SCARECROW:
						case CARD_ID_HERALD_OF_KOZILEK:
						case CARD_ID_HERALD_OF_THE_PANTHEON:
						case CARD_ID_JACES_SANCTUM:
						case CARD_ID_KRALLENHORDE_HOWLER:
						case CARD_ID_MIZZIX_OF_THE_IZMAGNUS:
						case CARD_ID_PLANAR_GATE:
						case CARD_ID_SEAL_OF_THE_GUILDPACT:
						case CARD_ID_VORACIOUS_READER:
							if (player != i && !checked_pl){
								break;
							}
							checked_pl = 1;
							// intentionally fall through

						// Spells anybody casts cost more/cost less/can't be played.  See above for usage.
						case CARD_ID_CORNERED_MARKET:
						case CARD_ID_MANA_MAZE:
						case CARD_ID_FEROZS_BAN:
						case CARD_ID_IRINI_SENGIR:
						{
							int old_cost_colorless = COST_COLORLESS;
							int old_affected_card_controller = affected_card_controller;
							int old_affected_card = affected_card;
							int old_event_result = event_result;

							event_result = player;
							if (card >= 0){
								affected_card_controller = player;
								affected_card = card;
							} else {
								affected_card_controller = -1;
								affected_card = iid;
							}

							call_card_function(i, count, EVENT_MODIFY_COST_GLOBAL);

							affected_card_controller = old_affected_card_controller;
							affected_card = old_affected_card;
							event_result = old_event_result;

							cless += COST_COLORLESS - old_cost_colorless;
							COST_COLORLESS = old_cost_colorless;
							break;
						}

						case CARD_ID_JET_MEDALLION:
						{
							if( i == player && (clr & COLOR_TEST_BLACK) ){
								cless--;
							}
							break;
						}

						case CARD_ID_KEFNETS_MONUMENT:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) && (clr & get_sleighted_color_test(i, count, COLOR_TEST_BLUE)) ){
							    cless--;
							}
							break;
						}

						case CARD_ID_LOCKET_OF_YESTERDAYS:
						{
							if( i == player ){
								cless-=count_graveyard_by_id(player, csvid);
							}
							break;
						}

						case CARD_ID_LODESTONE_GOLEM:
						{
							if( ! is_what(-1, iid, TYPE_ARTIFACT) ){
								cless++;
							}
							break;
						}

						case CARD_ID_MANA_MATRIX:
						{
							if( i == player && ( is_what(-1, iid, TYPE_INSTANT) || is_what(-1, iid, TYPE_ENCHANTMENT) ) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_MEDDLING_MAGE:
						case CARD_ID_NEVERMORE:
						{
							if( instance->targets[1].card == csvid ){
								return 49;
							}
							break;
						}

						case CARD_ID_MYCOSYNTH_GOLEM:
						{
							if( is_what(-1, iid, TYPE_ARTIFACT) && is_what(-1, iid, TYPE_CREATURE) ){
								cless-=count_subtype(player, TYPE_ARTIFACT, -1);
							}
							break;
						}

						case CARD_ID_NIGHTSCAPE_FAMILIAR:
						{
							if( i == player && (clr & get_sleighted_color_test(i, count, COLOR_TEST_BLUE | COLOR_TEST_RED)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_OKETRAS_MONUMENT:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) && (clr & get_sleighted_color_test(i, count, COLOR_TEST_WHITE)) ){
							    cless--;
							}
							break;
						}

						case CARD_ID_PEARL_MEDALLION:
						{
							if( i == player && (clr & COLOR_TEST_WHITE) ){
								cless--;
							}
							break;
						}

						case CARD_ID_RAKDOS_LORD_OF_RIOTS:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) ){
								cless-=get_trap_condition(1-player, TRAP_LIFE_LOST);
							}
							break;
						}

						case CARD_ID_RHONASS_MONUMENT:
						{
							if( i == player && is_what(-1, iid, TYPE_CREATURE) && (clr & get_sleighted_color_test(i, count, COLOR_TEST_GREEN)) ){
							    cless--;
							}
							break;
						}

						case CARD_ID_ROOFTOP_STORM:
						{
							if( i == player && has_subtype_by_id(player, csvid, SUBTYPE_ZOMBIE) ){
								cless-=c->req.req_colorless;
							}
							break;
						}

						case CARD_ID_RUBY_MEDALLION:
						{
							if( i == player && (clr & COLOR_TEST_RED) ){
								cless--;
							}
							break;
						}

						case CARD_ID_SAPPHIRE_MEDALLION:
						{
							if( i == player && (clr & COLOR_TEST_BLUE) ){
								cless--;
							}
							break;
						}

						case CARD_ID_SPECTACLE_MAGE:
						{
							if( i == player && is_what(-1, iid, TYPE_SPELL) && get_cmc_by_id(csvid)>=5){
								cless--;
							}
							break;
						}

						case CARD_ID_SPHERE_OF_RESISTANCE:
						{
							cless++;
							break;
						}

						case CARD_ID_STINKDRINKER_DAREDEVIL:
						{
							if( i == player && has_subtype_by_id(player, csvid, SUBTYPE_GIANT) ){
								cless-=2;
							}
							break;
						}

						case CARD_ID_STONE_CALENDAR:
						{
							if( i == player ){
								cless--;
							}
							break;
						}

						case CARD_ID_STONYBROOK_BANNERET:
						{
							if( i == player && (has_subtype_by_id(player, csvid, SUBTYPE_MERFOLK) || has_subtype_by_id(player, csvid, SUBTYPE_WIZARD)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_STORMSCAPE_FAMILIAR:
						{
							if( i == player && (clr & get_sleighted_color_test(i, count, COLOR_TEST_WHITE | COLOR_TEST_BLACK)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_SUNSCAPE_FAMILIAR:
						{
							if( i == player && (clr & get_sleighted_color_test(i, count, COLOR_TEST_GREEN | COLOR_TEST_BLUE)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_TEFERI_MAGE_OF_ZHALFIR:
						{
							if( i != player && ! can_sorcery_be_played(player, event) ){
								return 49;
							}
							break;
						}

						case CARD_ID_THALIA_GUARDIAN_OF_THRABEN:
						{
							if( i != player && ! is_what(-1, iid, TYPE_CREATURE) ){
								cless++;
							}
							break;
						}

						case CARD_ID_THORNSCAPE_FAMILIAR:
						{
							if( i == player && (clr & get_sleighted_color_test(i, count, COLOR_TEST_RED | COLOR_TEST_WHITE)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_THUNDERSCAPE_FAMILIAR:
						{
							if( i == player && (clr & get_sleighted_color_test(i, count, COLOR_TEST_BLACK | COLOR_TEST_GREEN)) ){
								cless--;
							}
							break;
						}

						case CARD_ID_TRINISPHERE:
							trinisphere_flag = 1;
							break;

						case CARD_ID_THORN_OF_AMETHYST:
						case CARD_ID_VRYN_WINGMARE:
						{
							if( ! is_what(-1, iid, TYPE_CREATURE) ){
								cless++;
							}
							break;
						}

						case CARD_ID_UNDEAD_WARCHIEF:
						{
							if( i == player && has_subtype_by_id(player, csvid, SUBTYPE_ZOMBIE) ){
								cless--;
							}
							break;
						}

						case CARD_ID_VOIDSTONE_GARGOYLE:
						{
							if( instance->targets[1].card == csvid ){
								return 99;
							}
							break;
						}

						case CARD_ID_WARD_OF_BONES:
						{
							if( i != player ){
								if( instance->targets[1].card == 66 && is_what(-1, iid, TYPE_CREATURE) ){
									return 49;
								}
								else if( instance->targets[2].card == 66 && is_what(-1, iid, TYPE_ARTIFACT) ){
										return 49;
								}
								else if( instance->targets[3].card == 66 && is_what(-1, iid, TYPE_ENCHANTMENT) ){
										return 49;
								}
							}
							break;
						}

						case CARD_ID_OBSCURING_AETHER:
						case CARD_ID_DREAM_CHISEL:
						{
							if( i == player && cards_data[iid].id == CARD_ID_FACE_DOWN_CREATURE ){
								--cless;
							}
							break;
						}

						case CARD_ID_CONSPIRACY_HYMN_OF_THE_WILDS:
						{
							if( i == player ){
								if( is_what(-1, iid, TYPE_SPELL) ){
									infinite_casting_cost();
								}
								if( is_what(-1, iid, TYPE_CREATURE) && get_stormcreature_count(i) == 0 ){
									COST_COLORLESS--;
								}
							}
							break;
						}

						case CARD_ID_SANCTUM_PRELATE:
						{
							int value = instance->info_slot;
							if( ! is_what(-1, iid, TYPE_CREATURE) && get_cmc_by_internal_id(iid) == value ){
								infinite_casting_cost();
							}
							break;
						}

						case CARD_ID_HAMZA_GUARDIAN_OF_ARASHIN:
						{
							if( i == player )
								cless -= count_creatures_with_p1_p1_counter(player);
							break;
						}

						default:
							break;
				}
			}
			count++;
		}
	}

	/* Off-zone permissions query and charge by iid without dispatching
	   the spell's EVENT_MODIFY_COST. Apply affinity before Trinisphere. */
	if (card < 0 && csvid == CARD_ID_FURNACE_DRAGON)
		cless -= count_subtype(player, TYPE_ARTIFACT, -1);

	if( trinisphere_flag == 1 && cless < 3 && dont_account_for_trinisphere <= 0 ){
		if( orig_cless == -1 ){
			int total_cmc = c->req.req_black + c->req.req_blue + c->req.req_green + c->req.req_red + c->req.req_white;
			if( total_cmc < 3 ){
				cless = 3-total_cmc;
			}
		}
		else{
			cless = 3-orig_cless;
		}
	}
	cless+=havengul_lich_hack;

	return cless;
}

// This is a frontend and prevent the return of negative values when charging mana
int get_updated_casting_cost(int player, int card, int iid, event_t event, int cless){
	return MAX(0, get_updated_casting_cost_with_cost_mod(player, card, iid, event, cless, 0));
}

int is_phyrexian(int id){
	if( id == CARD_ID_ACT_OF_AGGRESSION ||
		id == CARD_ID_APOSTLES_BLESSING ||
		id == CARD_ID_BIRTHING_POD ||
		id == CARD_ID_CATHEDRAL_MEMBRANE ||
		id == CARD_ID_CORROSIVE_GALE ||
		id == CARD_ID_DISMEMBER ||
		id == CARD_ID_GITAXIAN_PROBE ||
		id == CARD_ID_GUT_SHOT ||
		id == CARD_ID_KRRIK_SON_OF_YAWGMOTH ||
		id == CARD_ID_MARROW_SHARDS ||
		id == CARD_ID_MENTAL_MISSTEP ||
		id == CARD_ID_MOLTENSTEEL_DRAGON ||
		id == CARD_ID_MUTAGENIC_GROWTH ||
		id == CARD_ID_NORNS_ANNEX ||
		id == CARD_ID_NOXIOUS_REVIVAL ||
		id == CARD_ID_PHYREXIAN_METAMORPH ||
		id == CARD_ID_PITH_DRILLER ||
		id == CARD_ID_PORCELAIN_LEGIONNAIRE ||
		id == CARD_ID_POSTMORTEM_LUNGE ||
		id == CARD_ID_RAGE_EXTRACTOR ||
		id == CARD_ID_RUTHLESS_INVASION ||
		id == CARD_ID_SLASH_PANTHER ||
		id == CARD_ID_SPINED_THOPTER ||
		id == CARD_ID_SURGICAL_EXTRACTION ||
		id == CARD_ID_TEZZERETS_GAMBIT ||
		id == CARD_ID_THUNDERING_TANADON ||
		id == CARD_ID_VAULT_SKIRGE
	  ){
		return 1;
	}
	return 0;
}

int is_id_in_grave(int player, int id){
	const int *grave = get_grave(player);
	int count = count_graveyard(player)-1;
	while( count > -1 ){
			if( cards_data[grave[count]].id == id ){
				return 1;
			}
			count--;
	}
	return 0;
}

int is_id_in_hand(int player, int id){
	int count = 0;
	while( count < active_cards_count[player] ){
			if( in_hand(player, count) && get_id(player, count) == id ){
				return 1;
			}
			count++;
	}
	return 0;
}

#define C(ch) ((ch) == 'B' || (ch) == 'U' || (ch) == 'G' || (ch) == 'R' || (ch) == 'W')
// These are fragile, but better than what we had before.

int is_normal_hybrid(card_ptr_t* cp)
{
  // All existing normal hybrid casting costs end with "Cx", where C is a color and x is any character; no other cards do.
  const char* c = cp->mana_cost_text;
  if( !c )
	return 0;

  int len = strlen(c);
/*
  if( len >= 3 && (C(c[len-2]) ) )
	return 1;
*/
  int i;
  for(i=0;i<=len-2;i++)
	if( C(c[i]) && C(c[i+1]) && (c[i+2] == '|' || c[i+2] == 0) )
		return 1;

  return 0;
}

int is_mixed_hybrid(card_ptr_t* cp)
{
  // All existing mixed hybrid/non-hybrid casting costs end with "|xx|x", where x is any character; no other cards do.
  const char* c = cp->mana_cost_text;
  int len;
  return c && (len = strlen(c)) >= 5 && c[len-2] == '|' && c[len-5] == '|';
}
#undef C

#define USE_HOPELESSLY_BROKEN 1

#ifdef USE_HOPELESSLY_BROKEN
static int has_mana_to_cast_iid_steps(int player, event_t event, int iid);

int has_mana_to_cast_iid(int player, event_t event, int iid)
{
  int previous = set_paying_for_spell(1);
  int result = has_mana_to_cast_iid_steps(player, event, iid);
  set_paying_for_spell(previous);
  return result;
}

static int has_mana_to_cast_iid_steps(int player, event_t event, int iid)
{
  /****************************************************************************************************************
  * Any further special cases for specific cards are unacceptable in this function and will be reverted on sight. *
  ****************************************************************************************************************/
  int csvid = cards_data[iid].id;
  if(csvid==CARD_ID_REAPER_KING)return can_cast_reaper_king(player,-1,event);

  int csvid_1;
  if( (csvid_1 = split_cards_id_table(csvid, 1)) != -1 )
	return has_mana_to_cast_id(player, event, csvid_1) || has_mana_to_cast_id(player, event, split_cards_id_table(csvid, 2));

  card_ptr_t* cp = cards_ptr[csvid];
  int orig_cless = cp->req.req_colorless;
  if (orig_cless == 40)
	orig_cless = 0;

  int cless = get_updated_casting_cost(player, -1, iid, event, orig_cless);
  if(csvid==CARD_ID_KARADOR_GHOST_CHIEFTAIN){cless-=count_graveyard_by_type(player,TYPE_CREATURE);if(cless<0)cless=0;}
  int is_artifact = cards_data[iid].type & TYPE_ARTIFACT;
  if (is_phyrexian(csvid))
	return has_phyrexian_mana(player, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green,
                              cp->req.req_red, cp->req.req_white, is_artifact);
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
	return has_mana_multi_a(player, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red,
                            cp->req.req_white);
  else
    return has_mana_multi(player, cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red,
                          cp->req.req_white);
}

int charge_mana_from_id(int player/*to_charge*/, int card/*to_charge_for - optional; set to -1 to omit*/, event_t event, int csvid){
	return charge_mana_from_id_with_cost_mod(player, card, event, csvid, 0);
}
#elif defined(USE_EXE_VERSION)
/* These are almost right, but incompatible with the way alternative costs are defined - which is to force mana cost to either 0 or infinite during cost
 * modification, then charge for real during EVENT_CAST_SPELL.  Which is unqueryable and unsustainable.  Not to mention that they then try to call *this* if you
 * choose to decline the alternative costs.
 *
 * The right way is to use cost modification only for *cost modification*, and then have something else that's called for alternative costs.
 *
 * Besides which, at least half of the calls to this are followed by play_spell_for_free().  Such calls should just put the card on the stack normally and
 * charge normally. */
int has_mana_to_cast_iid(int player, event_t event, int iid)
{
  int added = add_card_to_hand(player, iid);
  card_instance_t* inst = get_card_instance(player, added);
  inst->state |= STATE_INVISIBLE;
  --hand_count[player];
  int rval = can_pay_card_mana_cost(player, 0, added);
  obliterate_card_and_recycle(player, added);
  return rval;
}

//global _charge_mana_to_cast
//_charge_mana_to_cast:
//	push	ebp
//	mov	ebp, esp
//	push	edi
//	push	dword [ebp+0x10]	; card - param3
//	push	dword [ebp+0x0c]	; player - param2
//	mov	edi, [ebp+0x08]		; card_data_t* - param1
//	call	0x402680
//	add	esp, 2*4		; pop 2 params
//	pop	edi
//	leave
//	ret

int charge_mana_from_id(int player, int card, event_t event, int csvid)
{
  int iid = get_internal_card_id_from_csv_id(csvid);
  int added = add_card_to_hand(player, iid);
  card_instance_t* inst = get_card_instance(player, added);
  inst->state |= STATE_INVISIBLE;
  --hand_count[player];
  can_pay_card_mana_cost(player, 0, added);
  int rval = charge_mana_multi(player, COST_COLORLESS, COST_BLACK, COST_BLUE, COST_GREEN, COST_RED, COST_WHITE);
  obliterate_card(player, added);
  return rval;
}
#endif

int has_mana_to_cast_id(int player, event_t event, int csvid){
	return has_mana_to_cast_iid(player, event, get_internal_card_id_from_csv_id(csvid));
}

void remove_id_from_grave(int player, int csvid, remove_id_from_grave_t mode){
	const int *grave = get_grave(player);
	int count = count_graveyard(player)-1;
	while( count > -1 ){
			if( cards_data[grave[count]].id == csvid ){
				if( mode & RIFG_OBLITERATE ){
					remove_card_from_grave(player, count);
				}
				else{
					rfg_card_from_grave(player, count);
				}
				if( !(mode & RIFG_REMOVE_ALL) ){
					break;
				}
			}
			count--;
	}
}

int already_dead(int player, int card){
	if( check_special_flags(player, card, SF_LETHAL_DAMAGE_DESTROY) ||
		check_special_flags(player, card, SF_LETHAL_DAMAGE_BURY) ||
		check_special_flags(player, card, SF_LETHAL_DAMAGE_EXILE) ||
		get_card_instance(player, card)->damage_on_card >= get_toughness(player, card)
	  ){
		return 1;
	}
	return 0;
}

/* Returns the amount of life gained, which will always be at least 1.  EA_LICH must be set in event_flags for the trigger to be dispatched (so a card with
 * Flags: Lich set in ct_all.csv must have been on the battlefield this turn, or set it manually each turn during EVENT_CAN_SKIP_TURN). */

void exchange_life_totals(int player, int t_player){
	if( player == t_player ){
		return;
	}
	if( life[player] == life[t_player] ){
		return;
	}

	if( !life_total_can_change(player) || !life_total_can_change(1-player) ){
		return;
	}

	if( life[player] > life[1-player] && (player_bits[1-player] & PB_CANT_GAIN_LIFE) ){
		return;
	}
	if( life[1-player] > life[player] && (player_bits[player] & PB_CANT_GAIN_LIFE) ){
		return;
	}

	int life_totals[2];
	APNAP(p,{
				life_totals[p] = life[p];
				if( check_battlefield_for_id(p, CARD_ID_LICH) ){
					life_totals[p] = 0;
				};
			};
	);
	APNAP(p,{
				if( life_totals[p] > life_totals[1-p] ){
					lose_life(p, life_totals[p]-life_totals[1-p]);
				}
				if( life_totals[p] < life_totals[1-p] ){
					gain_life(p, life_totals[1-p]-life_totals[p]);
				};
			};
	);
}

void set_life_total(int player, int amount){
	if( life[player] == amount ){
		return;
	}

	if( !life_total_can_change(player) )
		return;

	if( life[player] < amount && (player_bits[player] & PB_CANT_GAIN_LIFE) ){
		return;
	}

	if( life[player] < amount ){
		int lg = amount-life[player];
		gain_life(player, lg);
	}
	else if( life[player] > amount ){
			int ll = life[player]-amount;
			lose_life(player, ll);
	}
}

void kill_my_legacy(int player, int card){
	int id = get_id(player, card);
	int i;
	for(i=0; i<2; i++){
		int count = active_cards_count[i]-1;
		while( count > -1 ){
				if( is_what(i, count, TYPE_EFFECT) ){
					card_instance_t *this = get_card_instance( i, count );
					if( this->targets[2].card == id ){
						kill_card(i, count, KILL_EXILE);
					}
				}
				count--;
		}
	}
}

int until_eot_legacy(int player, int card, event_t event){

	if( eot_trigger(player, card, event) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int can_block_me(int blocked_player, int blocked_card, int blocking_player, int blocking_card){
	return is_legal_block(blocking_player, blocking_card, blocked_player, blocked_card);
}

// Makes player/card block player_to_block/card_to_block.  Doesn't check legality.
void block(int player, int card, int player_to_block, int card_to_block)
{
  // This is inlined in generate_token(), since some of it happens before the token's put into play and some of it after.
  // Also inlined in human_assign_blockers, where STATE_UNKNOWN8000 isn't set.

  if (player == player_to_block)
	return;

  card_instance_t* to_block = get_card_instance(player_to_block, card_to_block);
  card_instance_t* blocker = get_card_instance(player, card);

  blocker->blocking = to_block->blocking == 255 ? card_to_block : to_block->blocking;
  blocker->state |= STATE_UNKNOWN8000|STATE_BLOCKING;

  play_sound_effect(WAV_BLOCK2);

  if (event_flags & EA_SELECT_BLOCK)
	dispatch_trigger2(current_turn, TRIGGER_BLOCKER_CHOSEN, gs_prompt_blockerselection_0/*PROMPT_BLOCKERSELECTION[0]*/, 0, player, card);
}

int player_flips_a_coin(int player, int card, int who_flips){
	card_instance_t* source = get_card_instance(player, card);
	int id = source->internal_card_id == activation_card ? cards_data[source->original_internal_card_id].id : get_backup_id(player, card);
	int calls_flip = id != CARD_ID_RAL_ZAREK && id != CARD_ID_MANA_CLASH && id != CARD_ID_PANDORAS_BOX && id != CARD_ID_RAKDOS_THE_SHOWSTOPPER;
	int result = 0;
	int choice = (id == CARD_ID_MANA_CLASH || id == CARD_ID_RAKDOS_THE_SHOWSTOPPER) ? FC_TAILS : FC_HEAD;
	if( calls_flip ){
		choice = do_dialog(who_flips, player, card, -1, -1, " Heads\n Tails", internal_rand(100) > 49 ? FC_TAILS : FC_HEAD);
	}
	int rounds = 2*count_cards_by_id(who_flips, CARD_ID_KRARKS_THUMB);
	if( ! rounds ){
		rounds = 1;
	}
	char buffer[500];
	int count = 0;
	int cf[rounds];
	int pos = 0;
	while( count < rounds ){
			cf[count] = coin_flip(who_flips, "", 1);
			if( rounds > 1 ){
				pos += scnprintf(buffer + pos, 500-pos, " Choose");
				if( cf[count] == FC_HEAD ){
					pos += scnprintf(buffer + pos, 500-pos, " Heads\n");
				}
				else{
					pos += scnprintf(buffer + pos, 500-pos, " Tails\n");
				}
			}
			count++;
	}
	if( rounds == 1 ){
		result = choice == cf[0];
	}
	else{
		int ai_choice = 0;
		count = 0;
		while( count < rounds ){
				if( cf[count] == choice ){
					ai_choice = count;
					break;
				}
				count++;
		}
		int choice2 = do_dialog(who_flips, player, card, -1, -1, buffer, ai_choice);
		if( choice == cf[choice2] ){
			result = 1;
		}
	}
	if( calls_flip ){
		dispatch_event(who_flips, result, EVENT_COIN_FLIP_WON_OR_LOST);
	}

	return result;
}

int flip_a_coin(int player, int card){
	return player_flips_a_coin(player, card, player);
}

/* Can be used with sorceries and with any target restrictions, but the AI can't fully understand the power/toughness modifications.
 * td only needs to be set if IS_CASTING(player, card, event). */

/* A more restricted version of vanilla_pump(), usable only for instants and only when there are no restrictions on targeting except for whose creature it can
 * target; but this lets us teach the AI about the power/toughness modifications. */

void shuffle_for_exe(int whose_computer_shuffles, int whose_library)
{
  duel_host_record_shuffle(whose_library);
  if (ai_is_speculating != 1)
	{
	  play_sound_effect(WAV_SHUFFLE);
	  notify_library_shuffled(whose_library);	// shuffle_animation()
	}

  if ((trace_mode & 2)
	  && whose_computer_shuffles != 0)
	{
	  receive_library_contents(whose_library);	// receive_deck_order_from_network()
	  return;
	}

  // Shuffle ourselves, since the function doing the actual reorder in Magic.exe has a nonstandard calling convention

  int i, sz = 0;
  // First, ensure there are no "gaps" of an invalid iid of -1.
  int scratch[500];
  for (i = 0; i < 500; ++i)
	if (deck_ptr[whose_library][i] != -1)
	  scratch[sz++] = deck_ptr[whose_library][i];
  // Initialize the remaining elements to -1
  for (i = sz; i < 500; ++i)
	scratch[i] = -1;

  // Fisher-Yates shuffle
  for (i = sz - 1; i >= 1; --i)
	{
	  int j = internal_rand(i + 1);	// This introduces bias, since internal_rand() is a cruddy prng that restricts its range using mod, but no worse than what was there before.
	  if (i != j)
		SWAP(scratch[i], scratch[j]);
	}

  // Put it back.
  memcpy(deck_ptr[whose_library], scratch, sizeof(scratch));

  // And tell the other computer.
  if (trace_mode & 2)
	send_library_contents(whose_library);	// send_deck_order_over_network()
}

void shuffle(int player){
	int erebos_titan_flag = count_graveyard_by_type(player, TYPE_CREATURE) ? 1 : 0;

	shuffle_for_exe(player, player);

	int i;
	for(i=0; i<2; i++){
		int count = active_cards_count[i]-1;
		while( count > -1 ){
				if( in_play(i, count) ){
					if( is_what(i, count, TYPE_PERMANENT) ){
						if( get_id(i, count) == CARD_ID_PSYCHOGENIC_PROBE ){
							damage_player(player, 2, i, count);
						}
						if( get_id(i, count) == CARD_ID_WIDESPREAD_PANIC ){
							if( hand_count[player] > 0 ){
								char msg[100] = "Select a card to put on top.";
								test_definition_t this_test;
								new_default_test_definition(&this_test, TYPE_ANY, msg);
								int selected = new_select_a_card(player, player, TUTOR_FROM_HAND, 1, AI_MIN_VALUE, -1, &this_test);
								put_on_top_of_deck(player, selected);
							}
						}
						if( i != player && get_id(i, count) == CARD_ID_COSIS_TRICKSTER ){
							int choice = 0;
							if( ! duh_mode(i) ){
								choice = do_dialog(i, i, count, -1, -1, " Add +1/+1 counter\n Pass", 0);
							}
							if( choice == 0 ){
								add_1_1_counter(i, count, i, count);
							}
						}
					}
				}
				count--;
		}
	}

	if( erebos_titan_flag ){
		ereboss_titan_effect(1-player);
	}
}

int end_of_combat_trigger(int player, int card, event_t event, int trigger_mode){

	if( trigger_condition == TRIGGER_END_COMBAT && affect_me(player, card) &&
		reason_for_trigger_controller == player && !is_humiliated(player, card, AL_TRIG)
	  ){
		if( event == EVENT_TRIGGER){
			event_result |= trigger_mode;
		}
		else if( event == EVENT_RESOLVE_TRIGGER ){
				return 1;
		}
	}
	return 0;
}

int discard_trigger(int player, int card, event_t event, int t_player, int trigger_mode, int discard_trigger_mode){

	if( trigger_condition == TRIGGER_DISCARD && affect_me(player, card) &&
		reason_for_trigger_controller == player && !(is_humiliated(player, card, AL_TRIG))
	  ){
		if( t_player != 2 && t_player != trigger_cause_controller ){
			return 0;
		}
		if( (discard_trigger_mode & DISCARD_NO_NORMAL) && current_phase > PHASE_MAIN2 ){
			return 0;
		}
		if ((discard_trigger_mode & DISCARD_STILL_IN_HAND) && !in_hand(trigger_cause_controller, trigger_cause)){
			return 0;
		}

		if(event == EVENT_TRIGGER){
			if (trigger_mode == RESOLVE_TRIGGER_DUH){
				trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			return 1;
		}
	}

	return 0;
}

int lifegaining_charm(int player, int card, event_t event, int affected_player, int clr, int trigger_mode, int cless){

	if( specific_spell_played(player, card, event, affected_player, trigger_mode, TYPE_ANY, 0, 0, 0, clr, 0, 0, 0, -1, 0) ){
		charge_mana(player, COLOR_COLORLESS, cless);
		if( spell_fizzled != 1 ){
			gain_life(player, 1);
		}
	}

	return 0;
}

int cip_lifegain(int player, int card, event_t event, int amount){

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY ){
		gain_life(player, amount);
	}

	return 0;
}

int damage_redirection(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	// The damage directed to this target...
	int s_player = instance->targets[0].player;
	int s_card = instance->targets[0].card;

	// ...Will be redirected to this target
	int t_player = instance->targets[1].player;
	int t_card = instance->targets[1].card;

	// If "instance->targets[2].player" is set to "1", the effect end at EOT


	if( event == EVENT_PREVENT_DAMAGE && (current_phase == PHASE_FIRST_STRIKE_DAMAGE ||
		current_phase == PHASE_NORMAL_COMBAT_DAMAGE)
	  ){
		card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
		if( damage->internal_card_id == damage_card && damage->damage_target_player == s_player &&
			damage->damage_target_card == s_card && damage->info_slot > 0
		  ){
			int good = 1;
			if( t_card != -1 && ! in_play(t_player, t_card) ){
				good = 0;
			}
			if( good == 1 ){
				damage->damage_target_player = t_player;
				damage->damage_target_card = t_card;
			}
		}
	}

	if( eot_trigger(player, card, event) && instance->targets[2].player == 1 ){
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}

int generic_x_spell(int player, int card, event_t event, int zone, int mana_color, int effect){
	// Bitfields for effect
	// 1 --> Damage target
	// 8 --> Gain life if target for other effects is valid (Consume Spirit)
	// 8192 --> Pump target creature -X/-X
	// 16384 --> Mill target player

	// Use mana_color = COLOR_COLORLESS if X can be paid with any kind of mana

	/* This is currently used only by card_blaze() and card_swallowing_plague(), and nothing is assigned to
	 * card_swallowing_plague(). */

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE|TARGET_TYPE_PLANESWALKER);
	td.zone = zone;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_CAST ){
		if( can_target(&td) ){
			return ! check_battlefield_for_id(2, CARD_ID_GADDOCK_TEEG);
		}
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){

		if (!is_token(player, card)){
			if( mana_color > 0 ){
				charge_mana(player, mana_color, -1);
				if( spell_fizzled != 1 ){
					instance->info_slot = x_value;
				}
			}
			else{
				instance->info_slot = x_value;
			}
		}

		if( spell_fizzled != 1 ){
			if( zone == TARGET_ZONE_IN_PLAY ){
				pick_target(&td, "TARGET_CREATURE");	// nope; currently means "target creature or planeswalker"
			}
			if( zone == TARGET_ZONE_PLAYERS ){
				pick_target(&td, "TARGET_PLAYER");
			}
			if( zone == TARGET_ZONE_CREATURE_OR_PLAYER ){
				pick_target(&td, "TARGET_ANY");
			}
			if( get_id(player, card) == CARD_ID_FANNING_THE_FLAMES && has_mana(player, COLOR_COLORLESS, 3) ){//unused
				int choice = do_dialog(player, player, card, player, card, " Buyback\n Pass", 0);
				if( choice == 0 ){
					charge_mana(player, COLOR_COLORLESS, 3);
					if( spell_fizzled != 1 ){
						instance->targets[8].card = get_id(player, card);;
					}
				}
			}
		}

		set_special_flags2(player, card, SF2_X_SPELL);
	}

	else if(event == EVENT_RESOLVE_SPELL ){
			int amt = instance->info_slot;

			if( valid_target(&td)  ){
				if( effect & 1 ){	// used by: Blaze/Volcanic Geyser, Swallowing Plague
					damage_creature_or_player(player, card, event, amt);
				}
				if( effect & 8 ){	// used by: Swallowing Plague
					gain_life(player, amt);
				}
				if( effect & 8192 ){	// used by: nothing
					pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, -amt, -amt);
				}
				if( effect & 16384 ){	// used by: nothing
					mill(instance->targets[0].player, amt);
				}
			}

			if( instance->targets[8].card == CARD_ID_FANNING_THE_FLAMES ){	// unused
				bounce_permanent(player, card);
			}
			else{
				kill_card(player, card, KILL_DESTROY);
			}
	}
	return 0;
}

int steal_permanent_from_target_opponent_deck(int player, int card, event_t event, test_definition_t *this_test){

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_CREATURE );
	td.zone = TARGET_ZONE_PLAYERS;

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_RESOLVE_SPELL){
		if( valid_target(&td) ){
			new_global_tutor(player, instance->targets[0].player, TUTOR_FROM_DECK, TUTOR_PLAY, 0, AI_MAX_CMC, this_test);
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_ONLY_TARGET_OPPONENT, &td, NULL, 1, NULL);
}

extern int duel_newest_extra_turn(int player, int card);

static int timewalk_legacy(int player, int card, event_t event){
	card_instance_t *inst = get_card_instance(player, card);
	if( !(inst->token_status & STATUS_TIMEWALK) ){
		// A linked loss expires even when this turn or its end step was skipped.
		return last_chance_legacy(player, card, event);
	}

	if( event == EVENT_CLEANUP && !dword_4EF1B8 && duel_newest_extra_turn(player, card) ){
		dword_4EF1B8 = 1 << player;
		time_walk_flag = player;
		inst->token_status &= ~STATUS_TIMEWALK;
		if( inst->targets[1].player != 1 ){
			kill_card(player, card, KILL_EXILE);
		}
	}
	return 0;
}

static int create_time_walk_legacy(int player, int card){
	int legacy_card = create_legacy_effect(player, card, &timewalk_legacy);
	if( legacy_card < 0 ){
		return -1;
	}
	card_instance_t* legacy_inst = get_card_instance(player, legacy_card);
	legacy_inst->token_status |= STATUS_TIMEWALK | STATUS_PERMANENT;
	legacy_inst->targets[1].player = 0;
	time_walk_flag = player;
	ai_modifier += (player == AI ? 96 : -96);
	return legacy_card;
}
/* For reference:
int card_time_walk(int player, int card, event_t event){
	if (event == EVENT_CAN_CAST){
		return 1;
	} else if (event == EVENT_CAST_SPELL){
		if (affect_me(player, card)){
			ai_modifier += 96;
		}
	} else if (event == EVENT_RESOLVE_SPELL){
		create_time_walk_legacy(player, card);
		kill_card(player, card, KILL_BURY);
	}
	return 0;
}
*/

static int check_for_extra_turn_suppression(int player){
	int i;
	for(i=0; i<2; i++){
		int c;
		for(c=0; c<active_cards_count[i]; c++){
			if( in_play(i, c) && ! (is_humiliated(i, c, AL_STATIC)) && get_card_instance(i, c)->kill_code == 0){
				int id = get_id(i, c);
				if( id == CARD_ID_UGINS_NEXUS ){
					return 1;
				}
				if( id == CARD_ID_STRANGLEHOLD && i != player ){
					return 1;
				}
			}
		}
	}
	return 0;
}

int time_walk_effect(int player, int card){
	int legacy = -1;
	if( ! check_for_extra_turn_suppression(player) ){
		legacy = create_time_walk_legacy(player, card);
	}
	return legacy;
}

static int skip_next_turn_legacy(int player, int card, event_t event)
{
  /* Targets:
   * [0].player: player whose turn is to be skipped */
  if (event == EVENT_CAN_SKIP_TURN)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (current_turn == instance->targets[0].player && !(land_can_be_played & LCBP_SKIP_TURN))
		{
		  land_can_be_played |= LCBP_SKIP_TURN;
		  kill_card(player, card, KILL_EXILE);
		}
	}

  return 0;
}

int skip_next_turn(int player, int card, int t_player){
	int legacy = create_legacy_effect(player, card, &skip_next_turn_legacy);
	card_instance_t *instance = get_card_instance(player, legacy);
	instance->targets[0].player = t_player;
	return legacy;
}

// Returns true if the turn about to be started will be skipped instead.  Accurate only during EVENT_CAN_SKIP_TURN (the first event of each turn).
int this_turn_is_being_skipped(void)
{
  if (land_can_be_played & LCBP_SKIP_TURN)	// A skip-turn effect has already resolved.
	return 1;

  /* Look for a skip_next_turn_legacy targeting the current player.  The point of this is to find a skip-your-next-turn effect that will resolve this turn, but
   * hasn't yet (perhaps because you have a tapped Time Vault that gets checked before the effect card).  No need to check for other legacies if this is itself
   * being called from a legacy, though; we can just make the first one seen trigger.  Hence it just checks for LCBP_SKIP_TURN directly. */
  int p, c;
  for (p = 0; p <= 1; ++p)
	for (c = 0; c < active_cards_count[p]; ++c)
	  if (in_play(p, c))
		{
		  card_instance_t* inst = get_card_instance(p, c);
		  if (inst->internal_card_id == LEGACY_EFFECT_CUSTOM && inst->info_slot_fn == skip_next_turn_legacy && inst->targets[0].player == current_turn)
			return 1;
		}

  return 0;
}

enum
	{
		CPL_PAY_LIFE_FOR_SPELLS_OR_ACTIVATED_ABILITY = 1<<0,
	};

int can_pay_life_impl(int player, int amount, int flags){

	if(!life_total_can_change(player))
		return 0;

	if( (flags & CPL_PAY_LIFE_FOR_SPELLS_OR_ACTIVATED_ABILITY) && (check_battlefield_for_id(2, CARD_ID_ANGEL_OF_JUBILATION) || check_battlefield_for_id(2, CARD_ID_YASHARN_IMPLACABLE_EARTH)) )
		return 0;

	if( life[player] >= amount ){
		return 1;
	}

	return 0;
}

int can_pay_life_as_cost_for_spells_or_activated_abilities(int player, int amount){
	return can_pay_life_impl(player, amount, CPL_PAY_LIFE_FOR_SPELLS_OR_ACTIVATED_ABILITY);
}

int can_pay_life(int player, int amount){
	return can_pay_life_impl(player, amount, 0);
}

// Stores an internal count of attackers in (player,card)->targets[1].player; returns that amount.

// As declare_attackers_trigger, but attacking cards must also pass test.

int pick_target_nonbasic_land(int player, int card, int cannot_cancel)
{
  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_LAND);
  td.required_subtype = SUBTYPE_NONBASIC;
  td.allow_cancel = cannot_cancel ? 0 : 1;

  card_instance_t *instance = get_card_instance(player, card);

  instance->number_of_targets = 0;

  if (can_target(&td) && pick_target(&td, "TARGET_NONBASIC_LAND"))
	{
	  if (instance->targets[0].player == player)
		ai_modifier -= 128;

	  return 1;
	}

  cancel = 1;
  return 0;
}

extern int hack_xx;
// A generalization of charge_mana_for_double_x().  num_x==2 => charge XX.  num_x==3 => charge XXX.  etc.  Returns total mana spent, not what X is.

// Charges XX of color.  Returns total mana spent, not what X is.

void check_damage_test(int source_of_damage_player, int source_of_damage_card, event_t event, ddbm_flags_t mode,
						int triggering_player, int triggering_card, int type /*optional*/,test_definition_t *test/*optional*/)
{
	if (event == EVENT_DEAL_DAMAGE){
		card_instance_t* instance = get_card_instance(triggering_player, triggering_card);
		card_instance_t* damage = get_card_instance(affected_card_controller, affected_card);
		if (damage->internal_card_id == damage_card && damage->info_slot > 0 ){
			if( source_of_damage_player != ANYBODY && damage->damage_source_player != source_of_damage_player ){
				return;
			}
			if( source_of_damage_card != -1 && damage->damage_source_card != source_of_damage_card ){
				return;
			}
			if( test != NULL ){
				if( in_play(damage->damage_source_player, damage->damage_source_card) ){
					if( ! new_make_test_in_play(damage->damage_source_player, damage->damage_source_card, -1, test) ){
						return;
					}
				}
				else{
					int iid = get_internal_card_id_from_csv_id(damage->display_pic_csv_id);
					if( ! new_make_test(source_of_damage_player, iid, -1, test) ){
						return;
					}
				}
			}
			if( type ){
				int dmg_type = damage->targets[3].player;
				if( in_play(damage->damage_source_player, damage->damage_source_card) ){
					dmg_type = get_type(damage->damage_source_player, damage->damage_source_card);
				}
				if( !(dmg_type & type) ){
					return;
				}
			}

			if( damage_is_to_planeswalker(damage) ){
				if (!(mode & DDBM_MAY_DAMAGE_PLANESWALKER)){
					return;
				}
			}

			if (mode & (DDBM_MUST_DAMAGE_PLAYER | DDBM_MUST_DAMAGE_CREATURE | DDBM_MUST_DAMAGE_TRIGGERING_PLAYER |
						DDBM_MUST_DAMAGE_OPPONENT) )
			{
				if( damage->damage_target_card == -1 ){
					if( mode & DDBM_MUST_DAMAGE_CREATURE ){
						return;
					}
					else{
						if( !(mode & (DDBM_MUST_DAMAGE_PLAYER | DDBM_MUST_DAMAGE_TRIGGERING_PLAYER | DDBM_MUST_DAMAGE_OPPONENT)) ){
							return;
						}
						if( (mode & DDBM_MUST_DAMAGE_TRIGGERING_PLAYER) && damage->damage_target_player != triggering_player ){
							return;
						}
						if( (mode & DDBM_MUST_DAMAGE_OPPONENT) && damage->damage_target_player != 1-triggering_player ){
							return;
						}
					}
				}
				else{
					if( !(mode & DDBM_MUST_DAMAGE_CREATURE) ){
						return;
					}
				}
			}

			if ((mode & DDBM_MUST_BE_COMBAT_DAMAGE) && !(damage->token_status & (STATUS_COMBAT_DAMAGE|STATUS_FIRST_STRIKE_DAMAGE))){
				return;
			}

			if (is_humiliated(triggering_player, triggering_card, AL_TRIG)){
				return;
			}

			if( mode & DDBM_TRACE_DAMAGING_SOURCES ){
				if( instance->info_slot < 0 ){
					instance->info_slot = 0;
				}
				int pos = instance->info_slot;
				if( pos < 10 ){
					instance->targets[pos].player = damage->damage_source_player;
					instance->targets[pos].card = damage->damage_source_card;
					instance->info_slot++;
				}
			}
			else{
				int count_pos = mode & DDBM_STORE_IN_TARGETS_9 ? 9 : 8;
				if (instance->targets[count_pos].player < 0){
					instance->targets[count_pos].player = 0;
				}
				++instance->targets[count_pos].player;
				if (mode & DDBM_TRACE_DAMAGED_PLAYERS){
					if(instance->targets[1].player == -1){
						instance->targets[1].player = 0;
					}
					if (damage->damage_target_player == 1){
						++SET_BYTE1(instance->targets[1].player);
					} else {
						++SET_BYTE0(instance->targets[1].player);
					}
				}

				if (mode & DDBM_REPORT_DAMAGE_DEALT){
					if (instance->targets[16].player < 0){
						instance->targets[16].player = 0;
					}
					if (mode & DDBM_TRACE_DAMAGED_PLAYERS){
						if (damage->damage_target_player == 1){
							SET_BYTE1(instance->targets[16].player) += damage->info_slot;
						}
						else{
							SET_BYTE0(instance->targets[16].player) += damage->info_slot;
						}
					}
					else{
						instance->targets[16].player += damage->info_slot;
					}
				}
			}
		}
	}
}

void check_damage(int source_of_damage_player, int source_of_damage_card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card){
	check_damage_test(source_of_damage_player, source_of_damage_card, event, mode, triggering_player, triggering_card, -1, NULL);
}

int resolve_damage_trigger(int player, int card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card){
	// DDBM_TRACE_DAMAGING_SOURCES must be used here too if it's used in "check_damage_test" or this either won't work or will glitch
	if( trigger_condition == TRIGGER_DEAL_DAMAGE && affect_me(triggering_player, triggering_card) &&
		reason_for_trigger_controller == triggering_player ){

		card_instance_t* instance = get_card_instance(triggering_player, triggering_card);
		int count_pos = mode & DDBM_STORE_IN_TARGETS_9 ? 9 : 8;
		if( mode & DDBM_TRACE_DAMAGING_SOURCES ){
			if( instance->info_slot <= 0 ){
				return 0;
			}
		}
		else{
			if (instance->targets[count_pos].player <= 0){
				return 0;
			}
		}

		if(event == EVENT_TRIGGER){
			if( mode & DDBM_TRIGGER_OPTIONAL ){
				event_result |= RESOLVE_TRIGGER_AI(triggering_player);
			}
			else{
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				int packets_dealt = instance->targets[count_pos].player;
				if( mode & DDBM_TRACE_DAMAGING_SOURCES ){
					packets_dealt = instance->info_slot;
					instance->info_slot = 0;
				}
				else{
					instance->targets[count_pos].player = 0;
				}
				if( !(mode & DDBM_REPORT_DAMAGE_DEALT) ){
					instance->targets[16].player = 0;
				}
				if( card >= 0 && (get_card_instance(player, card)->token_status & STATUS_TRIGGER_CARD) ){	//kill backup cards ( see damage_dealt_by_me_arbitrary() )
					destroy_attached_auras_and_obliterate_card(player, card);
					obliterate_card(player, card);
				}
				return packets_dealt;
		}
		else if (event == EVENT_END_TRIGGER){
				instance->targets[16].player = 0;
				if( mode & DDBM_TRACE_DAMAGING_SOURCES ){
					instance->info_slot = 0;
				}
				else{
					instance->targets[count_pos].player = 0;
				}
				if (mode & DDBM_TRACE_DAMAGED_PLAYERS){
					instance->targets[1].player = 0;
				}
		}
	}

	return 0;
}

/* Just like damage_dealt_by_me(), except can specify a different triggering_player and triggering_card that highlights for the trigger and which gets its
 * targets[1,8,16].player overwritten instead of player/card. */
// A creature sacrificed while resolving its own damage trigger has normally
// consumed all its packets. Only keep a copy for an outstanding trigger or
// damage from this source that has yet to be dealt.
static int has_pending_source_damage(int player, int card, ddbm_flags_t mode){
	card_instance_t* instance = get_card_instance(player, card);
	if( (mode & DDBM_TRACE_DAMAGING_SOURCES) ? instance->info_slot > 0
		: instance->targets[(mode & DDBM_STORE_IN_TARGETS_9) ? 9 : 8].player > 0 ){
		return 1;
	}
	for( int p = 0; p < 2; ++p ){
		for( int c = 0; c < active_cards_count[p]; ++c ){
			card_instance_t* damage = get_card_instance(p, c);
			if( damage->internal_card_id == damage_card && damage->damage_source_player == player
				&& damage->damage_source_card == card && !(damage->state & STATE_TAPPED)
				&& (!(mode & DDBM_MUST_BE_COMBAT_DAMAGE) || (damage->token_status & (STATUS_COMBAT_DAMAGE | STATUS_FIRST_STRIKE_DAMAGE))) ){
				return 1;
			}
		}
	}
	return 0;
}

int damage_dealt_by_me_arbitrary(int player, int card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card){

	if (mode & DDBM_NOT_ME){
		return 0;
	}

	if (player < 0 || player > 2 || card < 0  || card > 150)
		return 0;

	ASSERT(!(mode & DDBM_TRACE_DAMAGED_CREATURES) && "unimplemented for damage_dealt_by_me_arbitrary");
	/* If that does become implemented, at least half the calls to this with DDBM_MUST_DAMAGE_PLAYER and to has_combat_damage_been_inflicted_to_a_player()
	 * should be re-examined - many of their cards say something like "Whenever ~ deals combat damage to a player, that player does something/do something
	 * to that player", and they all still assume "that player" is always opponent */

	check_damage(player, card, event, mode, triggering_player, triggering_card);

	if( event == EVENT_GRAVEYARD_FROM_PLAY && affect_me(player, card) && check_battlefield_for_id(2, cards_data[damage_card].id) && !(get_card_instance(player, card)->token_status & STATUS_TRIGGER_CARD)
		&& (player != triggering_player || card != triggering_card || has_pending_source_damage(player, card, mode)) ){
		card_instance_t* instance = get_card_instance(player, card);
		int dead = add_card_to_hand(player, instance->backup_internal_card_id);
		hand_count[player]--;
		card_instance_t* dead_inst = get_card_instance(player, dead);
		dead_inst->token_status = (instance->token_status | STATUS_TRIGGER_CARD);
		dead_inst->kill_code = 0;
		dead_inst->damage_on_card = 0;
		dead_inst->damage_target_player = instance->damage_target_player;
		dead_inst->damage_target_card = instance->damage_target_card;
		memcpy(dead_inst->targets, instance->targets, sizeof(instance->targets));
		dead_inst->info_slot = get_card_instance(player, card)->info_slot;
		dead_inst->state |= STATE_IN_PLAY;
		int p, c;
		for(p=0;p<2;p++){
			for(c=0;c<active_cards_count[p];c++){
				if( get_card_instance(p, c)->internal_card_id == damage_card && get_card_instance(p, c)->damage_source_player == player && get_card_instance(p, c)->damage_source_card == card ){
					get_card_instance(p, c)->damage_source_card = dead;
				}
				if( get_card_instance(p, c)->internal_card_id != damage_card && get_card_instance(p, c)->damage_target_player == player && get_card_instance(p, c)->damage_target_card == card ){
					if( has_subtype(p, c, SUBTYPE_AURA) )
						attach_aura_to_target(p, c, event, player, dead);
					else if( is_equipment(p, c) ){	// equip_target_creature(), minus the sound effect and EVENT_EQUIPMENT_ATTACHED
						unattach(p, c);
						card_instance_t *eq = get_card_instance(p, c);
						eq->damage_target_player = eq->targets[8].player = player;
						eq->damage_target_card = eq->targets[8].card = dead;
						int leg = create_targetted_legacy_effect(p, c, &equipment_legacy, player, dead);
						get_card_instance(p, leg)->token_status |= STATUS_INVISIBLE_FX;
						if( get_id(p, c) == CARD_ID_NIM_DEATHMANTLE ){
							force_a_subtype(player, dead, SUBTYPE_ZOMBIE);
						}
						if( get_id(p, c) == CARD_ID_ASSAULT_SUIT ){
							set_special_flags2(player, dead, SF2_CANNOT_BE_SACRIFICED);
						}
					}
					else{
						get_card_instance(p, c)->damage_target_card = dead;
					}
				}
			}
		}
	}

	if(event == EVENT_CHANGE_TYPE && !check_battlefield_for_id(2, cards_data[damage_card].id) && get_card_instance(player, card)->token_status & STATUS_TRIGGER_CARD){
		destroy_attached_auras_and_obliterate_card(player, card);
		obliterate_card(player, card);
	}

	return resolve_damage_trigger(player, card, event, mode, triggering_player, triggering_card);
}

// Overwrites instance->targets[8].player, instance->targets[16].player, and for some modes instance->targets[1].player.
int damage_dealt_by_me(int player, int card, event_t event, ddbm_flags_t mode){
	return damage_dealt_by_me_arbitrary(player, card, event, mode, player, card);
}

// A common case.  Uses targets[1], [8], [16].player, as usual.  DDBM_MUST_DAMAGE_PLAYER and DDBM_TRACE_DAMAGED_PLAYERS are added to mode.
void whenever_i_deal_damage_to_a_player_he_discards_a_card(int player, int card, int event, ddbm_flags_t mode, int discard_is_random)
{
  if (damage_dealt_by_me(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | mode))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int times_damaged[2] = { BYTE0(instance->targets[1].player), BYTE1(instance->targets[1].player) };
	  instance->targets[1].player = 0;
	  new_multidiscard(0, times_damaged[0], discard_is_random, player);
	  new_multidiscard(1, times_damaged[1], discard_is_random, player);
	}
}

// A common case of damage_dealt_by_me_arbitrary(), this triggers on damage dealt by the card (not necessarily a creature) {player,card} is attached to.
int attached_creature_deals_damage(int player, int card, event_t event, ddbm_flags_t mode)
{
  if (IS_DDBM_EVENT(event) && player > -1 && card > -1)
	{
	  card_instance_t* instance;
	  if( (instance = in_play(player, card)) )
		{
		  int p = instance->damage_target_player, c = instance->damage_target_card;
		  return damage_dealt_by_me_arbitrary(p, c, event, mode, player, card);
		}
	}
  return 0;
}

// A common case of damage_dealt_by_me_arbitrary(), this triggers on damage dealt by the card {player,card} is equipping.
int equipped_creature_deals_damage(int player, int card, event_t event, ddbm_flags_t mode)
{
  return attached_creature_deals_damage(player, card, event, mode | DDBM_STORE_IN_TARGETS_9);
}

/* Sets triggering_player/card's targets[7].player to number of times damaged and targets[7].card to total amount of damage.  Uses targets[6] internally.  Most
 * DDBM_* flags unimplemented. */
int damage_dealt_to_me_arbitrary(int player, int card, event_t event, ddbm_flags_t mode, int triggering_player, int triggering_card)
{
  ASSERT(!(mode & DDBM_MUST_DAMAGE_OPPONENT) && "unimplemented for damage_dealt_to_me_arbitrary");
  ASSERT(!(mode & DDBM_REPORT_DAMAGE_DEALT) && "unimplemented for damage_dealt_to_me_arbitrary");
  ASSERT(!(mode & DDBM_MUST_DAMAGE_PLAYER) && "unimplemented for damage_dealt_to_me_arbitrary");
  ASSERT(!(mode & DDBM_MUST_DAMAGE_CREATURE) && "unimplemented for damage_dealt_to_me_arbitrary");
  ASSERT(!(mode & DDBM_MAY_DAMAGE_PLANESWALKER) && "unimplemented for damage_dealt_to_me_arbitrary");
  // Explicitly ignore DDBM_NOT_ME
  ASSERT(!(mode & DDBM_TRACE_DAMAGED_CREATURES) && "unimplemented for damage_dealt_to_me_arbitrary");
  ASSERT(!(mode & DDBM_STORE_IN_TARGETS_9) && "unimplemented for damage_dealt_to_me_arbitrary");

	card_instance_t* damage = damage_being_dealt(event);
	if ( damage )
	{
		if( card > -1 && damage->damage_target_card != card )
			return 0;

		if( player > -1 && player < ANYBODY && damage->damage_target_player != player )
			return 0;

		if ((mode & DDBM_MUST_BE_COMBAT_DAMAGE) && !(damage->token_status & (STATUS_COMBAT_DAMAGE|STATUS_FIRST_STRIKE_DAMAGE)))
			return 0;

		card_instance_t* instance = get_card_instance(triggering_player, triggering_card);
		if (instance->targets[6].player < 0)
			instance->targets[6].player = 0;
		if( mode & DDBM_TRACE_DAMAGED_PLAYERS ){
			if( damage->damage_target_player == 0 )
				SET_BYTE0(instance->targets[6].player)++;
			else
				SET_BYTE1(instance->targets[6].player)++;
		}
		else{
			++instance->targets[6].player;
		}

		if (instance->targets[6].card < 0)
			instance->targets[6].card = damage->info_slot;
		else
			instance->targets[6].card += damage->info_slot;
	}

	if (trigger_condition == TRIGGER_DEAL_DAMAGE && affect_me(triggering_player, triggering_card) && reason_for_trigger_controller == triggering_player)
	{

		if( is_humiliated(triggering_player, triggering_card, AL_TRIG) )
			return 0;

		card_instance_t* instance = get_card_instance(triggering_player, triggering_card);
		if (instance->targets[6].player <= 0)
			return 0;

		if (event == EVENT_TRIGGER)
		{
			if (mode & DDBM_TRIGGER_OPTIONAL)
				event_result |= RESOLVE_TRIGGER_AI(triggering_player);
			else
				event_result |= RESOLVE_TRIGGER_MANDATORY;
		}
		else if(event == EVENT_RESOLVE_TRIGGER)
		{
			if( mode & DDBM_TRACE_DAMAGED_PLAYERS ){
				int result = instance->targets[6].player;
				instance->targets[6].player = instance->targets[6].card = 0;
				return result;
			}
			else{
				instance->targets[7] = instance->targets[6];	// struct copy
				instance->targets[6].player = 0;
				instance->targets[6].card = 0;
				return 1;
			}
		}
		else if (event == EVENT_END_TRIGGER)
		{
			instance->targets[6].player = 0;
			instance->targets[6].card = 0;
		}
	}

	return 0;
}

#if 0
/* Returns total damage dealt in instance->targets[1].card, but gets very confused if targets[16].player (for replaced damage) is set.  Number of times damaged
 * in instance->info_slot - 2, but maxes at 10.  Overwrites all targets [1]-[9], but uses [1].player internally and nothing looks at what it writes to [2]-[9].
 * Caller is expected to clear info_slot if it does inspect them.  Should therefore never be used unless it's the triggering card being damaged.  Also isn't
 * usable with any of the damage_dealt_by_me() variants on the same card.  Doesn't appear fit for use except for the bare fact of damage having been dealt;
 * deprecating. */
int damage_dealt_to_me(int player, int card, event_t event, int mode){
	// Bitfields for mode
	// 1 --> Optional trigger
	// 2 --> Mandatory trigger

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_DEAL_DAMAGE ){
		card_instance_t *damage= get_card_instance( affected_card_controller, affected_card);
		if( damage->internal_card_id == damage_card ){
			if( damage->damage_target_card == card && damage->damage_target_player == player ){
					int good = 0;
					if( damage->info_slot > 0 ){
						good = damage->info_slot;
					}
					else{
						card_instance_t *trg = get_card_instance(damage->damage_source_player, damage->damage_source_card);
						if( trg->targets[16].player > 0 ){
							good = trg->targets[16].player;
						}
					}

					if( good > 0 ){
						if( instance->info_slot < 2 ){
							instance->info_slot = 2;
						}
						if( instance->info_slot < 10 ){
							instance->targets[instance->info_slot].player = damage->damage_source_player;
							instance->targets[instance->info_slot].card = damage->damage_source_card;
							instance->info_slot++;
						}
						if( instance->targets[1].player < 0 ){
							instance->targets[1].player = 0;
						}
						instance->targets[1].player+=good;
					}
			}
		}
	}

	if( instance->targets[1].player > 0 && trigger_condition == TRIGGER_DEAL_DAMAGE && affect_me(player, card) &&
		reason_for_trigger_controller == player ){
		if(event == EVENT_TRIGGER){
			if( mode & 1 ){
				event_result |= 1+player;
			}
			else{
				event_result |= 2;
			}
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				instance->targets[1].card = instance->targets[1].player;
				instance->targets[1].player = 0;
				return 1;
		}
		else if(event == EVENT_END_TRIGGER){
			instance->targets[1].player = 0;
		}
	}

	return 0;
}
#endif

int sengir_vampire_trigger(int player, int card, event_t event, int trig_mode){

	card_instance_t *instance = get_card_instance( player, card );

	if( is_humiliated(player, card, AL_TRIG) ){
		return 0;
	}

	if( event == EVENT_DEAL_DAMAGE ){
		card_instance_t *damage= get_card_instance( affected_card_controller, affected_card);
		if( damage->internal_card_id == damage_card && damage->info_slot > 0 ){
			if( damage->damage_source_card == card && damage->damage_source_player == player &&
				damage->damage_target_card != -1
			  ){
				if( instance->targets[1].player < 10 ){
					int good = 1;
					if( instance->targets[1].player > 2 ){
						int i;
						for(i=2; i<instance->targets[1].player; i++){
							if( damage->damage_target_player == instance->targets[i].player &&
								damage->damage_target_card == instance->targets[i].card
							  ){
								good = 0;
								break;
							}
						}
					}
					if( good == 1 ){
						if( instance->targets[1].player < 2 ){
							instance->targets[1].player = 2;
						}
						int pos = instance->targets[1].player;
						instance->targets[pos].player = damage->damage_target_player;
						instance->targets[pos].card = damage->damage_target_card;
						instance->targets[1].player++;
					}
				}
			}
		}
	}

	if( event == EVENT_GRAVEYARD_FROM_PLAY ){
		if( ! in_play(affected_card_controller, affected_card) ){ return 0; }
		if( is_what(affected_card_controller, affected_card, TYPE_CREATURE) ){
			if( is_this_dying(affected_card_controller, affected_card) ){
				if( instance->targets[1].player > 2 ){
					int i;
					for(i=2; i<instance->targets[1].player; i++){
						if( instance->targets[i].player == affected_card_controller &&
							instance->targets[i].card == affected_card
						  ){
							if( !check_for_death_trigger_removal(affected_card_controller, affected_card) ){
								if( instance->targets[11].player < 0 ){
									instance->targets[11].player = 0;
								}
								instance->targets[11].player++;
								instance->targets[i].player = get_owner(instance->targets[i].player, instance->targets[i].card);
								instance->targets[i].card = get_id(affected_card_controller, affected_card);
							}
						}
					}
				}
			}
		}
	}

	if( instance->targets[11].player > 0 && trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && player == reason_for_trigger_controller &&
		affect_me(player, card )
	  ){
		if(event == EVENT_TRIGGER){
			event_result |= trig_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				instance->targets[11].card = instance->targets[11].player;
				instance->targets[11].player = 0;
				return 1;
		} else if (event == EVENT_END_TRIGGER){
			instance->targets[11].player = 0;
		}
	}

	if( current_phase == PHASE_UNTAP ){
		instance->targets[1].player = 2;
	}

	return 0;
}

int target_player_skips_untap(int player, int card, event_t event){
	// Skip-untap effect handled in engine.c:untap_phase()
	return 0;
}

int target_player_skips_next_untap(int player, int card, int t_player ){
	int legacy = create_legacy_effect(player, card, &target_player_skips_untap);
	card_instance_t *instance = get_card_instance(player, legacy);
	instance->targets[0].player = t_player;
	instance->targets[0].card = SKIP_UNTAP_MARKER;
	return legacy;
}

/* Uses targets[9] to store the player/card it was attached to at the time it was activated.  Should be called *before* the EVENT_RESOLVE_ACTIVATION handler if
 * td is provided. */

/* Uses targets[9] to store the player/card it was attached to at the time it was activated and info_slot to store the choice made.  Returns 1 during
 * EVENT_RESOLVE_ACTIVATION if the activated ability was selected, 0 if it was equipped. */

#define ALLOW_REEQUIP 1

#ifndef ALLOW_REEQUIP
static const char* already_equipping(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
  if (is_equipping(targeting_player, targeting_card))
	{
	  card_instance_t* instance = get_card_instance(targeting_player, targeting_card);
	  if (instance->damage_target_card == card && instance->damage_target_player == player)
		return "already equipping";
	}
  return NULL;
}
#endif

int hack_what_was_sacced_for_gaa = 0;	// valid only immediately after calling generic_activated_ability with event == EVENT_ACTIVATE.

int this_dies_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode)
{
  return this_dies_trigger_impl(player, card, event, trigger_mode, player, 0, 0);
}

int attached_creature_dies_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode)
{
  return this_dies_trigger_impl(player, card, event, trigger_mode, player, 1, 0);
}

int attached_creature_dies_trigger_for_controller(int player, int card, event_t event, resolve_trigger_t trigger_mode)
{
  return this_dies_trigger_impl(player, card, event, trigger_mode, 3, 1, 0);
}

int pick_target_permanent(target_definition_t *td){
	int type = td->required_type;

	if( type == TYPE_CREATURE ){
		if( pick_target(td, "TARGET_CREATURE") ){
			return 1;
		}
	}
	else if( type == TYPE_ARTIFACT ){
		if( pick_target(td, "TARGET_ARTIFACT") ){
			return 1;
		}
	}

	else if( type == TYPE_ENCHANTMENT ){
		if( pick_target(td, "TARGET_ENCHANTMENT") ){
			return 1;
		}
	}

	else if( type == TYPE_LAND ){
		if( pick_target(td, "TARGET_LAND") ){
			return 1;
		}
	}
	else{
		if( pick_target(td, "TARGET_PERMANENT") ){
			return 1;
		}
	}
	return 0;
}

int bounce_permanent_at_upkeep(int player, int card, event_t event, target_definition_t *td){

	card_instance_t *instance = get_card_instance(player, card);

	if( current_turn == player && !(is_humiliated(player, card, AL_TRIG)) && trigger_condition == TRIGGER_UPKEEP && affect_me(player, card)
	     && reason_for_trigger_controller == player ){
		if(event == EVENT_TRIGGER && can_target(td) ){
			event_result |= 2;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				int count = count_upkeeps(player);
				while( count > 0 && can_target(td) ){
						if( pick_target_permanent(td) ){
							instance->number_of_targets = 1;
							bounce_permanent(instance->targets[0].player, instance->targets[0].card);
						}
						count--;
				}
		}
	}

	return 0;
}

int card_from_list(int player, int mode, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5){
	// bitflags for mode :
	// 1 --> must return a correct value
	// 2 --> Will return a CSVID
	// 4 --> Will return an Internal Card Id
	int result = -1;
	if( ai_is_speculating != 1 ){
			while( 1 ){
				int cfl = choose_a_card("Choose a card", -1, -1);
				if( make_test(player, cfl, -1, type, flag1, subtype, flag2, color, flag3, id, flag4, cc, flag5) ){
					if( mode & 2 ){
						result = cards_data[cfl].id;
						break;
					}
					if( mode & 4 ){
						result = cfl;
						break;
					}
				}
				else{
					if( !(mode & 1)  ){
						break;
					}
				}
			}
	}
	return result;
}

int id_legacy(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);

	if( instance->targets[2].player > 0 ){
		if( (instance->targets[2].player & 1) && eot_trigger(player, card, event) ){
			kill_card(player, card, KILL_EXILE);
		}
	}
	return 0;
}

int create_id_legacy(int player, int card, int t_player, int t_card, int mode){
	int legacy = -1;
	if( t_card != -1 ){
		legacy = create_targetted_legacy_effect(player, card, &id_legacy, t_player, t_card);
	}
	else{
		legacy = create_legacy_effect(player, card, &id_legacy);
	}
	card_instance_t *leg = get_card_instance(player, legacy);
	leg->targets[1].player = player;
	leg->targets[1].card = card;
	if( t_card == -1 ){
		leg->targets[0].player = t_player;
	}
	leg->targets[2].player = mode;
	leg->targets[2].card = get_id(player, card);
	leg->targets[3].card = get_id(player, card);
	return legacy;
}

int check_for_id_legacy(int player, int id){
	int i;
	for(i=0; i<2; i++){
		if( i == player || player == 2 ){
			int count = 0;
			while( count < active_cards_count[i] ){
					if( in_play(i, count) && is_what(i, count, TYPE_EFFECT) ){
						card_instance_t *instance = get_card_instance(i, count);
						if( instance->targets[2].card == id || instance->targets[3].card == id ){
							return count;
						}
					}
					count++;
			}
		}
	}
	return -1;
}

int exile_if_would_be_put_into_graveyard_legacy(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance( player, card );
	if( instance->targets[0].player > -1 ){
		if( event == EVENT_GRAVEYARD_FROM_PLAY && affect_me(instance->targets[0].player, instance->targets[0].card) ){
			card_instance_t *this = get_card_instance( instance->targets[0].player, instance->targets[0].card );
			if( this->kill_code > 0 && this->kill_code < KILL_EXILE ){
				this->kill_code = KILL_EXILE;
			}
		}
		if( instance->targets[1].player > 0 && (instance->targets[1].player & 1) && eot_trigger(player, card, event) ){
			remove_special_flags2(instance->targets[0].player, instance->targets[0].card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE);
			kill_card(player, card, KILL_EXILE);
		}
	}
	return 0;
}

void exile_if_would_be_put_into_graveyard(int player, int card, int t_player, int t_card, int mode){
	if( t_player > -1 && t_card > -1 ){
		set_special_flags2(t_player, t_card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE);
		int legacy = create_targetted_legacy_effect(player, card, &exile_if_would_be_put_into_graveyard_legacy, t_player, t_card);
		card_instance_t *instance = get_card_instance( player, legacy );
		instance->targets[1].player = mode;
	}
}

void null_casting_cost(int player, int card)
{
  card_ptr_t *c = cards_ptr[get_id(player, card)];
  COST_COLORLESS -= get_updated_casting_cost(player, card, -1, EVENT_MODIFY_COST, c->req.req_colorless);
  COST_BLACK -= c->req.req_black;
  COST_BLUE -= c->req.req_blue;
  COST_GREEN -= c->req.req_green;
  COST_RED -= c->req.req_red;
  COST_WHITE -= c->req.req_white;
}

void infinite_casting_cost(void){
	COST_COLORLESS = COST_BLACK = COST_BLUE = COST_GREEN = COST_RED = COST_WHITE = 100;
}

// source_player/source_card are the source of the effect.  If they're unknown, put the revealed player/card there and use -1,-1 for revealed_player, revealed_card.
int die_at_end_of_combat(int player, int card, event_t event){

	if( end_of_combat_trigger(player, card, event, 2) ){
		card_instance_t *instance = get_card_instance(player, card);
		kill_card(instance->targets[0].player, instance->targets[0].card, KILL_DESTROY);
	}

    if (trigger_condition == TRIGGER_END_COMBAT && affect_me(player, card) && reason_for_trigger_controller == player
		&& event == EVENT_END_TRIGGER)	// If trigger is countered, it doesn't repeat next combat
	  kill_card(player, card, KILL_EXILE);

	return 0;
}

int reveal_any_number_of_cards_of_selected_color(int player, int card, int selected_color){

	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ANY);
	td.zone = TARGET_ZONE_HAND;
	td.illegal_abilities = 0;
	td.allowed_controller = player;
	td.preferred_controller = player;
	td.required_color = selected_color;

	card_instance_t *instance = get_card_instance(player, card);


	int revealed = 0;
	int cards_array[ 500 ];
	int choice = do_dialog(player, player, card, -1, -1, " Auto mode\n Manual mode", 0);

	if( choice == 1){
		int stop = 0;
		while( can_target(&td) && stop != 1){
			   if( pick_target(&td, "TARGET_CARD") ){
				   if( valid_target(&td) ){
					   card_instance_t *rev_card = get_card_instance(player, instance->targets[0].card);
					   cards_array[revealed] = rev_card->internal_card_id;
					   instance->targets[revealed+1].card = instance->targets[0].card;
					   rev_card->state |= STATE_CANNOT_TARGET;
					   revealed++;
				   }
			   }
			   else{
					stop = 1;
			   }
		}

		if( revealed > 0){
			int i;
			for(i=0;i<revealed; i++){
				card_instance_t *crd = get_card_instance(player, instance->targets[i+1].card);
				crd->state &= ~STATE_CANNOT_TARGET;
			}
		}
	}

	if( choice == 0){
		int i;
		for(i=0;i<active_cards_count[player]; i++){
			if( in_hand(player, i) && ( get_color(player, i) & selected_color) ){
				card_instance_t *rev_card = get_card_instance(player, i);
				cards_array[revealed] = rev_card->internal_card_id;
				revealed++;
			}
		}
	}

	if( revealed > 0){
		show_deck( player, cards_array, revealed, "Cards revealed", 0, str_Done );
	}

	return revealed;
}

// Identical to reveal_card_iid, but arbitrary text so you can pretend it's not a reveal
int reveal_cards_from_hand(int player, int card, test_definition_t *this_test){

	this_test->id = CARD_ID_RULES_ENGINE;
	this_test->id_flag = 1;

	int ha[100];
	int hac = 0;
	int rev[100];
	int revealed = 0;

	int count = 0;
	while( count < active_cards_count[player] ){
			if( in_hand(player, count) ){
				card_instance_t *crd = get_card_instance(player, count);
				ha[hac] = crd->internal_card_id;
				hac++;
			}
			count++;
	}
	if( hac > 0 ){
		int choice = 0;
		if( player == HUMAN ){
			choice = do_dialog(player, player, card, -1, -1, " Auto mode\n Manual mode", 0);
		}
		if( choice == 1){
			while( 1 ){
					int selected = show_deck( HUMAN, ha, hac, "Select a card to reveal.", 0, str_Done );
					if( selected != -1 ){
						if( new_make_test(player, ha[selected], -1, this_test) ){
							rev[revealed] = ha[selected];
							revealed++;
							ha[selected] = get_internal_card_id_from_csv_id(CARD_ID_RULES_ENGINE);
						}
						else{
							break;
						}
					}
					else{
						break;
					}
			}
		}
		else{
			count = 0;
			while( count < hac ){
					if( new_make_test(player, ha[count], -1, this_test) ){
						rev[revealed] = ha[count];
						revealed++;
					}
					count++;
			}
		}
		if( revealed > 0){
			show_deck( HUMAN, rev, revealed, "Cards revealed", 0, str_Done );
		}
	}
	return revealed;
}

// Gives the human a choice whether to reveal a card or not.  The AI always does.  Returns 1 if revealed.
void reveal_card(int source_player, int source_card, int revealed_player, int revealed_card)
{
  if (ai_is_speculating != 1)
	{
	  load_text(0, "REVEALS");
	  DIALOG(source_player, source_card, EVENT_ACTIVATE,
			 DLG_FULLCARD(source_player, source_card),
			 DLG_SMALLCARD(revealed_player, revealed_card),
			 DLG_MSG(text_lines[0]));
	}
}

void reveal_card_iid(int source_player, int source_card, int revealed_iid)
{
  if (ai_is_speculating != 1 && revealed_iid != -1)
	{
	  load_text(0, "REVEALS");
	  DIALOG(source_player, source_card, EVENT_ACTIVATE,
			 DLG_FULLCARD(source_player, source_card),
			 DLG_SMALLCARD_ID(revealed_iid),
			 DLG_MSG(text_lines[0]));
	}
}

void look_at_iid(int source_player, int source_card, int revealed_iid, const char* prompt)
{
  if (ai_is_speculating != 1 && revealed_iid != -1)
	DIALOG(source_player, source_card, EVENT_ACTIVATE,
		   DLG_FULLCARD(source_player, source_card),
		   DLG_SMALLCARD_ID(revealed_iid),
		   DLG_MSG(prompt));
}

int reveal_card_optional_iid(int source_player, int source_card, int revealed_iid, const char* prompt/*optional*/)
{
  if (ai_is_speculating != 1 && revealed_iid != -1)
	{
	  if (source_player == AI)
		{
		  reveal_card_iid(source_player, source_card, revealed_iid);
		  return 1;
		}

	  return 1 == DIALOG(source_player, source_card, EVENT_ACTIVATE,
						 DLG_FULLCARD(source_player, source_card),
						 DLG_SMALLCARD_ID(revealed_iid),
						 DLG_NO_CANCEL,
						 prompt ? prompt : "Reveal", 1, 1,
						 "Pass", 1, 1);
	}
  else
	return 0;
}

int evincars(int player, int card, event_t event, color_test_t color)
{
  if ((event == EVENT_POWER || event == EVENT_TOUGHNESS)
	  && !affect_me(player, card)
	  && in_play(player, card) && in_play(affected_card_controller, affected_card)
	  && !(is_humiliated(player, card, AL_STATIC)))
	{
	  if (get_color(affected_card_controller, affected_card) & get_sleighted_color_test(player, card, color))
		++event_result;
	  else
		--event_result;
	}

  return 0;
}

void set_pt_and_abilities(int player, int card, event_t event, int pow, int tou, int key, int s_key){

		if( event == EVENT_POWER && affect_me(player, card) ){
			set_base_pt(pow);
		}
		if( event == EVENT_TOUGHNESS && affect_me(player, card) ){
			set_base_pt(tou);
		}
		if( event == EVENT_ABILITIES && affect_me(player, card) ){
				event_result |= key;
		}
		if( s_key > 0 ){
			special_abilities(player, card, event, s_key, player, card);
		}
}

int get_random_card_in_hand(int player){
	if( hand_count[player] <= 0 ){
		return -1;
	}

	if ((trace_mode & 2) && current_turn == 1){
		receive_network_packet(1, 24);
		return dblword_628C10;
	}

	int hnd[151], hnd_count = 0, c;
	hnd[0] = -1;	// in case hand_count[] is wrong and none are found
	for (c = 0; c < active_cards_count[player]; ++c){
		if (in_hand(player, c)){
			hnd[hnd_count++] = c;
		}
	}

	int rnd = hnd_count > 1 ? internal_rand(hnd_count) : 0;

	if (trace_mode & 2){	// current_turn will be 0
		dblword_628C10 = hnd[rnd];
		byte_628C0C = 24;
		send_network_packet(0, 24);
	}

	return hnd[rnd];
}

int can_cast_creature_from_grave(int player, int mode, event_t event){
	const int *grave = get_grave(player);
	if( grave[0] == -1 ){
		if( mode == 1 ){
			return 0;
		}
		if( mode == 2 ){
			return -1;
		}
	}
	int count = 0;
	int count_g = count_graveyard(player);
	int max_value = 0;
	int result = 0;
	if( mode == 2 ){
		result = -1;
	}

	while( count < count_g ){
			if( is_what(-1, grave[count], TYPE_CREATURE) ){
				if( !(mode & 4) ||
					((mode & 4) && ((cards_data[grave[count]].color & COLOR_TEST_BLACK) || (cards_data[grave[count]].color & COLOR_TEST_BLUE) ||
									(cards_data[grave[count]].color & COLOR_TEST_RED)))
				  ){
					int id = cards_data[grave[count]].id;
					card_ptr_t* c = cards_ptr[ id ];
					if( has_mana_to_cast_id(player, event, id) ){
						if( mode == 1 ){
							result = 1;
							break;
						}
						if( c->ai_base_value > max_value ){
							max_value = c->ai_base_value;
							result = count;
						}
					}
				}
			}
			count++;
	}
	return result;
}

static int creatures_cannot_block_legacy(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_BLOCK_LEGALITY ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		if( instance->targets[0].player > 0 ){
			this_test.subtype = instance->targets[0].player;
		}
		if( instance->targets[0].card > -1 ){
			this_test.subtype_flag = instance->targets[0].card;
		}
		if( instance->targets[1].player > -1 ){
			this_test.color = instance->targets[1].player;
		}
		if( instance->targets[1].card > -1 ){
			this_test.color_flag = instance->targets[1].card;
		}
		if( instance->targets[2].player > 0 ){
			this_test.id = instance->targets[2].player;
		}
		if( instance->targets[2].card > -1 ){
			this_test.id_flag = instance->targets[2].card;
		}
		if( instance->targets[3].player > -1 ){
			this_test.cmc = instance->targets[3].player;
		}
		if( instance->targets[3].card > -1 ){
			this_test.cmc_flag = instance->targets[3].card;
		}
		if( instance->targets[4].player > 0 ){
			this_test.keyword = instance->targets[4].player;
		}
		if( instance->targets[4].card > -1 ){
			this_test.keyword_flag = instance->targets[4].card;
		}
		if( instance->targets[5].player > -1 ){
			this_test.power = instance->targets[5].player;
		}
		if( instance->targets[5].card > -1 ){
			this_test.power_flag = instance->targets[5].card;
		}
		if( instance->targets[6].player > -1 ){
			this_test.toughness = instance->targets[6].player;
		}
		if( instance->targets[6].card > -1 ){
			this_test.toughness_flag = instance->targets[6].card;
		}
		if( instance->targets[7].player > 0 ){
			this_test.state = instance->targets[7].player;
		}
		if( instance->targets[7].card > -1 ){
			this_test.state_flag = instance->targets[7].card;
		}
		if( new_make_test_in_play(affected_card_controller, affected_card, -1, &this_test) ){
			event_result = 1;
		}
	}

	if( instance->targets[8].player > 0 && (instance->targets[8].player & 1) && event == EVENT_CLEANUP ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

int creatures_cannot_block(int player, int card, test_definition_t *this_test, int mode){
	int legacy = create_legacy_effect(player, card, &creatures_cannot_block_legacy);
	card_instance_t *instance = get_card_instance(player, legacy);
	if( this_test != NULL ){
		instance->targets[0].player = this_test->subtype;
		instance->targets[0].card = this_test->subtype_flag;
		instance->targets[1].player = this_test->color;
		instance->targets[1].card = this_test->color_flag;
		instance->targets[2].player = this_test->id;
		instance->targets[2].card = this_test->id_flag;
		instance->targets[3].player = this_test->cmc;
		instance->targets[3].card = this_test->cmc_flag;
		instance->targets[4].player = this_test->keyword;
		instance->targets[4].card = this_test->keyword_flag;
		instance->targets[5].player = this_test->power;
		instance->targets[5].card = this_test->power_flag;
		instance->targets[6].player = this_test->toughness;
		instance->targets[6].card = this_test->toughness_flag;
		instance->targets[7].player = this_test->state;
		instance->targets[7].card = this_test->state_flag;
	}
	instance->targets[8].player = mode;
	return legacy;
}

static int effect_creature1_cant_block_creature2_until_eot(int player, int card, event_t event)
{
  if (event == EVENT_BLOCK_LEGALITY)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (affect_me(instance->damage_target_player, instance->damage_target_card)
		  && attacking_card_controller == instance->targets[0].player && attacking_card == instance->targets[0].card)
		event_result = 1;
	}

  if (event == EVENT_CLEANUP)
	kill_card(player, card, KILL_EXILE);

  return 0;
}

void creature1_cant_block_creature2_until_eot(int src_player, int src_card, int t_player, int t_card, int unblockable_player, int unblockable_card)
{
  int leg = create_targetted_legacy_effect(src_player, src_card, effect_creature1_cant_block_creature2_until_eot, t_player, t_card);
  if (leg >= 0)
	{
	  card_instance_t* legacy = get_card_instance(src_player, leg);
	  legacy->targets[0].player = unblockable_player;
	  legacy->targets[0].card = unblockable_card;
	  legacy->number_of_targets = 1;
	}
}

int can_cast_spell_from_grave(int player, int mode){
	const int *grave = get_grave(player);
	if( grave[0] == -1 ){
		if( mode == 1 ){
			return 0;
		}
		if( mode == 2 ){
			return -1;
		}
	}
	int count = 0;
	int count_g = count_graveyard(player);
	int max_value = 0;
	int result = 0;
	if( mode == 2 ){
		result = -1;
	}

	while( count < count_g ){
			if( (is_what(-1, grave[count], TYPE_SORCERY) ||
				is_what(-1, grave[count], TYPE_INSTANT) ||
				is_what(-1, grave[count], TYPE_INTERRUPT)) &&
				! is_what(-1, grave[count], TYPE_CREATURE)
			  ){
				int id = cards_data[grave[count]].id;
				card_ptr_t* c = cards_ptr[ id ];
				if( has_mana_multi(player, c->req.req_colorless, c->req.req_black, c->req.req_blue, c->req.req_green,
					c->req.req_red, c->req.req_white)
				  ){
					if( can_legally_play_iid(player, grave[count]) ){
						if( mode == 1 ){
							result = 1;
							break;
						}
						if( c->ai_base_value > max_value ){
							max_value = c->ai_base_value;
							result = count;
						}
					}
				}
			}
			count++;
	}
	return result;
}

int get_owner(int player, int card)
{
  return check_state(player, card, STATE_OWNED_BY_OPPONENT) ? 1 : 0;
}

/* Flags an effect card to use alternate text, set off with |#1, |#2, etc. tags in its text.
 * Works only on csvid 903 effects (which includes both LEGACY_EFFECT_CUSTOM and LEGACY_EFFECT_GENERIC) other than LEGACY_EFFECT_PUMP.  So it's nonfunctional
 * with create_card_name_legacy().
 * Returns legacycard again. */

// Sets {player,legacycard}'s image (and therefore title and text) to be csvid.  Works only on effect cards.  Returns legacycard again.
/* Same as this_dies_trigger(), but the card's owner, not its controller, gets the legacy effect if card is stolen as it dies.  In particular, when this returns
 * true, player will be the owner since it's the legacy effect, not the original card, at that point. */
int this_dies_trigger_for_owner(int player, int card, event_t event, resolve_trigger_t trigger_mode)
{
  return this_dies_trigger_impl(player, card, event, trigger_mode, get_owner(player, card), 0, 0);
}

int twincast(int player, int card, int event, target_definition_t* td /*optional*/, int* ret_copy /*optional*/)
{
  target_definition_t td_default;
  if (!td)
	{
	  td = &td_default;
	  counterspell_target_definition(player, card, td, TYPE_INSTANT | TYPE_SORCERY);
	  td->preferred_controller = 2;
	}

  if (event == EVENT_CAN_CAST || event == EVENT_CAST_SPELL || event == EVENT_CAN_CHANGE_TARGET || event == EVENT_CHANGE_TARGET)
	return counterspell(player, card, event, td, 0);

  if (event == EVENT_RESOLVE_SPELL)
	{
	  if (counterspell_validate(player, card, td, 0))
		{
		  card_instance_t* instance = get_card_instance(player, card);
		  extern int copy_spell_from_stack_in_color(int, int, int, int);
		  int color = get_id(player, card) == CARD_ID_FORK ? COLOR_TEST_RED : 0;
		  int copy = copy_spell_from_stack_in_color(player, instance->targets[0].player, instance->targets[0].card, color);
		  if (ret_copy)
			*ret_copy = copy;
		}
	}

  return 0;
}

int activate_twincast(int player, int card, int event, target_definition_t* td /*optional*/, int* ret_copy /*optional*/)
{
  if (event == EVENT_CAN_ACTIVATE)
	return twincast(player, card, EVENT_CAN_CAST, td, ret_copy);

  if (event == EVENT_ACTIVATE)
	return twincast(player, card, EVENT_CAST_SPELL, td, ret_copy);

  if (event == EVENT_RESOLVE_ACTIVATION)
	return twincast(player, card, EVENT_RESOLVE_SPELL, td, ret_copy);

  return 0;
}

void get_an_additional_combat_phase(void){
	current_phase = PHASE_DECLARE_ATTACKERS;
	land_can_be_played &= ~TENTATIVE_LCBP_DURING_COMBAT;
}

int set_legacy_image(int player, int csvid, int legacycard)
{
  if (legacycard >= 0)
	{
	  card_instance_t* leg = get_card_instance(player, legacycard);
	  leg->display_pic_csv_id = csvid;
	  leg->display_pic_num = get_card_image_number(csvid, leg->damage_source_player, leg->damage_source_card);
	}
  return legacycard;
}

void set_x_for_x_spells(int player, int card, event_t event, int value){
	card_instance_t *instance = get_card_instance(player, card);
	int diff = true_get_updated_casting_cost(player, card, -1, event, -1);
	instance->info_slot = value;
	if( diff < 0 ){
		instance->info_slot -= diff;
	}
}

// Untap all cards with type types controlled by player during his opponent's untap step.  Stores temporary data in where_to_store.

int basic_spell(int player, int card, event_t event){
	//A spell that has no restriction such as targets, life to pay and so on, always returning 1 in EVENT_CAN_CAST and doing absolutely nothing in EVENT_CAST_SPELL
	return generic_spell(player, card, event, 0, NULL, NULL, 0, NULL);
}

void fight(int p1, int c1, int p2, int c2){
	/* 701.10. Fight
	 *
	 * 701.10a A spell or ability may instruct a creature to fight another creature or it may instruct two creatures to fight each other. Each of those
	 * creatures deals damage equal to its power to the other creature.
	 *
	 * 701.10b If a creature instructed to fight is no longer on the battlefield or is no longer a creature, no damage is dealt. If a creature is an illegal
	 * target for a resolving spell or ability that instructs it to fight, no damage is dealt.
	 *
	 * 701.10c If a creature fights itself, it deals damage equal to its power to itself twice.
	 *
	 * 701.10d The damage dealt when a creature fights isn't combat damage. */

	card_instance_t* i1 = in_play(p1, c1);
	if (!i1 || !is_what(p1, c1, TYPE_CREATURE)){
		return;
	}
	card_instance_t* i2 = in_play(p2, c2);
	if (!i2 || !is_what(p2, c2, TYPE_CREATURE)){
		return;
	}

	i1->regen_status |= KEYWORD_RECALC_POWER;
	int pow1 = get_abilities(p1, c1, EVENT_POWER, -1);

	i2->regen_status |= KEYWORD_RECALC_POWER;
	int pow2 = get_abilities(p2, c2, EVENT_POWER, -1);

	play_sound_effect(WAV_ASWANJAG);

	damage_creature(p2, c2, pow1, p1, c1);
	damage_creature(p1, c1, pow2, p2, c2);

	dispatch_event(p1, c1, EVENT_FIGHT);
	dispatch_event(p2, c2, EVENT_FIGHT);
}

void upkeep_trigger_ability_mode(int player, int card, event_t event, int whose_upkeep, resolve_trigger_t trigger_mode){
	if( trigger_condition == TRIGGER_UPKEEP && affect_me(player, card) && reason_for_trigger_controller == player &&
		(whose_upkeep == current_turn || whose_upkeep == 2) &&
		!(is_humiliated(player, card, AL_TRIG))
	  ){
		int count = count_upkeeps(current_turn);
		if(event == EVENT_TRIGGER && count > 0){
			if (trigger_mode == RESOLVE_TRIGGER_DUH){
				trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
			while( count > 0 && call_card_function(player, card, EVENT_UPKEEP_TRIGGER_ABILITY) != -1){
				count--;
			}
		}
	}
}

void upkeep_trigger_ability(int player, int card, event_t event, int whose_upkeep){
	upkeep_trigger_ability_mode(player, card, event, whose_upkeep, RESOLVE_TRIGGER_MANDATORY);
}

// controller of attached creature, not of {player,card}, gets the trigger
void set_flags_when_spell_is_countered(int player, int card, int c_player, int c_card){
	if( is_what(c_player, c_card, TYPE_CREATURE) && player != c_player ){
		increase_trap_condition(c_player, TRAP_SUMMONING_TRAP, 1);
	}
}

// exiledby.c is more flexible
int exile_permanent_and_remember_it(int player, int card, int t_player, int t_card, int store_loc){
	card_instance_t *instance = get_card_instance( player, card );
	int result = -1;
	if( instance->targets[store_loc].card < store_loc+1 ){
		instance->targets[store_loc].card = store_loc+1;
	}
	int max_pos = is_what(player, card, TYPE_EFFECT) ? 18 : 10;
	int pos = instance->targets[store_loc].card;
	if( pos < max_pos && ! is_token(t_player, t_card) ){
		instance->targets[pos].player = is_stolen(t_player, t_card) ? 1-t_player : t_player;
		instance->targets[pos].card = get_original_internal_card_id(t_player, t_card);
		if( max_pos == 10 ){
			create_card_name_legacy(player, card, get_id(t_player, t_card));
		}
		instance->targets[store_loc].card++;
		result = instance->targets[pos].card;
	}
	kill_card(t_player, t_card, KILL_EXILE);
	return result;
}

/* Translates type into text, writing at most maxlen characters into buf (including terminating NUL).  Returns buf. */

// Resolve a Twiddle-like effect.

// Change ai_modifier for a Twiddle-like effect.  Should happen in EVENT_ACTIVATE or EVENT_CAST_SPELL after targetting.

int get_power(int player, int card)
{
	return get_abilities(player, card, EVENT_POWER, -1);
}

int get_toughness(int player, int card)
{
	return get_abilities(player, card, EVENT_TOUGHNESS, -1);
}

static event_t hack_current_event = 0;	// There's a couple exe variables that look like they always hold the current event (or maybe trigger), but I'm not 100% certain of any of them.

// See effect_werewolf_ransacker() in dark_ascension.c for intended usage.
static card_instance_t* find_obliviation_legacy(int player, int card,
												int* out_player, int* out_card, int* out_iid, int* out_owner)
{
	card_instance_t* inst;
	int p, c;
	for (p = 0; p <= 1; ++p){
		for (c = 0; c < active_cards_count[p]; ++c){
			if ((inst = get_card_instance(p, c))
				&& inst->internal_card_id == LEGACY_EFFECT_ASWAN
				&& inst->damage_target_card == card && inst->damage_target_player == player
				&& inst->targets[7].card >= 0 && inst->targets[7].player >= 0)
			{
				if (out_player){
					*out_player = p;
				}
				if (out_card){
					*out_card = c;
				}
				if (out_iid){
					*out_iid = inst->targets[7].card;
				}
				if (out_owner){
					*out_owner = inst->targets[7].player;
				}
				return inst;
			}
		}
	}
	return NULL;
}

// If test is NULL, then it defaults to all non-token cards.  Only needs to be called (and thus test only needs to be set) during EVENT_GRAVEYARD_FROM_PLAY.

int owner_of_obliviated_card(int player, int card){
	int owner = -1;
	find_obliviation_legacy(player, card, NULL, NULL, NULL, &owner);
	return owner;
}

int check_for_death_trigger_removal(int player, int card){
	if (is_what(player, card, TYPE_CREATURE) && (get_card_instance(player, card)->kill_code <= KILL_SACRIFICE || get_card_instance(player, card)->kill_code == KILL_STATE_BASED_ACTION)) {
		int i, k;
		for(i=0; i<2; i++){
			for(k=0; k<active_cards_count[i]; k++){
				if( in_play(i, k) && ! (is_humiliated(i, k, AL_STATIC)) ){
					if( get_id(i, k) == CARD_ID_HUSHBRINGER
						){
						return 1;
					}
				}
			}
		}
	}
	return 0;
}

int get_special_flags(int player, int card, int type_of_special_flag){
	card_instance_t *instance = get_card_instance(player, card);
	if( type_of_special_flag == 1 ){
		return instance->ext->special_flags;
	}
	if( type_of_special_flag == 2 ){
		return instance->ext->special_flags2;
	}
	if( type_of_special_flag == 3 ){
		return instance->ext->special_flags3;
	}
	return -1;
}

int get_special_flags_by_instance(card_instance_t* instance){
	return instance->ext->special_flags;
}

int check_special_flags(int player, int card, int value){
	card_instance_t *instance = get_card_instance( player, card );
	return instance->ext->special_flags & value;
}

void set_special_flags(int player, int card, int value){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance( player, card );
		instance->ext->special_flags |= value;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
						if( in_play(i, count) ){
							card_instance_t *instance = get_card_instance( i, count );
							instance->ext->special_flags |= value;
						}
						count--;
				}
			}
		}
	}
}

void remove_special_flags(int player, int card, int value){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance( player, card );
		instance->ext->special_flags &= ~value;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
						if( in_play(i, count) ){
							card_instance_t *instance = get_card_instance( i, count );
							instance->ext->special_flags &= ~value;
						}
						count--;
				}
			}
		}
	}
}

int get_special_flags2_by_instance(card_instance_t* instance){
	return instance->ext->special_flags2;
}

int check_special_flags2(int player, int card, int value){
	return get_special_flags2_by_instance(get_card_instance(player, card)) & value;
}

void set_special_flags2(int player, int card, int value){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance( player, card );
		instance->ext->special_flags2 |= value;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
						if( in_play(i, count) ){
							card_instance_t *instance = get_card_instance( i, count );
							instance->ext->special_flags2 |= value;
						}
						count--;
				}
			}
		}
	}
}

void remove_special_flags2(int player, int card, int value){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance( player, card );
		instance->ext->special_flags2 &= ~value;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
						if( in_play(i, count) ){
							card_instance_t *instance = get_card_instance( i, count );
							instance->ext->special_flags2 &= ~value;
						}
						count--;
				}
			}
		}
	}
}

int get_special_flags3_by_instance(card_instance_t* instance){
	return instance->ext->special_flags3;
}

int check_special_flags3(int player, int card, int value){
	return get_special_flags3_by_instance(get_card_instance(player, card)) & value;
}

int tutor(int, int, int (*func_ptr)(int, int),  int);	// deprecated
void set_special_flags3(int player, int card, int value){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance( player, card );
		instance->ext->special_flags3 |= value;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
					if( in_play(i, count) ){
						card_instance_t *instance = get_card_instance( i, count );
						instance->ext->special_flags3 |= value;
					}
					count--;
				}
			}
		}
	}
}

void remove_special_flags3(int player, int card, int value){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance( player, card );
		instance->ext->special_flags3 &= ~value;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( i == player || player == 2 ){
				int count = active_cards_count[i]-1;
				while( count > -1 ){
					if( in_play(i, count) ){
						card_instance_t *instance = get_card_instance( i, count );
						instance->ext->special_flags3 &= ~value;
					}
					count--;
				}
			}
		}
	}
}

int find_legacy_effect(int player, int card, int (*func_ptr)(int, int, event_t) ){
	int result;
	card_instance_t* leg_inst;
	for ( result=0; result < active_cards_count[player]; result++ ) {
		if( (leg_inst = in_play(player, result))
			&& leg_inst->internal_card_id == LEGACY_EFFECT_CUSTOM && leg_inst->info_slot_fn == func_ptr
			&& leg_inst->damage_source_player == player && leg_inst->damage_source_card == card
			){
			return result;
		}
	}
	return -1;
}

int create_legacy_activate_for_opponent(int player, int card, int (*func_ptr)(int, int, event_t), int t_player, int t_card)
{
  int card_added = add_card_to_hand(1-player, get_card_instance(player, card)->internal_card_id);
  ASSERT(card_added != -1);
  card_instance_t* temp = get_card_instance(1-player, card_added);

  // Make sure it's neither in hand nor on battlefield when it gets obliterated
  temp->state = (temp->state | STATE_INVISIBLE) & ~STATE_IN_PLAY;
  --hand_count[1-player];

  /* So all the values on the created legacy are correct - create_legacy_effect copies card_color, mana_color, color, STATUS_SLEIGHTED, STATUS_HACKED,
   * color_id[0..5], and hack_mode[0..5] from (player,card); and sets legacy->initial_color to (player,card)->color. */
  memcpy_inst_and_ext(temp, get_card_instance(player, card));

  // Still neither in hand nor on battlefield
  temp->state = (temp->state | STATE_INVISIBLE) & ~STATE_IN_PLAY;

  int legacy = create_legacy_activate(1-player, card_added, func_ptr);
  obliterate_card(1-player, card_added);

  // Fixup created legacy to point to original card as source
  card_instance_t* leg = get_card_instance(1-player, legacy);
  leg->damage_source_player = player;
  leg->damage_source_card = card;

  // And same art version
  leg->display_pic_num = get_card_image_number(leg->display_pic_csv_id, player, card);

  // Redundant attachment in targets[0], per create_targetted_legacy_effect()
  if (t_player >= 0)
	{
	  leg->targets[0].player = t_player;
	  leg->targets[0].card = t_card;
	  leg->number_of_targets = 1;
	}

  return legacy;
}

int split_cards_id_table(int csvid, int half_played){
	int result = -1;
	if( half_played ){
		switch( csvid ){
				// Invasion
				case CARD_ID_STAND_DELIVER: //Not yet coded
					result = (half_played & 1) ? CARD_ID_STAND : CARD_ID_DELIVER;
					break;
				case CARD_ID_SPITE_MALICE:
					result = (half_played & 1) ? CARD_ID_SPITE : CARD_ID_MALICE;
					break;
				case CARD_ID_PAIN_SUFFERING: //Not yet coded
					result = (half_played & 1) ? CARD_ID_PAIN : CARD_ID_SUFFERING;
					break;
				case CARD_ID_ASSAULT_BATTERY:
					result = (half_played & 1) ? CARD_ID_ASSAULT : CARD_ID_BATTERY;
					break;
				case CARD_ID_WAX_WANE:
					result = (half_played & 1) ? CARD_ID_WAX : CARD_ID_WANE;
					break;
				// Apocalypse
				case CARD_ID_FIRE_ICE:
					result = (half_played & 1) ? CARD_ID_FIRE : CARD_ID_ICE;
					break;
				case CARD_ID_ILLUSION_REALITY: //Not yet coded
					result = (half_played & 1) ? CARD_ID_ILLUSION : CARD_ID_REALITY;
					break;
				case CARD_ID_LIFE_DEATH:
					result = (half_played & 1) ? CARD_ID_LIFE : CARD_ID_DEATH;
					break;
				case CARD_ID_NIGHT_DAY: //Not yet coded
					result = (half_played & 1) ? CARD_ID_NIGHT : CARD_ID_DAY;
					break;
				case CARD_ID_ORDER_CHAOS:
					result = (half_played & 1) ? CARD_ID_ORDER : CARD_ID_CHAOS;
					break;
				// Dissension
				case CARD_ID_BOUND_DETERMINED:
					result = (half_played & 1) ? CARD_ID_BOUND : CARD_ID_DETERMINED;
					break;
				case CARD_ID_CRIME_PUNISHMENT:
					result = (half_played & 1) ? CARD_ID_CRIME : CARD_ID_PUNISHMENT;
					break;
				case CARD_ID_HIDE_SEEK:
					result = (half_played & 1) ? CARD_ID_HIDE : CARD_ID_SEEK;
					break;
				case CARD_ID_HIT_RUN:
					result = (half_played & 1) ? CARD_ID_HIT : CARD_ID_RUN;
					break;
				case CARD_ID_ODDS_ENDS:
					result = (half_played & 1) ? CARD_ID_ODDS : CARD_ID_ENDS;
					break;
				case CARD_ID_PURE_SIMPLE:
					result = (half_played & 1) ? CARD_ID_PURE : CARD_ID_SIMPLE;
					break;
				case CARD_ID_RESEARCH_DEVELOPMENT:
					result = (half_played & 1) ? CARD_ID_RESEARCH : CARD_ID_DEVELOPMENT;
					break;
				case CARD_ID_RISE_FALL:
					result = (half_played & 1) ? CARD_ID_RISE : CARD_ID_FALL;
					break;
				case CARD_ID_SUPPLY_DEMAND:
					result = (half_played & 1) ? CARD_ID_SUPPLY : CARD_ID_DEMAND;
					break;
				case CARD_ID_TRIAL_ERROR:
					result = (half_played & 1) ? CARD_ID_TRIAL : CARD_ID_ERROR;
					break;
				// Dragon's Maze
				case CARD_ID_ALIVE_WELL:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_ALIVE_WELL : ((half_played & 1) ? CARD_ID_ALIVE : CARD_ID_WELL);
					break;
				case CARD_ID_ARMED_DANGEROUS:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_ARMED_DANGEROUS : ((half_played & 1) ? CARD_ID_ARMED : CARD_ID_DANGEROUS);
					break;
				case CARD_ID_BECK_CALL:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_BECK_CALL :
												((half_played & 1) ? CARD_ID_BECK : CARD_ID_CALL);
					break;
				case CARD_ID_BREAKING_ENTERING:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_BREAKING_ENTERING :
												((half_played & 1) ? CARD_ID_BREAKING : CARD_ID_ENTERING);
					break;
				case CARD_ID_CATCH_RELEASE:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_CATCH_RELEASE :
												((half_played & 1) ? CARD_ID_CATCH : CARD_ID_RELEASE);
					break;
				case CARD_ID_DOWN_DIRTY:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_DOWN_DIRTY : ((half_played & 1) ? CARD_ID_DOWN : CARD_ID_DIRTY);
					break;
				case CARD_ID_FAR_AWAY:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_FAR_AWAY : ((half_played & 1) ? CARD_ID_FAR : CARD_ID_AWAY);
					break;
				case CARD_ID_FLESH_BLOOD:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_FLESH_BLOOD :
												((half_played & 1) ? CARD_ID_FLESH : CARD_ID_BLOOD);
					break;
				case CARD_ID_GIVE_TAKE:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_GIVE_TAKE : ((half_played & 1) ? CARD_ID_GIVE : CARD_ID_TAKE);
					break;
				case CARD_ID_PROFIT_LOSS:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_PROFIT_LOSS : ((half_played & 1) ? CARD_ID_PROFIT : CARD_ID_LOSS);
					break;
				case CARD_ID_PROTECT_SERVE:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_PROTECT_SERVE : ((half_played & 1) ? CARD_ID_PROTECT : CARD_ID_SERVE);
					break;
				case CARD_ID_READY_WILLING:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_READY_WILLING :
												((half_played & 1) ? CARD_ID_READY : CARD_ID_WILLING);
					break;
				case CARD_ID_TOIL_TROUBLE:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_TOIL_TROUBLE : ((half_played & 1) ? CARD_ID_TOIL : CARD_ID_TROUBLE);
					break;
				case CARD_ID_TURN_BURN:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_TURN_BURN : ((half_played & 1) ? CARD_ID_TURN : CARD_ID_BURN);
					break;
				case CARD_ID_WEAR_TEAR:
					result = (half_played & 1) && (half_played & 2) ? CARD_ID_WEAR_TEAR : ((half_played & 1) ? CARD_ID_WEAR : CARD_ID_TEAR);
					break;
				//Amonkhet Block - Aftermath
				case CARD_ID_START_FINISH:
					result = (half_played & 1) ? CARD_ID_START : CARD_ID_FINISH;
					break;
				case CARD_ID_REDUCE_RUBBLE:
					result = (half_played & 1) ? CARD_ID_REDUCE : CARD_ID_RUBBLE;
					break;
				case CARD_ID_DESTINED_LEAD:
					result = (half_played & 1) ? CARD_ID_DESTINED : CARD_ID_LEAD;
					break;
				case CARD_ID_ONWARD_VICTORY:
					result = (half_played & 1) ? CARD_ID_ONWARD : CARD_ID_VICTORY;
					break;
				case CARD_ID_SPRING_MIND:
					result = (half_played & 1) ? CARD_ID_SPRING : CARD_ID_MIND;
					break;
				case CARD_ID_PREPARE_FIGHT:
					result = (half_played & 1) ? CARD_ID_PREPARE : CARD_ID_FIGHT;
					break;
				case CARD_ID_FAILURE_COMPLY:
					result = (half_played & 1) ? CARD_ID_FAILURE : CARD_ID_COMPLY;
					break;
				case CARD_ID_RAGS_RICHES:
					result = (half_played & 1) ? CARD_ID_RAGS : CARD_ID_RICHES;
					break;
				case CARD_ID_CUT_RIBBONS:
					result = (half_played & 1) ? CARD_ID_CUT : CARD_ID_RIBBONS;
					break;
				case CARD_ID_HEAVEN_EARTH:
					result = (half_played & 1) ? CARD_ID_HEAVEN : CARD_ID_EARTH;
					break;
				case CARD_ID_CONSIGN_OBLIVION:
					result = (half_played & 1) ? CARD_ID_CONSIGN : CARD_ID_OBLIVION;
					break;
				case CARD_ID_CLAIM_FAME:
					result = (half_played & 1) ? CARD_ID_CLAIM : CARD_ID_FAME;
					break;
				case CARD_ID_STRUGGLE_SURVIVE:
					result = (half_played & 1) ? CARD_ID_STRUGGLE : CARD_ID_SURVIVE;
					break;
				case CARD_ID_APPEAL_AUTHORITY:
					result = (half_played & 1) ? CARD_ID_APPEAL : CARD_ID_AUTHORITY;
					break;
				case CARD_ID_LEAVE_CHANCE:
					result = (half_played & 1) ? CARD_ID_LEAVE : CARD_ID_CHANCE;
					break;
				case CARD_ID_REASON_BELIEVE:
					result = (half_played & 1) ? CARD_ID_REASON : CARD_ID_BELIEVE;
					break;
				case CARD_ID_GRIND_DUST:
					result = (half_played & 1) ? CARD_ID_GRIND : CARD_ID_DUST;
					break;
				case CARD_ID_DRIVEN_DESPAIR:
					result = (half_played & 1) ? CARD_ID_DRIVEN : CARD_ID_DESPAIR;
					break;
				case CARD_ID_FARM_MARKET:
					result = (half_played & 1) ? CARD_ID_FARM : CARD_ID_MARKET;
					break;
				case CARD_ID_REFUSE_COOPERATE:
					result = (half_played & 1) ? CARD_ID_REFUSE : CARD_ID_COOPERATE;
					break;
				// Guilds of Ravnica Block
				case CARD_ID_ASSURE_ASSEMBLE:
					result = (half_played & 1) ? CARD_ID_ASSURE : CARD_ID_ASSEMBLE;
					break;
				case CARD_ID_BEDECK_BEDAZZLE:
					result = (half_played & 1) ? CARD_ID_BEDECK : CARD_ID_BEDAZZLE;
					break;
				case CARD_ID_CARNIVAL_CARNAGE:
					result = (half_played & 1) ? CARD_ID_CARNIVAL : CARD_ID_CARNAGE;
					break;
				case CARD_ID_COLLISION_COLOSSUS:
					result = (half_played & 1) ? CARD_ID_COLLISION : CARD_ID_COLOSSUS;
					break;
				case CARD_ID_CONNIVE_CONCOCT:
					result = (half_played & 1) ? CARD_ID_CONNIVE : CARD_ID_CONCOCT;
					break;
				case CARD_ID_CONSECRATE_CONSUME:
					result = (half_played & 1) ? CARD_ID_CONSECRATE : CARD_ID_CONSUME;
					break;
				case CARD_ID_DEPOSE_DEPLOY:
					result = (half_played & 1) ? CARD_ID_DEPOSE : CARD_ID_DEPLOY;
					break;
				case CARD_ID_DISCOVERY_DISPERSAL:
					result = (half_played & 1) ? CARD_ID_DISCOVERY : CARD_ID_DISPERSAL;
					break;
				case CARD_ID_EXPANSION_EXPLOSION:
					result = (half_played & 1) ? CARD_ID_EXPANSION : CARD_ID_EXPLOSION;
					break;
				case CARD_ID_FIND_FINALITY:
					result = (half_played & 1) ? CARD_ID_FIND : CARD_ID_FINALITY;
					break;
				case CARD_ID_FLOWER_FLOURISH:
					result = (half_played & 1) ? CARD_ID_FLOWER : CARD_ID_FLOURISH;
					break;
				case CARD_ID_INCUBATION_INCONGRUITY:
					result = (half_played & 1) ? CARD_ID_INCUBATION : CARD_ID_INCONGRUITY;
					break;
				case CARD_ID_INTEGRITY_INTERVENTION:
					result = (half_played & 1) ? CARD_ID_INTEGRITY : CARD_ID_INTERVENTION;
					break;
				case CARD_ID_INVERT_INVENT:
					result = (half_played & 1) ? CARD_ID_INVERT : CARD_ID_INVENT;
					break;
				case CARD_ID_REPUDIATE_REPLICATE:
					result = (half_played & 1) ? CARD_ID_REPUDIATE : CARD_ID_REPLICATE;
					break;
				case CARD_ID_RESPONSE_RESURGENCE:
					result = (half_played & 1) ? CARD_ID_RESPONSE : CARD_ID_RESURGENCE;
					break;
				case CARD_ID_REVIVAL_REVENGE:
					result = (half_played & 1) ? CARD_ID_REVIVAL : CARD_ID_REVENGE;
					break;
				case CARD_ID_STATUS_STATUE:
					result = (half_played & 1) ? CARD_ID_STATUS : CARD_ID_STATUE;
					break;
				case CARD_ID_THRASH_THREAT:
					result = (half_played & 1) ? CARD_ID_THRASH : CARD_ID_THREAT;
					break;
				case CARD_ID_WARRANT_WARDEN:
					result = (half_played & 1) ? CARD_ID_WARRANT : CARD_ID_WARDEN;
					break;
				default:
					break;
		}
	}
	return result;
}

int dfc_front_to_back(int csvid){
  switch (csvid)
	{
      // Innistrad
      case CARD_ID_BLOODLINE_KEEPER: return CARD_ID_LORD_OF_LINEAGE;
      case CARD_ID_CIVILIZED_SCHOLAR: return CARD_ID_HOMICIDAL_BRUTE;
      case CARD_ID_CLOISTERED_YOUTH: return CARD_ID_UNHOLY_FIEND;
      case CARD_ID_DAYBREAK_RANGER: return CARD_ID_NIGHTFALL_PREDATOR;
      case CARD_ID_DELVER_OF_SECRETS: return CARD_ID_INSECTILE_ABERRATION;
      case CARD_ID_GARRUK_RELENTLESS: return CARD_ID_GARRUK_THE_VEIL_CURSED;
      case CARD_ID_GATSTAF_SHEPHERD: return CARD_ID_GATSTAF_HOWLER;
      case CARD_ID_GRIZZLED_OUTCASTS: return CARD_ID_KRALLENHORDE_WANTONS;
      case CARD_ID_HANWEIR_WATCHKEEP: return CARD_ID_BANE_OF_HANWEIR;
      case CARD_ID_INSTIGATOR_GANG: return CARD_ID_WILDBLOOD_PACK;
      case CARD_ID_KRUIN_OUTLAW: return CARD_ID_TERROR_OF_KRUIN_PASS;
      case CARD_ID_LUDEVICS_TEST_SUBJECT: return CARD_ID_LUDEVICS_ABOMINATION;
      case CARD_ID_MAYOR_OF_AVABRUCK: return CARD_ID_HOWLPACK_ALPHA;
      case CARD_ID_RECKLESS_WAIF: return CARD_ID_MERCILESS_PREDATOR;
      case CARD_ID_SCREECHING_BAT: return CARD_ID_STALKING_VAMPIRE;
      case CARD_ID_THRABEN_SENTRY: return CARD_ID_THRABEN_MILITIA;
      case CARD_ID_TORMENTED_PARIAH: return CARD_ID_RAMPAGING_WEREWOLF;
      case CARD_ID_ULVENWALD_MYSTICS: return CARD_ID_ULVENWALD_PRIMORDIALS;
      case CARD_ID_VILLAGE_IRONSMITH: return CARD_ID_IRONFANG;
      case CARD_ID_VILLAGERS_OF_ESTWALD: return CARD_ID_HOWLPACK_OF_ESTWALD;

      // Dark Ascension
      case CARD_ID_AFFLICTED_DESERTER: return CARD_ID_WEREWOLF_RANSACKER;
      case CARD_ID_CHALICE_OF_LIFE: return CARD_ID_CHALICE_OF_DEATH;
      case CARD_ID_CHOSEN_OF_MARKOV: return CARD_ID_MARKOVS_SERVANT;
      case CARD_ID_ELBRUS_THE_BINDING_BLADE: return CARD_ID_WITHENGAR_UNBOUND;
      case CARD_ID_HINTERLAND_HERMIT: return CARD_ID_HINTERLAND_SCOURGE;
      case CARD_ID_HUNTMASTER_OF_THE_FELLS: return CARD_ID_RAVAGER_OF_THE_FELLS;
      case CARD_ID_LAMBHOLT_ELDER: return CARD_ID_SILVERPELT_WEREWOLF;
      case CARD_ID_LOYAL_CATHAR: return CARD_ID_UNHALLOWED_CATHAR;
      case CARD_ID_MONDRONEN_SHAMAN: return CARD_ID_TOVOLARS_MAGEHUNTER;
      case CARD_ID_RAVENOUS_DEMON: return CARD_ID_ARCHDEMON_OF_GREED;
      case CARD_ID_SCORNED_VILLAGER: return CARD_ID_MOONSCARRED_WEREWOLF;
      case CARD_ID_SOUL_SEIZER: return CARD_ID_GHASTLY_HAUNTING;
      case CARD_ID_WOLFBITTEN_CAPTIVE: return CARD_ID_KRALLENHORDE_KILLER;

      // Magic Origins
      case CARD_ID_CHANDRA_FIRE_OF_KALADESH: return CARD_ID_CHANDRA_ROARING_FLAME;
      case CARD_ID_JACE_VRYNS_PRODIGY: return CARD_ID_JACE_TELEPATH_UNBOUND;
      case CARD_ID_KYTHEON_HERO_OF_AKROS: return CARD_ID_GIDEON_BATTLE_FORGED;
      case CARD_ID_LILIANA_HERETICAL_HEALER: return CARD_ID_LILIANA_DEFIANT_NECROMANCER;
      case CARD_ID_NISSA_VASTWOOD_SEER: return CARD_ID_NISSA_SAGE_ANIMIST;

      // Shadows over Innistrad
      case CARD_ID_ABERRANT_RESEARCHER: return CARD_ID_PERFECTED_FORM;
      case CARD_ID_ACCURSED_WITCH: return CARD_ID_INFECTIOUS_CURSE;
      case CARD_ID_ARCHANGEL_AVACYN: return CARD_ID_AVACYN_THE_PURIFIER;
      case CARD_ID_ARLINN_KORD: return CARD_ID_ARLINN_EMBRACED_BY_THE_MOON;
      case CARD_ID_AUTUMNAL_GLOOM: return CARD_ID_ANCIENT_OF_THE_EQUINOX;
      case CARD_ID_AVACYNIAN_MISSIONARIES: return CARD_ID_LUNARCH_INQUISITORS;
      case CARD_ID_BREAKNECK_RIDER: return CARD_ID_NECK_BREAKER;
      case CARD_ID_CONVICTED_KILLER: return CARD_ID_BRANDED_HOWLER;
      case CARD_ID_DARING_SLEUTH: return CARD_ID_BEARER_OF_OVERWHELMING_TRUTHS;
      case CARD_ID_DUSKWATCH_RECRUITER: return CARD_ID_KRALLENHORDE_HOWLER;
      case CARD_ID_ELUSIVE_TORMENTOR: return CARD_ID_INSIDIOUS_MIST;
      case CARD_ID_GATSTAF_ARSONISTS: return CARD_ID_GATSTAF_RAVAGERS;
      case CARD_ID_GEIER_REACH_BANDIT: return CARD_ID_VILDIN_PACK_ALPHA;
      case CARD_ID_HANWEIR_MILITIA_CAPTAIN: return CARD_ID_WESTVALE_CULT_LEADER;
      case CARD_ID_HARVEST_HAND: return CARD_ID_SCROUNGED_SCYTHE;
      case CARD_ID_HEIR_OF_FALKENRATH: return CARD_ID_HEIR_TO_THE_NIGHT;
      case CARD_ID_HERMIT_OF_THE_NATTERKNOLLS: return CARD_ID_LONE_WOLF_OF_THE_NATTERKNOLLS;
      case CARD_ID_HINTERLAND_LOGGER: return CARD_ID_TIMBER_SHREDDER;
      case CARD_ID_KESSIG_FORGEMASTER: return CARD_ID_FLAMEHEART_WEREWOLF;
      case CARD_ID_KINDLY_STRANGER: return CARD_ID_DEMON_POSSESSED_WITCH;
      case CARD_ID_LAMBHOLT_PACIFIST: return CARD_ID_LAMBHOLT_BUTCHER;
      case CARD_ID_NEGLECTED_HEIRLOOM: return CARD_ID_ASHMOUTH_BLADE;
      case CARD_ID_PIOUS_EVANGEL: return CARD_ID_WAYWARD_DISCIPLE;
      case CARD_ID_SAGE_OF_ANCIENT_LORE: return CARD_ID_WEREWOLF_OF_ANCIENT_HUNGER;
      case CARD_ID_SKIN_INVASION: return CARD_ID_SKIN_SHEDDER;
      case CARD_ID_SOLITARY_HUNTER: return CARD_ID_ONE_OF_THE_PACK;
      case CARD_ID_STARTLED_AWAKE: return CARD_ID_PERSISTENT_NIGHTMARE;
      case CARD_ID_THING_IN_THE_ICE: return CARD_ID_AWOKEN_HORROR;
      case CARD_ID_THRABEN_GARGOYLE: return CARD_ID_STONEWING_ANTAGONIZER;
      case CARD_ID_TOWN_GOSSIPMONGER: return CARD_ID_INCITED_RABBLE;
      case CARD_ID_UNINVITED_GEIST: return CARD_ID_UNIMPEDED_TRESPASSER;
      case CARD_ID_VILLAGE_MESSENGER: return CARD_ID_MOONRISE_INTRUDER;
      case CARD_ID_WESTVALE_ABBEY: return CARD_ID_ORMENDAHL_PROFANE_PRINCE;

      // Eldritch Moon
      case CARD_ID_CONDUIT_OF_STORMS: return CARD_ID_CONDUIT_OF_EMRAKUL;
      case CARD_ID_CRYPTOLITH_FRAGMENT: return CARD_ID_AURORA_OF_EMRAKUL;
      case CARD_ID_CURIOUS_HOMUNCULUS: return CARD_ID_VORACIOUS_READER;
      case CARD_ID_DOCENT_OF_PERFECTION: return CARD_ID_FINAL_ITERATION;
      case CARD_ID_EXTRICATOR_OF_SIN: return CARD_ID_EXTRICATOR_OF_FLESH;
      case CARD_ID_GRIZZLED_ANGLER: return CARD_ID_GRISLY_ANGLERFISH;
      case CARD_ID_KESSIG_PROWLER: return CARD_ID_SINUOUS_PREDATOR;
      case CARD_ID_LONE_RIDER: return CARD_ID_IT_THAT_RIDES_AS_ONE;
      case CARD_ID_SHRILL_HOWLER: return CARD_ID_HOWLING_CHORUS;
      case CARD_ID_SMOLDERING_WEREWOLF: return CARD_ID_ERUPTING_DREADWOLF;
      case CARD_ID_TANGLECLAW_WEREWOLF: return CARD_ID_FIBROUS_ENTANGLER;
      case CARD_ID_ULRICH_OF_THE_KRALLENHORDE: return CARD_ID_ULRICH_UNCONTESTED_ALPHA;
      case CARD_ID_ULVENWALD_CAPTIVE: return CARD_ID_ULVENWALD_ABOMINATION;
      case CARD_ID_VILDIN_PACK_OUTCAST: return CARD_ID_DRONEPACK_KINDRED;
      case CARD_ID_VOLDAREN_PARIAH: return CARD_ID_ABOLISHER_OF_BLOODLINES;

      // Hascon 19
      case CARD_ID_GRIMLOCK_DINOBOT_LEADER: return CARD_ID_GRIMLOCK_FEROCIOUS_KING;

      // Ixalan
      case CARD_ID_ARGUELS_BLOOD_FAST: return CARD_ID_TEMPLE_OF_ACLAZOTZ;
      case CARD_ID_CONQUERORS_GALLEON: return CARD_ID_CONQUERORS_FOOTHOLD;
      case CARD_ID_DOWSING_DAGGER: return CARD_ID_LOST_VALE;
      case CARD_ID_GROWING_RITES_OF_ITLIMOC: return CARD_ID_ITLIMOC_CRADLE_OF_THE_SUN;
      case CARD_ID_LEGIONS_LANDING: return CARD_ID_ADANTO_THE_FIRST_FORT;
      case CARD_ID_PRIMAL_AMULET: return CARD_ID_PRIMAL_WELLSPRING;
      case CARD_ID_SEARCH_FOR_AZCANTA: return CARD_ID_AZCANTA_THE_SUNKEN_RUIN;
      case CARD_ID_THAUMATIC_COMPASS: return CARD_ID_SPIRES_OF_ORAZCA;
      case CARD_ID_TREASURE_MAP: return CARD_ID_TREASURE_COVE;
      case CARD_ID_VANCES_BLASTING_CANNONS: return CARD_ID_SPITFIRE_BASTION;

      // Rivals of Ixalan
      case CARD_ID_AZORS_GATEWAY: return CARD_ID_SANCTUM_OF_THE_SUN;
      case CARD_ID_JOURNEY_TO_ETERNITY: return CARD_ID_ATZAL_CAVE_OF_ETERNITY;
      case CARD_ID_GOLDEN_GUARDIAN: return CARD_ID_GOLD_FORGE_GARRISON;
      case CARD_ID_HADANAS_CLIMB: return CARD_ID_WINGED_TEMPLE_OF_ORAZCA;
      case CARD_ID_PATH_OF_METTLE: return CARD_ID_METZALI_TOWER_OF_TRIUMPH;
      case CARD_ID_PROFANE_PROCESSION: return CARD_ID_TOMB_OF_THE_DUSK_ROSE;
      case CARD_ID_STORM_THE_VAULT: return CARD_ID_VAULT_OF_CATLACAN;

      // Core Set 2019
      case CARD_ID_NICOL_BOLAS_THE_RAVAGER: return CARD_ID_NICOL_BOLAS_THE_ARISEN;

      // Innistrad: Midnight Hunt
      case CARD_ID_AMBITIOUS_FARMHAND: return CARD_ID_SEASONED_CATHAR;
      case CARD_ID_ARLINN_THE_PACKS_HOPE: return CARD_ID_ARLINN_THE_MOONS_FURY;
      case CARD_ID_BAITHOOK_ANGLER: return CARD_ID_HOOK_HAUNT_DRIFTER;
      case CARD_ID_BANEBLADE_SCOUNDREL: return CARD_ID_BANECLAW_MARAUDER;
      case CARD_ID_BELOVED_BEGGAR: return CARD_ID_GENEROUS_SOUL;
      case CARD_ID_BEREAVED_SURVIVOR: return CARD_ID_DAUNTLESS_AVENGER;
      case CARD_ID_BIRD_ADMIRER: return CARD_ID_WING_SHREDDER;
      case CARD_ID_BRUTAL_CATHAR: return CARD_ID_MOONRAGE_BRUTE;
      case CARD_ID_BURLY_BREAKER: return CARD_ID_DIRE_STRAIN_DEMOLISHER;
      case CARD_ID_CHAPLAIN_OF_ALMS: return CARD_ID_CHAPEL_SHIELDGEIST;
      case CARD_ID_COVERT_CUTPURSE: return CARD_ID_COVETOUS_GEIST;
      case CARD_ID_COVETOUS_CASTAWAY: return CARD_ID_GHOSTLY_CASTIGATOR;
      case CARD_ID_CURSE_OF_LEECHES: return CARD_ID_LEECHING_LURKER;
      case CARD_ID_DAY_TOKEN: return CARD_ID_NIGHT_TOKEN;
      case CARD_ID_DEATHBONNET_SPROUT: return CARD_ID_DEATHBONNET_HULK;
      case CARD_ID_DENNICK_PIOUS_APPRENTICE: return CARD_ID_DENNICK_PIOUS_APPARITION;
      case CARD_ID_DEVOTED_GRAFKEEPER: return CARD_ID_DEPARTED_SOULKEEPER;
      case CARD_ID_ECSTATIC_AWAKENER: return CARD_ID_AWOKEN_DEMON;
      case CARD_ID_ENDURING_ANGEL: return CARD_ID_ANGELIC_ENFORCER;
      case CARD_ID_FANGBLADE_BRIGAND: return CARD_ID_FANGBLADE_EVISCERATOR;
      case CARD_ID_FLAME_CHANNELER: return CARD_ID_EMBODIMENT_OF_FLAME;
      case CARD_ID_GALEDRIFTER: return CARD_ID_WAILDRIFTER;
      case CARD_ID_GRAVEYARD_TRESPASSER: return CARD_ID_GRAVEYARD_GLUTTON;
      case CARD_ID_HARVESTTIDE_INFILTRATOR: return CARD_ID_HARVESTTIDE_ASSAILANT;
      case CARD_ID_HEIRLOOM_MIRROR: return CARD_ID_INHERITED_FIEND;
      case CARD_ID_HOSTILE_HOSTEL: return CARD_ID_CREEPING_INN;
      case CARD_ID_HOUND_TAMER: return CARD_ID_UNTAMED_PUP;
      case CARD_ID_JERREN_CORRUPTED_BISHOP: return CARD_ID_ORMENDAHL_THE_CORRUPTER;
      case CARD_ID_KESSIG_NATURALIST: return CARD_ID_LORD_OF_THE_ULVENWALD;
      case CARD_ID_LUDEVIC_NECROGENIUS: return CARD_ID_OLAG_LUDEVICS_HUBRIS;
      case CARD_ID_LUNARCH_VETERAN: return CARD_ID_LUMINOUS_PHANTOM;
      case CARD_ID_MALEVOLENT_HERMIT: return CARD_ID_BENEVOLENT_GEIST;
      case CARD_ID_MOURNING_PATROL: return CARD_ID_MORNING_APPARITION;
      case CARD_ID_MYSTERIOUS_TOME: return CARD_ID_CHILLING_CHRONICLE;
      case CARD_ID_MYSTIC_SKULL: return CARD_ID_MYSTIC_MONSTROSITY;
      case CARD_ID_OUTLAND_LIBERATOR: return CARD_ID_FRENZIED_TRAPBREAKER;
      case CARD_ID_OVERWHELMED_ARCHIVIST: return CARD_ID_ARCHIVE_HAUNT;
      case CARD_ID_POPPET_STITCHER: return CARD_ID_POPPET_FACTORY;
      case CARD_ID_RECKLESS_STORMSEEKER: return CARD_ID_STORM_CHARGED_SLASHER;
      case CARD_ID_SHADY_TRAVELER: return CARD_ID_STALKING_PREDATOR;
      case CARD_ID_SMOLDERING_EGG: return CARD_ID_ASHMOUTH_DRAGON;
      case CARD_ID_SPELLRUNE_PAINTER: return CARD_ID_SPELLRUNE_HOWLER;
      case CARD_ID_SUSPICIOUS_STOWAWAY: return CARD_ID_SEAFARING_WEREWOLF;
      case CARD_ID_TAVERN_RUFFIAN: return CARD_ID_TAVERN_SMASHER;
      case CARD_ID_TIRELESS_HAULER: return CARD_ID_DIRE_STRAIN_BRAWLER;
      case CARD_ID_TOVOLAR_DIRE_OVERLORD: return CARD_ID_TOVOLAR_THE_MIDNIGHT_SCOURGE;
      case CARD_ID_TOVOLARS_HUNTMASTER: return CARD_ID_TOVOLARS_PACKLEADER;
      case CARD_ID_VENGEFUL_STRANGLER: return CARD_ID_STRANGLING_GRASP;
      case CARD_ID_VILLAGE_WATCH: return CARD_ID_VILLAGE_REAVERS;

      // Innistrad: Crimson Vow
      case CARD_ID_ALLURING_SUITOR: return CARD_ID_DEADLY_DANCER;
      case CARD_ID_AVABRUCK_CARETAKER: return CARD_ID_HOLLOWHENGE_HUNTMASTER;
      case CARD_ID_BALLISTA_WATCHER: return CARD_ID_BALLISTA_WIELDER;
      case CARD_ID_BINDING_GEIST: return CARD_ID_SPECTRAL_BINDING;
      case CARD_ID_BIOLUME_EGG: return CARD_ID_BIOLUME_SERPENT;
      case CARD_ID_BLOODSWORN_SQUIRE: return CARD_ID_BLOODSWORN_KNIGHT;
      case CARD_ID_BRINE_COMBER: return CARD_ID_BRINEBOUND_GIFT;
      case CARD_ID_CATAPULT_FODDER: return CARD_ID_CATAPULT_CAPTAIN;
      case CARD_ID_CHILD_OF_THE_PACK: return CARD_ID_SAVAGE_PACKMATE;
      case CARD_ID_CONCEALING_CURTAINS: return CARD_ID_REVEALING_EYE;
      case CARD_ID_DESPERATE_FARMER: return CARD_ID_DEPRAVED_HARVESTER;
      case CARD_ID_DISTRACTING_GEIST: return CARD_ID_CLEVER_DISTRACTION;
      case CARD_ID_DORMANT_GROVE: return CARD_ID_GNARLED_GROVESTRIDER;
      case CARD_ID_DOROTHEA_VENGEFUL_VICTIM: return CARD_ID_DOROTHEAS_RETRIBUTION;
      case CARD_ID_DROGSKOL_INFANTRY: return CARD_ID_DROGSKOL_ARMAMENTS;
      case CARD_ID_EDGAR_CHARMED_GROOM: return CARD_ID_EDGAR_MARKOVS_COFFIN;
      case CARD_ID_FAITHBOUND_JUDGE: return CARD_ID_SINNERS_JUDGMENT;
      case CARD_ID_FEARFUL_VILLAGER: return CARD_ID_FEARSOME_WEREWOLF;
      case CARD_ID_FOREBODING_STATUE: return CARD_ID_FORSAKEN_THRESHER;
      case CARD_ID_GUTTER_SKULKER: return CARD_ID_GUTTER_SHORTCUT;
      case CARD_ID_HENRIKA_DOMNATHI: return CARD_ID_HENRIKA_INFERNAL_SEER;
      case CARD_ID_HOOKHAND_MARINER: return CARD_ID_RIPHOOK_RAIDER;
      case CARD_ID_HOWLPACK_PIPER: return CARD_ID_WILDSONG_HOWLER;
      case CARD_ID_ILL_TEMPERED_LONER: return CARD_ID_HOWLPACK_AVENGER;
      case CARD_ID_INFESTATION_EXPERT: return CARD_ID_INFESTED_WEREWOLF;
      case CARD_ID_INNOCENT_TRAVELER: return CARD_ID_MALICIOUS_INVADER;
      case CARD_ID_JACOB_HAUKEN_INSPECTOR: return CARD_ID_HAUKENS_INSIGHT;
      case CARD_ID_KATILDA_DAWNHART_MARTYR: return CARD_ID_KATILDAS_RISING_DAWN;
      case CARD_ID_KINDLY_ANCESTOR: return CARD_ID_ANCESTORS_EMBRACE;
      case CARD_ID_LAMBHOLT_RACONTEUR: return CARD_ID_LAMBHOLT_RAVAGER;
      case CARD_ID_LANTERN_BEARER: return CARD_ID_LANTERNS_LIFT;
      case CARD_ID_MIRRORHALL_MIMIC: return CARD_ID_GHASTLY_MIMICRY;
      case CARD_ID_MISCHIEVOUS_CATGEIST: return CARD_ID_CATLIKE_CURIOSITY;
      case CARD_ID_OAKSHADE_STALKER: return CARD_ID_MOONLIT_AMBUSHER;
      case CARD_ID_PANICKED_BYSTANDER: return CARD_ID_CACKLING_CULPRIT;
      case CARD_ID_RADIANT_GRACE: return CARD_ID_RADIANT_RESTRAINTS;
      case CARD_ID_RAGGED_RECLUSE: return CARD_ID_ODIOUS_WITCH;
      case CARD_ID_RESTLESS_BLOODSEEKER: return CARD_ID_BLOODSOAKED_REVELER;
      case CARD_ID_RUNO_STROMKIRK: return CARD_ID_KROTHUSS_LORD_OF_THE_DEEP;
      case CARD_ID_SOULCIPHER_BOARD: return CARD_ID_CIPHERBOUND_SPIRIT;
      case CARD_ID_TWINBLADE_GEIST: return CARD_ID_TWINBLADE_INVOCATION;
      case CARD_ID_ULVENWALD_ODDITY: return CARD_ID_ULVENWALD_BEHEMOTH;
      case CARD_ID_VOLATILE_ARSONIST: return CARD_ID_DIRE_STRAIN_ANARCHIST;
      case CARD_ID_VOLDAREN_BLOODCASTER: return CARD_ID_BLOODBAT_SUMMONER;
      case CARD_ID_VOLTAIC_VISIONARY: return CARD_ID_VOLT_CHARGED_BERSERKER;
      case CARD_ID_WEARY_PRISONER: return CARD_ID_WRATHFUL_JAILBREAKER;
      case CARD_ID_WEAVER_OF_BLOSSOMS: return CARD_ID_BLOSSOM_CLAD_WEREWOLF;
      case CARD_ID_WEDDING_ANNOUNCEMENT: return CARD_ID_WEDDING_FESTIVITY;
      case CARD_ID_WOLFKIN_OUTCAST: return CARD_ID_WEDDING_CRASHER;

      // Kamigawa: Neon Dynasty
      case CARD_ID_AZUSAS_MANY_JOURNEYS: return CARD_ID_LIKENESS_OF_THE_SEEKER;
      case CARD_ID_BEFRIENDING_THE_MOTHS: return CARD_ID_IMPERIAL_MOTH;
      case CARD_ID_BEHOLD_THE_UNSPEAKABLE: return CARD_ID_VISION_OF_THE_UNSPEAKABLE;
      case CARD_ID_BOSEIJU_REACHES_SKYWARD: return CARD_ID_BRANCH_OF_BOSEIJU;
      case CARD_ID_ERA_OF_ENLIGHTENMENT: return CARD_ID_HAND_OF_ENLIGHTENMENT;
      case CARD_ID_FABLE_OF_THE_MIRROR_BREAKER: return CARD_ID_REFLECTION_OF_KIKI_JIKI;
      case CARD_ID_HIDETSUGU_CONSUMES_ALL: return CARD_ID_VESSEL_OF_THE_ALL_CONSUMING;
      case CARD_ID_INVENTIVE_ITERATION: return CARD_ID_LIVING_BREAKTHROUGH;
      case CARD_ID_JUGAN_DEFENDS_THE_TEMPLE: return CARD_ID_REMNANT_OF_THE_RISING_STAR;
      case CARD_ID_KUMANO_FACES_KAKKAZAN: return CARD_ID_ETCHING_OF_KUMANO;
      case CARD_ID_LIFE_OF_TOSHIRO_UMEZAWA: return CARD_ID_MEMORY_OF_TOSHIRO;
      case CARD_ID_MICHIKOS_REIGN_OF_TRUTH: return CARD_ID_PORTRAIT_OF_MICHIKO;
      case CARD_ID_OKIBA_RECKONER_RAID: return CARD_ID_NEZUMI_ROAD_CAPTAIN;
      case CARD_ID_TALES_OF_MASTER_SESHIRO: return CARD_ID_SESHIROS_LIVING_LEGACY;
      case CARD_ID_TEACHINGS_OF_THE_KIRIN: return CARD_ID_KIRIN_TOUCHED_OROCHI;
      case CARD_ID_THE_DRAGON_KAMI_REBORN: return CARD_ID_DRAGON_KAMIS_EGG;
      case CARD_ID_THE_FALL_OF_LORD_KONDA: return CARD_ID_FRAGMENT_OF_KONDA;
      case CARD_ID_THE_KAMI_WAR: return CARD_ID_O_KAGACHI_MADE_MANIFEST;
      case CARD_ID_THE_LONG_REACH_OF_NIGHT: return CARD_ID_ANIMUS_OF_NIGHTS_REACH;
      case CARD_ID_THE_MODERN_AGE: return CARD_ID_VECTOR_GLIDER;
      case CARD_ID_THE_RESTORATION_OF_EIGANJO: return CARD_ID_ARCHITECT_OF_RESTORATION;
      case CARD_ID_THE_SHATTERED_STATES_ERA: return CARD_ID_NAMELESS_CONQUEROR;
      case CARD_ID_TRIBUTE_TO_HOROBI: return CARD_ID_ECHO_OF_DEATHS_WAIL;

      // Marker to switch to modal dfcs
   //   case CARD_ID_SPECIAL_EFFECT: return static_cast<card_id_t>(CPF_IS_MODAL_DFC);

      // Zendikar Rising
      case CARD_ID_AGADEEMS_AWAKENING: return CARD_ID_AGADEEM_THE_UNDERCRYPT;
      case CARD_ID_AKOUM_WARRIOR: return CARD_ID_AKOUM_TEETH;
      case CARD_ID_BALA_GED_RECOVERY: return CARD_ID_BALA_GED_SANCTUARY;
      case CARD_ID_BEYEEN_VEIL: return CARD_ID_BEYEEN_COAST;
      case CARD_ID_BLACKBLOOM_ROGUE: return CARD_ID_BLACKBLOOM_BOG;
      case CARD_ID_BRANCHLOFT_PATHWAY: return CARD_ID_BOULDERLOFT_PATHWAY;
      case CARD_ID_BRIGHTCLIMB_PATHWAY: return CARD_ID_GRIMCLIMB_PATHWAY;
      case CARD_ID_CLEARWATER_PATHWAY: return CARD_ID_MURKWATER_PATHWAY;
      case CARD_ID_CRAGCROWN_PATHWAY: return CARD_ID_TIMBERCROWN_PATHWAY;
      case CARD_ID_EMERIAS_CALL: return CARD_ID_EMERIA_SHATTERED_SKYCLAVE;
      case CARD_ID_GLASSPOOL_MIMIC: return CARD_ID_GLASSPOOL_SHORE;
      case CARD_ID_HAGRA_MAULING: return CARD_ID_HAGRA_BROODPIT;
      case CARD_ID_JWARI_DISRUPTION: return CARD_ID_JWARI_RUINS;
      case CARD_ID_KABIRA_TAKEDOWN: return CARD_ID_KABIRA_PLATEAU;
      case CARD_ID_KAZANDU_MAMMOTH: return CARD_ID_KAZANDU_VALLEY;
      case CARD_ID_KAZUULS_FURY: return CARD_ID_KAZUULS_CLIFFS;
      case CARD_ID_KHALNI_AMBUSH: return CARD_ID_KHALNI_TERRITORY;
      case CARD_ID_MAKINDI_STAMPEDE: return CARD_ID_MAKINDI_MESAS;
      case CARD_ID_MALAKIR_REBIRTH: return CARD_ID_MALAKIR_MIRE;
      case CARD_ID_NEEDLEVERGE_PATHWAY: return CARD_ID_PILLARVERGE_PATHWAY;
      case CARD_ID_ONDU_INVERSION: return CARD_ID_ONDU_SKYRUINS;
      case CARD_ID_PELAKKA_PREDATION: return CARD_ID_PELAKKA_CAVERNS;
      case CARD_ID_RIVERGLIDE_PATHWAY: return CARD_ID_LAVAGLIDE_PATHWAY;
      case CARD_ID_SEA_GATE_RESTORATION: return CARD_ID_SEA_GATE_REBORN;
      case CARD_ID_SEJIRI_SHELTER: return CARD_ID_SEJIRI_GLACIER;
      case CARD_ID_SHATTERSKULL_SMASHING: return CARD_ID_SHATTERSKULL_THE_HAMMER_PASS;
      case CARD_ID_SILUNDI_VISION: return CARD_ID_SILUNDI_ISLE;
      case CARD_ID_SKYCLAVE_CLERIC: return CARD_ID_SKYCLAVE_BASILICA;
      case CARD_ID_SONG_MAD_TREACHERY: return CARD_ID_SONG_MAD_RUINS;
      case CARD_ID_SPIKEFIELD_HAZARD: return CARD_ID_SPIKEFIELD_CAVE;
      case CARD_ID_TANGLED_FLORAHEDRON: return CARD_ID_TANGLED_VALE;
      case CARD_ID_TURNTIMBER_SYMBIOSIS: return CARD_ID_TURNTIMBER_SERPENTINE_WOOD;
      case CARD_ID_UMARA_WIZARD: return CARD_ID_UMARA_SKYFALLS;
      case CARD_ID_VALAKUT_AWAKENING: return CARD_ID_VALAKUT_STONEFORGE;
      case CARD_ID_VASTWOOD_FORTIFICATION: return CARD_ID_VASTWOOD_THICKET;
      case CARD_ID_ZOF_CONSUMPTION: return CARD_ID_ZOF_BLOODBOG;

      // Kaldheim
      case CARD_ID_ALRUND_GOD_OF_THE_COSMOS: return CARD_ID_HAKKA_WHISPERING_RAVEN;
      case CARD_ID_BARKCHANNEL_PATHWAY: return CARD_ID_TIDECHANNEL_PATHWAY;
      case CARD_ID_BIRGI_GOD_OF_STORYTELLING: return CARD_ID_HARNFEL_HORN_OF_BOUNTY;
      case CARD_ID_BLIGHTSTEP_PATHWAY: return CARD_ID_SEARSTEP_PATHWAY;
      case CARD_ID_COSIMA_GOD_OF_THE_VOYAGE: return CARD_ID_THE_OMENKEEL;
      case CARD_ID_DARKBORE_PATHWAY: return CARD_ID_SLITHERBORE_PATHWAY;
      case CARD_ID_EGON_GOD_OF_DEATH: return CARD_ID_THRONE_OF_DEATH;
      case CARD_ID_ESIKA_GOD_OF_THE_TREE: return CARD_ID_THE_PRISMATIC_BRIDGE;
      case CARD_ID_HALVAR_GOD_OF_BATTLE: return CARD_ID_SWORD_OF_THE_REALMS;
      case CARD_ID_HENGEGATE_PATHWAY: return CARD_ID_MISTGATE_PATHWAY;
      case CARD_ID_JORN_GOD_OF_WINTER: return CARD_ID_KALDRING_THE_RIMESTAFF;
      case CARD_ID_KOLVORI_GOD_OF_KINSHIP: return CARD_ID_THE_RINGHART_CREST;
      case CARD_ID_REIDANE_GOD_OF_THE_WORTHY: return CARD_ID_VALKMIRA_PROTECTORS_SHIELD;
      case CARD_ID_TERGRID_GOD_OF_FRIGHT: return CARD_ID_TERGRIDS_LANTERN;
      case CARD_ID_TORALF_GOD_OF_FURY: return CARD_ID_TORALFS_HAMMER;
      case CARD_ID_VALKI_GOD_OF_LIES: return CARD_ID_TIBALT_COSMIC_IMPOSTOR;

      // Strixhaven: School of Mages
      case CARD_ID_AUGMENTER_PUGILIST: return CARD_ID_ECHOING_EQUATION;
      case CARD_ID_BLEX_VEXING_PEST: return CARD_ID_SEARCH_FOR_BLEX;
      case CARD_ID_EXTUS_ORIQ_OVERLORD: return CARD_ID_AWAKEN_THE_BLOOD_AVATAR;
      case CARD_ID_FLAMESCROLL_CELEBRANT: return CARD_ID_REVEL_IN_SILENCE;
      case CARD_ID_JADZI_ORACLE_OF_ARCAVIOS: return CARD_ID_JOURNEY_TO_THE_ORACLE;
      case CARD_ID_KIANNE_DEAN_OF_SUBSTANCE: return CARD_ID_IMBRAHAM_DEAN_OF_THEORY;
      case CARD_ID_MILA_CRAFTY_COMPANION: return CARD_ID_LUKKA_WAYWARD_BONDER;
      case CARD_ID_PESTILENT_CAULDRON: return CARD_ID_RESTORATIVE_BURST;
      case CARD_ID_PLARGG_DEAN_OF_CHAOS: return CARD_ID_AUGUSTA_DEAN_OF_ORDER;
      case CARD_ID_ROWAN_SCHOLAR_OF_SPARKS: return CARD_ID_WILL_SCHOLAR_OF_FROST;
      case CARD_ID_SELFLESS_GLYPHWEAVER: return CARD_ID_DEADLY_VANITY;
      case CARD_ID_SHAILE_DEAN_OF_RADIANCE: return CARD_ID_EMBROSE_DEAN_OF_SHADOW;
      case CARD_ID_TORRENT_SCULPTOR: return CARD_ID_FLAMETHROWER_SONATA;
      case CARD_ID_UVILDA_DEAN_OF_PERFECTION: return CARD_ID_NASSARI_DEAN_OF_EXPRESSION;
      case CARD_ID_VALENTIN_DEAN_OF_THE_VEIN: return CARD_ID_LISETTE_DEAN_OF_THE_ROOT;
      case CARD_ID_WANDERING_ARCHAIC: return CARD_ID_EXPLORE_THE_VASTLANDS;

      default: return 0;
	}
  return 0;
}

int dfc_back_to_front(int csvid){

  switch (csvid)
	{
      // Innistrad
      case CARD_ID_LORD_OF_LINEAGE: return CARD_ID_BLOODLINE_KEEPER;
      case CARD_ID_HOMICIDAL_BRUTE: return CARD_ID_CIVILIZED_SCHOLAR;
      case CARD_ID_UNHOLY_FIEND: return CARD_ID_CLOISTERED_YOUTH;
      case CARD_ID_NIGHTFALL_PREDATOR: return CARD_ID_DAYBREAK_RANGER;
      case CARD_ID_INSECTILE_ABERRATION: return CARD_ID_DELVER_OF_SECRETS;
      case CARD_ID_GARRUK_THE_VEIL_CURSED: return CARD_ID_GARRUK_RELENTLESS;
      case CARD_ID_GATSTAF_HOWLER: return CARD_ID_GATSTAF_SHEPHERD;
      case CARD_ID_KRALLENHORDE_WANTONS: return CARD_ID_GRIZZLED_OUTCASTS;
      case CARD_ID_BANE_OF_HANWEIR: return CARD_ID_HANWEIR_WATCHKEEP;
      case CARD_ID_WILDBLOOD_PACK: return CARD_ID_INSTIGATOR_GANG;
      case CARD_ID_TERROR_OF_KRUIN_PASS: return CARD_ID_KRUIN_OUTLAW;
      case CARD_ID_LUDEVICS_ABOMINATION: return CARD_ID_LUDEVICS_TEST_SUBJECT;
      case CARD_ID_HOWLPACK_ALPHA: return CARD_ID_MAYOR_OF_AVABRUCK;
      case CARD_ID_MERCILESS_PREDATOR: return CARD_ID_RECKLESS_WAIF;
      case CARD_ID_STALKING_VAMPIRE: return CARD_ID_SCREECHING_BAT;
      case CARD_ID_THRABEN_MILITIA: return CARD_ID_THRABEN_SENTRY;
      case CARD_ID_RAMPAGING_WEREWOLF: return CARD_ID_TORMENTED_PARIAH;
      case CARD_ID_ULVENWALD_PRIMORDIALS: return CARD_ID_ULVENWALD_MYSTICS;
      case CARD_ID_IRONFANG: return CARD_ID_VILLAGE_IRONSMITH;
      case CARD_ID_HOWLPACK_OF_ESTWALD: return CARD_ID_VILLAGERS_OF_ESTWALD;

      // Dark Ascension
      case CARD_ID_WEREWOLF_RANSACKER: return CARD_ID_AFFLICTED_DESERTER;
      case CARD_ID_CHALICE_OF_DEATH: return CARD_ID_CHALICE_OF_LIFE;
      case CARD_ID_MARKOVS_SERVANT: return CARD_ID_CHOSEN_OF_MARKOV;
      case CARD_ID_WITHENGAR_UNBOUND: return CARD_ID_ELBRUS_THE_BINDING_BLADE;
      case CARD_ID_HINTERLAND_SCOURGE: return CARD_ID_HINTERLAND_HERMIT;
      case CARD_ID_RAVAGER_OF_THE_FELLS: return CARD_ID_HUNTMASTER_OF_THE_FELLS;
      case CARD_ID_SILVERPELT_WEREWOLF: return CARD_ID_LAMBHOLT_ELDER;
      case CARD_ID_UNHALLOWED_CATHAR: return CARD_ID_LOYAL_CATHAR;
      case CARD_ID_TOVOLARS_MAGEHUNTER: return CARD_ID_MONDRONEN_SHAMAN;
      case CARD_ID_ARCHDEMON_OF_GREED: return CARD_ID_RAVENOUS_DEMON;
      case CARD_ID_MOONSCARRED_WEREWOLF: return CARD_ID_SCORNED_VILLAGER;
      case CARD_ID_GHASTLY_HAUNTING: return CARD_ID_SOUL_SEIZER;
      case CARD_ID_KRALLENHORDE_KILLER: return CARD_ID_WOLFBITTEN_CAPTIVE;

      // Magic Origins
      case CARD_ID_CHANDRA_ROARING_FLAME: return CARD_ID_CHANDRA_FIRE_OF_KALADESH;
      case CARD_ID_JACE_TELEPATH_UNBOUND: return CARD_ID_JACE_VRYNS_PRODIGY;
      case CARD_ID_GIDEON_BATTLE_FORGED: return CARD_ID_KYTHEON_HERO_OF_AKROS;
      case CARD_ID_LILIANA_DEFIANT_NECROMANCER: return CARD_ID_LILIANA_HERETICAL_HEALER;
      case CARD_ID_NISSA_SAGE_ANIMIST: return CARD_ID_NISSA_VASTWOOD_SEER;

      // Shadows over Innistrad
      case CARD_ID_PERFECTED_FORM: return CARD_ID_ABERRANT_RESEARCHER;
      case CARD_ID_INFECTIOUS_CURSE: return CARD_ID_ACCURSED_WITCH;
      case CARD_ID_AVACYN_THE_PURIFIER: return CARD_ID_ARCHANGEL_AVACYN;
      case CARD_ID_ARLINN_EMBRACED_BY_THE_MOON: return CARD_ID_ARLINN_KORD;
      case CARD_ID_ANCIENT_OF_THE_EQUINOX: return CARD_ID_AUTUMNAL_GLOOM;
      case CARD_ID_LUNARCH_INQUISITORS: return CARD_ID_AVACYNIAN_MISSIONARIES;
      case CARD_ID_NECK_BREAKER: return CARD_ID_BREAKNECK_RIDER;
      case CARD_ID_BRANDED_HOWLER: return CARD_ID_CONVICTED_KILLER;
      case CARD_ID_BEARER_OF_OVERWHELMING_TRUTHS: return CARD_ID_DARING_SLEUTH;
      case CARD_ID_KRALLENHORDE_HOWLER: return CARD_ID_DUSKWATCH_RECRUITER;
      case CARD_ID_INSIDIOUS_MIST: return CARD_ID_ELUSIVE_TORMENTOR;
      case CARD_ID_GATSTAF_RAVAGERS: return CARD_ID_GATSTAF_ARSONISTS;
      case CARD_ID_VILDIN_PACK_ALPHA: return CARD_ID_GEIER_REACH_BANDIT;
      case CARD_ID_WESTVALE_CULT_LEADER: return CARD_ID_HANWEIR_MILITIA_CAPTAIN;
      case CARD_ID_SCROUNGED_SCYTHE: return CARD_ID_HARVEST_HAND;
      case CARD_ID_HEIR_TO_THE_NIGHT: return CARD_ID_HEIR_OF_FALKENRATH;
      case CARD_ID_LONE_WOLF_OF_THE_NATTERKNOLLS: return CARD_ID_HERMIT_OF_THE_NATTERKNOLLS;
      case CARD_ID_TIMBER_SHREDDER: return CARD_ID_HINTERLAND_LOGGER;
      case CARD_ID_FLAMEHEART_WEREWOLF: return CARD_ID_KESSIG_FORGEMASTER;
      case CARD_ID_DEMON_POSSESSED_WITCH: return CARD_ID_KINDLY_STRANGER;
      case CARD_ID_LAMBHOLT_BUTCHER: return CARD_ID_LAMBHOLT_PACIFIST;
      case CARD_ID_ASHMOUTH_BLADE: return CARD_ID_NEGLECTED_HEIRLOOM;
      case CARD_ID_WAYWARD_DISCIPLE: return CARD_ID_PIOUS_EVANGEL;
      case CARD_ID_WEREWOLF_OF_ANCIENT_HUNGER: return CARD_ID_SAGE_OF_ANCIENT_LORE;
      case CARD_ID_SKIN_SHEDDER: return CARD_ID_SKIN_INVASION;
      case CARD_ID_ONE_OF_THE_PACK: return CARD_ID_SOLITARY_HUNTER;
      case CARD_ID_PERSISTENT_NIGHTMARE: return CARD_ID_STARTLED_AWAKE;
      case CARD_ID_AWOKEN_HORROR: return CARD_ID_THING_IN_THE_ICE;
      case CARD_ID_STONEWING_ANTAGONIZER: return CARD_ID_THRABEN_GARGOYLE;
      case CARD_ID_INCITED_RABBLE: return CARD_ID_TOWN_GOSSIPMONGER;
      case CARD_ID_UNIMPEDED_TRESPASSER: return CARD_ID_UNINVITED_GEIST;
      case CARD_ID_MOONRISE_INTRUDER: return CARD_ID_VILLAGE_MESSENGER;
      case CARD_ID_ORMENDAHL_PROFANE_PRINCE: return CARD_ID_WESTVALE_ABBEY;

      // Eldritch Moon
      case CARD_ID_CONDUIT_OF_EMRAKUL: return CARD_ID_CONDUIT_OF_STORMS;
      case CARD_ID_AURORA_OF_EMRAKUL: return CARD_ID_CRYPTOLITH_FRAGMENT;
      case CARD_ID_VORACIOUS_READER: return CARD_ID_CURIOUS_HOMUNCULUS;
      case CARD_ID_FINAL_ITERATION: return CARD_ID_DOCENT_OF_PERFECTION;
      case CARD_ID_EXTRICATOR_OF_FLESH: return CARD_ID_EXTRICATOR_OF_SIN;
      case CARD_ID_GRISLY_ANGLERFISH: return CARD_ID_GRIZZLED_ANGLER;
      case CARD_ID_SINUOUS_PREDATOR: return CARD_ID_KESSIG_PROWLER;
      case CARD_ID_IT_THAT_RIDES_AS_ONE: return CARD_ID_LONE_RIDER;
      case CARD_ID_HOWLING_CHORUS: return CARD_ID_SHRILL_HOWLER;
      case CARD_ID_ERUPTING_DREADWOLF: return CARD_ID_SMOLDERING_WEREWOLF;
      case CARD_ID_FIBROUS_ENTANGLER: return CARD_ID_TANGLECLAW_WEREWOLF;
      case CARD_ID_ULRICH_UNCONTESTED_ALPHA: return CARD_ID_ULRICH_OF_THE_KRALLENHORDE;
      case CARD_ID_ULVENWALD_ABOMINATION: return CARD_ID_ULVENWALD_CAPTIVE;
      case CARD_ID_DRONEPACK_KINDRED: return CARD_ID_VILDIN_PACK_OUTCAST;
      case CARD_ID_ABOLISHER_OF_BLOODLINES: return CARD_ID_VOLDAREN_PARIAH;

      // Hascon 19
      case CARD_ID_GRIMLOCK_FEROCIOUS_KING: return CARD_ID_GRIMLOCK_DINOBOT_LEADER;

      // Ixalan
      case CARD_ID_TEMPLE_OF_ACLAZOTZ: return CARD_ID_ARGUELS_BLOOD_FAST;
      case CARD_ID_CONQUERORS_FOOTHOLD: return CARD_ID_CONQUERORS_GALLEON;
      case CARD_ID_LOST_VALE: return CARD_ID_DOWSING_DAGGER;
      case CARD_ID_ITLIMOC_CRADLE_OF_THE_SUN: return CARD_ID_GROWING_RITES_OF_ITLIMOC;
      case CARD_ID_ADANTO_THE_FIRST_FORT: return CARD_ID_LEGIONS_LANDING;
      case CARD_ID_PRIMAL_WELLSPRING: return CARD_ID_PRIMAL_AMULET;
      case CARD_ID_AZCANTA_THE_SUNKEN_RUIN: return CARD_ID_SEARCH_FOR_AZCANTA;
      case CARD_ID_SPIRES_OF_ORAZCA: return CARD_ID_THAUMATIC_COMPASS;
      case CARD_ID_TREASURE_COVE: return CARD_ID_TREASURE_MAP;
      case CARD_ID_SPITFIRE_BASTION: return CARD_ID_VANCES_BLASTING_CANNONS;

      // Rivals of Ixalan
      case CARD_ID_SANCTUM_OF_THE_SUN: return CARD_ID_AZORS_GATEWAY;
      case CARD_ID_ATZAL_CAVE_OF_ETERNITY: return CARD_ID_JOURNEY_TO_ETERNITY;
      case CARD_ID_GOLD_FORGE_GARRISON: return CARD_ID_GOLDEN_GUARDIAN;
      case CARD_ID_WINGED_TEMPLE_OF_ORAZCA: return CARD_ID_HADANAS_CLIMB;
      case CARD_ID_METZALI_TOWER_OF_TRIUMPH: return CARD_ID_PATH_OF_METTLE;
      case CARD_ID_TOMB_OF_THE_DUSK_ROSE: return CARD_ID_PROFANE_PROCESSION;
      case CARD_ID_VAULT_OF_CATLACAN: return CARD_ID_STORM_THE_VAULT;

      // Core Set 2019
      case CARD_ID_NICOL_BOLAS_THE_ARISEN: return CARD_ID_NICOL_BOLAS_THE_RAVAGER;

      // Innistrad: Midnight Hunt
      case CARD_ID_SEASONED_CATHAR: return CARD_ID_AMBITIOUS_FARMHAND;
      case CARD_ID_ARLINN_THE_MOONS_FURY: return CARD_ID_ARLINN_THE_PACKS_HOPE;
      case CARD_ID_HOOK_HAUNT_DRIFTER: return CARD_ID_BAITHOOK_ANGLER;
      case CARD_ID_BANECLAW_MARAUDER: return CARD_ID_BANEBLADE_SCOUNDREL;
      case CARD_ID_GENEROUS_SOUL: return CARD_ID_BELOVED_BEGGAR;
      case CARD_ID_DAUNTLESS_AVENGER: return CARD_ID_BEREAVED_SURVIVOR;
      case CARD_ID_WING_SHREDDER: return CARD_ID_BIRD_ADMIRER;
      case CARD_ID_MOONRAGE_BRUTE: return CARD_ID_BRUTAL_CATHAR;
      case CARD_ID_DIRE_STRAIN_DEMOLISHER: return CARD_ID_BURLY_BREAKER;
      case CARD_ID_CHAPEL_SHIELDGEIST: return CARD_ID_CHAPLAIN_OF_ALMS;
      case CARD_ID_COVETOUS_GEIST: return CARD_ID_COVERT_CUTPURSE;
      case CARD_ID_GHOSTLY_CASTIGATOR: return CARD_ID_COVETOUS_CASTAWAY;
      case CARD_ID_LEECHING_LURKER: return CARD_ID_CURSE_OF_LEECHES;
      case CARD_ID_NIGHT_TOKEN: return CARD_ID_DAY_TOKEN;
      case CARD_ID_DEATHBONNET_HULK: return CARD_ID_DEATHBONNET_SPROUT;
      case CARD_ID_DENNICK_PIOUS_APPARITION: return CARD_ID_DENNICK_PIOUS_APPRENTICE;
      case CARD_ID_DEPARTED_SOULKEEPER: return CARD_ID_DEVOTED_GRAFKEEPER;
      case CARD_ID_AWOKEN_DEMON: return CARD_ID_ECSTATIC_AWAKENER;
      case CARD_ID_ANGELIC_ENFORCER: return CARD_ID_ENDURING_ANGEL;
      case CARD_ID_FANGBLADE_EVISCERATOR: return CARD_ID_FANGBLADE_BRIGAND;
      case CARD_ID_EMBODIMENT_OF_FLAME: return CARD_ID_FLAME_CHANNELER;
      case CARD_ID_WAILDRIFTER: return CARD_ID_GALEDRIFTER;
      case CARD_ID_GRAVEYARD_GLUTTON: return CARD_ID_GRAVEYARD_TRESPASSER;
      case CARD_ID_HARVESTTIDE_ASSAILANT: return CARD_ID_HARVESTTIDE_INFILTRATOR;
      case CARD_ID_INHERITED_FIEND: return CARD_ID_HEIRLOOM_MIRROR;
      case CARD_ID_CREEPING_INN: return CARD_ID_HOSTILE_HOSTEL;
      case CARD_ID_UNTAMED_PUP: return CARD_ID_HOUND_TAMER;
      case CARD_ID_ORMENDAHL_THE_CORRUPTER: return CARD_ID_JERREN_CORRUPTED_BISHOP;
      case CARD_ID_LORD_OF_THE_ULVENWALD: return CARD_ID_KESSIG_NATURALIST;
      case CARD_ID_OLAG_LUDEVICS_HUBRIS: return CARD_ID_LUDEVIC_NECROGENIUS;
      case CARD_ID_LUMINOUS_PHANTOM: return CARD_ID_LUNARCH_VETERAN;
      case CARD_ID_BENEVOLENT_GEIST: return CARD_ID_MALEVOLENT_HERMIT;
      case CARD_ID_MORNING_APPARITION: return CARD_ID_MOURNING_PATROL;
      case CARD_ID_CHILLING_CHRONICLE: return CARD_ID_MYSTERIOUS_TOME;
      case CARD_ID_MYSTIC_MONSTROSITY: return CARD_ID_MYSTIC_SKULL;
      case CARD_ID_FRENZIED_TRAPBREAKER: return CARD_ID_OUTLAND_LIBERATOR;
      case CARD_ID_ARCHIVE_HAUNT: return CARD_ID_OVERWHELMED_ARCHIVIST;
      case CARD_ID_POPPET_FACTORY: return CARD_ID_POPPET_STITCHER;
      case CARD_ID_STORM_CHARGED_SLASHER: return CARD_ID_RECKLESS_STORMSEEKER;
      case CARD_ID_STALKING_PREDATOR: return CARD_ID_SHADY_TRAVELER;
      case CARD_ID_ASHMOUTH_DRAGON: return CARD_ID_SMOLDERING_EGG;
      case CARD_ID_SPELLRUNE_HOWLER: return CARD_ID_SPELLRUNE_PAINTER;
      case CARD_ID_SEAFARING_WEREWOLF: return CARD_ID_SUSPICIOUS_STOWAWAY;
      case CARD_ID_TAVERN_SMASHER: return CARD_ID_TAVERN_RUFFIAN;
      case CARD_ID_DIRE_STRAIN_BRAWLER: return CARD_ID_TIRELESS_HAULER;
      case CARD_ID_TOVOLAR_THE_MIDNIGHT_SCOURGE: return CARD_ID_TOVOLAR_DIRE_OVERLORD;
      case CARD_ID_TOVOLARS_PACKLEADER: return CARD_ID_TOVOLARS_HUNTMASTER;
      case CARD_ID_STRANGLING_GRASP: return CARD_ID_VENGEFUL_STRANGLER;
      case CARD_ID_VILLAGE_REAVERS: return CARD_ID_VILLAGE_WATCH;

      // Innistrad: Crimson Vow
      case CARD_ID_DEADLY_DANCER: return CARD_ID_ALLURING_SUITOR;
      case CARD_ID_HOLLOWHENGE_HUNTMASTER: return CARD_ID_AVABRUCK_CARETAKER;
      case CARD_ID_BALLISTA_WIELDER: return CARD_ID_BALLISTA_WATCHER;
      case CARD_ID_SPECTRAL_BINDING: return CARD_ID_BINDING_GEIST;
      case CARD_ID_BIOLUME_SERPENT: return CARD_ID_BIOLUME_EGG;
      case CARD_ID_BLOODSWORN_KNIGHT: return CARD_ID_BLOODSWORN_SQUIRE;
      case CARD_ID_BRINEBOUND_GIFT: return CARD_ID_BRINE_COMBER;
      case CARD_ID_CATAPULT_CAPTAIN: return CARD_ID_CATAPULT_FODDER;
      case CARD_ID_SAVAGE_PACKMATE: return CARD_ID_CHILD_OF_THE_PACK;
      case CARD_ID_REVEALING_EYE: return CARD_ID_CONCEALING_CURTAINS;
      case CARD_ID_DEPRAVED_HARVESTER: return CARD_ID_DESPERATE_FARMER;
      case CARD_ID_CLEVER_DISTRACTION: return CARD_ID_DISTRACTING_GEIST;
      case CARD_ID_GNARLED_GROVESTRIDER: return CARD_ID_DORMANT_GROVE;
      case CARD_ID_DOROTHEAS_RETRIBUTION: return CARD_ID_DOROTHEA_VENGEFUL_VICTIM;
      case CARD_ID_DROGSKOL_ARMAMENTS: return CARD_ID_DROGSKOL_INFANTRY;
      case CARD_ID_EDGAR_MARKOVS_COFFIN: return CARD_ID_EDGAR_CHARMED_GROOM;
      case CARD_ID_SINNERS_JUDGMENT: return CARD_ID_FAITHBOUND_JUDGE;
      case CARD_ID_FEARSOME_WEREWOLF: return CARD_ID_FEARFUL_VILLAGER;
      case CARD_ID_FORSAKEN_THRESHER: return CARD_ID_FOREBODING_STATUE;
      case CARD_ID_GUTTER_SHORTCUT: return CARD_ID_GUTTER_SKULKER;
      case CARD_ID_HENRIKA_INFERNAL_SEER: return CARD_ID_HENRIKA_DOMNATHI;
      case CARD_ID_RIPHOOK_RAIDER: return CARD_ID_HOOKHAND_MARINER;
      case CARD_ID_WILDSONG_HOWLER: return CARD_ID_HOWLPACK_PIPER;
      case CARD_ID_HOWLPACK_AVENGER: return CARD_ID_ILL_TEMPERED_LONER;
      case CARD_ID_INFESTED_WEREWOLF: return CARD_ID_INFESTATION_EXPERT;
      case CARD_ID_MALICIOUS_INVADER: return CARD_ID_INNOCENT_TRAVELER;
      case CARD_ID_HAUKENS_INSIGHT: return CARD_ID_JACOB_HAUKEN_INSPECTOR;
      case CARD_ID_KATILDAS_RISING_DAWN: return CARD_ID_KATILDA_DAWNHART_MARTYR;
      case CARD_ID_ANCESTORS_EMBRACE: return CARD_ID_KINDLY_ANCESTOR;
      case CARD_ID_LAMBHOLT_RAVAGER: return CARD_ID_LAMBHOLT_RACONTEUR;
      case CARD_ID_LANTERNS_LIFT: return CARD_ID_LANTERN_BEARER;
      case CARD_ID_GHASTLY_MIMICRY: return CARD_ID_MIRRORHALL_MIMIC;
      case CARD_ID_CATLIKE_CURIOSITY: return CARD_ID_MISCHIEVOUS_CATGEIST;
      case CARD_ID_MOONLIT_AMBUSHER: return CARD_ID_OAKSHADE_STALKER;
      case CARD_ID_CACKLING_CULPRIT: return CARD_ID_PANICKED_BYSTANDER;
      case CARD_ID_RADIANT_RESTRAINTS: return CARD_ID_RADIANT_GRACE;
      case CARD_ID_ODIOUS_WITCH: return CARD_ID_RAGGED_RECLUSE;
      case CARD_ID_BLOODSOAKED_REVELER: return CARD_ID_RESTLESS_BLOODSEEKER;
      case CARD_ID_KROTHUSS_LORD_OF_THE_DEEP: return CARD_ID_RUNO_STROMKIRK;
      case CARD_ID_CIPHERBOUND_SPIRIT: return CARD_ID_SOULCIPHER_BOARD;
      case CARD_ID_TWINBLADE_INVOCATION: return CARD_ID_TWINBLADE_GEIST;
      case CARD_ID_ULVENWALD_BEHEMOTH: return CARD_ID_ULVENWALD_ODDITY;
      case CARD_ID_DIRE_STRAIN_ANARCHIST: return CARD_ID_VOLATILE_ARSONIST;
      case CARD_ID_BLOODBAT_SUMMONER: return CARD_ID_VOLDAREN_BLOODCASTER;
      case CARD_ID_VOLT_CHARGED_BERSERKER: return CARD_ID_VOLTAIC_VISIONARY;
      case CARD_ID_WRATHFUL_JAILBREAKER: return CARD_ID_WEARY_PRISONER;
      case CARD_ID_BLOSSOM_CLAD_WEREWOLF: return CARD_ID_WEAVER_OF_BLOSSOMS;
      case CARD_ID_WEDDING_FESTIVITY: return CARD_ID_WEDDING_ANNOUNCEMENT;
      case CARD_ID_WEDDING_CRASHER: return CARD_ID_WOLFKIN_OUTCAST;

      // Kamigawa: Neon Dynasty
      case CARD_ID_LIKENESS_OF_THE_SEEKER: return CARD_ID_AZUSAS_MANY_JOURNEYS;
      case CARD_ID_IMPERIAL_MOTH: return CARD_ID_BEFRIENDING_THE_MOTHS;
      case CARD_ID_VISION_OF_THE_UNSPEAKABLE: return CARD_ID_BEHOLD_THE_UNSPEAKABLE;
      case CARD_ID_BRANCH_OF_BOSEIJU: return CARD_ID_BOSEIJU_REACHES_SKYWARD;
      case CARD_ID_HAND_OF_ENLIGHTENMENT: return CARD_ID_ERA_OF_ENLIGHTENMENT;
      case CARD_ID_REFLECTION_OF_KIKI_JIKI: return CARD_ID_FABLE_OF_THE_MIRROR_BREAKER;
      case CARD_ID_VESSEL_OF_THE_ALL_CONSUMING: return CARD_ID_HIDETSUGU_CONSUMES_ALL;
      case CARD_ID_LIVING_BREAKTHROUGH: return CARD_ID_INVENTIVE_ITERATION;
      case CARD_ID_REMNANT_OF_THE_RISING_STAR: return CARD_ID_JUGAN_DEFENDS_THE_TEMPLE;
      case CARD_ID_ETCHING_OF_KUMANO: return CARD_ID_KUMANO_FACES_KAKKAZAN;
      case CARD_ID_MEMORY_OF_TOSHIRO: return CARD_ID_LIFE_OF_TOSHIRO_UMEZAWA;
      case CARD_ID_PORTRAIT_OF_MICHIKO: return CARD_ID_MICHIKOS_REIGN_OF_TRUTH;
      case CARD_ID_NEZUMI_ROAD_CAPTAIN: return CARD_ID_OKIBA_RECKONER_RAID;
      case CARD_ID_SESHIROS_LIVING_LEGACY: return CARD_ID_TALES_OF_MASTER_SESHIRO;
      case CARD_ID_KIRIN_TOUCHED_OROCHI: return CARD_ID_TEACHINGS_OF_THE_KIRIN;
      case CARD_ID_DRAGON_KAMIS_EGG: return CARD_ID_THE_DRAGON_KAMI_REBORN;
      case CARD_ID_FRAGMENT_OF_KONDA: return CARD_ID_THE_FALL_OF_LORD_KONDA;
      case CARD_ID_O_KAGACHI_MADE_MANIFEST: return CARD_ID_THE_KAMI_WAR;
      case CARD_ID_ANIMUS_OF_NIGHTS_REACH: return CARD_ID_THE_LONG_REACH_OF_NIGHT;
      case CARD_ID_VECTOR_GLIDER: return CARD_ID_THE_MODERN_AGE;
      case CARD_ID_ARCHITECT_OF_RESTORATION: return CARD_ID_THE_RESTORATION_OF_EIGANJO;
      case CARD_ID_NAMELESS_CONQUEROR: return CARD_ID_THE_SHATTERED_STATES_ERA;
      case CARD_ID_ECHO_OF_DEATHS_WAIL: return CARD_ID_TRIBUTE_TO_HOROBI;

      // Marker to switch to modal dfcs
   //   case static_cast<card_id_t>(CPF_IS_MODAL_DFC): return CARD_ID_SPECIAL_EFFECT;

      // Zendikar Rising
      case CARD_ID_AGADEEM_THE_UNDERCRYPT: return CARD_ID_AGADEEMS_AWAKENING;
      case CARD_ID_AKOUM_TEETH: return CARD_ID_AKOUM_WARRIOR;
      case CARD_ID_BALA_GED_SANCTUARY: return CARD_ID_BALA_GED_RECOVERY;
      case CARD_ID_BEYEEN_COAST: return CARD_ID_BEYEEN_VEIL;
      case CARD_ID_BLACKBLOOM_BOG: return CARD_ID_BLACKBLOOM_ROGUE;
      case CARD_ID_BOULDERLOFT_PATHWAY: return CARD_ID_BRANCHLOFT_PATHWAY;
      case CARD_ID_GRIMCLIMB_PATHWAY: return CARD_ID_BRIGHTCLIMB_PATHWAY;
      case CARD_ID_MURKWATER_PATHWAY: return CARD_ID_CLEARWATER_PATHWAY;
      case CARD_ID_TIMBERCROWN_PATHWAY: return CARD_ID_CRAGCROWN_PATHWAY;
      case CARD_ID_EMERIA_SHATTERED_SKYCLAVE: return CARD_ID_EMERIAS_CALL;
      case CARD_ID_GLASSPOOL_SHORE: return CARD_ID_GLASSPOOL_MIMIC;
      case CARD_ID_HAGRA_BROODPIT: return CARD_ID_HAGRA_MAULING;
      case CARD_ID_JWARI_RUINS: return CARD_ID_JWARI_DISRUPTION;
      case CARD_ID_KABIRA_PLATEAU: return CARD_ID_KABIRA_TAKEDOWN;
      case CARD_ID_KAZANDU_VALLEY: return CARD_ID_KAZANDU_MAMMOTH;
      case CARD_ID_KAZUULS_CLIFFS: return CARD_ID_KAZUULS_FURY;
      case CARD_ID_KHALNI_TERRITORY: return CARD_ID_KHALNI_AMBUSH;
      case CARD_ID_MAKINDI_MESAS: return CARD_ID_MAKINDI_STAMPEDE;
      case CARD_ID_MALAKIR_MIRE: return CARD_ID_MALAKIR_REBIRTH;
      case CARD_ID_PILLARVERGE_PATHWAY: return CARD_ID_NEEDLEVERGE_PATHWAY;
      case CARD_ID_ONDU_SKYRUINS: return CARD_ID_ONDU_INVERSION;
      case CARD_ID_PELAKKA_CAVERNS: return CARD_ID_PELAKKA_PREDATION;
      case CARD_ID_LAVAGLIDE_PATHWAY: return CARD_ID_RIVERGLIDE_PATHWAY;
      case CARD_ID_SEA_GATE_REBORN: return CARD_ID_SEA_GATE_RESTORATION;
      case CARD_ID_SEJIRI_GLACIER: return CARD_ID_SEJIRI_SHELTER;
      case CARD_ID_SHATTERSKULL_THE_HAMMER_PASS: return CARD_ID_SHATTERSKULL_SMASHING;
      case CARD_ID_SILUNDI_ISLE: return CARD_ID_SILUNDI_VISION;
      case CARD_ID_SKYCLAVE_BASILICA: return CARD_ID_SKYCLAVE_CLERIC;
      case CARD_ID_SONG_MAD_RUINS: return CARD_ID_SONG_MAD_TREACHERY;
      case CARD_ID_SPIKEFIELD_CAVE: return CARD_ID_SPIKEFIELD_HAZARD;
      case CARD_ID_TANGLED_VALE: return CARD_ID_TANGLED_FLORAHEDRON;
      case CARD_ID_TURNTIMBER_SERPENTINE_WOOD: return CARD_ID_TURNTIMBER_SYMBIOSIS;
      case CARD_ID_UMARA_SKYFALLS: return CARD_ID_UMARA_WIZARD;
      case CARD_ID_VALAKUT_STONEFORGE: return CARD_ID_VALAKUT_AWAKENING;
      case CARD_ID_VASTWOOD_THICKET: return CARD_ID_VASTWOOD_FORTIFICATION;
      case CARD_ID_ZOF_BLOODBOG: return CARD_ID_ZOF_CONSUMPTION;

      // Kaldheim
      case CARD_ID_HAKKA_WHISPERING_RAVEN: return CARD_ID_ALRUND_GOD_OF_THE_COSMOS;
      case CARD_ID_TIDECHANNEL_PATHWAY: return CARD_ID_BARKCHANNEL_PATHWAY;
      case CARD_ID_HARNFEL_HORN_OF_BOUNTY: return CARD_ID_BIRGI_GOD_OF_STORYTELLING;
      case CARD_ID_SEARSTEP_PATHWAY: return CARD_ID_BLIGHTSTEP_PATHWAY;
      case CARD_ID_THE_OMENKEEL: return CARD_ID_COSIMA_GOD_OF_THE_VOYAGE;
      case CARD_ID_SLITHERBORE_PATHWAY: return CARD_ID_DARKBORE_PATHWAY;
      case CARD_ID_THRONE_OF_DEATH: return CARD_ID_EGON_GOD_OF_DEATH;
      case CARD_ID_THE_PRISMATIC_BRIDGE: return CARD_ID_ESIKA_GOD_OF_THE_TREE;
      case CARD_ID_SWORD_OF_THE_REALMS: return CARD_ID_HALVAR_GOD_OF_BATTLE;
      case CARD_ID_MISTGATE_PATHWAY: return CARD_ID_HENGEGATE_PATHWAY;
      case CARD_ID_KALDRING_THE_RIMESTAFF: return CARD_ID_JORN_GOD_OF_WINTER;
      case CARD_ID_THE_RINGHART_CREST: return CARD_ID_KOLVORI_GOD_OF_KINSHIP;
      case CARD_ID_VALKMIRA_PROTECTORS_SHIELD: return CARD_ID_REIDANE_GOD_OF_THE_WORTHY;
      case CARD_ID_TERGRIDS_LANTERN: return CARD_ID_TERGRID_GOD_OF_FRIGHT;
      case CARD_ID_TORALFS_HAMMER: return CARD_ID_TORALF_GOD_OF_FURY;
      case CARD_ID_TIBALT_COSMIC_IMPOSTOR: return CARD_ID_VALKI_GOD_OF_LIES;

      // Strixhaven: School of Mages
      case CARD_ID_ECHOING_EQUATION: return CARD_ID_AUGMENTER_PUGILIST;
      case CARD_ID_SEARCH_FOR_BLEX: return CARD_ID_BLEX_VEXING_PEST;
      case CARD_ID_AWAKEN_THE_BLOOD_AVATAR: return CARD_ID_EXTUS_ORIQ_OVERLORD;
      case CARD_ID_REVEL_IN_SILENCE: return CARD_ID_FLAMESCROLL_CELEBRANT;
      case CARD_ID_JOURNEY_TO_THE_ORACLE: return CARD_ID_JADZI_ORACLE_OF_ARCAVIOS;
      case CARD_ID_IMBRAHAM_DEAN_OF_THEORY: return CARD_ID_KIANNE_DEAN_OF_SUBSTANCE;
      case CARD_ID_LUKKA_WAYWARD_BONDER: return CARD_ID_MILA_CRAFTY_COMPANION;
      case CARD_ID_RESTORATIVE_BURST: return CARD_ID_PESTILENT_CAULDRON;
      case CARD_ID_AUGUSTA_DEAN_OF_ORDER: return CARD_ID_PLARGG_DEAN_OF_CHAOS;
      case CARD_ID_WILL_SCHOLAR_OF_FROST: return CARD_ID_ROWAN_SCHOLAR_OF_SPARKS;
      case CARD_ID_DEADLY_VANITY: return CARD_ID_SELFLESS_GLYPHWEAVER;
      case CARD_ID_EMBROSE_DEAN_OF_SHADOW: return CARD_ID_SHAILE_DEAN_OF_RADIANCE;
      case CARD_ID_FLAMETHROWER_SONATA: return CARD_ID_TORRENT_SCULPTOR;
      case CARD_ID_NASSARI_DEAN_OF_EXPRESSION: return CARD_ID_UVILDA_DEAN_OF_PERFECTION;
      case CARD_ID_LISETTE_DEAN_OF_THE_ROOT: return CARD_ID_VALENTIN_DEAN_OF_THE_VEIN;
      case CARD_ID_EXPLORE_THE_VASTLANDS: return CARD_ID_WANDERING_ARCHAIC;
      default: return 0;
	}
  return 0;
}

int grafdiggers_cages(int player, type_t type, tutor_from_t from){
	// "player" is maintained as an argument in case a card is printed that affects only one player
	int p;
	for(p=0; p<2; p++){
		int count = 0;
		while( count < active_cards_count[p] ){
			if( (player == ANYBODY || p == player) && in_play(p, count) && !(is_humiliated(p, count, AL_STATIC)) &&
				(
					((type & (TYPE_CREATURE | TYPE_SPELL)) && (from & (TUTOR_FROM_DECK | TUTOR_FROM_GRAVE)) && get_id(p, count) == CARD_ID_GRAFDIGGERS_CAGE) ||
					((type & (TYPE_CREATURE | TYPE_SPELL)) && (from & TUTOR_FROM_GRAVE) && get_id(p, count) == CARD_ID_KUNOROS_HOUND_OF_ATHREOS)
				)
			){
				return 1;
			}
			count++;
		}
	}

	return 0;
}

void put_into_play_transformed(int player, int card){
	card_instance_t* inst = get_card_instance(player, card);

	if(!inst)
		return;

	inst->targets[13].player = inst->targets[13].card = get_id(player, card);

	true_transform(player, card);

	inst->internal_card_id = inst->targets[12].card;

	if( ! check_special_flags3(player, card, SF3_CARD_IS_FLIPPED) ){
		set_special_flags3(player, card, SF3_CARD_IS_FLIPPED);
	}
	else{
		remove_special_flags3(player, card, SF3_CARD_IS_FLIPPED);
	}

	put_into_play(player, card);

	inst->regen_status |= KEYWORD_RECALC_ALL;
	get_abilities(player, card, EVENT_CHANGE_TYPE, -1);
	get_abilities(player, card, EVENT_SET_COLOR, -1);

	if (is_what(player, card, TYPE_CREATURE))
	{
	  get_abilities(player, card, EVENT_POWER, -1);
	  get_abilities(player, card, EVENT_TOUGHNESS, -1);
	}
	verify_legend_rule(player, card, cards_data[inst->targets[12].card].id);
}

static int no_combat_damage_this_turn_to(int player, int card, event_t event)
{
  card_instance_t* damage = combat_damage_being_prevented(event);

  if (damage)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (damage->damage_target_card == instance->targets[0].card && damage->damage_target_player == instance->targets[0].player)
		damage->info_slot = 0;
	}
  else if (event == EVENT_CLEANUP)
	kill_card(player, card, KILL_EXILE);

  return 0;
}

void negate_combat_damage_this_turn_to(int player, int card, int t_player, int t_card, int alternate_legacy_text_number){
	int leg = create_targetted_legacy_effect(player, card, &no_combat_damage_this_turn_to, t_player, t_card);
	if( alternate_legacy_text_number > 0 ){
		alternate_legacy_text(alternate_legacy_text_number, player, leg);
    }
}

/* Retained legacy spell-trigger interface: sp_ability_trigger_impl @ 0x2684f40. */
/* Copied-spell flag read adapted to the existing source accessor.
 * The target stores this flag in card_ext_t at offset 184. */

/* End retained legacy spell-trigger interface: 2684f40. */

/* Focused October 2022 helpers using existing source flag storage. */

/* Legacy compatibility accessor: original target-slot storage.
 * The recovered extension-backed getter is below. */

void enters_the_battlefield_with_counters_fn(int player, int card, event_t event, counter_t type,
											 int (*fn)(int player, int card))
{
	if( (event == EVENT_CAST_SPELL || event == EVENT_ENTERING_THE_BATTLEFIELD_AS_CLONE) && affect_me(player, card) &&
		! check_special_flags2(player, card, SF2_FACE_DOWN_DUE_TO_MANIFEST) && !is_humiliated(player, card, AL_STATIC)
	  ){
		++hack_silent_counters;
		add_counters(player, card, player, card, type, fn(player, card));
		--hack_silent_counters;
	}
}

int count_basic_lands(int player, int subtype){

	int result = 0;
	int i;
	for(i=0; i<2; i++){
		if( player == 2 || i == player ){
			int count = 0;
			while( count < active_cards_count[i] ){
				   if( in_play(i, count) && is_basic_land(i, count) && (subtype < 0 || has_subtype(i, count, subtype)) ){
					   result++;
				   }
				   count++;
			}
		}
	}

	return result;
}

int lobotomy_effect(int player, int t_player, int csvid, int max, int flags){
	// flags & 1 --> Must find all copies of the CSVID
	// flags & 2 --> Do not shuffle at the end of the effect
	// flags & 4 --> Report only the card exiled from hand

	test_definition_t this_test;
	new_default_test_definition(&this_test, 0, "");
	this_test.id = csvid;
	this_test.no_shuffle = 1;

	int result = 0;
	int exiled_from_hand = 0;
	int hgl = 0;

	while (hgl < 3){
		if (ai_is_speculating != 1){
			if( is_id_in_hand(t_player, csvid) )
				scnprintf(this_test.message, 100, "Hand: Select a card named %s to exile.", cards_ptr[csvid]->full_name);
			else
				scnprintf(this_test.message, 100, "Here is %s's hand.", opponent_name);
		}
		if( !hand_count[t_player] ){
			hgl++;
		}
		else{
			while( hand_count[t_player] > 0 && (max < 0 || result < max) ){
				if( new_global_tutor(player, t_player, TUTOR_FROM_HAND, TUTOR_RFG, 0, AI_FIRST_FOUND, &this_test) > -1 ){
					exiled_from_hand++;
					result++;
					if( !hand_count[t_player] || !is_id_in_hand(t_player, csvid) ){
						hgl++;
						break;
					}
				}
				else if( !(flags & 1) || !is_id_in_hand(t_player, csvid) ){
					hgl++;
					break;
				}
			}
		}

		if (ai_is_speculating != 1){
			scnprintf(this_test.message, 100, "Graveyard: Select a card named %s to exile.", cards_ptr[csvid]->full_name);
		}
		int gy_count = new_special_count_grave(t_player, &this_test);
		if( gy_count == 0 ){
			hgl++;
		}
		else{
			while( new_special_count_grave(t_player, &this_test) > 0 && (max < 0 || result < max) ){
				if( new_global_tutor(player, t_player, TUTOR_FROM_GRAVE, TUTOR_RFG, (flags & LOBOTOMY_MUST_FIND_ALL_COPIES) ? 1 : 0,
									AI_FIRST_FOUND, &this_test) > -1 )
				{
					result++;
					if( new_special_count_grave(t_player, &this_test) == 0 || !new_special_count_grave(t_player, &this_test) ){
						hgl++;
						break;
					}
				}
				else if( !(flags & 1) || !new_special_count_grave(t_player, &this_test) ){
					hgl++;
					break;
				}
			}
		}

		if (ai_is_speculating != 1){
			if( special_count_zone(t_player, deck_ptr[t_player], &this_test) )
				scnprintf(this_test.message, 100, "Library: Select a card named %s to exile.", cards_ptr[csvid]->full_name);
			else
				scnprintf(this_test.message, 100, "Here is %s's library.", opponent_name);
		}
		if( deck_ptr[t_player][0] == -1 ){
			hgl++;
		}
		else{
			while( deck_ptr[t_player][0] != -1 && (max < 0 || result < max) ){
				if( new_global_tutor(player, t_player, TUTOR_FROM_DECK, TUTOR_RFG, 0, AI_FIRST_FOUND, &this_test) > -1 ){
					result++;
					if( deck_ptr[t_player][0] == -1 || !special_count_zone(t_player, deck_ptr[t_player], &this_test)){
						hgl++;
						break;
					}
				}
				else if( !(flags & 1) || !special_count_zone(t_player, deck_ptr[t_player], &this_test) ){
					hgl++;
					break;
				}
			}
		}
	}

	/* Shuffle even if the library is now empty - 701.16f If an effect causes a player to shuffle a library containing zero or one cards, abilities that trigger
	 * when a library is shuffled will still trigger. */
	if( !( flags & LOBOTOMY_NO_SHUFFLE) ){
		shuffle(t_player);
	}

	return (flags & LOBOTOMY_REPORT_ONLY_EXILED_FROM_HAND) ? exiled_from_hand : result;
}

void nobody_can_attack_this_turn_and_next_turn(int player, int card, int t_player)
{
  int leg = create_legacy_effect(player, card, effect_nobody_can_attack_until_eot);

  if (leg != -1)
	{
	  alternate_legacy_text(2, player, leg);

	  card_instance_t* legacy = get_card_instance(player, leg);
	  legacy->targets[1].player = t_player;
	  legacy->targets[1].card = 16;
	}
}

int effect_this_dies(int player, int card, event_t event)
{
  /* Local storage:
   * BYTE3(eot_toughness): trigger mode, or 0 if this is already triggering
   * targets[] and all counters: same as source card */

  /* Yixlid Jailer:
   * If an ability triggers when the object that has it is put into a graveyard from anywhere other than the battlefield, such as Krosan Tusker or Narcomoeba,
   * that ability triggers from the graveyard. Yixlid Jailer stops those abilities from triggering at all. This includes abilities that trigger when a card is
   * put into a graveyard "from anywhere," even if that card was on the battlefield. (2021-03-19) */

  if (trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && player == reason_for_trigger_controller && affect_me(player, card) && !(player_bits[player] & PB_GY_ABILITIES_DISABLED))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (event == EVENT_TRIGGER)
		{
		  resolve_trigger_t trigger_mode = instance->eot_toughness3;
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}
	  else if (event == EVENT_RESOLVE_TRIGGER && instance->eot_toughness3)
		{
		  instance->eot_toughness3 = 0;	// prevent reentrance
		  call_card_fn(cards_data[get_internal_card_id_from_csv_id(instance->display_pic_csv_id)].code_pointer,
				   instance, player, card, EVENT_RESOLVE_THIS_DIES_TRIGGER);
//		  kill_card(player, card, KILL_EXILE);
		}
	  else if (event == EVENT_END_TRIGGER)
		kill_card(player, card, KILL_EXILE);
	}
  return 0;
}

static int this_dies_trigger_impl(int player, int card, event_t event, resolve_trigger_t trigger_mode, int who_gets_trigger, int attached, int required_kill_code)
{
  if (event == EVENT_GRAVEYARD_FROM_PLAY)
	{
	  int t_player, t_card;
	  card_instance_t* instance, *t_inst;

	  if (attached)
		{
		  instance = in_play(player, card);

		  if (!instance || instance->damage_target_player < 0 || instance->damage_target_card < 0)
			return 0;

		  t_player = instance->damage_target_player;
		  t_card = instance->damage_target_card;

		  t_inst = in_play(instance->damage_target_player, instance->damage_target_card);

		  if( who_gets_trigger == 3 )
			who_gets_trigger = instance->damage_target_player;
		}
	  else
		{
		  t_player = player;
		  t_card = card;

		  instance = t_inst = in_play(player, card);
		}

	  if (!t_inst || !affect_me(t_player, t_card)
		  || check_special_flags2(t_player, t_card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE)
		  || check_for_death_trigger_removal(t_player, t_card)
		  || is_humiliated(player, card, AL_TRIG))
		return 0;

	  if( required_kill_code != 0 && t_inst->kill_code != required_kill_code )
		return 0;

	  if( required_kill_code == 0 && t_inst->kill_code == KILL_EXILE )
		return 0;

	  int amount = 1;
	  if( is_what(t_player, t_card, TYPE_CREATURE) )
		  amount += card_counts[player][CCOUNTS_TEYSA_KARLOV];
	  while(amount)
		{
		  int legacy;
		  if (player == who_gets_trigger)
			legacy = create_legacy_effect(player, card, effect_this_dies);
		  else
			{
			  ASSERT(who_gets_trigger == 1-player);
			  legacy = create_legacy_effect_for_opponent(player, card, effect_this_dies, -1, -1);
			}

		  if (legacy == -1)
			break;	// no room for another effect card
		  card_instance_t* leg = get_card_instance(who_gets_trigger, legacy);
		  if (get_owner(t_player, t_card) == 0)
			leg->state &= ~STATE_OWNED_BY_OPPONENT;
		  else
			leg->state |= STATE_OWNED_BY_OPPONENT;

		  /* Death callbacks also need last-known flags from the source-owned extension. */
		  *leg->ext = *instance->ext;
		  memcpy(leg->targets, instance->targets, sizeof(instance->targets));
		  leg->number_of_targets = instance->number_of_targets;
		  leg->parent_controller = player;
		  leg->parent_card = card;
		  leg->eot_toughness0 = 1;	// Always show the first alternate text if the text has alternates
		  leg->eot_toughness3 = trigger_mode;

		  // for e.g. Vexing Sphinx
		  leg->special_counters_byte = instance->special_counters_byte;
		  leg->special_counter_type = instance->special_counter_type;
		  leg->counters2 = instance->counters2;
		  leg->counters3 = instance->counters3;
		  leg->counters4 = instance->counters4;
		  leg->counters_byte = instance->counters_byte;
		  leg->counters5 = instance->counters5;
		  leg->counters_m1m1 = instance->counters_m1m1;

		  leg->damage_target_player = instance->damage_target_player;
		  leg->damage_target_card = instance->damage_target_card;

		  // Store last known power/toughness
		  if (is_what(player, card, TYPE_CREATURE))
			{
			  leg->power = get_power(player, card);
			  leg->toughness = get_toughness(player, card);
			}
		  amount--;
		}
	}

  return event == EVENT_RESOLVE_THIS_DIES_TRIGGER;
}

int this_is_sacrificed_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode){
	return this_dies_trigger_impl(player, card, event, trigger_mode, player, 0, KILL_SACRIFICE);
}

int this_is_exiled_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode){
	return this_dies_trigger_impl(player, card, event, trigger_mode, player, 0, KILL_EXILE);
}

int life_total_can_change(int player){
	if( check_battlefield_for_id(player, CARD_ID_PLATINUM_EMPERION) ||
		check_for_id_legacy(player, CARD_ID_TEFERIS_PROTECTION) > -1 )
		return 0;
	return 1;
}

/* Only the flags=1 specialization survives in the release. */
static int how_much_life_can_i_pay_impl(int player, int flags){

	if(!life_total_can_change(player))
		return 0;

	if( (flags & CPL_PAY_LIFE_FOR_SPELLS_OR_ACTIVATED_ABILITY) && check_battlefield_for_id(2, CARD_ID_ANGEL_OF_JUBILATION) )
		return 0;

	return life[player];
}

int how_much_life_can_i_pay(int player){
	return how_much_life_can_i_pay_impl(player, CPL_PAY_LIFE_FOR_SPELLS_OR_ACTIVATED_ABILITY);
}

void dat_ability(int player, int card, event_t event, declare_attackers_trigger_t mode, int skip_store_attackers){
// Declare attack trigger ability  ("When [this] attack..." or "When you attack...")
// When using this for "global" abilities "When you attack with [test]", "skip_store_attackers" should be set and "store_attackers" should be implemented separately
	if( ! skip_store_attackers )
		store_attackers(player, card, event, mode, player, card, NULL);
	int amt;
	if( (amt = resolve_declare_attackers_trigger(player, card, event, mode)) ){
		if( ! (mode & DAT_DONT_REPORT_VALUE)  ){
			if( ! is_what(player, card, TYPE_EFFECT) ){
				get_card_instance(player, card)->info_slot = amt;
			}
			else{
				get_card_instance(player, card)->targets[1].player = amt;
			}
		}
		int amount = 1 + count_cards_by_id(player, CARD_ID_WULFGAR_OF_ICEWIND_DALE);
		while( amount ){
				call_card_function(player, card, EVENT_DAT_ABILITY);
				amount--;
		}
	}

	if( event == EVENT_CLEANUP && ! (mode & DAT_DONT_REPORT_VALUE) ){
		card_instance_t* instance = get_card_instance(player, card);
		instance->info_slot = 0;
	}

}

// Returns the first activation card currently on the stack controlled by player that was activated for {player,card}, or NULL if not found.

// Resets {player,card}'s timestamp to now.
void multi_x_spell(int player, int card, event_t event, int num_x){
  if (event == EVENT_CAST_SPELL && affect_me(player, card)
	  && !played_for_free(player, card) && !is_token(player, card))
	{
		x_value = x_value/num_x;
		set_x_for_x_spells(player, card, event, x_value);
		set_special_flags2(player, card, SF2_X_SPELL);
	}
}

// Uses {player, card}->targets[11].player.
int get_toughness_sum(int player){

	int result = 0;
	int i;
	for(i=0; i<2; i++){
		if( i == player || player == 2 ){
			int count = 0;
			while( count < active_cards_count[i] ){
				   if( in_play(i, count) && is_what(i, count, TYPE_CREATURE) ){
					   result+= get_toughness(i, count);
				   }
				   count++;
			}
		}
	}

	return result;
}

int cast_counter_triggered_ability(int player, int card, int target_pos)
{

  if (stack_size >= 1 ){
	  card_instance_t* instance = get_card_instance(player, card);

	  instance->targets[target_pos] = stack_cards[stack_size - 2];	// struct copy
	  ++instance->number_of_targets;

	  //copy iid & stack_phase to targets[9] for later
	  instance->targets[9].player = stack_phase[stack_size - 2];
	  int iid = get_card_instance(instance->targets[target_pos].player, instance->targets[target_pos].card)->internal_card_id;
	  if (iid == -1)
		iid = get_card_instance(instance->targets[target_pos].player, instance->targets[target_pos].card)->backup_internal_card_id;
	  instance->targets[9].card = iid;

	  ai_modifier += 100;   // This is the smallest for which I could get the AI to cast it (against my fetchland).  Counterspell uses -36.
	  return 1;
	}
  else
	{
	  spell_fizzled = 1;
	  return 0;
	}
}
int validate_counter_triggered_ability(int player, int card, target_definition_t* td, int target_pos)
{
  card_instance_t* instance = get_card_instance(player, card);

  target_definition_t td_default;
  if (!td)
	{
	  counter_triggered_target_definition(player, card, &td_default, 0);
	  td = &td_default;
	}
  int rval = 0;

	  card_instance_t* tgt = get_card_instance(instance->targets[target_pos].player, instance->targets[target_pos].card);

	  if( ((tgt->state & STATE_IS_TRIGGERING))
		  && (cards_data[stack_data[stack_size - 1].internal_card_id].id != 904) )
		rval = 1;

  return rval;
}
static int counter_triggered_ability_legacy(int player, int card, event_t event)
{
  card_instance_t* instance = get_card_instance(player, card);

  if (stack_size > 0)
	{
	  int i;
	  for(i=0; i<=stack_size-1; i++)
		{
		  int p = stack_cards[i].player;
		  int c = stack_cards[i].card;
		  card_instance_t* stack_inst = get_card_instance(p, c);
		  int stack_iid = stack_inst->original_internal_card_id;
		  int stifled_iid = instance->targets[9].card;
		  if (stack_inst->token_status & STATUS_TRIGGER_CARD && stack_iid == stifled_iid && stack_phase[i] == instance->targets[9].player)
			{
				stack_inst->state |= STATE_STIFLED;
				kill_card(player, card, KILL_EXILE);
			}
		}
	}
  if ((event == EVENT_PHASE_CHANGED && current_phase > instance->targets[2].player) || event == EVENT_CAN_SKIP_TURN || stack_size == 0)
		kill_card(player, card, KILL_EXILE);
  return 0;
}

int resolve_counter_triggered_ability(int player, int card, target_definition_t* td /*optional*/, int target_pos)
{
  card_instance_t* instance = get_card_instance(player, card);

  if (validate_counter_triggered_ability(player, card, td, target_pos))
	{
	  int tp = instance->targets[target_pos].player;
	  int tc = instance->targets[target_pos].card;
	  card_instance_t* targ_inst = get_card_instance(tp, tc);
	  targ_inst->state |= STATE_STIFLED;
	  return 1;
	}
  else//if the triggering card left play before this resolves, create a legacy to clean up any trigger cards left by the triggering card
	{
	  int legacy = create_legacy_effect(player, card, &counter_triggered_ability_legacy);
	  card_instance_t* leg = get_card_instance(player, legacy);
	  leg->targets[9] = instance->targets[9];
	  leg->targets[2].player = current_phase;
	  leg->token_status |= STATUS_INVISIBLE_FX;
	  leg->state |= STATE_INVISIBLE | STATE_IN_PLAY;
	  return 1;
	}

  return 0;
}

// Displays msg in the small horizontal window and sleeps for 2 seconds.
static const char* has_only_1_target_and_could_legally_change_target(int who_chooses, int player, int card, int source_player, int source_card)
{
	card_instance_t* eff = get_card_instance(player, card);
	if( eff->number_of_targets == 0 || eff->number_of_targets > 1)
		return "must have only 1 target";
	if( !(call_card_function(player, card, EVENT_CAN_CHANGE_TARGET)) )
		return "this spell cannot change its target";

	return NULL;
}

int deflect_one_target(int player, int card, event_t event, target_definition_t* td /*optional*/){

  target_definition_t td_default;
  if (!td)
	{
		counterspell_target_definition(player, card, &td_default, TYPE_ANY);
		td = &td_default;
		td->extra = target_predicate_extra(has_only_1_target_and_could_legally_change_target);
		td->special |= TARGET_SPECIAL_EXTRA_FUNCTION;
	}

  if( !td->extra && !td->special )
	{
		td->extra = target_predicate_extra(has_only_1_target_and_could_legally_change_target);
		td->special |= TARGET_SPECIAL_EXTRA_FUNCTION;
	}

	card_instance_t *instance = get_card_instance( player, card );

	if (event == EVENT_CAN_CAST ){
		return counterspell(player, card, event, td, 0);
	}

	if(event == EVENT_CAST_SPELL && affect_me(player, card) ){
	//	int p = instance->targets[0].player = stack_cards[stack_size-2].player;
	//	int c = instance->targets[0].card = stack_cards[stack_size-2].card;
		int p = instance->targets[0].player = card_on_stack_controller;
		int c = instance->targets[0].card = card_on_stack;
		instance->number_of_targets = 1;
		if( counterspell_validate(player, card, td, 0) ){
		//	int old_attacking_card_controller = attacking_card_controller;
		//	int old_attacking_card = attacking_card;
		//	attacking_card_controller = player;
		//	attacking_card = card;
		//	set_special_flags2(p, c, SF2_MISDIRECTION);
			dispatch_event_arbitrary_to_one_card(p, c, EVENT_CHANGE_TARGET, p, c, player, card);
		//	call_card_function(p, c, EVENT_CHANGE_TARGET);
		//	attacking_card_controller = old_attacking_card_controller;
		//	attacking_card = old_attacking_card;
		}
		else{
			instance->targets[0].player = -1;
			instance->targets[0].card = -1;
			spell_fizzled = 1;
		}
	}

	if(event == EVENT_RESOLVE_SPELL){
		if( counterspell_validate(player, card, td, 0) ){
			int p = instance->targets[0].player;
			int c = instance->targets[0].card;
			card_instance_t* spell = get_card_instance(p, c);
			spell->targets[0] = instance->targets[1];
			spell->targets[1] = instance->targets[2];	// For select_target_from_either_grave()
			/*if( is_x_spell(instance->targets[0].player, instance->targets[0].card) ){
				if (!is_token(instance->targets[0].player, instance->targets[0].card)){
					set_x_for_x_spells(instance->targets[0].player, instance->targets[0].card, event, get_card_instance(instance->targets[0].player, instance->targets[0].card)->info_slot);
				}
				set_special_flags2(instance->targets[0].player, instance->targets[0].card, SF2_X_SPELL);
				/
				x_value = 0; For avoiding problem with spells like Green Sun's Zenith and creatures with "X" in the casting cost.
				/
			}*/
		}
	}

  return 0;
}

int deflect_multi_targets(int player, int card, event_t event, target_definition_t* td /*optional*/){

  target_definition_t td_default;

  if (!td)
	{
		counterspell_target_definition(player, card, &td_default, TYPE_ANY);	// Consider aura spells
		//	td_spell.extra = (int32_t)has_a_target;		//these spells don't actually require any targets, they just don't do anything if there aren't any
		//	td_spell.special |= TARGET_SPECIAL_EXTRA_FUNCTION;
		td = &td_default;
	}

	card_instance_t *instance = get_card_instance( player, card );

	if ( event == EVENT_CAN_CAST ){
		return counterspell(player, card, event, td, 0);
	}

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		int p = instance->targets[0].player = card_on_stack_controller;
		int c = instance->targets[0].card = card_on_stack;
		instance->number_of_targets = 1;
		if( counterspell_validate(player, card, td, 0) ){
			set_special_flags2(p, c, SF2_REDIRECT);
			card_instance_t* spell = get_card_instance(p, c);
			instance->info_slot = spell->number_of_targets;
			if( instance->info_slot > 10)
				instance->info_slot = 10; //just in case

			int old_attacking_card_controller = attacking_card_controller;
			int old_attacking_card = attacking_card;

			attacking_card_controller = player;
			attacking_card = card;
			call_card_function(p, c, EVENT_CHANGE_TARGET);
			attacking_card_controller = old_attacking_card_controller;
			attacking_card = old_attacking_card;
			remove_special_flags2(p, c, SF2_REDIRECT);
		}
	}

	if(event == EVENT_RESOLVE_SPELL){
		if( counterspell_validate(player, card, td, 0) ){
			int p = instance->targets[0].player;
			int c = instance->targets[0].card;
			card_instance_t *spell = get_card_instance( p, c );
			int i;
			for(i=0;i<instance->info_slot;i++){
				spell->targets[i] = instance->targets[i+1];
				spell->targets[1] = instance->targets[2];	// Explicitly, for select_target_from_either_grave()
			}
			/*if( is_x_spell(instance->targets[0].player, instance->targets[0].card) ){
				if (!is_token(instance->targets[0].player, instance->targets[0].card)){
					set_x_for_x_spells(instance->targets[0].player, instance->targets[0].card, event, get_card_instance(instance->targets[0].player, instance->targets[0].card)->info_slot);
				}
				set_special_flags2(instance->targets[0].player, instance->targets[0].card, SF2_X_SPELL);
				/
				x_value = 0; For avoiding problem with spells like Green Sun's Zenith and creatures with "X" in the casting cost.
				/
			}*/
		}
	}

  return 0;
}

static int extra_combat_legacy(int player, int card, event_t event){

	if( event == EVENT_PHASE_CHANGED && current_phase >= PHASE_MAIN2 && current_turn == player && get_card_instance(player, card)->targets[1].player > 65 ){
		get_card_instance(player, card)->targets[1].player--;
		get_an_additional_combat_phase();
	}
	if( eot_trigger(player, card, event) ){
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}

int extra_combat_effect(int player, int card, event_t event, int untap, test_definition_t *this_test/*optional*/, int can_repeat){
	//Untap = "Untap all creatures you control"; if this_test is set, only untap those creatures that conform to this_test (eg. Godo, Bandit Warlord, or Relentless Assault "Untap all attacking creatures")
	//Can_repeat - set to 0 if card stipulates "if it's the first combat phase of the turn"

	if( untap ){
		if (this_test == NULL){
			test_definition_t default_test;
			default_test_definition(&default_test, TYPE_CREATURE);
			new_manipulate_all(player, card, player, &default_test, ACT_UNTAP);
		}
		else{
			new_manipulate_all(player, card, ANYBODY, this_test, ACT_UNTAP);// ANYBODY for creatures that attacked but are no longer controlled by that player.
		}
	}

	int c, found = 0, legacy = 0;
	for(c=0; c<active_cards_count[player]; c++){
		if( in_play(player, c) && is_what(player, c, TYPE_EFFECT) && get_card_instance(player, c)->info_slot_fn == extra_combat_legacy ){
			found = 1;
			if( can_repeat ){
				get_card_instance(player, c)->targets[1].player++;
				if(current_phase == PHASE_MAIN2 && get_card_instance(player, c)->targets[1].player > 65){
					get_card_instance(player, c)->targets[1].player--;
					get_an_additional_combat_phase();
				}
			}
		}
	}

	if(!found){
		legacy = create_legacy_effect(player, card, &extra_combat_legacy);
		set_legacy_image(player, CARD_ID_RELENTLESS_ASSAULT, legacy);
		card_instance_t *inst = get_card_instance(player, legacy);
		inst->targets[1].player = 66;
		inst->targets[1].card = get_id(player, card);
		// add_status(player, legacy, STATUS_INVISIBLE_FX);
		if( current_phase == PHASE_MAIN2 ){
				inst->targets[1].player--;
				get_an_additional_combat_phase();
		}
	}

	return legacy;
}

int create_card_name_legacy_unattached(int player, int card, int id){
	int legacy_card = create_legacy_effect_exe(player, card, LEGACY_EFFECT_ASWAN, -1, -1 );
	card_instance_t *legacy = get_card_instance(player, legacy_card);
	legacy->info_slot = -id - 1;
	return legacy_card;
}

int effect_put_into_a_graveyard_this_way(int player, int card, event_t event)
{
  card_instance_t* instance = get_card_instance(player, card);

  if (event == EVENT_GRAVEYARD_FROM_PLAY)
	{
	  if (affect_me(instance->damage_target_player, instance->damage_target_card))	// detach, so this isn't immediately buried
		instance->damage_target_player = instance->damage_target_card = -1;
	}

  if (event == EVENT_STATIC_EFFECTS
	  || (trigger_condition == TRIGGER_LEAVE_PLAY
		  && affect_me(player, card) && reason_for_trigger_controller == player
		  && trigger_cause_controller == instance->targets[0].player && trigger_cause == instance->targets[0].card))
	{
	  if (instance->targets[0].player < 0 || instance->targets[0].card < 0 || instance->targets[3].player == 42)
		{
		  kill_card(player, card, KILL_EXILE);
		  return 0;
		}

	  // May need to hack put_on_top_of_deck(), oubliette_helper_5(), and bounce_permanent() to clear STATUS_DYING and/or kill_code before triggering.
	  card_instance_t* aff = get_card_instance(instance->targets[0].player, instance->targets[0].card);
	  if (!(aff->token_status & STATUS_DYING)
		  || (aff->kill_code != KILL_DESTROY && aff->kill_code != KILL_BURY))
		{
		  kill_card(player, card, KILL_EXILE);
		  return 0;
		}

	  if (event == EVENT_TRIGGER)
		return RESOLVE_TRIGGER_MANDATORY;

	  if (event == EVENT_RESOLVE_TRIGGER)
		{
		  if(check_for_death_trigger_removal(instance->targets[0].player, instance->targets[0].card))
			  return 0;
		  instance->targets[3].player = 42;
		  return 1;
		}
	}

  if (event == EVENT_PHASE_CHANGED || event == EVENT_CLEANUP)
	kill_card(player, card, KILL_EXILE);

  return 0;
}

/* Must set replace_milled as the very last thing after this returns true if anything is done with the card.  If test is NULL, then it defaults to all cards.
 * Only needs to be called (and thus test only needs to be set) if xtrigger_condition() == XTRIGGER_REPLACE_MILL. */

/* Must set replace_milled as the very last thing after this returns true if anything is done with the card.  If test is NULL, then it defaults to all cards.
 * Only needs to be called (and thus test only needs to be set) if xtrigger_condition() == XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY. */

/* A front end to XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY.  trigger_cause_controller (whose graveyard), trigger_cause (iid of card), gy_from_anywhere_pos
 * (tentative position), and gy_from_anywhere_source (canonical graveyard_source[][] value) are all still valid.  Only needs to be called (and thus test only
 * needs to be set) if xtrigger_condition() == XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY. */
int when_a_card_is_put_into_graveyard_from_anywhere_but_library_do_something(int player, int card, int event, int t_player, resolve_trigger_t trigger_mode, test_definition_t* test /*optional*/)
{
  enable_xtrigger_flags |= ENABLE_XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY;

  if (xtrigger_condition() == XTRIGGER_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY && affect_me(player, card) && reason_for_trigger_controller == player
	  && (trigger_cause_controller == t_player || t_player == ANYBODY) && !(is_humiliated(player, card, AL_STATIC)
	  && (!is_this_dying(trigger_cause_controller, trigger_cause) || !check_for_death_trigger_removal(trigger_cause_controller, trigger_cause)))
	  && (!test || new_make_test(trigger_cause_controller, trigger_cause, -1, test)))
	{
	  if (event == EVENT_TRIGGER)
		{
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}
	  if (event == EVENT_RESOLVE_TRIGGER)
		return 1;
	}

  return 0;
}

/* A fairly common case.  If test is NULL, then it defaults to all non-token cards.  Only needs to be called (and thus test only needs to be set) during
 * EVENT_GRAVEYARD_FROM_PLAY, XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY, and XTRIGGER_REPLACE_MILL. */

int can_play_iid(int player, int event, int iid){
	if( can_legally_play_iid(player, iid) && has_mana_to_cast_iid(player, event, iid) )
		return 1;
	return 0;
}

void cannot_attack_alone(int player, int card, event_t event){
  if (event == EVENT_ATTACK_LEGALITY && affect_me(player, card))
	{
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_CREATURE);
	  td.allowed_controller = player;
	  td.preferred_controller = player;
	  td.illegal_abilities = 0;
	  td.required_state = TARGET_STATE_ATTACKING;

	  if (!can_target(&td))
		event_result = 1;
	}
}

void cannot_block_alone(int player, int card, event_t event){
  if ( event == EVENT_BLOCK_LEGALITY && affect_me(player, card))
	{
	  target_definition_t td;
	  default_target_definition(player, card, &td, TYPE_CREATURE);
	  td.allowed_controller = player;
	  td.preferred_controller = player;
	  td.illegal_abilities = 0;
	  td.required_state = TARGET_STATE_BLOCKING;

	  if (!can_target(&td))
		event_result = 1;
	}
}

int life_total_can_change(int player);

int nightveil_specter_like_ability(int player, int card, event_t event, unsigned int flags, unsigned int cards_to_exile, unsigned int csvid_to_display){

	int exby_flags = (flags & NSLA_MUST_PAY_MANACOST_OF_EXILED_CARDS) ? EXBY_TEST_HAS_MANA_TO_CAST : 0;

	int ddbm_flags = (flags & NSLA_EXILE_ONLY_WITH_COMBAT_DAMAGE) ? DDBM_MUST_BE_COMBAT_DAMAGE : 0;
	ddbm_flags |= (flags & NSLA_EXILE_ONLY_WHEN_DAMAGING_PLAYER) ? DDBM_MUST_DAMAGE_PLAYER : 0;

	if( damage_dealt_by_me(player, card, event, ddbm_flags) ){
		int t_player = 1-player;
		if( flags & NSLA_EXILE_FROM_PLAYERS_DECK ){
			t_player = player;
		}
		unsigned int count = 0;
		while( count < cards_to_exile && deck_ptr[t_player][0] != -1){
				exiledby_remember(player, card, t_player, deck_ptr[t_player][0], NULL, NULL);
				rfg_card_in_deck(t_player, 0);
				count++;
		}
	}

  if (event == EVENT_CAN_ACTIVATE)
	{
	  int can_cast = (int)exiledby_choose(player, card, csvid_to_display, EXBY_CAN_CAST|EXBY_TEST_CAN_CAST|exby_flags, event, NULL, 1);
	  if (IS_AI(player) || can_cast)
		return can_cast;
	  else
		return 1;	// human can always list which cards have been exiled
	}

  if (event == EVENT_ACTIVATE)
	{
	  if (!IS_AI(player))
		{
		  int can_cast = (int)exiledby_choose(player, card, csvid_to_display, EXBY_CAN_CAST|EXBY_TEST_CAN_CAST|exby_flags, event, NULL, 1);
		  if (DIALOG(player, card, event, DLG_NO_STORAGE, DLG_NO_CANCEL,
					 "Show exiled cards", 1, 1,
					 "Play an exiled card", can_cast, 1) == 1)
			{
			  exiledby_choose(player, card, csvid_to_display, EXBY_CHOOSE, 0, NULL, 1);
			  cancel = 1;
			  return 0;
			}
		}

	  intptr_t rval = exiledby_choose(player, card, csvid_to_display, EXBY_CHOOSE|EXBY_TEST_CAN_CAST|exby_flags, event, NULL, 1);
	  int* loc = (int*)rval;
	  if (!loc)
		spell_fizzled = 1;
	  else
		{
			int raw = *loc;
			int t_player = *loc & 0x80000000 ? 1 : 0;
			int iid = *loc & ~0x80000000;
			int csvid = cards_data[iid].id;
			*loc = -1;
			if( (exby_flags & EXBY_TEST_HAS_MANA_TO_CAST) ){
				charge_mana_from_id(player, -1, event, csvid);
			}
			if( cancel != 1 && play_card_in_exile_for_free(player, t_player, csvid) != -1){
				cant_be_responded_to = 1;	// response to the spell allowed by put_card_on_stack(), but none for this activation
			}
			else{
				*loc = raw;
				cancel = 1;
			}
		}
	}

	if( (flags & NSLA_REMOVE_STORED_CARDS_AT_EOT) && event == EVENT_CLEANUP ){
		int id = exiledby_detach(player, card);
		exiledby_destroy_detached(player, id);
	}

	return 0;
}

int card_drawn_trigger(int player, int card, event_t event, int who_draws, resolve_trigger_t trigger_mode)
{
  if (trigger_condition == TRIGGER_CARD_DRAWN && affect_me(player, card) && reason_for_trigger_controller == player
	  && (trigger_cause_controller == who_draws || who_draws == ANYBODY)
	  && in_play(player, card) && !(is_humiliated(player, card, AL_TRIG)))
	{
	  if (event == EVENT_TRIGGER)
		{
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}

	  if (event == EVENT_RESOLVE_TRIGGER)
		return 1;
	}

  return 0;
}

int beginning_of_phase(int player, int card, event_t event, int aff_player, int aff_card, int phase){
	card_instance_t* instance = get_card_instance(player, card);

	if (event == EVENT_PHASE_CHANGED && current_phase == phase && /*instance->info_slot == 0*/instance->eot_toughness == 0 && in_play(player, card)){
		if( (aff_player == ANYBODY || current_turn == aff_player) && (aff_card == -1 || aff_card == card) ){
			// instance->info_slot = 1;	// prevent being asked multiple times
			instance->eot_toughness = 1;	// prevent being asked multiple times
			return 1;
		}
	}

	if(event == EVENT_PHASE_CHANGED && current_phase != phase){
		// instance->info_slot = 0;
		instance->eot_toughness = 0;
	}

	return 0;
}

int beginning_of_combat(int player, int card, event_t event, int aff_player){
	if( event == EVENT_CHANGE_TYPE && (current_turn == aff_player || aff_player == ANYBODY) && !(player_has_legal_attacker(current_turn)) && !is_humiliated(player, card, AL_TRIG) )	//any_can_attack
		event_flags |= EA_FORCE_ATTACK;

	if( event == EVENT_MUST_ATTACK && !is_humiliated(player, card, AL_TRIG) && (current_turn == aff_player || aff_player == ANYBODY) ){
		return 1;
	}
	return 0;
}

void permanents_enters_battlefield_tapped(int player, int card, event_t event, int t_player, int type, test_definition_t *test){
	/* If this changes the events it looks at, please grep for its uses - at least one card filters by the same events
	 * so it doesn't construct a test_definition_t every single time its function is called. */
	if( (event == EVENT_CAST_SPELL || event == EVENT_ENTERING_THE_BATTLEFIELD_AS_CLONE) && ! affect_me(player, card) ){
		if( is_what(player, card, TYPE_EFFECT) || (in_play(player, card) && ! (is_humiliated(player, card, AL_TRIG))) ){
			if( affected_card_controller == t_player || t_player == ANYBODY ){
				if( (type && is_what(affected_card_controller, affected_card, type)) ||
					(test != NULL && new_make_test_in_play(affected_card_controller, affected_card, -1, test))
				  ){
					if( ! check_state(affected_card_controller, affected_card, STATE_TAPPED) ){
						add_state(affected_card_controller, affected_card, STATE_TAPPED);
						if( spell_fizzled == 1 ){
							remove_state(affected_card_controller, affected_card, STATE_TAPPED);
						}
					}
				}
			}
		}
	}
}

void popup(const char* title, const char* fmt, ...)
{
  char buf[8000];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, 8000, fmt, args);
  va_end(args);

  if (duel_host_is_headless()) {
    fprintf(stderr, "DUEL_ENGINE_ERROR: %s: %s\n", title, buf);
    fflush(stderr);
    abort();
  }MessageBox(0, buf, title, MB_ICONERROR|MB_TASKMODAL);
}

int deflect_one_target(int player, int card, event_t event, target_definition_t *td);
int deflect_multi_targets(int player, int card, event_t event, target_definition_t *td);

int recycling_land(int player, int card, event_t event, int recycling_type, int cless, int black, int blue, int green, int red, int white){

	char msg[100] = "Select a card.";
	test_definition_t this_test;
	new_default_test_definition(&this_test, recycling_type, msg);

	card_instance_t *instance = get_card_instance( player, card );

	if( event == EVENT_ACTIVATE ){
		int choice = 0;
		int ai_choice = 0;
		if( ! paying_mana() && has_mana_for_activated_ability(player, card, cless+1, black, blue, green, red, white) &&
			count_graveyard_by_type(player, recycling_type) > 0
		  ){
			ai_choice = 1;
		}

		if( ai_choice == 1){
			choice = do_dialog(player, player, card, -1, -1, " Add 1\n Recycle\n Cancel", ai_choice);
		}

		if( choice == 0){
			return mana_producer(player, card, event);
		}

		else if( choice == 1 ){
				tap_card(player, card);
				if( charge_mana_for_activated_ability(player, card, cless, black, blue, green, red, white) ){
					if( select_target_from_grave_source(player, card, player, 0, AI_MAX_VALUE, &this_test, 0) != -1 ){
						instance->info_slot = 1;
					}
					else{
						untap_card_no_event(player, card);
						spell_fizzled = 1;
					}
				}
				else{
					untap_card_no_event(player, card);
				}
		}

		else{
			spell_fizzled = 1;
		}
	}
	else if( event == EVENT_RESOLVE_ACTIVATION ){
			if( instance->info_slot > 0 ){
				int selected = validate_target_from_grave_source(player, card, player, 0);
				if( selected != -1 ){
					from_graveyard_to_deck(player, selected, 1);
				}
				card_instance_t *parent = get_card_instance( instance->parent_controller, instance->parent_card );
				parent->info_slot = 0;
			}
	}
	else{
		return mana_producer(player, card, event);
	}

	return 0;
}

int card_fake_card(int player, int card, event_t event){


	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAN_ACTIVATE ){
		return 1;
	}
	else if( event == EVENT_RESOLVE_ACTIVATION ){
			 life[player] = get_color(player, instance->parent_card);
	}

	return 0;
}

int insurrection_effect(int player, int card){

	manipulate_all(player, card, player, TYPE_CREATURE, 0, 0, 0, 0, 0, 0, 0, -1, 0, ACT_UNTAP);
	pump_subtype_until_eot(player, card, player, -1, 0, 0, 0, SP_KEYWORD_HASTE);

	int count = active_cards_count[1-player]-1;
	int result = 0;
	while( count > -1 ){
			if( in_play(1-player, count) && is_what(1-player, count, TYPE_CREATURE) ){
				effect_act_of_treason(player, card, 1-player, count);
				result++;
			}
			count--;
	}
	return result;
}

static int default_tutor3(int player, int card){
	return 1;
}

int pattern_of_rebirth_tutor (int player){
	return tutor(player, TYPE_CREATURE, &default_tutor3, TUTOR_PLAY );
}

static int is_karoo(int csvid){

	switch( csvid ){
			case (CARD_ID_AZORIUS_CHANCERY):
			case (CARD_ID_BOROS_GARRISON):
			case (CARD_ID_DIMIR_AQUEDUCT):
			case (CARD_ID_GOLGARI_ROT_FARM):
			case (CARD_ID_GRUUL_TURF):
			case (CARD_ID_IZZET_BOILERWORKS):
			case (CARD_ID_NOGGLE_BRIDGEBREAKER):
			case (CARD_ID_ORZHOV_BASILICA):
			case (CARD_ID_RAKDOS_CARNARIUM):
			case (CARD_ID_SELESNYA_SANCTUARY):
			case (CARD_ID_SIMIC_GROWTH_CHAMBER):
				return 1;
				break;
			default:
				return 0;
	}
}

static const char* is_not_karoo(int who_chooses, int player, int card, int unused_source_player, int unused_source_card){
	if( ! is_karoo(get_id(player, card)) ){
		return NULL;
	}
	return "AI helper function";
}

void multi_x_spell(int player, int card, event_t event, int num_x);

int karoo(int player, int card, event_t event, int color1, int color2, int ai_card){
	/*
	if (player == AI && !PERSON_IN_SEAT_1){
		if (event == EVENT_CHANGE_TYPE && affect_me(player, card)){
			event_result = get_internal_card_id_from_csv_id(ai_card);
		}
		return 0;
	}
	*/
	if( !(is_humiliated(player, card, AL_TRIG)) )
		comes_into_play_tapped(player, card, event);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) && !(is_humiliated(player, card, AL_TRIG))){
		if( ! IS_AI(player) )
			return 0;
		int mod = -15;
		target_definition_t td;
		base_target_definition(player, card, &td, TYPE_LAND);
		td.allowed_controller = player;
		td.preferred_controller = player;
		td.allow_cancel = 0;
    td.extra = target_predicate_extra(is_not_karoo);
    td.special = TARGET_SPECIAL_EXTRA_FUNCTION;

		if( can_target(&td) ){
			mod = 24;
		}
		td.required_state = TARGET_STATE_TAPPED;
		if( can_target(&td) ){
			mod = 48;
		}
		ai_modifier += mod;
	}

	etb_ability(player, card, event, RESOLVE_TRIGGER_MANDATORY);

	if( event == EVENT_ETB_ABILITY && !(is_humiliated(player, card, AL_TRIG))){
		target_definition_t td;
		base_target_definition(player, card, &td, TYPE_LAND);
		td.allowed_controller = player;
		td.preferred_controller = player;
		td.allow_cancel = 0;
		td.illegal_abilities = 0;

		card_instance_t* instance = get_card_instance(player, card);

		if( can_target(&td) ){
			if (IS_AI(player) && !duel_host_scripted_input())
      {
        td.extra = target_predicate_extra(is_not_karoo);
        td.special = TARGET_SPECIAL_EXTRA_FUNCTION;
			}
			if( new_pick_target(&td, "Choose a land to bounce", 0, GS_LITERAL_PROMPT) ){
				bounce_permanent(player, instance->targets[0].card);
			}
			if( instance->number_of_targets == 0 ){
				base_target_definition(player, card, &td, TYPE_LAND);
				td.allowed_controller = player;
				td.preferred_controller = player;
				td.allow_cancel = 0;
				td.illegal_abilities = 0;
				if( new_pick_target(&td, "Choose a land to bounce", 0, GS_LITERAL_PROMPT) ){
					bounce_permanent(player, instance->targets[0].card);
				}
			}
			instance->number_of_targets = 0;
		}
	}

	return two_mana_land(player, card, event, color1, color2);
}

void play_land_sound_effect(int player, int card){
	card_data_t* cd = get_card_data(player, card);
	play_land_sound_effect_force_color(player, card, cd->color);
}

void play_land_sound_effect_force_color(int player, int card, int colors){
	if (!is_what(player, card, TYPE_LAND)){
		// For e.g. Magus of the Coffers and other cards call lands' functions
		return;
	}

	colors &= COLOR_TEST_ANY_COLORED;	// so e.g. COLOR_TEST_WHITE below also includes COLOR_TEST_WHITE|COLOR_TEST_COLORLESS, for Karoo; and COLOR_TEST_ARTIFACT is treated like COLOR_TEST_COLORLESS.

	wav_t wav1 = -1, wav2 = -1;
	switch (colors){
		// colorless
		case 0:					wav1 = WAV_GREY;	break;

		// one color
		case COLOR_TEST_BLACK:	wav1 = WAV_BLACK;	break;
		case COLOR_TEST_BLUE:	wav1 = WAV_BLUE;	break;
		case COLOR_TEST_GREEN:	wav1 = WAV_GREEN;	break;
		case COLOR_TEST_RED:	wav1 = WAV_RED;		break;
		case COLOR_TEST_WHITE:	wav1 = WAV_WHITE;	break;

		// two colors
		case COLOR_TEST_WHITE|COLOR_TEST_BLUE:	wav1 = WAV_WHITEBLUE;	break;
		case COLOR_TEST_BLUE|COLOR_TEST_BLACK:	wav1 = WAV_BLUEBLACK;	break;
		case COLOR_TEST_BLACK|COLOR_TEST_RED:	wav1 = WAV_BLACKRED;	break;
		case COLOR_TEST_RED|COLOR_TEST_GREEN:	wav1 = WAV_REDGREEN;	break;
		case COLOR_TEST_GREEN|COLOR_TEST_WHITE:	wav1 = WAV_GREENWHITE;	break;

		case COLOR_TEST_WHITE|COLOR_TEST_BLACK:	wav1 = WAV_WHITEBLACK;	break;
		case COLOR_TEST_BLACK|COLOR_TEST_GREEN:	wav1 = WAV_BLACKGREEN;	break;
		case COLOR_TEST_GREEN|COLOR_TEST_BLUE:	wav1 = WAV_GREENBLUE;	break;
		case COLOR_TEST_BLUE|COLOR_TEST_RED:	wav1 = WAV_BLUERED;		break;
		case COLOR_TEST_RED|COLOR_TEST_WHITE:	wav1 = WAV_REDWHITE;	break;

		// three colors - bit of a hack
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_WHITE|COLOR_TEST_BLUE):	wav1 = WAV_RED;		wav2 = WAV_BLACKGREEN;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_BLUE|COLOR_TEST_BLACK):	wav1 = WAV_GREEN;	wav2 = WAV_REDWHITE;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_BLACK|COLOR_TEST_RED):	wav1 = WAV_WHITE;	wav2 = WAV_GREENBLUE;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_RED|COLOR_TEST_GREEN):	wav1 = WAV_BLUE;	wav2 = WAV_WHITEBLACK;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_GREEN|COLOR_TEST_WHITE):	wav1 = WAV_BLACK;	wav2 = WAV_BLUERED;		break;

		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_WHITE|COLOR_TEST_BLACK):	wav1 = WAV_BLUE;	wav2 = WAV_REDGREEN;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_BLACK|COLOR_TEST_GREEN):	wav1 = WAV_RED;		wav2 = WAV_WHITEBLUE;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_GREEN|COLOR_TEST_BLUE):	wav1 = WAV_WHITE;	wav2 = WAV_BLACKRED;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_BLUE|COLOR_TEST_RED):	wav1 = WAV_BLACK;	wav2 = WAV_GREENWHITE;	break;
		case COLOR_TEST_ANY_COLORED & ~(COLOR_TEST_RED|COLOR_TEST_WHITE):	wav1 = WAV_GREEN;	wav2 = WAV_BLUEBLACK;	break;


		// four colors - slightly less of a hack.
		// (While there aren't any naturally four-color lands that I know of, these can still be played by Reflecting Pool, Exotic Orchard, etc.)
		case COLOR_TEST_ANY_COLORED & ~COLOR_TEST_BLACK:	wav1 = WAV_REDGREEN;	wav2 = WAV_WHITEBLUE;	break;
		case COLOR_TEST_ANY_COLORED & ~COLOR_TEST_BLUE:		wav1 = WAV_BLACKRED;	wav2 = WAV_GREENWHITE;	break;
		case COLOR_TEST_ANY_COLORED & ~COLOR_TEST_GREEN:	wav1 = WAV_WHITEBLUE;	wav2 = WAV_BLACKRED;	break;
		case COLOR_TEST_ANY_COLORED & ~COLOR_TEST_RED:		wav1 = WAV_GREENWHITE;	wav2 = WAV_BLUEBLACK;	break;
		case COLOR_TEST_ANY_COLORED & ~COLOR_TEST_WHITE:	wav1 = WAV_BLUEBLACK;	wav2 = WAV_REDGREEN;	break;

		// five colors - going with gembazar, even though City of Brass is silent.  (It's better than polkamix?)
		case COLOR_TEST_ANY_COLORED:			wav1 = WAV_GEMBAZAR;	break;
	}

	if (wav1 != (wav_t)-1){
		play_sound_effect(wav1);
	}
	if (wav2 != (wav_t)-1){
		play_sound_effect(wav2);
	}
}


void for_each_creature_damaged_by_me(int player, int card, event_t event, int flags,
                                     void (*fn)(intptr_t, intptr_t, int, int), intptr_t arg1, intptr_t arg2)
{
  card_instance_t *instance = get_card_instance(player, card);
  if (event == EVENT_DEAL_DAMAGE)
  {
    card_instance_t *dmg = get_card_instance(affected_card_controller, affected_card);
    if (dmg->internal_card_id == damage_card && dmg->damage_source_player == player &&
        (dmg->damage_source_card == card ||
         is_multiblocker_card_copying(player, dmg->damage_source_card, player, card)))
    {
      if (dmg->info_slot > 0 ||
          get_card_instance(dmg->damage_source_player, dmg->damage_source_card)
                  ->targets[16]
                  .player > 0)
      {
        if (dmg->damage_target_card > -1)
        {
          int good = 1;
          if ((flags & DDBM_MUST_BE_COMBAT_DAMAGE) &&
              !(dmg->token_status & (STATUS_COMBAT_DAMAGE | STATUS_FIRST_STRIKE_DAMAGE)))
          {
            good = 0;
          }
          if (good)
          {
            int pos = instance->info_slot;
            if (pos < 10)
            {
              instance->targets[pos].player = dmg->damage_target_player;
              instance->targets[pos].card = dmg->damage_target_card;
              instance->info_slot++;
            }
          }
        }
      }
    }
  }
  if (instance->info_slot > 0 && trigger_condition == TRIGGER_DEAL_DAMAGE &&
      affect_me(player, card) && reason_for_trigger_controller == player)
  {
    if (event == EVENT_TRIGGER)
    {
      event_result |= RESOLVE_TRIGGER_MANDATORY;
    }
    else if (event == EVENT_RESOLVE_TRIGGER)
    {
      int i;
      for (i = 0; i < instance->info_slot; i++)
      {
        if (in_play(instance->targets[i].player, instance->targets[i].card))
        {
          fn(arg1, arg2, instance->targets[i].player, instance->targets[i].card);
        }
      }
      instance->info_slot = 0;
    }
  }
}

void dat_ability(int player, int card, event_t event, declare_attackers_trigger_t mode,
                 int skip_store_attackers);
int dfc_front_to_back(int csvid);
int dfc_back_to_front(int csvid);
int count_basic_lands(int player, int subtype);
int check_for_death_trigger_removal(int player, int card);
int extra_combat_effect(int player, int card, event_t event, int untap,
                        test_definition_t *this_test, int can_repeat);

unsigned int round_down_value(unsigned int orig_value){
	unsigned int amount = orig_value/2;
	if( amount*2 != orig_value ){
		amount = (orig_value-1)/2;
	}
	return amount;
}

unsigned int round_up_value(unsigned int orig_value){
	unsigned int amount = orig_value/2;
	if( amount*2 != orig_value ){
		amount = (orig_value+1)/2;
	}
	return amount;
}

void no_more_than_x_creatures_can_attack(int player, int card, event_t event, int t_player, int max_value){
	if( event == EVENT_ATTACK_LEGALITY ){
		if( affected_card_controller == t_player || t_player == ANYBODY ){
			card_instance_t* aff = get_card_instance(affected_card_controller, affected_card);
			if (aff->state & STATE_ATTACKING){	// Already attacking
				return;
			}

			int num_attacking = 0;
			int c;
			for (c = 0; c < active_cards_count[affected_card_controller]; ++c){
				if ((aff = in_play(affected_card_controller, c)) && is_what(affected_card_controller, c, TYPE_CREATURE) && (aff->state & STATE_ATTACKING)
					&& ++num_attacking >= max_value)
				{
					event_result = 1;
					break;
				}
			}
		}
	}
}

void no_more_than_x_creatures_can_block(int player, int card, event_t event, int t_player, int max_value){
	if( current_turn != t_player || t_player == ANYBODY ){
		card_instance_t* aff = get_card_instance(affected_card_controller, affected_card);
		if (aff->state & STATE_BLOCKING){	// Already blocking
			return;
		}

		int num_blockers = 0;
		int c;
		for (c = 0; c < active_cards_count[affected_card_controller]; ++c){
			if ((aff = in_play(affected_card_controller, c)) && (aff->state & STATE_BLOCKING) && ++num_blockers >= max_value){
				event_result = 1;
				break;
			}
		}
	}
}

int choose_a_color_and_show_legacy(int player, int card, int ai_t_player, int ret_location){
	//	return chosen color
	//	store the legacy in "targets[ret_location].card" if "ret_location" > -1.
	int clr = choose_a_color(player, get_deck_color(player, ai_t_player));
	int legacy = create_card_name_legacy(player, card, CARD_ID_BLACK+(clr-1));
	if( ret_location > -1 ){
		get_card_instance(player, card)->targets[ret_location].card = legacy;
	}
	return clr;
}

static int discard_trigger_delayed_ability(int player, int card, event_t event){
	if( eot_trigger(player, card, event) ){
		card_instance_t *instance = get_card_instance( player, card );
		int p = instance->targets[0].player;
		int csvid = instance->targets[0].card;
		int mode = instance->targets[1].player;
		if( p > -1 && csvid > -1 ){
			int count = count_graveyard(p)-1;
			while( count > -1 ){
					if( cards_data[get_grave(p)[count]].id == csvid ){
						if( mode & 1 ){
							add_card_to_hand(p, get_grave(p)[count]);
							remove_card_from_grave(p, count);
						}
						if( mode & 2 ){
							reanimate_permanent(p, -1, p, count, REANIMATE_PLUS1_PLUS1_COUNTER);
						}
						break;
					}
					count--;
			}
		}
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}

int card_madness_effect(int player, int card, event_t event){
	//Madness ruling changed, so this is no more used.

	int iid = get_card_instance(player, card)->targets[1].card;

	if( event == EVENT_RESOLVE_SPELL ){
		card_instance_t *instance = get_card_instance(player, card);
		instance->targets[1].player = current_phase;
	}

	if( get_card_instance(player, card)->targets[1].player > -1 ){
		card_instance_t *instance = get_card_instance(player, card);

		if( current_phase != instance->targets[1].player ){
			if( iid > -1 ){
				int pos = find_iid_in_rfg(player, iid);
				if( pos > -1 ){
					from_exile_to_graveyard(player, pos);
				}
			}
			kill_card(player, card, KILL_SACRIFICE);
		}

		if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) && reason_for_trigger_controller == player &&
		    instance->targets[2].card != 66 )
		{

			int trig = 0;

			if( ! is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
				trig = 1;
			}


			if( trig == 1 ){
				if( event == EVENT_TRIGGER){
					event_result |= RESOLVE_TRIGGER_MANDATORY;
				}
				else if( event == EVENT_RESOLVE_TRIGGER ){
						if( iid > -1 ){
							int pos = find_iid_in_rfg(player, iid);
							if( pos > -1 ){
								from_exile_to_graveyard(player, pos);
							}
						}
						kill_card(player, card, KILL_SACRIFICE);
				}
			}
		}

		if( event == EVENT_CAN_ACTIVATE ){
			int result = 0;
			if( iid > -1 && instance->targets[2].card != 66 ){
				int fake = add_card_to_hand(player, iid);
				add_state(player, fake, STATE_INVISIBLE);
				hand_count[player]--;
				if( call_card_function(player, fake, EVENT_CAN_PAY_MADNESS_COST) ){
					if( is_what(player, fake, TYPE_PERMANENT) ){
						result = 1;
					}
					else{
						result = call_card_function(player, fake, EVENT_CAN_CAST);
					}
				}
				obliterate_card(player, fake);
			}
			return result;
		}

		if( event == EVENT_ACTIVATE ){
			if( iid > -1 ){
				int fake = add_card_to_hand(player, iid);
				add_state(player, fake, STATE_INVISIBLE);
				hand_count[player]--;
				if( call_card_function(player, fake, EVENT_PAY_MADNESS_COST) ){
					instance->targets[2].card = 66;
					remove_state(player, fake, STATE_INVISIBLE);
					play_card_in_hand_for_free(player, fake);
					cant_be_responded_to = 1;
				}
				else{
					obliterate_card(player, fake);
				}
			}
		}

		if( event == EVENT_RESOLVE_ACTIVATION ){
			kill_card(instance->parent_controller, instance->parent_card, KILL_SACRIFICE);
		}
	}

	return 0;
}

static int madness_steps(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white);

int madness(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white){
	int previous = set_paying_for_spell(1);
	int result = madness_steps(player, card, event, colorless, black, blue, green, red, white);
	set_paying_for_spell(previous);
	return result;
}

static int madness_steps(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white){
	if( event == EVENT_CAN_PAY_MADNESS_COST ){
		// A negative generic cost denotes X, not the card's printed generic price.
		int cless = get_updated_casting_cost(player, card, -1, EVENT_CAN_CAST, MAX(colorless, 0));
		if( has_mana_multi(player, cless, black, blue, green, red, white) ){
			if( is_what(player, card, TYPE_CREATURE | TYPE_ARTIFACT | TYPE_LAND) ){
				return 1;
			}
			if( is_what(player, card, TYPE_ENCHANTMENT) && ! has_subtype(player, card, SUBTYPE_AURA) ){
				return 1;
			}
			return call_card_function(player, card, EVENT_CAN_CAST);
		}
	}

	if( event == EVENT_PAY_MADNESS_COST ){
		int fixed_cost = get_updated_casting_cost(player, card, -1, EVENT_CAN_CAST, MAX(colorless, 0));
		int cless = colorless < 0 && !fixed_cost ? colorless : fixed_cost;
		charge_mana_multi(player, cless, black, blue, green, red, white);
		if( spell_fizzled != 1 && colorless < 0 && fixed_cost > 0 ){
			charge_mana(player, COLOR_ANY, colorless);
		}
		if( spell_fizzled != 1 ){
			if( colorless == -1 ){
				set_x_for_x_spells(player, card, event, x_value);
			}
			set_special_flags3(player, card, SF3_MADNESS_COST_PAID);
			return 1;
		}
	}

	return 0;
}

void discard_card_impl(int player, int card, int player_who_controls_effect, int flags){
  int v2; // ST14_4
  int v3; // ST10_4

  int c;
  if( player != player_who_controls_effect  )
	for (c = 0; c < active_cards_count[player]; ++c)
	  if (in_play(player, c))
		switch (get_id(player, c))
		  {
			case CARD_ID_TAMIYO_COLLECTOR_OF_TALES:
			  if (!(is_humiliated(player, c, AL_STATIC)))
				return;
			  break;
		  }

  v2 = trigger_cause_controller;
  v3 = trigger_cause;
  trigger_cause_controller = player;
  trigger_cause = card;
  byte_786DD4 = 0;
  dispatch_trigger_twice_once_with_each_player_as_reason(
														 player,
														 TRIGGER_DISCARD,
														 str_Draw_a_card,
														 0);
  trigger_cause = v3;
  trigger_cause_controller = v2;
  if (byte_786DD4 != 1)
	{
		//Begin addition
		int csvid = get_id(player, card);
		int quagnoth_flag = 0;
		int madness_flag = 0;
		int falkenrath_gorger_flag = check_battlefield_for_id(player, CARD_ID_FALKENRATH_GORGER);
		if( cards_data[get_card_instance(player, card)->internal_card_id].cc[2] == 11 || csvid == CARD_ID_ICHOR_SLICK ||
			(falkenrath_gorger_flag && has_subtype(player, card, SUBTYPE_VAMPIRE)) )
		{
			/* "Madness - If you discard this card, discard it into exile.
			 * When you do, cast it for its madness cost or put it into your graveyard."
			 * We're just faking it, until some cards with "when THIS is put into exile" appears.
			 */
			enum
			{
				MADNESS_MODE_STANDARD = 1,
				MADNESS_MODE_FALKENRATH_GORGER
			};

			int mode = MADNESS_MODE_STANDARD;
			int options[2] ={	call_card_function(player, card, EVENT_CAN_PAY_MADNESS_COST),
								(falkenrath_gorger_flag && has_subtype(player, card, SUBTYPE_VAMPIRE) &&
								has_mana_to_cast_iid(player, EVENT_CAN_CAST, get_original_internal_card_id(player, card)))
							};
			mode = DIALOG(player, card, EVENT_CAST_SPELL, DLG_NO_STORAGE, DLG_NO_CANCEL, DLG_OMIT_ILLEGAL,
							"Pay Madness cost", options[0], 10,
							"Use Falkenrath Goger's Madness", options[1], 10,
							"Decline", 1, 1);

			if( mode == MADNESS_MODE_STANDARD ){
				if( call_card_function(player, card, EVENT_PAY_MADNESS_COST) ){
					madness_flag = 1;
					play_card_in_hand_madness(player, card);
				}
			}
			if( mode == MADNESS_MODE_FALKENRATH_GORGER ){
				if( charge_mana_from_id(player, -1, EVENT_CAST_SPELL, get_id(player, card)) ){
					madness_flag = 1;
					play_card_in_hand_madness(player, card);
				}
			}
		}
		if( player != player_who_controls_effect ){
			if( check_battlefield_for_id(player, CARD_ID_NEPHALIA_ACADEMY) && !(is_humiliated(player, card, AL_STATIC)) ){
				/* Nephalia Academy
				 * If a spell or ability an opponent controls causes you to discard a card,
				 * you may reveal that card and put it on top of your library instead of putting it anywhere else.*/
				int na_effect = DIALOG(player, card, EVENT_CAST_SPELL, DLG_NO_STORAGE, DLG_NO_CANCEL,
										"Use Nephalia Academy ability", 1, 1,
										"Decline", 1, 1);
				if( na_effect == 1 ){
					reveal_card(player, card, player, card);
					put_on_top_of_deck(player, card);
					return;
				}
			}

			switch( csvid ){
					case CARD_ID_DODECAPOD: //Replacement: it goes directly from hand to play
					{
						add_1_1_counters(player, card, player, card, 2);
						put_into_play(player, card);
					}
					return;

					case CARD_ID_LOXODON_SMITER: //Replacement: it goes directly from hand to play
					case CARD_ID_NULLHIDE_FEROX: //Replacement: it goes directly from hand to play
					case CARD_ID_OBSTINATE_BALOTH: //Replacement: it goes directly from hand to play
					case CARD_ID_WILT_LEAF_LIEGE: //Replacement: it goes directly from hand to play
					{
						put_into_play(player, card);
						return;
					}

					case CARD_ID_GUERRILLA_TACTICS:
					{
						target_definition_t td;
						default_target_definition(player, card, &td, TYPE_CREATURE);
						td.zone = TARGET_ZONE_CREATURE_OR_PLAYER;
						td.allow_cancel = 0;

						card_instance_t *instance = get_card_instance(player, card);

						if( can_target(&td) && pick_target(&td, "TARGET_CREATURE_OR_PLAYER") ){
							damage_creature(instance->targets[0].player, instance->targets[0].card, 4, player, card);
						}
						break;
					}

					case CARD_ID_MANGARAS_BLESSING:
					{
						gain_life(player, 2);
						int legacy = create_legacy_effect(player, card, &discard_trigger_delayed_ability);
						card_instance_t *instance = get_card_instance( player, legacy);
						instance->targets[0].player = player;
						instance->targets[0].card = csvid;
						instance->targets[1].player = 1 ; //Return to hand at eot.
					}
					break;

					case CARD_ID_METROGNOME:
					{
						token_generation_t token;
						default_token_definition(player, card, CARD_ID_GNOME, &token);
						token.qty = 4;
						token.pow = token.tou = 1;
						generate_token(&token);
					}
					break;

					case CARD_ID_PSYCHIC_PURGE:
						lose_life(player_who_controls_effect, 5);
						break;

					case CARD_ID_PURE_INTENTIONS:
					{
						int legacy = create_legacy_effect(player, card, &discard_trigger_delayed_ability);
						card_instance_t *instance = get_card_instance( player, legacy);
						instance->targets[0].player = player;
						instance->targets[0].card = csvid;
						instance->targets[1].player = 1 ; //Return to hand at eot.
					}
					break;

					case CARD_ID_SAND_GOLEM:
					{
						int legacy = create_legacy_effect(player, card, &discard_trigger_delayed_ability);
						card_instance_t *instance = get_card_instance( player, legacy);
						instance->targets[0].player = player;
						instance->targets[0].card = csvid;
						instance->targets[1].player = 2 ; //Return to play with a +1/+1 counter at eot.
					}
					break;

					case CARD_ID_QUAGNOTH:
						quagnoth_flag = 1;
						break;

					default:
						break;
			}
		}
		//End addition

		dispatch_event_to_single_card(player, card, EVENT_DISCARD, 1 - player, -1);
		if( ! madness_flag ){ //If Madness was paid, the card is no more in hand, so callig this block will surely screw things up.
			put_card_in_graveyard(player, card);
			get_card_instance(player, card)->internal_card_id = -1;
			call_sub_437E20_unless_ai_is_speculating();
			play_sound_effect(WAV_DISCARD);
			--hand_count[player];
		}

		//Begin addition
		if( quagnoth_flag ){
			seek_grave_for_id_to_reanimate(player, -1, player, csvid, REANIMATEXTRA_RETURN_TO_HAND2);
		}
		//End addition
	}
}

void discard_card(int player, int card){
	discard_card_impl(player, card, player, 0);
}

void new_discard_card(int player, int card, int player_who_controls_effect, int flags){
	discard_card_impl(player, card, player_who_controls_effect, flags);
}

int pump_until_eot_merge_previous_alt(int player, int card, int t_player, int t_card, int power,
                                      int toughness, int alternate_txt);

static int effect_pump_until_eot(int player, int card, event_t event);
static int pump_ability_until_eot_with_precomputed_sleight_hack_suppress(
    int player, int card, int t_player, int t_card, pump_ability_t *pump);

static int effect_pump_until_eot(int player, int card, event_t event)
{
  if (event == EVENT_POWER || event == EVENT_TOUGHNESS)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  if (affect_me(instance->damage_target_player, instance->damage_target_card))
		event_result += event == EVENT_POWER ? instance->counter_power : instance->counter_toughness;
	}

  if (event == EVENT_CLEANUP)
	kill_card(player, card, KILL_EXILE);

  return 0;
}


int create_legacy_activate_for_opponent(int player, int card, CardFunction func_ptr, int t_player,
                                        int t_card);

void discard(int player, int flags, int player_who_controls_effect)
{
	int random = flags & DISC_RANDOM;
	int optional = flags & DISC_OPTIONAL;
	//  int result; // eax
  card_instance_t *v3; // esi
  card_instance_t *v4; // esi
  const char *v5; // [sp-8h] [bp-4D8h]
  signed int v6; // [sp+4h] [bp-4CCh]
  signed int card; // [sp+8h] [bp-4C8h]
  //  target_t ret_tgt; // [sp+Ch] [bp-4C4h]
  int c; // [sp+4C8h] [bp-8h]
  int v10; // [sp+4CCh] [bp-4h]

  if( player != player_who_controls_effect )
	for (c = 0; c < active_cards_count[player]; ++c)
	  if (in_play(player, c))
		switch (get_id(player, c))
		  {
			case CARD_ID_TAMIYO_COLLECTOR_OF_TALES:
			  if (!(is_humiliated(player, c, AL_STATIC)))
				return;
			  break;
		  }

  //  result = player;
  if (hand_count[player] > 0)
	{
	  if (player != 1
		  || trace_mode & 2
		  || (dword_60A4B0 + hand_count[1] > 0))
		{
		  if ((player && !PERSON_IN_SEAT_1) || ai_is_speculating == 1 || random)
			{
			  v10 = 0;
			  if (trace_mode & 2 && player == 1)
				{
				  receive_network_packet(1, 20);
				  card = dblword_628C10;
				  v10 = dblword_628C10 != -1;
				}
			  else
				{
				  v6 = 0;
				  do
					{
					  card = internal_rand(active_cards_count[player]);
					  v3 = get_card_instance(player, card);
					  if (v3->internal_card_id != -1
						  && !(v3->state & (STATE_INVISIBLE|STATE_IN_PLAY|STATE_CANNOT_TARGET)))
						v10 = 1;
					  if (v10)
						break;
					  ++v6;
					}
				  while (v6 < 999);
				  if (!v10)
					{
					  for (c = 0; active_cards_count[player] > c; ++c)
						{
						  v4 = get_card_instance(player, c);
						  if (v4->internal_card_id != -1
							  && !(v4->state & (STATE_INVISIBLE|STATE_IN_PLAY|STATE_CANNOT_TARGET)))
							{
							  v10 = 1;
							  card = c;
							  break;
							}
						}
					}
				  if (trace_mode & 2 && !player)
					{
					  if (!v10)
						card = -1;
					  dblword_628C10 = card;
					  byte_628C0C = 20;
					  send_network_packet(0, 20);
					}
				}
			}
		  else
			{
				test_definition_t this_test;
				new_default_test_definition(&this_test, TYPE_ANY, "Select a card to discard.");
				this_test.state = STATE_CANNOT_TARGET;
				this_test.state_flag = DOESNT_MATCH;
				if( !optional ){
					card = new_select_a_card(player, player, TUTOR_FROM_HAND, 1, AI_MIN_VALUE, -1, &this_test);
				}
				else{
					card = new_select_a_card(player, player, TUTOR_FROM_HAND, 0, AI_MIN_VALUE, -1, &this_test);
					if(card < 0){
						cancel = 1;
						return;
					}
				}

				/*

			  load_text(0, "PROMPT_DISCARDACARD");
			  C_real_select_target(
								   player,
								   player,
								   player,
								   TARGET_ZONE_HAND,
								   0,
								   0,
								   0,
								   0,
								   0,
								   0,
								   -1,
								   SUB_invalid,
								   -1,
								   -1,
								   0,
								   0,
								   0,
								   (const char *)text_lines,
								   0,
								   &ret_tgt);
			  card = ret_tgt.card;
			  */
			}
		  if (!(trace_mode & 2) && player == 1 && ai_is_speculating != 1)
			{
			  load_text(0, "PROMPT_DISCARDACARD");
			  v5 = text_lines[random ? 1 : 2];
			  do_dialog(1, 1, card, -1, -1, v5, 0);
			}
		  // result = discard_card(player, card);
		  if( flags & DISC_JUST_MARK )
			  get_card_instance(player, card)->state |= STATE_CANNOT_TARGET;
		  else
			  new_discard_card(player, card, player_who_controls_effect, flags);
		}
	}
  //  return result;
}

void new_multidiscard(int player, int quantity, int flags, int player_who_controls_effect){
	if( (flags & DISC_OPTIONAL) && quantity > 1 )
		flags |= DISC_JUST_MARK;
	while( quantity && cancel != 1 ){
		discard(player, flags, player_who_controls_effect);
		quantity--;
	}
	if( flags & DISC_JUST_MARK ){
		if(flags & DISC_OPTIONAL)
			flags &= ~DISC_JUST_MARK;
		int c;
		for(c=0;c<active_cards_count[player];c++){
			card_instance_t* inst;
			if((inst = in_hand(player, c)) && (inst->state & STATE_CANNOT_TARGET)){
				if(cancel != 1){
					new_discard_card(player, c, player_who_controls_effect, flags);
				}
				else{
					inst->state &= ~STATE_CANNOT_TARGET;
				}
			}
		}
	}
}

static int remove_until_upkeep_legacy(int player, int card, event_t event){
	card_instance_t* instance;
	upkeep_trigger_ability(player, card, event, player);
	if (event == EVENT_UPKEEP_TRIGGER_ABILITY && (instance = in_play(player, card)) && (instance->targets[1].player == ANYBODY || instance->targets[1].player == current_turn)){
		if( check_rfg(instance->targets[0].player, cards_data[instance->targets[0].card].id) ){
			int new_card = instance->targets[0].card;
			int card_added = add_card_to_hand(instance->targets[0].player, new_card);
			int good = 1;
			if( is_aura(instance->targets[0].player, card_added) ){
				good = call_card_function(instance->targets[0].player, card_added, EVENT_CAN_CAST);
				if( good ){
					set_special_flags3(instance->targets[0].player, card_added, SF3_IN_PLAY_DIRECTLY);
				}
			}
			if( good ){
				remove_card_from_rfg(instance->targets[0].player, cards_data[instance->targets[0].card].id);
				put_into_play(instance->targets[0].player, card_added);
				if( instance->targets[1].card == 66 ){
					multidiscard(player, get_toughness(instance->targets[0].player, card_added), 0);
				}
			}
			else{
				obliterate_card(instance->targets[0].player, card_added);
			}
		}
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}

void multidiscard(int player, int quantity, int random){
	new_multidiscard(player, quantity, random ? DISC_RANDOM : 0, player);
}

void sp_ability_trigger(int controller_of_trigger, event_t event, int trigger_mode, type_t type,
                        test_definition_t *test, int triggering_player, int triggering_card);
void magecraft_trigger(int controller_of_trigger, event_t event, int trigger_mode, type_t type,
                       test_definition_t *test, int triggering_player, int triggering_card);

void new_discard_all(int player, int player_who_controls_effect){
	int p;
	for (p = 0; p < 2; p++){
		if (p == player || player == 2){
			while (hand_count[p] > 0){
				if (actually_has_a_card_in_hand(p)){
					discard(p, 0, player_who_controls_effect);
				} else {
					if (ai_is_speculating != 1){
						popup("discard_all()", "Couldn't find card in hand for %s player\nhand_count[%d] still %d", p == 0 ? "human" : "ai", p, hand_count[p]);
					}
					hand_count[p] = 0;
				}
			}
		}
	}
}

int can_counter_triggered_ability(int player, int card, event_t event, target_definition_t *td);

void discard_all(int player){
	new_discard_all(player, player);
}

int pump_until_eot(int player, int card, int t_player, int t_card, int power, int toughness){
	int result = create_targetted_legacy_effect(player, card, effect_pump_until_eot, t_player, t_card);
	card_instance_t* effect = get_card_instance(player, result);
	effect->counter_power = power;
	effect->counter_toughness = toughness;
	card_instance_t* targ = in_play(t_player, t_card);
	if( targ ){
		targ->regen_status |= KEYWORD_RECALC_ABILITIES;
		get_abilities(t_player, t_card, EVENT_ABILITIES, -1);
	}
	return result;
}


void new_timestamp(int player, int card)
{
  TENTATIVE_set_timestamps(player, card);	// set_timestamp()
  compact_timestamp_slots();	// compact_timestamps()
}

/* Retained legacy target-layout compatibility body for 0x2693060. */

target_t find_repeat_legacy_effect_alt(int player, int card, int (*func_ptr)(int, int, event_t),
									   int target_player_id, int target_card, int alternate_legacy_text,
									   int whose_control)
{
	int src_player, src_card;
	card_instance_t* srcinst = get_card_instance(player, card);
	if (srcinst->internal_card_id == activation_card){
		src_player = srcinst->parent_controller;
		src_card = srcinst->parent_card;
	} else {
		src_player = player;
		src_card = card;
	}
	card_instance_t* inst;
	target_t t;
	for (t.player = 0; t.player <= 1; ++t.player){
		if(t.player == whose_control || whose_control == ANYBODY){
			for (t.card = 0; t.card < active_cards_count[t.player]; ++t.card){
				if( (inst = in_play(t.player, t.card))
					&& inst->internal_card_id == LEGACY_EFFECT_CUSTOM && inst->info_slot_fn == func_ptr
					&& inst->damage_source_player == src_player && inst->damage_source_card == src_card
					&& inst->damage_target_player == target_player_id && inst->damage_target_card == target_card
					&& (alternate_legacy_text < 0 || (int)inst->eot_toughness == alternate_legacy_text)
				  ){
					new_timestamp(t.player, t.card);
					return t;
				}
			}
		}
	}
	t.player = t.card = -1;
	return t;
}

int attached_leaves_play(int triggering_player, int triggering_card, event_t event,
                         int can_be_suppressed, int can_be_duplicated);
int test_leaves_play(int triggering_player, int triggering_card, event_t event, int controller,
                     test_definition_t *test, int can_be_suppressed, int can_be_duplicated);
int other_leaves_play_mode(int triggering_player, int triggering_card, int t_player, int t_card,
                           event_t event, resolve_trigger_t mode, int can_be_suppressed,
                           int can_be_duplicated);
int attached_leaves_play_mode(int triggering_player, int triggering_card, event_t event,
                              resolve_trigger_t mode, int can_be_suppressed, int can_be_duplicated);
int test_leaves_play_mode(int triggering_player, int triggering_card, event_t event, int controller,
                          resolve_trigger_t mode, test_definition_t *test, int can_be_suppressed,
                          int can_be_duplicated);
int end_the_turn(int player, int card, event_t event);

int
whenever_a_player_sacrifices_a_permanent(int player, int card, event_t event, int who_sacs, type_t typ, resolve_trigger_t mode)
{
  card_instance_t* inst, *aff;
  if (event == EVENT_GRAVEYARD_FROM_PLAY
	  && (affected_card_controller == who_sacs || who_sacs == ANYBODY)
	  && ((aff = in_play(affected_card_controller, affected_card)))
	  && is_what(affected_card_controller, affected_card, typ)
	  && aff->kill_code == KILL_SACRIFICE && !check_special_flags(affected_card_controller, affected_card, SF_KILL_STATE_BASED_ACTION)
	  && (inst = in_play(player, card)) && !(is_humiliated(player, card, AL_TRIG)))
	{
	  if (inst->targets[11].player < 0)
		inst->targets[11].player = 0;
	  ++inst->targets[11].player;
	}

  if (trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && affect_me(player, card) && player == reason_for_trigger_controller
	  && (inst = in_play(player, card)) && inst->targets[11].player > 0)
	{
	  if (event == EVENT_TRIGGER)
		event_result |= mode;
	  else if (event == EVENT_RESOLVE_TRIGGER)
		{
		  if (--inst->targets[11].player > 0)
			inst->state &= ~STATE_PROCESSING;	// trigger again
		  return 1;
		}
	  else if (event == EVENT_END_TRIGGER)
		inst->targets[11].player = 0;
	}

  return 0;
}

static int find_target(card_instance_t* inst, int player, int card)
{
  int i;
  for (i = inst->number_of_targets - 1; i >= 0; --i)
    if (inst->targets[i].card == card && inst->targets[i].player == player)
      break;
  return i;
}

static int fx_permanents_destroyed_this_way_accumulate_condition_lambda(int player, int card)
{
  if (BYTE1(get_card_instance(player, card)->eot_toughness) & 2)	// Already mid-resolution
	return 0;

  if (card == trigger_cause && player == trigger_cause_controller)	// This effect!
	return 0;

  card_instance_t* ins = get_card_instance(player, card);
  if (ins->number_of_targets == 0)	// no targets left in play
	return 1;

  card_instance_t* tgt;
  int i;
  for (i = 0; i < ins->number_of_targets; ++i)
	if ((tgt = in_play(ins->targets[i].player, ins->targets[i].card))	// a target that's still in play
		&& (tgt->token_status & STATUS_DYING)	// and dying
		&& tgt->kill_code == KILL_DESTROY)	// due to destruction
	  return 0;

  return 1;
}

static int fx_permanents_destroyed_this_way_accumulate_triggering(int player, int card, event_t event)
{
  if (trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && affect_me(player, card) && player == reason_for_trigger_controller
	  && fx_permanents_destroyed_this_way_accumulate_condition_lambda(player, card))
	{
	  if (event == EVENT_TRIGGER)
		event_result |= RESOLVE_TRIGGER_MANDATORY;
	  if (event == EVENT_RESOLVE_TRIGGER)
		return 1;
	}
  return 0;
}

/* Call once for each target.  previous_effect should be NULL on the first call, else the return value of the previous call to this function.  When the last
 * target is destroyed (not counting ones that stop being destroyed for whatever reason), then the original card's function will be sent
 * EVENT_RESOLVE_GENERAL_EFFECT, with player/card set to one of the effect cards created.  The number of targets that were destroyed will be in
 * HIWORD(effect->eot_toughness).  The number of those that were controlled by player 0 will be in LOWORD(effect->targets[10].player), and the number that were
 * controlled by player 1 will be in HIWORD(effect->targets[10].player). */

void life_sucking(int player, int card, int amount){
	target_definition_t td;
	default_target_definition(player, card, &td, 0);
	td.zone = TARGET_ZONE_PLAYERS;
	td.allow_cancel = 0;

	int t_player = 1-player;

	if( ! would_validate_arbitrary_target(&td, t_player, -1) ){
		t_player = player;
		if( ! would_validate_arbitrary_target(&td, t_player, -1) ){
			return;
		}
	}

	lose_life(t_player, amount);
	gain_life(player, amount);
}

void display_error_message(const char* msg){
  set_centerwindow_txt(msg);
  Sleep(2000);
  set_centerwindow_txt("");
}

int query(int player, int card, iid_t iid, event_query_t quer);

int you_may_spend_mana_as_though_it_were_mana_of_any_color_to_play_spell(int player, int card, event_t event, int type,
	test_definition_t *test)
{
	// Cards that use this function should have the "flags:activate" set to "1" in "ct_all.csv"

	if( event == EVENT_CAN_ACTIVATE ){
		int i;
		for(i=0; i<active_cards_count[player]; i++){
			if( in_hand(player, i) &&
				((type && is_what(player, i, type)) || (test != NULL && new_make_test_in_play(player, i, -1, test))) )
			{
				int new_cmc = get_updated_casting_cost(player, card, -1, event, get_cmc(player, i));
				if( has_mana(player, COLOR_ANY, new_cmc) ){
					int tr = can_legally_play_card_in_hand(player, i);
					if( tr ){
						if( tr == 99 ){
							return 99;
						}
						if( can_sorcery_be_played(player, event) ||
							(cards_data[get_original_internal_card_id(player, i)].type & (TYPE_INSTANT | TYPE_INTERRUPT)) )
						{
							return 1;
						}
					}
				}
			}
		}
	}

	if( event == EVENT_ACTIVATE ){
		int playable[2][hand_count[player]];
		int pc = 0;

		int i;
		for(i=0; i<active_cards_count[player]; i++){
			if( in_hand(player, i) &&
				((type && is_what(player, i, type)) || (test != NULL && new_make_test_in_play(player, i, -1, test))) )
			{
				int new_cmc = get_updated_casting_cost(player, card, -1, event, get_cmc(player, i));
				if( has_mana(player, COLOR_ANY, new_cmc) ){
					if( can_legally_play_card_in_hand(player, i) ){
						playable[0][pc] = get_card_instance(player, i)->internal_card_id;
						playable[1][pc] = i;
						pc++;
					}
				}
			}
		}

		test_definition_t this_test;
		new_default_test_definition(&this_test, TYPE_ANY, "Select a card to play.");

		int selected = select_card_from_zone(player, player, playable[0], pc, 0, AI_MAX_VALUE, -1, &this_test);
		if( selected != -1 ){
			int new_cmc = get_updated_casting_cost(player, card, -1, event, get_cmc(player, playable[1][selected]));
			if( charge_mana(player, COLOR_ANY, new_cmc) ){
				play_card_in_hand_for_free(player, playable[1][selected]);
				cant_be_responded_to = 1;	// The spell will be respondable to, but this (fake) activation won't
			}
			else{
				spell_fizzled = 1;
				return 0;
			}
		}
		else{
			spell_fizzled = 1;
			return 0;
		}
	}

	return vanguard_card(player, card, event, 7, 20, 11);
}

int effect_this_dies(int player, int card, event_t event);
static int this_dies_trigger_impl(int player, int card, event_t event,
                                       resolve_trigger_t trigger_mode, int who_gets_trigger,
                                       int attached, int required_kill_code);

int is_this_dying(int player, int card){
	//AKA will go into a graveyard from play, this should be checked only during EVENT_GRAVEYARD_FROM_PLAY to be realiable
	if( in_play(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->kill_code >= KILL_BURY && instance->kill_code < KILL_EXILE ){
			if( ! check_special_flags2(player, card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE) ){
				return 1;
			}
		}
	}
	return 0;
}

int leaves_play(int player, int card, event_t event, int can_be_suppressed, int can_be_duplicated){
	if( trigger_condition == TRIGGER_LEAVE_PLAY && (!is_humiliated(player, card, AL_TRIG) || !can_be_suppressed) ){

		if( affect_me(player, card) && trigger_cause_controller == player && trigger_cause == card
			&& reason_for_trigger_controller == player )
		{
			if( is_this_dying(player, card) && (check_for_death_trigger_removal(player, card) || (player_bits[player] & PB_GY_ABILITIES_DISABLED)) && can_be_suppressed )
				return 0;

			if(event == EVENT_TRIGGER){
				if( !can_be_suppressed ){
					int amount = 1;
					if( can_be_duplicated ){
						if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && is_this_dying(trigger_cause_controller, trigger_cause) )
							amount += card_counts[player][CCOUNTS_TEYSA_KARLOV];
					}
					while(amount){
						if( is_what(player, card, TYPE_EFFECT) ){
							dispatch_event_with_attacker_to_one_card(player, card, EVENT_LEAVES_PLAY_ABILITY, -1, -1);
						}
						else{
							call_card_function(player, card, EVENT_LEAVES_PLAY_ABILITY);
						}
						amount--;
					}
					return 0;
				}
				event_result |= RESOLVE_TRIGGER_MANDATORY;
			}
			else if(event == EVENT_RESOLVE_TRIGGER ){
				if( !can_be_suppressed ){
					return 0;
				}
				int amount = 1;
				if( can_be_duplicated ){
					if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && is_this_dying(trigger_cause_controller, trigger_cause) )
						amount += card_counts[player][CCOUNTS_TEYSA_KARLOV];
				}
				int num = amount;
				while(amount){
					if( is_what(player, card, TYPE_EFFECT) ){
						dispatch_event_with_attacker_to_one_card(player, card, EVENT_LEAVES_PLAY_ABILITY, -1, -1);
					}
					else{
						call_card_function(player, card, EVENT_LEAVES_PLAY_ABILITY);
					}
					amount--;
				}
				return num;
			}
		}
	}
	return 0;
}

int this_is_sacrificed_trigger(int player, int card, event_t event, resolve_trigger_t trigger_mode);

int other_leaves_play_mode(int triggering_player, int triggering_card, int t_player, int t_card,
                           event_t event, resolve_trigger_t mode, int can_be_suppressed,
                           int can_be_duplicated)
{
  int result;
  int remaining_triggers;

  if (((((trigger_condition == TRIGGER_LEAVE_PLAY) && (triggering_card == affected_card)) &&
        (triggering_player == affected_card_controller)) &&
       ((trigger_cause == t_card && (trigger_cause_controller == t_player)))) &&
      (reason_for_trigger_controller == triggering_player))
  {
    result = is_humiliated(triggering_player, triggering_card, AL_TRIG);
    if (((result == 0) || (can_be_suppressed == 0)) &&
        ((result = is_this_dying(t_player, t_card),
          result == 0 || ((result = check_for_death_trigger_removal(t_player, t_card),
                          can_be_suppressed == 0 || (result == 0))))))
    {
      if (event == EVENT_TRIGGER)
      {
        if (can_be_suppressed == 0)
        {

          if (((can_be_duplicated == 0) ||
               (result = is_what(trigger_cause_controller, trigger_cause, 2), result == 0)) ||
              (result = is_this_dying(trigger_cause_controller, trigger_cause), result == 0))
          {
            remaining_triggers = 1;
            result = remaining_triggers;
          }
          else
          {
            remaining_triggers = card_counts[triggering_player][CCOUNTS_TEYSA_KARLOV] + 1;
            result = remaining_triggers;
          }
          do
          {
            if (is_what(triggering_player, triggering_card, 0x80) == 0)
            {
              call_card_function(triggering_player, triggering_card, EVENT_LEAVES_PLAY_ABILITY);
            }
            else
            {
              dispatch_event_with_attacker_to_one_card(triggering_player, triggering_card,
                                                       EVENT_LEAVES_PLAY_ABILITY, -1, -1);
            }
            remaining_triggers = remaining_triggers + -1;
          } while (remaining_triggers != 0);
          return result;
        }
        event_result = event_result | mode;
        return 0;
      }

      if ((event == EVENT_RESOLVE_TRIGGER) && (can_be_suppressed != 0))
      {
        if ((can_be_duplicated == 0) ||
            ((result = is_what(trigger_cause_controller, trigger_cause, 2),
              result == 0 ||
                  (result = is_this_dying(trigger_cause_controller, trigger_cause), result == 0))))
        {
          remaining_triggers = 1;
          result = remaining_triggers;
        }
        else
        {
          remaining_triggers = card_counts[triggering_player][CCOUNTS_TEYSA_KARLOV] + 1;
          result = remaining_triggers;
        }
        do
        {
          if (is_what(triggering_player, triggering_card, 0x80) == 0)
          {
            call_card_function(triggering_player, triggering_card, EVENT_LEAVES_PLAY_ABILITY);
          }
          else
          {
            dispatch_event_with_attacker_to_one_card(triggering_player, triggering_card,
                                                     EVENT_LEAVES_PLAY_ABILITY, -1, -1);
          }
          remaining_triggers = remaining_triggers + -1;
        } while (remaining_triggers != 0);
        return result;
      }
    }
  }
  return 0;
}

int other_leaves_play(int triggering_player, int triggering_card, int t_player, int t_card, event_t event, int can_be_suppressed, int can_be_duplicated)
{
	return other_leaves_play_mode(triggering_player, triggering_card, t_player, t_card, event, RESOLVE_TRIGGER_MANDATORY, can_be_suppressed, can_be_duplicated);
}

int attached_leaves_play_mode(int triggering_player, int triggering_card, event_t event, resolve_trigger_t mode, int can_be_suppressed, int can_be_duplicated){
  if (trigger_condition == TRIGGER_LEAVE_PLAY
	  && affect_me(triggering_player, triggering_card)
	  && reason_for_trigger_controller == triggering_player
	  && (!is_humiliated(triggering_player, triggering_card, AL_TRIG) || !can_be_suppressed) )
	{
		card_instance_t* inst = get_card_instance(triggering_player, triggering_card);
		if( trigger_cause == inst->damage_target_card && trigger_cause_controller == inst->damage_target_player )
			return other_leaves_play_mode(triggering_player, triggering_card, inst->damage_target_player, inst->damage_target_card, event, mode, can_be_suppressed, can_be_duplicated);
	}
  return 0;
}

int validate_counter_triggered_ability(int player, int card, target_definition_t *td,
                                       int target_pos);
int resolve_counter_triggered_ability(int player, int card, target_definition_t *td,
                                      int target_pos);

int attached_leaves_play(int triggering_player, int triggering_card, event_t event, int can_be_suppressed, int can_be_duplicated){
	return attached_leaves_play_mode(triggering_player, triggering_card, event, RESOLVE_TRIGGER_MANDATORY, can_be_suppressed, can_be_duplicated);
}

int reanimate_csvids_at_eot_legacy(int player, int card, event_t event){
	//Used by Shirei, Shizo's Caretaker
	if( eot_trigger(player, card, event) ){
		card_instance_t *instance = get_card_instance(player, card);
		int i;
		for(i=0; i<=10; i++){
			if( instance->targets[i].player > -1 ){
				if( ! grafdiggers_cages(player, get_type_with_iid(player, card, get_internal_card_id_from_csv_id(instance->targets[i].player)), TUTOR_FROM_GRAVE) ){
					seek_grave_for_id_to_reanimate(player, card, player, instance->targets[i].player, REANIMATE_DEFAULT);
				}
			}
			if( instance->targets[i].card > -1 ){
				if( ! grafdiggers_cages(player, get_type_with_iid(player, card, get_internal_card_id_from_csv_id(instance->targets[i].card)), TUTOR_FROM_GRAVE) ){
					seek_grave_for_id_to_reanimate(player, card, player, instance->targets[i].card, REANIMATE_DEFAULT);
				}
			}
		}
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

/* October 2022 extension-backed flag APIs. */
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

int whenever_i_deal_damage_to_a_player(int player, int card, int event, ddbm_flags_t mode)
{
	int result = 0;
	if (damage_dealt_by_me(player, card, event, DDBM_MUST_DAMAGE_PLAYER | DDBM_TRACE_DAMAGED_PLAYERS | mode))
	{
		card_instance_t* instance = get_card_instance(player, card);
		SET_BYTE0(result) = BYTE0(instance->targets[1].player);
		SET_BYTE1(result) = BYTE1(instance->targets[1].player);
		instance->targets[1].player = 0;
		return result;
	}
	return 0;
}

static int count_harmonic_prodigy(int player, int card){
	int c;
	int result = 0;
	for(c=0; c<active_cards_count[player]; c++){
		if( in_play(player, c) && card != c && ! is_humiliated(player, c, AL_TRIG) && get_id(player, c) == CARD_ID_HARMONIC_PRODIGY )
			result++;
	}
	return result;
}

int whenever_a_player_plays_a_land(int player, int card, event_t event, int t_player, int trig_mode){

	if( trigger_condition == TRIGGER_SPELL_CAST || trigger_condition == TRIGGER_COMES_INTO_PLAY ){
		int trig = 0;
		// The normal case, a land played from hand
		if( trigger_condition == TRIGGER_SPELL_CAST && affect_me(player, card) && player == reason_for_trigger_controller ){
			if( is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
				if( t_player == ANYBODY || t_player == trigger_cause_controller ){
					trig = 1;
				}
			}
		}
		// We're emulating a land played from hand (see Crucible of Worlds)
		if( trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) && player == reason_for_trigger_controller ){
			if( is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) &&
				check_special_flags3(trigger_cause_controller, trigger_cause, SF3_EMULATING_LANDS_PLAYED) )
			{
				if( t_player == ANYBODY || t_player == trigger_cause_controller ){
					trig = 1;
				}
			}
		}
		if( trig ){
			if( trig_mode == RESOLVE_TRIGGER_DUH ){
				trig_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			if(event == EVENT_TRIGGER){
				event_result |= trig_mode;
			}
			else if(event == EVENT_RESOLVE_TRIGGER){
					return 1;
			}
		}
	}
	return 0;
}

int spell_puts_up_to_x_target_cards_from_graveyard_on_top_of_deck(int player, int card, event_t event, int t_player, int max_targets,
																	test_definition_t *test, int draw_else_slowtrip)
{

	card_instance_t* instance = get_card_instance(player, card);

	// Choosing zero targets is legal even with an empty or shrouded graveyard.
	if (event == EVENT_CAN_CAST || event == EVENT_CAN_CHANGE_TARGET){
		return 1;
	}

	if ((event == EVENT_CAST_SPELL && affect_me(player, card)) || event == EVENT_CHANGE_TARGET){
		int pos = t_player == ANYBODY ? 1 : 0;
		if( t_player == ANYBODY ){
			target_definition_t td;
			default_target_definition(player, card, &td, 0);
			td.zone = TARGET_ZONE_PLAYERS;
			if( ! new_pick_target(&td, "Select a graveyard owner", 0, 1 | GS_LITERAL_PROMPT) ){
				return 0;
			}
			t_player = instance->targets[0].player;
			instance->number_of_targets = 0;
		}
		int max_targ = MIN(count_graveyard_by_type(t_player, TYPE_ANY), max_targets);
		max_targ = MIN(max_targ, 19 - pos);
		int ai_mode =  player == t_player ? AI_MAX_VALUE : AI_MIN_VALUE;
		int result = select_up_to_graveyard_targets(player, t_player, ai_mode, test, max_targ, &instance->targets[pos]);
		instance->info_slot = result + pos;
	}

	if (event == EVENT_RESOLVE_SPELL){
		int pos = t_player == ANYBODY ? 1 : 0;
		int validating_player = t_player == ANYBODY ? instance->targets[0].player : t_player;
		int i, num_validated = 0, selected, num_targets = 0;
		for (i = pos; i < instance->info_slot; ++i){
			++num_targets;
			if( (selected = validate_target_from_grave_source(player, card, validating_player, i)) != -1){
				int card_added = add_card_to_hand(validating_player, get_grave(validating_player)[selected]);
				remove_card_from_grave(validating_player, selected);
				put_on_top_of_deck(validating_player, card_added);
				++num_validated;
			}
		}

		if (num_validated > 1){
			rearrange_top_x(validating_player, player, num_validated);
		}
		if (num_validated == 0 && num_targets > 0){
			spell_fizzled = 1;
		}
		else{
			if( draw_else_slowtrip == 1){
				draw_a_card(player);
			}
			else if( draw_else_slowtrip == 2 ){
				     cantrip(player, card, 1);
			}
		}

		kill_card(player, card, KILL_DESTROY);
	}

	return 0;
}

int reanimate_test_from_any_graveyard(int player, int card, test_definition_t *test, int targeted, reanimate_mode_t mode){
	if( (new_special_count_grave(player, test) && (! targeted || ! graveyard_has_shroud(player))) ||
		(new_special_count_grave(1-player, test) && (! targeted || ! graveyard_has_shroud(1-player))) )
	{
		card_instance_t *instance = get_card_instance(player, card);
		instance->targets[0].player = 1-player;
		if( new_special_count_grave(1-player, test) && (! targeted || ! graveyard_has_shroud(1-player)) ){
			if( new_special_count_grave(player, test) && (! targeted || ! graveyard_has_shroud(player)) ){
				target_definition_t td1;
				default_target_definition(player, card, &td1, TYPE_CREATURE);
				td1.zone = TARGET_ZONE_PLAYERS;
				td1.illegal_abilities = 0;
				td1.allow_cancel = 0;
				new_pick_target(&td1, "Select a graveyard owner.", 0, GS_LITERAL_PROMPT);
				instance->number_of_targets = 0;
			}
		}
		else{
			instance->targets[0].player = player;
		}
		int selected = new_select_a_card(player, instance->targets[0].player, TUTOR_FROM_GRAVE, 1, AI_MAX_CMC, -1,test);
		return reanimate_permanent(player, card, instance->targets[0].player, selected, mode);
	}
	return -1;
}

int x_spell_with_x_targets(int player, int card, event_t event, target_definition_t *td,
                           const char *msg, int additional_flags)
{

  if (event == EVENT_CAN_CAST || event == EVENT_CAN_CHANGE_TARGET)
  {
    if (event == EVENT_CAN_CHANGE_TARGET && get_card_instance(player, card)->number_of_targets == 0)
      return 0;
    int flags = GS_CAN_TARGET | GS_X_SPELL | additional_flags;
    if (event == EVENT_CAN_CAST)
      flags |= GS_OPTIONAL_TARGET; // X can be zero; redirecting still needs a target.
    return generic_spell(player, card, event, flags, td,
                         NULL, 1, NULL);
  }

  if ((event == EVENT_CAST_SPELL && affect_me(player, card)) || event == EVENT_CHANGE_TARGET)
  {
    card_instance_t *instance = get_card_instance(player, card);
    int diff = true_get_updated_casting_cost(player, card, -1, event, -1);
    int max = MIN(10, has_mana(player, COLOR_ANY, 1) - diff);
    if (event == EVENT_CAST_SPELL && !check_special_flags2(player, card, SF2_COPIED_FROM_STACK))
      td->allow_cancel = 3; // Done selects X=0 or finishes the chosen target count.
    if (check_special_flags2(player, card, SF2_COPIED_FROM_STACK))
    {
      max = instance->info_slot;
    }
    if (event == EVENT_CHANGE_TARGET)
      td->who_chooses = attacking_card_controller;
    int i = 0;
    while (i < max && can_target(td))
    {
      if (new_pick_target(td, "TARGET_CREATURE", i, (additional_flags & GS_LITERAL_PROMPT)))
      {
        state_untargettable(instance->targets[i].player, instance->targets[i].card, 1);
        i++;
      }
      else
        break;
    }
    if (!check_special_flags2(player, card, SF2_COPIED_FROM_STACK))
    {
      instance->info_slot = instance->number_of_targets;
    }
    for (i = 0; i < instance->number_of_targets; i++)
    {
      state_untargettable(instance->targets[i].player, instance->targets[i].card, 0);
    }
    if (!check_special_flags2(player, card, SF2_COPIED_FROM_STACK))
    {
      charge_mana(player, COLOR_ANY, instance->info_slot + diff);
    }
  }

  return 0;
}

void return_cards_exiled_by_me_to_hand(int player, int card){
	int leg = 0;
	int idx = 0;
	int* loc;
	while ((loc = exiledby_find_any(player, card, &leg, &idx)) != NULL){
			int owner = (*loc & 0x80000000) ? 1 : 0;
			int iid = *loc & ~0x80000000;
			*loc = -1;
			if( check_rfg(owner, cards_data[iid].id) ){
				add_card_to_hand(owner, iid);
				remove_card_from_rfg(owner, cards_data[iid].id);
			}
	}
}

void return_cards_exiled_by_me_to_play(int player, int card){
	int leg = 0;
	int idx = 0;
	int* loc;
	while ((loc = exiledby_find_any(player, card, &leg, &idx)) != NULL){
			int owner = (*loc & 0x80000000) ? 1 : 0;
			int iid = *loc & ~0x80000000;
			*loc = -1;
			if( check_rfg(owner, cards_data[iid].id) ){
				int card_added = add_card_to_hand(owner, iid);
				remove_card_from_rfg(owner, cards_data[iid].id);
				put_into_play(owner, card_added);
			}
	}
}

int query(int player, int card, iid_t iid, event_query_t quer){
	int old_attacking_card = attacking_card;
	attacking_card = quer;
	int rval;
	if( iid == -1 )
		rval = call_card_function(player, card, EVENT_QUERY);

	else if(player != -1 && card == -1)
		rval = (cards_data[iid].code_pointer)(player, 0, EVENT_QUERY);
	else
		rval = (cards_data[iid].code_pointer)(0, 0, EVENT_QUERY);

	attacking_card = old_attacking_card;
	return rval;
}

static int end_the_turn_legacy(int player, int card, event_t event){

	if( event == EVENT_PHASE_CHANGED && (current_phase == PHASE_MAIN1 || current_phase == PHASE_MAIN2) ){
		cant_be_responded_to = 1;

		//move to discard phase

		if( get_card_instance(player, card)->targets[6].card != 1){
			current_phase = PHASE_DISCARD;
			get_card_instance(player, card)->targets[6].card = 1;
		}
	}

	suppress_draw = 1;
	land_can_be_played |= LCBP_LAND_HAS_BEEN_PLAYED;
	lands_played = 99;

	if (event == EVENT_STATIC_EFFECTS ){
		player_bits[0] |= PB_HAND_ABILITIES_DISABLED | PB_GY_ABILITIES_DISABLED;
		player_bits[1] |= PB_HAND_ABILITIES_DISABLED | PB_GY_ABILITIES_DISABLED;
	}

	if (event == EVENT_ABILITIES && is_what(affected_card_controller, affected_card, TYPE_PERMANENT)){
		get_card_instance(affected_card_controller, affected_card)->targets[17].card |= AL_ALL;
	}

	leaves_play(player, card, event, 0, 0);

	if( eot_trigger(player, card, event) || event == EVENT_LEAVES_PLAY_ABILITY ){
		cant_be_responded_to = 1;
		if( in_play(player, card) )
			kill_card(player, card, KILL_EXILE);
	}

	return 0;
}

/* Retained legacy leaves-play test interface: test_leaves_play_mode @ 0x26a3790. */

/* End retained legacy leaves-play test interface: 26a3790. */

/* Retained legacy leaves-play test interface: test_leaves_play @ 0x26a3a80. */

/* End retained legacy leaves-play test interface: 26a3a80. */

int end_the_turn(int player, int card, event_t event){
	//disable spells
	int card_added1 = target_player_cant_cast_type(player, card, ANYBODY, TYPE_CREATURE|TYPE_ENCHANTMENT|TYPE_ARTIFACT|TARGET_TYPE_PLANESWALKER|TYPE_SPELL|TYPE_EFFECT);
	get_card_instance(player, card_added1)->targets[2].player = 0;
	add_status(player, card_added1, STATUS_INVISIBLE_FX);
	int card_added2 = target_player_cant_cast_type(player, card, 1-player, TYPE_CREATURE|TYPE_ENCHANTMENT|TYPE_ARTIFACT|TARGET_TYPE_PLANESWALKER|TYPE_SPELL|TYPE_EFFECT);
	get_card_instance(player, card_added2)->targets[2].player = 0;
	add_status(player, card_added2, STATUS_INVISIBLE_FX);

	//remove creatures from combat
	if( current_phase >=PHASE_DECLARE_ATTACKERS && current_phase <=PHASE_NORMAL_COMBAT_DAMAG2 ){
		APNAP(p,{
					int c;
					for(c=0; c<active_cards_count[p]; c++){
						if( check_state(p, c, STATE_BLOCKING | STATE_ATTACKING) ){
							remove_state(p, c, STATE_BLOCKING | STATE_ATTACKING);
						}
					}
				};
		);
	}

	//empty the stack
	stack_size = 0;
	int i;
	for(i=0;i<32;i++){
		if( stack_cards[i].player != -1 && stack_cards[i].card != -1 ){
			if( !check_state(stack_cards[i].player, stack_cards[i].card, STATE_IS_TRIGGERING) )
				kill_card(stack_cards[i].player, stack_cards[i].card, KILL_EXILE);
			else
				add_state(stack_cards[i].player, stack_cards[i].card, STATE_STIFLED);
		}
		stack_phase[i] = -1;
	}

	int legacy = create_legacy_effect(player, card, &end_the_turn_legacy);
	add_status(player, legacy, STATUS_INVISIBLE_FX);

	current_phase = PHASE_DISCARD;

	return 0;
}

/* Retained legacy spell-trigger interface: sp_ability_trigger @ 0x26a8120. */

/* End retained legacy spell-trigger interface: 26a8120. */

void magecraft_trigger(int controller_of_trigger, event_t event, int trigger_mode, type_t type, test_definition_t *test,
						int triggering_player, int triggering_card){
	return sp_ability_trigger_impl(controller_of_trigger, event, trigger_mode, type, test, triggering_player, triggering_card, 1);
}

const char* get_color_text(int player, char *buffer, int clr){
	if (ai_is_speculating == 1){
		return "";
	}

	;
	int pos = 0;
	int cls = 0;
	int all_c = count_colors(player, clr);
	if( clr & COLOR_TEST_BLACK ){
		pos+=scnprintf(buffer+pos, 100-pos, "black");
		cls++;
	}
	if( clr & COLOR_TEST_BLUE ){
		if( all_c - cls > 1 )
			pos+=scnprintf(buffer+pos, 100-pos, ", ");
		else{
			pos+=scnprintf(buffer+pos, 100-pos, " or ");
		}
		pos+=scnprintf(buffer+pos, 100-pos, "blue");
		cls++;
	}
	if( clr & COLOR_TEST_GREEN ){
		if( all_c - cls > 1 )
			pos+=scnprintf(buffer+pos, 100-pos, ", ");
		else{
			pos+=scnprintf(buffer+pos, 100-pos, " or ");
		}
		pos+=scnprintf(buffer+pos, 100-pos, "green");
		cls++;
	}
	if( clr & COLOR_TEST_RED ){
		if( all_c - cls > 1 )
			pos+=scnprintf(buffer+pos, 100-pos, ", ");
		else{
			pos+=scnprintf(buffer+pos, 100-pos, " or ");
		}
		pos+=scnprintf(buffer+pos, 100-pos, "red");
		cls++;
	}
	if( clr & COLOR_TEST_WHITE ){
		if( all_c != 1 )
			pos+=scnprintf(buffer+pos, 100-pos, "or ");
		pos+=scnprintf(buffer+pos, 100-pos, "white");
	}

	return buffer;
}

/* Shared typed consumers and private compiler helpers. */

int pump_until_eot_merge_previous_alt(int player, int card, int t_player, int t_card, int power, int toughness,
									  int alternate_txt)
{
  /* I'd have liked to use pump_ability_until_eot() and allow an ability and/or sp_ability to be passed to this, and
   * still combine if they matched a previous effect card exactly (after being sleighted, etc.), but that won't work
   * properly; abilities have to be added *and removed* in timestamp order. */
  int src_player, src_card;
  card_instance_t* instance = get_card_instance(player, card);
  if (instance->internal_card_id == activation_card)
	{
	  src_player = instance->parent_controller;
	  src_card = instance->parent_card;
	}
  else
	{
	  src_player = player;
	  src_card = card;
	}
  int c;
  for (c = 0; c < active_cards_count[player]; ++c)
	if ((instance = in_play(player, c))
		&& instance->internal_card_id == LEGACY_EFFECT_CUSTOM && instance->info_slot_fn == effect_pump_until_eot
		&& instance->damage_source_player == src_player && instance->damage_source_card == src_card
		&& instance->damage_target_player == t_player && instance->damage_target_card == t_card
		&& (int)instance->eot_toughness == alternate_txt)
	  {
		instance->counter_power += power;
		instance->counter_toughness += toughness;
		return c;
	  }

  int fxc = pump_until_eot(player, card, t_player, t_card, power, toughness);
  get_card_instance(player, fxc)->eot_toughness = alternate_txt;
  return fxc;
}

int pump_until_eot_merge_previous(int player, int card, int t_player, int t_card, int power, int toughness)
{
	return pump_until_eot_merge_previous_alt(player, card, t_player, t_card, power, toughness, 0);
}



void default_pump_ability_definition(int player, int card, pump_ability_t *pump, int pow, int tou, int key, int skey){
	pump->source_p = player;
	pump->source_c = card;
	pump->pow_mod = pow;
	pump->tou_mod = tou;
	pump->key_mod = key;
	pump->skey_mod = skey;
	pump->paue_flags = 0;
	pump->can_block_additional_creatures = 0;
	pump->eot_removal_method = 0;
	pump->subtype = SUBTYPE_INVALID;
	pump->color = COLOR_TEST_0;
	pump->disabling_mode = 0;
}


/* Ability writers and Aura pump consumers. */

int legacy_effect_pump_ability_until_eot(int player, int card, event_t event)
{
  subtype_t subtype;
  color_test_t color;
  int target_player;
  bool remove_effect;
  bool timed_out;
  card_instance_t *instance;
  unsigned int flags;
  card_instance_t *target_instance;
  int result;
  kill_t kill_mode;
  bool source_duration_ended = false;

  instance = get_card_instance(player, card);
  if (instance->targets[3].player & PAUE_END_IF_TARGET_CHANGES_CONTROL)
  {
    event_flags |= EA_CONTROLLED;
    if (instance->damage_target_player != instance->targets[9].player ||
        instance->targets[9].card == -2)
    {
      /* Latch expiry during queries; remove outside the characteristic cache. */
      instance->targets[9].card = -2;
      if (event == EVENT_STATIC_EFFECTS || event == EVENT_CARDCONTROLLED || event == EVENT_CLEANUP)
        kill_card(player, card, KILL_EXILE);
      return 0;
    }
  }
  flags = instance->targets[3].player;
  if (flags & (PAUE_END_IF_SOURCE_UNTAP | PAUE_END_IF_SOURCE_LEAVES_PLAY))
  {
    /* These durations end immediately, including during characteristic queries.
     * Latch expiry so reusing or retapping the source slot cannot renew it. */
    source_duration_ended = instance->targets[9].card == -2 ||
        !in_play(instance->targets[6].player, instance->targets[6].card) ||
        ((flags & PAUE_END_IF_SOURCE_UNTAP) &&
         !is_tapped(instance->targets[6].player, instance->targets[6].card));
    if (source_duration_ended)
    {
      instance->targets[9].card = -2;
      if (event == EVENT_POWER || event == EVENT_TOUGHNESS || event == EVENT_ABILITIES)
        return 0;
    }
  }
  flags = instance->targets[1].player;
  if (event == EVENT_CHANGE_TYPE && flags != (unsigned int)-1 &&
      (flags & KEYWORD_CHANGELING) && instance->targets[4].player == 1 &&
      affect_me(instance->targets[0].player, instance->targets[0].card))
    add_a_subtype(instance->targets[0].player, instance->targets[0].card, SUBTYPE_ALL_CREATURES);
  if ((((uint32_t)event - (uint32_t)EVENT_POWER < 3U) &&
       (instance->targets[0].card == affected_card)) &&
      (instance->targets[0].player == affected_card_controller))
  {
    if (event == EVENT_POWER)
    {
      event_result = instance->counter_power + event_result;
    }
    else if (event == EVENT_TOUGHNESS)
    {
      event_result = instance->counter_toughness + event_result;
    }
    else if (instance->targets[4].player == 1)
    {
      event_result = event_result | flags;
    }
    else
    {
      event_result = (flags ^ 0xffffffff) & event_result;
    }
  }
  if (flags == 0xffffffff)
  {
    instance->targets[1].player = 0;
  }
  result = instance->targets[1].card;
  if (result == -1)
  {
    instance->targets[1].card = 0;
  }
  else if (result != 0)
  {
    special_abilities(instance->targets[0].player, instance->targets[0].card, event, result, player,
                      card);
  }
  flags = instance->targets[4].card;
  if (0 < (int)flags)
  {
    if ((flags & 3) == 3)
    {
      result = instance->targets[0].player;
      spirit_link_effect(result, instance->targets[0].card, event, result);
    }
    else
    {
      if ((flags & 1) != 0)
      {
        spirit_link_effect(instance->targets[0].player, instance->targets[0].card, event, 0);
        flags = instance->targets[4].card;
      }
      if ((flags & 2) != 0)
      {
        spirit_link_effect(instance->targets[0].player, instance->targets[0].card, event, 1);
      }
    }
  }
  flags = instance->targets[3].player;
  if ((int)flags > 0)
  {
    if (flags & 0x10)
    {
      cannot_attack(instance->targets[0].player, instance->targets[0].card, event);
      flags = instance->targets[3].player;
    }
    bool follow_source_leaving = (flags & 8) != 0;
    if (flags & 0x20)
    {
      leaves_play(instance->targets[0].player, instance->targets[0].card, event, 0, 0);
      if (event == EVENT_LEAVES_PLAY_ABILITY)
      {
        if (instance->targets[0].player == trigger_cause_controller &&
            instance->targets[0].card == trigger_cause &&
            in_play(instance->damage_source_player, instance->damage_source_card))
        {
          kill_mode = instance->targets[3].card;
          if (3U < (uint32_t)kill_mode - (uint32_t)KILL_BURY)
            kill_mode = KILL_SACRIFICE;
          kill_card(instance->damage_source_player, instance->damage_source_card, kill_mode);
        }
        follow_source_leaving = (instance->targets[3].player & 8) != 0;
      }
      else
      {
        flags = instance->targets[3].player;
        follow_source_leaving = (flags & 8) != 0;
      }
    }
    if (follow_source_leaving)
    {
      leaves_play(instance->damage_source_player, instance->damage_source_card, event, 0, 0);
      if (event == EVENT_LEAVES_PLAY_ABILITY &&
          instance->damage_source_player == trigger_cause_controller &&
          instance->damage_source_card == trigger_cause &&
          in_play(instance->targets[0].player, instance->targets[0].card))
      {
        kill_mode = instance->targets[3].card;
        if (3U < (uint32_t)kill_mode - (uint32_t)KILL_BURY)
          kill_mode = KILL_SACRIFICE;
        kill_card(instance->targets[0].player, instance->targets[0].card, kill_mode);
      }
    }
  }
  result = instance->targets[5].player;
  if (0 < result)
  {
    event_flags = event_flags | 0x100000;
    attached_creature_can_block_additional(player, card, event, result);
  }
  subtype = instance->targets[8].player;
  flags = instance->targets[3].player;
  if (0 < (int)subtype)
  {
    if ((flags & 0x40000) == 0)
    {
      attached_is_additional_subtype(player, card, event, subtype);
      flags = instance->targets[3].player;
    }
    else
    {
      attached_is_forced_subtype(player, card, event, subtype);
      flags = instance->targets[3].player;
    }
  }
  if (0 < instance->targets[8].card)
  {
    /* Native 2022 code tests the color slot, then reads this subtype slot. */
    color = instance->targets[8].player;
    if ((flags & 0x20000) == 0)
    {
      attached_is_additional_color(player, card, event, color);
      flags = instance->targets[3].player;
    }
    else
    {
      attached_is_forced_color(player, card, event, color);
      flags = instance->targets[3].player;
    }
  }
  timed_out = false;
  if (flags & 0x200)
  {
    bool expiration_event;
    if (!(instance->targets[1].card & 0x10000000U) && !(flags & 0x4000))
      expiration_event = event == EVENT_CLEANUP;
    else
    {
      result = eot_trigger(player, card, event);
      flags = instance->targets[3].player;
      expiration_event = result != 0;
    }
    if (expiration_event)
    {
      result = instance->targets[7].player;
      timed_out = result <= 0;
      if (result > 0)
        instance->targets[7].player = result - 1;
    }
  }
  remove_effect = timed_out || source_duration_ended;
  if ((flags & 0x40) != 0)
  {
    result = end_of_combat_trigger(player, card, event, 2);
    flags = instance->targets[3].player;
    remove_effect = true;
    if (result == 0)
    {
      remove_effect = timed_out;
    }
  }
  if ((flags & 0x180) != 0)
  {
    leaves_play(instance->targets[6].player, instance->targets[6].card, event, 0, 0);
    flags = instance->targets[3].player;
    if (event == EVENT_LEAVES_PLAY_ABILITY)
    {
      remove_effect = true;
    }
  }
  bool source_untapping = false;
  if (flags & 0x80)
  {
    result = instance->targets[6].player;
    player_bits[result] |= 4;
    source_untapping = event == EVENT_UNTAP_CARD && instance->targets[6].card == affected_card &&
                       result == affected_card_controller;
  }
  if (source_untapping || ((flags & 0x8000) && current_turn == player && current_phase == 1) ||
      remove_effect)
  {
    target_instance = get_card_instance(instance->targets[0].player, instance->targets[0].card);
    if ((target_instance->state & 0x800000) == 0)
    {
      flags = instance->targets[3].player;
      if ((flags & 4) != 0)
      {
        humiliate(player, card, instance->targets[0].player, instance->targets[0].card, 0);
        flags = instance->targets[3].player;
      }
      if ((flags & 2) != 0)
      {
        disable_all_activated_abilities(instance->targets[0].player, instance->targets[0].card, 0);
        flags = instance->targets[3].player;
      }
      if ((flags & 1) != 0)
      {
        disable_nonmana_activated_abilities(instance->targets[0].player, instance->targets[0].card,
                                            0);
      }
      if (((instance->targets[1].card & 0x10000000) != 0) ||
          ((instance->targets[3].player & 0x4000) != 0))
      {
        kill_mode = instance->targets[3].card;
        result = instance->targets[0].card;
        target_player = instance->targets[0].player;
        if (kill_mode == (KILL_EXILE | KILL_BURY))
        {
          bounce_permanent(target_player, result);
        }
        else
        {
          kill_card(target_player, result, kill_mode);
        }
      }
    }
    kill_card(player, card, KILL_EXILE);
  }
  flags = instance->targets[5].card;
  return flags & (int)(flags ^ 0xffffffff) >> 0x1f;
}


/* Pump effects and cleanup helpers. */
static int effect_pump_until_eot(int player, int card, event_t event);
static int pump_ability_until_eot_with_precomputed_sleight_hack_suppress(
    int player, int card, int t_player, int t_card, pump_ability_t *pump);

void get_sleighted_hacked_suppressed_ability(int player, int card, int t_player, int* p_ability, int* p_sp_ability)
{
  int ability = *p_ability;
  int sp_ability = *p_sp_ability;

  // If any color protections or landwalk abilities set, or KEYWORD_RECALC_SET_COLOR, then account for hack/sleight
  if (ability & (KEYWORD_PROT_COLORED|KEYWORD_BASIC_LANDWALK|KEYWORD_RECALC_SET_COLOR))
	{
	  // KEYWORD_RECALC_SET_COLOR is our flag to *not* touch protections or landwalks due to hack or sleight, typically where a choice is prompted for or the ability is copied
	  if (ability & KEYWORD_RECALC_SET_COLOR)
		ability &= ~KEYWORD_RECALC_SET_COLOR;
	  else
		{
		  if (ability & KEYWORD_PROT_COLORED)
			{
			  uint32_t col, orig = ability & KEYWORD_PROT_COLORED;
			  ability &= ~KEYWORD_PROT_COLORED;
			  for (col = COLOR_BLACK; col <= COLOR_WHITE; ++col)
				if (orig & (KEYWORD_PROT_BLACK << (col - 1)))
				  ability |= KEYWORD_PROT_BLACK << (get_sleighted_color(player, card, col) - 1);
			}

		  if (ability & KEYWORD_BASIC_LANDWALK)
			{
			  uint32_t col, orig = ability & KEYWORD_BASIC_LANDWALK;
			  ability &= ~KEYWORD_BASIC_LANDWALK;
			  for (col = COLOR_BLACK; col <= COLOR_WHITE; ++col)
				if (orig & (KEYWORD_SWAMPWALK << (col - 1)))
				  ability |= KEYWORD_SWAMPWALK << (get_hacked_color(player, card, col) - 1);
			}
		}
	}

  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_ABILITIES_MASK)
	{
	  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_FIRST_STRIKE)
		ability &= ~KEYWORD_FIRST_STRIKE;
	  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_FLYING)
		ability &= ~KEYWORD_FLYING;
	  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_DEATHTOUCH)
		sp_ability &= ~SP_KEYWORD_DEATHTOUCH;
	  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_TRAMPLE)
		ability &= ~KEYWORD_TRAMPLE;
	  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_SHROUD)
		ability &= ~KEYWORD_SHROUD;
	  if (player_bits[t_player] & PB_CANT_HAVE_OR_GAIN_HEXPROOF)
		sp_ability &= ~SP_KEYWORD_HEXPROOF;
	}

  *p_ability = ability;
  *p_sp_ability = sp_ability;
}

static int pump_ability_until_eot_with_precomputed_sleight_hack_suppress(int player, int card, int t_player, int t_card, pump_ability_t *pump){
	if( pump->paue_flags & PAUE_UNTAP ){
		untap_card(t_player, t_card);
	}
	int legacy_card = create_targetted_legacy_effect(player, card, &legacy_effect_pump_ability_until_eot, t_player, t_card);
	card_instance_t *legacy_instance = get_card_instance(player, legacy_card);
	legacy_instance->targets[0].player = t_player;
	legacy_instance->targets[0].card = t_card;
	legacy_instance->number_of_targets = 1;
	legacy_instance->targets[1].player = pump->key_mod;
	legacy_instance->targets[1].card = pump->skey_mod;
	legacy_instance->counter_power = pump->pow_mod;
	legacy_instance->counter_toughness = pump->tou_mod;
	legacy_instance->targets[3].player = pump->paue_flags;
	legacy_instance->targets[3].card = pump->eot_removal_method;
	legacy_instance->targets[4].player = 1;
	legacy_instance->targets[5].player = pump->can_block_additional_creatures;
	legacy_instance->targets[6].player = pump->source_p;
	legacy_instance->targets[6].card = pump->source_c;
	//targets[7].player is the countdown timer
	legacy_instance->targets[8].player = pump->subtype;
	legacy_instance->targets[8].card = pump->color;
	if (pump->paue_flags & PAUE_END_IF_TARGET_CHANGES_CONTROL){
		legacy_instance->targets[9].player = t_player;
		legacy_instance->targets[9].card = -1;
		event_flags |= EA_CONTROLLED;
	}
	card_instance_t* targ = in_play(t_player, t_card);
	if( targ ){
		targ->regen_status |= KEYWORD_RECALC_ABILITIES;
		get_abilities(t_player, t_card, EVENT_ABILITIES, -1);
	}
	return legacy_card;
}

int pump_ability(int player, int card, int t_player, int t_card, pump_ability_t *pump){
	if (pump->key_mod || pump->skey_mod){
		get_sleighted_hacked_suppressed_ability(player, card, t_player, &pump->key_mod, &pump->skey_mod);
	}
	return pump_ability_until_eot_with_precomputed_sleight_hack_suppress(player, card, t_player, t_card, pump);
}

int pump_ability_until_eot(int player, int card, int t_player, int t_card, int power, int toughness, int ability, int sp_ability)
{
	pump_ability_t pump;
	default_pump_ability_definition(player, card, &pump, power, toughness, ability, sp_ability);
	if( !(sp_ability & SP_KEYWORD_DOES_NOT_END_AT_EOT) ){
		pump.paue_flags = PAUE_END_AT_EOT;
	}
	return pump_ability(player, card, t_player, t_card, &pump);
}

int pump_ability_until_eot_no_repeat_alt(int player, int card, int t_player, int t_card, int ability, int sp_ability,
										 int alternate_legacy_text_number)
{
  get_sleighted_hacked_suppressed_ability(player, card, t_player, &ability, &sp_ability);

  card_instance_t* inst = get_card_instance(t_player, t_card);
  int eff;
  if ((inst->regen_status & ability) == (uint32_t)ability
	  && (get_special_abilities_by_instance(inst) & sp_ability) == sp_ability
	  && (eff = find_repeat_legacy_effect_alt(player, card, legacy_effect_pump_ability_until_eot, t_player, t_card,
											  alternate_legacy_text_number, player).card) != -1)
	return eff;

  pump_ability_t pump;
  default_pump_ability_definition(player, card, &pump, 0, 0, ability, sp_ability);
  if (!(sp_ability & SP_KEYWORD_DOES_NOT_END_AT_EOT))
	pump.paue_flags = PAUE_END_AT_EOT;

  eff = pump_ability_until_eot_with_precomputed_sleight_hack_suppress(player, card, t_player, t_card, &pump);
  if (alternate_legacy_text_number > 0 && eff >= 0)
	get_card_instance(player, eff)->eot_toughness = alternate_legacy_text_number;
  return eff;
}

int pump_ability_until_eot_no_repeat(int player, int card, int t_player, int t_card, int ability, int sp_ability)
{
  return pump_ability_until_eot_no_repeat_alt(player, card, t_player, t_card, ability, sp_ability, -1);
}

void pump_ability_by_test(int player, int card, int t_player, pump_ability_t *pump, test_definition_t *this_test){
	if (pump->key_mod || pump->skey_mod){
		get_sleighted_hacked_suppressed_ability(player, card, t_player, &pump->key_mod, &pump->skey_mod);
	}
	int i = 0;
	for(i=0; i<2; i++){
		int p = i == 0 ? current_turn : 1-current_turn;
		if( t_player == ANYBODY || t_player == p ){
			int c = active_cards_count[p]-1;
			while( c > -1 ){
					if( in_play(p, c) && is_what(p, c, TYPE_CREATURE) && (this_test == NULL || new_make_test_in_play(p, c, -1, this_test)) ){
						if( this_test == NULL || this_test->not_me == 0 || (this_test->not_me == 1 && !(p == player && c == card)) ){
							pump_ability_until_eot_with_precomputed_sleight_hack_suppress(player, card, p, c, pump);
						}
					}
					c--;
			}
		}
	}
}

int can_block_additional_until_eot(int player, int card, int t_player, int t_card, int num_additional){
	int legacy_card = create_targetted_legacy_effect(player, card, &legacy_effect_pump_ability_until_eot, t_player, t_card);
	card_instance_t *legacy_instance = get_card_instance(player, legacy_card);
	legacy_instance->targets[0].player = t_player;
	legacy_instance->targets[0].card = t_card;
	legacy_instance->targets[1].player = 0;
	legacy_instance->targets[1].card = 0;
	legacy_instance->counter_power = 0;
	legacy_instance->counter_toughness = 0;
	legacy_instance->targets[3].player = PAUE_END_AT_EOT;
	legacy_instance->targets[4].player = 1;
	legacy_instance->targets[5].player = num_additional;
	return legacy_card;
}

void pump_creatures_until_eot(int player, int card, int t_player, int alternate_legacy_text_number, int power, int toughness, int ability, int sp_ability, test_definition_t *this_test /* optional */){

	int i, count;
	int test_score = this_test ? new_get_test_score(this_test) : 0;
	card_instance_t* instance = get_card_instance(player, card);
	if (instance->internal_card_id == activation_card){
		player = instance->parent_controller;
		card = instance->parent_card;
	}

	for(i=0; i<2; i++){
		if( t_player==2 || i==t_player ){
			int shs_ability = ability, shs_sp_ability = sp_ability;
			if (ability || sp_ability){
				get_sleighted_hacked_suppressed_ability(player, card, i, &shs_ability, &shs_sp_ability);
			}
			pump_ability_t pump;
			default_pump_ability_definition(player, card, &pump, power, toughness, shs_ability, shs_sp_ability);
			if (!(sp_ability & SP_KEYWORD_DOES_NOT_END_AT_EOT))
				pump.paue_flags = PAUE_END_AT_EOT;

			for (count = active_cards_count[i]-1; count >= 0; --count){
				if( (instance = in_play(i, count)) && is_what(i, count, TYPE_CREATURE) &&
					( !this_test ||
					  (( this_test->not_me == 0 || (this_test->not_me == 1 && !(i == player && count == card)) ) &&
					   new_make_test_in_play(i, count, test_score, this_test)
					) ) &&
					!(instance->state & STATE_CANNOT_TARGET)
				  ){
					int legacy = pump_ability_until_eot_with_precomputed_sleight_hack_suppress(player, card, i, count, &pump);
					if (alternate_legacy_text_number > 0){
						alternate_legacy_text(alternate_legacy_text_number, player, legacy);
					}
				}
			}
		}
	}
}

void pump_creatures_until_eot_no_repeat(int player, int card, int t_player, int alternate_legacy_text_number, int ability, int sp_ability, test_definition_t *this_test /* optional */){

	int i, count;
	int test_score = this_test ? new_get_test_score(this_test) : 0;

	card_instance_t* instance = get_card_instance(player, card);
	if (instance->internal_card_id == activation_card){
		player = instance->parent_controller;
		card = instance->parent_card;
	}

	for(i=0; i<2; i++){
		if( t_player==2 || i==t_player ){
			int shs_ability = ability, shs_sp_ability = sp_ability;
			if (ability || sp_ability){
				get_sleighted_hacked_suppressed_ability(player, card, i, &shs_ability, &shs_sp_ability);
			}
			pump_ability_t pump;
			default_pump_ability_definition(player, card, &pump, 0, 0, shs_ability, shs_sp_ability);
			if (!(sp_ability & SP_KEYWORD_DOES_NOT_END_AT_EOT))
				pump.paue_flags = PAUE_END_AT_EOT;

			for (count = active_cards_count[i]-1; count >= 0; --count){
				if( (instance = in_play(i, count)) && is_what(i, count, TYPE_CREATURE) &&
					( !this_test ||
					  (( this_test->not_me == 0 || (this_test->not_me == 1 && !(i == player && count == card)) ) &&
					   new_make_test_in_play(i, count, test_score, this_test)
					) ) &&
					!(instance->state & STATE_CANNOT_TARGET)
				  ){
					if ((instance->regen_status & shs_ability) == (uint32_t)shs_ability
						&& (get_special_abilities_by_instance(instance) & shs_sp_ability) == shs_sp_ability
						&& find_repeat_legacy_effect(player, card, legacy_effect_pump_ability_until_eot, i, count) != -1
					   ){
						continue;
					}

					int legacy = pump_ability_until_eot_with_precomputed_sleight_hack_suppress(player, card, i, count, &pump);
					if (alternate_legacy_text_number > 0){
						alternate_legacy_text(alternate_legacy_text_number, player, legacy);
					}
				}
			}
		}
	}
}

void pump_creatures_until_eot_merge_pt_alternate_legacy_text(int player, int card, int t_player, int power, int toughness, test_definition_t *this_test /* optional */, int alt_text_number)
{
  int p, c;
  int test_score = this_test ? new_get_test_score(this_test) : 0;
  card_instance_t* instance;
  for (p = 0; p < 2; ++p)
	if (t_player == ANYBODY || t_player == p)
	  for (c = active_cards_count[p]-1; c >= 0; --c)
		if ((instance = in_play(p, c))
			&& is_what(p, c, TYPE_CREATURE)
			&& (!this_test
				|| ((this_test->not_me == 0 || (this_test->not_me == 1 && !(p == player && c == card)))
					&& (new_make_test_in_play(p, c, test_score, this_test))))
			&& !(instance->state & STATE_CANNOT_TARGET))
		  {
			if (alt_text_number > 0)
			  pump_until_eot_merge_previous_alt(player, card, p, c, power, toughness, alt_text_number);
			else
			  pump_until_eot_merge_previous(player, card, p, c, power, toughness);
		  }
}

void pump_creatures_until_eot_merge_pt(int player, int card, int t_player, int power, int toughness, test_definition_t *this_test /* optional */)
{
  pump_creatures_until_eot_merge_pt_alternate_legacy_text(player, card, t_player, power, toughness, this_test, 0);
}

int pump_subtype_until_eot(int player, int card, int t_player, int subtype, int power, int toughness, int ability, int sp_ability ){
	// subtype = -1 --> pump all creatures.  But you should just call pump_creatures_until_eot() instead then.

	test_definition_t this_test;
	new_default_test_definition(&this_test, TYPE_CREATURE, "");
	if( subtype > 0 ){
		this_test.subtype = subtype;
	}
	pump_creatures_until_eot(player, card, t_player, 0, power, toughness, ability, sp_ability, &this_test);
	return 0;
}

void pump_color_until_eot(int player, int card, int t_player, int clr, int power, int toughness, int ability, int sp_ability ){
	// clr = -1 --> pump all creatures

	test_definition_t this_test;
	default_test_definition(&this_test, TYPE_CREATURE);
	if( clr > 0 ){
		this_test.color = clr;
	}
	pump_creatures_until_eot(player, card, t_player, 0, power, toughness, ability, sp_ability, &this_test);
}

int enters_the_battlefield_as_copy_of_any(int player, int card, event_t event, target_definition_t* td, const char* prompt)
{
  target_t tgt = { -1, -1 };
  if (event == EVENT_RESOLVE_SPELL)
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  instance->state |= STATE_OUBLIETTED;
	  int ok = pick_target(td, prompt);
	  instance->state &= ~STATE_OUBLIETTED;
	  if (ok)
		{
		  instance->number_of_targets = 0;
		  if (instance->targets[0].card != card || instance->targets[0].player != player)	// didn't pick self
			tgt = instance->targets[0];	// struct copy
		}
	  else
		cancel = 0;
	}

  enters_the_battlefield_as_copy_of(player, card, event, tgt.player, tgt.card);

  return tgt.card >= 0;
}

void shapeshift_all(int src_player, int src_card, int t_player, test_definition_t* test, int turn_into_player, int turn_into_card, int mode)
{
  int test_score = new_get_test_score(test);

  int num_affected = 0;
  char marked[2][151] = {{0}};
  int is_legend = is_legendary(turn_into_player, turn_into_card);

  int p, c, t;
  for (p = 0; p <= 1; ++p)
	if (p == t_player || t_player == ANYBODY)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (in_play(p, c)
			&& !(test->not_me == 1 && c == src_card && p == src_player)
			&& new_make_test_in_play(p, c, test_score, test))
		  {
			marked[p][c] = 1;
			++num_affected;
		  }

  for (t = 0; t <= 1; ++t)
	{
	  p = t == 0 ? current_turn : 1-current_turn;
	  if (p == t_player || t_player == ANYBODY)
		for (c = 0; c < active_cards_count[p]; ++c)
		  if (marked[p][c] && in_play(p, c))
			real_shapeshift_target(src_player, src_card, p, c, turn_into_player, turn_into_card, mode);
	}

  if (num_affected > 0 && is_legend)
	for (p = 0; p <= 1; ++p)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (marked[p][c] && in_play(p, c) && is_legendary(p, c))
		  {
			verify_legend_rule(p, c, get_id(p, c));
			goto break2;	// Only need to call once, since they'll all be the same id
		  }
 break2:;
}

static int new_specific_cip_impl(int controller_of_trigger, event_t event, int trigger_mode, type_t type,
								test_definition_t *test, int triggering_player, int triggering_card )
{

	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && reason_for_trigger_controller == trigger_cause_controller ){
		if( triggering_player != -1 && triggering_card != -1 ){
			if( ! affect_me(triggering_player, triggering_card) ){
				return 0;
			}
		}
		else{
			if( ! affect_me(trigger_cause_controller, trigger_cause) ){
				return 0;
			}
		}

		if( controller_of_trigger != ANYBODY && trigger_cause_controller != controller_of_trigger ){
			return 0;
		}

		if( check_for_cip_effects_removal(trigger_cause_controller, trigger_cause) ){
			return 0;
		}

		if( type && ! is_what(trigger_cause_controller, trigger_cause, type) ){
			return 0;
		}

		if( test != NULL ){
			if( ! new_make_test_in_play(trigger_cause_controller, trigger_cause, -1, test) ){
				return 0;
			}
			if( test->not_me == 1 && trigger_cause_controller == triggering_player && trigger_cause == triggering_card ){
				return 0;
			}
		}

		if(event == EVENT_TRIGGER){
			if( trigger_mode == RESOLVE_TRIGGER_DUH ){
				trigger_mode = duh_mode(triggering_player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				if( triggering_player != -1 && triggering_card != -1 ){
					card_instance_t* instance = get_card_instance(triggering_player, triggering_card);
					instance->targets[1].player = trigger_cause_controller;
					instance->targets[1].card = trigger_cause;
				}
				get_card_instance(trigger_cause_controller, trigger_cause)->regen_status |= KEYWORD_RECALC_POWER|KEYWORD_RECALC_TOUGHNESS;
				return 1;
		}
	}
	return 0;
}

int specific_cip(int player, int card, event_t event, int t_player, int trigger_mode, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5)
{
  if (trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) && reason_for_trigger_controller == player)
	{
	  test_definition_t test;
	  new_default_test_definition(&test, type, "");
	  test.type_flag = flag1;
	  test.subtype = subtype;
	  test.subtype_flag = flag2;
	  test.color = color;
	  test.color_flag = flag3;
	  test.id = id;
	  test.id_flag = flag4;
	  test.cmc = cc;
	  test.cmc_flag = flag5;
	  return new_specific_cip(player, card, event, t_player, trigger_mode, &test);
	}
  else
	return 0;
}

int new_specific_cip(int player, int card, event_t event, int t_player, int trigger_mode, test_definition_t *this_test){
	return new_specific_cip_impl(player, event, trigger_mode, 0, this_test, player, card);
}

int new_specific_cip_global(int player, event_t event, int trigger_mode, type_t type, test_definition_t *this_test,
							int triggering_player, int triggering_card )
{
	return new_specific_cip_impl(player, event, trigger_mode, type, this_test, triggering_player, triggering_card);
}


/* Activated-ability core. */

int cannot_attack(int player, int card, event_t event){

	if (event == EVENT_ABILITIES && affect_me(player, card)
		&& player >= 0 && card >= 0){	// mainly for effect_cannot_attack() above, so it doesn't do anything if not attached
		card_instance_t *instance = get_card_instance(player, card);
		instance->token_status |= STATUS_CANT_ATTACK;
	}
	return 0;
}

static int get_cost_mod_for_activated_abilities_impl(int player, int card, int orig_cost, int black, int blue, int green, int red, int white, int mana_ability){
	// uses "targets[17].card" as storage
	// bit 12-15 --> -1 colorless mana (min 1) x bit set
	// bit 16-19 --> -2 colorless mana (min 1) x bit set
	// bit 20-23 --> +2 colorless mana x bit set
	// bit 24-27 --> +3 colorless mana x bit set
	// bit 28-32 --> +1 colorless mana x bit set
	card_instance_t *instance = get_card_instance(player, card);
	int result = orig_cost;
	if( result < 0 ){
		result = 0;
	}
	if( instance->targets[17].card > (1<<11) ){
		int i;
		// The +2 slots are set by Suppression Field, which exempts mana abilities.
		for(i=20; !mana_ability && i<24; i++){
			if( instance->targets[17].card & (1<<i) ){
				result+=2;
			}
		}
		for(i=24; i<28; i++){
			if( instance->targets[17].card & (1<<i) ){
				result+=3;
			}
		}
		for(i=28; i<32; i++){
			if( instance->targets[17].card & (1<<i) ){
				result++;
			}
		}
		if( result > 0 ){
			for(i=12; i<16; i++){
				if( instance->targets[17].card & (1<<i) ){
					result--;
				}
			}
			for(i=16; i<20; i++){
				if( instance->targets[17].card & (1<<i) ){
					result -= 2;
				}
			}
			if( result < 0 ){
				result = 0;
			}
			if (!result && !black && !blue && !green && !red && !white && orig_cost > 0){
				result = 1;
			}
		}
	}
	if( result == 0 && orig_cost < 0 ){
		return orig_cost;
	}
	return result;
}

int get_cost_mod_for_activated_abilities(int player, int card, int orig_cost, int black, int blue, int green, int red, int white){
	return get_cost_mod_for_activated_abilities_impl(player, card, orig_cost, black, blue, green, red, white, 0);
}

int generic_shade_amt_can_pump(int player, int card, int pump, int life_to_pay, int cless, int black, int blue, int green, int red, int white, int limit)
{
  if (pump <= 0 || !can_use_activated_abilities(player, card))
	return 0;

  int amt;

  cless = get_cost_mod_for_activated_abilities(player, card, cless, black, blue, green, red, white);

  switch (!!cless + !!black + !!blue + !!green + !!red + !!white)
	{
	  case 0:	// No mana requirement.  Sure hope there's a life requirement or limit is set.
		amt = 99;	// sic, not life[player] / life_to_pay, nor even life[player]
		break;

	  case 1:	// Exactly one color of mana
		if (cless)
		  amt = has_mana(player, COLOR_ANY, 1) / cless;
		else if (black)
		  amt = has_mana(player, COLOR_BLACK, 1) / black;
		else if (blue)
		  amt = has_mana(player, COLOR_BLUE, 1) / blue;
		else if (green)
		  amt = has_mana(player, COLOR_GREEN, 1) / green;
		else if (red)
		  amt = has_mana(player, COLOR_RED, 1) / red;
		else // if (white)
		  amt = has_mana(player, COLOR_WHITE, 1) / white;
		break;

	  default:	// Two or more colors of mana.  Have to do this the hard way.
		// First, establish an upper bound.
		// Can't be more than (total mana available) / (total mana per activation)
		;int upper_bound = has_mana(player, COLOR_ANY, 1) / (cless + black + blue + green + red + white);

		// Can't be more than (total mana of a given color available) / (mana of that color per activation)
#define CHECK_COLOR(chg, col) do						\
		  {												\
			if (chg)									\
			  {											\
				int c = has_mana(player, col, 1) / chg;	\
				upper_bound = MIN(upper_bound, c);		\
			  }											\
		  } while (0)

		CHECK_COLOR(black, COLOR_BLACK);
		CHECK_COLOR(blue, COLOR_BLUE);
		CHECK_COLOR(green, COLOR_GREEN);
		CHECK_COLOR(red, COLOR_RED);
		CHECK_COLOR(white, COLOR_WHITE);
#undef CHECK_COLOR

		if (upper_bound <= 0)
		  return 0;

		// Might still be less than that.  Consider an activation cost of |R|G, with one Taiga and eight Swamps in play.

		int lower_bound = 0;

		while (upper_bound != lower_bound)
		  {
			int mid = (upper_bound + lower_bound + 1) / 2;
			if (has_mana_multi(player, cless*mid, black*mid, blue*mid, green*mid, red*mid, white*mid))
			  lower_bound = mid;
			else
			  upper_bound = mid - 1;
		  }

		if (upper_bound <= 0)
		  return 0;

		amt = upper_bound * pump;

		break;
	}

  if (life_to_pay > 0)
	{
	  if (!can_pay_life(player, 1))
		return 0;

	  int amt_life = (life[player] - 1) / life_to_pay;
	  if (amt_life <= 0)
		return 0;
	  else if (amt_life < amt)
		amt = amt_life;
	}

  if (limit >= 0 && amt > limit)
	amt = limit;

  return amt * pump;
}

static void count_for_gfp_ability_and_store_values_impl(int player, int card, int event,
                                                        int t_player, int type,
                                                        test_definition_t *this_test,
                                                        CardPairFunction extra_check, int mode,
                                                        int storage_location)
{
  char *counter_byte;
  card_instance_t *instance;
  int result;
  int value;
  card_instance_t *affected_instance;
  unsigned int player_00;
  int count;
  int multiplier;
  unsigned int bits;
  int csvids[3];
  value = affected_card;
  result = affected_card_controller;
  if (event != 0x77)
  {
    return;
  }

  instance = in_play(affected_card_controller, affected_card);
  if (instance == NULL)
  {
    return;
  }
  instance = get_card_instance(result, value);
  if ((instance->ext->special_flags2 & SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE) != 0)
  {
    return;
  }
  instance = get_card_instance(result, value);
  if (instance->kill_code < KILL_BURY || instance->kill_code > KILL_SACRIFICE)
  {
    return;
  }
  if (mode & 0x20)
  {
    instance = get_card_instance(affected_card_controller, affected_card);
    if (t_player == 2 || t_player != (instance->state >> 0xc & 1))
      return;
  }
  else if (t_player != 2 && t_player != affected_card_controller)
    return;
  if (this_test)
  {
    if (this_test->not_me == 1 && card == affected_card && player == affected_card_controller)
      return;
    if (type && !is_what(affected_card_controller, affected_card, type))
      return;
    if (!new_make_test_in_play(affected_card_controller, affected_card, -1, this_test))
      return;
  }
  else if (type && !is_what(affected_card_controller, affected_card, type))
    return;
  if ((extra_check != (CardPairFunction)0x0) &&
      (result = (*extra_check)(affected_card_controller, affected_card), result == 0))
  {
    return;
  }
  result = check_for_death_trigger_removal(affected_card_controller, affected_card);
  if (result != 0)
  {
    return;
  }
  instance = get_card_instance(player, card);
  if (instance->targets[0xb].player < 0)
  {
    instance->targets[0xb].player = 0;
  }
  value = is_token(affected_card_controller, affected_card);
  result = affected_card;
  player_00 = affected_card_controller;
  if ((!value && (mode & 0x400)) || (value && !(mode & 0x400) && (mode & 0x40)))
    return;
  if ((mode & 0x189fU) != 0)
  {
    if ((mode & 0x10U) == 0)
    {
      if (instance->targets[storage_location].player < 0)
      {
        instance->targets[storage_location].player = 0;
      }
      if ((mode & 1U) != 0)
      {
        value = get_abilities(player_00, result, EVENT_POWER, -1);
        result = affected_card;
        instance->targets[storage_location].player =
            instance->targets[storage_location].player + (card_counts[player][CCOUNTS_TEYSA_KARLOV] + 1) * value;
        player_00 = affected_card_controller;
      }
      if ((mode & 2U) != 0)
      {
        result = get_abilities(player_00, result, EVENT_TOUGHNESS, -1);
        player_00 = affected_card_controller;
        instance->targets[storage_location].player =
            instance->targets[storage_location].player + (card_counts[player][CCOUNTS_TEYSA_KARLOV] + 1) * result;
        result = affected_card;
      }
      if ((mode & 4U) != 0)
      {
        value = get_cmc(player_00, result);
        count = is_what(affected_card_controller, affected_card, 2);
        result = affected_card;
        multiplier = 1;
        if (count != 0)
        {
          multiplier = card_counts[player][CCOUNTS_TEYSA_KARLOV] + 1;
        }
        instance->targets[storage_location].player =
            instance->targets[storage_location].player + multiplier * value;
        player_00 = affected_card_controller;
      }
      if ((mode & 8U) != 0)
      {
        bits = get_color(player_00, result);
        result = affected_card;
        instance->targets[storage_location].player =
            instance->targets[storage_location].player | bits;
        player_00 = affected_card_controller;
      }
      if ((mode & 0x800U) != 0)
      {
        result = count_counters(player_00, result, COUNTER_FUNGUS);
        player_00 = affected_card_controller;
        instance->targets[storage_location].player =
            instance->targets[storage_location].player + (card_counts[player][CCOUNTS_TEYSA_KARLOV] + 1) * result;
        result = affected_card;
      }
    }
    else
    {
      value = (unsigned int)(unsigned char)instance->targets[0xb].player + storage_location;
      result = get_id(affected_card_controller, affected_card);
      bool melded = result == 0x3eae ||
                    (result = get_id(affected_card_controller, affected_card), result == 0x3ef4);
      if (!melded)
      {
        result = get_id(affected_card_controller, affected_card);
        melded = result == 0x3efb;
      }
      count = melded ? 2 : 1;
      if (melded)
        *(char *)&instance->targets[11].player = (char)instance->targets[11].player + 1;
      unmeld(result, csvids + 1, csvids + 2);
      if ((value < 0xb) && ((t_player == 2 || ((mode & 0x80U) != 0))))
      {
        do
        {
          affected_instance = get_card_instance(affected_card_controller, affected_card);
          instance->targets[value].player = affected_instance->state >> 0xc & 1;
          result = get_internal_card_id_from_csv_id(csvids[count]);
          instance->targets[value].card = result;
          if ((mode & 0x1000U) != 0)
          {
            result = get_original_internal_card_id(affected_card_controller, affected_card);
            instance->targets[value].player = instance->targets[value].player | result << 4;
          }
          value = value + 1;
          count = count + -1;
          player_00 = affected_card_controller;
          result = affected_card;
        } while ((count != 0) && (value < 0xb));
      }
      else
      {
        player_00 = affected_card_controller;
        result = affected_card;
        if (storage_location < 0xb)
        {
          do
          {
            if (instance->targets[storage_location].player == -1)
            {
              result = get_internal_card_id_from_csv_id(csvids[count]);
              instance->targets[storage_location].player = result;
              --count;
            }
            else if (instance->targets[storage_location].card == -1)
            {
              result = get_internal_card_id_from_csv_id(csvids[count]);
              instance->targets[storage_location].card = result;
              --count;
            }
            else
            {
              storage_location = storage_location + 1;
            }
            player_00 = affected_card_controller;
            result = affected_card;
          } while ((storage_location < 0xb) && (count != 0));
        }
      }
    }
  }
  if ((mode & 0x300U) == 0)
  {
    *(char *)&instance->targets[0xb].player = (char)instance->targets[0xb].player + '\x01';
    result = is_what(player_00, result, 2);
  }
  else
  {
    bits = player_00;
    if ((mode & 0x100U) != 0)
    {
      affected_instance = get_card_instance(player_00, result);
      player_00 = affected_instance->state >> 0xc & 1;
      result = affected_card;
      bits = affected_card_controller;
    }
    if (player_00 == 1)
    {
      SET_BYTE1(instance->targets[0xb].player) =
          (char)SET_BYTE1(instance->targets[0xb].player) + '\x01';
      result = is_what(bits, result, 2);
      if ((result != 0) && ((mode & 0x10U) == 0))
      {
        counter_byte = (char *)&SET_BYTE1(instance->targets[0xb].player);
        *counter_byte = *counter_byte + card_counts[player][CCOUNTS_TEYSA_KARLOV];
      }
      instance->targets[11].card = 0;
      return;
    }
    *(char *)&instance->targets[0xb].player = (char)instance->targets[0xb].player + '\x01';
    result = is_what(bits, result, 2);
  }
  if ((result != 0) && ((mode & 0x10U) == 0))
  {
    *(uint8_t *)&instance->targets[0xb].player =
        (char)instance->targets[0xb].player + card_counts[player][CCOUNTS_TEYSA_KARLOV];
  }
  instance->targets[0xb].card = 0;
  return;
}

void count_for_gfp_ability_and_store_values_extra(int player, int card, int event, int t_player, int type, int(*extra_check)(int player, int card), int mode, int storage_location){
	count_for_gfp_ability_and_store_values_impl(player, card, event, t_player, type, NULL, extra_check, mode, storage_location);
}

void count_for_gfp_ability_and_store_values(int player, int card, int event, int t_player, int type, test_definition_t *this_test/*optional*/, int mode, int storage_location){
	count_for_gfp_ability_and_store_values_impl(player, card, event, t_player, type, this_test, NULL, mode, storage_location);
}

void count_for_gfp_ability(int player, int card, int event, int t_player, int type, test_definition_t *this_test/*optional*/){
	count_for_gfp_ability_and_store_values_impl(player, card, event, t_player, type, this_test, NULL, 0, 0);
}

int resolve_gfp_ability(int player, int card, event_t event, resolve_trigger_t trig_mode){
	card_instance_t *instance;
	if( trigger_condition == TRIGGER_GRAVEYARD_FROM_PLAY && player == reason_for_trigger_controller && (instance = in_play(player, card)) != NULL && instance->targets[11].player > 0 &&
		affect_me(player, card ) ){
		if(event == EVENT_TRIGGER){
			if (trig_mode == RESOLVE_TRIGGER_DUH){
				trig_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trig_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				int num = instance->targets[11].player;
				instance->targets[11].card = num;	// Squander this data for all cards to maintain backward compatibility
				instance->targets[11].player = 0;
				return num;
		}
		else if (event == EVENT_END_TRIGGER){
				instance->targets[11].player = 0;
		}
	}
	return 0;
}

static int charge_mana_from_id_steps(int player, int card, event_t event, int csvid, int cost_mod);

int charge_mana_from_id_with_cost_mod(int player/*to_charge*/, int card/*to_charge_for - optional; set to -1 to omit*/, event_t event, int csvid, int cost_mod)
{
  // Paying a card's cost is paying to cast it.
  int previous = set_paying_for_spell(1);
  int result = charge_mana_from_id_steps(player, card, event, csvid, cost_mod);
  set_paying_for_spell(previous);
  return result;
}

static int charge_mana_from_id_steps(int player, int card, event_t event, int csvid, int cost_mod)
{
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
	  rval = charge_phyrexian_mana(player, card, event, orig_cless, cp->req.req_black, cp->req.req_blue, cp->req.req_green, cp->req.req_red, cp->req.req_white, is_artifact);
	}
  else
	{
	  int cless;
	  if (card >= 0)
		cless = get_updated_casting_cost_with_cost_mod(player, card, -1, event, orig_cless, cost_mod);
	  else
		cless = get_updated_casting_cost_with_cost_mod(player, -1, iid, event, orig_cless, cost_mod);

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

/* Attack counts may use a 32-bit target field or the pointer-sized info slot. */
static int32_t read_attack_count(card_instance_t *instance, int32_t *storage)
{
  return storage ? *storage : (int32_t)instance->info_slot;
}

static void write_attack_count(card_instance_t *instance, int32_t *storage, int32_t count)
{
  if (storage)
    *storage = count;
  else
    instance->info_slot = count;
}

void store_attackers(int player, int card, event_t event, declare_attackers_trigger_t mode, int attacker_player, int attacker_card, test_definition_t* test)
{
	if (event == EVENT_DECLARE_ATTACKERS && !(is_humiliated(player, card, AL_TRIG)))
	{
	  if (attacker_player != current_turn && attacker_player != ANYBODY)
		return;

	  if (number_of_attackers_declared == 0)
		return;

	  card_instance_t* instance = get_card_instance(player, card);
	  int32_t* storage = ((mode & DAT_STORE_IN_INFO_SLOT) ? NULL
						  : (mode & DAT_STORE_IN_TARGETS_3) ? &instance->targets[3].player
						  : &instance->targets[1].player);
	  if (read_attack_count(instance, storage) < 0)
		write_attack_count(instance, storage, 0);

	  if ((mode & DAT_ATTACKS_ALONE) && number_of_attackers_declared != 1)
		return;

	  if ((mode & DAT_ATTACKS_WITH_3_OR_MORE) && number_of_attackers_declared < 3)
		return;

	  if( test != NULL ){
		  test->state |= STATE_ATTACKING;
		  if( check_battlefield_for_special_card(player, card, current_turn, CBFSC_GET_COUNT, test) < test->qty )
			return;
	}
	  if ((mode & DAT_ATTACKS_WITH_2_OR_MORE) && number_of_attackers_declared < 2){
		return;
	  }

		if ( mode & DAT_BATTALION ){
			if( number_of_attackers_declared < 3){
				return;
			}
			if( ! is_attacking(attacker_player, attacker_card) ){
				return;
			}
		}

	  unsigned char* attackers = (unsigned char*)(&instance->targets[2].player);

	  int c, begin, last;
	  if (attacker_card >= 0)
		begin = last = attacker_card;
	  else
		{
		  begin = 0;
		  last = active_cards_count[current_turn] - 1;
		}

	  for (c = begin; c <= last; ++c)
		if (in_play_and_attacking(current_turn, c)
			&& !((mode & DAT_ATTACKS_PLAYER) && check_special_flags(current_turn, c, SF_ATTACKING_PWALKER))
			&& !((mode & DAT_ATTACKS_PLANESWALKER) && !check_special_flags(current_turn, c, SF_ATTACKING_PWALKER))
			&& (!test
				|| ((test->not_me == 0 || (test->not_me == 1 && !(current_turn == player && c == card)))
					&& new_make_test_in_play(current_turn, c, -1, test))))
		  {
			if ((mode & DAT_TRACK) && read_attack_count(instance, storage) < 64)
			  attackers[read_attack_count(instance, storage)] = c;

			write_attack_count(instance, storage, read_attack_count(instance, storage) + 1);
		  }
	}

	if( event == EVENT_CLEANUP ){
		card_instance_t* instance = get_card_instance(player, card);
		int32_t* storage = ((mode & DAT_STORE_IN_INFO_SLOT) ? NULL
							: (mode & DAT_STORE_IN_TARGETS_3) ? &instance->targets[3].player
							: &instance->targets[1].player);
		write_attack_count(instance, storage, 0);
	}
}


int charge_mana_from_id_with_cost_mod(int player, int card, event_t event, int csvid, int cost_mod);

int resolve_declare_attackers_trigger(int player, int card, event_t event, declare_attackers_trigger_t mode){
  // Stores an internal count of attackers in (player,card)->targets[1].player; returns that amount.
  if (xtrigger_condition() == XTRIGGER_ATTACKING && affect_me(player, card) && reason_for_trigger_controller == player && !(is_humiliated(player, card, AL_TRIG)))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  int32_t* storage = ((mode & DAT_STORE_IN_INFO_SLOT) ? NULL
						  : (mode & DAT_STORE_IN_TARGETS_3) ? &instance->targets[3].player
						  : &instance->targets[1].player);
	  if (read_attack_count(instance, storage) <= 0)
		return 0;

	  if (event == EVENT_TRIGGER)
		{
		  int trigger_mode = mode & ((1<<4) - 1);

		  if (trigger_mode == DAT_RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? DAT_RESOLVE_TRIGGER_MANDATORY : DAT_RESOLVE_TRIGGER_OPTIONAL;
		  else if (trigger_mode == 0)
			trigger_mode = DAT_RESOLVE_TRIGGER_MANDATORY;

		  event_result |= trigger_mode;
		}

	  if (event == EVENT_RESOLVE_TRIGGER)
		{
		  if (mode & DAT_SEPARATE_TRIGGERS)
			{
			  unsigned char* attackers = (unsigned char*)(&instance->targets[2].player);
			  int c = attackers[read_attack_count(instance, storage)];
			  if (read_attack_count(instance, storage) > 1){
				  instance->state &= ~STATE_PROCESSING;
			  }
			  write_attack_count(instance, storage, read_attack_count(instance, storage) - 1);
			  return c + 1;
			}
		  else
			{
			  int amt = read_attack_count(instance, storage);
			  write_attack_count(instance, storage, 0);
			  return amt;
			}
		}

	  if (event == EVENT_END_TRIGGER)
		write_attack_count(instance, storage, 0);
	}

  return 0;
}


/* Specialized activation costs. */
int declare_attackers_trigger(int player, int card, event_t event, declare_attackers_trigger_t mode, int attacker_player, int attacker_card)
{
	store_attackers(player, card, event, mode, attacker_player, attacker_card, NULL);
	return resolve_declare_attackers_trigger(player, card, event, mode);
}

int when_attacks_pump_self(int player, int card, event_t event, int power, int toughness)
{
  if (declare_attackers_trigger(player, card, event, 0, player, card))
    pump_until_eot_merge_previous(player, card, player, card, power, toughness);

  if (event == EVENT_POW_BOOST && current_turn == player && current_phase <= PHASE_DECLARE_ATTACKERS
	  && power > 0 && !(is_humiliated(player, card, AL_TRIG)))
	return power;

  if (event == EVENT_TOU_BOOST && current_turn == player && current_phase <= PHASE_DECLARE_ATTACKERS
	  && toughness > 0 && !(is_humiliated(player, card, AL_TRIG)))
	return toughness;

  return 0;
}

int declare_attackers_trigger_test(int player, int card, event_t event, declare_attackers_trigger_t mode, int attacker_player, int attacker_card, test_definition_t* test)
{
	store_attackers(player, card, event, mode, attacker_player, attacker_card, test);
	return resolve_declare_attackers_trigger(player, card, event, mode);
}


/* Attacker/keyword helpers. */

static int charge_mana_for_activated_ability_cost(int player, int card, int cless, int black, int blue, int green, int red, int white, int mana_ability){
	if( check_special_flags2(player, card, SF2_MYCOSYNTH_LATTICE) ){
		cless+=(black+blue+green+red+white);
		black = blue = green = red = white = 0;
	}
	int c1 = get_cost_mod_for_activated_abilities_impl(player, card, cless, black, blue, green, red, white, mana_ability);
	if( check_special_flags2(player, card, SF2_CELESTIAL_DAWN) ){
		white+=(black+blue+green+red);
		black = blue = green = red = 0;
	}
	if( cless == -1 && c1 != cless ){
		charge_mana(player, COLOR_COLORLESS, c1);
		if( spell_fizzled != 1 ){
			charge_mana_multi(player, -1, black, blue, green, red, white);
			if( spell_fizzled != 1 ){
				return 1;
			}
		}
	}
	else{
		if( c1 == 0 && black == 0 && blue == 0 && green == 0 && red == 0 && white == 0 ){
			return 1;
		}
		if( c1 > 0 && artifact_ability_mana[player] > 0 && card >= 0 && is_what(player, card, TYPE_ARTIFACT) ){
			int eligible = MIN(mana_pool[player][COLOR_ARTIFACT], artifact_ability_mana[player]);
			int allowed = MIN(c1, eligible);
			charge_mana_multi_a(player, c1 - allowed, black, blue, green, red, white, allowed);
			if( !spell_fizzled ){
				artifact_ability_mana[player] = MAX(0, eligible - mana_paid[COLOR_ARTIFACT]);
			}
		} else {
			charge_mana_multi(player, c1, black, blue, green, red, white);
		}
		if( spell_fizzled != 1 ){
			return 1;
		}
	}
	return 0;
}

static int charge_mana_for_activated_ability_impl(int player, int card, int cless, int black, int blue, int green, int red, int white, int mana_ability){
	int released = release_myr_mana(player, card);
	int before = released ? mana_pool[player][COLOR_COLORLESS] : 0;
	int result = charge_mana_for_activated_ability_cost(player, card, cless, black, blue, green, red, white, mana_ability);
	finish_myr_payment(player, released, before);
	return result;
}

static int paying_for_ability[2][151];
static int resolving_payments;

void reset_payment_guards(void){
    memset(paying_for_ability, 0, sizeof(paying_for_ability));
    resolving_payments = 0;
}

int is_paying_for_own_ability(int player, int card){
    return player >= 0 && player <= 1 && card >= 0 && card <= 150
        && paying_for_ability[player][card];
}

static int charge_mana_for_ability_guarded(int player, int card, int cless, int black, int blue, int green, int red, int white, int mana_ability){
    if( player < 0 || player > 1 || card < 0 || card > 150 ){
        return charge_mana_for_activated_ability_impl(player, card, cless, black, blue, green, red, white, mana_ability);
    }
    // Prevent recursive self-payment, e.g. Orochi Leafcaller.
    if( paying_for_ability[player][card] >= 2 ){
        spell_fizzled = 1;
        return 0;
    }
    paying_for_ability[player][card]++;
    int result = charge_mana_for_activated_ability_impl(player, card, cless, black, blue, green, red, white, mana_ability);
    paying_for_ability[player][card]--;
    return result;
}

int charge_mana_for_activated_ability(int player, int card, int cless, int black, int blue, int green, int red, int white){
    return charge_mana_for_ability_guarded(player, card, cless, black, blue, green, red, white, 0);
}

int charge_mana_for_mana_ability(int player, int card, int cless, int black, int blue, int green, int red, int white){
    return charge_mana_for_ability_guarded(player, card, cless, black, blue, green, red, white, 1);
}

int charge_mana_for_activated_ability_while_resolving(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white)
{
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	event = EVENT_RESOLVE_TRIGGER;
  put_card_or_activation_onto_stack(player, card, event, 0, 0);
  ldoubleclicked = spell_fizzled = 0;
  int result = charge_mana_for_activated_ability(player, card, colorless, black, blue, green, red, white);
  obliterate_top_card_of_stack();
  return result;
}

static int has_mana_for_activated_ability_cost(int player, int card, int cless, int black, int blue, int green, int red, int white, int mana_ability){
	// This will break if any of these are -1 to indicate {X}
	if( check_special_flags2(player, card, SF2_MYCOSYNTH_LATTICE) ){
		cless+=(black+blue+green+red+white);
		black = blue = green = red = white = 0;
	}
	int c1 = get_cost_mod_for_activated_abilities_impl(player, card, cless, black, blue, green, red, white, mana_ability);
	if( check_special_flags2(player, card, SF2_CELESTIAL_DAWN) ){
		white+=(black+blue+green+red);
		black = blue = green = red = 0;
	}
	if( c1 == 0 && black == 0 && blue == 0 && green == 0 && red == 0 && white == 0 ){
		return 1;
	}
	if( c1 > 0 && artifact_ability_mana[player] > 0 && card >= 0 && is_what(player, card, TYPE_ARTIFACT) ){
		return has_mana_multi(player, MAX(0, c1 - MIN(mana_pool[player][COLOR_ARTIFACT], artifact_ability_mana[player])), black, blue, green, red, white);
	}
	if( has_mana_multi(player, c1, black, blue, green, red, white) ){
		return 1;
	}
	return 0;
}

static int has_mana_for_activated_ability_impl(int player, int card, int cless, int black, int blue, int green, int red, int white, int mana_ability){
	int reserved = reserve_myr_mana(player, card);
	int result = has_mana_for_activated_ability_cost(player, card, cless, black, blue, green, red, white, mana_ability);
	restore_myr_mana(player, reserved);
	return result;
}

int has_mana_for_activated_ability(int player, int card, int cless, int black, int blue, int green, int red, int white){
	return has_mana_for_activated_ability_impl(player, card, cless, black, blue, green, red, white, 0);
}

int has_mana_for_mana_ability(int player, int card, int cless, int black, int blue, int green, int red, int white){
	return has_mana_for_activated_ability_impl(player, card, cless, black, blue, green, red, white, 1);
}

int counterspell_validate(int player, int card, target_definition_t* td /*optional*/, int target_num){
	int valid;
	if (td){
		int old_preferred_controller = td->preferred_controller;
		td->preferred_controller = td->allowed_controller;
		valid = validate_target(player, card, td, target_num);
		td->preferred_controller = old_preferred_controller;
	} else {
		target_definition_t td_default;
		counterspell_target_definition(player, card, &td_default, 0);
		td_default.preferred_controller = 2;
		valid = validate_target(player, card, &td_default, target_num);
	}

	card_instance_t* instance = get_card_instance(player, card);

	if (!valid || !(get_card_instance(instance->targets[target_num].player, instance->targets[target_num].card)->state & STATE_INVISIBLE)){
		cancel = 1;
		return 0;
	}
	return 1;
}

int counterspell(int player, int card, event_t event, target_definition_t* td /*optional*/, int target_num){
	card_instance_t* instance = get_card_instance(player, card);

	if (event == EVENT_CAN_CAST){
		if (card_on_stack_controller != -1){
			target_definition_t td_default;
			if (!td){
				counterspell_target_definition(player, card, &td_default, 0);
				td = &td_default;
			}
			if (target_num < 0){
				target_t old_target = instance->targets[0];	// struct copy
				instance->targets[0].player = card_on_stack_controller;
				instance->targets[0].card = card_on_stack;

				int result = would_validate_target(player, card, td, 0);

				instance->targets[0] = old_target;	// struct copy

				return result ? 99 : 0;
			} else {
				instance->targets[target_num].player = card_on_stack_controller;
				instance->targets[target_num].card = card_on_stack;
				if (instance->number_of_targets <= target_num){
					instance->number_of_targets = target_num + 1;
				}

				if (would_validate_target(player, card, td, target_num)){
					return 99;
				}
			}
		}
	}
	else if (event == EVENT_CAST_SPELL && affect_me(player, card) ){
		if (card_on_stack_controller == -1){
			cancel = 1;
		}
		else {
			instance->targets[target_num].player = card_on_stack_controller;
			instance->targets[target_num].card = card_on_stack;
			if (instance->number_of_targets <= target_num){
				instance->number_of_targets = target_num + 1;
			}
		}
		ai_modifier -= 36;
	}
	else if (event == EVENT_CAN_CHANGE_TARGET){
		if( ! check_state(player, card, STATE_CANNOT_TARGET) ){
			return 1;
		}
	}
	else if (event == EVENT_CHANGE_TARGET){
			// in the current Manalink, Counterspell-like cards could only change target by targetting themselves
			// Which is an invalid target for plenty of them.  Consider Remove Soul.
		instance->targets[9].player = player;
		instance->targets[9].card = card;
		instance->targets[target_num].player = player;
		instance->targets[target_num].card = card;
	}
	else if (event == EVENT_CAN_COUNTER && raw_mana_available[player][COLOR_BLUE] >= 2){
		ai_modifier += 24;
	}
	else if (event == EVENT_RESOLVE_SPELL) {
		if (counterspell_validate(player, card, td, target_num)){
			real_counter_a_spell(player, card, instance->targets[target_num].player, instance->targets[target_num].card);
		}
		instance->number_of_targets = 0;
		kill_card(player, card, KILL_DESTROY);
	}
	return 0;
}


/* Entry-trigger helpers. */

extern int split_second_on_stack(void);

static int granted_generic_activated_ability_impl(int granting_player, int granting_card, int granted_to_player,
                                      int granted_to_card, event_t event, int mode, int cless,
                                      int black, int blue, int green, int red, int white,
                                      uint32_t variable_costs, target_definition_t *td,
                                      const char *prompt, ability_loss_t restriction_class)
{
  int old_number_of_targets;
  char counter_cost_mode;
  card_instance_t *instance;
  int result;
  unsigned int untap_cost;
  unsigned int sacrifice_cost;
  card_instance_t *other_instance;
  unsigned int used_abilities;
  target_definition_t *td_00;
  card_instance_t *current_instance;
  unsigned int sacrifice_choice;
  unsigned int state_or_usage;
  unsigned int exclude_source;
  if (event == EVENT_CLEANUP)
  {
    instance = get_card_instance(granting_player, granting_card);
    if (granting_card != affected_card)
    {
      return 0;
    }
    if (granting_player != affected_card_controller)
    {
      return 0;
    }
    if ((mode & 0x2000U) == 0)
    {
      return 0;
    }
    instance->targets[2].player = 0;
    return 0;
  }
  counter_cost_mode = (char)(variable_costs >> 0x18);
  if (event == EVENT_CAN_ACTIVATE)
  {
    instance = get_card_instance(granting_player, granting_card);
    other_instance = get_card_instance(granted_to_player, granted_to_card);
    if ((mode & 1U) != 0)
    {
      result = is_tapped(granted_to_player, granted_to_card);
      if (result != 0)
      {
        return 0;
      }
      current_instance = get_card_instance(granted_to_player, granted_to_card);
      if ((current_instance->ext->special_flags2 & SF2_KATABATIC_WINDS) != 0)
      {
        return 0;
      }
    }
    if ((((mode & 0x80001U) != 0) &&
         (result = is_what(granted_to_player, granted_to_card, 2), result != 0)) &&
        (result = is_sick(granted_to_player, granted_to_card), result != 0))
    {
      return 0;
    }
    if (mode & 0x100U)
    {
      if (can_sorcery_be_played(granted_to_player, EVENT_CAN_ACTIVATE) == 0)
      {
        return 0;
      }
      if (is_what(granted_to_player, granted_to_card, 2) != 0)
      {
        return 0;
      }
      mode = mode | 4;
      td->flags = td->flags | 5;
      cless = get_updated_equip_cost(granted_to_player, granted_to_card, cless);
      mode |= GAA_DO_NOT_RECALCULATE_ACTIVATION_COST;
    }
    if (mode & 4U)
    {
      if (((mode & 0x40000U) == 0) || ((other_instance->state & 0x100000) != 0))
      {
        result = can_target(td);
      }
      else
      {
        current_instance = get_card_instance(granted_to_player, granted_to_card);
        current_instance->state = current_instance->state | 0x100000;
        result = can_target(td);
        current_instance = get_card_instance(granted_to_player, granted_to_card);
        if ((current_instance->state & 0x100000) != 0)
        {
          current_instance->state = current_instance->state & 0xffefffff;
        }
      }
      if (result == 0)
      {
        return 0;
      }
    }
    if (((mode & 0x10U) != 0) &&
        (result = can_sorcery_be_played(granted_to_player, EVENT_CAN_ACTIVATE), result == 0))
    {
      return 0;
    }
    if (((mode & 0x20000020U) != 0) && (hand_count[granted_to_player] < 1))
    {
      return 0;
    }
    if (((mode & 0x40U) != 0) &&
        (result = count_counters(granted_to_player, granted_to_card, COUNTER_P1_P1), result < 1))
    {
      return 0;
    }
    if (((mode & 0x80U) != 0) &&
        (result = count_counters(granted_to_player, granted_to_card, COUNTER_M1_M1), result < 1))
    {
      return 0;
    }
    if (counter_cost_mode == '\x01')
    {
      result = count_counters(granted_to_player, granted_to_card,
                              variable_costs >> 0x10 & COUNTER_invalid);
      if (result < (int)(variable_costs >> 8 & 0xff))
      {
        return 0;
      }
    }
    else if ((counter_cost_mode == '\x02') &&
             (result = count_player_counters(granted_to_player, variable_costs >> 0x10 & 0xff),
              result < (int)(variable_costs >> 8 & 0xff)))
    {
      return 0;
    }
    if (((mode & 0x400U) != 0) &&
        (result = counterspell(granted_to_player, granted_to_card, EVENT_CAN_CAST, td, -1),
         result == 0))
    {
      return 0;
    }
    if ((((mode & 0x2000U) != 0) && (result = instance->targets[2].player, 0 < result)) &&
        ((result >> ((unsigned char)granted_to_player & 0x1f) & 1U) != 0))
    {
      return 0;
    }
    if ((mode & 0x8000U) != 0)
    {
      if (current_phase != 4)
      {
        return 0;
      }
      result = count_upkeeps(granted_to_player);
      if (result < 1)
      {
        return 0;
      }
    }
    if ((mode & 0x10000U) == 0)
    {
      if (((mode & 0x40000000U) != 0) && (current_turn == granted_to_player))
      {
        return 0;
      }
    }
    else
    {
      if (current_turn != granted_to_player)
      {
        return 0;
      }
      if ((mode & 0x40000000U) != 0)
      {
        return 0;
      }
    }
    if (((mode & 0x80000U) != 0) &&
        (result = is_tapped(granted_to_player, granted_to_card), result == 0))
    {
      return 0;
    }
    if (((mode & 0x200U) != 0) &&
        (result = can_sacrifice_as_cost(granted_to_player, 1, 2, 0, 0, 0, 0, 0, 0, 0, -1, 0),
         result == 0))
    {
      return 0;
    }
    if (((mode & 8U) != 0) &&
        (result = can_sacrifice_this_as_cost(granted_to_player, granted_to_card), result == 0))
    {
      return 0;
    }
    if ((((mode & 0x208U) != 0) && ((mode & 0x40000U) != 0)) &&
        (result = count_subtype(granted_to_player, 2, -1), result < 2))
    {
      return 0;
    }
    if (((mode & 0x100000U) != 0) &&
        (((ai_is_speculating == 1 ||
           ((granted_to_player == 1 && (PERSON_IN_SEAT_1 == 0)))) &&
          (instance->targets[2].card == 1))))
    {
      return 0;
    }
    if (('\0' < (char)variable_costs) &&
        (result = can_pay_life_impl(granted_to_player, (int)(char)variable_costs, 1), result == 0))
    {
      return 0;
    }
    if ((mode & 0x400000U) != 0)
    {
      target_definition_t td_default;
      td_00 = td;
      if (td == NULL)
      {
        default_target_definition(granted_to_player, granted_to_card, &td_default, 0);
        td_default.zone = TARGET_ZONE_PLAYERS;
        td_00 = &td_default;
        td_default.allowed_controller = 1 - granted_to_player;
      }
      if (would_validate_arbitrary_target(td_00, 1 - granted_to_player, -1) == 0)
      {
        return 0;
      }
    }
    if (((mode & 0x10000000U) != 0) && (0x14 < current_phase))
    {
      return 0;
    }
    if (((mode & 0x1000U) != 0) && (8 < current_phase - 0x15U))
    {
      return 0;
    }
    if ((mode & 0x800000U) != 0)
    {
      if ((((unsigned int)land_can_be_played >> 8 & 0xff) & 2) == 0)
      {
        return 0;
      }
      if (td == NULL)
      {
        if (!can_regenerate(granted_to_player, granted_to_card))
        {
          return 0;
        }
      }
    }
    if ((mode < 0) && (granted_to_player == 1))
    {
      instance = get_card_instance(1, granted_to_card);
      if ((instance->ext->special_flags & SF_TYPE_ALREADY_CHANGED) != 0)
      {
        return 0;
      }
      if (is_what(1, granted_to_card, 2) != 0)
      {
        return 0;
      }
    }
    if ((mode & 0x800U) == 0)
    {
      if (cless == -2)
      {
        cless = 0;
      }
      result = has_mana_for_activated_ability_impl(granted_to_player, granted_to_card, cless, black,
                                              blue, green, red, white, mode & GAA_MANA_ABILITY);
    }
    else
    {
      if (cless == -2)
      {
        cless = 0;
      }
      result = has_mana_multi(granted_to_player, cless, black, blue, green, red, white);
    }
    if (result != 0)
    {
      if (mode & GAA_MANA_ABILITY)
      {
        if (!can_produce_mana(granted_to_player, granted_to_card))
          return 0;
      }
      else if (split_second_on_stack() || is_humiliated(granted_to_player, granted_to_card, restriction_class))
        return 0;
      if ((((granting_player == granted_to_player) && (granting_card == granted_to_card)) ||
           (result = is_humiliated(granting_player, granting_card, AL_STATIC), result == 0)) &&
          (((unknown62BCEC != 0 && (needed_mana_colors == 0)) || ((mode & 0x200000U) != 0))))
      {
        return (((mode & 0xf800400U) == 0) ? 1U : 99U);
      }
    }
    return 0;
  }
  if (event != EVENT_ACTIVATE)
  {
    return 0;
  }
  target_definition_t td_default;
  hack_what_was_sacced_for_gaa = 0;
  instance = get_card_instance(granting_player, granting_card);
  if ((mode & 0x100U) != 0)
  {
    mode = mode | 4;
    cless = get_updated_equip_cost(granted_to_player, granted_to_card, cless);
    mode |= GAA_DO_NOT_RECALCULATE_ACTIVATION_COST;
  }
  if ((mode & 0x800U) == 0)
  {
    result = 0;
    if (cless != -2)
    {
      result = cless;
    }
    result = charge_mana_for_activated_ability_impl(granted_to_player, granted_to_card, result, black,
                                               blue, green, red, white, mode & GAA_MANA_ABILITY);
    if ((mode & 0x200000U) == 0)
    {
      tapped_for_mana_color = -1;
    }
    if (result == 0)
    {
      return 0;
    }
  }
  else
  {
    pay_mana_xbugrwaU[0] = cless;
    if (cless == -2)
    {
      pay_mana_xbugrwaU[0] = 0;
    }
    pay_mana_xbugrwaU[1] = black;
    pay_mana_xbugrwaU[2] = blue;
    pay_mana_xbugrwaU[3] = green;
    pay_mana_xbugrwaU[4] = red;
    pay_mana_xbugrwaU[5] = white;
    charge_mana(granted_to_player, COLOR_COLORLESS, 0);
    if (spell_fizzled == 1)
    {
      if ((mode & 0x200000U) != 0)
      {
        return 0;
      }
      tapped_for_mana_color = -1;
      return 0;
    }
    if ((mode & 0x200000U) == 0)
    {
      tapped_for_mana_color = -1;
    }
  }
  if (cless == -2)
  {
    result = charge_mana_for_multi_x(granted_to_player, 0, 2);
    instance->info_slot = result / 2;
  }
  else if (((cless + 2U < 2) || (black == -1)) ||
           ((blue == -1 || ((green == -1 || red == -1 || (white == -1))))))
  {
    instance->info_slot = x_value;
  }
  exclude_source = mode & 0x40000;
  if (exclude_source != 0)
  {
    other_instance = get_card_instance(granted_to_player, granted_to_card);
    other_instance->state = other_instance->state | 0x100000;
  }
  sacrifice_choice = 0;
  untap_cost = mode & 0x80000;
  sacrifice_cost = mode & 0x200;
  if (sacrifice_cost)
  {
    test_definition_t test;
    new_default_test_definition(&test, 2, "Select a creature to sacrifice.");
    sacrifice_choice = new_sacrifice(granted_to_player, granted_to_card, granted_to_player,
                                     SAC_RETURN_CHOICE | SAC_AS_COST | SAC_JUST_MARK, &test);
    if (!sacrifice_choice)
      spell_fizzled = 1;
  }
  if (!sacrifice_cost || sacrifice_choice)
    do
    {
      if (mode & 4U)
      {
        if ((mode & 2U) == 0)
        {
          load_text(NULL, prompt);
          prompt = text_lines[0];
        }
        target_t tgt;
        other_instance = get_card_instance(td->player, td->card);
        old_number_of_targets = other_instance->number_of_targets;
        result = select_target(td->player, td->card, td, prompt, &tgt);
        other_instance->number_of_targets = old_number_of_targets;

        if ((((result != 0) && (((((mode & 0x800000U) == 0 || (granted_to_player != 1)) ||
                                  (result = can_regenerate(tgt.player, tgt.card), result != 0)) &&
                                 (((mode & 0x2000000U) == 0 ||
                                   (current_instance = get_card_instance(tgt.player, tgt.card),
                                    current_instance->damage_target_card == -1)))))) &&
             (((mode & 0x4000000U) == 0 ||
               (current_instance = get_card_instance(tgt.player, tgt.card),
                current_instance->damage_target_card != -1)))) &&
            (((mode & 0x8000000U) == 0 ||
              ((current_instance = get_card_instance(tgt.player, tgt.card),
                current_instance->damage_target_card == -1 &&
                    (current_instance->damage_target_player == granted_to_player))))))
        {
          if (((mode & 0x100U) != 0) &&
              (((current_instance = is_equipping(granted_to_player, granted_to_card),
                 current_instance != NULL &&
                     (other_instance->targets[0].player == (int)instance->damage_target_player)) &&
                (other_instance->targets[0].card == instance->damage_target_card))))
          {
            ai_modifier = ai_modifier + -0x60;
          }
          instance->targets[0].card = tgt.card;
          instance->targets[0].player = tgt.player;
          instance->number_of_targets = '\x01';
        }
        else
          break;
      }
      if ((mode & 0x400000U) != 0)
      {
        result = 1 - granted_to_player;
        if (td == NULL)
        {
          default_target_definition(granted_to_player, granted_to_card, &td_default, 0);
          td = &td_default;
          td_default.zone = TARGET_ZONE_PLAYERS;
          td_default.allowed_controller = result;
        }
        if (validate_arbitrary_target(td, result, -1) == 0)
          break;
        instance->targets[0].card = -1;
        instance->targets[0].player = result;
        instance->number_of_targets = '\x01';
      }
      if ((mode & 0x400U) != 0)
      {
        if (card_on_stack_controller == -1)
          break;
        instance->targets[0].player = card_on_stack_controller;
        instance->targets[0].card = card_on_stack;
        instance->number_of_targets = '\x01';
      }
      if ((mode & 1U) != 0)
      {
        add_state(granted_to_player, granted_to_card, 0x10);
      }
      if (untap_cost != 0)
      {
        remove_state(granted_to_player, granted_to_card, 0x10);
      }
      if ('\0' < (char)variable_costs)
      {
        lose_life(granted_to_player, (int)(char)variable_costs);
      }
      if ((mode & 8U) != 0)
      {
        kill_card(granted_to_player, granted_to_card, KILL_SACRIFICE);
      }
      if (((mode & 0x20U) == 0) ||
          (discard(granted_to_player, 4, granting_player), spell_fizzled != 1))
      {
        if ((mode & 0x20000000U) != 0)
        {
          discard(granted_to_player, 1, granting_player);
        }
        if ((mode & 0x40U) != 0)
        {
          remove_counters(granted_to_player, granted_to_card, granted_to_player, granted_to_card,
                          COUNTER_P1_P1, 1);
        }
        if ((mode & 0x80U) != 0)
        {
          remove_counters(granted_to_player, granted_to_card, granted_to_player, granted_to_card,
                          COUNTER_M1_M1, 1);
        }
        if (counter_cost_mode == '\x01')
        {
          remove_counters(granted_to_player, granted_to_card, granted_to_player, granted_to_card,
                          variable_costs >> 0x10 & COUNTER_invalid, variable_costs >> 8 & 0xff);
        }
        else if (counter_cost_mode == '\x02')
        {
          remove_player_counters(granted_to_player, variable_costs >> 0x10 & 0xff,
                                 variable_costs >> 8 & 0xff);
        }
        if ((mode & 0x2000U) != 0)
        {
          state_or_usage = instance->targets[2].player;
          used_abilities = 0;
          if (0 < (int)state_or_usage)
          {
            used_abilities = state_or_usage;
          }
          instance->targets[2].player =
              used_abilities | 1 << ((unsigned char)granted_to_player & 0x1f);
        }
        if ((mode & 0x4000U) != 0)
        {
          kill_card(granted_to_player, granted_to_card, KILL_EXILE);
        }
        if ((mode & 0x20000U) != 0)
        {
          bounce_permanent(granted_to_player, granted_to_card);
        }
        if ((mode < 0) && (granted_to_player == 1))
        {
          set_special_flags(1, granted_to_card, 4);
        }
        if (sacrifice_cost != 0)
        {
          kill_card((int)sacrifice_choice >> 0x10 & 0xff, sacrifice_choice >> 0x18, KILL_SACRIFICE);
        }
        if (exclude_source != 0)
        {
          instance = get_card_instance(granted_to_player, granted_to_card);
          if ((instance->state & 0x100000) != 0)
          {
            instance->state = instance->state & 0xffefffff;
          }
        }
        if (untap_cost != 0)
        {
          untap_card(granted_to_player, granted_to_card);
        }
        hack_what_was_sacced_for_gaa = sacrifice_choice;
        return 1;
      }
    } while (false);

  if (exclude_source)
  {
    instance = get_card_instance(granted_to_player, granted_to_card);
    state_or_usage = instance->state;
    if (state_or_usage & 0x100000)
      instance->state = state_or_usage & 0xffefffff;
  }
  if (sacrifice_cost)
  {
    // Preserve the zero-choice cancellation cleanup as well as marked choices.
    state_or_usage = sacrifice_choice >> 0x18;
    exclude_source = (int)sacrifice_choice >> 0x10 & 0xff;
    instance = get_card_instance(exclude_source, state_or_usage);
    if (instance->state & 0x100000)
      instance->state &= 0xffefffff;
  }
  if (mode & 1U)
    remove_state(granted_to_player, granted_to_card, 0x10);
  if (untap_cost)
    add_state(granted_to_player, granted_to_card, 0x10);
  spell_fizzled = 1;
  hack_what_was_sacced_for_gaa = 0;
  return 0;
}

int granted_generic_activated_ability(int granting_player, int granting_card, int granted_to_player,
                                      int granted_to_card, event_t event, int mode, int cless,
                                      int black, int blue, int green, int red, int white,
                                      uint32_t variable_costs, target_definition_t *td,
                                      const char *prompt)
{
  return granted_generic_activated_ability_impl(granting_player, granting_card, granted_to_player,
      granted_to_card, event, mode, cless, black, blue, green, red, white, variable_costs, td,
      prompt, AL_NM_NL_ACT);
}

int can_activate_loyalty_ability(int player, int card)
{
  /* Preserve the shared admission/cost checks without treating this explicitly
   * identified loyalty ability as an ordinary nonmana activation. */
  return granted_generic_activated_ability_impl(player, card, player, card, EVENT_CAN_ACTIVATE,
      0, MANACOST0, 0, NULL, NULL, AL_LOYALTY);
}

int vanilla_creature_pumper(int player, int card, event_t event, int req_cless, int req_black, int req_blue,
							int req_green, int req_red, int req_white, int flags,
							int pow, int tou, int key, int s_key, target_definition_t *td
  ){

	if (!IS_GAA_EVENT(event)){
		return 0;
	}

	target_definition_t td_default;
	if (!td){
		default_target_definition(player, card, &td_default, TYPE_CREATURE);
		td_default.preferred_controller = player;
		td = &td_default;
	}

	if (event == EVENT_RESOLVE_ACTIVATION && valid_target(td) ){
		card_instance_t* instance = get_card_instance(player, card);
		pump_ability_until_eot(player, card,
							   instance->targets[0].player, instance->targets[0].card, pow, tou, key, s_key);
	}

	return generic_activated_ability(player, card, event, flags | GAA_CAN_TARGET,
									 req_cless, req_black, req_blue, req_green, req_red, req_white,
									 0, td, "TARGET_CREATURE");
}


int deflect_away_from_me(int player, int card, event_t event, int mode, int cless, int black,
                         int blue, int green, int red, int white, uint32_t variable_costs,
                         target_definition_t *td, int must_be_creature);
static const char *has_only_1_target_and_could_legally_change_target_and_targets_me(int who_chooses,
                                                                              int player, int card,
                                                                              int targeting_player,
                                                                              int targeting_card);

int generic_activated_ability(int player, int card, event_t event, int mode, int cless, int black, int blue, int green, int red, int white,
							  uint32_t variable_costs, target_definition_t *td, const char *prompt)
{
  return granted_generic_activated_ability(player, card, player, card, event, mode, cless, black, blue, green, red, white, variable_costs, td, prompt);
}

int attachment_granting_activated_ability(int player, int card, event_t event, int mode,
										  int cless, int black, int blue, int green, int red, int white,
										  uint32_t variable_costs, target_definition_t *td, const char *prompt)
{
  if (event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE || event == EVENT_RESOLVE_ACTIVATION || event == EVENT_CLEANUP)
	{
	  card_instance_t* instance = in_play(player, card);
	  if (!instance)
		return 0;

	  if (event == EVENT_CAN_ACTIVATE
		  && (instance->damage_target_card < 0 || instance->damage_target_player < 0
			  || !in_play(instance->damage_target_player, instance->damage_target_card)))
		return 0;

	  if (event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE)
		{
		  // Store attached-to player/card continuously up until activation, since they get set to -1/-1 in the attached card if the attachment leaves play
		  instance->targets[9].player = instance->damage_target_player;
		  instance->targets[9].card = instance->damage_target_card;
		}

	  if (instance->targets[9].player < 0 || instance->targets[9].card < 0)	// not yet attached
		  return 0;

	  if (td)	// So we don't have to jump through hoops defining the target def; but it does require that this is called before validation.
		{
		  td->player = instance->targets[9].player;
		  td->card = instance->targets[9].card;
		  if (td->illegal_abilities & KEYWORD_SHROUD)	// A fairly reliable indicator that it was assigned through get_protections_from(), instead of e.g. being an untargeted choice of a nonflying creature
			td->illegal_abilities = get_protections_from(instance->targets[9].player, instance->targets[9].card);
		}

	  return granted_generic_activated_ability(player, card, instance->targets[9].player, instance->targets[9].card, event, mode,
											   cless, black, blue, green, red, white, variable_costs, td, prompt);
	}

  return 0;
}


int equipment_granting_activated_ability(int player, int card, event_t event, const char* dialog_option, int equip_cost, int mode,
										 int cless, int black, int blue, int green, int red, int white,
										 uint32_t variable_costs, target_definition_t *td, const char *prompt)
{
  if (event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE || event == EVENT_RESOLVE_ACTIVATION || event == EVENT_CLEANUP)
	{
#define GRANTED(event)	attachment_granting_activated_ability(player, card, event, mode, cless, black, blue, green, red, white, variable_costs, td, prompt)

	  card_instance_t* instance = get_card_instance(player, card);

	  enum
	  {
		CHOICE_ABILITY = 1,
		CHOICE_EQUIP
	  } choice;

	  // If not equipping, no dialog
	  if (event != EVENT_RESOLVE_ACTIVATION && !is_equipping(player, card))
		{
		  if (event == EVENT_ACTIVATE)
			instance->info_slot = CHOICE_EQUIP;

		  return basic_equipment(player, card, event, equip_cost);
		}

	  choice = DIALOG(player, card, event,
					  dialog_option, GRANTED(EVENT_CAN_ACTIVATE), 2,
					  "Equip", can_activate_basic_equipment(player, card, event, equip_cost), 1);

	  if (event == EVENT_CAN_ACTIVATE)
		return choice;
	  else if (event == EVENT_ACTIVATE)
		switch (choice)
		  {
			case CHOICE_ABILITY:
			  GRANTED(event);
			  break;

			case CHOICE_EQUIP:
			  activate_basic_equipment(player, card, equip_cost);
			  break;
		  }
	  else	// EVENT_RESOLVE_ACTIVATION
		switch (choice)
		  {
			case CHOICE_ABILITY:
			  GRANTED(event);
			  return 1;

			case CHOICE_EQUIP:
			  resolve_activation_basic_equipment(player, card);
			  break;
		  }
	}

  return 0;
#undef GRANTED
}

static const char* has_only_1_target_and_could_legally_change_target_and_targets_me(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
	card_instance_t* eff = get_card_instance(player, card);
	if( eff->number_of_targets == 0 || eff->number_of_targets > 1)
		return "must have only 1 target";
	if( ! call_card_function(player, card, EVENT_CAN_CHANGE_TARGET) )
		return "cannot change target";
	int i;
	for(i=0;i<10;i++){
		if( (eff->targets[i].player == targeting_player && eff->targets[i].card == targeting_card) ){
			return NULL;
		}
		else return "must target this card";
	}
	return NULL;
}


int deflect_away_from_me(int player, int card, event_t event, int mode, int cless, int black, int blue, int green, int red, int white, uint32_t variable_costs, target_definition_t* td /*optional*/, int must_be_creature){
	//one target

  target_definition_t td_default;
  if (!td)
	{
		counterspell_target_definition(player, card, &td_default, TYPE_ANY);
		td_default.extra = target_predicate_extra(has_only_1_target_and_could_legally_change_target_and_targets_me);
		td_default.special |= TARGET_SPECIAL_EXTRA_FUNCTION;
		td = &td_default;
	}

	//	quicksilver_dragon_card = card;

	card_instance_t *instance = get_card_instance( player, card );

	if (event == EVENT_CAN_ACTIVATE ){
		return generic_activated_ability(player, card, event, GAA_SPELL_ON_STACK | mode, cless, black, blue, green, red, white, variable_costs, td, NULL);
	}

	if(event == EVENT_ACTIVATE ){
		if( stack_size >= 2 && generic_activated_ability(player, card, event, GAA_SPELL_ON_STACK | mode, cless, black, blue, green, red, white, variable_costs, td, NULL) ){
			int p = instance->targets[0].player = card_on_stack_controller;
			int c = instance->targets[0].card = card_on_stack;
			instance->number_of_targets = 1;
			if( counterspell_validate(player, card, td, 0) ){
				if( must_be_creature )
					set_special_flags2(p, c, SF2_QUICKSILVER_DRAGON);
				int old_attacking_card_controller = attacking_card_controller;
				int old_attacking_card = attacking_card;
				attacking_card_controller = player;
				attacking_card = card;
				call_card_function(p, c, EVENT_CHANGE_TARGET);
				attacking_card_controller = old_attacking_card_controller;
				attacking_card = old_attacking_card;
				remove_special_flags2(p, c, SF2_QUICKSILVER_DRAGON);
			}
		}
	}

	if(event == EVENT_RESOLVE_ACTIVATION){
		if( counterspell_validate(player, card, td, 0) ){
			int p = instance->targets[0].player, c = instance->targets[0].card;
			card_instance_t* targ = get_card_instance(p, c);

			targ->targets[0] = instance->targets[1];
		/*	if( is_x_spell(p, c) ){
				if (!is_token(p, c)){
					set_x_for_x_spells(p, c, event, targ->info_slot);
				}
				set_special_flags2(p, c, SF2_X_SPELL);
				/
				x_value = 0; For avoiding problem with spells like Green Sun's Zenith and creatures with "X" in the casting cost.
				/
			} */
		}
	}
	return 0;
}


/* Death-trigger counting and resolution. */

int generic_spell(int player, int card, event_t event, int flags, target_definition_t *td,
                  const char *prompt, int max_targets, test_definition_t *this_test)
{
  int i;
  enum
  {
    SF2_REDIRECT = 0x40000000
  };

  target_t *selected_target;
  int old_number_of_targets;
  int target_player;
  target_t *target_begin;
  card_instance_t *instance;
  int target_value;
  int32_t t_player;
  int result;
  unsigned int count_or_mode;
  card_instance_t *current_instance;
  const char *prompt_00;
  card_instance_t *target_instance;
  const char **prompt_lines;
  int target_card;
  unsigned int card_00;
  target_t *cleanup_target;
  int rv;
  int min_targets;
  target_t *saved_target;
  int32_t base_target;
  int32_t selected_targets;
  int32_t cleanup_end;
  unsigned int sacrifice_choice;
  unsigned int targeting_flags;
  int aura_spell;
  int graveyard_flags;
  int32_t target_limit;
  int normal_targeting;
  card_instance_t *storage_inst;
  int p;
  int c;
  int targeted_player[2];

  instance = get_card_instance(player, card);
  aura_spell = (flags & 0x200);
  if (event == EVENT_GET_SELECTED_CARD && ((uint32_t)aura_spell) != 0)
  {
    engine_selected_card = (int)instance->damage_target_player << 8 | instance->damage_target_card;
    return 0;
  }
  if (event == EVENT_CAN_CAST)
  {
    if (flags == 0)
    {
      return 1;
    }
    if ((flags & 1U) != 0)
    {
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_SPELLSKITE) != 0)
      {
        old_number_of_targets = instance->number_of_targets;
        instance->number_of_targets = '\n';
        result = would_validate_target(player, card, td, 9);
        instance->number_of_targets = old_number_of_targets;
        return result;
      }
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_QUICKSILVER_DRAGON) != 0)
      {
        td->zone = 0x200;
        td->required_type = 2;
      }
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_REBOUND) != 0)
      {
        td->zone = 0x1000;
      }
      if ((flags & 0x20U) == 0)
      {
        if ((flags & 0x4000U) == 0)
        {
          if ((((uint32_t)aura_spell) != 0) && (0 < td->illegal_abilities))
          {
            result = target_available(player, card, td);
            if (result == 1)
            {
              for (int p = 0; p < 2; ++p)
              {
                for (int c = 0; c < active_cards_count[p]; ++c)
                {
                  if (in_play(p, c) != NULL && is_what(p, c, 0x47) != 0 &&
                      would_validate_arbitrary_target(td, p, c) != 0 &&
                      is_humiliated(p, c, AL_STATIC) == 0)
                  {
                    int csvid = get_id(p, c);
                    if (csvid == CARD_ID_TETSUO_UMEZAWA || csvid == CARD_ID_BARTEL_RUNEAXE)
                    {
                      return 0;
                    }
                  }
                }
              }
            }
          }
          if (max_targets != 1)
          {
            result = target_available(td->player, td->card, td);
            if (result < max_targets)
            {
              return 0;
            }
          }
        }
        if (((flags & 0x4000U) != 0 || max_targets == 1) && can_target(td) == 0)
        {
          return 0;
        }
      }
    }
    if ((flags & 4U) != 0)
    {
      if (check_battlefield_for_id(2, 0x23ba) != 0)
      {
        return 0;
      }
    }
    if ((flags & 0x1808U) != 0)
    {
      int grave_player = player;
      if ((flags & 0x800U) != 0)
      {
        grave_player = 1 - player;
      }
      if ((flags & 0x1000U) != 0)
      {
        grave_player = 2;
      }
      int found = 0;
      for (int p = 0; p < 2; ++p)
      {
        if ((p == grave_player || grave_player == 2) && new_special_count_grave(p, this_test) > 0 &&
            graveyard_has_shroud(p) == 0)
        {
          found = 1;
          break;
        }
      }
      if (!found)
      {
        return 0;
      }
    }
    if (((flags & 0x10U) != 0) && ((((unsigned int)land_can_be_played >> 8 & 0xff) & 2) == 0))
    {
      return 0;
    }
    if (((flags & 0x100U) != 0) && (((unsigned char)land_can_be_played & 4) == 0))
    {
      return 0;
    }
    if ((flags & 0x40U) != 0)
    {
      if (td == NULL)
      {
        result = opponent_is_valid_target(player, card);
      }
      else
      {
        instance->targets[0].card = -1;
        instance->targets[0].player = 1 - player;
        instance->number_of_targets = '\x01';
        result = would_validate_target(player, card, td, 0);
        instance->number_of_targets = '\0';
      }
      if (result == 0)
      {
        return 0;
      }
    }
    if ((flags & 2U) != 0)
    {
      if (counterspell(player, card, EVENT_CAN_CAST, td, -1) == 0)
      {
        return 0;
      }
    }
    if ((flags & 0x400U) != 0)
    {
      if (can_sacrifice_type_as_cost(player, 1, TYPE_CREATURE) == 0)
      {
        return 0;
      }
    }
    if ((flags & 0x8000U) != 0)
    {
      if (new_can_sacrifice_as_cost(player, 1, this_test) == 0)
      {
        return 0;
      }
    }
    if ((flags & 0x112U) == 0)
    {
      return 1;
    }
    return 99;
  }
  if (event == EVENT_CAN_CHANGE_TARGET)
  {
    if (((instance->targets[0].card != -1) && ((flags & 1U) != 0)) && (max_targets == 1))
    {
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_REDIRECT) == 0)
      {
        current_instance =
            get_card_instance(instance->targets[0].player, instance->targets[0].card);
        current_instance->state = current_instance->state | 0x100000;
      }
    }
    if ((flags & 2U) == 0)
    {
      result =
          generic_spell(player, card, EVENT_CAN_CAST, flags, td, prompt, max_targets, this_test);
    }
    else
    {
      current_instance = get_card_instance(player, card);
      if ((current_instance->state & 0x100000) == 0)
      {
        return 1;
      }
      result = 0;
    }
    if (instance->targets[0].card == -1)
    {
      return result;
    }
    if ((flags & 1U) == 0)
    {
      return result;
    }
    if (max_targets == 1)
    {
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_REDIRECT) != 0)
      {
        return result;
      }
      target_instance = get_card_instance(instance->targets[0].player, instance->targets[0].card);
      if ((target_instance->state & 0x100000) != 0)
      {
        target_instance->state = target_instance->state & 0xffefffff;
        return result;
      }
      return result;
    }
    return result;
  }
  if (event != EVENT_CAST_SPELL && event != EVENT_CHANGE_TARGET)
    return 0;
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
  normal_targeting = 0;
  if (flags == 0)
  {
    return 0;
  }
  current_instance = get_card_instance(player, card);
  if ((current_instance->ext->special_flags2 & SF2_FACE_DOWN_DUE_TO_MANIFEST) != 0)
  {
    return 0;
  }
  if (((player == 1) && (aura_spell != 0)) && (PERSON_IN_SEAT_1 == 0))
  {
    ai_modifier = ai_modifier +
                  (unsigned int)((instance->targets[0].player == td->preferred_controller) ? 0 : -48) +
                  0x18;
  }
  result = 0;
  if (event == EVENT_CHANGE_TARGET)
  {
    current_instance = get_card_instance(player, card);
    if ((current_instance->ext->special_flags2 & SF2_SPELLSKITE) != 0)
    {
      count_or_mode = (unsigned int)instance->number_of_targets;
      int target_cards[count_or_mode];
      i = 0;
      while (i < (int)(unsigned int)instance->number_of_targets)
      {
        target_card = instance->targets[i].card;
        target_player = instance->targets[i].player;
        i = i + 1;
        if (target_card == -1)
        {
          target_card = get_internal_card_id_from_csv_id(target_player == player ? 0x615a : 0x6161);
          target_cards[i - 1] = target_card;
        }
        else
        {
          current_instance = get_card_instance(target_player, target_card);
          target_cards[i - 1] = current_instance->internal_card_id;
        }
      }
      return show_deck(player, target_cards, i,
                       " Select the target to change (Rules Engine = you, Deadbox = opponent)", 0,
                       gs_done_008b40e0);
    }
    current_instance = get_card_instance(player, card);
    if ((current_instance->ext->special_flags2 & SF2_QUICKSILVER_DRAGON) == 0)
    {
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_REBOUND) != 0)
      {
        td->zone = 0x1000;
      }
    }
    else
    {
      td->zone = 0x200;
      td->required_type = 2;
    }
    if ((instance->targets[0].card != -1) && ((flags & 10U) == 0))
    {
      current_instance = get_card_instance(player, card);
      if ((current_instance->ext->special_flags2 & SF2_REDIRECT) == 0)
      {
        current_instance =
            get_card_instance(instance->targets[0].player, instance->targets[0].card);
        current_instance->state = current_instance->state | 0x100000;
      }
    }
  }
  if (flags & 4U)
  {
    target_value = is_token(player, card);
    if (target_value == 0)
    {
      set_x_for_x_spells(player, card, event, x_value);
    }
    set_special_flags2(player, card, 0x20000);
  }
  sacrifice_choice = 0;
  if (event != EVENT_CHANGE_TARGET)
  {
    if (flags & 0x400U)
    {
      normal_targeting = 1;
      test_definition_t test;
      new_default_test_definition(&test, 2, "Select a creature to sacrifice.");
      sacrifice_choice = new_sacrifice(player, card, player,
                                       SAC_RETURN_CHOICE | SAC_AS_COST | SAC_JUST_MARK, &test);
      if (!sacrifice_choice)
      {
        spell_fizzled = 1;
        return 0;
      }
    }
    if (flags & 0x8000U)
    {
      sacrifice_choice = new_sacrifice(player, card, player,
                                       SAC_RETURN_CHOICE | SAC_AS_COST | SAC_JUST_MARK, this_test);
      if (!sacrifice_choice)
      {
        spell_fizzled = 1;
        return 0;
      }
    }
  }
  targeting_flags = (flags & 0x21U) != 0;
  graveyard_flags = flags & 0x1808;
  bool select_normal_targets;
  if (event == EVENT_CHANGE_TARGET)
  {
    storage_inst = get_card_instance(attacking_card_controller, attacking_card);
    max_targets = (int)instance->number_of_targets;
    get_card_instance(player, card);
    base_target = 1;
    select_normal_targets = graveyard_flags == 0 && (char)targeting_flags != 0;
    if (select_normal_targets)
      min_targets = max_targets;
  }
  else
  {
    normal_targeting = 1;
    current_instance = get_card_instance(player, card);
    select_normal_targets = ((current_instance->ext->special_flags & SF_TARGETS_ALREADY_SET) == 0 ||
                             (char)normal_targeting == 0) &&
                            graveyard_flags == 0 && (char)targeting_flags != 0;
    base_target = 0;
    storage_inst = instance;
    if (select_normal_targets)
      min_targets = 0;
  }
  if (select_normal_targets)
  {
    if (event == EVENT_CHANGE_TARGET)
    {
      td->allow_cancel = 0;
      td->who_chooses = attacking_card_controller;
    }
    target_limit = (base_target + max_targets);
    targeting_flags = flags & 0x80;
    instance->number_of_targets = '\0';
    targeted_player[0] = 0;
    targeted_player[1] = 0;
    selected_targets = base_target;
    rv = result;
    while (true)
    {
      result = can_target(td);
      if ((result == 0) || (target_limit <= selected_targets))
        break;
      prompt_00 = prompt;
      /* A missing resource key uses select_target's existing default prompt. */
      if (targeting_flags == 0 && prompt != NULL)
      {
        prompt_lines = load_text_nocopy(prompt, NULL);
        prompt_00 = *prompt_lines;
      }
      if (select_target(player, card, td, prompt_00, storage_inst->targets + selected_targets) == 0)
        break;
      selected_target = &storage_inst->targets[selected_targets];
      result = selected_target->card;
      target_value = selected_target->player;
      if (result == -1)
      {
        if (targeted_player[target_value] == 0)
        {
          targeted_player[target_value] = 1;
          ++selected_targets;
        }
        else if (!(flags & 0x4000U))
        {
          storage_inst->number_of_targets += 0xff;
          char illegal_tgt[200];
          sprintf(illegal_tgt, gs_illegal_target_format, gs_target_error_cannot_target_this);
          display_error_message(illegal_tgt);
        }
        else
          ++selected_targets;
      }
      else
      {
        if (aura_spell)
        {
          saved_target = selected_target;
          target_value = is_humiliated(target_value, result, AL_STATIC);
          result = saved_target->card;
          bool rejects_aura = false;
          if (!target_value)
          {
            result = get_id(saved_target->player, result);
            rejects_aura = result == 0x32b || result == 0x242;
            if (!rejects_aura)
              result = saved_target->card;
          }
          if (rejects_aura)
          {
            char illegal_tgt[200];
            sprintf(illegal_tgt, gs_illegal_target_format, gs_target_error_cannot_target_this);
            display_error_message(illegal_tgt);
            instance->number_of_targets += 0xff;
            continue;
          }
          target_value = saved_target->player;
        }
        if (!(flags & 0x4000U))
        {
          target_instance = get_card_instance(target_value, result);
          target_instance->state |= 0x100000;
          ++selected_targets;
        }
        else
        {
          ++selected_targets;
          add_state(target_value, result, 0x200000);
        }
      }
    }
    result = rv;
    cleanup_end = base_target + selected_targets;
    if (base_target < cleanup_end)
    {
      cleanup_target = storage_inst->targets + base_target;
      target_begin = storage_inst->targets;
      do
      {
        if (cleanup_target->card != -1)
        {
          card_instance_t *cleanup_instance =
              get_card_instance(cleanup_target->player, cleanup_target->card);
          if ((cleanup_instance->state & 0x100000) != 0)
          {
            cleanup_instance->state = cleanup_instance->state & 0xffefffff;
          }
          remove_state(cleanup_target->player, cleanup_target->card, 0x200000);
        }
        cleanup_target = cleanup_target + 1;
      } while (cleanup_target != target_begin + cleanup_end);
    }
    if (event == EVENT_CHANGE_TARGET)
    {
      current_instance = get_card_instance(player, card);
      if (((current_instance->ext->special_flags2 & SF2_REDIRECT) == 0) &&
          (target_value = instance->targets[0].card, target_value != -1))
      {
        current_instance = get_card_instance(instance->targets[0].player, target_value);
        if ((current_instance->state & 0x100000) != 0)
        {
          current_instance->state = current_instance->state & 0xffefffff;
        }
      }
    }
    if ((flags & 0x20U) == 0)
    {
      if ((flags & 0x4000U) == 0)
      {
        if (selected_targets < (int)(base_target + max_targets))
        {
          spell_fizzled = 1;
        }
      }
      else if (base_target == selected_targets)
        spell_fizzled = 1;
    }
    if (selected_targets < (int)(base_target + min_targets))
    {
      spell_fizzled = 1;
    }
    graveyard_flags = 0x0;
  }
  if ((flags & 0x40U) != 0)
  {
    instance->targets[0].card = -1;
    instance->targets[0].player = 1 - player;
    instance->number_of_targets = '\x01';
  }
  bool select_graveyard_targets = true;
  if (flags & 2U)
  {
    if (event == EVENT_CHANGE_TARGET)
    {
      if (validate_arbitrary_target(td, player, card))
      {
        instance->targets[1].player = player;
        instance->targets[1].card = card;
      }
    }
    else
    {
      counterspell(player, card, event, td, 0);
      select_graveyard_targets = spell_fizzled != 1;
    }
  }
  if (select_graveyard_targets)
  {
    if (((uint32_t)graveyard_flags) != 0)
    {
      t_player = player;
      if ((flags & 0x800U) != 0)
      {
        t_player = 1 - player;
      }
      if ((flags & 0x1000U) != 0)
      {
        t_player = 2;
      }
      if (event == EVENT_CHANGE_TARGET)
      {
        p = attacking_card_controller;
        c = attacking_card;
      }
      else
      {
        c = card;
        p = player;
      }
      if (max_targets < 2)
      {
        count_or_mode = (unsigned int)this_test->ai_selection_mode;
        if (t_player == 2)
        {
          target_value = select_target_from_either_grave(p, c, SFG_0, count_or_mode, count_or_mode,
                                                         this_test, base_target, (base_target + 1));
        }
        else
        {
          target_value = select_target_from_grave_source(p, c, t_player, SFG_0, count_or_mode,
                                                         this_test, base_target);
        }
        if (target_value == -1)
        {
          spell_fizzled = 1;
          return result;
        }
        storage_inst->number_of_targets = storage_inst->number_of_targets + '\x01';
      }
      else
      {
        if (t_player == 2)
        {
          target_definition_t td9;
          default_target_definition(player, card, &td9, 0);
          td9.zone = TARGET_ZONE_PLAYERS;
          td9.illegal_abilities = 0;
          td9.who_chooses = p;
          target_t old_t0 = instance->targets[0];
          int old_nt = instance->number_of_targets;
          if (pick_target(&td9, "TARGET_PLAYER") == 0)
          {
            instance->targets[0].player = old_t0.player;
            instance->targets[0].card = old_t0.card;
            instance->number_of_targets = old_nt;
            return 0;
          }
          t_player = instance->targets[0].player;
          instance->targets[0].card = old_t0.card;
          instance->targets[0].player = old_t0.player;
          instance->number_of_targets = old_nt;
        }
        result =
            select_multiple_cards_from_graveyard(p, t_player, (unsigned int)((flags & 0x20U) == 0),
                                                 (unsigned int)this_test->ai_selection_mode,
                                                 this_test, max_targets, storage_inst->targets);
        if (spell_fizzled == 1)
        {
          return 0;
        }
        if ((flags & 0x24U) == 0x20)
        {
          instance->info_slot = result;
        }
        instance->number_of_targets = instance->number_of_targets + (char)result;
      }
    }
  }
  if (sacrifice_choice)
  {
    card_00 = sacrifice_choice >> 0x18;
    count_or_mode = (int)sacrifice_choice >> 0x10 & 0xff;
    if (select_graveyard_targets && spell_fizzled != 1)
      kill_card(count_or_mode, card_00, KILL_SACRIFICE);
    else
    {
      current_instance = get_card_instance(count_or_mode, card_00);
      if (current_instance->state & 0x100000)
        current_instance->state &= 0xffefffff;
    }
  }
  return 0;
}

int vanilla_pump(int player, int card, event_t event, target_definition_t *td, int power, int toughness, int keyword, int sp_keyword){

	int hack_side_effect = keyword & KEYWORD_RECALC_ALL;

	target_definition_t td_prompt;
	memcpy(&td_prompt, td, sizeof(target_definition_t));
	const char* prompt;
	prompt = "TARGET_CREATURE";
	if( td_prompt.allowed_controller == player ){
		prompt = "TARGET_CREATURE_YOU_CONTROL";
	}
	else if( td_prompt.allowed_controller == 1-player ){
		prompt = "TARGET_CREATURE_OPPONENTS_CONTROL";
	}

	/* Regeneration shields can target a creature before it is dying. */

	if(event == EVENT_RESOLVE_SPELL ){
		if( valid_target(td) ){
			card_instance_t* instance = get_card_instance(player, card);
			keyword &= ~KEYWORD_RECALC_ALL;
			int leg;
			if (keyword || sp_keyword){
				leg = pump_ability_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, power, toughness, keyword, sp_keyword);
			} else {
				leg = pump_until_eot(player, card, instance->targets[0].player, instance->targets[0].card, power, toughness);
			}
			switch (hack_side_effect){
				case VANILLA_PUMP_DRAW_A_CARD:	draw_a_card(player);	break;
				case VANILLA_PUMP_SCRY_1:		scry(player, 1);		break;
				case VANILLA_PUMP_CANTRIP:
					if (leg >= 0) alternate_legacy_text(1, player, leg);
					int cantrip_leg = cantrip(player, card, 1);
					if (cantrip_leg >= 0) alternate_legacy_text(2, player, cantrip_leg);
					break;
				case VANILLA_PUMP_DONT_KILL_CARD:
					if (leg >= 0) alternate_legacy_text(1, player, leg);
					return 1;
				case VANILLA_PUMP_REGENERATE:
				case VANILLA_PUMP_REGENERATE_DONT_KILL_CARD:
					if (leg >= 0) alternate_legacy_text(1, player, leg);
					int regen_leg = regenerate_or_shield(player, card, instance->targets[0].player, instance->targets[0].card);
					if (regen_leg >= 0) alternate_legacy_text(2, player, regen_leg);
					if (hack_side_effect == VANILLA_PUMP_REGENERATE_DONT_KILL_CARD){
						return 1;
					}
					break;
			}
		}
		kill_card(player, card, KILL_DESTROY);
	}

	return generic_spell(player, card, event, GS_CAN_TARGET, td, prompt, 1, NULL);
}

int vanilla_instant_pump(int player, int card, event_t event, int allowed_controller, int preferred_controller, int power, int toughness, int keyword, int sp_keyword)
{
  if (event == EVENT_CHECK_PUMP && (power || toughness || (sp_keyword & SP_KEYWORD_INDESTRUCTIBLE)))
	{
	  card_instance_t* instance = in_hand(player, card);
	  if (!instance)
	    return 0;

	  if (!has_mana_to_cast_iid(player, EVENT_CAN_CAST, instance->internal_card_id))
		return 0;

	  if (sp_keyword & SP_KEYWORD_INDESTRUCTIBLE)
		toughness = 99;

	  if (preferred_controller == 1-player || preferred_controller == ANYBODY)
		{
		  if (power < 0)
			pumpable_power[1-player] += power;
		  if (toughness < 0)
			pumpable_toughness[1-player] += toughness;
		}
	  if (preferred_controller == player || preferred_controller == ANYBODY)
		{
		  if (power > 0)
			pumpable_power[player] += power;
		  if (toughness > 0)
			pumpable_toughness[player] += toughness;
		}
	}

  if (!IS_CASTING(player, card, event))
	return 0;

  target_definition_t td;
  default_target_definition(player, card, &td, TYPE_CREATURE);
  td.allowed_controller = allowed_controller;
  td.preferred_controller = preferred_controller;

  return vanilla_pump(player, card, event, &td, power, toughness, keyword, sp_keyword);
}

int generic_activated_ability_with_sacrifice_as_cost(int player, int card, event_t event, generic_activated_ability_flags_t flags,
													int cless, int black, int blue, int green, int red, int white, int gvc_costs,
													target_definition_t *td, const char *prompt, type_t type, test_definition_t *test,
													sacrifice_and_report_value_flags_t sac_flags)
{
	if (event == EVENT_CLEANUP){
		card_instance_t* sac_instance = get_card_instance(player, card);
		if (affect_me(player, card) && (flags & GAA_ONCE_PER_TURN)){
			sac_instance->targets[2].player = 0;
		}
		return 0;	// player/card may not yet be valid
	}

	if( event == EVENT_CAN_ACTIVATE ){
		int good = 0;
		if( test != NULL && new_can_sacrifice_as_cost(player, card, test) ){
			good = 1;
		}
		if( type && can_sacrifice_type_as_cost(player, 1, type) ){
			good = 1;
		}
		return good ? generic_activated_ability(player, card, event, flags, cless, black, blue, green, red, white, gvc_costs, td, prompt)
						: 0;
	}

	if( event == EVENT_ACTIVATE ){
		generic_activated_ability(player, card, event, flags, cless, black, blue, green, red, white, gvc_costs, td, prompt);
		if( spell_fizzled != 1 ){
			if( type ){
				if( type == TYPE_ANY ){
				test_definition_t test2;
				new_default_test_definition(&test2, type, "Select a card to sacrifice.");
				test = &test2;
				}
				else{
					char buffer[100];
					char typetext[100];
					scnprintf(buffer, 100, "Select a %s card to sacrifice.", type_text(typetext, 100, type, 0));
					test_definition_t test2;
					new_default_test_definition(&test2, type, buffer);
					test = &test2;
				}
			}
			int rc = sac_flags & SARV_REPORT_COUNT;
			int sac, sac_multi = test->qty > 1 || rc;
			char marked_for_sacrifice[151];
			if( sac_multi ){
				int old_qty = test->qty;
				if( rc ){
					test->qty = 99;
				}
				sac = mark_sacrifice(player, card, player, SAC_JUST_MARK|SAC_AS_COST|(rc ? SAC_DONE : SAC_ALL_OR_NONE|SAC_RETURN_CHOICE), test, marked_for_sacrifice);
				if( rc )
					test->qty = old_qty;
			}
			else{
				sac = new_sacrifice(player, card, player, SAC_JUST_MARK|SAC_AS_COST|SAC_RETURN_CHOICE|SAC_ALL_OR_NONE, test);
			}
			if( ! sac ){
				spell_fizzled = 1;
				if( flags & GAA_UNTAPPED ){// so that card untaps also if sac has been cancelled
				    remove_state(player, card, STATE_TAPPED);
				}
				return 0;
			}
			if( !sac_multi )
				state_untargettable(BYTE2(sac), BYTE3(sac), 0);
			if( spell_fizzled != 1 && !sac_multi){
				if( sac_flags ){
					int result = get_card_instance(BYTE2(sac), BYTE3(sac))->internal_card_id;
					if( sac_flags & SARV_REPORT_POWER ){
						result = get_power(BYTE2(sac), BYTE3(sac));
					}
					if( sac_flags & SARV_REPORT_TOUGHNESS ){
						result = get_toughness(BYTE2(sac), BYTE3(sac));
					}
					if( sac_flags & SARV_REPORT_COLORS ){
						result = get_color(BYTE2(sac), BYTE3(sac));
					}
					if( sac_flags & SARV_REPORT_CMC ){
						result = get_cmc(BYTE2(sac), BYTE3(sac));
					}
					get_card_instance(player, card)->info_slot = result;
				}
				kill_card(BYTE2(sac), BYTE3(sac), KILL_SACRIFICE);
			}
			else if( spell_fizzled != 1 && sac_multi ){
				int c;
				for (c = 0; c < active_cards_count[player]; ++c){
					if (marked_for_sacrifice[c]){
						get_card_instance(player, c)->state &= ~STATE_CANNOT_TARGET;
						if (cancel != 1 && in_play(player, c)){
							if( sac_flags ){
								int result = 0;
								if( ! (sac_flags & (SARV_REPORT_POWER | SARV_REPORT_TOUGHNESS | SARV_REPORT_COLORS | SARV_REPORT_CMC)) ){
									result = get_card_instance(player, c)->internal_card_id;
								}
								if( sac_flags & SARV_REPORT_POWER ){
									result += get_power(player, c);
								}
								if( sac_flags & SARV_REPORT_TOUGHNESS ){
									result += get_toughness(player, c);
								}
								if( sac_flags & SARV_REPORT_COLORS ){
									result |= get_color(player, c);
								}
								if( sac_flags & SARV_REPORT_CMC ){
									result += get_cmc(player, c);
								}
								get_card_instance(player, card)->info_slot = result;
							}
							kill_card(player, c, KILL_SACRIFICE);
						}
					}
				}
				if( rc && sac){
					get_card_instance(player, card)->info_slot = sac;
				}
			}
		}
	}

	return 0;
}

int generic_activated_ability_with_target_in_grave(int player, int card, event_t event, generic_activated_ability_flags_t flags,
													int cless, int black, int blue, int green, int red, int white, int gvc_costs,
													target_definition_t *td, const char *prompt, type_t type, test_definition_t *test,
													int gs_flags_for_grave_recycler)
{

	int grave_flags_mask = GS_GRAVE_RECYCLER | GS_GRAVE_RECYCLER_OPP_GRAVE | GS_GRAVE_RECYCLER_BOTH_GRAVES | GS_GRAVE_RECYCLER_FROM_GRAVEYARDS;
	if( !(gs_flags_for_grave_recycler & grave_flags_mask) ){
		ASSERT( 0 && "unsupported 'gs_flags_for_grave_recycler'");
	}
	if( flags & (GAA_CAN_TARGET | GAA_CAN_ONLY_TARGET_OPPONENT) ){ // As they will overlap in the targeting part.
		ASSERT( 0 && "unsupported 'generic_activated_ability_flags_t'");
	}

	if( event == EVENT_CAN_ACTIVATE ){
		int good = 0;
		if( !(gs_flags_for_grave_recycler & GS_GRAVE_RECYCLER_FROM_GRAVEYARDS) ){
			int target_grave = player;
			if( gs_flags_for_grave_recycler == GS_GRAVE_RECYCLER_OPP_GRAVE ){
				target_grave = 1-player;
			}
			if( gs_flags_for_grave_recycler == GS_GRAVE_RECYCLER_BOTH_GRAVES ){
				target_grave = ANYBODY;
			}
			int i;
			for(i=0; i<ANYBODY; i++){
				if( i == target_grave || target_grave == ANYBODY ){
					if( ! graveyard_has_shroud(i) ){
						if( (type && count_graveyard_by_type(i, type) >= (test ? test->qty : 1)) ||
							(test != NULL && new_special_count_grave(i, test) >= test->qty) )
						{
							good = 1;
							break;
						}
					}
				}
			}
		}
		else{
			int i, count = 0;
			for(i=0; i<ANYBODY; i++){
				if( ! graveyard_has_shroud(i) )
				{
					if( type )
					{
						count += count_graveyard_by_type(player, type);
					}
					if( test != NULL )
					{
						count += new_special_count_grave(i, test);
					}
					if( count >= test->qty )
					{
						good = 1;
						break;
					}
				}
			}
		}
		return good ? generic_activated_ability(player, card, event, flags, cless, black, blue, green, red, white, gvc_costs, td, prompt)
						: 0;
	}

	if( event == EVENT_ACTIVATE ){
		test_definition_t test2;
		if( type ){
			if( type == TYPE_ANY ){
				new_default_test_definition(&test2, type, "Select target card.");
				test = &test2;
			}
			else{
				char buffer[100];
				char typetext[100];
				scnprintf(buffer, 100, "Select target %s card.", type_text(typetext, 100, type, 0));
				new_default_test_definition(&test2, type, buffer);
				test = &test2;
			}
		}
		if( test->qty == 1 ){
			int target_grave = player;
			if( gs_flags_for_grave_recycler == GS_GRAVE_RECYCLER_OPP_GRAVE ){
				target_grave = 1-player;
			}
			if( gs_flags_for_grave_recycler == GS_GRAVE_RECYCLER_BOTH_GRAVES ){
				target_grave = ANYBODY;
			}
			if( target_grave == ANYBODY ){
				if( select_target_from_either_grave(player, card, 0, BYTE0(test->ai_selection_mode), BYTE1(test->ai_selection_mode),
														test, 0, 1) == -1 )
				{
					spell_fizzled = 1;
					return 0;
				}
			}
			else{
				if( select_target_from_grave_source(player, card, target_grave, 0, test->ai_selection_mode, test, 0) == -1 ){
					spell_fizzled = 1;
					return 0;
				}
			}
		}
		else{
			if( !(gs_flags_for_grave_recycler & GS_GRAVE_RECYCLER_FROM_GRAVEYARDS) ){
				card_instance_t *instance = get_card_instance(player, card);
				int target_grave = player;
				if( gs_flags_for_grave_recycler == GS_GRAVE_RECYCLER_OPP_GRAVE ){
					target_grave = 1-player;
				}
				if( gs_flags_for_grave_recycler == GS_GRAVE_RECYCLER_BOTH_GRAVES ){
					target_grave = ANYBODY;
				}
				if( target_grave == ANYBODY ){
					target_definition_t td2;
					default_target_definition(player, card, &td2, 0);
					td2.zone = TARGET_ZONE_PLAYERS;

					new_pick_target(&td2, "Select whose graveyard.", 0, 1 | GS_LITERAL_PROMPT);
					if( spell_fizzled == 1 ){
						return 0;
					}
					target_grave = instance->targets[0].player;
				}
				int ai_mode = target_grave == player ? BYTE0(test->ai_selection_mode) : BYTE1(test->ai_selection_mode);
				select_multiple_cards_from_graveyard(player, target_grave, -1, ai_mode, test, test->qty, &instance->targets[1]);
			}
			else{
				card_instance_t *instance = get_card_instance(player, card);
				select_multiple_cards_from_either_graveyard(player, card, 0, BYTE0(test->ai_selection_mode), BYTE1(test->ai_selection_mode), test, test->qty, &instance->targets[0]);
			}
		}
		generic_activated_ability(player, card, event, flags, cless, black, blue, green, red, white, gvc_costs, td, prompt);
	}

	return 0;
}


/* Action and copy helpers. */

void etb_ability(int player, int card, event_t event, resolve_trigger_t trigger_mode){
	if (trigger_condition == TRIGGER_COMES_INTO_PLAY && affect_me(player, card) && player == reason_for_trigger_controller
	  && player == trigger_cause_controller && card == trigger_cause
	  && !(is_humiliated(player, card, AL_TRIG)) && ! check_for_cip_effects_removal(player, card))
	{
		if (event == EVENT_TRIGGER)
		{
			if (trigger_mode == RESOLVE_TRIGGER_DUH){
				trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}

			event_result |= trigger_mode;
		}
		else if (event == EVENT_RESOLVE_TRIGGER){
				int amount = 1;
				if( is_what(player, card, TYPE_PERMANENT) ){
					amount += card_counts[player][CCOUNTS_YAROK_THE_DESECRATED];
				}
				if( is_what(player, card, TYPE_CREATURE | TYPE_ARTIFACT) ){
					amount += card_counts[player][CCOUNTS_PANHARMONICON];
				}
				if( is_what(player, card, TYPE_LAND) ){
					amount += card_counts[player][CCOUNTS_ANCIENT_GREENWARDEN];
				}
				if( has_subtype(player, card, SUBTYPE_WIZARD) ){
					amount += card_counts[player][CCOUNTS_NABAN_ITERATION];
					amount += count_harmonic_prodigy(player, card);
				}
				if( has_subtype(player, card, SUBTYPE_SHAMAN) && ! has_subtype(player, card, SUBTYPE_WIZARD) ){
					amount += count_harmonic_prodigy(player, card);
				}
				while( amount ){
						call_card_function(player, card, EVENT_ETB_ABILITY);
						amount--;
				}
		}
	}
}

void etb_ability_global(int controller_of_trigger, event_t event, int trigger_mode, type_t type, test_definition_t *test,
						int triggering_player, int triggering_card)
{

	if( trigger_condition == TRIGGER_COMES_INTO_PLAY && reason_for_trigger_controller == triggering_player ){
		if( ! affect_me(triggering_player, triggering_card) ){
			return;
		}

		if( is_humiliated(triggering_player, triggering_card, AL_TRIG) )
			return;

		if( controller_of_trigger != ANYBODY && trigger_cause_controller != controller_of_trigger ){
			return;
		}

		if( check_for_cip_effects_removal(trigger_cause_controller, trigger_cause) ){
			return;
		}

		if( type && ! is_what(trigger_cause_controller, trigger_cause, type) ){
			return;
		}

		if( test != NULL ){
			if( ! new_make_test_in_play(trigger_cause_controller, trigger_cause, -1, test) ){
				return;
			}
			if( test->not_me == 1 && trigger_cause_controller == triggering_player && trigger_cause == triggering_card ){
				return;
			}
		}

		if(event == EVENT_TRIGGER){
			if( trigger_mode == RESOLVE_TRIGGER_DUH ){
				trigger_mode = duh_mode(triggering_player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				get_card_instance(trigger_cause_controller, trigger_cause)->regen_status |= KEYWORD_RECALC_POWER|KEYWORD_RECALC_TOUGHNESS;
				int amount = 1;

				if( is_what(trigger_cause_controller, trigger_cause, TYPE_PERMANENT) ){
					amount += card_counts[triggering_player][CCOUNTS_YAROK_THE_DESECRATED];
				}
				if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE | TYPE_ARTIFACT) ){
					amount += card_counts[triggering_player][CCOUNTS_PANHARMONICON];
				}
				if( is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
					amount += card_counts[triggering_player][CCOUNTS_ANCIENT_GREENWARDEN];
				}
				if( has_subtype(trigger_cause_controller, trigger_cause, SUBTYPE_WIZARD) ){
					amount += card_counts[triggering_player][CCOUNTS_NABAN_ITERATION];
					amount += count_harmonic_prodigy(triggering_player, triggering_card);
				}
				if( has_subtype(triggering_player, triggering_card, SUBTYPE_SHAMAN) && ! has_subtype(triggering_player, triggering_card, SUBTYPE_WIZARD) ){
					amount += count_harmonic_prodigy(triggering_player, triggering_card);
				}
				while( amount ){
						call_card_function(triggering_player, triggering_card, EVENT_ETB_ABILITY);
						amount--;
				}
		}
	}
}


/* Specific enters-play helpers. */

int generic_activated_ability_with_tapsubtype_as_cost(int player, int card, event_t event, generic_activated_ability_flags_t flags,
													int cless, int black, int blue, int green, int red, int white, int gvc_costs,
													target_definition_t *td, const char *prompt, target_definition_t *td_subtype,
													int req_tap)
{
	if( event == EVENT_CAN_ACTIVATE ){
		if( target_available(player, card, td_subtype) < req_tap ){
			return 0;
		}
		return generic_activated_ability(player, card, event, flags, cless, black, blue, green, red, white, gvc_costs, td, prompt);
	}

	if( event == EVENT_ACTIVATE ){
		card_instance_t *instance = get_card_instance(player, card);
		int to_tap[req_tap];
		int num_selected = 0;
		int i;
		for(i=0; i<req_tap; i++){
			char buffer[500];
			char typetext[100];
			char clr[100];
			scnprintf(buffer, 500, "Select an untapped %s%s%s%s%s to tap (%d of %d)",
						td_subtype->required_color ? get_sleighted_color_text(player, card, clr, td_subtype->required_color) : "",
						td_subtype->required_color ? " " : "",
						td_subtype->required_subtype > -1 ? raw_get_subtype_text(td_subtype->required_subtype) : "",
						td_subtype->required_subtype > -1 ? " " : "",
						type_text(typetext, 100, td_subtype->required_type, 0),
						i+1,
						req_tap);
			if( new_pick_target(td_subtype, buffer, 9, 1 | GS_LITERAL_PROMPT) ){
				to_tap[i] = instance->targets[9].card;
				++num_selected;
				state_untargettable(player, to_tap[i], 1);

			}
			else{
				break;
			}
		}
		for(i=0; i<num_selected; i++){
			state_untargettable(player, to_tap[i], 0);
		}
		instance->number_of_targets = 0;
		if( spell_fizzled == 1 ){
			return 0;
		}
		generic_activated_ability(player, card, event, flags, cless, black, blue, green, red, white, gvc_costs, td, prompt);
		if( spell_fizzled != 1 ){
			for(i=0; i<req_tap; i++){
				tap_card(player, to_tap[i]);
			}
		}
		instance->number_of_targets = 0;
	}

	return 0;
}

void disable_legend_rule(int player, int card, event_t event, int t_player){
	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) && in_play(player, card) && !is_humiliated(player, card, AL_STATIC) )
		disable_legend_rule_impl(t_player);
}

/* Spell-cast trigger interfaces. */

static void sp_ability_trigger_impl(int controller_of_trigger, event_t event, int trigger_mode, type_t type, test_definition_t *test,
						int triggering_player, int triggering_card, int allow_copies)
{

	if( trigger_condition == TRIGGER_SPELL_CAST && reason_for_trigger_controller == triggering_player ){
		if( is_what(trigger_cause_controller, trigger_cause, TYPE_LAND) ){
			return;
		}

		if( ! affect_me(triggering_player, triggering_card) ){
			return;
		}

		if( is_humiliated(triggering_player, triggering_card, AL_TRIG) )
			return;

		if( controller_of_trigger != ANYBODY && trigger_cause_controller != controller_of_trigger ){
			return;
		}

		if( check_special_flags2(trigger_cause_controller, trigger_cause, SF2_COPIED_FROM_STACK) && !allow_copies ){
			return;
		}

		if( type && ! is_what(trigger_cause_controller, trigger_cause, type) ){
			return;
		}

		if( test != NULL ){
			if( ! new_make_test_in_play(trigger_cause_controller, trigger_cause, -1, test) ){
				return;
			}
			if( test->not_me == 1 && trigger_cause_controller == triggering_player && trigger_cause == triggering_card ){
				return;
			}
		}

		if(event == EVENT_TRIGGER){
			if( trigger_mode == RESOLVE_TRIGGER_DUH ){
				trigger_mode = duh_mode(triggering_player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}
		else if(event == EVENT_RESOLVE_TRIGGER){
				get_card_instance(trigger_cause_controller, trigger_cause)->regen_status |= KEYWORD_RECALC_POWER|KEYWORD_RECALC_TOUGHNESS;
				int amount = 1;

				if( has_subtype(triggering_player, triggering_card, SUBTYPE_WIZARD) ){
					amount += count_harmonic_prodigy(triggering_player, triggering_card);
				}
				if( has_subtype(triggering_player, triggering_card, SUBTYPE_SHAMAN) && ! has_subtype(triggering_player, triggering_card, SUBTYPE_WIZARD) ){
					amount += count_harmonic_prodigy(triggering_player, triggering_card);
				}
				while( amount ){
						call_card_function(triggering_player, triggering_card, EVENT_SP_ABILITY);
						amount--;
				}
		}
	}
}

void sp_ability_trigger(int controller_of_trigger, event_t event, int trigger_mode, type_t type, test_definition_t *test,
						int triggering_player, int triggering_card){
	return sp_ability_trigger_impl(controller_of_trigger, event, trigger_mode, type, test, triggering_player, triggering_card, 0);
}


/* Life-gain and loss-prevention helpers. */

#define life_gain_context_push push_affected_card_stack
#define life_gain_context_pop pop_affected_card_stack
int life_to_lose_on_gain_life;
int suspend_cannot_lose_the_game;

static void gain_life_impl(int player, int amount, int from_lifelink){
	if( player == ANYBODY ){
		gain_life(current_turn, amount);
		gain_life(1-current_turn, amount);
		return;
	}
	if( amount <= 0 || player_bits[player] & PB_CANT_GAIN_LIFE || !life_total_can_change(player) ){
		return;
	}
	if( event_flags & EA_LICH ){
		push_affected_card_stack();	//push_affected_card_stack()
		int old_life_gained = life_gained;
		int old_life_to_lose_on_gain_life = life_to_lose_on_gain_life;
		life_gained = amount;
		life_to_lose_on_gain_life = 0;
		dispatch_xtrigger2(current_turn, XTRIGGER_REPLACE_GAIN_LIFE, "gaining life", 0, player, from_lifelink);
		amount = life_gained;
		life_gained = old_life_gained;
		life_to_lose_on_gain_life = old_life_to_lose_on_gain_life;
		pop_affected_card_stack();	//pop_affected_card_stack()
	}
	if( amount > 0 ){
		// real_gain_life(player, amount);
		life[player] += amount;
		increase_trap_condition(player, TRAP_LIFE_GAINED, amount);
	//	play_sound_effect(WAV_LIFEGAIN);
		if( event_flags & EA_LICH ){
			int old_life_gained = life_gained;
			life_gained = amount;
			dispatch_trigger2(current_turn, TRIGGER_GAIN_LIFE, "gained life", 0, player, -1);
			life_gained = old_life_gained;
		}
		if( life_gain_draw_count[player] ){	// liched[player]
			draw_cards(player, amount);
		}
		// end real_gain_life()
	}
	else if( amount < 0 )
		lose_life(player, abs(amount));
	if( life_to_lose_on_gain_life > 0 )
		lose_life(player, life_to_lose_on_gain_life);
}

void gain_life(int player, int amount){
	return gain_life_impl(player, amount, 0);
}

void gain_life_from_lifelink(int player, int amount){
	return gain_life_impl(player, amount, 1);
}

int trigger_gain_life(int player, int card, event_t event, int who_gains, resolve_trigger_t trigger_mode)
{
  int amt;
  if (trigger_condition == TRIGGER_GAIN_LIFE && reason_for_trigger_controller == player && (amt = life_gained) > 0
	  && (who_gains == ANYBODY || who_gains == trigger_cause_controller) && affect_me(player, card) && !(is_humiliated(player, card, AL_TRIG)))
	{
	  if (event == EVENT_TRIGGER)
		{
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}

	  if (event == EVENT_RESOLVE_TRIGGER)
		return amt;
	}

  return 0;
}

int player_can_gain_life_as_cost(int player){
	if( player_bits[player] & PB_CANT_GAIN_LIFE ){
		return 0;
	}
	if( !life_total_can_change(player) ){
		return 0;
	}
	return 1;
}

static int can_lose_the_game_impl(int player)
{
  for (int controller = 0; controller < 2; ++controller)
    for (int card = 0; card < active_cards_count[controller]; ++card)
    {
      card_instance_t *instance = in_play(controller, card);
      if (!instance)
        continue;
      if (is_what(controller, card, TYPE_PERMANENT))
      {
        int id = get_id(controller, card);
        int prevents_loss = 0;
        if (id == CARD_ID_PLATINUM_ANGEL || id == CARD_ID_LICHS_MASTERY)
          prevents_loss = player == controller;
        else if (id == CARD_ID_GIDEON_OF_THE_TRIALS_EMBLEM)
        {
          int has_gideon = check_battlefield_for_subtype(player, TARGET_TYPE_PLANESWALKER, SUBTYPE_GIDEON);
          prevents_loss = has_gideon && player == controller;
        }
        else if (id == CARD_ID_ABYSSAL_PERSECUTOR)
          prevents_loss = player != controller;
        if (prevents_loss && !is_humiliated(controller, card, AL_STATIC))
          return 0;
      }
      else if (is_what(controller, card, TYPE_EFFECT))
      {
        instance = get_card_instance(controller, card);
        if (instance->display_pic_csv_id == CARD_ID_ANGELS_GRACE && player == controller)
          return 0;
      }
    }
  return 1;
}

int can_lose_the_game(int player){	//see aether_revolt.c > card_exquisite_archangel()
	if( suspend_cannot_lose_the_game )
		return 1;

	int i;
	for(i=0; i<2; i++){
		int count = 0;
		while( count < active_cards_count[i] ){
				if( in_play(i, count)  ){
					if( is_what(i, count, TYPE_PERMANENT) ){
						int id = get_id(i, count);
						if( (id == CARD_ID_PLATINUM_ANGEL
								|| id == CARD_ID_LICHS_MASTERY
								|| (id == CARD_ID_GIDEON_OF_THE_TRIALS_EMBLEM && check_battlefield_for_subtype(player, TARGET_TYPE_PLANESWALKER, SUBTYPE_GIDEON)))
								&& i == player && !(is_humiliated(i, count, AL_STATIC)) ){
							return 0;
						}
						if( id == CARD_ID_ABYSSAL_PERSECUTOR && i != player && !(is_humiliated(i, count, AL_STATIC)) ){
							return 0;
						}
					}
					else if( is_what(i, count, TYPE_EFFECT) ){
						card_instance_t *instance = get_card_instance(i, count);
						if( instance->display_pic_csv_id == CARD_ID_ANGELS_GRACE && i == player ){
							return 0;
						}
					}
				}
				count++;
		}
	}
	return 1;
}

void lose_the_game(int player){
	if (check_battlefield_for_id(player, CARD_ID_EXQUISITE_ARCHANGEL) ){
		life[player] = -1;
	}
	else{
		if (player == ANYBODY){	// draw
			if (ai_is_speculating == 1){
				life[0] = life[1] = -99;
			} else {
				real_lose_the_game(ANYBODY);
			}
		} else if (can_lose_the_game(player)){
			if (ai_is_speculating == 1){
				life[player] = -99;
				life[1-player] = 20;
			} else {
				real_lose_the_game(player);
			}
		}
	}
}

#undef life_gain_context_push
#undef life_gain_context_pop

/* Cannot-lose protection helpers. */

void ereboss_titan_effect(int player){
	int count = count_graveyard(player)-1;
	while( count > -1 ){
			if( cards_data[get_grave(player)[count]].id == CARD_ID_EREBOSS_TITAN  && hand_count[player] ){
				int fake = add_card_to_hand(player, get_grave(player)[count]);
				int choice = DIALOG(player, fake, EVENT_ACTIVATE, DLG_NO_STORAGE, DLG_RANDOM,
										"Return Erebos's Titan to your hand", 1, 10,
										"Decline", 1, 1);
				if( choice == 1 ){
					discard(player, 0, player);
					from_grave_to_hand(player, count, TUTOR_HAND);
				}
				obliterate_card(player, fake);
			}
			count--;
	}
}

int remove_until_upkeep_impl(int player, int card, int t_player, int t_card, int whose_upkeep, int discard_cards_equal_to_toughness){
	int legacy = -1;
	if( in_play(t_player, t_card) ){
		int token = is_token(t_player, t_card);
		int iid = get_original_internal_card_id(t_player, t_card);
		int owner = get_owner(t_player, t_card);
		int csvid = cards_data[iid].id, csvids[2] = {-1, -1}, meld;
		int pic_num = get_card_image_number(csvid, t_player, t_card);
		if( (meld = IS_MELDED(csvid)) ){
			unmeld(csvid, &csvids[0], &csvids[1]);
			iid = get_internal_card_id_from_csv_id(csvids[0]);
			pic_num = 0;
		}
		kill_card(t_player, t_card, KILL_EXILE);
		if( ! token && is_what(-1, iid, TYPE_PERMANENT) ){
			again:;
			legacy = create_legacy_effect(player, card, &remove_until_upkeep_legacy);
			card_instance_t *leg = get_card_instance(player, legacy);
			leg->targets[0].player = owner;
			leg->targets[0].card = iid;
			leg->targets[1].player = whose_upkeep;
			leg->targets[1].card = discard_cards_equal_to_toughness ? 66 : -1;
			leg->display_pic_csv_id = csvid;
			leg->display_pic_num = pic_num;
			if( meld ){
				iid = get_internal_card_id_from_csv_id(csvids[1]);
				meld = 0;
				goto again;
			}
		}
	}
	return legacy;
}

int remove_until_upkeep(int player, int card, int t_player, int t_card, int whose_upkeep){
	return remove_until_upkeep_impl(player, card, t_player, t_card, whose_upkeep, 0);
}


/* Native life-loss engine. */

int remove_until_upkeep_discard_cards_equal_to_toughness(int player, int card, int t_player, int t_card, int whose_upkeep){
	return remove_until_upkeep_impl(player, card, t_player, t_card, whose_upkeep, 1);
}


/* Leaves-play test interfaces. */

int test_leaves_play_mode(int triggering_player, int triggering_card, event_t event, int controller, resolve_trigger_t mode, test_definition_t *test, int can_be_suppressed, int can_be_duplicated)
{
  if (test->not_me == 1 && trigger_cause_controller == triggering_player && trigger_cause == triggering_card)
	return 0;

  if (trigger_condition == TRIGGER_LEAVE_PLAY
	  && affect_me(triggering_player, triggering_card)
	  && new_make_test_in_play(trigger_cause_controller, trigger_cause, 0, test)
	  && reason_for_trigger_controller == triggering_player
	  && (trigger_cause_controller == controller || controller == ANYBODY)
	  && (!is_humiliated(triggering_player, triggering_card, AL_TRIG) || !can_be_suppressed) )
	{
	  if( is_this_dying(trigger_cause_controller, trigger_cause) && check_for_death_trigger_removal(trigger_cause_controller, trigger_cause) && can_be_suppressed ){
		return 0;
	  }

	  if (event == EVENT_TRIGGER)
		{
		  if (!can_be_suppressed)
			{
				  int amount = 1;
				  if( can_be_duplicated )
					{
					  if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && is_this_dying(trigger_cause_controller, trigger_cause) )
						amount += card_counts[triggering_player][CCOUNTS_TEYSA_KARLOV];
					}
				  while(amount)
					{
					  if( is_what(triggering_player, triggering_card, TYPE_EFFECT) )
						dispatch_event_arbitrary_to_one_card(triggering_player, triggering_card, EVENT_LEAVES_PLAY_ABILITY, trigger_cause_controller, trigger_cause, -1, -1);
					  else
						call_card_function(triggering_player, triggering_card, EVENT_LEAVES_PLAY_ABILITY);
					  amount--;
					}
				  return amount;
			}
		  event_result |= mode;
		}
	  else if (event == EVENT_RESOLVE_TRIGGER )
		{
		  if (!can_be_suppressed)
				return 0;

		  int amount = 1;
		  if( can_be_duplicated )
			{
			  if( is_what(trigger_cause_controller, trigger_cause, TYPE_CREATURE) && is_this_dying(trigger_cause_controller, trigger_cause) )
				amount += card_counts[triggering_player][CCOUNTS_TEYSA_KARLOV];
			}
		  int num = amount;
		  while(amount)
			{
			  if( is_what(triggering_player, triggering_card, TYPE_EFFECT) )
				dispatch_event_arbitrary_to_one_card(triggering_player, triggering_card, EVENT_LEAVES_PLAY_ABILITY, trigger_cause_controller, trigger_cause, -1, -1);
			  else
				call_card_function(triggering_player, triggering_card, EVENT_LEAVES_PLAY_ABILITY);
			  amount--;
			}
			return num;
		}
	}
  return 0;
}



int test_leaves_play(int triggering_player, int triggering_card, event_t event, int controller, test_definition_t *test, int can_be_suppressed, int can_be_duplicated)
{
	return test_leaves_play_mode(triggering_player, triggering_card, event, controller, RESOLVE_TRIGGER_MANDATORY, test, can_be_suppressed, can_be_duplicated);
}

int upkeep_trigger_mode_impl(int player, int card, event_t event, resolve_trigger_t trigger_mode, int no_check)
{
	int upk = 0;
    if (trigger_condition == TRIGGER_UPKEEP && affect_me(player, card) && reason_for_trigger_controller == player &&
	(is_what(player, card, TYPE_EFFECT) || !(is_humiliated(player, card, AL_TRIG))) && (no_check || (upk = count_upkeeps(current_turn) > 0) )
	){
		if (event == EVENT_TRIGGER){
			if (trigger_mode == RESOLVE_TRIGGER_DUH){
				trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;
			}
			event_result |= trigger_mode;
		}

		if (event == EVENT_RESOLVE_TRIGGER){
			if( no_check ){
				return 1;
			}
			return upk;
		}
	}

	return 0;
}


int effect_unearth(int player, int card, event_t event)
{
  int p;
  int c;
  card_instance_t *instance;
  int iid;
  card_instance_t *reanimated_instance;

  instance = get_card_instance(player, card);
  p = instance->targets[0].player;
  c = instance->targets[0].card;
  haste(p, c, event);
  if (instance->targets[1].player < 0)
  {
    reanimated_instance = in_play(p, c);
    if (reanimated_instance != NULL)
    {
      instance->targets[1].player = 0;
      set_special_flags(p, c, 0x4000);
    }
  }
  other_leaves_play(player, card, p, c, event, 0, 0);
  if (event == EVENT_LEAVES_PLAY_ABILITY)
  {
    iid = get_original_internal_card_id(p, c);
    reanimated_instance = get_card_instance(p, c);
    add_card_to_rfg(reanimated_instance->state >> 0xc & 1, iid);
    kill_card(player, card, KILL_EXILE);
    return 0;
  }
  if (instance->targets[1].card != 0x42)
  {
    if (eot_trigger(player, card, event))
    {
      instance->targets[1].card = 0x42;
      reanimated_instance = get_card_instance(p, c);
      if ((reanimated_instance->state & 0x800000) == 0)
      {
        kill_card(p, c, KILL_EXILE);
        return 0;
      }
    }
  }
  return 0;
}


static int haste_and_exile_your_upkeep(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);

	if( instance->damage_target_player > -1 ){
		haste(instance->damage_target_player, instance->damage_target_card, event);
	}

	if( current_turn == instance->damage_target_player && upkeep_trigger(player, card, event) ){
		kill_card(instance->damage_target_player, instance->damage_target_card, KILL_EXILE);
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}


/* Mass reanimation stages all recipients before any enter the battlefield. */
static int new_reanimate_all_impl(int player, int card, int targ_player,
                                  test_definition_t *this_test, reanimate_mode_t action,
                                  counter_t counter_type, int (*effect_fn)(int, int, event_t),
                                  ReanimationBeforeEtb before_etb)
{
  int value;
  reanimate_mode_t living_death;
  int selected;
  card_instance_t *instance;
  int result;
  int *shift;
  int *next_shift;
  int can_cast;
  unsigned int turn;
  int *entry;
  int index;
  unsigned int player_00;
  int titan_player;
  int reanimated_count;
  int *aura_count;
  int source_or_limit;
  int aura_offset;
  int zone_offset;
  int caster_aura_count;
  unsigned int aura_pass;
  unsigned int count_or_limit;
  int trc[2];
  int ac[2];
  test_definition_t this_test2;
  int to_reanimate[2][500];
  int auras[2][500];

  source_or_limit = -1;
  if (card != -1)
  {
    source_or_limit = get_id(player, card);
  }
  value = grafdiggers_cages(player, TYPE_CREATURE, TUTOR_FROM_GRAVE);
  living_death = action & REANIMATE_SPECIAL_LIVING_DEAD;
  trc[0] = 0;
  trc[1] = 0;
  ac[0] = 0;
  ac[1] = 0;
  reanimated_count = 0;
  titan_player = -1;
  index = 0;
  do
  {
    if ((targ_player == index) || (targ_player == 2))
    {
      if ((source_or_limit == 0x16a1) && (targ_player == index))
      {
        instance = get_card_instance(player, card);
        count_or_limit = instance->info_slot;
      }
      else
      {
        count_or_limit = -1;
      }
      entry = graveyard_ptr_mutable[index];
      selected = count_graveyard(index);
      selected = selected + -1;
      if ((int)count_or_limit < selected)
      {
        do
        {
          result = is_what(-1, entry[selected], 0x47);
          if ((result != 0) &&
              (result = new_make_test(index, entry[selected], -1, this_test), result != 0))
          {
            result = entry[selected];
            if (targ_player != 2)
            {
              result = is_what(-1, result, 2);
              if (result != 0)
              {
                titan_player = 1 - index;
              }
              result = entry[selected];
            }
            result = is_what(-1, result, 2);
            if ((result == 0) ||
                ((result = is_what(-1, entry[selected], 2), value == 0 && (result != 0))))
            {
              result = has_subtype_by_id(player, (unsigned int)cards_data[entry[selected]].id,
                                         SUBTYPE_AURA);
              if (result == 0)
              {
                result = trc[index];
                if (result < 500)
                {
                  to_reanimate[index][result] = entry[selected];
                  trc[index] = result + 1;
                  if (living_death == REANIMATE_DEFAULT)
                  {
                    remove_card_from_grave(index, selected);
                  }
                  else
                  {
                    rfg_card_from_grave(index, selected);
                  }
                  reanimated_count = reanimated_count + 1;
                }
              }
              else
              {
                result = add_card_to_hand(player, entry[selected]);
                instance = get_card_instance(player, result);
                instance->state = instance->state | 0x20;
                hand_count[player] = hand_count[player] + -1;
                can_cast = call_card_function_i(instance, player, result, EVENT_CAN_CAST);
                obliterate_card_and_recycle(player, result);
                if (can_cast != 0)
                {
                  result = ac[index];
                  if (result < 500)
                  {
                    auras[index][result] = entry[selected];
                    ac[index] = result + 1;
                    if (living_death == REANIMATE_DEFAULT)
                    {
                      remove_card_from_grave(index, selected);
                    }
                    else
                    {
                      rfg_card_from_grave(index, selected);
                    }
                    reanimated_count = reanimated_count + 1;
                  }
                }
              }
            }
          }
          selected = selected + -1;
        } while (selected != count_or_limit);
      }
    }
    index = index + 1;
  } while (index != 2);
  if (living_death != REANIMATE_DEFAULT)
  {
    default_test_definition(&this_test2, 2);
    new_manipulate_all(player, card, 2, &this_test2, ACT_KILL_SACRIFICE);
    aura_count = ac;
    aura_offset = 0;
    do
    {
      value = *aura_count;
      if (0 < value)
      {
        entry = auras[0] + aura_offset;
        source_or_limit = value;
        if (500 < value)
        {
          source_or_limit = 500;
        }
        index = 0;
        do
        {
          selected = add_card_to_hand(player, *entry);
          if (-1 < selected)
          {
            instance = get_card_instance(player, selected);
            turn = instance->state;
            hand_count[player] = hand_count[player] + -1;
            instance->state = turn | 0x20;
            result = call_card_function_i(instance, player, selected, EVENT_CAN_CAST);
            obliterate_card_and_recycle(player, selected);
            if ((result == 0) && (shift = entry, index < source_or_limit))
            {
              do
              {
                next_shift = shift + 1;
                *shift = shift[1];
                shift = next_shift;
              } while (next_shift != auras[0] + source_or_limit + aura_offset);
            }
          }
          index = index + 1;
          entry = entry + 1;
        } while (index != value);
      }
      aura_count = aura_count + 1;
      aura_offset = aura_offset + 500;
    } while (aura_offset != 1000);
  }
  if ((action & REANIMATE_ALL_UNDER_CASTERS_CONTROL) == REANIMATE_DEFAULT)
  {
    value = 0;
    zone_offset = 0;
    do
    {
      index = ac[value];
      if (0 < index)
      {
        entry = auras[0] + zone_offset;
        do
        {
          selected = *entry;
          bool return_card = living_death == REANIMATE_DEFAULT;
          if (!return_card && check_rfg(value, (unsigned int)cards_data[selected].id))
          {
            remove_card_from_rfg(value, (unsigned int)cards_data[selected].id);
            return_card = true;
          }
          if (return_card)
          {
            selected = add_card_to_hand_invisible(value, selected);
            *entry = selected;
          }
          entry = entry + 1;
        } while (entry != auras[0] + index + zone_offset);
      }
      index = trc[value];
      if (0 < index)
      {
        entry = to_reanimate[0] + zone_offset;
        do
        {
          selected = *entry;
          bool return_card = living_death == REANIMATE_DEFAULT;
          if (!return_card && check_rfg(value, (unsigned int)cards_data[selected].id))
          {
            remove_card_from_rfg(value, (unsigned int)cards_data[selected].id);
            return_card = true;
          }
          if (return_card)
          {
            selected = add_card_to_hand_invisible(value, selected);
            *entry = selected;
          }
          entry = entry + 1;
        } while (entry != to_reanimate[0] + index + zone_offset);
      }
      value = value + 1;
      zone_offset = zone_offset + 500;
    } while (value != 2);
    aura_pass = 0;
    turn = current_turn;
    do
    {
      player_00 = aura_pass ^ turn;
      value = ac[player_00];
      if (0 < value)
      {
        entry = auras[player_00];
        do
        {
          index = *entry;
          entry = entry + 1;
          reanimate_permanent_impl(player_00, -1, player_00, index,
                                   action | REANIMATE_SPECIAL_R_ALL, COUNTER_invalid,
                                   (CardFunction)0x0, before_etb);
          turn = current_turn;
        } while (entry != auras[player_00] + value);
      }
      aura_pass = aura_pass + 1;
    } while (aura_pass != 2);
    count_or_limit = 0;
    do
    {
      turn = turn ^ count_or_limit;
      value = trc[turn];
      if (0 < value)
      {
        entry = to_reanimate[turn];
        do
        {
          index = *entry;
          entry = entry + 1;
          reanimate_permanent_impl(turn, -1, turn, index, action | REANIMATE_SPECIAL_R_ALL,
                                   COUNTER_invalid, (CardFunction)0x0, before_etb);
        } while (to_reanimate[turn] + value != entry);
      }
      count_or_limit = count_or_limit + 1;
      turn = current_turn;
    } while (count_or_limit != 2);
  }
  else
  {
    caster_aura_count = ac[player];
    if (0 < caster_aura_count)
    {
      entry = auras[player];
      do
      {
        value = *entry;
        bool return_card = living_death == REANIMATE_DEFAULT;
        if (!return_card && check_rfg(player, (unsigned int)cards_data[value].id))
        {
          remove_card_from_rfg(player, (unsigned int)cards_data[value].id);
          return_card = true;
        }
        if (return_card)
        {
          value = add_card_to_hand(player, value);
          *entry = value;
        }
        entry = entry + 1;
      } while (auras[player] + caster_aura_count != entry);
    }
    count_or_limit = trc[player];
    if (0 < (int)count_or_limit)
    {
      entry = to_reanimate[player];
      do
      {
        value = *entry;
        bool return_card = living_death == REANIMATE_DEFAULT;
        if (!return_card && check_rfg(player, (unsigned int)cards_data[value].id))
        {
          remove_card_from_rfg(player, (unsigned int)cards_data[value].id);
          return_card = true;
        }
        if (return_card)
        {
          value = add_card_to_hand(player, value);
          *entry = value;
        }
        entry = entry + 1;
      } while (to_reanimate[player] + count_or_limit != entry);
    }
    index = 1 - player;
    value = ac[index];
    if (0 < value)
    {
      entry = auras[index];
      do
      {
        selected = *entry;
        bool return_card = living_death == REANIMATE_DEFAULT;
        if (!return_card && check_rfg(index, (unsigned int)cards_data[selected].id))
        {
          remove_card_from_rfg(player, (unsigned int)cards_data[selected].id);
          return_card = true;
        }
        if (return_card)
        {
          selected = add_card_to_hand_invisible(player, selected);
          instance = get_card_instance(player, selected);
          caster_aura_count = caster_aura_count + 1;
          instance->state = instance->state ^ 0x1000;
          auras[player][count_or_limit] = selected;
        }
        entry = entry + 1;
      } while (auras[index] + value != entry);
    }
    value = trc[index];
    if (0 < value)
    {
      entry = to_reanimate[index];
      do
      {
        selected = *entry;
        bool return_card = living_death == REANIMATE_DEFAULT;
        if (!return_card && check_rfg(index, (unsigned int)cards_data[selected].id))
        {
          remove_card_from_rfg(player, (unsigned int)cards_data[selected].id);
          return_card = true;
        }
        if (return_card)
        {
          selected = add_card_to_hand_invisible(player, selected);
          instance = get_card_instance(player, selected);
          instance->state = instance->state ^ 0x1000;
          to_reanimate[player][count_or_limit] = selected;
          count_or_limit = count_or_limit + 1;
        }
        entry = entry + 1;
      } while (to_reanimate[index] + value != entry);
    }
    ac[player] = caster_aura_count;
    trc[player] = count_or_limit;
    ac[index] = 0;
    trc[index] = 0;
    value = ac[player];
    if (0 < value)
    {
      entry = auras[player];
      do
      {
        index = *entry;
        entry = entry + 1;
        instance = get_card_instance(player, index);
        instance->state = instance->state & 0xffffffdf;
        reanimate_permanent_impl(player, card, player, index, action | REANIMATE_SPECIAL_R_ALL,
                                 COUNTER_invalid, (CardFunction)0x0, before_etb);
      } while (entry != auras[player] + value);
    }
    value = trc[player];
    if (0 < value)
    {
      index = 0;
      do
      {
        entry = &to_reanimate[player][index];
        instance = get_card_instance(player, *entry);
        instance->state = instance->state & 0xffffffdf;
        ++index;
        reanimate_permanent_impl(player, card, player, *entry, action | REANIMATE_SPECIAL_R_ALL,
                                 COUNTER_invalid, (CardFunction)0x0, before_etb);
      } while (index != value);
    }
  }
  if (-1 < titan_player)
  {
    ereboss_titan_effect(titan_player);
  }
  return reanimated_count;
}


/* Haste/delayed-removal family. */
static int haste_and_kill_at_eot(int player, int card, event_t event, int kill_mode);
int haste_and_remove_eot(int player, int card, event_t event);
int haste_and_sacrifice_eot(int player, int card, event_t event);
static int generic_haste_and_kill_at_eot_legacy(int player, int card, event_t event);
int haste_and_remove_at_beginning_of_next_end_step(int player, int card, int t_player,
                                                        int t_card, int kill_mode);
void haste_and_sacrifice_token_at_end_of_next_turn(token_generation_t *token, int beast,
                                                        int number);
void haste_and_remove_token_at_end_of_next_turn(token_generation_t *token, int beast,
                                                     int number);

int new_reanimate_all(int player, int card, int targ_player, test_definition_t *this_test, reanimate_mode_t action){
	return new_reanimate_all_impl(player, card, targ_player, this_test, action, 0, NULL, NULL);
}

/* As with single-card reanimation, attach caller bookkeeping before entry. */
int new_reanimate_all_with_function(int player, int card, int targ_player,
                                   test_definition_t *test, reanimate_mode_t action,
                                   ReanimationBeforeEtb before_etb)
{
  return new_reanimate_all_impl(player, card, targ_player, test, action,
                               COUNTER_P1_P1, NULL, before_etb);
}

void reanimate_all(int player, int card, int targ_player, int type, int flag1, int subtype, int flag2, int color, int flag3, int id, int flag4, int cc, int flag5, reanimate_mode_t action)
{
	test_definition_t test;
	new_default_test_definition(&test, type, "");
	test.type_flag = flag1;
	test.subtype = subtype;
	test.subtype_flag = flag2;
	test.color = color;
	test.color_flag = flag3;
	test.id = id;
	test.id_flag = flag4;
	test.cmc = cc;
	test.cmc_flag = flag5;
	new_reanimate_all(player, card, targ_player, &test, action);
}

static int shapeshift_target_effect(int player, int card, event_t event)
{
  /* Local storage:
   * targets[0]: Redundant copy of {instance->damage_target_player, instance->damage_target_card}
   * targets[1].player: mode
   * targets[1].card: internal_card_id to change into
   * targets[2].player: effect to add, if SHAPESHIFT_EFFECT_WHEN_REMOVE is set
   * targets[7].player & targets[8].card: token characteristic-setting effects
   * targets[10].player: previous special_infos (when copying a token, it has to set them on the card being copied to; this is used to restore them afterward)
   */
  card_instance_t* instance = get_card_instance(player, card);
  int t_player = instance->damage_target_player, t_card = instance->damage_target_card;

  int mode = instance->targets[1].player;
  int iid = instance->targets[1].card;
  CardFunction effect_fn = (CardFunction)target_load_pointer(&instance->targets[2]);
  int counter_type = BYTE3(mode);

  // Copy the base characteristics before the engine rebuilds subtypes.
  if (event == EVENT_CHANGE_BASE_CHARACTERISTICS && affect_me(t_player, t_card) && iid != -1)
	{
	  event_result = iid;
	  if (mode & SHAPESHIFT_IMPL_COPYING_TOKEN)
		set_special_flags2(t_player, t_card, SF2_TEMPORARY_COPY_OF_TOKEN);
	}

  if (mode & SHAPESHIFT_IMPL_COPYING_TOKEN)
	token_characteristic_setting_effects(player, card, event, t_player, t_card);

  if (((mode & SHAPESHIFT_UNTIL_EOT) && eot_trigger(player, card, event))
	  || (event == EVENT_STATIC_EFFECTS && (mode & SHAPESHIFT_IMPL_COUNTER_FLAG)
		  && !count_counters(t_player, t_card, counter_type)))
	{
	  if ((mode & SHAPESHIFT_EFFECT_WHEN_REMOVE) && effect_fn != (CardFunction)(intptr_t)-1)
		create_targetted_legacy_activate(instance->damage_source_player, instance->damage_source_card,
										 effect_fn,
										 t_player, t_card);

	  if ((mode & SHAPESHIFT_IMPL_COPYING_TOKEN) && !check_special_flags2(player, card, SF2_TEMPORARY_COPY_OF_TOKEN))	// ie, another shapeshift effect isn't overwriting it too
		set_special_infos(t_player, t_card, instance->targets[10].player);

	  if ((mode & SHAPESHIFT_RESET_DLR_AT_EOE) && check_special_flags3(player, card, SF3_LEGEND_RULE_DISABLED))
		remove_special_flags(t_player, t_card, SF3_LEGEND_RULE_DISABLED);

	  kill_card(player, card, KILL_EXILE);

	  card_instance_t* aff = get_card_instance(t_player, t_card);
	  aff->regen_status |= KEYWORD_RECALC_CHANGE_TYPE;
	  get_abilities(t_player, t_card, EVENT_CHANGE_TYPE, -1);
	  if (in_play(t_player, t_card))
		verify_legend_rule(t_player, t_card, get_id(t_player, t_card));
	}

  return 0;
}

int real_shapeshift_target(int src_player, int src_card, int t_player, int t_card, int turn_into_player, int turn_into_card, int mode)
{
  int legacy = create_targetted_legacy_effect_replace(src_player, src_card, &shapeshift_target_effect, t_player, t_card);
  card_instance_t* leg = get_card_instance(src_player, legacy);
  leg->targets[0].player = t_player;
  leg->targets[0].card = t_card;
  leg->targets[1].player = mode & ~SHAPESHIFT_IMPL_COPYING_TOKEN;
  leg->targets[10].player = 0;

  if (turn_into_player == -1)
	leg->targets[1].card = turn_into_card;
  else
	{
	  card_instance_t* turn_into = get_card_instance(turn_into_player, turn_into_card);
	  int iid = turn_into->internal_card_id;
	  if (iid == -1)
		iid = turn_into->backup_internal_card_id;

	  if( mode & SHAPESHIFT_ADD_ARTIFACT && !(cards_data[iid].type & TYPE_ARTIFACT) ){	// not is_what() - deliberately ignore SF2_MYCOSYNTH_LATTICE
		  iid = create_a_card_type(iid);
		  cards_data[iid].type |= TYPE_ARTIFACT;
		}

	  leg->targets[1].card = iid;

	  if (copy_token_characteristics_for_clone(src_player, legacy, turn_into_player, turn_into_card))
		{
		  leg->targets[1].player |= SHAPESHIFT_IMPL_COPYING_TOKEN;
		  leg->targets[10].player = get_special_infos(t_player, t_card);
		  if (check_special_flags2(t_player, t_card, SF2_TEMPORARY_COPY_OF_TOKEN))
			{
			  /* Another shapeshift effect is already overwriting the token.  Make it so this effect is the only one setting the token's characteristic values,
			   * and so we restore the original special_infos, not the one temporarily set by the first effect. */
			  card_instance_t* inst;
			  int p, c;
			  for (p = 0; p <= 1; ++p)
				for (c = 0; c < active_cards_count[p]; ++c)
				  if ((inst = in_play(p, c)) && inst->internal_card_id == LEGACY_EFFECT_CUSTOM && inst->info_slot_fn == shapeshift_target_effect
					  && inst->damage_target_player == p && inst->damage_target_card == c
					  && (inst->targets[1].player & SHAPESHIFT_IMPL_COPYING_TOKEN)
					  && !check_special_flags2(p, c, SF2_TEMPORARY_COPY_OF_TOKEN))
					{
					  set_special_flags2(p, c, SF2_TEMPORARY_COPY_OF_TOKEN);
					  leg->targets[10].player = get_special_infos(p, c);
					  /* There *should* be only one unflagged effect, since currently all shapeshift effects that copy another permanent end at end of turn, but
					   * continue searching just in case. */
					}
			}
		  set_special_infos(t_player, t_card, get_special_infos(src_player, legacy));
		}
	}
	card_instance_t* targ_inst = get_card_instance(t_player, t_card);
	targ_inst->regen_status |= KEYWORD_RECALC_ALL;
	get_abilities(t_player, t_card, EVENT_CHANGE_TYPE, -1);
	get_abilities(t_player, t_card, EVENT_SET_COLOR, -1);
	get_abilities(t_player, t_card, EVENT_ABILITIES, -1);
	if (is_what(t_player, t_card, TYPE_CREATURE))
		{
		  get_abilities(t_player, t_card, EVENT_TOUGHNESS, -1);
		  if (targ_inst->internal_card_id != -1)	// destroyed during get_abilities by lethal damage or toughness < 0
			get_abilities(t_player, t_card, EVENT_POWER, -1);
		}

  return legacy;
}

void replace_all_instances_of_one_color_word_with_another(int player, int card, int t_player, int t_card){
	int options[6] = {0, 1, 1, 1, 1, 1};
	int i;
	if( player == AI ){
		for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
			options[i] = 0;
		}
		int colors_to_sleight = cards_ptr[get_id(t_player, t_card)]->sleight_color;
		if( ! check_special_flags3(t_player, t_card, SF3_HARDCODED_SLEIGHT_WORDS_REPLACED) ){
			set_special_flags3(t_player, t_card, SF3_HARDCODED_SLEIGHT_WORDS_REPLACED);
			cards_ptr[get_id(t_player, t_card)]->sleight_color = colors_to_sleight = get_colors_to_sleight_from_text(get_id(t_player, t_card));
		}
		for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
			if( colors_to_sleight & (1<<i) ){
				if( ! get_card_instance(t_player, t_card)->color_id[i] ){
					options[i] = 1;
				}
			}
		}
		for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
			if( get_card_instance(t_player, t_card)->color_id[i] ){
				options[get_card_instance(t_player, t_card)->color_id[i]] = 1;
			}
		}
	}
	int orig_color = DIALOG(player, card, EVENT_RESOLVE_SPELL, DLG_NO_STORAGE, DLG_NO_CANCEL, DLG_OMIT_ILLEGAL,
							"From Black...", 	options[1], 1,
							"From Blue...", 	options[2], 1,
							"From Green...", 	options[3], 1,
							"From Red...", 		options[4], 1,
							"From White...", 	options[5], 1);

	// 10/4/2004: It can't change a word to the same word. It must be a different word.
	for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
		options[i] = 0;
	}
	options[orig_color] = 1;

	int s_color = DIALOG(player, card, EVENT_RESOLVE_SPELL, DLG_RANDOM, DLG_NO_STORAGE, DLG_NO_CANCEL, DLG_OMIT_ILLEGAL,
						"...to Black", 	!options[1], ((orig_color == COLOR_WHITE || orig_color == COLOR_GREEN) ? 10 : 1),
						"...to Blue", 	!options[2], ((orig_color == COLOR_RED || orig_color == COLOR_GREEN) ? 10 : 1),
						"...to Green", 	!options[3], ((orig_color == COLOR_BLACK || orig_color == COLOR_BLUE) ? 10 : 1),
						"...to Red", 	!options[4], ((orig_color == COLOR_BLUE || orig_color == COLOR_WHITE) ? 10 : 1),
						"...to White", 	!options[5], ((orig_color == COLOR_RED || orig_color == COLOR_BLACK) ? 10 : 1));

	if( ! get_card_instance(t_player, t_card)->color_id[orig_color] ){
		get_card_instance(t_player, t_card)->color_id[orig_color] = s_color;
	}
	for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
		if(get_card_instance(t_player, t_card)->color_id[i] == orig_color){
			get_card_instance(t_player, t_card)->color_id[i] = s_color;
		}
	}
}

void replace_all_instances_of_one_basic_land_type_word_with_another(int player, int card, int t_player, int t_card){

	int options[6] = {0, 1, 1, 1, 1, 1};
	int i;
	if( player == AI ){
		for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
			options[i] = 0;
		}
		int colors_to_hack = cards_ptr[get_id(t_player, t_card)]->hack_colors;
		if( ! check_special_flags3(t_player, t_card, SF3_HARDCODED_HACK_WORDS_REPLACED) ){
			set_special_flags3(t_player, t_card, SF3_HARDCODED_HACK_WORDS_REPLACED);
			cards_ptr[get_id(t_player, t_card)]->hack_colors = colors_to_hack = get_colors_to_hack_from_csvid(get_id(t_player, t_card));
		}
		for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
			if( colors_to_hack & (1<<i) ){
				if( ! get_card_instance(t_player, t_card)->hack_mode[i] ){
					options[i] = 1;
				}
			}
		}
		for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
			if( get_card_instance(t_player, t_card)->hack_mode[i] ){
				options[get_card_instance(t_player, t_card)->hack_mode[i]] = 1;
			}
		}
	}
	int orig_color = DIALOG(player, card, EVENT_RESOLVE_SPELL, DLG_NO_STORAGE, DLG_NO_CANCEL, DLG_OMIT_ILLEGAL,
							"From Swamp...", 	options[1], 1,
							"From Island...", 	options[2], 1,
							"From Forest...", 	options[3], 1,
							"From Mountain...", options[4], 1,
							"From Plain...", 	options[5], 1);

	// 10/4/2004: It can't change a word to the same word. It must be a different word.
	for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
		options[i] = 0;
	}
	options[orig_color] = 1;

	int s_color = DIALOG(player, card, EVENT_RESOLVE_SPELL, DLG_NO_STORAGE, DLG_RANDOM, DLG_NO_CANCEL, DLG_OMIT_ILLEGAL,
						"...to Swamp", 		!options[1], ((orig_color == COLOR_WHITE || orig_color == COLOR_GREEN) ? 10 : 1),
						"...to Island", 	!options[2], ((orig_color == COLOR_RED || orig_color == COLOR_GREEN) ? 10 : 1),
						"...to Forest", 	!options[3], ((orig_color == COLOR_BLACK || orig_color == COLOR_BLUE) ? 10 : 1),
						"...to Mountain", 	!options[4], ((orig_color == COLOR_BLUE || orig_color == COLOR_WHITE) ? 10 : 1),
						"...to Plain", 		!options[5], ((orig_color == COLOR_RED || orig_color == COLOR_BLACK) ? 10 : 1));

	if( ! get_card_instance(t_player, t_card)->hack_mode[orig_color] ){
		get_card_instance(t_player, t_card)->hack_mode[orig_color] = s_color;
	}
	for(i=COLOR_BLACK; i<=COLOR_WHITE; i++){
		if(get_card_instance(t_player, t_card)->hack_mode[i] == orig_color){
			get_card_instance(t_player, t_card)->hack_mode[i] = s_color;
		}
	}
}

int reveal_card_until_you_reveal_test(int player, int t_player, test_definition_t *test,
                                           int flags)
{
  int *deck = deck_ptr[t_player];
  unsigned int qty = test->qty;
  int wanted, limit;
  if (flags & 0x1000)
  {
    wanted = count_deck(t_player);
    if ((int)(qty & 255) < wanted)
      wanted = qty & 255;
    limit = (test->qty >> 8) & 255;
  }
  else
  {
    wanted = count_deck(t_player);
    if ((int)qty < wanted)
      wanted = qty;
    limit = count_deck(t_player);
  }
  int target_deck_size = count_deck(t_player);
  int scanned = 0;
  uint32_t packed_result = UINT32_MAX;
  if (deck[0] != -1 && wanted > 0 && limit > 0)
  {
    if (target_deck_size < limit)
      limit = target_deck_size;
    int deck_copy[limit];
    int recipient = (flags & 0x100) ? t_player : player;
    int removed = 0;
    int found = 0;
    int last_added = -1;
    // A moved match closes the gap in the live deck. Keep a separate
    // count of cards revealed for the display and the reveal limit.
    while (scanned < limit && deck[scanned - removed] != -1)
    {
      int pos = scanned - removed;
      deck_copy[scanned] = deck[pos];
      if (new_make_test(t_player, deck[pos], -1, test))
      {
        int iid = deck[pos];
        if (flags & 0xe0)
        {
          if ((flags & 0xc0) && is_what(-1, iid, 2) && grafdiggers_cages(player, TYPE_CREATURE, 1))
            goto after_move;
          ++removed;
          last_added = add_card_to_hand(recipient, iid);
          remove_card_from_deck(t_player, pos);
          if (!(flags & 0x100) && player != t_player)
          {
            if (player == 0 && t_player == 1)
              add_state(player, last_added, 0x1000);
            else if (player == 1 && t_player == 0)
              remove_state(player, last_added, 0x1000);
          }
          if (flags & 0x80)
            add_state(recipient, last_added, 0x10);
          if (flags & 0xc0)
          {
            set_special_flags(recipient, last_added, 0x10000);
            put_into_play(recipient, last_added);
          }
        }
      after_move:
        if (flags & 0x800)
        {
          rfg_card_in_deck(t_player, pos);
          ++removed;
        }
        if (flags & 0x200)
        {
          int report = last_added < 0 ? iid : last_added;
          if (found == 0)
            packed_result = (uint16_t)report;
          else if (found == 1)
            packed_result |= (uint32_t)report << 16;
        }
        ++found;
      }
      ++scanned;
      if (found == wanted || scanned == limit)
        break;
    }
    /* These ignored-return displays are informational. AI trial runs must
       leave the real action's one-shot acknowledgements untouched. */
    if (!duel_host_is_headless() || duel_host_scripted_input())
    {
      show_deck(current_turn, deck_copy, scanned, "Cards revealed.", 0, gs_done_008b40e0);
      show_deck(current_turn ^ 1, deck_copy, scanned, "Cards revealed.", 0, gs_done_008b40e0);
    }
    // Treasure Keeper offers the cast after the cards have been revealed.
    if ((flags & RCUYRT_PLAY_SPELL_FOR_FREE) && found && can_legally_play_iid(player, deck[scanned - 1]) &&
        (IS_AI(player) || do_dialog(player, player, -1, -1, -1, " Cast without paying its mana cost\n Pass", 0) == 0))
    {
      if (play_card_in_deck_for_free(player, t_player, scanned - 1) >= 0)
        ++removed;
    }
    int remaining = scanned - removed;
    if (remaining > 0)
    {
      if (flags & 1)
        mill(t_player, remaining);
      if (flags & 2)
        put_top_x_on_bottom(player, t_player, remaining);
      if (flags & 4)
        put_top_x_on_bottom_in_random_order(t_player, remaining);
      if (flags & 8)
        for (int i = 0; i < remaining; ++i)
          rfg_top_card_of_deck(t_player);
    }
  }
  if (flags & RCUYRT_SHUFFLE_REST)
    shuffle(t_player);
  if (flags & RCUYRT_RETURN_REVEALED_CARDS)
    packed_result = (uint32_t)scanned;
  return (int32_t)packed_result;
}


/* Reanimation family. */
static int new_reanimate_all_impl(int player, int card, int targ_player,
                                  test_definition_t *this_test, reanimate_mode_t action,
                                  counter_t counter_type, int (*effect_fn)(int, int, event_t),
                                  ReanimationBeforeEtb before_etb);
int new_reanimate_all(int player, int card, int targ_player, test_definition_t *this_test,
                           reanimate_mode_t action);
static int reanimate_permanent_impl(int player, int card, int target_graveyard, int selected,
                                  reanimate_mode_t action, counter_t counter_type,
                                  CardFunction effect_fn, ReanimationBeforeEtb before_etb);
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
static int haste_and_exile_your_upkeep(int player, int card, event_t event);
int effect_unearth(int player, int card, event_t event);
void ereboss_titan_effect(int player);
int upkeep_trigger_mode_impl(int player, int card, event_t event,
                                  resolve_trigger_t trigger_mode, int no_check);

static int discard_card_by_int_id(int player, int int_crd_id, int effect, test_definition_t *this_test, int source_of_effect){
	int result = -1;
	int count = active_cards_count[player]-1;
	while( count > -1 ){
			if( in_hand(player, count) ){
				card_instance_t *crd = get_card_instance(player, count);
				int good = 0;
				if( int_crd_id > -1 && crd->internal_card_id == int_crd_id ){
					good = 1;
				}
				if( int_crd_id == -1 && new_make_test_in_play(player, count, -1, this_test) ){
					good = 1;
				}
				if( good == 1 ){
					result = get_id(player, count);
					if( (effect & EC_KARN_LIBERATED) || (effect & EC_SELECT_CARD) || (effect & EC_GERRARDS_VERDICT) ){
						result = count;
					}
					if( effect & EC_DISCARD ){
						new_discard_card(player, count, source_of_effect, 0);
					}
					if( effect & EC_RFG ){
						rfg_card_in_hand(player, count);
					}
					if( effect & EC_PUT_ON_TOP ){
						put_on_top_of_deck(player, count);
					}
					if( effect & EC_PUT_ON_BOTTOM ){
						put_on_bottom_of_deck(player, count);
					}
					if( int_crd_id > -1 ){
						break;
					}
				}
			}
			count--;
	}
	return result;
}

int new_effect_coercion(ec_definition_t *this_definition, test_definition_t *this_test){
	int initial_index = 0;
	int ai_index = 0;
	int initial_hand[50];
	int ai_hand[50];

	test_definition_t test_default;
	if (!this_test){
		default_test_definition(&test_default, TYPE_ANY);
		this_test = &test_default;
	}

	if( this_definition->cards_to_reveal > 0 ){
		if( this_definition->cards_to_reveal > hand_count[this_definition->target_player] ){
			this_definition->cards_to_reveal = hand_count[this_definition->target_player];
		}

		int count = 0;
		while( count < active_cards_count[this_definition->target_player] ){
			   if( in_hand(this_definition->target_player, count) ){
				   initial_hand[initial_index] = get_original_internal_card_id(this_definition->target_player, count);
				   initial_index++;
			   }
			   count++;
		}

		test_definition_t this_test2;
		new_default_test_definition(&this_test2, TYPE_ANY, "Select a card to reveal.");

		while( ai_index < this_definition->cards_to_reveal){
				int selected = select_card_from_zone(this_definition->target_player, this_definition->target_player, initial_hand, initial_index, 1,
													AI_MIN_VALUE, -1, &this_test2);
				if( selected != -1 ){
					ai_hand[ai_index] = initial_hand[selected];
					ai_index++;
					int i;
					for(i=selected; i<(initial_index-1); i++){
						initial_hand[i] = initial_hand[i+1];
					}
					initial_index--;
				}
		}
	}
	int result = -1;
	if( !(this_definition->effect & EC_ALL_WHICH_MATCH_CRITERIA) ){

		int i;
		for (i = 0; i < this_definition->qty; ++i){
			int iid = -1;

			if( this_definition->cards_to_reveal < 1){
				if (hand_count[this_definition->target_player] <= 0){
					break;
				}
				this_test->zone = TARGET_ZONE_HAND;
				int no_cancel = 0;
				if( check_battlefield_for_special_card(-1, -1, this_definition->target_player, 0, this_test) ){
					no_cancel = 1;
				}

				int selected = new_select_a_card(this_definition->who_choses, this_definition->target_player, TUTOR_FROM_HAND, no_cancel,
												 this_definition->ai_selection_mode, -1, this_test);
				if( selected == -1 ){
					break;
				}
				iid = get_original_internal_card_id(this_definition->target_player, selected);
			}
			else{
				if (ai_index <= 0){
					break;
				}
				int no_cancel = 0;
				int j;
				for (j = 0; j < ai_index; ++j){
					if (new_make_test(this_definition->target_player, ai_hand[j], -1, this_test)){
						no_cancel = 1;
						break;
					}
				}
				int selected = select_card_from_zone(this_definition->who_choses, this_definition->target_player, ai_hand, ai_index, no_cancel,
													 this_definition->ai_selection_mode, -1, this_test);
				if( selected == -1 ){
					break;
				}
				iid = ai_hand[selected];
				--ai_index;
				for (j = selected; j < ai_index; ++j){
					ai_hand[j] = ai_hand[j + 1];
				}
			}
			if( iid != -1 ){
				result = discard_card_by_int_id(this_definition->target_player, iid, this_definition->effect, 0, this_definition->who_choses);
			}
		}
	}
	else{
		if( this_definition->cards_to_reveal < 1){
			reveal_target_player_hand(this_definition->target_player);
			discard_card_by_int_id(this_definition->target_player, -1, this_definition->effect, this_test, this_definition->who_choses);
		}
		else{
			show_deck( this_definition->who_choses, ai_hand, ai_index, "Target player revealed these.", 0, str_Done );
			int k;
			for(k=0; k<ai_index; k++){
				if( new_make_test(this_definition->target_player, ai_hand[k], -1, this_test) ){
					discard_card_by_int_id(this_definition->target_player, ai_hand[k], EC_DISCARD, NULL, this_definition->who_choses);
				}
			}
		}
	}

	return result;
}

/* The surviving release worker covers for_life == 1. */
static void cannot_lose_the_game_impl(int player, int card, event_t event, int who_cant_lose, int for_life, int for_poison, int for_draw_on_empty_deck){

	/* Local data usage:
	 * targets[5].player: Amount of life loss being hidden from the engine
	 * targets[5].card: Amount of poison counters being hidden from the engine
	 * targets[6].player: who who_cant_lose was the last time this was called
	 * targets[6].card: set to 17 once this begins leaving play
	 */

	// Everything here (except for card drawing) is deliberately checked continuously, not just during state-based effects or similar.

	card_instance_t* instance = in_play(player, card);
	// Make sure in play and initialized
	if (!instance){
		return;
	}

	if (instance->targets[5].player < 0 || instance->targets[5].card < 0){
		instance->targets[5].player = 0;
		instance->targets[5].card = 0;
		instance->targets[6].player = who_cant_lose;
	}

	// Restore lost life, poison counters
	int restore_life_poison = 0;
	if (instance->targets[6].player != who_cant_lose){
		// Preventing death from a different player than before - restore lost life/poison for old player before doing anything else
		restore_life_poison = 1;
	}
	leaves_play(player, card, event, 0, 0);
	if (event == EVENT_LEAVES_PLAY_ABILITY){	// Call even if somehow changing control at the same time
		restore_life_poison = 1;
		// Prevent further suppression of life loss or poison counters by this card as it leaves play
		instance->targets[6].card = 17;
	}
	if (restore_life_poison){
		if (for_poison){
			raw_set_poison(instance->targets[6].player, POISON_COUNTERS(instance->targets[6].player) + instance->targets[5].card);
		}
		instance->targets[5].card = 0;

		if (for_life){
			life[instance->targets[6].player] -= instance->targets[5].player;
		}
		instance->targets[5].player = 0;

		instance->targets[6].player = who_cant_lose;
	}

	// If we are at 0 cards and we would draw a card, instead do nothing
	if (trigger_condition == TRIGGER_REPLACE_CARD_DRAW
		&& deck_ptr[who_cant_lose][0] == -1
		&& reason_for_trigger_controller == who_cant_lose
		&& affect_me(player, card)
		&& for_draw_on_empty_deck
		&& !suppress_draw
	   ){
		if (event == EVENT_TRIGGER){
			event_result = RESOLVE_TRIGGER_MANDATORY;
		} else if (event == EVENT_RESOLVE_TRIGGER){
			suppress_draw = 1;
		}
	}

	// Store changes of life that reduce to below 1
	if (for_life){
		if (life[who_cant_lose] < 1 && instance->targets[6].card != 17){
			int diff = 1 - life[who_cant_lose];
			life[who_cant_lose] += diff;
			instance->targets[5].player += diff;
		} else if (life[who_cant_lose] > 1 && instance->targets[5].player > 0){
			int diff = MIN(life[who_cant_lose] - 1, instance->targets[5].player);
			life[who_cant_lose] -= diff;
			instance->targets[5].player -= diff;
		}
	}

	// Store changes of poison counter that increase above 9
	if (for_poison){
		if (POISON_COUNTERS(who_cant_lose) > 9 && instance->targets[6].card != 17){
			int diff = POISON_COUNTERS(who_cant_lose) - 9;
			raw_set_poison(who_cant_lose, 9);
			instance->targets[5].card += diff;
		} else if (POISON_COUNTERS(who_cant_lose) < 9 && instance->targets[5].card > 0){
			int diff = MIN(9 - POISON_COUNTERS(who_cant_lose), instance->targets[5].card);
			raw_set_poison(who_cant_lose, POISON_COUNTERS(who_cant_lose) + diff);
			instance->targets[5].card -= diff;
		}
	}
}

void cannot_lose_the_game(int player, int card, event_t event, int who_cant_lose){
	cannot_lose_the_game_impl(player, card, event, who_cant_lose, 1, 1, 1);
}

void cannot_lose_the_game_for_having_less_than_0_life(int player, int card, event_t event, int who_cant_lose){
	cannot_lose_the_game_impl(player, card, event, who_cant_lose, 1, 0, 0);
}

int lose_life(int player, int amount)
{
  if (amount <= 0)
	return 0;
  if (player == ANYBODY){
	  int l = lose_life(current_turn, amount);
	  l += lose_life(1-current_turn, amount);
	  return l;
  } else if (player != 0 && player != 1){
	  return 0;
  }

  /* Poor man's trigger.  Mark cards we're interested in that were in play at start of life loss, then resolve them all.  Can't just resolve them as we go
   * through, because Oath of Lim-Dul and Lich's Tomb could let you sacrifice something that should be triggering simultaneously.  (Come to think of it, the
   * engine's normal triggers probably wouldn't work right for those, either.) */

  if( !life_total_can_change(player) )
	return 0;

  int c, marked[2][151] = {{0}}, any_player = 0, any_opp = 0;
  card_instance_t* instance;

  for (c = 0; c < active_cards_count[player]; ++c)
	if ((instance = in_play(player, c)))
	  {
		int csvid = cards_data[instance->internal_card_id].id;
		if ((csvid == CARD_ID_TRANSCENDENCE
			|| csvid == CARD_ID_OATH_OF_LIM_DUL
			|| csvid == CARD_ID_LICHS_TOMB
			|| csvid == CARD_ID_GONTIS_MACHINATIONS
			|| csvid == CARD_ID_LICHS_MASTERY
			|| csvid == CARD_ID_VILIS_BROKER_OF_BLOOD)
			&& !is_humiliated(player, c, AL_TRIG))
		  {
			marked[player][c] = csvid;
			any_player = 1;
		  }
	  }

  for (c = 0; c < active_cards_count[1-player]; ++c)
	if ((instance = in_play(1-player, c)))
	  {
		int csvid = cards_data[instance->internal_card_id].id;
		if ((csvid == CARD_ID_MINDCRANK
			|| csvid == CARD_ID_EXQUISITE_BLOOD)
			&& !is_humiliated(1-player, c, AL_TRIG))
		  {
			marked[1-player][c] = csvid;
			any_opp = 1;
		  }
	  }

  increase_trap_condition(player, TRAP_LIFE_LOST, amount);
  life[player] -= amount;
  if (amount > 0)
	play_sound_effect(WAV_LIFELOSS);

  // Deliberately do not check in-play again

  if (any_player)
	for (c = 0; c < active_cards_count[player]; ++c)
	  switch (marked[player][c])
		{
		  case CARD_ID_TRANSCENDENCE:
			gain_life(player, 2 * amount);
			break;

		  case CARD_ID_OATH_OF_LIM_DUL:
			oath_of_lim_dul_lifeloss_trigger(player, c, amount);
			break;

		  case CARD_ID_LICHS_TOMB:
			impose_sacrifice(player, c, player, amount, TYPE_PERMANENT, 0, 0, 0, 0, 0, 0, 0, -1, 0);
			break;

		  case CARD_ID_GONTIS_MACHINATIONS:
			if( get_card_instance(player, c)->targets[1].player != 66){
				add_energy(player, 1);
				get_card_instance(player, c)->targets[1].player=66;
			}
			break;

		  case CARD_ID_LICHS_MASTERY:
			lichs_mastery_lifeloss_trigger(player, c, amount);
			break;

		  case CARD_ID_VILIS_BROKER_OF_BLOOD:
			draw_cards(player, amount);
			break;
		}

  if (any_opp)
	for (c = 0; c < active_cards_count[1-player]; ++c)
	  switch (marked[1-player][c])
		{
		  case CARD_ID_MINDCRANK:
			mill(player, amount);
			break;

		  case CARD_ID_EXQUISITE_BLOOD:
			gain_life(1 - player, amount);
			break;
		}

  return amount;
}

/* Named-card selection uses the source-owned picker in choose_a_card.cpp. */
int new_card_from_list(int player, int mode, test_definition_t *test){
	// bitflags for mode :
	// 1 --> must return a correct value
	// 2 --> Will return a CSVID
	// 4 --> Will return an Internal Card Id

	if (ai_is_speculating == 1)
		return -1;

	type_t typs = test->type;
	if (typs == TYPE_ANY)
		typs |= TARGET_TYPE_PLANESWALKER;

	switch (test->type_flag){
		case DOESNT_MATCH:
			typs = ~typs;
			break;
		case F1_NO_CREATURE:
			typs &= ~TYPE_CREATURE;
			break;
		case F1_NO_PWALKER:
			typs &= ~TARGET_TYPE_PLANESWALKER;
			break;
		case F1_NONARTIFACT_CREATURE:
			typs |= TYPE_CREATURE;
			typs &= ~TYPE_ARTIFACT;
			break;
		default:
			break;
	}

	/* No calls to this restrict color except Glittering Wish (multicolor), and the best we can do for that is disable
	 * colorless. */
	color_test_t cols = -1;
	if (test->color_flag == F3_MULTICOLORED)
		cols = ~COLOR_TEST_COLORLESS;

	int csvid;
	if (mode & 1)
		csvid = choose_a_card_test_ct(test->message, test, cols, typs);
	else
		csvid = choose_a_card_test_ct_allow_cancel(test->message, test, cols, typs);

	if (csvid < 0)
		return -1;

	if ((mode & 4) && !(mode & 2))
		return get_internal_card_id_from_csv_id(csvid);
	else
		return csvid;
}

int reveal_cards_from_your_hand(int player, int card, test_definition_t *this_test){

	int choice = 0;
	int result = 0;
	int revealed[100];
	if( player != AI || SEAT_IS_REMOTE(1) ){
		choice = do_dialog(player, player, card, -1, -1, " Auto mode\n Manual mode", 0);
	}
	if( choice == 0 ){
		int i;
		for(i=0;i<active_cards_count[player]; i++){
			if( in_hand(player, i) && new_make_test_in_play(player, i, -1, this_test) ){
				card_instance_t *rev_card = get_card_instance(player, i);
				revealed[result] = rev_card->internal_card_id;
				result++;
			}
		}
	}
	else{
		int your_hand[100];
		int hand_index = 0;
		int i;
		for(i=0;i<active_cards_count[player]; i++){
			if( in_hand(player, i) ){
				card_instance_t *rev_card = get_card_instance(player, i);
				your_hand[hand_index] = rev_card->internal_card_id;
				hand_index++;
			}
		}
		int to_show = hand_index;
		while( result < hand_index ){
				int selected = show_deck( HUMAN, your_hand, to_show, "Choose a card to reveal", 0, str_Done );
				if( selected != -1 && new_make_test(player, your_hand[selected], -1, this_test) ){
					revealed[result] = your_hand[selected];
					int k;
					for(k=selected; k<hand_index; k++){
						your_hand[k] = your_hand[k+1];
					}
					to_show--;
					result++;
				}
				else{
					break;
				}
		}
	}
	if( result > 0 ){
		show_deck( HUMAN, revealed, result, "Player revealed these cards", 0, str_Done );
	}
	return result;
}

void mana_into_string(int cless, int black, int blue, int green, int red, int white, test_definition_t *this_test){
	char buffer[100];
	int k;
	int pos = 0;
	if( cless != 0 ){
		if( cless == -1 || cless == 40 ){
			pos +=scnprintf(buffer+pos, 100-pos, "X");
		}
		else{
			pos +=scnprintf(buffer+pos, 100-pos, "%d", cless);
		}
	}
	for(k=0; k<black; k++){
		pos +=scnprintf(buffer+pos, 100-pos, "B");
	}
	for(k=0; k<blue; k++){
		pos +=scnprintf(buffer+pos, 100-pos, "U");
	}
	for(k=0; k<green; k++){
		pos +=scnprintf(buffer+pos, 100-pos, "G");
	}
	for(k=0; k<red; k++){
		pos +=scnprintf(buffer+pos, 100-pos, "R");
	}
	for(k=0; k<white; k++){
		pos +=scnprintf(buffer+pos, 100-pos, "W");
	}
	strcpy(this_test->message, buffer);
}

static const char* has_mana_to_cast_target(int who_chooses, int player, int card, int targeting_player, int targeting_card)
{
  return has_mana_to_cast_id(who_chooses, hack_current_event, get_id(player, card)) ? NULL : "not enough mana";
}

int can_play_cards_as_though_they_had_flash(int player, int card, event_t event, target_definition_t* td, const char* prompt, int literal)
{
  if (event != EVENT_CAN_ACTIVATE && event != EVENT_ACTIVATE)
	return 0;

  if ((IS_AI(player) || event == EVENT_CAN_ACTIVATE) && td->extra == -1)
	{
	  td->special |= TARGET_SPECIAL_EXTRA_FUNCTION;
	  td->extra = target_predicate_extra(has_mana_to_cast_target);
	}

  hack_current_event = event;

  if (event == EVENT_CAN_ACTIVATE)
	return can_target(td);

  if (event == EVENT_ACTIVATE)
	{
	  if (!literal)
		{
		  load_text(0, prompt);
		  prompt = text_lines[0];
		}

	  card_instance_t* instance = get_card_instance(player, card);
	  instance->number_of_targets = 0;
	  if (pick_next_target_noload(td, prompt)
		  && charge_mana_from_id(player, instance->targets[0].card, event, -1))
		{
		  instance->number_of_targets = 0;
		  play_card_in_hand_for_free(instance->targets[0].player, instance->targets[0].card);
		  cant_be_responded_to = 1;	// The spell will be respondable to, but this (fake) activation won't
		}
	}

  return 0;

}

static int fx_permanents_destroyed_this_way_accumulate(int player, int card, event_t event)
{
  card_instance_t* inst = get_card_instance(player, card);

  if (trigger_condition == TRIGGER_LEAVE_PLAY && affect_me(player, card) && player == reason_for_trigger_controller
      && event == EVENT_TRIGGER
      && !(BYTE1(get_card_instance(player, card)->eot_toughness) & 2))	// Already mid-resolution
    {
      int tgt = find_target(inst, trigger_cause_controller, trigger_cause);
      if (tgt < 0)	// Already recorded this one
		return 0;

      inst->targets[tgt] = inst->targets[inst->number_of_targets - 1];	// struct copy
      --inst->number_of_targets;

      if (get_card_instance(trigger_cause_controller, trigger_cause)->kill_code == KILL_DESTROY)
		{
		  uint16_t count = HIWORD(inst->eot_toughness);
		  ++count;
		  SET_BYTE2(inst->eot_toughness) = BYTE0(count);
		  SET_BYTE3(inst->eot_toughness) = BYTE1(count);

		  if (inst->targets[10].card != 0xdeadcad)
			{
			  inst->targets[10].card = 0xdeadcad;
			  inst->targets[10].player = 0;
			}

		  if (trigger_cause_controller == 0)
			{
			  count = LOWORD(inst->targets[10].player);
			  ++count;
			  SET_BYTE0(inst->targets[10].player) = BYTE0(count);
			  SET_BYTE1(inst->targets[10].player) = BYTE1(count);
			}
		  else if (trigger_cause_controller == 1)	// it had *better* be
			{
			  count = HIWORD(inst->targets[10].player);
			  ++count;
			  SET_BYTE2(inst->targets[10].player) = BYTE0(count);
			  SET_BYTE3(inst->targets[10].player) = BYTE1(count);
			}
		}
    }

  if (fx_permanents_destroyed_this_way_accumulate_triggering(player, card, event)
      || event == EVENT_PHASE_CHANGED || event == EVENT_CLEANUP)
    {
      SET_BYTE1(inst->eot_toughness) |= 2;	// prevent re-entry
      if (BYTE1(inst->eot_toughness) & 1)	// Another effect was created along with this one to hold more targets
		{
		  card_instance_t* other;
		  int c;
		  for (c = 0; c < active_cards_count[player]; ++c)
			if ((other = in_play(player, c))
				&& other->damage_source_card == inst->damage_source_card && other->damage_source_player == inst->damage_source_player
				&& other->internal_card_id == inst->internal_card_id && other->info_slot == inst->info_slot
				&& c != card)
			  {
				SET_BYTE2(other->eot_toughness) += BYTE2(inst->eot_toughness);
				SET_BYTE3(other->eot_toughness) += BYTE3(inst->eot_toughness);
				SET_BYTE2(inst->eot_toughness) = 0;
				SET_BYTE3(inst->eot_toughness) = 0;

				if (inst->targets[10].card == 0xdeadcad)
				  {
					if (other->targets[10].card != 0xdeadcad)
					  {
						other->targets[10].card = 0xdeadcad;
						other->targets[10].player = 0;
					  }
					if (other->number_of_targets >= 11)	// Urk.
					  --other->number_of_targets;

					int count = LOWORD(inst->targets[10].player);
					count += LOWORD(other->targets[10].player);
					SET_BYTE0(other->targets[10].player) = BYTE0(count);
					SET_BYTE1(other->targets[10].player) = BYTE1(count);

					count = HIWORD(inst->targets[10].player);
					count += HIWORD(other->targets[10].player);
					SET_BYTE2(other->targets[10].player) = BYTE0(count);
					SET_BYTE3(other->targets[10].player) = BYTE1(count);

					inst->targets[10].player = 0;
				  }

				kill_card(player, card, KILL_EXILE);
				return 0;
			  }
		}

      if (inst->targets[10].card != 0xdeadcad)
		{
		  inst->targets[10].card = 0xdeadcad;
		  inst->targets[10].player = 0;
		}

      int csvid = inst->display_pic_csv_id;
	  int iid = get_internal_card_id_from_csv_id(csvid);
      call_card_fn(cards_data[iid].code_pointer, inst, player, card, EVENT_RESOLVE_GENERAL_EFFECT);
      kill_card(player, card, KILL_EXILE);
    }

  return 0;
}


card_instance_t* legacy_permanents_destroyed_this_way_accumulate(int src_player, int src_card, card_instance_t* previous_effect, int tgt_player, int tgt_card)
{
  // It is obscene that not even effect cards can use their full targets array.

  if (previous_effect == NULL)
	previous_effect = get_card_instance(src_player, create_legacy_effect(src_player, src_card, fx_permanents_destroyed_this_way_accumulate));
  else if (previous_effect->number_of_targets == 10) // targets[10] holds the per-controller totals
    {
      SET_BYTE1(previous_effect->eot_toughness) |= 1;
      previous_effect = get_card_instance(src_player, create_legacy_effect(src_player, src_card, fx_permanents_destroyed_this_way_accumulate));
      SET_BYTE1(previous_effect->eot_toughness) |= 1;
    }

  if (tgt_player >= 0)
	{
	  previous_effect->targets[previous_effect->number_of_targets].player = tgt_player;
	  previous_effect->targets[previous_effect->number_of_targets++].card = tgt_card;
	}
  return previous_effect;
}

int exile_top_x_card_you_may_play_them(int player, int card, int howmany, test_definition_t *test, int t_player, mpcfe_mode_t flags){
	int amount = MIN( howmany, count_deck(t_player) );
	int legacy = -1;
	if( amount ){
		char buffer[100];
		int pos = scnprintf(buffer, 100, "Cards exiled");
		if( card != -1 ){
			scnprintf(buffer + pos, 100-pos, " by %s", cards_ptr[get_id(player, card)]->name);
		}
		int *deck = deck_ptr[t_player];
    if (!duel_host_is_headless() || duel_host_scripted_input())
      show_deck(player, deck, amount, buffer, 0, str_Done );
		int count = 0;
		while( deck[0] != -1 && count < amount ){
				int iid = deck_ptr[t_player][0];
				if (iid != -1){
					rfg_top_card_of_deck(t_player);
					if( test == NULL || new_make_test(t_player, iid, -1, test) ){
						legacy = create_may_play_card_from_exile_effect(player, card, t_player, cards_data[iid].id, flags);
					}
				}
				count++;
		}
	}
	return legacy;
}


static int haste_and_kill_at_eot(int player, int card, event_t event, int kill_mode){

	if( get_card_instance(player, card)->damage_target_player > -1 ){
		card_instance_t *instance = get_card_instance(player, card);
		int p = instance->damage_target_player;
		int c = instance->damage_target_card;

		haste(p, c, event);

		if( trigger_condition == TRIGGER_EOT && affect_me(player, card) && reason_for_trigger_controller == player ){
			if( instance->targets[1].player > 0 ){
				instance->targets[1].player--;
			}
			else{
				if(event == EVENT_TRIGGER){
					event_result |= RESOLVE_TRIGGER_MANDATORY;
				}
				else if(event == EVENT_RESOLVE_TRIGGER){
						if( ! check_state(p, c, STATE_OUBLIETTED) && kill_mode ){
							switch( kill_mode ){
									case KILL_SACRIFICE:
									{
										if( p == instance->targets[0].player ){
											kill_card(p, c, KILL_SACRIFICE);
										}
										break;
									}
									case ACT_BOUNCE:
										bounce_permanent(p, c);
										break;
									case KILL_DESTROY:
									case KILL_BURY:
									case KILL_EXILE:
										kill_card(p, c, kill_mode);
										break;
							}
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


static int generic_haste_and_kill_at_eot_legacy(int player, int card, event_t event ){
	return haste_and_kill_at_eot(player, card, event, get_card_instance(player, card)->targets[1].card);
}


int haste_and_remove_eot(int player, int card, event_t event ){
	return haste_and_kill_at_eot(player, card, event, KILL_EXILE);
}


static int reanimate_permanent_impl(int player, int card, int target_graveyard, int selected, reanimate_mode_t action, counter_t counter_type, int (*effect_fn)(int, int, event_t), void (*before_etb)(int, int, int, int)){
	// player = who get the reanimate card
	// target_graveyard = the player who owns the graveyard in which the cards to reanimate is

	if( selected == -1 ){
		return -1;
	}

	if (action < 0){
		action = 0;
	}

	const int *grave = get_grave(target_graveyard);
	int ca_player = (action & REANIMATE_UNDER_OWNER_CONTROL) ? target_graveyard : player;
	int card_added = (action & REANIMATE_SPECIAL_R_ALL) ? selected : add_card_to_hand(ca_player, grave[selected] );

	if( !(action & REANIMATE_SPECIAL_R_ALL) ){
		remove_card_from_grave(target_graveyard, selected);
	}

	if( !(action & REANIMATE_RETURN_TO_HAND) ){
		if( is_what(-1, grave[selected], TYPE_CREATURE) && grafdiggers_cages(player, TYPE_CREATURE, TUTOR_FROM_GRAVE) ){
			return -1;
		}
	}

	if ((action & REANIMATE_ATTACH_AS_AURA) && player >= 0 && card >= 0){
		/* Set damage_target_player/card before put_into_play(), so that
		 * 1. It displays as attached while prompting for the creature's come-into-play effects
		 * 2. If the creature's come-into-play effects destroy itself or the aura, the other gets sacrificed (if player/card is Animate Dead or similar) */
		set_special_flags(player, card, SF_TARGETS_ALREADY_SET);
		attach_aura_to_target(player, card, EVENT_RESOLVE_SPELL, ca_player, card_added);

		card_instance_t* instance = get_card_instance(player, card);
		instance->damage_target_player = instance->targets[0].player = ca_player;
		instance->damage_target_card = instance->targets[0].card = card_added;
	}

	if ((action & REANIMATE_ATTACH_AURA_TO_REANIMATOR) && player >= 0 && card >= 0){
		/* Set damage_target_player/card before put_into_play(), so that
		 * 1. It displays as attached while prompting for the creature's come-into-play effects
		 * 2. If the creature's come-into-play effects destroy itself or the aura, the other gets sacrificed (if player/card is Animate Dead or similar) */
		set_special_flags(ca_player, card_added, SF_TARGETS_ALREADY_SET);
		attach_aura_to_target(ca_player, card_added, EVENT_RESOLVE_SPELL, player, card);

		card_instance_t* instance = get_card_instance(ca_player, card_added);
		instance->damage_target_player = instance->targets[0].player = player;
		instance->damage_target_card = instance->targets[0].card = card;
	}

	int effect_src = card >= 0 ? card : card_added;

	if (counter_type != COUNTER_invalid){
		++hack_silent_counters;
		add_counter(player, card, ca_player, card_added, counter_type);
		--hack_silent_counters;
	}

	if (action & REANIMATE_TAP){
		get_card_instance(ca_player, card_added)->state |= STATE_TAPPED;	// not tap_card() to avoid the extra EVENT_TAP_CARD
	}

	if (action & REANIMATE_PLUS1_PLUS1_COUNTER){
		add_1_1_counter(player, card, ca_player, card_added);
	}

	if (action & REANIMATE_MINUS1_MINUS1_COUNTER){
		add_minus1_minus1_counters(player, card, ca_player, card_added, 1);
	}

	if (effect_fn){
		create_targetted_legacy_effect(player, effect_src, effect_fn, ca_player, card_added);
	}

	if (action == REANIMATE_UNEARTH){
		convert_to_token(ca_player, card_added);
		set_special_flags(ca_player, card_added, SF_UNEARTH);
		set_special_flags2(ca_player, card_added, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE);
	}

	// Grimoire of the Dead, Dread Slaver, Rise From the Grave
	if (action & REANIMATE_ADD_BLACK_ZOMBIE){
		change_color(player, effect_src, ca_player, card_added, COLOR_TEST_BLACK, CHANGE_COLOR_ADD|CHANGE_COLOR_NO_SOUND);
		add_a_subtype_permanently(player, effect_src, ca_player, card_added, SUBTYPE_ZOMBIE);
	}

	if (action & REANIMATE_HASTE_AND_EXILE_AT_EOT){
		create_targetted_legacy_effect(player, effect_src, &haste_and_remove_eot, ca_player, card_added);
	}

	if (action & REANIMATE_HASTE_AND_EXILE_AT_YOUR_UPKEEP){
		create_targetted_legacy_effect(player, effect_src, &haste_and_exile_your_upkeep, ca_player, card_added);
	}

	if (action & REANIMATE_HASTE_UNTIL_EOT){
		pump_ability_until_eot(player, effect_src, ca_player, card_added, 0, 0, 0, SP_KEYWORD_HASTE);
	}

	if( ca_player != target_graveyard ){
		if( player == HUMAN ){
			add_state(ca_player, card_added, STATE_OWNED_BY_OPPONENT);
		}
		else{
			remove_state(ca_player, card_added, STATE_OWNED_BY_OPPONENT);
		}
	}

	if (before_etb){
	  (*before_etb)(player, card, ca_player, card_added);
	}

	if(!(action & (REANIMATE_NO_CONTROL_LEGACY |
					REANIMATE_UNEARTH |
					REANIMATE_ADD_BLACK_ZOMBIE |
					REANIMATE_HASTE_AND_EXILE_AT_EOT |
					REANIMATE_ATTACH_AS_AURA |
					REANIMATE_RETURN_TO_HAND)
		)
		&& !effect_fn
	  ){
		if( effect_src != -1 && ((player != target_graveyard) || get_owner(ca_player, card_added) != player) ){
			create_targetted_legacy_effect(player, effect_src, &empty, ca_player, card_added);
		}
	}

	if (!(action & REANIMATE_RETURN_TO_HAND)){
		set_special_flags3(ca_player, card_added, SF3_REANIMATED);
		if (action & REANIMATE_RETURN_TO_PLAY_TRANSFORMED){
			put_into_play_transformed(ca_player, card_added);
		}
		else if (action & REANIMATE_DEFER_ETB){
			card_added = put_into_play_deferred(ca_player, card_added);
		}
		else{
			put_into_play(ca_player, card_added);
		}
		if( action == REANIMATE_UNEARTH && in_play(ca_player, card_added) ){
			create_targetted_legacy_effect(player, effect_src, &effect_unearth, ca_player, card_added);
		}
	}

	return card_added;
}


int reanimate_permanent(int player, int card, int target_graveyard, int selected, reanimate_mode_t action){
	int rvalue = reanimate_permanent_impl(player, card, target_graveyard, selected, action, COUNTER_invalid, NULL, NULL);
	if( rvalue != -1 && !(rvalue & REANIMATE_UNDER_OWNER_CONTROL) && is_what(player, rvalue, TYPE_CREATURE) ){
		ereboss_titan_effect(1-player);
	}
	return rvalue;
}


int reanimate_permanent_with_effect(int player, int card, int target_graveyard, int selected, reanimate_mode_t action, int (*effect_fn)(int, int, event_t)){
	int rvalue = reanimate_permanent_impl(player, card, target_graveyard, selected, action, COUNTER_invalid, effect_fn, NULL);
	if( rvalue != -1 && !(rvalue & REANIMATE_UNDER_OWNER_CONTROL) && is_what(player, rvalue, TYPE_CREATURE) ){
		ereboss_titan_effect(1-player);
	}
	return rvalue;
}


int reanimate_permanent_with_counter_and_effect(int player, int card, int target_graveyard, int selected, reanimate_mode_t action, counter_t counter_type, int (*effect_fn)(int, int, event_t))
{
	int rvalue = reanimate_permanent_impl(player, card, target_graveyard, selected, action, counter_type, effect_fn, NULL);
	if( rvalue != -1 && !(rvalue & REANIMATE_UNDER_OWNER_CONTROL) && is_what(player, rvalue, TYPE_CREATURE) ){
		ereboss_titan_effect(1-player);
	}
	return rvalue;
}


int reanimate_permanent_with_function(int player, int card, int target_graveyard, int selected, reanimate_mode_t action, void (*before_etb)(int, int, int, int)){
	int rvalue = reanimate_permanent_impl(player, card, target_graveyard, selected, action, COUNTER_invalid, NULL, before_etb);
	if( rvalue != -1 && !(rvalue & REANIMATE_UNDER_OWNER_CONTROL) && is_what(player, rvalue, TYPE_CREATURE) ){
		ereboss_titan_effect(1-player);
	}
	return rvalue;
}


int haste_and_sacrifice_eot(int player, int card, event_t event ){
	return haste_and_kill_at_eot(player, card, event, KILL_SACRIFICE);
}


int haste_and_remove_at_beginning_of_next_end_step(int player, int card, int t_player, int t_card, int kill_mode){
	int legacy = -1;
	switch( kill_mode ){
			case KILL_EXILE:
			{
				legacy = create_targetted_legacy_effect(player, card, &haste_and_remove_eot, t_player, t_card);
				break;
			}
			case KILL_SACRIFICE:
			{
				legacy = create_targetted_legacy_effect(player, card, &haste_and_sacrifice_eot, t_player, t_card);
				/* Only the controller at the time that the legacy is created could sacrifice this permanent, except for an handful of
				 * cases. Disabling the automatic re-alignment of "targets[0]" done by "gain_control" effects, we could used it to
				 * check if the permanent changed control
				 */
				get_card_instance(player, legacy)->number_of_targets = 0;
				break;
			}
			case KILL_DESTROY:
			case KILL_BURY:
			case ACT_BOUNCE:
			{
				create_targetted_legacy_effect(player, card, &generic_haste_and_kill_at_eot_legacy, t_player, t_card);
				card_instance_t *instance = get_card_instance(player, legacy);
				instance->targets[1].card = kill_mode;
				break;
			}
	}
	if( current_phase == PHASE_DISCARD && legacy > -1 ){
		get_card_instance(player, legacy)->targets[1].player = 1;
	}
	return legacy;
}


void haste_and_sacrifice_token_at_end_of_next_turn(token_generation_t* token, int beast, int number)
{
	haste_and_remove_at_beginning_of_next_end_step(token->s_player, token->s_card, token->t_player, beast, KILL_SACRIFICE);
}


void haste_and_remove_token_at_end_of_next_turn(token_generation_t* token, int beast, int number)
{
	haste_and_remove_at_beginning_of_next_end_step(token->s_player, token->s_card, token->t_player, beast, KILL_EXILE);
}


/* October 2022 shared cycling state at 0x2775470. */
int card_is_being_cycled = 0;

int is_valid_card(int id){
	if( id < 0 || id > (available_slots-1) ){
		return 0;
	}
	if( card_coded[id/8] & (1<<(id%8)) ){
		int crd = get_internal_card_id_from_csv_id( id );
		card_ptr_t* c = cards_ptr[ id ];
		// no tokens or vanguard cardss
		if( cards_data[crd].cc[2] != 3 && c->expansion != 4096 && cards_data[crd].type != TYPE_EFFECT ){
			// ante cards
			if( id != CARD_ID_CONTRACT_FROM_BELOW && id != CARD_ID_DARKPACT && id != CARD_ID_BRONZE_TABLET &&
				id != CARD_ID_JEWELED_BIRD && id != CARD_ID_DEMONIC_ATTORNEY && id != CARD_ID_REBIRTH &&
				id != CARD_ID_TEMPEST_EFREET
			  ){
				// take out the rules engine and a 'dummy' card
				if( id != 916 && id != CARD_ID_RULES_ENGINE && id != CARD_ID_DEADBOX ){
					return 1;
				}
			}
		}
   }
   return 0;
}


const char* get_card_name_by_id(int csvid)
{
  return cards_ptr[csvid]->name;
}


const char* get_card_name_by_instance(card_instance_t* instance)
{
  return cards_ptr[cards_data[instance->internal_card_id].id]->name;
}


const char* get_card_or_subtype_name(int subtype_or_csvid)
{
  if (subtype_or_csvid < 0)
	return cards_ptr[-(subtype_or_csvid + 1)]->name;
  else if (subtype_or_csvid <= 232)	// Should be the number in Text.res - 1 (since indexed from 0).  Good to a maximum of 249 before it needs splitting.  If this number is changed, then grep for it and adjacent numberals.  There's currently four occurrences in has_creature_type.c.
	return shandalar_hunting_subtype_name(subtype_or_csvid);
#if 0
  else if (subtype_or_csvid <= 499)
	return strs_hunting_subtypenames_2[subtype_or_csvid - 250];	// extern char strs_hunting_subtypenames_2[250][300], to be initialized in initialize_ability_tooltip_names()
#endif
  else
	return "";
}


int tap_card(int player, int card)
{
  // 0x4a3170
  card_instance_t* instance = get_card_instance(player, card);
  if (!(instance->state & STATE_TAPPED))
	{
	  instance->state |= STATE_TAPPED;
	  // Exe version only cleared tapped_for_mana_color if the tapping card had EA_MANA_SOURCE set.
	  tapped_for_mana_color = -1;
	  dispatch_event(player, card, EVENT_TAP_CARD);
	}
  return 0;
}


void untap_card(int player, int card)
{
  // inlined in untap_phase()
  card_instance_t* instance = get_card_instance(player, card);
  if (instance->state & STATE_TAPPED)
	{
	  instance->state &= ~STATE_TAPPED;
	  if (player_bits[player] & PB_SEND_EVENT_UNTAP_CARD_TO_ALL)
		dispatch_event(player, card, EVENT_UNTAP_CARD);
	  else
		dispatch_event_with_attacker_to_one_card(player, card, EVENT_UNTAP_CARD, 1-player, -1);
	}
}


void untap_card_no_event(int player, int card)
{
  get_card_instance(player, card)->state &= ~STATE_TAPPED;
}


int count_shrines( int player, int card ){
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_ENCHANTMENT);
	td.required_subtype = SUBTYPE_SHRINE;
	td.allowed_controller = player;
	td.preferred_controller = player;
	td.illegal_abilities = 0;
	return target_available(player, card, &td);
}


int count_cards_by_id(int player, int id){
	int total = 0;
	int i;
	for(i=0; i<2; i++){
		if( player == 2 || i == player ){
			int count = 0;
			while(count < active_cards_count[i]){
					if( in_play(i, count) && ! is_humiliated(i, count, AL_STATIC) && get_id(i, count) == id ){
						total++;
					}
					count++;
			}
		}
	}
	return total;
}


int has_mana_multi(int player, int colorless, int black, int blue, int green, int red, int white){
	int krrik_offset = 0;
	if(card_flags[player] & CFLAGS_KRRIK)
		krrik_offset = MIN(how_much_life_can_i_pay(player)/2, black);

	MANA_COLORLESS =	MAX(0, colorless);
	MANA_BLACK =		MAX(0, (black - krrik_offset));
//	MANA_BLACK =		MAX(0, black);
	MANA_BLUE =			MAX(0, blue);
	MANA_GREEN =		MAX(0, green);
	MANA_RED =			MAX(0, red);
	MANA_WHITE =		MAX(0, white);
	MANA_ARTIFACT =		0;
	MANA_UNKNOWN =		0;
	return check_mana_multi(player);
}


int has_mana_multi_a(int player, int colorless, int black, int blue, int green, int red, int white)
{
  int krrik_offset = 0;
  if(card_flags[player] & CFLAGS_KRRIK)
	  krrik_offset = MIN(how_much_life_can_i_pay(player)/2, black);
  colorless =	MAX(0, colorless);
  black =		MAX(0, (black - krrik_offset));
//  black =		MAX(0, black);
  blue =		MAX(0, blue);
  green =		MAX(0, green);
  red =			MAX(0, red);
  white =		MAX(0, white);

  // check_mana_multi() doesn't apply colorless mana to artifact costs, unfortunately.
  if (black == 0 && blue == 0 && green == 0 && red == 0 && white == 0)
	return has_mana(player, COLOR_ARTIFACT, colorless) ? 1 : 0;
  else
	{
	  int artifact = 0;
	  for (; colorless >= 0; --colorless, ++artifact)
		{
		  MANA_COLORLESS =	colorless;
		  MANA_BLACK =		black;
		  MANA_BLUE =			blue;
		  MANA_GREEN =		green;
		  MANA_RED =			red;
		  MANA_WHITE =		white;
		  MANA_ARTIFACT =		artifact;
		  MANA_UNKNOWN =		0;
		  if (check_mana_multi(player))
			return 1;
		}

	  return 0;
	}
}


int charge_mana_multi(int player, int colorless, int black, int blue, int green, int red, int white){
	PAY_MANA_COLORLESS =	colorless;
	PAY_MANA_BLACK =		black;
	PAY_MANA_BLUE =			blue;
	PAY_MANA_GREEN =		green;
	PAY_MANA_RED =			red;
	PAY_MANA_WHITE =		white;
	charge_mana(player, 0, 0);
	if( spell_fizzled == 1 ){
		return 0;
	}
	return 1;
}


int charge_mana_multi_a(int player, int colorless, int black, int blue, int green, int red, int white, int artifact){
	PAY_MANA_COLORLESS =	colorless;
	PAY_MANA_BLACK =		black;
	PAY_MANA_BLUE =			blue;
	PAY_MANA_GREEN =		green;
	PAY_MANA_RED =			red;
	PAY_MANA_WHITE =		white;
	PAY_MANA_ARTIFACT =		artifact;
	charge_mana(player, 0, 0);
	if( spell_fizzled == 1 ){
		return 0;
	}
	return 1;
}


int charge_mana_while_resolving(int player, int card, event_t event, int charged_player, color_t color, int amount)
{
  /* Paying can set off another trigger that asks for payment, as with two Sludge
   * Striders, without end. Past a few of them, count it as not paid. */
  if (resolving_payments >= 6)
	{
	  spell_fizzled = 1;
	  return 0;
	}
  ++resolving_payments;
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	event = EVENT_RESOLVE_TRIGGER;
  put_card_or_activation_onto_stack(player, card, event, 0, 0);
  ldoubleclicked = spell_fizzled = 0;
  charge_mana(charged_player, color, amount);
  obliterate_top_card_of_stack();
  --resolving_payments;
  return spell_fizzled == 1 ? 0 : 1;
}


int charge_mana_while_resolving_csvid(int csvid, event_t event, int charged_player, color_t color, int amount)
{
  int card_added = add_card_to_hand(charged_player, get_internal_card_id_from_csv_id(csvid));
  card_instance_t* instance = get_card_instance(charged_player, card_added);
  instance->state |= STATE_INVISIBLE;
  --hand_count[charged_player];

  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	event = EVENT_RESOLVE_TRIGGER;
  put_card_or_activation_onto_stack(charged_player, card_added, event, 0, 0);
  ldoubleclicked = spell_fizzled = 0;
  charge_mana(charged_player, color, amount);
  obliterate_top_card_of_stack();

  obliterate_card(charged_player, card_added);
  return spell_fizzled == 1 ? 0 : 1;
}


int charge_mana_multi_while_resolving(int player, int card, event_t event, int charged_player, int colorless, int black, int blue, int green, int red, int white)
{
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	event = EVENT_RESOLVE_TRIGGER;
  put_card_or_activation_onto_stack(player, card, event, 0, 0);
  ldoubleclicked = spell_fizzled = 0;
  int result = charge_mana_multi(charged_player, colorless, black, blue, green, red, white);
  obliterate_top_card_of_stack();
  return result;
}


int charge_mana_multi_while_resolving_csvid(int csvid, event_t event, int charged_player, int colorless, int black, int blue, int green, int red, int white)
{
  int card_added = add_card_to_hand(charged_player, get_internal_card_id_from_csv_id(csvid));
  card_instance_t* instance = get_card_instance(charged_player, card_added);
  instance->state |= STATE_INVISIBLE;
  --hand_count[charged_player];

  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	event = EVENT_RESOLVE_TRIGGER;
  put_card_or_activation_onto_stack(charged_player, card_added, event, 0, 0);
  ldoubleclicked = spell_fizzled = 0;
  int result = charge_mana_multi(charged_player, colorless, black, blue, green, red, white);
  obliterate_top_card_of_stack();

  obliterate_card(charged_player, card_added);
  return result;
}


int charge_mana_hybrid_while_resolving(int player, int card, event_t event, int amt_colored, color_t first_color, color_t second_color, int amt_colorless)
{
  if (event == EVENT_UPKEEP_TRIGGER_ABILITY)
	event = EVENT_RESOLVE_TRIGGER;
  put_card_or_activation_onto_stack(player, card, event, 0, 0);
  ldoubleclicked = spell_fizzled = 0;
  int result = charge_mana_hybrid(player, card, amt_colored, first_color, second_color, amt_colorless);
  obliterate_top_card_of_stack();
  return result;
}


int is_basic_land_by_id(int id){
if( id == CARD_ID_FOREST || id == CARD_ID_ISLAND || id == CARD_ID_SWAMP || id == CARD_ID_PLAINS || id == CARD_ID_MOUNTAIN || id == CARD_ID_SNOW_COVERED_FOREST ||
	            id == CARD_ID_SNOW_COVERED_ISLAND || id == CARD_ID_SNOW_COVERED_MOUNTAIN || id == CARD_ID_SNOW_COVERED_PLAINS || id == CARD_ID_SNOW_COVERED_SWAMP || id == CARD_ID_WASTES)
	  {
		return 1;
	}
	return 0;
}


int is_basic_land(int player, int card)
{
  return player == -1 ? is_basic_land_by_id(cards_data[card].id) :
         is_what(player, card, TYPE_LAND) && has_subtype(player, card, SUBTYPE_BASIC);
}


int choose_a_color(int player, int ai_choice){
	int result = -1;
	while(result == -1){
		result = choose_a_color_exe(player, "Choose a color", 1, ai_choice, COLOR_TEST_ANY_COLORED);
	}
	return result;
}


int choose_a_color_from(int player, int ai_choice, color_test_t available_colors){
	int result = -1;
	while(result == -1){
		result = choose_a_color_exe(player, "Choose a color", 1, ai_choice, available_colors);
	}
	return result;
}


int get_global_color_hack(int player){
	//This function is now all but depreciated - it may be ready for removal, I'm not sure. The only thing I see using it is painters_servant_hack,
	//  which I don't think is used anywhere.
	int result = 0;
	int i;
	int z;
	unsigned int timestamp = 0;

	for(z=0; z<2; z++){
		for(i=0; i < active_cards_count[z]; i++){
			if( in_play(z,i) ){
				if( get_id(z,i) == CARD_ID_PAINTERS_SERVANT ){
					card_instance_t *instance = get_card_instance(z,i);
					if( instance->targets[1].card > -1 && instance->timestamp > timestamp ){
						timestamp = instance->timestamp;
						result |= instance->targets[1].card;
					}
				}
				/* This works properly only with Painter's Servant.  Celestial Dawn doesn't change the color of lands, Mycosynth Lattice sets
				 * COLOR_TEST_COLORLESS instead of 0 (the former never occurs in actual cards' color, either in card_instance_t or card_data_t, only
				 * mana_color), and both need to override the color, not just add to it.  They both also break the optimization in Grindstone: Celestial Dawn
				 * since it's never accounted for (Grindstone calls this function with player==2 then only calls get_color_by_internal_id_no_hack(), when the
				 * nonlands should still be white), and Mycosinth Lattice because, since it returns nonzero from this, forces a whole-library mill instead of
				 * forcing it to always only be the two initial cards. */
				/*if( z == player && get_id(z,i) == CARD_ID_CELESTIAL_DAWN ){
					card_instance_t *instance = get_card_instance(z,i);
					if( instance->timestamp > timestamp ){
						timestamp = instance->timestamp;
						result = get_sleighted_color_test(z, i, COLOR_TEST_WHITE);
					}
				}*/
				if( get_id(z,i) == CARD_ID_MYCOSYNTH_LATTICE ){
					card_instance_t *instance = get_card_instance(z,i);
					if( instance->timestamp > timestamp ){
						timestamp = instance->timestamp;
						result = COLOR_TEST_COLORLESS;
					}
				}
			}
		}
	}

	return result;
}


int get_color(int player, int card)
{
  int result = get_abilities(player, card, EVENT_SET_COLOR, -1);
  int half_played = get_card_instance(player, card)->info_slot;
  int split_csvid = split_cards_id_table(get_id(player, card), half_played);
  if (split_csvid >= 0) {
    int iid = get_internal_card_id_from_csv_id(split_csvid);
    if (iid >= 0 && cards_data[iid].color)
      result = cards_data[iid].color | get_global_color_hack(player);
  }
  return result;
}


int get_color_by_internal_id_no_hack(int internal_id){

	int clr = cards_data[internal_id].color;

	if( cards_data[internal_id].type == TYPE_LAND ){
		clr = (cards_data[internal_id].id == CARD_ID_DRYAD_ARBOR ? COLOR_TEST_GREEN
			   : cards_data[internal_id].id == CARD_ID_JASCONIAN_ISLE ? COLOR_TEST_BLUE
			   : 0);
	}

	if ((cards_data[internal_id].type & TYPE_ARTIFACT) && cards_data[internal_id].cc[0] == 0){	// No colored mana in casting cost, so not a colored artifact but a mana-producing one
		clr = 0;
	}

	if( cards_data[internal_id].extra_ability & EA_MANA_SOURCE && cards_data[internal_id].color != COLOR_TEST_COLORLESS )
		clr &= COLOR_TEST_ANY_COLORED;	// Strip out COLOR_TEST_COLORLESS and COLOR_TEST_ARTIFACT, for mana-producing cards that happen to produce those

	return clr;
}


int is_creature_dead(void){
	int p=0;
	for(p=0;p<2;p++){
		int c=0;
		for(c=0;c< active_cards_count[p];c++){
			card_data_t* card_d = get_card_data(p, c);
			if((card_d->type & TYPE_CREATURE) && in_play(p, c)){
				if( can_regenerate(p, c) ){
					return 0x63;
				}
			}
		}
	}
	return 0;
}


static int split_cards_cmc_table_by_id(int csvid, int half_played)
{
  int first = split_cards_id_table(csvid, 1);
  if (first < 0)
    return -1;
  if (num_bits_set((unsigned int)half_played) - 1U <= 1U)
  {
    int selected = split_cards_id_table(csvid, half_played);
    return get_cmc_by_internal_id(get_internal_card_id_from_csv_id(selected));
  }
  int result = get_cmc_by_internal_id(get_internal_card_id_from_csv_id(first));
  int second = split_cards_id_table(csvid, 2);
  return result + get_cmc_by_internal_id(get_internal_card_id_from_csv_id(second));
}


int get_cmc_by_internal_id(int iid)
{
  int result = cards_data[iid].cc[0];
  /* The signed -1 byte denotes X, whose value is zero outside the stack. */
  if (cards_data[iid].cc[1] >= 0 && cards_data[iid].cc[1] <= 16)
    result += cards_data[iid].cc[1];
  if (has_no_mana_cost(-1, iid))
    return 0;
  int split = split_cards_cmc_table_by_id(cards_data[iid].id, 0);
  return split < 0 ? result : split;
}


int get_cmc(int player, int card)
{
  if (player == -1)
    return get_cmc_by_internal_id(card);
  card_instance_t *instance = get_card_instance(player, card);
  if (is_token(player, card))
    return 0;
  int iid = instance->internal_card_id;
  if (iid == -1)
    iid = instance->backup_internal_card_id;
  if (in_play(player, card) && check_special_flags3(player, card, SF3_CARD_IS_FLIPPED))
    iid = get_original_internal_card_id(player, card);
  int result = get_cmc_by_internal_id(iid);
  if (is_x_spell(player, card) && (instance->state & STATE_INVISIBLE))
  {
    int symbols = 0;
    const char *cost = cards_ptr[cards_data[iid].id]->mana_cost_text;
    while (cost && (cost = strstr(cost, "|X")) != NULL)
    {
      ++symbols;
      cost += 2;
    }
    result += instance->info_slot * MAX(1, symbols);
  }
  int csvid = get_id(player, card);
  int half = get_card_instance(player, card)->info_slot;
  int split = split_cards_cmc_table_by_id(csvid, half);
  if (split >= 0)
  {
    is_x_spell(player, card);
    csvid = get_id(player, card);
    if ((csvid == CARD_ID_CRIME_PUNISHMENT && (instance->info_slot & 2)) ||
        (csvid == CARD_ID_SUPPLY_DEMAND && (instance->info_slot & 1)))
      split += instance->targets[1].card > 0 ? instance->targets[1].card : 0;
    return split;
  }
  return result;
}


int legacy_change_color(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	int p = instance->targets[0].player;
	int c = instance->targets[0].card;

	if( instance->targets[1].player > 0 ){
		if( event == EVENT_SET_COLOR && affect_me(p, c) ){
			if( instance->targets[1].player & CHANGE_COLOR_ADD ){
				event_result |= instance->targets[1].card;
			}
			if( instance->targets[1].player & CHANGE_COLOR_SET ){
				event_result = instance->targets[1].card;
			}
		}
		if( (instance->targets[1].player & CHANGE_COLOR_END_AT_EOT) && eot_trigger(player, card, event) ){
			kill_card(player, card, KILL_EXILE);
		}
	}

	return 0;
}


void cloning(int player, int card, int t_player, int t_card){
	card_instance_t *instance = get_card_instance(player, card);
	if( t_player == -1 ){
		instance->targets[12].card = t_card;
	}
	else{
		card_instance_t *target = get_card_instance(t_player, t_card);
		int iid = target->internal_card_id;
		if (iid == -1)
		  iid = target->backup_internal_card_id;

		switch (get_id(player, card)){
			case CARD_ID_PHYREXIAN_METAMORPH:
				if (!(cards_data[iid].type & TYPE_ARTIFACT)){	// not is_what() - deliberately ignore SF2_MYCOSYNTH_LATTICE
					iid = create_a_card_type(iid);
					cards_data[iid].type |= TYPE_ARTIFACT;
				}
				break;

			case CARD_ID_COPY_ARTIFACT:
				if (!(cards_data[iid].type & TYPE_ENCHANTMENT) || is_planeswalker(-1, iid)){	// not is_what() - deliberately ignore SF2_ENCHANTED_EVENING
					iid = create_a_card_type(iid);
					cards_data[iid].type |= TYPE_ENCHANTMENT;
				}
				break;
		}
		if( target->targets[13].player > -1 && target->targets[13].card > -1 ){
			if( t_player != -1 && check_status(t_player, t_card, STATUS_ANIMATED) ){
				instance->targets[13].player = cards_data[get_original_internal_card_id(t_player, t_card)].id;
				instance->targets[13].card = cards_data[get_original_internal_card_id(t_player, t_card)].id+1;
			}
			else{
				instance->targets[13].player = target->targets[13].player;
				instance->targets[13].card = target->targets[13].card;
			}
		}
		if( target->targets[12].player > -1 ){
			if( t_player != -1 && check_status(t_player, t_card, STATUS_ANIMATED) ){
				instance->targets[12].player = cards_data[get_original_internal_card_id(t_player, t_card)].id;
			}
			else{
				instance->targets[12].player = target->targets[12].player;
			}
		}
		if( t_player != -1 && check_status(t_player, t_card, STATUS_ANIMATED) ){
			instance->targets[12].card = get_original_internal_card_id(t_player, t_card);
		}
		else{
			instance->targets[12].card = iid;
		}
		instance->initial_color = 0;
		copy_token_characteristics_for_clone(player, card, t_player, t_card);
	}
}


void cloning_and_verify_legend(int player, int card, int t_player, int t_card)
{
  cloning(player, card, t_player, t_card);

  // See also flip_card(), which should parallel this.
  card_instance_t* instance = get_card_instance(player, card);
  instance->regen_status |= KEYWORD_RECALC_CHANGE_TYPE;
  get_abilities(player, card, EVENT_CHANGE_TYPE, -1);
  if (in_play(player, card))
	verify_legend_rule(player, card, get_id(player, card));
}


int enters_the_battlefield_as_copy_of_any_creature(int player, int card, event_t event)
{
  target_definition_t td;
  if (event == EVENT_RESOLVE_SPELL)
	{
	  base_target_definition(player, card, &td, TYPE_CREATURE);
	  td.preferred_controller = ANYBODY;
	}
  return enters_the_battlefield_as_copy_of_any(player, card, event, &td, "SELECT_A_CREATURE");
}


static int create_targetted_legacy_effect_replace(int player, int card, int (*func_ptr)(int, int, event_t), int target_player_id, int target_card){
	int eff = find_repeat_legacy_effect(player, card, func_ptr, target_player_id, target_card);
	if (eff != -1){
		kill_card(player, eff, KILL_EXILE);
	}
	return create_targetted_legacy_effect(player, card, func_ptr, target_player_id, target_card);
}


int shapeshift_target(int src_player, int src_card, int t_player, int t_card, int turn_into_player, int turn_into_card, int mode)
{
  int legacy = real_shapeshift_target(src_player, src_card, t_player, t_card, turn_into_player, turn_into_card, mode);

  if (in_play(t_player, t_card))
	verify_legend_rule(t_player, t_card, get_id(t_player, t_card));

  return legacy;
}


void land_animation(int player, int card){

	card_instance_t *instance = get_card_instance(player, card);

	if( instance->targets[13].player == instance->targets[13].card ){
		int id = instance->targets[13].player;
		id++;
		instance->targets[12].card = get_internal_card_id_from_csv_id(id);
		instance->targets[13].card = id;
	}
	else{
		int id = instance->targets[13].player;
		instance->targets[12].card = get_internal_card_id_from_csv_id(id);
		instance->targets[13].card = id;
	}
}


int is_colorless(int player, int card){
	if( get_color(player, card) < 2 ){
		return 1;
	}
	return 0;
}


int is_target(int player, int card, int controller_of_effect)
{
  int i, j;
  for (i = 0; i < stack_size; ++i)
	if (stack_cards[i].player == controller_of_effect || controller_of_effect == 2)
	  {
		card_instance_t* instance = get_card_instance(stack_cards[i].player, stack_cards[i].card);
		for (j = 0; j < instance->number_of_targets; ++j)
		  if (instance->targets[j].player == player && instance->targets[j].card == card)
			return 1;
	  }
  return 0;
}


int get_colors_to_sleight_from_text(int csvid)
{
	char *txt = cards_ptr[csvid]->rules_text;
	int colors_to_sleight = 0;
	if (txt){
		while ((txt = strstr(txt, "|S")))
		{
			txt += 2;
			int c;
			for (c = COLOR_BLACK; c <= COLOR_WHITE; ++c)
			{
				int i;
				for (i = 0; i < num_words_to_sleight; ++i){
					int l = strlen(strs_words_to_sleight[c][i]);
					if (!strncmp(txt, strs_words_to_sleight[c][i], l))
					{
						txt += l;
						colors_to_sleight |= 1 << c;
						goto outer_continue;
					}
				}
			}
			outer_continue:;
		}
	}
	return colors_to_sleight;
}


static int get_colors_to_hack_from_rules_text(int csvid)
{
	char *txt = cards_ptr[csvid]->rules_text;
	int colors_to_sleight = 0;
	if (txt){
		while ((txt = strstr(txt, "|H")))
		{
			txt += 2;
			int c;
			for (c = COLOR_BLACK; c <= COLOR_WHITE; ++c)
			{
				int i;
				for (i = 0; i < num_words_to_hack; ++i){
					int l = strlen(strs_words_to_hack[c][i]);
					if (!strncmp(txt, strs_words_to_hack[c][i], l))
					{
						txt += l;
						colors_to_sleight |= 1 << c;
						goto outer_continue;
					}
				}
			}
			outer_continue:;
		}
	}
	return colors_to_sleight;
}


static int get_colors_to_hack_from_type_text(int csvid)
{
	const char *txt = cards_ptr[csvid]->type_text;
	int colors_to_sleight = 0;
	if (txt){
		while ((txt = strstr(txt, "|H")))
		{
			txt += 2;
			int c;
			for (c = COLOR_BLACK; c <= COLOR_WHITE; ++c)
			{
				int i;
				for (i = 0; i < num_words_to_hack; ++i){
					int l = strlen(strs_words_to_hack[c][i]);
					if (!strncmp(txt, strs_words_to_hack[c][i], l))
					{
						txt += l;
						colors_to_sleight |= 1 << c;
						goto outer_continue;
					}
				}
			}
			outer_continue:;
		}
	}
	return colors_to_sleight;
}


int get_colors_to_hack_from_csvid(int csvid){
	int result = get_colors_to_hack_from_type_text(csvid);
	result |= get_colors_to_hack_from_rules_text(csvid);
	return result;
}


int get_hacked_color(int player, int card, int color)
{
	// 0x004A65A0
  card_instance_t *v3; // esi
  int result; // eax

  v3 = get_card_instance(player, card);
  result = v3->hack_mode[color];
  if (!v3->hack_mode[color])
    result = color;
  return result;
}


int get_sleighted_color(int player, int card, int color)
{
  card_instance_t *instance;
  color_t result;

  instance = get_card_instance(player, card);
  result = (uint8_t)instance->color_id[color];
  if (!instance->color_id[color])
    result = color;
  return result;
}


const char* get_sleighted_color_text(int player, int card, const char* fmt, int orig_color_t){
	if (ai_is_speculating == 1){
		return "";
	}

	static char buf[500];

	static const char* words[][2] = {
		{ "colorless",	"COLORLESS" },
		{ "black",		"BLACK" },
		{ "blue",		"BLUE" },
		{ "green",		"GREEN" },
		{ "red",		"RED" },
		{ "white",		"WHITE" },
		{ "artifact",	"ARTIFACT" },
		{ "any",		"ANY" }
	};

	int sleighted = get_sleighted_color(player, card, orig_color_t);

	sprintf(buf, fmt, words[sleighted][sleighted == orig_color_t ? 0 : 1]);

	return buf;
}


const char* get_sleighted_color_text2(int player, int card, const char* fmt, int orig_color_t_1, int orig_color_t_2){
	if (ai_is_speculating == 1){
		return "";
	}

	static char buf[500];

	static const char* words[][2] = {
		{ "colorless",	"COLORLESS" },
		{ "black",		"BLACK" },
		{ "blue",		"BLUE" },
		{ "green",		"GREEN" },
		{ "red",		"RED" },
		{ "white",		"WHITE" },
		{ "artifact",	"ARTIFACT" },
		{ "any",		"ANY" }
	};

	int sleighted1 = get_sleighted_color(player, card, orig_color_t_1);
	int sleighted2 = get_sleighted_color(player, card, orig_color_t_2);

	sprintf(buf, fmt, words[sleighted1][sleighted1 == orig_color_t_1 ? 0 : 1], words[sleighted2][sleighted2 == orig_color_t_2 ? 0 : 1]);

	return buf;
}


int get_sleighted_color_test(int player, int card, int orig_color_test){
	if (card < 0 || player < 0){
		return orig_color_test;
	}
	switch (orig_color_test){
		// The common cases - exactly one color and nothing else
		case COLOR_TEST_BLACK:	orig_color_test = COLOR_BLACK;	break;
		case COLOR_TEST_BLUE:	orig_color_test = COLOR_BLUE;	break;
		case COLOR_TEST_GREEN:	orig_color_test = COLOR_GREEN;	break;
		case COLOR_TEST_RED:	orig_color_test = COLOR_RED;	break;
		case COLOR_TEST_WHITE:	orig_color_test = COLOR_WHITE;	break;
		default:{
			if (orig_color_test & COLOR_TEST_ANY_COLORED){
				// The general case - multiple colors, no colors, one or more colors plus other "colors" like COLOR_TEST_ARTIFACT or COLOR_TEST_COLORLESS, etc.
				uint32_t col, new_color_test = 0;
				for (col = COLOR_BLACK; col <= COLOR_WHITE; ++col){
					if (orig_color_test & (COLOR_TEST_BLACK << (col - 1))){
						new_color_test |= COLOR_TEST_BLACK << (get_sleighted_color(player, card, col) - 1);
					}
				}
				return (orig_color_test & ~COLOR_TEST_ANY_COLORED) | new_color_test;
			}
			return orig_color_test;
		}
	}
	return COLOR_TEST_BLACK << (get_sleighted_color(player, card, orig_color_test) - 1);
}


int get_color_by_internal_id(int player, int internal_id){

	//find which card is hacking cards in GY
	int z, i, changer = -1, hack = 0;
	unsigned int timestamp = 0;
	for(z=0; z<2; z++){
		for(i=0; i < active_cards_count[z]; i++){
			if( in_play(z,i) && !is_humiliated(z, i, AL_STATIC) ){
				if( get_id(z,i) == CARD_ID_PAINTERS_SERVANT ){
					card_instance_t *instance = get_card_instance(z,i);
					if( instance->targets[1].card > -1 && instance->timestamp > timestamp ){
						timestamp = instance->timestamp;
						changer = CARD_ID_PAINTERS_SERVANT;
						hack |= instance->targets[1].card;
					}
				}
				if( z == player && get_id(z,i) == CARD_ID_CELESTIAL_DAWN ){
					card_instance_t *instance = get_card_instance(z,i);
					if( instance->timestamp > timestamp ){
						timestamp = instance->timestamp;
						changer = CARD_ID_CELESTIAL_DAWN;
						hack = get_sleighted_color_test(z, i, COLOR_TEST_WHITE);
					}
				}
				if( get_id(z,i) == CARD_ID_MYCOSYNTH_LATTICE ){
					card_instance_t *instance = get_card_instance(z,i);
					if( instance->timestamp > timestamp ){
						timestamp = instance->timestamp;
						changer = CARD_ID_MYCOSYNTH_LATTICE;
						hack = COLOR_TEST_COLORLESS;
					}
				}
			}
		}
	}
	int clr = get_color_by_internal_id_no_hack(internal_id);

	switch (changer){

		case CARD_ID_PAINTERS_SERVANT:
			clr |= hack;
			break;

		case CARD_ID_CELESTIAL_DAWN:
			if( !(cards_data[internal_id].type & TYPE_LAND) )
				clr = hack; //overwrites color
			break;

		case CARD_ID_MYCOSYNTH_LATTICE:
			clr = hack;
			break;

		default:
			break;

	}

	return clr;
}


int get_color_real_or_iid(int player_or_owner, int player_or_negone, int card_or_iid)
{
  // That player=-1 card=iid convention has always been a terrible idea.
  return (player_or_negone >= 0
		  ? get_color(player_or_negone, card_or_iid)					// a concrete player/card pair.
		  : get_color_by_internal_id(player_or_owner, card_or_iid));	// a card not-in-play
}


void change_color(int player, int card, int t_player, int t_card, color_test_t new_color, change_color_t mode){
	// mode = 1 -> Add
	// mode = 2 -> Set
	// mode +4 -> end at eot
	// mode +8 -> don't play sound (e.g., this is being added to the affected card as it's being created)
	//	int legacy = create_targetted_legacy_effect(player, card, &legacy_change_color, t_player, t_card);//changed to no_repeat; blame me if this breaks something -drool66
	int legacy = create_targetted_legacy_effect_no_repeat(player, card, &legacy_change_color, t_player, t_card);
	card_instance_t *instance = get_card_instance(player, legacy);
	instance->targets[1].player = mode;
	if (!(mode & CHANGE_COLOR_NO_SLEIGHT)){
		new_color = get_sleighted_color_test(player, card, new_color);
	}
	instance->targets[1].card = new_color;
	if (!(mode & CHANGE_COLOR_NO_SOUND)){
		play_sound_effect(WAV_CHANGEC);
	}
}


int get_sleighted_protection(int player, int card, int orig_prot){
	switch (orig_prot){
		// The common cases - exactly one color and nothing else
		case KEYWORD_PROT_BLACK:	orig_prot = COLOR_BLACK;	break;
		case KEYWORD_PROT_BLUE:		orig_prot = COLOR_BLUE;		break;
		case KEYWORD_PROT_GREEN:	orig_prot = COLOR_GREEN;	break;
		case KEYWORD_PROT_RED:		orig_prot = COLOR_RED;		break;
		case KEYWORD_PROT_WHITE:	orig_prot = COLOR_WHITE;	break;
		default:{
			if (orig_prot & KEYWORD_PROT_COLORED){
				// The general case - multiple protections, no protections, one or more protections plus other keywords, etc.
				uint32_t col, new_prot = 0;
				for (col = COLOR_BLACK; col <= COLOR_WHITE; ++col){
					if (orig_prot & (KEYWORD_PROT_BLACK << (col - 1))){
						new_prot |= KEYWORD_PROT_BLACK << (get_sleighted_color(player, card, col) - 1);
					}
				}
				return (orig_prot & ~KEYWORD_PROT_COLORED) | new_prot;
			}
			return orig_prot;
		}
	}
	return KEYWORD_PROT_BLACK << (get_sleighted_color(player, card, orig_prot) - 1);
}


const char* get_hacked_land_text(int player, int card, const char* fmt, ...){
	static char buf[500];
	if (ai_is_speculating == 1){
		*buf = 0;
		return buf;
	}

	static const char* words[][3] = {
		{ "land",		"Land",		"LAND" },
		{ "swamp",		"Swamp",	"SWAMP" },
		{ "island",		"Island",	"ISLAND" },
		{ "forest",		"Forest",	"FOREST" },
		{ "mountain",	"Mountain",	"MOUNTAIN" },
		{ "plains",		"Plains",	"PLAINS" },
		{ "land",		"Land",		"LAND" },
		{ "land",		"Land",		"LAND" },
	};

	va_list args;
	va_start(args, fmt);

	const char *p = fmt;
	char *q = buf;
	for (; (*q = *p); ++p, ++q){
		if (*p == '%' && (*(p + 1) == 's' || *(p + 1) == 'a' || *(p + 1) == 'l')){

			int hacked, orig_color_t, orig_subtype = va_arg(args, int);

			switch (orig_subtype){
				case HARDCODED_SUBTYPE_SWAMP:	case SUBTYPE_SWAMP:		case COLOR_BLACK:	orig_color_t = COLOR_BLACK;	break;
				case HARDCODED_SUBTYPE_ISLAND:	case SUBTYPE_ISLAND:	case COLOR_BLUE:	orig_color_t = COLOR_BLUE;	break;
				case HARDCODED_SUBTYPE_FOREST:	case SUBTYPE_FOREST:	case COLOR_GREEN:	orig_color_t = COLOR_GREEN;	break;
				case HARDCODED_SUBTYPE_MOUNTAIN:case SUBTYPE_MOUNTAIN:	case COLOR_RED:		orig_color_t = COLOR_RED;	break;
				case HARDCODED_SUBTYPE_PLAINS:	case SUBTYPE_PLAINS:	case COLOR_WHITE:	orig_color_t = COLOR_WHITE;	break;
				default:
					hacked = orig_color_t = 0;
					goto skip_hack;
			}
			hacked = (player >= 0 && card >= 0) ? get_hacked_color(player, card, orig_color_t) : orig_color_t;

		skip_hack:
			++p;
			int article = *p == 'a';
			int lowercase = *p == 'l';

			if (article){
				*q++ = 'a';
				if (hacked == COLOR_BLUE){
					*q++ = 'n';
				}
				*q++ = ' ';
			}
			if (hacked != orig_color_t){
				q += sprintf(q, "%s", words[hacked][2]) - 1;
			} else if (lowercase){
				q += sprintf(q, "%s", words[hacked][0]) - 1;
			} else {
				q += sprintf(q, "%s", words[hacked][1]) - 1;
			}
		}
	}

	va_end(args);

	return buf;
}


int get_hacked_walk(int player, int card, int orig_walk){
	switch (orig_walk){
		// The common cases - exactly one landwalk ability and nothing else
		case KEYWORD_SWAMPWALK:		orig_walk = COLOR_BLACK;	break;
		case KEYWORD_ISLANDWALK:	orig_walk = COLOR_BLUE;		break;
		case KEYWORD_FORESTWALK:	orig_walk = COLOR_GREEN;	break;
		case KEYWORD_MOUNTAINWALK:	orig_walk = COLOR_RED;		break;
		case KEYWORD_PLAINSWALK:	orig_walk = COLOR_WHITE;	break;
		default:{
			if (orig_walk & KEYWORD_BASIC_LANDWALK){
				// The general case - multiple landwalk abilities, no landwalk abilities, one or more landwalk abilities plus other keywords, etc.
				uint32_t col, new_walk = 0;
				for (col = COLOR_BLACK; col <= COLOR_WHITE; ++col){
					if (orig_walk & (KEYWORD_SWAMPWALK << (col - 1))){
						new_walk |= KEYWORD_SWAMPWALK << (get_hacked_color(player, card, col) - 1);
					}
				}
				return (orig_walk & ~KEYWORD_BASIC_LANDWALK) | new_walk;
			}
			return orig_walk;
		}
	}
	return KEYWORD_SWAMPWALK << (get_hacked_color(player, card, orig_walk) - 1);
}


int get_hacked_subtype(int player, int card, int orig_subtype){
	if (card < 0 || player < 0){
		return orig_subtype;
	}

	static int subtypes[][4] = {
		{ 0, 0, 0, 0 },
		{ SUBTYPE_SWAMP,	HARDCODED_SUBTYPE_SWAMP,	COLOR_BLACK,	CARD_ID_SWAMP },
		{ SUBTYPE_ISLAND,	HARDCODED_SUBTYPE_ISLAND,	COLOR_BLUE,		CARD_ID_ISLAND },
		{ SUBTYPE_FOREST,	HARDCODED_SUBTYPE_FOREST,	COLOR_GREEN,	CARD_ID_FOREST },
		{ SUBTYPE_MOUNTAIN,	HARDCODED_SUBTYPE_MOUNTAIN,	COLOR_RED,		CARD_ID_MOUNTAIN },
		{ SUBTYPE_PLAINS,	HARDCODED_SUBTYPE_PLAINS,	COLOR_WHITE,	CARD_ID_PLAINS }
	};

	int column, orig_color_t;

	switch (orig_subtype){
		case SUBTYPE_SWAMP:				column = 0;	orig_color_t = COLOR_BLACK;	break;
		case HARDCODED_SUBTYPE_SWAMP:	column = 1;	orig_color_t = COLOR_BLACK;	break;
		case COLOR_BLACK:				column = 2;	orig_color_t = COLOR_BLACK;	break;
		case CARD_ID_SWAMP:				column = 3;	orig_color_t = COLOR_BLACK;	break;

		case SUBTYPE_ISLAND:			column = 0;	orig_color_t = COLOR_BLUE;	break;
		case HARDCODED_SUBTYPE_ISLAND:	column = 1;	orig_color_t = COLOR_BLUE;	break;
		case COLOR_BLUE:				column = 2;	orig_color_t = COLOR_BLUE;	break;
		case CARD_ID_ISLAND:			column = 3;	orig_color_t = COLOR_BLUE;	break;

		case SUBTYPE_FOREST:			column = 0;	orig_color_t = COLOR_GREEN;	break;
		case HARDCODED_SUBTYPE_FOREST:	column = 1;	orig_color_t = COLOR_GREEN;	break;
		case COLOR_GREEN:				column = 2;	orig_color_t = COLOR_GREEN;	break;
		case CARD_ID_FOREST:			column = 3;	orig_color_t = COLOR_GREEN;	break;

		case SUBTYPE_MOUNTAIN:			column = 0;	orig_color_t = COLOR_RED;	break;
		case HARDCODED_SUBTYPE_MOUNTAIN:column = 1;	orig_color_t = COLOR_RED;	break;
		case COLOR_RED:					column = 2;	orig_color_t = COLOR_RED;	break;
		case CARD_ID_MOUNTAIN:			column = 3;	orig_color_t = COLOR_RED;	break;

		case SUBTYPE_PLAINS:			column = 0;	orig_color_t = COLOR_WHITE;	break;
		case HARDCODED_SUBTYPE_PLAINS:	column = 1;	orig_color_t = COLOR_WHITE;	break;
		case COLOR_WHITE:				column = 2;	orig_color_t = COLOR_WHITE;	break;
		case CARD_ID_PLAINS:			column = 3;	orig_color_t = COLOR_WHITE;	break;

		default:
			return orig_subtype;
	}

	return subtypes[get_hacked_color(player, card, orig_color_t)][column];
}


int color_to_color_test(int color){
	if( color == COLOR_ANY )
		return COLOR_TEST_ANY_COLORED;
  return (1 << color);
}


int keyword_to_color(int keyword){

	int i;
	for(i=0; i<5; i++){
		if( (1 << (11+i)) == keyword ){ // Get color from keyword
			return i+1;
		}
	}
	return 0;
}


int is_token(int player, int card){

	card_instance_t *affected = get_card_instance(player, card);

	if( (affected->token_status & STATUS_TOKEN) && ! check_special_flags(player, card, SF_UNEARTH) ){
		return 1;
	}

	return 0;
}


int is_attacking(int player, int card){
  card_instance_t *instance = get_card_instance(player, card);
  if( instance->state & STATE_ATTACKING ){
	 return 1;
  }

  return 0;
}


card_instance_t* in_play_and_attacking(int player, int card)
{
  card_instance_t* instance = in_play(player, card);
  return instance && (instance->state & STATE_ATTACKING) ? instance : NULL;
}


int get_deck_color(int player, int whose_deck){
	if (player >= 0 && !IS_AI(player) && player != whose_deck){
		return COLOR_BLACK;	// don't give away the AI's colors
	}
	int *deck = deck_ptr[whose_deck];
	int count = count_deck(whose_deck)-1;
	int clrs[5] = {0, 0, 0, 0, 0};
	while( count > -1 ){
			int color = cards_data[ deck[count] ].color;
			if( (color & COLOR_TEST_ANY_COLORED) && ! is_what(-1, deck[count], TYPE_LAND) ){
				int i;
				for (i = COLOR_BLACK; i <= COLOR_WHITE; i++){
					if( color & (1 << i) ){
						clrs[i-1]++;
					}
				}
			}
			count--;
	}
	if( player != -1 ){
		int ai_choice = 1;
		int i;
		int par = -1;
		for (i = COLOR_BLACK; i <= COLOR_WHITE; i++){
			if( clrs[i - 1] > par ){
				par = clrs[i - 1];
				ai_choice = i;
			}
		}
		return ai_choice;
	}
	else{
		int clrs_res[2] = {0, 0};
		int par = -1;
		int i;
		for (i = COLOR_BLACK; i <= COLOR_WHITE; i++){
			if( clrs[i - 1] > par ){
				par = clrs[i - 1];
				clrs_res[0] = i;
			}
		}
		par = -1;
		for (i = COLOR_BLACK; i <= COLOR_WHITE; i++){
			if( clrs[i - 1] > par && i != clrs_res[0] ){
				par = clrs[i - 1];
				clrs_res[1] = i;
			}
		}
		return (1 << clrs_res[0]) | (1 << clrs_res[1]);
	}
}


int select_a_color(int player){

  int ai_choice = 0;

  if( player == AI ){
	 ai_choice = get_deck_color(player, 1-player);
  }

  int color = choose_a_color(player, ai_choice);
  int keyword = color_to_color_test(color);

  return keyword;
}


int no_combat_damage_this_turn(int player, int card, event_t event)
{
  card_instance_t *damage = combat_damage_being_prevented(event);
  if (damage)
  {
    card_instance_t *instance = get_card_instance(player, card);
    if (damage->damage_source_card == instance->targets[0].card &&
        damage->damage_source_player == instance->targets[0].player)
      prevent_damage(affected_card_controller, affected_card, -1);
  }
  else if (event == EVENT_CLEANUP)
    kill_card(player, card, KILL_EXILE);
  return 0;
}


int is_planeswalker(int player, int card){

	if( player == -1 ){
		card_data_t* card_d = &cards_data[card];
		if( (card_d->type & TYPE_ENCHANTMENT) && card_d->cc[2] == 9  ){
			return 1;
		}
	}
	else{
		card_data_t* card_d = get_card_data(player, card);
		if( (card_d->type & TYPE_ENCHANTMENT) && card_d->cc[2] == 9  ){
			return 1;
		}
	}

  return 0;
}


type_t get_type_with_iid(int player, int card, int iid){
	type_t typ = cards_data[iid].type;
	if ((typ & (TYPE_INSTANT | TYPE_INTERRUPT)) && (typ & (TYPE_PERMANENT | TYPE_SORCERY))){
		typ &= ~(TYPE_INSTANT | TYPE_INTERRUPT);	// Permanents with flash and sorceries that can be cast at instant speed are instants only as an implementation detail
	}
	if (typ & TYPE_INTERRUPT){
		typ |= TYPE_INSTANT;	// Interrupts are considered instants (but not vice-versa)
	}
	if ((player != -1 && card != -1 && is_planeswalker(player, card)) || is_planeswalker(-1, iid)){
		typ &= ~TYPE_ENCHANTMENT;
		typ |= TARGET_TYPE_PLANESWALKER;
	}
	if (player != -1 && card != -1 && (typ & (TYPE_PERMANENT | TARGET_TYPE_PLANESWALKER))){
		int flags2 = check_special_flags2(player, card, SF2_ENCHANTED_EVENING | SF2_MYCOSYNTH_LATTICE);
		if (flags2 & SF2_ENCHANTED_EVENING){
			typ |= TYPE_ENCHANTMENT;
		}
		if (flags2 & SF2_MYCOSYNTH_LATTICE){
			typ |= TYPE_ARTIFACT;
		}
	}
/*
	if( player > -1 && card > -1 ){
		DECL_INST();
		int i;
		for(i=0;i<EXT_MAX_SUBTYPES;i++){
			if( inst->ext->subtype[i] >= SUBTYPE_MIN_TYPE && inst->ext->subtype[i] <= SUBTYPE_MAX_TYPE )
				typ |= inst->ext->subtype[i];
		}
	}
*/
	return typ;
}


type_t get_type(int player, int card)
{
  int iid;
  if (player < 0)
	iid = card;
  else
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  iid = instance->internal_card_id;
	  if (iid < 0)
		iid = instance->backup_internal_card_id;
	}
  return get_type_with_iid(player, card, iid);
}


int is_what(int player, int card, int test_type){
	// Equivalent to (test_type & get_type(player, card)) ? 1 : 0, but avoids unnecessary calls to check_special_flags() and is_planeswalker().
	int typ;
	if( player == -1 ){
		typ = cards_data[card].type;
	}
	else if( player < 0 || player > 1 || card < 0 || card > 150 ){
		return 0;	// e.g. Guardian Beast asks about affected_card during events that don't set it
	}
	else{
		typ = get_card_data(player, card)->type;
	}

		// As long as Grist, the Hunger Tide isn't on the battlefield, it's a 1/1 Insect creature in addition to its other types.
	if ((test_type & TYPE_CREATURE) && player == -1 && cards_data[card].id == CARD_ID_GRIST_THE_HUNGER_TIDE ){
		return 1;
	}

	if ((test_type & TARGET_TYPE_PLANESWALKER) && is_planeswalker(player, card)){
		return 1;
	}

	if (test_type & TYPE_ENCHANTMENT){
		if (player != -1 && (typ & TYPE_PERMANENT) && check_special_flags2(player, card, SF2_ENCHANTED_EVENING)){
			typ |= TYPE_ENCHANTMENT;
		}
		else if ((test_type & TYPE_PERMANENT) != TYPE_PERMANENT && is_planeswalker(player, card)){
				return 0;
		}
	}

	if (test_type & TYPE_ARTIFACT){
		if (player != -1 && (typ & TYPE_PERMANENT) && check_special_flags2(player, card, SF2_MYCOSYNTH_LATTICE)){
			typ |= TYPE_ARTIFACT;
		}
	}

	if (typ & TYPE_INTERRUPT){
		typ |= TYPE_INSTANT;	// Consider interrupts as instants (but don't consider instants as interrupts, so TYPE_INTERRUPT can still be tested for)
	}

	if ((typ & (TYPE_INSTANT | TYPE_INTERRUPT)) && (typ & (TYPE_PERMANENT | TYPE_SORCERY))){
		typ &= ~(TYPE_INSTANT | TYPE_INTERRUPT);	// Permanents with flash and sorceries that can be cast at instant speed are instants only as an implementation detail
	}
/*
	if( player > -1 && card > -1 ){
#ifdef MANALINK_H
		DECL_INST();
#else
		card_instance_t* inst = get_displayed_card_instance(player, card);
#endif
		int i;
		for(i=0;i<EXT_MAX_SUBTYPES;i++){
			if( inst->ext->subtype[i] >= SUBTYPE_MIN_TYPE && inst->ext->subtype[i] <= SUBTYPE_MAX_TYPE )
				typ |= inst->ext->subtype[i];
		}
	}
*/
	return typ & test_type ? 1 : 0;
}


int is_sick(int player, int card){
	card_instance_t *instance = get_card_instance(player, card);
	if( (instance->state & STATE_SUMMON_SICK) ){
		if( is_what(player, card, TYPE_CREATURE) && ! check_special_flags2(player, card, SF2_THOUSAND_YEAR_ELIXIR) ){
			return 1;
		}
	}
	return 0;
}


int is_animated_and_sick(int player, int card){
	card_instance_t *instance = get_card_instance(player, card);
	if( (instance->state & STATE_SUMMON_SICK) ){
		if( is_what(player, card, TYPE_CREATURE) && ! check_special_flags2(player, card, SF2_THOUSAND_YEAR_ELIXIR) ){
			return 1;
		}
	}
	return 0;
}


int count_subtype(int what_player, int type, int subtype)
{
	int p, c, count = 0;
	for (p = 0; p <= 1; ++p)
		if (what_player == ANYBODY || what_player == p)
			for (c = 0; c < active_cards_count[p]; ++c)
				if (in_play(p, c) && is_what(p, c, type) && ! is_what(p, c, TYPE_EFFECT) && (subtype == -1 || has_subtype(p, c, subtype)))
					++count;
	return count;
}


int check_battlefield_for_subtype(int what_player, int type, int subtype)
{
  int p, c;
  for (p = 0; p <= 1; ++p)
	if (what_player == ANYBODY || what_player == p)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (in_play(p, c) && is_what(p, c, type) && (subtype == -1 || has_subtype(p, c, subtype)))
		  return 1;
  return 0;
}


int count_permanents_by_type(int player, type_t type)
{
  int p, c, count = 0;
  for (p = 0; p <= 1; ++p)
	if (player == ANYBODY || player == p)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (in_play(p, c) && is_what(p, c, type) && !is_what(p, c, TYPE_EFFECT))
		  ++count;
  return count;
}


int count_permanents_by_color(int player, int selected_type, int selected_color){
	if (player == ANYBODY){
		return (count_permanents_by_color(0, selected_type, selected_color)
				+ count_permanents_by_color(1, selected_type, selected_color));
	}

	int count, result = 0;

	for (count = 0; count < active_cards_count[player]; ++count){
		if (is_what(player, count, selected_type)
			&& in_play(player, count)
			&& (get_color(player, count) & selected_color)){
			result++;
		}
	}

	return result;
}


int is_mana_producer_land(int player, int card){
	int crd = card;
	if( player !=-1 ){
		card_instance_t *instance = get_card_instance(player, card);
		crd = instance->internal_card_id;
	}
	if( is_what(-1, crd, TYPE_LAND) && (cards_data[crd].extra_ability & EA_MANA_SOURCE) ){
		return 1;
	}
	return 0;
}


int get_most_common_cmc_nonland(int player)
{
  int c, cmc[17] = {0};

  for (c = 0; c < active_cards_count[player]; ++c)
	if (in_play(player, c) && is_what(player, c, TYPE_PERMANENT) && !is_what(player, c, TYPE_LAND))
	  cmc[get_cmc(player, c)]++;

  int i, result = -1, par = 0;
  for (i = 0; i < 17; ++i)
	if (cmc[i] > par)
	  {
		par = cmc[i];
		result = i;
	  }

  return result;
}


int get_most_common_cmc_in_hand(int player, type_t type)
{
  int c, cmc[17] = {0};

  for (c = 0; c < active_cards_count[player]; ++c)
	if (in_hand(player, c) && is_what(player, c, type))
	  cmc[get_cmc(player, c)]++;

  int i, result = -1, par = 0;
  for (i = 0; i < 17; ++i)
	if (cmc[i] > par)
	  {
		par = cmc[i];
		result = i;
	  }

  return result;
}


int get_highest_cmc(int player, type_t type){
	int p, c, result = 0;
	for(p=0; p<2; p++){
		if( player == p || player == ANYBODY ){
			for (c = 0; c < active_cards_count[p]; ++c){
				if (in_play(p, c) && is_what(p, c, type)){
					int cmc = get_cmc(p, c);
					if (cmc > result){
						result = cmc;
					}
				}
			}
		}
	}
	return result;
}


int get_highest_cmc_nonland(int player)
{
  int c, result = 0;
  for (c = 0; c < active_cards_count[player]; ++c)
	if (in_play(player, c) && is_what(player, c, TYPE_PERMANENT) && !is_what(player, c, TYPE_LAND))
	  {
		int cmc = get_cmc(player, c);
		if (cmc > result)
		  result = cmc;
	  }

  return result;
}


void choose_to_untap(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	if( event == EVENT_CAST_SPELL && affect_me(player, card) ){
		set_special_flags2(player, card, SF2_COULD_NOT_UNTAP);
	}

	if( instance->targets[1].player > -1 && instance->targets[1].card > -1 )
		if( in_play(instance->targets[1].player, instance->targets[1].card) == NULL )
			instance->targets[1].player = -1;

	if (event == EVENT_UNTAP && affect_me(player, card) && is_tapped(player, card)){
		instance->untap_status &= ~2;
	}

	if (current_phase == PHASE_UNTAP && affect_me(player, card)){
		if (event == EVENT_TRIGGER){
			if (instance->untap_status & 1){
				if (!(instance->untap_status & 2)
					&& !(cards_data[instance->internal_card_id].type & types_that_dont_untap)){
					if ((player != 1 || PERSON_IN_SEAT_1) && ai_is_speculating != 1){
						event_result |= 1;	// Human: untapping is optional
					} else if (instance->targets[1].player > -1 && instance->targets[1].card > -1 && in_play(instance->targets[1].player, instance->targets[1].card)){
						;	// AI: leave tapped
					} else {
						event_result |= 2;	// AI: untap
					}
				}
			}
		} else if (event == EVENT_RESOLVE_TRIGGER){
			instance->untap_status |= 2;
		}
	}
}


int choosing_to_untap(int player, int card, event_t event)
{
  if (event == EVENT_UNTAP && affect_me(player, card))
	get_card_instance(player, card)->untap_status &= ~2;

  if (current_phase == PHASE_UNTAP && affect_me(player, card))
	{
	  if (event == EVENT_TRIGGER)
		{
		  card_instance_t* instance = get_card_instance(player, card);
		  if ((instance->untap_status & 3) == 1
			  && !(cards_data[instance->internal_card_id].type & types_that_dont_untap))
			{
			  if (!IS_AI(player))
				event_result |= 1;	// Human: untapping is optional
			  else if (call_card_function_i(instance, player, card, EVENT_CHOOSING_TO_UNTAP))
				event_result |= 2;	// AI: untap if return nonzero from response
			}
		}
	  else if (event == EVENT_RESOLVE_TRIGGER)
		get_card_instance(player, card)->untap_status |= 2;
	}

  return event == EVENT_CHOOSING_TO_UNTAP;
}


void add_state(int player, int card, int st){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance(player, card);
		instance->state |= st;
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( player == 2 || i == player ){
				int count = 0;
				while( count < active_cards_count[i] ){
						if( in_play(i, count) && is_what(i, count, TYPE_CREATURE) ){
							card_instance_t *instance = get_card_instance(i, count);
							instance->state |= st;
						}
						count++;
				}
			}
		}
	}
}


void remove_state(int player, int card, int st){
	if( card != -1 ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->state & st ){
			instance->state &= ~st;
		}
	}
	else{
		int i;
		for(i=0; i<2; i++){
			if( player == 2 || i == player ){
				int count = 0;
				while( count < active_cards_count[i] ){
						if( in_play(i, count) && is_what(i, count, TYPE_PERMANENT) ){
							card_instance_t *instance = get_card_instance(i, count);
							if( instance->state & st ){
								instance->state &= ~st;
							}
						}
						count++;
				}
			}
		}
	}
}


void add_status(int player, int card, int st){
	card_instance_t *instance = get_card_instance(player, card);
	instance->token_status |= st;
}


void remove_status(int player, int card, int st){
	card_instance_t *instance = get_card_instance(player, card);
	if( instance->token_status & st ){
		instance->token_status &= ~st;
	}
}


void state_untargettable(int player, int card, int mode){
	// mode = 1 --> Give
	// mode = 0 --> Remove

	card_instance_t *instance = get_card_instance(player, card);

	if( mode == 0 && ( instance->state & STATE_CANNOT_TARGET) ){
		instance->state &= ~STATE_CANNOT_TARGET;
	}

	if( mode == 1 ){
		instance->state |= STATE_CANNOT_TARGET;
	}
}


int fog_effect_legacy(int player, int card, event_t event ){
	/*
	 * targets[0].player: prevent damage to this player and his creatures (or by this player's creatures, if
	 *                    FOG_BY_CONTROLLED_BY_PLAYER is set)
	 * targets[0].card:   a fog_special_flags_t
	 * targets[1].player: param value given to fog_special2()
	 * targets[1].card:   csvid of the effect's source.  Redundant to display_pic_csv_id.
	 * targets[2].player / card: if set, this source of damage won't be taken in account while dealing with the damage prevention
	 */
	if( event == EVENT_PREVENT_DAMAGE ){
		card_instance_t *instance = get_card_instance(player,card);
		card_instance_t *source = get_card_instance(affected_card_controller, affected_card);
		if( damage_card == source->internal_card_id && source->info_slot > 0 &&
			! check_state(affected_card_controller, affected_card, STATE_CANNOT_TARGET) )
		{
			if( instance->targets[2].player > -1 && instance->targets[2].card > -1 ){
				if( source->damage_source_player == instance->targets[2].player &&
					source->damage_source_card == instance->targets[2].card )
				{
					return 0;
				}
			}
			fog_special_flags_t flags = instance->targets[0].card;
			if( (flags & FOG_BY_ANY_TYPE) || is_what(source->damage_source_player, source->damage_source_card, TYPE_CREATURE) ){
				if( instance->targets[0].player == ANYBODY ||
					instance->targets[0].player == ((flags & FOG_BY_CONTROLLED_BY_PLAYER)
													? source->damage_source_player
													: source->damage_target_player)
				  ){
					if( flags & FOG_COMBAT_DAMAGE_ONLY ){
						if( !(source->token_status & (STATUS_COMBAT_DAMAGE|STATUS_FIRST_STRIKE_DAMAGE)) ){
							return 0;
						}
					}
					if( flags & FOG_ONLY_DAMAGE_TO_T_PLAYER ){
						if( source->damage_target_card != -1 ){
							return 0;
						}
						if( damage_is_to_planeswalker(source) ){
							return 0;
						}
					}
					if( flags & FOG_UNBLOCKED_CREATURES_ONLY ){
						if( ! is_unblocked(source->damage_source_player, source->damage_source_card) ){
							return 0;
						}
					}
					if( flags & FOG_CREATURES_WITHOUT_TRAMPLE ){
						if( check_for_ability(source->damage_source_player, source->damage_source_card, KEYWORD_TRAMPLE) ){
							return 0;
						}
					}
					if( flags & FOG_COLOR_MASK ){
						int clr = source->initial_color;
						if( in_play(source->damage_source_player, source->damage_source_card) ){
							clr = get_color(source->damage_source_player, source->damage_source_card);
						}
						if( flags & FOG_INVERSE_COLOR_CHECK ){
							if( clr & flags ){
								return 0;
							}
						}
						else{
							if( !(clr & flags) ){
								return 0;
							}
						}
					}
					if( flags & FOG_BY_NON_SUBTYPE ){
						if( instance->targets[1].player > 0 &&
							has_subtype(source->damage_source_player, source->damage_source_card,
										instance->targets[1].player) ){
							return 0;
						}
					}
					//Special case for Moonmist which takes into account two different subtypes
					if( instance->display_pic_csv_id == CARD_ID_MOONMIST ){
						if( has_subtype(source->damage_source_player, source->damage_source_card, SUBTYPE_WOLF) ||
							has_subtype(source->damage_source_player, source->damage_source_card, SUBTYPE_WEREWOLF) )
						{
							return 0;
						}
					}
					prevent_damage(affected_card_controller, affected_card, -1);
				}
			}
		}
	}

	if( event == EVENT_CLEANUP ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}


int fog_special2(int player, int card, int t_player, fog_special_flags_t flags, int param){
	 // set the "fog effects" flag for Planeswalkers
	 if( !(flags & FOG_ONLY_DAMAGE_TO_T_PLAYER) ){
		int player_to_protect = ANYBODY;
		if( t_player != ANYBODY ){
			player_to_protect = (flags & FOG_BY_CONTROLLED_BY_PLAYER) ? 1-t_player : t_player;
		}
		int i;
		for(i=0; i<2; i++){
			if( player_to_protect == ANYBODY || player_to_protect == i ){
				int count = 0;
				while( count < active_cards_count[i] ){
						if( in_play(i, count) && is_planeswalker(i, count) ){
							set_special_flags(i, count, SF_WONT_RECEIVE_DAMAGE);
						}
						count++;
				}
			}
		}
	}

	int legacy = create_legacy_effect(player, card, &fog_effect_legacy);
	card_instance_t *instance= get_card_instance(player,legacy);
	instance->targets[0].player = t_player;
	instance->targets[0].card = flags;
	instance->targets[1].player = param;
	instance->targets[1].card = get_id(player, card);
	return legacy;
}


int fog_special(int player, int card, int t_player, int flags){
	return fog_special2(player, card, t_player, flags, 0);
}


int fog_effect(int player, int card){
	return fog_special2(player, card, ANYBODY, FOG_COMBAT_DAMAGE_ONLY, 0);
}


int colors_shared(int clr1, int clr2){
	return clr1 & clr2 & COLOR_TEST_ANY_COLORED;
}


int has_my_colors(int player, int card, int t_player, int t_card ){

	int clrs[2];
	if( player != -1 ){
		clrs[0] = get_color(player, card);
	}
	else{
		clrs[0] = cards_data[card].color;
	}
	if( t_player != -1 ){
		clrs[1] = get_color(t_player, t_card);
	}
	else{
		clrs[1] = cards_data[t_card].color;
	}

	return colors_shared(clrs[0], clrs[1]);
}


int no_damage_this_turn(int player, int card, event_t event)
{
  card_instance_t *instance = get_card_instance(player, card);
  if (event == EVENT_PREVENT_DAMAGE)
  {
    card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
    if (damage->internal_card_id == damage_card && damage->info_slot > 0 &&
        damage->damage_source_player == instance->targets[0].player &&
        damage->damage_source_card == instance->targets[0].card)
      prevent_damage(affected_card_controller, affected_card, -1);
  }
  else if (event == EVENT_GRAVEYARD_FROM_PLAY)
  {
    if (card == affected_card && player == affected_card_controller &&
        instance->damage_target_player >= 0 && (land_can_be_played & LCBP_PENDING_DAMAGE_CARDS))
    {
      instance->damage_target_card = -1;
      instance->damage_target_player = -1;
      event_result = 1;
    }
  }
  else if (event == EVENT_AFTER_DAMAGE && instance->damage_target_player == -1 &&
           !(land_can_be_played & LCBP_PENDING_DAMAGE_CARDS))
    kill_card(player, card, KILL_EXILE);
  if (eot_trigger(player, card, event))
    kill_card(player, card, KILL_EXILE);
  return 0;
}


void negate_damage_this_turn(int player, int card, int t_player, int t_card, int override ){
	create_targetted_legacy_effect(player, card, &no_damage_this_turn, t_player, t_card);
}


void remove_summoning_sickness(int player, int card ){
	card_instance_t *this = get_card_instance(player, card);
	if( this->state & STATE_SUMMON_SICK ){
		this->state &= ~(STATE_SUMMON_SICK | STATE_SUMMON_SICK_BACKUP);
	}
}


static int get_updated_casting_cost_with_cost_mod(int player, int card, int iid, event_t event, int cless, int cost_mod){
	if( cless != -1 )
		cless -= cost_mod;
	return MAX(0, true_get_updated_casting_cost(player, card, iid, event, cless));
}


int is_monocolor_hybrid(card_ptr_t* cp)
{
  // All existing monocolor hybrid casting costs start with "|2C", where C is a color; no other cards do.
  const char* c = cp->mana_cost_text;
  return c && c[0] == '|' && c[1] == '2' && (c[2] == 'B' || c[2] == 'U' || c[2] == 'G' || c[2] == 'R' || c[2] == 'W');
}


int check_state(int player, int card, int state ){
	card_instance_t *this = get_card_instance(player, card);
	if( this->state & state ){
		return 1;
	}
	return 0;
}


int check_status(int player, int card, int status ){
	card_instance_t *this = get_card_instance(player, card);
	if( this->token_status & status ){
		return 1;
	}
	return 0;
}


void untap_lands(int player, int card, int num_lands){
	int i =0;
	card_instance_t *instance = get_card_instance( player, card );
	target_definition_t td;
	default_target_definition(player, card, &td, TYPE_LAND);
	td.preferred_controller = player;
	td.illegal_abilities = 0;
	while(i++ < num_lands){
		if( can_target(&td) ){
			if ( select_target(player, card, &td, "Choose a land to untap", NULL) ){
				instance->number_of_targets = 1;
				untap_card( instance->targets[0].player, instance->targets[0].card);
			}
			else{
				i = num_lands;
			}
		}
	}
}


int count_creatures_by_power(int player, int pow, int mode){
	// Flags for mode
	// 0 -> equal
	// 1 -> more
	// 2 -> less
	int count = 0;
	int result = 0;
	while( count < active_cards_count[player] ){
			if( in_play(player, count) && is_what(player, count, TYPE_CREATURE) ){
				int his_pow = get_power(player, count);
				if( mode == 0 && his_pow == pow ){
					result++;
				}
				if( mode == 1 && his_pow > pow ){
					result++;
				}
				if( mode == 2 && his_pow < pow ){
					result++;
				}
			}
			count++;
	}
	return result;
}


int count_creatures_by_toughness(int player, int pow, int mode){
	// Flags for mode
	// 0 -> equal
	// 1 -> more
	// 2 -> less
	int count = 0;
	int result = 0;
	while( count < active_cards_count[player] ){
			if( in_play(player, count) && is_what(player, count, TYPE_CREATURE) ){
				int his_pow = get_toughness(player, count);
				if( mode == 0 && his_pow == pow ){
					result++;
				}
				if( mode == 1 && his_pow > pow ){
					result++;
				}
				if( mode == 2 && his_pow < pow ){
					result++;
				}
			}
			count++;
	}
	return result;
}


int real_count_colors(int clr){
	clr &= COLOR_TEST_ANY_COLORED;
	return num_bits_set(clr);
}


int count_colors(int player, int card){

	int clr;
	if( player != -1 ){
		clr = get_color(player, card);
	}
	else{
		clr = cards_data[card].color;
		if (cards_data[card].type == TYPE_LAND){
			return cards_data[card].id == CARD_ID_DRYAD_ARBOR ? 1 : 0;
		}
	}
	return real_count_colors(clr);
}


int evaluate_colors(int color1, int color2){
	if( color2 != COLOR_TEST_COLORLESS ){
		int i;
		for(i=1; i<6; i++){
			if( !(color1 & (1<<i)) && (color2 & (1<<i)) ){
				return 0;
			}
		}
	}
	return 1;
}


int charge_mana_for_x_spell(int player, int card, int num_x)
{
#ifdef MANALINKEH_STATIC
  /* The native caster defers this handler-owned payment. Apply modifiers to
   * the complete nX cost once, and keep the declared X separate from the fee. */
  int saved_trinisphere = dont_account_for_trinisphere;
  dont_account_for_trinisphere = 1;
  int adjustment = true_get_updated_casting_cost(player, card, -1, EVENT_CAST_SPELL, 0);
  dont_account_for_trinisphere = saved_trinisphere;
  int minimum = 0;
  if (!saved_trinisphere)
    for (int p = 0; p < 2; ++p)
      for (int c = 0; c < active_cards_count[p]; ++c)
        if (in_play(p, c) && get_id(p, c) == CARD_ID_TRINISPHERE &&
            !is_tapped(p, c) && !is_humiliated(p, c, AL_STATIC))
          minimum = 3;
  int color = is_what(player, card, TYPE_ARTIFACT) ? COLOR_ARTIFACT : COLOR_COLORLESS;
  int available = has_mana(player, color, 1);
  if (available < MAX(minimum, adjustment))
  {
    spell_fizzled = 1;
    return 0;
  }
  int64_t maximum = ((int64_t)available - adjustment) / num_x;
  if (maximum > INT_MAX / num_x)
    maximum = INT_MAX / num_x;
  int chosen;
  if (played_for_free(player, card) || is_token(player, card))
    chosen = 0;
  else if (duel_host_choice_ready(DUEL_CHOICE_X, player))
    chosen = duel_host_choose_x(player, (int)maximum);
  else if (IS_AI(player))
    chosen = (int)maximum;
  else
  {
    chosen = choose_a_number(player, "Choose X", (int)maximum);
    if (chosen < 0 || chosen > maximum)
    {
      spell_fizzled = 1;
      return 0;
    }
  }
  int64_t total = MAX(minimum, (int64_t)chosen * num_x + adjustment);
  if (total < 0)
    total = 0;
  if (total > INT_MAX)
  {
    spell_fizzled = 1;
    return 0;
  }
  charge_mana(player, color, (int)total);
  x_value = chosen;
  return spell_fizzled == 1 ? 0 : chosen;
#else
  return charge_mana_for_multi_x(player, COLOR_ARTIFACT, num_x) / num_x;
#endif
}

int charge_mana_for_multi_x(int player, int color, int num_x)
{
#ifdef MANALINKEH_STATIC
  if (duel_host_choice_ready(DUEL_CHOICE_X,player)) {
    int maximum=has_mana(player,color,1)/num_x;
    if (max_x_value>=0 && max_x_value/num_x<maximum) maximum=max_x_value/num_x;
    int chosen=duel_host_choose_x(player,maximum);
    charge_mana(player,color,chosen*num_x);
    return spell_fizzled == 1 ? 0 : chosen*num_x;
  }
#endif
  int old_hack_xx = hack_xx;
  int amount;
  if (player == HUMAN && ai_is_speculating != 1)
  {
    hack_xx = num_x;
    charge_mana(player, color, -1);
    amount = x_value;
  }
  else
  {
    int mana_avail = has_mana(player, color, 1);
    if (mana_avail / num_x < 1)
    {
      spell_fizzled = 1;
      return 0;
    }
    amount = (mana_avail / num_x) * num_x;
    charge_mana(player, color, amount);
    old_hack_xx = hack_xx;
  }
  int fizzled = spell_fizzled == 1;
  hack_xx = old_hack_xx;
  return fizzled ? 0 : amount;
}


int charge_mana_for_double_x(int player, int color)
{
  return charge_mana_for_multi_x(player, color, 2);
}


int has_dead_creature(int player){
	int i;
	for(i=0; i<2; i++){
		if(i==player || player == 2 ){
			int count = 0;
			const int *grave = get_grave(i);
			while( grave[count] != -1 ){
					if( (cards_data[grave[count]].type & TYPE_CREATURE) ){
						return 1;
					}
					count++;
			}
		}
	}
	return 0;
}


int prevent_all_damage(int player, int card, event_t event)
{
  if (event == EVENT_PREVENT_DAMAGE)
  {
    card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
    if (damage->internal_card_id == damage_card && damage->damage_target_card == card &&
        damage->damage_target_player == player && damage->info_slot > 0)
      prevent_damage(affected_card_controller, affected_card, -1);
  }
  return 0;
}


static int prevent_all_damage_to_target_legacy(int player, int card, event_t event)
{
  card_instance_t *instance = get_card_instance(player, card);
  if (event == EVENT_PREVENT_DAMAGE)
  {
    card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
    if (damage->internal_card_id == damage_card && damage->info_slot > 0 &&
        damage->damage_target_card == instance->targets[0].card &&
        damage->damage_target_player == instance->targets[0].player)
    {
      int good = instance->targets[1].player < 0 ||
                 (damage->damage_source_card == instance->targets[1].card &&
                  damage->damage_source_player == instance->targets[1].player);
      if (instance->targets[2].player > 1)
      {
        int color = in_play(damage->damage_source_player, damage->damage_source_card)
                        ? get_color(damage->damage_source_player, damage->damage_source_card)
                        : damage->initial_color;
        if (!(color & instance->targets[2].player))
          good = 0;
      }
      if (good)
        prevent_damage(affected_card_controller, affected_card, -1);
    }
  }
  if (instance->targets[2].player > 0 && (instance->targets[2].player & 1) &&
      eot_trigger(player, card, event))
    kill_card(player, card, KILL_EXILE);
  return 0;
}


int prevent_all_damage_to_target(int player, int card, int t_player, int t_card, int mode){
	int legacy = -1;
	if( t_card != -1 ){
		legacy = create_targetted_legacy_effect(player, card, &prevent_all_damage_to_target_legacy, t_player, t_card);
	}
	else{
		legacy = create_legacy_effect(player, card, &prevent_all_damage_to_target_legacy);
	}
	card_instance_t *instance = get_card_instance(player, legacy);
	if( t_card == -1 ){
		instance->targets[0].player = t_player;
		instance->targets[0].card = t_card;
	}
	instance->targets[2].player = mode;
	return legacy;
}


int name_a_card(int player, int ai_player, test_definition_t *test, int mode){
	// bitflags for mode :
	// 1 --> must return a correct value
	// 2 --> Will return a CSVID
	// 4 --> Will return an Internal Card Id
	if( !IS_AI(player) ){
		return new_card_from_list(player, mode, test);
	}
	else{
		int result = new_select_a_card(player, ai_player, TUTOR_FROM_DECK, AI_RANDOM, 0, -1, test);
		if( result != -1 ){
			return (mode & 2) ? cards_data[deck_ptr[ai_player][result]].id : deck_ptr[ai_player][result];
		}
		result = new_select_a_card(player, ai_player, TUTOR_FROM_GRAVE, AI_RANDOM, 0, -1, test);
		if( result != -1 ){
			return (mode & 2) ? cards_data[get_grave(ai_player)[result]].id : get_grave(ai_player)[result];
		}
		result = new_select_a_card(player, ai_player, TUTOR_FROM_RFG, AI_RANDOM, 0, -1, test);
		if( result != -1 ){
			return (mode & 2) ? cards_data[rfg_ptr[ai_player][result]].id : rfg_ptr[ai_player][result];
		}
	}
	return -1;
}


int count_defenders(int player)
{
  int p, c, rval = 0;
  for (p = 0; p < 2; ++p)
	if (p == player || player == ANYBODY)
	  for (c = 0; c < active_cards_count[p]; ++c)
		if (in_play(p, c) && is_what(p, c, TYPE_CREATURE) && check_for_ability(p, c, KEYWORD_DEFENDER))
		  ++rval;

  return rval;
}


int get_power_sum(int player){

	int result = 0;
	int i;
	for(i=0; i<2; i++){
		if( i == player || player == 2 ){
			int count = 0;
			while( count < active_cards_count[i] ){
				   if( in_play(i, count) && is_what(i, count, TYPE_CREATURE) ){
					   result+= get_power(i, count);
				   }
				   count++;
			}
		}
	}

	return result;
}


int get_highest_power(int player ){

	int result = 0;
	int i;
	for(i=0; i<2; i++){
		if( i == player || player == 2 ){
			int c = 0;
			for( c=0; c<active_cards_count[i]; c++ ){
				 if( in_play(i, c) && is_what(i, c, TYPE_CREATURE) ){
					 int x = get_power(i, c);
					 if(  x > result ){
						 result = x;
					 }
				 }
			 }
		 }
	}

	return result;
}


int is_stolen(int player, int card){
	if( player == HUMAN && check_state(player, card, STATE_OWNED_BY_OPPONENT) ){
		return 1;
	}
	if( player == AI &&  ! check_state(player, card, STATE_OWNED_BY_OPPONENT) ){
		return 1;
	}
	return 0;
}


int card_generic_animated_land(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	if( instance->targets[5].player > 0 ){
		instance->display_pic_csv_id = instance->targets[5].player;
	}
	if( instance->targets[5].card > 0 ){
		instance->display_pic_num = instance->targets[5].card;
	}
	if( event == EVENT_POWER && affect_me(player, card) && instance->targets[7].player > 0 ){
		set_base_pt(instance->targets[7].player-1);
	}
	if( event == EVENT_TOUGHNESS && affect_me(player, card) && instance->targets[7].card > 0 ){
		set_base_pt(instance->targets[7].card-1);
	}
	if( event == EVENT_ABILITIES && affect_me(player, card) && instance->targets[8].player > 0 ){
		event_result |= instance->targets[8].player;
	}
	if( event == EVENT_SET_COLOR && affect_me(player, card) && instance->targets[6].player > 0 ){
		event_result = instance->targets[6].player;
	}
	if( instance->targets[8].card > 0 ){
		special_abilities(player, card, event, instance->targets[8].card, player, card);
	}
	int result = 0;
	/* The callback must not overlap the color in targets[6].player. */
	CardFunction ptFunction = (CardFunction)target_load_pointer(&instance->targets[9]);
	if (ptFunction && ptFunction != (CardFunction)(intptr_t)-1){
		result = ptFunction(player, card, event);
	}
	return result;
}


int can_counter_activated_ability(int player, int card, event_t event, target_definition_t* td /*optional*/)
{
  target_definition_t td_default;
  if (!td)
	{
	  counter_activated_target_definition(player, card, &td_default, 0);
	  td = &td_default;
	}

  int offset = (event == EVENT_ACTIVATE || event == EVENT_CAST_SPELL) ? 2 : 1;	// during these events, *this* card/effect is on the stack, too
  if (stack_size >= offset
	  && would_validate_arbitrary_target(td, stack_cards[stack_size - offset].player, stack_cards[stack_size - offset].card)
	  && stack_data[stack_size - offset].generating_event != EVENT_RESOLVE_TRIGGER       // Redundant for now, since the engine doesn't let you respond to triggers with interrupts OR fast effects.
	  && cards_data[stack_data[stack_size - offset].internal_card_id].id != 904)         // "Draw a card" effect in draw phase
	return 99;
  else
	return 0;
}


int cast_counter_activated_ability(int player, int card, int target_pos)
{
  if (stack_size >= 2)  // since this will be on the stack by now too
	{
	  card_instance_t* instance = get_card_instance(player, card);

	  instance->targets[target_pos] = stack_cards[stack_size - 2];	// struct copy
	  ++instance->number_of_targets;

	  ai_modifier += 100;   // This is the smallest for which I could get the AI to cast it (against my fetchland).  Counterspell uses -36.
	  return 1;
	}
  else
	{
	  spell_fizzled = 1;
	  return 0;
	}
}


int validate_counter_activated_ability(int player, int card, target_definition_t* td /*optional*/, int target_pos)
{
  card_instance_t* instance = get_card_instance(player, card);

  target_definition_t td_default;
  if (!td)
	{
	  counter_activated_target_definition(player, card, &td_default, 0);
	  td = &td_default;
	}

  int old_preferred_controller = td->preferred_controller;
  td->preferred_controller = td->allowed_controller;

  int rval = 0;
  if (validate_arbitrary_target(td, instance->targets[target_pos].player, instance->targets[target_pos].card))
	{
	  card_instance_t* tgt = get_card_instance(instance->targets[target_pos].player, instance->targets[target_pos].card);

	  if ((tgt->state & STATE_JUST_CAST)    // not STATE_INVISIBLE, since this is at instant speed, not interrupt
		  // && stack_data[stack_size - 1].generating_event != EVENT_RESOLVE_TRIGGER
		  && cards_data[stack_data[stack_size - 1].internal_card_id].id != 904)
		rval = 1;
	}

  td->preferred_controller = old_preferred_controller;
  return rval;
}


void raw_counter_activated_ability(int tgt_player, int tgt_card)
{
  get_card_instance(tgt_player, tgt_card)->internal_card_id = -1;         // kill_card(), like counterspell uses, works for some effects (like Prodigal Sorcerer's), but not others (like fetchlands'), probably because this is at instant speed.  This always works.
}


int resolve_counter_activated_ability(int player, int card, target_definition_t* td /*optional*/, int target_pos)
{
  if (validate_counter_activated_ability(player, card, td, target_pos))
	{
	  card_instance_t* instance = get_card_instance(player, card);
	  raw_counter_activated_ability(instance->targets[target_pos].player, instance->targets[target_pos].card);
	  return 1;
	}
  else
	return 0;
}


int can_counter_triggered_ability( int player, int card, event_t event, target_definition_t* td /*optional*/)
{
  target_definition_t td_default;
  if (!td)
	{
	  counter_triggered_target_definition(player, card, &td_default, TYPE_ANY);
	  td = &td_default;
	}

  if (stack_size >= 1
	  && would_validate_arbitrary_target(td, player, card)
	  && stack_data[stack_size - 1].generating_event == EVENT_RESOLVE_TRIGGER
	  && !(land_can_be_played & LCBP_REGENERATION)
	  )
	return 99;
  else
	return 0;
}


int type_change_legacy(int player, int card, event_t event){
	// Compare XmorgrantFX at 0x457FA0

	/* Targets:
	 * 0: permanent this is attached to (also in card_instance_t::damage_target_player/card)
	 * 1.player: &1: kill legacy at end of turn (or attached card, if it's chimeric coils)
	 *           &2: kill legacy if targets[4] not in play
	 *           &4: kill legacy if attached card doesn't have any counters of type BYTE0(targets[7].player)
	 *           &8: kill legacy at targets[4].player next upkeep (Xenic Poltergeist)
	 *           &16: kill legacy at end of combat (Jade Statue)
	 *           &32: kill legacy at next turn (Nissa, Vital Force 1st ability)
	 * 2.card: csvid of source of effect (also in card_instance_t::display_pic_csv_id)
	 * 4: if 1.player&2 and this isn't in play, kill legacy
	 * 6.player: forces color to this
	 * 6.card: adds this color
	 * 7.player & 0xFF: if 1.player&4, kill legacy if attached card doesn't have any counters of this type
	 * 8.player: abilities to add
	 * 8.card: sp_abilities to add
	 * 9.player: mode for subtypes; defaults to 2 (added types)
	 * 9.card: subtype to add or force */

	card_instance_t *instance = get_card_instance(player, card);
	if( instance->targets[0].player > -1 ){
		int p = instance->targets[0].player;
		int c = instance->targets[0].card;
		int destroyed = 0;

		if (event == EVENT_CHANGE_TYPE && affect_me(instance->targets[0].player, instance->targets[0].card) ){
			event_result = instance->dummy3;
		}
		if( instance->targets[9].player > 0 ){
			if( instance->targets[9].player & 1 )
				attached_is_forced_subtype(player, card, event, instance->targets[9].card);
			if( instance->targets[9].player & 2 )
				attached_is_additional_subtype(player, card, event, instance->targets[9].card);
		}
		if (event == EVENT_STATIC_EFFECTS && instance->targets[1].player > 0){
			if ((instance->targets[1].player & 2) &&
				(instance->targets[4].player > -1 && !in_play(instance->targets[4].player, instance->targets[4].card))
			   ){
				destroyed = 1;
			}
			if ((instance->targets[1].player & 4) && !count_counters(p, c, BYTE0(instance->targets[7].player))){
				destroyed = 1;
			}
		}
		if( event == EVENT_ABILITIES && affect_me(p, c) && instance->targets[8].player > 0 ){
			event_result |= instance->targets[8].player;
		}
		if( event == EVENT_SET_COLOR && affect_me(p, c) && (instance->targets[6].player > 0 || instance->targets[6].card > 0) ){
			if( instance->targets[6].player > 0 )
				event_result = instance->targets[6].player;
			if( instance->targets[6].card > 0 )
				event_result |= instance->targets[6].card;
		}
		/* Genju life gain is owned by its separate, expiring attachment legacy. */
		if( instance->targets[8].card > 0 ){
			special_abilities(p, c, event, instance->targets[8].card, player, card);
		}
		if( instance->targets[1].player > 0 && (instance->targets[1].player & 1) && eot_trigger(player, card, event) ){
			if( instance->targets[2].card == CARD_ID_CHIMERIC_COILS ){
				destroyed = 0;	// Just in case something above also set it
				kill_card(p, c, KILL_SACRIFICE);
			}
			else{
				destroyed = 1;
			}
		}

		if( instance->targets[1].player > 0 && (instance->targets[1].player & 8) && current_turn == instance->targets[4].player &&
			upkeep_trigger(player, card, event)
		  ){
			destroyed = 1;
		}

	    if( instance->targets[1].player > 0 && (instance->targets[1].player & 32) && event == EVENT_BEGIN_TURN && current_turn == player ){
		    destroyed = 1;
		}

		if( instance->targets[1].player > 0 && (instance->targets[1].player & 16) && end_of_combat_trigger(player, card, event, RESOLVE_TRIGGER_MANDATORY)){
			destroyed = 1;
		}

		if (destroyed){
			remove_special_flags(p, c, SF_TYPE_ALREADY_CHANGED);
			kill_card(player, card, KILL_EXILE);
			recalculate_all_cards_in_play();	// since this is an effect (kill_card_guts() calls this for permanents)
		}
	}

	return 0;
}


int turn_into_artifact(int player, int card, int t_player, int t_card, int mode){
	int legacy = -1;
	if( t_player != -1 && t_card != -1 ){
		card_instance_t *instance = get_card_instance(t_player, t_card);
		int newtype = create_a_card_type(instance->internal_card_id);
		cards_at_7c7000[newtype]->type |= (cards_data[instance->internal_card_id].type | TYPE_ARTIFACT);
		legacy = create_targetted_legacy_effect(player, card, &type_change_legacy, t_player, t_card);
		card_instance_t *leg = get_card_instance(player, legacy);
		leg->dummy3 = newtype;
		leg->token_status |= STATUS_PERMANENT;
		leg->targets[1].player = mode;
	}
	return legacy;
}


int turn_into_creature(int player, int card, int t_player, int t_card, int mode, int pow, int tou){
	// pow / tou = 0 --> Don't set any new P/T, use the one already present on the card (Vehicles)
	// pow / tou = -1 --> P/T equal to CMC of the "animated" permanent
	// See also morningtide.c::turn_into_creature_reset_forced_and_added_subtypes_when_effect_ends()

	int legacy = -1;
	if( t_player != -1 && t_card != -1 ){
		card_instance_t *instance = get_card_instance(t_player, t_card);
		int newtype = create_a_card_type(instance->internal_card_id);
		cards_at_7c7000[newtype]->type |= (cards_data[instance->internal_card_id].type | TYPE_CREATURE);
		if( pow != 0 ){
			cards_at_7c7000[newtype]->power = pow != -1 ? pow : get_cmc(t_player, t_card);
		}
		if( tou != 0 ){
			cards_at_7c7000[newtype]->toughness = tou != -1 ? tou : get_cmc(t_player, t_card);
		}
		// legacy = create_targetted_legacy_effect(player, card, &type_change_legacy, t_player, t_card); //changed to no_repeat -drool66
		legacy = create_targetted_legacy_effect_no_repeat(player, card, &type_change_legacy, t_player, t_card);
		card_instance_t *leg = get_card_instance(player, legacy);
		leg->dummy3 = newtype;
		leg->token_status |= STATUS_PERMANENT;
		leg->targets[1].player = mode;
	}
	return legacy;
}


int real_land_animation2(int player, int card, int t_player, int t_card, int mode, int pow, int tou, int key, int s_key, int clr){
	// bitfields for mode
	// 1--> ends at eot
	// 2 --> ends if (player, card) leaves play

	int legacy = turn_into_creature(player, card, t_player, t_card, mode, pow, tou);
	card_instance_t *leg = get_card_instance(player, legacy);
	leg->targets[1].player = mode;
	//leg->targets[1].card = l1;
	leg->targets[2].card = get_id(player, card);
	leg->targets[4].player = player;
	leg->targets[4].card = card;
	leg->targets[6].player = clr;
	leg->targets[8].player = key;
	leg->targets[8].card = s_key;
	return legacy;
}


int artifact_animation(int player, int card, int t_player, int t_card, int mode, int pow, int tou, int abilities, int sp_abilities){
	// pow / tou = -1 sets the corresponding parameter to the CMC of (t_player, t_card)
	/* Flags
	 &1: kill legacy at end of turn (or attached card, if it's chimeric coils)
	 &2: kill legacy if targets[4] not in play
	 &4: kill legacy if attached card doesn't have any counters of type BYTE0(targets[7].player)
	 &8: kill legacy at targets[4].player next upkeep (Xenic Poltergeist)
	 &16: kill legacy at end of combat (Jade Statue)
	*/
	int legacy_card = turn_into_creature(player, card, t_player, t_card, mode, pow, tou);
	card_instance_t *legacy_instance = get_card_instance(player, legacy_card);
	legacy_instance->targets[2].card = get_id(player, card);
	legacy_instance->targets[8].player = abilities;
	legacy_instance->targets[8].card = sp_abilities;
	return legacy_card;
}


int is_hardcoded_card(int player, int card)
{
  (void)player;
  (void)card;
  return 0;
}


static void alternate_legacy_text_impl(int textnum, int player, int legacycard)
{
  card_instance_t *instance = get_card_instance(player, legacycard);
  if (cards_data[instance->internal_card_id].id != 902 &&
      cards_data[instance->internal_card_id].id != 903)
    backtrace_and_abort("functions/functions.c:15713\n(cards_data[instance->internal_card_id].id "
                        "== 902 || cards_data[instance->internal_card_id].id == 903) && "
                        "\"alternate_legacy_text only works on csvid 902 or 903 effects\"");
  if (instance->internal_card_id == LEGACY_EFFECT_PUMP)
    backtrace_and_abort(
        "functions/functions.c:15714\ninstance->internal_card_id != LEGACY_EFFECT_PUMP && "
        "\"alternate_legacy_text doesn't work on LEGACY_EFFECT_PUMP\"");
  instance->eot_toughness = (instance->eot_toughness & ~0x300) | textnum;
}


void negate_combat_damage_this_turn(int player, int card, int t_player, int t_card, int alternate_legacy_text_number){
	int leg = create_targetted_legacy_effect(player, card, &no_combat_damage_this_turn, t_player, t_card);
	if( alternate_legacy_text_number > 0 ){
		alternate_legacy_text(alternate_legacy_text_number, player, leg);
    }
}


int alternate_legacy_text(int textnum, int player, int legacycard){
	if (legacycard >= 0){
		card_instance_t* instance = get_card_instance(player, legacycard);
		ASSERT((cards_data[instance->internal_card_id].id == 902 || cards_data[instance->internal_card_id].id == 903) && "alternate_legacy_text only works on csvid 902 or 903 effects");
		ASSERT(instance->internal_card_id != LEGACY_EFFECT_PUMP && "alternate_legacy_text doesn't work on LEGACY_EFFECT_PUMP");
		instance->eot_toughness &= ~(EVENT_SET_LEGACY_EFFECT_NAME | EVENT_SET_LEGACY_EFFECT_TEXT);
		instance->eot_toughness |= textnum;
	}
	return legacycard;
}


int create_card_name_legacy(int player, int card, int id){
	int legacy_card = create_legacy_effect_exe(player, card, LEGACY_EFFECT_ASWAN, player, card );
	card_instance_t *legacy = get_card_instance(player, legacy_card);
	legacy->info_slot = -id - 1;
	return legacy_card;
}


static int subtype_name_legacy(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);
	if (event == EVENT_SET_LEGACY_EFFECT_NAME && instance->targets[0].player > -1 ){
		scnprintf(set_legacy_effect_name_addr, 51, "%s", raw_get_subtype_text(instance->targets[0].player));
	}
	if( instance->targets[0].card == 2 && event == EVENT_CLEANUP ){
		kill_card(player, card, KILL_EXILE);
	}
	return 0;
}


int create_subtype_name_legacy(int player, int card, int subtype){
	int legacy_card = create_targetted_legacy_effect(player, card, &subtype_name_legacy, player, card);
	get_card_instance(player, legacy_card)->targets[0].player = subtype;
	get_card_instance(player, legacy_card)->eot_toughness = EVENT_SET_LEGACY_EFFECT_NAME;
	return legacy_card;
}


int create_hardcoded_subtype_name_legacy(int player, int card, int subtype){
	int legacy_card = create_legacy_effect_exe(player, card, LEGACY_EFFECT_ASWAN, player, card );
	card_instance_t *legacy = get_card_instance(player, legacy_card);
	legacy->info_slot = subtype;
	return legacy_card;
}


int is_x_spell(int player, int card){
	card_data_t* card_d;
	if( player != -1 ){
		card_d = get_card_data(player, card);
		if( card_d->cc[1] == 255 ){
			return 1;
		}
	}
	else{
		if( cards_data[card].cc[1] == 255 ){
			return 1;
		}
	}
	return check_special_flags2(player, card, SF2_X_SPELL);
}


void untap_permanents_during_opponents_untap(int player, int card, type_t types, int* where_to_store){
	if (current_phase == PHASE_UNTAP && current_turn == 1-player){
		if (*where_to_store != 77){
			manipulate_all(player, card, player, types, MATCH, 0, 0, 0, 0, 0, 0, -1, 0, ACT_UNTAP);
			*where_to_store = 77;
		}
	} else if (*where_to_store == 77){
		*where_to_store = 0;
	}
}


void damage_target_creature_or_player(int to_damage_player, int to_damage_card, int dmg_amount, int dmg_source_player, int dmg_source_card){
	if( to_damage_card != -1 ){
		damage_creature(to_damage_player, to_damage_card, dmg_amount, dmg_source_player, dmg_source_card);
	}
	else{
		damage_player(to_damage_player, dmg_amount, dmg_source_player, dmg_source_card);
	}
}


void true_transform(int player, int card){

	card_instance_t *instance = get_card_instance(player, card);

	int id = instance->targets[13].player;
	if( instance->targets[13].player == instance->targets[13].card ){
		id++;
	}
	instance->targets[12].card = get_internal_card_id_from_csv_id(id);
	instance->targets[13].card = id;
}


int manland_shared(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white){

	card_instance_t *instance = get_card_instance(player, card);

	if(event == EVENT_CAN_ACTIVATE ){
		int result = 0;
		// The computer can't pay with this land's own mana, but has_mana() counts it; one short, it would try forever.
		int own_mana = player == AI && ! is_tapped(player, card) && can_produce_mana(player, card);
		set_special_flags(player, card, SF_MANA_PRODUCER_DISABLED_FOR_AI);
		if( generic_activated_ability(player, card, event, GAA_TYPE_CHANGE, colorless + own_mana, black, blue, green, red, white, 0, 0, 0) ){
			if( get_id(player, card) != CARD_ID_NANTUKO_MONASTERY || has_threshold(player) ){
				result =  1;
			}
		}
		remove_special_flags(player, card, SF_MANA_PRODUCER_DISABLED_FOR_AI);
		if( result ){
			return 1;
		}
		return mana_producer(player, card, event);
	}
	if(event == EVENT_ACTIVATE ){
		instance->info_slot = 0;
		int choice = 0;
		if( mana_producer(player, card, EVENT_CAN_ACTIVATE) ){
			set_special_flags(player, card, SF_MANA_PRODUCER_DISABLED_FOR_AI);
			if( ! paying_mana() && generic_activated_ability(player, card, EVENT_CAN_ACTIVATE, GAA_TYPE_CHANGE, colorless, black, blue, green, red, white, 0, 0, 0) ){
				if( get_id(player, card) != CARD_ID_NANTUKO_MONASTERY || has_threshold(player) ){
					choice = do_dialog(player, player, card, -1, -1, " Generate Mana\n Animate\n Cancel", 1);
				}
			}
			remove_special_flags(player, card, SF_MANA_PRODUCER_DISABLED_FOR_AI);
		}
		else{
			choice = 1;
		}
		if( choice == 0 ){
			return mana_producer(player, card, event);
		}
		else if( choice == 1 ){
				set_special_flags(player, card, SF_MANA_PRODUCER_DISABLED_FOR_AI);
				if( generic_activated_ability(player, card, event, GAA_TYPE_CHANGE, colorless, black, blue, green, red, white, 0, 0, 0) ){
					instance->info_slot = 66;
				}
				remove_special_flags(player, card, SF_MANA_PRODUCER_DISABLED_FOR_AI);
		}
		else{
			spell_fizzled = 1;
		}
	}
	else if(event == EVENT_RESOLVE_ACTIVATION ){
			if (instance->info_slot == 66 && instance->targets[13].player == instance->targets[13].card){
				add_status(player, instance->parent_card, STATUS_ANIMATED);
				true_transform(player, instance->parent_card);
			}
			else{
				 return mana_producer(player, card, event);
			}
	}
	else{
		 return mana_producer(player, card, event);
	}
	return 0;
}


int manland_animated(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white){
	card_instance_t *instance = get_card_instance(player, card);
	if( get_id(player, card) != CARD_ID_STALKING_STONES_ANIMATED && eot_trigger(player, card, event ) ){
		remove_status(player, card, STATUS_ANIMATED);
		remove_special_flags(player, card, SF_TYPE_ALREADY_CHANGED);
		true_transform(player, card);
	}
	else if( event == EVENT_SET_COLOR && affect_me(player, card) ){
			event_result = cards_data[ instance->internal_card_id ].color ;
	}
	return manland_shared(player, card, event, colorless, black, blue, green, red, white);
}


int manland_normal(int player, int card, event_t event, int colorless, int black, int blue, int green, int red, int white){
	double_faced_card(player, card, event);
	return manland_shared(player, card, event, colorless, black, blue, green, red, white);
}


void type_uncounterable(int player, int card, event_t event, int t_player, int type,
                             test_definition_t *this_test)
{
  if (event != EVENT_CHECK_COUNTER_IMMUNITY || !in_play(player, card) ||
      is_humiliated(player, card, AL_STATIC) || affect_me(player, card) ||
      (t_player != ANYBODY && t_player != affected_card_controller) ||
      is_what(affected_card_controller, affected_card, TYPE_LAND))
    return;

  if ((this_test != NULL && new_make_test(player,
           get_card_instance(affected_card_controller, affected_card)->internal_card_id, -1, this_test)) ||
      (type && is_what(affected_card_controller, affected_card, type)) ||
      (this_test == NULL && !type))
    event_result |= 1;
}


int my_damage_cannot_be_prevented(int player, int card, event_t event){
  if (event == EVENT_PREVENT_DAMAGE || event == EVENT_CHECK_DAMAGE_PREVENTABILITY)
  {
    if (!is_what(player, card, TYPE_EFFECT) && is_humiliated(player, card, AL_STATIC))
      return 0;
    card_instance_t *instance = get_card_instance(player, card);

		int t_player = is_what(player, card, TYPE_EFFECT) ? instance->targets[0].player : player;
		int t_card = is_what(player, card, TYPE_EFFECT) ? instance->targets[0].card : card;

		card_instance_t *source = get_card_instance(affected_card_controller, affected_card);
		if( damage_card == source->internal_card_id && source->damage_source_player == t_player && source->damage_source_card == t_card ){
			state_untargettable(affected_card_controller, affected_card, 1);
		}
	}

	if( event == EVENT_CLEANUP && is_what(player, card, TYPE_EFFECT) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;

}


int damage_cannot_be_prevented_until_eot_legacy(int player, int card, event_t event)
{
  if (event == EVENT_PREVENT_DAMAGE || event == EVENT_CHECK_DAMAGE_PREVENTABILITY)
  {
    card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
    if (damage->internal_card_id == damage_card)
      get_card_instance(affected_card_controller, affected_card)->state |= STATE_CANNOT_TARGET;
  }
  if (event == EVENT_CLEANUP)
    kill_card(player, card, KILL_EXILE);
  return 0;
}


int damage_cannot_be_prevented_until_eot(int player, int card){
	return create_legacy_effect(player, card, &damage_cannot_be_prevented_until_eot_legacy);
}


int is_artifact_creature_by_internal_id(int iid, intptr_t unused1, int unused2, int unused3)
{
  return is_what(-1, iid, TYPE_CREATURE) && is_what(-1, iid, TYPE_ARTIFACT) ? 1 : 0;
}


void global_type_change(int player, int card, event_t event, int t_player, int added_type,
                             test_definition_t *this_test, int pow, int tou, int key,
                             int subtype, int clr)
{
  if (event == EVENT_CHANGE_TYPE && in_play(player, card))
  {
    if (affected_card_controller == t_player || t_player == 2)
    {
      if (!is_what(affected_card_controller, affected_card, TYPE_EFFECT) &&
          new_make_test_in_play(affected_card_controller, affected_card, -1, this_test))
      {
        if (!(land_can_be_played & LCBP_DURING_EVENT_CHANGE_TYPE_SECOND_PASS))
        {

          land_can_be_played |= LCBP_NEED_EVENT_CHANGE_TYPE_SECOND_PASS;
        }
        else
        {
          int newtype = g_card_count;
          int end = newtype + 16;
          int changed_type = cards_data[event_result].type | added_type;
          int changed_pow = pow == 16384 ? get_cmc(affected_card_controller, affected_card) : pow;
          int changed_tou = tou == 16384 ? get_cmc(affected_card_controller, affected_card) : tou;

          for (; newtype < end; ++newtype)
          {
            if (cards_data[newtype].id == cards_data[event_result].id)
            {
              /* What this effect made earlier may not pass its test any more: March of the
               * Machines looks for noncreatures. Without reusing it, all slots fill up. */
              if ((cards_data[newtype].type == changed_type &&
                   cards_data[newtype].power == changed_pow &&
                   cards_data[newtype].toughness == changed_tou &&
                   (int)cards_data[newtype].static_ability == key) ||
                  new_make_test(player, newtype, -1, this_test))
              {
                event_result = newtype;
                goto found;
              }
            }
          }

          newtype = create_a_card_type(event_result);
          if (newtype != -1)
          {
            cards_data[newtype].type |= added_type;
            cards_data[newtype].power = changed_pow;
            cards_data[newtype].toughness = changed_tou;
            cards_data[newtype].static_ability = key;
            event_result = newtype;
          }

        found:
          get_card_instance(affected_card_controller, affected_card)->token_status |=
              STATUS_ANIMATED;
          if (subtype > 0 && !has_subtype(affected_card_controller, affected_card, subtype))
          {
            add_a_subtype(affected_card_controller, affected_card, subtype);
          }
        }
      }
    }
  }

  if (event == EVENT_SET_COLOR && in_play(player, card) && clr > 0)
  {
    if (affected_card_controller == t_player || t_player == 2)
    {
      if (new_make_test_in_play(affected_card_controller, affected_card, -1, this_test))
      {
        event_result = get_sleighted_color_test(player, card, clr);
      }
    }
  }
}


static int global_type_animation_legacy(int player, int card, event_t event){

	card_instance_t *instance = get_card_instance(player, card);

	if( instance->targets[0].player > -1 ){

		test_definition_t this_test;
		default_test_definition(&this_test, instance->targets[4].player);
		this_test.type_flag = instance->targets[4].card;
		this_test.subtype = instance->targets[5].player;
		this_test.subtype_flag = instance->targets[5].card;
		this_test.color = instance->targets[6].player;
		this_test.color_flag = instance->targets[6].card;
		this_test.cmc = instance->targets[7].player;
		this_test.cmc_flag = instance->targets[7].card;

		global_type_change(player, card, event, instance->targets[0].player, TYPE_CREATURE, &this_test,
							instance->targets[1].player, instance->targets[1].card, instance->targets[2].player, instance->targets[3].card,
							instance->targets[3].player);

		if( instance->targets[0].card > -1 && (instance->targets[0].card & 1) ){
			if( eot_trigger(player, card, event) ){
				kill_card(player, card, KILL_EXILE);
			}
		}
	}

	return 0;
}


int land_animation2(int player, int card, int t_player, int t_card, int mode, int pow, int tou, int key, int s_key, int clr, test_definition_t *this_test){
	int legacy = -1;
	if( t_card != -1 ){
		legacy = real_land_animation2(player, card, t_player, t_card, mode, pow, tou, key, s_key, clr);
	}
	else{
		legacy = create_legacy_effect(player, card, &global_type_animation_legacy);
		card_instance_t *leg = get_card_instance(player, legacy);
		leg->targets[0].player = t_player;
		leg->targets[0].card = mode;
		leg->targets[1].player = pow;
		leg->targets[1].card = tou;
		leg->targets[2].player = key;
		leg->targets[2].card = s_key;	// unused
		leg->targets[3].player = clr;
		leg->targets[3].card = -1;
		leg->targets[4].player = this_test->type;
		leg->targets[4].card = this_test->type_flag;
		leg->targets[5].player = this_test->subtype;
		leg->targets[5].card = this_test->subtype_flag;
		leg->targets[6].player = this_test->color;
		leg->targets[6].player = this_test->color_flag;
		leg->targets[7].card = this_test->cmc_flag;
		leg->targets[7].card = this_test->cmc_flag;
	}
	return legacy;
}


static void type_text_impl(char *buf, int maxlen, type_t type, type_text_t flags)
{

  const char *types[17] = {0};
  int num_types = 0;

  load_text(0, "TYPE");

  if (!(flags & TYPETEXT_NO_ABBREV))
  {

    if ((type & (TYPE_INSTANT | TYPE_INTERRUPT)) == (TYPE_INSTANT | TYPE_INTERRUPT))
      type &= ~TYPE_INTERRUPT;

    if ((type & (TYPE_PERMANENT | TYPE_INSTANT | TYPE_SORCERY)) ==
        (TYPE_PERMANENT | TYPE_INSTANT | TYPE_SORCERY))
    {
      type &= ~(TYPE_NONEFFECT | TARGET_TYPE_PLANESWALKER);
      types[num_types++] = text_lines[2];
    }

    if ((type & TYPE_PERMANENT) == TYPE_PERMANENT)
    {
      type &= ~(TYPE_PERMANENT | TARGET_TYPE_PLANESWALKER);
      types[num_types++] = text_lines[9];
    }
  }

#define TYPE(typ, idx)                                                                             \
  if (type & typ)                                                                                  \
  types[num_types++] = text_lines[idx]
  TYPE(TYPE_ARTIFACT, 1);
  TYPE(TYPE_CREATURE, 3);
  TYPE(TYPE_ENCHANTMENT, 5);
  TYPE(TYPE_INSTANT, 6);
  TYPE(TYPE_INTERRUPT, 7);
  TYPE(TYPE_LAND, 8);
  TYPE(TARGET_TYPE_PLANESWALKER, 12);
  TYPE(TYPE_SORCERY, 14);

  sort_ArrayConstCharPtr(types, num_types);

  TYPE(TYPE_EFFECT, 4);

  if (num_types == 0)
    types[num_types++] = text_lines[0];

  const char *non_txt = (flags & TYPETEXT_INVERT) ? "non" : "";

  if (num_types == 1)
    scnprintf(buf, maxlen, "%s%s", non_txt, types[0]);
  else
  {
    int i;
    char *p = buf;
    int end = num_types - ((flags & TYPETEXT_INVERT) ? 1 : 2);
    for (i = 0; i < end; ++i)
      p += scnprintf(p, maxlen - (p - buf), "%s%s, ", non_txt, types[i]);

    if (flags & TYPETEXT_INVERT)
      scnprintf(p, maxlen - (p - buf), "%s%s", non_txt, types[num_types - 1]);
    else
      scnprintf(p, maxlen - (p - buf), "%s or %s", types[num_types - 2], types[num_types - 1]);
  }

  return;
#undef TYPE
}


char* type_text(char* buf, int maxlen, type_t type, type_text_t flags)
{
  if (ai_is_speculating == 1){
	*buf = 0;
	return buf;
  }

  const char* types[17] = {0};
  int num_types = 0;

  load_text(0, "TYPE");

  if (!(flags & TYPETEXT_NO_ABBREV))
	{
	  // Abbreviate "instant interrupt" into "instant"
	  if ((type & (TYPE_INSTANT|TYPE_INTERRUPT)) == (TYPE_INSTANT|TYPE_INTERRUPT))
		type &= ~TYPE_INTERRUPT;

	  // Abbreviate "artifact creature enchantment instant land sorcery" (and possibly "planeswalker") into "card"
	  if ((type & (TYPE_PERMANENT | TYPE_INSTANT | TYPE_SORCERY)) == (TYPE_PERMANENT | TYPE_INSTANT | TYPE_SORCERY))	// Note TYPE_INTERRUPT is already gone
		{
		  type &= ~(TYPE_NONEFFECT | TARGET_TYPE_PLANESWALKER);
		  types[num_types++] = text_lines[2];
		}

	  // Abbreviate "artifact creature enchantment land" (and possibly "planeswalker") into "permanent"
	  if ((type & TYPE_PERMANENT) == TYPE_PERMANENT)
		{
		  type &= ~(TYPE_PERMANENT | TARGET_TYPE_PLANESWALKER);
		  types[num_types++] = text_lines[9];
		}
	}

#define TYPE(typ, idx)	if (type & typ)	types[num_types++] = text_lines[idx]
  TYPE(TYPE_ARTIFACT, 1);
  TYPE(TYPE_CREATURE, 3);
  TYPE(TYPE_ENCHANTMENT, 5);
  TYPE(TYPE_INSTANT, 6);
  TYPE(TYPE_INTERRUPT, 7);
  TYPE(TYPE_LAND, 8);
  TYPE(TARGET_TYPE_PLANESWALKER, 12);
  TYPE(TYPE_SORCERY, 14);

  /* Sort even though those types are added alphabetically, in case "card" or "permanent" were added to the front of the array, or the text is localized (though
   * "non" and "or" below won't be) */
  sort_ArrayConstCharPtr(types, num_types);

  // "Effect" always gets added after real types
  TYPE(TYPE_EFFECT, 4);

  // If nothing so far, add a "None"
  if (num_types == 0)
	types[num_types++] = text_lines[0];

  const char* non_txt = (flags & TYPETEXT_INVERT) ? "non" : "";

  if (num_types == 1)
	scnprintf(buf, maxlen, "%s%s", non_txt, types[0]);
  else
	{
	  int i;
	  char* p = buf;
	  int end = num_types - ((flags & TYPETEXT_INVERT) ? 1 : 2);
	  for (i = 0; i < end; ++i)
		p += scnprintf(p, maxlen - (p - buf), "%s%s, ", non_txt, types[i]);

	  if (flags & TYPETEXT_INVERT)
		scnprintf(p, maxlen - (p - buf), "%s%s", non_txt, types[num_types - 1]);
	  else
		scnprintf(p, maxlen - (p - buf), "%s or %s", types[num_types - 2], types[num_types - 1]);
	}

  return buf;
#undef TYPE
}


void untap_only_1_permanent_per_upkeep(int player, int card, event_t event, int t_player, int type){
	target_definition_t td;
	default_target_definition(player, card, &td, type);
	td.required_state = TARGET_STATE_TAPPED;
	td.illegal_abilities = 0;
	td.allowed_controller = t_player != 2 ? t_player : current_turn;
	td.preferred_controller = t_player != 2 ? t_player : current_turn;
	td.who_chooses = t_player != 2 ? t_player : current_turn;
	td.allow_cancel = 0;

	card_instance_t *instance = get_card_instance(player, card);

	upkeep_trigger_ability(player, card, event, t_player);

	if( event == EVENT_UPKEEP_TRIGGER_ABILITY ){
		char prompt[200];
		if (ai_is_speculating == 1){
			prompt[0] = 0;
		} else {
			char typetext[100];
			scnprintf(prompt, 200, "PROCESSING %s: Select %s to untap.", cards_ptr[get_id(player, card)]->full_name, type_text(typetext, 100, type, 0));
		}
		instance->number_of_targets = 0;
		if( can_target(&td) && pick_next_target_noload(&td, prompt) ){
			instance->number_of_targets = 0;
			untap_card(instance->targets[0].player, instance->targets[0].card);
		}
	}

	if( current_phase == PHASE_UNTAP && event == EVENT_UNTAP && (current_turn == t_player || t_player == 2) && is_what(affected_card_controller, affected_card, type) ){
		card_instance_t *instance2= get_card_instance(affected_card_controller, affected_card);
		instance2->untap_status &= ~3;
	}
}


void twiddle(int player, int card, int tgtnum)
{
  card_instance_t* instance = get_card_instance(player, card);
  int p = instance->targets[tgtnum].player;
  int c = instance->targets[tgtnum].card;

  load_text(0, "TWIDDLE");
  switch (DIALOG(player, card, EVENT_ACTIVATE,
				 DLG_RANDOM,
				 DLG_NO_STORAGE,
				 DLG_SMALLCARD(p, c),
				 text_lines[1]/*Tap.*/, 1,		p == AI ? 1 : 3,
				 text_lines[2]/*Untap.*/, 1,	p == AI ? 3 : 1))
	{
	  case 1:
		tap_card(p, c);
		break;

	  case 2:
		untap_card(p, c);
		break;
	}
}


void ai_modifier_twiddle(int player, int card, int tgtnum)
{
  card_instance_t* instance = get_card_instance(player, card);
  int p = instance->targets[tgtnum].player;
  int c = instance->targets[tgtnum].card;

  if (!is_what(p, c, TYPE_CREATURE)
	  && (!(get_card_data(p, c)->extra_ability & (EA_ACT_ABILITY | EA_ACT_INTERRUPT))	// No nonmana activated abilities
		  || !is_what(p, c, TYPE_CREATURE|TYPE_ARTIFACT|TYPE_LAND)))	// mono-type enchantment or planeswalker
	ai_modifier -= 24;

  if (!(p == AI) != !(is_tapped(p, c))	// AI's tapped permanent, or human's untapped
	  || (player == p && card == c))
	ai_modifier -= 96;
}


void remove_from_combat(int player, int card)
{
  card_instance_t* instance = get_card_instance(player, card);

  instance->blocking = -1;

  if (instance->state & STATE_ATTACKING)
	instance->state |= STATE_ATTACKED;

  if (instance->state & STATE_BLOCKING)
	instance->state |= STATE_BLOCKED;

  instance->state &= ~(STATE_ATTACKING | STATE_BLOCKING);
}


static int get_pt_for_creature_with_variable_pt(int player, int iid, event_t event)
{
  if (cards_data[iid].id == CARD_ID_GRIST_THE_HUNGER_TIDE)
    return 1;
  int curr = event == EVENT_POWER ? cards_data[iid].power : cards_data[iid].toughness;
  if ((curr > 0 && (curr & 0x4000)))
  {
    int characteristic = curr;
    curr &= ~0x4000;
    /* Null bindings are retained placeholder records in the imported EXE
       table. They have no characteristic-defining callback to invoke. */
    if (!cards_data[iid].code_pointer)
      return curr;

    int old_affected_card_controller = affected_card_controller;
    int old_affected_card = affected_card;
    int old_event_result = event_result;
    int old_raw_base_pt = raw_base_pt;
    int old_raw_characteristic_pt = raw_characteristic_pt;

    affected_card_controller = player;
    affected_card = -1;
    event_result = curr;
    raw_base_pt = curr;
    raw_characteristic_pt = characteristic;
    call_card_fn(cards_data[iid].code_pointer, NULL, player, -1, event);
    curr = event_result;

    affected_card_controller = old_affected_card_controller;
    affected_card = old_affected_card;
    event_result = old_event_result;
    raw_base_pt = old_raw_base_pt;
    raw_characteristic_pt = old_raw_characteristic_pt;
  }
  return curr;
}


int get_base_power(int player, int card)
{
	card_instance_t* instance = get_card_instance(player, card);
	int iid = instance->internal_card_id;
	if (iid == -1)
		iid = instance->backup_internal_card_id;
	return get_pt_for_creature_with_variable_pt(player, iid, EVENT_POWER);
}


int get_base_power_iid(int owner, int iid){
	return get_pt_for_creature_with_variable_pt(owner, iid, EVENT_POWER);
}


int get_base_toughness(int player, int card)
{
	card_instance_t* instance = get_card_instance(player, card);
	int iid = instance->internal_card_id;
	if (iid == -1)
		iid = instance->backup_internal_card_id;
	return get_pt_for_creature_with_variable_pt(player, iid, EVENT_TOUGHNESS);
}


int get_base_toughness_iid(int owner, int iid)
{
	return get_pt_for_creature_with_variable_pt(owner, iid, EVENT_TOUGHNESS);
}


void if_a_card_would_be_put_into_graveyard_from_play_exile_it_instead(int player, int card, int event, int t_player, test_definition_t* test /*optional*/)
{
	card_instance_t* aff;
	if (event == EVENT_GRAVEYARD_FROM_PLAY && in_play(player, card) && !(is_humiliated(player, card, AL_STATIC))	//replacement abilities are static abilities
		&& (affected_card_controller == t_player || t_player == ANYBODY)
		&& (aff = in_play(affected_card_controller, affected_card))
		&& aff->kill_code > 0 && aff->kill_code < KILL_EXILE
		&& (test ? new_make_test_in_play(affected_card_controller, affected_card, -1, test) : !is_token(affected_card_controller, affected_card)))
	{
		set_special_flags2(affected_card_controller, affected_card, SF2_WILL_BE_EXILED_IF_PUTTED_IN_GRAVE);
		aff->kill_code = KILL_EXILE;
	}
}


int if_a_card_would_be_put_into_graveyard_from_library_do_something_instead(int player, int card, int event, int t_player, resolve_trigger_t trigger_mode, test_definition_t* test /*optional*/)
{
  enable_xtrigger_flags |= ENABLE_XTRIGGER_REPLACE_MILL;

  if (xtrigger_condition() == XTRIGGER_REPLACE_MILL && affect_me(player, card) && reason_for_trigger_controller == player && !replace_milled
	  && (trigger_cause_controller == t_player || t_player == ANYBODY) && !(is_humiliated(player, card, AL_STATIC))
	  && (!test || new_make_test(trigger_cause_controller, deck_ptr[trigger_cause_controller][trigger_cause], -1, test)))
	{
	  if (event == EVENT_TRIGGER)
		{
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}
	  if (event == EVENT_RESOLVE_TRIGGER)
		return 1;
	}

  return 0;
}


int if_a_card_would_be_put_into_graveyard_from_anywhere_but_library_do_something_instead(int player, int card, int event, int t_player, resolve_trigger_t trigger_mode, test_definition_t* test /*optional*/)
{
  enable_xtrigger_flags |= ENABLE_XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY;

  if (xtrigger_condition() == XTRIGGER_REPLACE_CARD_TO_GY_FROM_ANYWHERE_BUT_LIBRARY && affect_me(player, card) && reason_for_trigger_controller == player
	  && !replace_milled
	  && (trigger_cause_controller == t_player || t_player == ANYBODY) && !(is_humiliated(player, card, AL_STATIC))
	  && (!test || new_make_test(trigger_cause_controller, trigger_cause, -1, test)))
	{
	  if (event == EVENT_TRIGGER)
		{
		  if (trigger_mode == RESOLVE_TRIGGER_DUH)
			trigger_mode = duh_mode(player) ? RESOLVE_TRIGGER_MANDATORY : RESOLVE_TRIGGER_OPTIONAL;

		  event_result |= trigger_mode;
		}
	  if (event == EVENT_RESOLVE_TRIGGER)
		return 1;
	}

  return 0;
}


void if_a_card_would_be_put_into_graveyard_from_anywhere_exile_it_instead(int player, int card, int event, int t_player, test_definition_t* test /*optional*/)
{
  if (if_a_card_would_be_put_into_graveyard_from_library_do_something_instead(player, card, event, t_player, RESOLVE_TRIGGER_MANDATORY, test))
	{
	  rfg_top_card_of_deck(trigger_cause_controller);
	  replace_milled = 1;
	}
  if (if_a_card_would_be_put_into_graveyard_from_anywhere_but_library_do_something_instead(player, card, event, t_player, RESOLVE_TRIGGER_MANDATORY, test))
	{
	  add_card_to_rfg(trigger_cause_controller, trigger_cause);
	  play_sound_effect(WAV_DESTROY);
	  replace_milled = 1;
	}
  if_a_card_would_be_put_into_graveyard_from_play_exile_it_instead(player, card, event, t_player, test);
}


static void prevent_all_my_damage_impl(int player, int card, event_t event, int flags)
{
  card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
  if (damage->internal_card_id == damage_card && damage->info_slot > 0 &&
      damage->damage_source_card == card && damage->damage_source_player == player)
  {
    int combat = 1;
    if (flags & DDBM_MUST_BE_COMBAT_DAMAGE)
      combat = (damage->token_status & (STATUS_COMBAT_DAMAGE | STATUS_FIRST_STRIKE_DAMAGE)) != 0;
    if ((!(flags & DDBM_MUST_DAMAGE_PLAYER) ||
         (damage->damage_target_card == -1 &&
          !check_special_flags(damage->damage_source_player, damage->damage_source_card,
                                    SF_ATTACKING_PWALKER))) &&
        (!(flags & DDBM_MUST_DAMAGE_OPPONENT) ||
         (damage->damage_target_card == -1 && damage->damage_target_player == 1 - player)) &&
        combat)
      prevent_damage(affected_card_controller, affected_card, -1);
  }
}


void prevent_all_my_damage(int player, int card, event_t event, int flags){
	if( event == EVENT_PREVENT_DAMAGE ){
		card_instance_t *source = get_card_instance(affected_card_controller, affected_card);
		if( damage_card == source->internal_card_id && source->info_slot > 0 ){
			if( source->damage_source_card == card && source->damage_source_player == player ){
				int nd = 1;
				if( (flags & DDBM_MUST_BE_COMBAT_DAMAGE) && !(source->token_status & (STATUS_COMBAT_DAMAGE|STATUS_FIRST_STRIKE_DAMAGE)) ){
					nd = 0;
				}
				if( (flags & DDBM_MUST_DAMAGE_PLAYER) &&
					(source->damage_target_card != -1 || check_special_flags(source->damage_source_player, source->damage_source_card, SF_ATTACKING_PWALKER))
				  ){
					nd = 0;
				}
				if( (flags & DDBM_MUST_DAMAGE_OPPONENT) && (source->damage_target_card != -1 || source->damage_target_player != 1-player) ){
					nd = 0;
				}
				if( nd ){
					prevent_damage(affected_card_controller, affected_card, -1);
				}
			}
		}
	}
}


static int prevent_all_damage_dealt_by_target_legacy(int player, int card, event_t event){
	card_instance_t *instance = get_card_instance(player, card);

	if( instance->damage_target_player > -1 ){
		prevent_all_my_damage(instance->damage_target_player, instance->damage_target_card, event, instance->targets[1].player);
	}

	if( event == EVENT_CLEANUP ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}


int prevent_all_damage_dealt_by_target(int player, int card, int t_player, int t_card, int ddbm_flags){
	int legacy = create_targetted_legacy_effect(player, card, &prevent_all_damage_dealt_by_target_legacy, t_player, t_card);
	get_card_instance(player, legacy)->targets[1].player = ddbm_flags;
	return legacy;
}


card_instance_t* has_activation_on_stack(int player, int card)
{
  int c;
  card_instance_t* inst;
  for (c = 0; c < active_cards_count[player]; ++c)
	if ((inst = get_card_instance(player, c))
		&& inst->internal_card_id == activation_card
		&& inst->parent_card == card && inst->parent_controller == player)
	  return inst;
  return NULL;
}


int get_card_name(int player, int card){
	int csvid = player == -1 ? cards_data[card].id : get_id(player, card);
	if( player != -1 ){
		// Special cases for cards in play
		if( cards_data[get_card_instance(player, card)->original_internal_card_id].id == CARD_ID_SAKASHIMA_THE_IMPOSTOR ){
			return CARD_ID_SAKASHIMA_THE_IMPOSTOR;
		}
		if( cards_data[get_card_instance(player, card)->original_internal_card_id].id == CARD_ID_LAZAV_DIMIR_MASTERMIND ){
			return CARD_ID_LAZAV_DIMIR_MASTERMIND;
		}
		if( get_id(player, card) == CARD_ID_DARKSTEEL_MUTATION_INSECT ){
			return cards_data[get_card_instance(player, card)->targets[1].card].id;
		}
		// Imprisoned in the Moon
		if( get_id(player, card) == CARD_ID_WASTES ){
			int iid = get_card_instance(player, card)->targets[1].card;
			return iid == -1 ? CARD_ID_WASTES : cards_data[iid].id;
		}
	}
	if( csvid == CARD_ID_FACE_DOWN_CREATURE ){ //Face-down cards have no name
		return -1;
	}
	return csvid;
}


int has_same_name(int player, int card, int player2, int card2){
	int id1 = get_card_name(player, card);
	int id2 = get_card_name(player2, card2);
	if( id1 == -1 || id2 == -1 ){
		return 0;
	}
	/*  Special case for the tokens generated by Riptide Replicator / Volrath's Laboratory ("generate_custom_token_from_subtype"):
		if the token generated has the CSVID CARD_ID_RIPTIDE_REPLICATOR_TOKEN means that there are no actual cards with the same name of
		the selected subtype, so we're using this "dummy" instead.
		To check if two of these "dummy" have the same name, we check "targets[1].card", in which the subtype is stored.
	*/
	if( id1 == CARD_ID_RIPTIDE_REPLICATOR_TOKEN && id2 == CARD_ID_RIPTIDE_REPLICATOR_TOKEN ){
		if( get_card_instance(player, card)->targets[1].card != -1 &&
			get_card_instance(player2, card2)->targets[1].card != -1 &&
			get_card_instance(player, card)->targets[1].card == get_card_instance(player2, card2)->targets[1].card )
		{
			return 1;
		}
		return 0;
	}
	if( id1 == id2 ){
		return 1;
	}
	return 0;
}


void damage_creature_and_all_the_others_with_the_same_name(int player, int card, int t_player, int t_card, int dmg){
	int id = get_card_name(t_player, t_card);
	if( id != -1 ){
		test_definition_t this_test;
		default_test_definition(&this_test, TYPE_CREATURE);
		this_test.id = id;
		new_damage_all(player, card, 2, dmg, 0, &this_test);
	}
	else{//The creature has no name, probably a face-down card
		damage_creature(t_player, t_card, dmg, player, card);
	}
}


int tutor_card_with_the_same_name(int player, int card, int who_tutors, int t_player, int tutor_from, int tutor_to, int must_tutor){
	int id = get_card_name(player, card);
	//Special hack, see: http://www.slightlymagic.net/forum/viewtopic.php?f=86&t=17522#p195229
	if( id == CARD_ID_SPLINTER_TOKEN ){
		id = CARD_ID_SPLINTER;
	}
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
	int result = new_global_tutor(who_tutors, t_player, tutor_from, tutor_to, must_tutor, AI_FIRST_FOUND, &this_test);
	return result;
}


int count_permanents_by_name(int player, type_t type, int csvid){
	int result = 0;
	if( csvid == -1 ){ //AKA a card with no name (a face-down card, maybe)
		return 0;
	}
	CYCLE_ALL_CARDS(p, c, 	{
								if( p == player || player == ANYBODY ){
									if( in_play(p, c) && is_what(p, c, type) ){
										if( get_card_name(p, c) == csvid ){
											result++;
										}
									}
								}
							}
	);
	return result;
}


int prevent_damage(int damage_player, int damage_card_index, int amount)
{
  card_instance_t *damage = get_card_instance(damage_player, damage_card_index);
  if (damage->internal_card_id != damage_card)
    return 0;
  // Also query at an activated prevention ability's resolution: restrictions
  // may have appeared during the damage-prevention response window.
  dispatch_event(damage_player, damage_card_index, EVENT_CHECK_DAMAGE_PREVENTABILITY);
  if (damage->state & STATE_CANNOT_TARGET)
    return 0;
  int prevented = amount == -1 ? damage->info_slot : MIN(amount, damage->info_slot);
  if (prevented <= 0)
    return 0;
  damage->info_slot -= prevented;
  if (damage->damage_target_card == -1 && damage->targets[4].card < 0)
    dispatch_event_with_initial_event_result(damage_player, damage_card_index, EVENT_PLAYER_DAMAGE_PREVENTED, prevented);
  return prevented;
}


static int effect_prevent_the_next_n_damage(int player, int card, event_t event)
{
  if (event == EVENT_PREVENT_DAMAGE)
  {
    card_instance_t *instance = get_card_instance(player, card);
    card_instance_t *damage = get_card_instance(affected_card_controller, affected_card);
    if (damage->internal_card_id == damage_card &&
        damage->damage_target_player == instance->targets[0].player &&
        damage->damage_target_card == instance->targets[0].card && damage->info_slot > 0 &&
        !(get_card_instance(affected_card_controller, affected_card)->state & STATE_CANNOT_TARGET))
    {
      int amount = damage->info_slot;
      if (!(instance->targets[2].player & PREVENT_INFINITE) && instance->counter_toughness < amount)
        amount = instance->counter_toughness;
      if (amount > 0)
        amount = prevent_damage(affected_card_controller, affected_card, amount);
      if (amount > 0)
      {
        if (!(instance->targets[2].player & PREVENT_INFINITE))
          instance->counter_toughness -= amount;
        if ((instance->targets[2].player & PREVENT_ADD_1_1_COUNTER) &&
            damage->damage_target_card >= 0)
          add_counters(player, card, damage->damage_target_player,
                                   damage->damage_target_card, COUNTER_P1_P1, amount);
        if (instance->targets[2].player & PREVENT_GAIN_LIFE)
          gain_life_impl(instance->targets[2].card, amount, 0);
        if ((instance->targets[2].player & PREVENT_REDIRECT) && instance->targets[1].player >= 0 &&
            (instance->targets[1].card == -1 ||
             in_play(instance->targets[1].player, instance->targets[1].card)))
          damage_creature(instance->targets[1].player, instance->targets[1].card, amount,
                          damage->damage_source_player, damage->damage_source_card);
      }
      if (instance->counter_toughness <= 0 && !(instance->targets[2].player & PREVENT_INFINITE))
        kill_card(player, card, KILL_EXILE);
      else
      {
        unsigned char *low = (unsigned char *)&instance->untap_status;
        unsigned char value = *low & 0xfc;
        value = value < 0xfc ? value + 4 : 0;
        *low = (*low & 3) | value;
      }
    }
  }
  else if (event == EVENT_SET_LEGACY_EFFECT_NAME)
  {
    card_instance_t *instance = get_card_instance(player, card);
    snprintf(set_legacy_effect_name_addr, 51, "%s (%d)",
             cards_ptr[instance->display_pic_csv_id]->name, (int)instance->counter_toughness);
  }
  if (eot_trigger(player, card, event))
    kill_card(player, card, KILL_EXILE);
  return 0;
}


void prevent_the_next_n_damage(int player, int card, int t_player, int t_card, int amount,
                                    prevent_t flags, int redir_to_player, int redir_to_card)
{
  if (amount <= 0 && !(flags & PREVENT_INFINITE))
    return;
  int beneficiary = player;
  int legacy;
  int opponent = 0;
  if (t_card != -1)
    legacy = create_targetted_legacy_effect(player, card, effect_prevent_the_next_n_damage,
                                            t_player, t_card);
  else if (player == t_player)
    legacy = create_legacy_effect(player, card, effect_prevent_the_next_n_damage);
  else
  {
    legacy = create_legacy_effect_for_opponent(player, card, effect_prevent_the_next_n_damage,
                                               -1, -1);
    player = 1 - player;
    opponent = 1;
  }
  if (legacy == -1)
    return;
  card_instance_t *instance = get_card_instance(player, legacy);
  instance->targets[0].player = t_player;
  instance->targets[0].card = t_card;
  instance->number_of_targets = 1;
  if (opponent)
    instance->state ^= STATE_OWNED_BY_OPPONENT;
  if (flags & PREVENT_REDIRECT)
  {
    if ((unsigned int)redir_to_player < 2U && (unsigned int)redir_to_card + 1U < 151U)
    {
      instance->number_of_targets = 2;
      instance->targets[1].player = redir_to_player;
      instance->targets[1].card = redir_to_card;
    }
    else
      flags &= ~PREVENT_REDIRECT;
  }
  instance->targets[2].player = flags;
  // A shield may be displayed under the protected player's control. Its
  // life-gain beneficiary remains the controller who created the effect.
  instance->targets[2].card = beneficiary;
  if (!(flags & PREVENT_INFINITE))
  {
    instance->eot_toughness = EVENT_SET_LEGACY_EFFECT_NAME;
    instance->counter_toughness = (int16_t)amount;
  }
  if (land_can_be_played & LCBP_DAMAGE_PREVENTION)
    for (int p = 0; p < 2; ++p)
      for (int c = 0; c < active_cards_count[p]; ++c)
      {
        card_instance_t *damage = in_play(p, c);
        if (damage && damage->internal_card_id == damage_card && !(damage->state & STATE_TAPPED))
        {
          dispatch_event_arbitrary_to_one_card(player, legacy, EVENT_PREVENT_DAMAGE, p, c, 1 - p,
                                               -1);
          if (instance->internal_card_id == -1)
            return;
        }
      }
}


int prevent_damage_until_eot_legacy(int player, int card, event_t event){
	// instance->targets[0] = source of damage
	// instance->targets[1].player = max amount of damage to prevent. If left to "-1", all damage did by source will be prevented until EOT.

	card_instance_t *instance= get_card_instance(player, card);

	if( event == EVENT_PREVENT_DAMAGE ){
		card_instance_t *damage= get_card_instance( affected_card_controller, affected_card);
		if( damage->internal_card_id == damage_card && damage->info_slot > 0 ){
			if( damage->damage_source_player == instance->targets[0].player && damage->damage_source_card == instance->targets[0].card ){
				if( instance->targets[1].player == -1 ){
					prevent_damage(affected_card_controller, affected_card, -1);
				}
				else{
					if( damage->info_slot > instance->targets[1].player ){
						prevent_damage(affected_card_controller, affected_card, instance->targets[1].player);
						instance->targets[1].player = 0;
					}
					else{
						instance->targets[1].player-=damage->info_slot;
						prevent_damage(affected_card_controller, affected_card, -1);
					}
				}
			}
		}
	}

	if( eot_trigger(player, card, event) ){
		kill_card(player, card, KILL_EXILE);
	}

	return 0;
}


int prevent_damage_until_eot(int player, int card, int t_player, int t_card, int max_dmg){
	// t_player, t_card must be a damage card
	prevent_damage(t_player, t_card, max_dmg);
	int legacy = -1;
	if( max_dmg == -1 || max_dmg > 0 ){
		card_instance_t *trg = get_card_instance(t_player, t_card);
		legacy = create_legacy_effect(player, card, &prevent_damage_until_eot_legacy);
		card_instance_t *leg = get_card_instance(player, legacy);
		leg->targets[0].player = trg->damage_source_player;
		leg->targets[0].card = trg->damage_source_card;
		leg->targets[1].player = max_dmg;
		leg->targets[2].card = get_id(player, card);
	}
	return legacy;
}


int ai_name_a_random_csvid(int player, int card, int t_player, type_t type, test_definition_t *test){
	const int max_rounds = 10;
	int csvid = -1;
	int rounds = 0;
	while( rounds < max_rounds ){
		int count = internal_rand(count_deck(t_player));
		if( deck_ptr[t_player][count] != -1 ){
			// Choose card based on type
			if( (type && is_what(-1, deck_ptr[t_player][count], type)) ) {
				csvid = cards_data[deck_ptr[t_player][count]].id;
				break;
			}
			// Choose card based on thest
			if( ! type && ( test && new_make_test(t_player, deck_ptr[t_player][count], -1, test) ) ) {
				csvid = cards_data[deck_ptr[t_player][count]].id;
				break;
			}
		}
		rounds++;
	}
	if( csvid == -1 ){
		csvid = CARD_ID_LIGHTNING_BOLT;
	}
	char buffer[100];
	scnprintf(buffer, 100, "Opponent named %s", cards_ptr[csvid]->name);
	do_dialog(1-player, player, card, -1, -1, buffer, 0);
	return csvid;
}


void ai_modifier_for_act_of_treason(int player, int card){
	// Generic, so it could be assigned to Instants too.
	card_instance_t *instance = get_card_instance(player, card);
	if( instance->targets[0].player > -1 ){
		if( is_what(instance->targets[0].player, instance->targets[0].card, TYPE_CREATURE) ){
			int pow = get_power(instance->targets[0].player, instance->targets[0].card);
			if( instance->targets[0].player == player ){
				int mod = -(pow*8);
				if( check_state(instance->targets[0].player, instance->targets[0].card, STATE_SUMMONSICK_NOATTACK) && current_phase < PHASE_DECLARE_ATTACKERS &&
					current_turn == player )
				{
					mod = pow*8;
				}
				if( is_tapped(instance->targets[0].player, instance->targets[0].card) && current_phase < PHASE_DECLARE_BLOCKERS &&
					current_turn == 1-player )
				{
					mod = pow*8;
				}
				ai_modifier += mod;
			}
			else{
				int mod = pow*8;
				if( (get_card_instance(instance->targets[0].player, instance->targets[0].card)->regen_status & KEYWORD_DEFENDER) &&
					check_for_special_ability(instance->targets[0].player, instance->targets[0].card, SP_KEYWORD_CANNOT_BLOCK) )
				{
					mod = -(pow*8);
				}
				ai_modifier += mod;
			}
		}
		else{
			int cmc = get_cmc(instance->targets[0].player, instance->targets[0].card);
			if( instance->targets[0].player == player ){
				ai_modifier += (is_tapped(instance->targets[0].player, instance->targets[0].card) ? (cmc * 8) : -(cmc * 8));
			}
			else{
				ai_modifier += (cmc * 8);
			}
		}
	}
}


int aot_like_spell(int player, int card, event_t event, target_definition_t *td, const char *msg, int additional_flags){

	card_instance_t *instance = get_card_instance(player, card);

	int flags = GS_CAN_TARGET | additional_flags;

	if( (event == EVENT_CAST_SPELL && affect_me(player, card)) || event == EVENT_CHANGE_TARGET ){
		generic_spell(player, card, event, flags, td, msg, 1, NULL);
		if( event == EVENT_CHANGE_TARGET )
			td->who_chooses = attacking_card_controller;
		if( spell_fizzled != 1 ){
			ai_modifier_for_act_of_treason(player, card);
		}
		return 0;
	}

	if( event == EVENT_RESOLVE_SPELL ){
		if( valid_target(td) ){
			effect_act_of_treason( player, card, instance->targets[0].player, instance->targets[0].card);
		}
		kill_card(player, card, KILL_DESTROY);
	}
	return generic_spell(player, card, event, flags, td, msg, 1, NULL);
}


void ai_modifier_for_targeted_card_drawing(int player, int card, int target_pos, int cards_to_draw){
	card_instance_t *instance = get_card_instance(player, card);
	int targeted_player = instance->targets[target_pos].player;
	int damage_from_triggers = 0;
	CYCLE_ALL_CARDS(p, c, 	{
								if( in_play(p, c) && ! (is_humiliated(p, c, AL_TRIG)) ){
									int csvid = get_id(p, c);
									switch( csvid ){
											case CARD_ID_OB_NIXILIS_REIGNITED_EMBLEM:
											{
												if( p == targeted_player ){
													damage_from_triggers += 2;
												}
												break;
											}

											case CARD_ID_PHYREXIAN_TYRANNY:
												damage_from_triggers += 2;
												break;

											case CARD_ID_SPITEFUL_VISIONS:
												damage_from_triggers++;
												break;

											case CARD_ID_UNDERWORLD_DREAMS:
											case CARD_ID_FATE_UNRAVELER:
											case CARD_ID_NEKUSAR_THE_MINDRAZER:
											{
												damage_from_triggers += (p != targeted_player ? 1 : 0);
											}
									}
								}
							}
	);
	if( targeted_player == player ){
		if( life[player] - (damage_from_triggers * cards_to_draw) < 6 ){
			ai_modifier -= 96;
		}
		else{
			int amount = get_total_available_lands(player);
			ai_modifier += (amount < 3 || amount >= 6 ? 48 : -48);
		}
	}
	if( targeted_player == 1-player ){
		if( life[player] - (damage_from_triggers * cards_to_draw) <= 0 ){
			ai_modifier += 96;
		}
		else{
			ai_modifier -= 96;
		}
	}
}


void ai_modifier_for_haste_granting_effects(int player, int card){
	card_instance_t *instance = get_card_instance( player, card );
	int mod = -48;
	if( check_state(instance->targets[0].player, instance->targets[0].card, STATE_SUMMONSICK_BOTH) ){
		mod = 0;
		if( current_turn == player && current_phase < PHASE_DECLARE_ATTACKERS ){
			mod += 48;
		}
		int iid = get_card_instance(instance->targets[0].player,  instance->targets[0].card)->internal_card_id;
		if( cards_data[iid].extra_ability & EA_ACT_ABILITY ){
			mod += 24;
		}
	}
	ai_modifier += mod;
}


static int legacy_name_with_rfg_check(int player, int card, event_t event){
	// instance->targets[1].player = owner of the exile card
	// instance->targets[1].card = internal card id of the exile card

	if( event == EVENT_SET_LEGACY_EFFECT_NAME ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->targets[1].card > -1 ){
			scnprintf(set_legacy_effect_name_addr, 51, "%s", cards_ptr[cards_data[instance->targets[1].card].id]->name);
		}
	}

	if( event == EVENT_STATIC_EFFECTS && affect_me(player, card) ){
		card_instance_t *instance = get_card_instance(player, card);
		if( instance->targets[1].card > -1 && instance->targets[1].player > -1 ){
			if( ! check_rfg(instance->targets[1].player, cards_data[instance->targets[1].card].id) ){
				kill_card(player, card, KILL_EXILE);
			}
		}
	}

	return 0;
}


int create_legacy_name_with_rfg_check(int player, int card, int owner, int iid){
	// Create a card-name legacy attached to a permanent which checks if "iid" is still in its "owner"'s exiled zone.
	// If not, the legacy will self-destruct.
	int legacy_card = create_targetted_legacy_effect(player, card, &legacy_name_with_rfg_check, player, card);
	get_card_instance(player, legacy_card)->targets[1].player = owner;
	get_card_instance(player, legacy_card)->targets[1].card = iid;
	get_card_instance(player, legacy_card)->eot_toughness = EVENT_SET_LEGACY_EFFECT_NAME;
	return legacy_card;
}


void ai_modifier_for_land_untappers(int player, int card, int target_pos){
	card_instance_t *instance = get_card_instance( player, card );
	int iid = get_card_instance(instance->targets[target_pos].player, instance->targets[target_pos].card)->internal_card_id;
	ai_modifier += (is_tapped(instance->targets[target_pos].player, instance->targets[target_pos].card) ?
					cards_ptr[cards_data[iid].id]->ai_base_value : -48);
}


static const char* has_activated_ability(int who_chooses, int player, int card, int unused_source_player, int unused_source_card)
{
  int iid = get_card_instance(player, card)->internal_card_id;
	if(	has_an_activated_ability(iid) ){
		return NULL;
	}
	return "AI helper function";
}


int select_permanent_to_disable(int player, int card, target_definition_t *td, const char *prompt, test_definition_t *test)
{
	td->allow_cancel = 0;
	td->illegal_abilities = 0;
	if( IS_AI(player) ){
		td->special = TARGET_SPECIAL_EXTRA_FUNCTION;
		td->extra = target_predicate_extra(has_activated_ability);
	}

	card_instance_t *instance = get_card_instance(player, card);

	int choice = 1;
	if( IS_AI(player) ){
		state_untargettable(player, card, 1);
	}
	if( can_target(td) ){
		choice = do_dialog(player, player, card, -1, -1, " Select a card in play\n Choose a card from a list", 0);
	}
	int csvid = 0;
	if( choice == 0 ){
		if( new_pick_target(td, prompt, 0, GS_LITERAL_PROMPT) ){
			csvid = get_card_name(instance->targets[0].player, instance->targets[0].card);
		}
	}
	else{
		if( IS_AI(player) ){
			csvid = ai_name_a_random_csvid(player, card, 1-player, 0, test);
		}
		else{
			csvid = new_card_from_list(player, 3, test);
		}
	}
	if( IS_AI(player) ){
		state_untargettable(player, card, 0);
	}
	return csvid;
}


void activated_abilities_disabler_enters_bf(int player, int card, int action){

	int csvid = get_card_instance(player, card)->info_slot;
	if( csvid > 0 ){
		create_card_name_legacy(player, card, csvid);
	}
}


int activated_abilities_disabler(int player, int card, event_t event, int action){

	if( event == EVENT_ABILITIES && ! affect_me(player, card) && ! (is_humiliated(player, card, AL_STATIC)) ){
		int csvid = get_card_instance(player, card)->info_slot;
		if( csvid > 0 ){
			if( get_id(affected_card_controller, affected_card) == get_card_instance(player, card)->info_slot ){
				action_on_card(player, card, affected_card_controller, affected_card, action);
			}
		}
	}

	return 0;
}


/* Inline helpers; existing native callers contain the expansions. */
void ai_mod_for_tap_effects(int player, int card, int target_pos){
	// Intended for permanents like Icy Manipulator or one-shot effects that could only tap target permanent

	card_instance_t *instance = get_card_instance(player, card);
	int p = instance->targets[target_pos].player;
	int c = instance->targets[target_pos].card;
	int mod = 0;
	if( is_tapped(p, c) ){
		ai_modifier -= 96;
		return;
	}
	if( current_turn == player ){
		if( is_what(p, c, TYPE_CREATURE) ){
			if( current_phase < PHASE_DECLARE_BLOCKERS ){
				int pow = get_power(p, c);
				int mul = 1;
				if( check_for_ability(p, c, KEYWORD_INFECT | KEYWORD_FIRST_STRIKE | KEYWORD_DOUBLE_STRIKE) ){
					mul++;
				}
				if( check_for_special_ability(p, c, SP_KEYWORD_DEATHTOUCH) ){
					mul++;
				}
				mod += (! check_for_special_ability(p, c, SP_KEYWORD_CANNOT_BLOCK) ? (pow * mul) : -24);
			}
			else{
				mod -= 96;
			}
		}
		int iid = get_card_instance(p, c)->internal_card_id;
		if( cards_data[iid].extra_ability & EA_ACT_ABILITY ){
			mod += (get_cmc(p, c) * 4);
		}
	}
	if( current_turn == 1-player ){
		int mul = 2;
		if( is_what(p, c, TYPE_CREATURE) ){
			int pow = get_power(p, c);
			if( current_phase < PHASE_DECLARE_ATTACKERS ){
				mul = 3;
				if( check_for_ability(p, c, KEYWORD_FLYING) ){
					mul++;
				}
				if( check_for_special_ability(p, c, SP_KEYWORD_SHADOW | SP_KEYWORD_UNBLOCKABLE) ){
					mul++;
				}
				mod += (! check_for_ability(p, c, KEYWORD_DEFENDER) ? (pow * mul) : -24);
			}
			else{
				if( check_for_ability(p, c, KEYWORD_FLYING) ){
					mul++;
				}
				mod += (! check_for_special_ability(p, c, SP_KEYWORD_CANNOT_BLOCK) ? (pow * mul) : -24);
			}
		}
		int iid = get_card_instance(p, c)->internal_card_id;
		if( cards_data[iid].extra_ability & EA_ACT_ABILITY ){
			mod += (get_cmc(p, c) * 4);
		}
	}
	ai_modifier += mod;
}

void ai_mod_for_untap_effects(int player, int card, int target_pos, int total_mana_spent){

	card_instance_t *instance = get_card_instance(player, card);
	int p = instance->targets[target_pos].player;
	int c = instance->targets[target_pos].card;
	int pow_mod = current_turn == player ? 8 : 12;
	int ab_mod = current_turn == player ? 4 : 8;
	int csvid = get_id(p, c);
	int mod = 0;
	if( ! is_tapped(p, c) ){
		mod -= 48;
	}
	if( is_what(p, c, TYPE_CREATURE) ){
		mod += (get_power(p, c) * pow_mod);
		int iid = get_card_instance(p, c)->internal_card_id;
		if( (cards_data[iid].extra_ability & EA_ACT_ABILITY) && can_use_activated_abilities(p, c) && ! is_sick(p, c) ){
			mod += ((get_cmc(p, c)-total_mana_spent) * ab_mod);
		}
	}
	else{
		if( can_use_activated_abilities(p, c) && ! is_animated_and_sick(p, c) ){
			switch( csvid ){
					case CARD_ID_TOLARIAN_ACADEMY:
					{
						mod += ((count_subtype(p, TYPE_ARTIFACT, -1) - total_mana_spent) * (ab_mod * 2));
						break;
					}
					case CARD_ID_SERRAS_SANCTUM:
					{
						mod += ((count_subtype(p, TYPE_ENCHANTMENT, -1) - total_mana_spent) * (ab_mod * 2));
						break;
					}
					case CARD_ID_GAEAS_CRADLE:
					{
						mod += ((count_subtype(p, TYPE_CREATURE, -1) - total_mana_spent) * (ab_mod * 2));
						break;
					}
					case CARD_ID_GRIM_MONOLITH:
					case CARD_ID_MANA_VAULT:
					case CARD_ID_MISHRAS_WORKSHOP:
					{
						mod += ((3 - total_mana_spent) * (ab_mod * 2));
						break;
					}
					case CARD_ID_SOL_RING:
					{
						mod += ((2 - total_mana_spent) * (ab_mod * 2));
						break;
					}
					default:
					{
						mod += ((get_cmc(p, c)-total_mana_spent)*ab_mod);
						break;
					}
			}
		}
	}
	ai_modifier += (p == player ? mod : -mod);
}

static void disable_legend_rule_impl(int t_player){
	if( t_player == HUMAN || t_player == ANYBODY )
		player_bits[HUMAN] |= PB_LEGEND_RULE_DISABLED;
	if( t_player == AI || t_player == ANYBODY )
		player_bits[AI] |= PB_LEGEND_RULE_DISABLED;
}

/* SDL host helper retained during the 2022 migration. */
int legacy_effect_custom(int player, int card, event_t event){
	card_instance_t* instance = get_card_instance(player, card);
	CardFunction handler = instance->info_slot_fn;
	return handler ? call_card_fn(handler, instance, player, card, event) : 0;
}

/* Check for another card of the requested type in this player's hand. */
int check_hand_for_type(int player, int card, type_t type)
{
  for (int c = 0; c < active_cards_count[player]; ++c)
    if (c != card && in_hand(player, c) && is_what(player, c, type))
      return 1;
  return 0;
}
