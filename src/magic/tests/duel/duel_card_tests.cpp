#include "magic/src/turn_control.h"
#include <gtest/gtest.h>
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
#include <crtdbg.h>
#include <windows.h>
#endif
#include "duel_test_api.h"
#include "subtypes.h"
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <memory>
#include <string>
#include "batch_journal.h"
#include "scry_observation.h"
#ifndef DUEL_TEST_ASSETS
#define DUEL_TEST_ASSETS "/assets"
#endif
#include "duel_case_types.h"
#include "case_archive.h"
#include "duel_cases.inc"
extern "C" int ai_opinion_of_gamestate_continued(int player, int score);
extern "C" int manalinkeh_charge_mana_for_multi_x(int player, int color, int count);
extern "C" int g_max_x_value, g_spell_fizzled;
extern "C" int duel_handle_zone_action_selection(int, int);
extern "C" int manalinkeh_get_rules_engine_infos(int);
extern "C" int manalinkeh_zone_action_available(int, int, int);
extern "C" int manalinkeh_prepare_zone_action(int, int, int);
extern "C" void manalinkeh_release_zone_action(int, int);
extern "C" int activate(int, int, int);
extern "C" void duel_debug_add_mana_for_card(int, int);
extern "C" void format_duel_mulligan_status(char*, int, const char*, int);
extern "C" int deck[500], g_duel_mode_flags, g_duel_creature_type;
extern "C" int manalinkeh_get_internal_card_id_from_csv_id(int);
extern "C" int manalinkeh_wish_collection_slot(int);
extern "C" char g_ui_message_buffer[3000];
extern "C" int manalinkeh_create_may_play_card_from_exile_effect(int, int, int, int, int);
extern "C" int manalinkeh_get_storm_count(void);
extern "C" int manalinkeh_put_into_play(int, int);
extern "C" int manalinkeh_reveal_top_cards_of_library(int player, int count);
extern "C" int manalinkeh_select_one_and_put_the_rest_on_bottom(int chooser, int owner, int count);
extern "C" void manalinkeh_shuffle_for_exe(int, int), manalinkeh_shuffle(int);
extern "C" void manalinkeh_backup_data_for_ai_0(void), manalinkeh_restore_data_for_ai_0(void);
extern "C" void manalinkeh_backup_data_for_ai(void), manalinkeh_restore_data_for_ai(void);
extern "C" int g_duel_ai_mode_state, g_ai_speculation_depth;
extern "C" int g_current_phase;
extern "C" int tapped_for_mana_color;
extern "C" int graveyard_source[2][500];
extern "C" int entered_graveyard_this_turn(int player, int position);
extern "C" int manalinkeh_find_in_owners_graveyard(int, int, int*, int*);
extern "C" int manalinkeh_turn_card_in_grave_face_down(int, int);
extern "C" void manalinkeh_turn_card_in_grave_face_up(int, int, int);
extern "C" int manalinkeh_create_legacy_effect(int, int, int (*)(int, int, int));
extern "C" int manalinkeh_dispatch_event_to_single_card(int, int, int, int, int);
extern "C" int dispatch_event(int, int, int);
extern "C" int g_affected_card_controller, g_affected_card;
extern "C" int manalinkeh_has_subtype(int, int, subtype_t), manalinkeh_is_basic_land(int, int);
using Refs = std::map<std::string,DuelTestRef>; static bool conditional_step(const Step&,DuelTestRef); static void exercise_selected_neutral_dispatch();
static std::vector<int> library_state(int player) {
  std::vector<int> result;
  for(int i=0;i<duel_test_zone_count(player,DUEL_ZONE_LIBRARY);++i)
    result.push_back(duel_test_zone_csvid(player,DUEL_ZONE_LIBRARY,i));
  return result;
}
static std::string observable_state() {
  std::ostringstream out;
  out<<"{\"stack\":"<<duel_test_stack_size()<<",\"players\":[";
  for(int p=0;p<2;++p) {
    if(p)out<<',';
    out<<"{\"life\":"<<duel_test_life(p)<<",\"energy\":"<<duel_test_energy(p)<<",\"poison\":"<<duel_test_poison(p)<<",\"mana\":[";
    for(int color=0;color<6;++color){if(color)out<<',';out<<duel_test_mana(p,color);}
    out<<"],\"zones\":[";
    for(int zone=0;zone<5;++zone){if(zone)out<<',';out<<'[';for(int n=0;n<duel_test_zone_count(p,zone);++n){if(n)out<<',';out<<duel_test_zone_csvid(p,zone,n);}out<<']';}
    out<<"],\"permanents\":[";
    bool comma=false;
    for(int n=0;n<150;++n){auto c=duel_test_inspect({p,n});if(!c.in_play)continue;if(comma)out<<',';comma=true;out<<'['<<n<<','<<c.csvid<<','<<c.power<<','<<c.toughness<<','<<c.tapped<<','<<c.sick<<','<<c.attacking<<','<<c.damage<<','<<c.plus1_counters<<','<<c.minus1_counters<<']';}
    out<<"]}";
  }
  out<<"]}";
  return out.str();
}
static void add_cards(Refs &refs,const Setup *cards,int count) {
  for(int i=0;i<count;++i) refs[cards[i].ref]=duel_test_add(cards[i].player,cards[i].zone,cards[i].csvid,cards[i].state);
}
static void load_fixture(Refs &refs,const char *name,unsigned seed) {
  duel_test_reset(seed);
  for(const auto &f:fixtures) if(!std::strcmp(f.name,name)) {
    duel_test_set_turn(f.turn,f.combat);
    for(int p=0;p<2;++p) { duel_test_set_life(p,f.life[p]); for(int c=0;c<6;++c)duel_test_set_mana(p,c,f.mana[p][c]); }
    add_cards(refs,f.cards,f.count); return;
  }
  FAIL()<<"Unknown fixture "<<name;
}
static int property(const DuelTestCard &c,const char *name) {
#define PROPERTY(n) if(!std::strcmp(name,#n)) return c.n
  PROPERTY(csvid); PROPERTY(power); PROPERTY(toughness); PROPERTY(tapped); PROPERTY(sick);
  PROPERTY(attacking); PROPERTY(in_play); PROPERTY(in_hand); PROPERTY(damage);
  PROPERTY(blocking_count); PROPERTY(blocked);
  PROPERTY(plus1_counters); PROPERTY(minus1_counters);
#undef PROPERTY
  ADD_FAILURE()<<"Unknown observation "<<name; return -99999;
}
class BehaviorTest:public testing::Test {
 CaseArchive *archive;
 const CaseArchive::Entry *entry; const Case *direct=nullptr;
 public:
 BehaviorTest(CaseArchive *a,const CaseArchive::Entry *e):archive(a),entry(e){} explicit BehaviorTest(const Case *s):archive(nullptr),entry(nullptr),direct(s){}
 void TestBody() override {
  auto loaded=archive ? archive->load(*entry) : CaseArchive::Loaded{};
  const Case *spec=direct ? direct : &loaded.spec;
  std::cerr<<"CASE: "<<spec->name<<" CARD: "<<spec->card<<" ORACLE: "<<spec->oracle_id<<" FIXTURE: "<<spec->fixture<<" SEED: "<<spec->seed<<"\n";
  SCOPED_TRACE(std::string(spec->card)+" Oracle "+spec->oracle_id+" "+spec->oracle_text);
  Refs refs; load_fixture(refs,spec->fixture,spec->seed); add_cards(refs,spec->cards,spec->count); duel_test_prepare_fixture();
  // Keep the resulting board visible even if a fatal prerequisite assertion
  // stops a case before its dependent actions can queue invalid choices.
  struct ObservationOnExit {
    ~ObservationOnExit() { std::cout<<"OBSERVATION: "<<observable_state()<<'\n'; }
  } observation_on_exit;
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(nullptr,duel_test_free_snapshot);
  Refs saved_refs;
  std::string recorded_state;
  std::map<int,std::vector<int>> recorded_libraries;
  for(int i=0;i<spec->step_count;++i) {
    const auto &s=spec->steps[i];
    if(std::getenv("DUEL_TEST_TRACE"))std::cerr<<"STEP "<<i<<' '<<s.op<<' '<<s.ref<<'\n';
    SCOPED_TRACE(std::string("step ")+std::to_string(i)+" "+s.op+" "+s.ref);
    auto ref = refs.count(s.ref) ? refs.at(s.ref) : DuelTestRef{-1,-1};
    const std::string op=s.op;
    if(conditional_step(s,ref)){} else if(op=="choose_target")duel_test_decision(DUEL_CHOICE_TARGET,s.player,ref.player,ref.card);
    else if(op=="choose_target_card")duel_test_target_csvid_decision(s.player,s.index,s.value);
    else if(op=="record_library")recorded_libraries[s.player]=library_state(s.player);
    else if(op=="assert_scry_result") {
      ASSERT_TRUE(recorded_libraries.count(s.player));
      EXPECT_TRUE(valid_scry_result(recorded_libraries.at(s.player),library_state(s.player),s.value));
    }
    else if(op=="choose_optional_zone")duel_test_decision(DUEL_CHOICE_ZONE,s.player,-5,s.value);
    else if(op=="assert_forced_zone_choices")EXPECT_EQ(duel_test_forced_zone_choices(),s.value);
    else if(op=="choose_damage_target")duel_test_damage_decision(s.player,ref);
    else if(op=="choose_damage_player")duel_test_damage_decision(s.player,DuelTestRef{s.value,-1});
    else if(op=="choose_cancel_target")duel_test_decision(DUEL_CHOICE_TARGET,s.player,-1,-1);
    else if(op=="choose_done_target")duel_test_decision(DUEL_CHOICE_TARGET,s.player,-1,-2);
    else if(op=="assert_offered_count")EXPECT_EQ(duel_test_offered_count(),s.value);
    else if(op=="assert_offered_selection_required")EXPECT_EQ(duel_test_offered_selection_required(),s.value);
    else if(op=="observe_search_filters")duel_host_observe_zone_legality(s.value);
    else if(op=="present_ai_dialogs")duel_host_present_ai_dialogs(s.value);
    else if(op=="assert_offered_legal_card") {
      bool found=false;
      for(int c=0;c<duel_test_offered_count();++c) if(duel_test_offered_csvid(c)==s.index) {
        found=true;
        EXPECT_EQ(duel_test_offered_legal(c),s.value);
      }
      EXPECT_TRUE(found)<<"Card "<<s.index<<" missing from offered search zone";
    }
    else if(op=="assert_offered_card") {
      ASSERT_LT(s.index,duel_test_offered_count());
      EXPECT_EQ(duel_test_offered_csvid(s.index),s.value);
    }
    else if(op=="choose_player")duel_test_decision(DUEL_CHOICE_TARGET,s.player,s.value,-1);
    else if(op=="choose_zone")duel_test_decision(DUEL_CHOICE_ZONE,s.player,s.value,-1);
    else if(op=="choose_zone_card")duel_test_decision(DUEL_CHOICE_ZONE,s.player,-3,s.value);
    else if(op=="choose_exiled_card_or_notice")duel_test_exiled_card_or_notice_decision(s.player,s.value,s.property,s.other);
    else if(op=="choose_dialog")duel_test_decision(DUEL_CHOICE_DIALOG,s.player,s.value,-1);
    else if(op=="choose_payment")duel_test_decision(DUEL_CHOICE_DIALOG,s.player,-4,s.value);
    else if(op=="choose_number")duel_test_decision(DUEL_CHOICE_NUMBER,s.player,s.value,-1);
    else if(op=="choose_x")duel_test_decision(DUEL_CHOICE_X,s.player,s.value,-1);
    else if(op=="choose_card_name")duel_test_decision(DUEL_CHOICE_CARD_NAME,s.player,s.value,-1);
    else if(op=="choose_color")duel_test_decision(DUEL_CHOICE_COLOR,s.player,s.value,-1);
    else if(op=="choose_mana")duel_test_decision(DUEL_CHOICE_MANA,s.player,-3,s.color);
    else if(op=="choose_cancel_mana")duel_test_decision(DUEL_CHOICE_MANA,s.player,-2,-1);
    else if(op=="choose_priority"){if(ref.player>=0 && ref.card>=0)duel_test_priority_decision(ref);else duel_test_decision(DUEL_CHOICE_PRIORITY,s.player,s.value,-1);}
    else if(op=="choose_linked_regeneration")duel_test_linked_regeneration_decision(ref,s.player,s.index,s.value);
    else if(op=="choose_regeneration")duel_test_regeneration_decision(ref);
    else if(op=="choose_trigger")duel_test_decision(DUEL_CHOICE_PRIORITY,s.player,-3,duel_test_inspect(ref).csvid);
    else if(op=="choose_trigger_source")duel_test_source_trigger_decision(s.player,ref);
    else if(op=="choose_optional_target")duel_test_optional_target_decision(s.player,ref);
    else if(op=="assert_forced_target_choices")EXPECT_EQ(duel_test_forced_target_choices(),s.value);
    else if(op=="choose_activation_mode")duel_test_activation_mode_decision(s.player,ref,s.property,s.color,s.value);
    else if(op=="choose_mode_payment")duel_test_activation_mode_payment(s.player,static_cast<unsigned>(s.value));
    else if(op=="require_activation_mode")ASSERT_EQ(duel_test_finish_activation_mode(),s.value);
    else if(op=="can_activate")EXPECT_EQ(!!duel_test_can_activate(ref),s.value);
    else if(op=="require_can_activate")ASSERT_EQ(!!duel_test_can_activate(ref),s.value);
    else if(op=="can_play_exiled" || op=="play_exiled") {
      const int owner = s.zone == 0 ? s.player : s.zone - 1;
      const int result = op=="can_play_exiled" ? duel_test_can_play_exiled(s.player,owner,s.index)
                                             : duel_test_play_exiled(s.player,owner,s.index);
      EXPECT_EQ(!!result,s.value);
    }
    else if(op=="activate")EXPECT_EQ(!!duel_test_activate(ref),s.value);
    else if(op=="can_activate_hand")EXPECT_EQ(!!duel_test_can_activate_hand(ref),s.value);
    else if(op=="require_can_activate_hand")ASSERT_EQ(!!duel_test_can_activate_hand(ref),s.value);
    else if(op=="activate_hand")ASSERT_EQ(!!duel_test_activate_hand(ref),s.value);
    else if(op=="can_activate_graveyard")EXPECT_EQ(!!duel_test_can_activate_graveyard(ref),s.value);
    else if(op=="require_can_activate_graveyard")ASSERT_EQ(!!duel_test_can_activate_graveyard(ref),s.value);
    else if(op=="activate_graveyard")ASSERT_EQ(duel_test_activate_graveyard(ref),s.value);
    else if(op=="prepare_graveyard_abilities")duel_test_prepare_graveyard_abilities();
    else if(op=="can_cast_graveyard")EXPECT_EQ(!!duel_test_can_cast_graveyard(ref),s.value);
    else if(op=="require_can_cast_graveyard")ASSERT_EQ(!!duel_test_can_cast_graveyard(ref),s.value);
    else if(op=="cast_graveyard")EXPECT_EQ(!!duel_test_cast_graveyard(ref),s.value);
    else if(op=="assert_unused_choices")EXPECT_EQ(duel_test_finish_choice_plan(),s.value);
    else if(op=="can_cast")EXPECT_EQ(!!duel_test_can_cast(ref),s.value);
    else if(op=="require_can_cast")ASSERT_EQ(!!duel_test_can_cast(ref),s.value);
    else if(op=="can_target_creature")EXPECT_EQ(!!duel_test_can_target_creature(ref,refs.at(s.other)),s.value);
    else if(op=="probe_activation_target") {
      int legal=duel_test_probe_activation_target(ref,refs.at(s.other),s.index);
      ASSERT_GE(legal,0)<<"Activation target definition absent or ambiguous";
      ASSERT_EQ(legal,s.value);
    }
    else if(op=="cast")EXPECT_EQ(!!duel_test_cast(ref),s.value);
    else if(op=="play_land")EXPECT_EQ(!!duel_test_play_land(ref),s.value);
    else if(op=="can_cast_response")EXPECT_EQ(!!duel_test_can_cast_response(ref),s.value);
    else if(op=="cast_response")EXPECT_EQ(!!duel_test_cast_response(ref),s.value);
    else if(op=="activate_response")EXPECT_EQ(!!duel_test_activate_response(ref),s.value);
    else if(op=="announce_spell")EXPECT_TRUE(duel_test_announce_spell(ref));
    else if(op=="reset_death_history")duel_test_reset_death_history();
    else if(op=="discard_policy")duel_test_set_discard_policy(s.value);
    else if(op=="assert_discard_choices")EXPECT_EQ(duel_test_discard_choice_count(),s.value);
    else if(op=="refresh")duel_test_refresh();
    else if(op=="resolve")duel_test_resolve();
    else if(op=="resolve_duel_result") {
      const int result=duel_test_resolve_duel_result();
      EXPECT_EQ(result,s.value);
      if(result!=-1) break;
    }
    else if(op=="resolve_response")duel_test_resolve_response();
    else if(op=="assert_spell_target_count")EXPECT_EQ(duel_test_spell_target_count(ref),s.value);
    else if(op=="require_spell_target_count")ASSERT_EQ(duel_test_spell_target_count(ref),s.value);
    else if(op=="cleanup")duel_test_cleanup();
    else if(op=="remove_from_combat")duel_test_remove_from_combat(ref);
    else if(op=="destroy")duel_test_destroy(ref);
    else if(op=="attack")EXPECT_EQ(!!duel_test_attack(ref),s.value);
    else if(op=="attack_with_tax")EXPECT_EQ(duel_test_attack_with_tax(ref),s.value);
    else if(op=="begin_attackers")duel_test_begin_attackers();
    else if(op=="begin_required_attackers")duel_test_begin_required_attackers();
    else if(op=="can_finish_attackers")EXPECT_EQ(duel_test_can_finish_attackers(),s.value);
    else if(op=="finish_attackers")duel_test_finish_attackers();
    else if(op=="begin_blockers")duel_test_begin_blockers();
    else if(op=="block")EXPECT_EQ(!!duel_test_block(ref,refs.at(s.other)),s.value);
    else if(op=="combat_damage")duel_test_combat_damage();
    else if(op=="end_combat")duel_test_end_combat();
    else if(op=="end_combat_step")EXPECT_EQ(duel_test_end_combat_step(),s.value);
    else if(op=="advance_combat")duel_test_advance_combat();
    else if(op=="turn")duel_test_set_turn(s.player,s.value);
    else if(op=="advance_turn")duel_test_advance_turn();
    else if(op=="advance_scheduled_turn")EXPECT_EQ(duel_test_advance_scheduled_turn(),s.value);
    else if(op=="untap_step")ASSERT_TRUE(duel_test_untap_step(s.player));
    else if(op=="upkeep_step")ASSERT_TRUE(duel_test_upkeep_step(s.player));
    else if(op=="draw_step")ASSERT_TRUE(duel_test_draw_step(s.player));
    else if(op=="set_mana")duel_test_set_mana(s.player,s.color,s.value);
    else if(op=="set_life")duel_test_set_life(s.player,s.value);
    else if(op=="set_budget")duel_test_set_budget(s.value);
    else if(op=="assert_card_name")EXPECT_STREQ(duel_test_card_name(ref),spec->card);
    else if(op=="assert_payment_source")EXPECT_NE(std::string(duel_test_payment_prompt()).find(spec->card),std::string::npos);
    else if(op=="assert_card") {
      if (!std::strcmp(s.property,"color")) {
        EXPECT_EQ(duel_test_color(ref),s.value);
      } else {
        EXPECT_EQ(property(duel_test_inspect(ref),s.property),s.value);
      }
    }
    else if(op=="assert_counter")EXPECT_EQ(duel_test_counter(ref,s.property),s.value);
    else if(op=="require_card")ASSERT_EQ(property(duel_test_inspect(ref),s.property),s.value);
    else if(op=="assert_zone")EXPECT_EQ(duel_test_zone_count(s.player,s.zone),s.value);
    else if(op=="assert_shuffle_count")EXPECT_EQ(duel_test_shuffle_count(s.player),s.value);
    else if(op=="assert_zone_card")EXPECT_EQ(duel_test_zone_csvid(s.player,s.zone,s.index),s.value);
    else if(op=="assert_zone_contains") {
      bool found=false; for(int n=0;n<duel_test_zone_count(s.player,s.zone);++n) if(duel_test_zone_csvid(s.player,s.zone,n)==s.value)found=true;
      EXPECT_TRUE(found)<<"Missing CSVID "<<s.value;
    }
    else if(op=="assert_zone_multiplicity" || op=="assert_zone_multiplicity_max") {
      int count=0;
      for(int n=0;n<duel_test_zone_count(s.player,s.zone);++n)
        count+=duel_test_zone_csvid(s.player,s.zone,n)==s.index;
      if(op=="assert_zone_multiplicity_max") { EXPECT_LE(count,s.value)<<"Zone "<<s.zone<<" CSVID "<<s.index; }
      else { EXPECT_EQ(count,s.value)<<"Zone "<<s.zone<<" CSVID "<<s.index; }
    }
    else if(op=="assert_zone_state") {
      DuelTestRef r=duel_test_permanent_at(s.player,s.index);
      ASSERT_GE(r.card,0); EXPECT_EQ(property(duel_test_inspect(r),s.property),s.value);
    }
    else if(op=="assert_matching_permanents") {
      int matches=0;
      for(int index=0;index<duel_test_zone_count(s.player,DUEL_ZONE_BATTLEFIELD);++index) {
        auto candidate=duel_test_permanent_at(s.player,index);
        auto card=duel_test_inspect(candidate);
        if(card.csvid!=s.index)continue;
        ++matches;
        const bool token_property=std::string(s.property)=="color" || std::string(s.property)=="artifact" ||
          std::string(s.property)=="token" || std::string(s.property).rfind("subtype_",0)==0;
        EXPECT_EQ(token_property?duel_test_token_characteristic(candidate,s.property):property(card,s.property),s.value);
      }
      ASSERT_GT(matches,0)<<"No matching permanent for CSVID "<<s.index;
    }
    else if(op=="bind_permanent_copy" || op=="bind_hand_copy") {
      const int zone=op=="bind_hand_copy"?DUEL_ZONE_HAND:DUEL_ZONE_BATTLEFIELD;
      auto at=op=="bind_hand_copy"?duel_test_hand_at:duel_test_permanent_at;
      DuelTestRef selected={s.player,-1};int ordinal=0;
      for(int index=0;index<duel_test_zone_count(s.player,zone);++index) {
        auto candidate=at(s.player,index);
        if(duel_test_inspect(candidate).csvid==s.value && ordinal++==s.index)selected=candidate;
      }
      ASSERT_GE(selected.card,0)<<"Missing copy "<<s.index<<" of CSVID "<<s.value<<" in zone "<<zone;
      refs[s.ref]=selected;
    }
    else if(op=="bind_permanent" || op=="bind_hand") {
      int zone=op=="bind_hand"?DUEL_ZONE_HAND:DUEL_ZONE_BATTLEFIELD;
      auto at=op=="bind_hand"?duel_test_hand_at:duel_test_permanent_at;
      DuelTestRef r={s.player,-1}; int matches=0;
      if(s.index>=0) {
        r=at(s.player,s.index);
        matches=r.card>=0 && duel_test_inspect(r).csvid==s.value;
      } else {
        for(int index=0;index<duel_test_zone_count(s.player,zone);++index) {
          auto candidate=at(s.player,index);
          if(duel_test_inspect(candidate).csvid==s.value) { r=candidate; ++matches; }
        }
      }
      EXPECT_EQ(matches,1)<<"Expected one matching "<<(op=="bind_hand"?"hand card":"permanent")<<" for CSVID "<<s.value;
      if(matches!=1) { duel_test_dump(); break; }
      refs[s.ref]=r;
    }
    else if(op=="bind_internal_effect") { auto effect=duel_test_internal_effect(s.player,s.value); ASSERT_GE(effect.card,0)<<"Missing native internal effect "<<s.value; refs[s.ref]=effect; }
    else if(op=="assert_hand_graveyard_total") {
      int count=0;
      for(int zone:{DUEL_ZONE_HAND,DUEL_ZONE_GRAVEYARD})
        for(int n=0;n<duel_test_zone_count(s.player,zone);++n)
          count+=duel_test_zone_csvid(s.player,zone,n)==s.index;
      EXPECT_EQ(count,s.value)<<"CSVID "<<s.index;
    }
    else if(op=="record_state")recorded_state=observable_state();
    else if(op=="assert_recorded_state") { ASSERT_FALSE(recorded_state.empty()); EXPECT_EQ(observable_state(),recorded_state); }
    else if(op=="set_card_available")duel_test_set_card_available(s.index,s.value);
    else if(op=="assert_card_available")EXPECT_EQ(duel_test_card_available(s.index),s.value);
    else if(op=="assert_mana")EXPECT_EQ(duel_test_mana(s.player,s.color),s.value);
    else if(op=="assert_mana_at_most")EXPECT_LE(duel_test_mana(s.player,s.color),s.value);
    else if(op=="assert_mana_total") {
      int total=0;for(int color=0;color<6;++color)total+=duel_test_mana(s.player,color);
      EXPECT_EQ(total,s.value);
    }
    else if(op=="assert_life")EXPECT_EQ(duel_test_life(s.player),s.value);
    else if(op=="assert_poison")EXPECT_EQ(duel_test_poison(s.player),s.value);
    else if(op=="assert_energy")EXPECT_EQ(duel_test_energy(s.player),s.value);
    else if(op=="assert_stack")EXPECT_EQ(duel_test_stack_size(),s.value);
    else if(op=="assert_targets_consumed")EXPECT_EQ(duel_test_finish_target_plan(),0)<<"Unconsumed planned targets";
    else if(op=="assert_choices_consumed")EXPECT_EQ(duel_test_finish_choice_plan(),0)<<"Unconsumed planned choices";
    else if(op=="capture") { saved.reset(duel_test_capture()); saved_refs=refs; }
    else if(op=="restore") { ASSERT_NE(saved.get(),nullptr); duel_test_restore(saved.get()); refs=saved_refs; }
    else if(op=="ai_roundtrip")duel_test_ai_roundtrip();
    else if(op=="ai_turns")duel_test_ai_turns(s.value);
    else if(op=="choose_mana_source")duel_test_decision(DUEL_CHOICE_MANA,ref.player,ref.card,-1);
    else if(op=="can_activate_granted_mana")EXPECT_EQ(!!duel_test_can_activate_granted_mana(ref,refs.at(s.other)),s.value);
    else if(op=="activate_granted_mana")EXPECT_EQ(!!duel_test_activate_granted_mana(ref,refs.at(s.other)),s.value);
    else if(op=="can_activate_granted_legacy")EXPECT_EQ(!!duel_test_can_activate_granted_legacy(ref,s.index),s.value);
    else if(op=="activate_granted_legacy")EXPECT_EQ(!!duel_test_activate_granted_legacy(ref,s.index),s.value);
    else if(op=="can_activate_linked_legacy")EXPECT_EQ(!!duel_test_can_activate_linked_legacy(ref,s.player,s.index),s.value);
    else if(op=="activate_linked_legacy")EXPECT_EQ(!!duel_test_activate_linked_legacy(ref,s.player,s.index),s.value);
    else FAIL()<<"Unimplemented action "<<op;
    duel_test_check_invariants();
    if(HasFailure())duel_test_dump();
  }
  duel_test_finish_decisions();
 }
};
TEST(DuelExit, LichProtectsZeroLifeOnlyWhileInPlay) {
  for (int player : {0, 1}) {
    SCOPED_TRACE(player);
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto lich = duel_test_add(player, DUEL_ZONE_HAND, 141, 0);
    auto disperse = duel_test_add(1-player, DUEL_ZONE_HAND, 9344, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(player, 0);
    for (int seat = 0; seat < 2; ++seat)
      for (int color = 0; color < 6; ++color)
        duel_test_set_mana(seat, color, 0);
    duel_test_set_mana(player, 1, 4);
    ASSERT_TRUE(duel_test_cast(lich));
    duel_test_resolve();
    ASSERT_EQ(duel_test_life(player), 0);
    ASSERT_EQ(duel_test_advance_scheduled_turn(), 1-player);
    EXPECT_EQ(duel_test_life(player), 0);
    duel_test_set_mana(1-player, 0, 1);
    duel_test_set_mana(1-player, 2, 1);
    duel_test_decision(DUEL_CHOICE_TARGET, 1-player, lich.player, lich.card);
    ASSERT_TRUE(duel_test_cast(disperse));
    EXPECT_EQ(duel_test_resolve_duel_result(), -1);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_zone_count(player, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_advance_scheduled_turn(), -1);
  }
}

TEST(DuelExit, ObservesBothLosingSeatsFromLichDeparture) {
  for(int player:{0,1}) {
    SCOPED_TRACE(player);
    Refs refs;
    load_fixture(refs,"empty_main",123);
    duel_test_set_turn(player,0);
    auto lich=duel_test_add(player,DUEL_ZONE_BATTLEFIELD,141,0);
    auto disenchant=duel_test_add(player,DUEL_ZONE_HAND,64,0);
    duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(player,color,color==0 || color==5 ? 1 : 0);
    EXPECT_EQ(duel_test_resolve_duel_result(),-1);
    duel_test_decision(DUEL_CHOICE_TARGET,player,lich.player,lich.card);
    ASSERT_TRUE(duel_test_cast(disenchant));
    EXPECT_EQ(duel_test_resolve_duel_result(),player);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ScryObservation, AcceptsTopBottomAndReorderingOfInspectedCards) {
  const std::vector<int> before={1,2,3,4,5};
  EXPECT_TRUE(valid_scry_result(before,{1,2,3,4,5},2));
  EXPECT_TRUE(valid_scry_result(before,{2,3,4,5,1},2));
  EXPECT_TRUE(valid_scry_result(before,{2,1,3,4,5},2));
  EXPECT_TRUE(valid_scry_result(before,{3,4,5,2,1},2));
}
TEST(ScryObservation, RejectsChangesToUninspectedCardsOrTheirOrder) {
  const std::vector<int> before={1,2,3,4,5};
  EXPECT_FALSE(valid_scry_result(before,{1,2,4,3,5},2));
  EXPECT_FALSE(valid_scry_result(before,{1,2,3,4,6},2));
  EXPECT_FALSE(valid_scry_result(before,{1,2,3,4},2));
}
TEST(ScryObservation, PreservesMultiplicityWithDuplicateInspectedCards) {
  EXPECT_TRUE(valid_scry_result({1,1,2,3},{2,3,1,1},2));
  EXPECT_FALSE(valid_scry_result({1,1,2,3},{1,2,3,3},2));
}
TEST(ScryObservation, HandlesShortEmptyAndZeroInspectionLibraries) {
  EXPECT_TRUE(valid_scry_result({}, {},3));
  EXPECT_TRUE(valid_scry_result({1},{1},3));
  EXPECT_TRUE(valid_scry_result({1,2},{1,2},0));
  EXPECT_FALSE(valid_scry_result({1,2},{2,1},0));
  EXPECT_FALSE(valid_scry_result({1},{1},-1));
}
TEST(HandExchangeInput, OfferedIdentityPoliciesAndCountsSurvivePendingAndResolvedSnapshots) {
  for(int policy:{1,2}) {
    Refs refs; load_fixture(refs,"stocked_zones",123);
    auto source=duel_test_add(0,DUEL_ZONE_HAND,1439,0); // Careful Study.
    duel_test_prepare_fixture(); duel_test_set_discard_policy(policy);
    ASSERT_TRUE(duel_test_cast(source));
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> pending(duel_test_capture(),duel_test_free_snapshot);
    duel_test_resolve(); ASSERT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_discard_choice_count(),2);
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_HAND),4);
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_GRAVEYARD),7);
    int forest=0,growth=0,plains=0;
    for(int c=0;c<duel_test_zone_count(0,DUEL_ZONE_HAND);++c) {
      int id=duel_test_zone_csvid(0,DUEL_ZONE_HAND,c);forest+=id==91;growth+=id==97;plains+=id==188;
    }
    EXPECT_EQ(forest,policy==1?0:1); EXPECT_EQ(growth,policy==1?0:1); EXPECT_EQ(plains,policy==1?2:0);
    auto result=observable_state();
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> resolved(duel_test_capture(),duel_test_free_snapshot);
    duel_test_set_discard_policy(0); EXPECT_EQ(duel_test_discard_choice_count(),0);
    duel_test_restore(resolved.get()); EXPECT_EQ(duel_test_discard_choice_count(),2);
    duel_test_set_discard_policy(3-policy);
    duel_test_ai_roundtrip(); duel_test_restore(pending.get());
    EXPECT_EQ(duel_test_discard_choice_count(),0);
    duel_test_resolve(); ASSERT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_discard_choice_count(),2); EXPECT_EQ(observable_state(),result);
  }
}
TEST(HandExchangeInput, DiscardPolicyLeavesOtherZoneSelectorsAndTheirExplicitChoicesIntact) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,1124,0); // Rampant Growth.
  duel_test_prepare_fixture(); duel_test_set_discard_policy(2);
  ASSERT_TRUE(duel_test_cast(source));
  duel_test_decision(DUEL_CHOICE_ZONE,0,-3,91);
  duel_test_resolve();
  EXPECT_EQ(duel_test_finish_choice_plan(),0); EXPECT_EQ(duel_test_discard_choice_count(),0);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),6);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_BATTLEFIELD),1);
}
TEST(HandExchangeInput, ExplicitAiModeInputIsOptInAndSurvivesSnapshots) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto source=duel_test_add(1,DUEL_ZONE_BATTLEFIELD,16106,DUEL_STATE_UNTAPPED); // Geier Reach Sanitarium.
  duel_test_prepare_fixture();
  EXPECT_FALSE(duel_host_presenting_ai_dialogs());
  duel_host_present_ai_dialogs(1);
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
  duel_host_present_ai_dialogs(0); duel_test_ai_roundtrip();
  duel_test_restore(ready.get()); EXPECT_TRUE(duel_host_presenting_ai_dialogs());
  duel_host_set_ai_choices(1); EXPECT_FALSE(duel_host_presenting_ai_dialogs());
  duel_host_set_ai_choices(0);
  auto activate_mode=[&](int mode) {
    duel_test_decision(DUEL_CHOICE_DIALOG,1,mode,-1);
    EXPECT_TRUE(duel_test_activate(source));
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  };
  activate_mode(0); EXPECT_EQ(duel_test_stack_size(),0);
  EXPECT_EQ(duel_test_mana(1,0),11);
  duel_test_restore(ready.get()); activate_mode(1);
  EXPECT_EQ(duel_test_stack_size(),1); EXPECT_EQ(duel_test_mana(1,0),8);
  duel_test_set_discard_policy(1); duel_test_resolve();
  EXPECT_EQ(duel_test_finish_choice_plan(),0);
  for(int p:{0,1}) {
    EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_HAND),4);
    EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_LIBRARY),6);
    EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_GRAVEYARD),5);
  }
  duel_test_restore(ready.get());
  for(int color=0;color<6;++color)duel_test_set_mana(1,color,color==0?1:0);
  duel_test_decision(DUEL_CHOICE_DIALOG,1,1,-1);
  EXPECT_FALSE(duel_test_activate(source));
  EXPECT_EQ(duel_test_finish_choice_plan(),0);
  EXPECT_EQ(duel_test_stack_size(),0); EXPECT_EQ(duel_test_mana(1,0),1);
  EXPECT_FALSE(duel_test_inspect(source).tapped);
}
TEST(RestrictedMana, WorkshopAndReservoirCannotPayForIcyManipulator) {
  for (int source_id : {510, 11315}) {
    SCOPED_TRACE(source_id);
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto source = duel_test_add(0, DUEL_ZONE_BATTLEFIELD, source_id, DUEL_STATE_UNTAPPED);
    auto icy = duel_test_add(0, DUEL_ZONE_BATTLEFIELD, 119, DUEL_STATE_UNTAPPED);
    auto myr = duel_test_add(0, DUEL_ZONE_HAND, 6736, 0);
    duel_test_prepare_fixture();
    for (int color = 0; color < 6; ++color) duel_test_set_mana(0, color, 0);
    ASSERT_TRUE(duel_test_activate(source));
    ASSERT_EQ(duel_test_stack_size(), 0);
    std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> saved(duel_test_capture(), duel_test_free_snapshot);
    EXPECT_FALSE(duel_test_can_activate(icy));
    ASSERT_TRUE(duel_test_cast(myr));
    duel_test_resolve();
    duel_test_restore(saved.get());
    EXPECT_FALSE(duel_test_can_activate(icy));
    EXPECT_EQ(duel_test_mana(0, source_id == 510 ? 6 : 0), source_id == 510 ? 3 : 2);
  }
}
TEST(GraveyardProvenance, TurnBoundarySurvivesSnapshotRestore) {
  for (int owner : {0, 1}) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 106, 0);
    duel_test_reset_death_history();
    duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 106, 0);
    duel_test_prepare_fixture();
    ASSERT_FALSE(entered_graveyard_this_turn(owner, 0));
    ASSERT_TRUE(entered_graveyard_this_turn(owner, 1));
    std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> saved(duel_test_capture(), duel_test_free_snapshot);
    duel_test_reset_death_history();
    EXPECT_FALSE(entered_graveyard_this_turn(owner, 1));
    duel_test_restore(saved.get());
    EXPECT_FALSE(entered_graveyard_this_turn(owner, 0));
    EXPECT_TRUE(entered_graveyard_this_turn(owner, 1));
  }
}
TEST(GraveyardProvenance, LookupIgnoresUnusedSlotsIncludingSourceZero) {
  for(int owner:{0,1})for(int size:{0,1,3}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" size="<<size);
    Refs refs;load_fixture(refs,"empty_main",123);
    for(int i=0;i<size;++i)duel_test_add(owner,DUEL_ZONE_GRAVEYARD,514,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,6736,0);
    ASSERT_EQ(source.card,0);duel_test_prepare_fixture();
    const int encoded=owner<<8;
    // Model stale provenance outside the live zone, including its first unused
    // entry and slot499.  Both owners can collide; owner0 naturally encodes0.
    for(int i=0;i<size;++i)graveyard_source[owner][i]=encoded^1;
    graveyard_source[owner][size]=encoded;graveyard_source[owner][499]=encoded;
    auto before=observable_state();
    std::vector<int> provenance(graveyard_source[owner],graveyard_source[owner]+500);
    int found_owner=-2,position=-2;
    EXPECT_EQ(manalinkeh_find_in_owners_graveyard(source.player,source.card,&found_owner,&position),0);
    EXPECT_EQ(found_owner,owner);EXPECT_EQ(position,-1);
    EXPECT_EQ(observable_state(),before);
    EXPECT_TRUE(std::equal(provenance.begin(),provenance.end(),graveyard_source[owner]));
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),size);
    for(int i=0;i<size;++i)EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,i),514);
  }
}
TEST(GraveyardProvenance, LookupKeepsNewestLiveMatchAndIgnoresGenerationBits) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    for(int id:{514,230,514})duel_test_add(owner,DUEL_ZONE_GRAVEYARD,id,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,6736,0);
    ASSERT_EQ(source.card,0);duel_test_prepare_fixture();
    const int encoded=owner<<8;
    graveyard_source[owner][0]=encoded;graveyard_source[owner][1]=encoded^1;
    graveyard_source[owner][2]=encoded|0x200;graveyard_source[owner][499]=encoded;
    int found_owner=-2,position=-2;
    ASSERT_NE(manalinkeh_find_in_owners_graveyard(source.player,source.card,&found_owner,&position),0);
    EXPECT_EQ(found_owner,owner);EXPECT_EQ(position,2);
    // A temporarily hidden live card still occupies its graveyard position.
    const int hidden=manalinkeh_turn_card_in_grave_face_down(owner,2);
    ASSERT_NE(manalinkeh_find_in_owners_graveyard(source.player,source.card,&found_owner,&position),0);
    EXPECT_EQ(position,2);manalinkeh_turn_card_in_grave_face_up(owner,2,hidden);
    graveyard_source[owner][2]=encoded^1;
    ASSERT_NE(manalinkeh_find_in_owners_graveyard(source.player,source.card,&found_owner,&position),0);
    EXPECT_EQ(found_owner,owner);EXPECT_EQ(position,0);
    auto token=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,6736,DUEL_STATE_TOKEN);
    graveyard_source[owner][2]=(owner<<8)|(token.card&0xff);
    EXPECT_EQ(manalinkeh_find_in_owners_graveyard(token.player,token.card,&found_owner,&position),0);
    EXPECT_EQ(found_owner,owner);EXPECT_EQ(position,-1);
  }
}
TEST(ShuffleObservation, ActualEntriesCountTheLibraryOwnerForBothPathsAndSmallDecks) {
  for(int actor:{0,1})for(int owner:{0,1})for(int size:{0,1,3}) {
    SCOPED_TRACE(::testing::Message()<<"actor="<<actor<<" owner="<<owner<<" size="<<size);
    Refs refs; load_fixture(refs,"empty_main",123);
    for(int i=0;i<size;++i)duel_test_add(owner,DUEL_ZONE_LIBRARY,i==0?91:i==1?106:126,0);
    duel_test_prepare_fixture();
    EXPECT_EQ(duel_test_shuffle_count(0),0); EXPECT_EQ(duel_test_shuffle_count(1),0);
    auto original=library_state(owner);std::sort(original.begin(),original.end());
    manalinkeh_shuffle_for_exe(actor,owner); // Native shuffle_duel_library redirects here.
    EXPECT_EQ(duel_test_shuffle_count(owner),1); EXPECT_EQ(duel_test_shuffle_count(1-owner),0);
    manalinkeh_shuffle(owner); // The Manalink wrapper must not count a second time.
    EXPECT_EQ(duel_test_shuffle_count(owner),2); EXPECT_EQ(duel_test_shuffle_count(1-owner),0);
    auto actual=library_state(owner);std::sort(actual.begin(),actual.end());EXPECT_EQ(actual,original);
    auto host=duel_host_capture();auto state=observable_state();
    EXPECT_EQ(duel_test_shuffle_count(-1),-1);EXPECT_EQ(duel_test_shuffle_count(2),-1);
    EXPECT_EQ(duel_test_shuffle_count(owner),2);EXPECT_EQ(observable_state(),state);
    auto after=duel_host_capture();EXPECT_EQ(after.random_state,host.random_state);
    EXPECT_EQ(after.ticks,host.ticks);EXPECT_EQ(after.remaining_steps,host.remaining_steps);
  }
}
TEST(ShuffleObservation, TestAndBothAiSnapshotsRestoreCountsWithoutRefundingWork) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    for(int id:{91,106,126})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();manalinkeh_shuffle(owner);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    auto first=library_state(owner);manalinkeh_shuffle(owner);auto second=library_state(owner);
    EXPECT_EQ(duel_test_shuffle_count(owner),2);duel_test_restore(saved.get());
    EXPECT_EQ(duel_test_shuffle_count(owner),1);EXPECT_EQ(library_state(owner),first);
    manalinkeh_shuffle(owner);EXPECT_EQ(duel_test_shuffle_count(owner),2);EXPECT_EQ(library_state(owner),second);
    for(int kind:{0,1}) {
      if(kind==0)manalinkeh_backup_data_for_ai_0();else manalinkeh_backup_data_for_ai();
      manalinkeh_shuffle(owner);EXPECT_EQ(duel_test_shuffle_count(owner),3);
      duel_host_clock();auto work=duel_host_capture();
      if(kind==0)manalinkeh_restore_data_for_ai_0();else manalinkeh_restore_data_for_ai();
      EXPECT_EQ(duel_test_shuffle_count(owner),2);EXPECT_EQ(library_state(owner),second);
      auto after=duel_host_capture();EXPECT_LE(after.remaining_steps,work.remaining_steps);EXPECT_GE(after.ticks,work.ticks);
    }
    auto host=duel_host_capture();
    struct RestorePolicy {
      int mode,depth,choices;
      ~RestorePolicy(){g_duel_ai_mode_state=mode;g_ai_speculation_depth=depth;duel_host_set_ai_choices(choices);}
    } restore{g_duel_ai_mode_state,g_ai_speculation_depth,host.ai_choices};
    g_duel_ai_mode_state=1;g_ai_speculation_depth=1;duel_host_set_ai_choices(1);
    manalinkeh_shuffle_for_exe(1-owner,owner);
    EXPECT_EQ(duel_test_shuffle_count(owner),3); // Retained calls are real even under these policies.
  }
}
TEST(ShuffleObservation, RealTutorShufflesAfterResolutionAndReplaysUnderSnapshot) {
  Refs refs;load_fixture(refs,"empty_main",123);
  auto tutor=duel_test_add(0,DUEL_ZONE_HAND,1124,0); // Rampant Growth.
  for(int id:{91,106,126})duel_test_add(0,DUEL_ZONE_LIBRARY,id,0);
  duel_test_prepare_fixture();
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
  for(int replay=0;replay<2;++replay) {
    if(replay)duel_test_restore(saved.get());
    EXPECT_EQ(duel_test_shuffle_count(0),0);EXPECT_EQ(duel_test_shuffle_count(1),0);
    ASSERT_TRUE(duel_test_cast(tutor));EXPECT_EQ(duel_test_stack_size(),1);EXPECT_EQ(duel_test_shuffle_count(0),0);
    duel_test_decision(DUEL_CHOICE_ZONE,0,-3,91);duel_test_resolve();
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_EQ(duel_test_shuffle_count(0),1);EXPECT_EQ(duel_test_shuffle_count(1),0);
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),2);
    EXPECT_EQ(duel_test_zone_csvid(0,DUEL_ZONE_BATTLEFIELD,0),91);
  }
}
TEST(TokenCharacteristics, GeneratedWolvesExposeWolfWithoutChangingOtherSubtypes) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,91,0); // Foreign Forest does not increase the token count.
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,9565,0);duel_test_prepare_fixture();
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();EXPECT_EQ(duel_test_stack_size(),0);
    int wolves=0;
    for(int i=0;i<duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD);++i) {
      auto r=duel_test_permanent_at(owner,i);if(duel_test_inspect(r).csvid!=18856)continue;
      ++wolves;EXPECT_EQ(duel_test_inspect(r).power,2);EXPECT_EQ(duel_test_inspect(r).toughness,2);
      EXPECT_EQ(duel_test_token_characteristic(r,"token"),1);
      EXPECT_EQ(duel_test_token_characteristic(r,"subtype_Wolf"),1);
      EXPECT_EQ(duel_test_token_characteristic(r,"subtype_Bear"),0);
    }
    EXPECT_EQ(wolves,2);EXPECT_EQ(duel_test_token_characteristic(bear,"subtype_Wolf"),0);
    EXPECT_EQ(duel_test_token_characteristic(bear,"subtype_Bear"),1);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(FiresOfYavimaya, ExileNotificationUsesIidWhileSurvivorStillGrantsHaste) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    auto selected=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,5000,0);
    auto survivor=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,5000,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_HAND,106,0);
    auto purge=duel_test_add(1-owner,DUEL_ZONE_HAND,14986,0);
    duel_test_prepare_fixture();duel_test_set_turn(1-owner,0);
    duel_test_decision(DUEL_CHOICE_TARGET,1-owner,owner,selected.card);
    ASSERT_TRUE(duel_test_cast(purge));duel_test_resolve();
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_FALSE(duel_test_inspect(selected).in_play);EXPECT_TRUE(duel_test_inspect(survivor).in_play);
    ASSERT_EQ(duel_test_zone_count(owner,DUEL_ZONE_EXILE),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_EXILE,0),5000);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    for(int remove_survivor:{0,1}) {
      if(remove_survivor){duel_test_restore(saved.get());duel_test_destroy(survivor);}
      duel_test_set_turn(owner,0);ASSERT_TRUE(duel_test_cast(bear));duel_test_resolve();
      duel_test_begin_attackers();EXPECT_EQ(duel_test_attack(bear),!remove_survivor);
      duel_test_finish_attackers();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    }
  }
}
TEST(FiresOfYavimaya, SacrificePumpKeepsCostsAndTemporaryEffect) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto fires=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,5000,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_HAND,106,0);duel_test_prepare_fixture();
    ASSERT_TRUE(duel_test_cast(bear));duel_test_resolve();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,bear.card);
    ASSERT_TRUE(duel_test_activate(fires));EXPECT_EQ(duel_test_stack_size(),1);
    EXPECT_FALSE(duel_test_inspect(fires).in_play);EXPECT_EQ(duel_test_inspect(bear).power,2);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),5000);
    duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_inspect(bear).power,4);EXPECT_EQ(duel_test_inspect(bear).toughness,4);
    duel_test_begin_attackers();EXPECT_FALSE(duel_test_attack(bear));duel_test_finish_attackers();
    duel_test_cleanup();EXPECT_EQ(duel_test_inspect(bear).power,2);EXPECT_EQ(duel_test_inspect(bear).toughness,2);
  }
}
TEST(MysticDecree, CanonicalCallbackCastRemovesFlyingForBothControllers) {
  for(int owner:{0,1})for(int present:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto flyer=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,0,0); // Air Elemental, printed flying.
    auto blocker=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto decree=duel_test_add(owner,DUEL_ZONE_HAND,2226,0);duel_test_prepare_fixture();
    if(present){ASSERT_TRUE(duel_test_cast(decree));duel_test_resolve();EXPECT_TRUE(duel_test_inspect(decree).in_play);}
    duel_test_set_turn(1-owner,0);duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(flyer));
    duel_test_finish_attackers();duel_test_begin_blockers();
    EXPECT_EQ(duel_test_block(blocker,flyer),present);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(TokenCharacteristics, RealReplacementTokensExposeApeAndFrogLizard) {
  for(int spell:{8822,13034})for(int caster:{0,1}) {
    const int owner=1-caster, token_id=spell==8822?18689:18739;
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(caster,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto source=duel_test_add(caster,DUEL_ZONE_HAND,spell,0);duel_test_prepare_fixture();
    duel_test_decision(DUEL_CHOICE_TARGET,caster,owner,target.card);
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),106);
    ASSERT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
    EXPECT_EQ(duel_test_zone_count(caster,DUEL_ZONE_BATTLEFIELD),0);
    auto token=duel_test_permanent_at(owner,0);EXPECT_EQ(duel_test_inspect(token).csvid,token_id);
    EXPECT_EQ(duel_test_inspect(token).power,3);EXPECT_EQ(duel_test_inspect(token).toughness,3);
    EXPECT_EQ(duel_test_token_characteristic(token,"token"),1);EXPECT_EQ(duel_test_token_characteristic(token,"color"),0x08);
    EXPECT_EQ(duel_test_token_characteristic(token,"subtype_Ape"),spell==8822);
    EXPECT_EQ(duel_test_token_characteristic(token,"subtype_Frog"),spell==13034);
    EXPECT_EQ(duel_test_token_characteristic(token,"subtype_Lizard"),spell==13034);
    EXPECT_EQ(duel_test_token_characteristic(token,"subtype_Bear"),0);
    EXPECT_EQ(duel_test_token_characteristic(token,"subtype_Wolf"),0);
  }
}
TEST(CardCallbackAbi, RegisteredHandlersUseThreeArgumentsForBothControllers) {
  // Exercise the actual registry's indirect calls, without claiming Oracle
  // coverage for these cards or interpreting their raw permission results.
  for(int csvid:{12406,10152,14046,4932,6399,6400,13356,13358,13298,5643,13601,8719})for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"csvid="<<csvid<<" owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);duel_test_prepare_fixture();
    duel_test_can_cast(source); // Some creature/land handlers legitimately return0.
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_TRUE(duel_test_inspect(source).in_hand);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),csvid);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(CardCallbackAbi, RegisteredDeathtouchHandlerReturnsIntThroughEntryCastAndReplay) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto existing=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,1602,DUEL_STATE_UNTAPPED);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,1602,0); // Registry points at deathtouch itself.
    duel_test_prepare_fixture();
    duel_test_set_mana(owner,0,2);duel_test_set_mana(owner,3,1);duel_test_set_mana(owner,4,1);
    duel_test_refresh();
    EXPECT_EQ(duel_test_token_characteristic(existing,"subtype_Snake"),1);
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(ready.get());
      ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();duel_test_refresh();
      EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_inspect(source).power,2);EXPECT_EQ(duel_test_inspect(source).toughness,2);
      EXPECT_EQ(duel_test_token_characteristic(source,"subtype_Snake"),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,3),0);EXPECT_EQ(duel_test_mana(owner,4),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_TRUE(duel_test_inspect(existing).in_play);
      if(!replay)completed=observable_state();else EXPECT_EQ(observable_state(),completed);
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),completed);
    }
  }
}
TEST(CardCallbackAbi, ModularTargetPredicateUsesFiveArgumentsThroughRealDeathAndReplay) {
  for(int owner:{0,1})for(bool decline:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" decline="<<decline);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,6850,0); // Arcbound Ravager.
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,6867,0); // Coretapper.
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0); // Nonartifact filter witness.
    duel_test_prepare_fixture();ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    ASSERT_EQ(duel_test_counter(source,"plus1"),1);
    EXPECT_EQ(duel_test_counter(target,"plus1"),0);
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(ready.get());
      duel_test_decision(DUEL_CHOICE_TARGET,owner,decline?-1:owner,decline?-1:target.card);
      duel_test_destroy(source);duel_test_refresh();duel_test_resolve();
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),6850);
      EXPECT_EQ(duel_test_counter(target,"plus1"),decline?0:1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
      if(replay)EXPECT_EQ(observable_state(),completed);
      else completed=observable_state();
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),completed);
      duel_test_check_invariants();
    }
  }
}
TEST(Flashback, QueryPreservesCallerChoicesAndRealCastCompletesUnderSnapshotReplay) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"empty_main",123); duel_test_set_turn(owner,0);
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,p==owner && (c==0 || c==2)?1:0);
    auto source=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,5800,0); // Deep Analysis.
    for(int card:{91,188,106})duel_test_add(owner,DUEL_ZONE_LIBRARY,card,0);
    duel_test_prepare_fixture(); duel_test_prepare_graveyard_abilities();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,-1);
    auto state=observable_state(); auto host=duel_host_capture();
    ASSERT_TRUE(duel_test_can_cast_graveyard(source)); ASSERT_TRUE(duel_test_can_cast_graveyard(source));
    EXPECT_FALSE(duel_test_can_activate_graveyard(source));
    EXPECT_EQ(observable_state(),state);
    auto after=duel_host_capture();
    EXPECT_EQ(after.random_state,host.random_state); EXPECT_EQ(after.ticks,host.ticks);
    EXPECT_EQ(after.remaining_steps,host.remaining_steps);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(duel_test_cast_graveyard(source)); EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_stack_size(),0); EXPECT_EQ(duel_test_life(owner),17);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_EXILE),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_EXILE,0),5800);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_LIBRARY,0),106);
    for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);
    auto completed=observable_state();
    duel_test_restore(ready.get()); ASSERT_TRUE(duel_test_cast_graveyard(source));
    EXPECT_EQ(duel_test_finish_choice_plan(),0); EXPECT_EQ(observable_state(),completed);
  }
}
TEST(Flashback, CostTimingAndPendingStackDenialsLeaveCallerStateUntouched) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"empty_main",123); duel_test_set_turn(owner,0);
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,p==owner && (c==0 || c==2)?1:0);
    auto source=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,5800,0);
    auto creature=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,106,0);
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);
    duel_test_prepare_fixture(); duel_test_prepare_graveyard_abilities();
    auto denied=[&](DuelTestRef ref) {
      auto before=observable_state(); EXPECT_FALSE(duel_test_can_cast_graveyard(ref));
      EXPECT_FALSE(duel_test_cast_graveyard(ref)); EXPECT_EQ(observable_state(),before);
    };
    denied({-1,0}); denied({owner,-1}); denied(creature);
    duel_test_set_life(owner,2); denied(source); duel_test_set_life(owner,20);
    duel_test_set_mana(owner,2,0); denied(source); duel_test_set_mana(owner,2,1);
    duel_test_set_turn(1-owner,0); denied(source);
    duel_test_set_turn(owner,1); denied(source);
    duel_test_set_turn(owner,0); ASSERT_TRUE(duel_test_can_cast_graveyard(source));
    duel_test_set_mana(owner,4,1); duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    ASSERT_TRUE(duel_test_cast(bolt)); ASSERT_EQ(duel_test_stack_size(),1);
    denied(source); duel_test_resolve();
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(Flashback, ActualMenuSelectsTheRequestedDuplicateAmongOtherLegalSpells) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"empty_main",123); duel_test_set_turn(owner,0);
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,p==owner?(c==0?2:c==2?1:0):0);
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,8702,0); // Think Twice, another Flashback spell.
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,5800,0);
    auto source=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,5800,0);
    for(int card:{91,188,106})duel_test_add(owner,DUEL_ZONE_LIBRARY,card,0);
    duel_test_prepare_fixture(); duel_test_prepare_graveyard_abilities();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,-1);
    ASSERT_TRUE(duel_test_can_cast_graveyard(source)); ASSERT_TRUE(duel_test_cast_graveyard(source));
    EXPECT_EQ(duel_test_finish_choice_plan(),0); EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_EQ(duel_test_life(owner),17); EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),2);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),8702);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,1),5800);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_EXILE,0),5800);
    EXPECT_EQ(duel_test_mana(owner,0),1); EXPECT_EQ(duel_test_mana(owner,2),0);
  }
}
TEST(UntapStep, RealPreparationAndSnapshotsPreserveTheOneStepBoundary) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"empty_main",123);
    for(int p:{0,1}) for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_turn(1-owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,DUEL_STATE_TAPPED);
    auto land=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto foreign=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    duel_test_prepare_fixture(); auto original=observable_state();
    EXPECT_FALSE(duel_test_untap_step(owner));
    EXPECT_EQ(observable_state(),original);
    duel_test_advance_turn();
    auto prepared=observable_state();
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
    for(int bad:{-1,2,1-owner}) EXPECT_FALSE(duel_test_untap_step(bad));
    EXPECT_EQ(observable_state(),prepared);
    ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_FALSE(duel_test_inspect(bear).tapped); EXPECT_FALSE(duel_test_inspect(ring).tapped);
    EXPECT_FALSE(duel_test_inspect(land).tapped); EXPECT_TRUE(duel_test_inspect(foreign).tapped);
    auto completed=observable_state();
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> consumed(duel_test_capture(),duel_test_free_snapshot);
    EXPECT_FALSE(duel_test_untap_step(owner)); EXPECT_EQ(observable_state(),completed);
    duel_test_restore(ready.get()); ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_EQ(observable_state(),completed);
    duel_test_restore(consumed.get()); EXPECT_FALSE(duel_test_untap_step(owner));
    duel_test_set_turn(owner,0); EXPECT_FALSE(duel_test_untap_step(owner));
    EXPECT_EQ(observable_state(),completed);
    duel_test_restore(ready.get()); duel_test_set_turn(owner,0);
    EXPECT_FALSE(duel_test_untap_step(owner)); EXPECT_EQ(observable_state(),prepared);
  }
}
TEST(UntapStep, FloatingPoolsAndPendingSpellsRejectWithoutChangingTheBoard) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"empty_main",123);
    for(int p:{0,1}) for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_turn(1-owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);
    duel_test_prepare_fixture(); duel_test_advance_turn();
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
    for(int player:{owner,1-owner}) {
      duel_test_set_mana(player,2,1); auto before=observable_state();
      EXPECT_FALSE(duel_test_untap_step(owner)); EXPECT_EQ(observable_state(),before);
      duel_test_set_mana(player,2,0);
    }
    ASSERT_TRUE(duel_test_untap_step(owner)); EXPECT_FALSE(duel_test_inspect(bear).tapped);
    duel_test_restore(ready.get()); duel_test_set_mana(owner,4,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    ASSERT_TRUE(duel_test_cast(bolt)); ASSERT_EQ(duel_test_stack_size(),1);
    auto pending=observable_state(); EXPECT_FALSE(duel_test_untap_step(owner));
    EXPECT_EQ(observable_state(),pending);
    duel_test_restore(ready.get()); ASSERT_TRUE(duel_test_untap_step(owner));
  }
}
TEST(UntapStep, TheFullWrapperHonorsARealSkippedUntap) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"empty_main",123);
    for(int p:{0,1}) for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_turn(1-owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,DUEL_STATE_TAPPED);
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,233,0); // Stasis.
    duel_test_prepare_fixture(); duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_TRUE(duel_test_inspect(bear).tapped); EXPECT_TRUE(duel_test_inspect(ring).tapped);
    EXPECT_FALSE(duel_test_untap_step(owner));
    EXPECT_EQ(duel_test_life(0),20); EXPECT_EQ(duel_test_life(1),20);
  }
}
static bool prepare_upkeep_control_fixture(int owner, int csvid, bool skipped=false) {
  Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
  for(int p:{0,1})for(int i=0;i<6;++i)duel_test_add(p,DUEL_ZONE_LIBRARY,91,0);
  if(skipped)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,233,0); // Opponent's Stasis.
  auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);
  duel_test_prepare_fixture();
  if(!duel_test_cast(source))return false;
  duel_test_resolve();
  for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
  return duel_test_finish_choice_plan()==0;
}
TEST(UpkeepStep, RealUntapProvenanceAndSnapshotsResolveExactlyOnceWithoutADrawStep) {
  for(int owner:{0,1}) {
    ASSERT_TRUE(prepare_upkeep_control_fixture(owner,1110)); // Actual Phyrexian Arena cast.
    EXPECT_FALSE(duel_test_upkeep_step(owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    ASSERT_TRUE(duel_test_upkeep_step(1-owner));EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);
    duel_test_advance_turn();auto before=observable_state();
    EXPECT_FALSE(duel_test_upkeep_step(owner));EXPECT_EQ(observable_state(),before);
    ASSERT_TRUE(duel_test_untap_step(owner));EXPECT_EQ(g_current_phase,1); // PHASE_UNTAP.
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    before=observable_state();
    for(int bad:{-1,2,1-owner})EXPECT_FALSE(duel_test_upkeep_step(bad));
    EXPECT_EQ(observable_state(),before);duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),before);
    ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(g_current_phase,4); // Genuine PHASE_UPKEEP.
    EXPECT_EQ(duel_test_life(owner),19);EXPECT_EQ(duel_test_life(1-owner),20);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),5);
    EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_HAND),0);
    auto completed=observable_state();
    auto consumed=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    EXPECT_FALSE(duel_test_upkeep_step(owner));EXPECT_EQ(observable_state(),completed);
    duel_test_ai_roundtrip();EXPECT_FALSE(duel_test_upkeep_step(owner));
    duel_test_restore(ready.get());duel_test_ai_roundtrip();ASSERT_TRUE(duel_test_upkeep_step(owner));
    EXPECT_EQ(observable_state(),completed);EXPECT_EQ(g_current_phase,4);
    duel_test_restore(consumed.get());EXPECT_FALSE(duel_test_upkeep_step(owner));
    duel_test_restore(ready.get());duel_test_set_turn(owner,0);
    EXPECT_FALSE(duel_test_upkeep_step(owner));EXPECT_FALSE(duel_test_untap_step(owner));
    duel_test_restore(consumed.get());
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));ASSERT_TRUE(duel_test_upkeep_step(owner));
    EXPECT_EQ(duel_test_life(owner),18);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),4);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(UpkeepStep, FloatingPoolsAndPendingSpellsRejectWithoutConsumingPreparation) {
  for(int owner:{0,1}) {
    ASSERT_TRUE(prepare_upkeep_control_fixture(owner,1110));
    duel_test_set_turn(1-owner,0);duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    for(int player:{0,1})for(int color=0;color<6;++color) {
      duel_test_set_mana(player,color,1);auto before=observable_state();auto host=duel_host_capture();
      EXPECT_FALSE(duel_test_upkeep_step(owner));EXPECT_EQ(observable_state(),before);
      auto after=duel_host_capture();EXPECT_EQ(after.random_state,host.random_state);
      EXPECT_EQ(after.ticks,host.ticks);EXPECT_EQ(after.remaining_steps,host.remaining_steps);
      duel_test_set_mana(player,color,0);
    }
    ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(duel_test_life(owner),19);
    ASSERT_TRUE(prepare_upkeep_control_fixture(owner,1110));
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);
    duel_test_set_mana(owner,4,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    ASSERT_TRUE(duel_test_cast(bolt));ASSERT_EQ(duel_test_stack_size(),1);
    auto pending=observable_state();EXPECT_FALSE(duel_test_upkeep_step(owner));EXPECT_EQ(observable_state(),pending);
    duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));ASSERT_TRUE(duel_test_upkeep_step(owner));
    EXPECT_EQ(duel_test_life(owner),19);EXPECT_EQ(duel_test_life(1-owner),17);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);duel_test_check_invariants();
  }
}
TEST(UpkeepStep, ControllerAndActivePlayerRecipientsRemainDistinctAcrossActualTurns) {
  for(int csvid:{1110,13606,7368})for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"csvid="<<csvid<<" owner="<<owner);
    ASSERT_TRUE(prepare_upkeep_control_fixture(owner,csvid));
    int drawn[2]={0,0};
    for(int active:{1-owner,owner}) {
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(active));ASSERT_TRUE(duel_test_upkeep_step(active));
      if(csvid==7368)drawn[active]+=2; // Seizan affects the active player.
      else if(csvid==13606 || active==owner)++drawn[owner]; // Force each upkeep; Arena own only.
      for(int player:{0,1}) {
        EXPECT_EQ(duel_test_life(player),20-drawn[player]);
        EXPECT_EQ(duel_test_zone_count(player,DUEL_ZONE_HAND),drawn[player]);
        EXPECT_EQ(duel_test_zone_count(player,DUEL_ZONE_LIBRARY),6-drawn[player]);
      }
      EXPECT_EQ(g_current_phase,4);EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    }
    duel_test_check_invariants();
  }
}
TEST(UpkeepStep, RealSkippedUntapStillPreparesUpkeepAndMainPhaseActionsCannotRewindIt) {
  for(int owner:{0,1}) {
    ASSERT_TRUE(prepare_upkeep_control_fixture(owner,1110,true));
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);
    duel_test_set_turn(1-owner,0);duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_EQ(g_current_phase,20); // Stasis returned before the real wrapper entered UNTAP.
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(g_current_phase,4);
    EXPECT_EQ(duel_test_life(owner),19);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);
    auto completed=observable_state();EXPECT_FALSE(duel_test_upkeep_step(owner));
    duel_test_restore(ready.get());duel_test_ai_roundtrip();ASSERT_TRUE(duel_test_upkeep_step(owner));
    EXPECT_EQ(observable_state(),completed);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_restore(ready.get());
    duel_test_set_mana(owner,4,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    ASSERT_TRUE(duel_test_cast(bolt));duel_test_resolve();EXPECT_EQ(g_current_phase,20);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,4),0);
    auto acted=observable_state();EXPECT_FALSE(duel_test_upkeep_step(owner));EXPECT_EQ(observable_state(),acted);
    EXPECT_EQ(duel_test_life(owner),20);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

TEST(GrantedLegacy, SetessanFindsEachRealRecipientAndExpires) {
  constexpr int tactics_id = 13971;
  for (int owner : {0, 1}) {
    SCOPED_TRACE(owner);
    duel_test_reset(2633);
    duel_test_set_turn(owner, 0);
    const int foe = 1 - owner;
    auto first = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);  // Grizzly Bears.
    auto second = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 110, 0); // Hill Giant.
    auto absent = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 948, 0); // Squire.
    auto sick = duel_test_add(owner, DUEL_ZONE_HAND, 106, 0);
    auto spell = duel_test_add(owner, DUEL_ZONE_HAND, tactics_id, 0);
    auto target_one = duel_test_add(foe, DUEL_ZONE_BATTLEFIELD, 948, 0);
    auto target_two = duel_test_add(foe, DUEL_ZONE_BATTLEFIELD, 275, 0); // Wall of Wood.
    duel_test_prepare_fixture();

    auto target = [owner](DuelTestRef chosen) {
      duel_test_decision(DUEL_CHOICE_TARGET, owner, chosen.player, chosen.card);
    };
    for (int player : {0, 1})
      for (int color = 0; color < 6; ++color) duel_test_set_mana(player, color, 0);
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 3, 1);
    duel_test_refresh();
    ASSERT_TRUE(duel_test_cast(sick));
    duel_test_resolve();
    ASSERT_TRUE(duel_test_inspect(sick).sick);
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(first, tactics_id));

    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 3, 3);
    duel_test_refresh();
    target(first);
    target(second);
    target(sick);
    ASSERT_TRUE(duel_test_cast(spell));
    EXPECT_EQ(duel_test_mana(owner, 0), 0);
    EXPECT_EQ(duel_test_mana(owner, 3), 0);
    EXPECT_EQ(duel_test_stack_size(), 1);
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);

    EXPECT_EQ(duel_test_inspect(first).power, 3);
    EXPECT_EQ(duel_test_inspect(second).power, 4);
    EXPECT_EQ(duel_test_inspect(sick).power, 3);
    ASSERT_TRUE(duel_test_can_activate_granted_legacy(first, tactics_id));
    ASSERT_TRUE(duel_test_can_activate_granted_legacy(second, tactics_id));
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(absent, tactics_id));
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(first, 12140)); // Wrong source.
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(sick, tactics_id));
    EXPECT_FALSE(duel_test_activate_granted_legacy(sick, tactics_id));
    EXPECT_EQ(duel_test_stack_size(), 0);
    target(target_one);
    ASSERT_TRUE(duel_test_activate_granted_legacy(first, tactics_id));
    EXPECT_EQ(duel_test_stack_size(), 1);
    EXPECT_TRUE(duel_test_inspect(first).tapped);
    EXPECT_FALSE(duel_test_inspect(second).tapped);
    EXPECT_TRUE(duel_test_inspect(target_one).in_play);
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    // The card cases assert the result of the fight.
    EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(first, tactics_id));
    EXPECT_FALSE(duel_test_activate_granted_legacy(first, tactics_id));
    ASSERT_TRUE(duel_test_can_activate_granted_legacy(second, tactics_id));
    target(target_two);
    ASSERT_TRUE(duel_test_activate_granted_legacy(second, tactics_id));
    EXPECT_TRUE(duel_test_inspect(second).tapped);
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_stack_size(), 0);

    duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(foe));
    duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_FALSE(duel_test_inspect(first).tapped);
    EXPECT_FALSE(duel_test_inspect(second).tapped);
    EXPECT_EQ(duel_test_inspect(first).power, 2);
    EXPECT_EQ(duel_test_inspect(second).power, 3);
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(first, tactics_id));
    EXPECT_FALSE(duel_test_can_activate_granted_legacy(second, tactics_id));
    EXPECT_FALSE(duel_test_activate_granted_legacy(first, tactics_id));
    EXPECT_EQ(duel_test_stack_size(), 0);
  }
}

TEST(DrawStep, ProductionDrawAndHowlingMineApplyOnceForEachActivePlayer) {
  for (int owner : {0, 1}) {
    for (bool tapped : {false, true}) {
      Refs refs;
      load_fixture(refs, "empty_main", 123);
      duel_test_set_turn(1 - owner, 0);
      duel_test_add(1 - owner, DUEL_ZONE_BATTLEFIELD, 114, tapped ? DUEL_STATE_TAPPED : 0);
      for (int player : {0, 1}) {
        for (int i = 0; i < 6; ++i) duel_test_add(player, DUEL_ZONE_LIBRARY, 91, 0);
        for (int color = 0; color < 6; ++color) duel_test_set_mana(player, color, 0);
      }
      duel_test_prepare_fixture();
      duel_test_advance_turn();
      ASSERT_TRUE(duel_test_untap_step(owner));
      EXPECT_FALSE(duel_test_draw_step(owner));
      ASSERT_TRUE(duel_test_upkeep_step(owner));
      auto ready = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(
          duel_test_capture(), duel_test_free_snapshot);
      auto before = observable_state();
      for (int player : {-1, 2, 1 - owner}) EXPECT_FALSE(duel_test_draw_step(player));
      EXPECT_EQ(observable_state(), before);
      duel_test_ai_roundtrip();
      ASSERT_TRUE(duel_test_draw_step(owner));
      EXPECT_EQ(g_current_phase, 0xa); // PHASE_DRAW.
      int drawn = tapped ? 1 : 2;
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), drawn);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 6 - drawn);
      EXPECT_EQ(duel_test_zone_count(1 - owner, DUEL_ZONE_HAND), 0);
      EXPECT_EQ(duel_test_zone_count(1 - owner, DUEL_ZONE_LIBRARY), 6);
      auto completed = observable_state();
      auto consumed = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(
          duel_test_capture(), duel_test_free_snapshot);
      EXPECT_FALSE(duel_test_draw_step(owner));
      EXPECT_EQ(observable_state(), completed);
      duel_test_restore(ready.get());
      ASSERT_TRUE(duel_test_draw_step(owner));
      EXPECT_EQ(observable_state(), completed);
      duel_test_restore(consumed.get());
      EXPECT_FALSE(duel_test_draw_step(owner));
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}
TEST(DrawStep, FixtureResetAndSnapshotRestorePerSeatDrawLimits) {
  auto prepare_draw = [](int owner, bool limit) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    duel_test_set_turn(1 - owner, 0);
    if (limit) {
      duel_test_add(1 - owner, DUEL_ZONE_BATTLEFIELD, 114, 0); // Howling Mine.
      duel_test_add(1 - owner, DUEL_ZONE_BATTLEFIELD, 13811, 0); // Spirit of the Labyrinth.
    }
    for (int player : {0, 1}) {
      for (int i = 0; i < 6; ++i) duel_test_add(player, DUEL_ZONE_LIBRARY, 126, 0);
      for (int color = 0; color < 6; ++color) duel_test_set_mana(player, color, 0);
    }
    duel_test_prepare_fixture();
    duel_test_advance_turn();
    return duel_test_untap_step(owner) && duel_test_upkeep_step(owner);
  };
  for (int owner : {0, 1}) {
    ASSERT_TRUE(prepare_draw(owner, false));
    ASSERT_TRUE(duel_test_draw_step(owner));
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 1);

    ASSERT_TRUE(prepare_draw(owner, true));
    auto ready = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(
        duel_test_capture(), duel_test_free_snapshot);
    ASSERT_TRUE(duel_test_draw_step(owner));
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 5);
    EXPECT_EQ(duel_test_zone_count(1 - owner, DUEL_ZONE_HAND), 0);
    auto completed = observable_state();
    duel_test_restore(ready.get());
    ASSERT_TRUE(duel_test_draw_step(owner));
    EXPECT_EQ(observable_state(), completed);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}
TEST(DrawStep, PoolsAndPendingSpellsCannotBypassPhasePreparation) {
  for (int owner : {0, 1}) {
    ASSERT_TRUE(prepare_upkeep_control_fixture(owner, 1110));
    auto bolt = duel_test_add(owner, DUEL_ZONE_HAND, 145, 0);
    duel_test_set_turn(1 - owner, 0);
    duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(owner));
    ASSERT_TRUE(duel_test_upkeep_step(owner));
    auto ready = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(
        duel_test_capture(), duel_test_free_snapshot);
    for (int player : {0, 1}) {
      duel_test_set_mana(player, 4, 1);
      auto funded = observable_state();
      EXPECT_FALSE(duel_test_draw_step(owner));
      EXPECT_EQ(observable_state(), funded);
      duel_test_set_mana(player, 4, 0);
    }
    ASSERT_TRUE(duel_test_draw_step(owner));
    duel_test_restore(ready.get());
    duel_test_set_mana(owner, 4, 1);
    duel_test_decision(DUEL_CHOICE_TARGET, owner, 1 - owner, -1);
    ASSERT_TRUE(duel_test_cast(bolt));
    ASSERT_EQ(duel_test_stack_size(), 1);
    auto pending = observable_state();
    EXPECT_FALSE(duel_test_draw_step(owner));
    EXPECT_EQ(observable_state(), pending);
    duel_test_resolve();
    EXPECT_FALSE(duel_test_draw_step(owner));
    duel_test_restore(ready.get());
    duel_test_set_turn(owner, 0);
    EXPECT_FALSE(duel_test_draw_step(owner));
  }
}
static bool prepare_declaration_control_fixture(Refs &refs, int defender, int source_id, int victim_id, int damage_spell=0) {
  load_fixture(refs,"empty_main",123);duel_test_set_turn(defender,0);
  refs["source"]=duel_test_add(defender,DUEL_ZONE_HAND,source_id,0);
  refs["victim"]=duel_test_add(1-defender,DUEL_ZONE_BATTLEFIELD,victim_id,DUEL_STATE_UNTAPPED);
  if(damage_spell) {
    refs["growth"]=duel_test_add(1-defender,DUEL_ZONE_HAND,97,0);
    refs["damage"]=duel_test_add(1-defender,DUEL_ZONE_HAND,damage_spell,0);
  }
  duel_test_prepare_fixture();
  if(!duel_test_cast(refs.at("source")))return false;
  duel_test_resolve();
  for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
  duel_test_advance_turn();
  return duel_test_finish_choice_plan()==0;
}
TEST(BlockDeclaration, RealValorMultiblockKeepsOnlyPrintedPermanentsVisibleAcrossReplay) {
  for(int defender:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);int attacker=1-defender;
    duel_test_set_turn(attacker,0);
    auto source=duel_test_add(defender,DUEL_ZONE_BATTLEFIELD,106,0);
    auto first=duel_test_add(attacker,DUEL_ZONE_BATTLEFIELD,106,0);
    auto second=duel_test_add(attacker,DUEL_ZONE_BATTLEFIELD,106,0);
    auto valor=duel_test_add(defender,DUEL_ZONE_HAND,8312,0); // Valor Made Real, W instant.
    duel_test_prepare_fixture();
    for(int player:{0,1})for(int color=0;color<6;++color)
      duel_test_set_mana(player,color,player==defender && color==5?1:0);
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(first));ASSERT_TRUE(duel_test_attack(second));
    duel_test_finish_attackers();
    duel_test_decision(DUEL_CHOICE_TARGET,defender,defender,source.card);
    ASSERT_TRUE(duel_test_cast(valor));duel_test_resolve();
    EXPECT_EQ(duel_test_mana(defender,5),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(ready.get());
      duel_test_begin_blockers();ASSERT_TRUE(duel_test_block(source,first));
      ASSERT_TRUE(duel_test_block(source,second));duel_test_advance_combat();
      EXPECT_EQ(duel_test_inspect(source).blocking_count,2);
      EXPECT_EQ(duel_test_zone_count(defender,DUEL_ZONE_BATTLEFIELD),1);
      EXPECT_EQ(duel_test_zone_csvid(defender,DUEL_ZONE_BATTLEFIELD,0),106);
      EXPECT_EQ(duel_test_zone_csvid(defender,DUEL_ZONE_BATTLEFIELD,1),-1);
      EXPECT_EQ(duel_test_permanent_at(defender,0).card,source.card);
      EXPECT_EQ(duel_test_permanent_at(defender,1).card,-1);
      EXPECT_EQ(duel_test_zone_count(attacker,DUEL_ZONE_BATTLEFIELD),2);
      EXPECT_EQ(duel_test_zone_count(defender,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_inspect(source).csvid,106);EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_life(defender),20);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(replay)EXPECT_EQ(observable_state(),result);else result=observable_state();
      duel_test_check_invariants();
    }
  }
}
TEST(BlockDeclaration, QueuedDestructionCompletesBeforeDamageAndReplaysWithoutChangingOrdinaryBlocks) {
  for(int defender:{0,1})for(int source_id:{3666,106}) { // Alaborn Zealot / ordinary Bears.
    SCOPED_TRACE(::testing::Message()<<"defender="<<defender<<" source="<<source_id);
    Refs refs;ASSERT_TRUE(prepare_declaration_control_fixture(refs,defender,source_id,13603)); // Yoked Ox0/4.
    auto source=refs.at("source"),victim=refs.at("victim");
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(victim));duel_test_finish_attackers();
    duel_test_begin_blockers();ASSERT_TRUE(duel_test_block(source,victim));
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(ready.get());duel_test_ai_roundtrip();}
      duel_test_advance_combat();EXPECT_EQ(g_current_phase,24); // AFTER_BLOCKING, before damage.
      bool destroyed=source_id==3666;
      EXPECT_EQ(!!duel_test_inspect(source).in_play,!destroyed);
      EXPECT_EQ(!!duel_test_inspect(victim).in_play,!destroyed);
      for(int player:{0,1}) {
        EXPECT_EQ(duel_test_zone_count(player,DUEL_ZONE_GRAVEYARD),destroyed?1:0);
        EXPECT_EQ(duel_test_life(player),20);
      }
      if(destroyed) {
        EXPECT_EQ(duel_test_zone_csvid(defender,DUEL_ZONE_GRAVEYARD,0),3666);
        EXPECT_EQ(duel_test_zone_csvid(1-defender,DUEL_ZONE_GRAVEYARD,0),13603);
      } else {
        EXPECT_EQ(duel_test_inspect(source).damage,0);EXPECT_EQ(duel_test_inspect(victim).damage,0);
        EXPECT_EQ(duel_test_inspect(victim).blocked,1);
      }
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
      duel_test_check_invariants();
    }
  }
}
TEST(BlockDeclaration, RealRegenerationWindowHonorsAnActualIncinerateRestrictionAndSnapshots) {
  for(int defender:{0,1})for(bool cannot_regenerate:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"defender="<<defender<<" cannot_regenerate="<<cannot_regenerate);
    Refs refs;ASSERT_TRUE(prepare_declaration_control_fixture(refs,defender,3666,1056,cannot_regenerate?1254:145));
    auto source=refs.at("source"),victim=refs.at("victim");int attacker=1-defender;
    duel_test_set_mana(attacker,3,2);duel_test_set_mana(attacker,4,1);
    duel_test_set_mana(attacker,0,cannot_regenerate?1:0);
    duel_test_decision(DUEL_CHOICE_TARGET,attacker,victim.player,victim.card);
    ASSERT_TRUE(duel_test_cast(refs.at("growth")));duel_test_resolve();
    duel_test_decision(DUEL_CHOICE_TARGET,attacker,victim.player,victim.card);
    ASSERT_TRUE(duel_test_cast(refs.at("damage")));duel_test_resolve();
    ASSERT_TRUE(duel_test_inspect(victim).in_play);
    EXPECT_EQ(duel_test_inspect(victim).toughness,5);EXPECT_EQ(duel_test_inspect(victim).damage,3);
    EXPECT_EQ(duel_test_mana(attacker,3),1);
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(victim));duel_test_finish_attackers();
    duel_test_begin_blockers();ASSERT_TRUE(duel_test_block(source,victim));
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(ready.get());duel_test_ai_roundtrip();}
      duel_test_regeneration_decision(victim);duel_test_advance_combat();
      EXPECT_EQ(g_current_phase,24);EXPECT_FALSE(duel_test_inspect(source).in_play);
      EXPECT_EQ(!!duel_test_inspect(victim).in_play,!cannot_regenerate);
      // An ineffective regeneration activation may still be offered; the AI
      // can omit it. Payment follows the actual consumed action. Incinerate's
      // required destruction outcome above is independent of that UI policy.
      int unused=duel_test_finish_choice_plan();
      EXPECT_TRUE(unused==0 || (cannot_regenerate && unused==1));
      EXPECT_EQ(duel_test_mana(attacker,3),unused);
      if(!cannot_regenerate) {
        EXPECT_TRUE(duel_test_inspect(victim).tapped);EXPECT_FALSE(duel_test_inspect(victim).attacking);
        EXPECT_EQ(duel_test_inspect(victim).damage,0);
      }
      EXPECT_EQ(duel_test_zone_count(defender,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_zone_count(attacker,DUEL_ZONE_GRAVEYARD),cannot_regenerate?3:2);
      EXPECT_EQ(duel_test_life(0),20);EXPECT_EQ(duel_test_life(1),20);EXPECT_EQ(duel_test_stack_size(),0);
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
      duel_test_check_invariants();
    }
  }
}
TEST(TargetEligibility, CandidatePredicateIsIndependentOfOtherLegalTargetsAndPreservesCallerInput) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"stocked_zones",123);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1226,DUEL_STATE_UNTAPPED); // Visara.
    auto bear=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_UNTAPPED);
    auto land=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto indestructible=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,11238,DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture(); ASSERT_TRUE(duel_test_can_activate(source));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,bear.player,bear.card);
    auto before=observable_state(); auto host=duel_host_capture();
    EXPECT_EQ(duel_test_probe_activation_target(source,land,-1),0);
    EXPECT_EQ(duel_test_probe_activation_target(source,bear,-1),1);
    EXPECT_EQ(duel_test_probe_activation_target(source,source,-1),1);
    EXPECT_EQ(duel_test_probe_activation_target(source,indestructible,-1),1);
    EXPECT_EQ(observable_state(),before);
    auto after=duel_host_capture();
    EXPECT_EQ(after.random_state,host.random_state); EXPECT_EQ(after.ticks,host.ticks);
    EXPECT_EQ(after.remaining_steps,host.remaining_steps);
    int player,card; EXPECT_FALSE(duel_host_target_probe_candidate(&player,&card));
    ASSERT_TRUE(duel_test_activate(source)); EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_resolve(); EXPECT_FALSE(duel_test_inspect(bear).in_play);
    EXPECT_TRUE(duel_test_inspect(indestructible).in_play);
  }
}
TEST(TargetEligibility, ManaSourceFallbackInspectsActualNonbasicLandAbilityWithoutKeepingCosts) {
  for(int owner:{0,1}) {
    Refs refs; load_fixture(refs,"stocked_zones",123);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,3329,DUEL_STATE_UNTAPPED); // Wasteland.
    auto basic=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto nonbasic=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,241,DUEL_STATE_TAPPED);
    duel_test_prepare_fixture(); auto before=observable_state();
    duel_test_decision(DUEL_CHOICE_NUMBER,owner,5,-1);
    EXPECT_EQ(duel_test_probe_activation_target(source,basic,1),0);
    EXPECT_EQ(duel_test_probe_activation_target(source,nonbasic,1),1);
    EXPECT_EQ(observable_state(),before); EXPECT_TRUE(duel_test_inspect(source).in_play);
    EXPECT_FALSE(duel_test_inspect(source).tapped); EXPECT_EQ(duel_test_finish_choice_plan(),1);
  }
}
TEST(TargetEligibility, TargetlessAbilityRemainsUnknownAndSnapshotsRestoreProbePolicy) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto source=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,230,DUEL_STATE_UNTAPPED); // Sol Ring.
  auto candidate=duel_test_add(1,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_UNTAPPED);
  duel_test_prepare_fixture(); auto before=observable_state();
  EXPECT_EQ(duel_test_probe_activation_target(source,candidate,-1),-1);
  EXPECT_EQ(observable_state(),before);
  duel_host_probe_target(candidate.player,candidate.card);
  duel_host_observe_target_legal(1);
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
  duel_host_observe_target_legal(0); EXPECT_EQ(duel_host_target_probe_result(),-2);
  duel_test_restore(saved.get()); EXPECT_EQ(duel_host_target_probe_result(),1);
  duel_host_set_ai_choices(1); int player,card;
  EXPECT_FALSE(duel_host_target_probe_candidate(&player,&card));
  duel_host_set_ai_choices(0); EXPECT_TRUE(duel_host_target_probe_candidate(&player,&card));
  EXPECT_EQ(player,candidate.player); EXPECT_EQ(card,candidate.card);
  duel_host_probe_target(-1,-1);
}
TEST(RemovalRegeneration, BlockedAttemptsRemainUnusedAndLegalRegenerationIsConsumed) {
  for(int csvid:{16909,1471,12594}) { // Final Reward, Terminate, Murder.
    Refs refs; load_fixture(refs,"stocked_zones",123);
    auto victim=duel_test_add(1,DUEL_ZONE_BATTLEFIELD,1056,DUEL_STATE_UNTAPPED); // Horned Troll.
    auto source=duel_test_add(0,DUEL_ZONE_HAND,csvid,0);
    duel_test_prepare_fixture();
    duel_test_decision(DUEL_CHOICE_TARGET,0,victim.player,victim.card);
    ASSERT_TRUE(duel_test_cast(source));
    duel_test_regeneration_decision(victim);
    duel_test_resolve();
    const bool regenerates=csvid==12594;
    EXPECT_EQ(duel_test_finish_choice_plan(),regenerates?0:1)<<csvid;
    EXPECT_EQ(!!duel_test_inspect(victim).in_play,regenerates)<<csvid;
    EXPECT_EQ(duel_test_mana(1,3),regenerates?9:10)<<csvid;
    duel_test_check_invariants();
  }
}
TEST(SearchObservation, RejectedNamedChoiceDeclinesWithoutChangingThePredicate) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,1124,0); // Rampant Growth.
  duel_test_prepare_fixture(); duel_host_observe_zone_legality(1);
  ASSERT_TRUE(duel_test_cast(source));
  duel_test_decision(DUEL_CHOICE_ZONE,0,-3,106); // A creature is not a basic land.
  duel_test_resolve();
  EXPECT_EQ(duel_test_finish_choice_plan(),0);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),7);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_HAND),4);
  EXPECT_EQ(duel_test_offered_selection_required(),0);
  bool found=false;
  for(int c=0;c<duel_test_offered_count();++c) if(duel_test_offered_csvid(c)==106) {
    found=true; EXPECT_EQ(duel_test_offered_legal(c),0);
  }
  EXPECT_TRUE(found);
}
TEST(LinkedExileInput, SelectsTheSingleRealCardAndRestoresItsExactPrompts) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,106,0);duel_test_prepare_fixture();
    duel_test_exiled_card_or_notice_decision(owner,106,"Pick a card",
        "No Card cards have been exiled by Test Source.");
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      ASSERT_GE(manalinkeh_select_one_and_put_the_rest_on_bottom(owner,owner,1),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
      EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),106);
    }
  }
}
TEST(LinkedExileInput, AcknowledgesOnlyTheExplicitInformationNoticeWithoutChangingGameState) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    const auto initial=observable_state();
    duel_test_exiled_card_or_notice_decision(owner,106,"Card cards exiled by Test Source",
        "No Card cards have been exiled by Test Source.");
    EXPECT_EQ(duel_host_choose(DUEL_CHOICE_DIALOG,owner,
        "No Card cards have been exiled by Test Source.",0,nullptr,nullptr),0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(observable_state(),initial);
    EXPECT_FALSE(duel_host_choice_ready(DUEL_CHOICE_DIALOG,owner));
  }
}
TEST(LinkedExileInput, AbsenceDoesNotRetireAnAdjacentOrdinaryChoice) {
  Refs refs;load_fixture(refs,"empty_main",123);
  duel_test_exiled_card_or_notice_decision(0,106,"Card cards exiled by Test Source",
      "No Card cards have been exiled by Test Source.");
  EXPECT_FALSE(duel_host_choice_ready(DUEL_CHOICE_TARGET,0));
  EXPECT_FALSE(duel_host_choice_ready(DUEL_CHOICE_ZONE,1));
  duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);
  EXPECT_EQ(duel_test_finish_choice_plan(),1);
}
// Opt-in subprocess controls: these deliberately retain the strict input error.
TEST(DISABLED_LinkedExileInputReject, WrongNotice) {
  Refs refs;load_fixture(refs,"empty_main",123);
  duel_test_exiled_card_or_notice_decision(0,106,"Pick a card","No Card cards have been exiled by Test Source.");
  duel_host_choose(DUEL_CHOICE_DIALOG,0,"A different notice.",0,nullptr,nullptr);
}
TEST(DISABLED_LinkedExileInputReject, WrongActor) {
  Refs refs;load_fixture(refs,"empty_main",123);
  duel_test_exiled_card_or_notice_decision(0,106,"Pick a card","No Card cards have been exiled by Test Source.");
  duel_host_choose(DUEL_CHOICE_DIALOG,1,"No Card cards have been exiled by Test Source.",0,nullptr,nullptr);
}
TEST(DISABLED_LinkedExileInputReject, WrongKind) {
  Refs refs;load_fixture(refs,"empty_main",123);
  duel_test_exiled_card_or_notice_decision(0,106,"Pick a card","No Card cards have been exiled by Test Source.");
  duel_host_choose(DUEL_CHOICE_NUMBER,0,"A number",1,nullptr,nullptr);
}
TEST(DISABLED_LinkedExileInputReject, WrongCard) {
  Refs refs;load_fixture(refs,"empty_main",123);
  duel_test_add(0,DUEL_ZONE_LIBRARY,91,0);duel_test_prepare_fixture();
  duel_test_exiled_card_or_notice_decision(0,106,"Pick a card","No Card cards have been exiled by Test Source.");
  manalinkeh_select_one_and_put_the_rest_on_bottom(0,0,1);
}
TEST(DISABLED_LinkedExileInputReject, SecondNotice) {
  Refs refs;load_fixture(refs,"empty_main",123);
  duel_test_exiled_card_or_notice_decision(0,106,"Pick a card","No Card cards have been exiled by Test Source.");
  duel_host_choose(DUEL_CHOICE_DIALOG,0,"No Card cards have been exiled by Test Source.",0,nullptr,nullptr);
  duel_host_choose(DUEL_CHOICE_DIALOG,0,"No Card cards have been exiled by Test Source.",0,nullptr,nullptr);
}
TEST(SearchObservation, QualitySearchAllowsFailingToFindWithoutChangingPredicate) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,10692,0); // Trapmaker's Snare.
  duel_test_prepare_fixture(); duel_host_observe_zone_legality(1);
  ASSERT_TRUE(duel_test_cast(source));
  duel_test_decision(DUEL_CHOICE_ZONE,0,-5,106); // No Trap in this library.
  duel_test_resolve();
  EXPECT_EQ(duel_test_finish_choice_plan(),0);
  EXPECT_EQ(duel_test_offered_selection_required(),0);
  EXPECT_EQ(duel_test_forced_zone_choices(),0);
  EXPECT_EQ(duel_test_offered_count(),7);
  for(int c=0;c<duel_test_offered_count();++c) EXPECT_EQ(duel_test_offered_legal(c),0);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),7);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_HAND),4);
}
TEST(SearchObservation, SnapshotRestoresSelectionPolicyEligibilityAndObservationFlag) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,1124,0);
  duel_test_prepare_fixture(); duel_host_observe_zone_legality(1);
  ASSERT_TRUE(duel_test_cast(source));
  duel_test_decision(DUEL_CHOICE_ZONE,0,-3,91);
  duel_test_resolve(); ASSERT_EQ(duel_test_finish_choice_plan(),0);
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
  duel_host_observe_zone_legality(0);
  const int cards[]={0},legal[]={1};
  duel_test_decision(DUEL_CHOICE_ZONE,0,0,-1);
  ASSERT_EQ(duel_host_choose_zone(0,"selection policy snapshot probe",1,cards,1,legal),0);
  ASSERT_EQ(duel_test_finish_choice_plan(),0);
  ASSERT_EQ(duel_test_offered_selection_required(),1);
  duel_test_restore(saved.get());
  EXPECT_TRUE(duel_host_observing_zone_legality());
  EXPECT_EQ(duel_test_offered_selection_required(),0);
  EXPECT_EQ(duel_test_offered_count(),7);
  bool found=false;
  for(int c=0;c<duel_test_offered_count();++c) if(duel_test_offered_csvid(c)==106) {
    found=true; EXPECT_EQ(duel_test_offered_legal(c),0);
  }
  EXPECT_TRUE(found);
}
TEST(CharacteristicValues, CrowdedBattlefieldsUseAllCardSlotsWithoutSignedIndexOverflow) {
  for(int player:{0,1})for(int count:{17,128,140}) {
    Refs refs; load_fixture(refs,"empty_main",123);
    for(int c=0;c<count;++c)duel_test_add(player,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_UNTAPPED);
    duel_test_add(1-player,DUEL_ZONE_BATTLEFIELD,2085,DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();auto initial=observable_state();
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    int score=ai_opinion_of_gamestate_continued(player,0);
    duel_test_restore(saved.get());EXPECT_EQ(observable_state(),initial);
    EXPECT_EQ(ai_opinion_of_gamestate_continued(player,0),score);
    duel_test_restore(saved.get());EXPECT_EQ(observable_state(),initial);
  }
}
TEST(LibraryReveal, InformationalDisplayPreservesCountOrderAndPendingSelectionAcrossSnapshots) {
  for(int owner:{0,1})for(int size:{0,1,4})for(int requested:{0,1,3,8}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    const int cards[]={91,106,126,188};
    for(int n=0;n<size;++n)duel_test_add(owner,DUEL_ZONE_LIBRARY,cards[n],0);
    duel_test_prepare_fixture();auto initial=observable_state();
    // An informational reveal must leave the following selector's input alone.
    duel_test_decision(DUEL_CHOICE_ZONE,owner,-1,-1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      auto host=duel_host_capture();
      EXPECT_EQ(manalinkeh_reveal_top_cards_of_library(owner,requested),(std::min)(size,requested));
      EXPECT_EQ(observable_state(),initial);
      auto after=duel_host_capture();
      EXPECT_EQ(after.random_state,host.random_state);EXPECT_EQ(after.ticks,host.ticks);
      EXPECT_EQ(after.remaining_steps,host.remaining_steps);
      EXPECT_EQ(duel_host_choose_zone(owner,"selector after informational reveal",0,nullptr,0,nullptr),-1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),initial);duel_test_check_invariants();
    }
  }
}
TEST(LibraryReveal, EmptyAndOneCardSelectionStayBoundedAcrossOwnersAndSnapshots) {
  for(int chooser:{0,1})for(int owner:{0,1})for(int count:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);
    if(count)duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);
    for(int id:{106,126})duel_test_add(1-owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();auto initial=observable_state();
    if(count)duel_test_decision(DUEL_CHOICE_ZONE,chooser,0,-1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      int selected=manalinkeh_select_one_and_put_the_rest_on_bottom(chooser,owner,3);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),count);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_LIBRARY),2);
      EXPECT_EQ(duel_test_zone_csvid(1-owner,DUEL_ZONE_LIBRARY,0),106);
      EXPECT_EQ(duel_test_zone_csvid(1-owner,DUEL_ZONE_LIBRARY,1),126);
      if(count) {
        ASSERT_GE(selected,0);auto card=duel_test_inspect({owner,selected});
        EXPECT_TRUE(card.in_hand);EXPECT_FALSE(card.in_play);EXPECT_EQ(card.csvid,91);
      } else {
        EXPECT_EQ(selected,-1);EXPECT_EQ(observable_state(),initial);
      }
      if(!replay)result=observable_state();else EXPECT_EQ(observable_state(),result);
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),result);duel_test_check_invariants();
    }
  }
}
TEST(LibraryReveal, AiTrialNoticesPreserveRealAcknowledgementsAndFollowingSelector) {
  for(int owner:{0,1})for(int csvid:{12897,13181,5997}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    if(csvid==12897) {
      for(int id:{91,106,188})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    } else {
      for(int id:{91,188,126,239})duel_test_add(1-owner,DUEL_ZONE_LIBRARY,id,0);
    }
    duel_test_prepare_fixture();duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(source));
    duel_test_finish_attackers();duel_test_begin_blockers();duel_test_advance_combat();
    const int notices=csvid==13181?1:2;
    if(csvid==13181)duel_test_decision(DUEL_CHOICE_ZONE,0,-1,-1);
    else for(int player:{owner,1-owner})duel_test_decision(DUEL_CHOICE_ZONE,player,-1,-1);
    duel_test_decision(DUEL_CHOICE_ZONE,owner,-1,-1); // A later real selector.
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    const auto before=observable_state();
    {
      struct RestorePolicy {
        int mode,depth,choices;
        ~RestorePolicy(){g_duel_ai_mode_state=mode;g_ai_speculation_depth=depth;duel_host_set_ai_choices(choices);}
      } policy{g_duel_ai_mode_state,g_ai_speculation_depth,duel_host_capture().ai_choices};
      g_duel_ai_mode_state=1;g_ai_speculation_depth=0;duel_host_set_ai_choices(0);
      duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    }
    auto trial=observable_state();EXPECT_NE(trial,before);
    EXPECT_EQ(duel_test_finish_choice_plan(),notices+1);
    duel_test_restore(ready.get());
    duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(observable_state(),trial);
    EXPECT_EQ(duel_host_choose_zone(owner,"selector after real informational display",0,nullptr,0,nullptr),-1);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(CounterObservation, RealChargeCostsAndSnapshotsPreserveCountsWithoutChangingQueryState) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,11523,0); // Shriekhorn: three charge, tap/remove one, mill two.
    for(int id:{91,106,126})duel_test_add(1-owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();
    EXPECT_EQ(duel_test_counter(source,"charge"),-1); // A hand slot is not a permanent.
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    EXPECT_EQ(duel_test_counter(source,"charge"),3);EXPECT_EQ(duel_test_counter(source,"loyalty"),0);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      EXPECT_EQ(duel_test_counter(source,"charge"),3);
      auto state=observable_state();auto host=duel_host_capture();
      EXPECT_EQ(duel_test_counter(source,"charge"),3);EXPECT_EQ(duel_test_counter(source,"bogus"),-1);
      EXPECT_EQ(duel_test_counter({-1,0},"charge"),-1);EXPECT_EQ(duel_test_counter({2,0},"charge"),-1);
      EXPECT_EQ(duel_test_counter({owner,-1},"charge"),-1);EXPECT_EQ(duel_test_counter({owner,150},"charge"),-1);
      EXPECT_EQ(duel_test_counter(source,nullptr),-1);EXPECT_EQ(observable_state(),state);
      auto after=duel_host_capture();EXPECT_EQ(after.random_state,host.random_state);
      EXPECT_EQ(after.ticks,host.ticks);EXPECT_EQ(after.remaining_steps,host.remaining_steps);
      duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
      ASSERT_TRUE(duel_test_activate(source));
      EXPECT_EQ(duel_test_counter(source,"charge"),2);EXPECT_TRUE(duel_test_inspect(source).tapped);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_LIBRARY),3); // Cost paid before the effect.
      duel_test_resolve();EXPECT_EQ(duel_test_counter(source,"charge"),2);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_LIBRARY),1);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),2);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    }
  }
}
TEST(CounterObservation, GrowthCallbackReadsStaySeparateAndReplayWithoutMutation) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,19739,0); // Simic Ascendancy.
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    duel_test_prepare_fixture();
    EXPECT_EQ(duel_test_counter(source,"growth"),-1);
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    EXPECT_EQ(duel_test_counter(source,"growth"),0);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,target.card);
    ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_stack_size(),1);
    EXPECT_EQ(duel_test_counter(target,"plus1"),0);
    EXPECT_EQ(duel_test_counter(source,"growth"),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(pending.get());
      duel_test_resolve();EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_counter(target,"plus1"),1);
      EXPECT_EQ(duel_test_counter(source,"growth"),1);
      EXPECT_EQ(duel_test_counter(source,"charge"),0);
      EXPECT_EQ(duel_test_counter(source,"plus1"),0);
      auto state=observable_state();auto host=duel_host_capture();
      EXPECT_EQ(duel_test_counter(source,"growth"),1);
      auto after=duel_host_capture();EXPECT_EQ(after.random_state,host.random_state);
      EXPECT_EQ(after.ticks,host.ticks);EXPECT_EQ(after.remaining_steps,host.remaining_steps);
      EXPECT_EQ(observable_state(),state);duel_test_ai_roundtrip();
      EXPECT_EQ(duel_test_counter(source,"growth"),1);EXPECT_EQ(observable_state(),state);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    }
  }
}
TEST(CounterObservation, RealArcaneKiLoreAndPaidCounterCostsStayDistinctAcrossSnapshots) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto altar=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,7438,0);
    auto scroll=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,14620,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto arcane=duel_test_add(owner,DUEL_ZONE_HAND,7353,0); // Reach Through Mists, real U/Arcane/draw.
    for(int id:{91,106})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==2?1:0);
    EXPECT_EQ(duel_test_counter(altar,"ki"),0);EXPECT_EQ(duel_test_counter(scroll,"lore"),0);
    EXPECT_EQ(duel_test_counter(arcane,"ki"),-1);
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(ready.get());
      if(owner==0)duel_test_source_trigger_decision(owner,altar);
      ASSERT_TRUE(duel_test_cast(arcane));duel_test_resolve();
      EXPECT_EQ(duel_test_mana(owner,2),0);
      EXPECT_EQ(duel_test_counter(altar,"ki"),1);EXPECT_EQ(duel_test_counter(scroll,"lore"),1);
      EXPECT_EQ(duel_test_counter(altar,"lore"),0);EXPECT_EQ(duel_test_counter(scroll,"ki"),0);
      EXPECT_EQ(duel_test_counter(altar,"charge"),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==0?2:0);
      ASSERT_TRUE(duel_test_activate(altar));EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_counter(altar,"ki"),0);EXPECT_EQ(duel_test_counter(scroll,"lore"),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_TRUE(duel_test_inspect(altar).tapped);
      auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
      duel_test_resolve();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),4);
      auto token_state=observable_state();duel_test_restore(pending.get());duel_test_resolve();
      EXPECT_EQ(observable_state(),token_state);EXPECT_EQ(duel_test_counter(altar,"ki"),0);
      duel_test_set_mana(owner,0,3);duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,bear.card);
      ASSERT_TRUE(duel_test_activate(scroll));EXPECT_EQ(duel_test_inspect(bear).power,2);
      EXPECT_EQ(duel_test_mana(owner,0),0);duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(bear).power,3);EXPECT_EQ(duel_test_inspect(bear).toughness,3);
      auto state=observable_state();auto host=duel_host_capture();
      for(int n=0;n<3;++n) {EXPECT_EQ(duel_test_counter(altar,"ki"),0);EXPECT_EQ(duel_test_counter(scroll,"lore"),1);}
      auto after=duel_host_capture();EXPECT_EQ(after.random_state,host.random_state);
      EXPECT_EQ(after.ticks,host.ticks);EXPECT_EQ(after.remaining_steps,host.remaining_steps);
      EXPECT_EQ(observable_state(),state);duel_test_ai_roundtrip();
      EXPECT_EQ(duel_test_counter(scroll,"lore"),1);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(replay)EXPECT_EQ(observable_state(),result);else result=observable_state();
      duel_test_check_invariants();
    }
  }
}
TEST(CounterObservation, RealLoyaltyEntryAndActivationCostsReplayForBothControllers) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,9185,0); // Jace Beleren: starts three, +2 each player draws.
    for(int p:{0,1})for(int id:{91,106})duel_test_add(p,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    EXPECT_EQ(duel_test_counter(source,"loyalty"),3);EXPECT_EQ(duel_test_counter(source,"charge"),0);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      EXPECT_EQ(duel_test_counter(source,"loyalty"),3);
      duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);ASSERT_TRUE(duel_test_activate(source));
      EXPECT_EQ(duel_test_counter(source,"loyalty"),5);
      for(int p:{0,1})EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_LIBRARY),2);
      duel_test_resolve();EXPECT_EQ(duel_test_counter(source,"loyalty"),5);
      for(int p:{0,1})EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_LIBRARY),1);
      EXPECT_FALSE(duel_test_can_activate(source)); // Actual once-per-turn rule is retained.
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    }
  }
}
TEST(TriggerSourceSelection, LiveSourceDefersAcrossEarlierWindowsAndReplaysWithoutLegacyAmbiguity) {
  Refs refs;load_fixture(refs,"empty_main",123);
  auto victim=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,106,0);
  auto first=duel_test_add(0,DUEL_ZONE_HAND,12391,0); // Harvester of Souls, plus its same-display legacy.
  auto unrelated=duel_test_add(0,DUEL_ZONE_HAND,230,0); // Sol Ring.
  for(int id:{91,106,126,188,239,91})duel_test_add(0,DUEL_ZONE_LIBRARY,id,0);
  duel_test_prepare_fixture();
  ASSERT_TRUE(duel_test_cast(first));duel_test_resolve();
  duel_test_reset_death_history();
  duel_test_source_trigger_decision(0,first);duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);
  auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
  std::string result;
  for(int replay=0;replay<2;++replay) {
    if(replay)duel_test_restore(saved.get());
    ASSERT_TRUE(duel_test_cast(unrelated));duel_test_resolve();
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),6);
    duel_test_destroy(victim);
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),5);
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_HAND),1);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_TRUE(duel_test_inspect(first).in_play);
    if(!replay)result=observable_state();else EXPECT_EQ(observable_state(),result);
    duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),result);duel_test_check_invariants();
  }
}
TEST(OptionalTargetReceipt, RealCancellationAndMandatoryFallbackRetainPolicyAndSnapshotCounts) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto growth=duel_test_add(owner,DUEL_ZONE_HAND,97,0); // Giant Growth permits cancelling its cast target.
    auto stalker=duel_test_add(owner,DUEL_ZONE_HAND,8526,0); // Dream Stalker's own-permanent return is mandatory.
    duel_test_prepare_fixture();
    duel_test_optional_target_decision(owner,bear);
    EXPECT_FALSE(duel_test_cast(growth));EXPECT_EQ(duel_test_forced_target_choices(),0);
    EXPECT_TRUE(duel_test_inspect(growth).in_hand);EXPECT_EQ(duel_test_inspect(bear).power,2);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      EXPECT_EQ(duel_test_forced_target_choices(),0);
      duel_test_optional_target_decision(owner,bear);
      ASSERT_TRUE(duel_test_cast(stalker));duel_test_resolve();
      EXPECT_EQ(duel_test_forced_target_choices(),1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);EXPECT_TRUE(duel_test_inspect(stalker).in_play);
      int bears=0,growths=0;
      for(int n=0;n<2;++n) { int id=duel_test_zone_csvid(owner,DUEL_ZONE_HAND,n);bears+=id==106;growths+=id==97; }
      EXPECT_EQ(bears,1);EXPECT_EQ(growths,1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);
      if(!replay)result=observable_state();else EXPECT_EQ(observable_state(),result);
      duel_test_ai_roundtrip();EXPECT_EQ(duel_test_forced_target_choices(),1);
      EXPECT_EQ(observable_state(),result);duel_test_check_invariants();
    }
  }
}
TEST(OptionalTargetReceipt, DoneFinishesStriveWithoutCancelOrExtraPayment) {
  for (int owner : {0, 1}) for (bool choose_first : {false, true}) {
    SCOPED_TRACE(owner);
    SCOPED_TRACE(choose_first);
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    duel_test_set_turn(owner, 0);
    auto first = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    auto other = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    auto formation = duel_test_add(owner, DUEL_ZONE_HAND, 13836, 0);
    duel_test_prepare_fixture();
    duel_test_set_mana(owner, 0, 2);
    duel_test_set_mana(owner, 2, 2);
    duel_test_refresh();

    if (choose_first)
      duel_test_decision(DUEL_CHOICE_TARGET, owner, owner, first.card);
    duel_test_decision(DUEL_CHOICE_TARGET, owner, -1, -2);
    ASSERT_TRUE(duel_test_cast(formation));
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_resolve();
    duel_test_refresh();

    EXPECT_EQ(duel_test_mana(owner, 0), 2);
    EXPECT_EQ(duel_test_mana(owner, 2), 1);
    EXPECT_EQ(duel_test_inspect(first).power, choose_first ? 3 : 2);
    EXPECT_EQ(duel_test_inspect(other).power, 2);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 13836);
    duel_test_check_invariants();
  }
}
TEST(AuraEntry, RealDirectPositiveAuraEntryAttachesWithoutManaAndReplaysForBothControllers) {
  for(int owner:{0,1})for(int receiver:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(receiver,DUEL_ZONE_BATTLEFIELD,106,0);
    auto aura=duel_test_add(owner,DUEL_ZONE_HAND,112,0); // Holy Strength, +1/+2.
    auto removal=duel_test_add(1-owner,DUEL_ZONE_HAND,1096,0); // Naturalize, real 1G.
    duel_test_prepare_fixture();
    for(int player:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(player,color,0);
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(ready.get());
      duel_test_decision(DUEL_CHOICE_TARGET,owner,receiver,bear.card);
      manalinkeh_put_into_play(owner,aura.card); // Exact production entry used by library tutors.
      duel_test_refresh();
      EXPECT_TRUE(duel_test_inspect(aura).in_play);EXPECT_FALSE(duel_test_inspect(aura).in_hand);
      EXPECT_EQ(duel_test_inspect(bear).power,3);EXPECT_EQ(duel_test_inspect(bear).toughness,4);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1+(receiver==owner));
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      for(int player:{0,1})for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(player,color),0);
      duel_test_ai_roundtrip();EXPECT_EQ(duel_test_inspect(bear).power,3);
      duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,3,1);
      duel_test_decision(DUEL_CHOICE_TARGET,1-owner,owner,aura.card);
      ASSERT_TRUE(duel_test_cast(removal));duel_test_resolve();duel_test_refresh();
      EXPECT_FALSE(duel_test_inspect(aura).in_play);
      EXPECT_EQ(duel_test_inspect(bear).power,2);EXPECT_EQ(duel_test_inspect(bear).toughness,2);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),112);
      EXPECT_EQ(duel_test_mana(1-owner,0),0);EXPECT_EQ(duel_test_mana(1-owner,3),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(replay)EXPECT_EQ(observable_state(),result);else result=observable_state();
      duel_test_check_invariants();
    }
  }
}

TEST(ActivationModeIntent, MenusAutomaticValuesAndManaFallbacksStayDistinctAcrossSnapshots) {
  for(int owner:{0,1})for(int budget:{0,3}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4138,0); // Heart Warden: mana or {2}/sacrifice/draw.
    for(int id:{91,106})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==0?budget:0);
    duel_test_refresh();duel_test_activation_mode_decision(owner,source,"Sac & draw a card",3,1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_activate(source));
      EXPECT_EQ(duel_test_finish_activation_mode(),budget?1:0);
      if(budget) {
        EXPECT_EQ(duel_test_stack_size(),1);EXPECT_EQ(duel_test_mana(owner,0),1);
        EXPECT_FALSE(duel_test_inspect(source).in_play);duel_test_resolve();
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),1);
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
      } else {
        EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,3),1);
        EXPECT_TRUE(duel_test_inspect(source).in_play);EXPECT_TRUE(duel_test_inspect(source).tapped);
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),2);
      }
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(!replay)result=observable_state();else EXPECT_EQ(observable_state(),result);
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),result);duel_test_check_invariants();
    }
  }
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto canopy=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,8945,0);
    duel_test_prepare_fixture();for(int c=0;c<6;++c)duel_test_set_mana(owner,c,0);duel_test_refresh();
    duel_test_activation_mode_decision(owner,canopy,"Sac and draw a card",3,1);
    ASSERT_TRUE(duel_test_activate(canopy));EXPECT_LT(duel_test_finish_activation_mode(),1);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,3),1);EXPECT_EQ(duel_test_life(owner),19);
    duel_test_check_invariants();
    load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto backwoods=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,12194,0);
    auto victim=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    duel_test_prepare_fixture();for(int c=0;c<6;++c)duel_test_set_mana(owner,c,0);duel_test_refresh();
    duel_test_activation_mode_decision(owner,backwoods,"Sac crit & draw",0,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,victim.card); // Conditional on selecting the value mode.
    ASSERT_TRUE(duel_test_activate(backwoods));EXPECT_EQ(duel_test_finish_activation_mode(),0);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,0),1);
    EXPECT_TRUE(duel_test_inspect(victim).in_play);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_check_invariants();
  }
}
TEST(ActivationModeIntent, OptionalHybridPaymentSelectsActualVectorOrCancels) {
  Refs refs;
  load_fixture(refs,"empty_main",123);
  duel_test_set_turn(0,0);
  auto source=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,19335,0); // Dimir Locket.
  duel_test_add(0,DUEL_ZONE_LIBRARY,91,0);
  duel_test_add(0,DUEL_ZONE_LIBRARY,188,0);
  duel_test_prepare_fixture();
  // Supply two genuinely payable bundles; the observer's negative branch
  // must not depend on counting the Locket's own unavailable mana.
  for(int color=0;color<6;++color)duel_test_set_mana(0,color,color==2?5:color==1?1:0);
  duel_test_refresh();
  auto funded=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(
      duel_test_capture(),duel_test_free_snapshot);

  duel_test_activation_mode_decision(0,source,"Draw 2 cards",2,1);
  duel_test_activation_mode_payment(0,4u<<(4*2));
  ASSERT_TRUE(duel_test_activate(source));
  EXPECT_EQ(duel_test_finish_activation_mode(),1);
  EXPECT_EQ(duel_test_stack_size(),1);
  EXPECT_EQ(duel_test_mana(0,2),1);
  EXPECT_EQ(duel_test_mana(0,1),1);
  EXPECT_FALSE(duel_test_inspect(source).in_play);
  duel_test_resolve();
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_HAND),2);
  EXPECT_EQ(duel_test_finish_choice_plan(),0);

  duel_test_restore(funded.get());
  duel_test_activation_mode_decision(0,source,"Draw 2 cards",2,1);
  duel_test_activation_mode_payment(0,4u<<(4*5)); // Deliberately absent observer control.
  EXPECT_FALSE(duel_test_activate(source));
  EXPECT_LT(duel_test_finish_activation_mode(),-1);
  EXPECT_EQ(duel_test_stack_size(),0);
  EXPECT_TRUE(duel_test_inspect(source).in_play);
  EXPECT_FALSE(duel_test_inspect(source).tapped);
  EXPECT_EQ(duel_test_mana(0,2),5);
  EXPECT_EQ(duel_test_mana(0,1),1);
  EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_LIBRARY),2);
  EXPECT_EQ(duel_test_finish_choice_plan(),0);
  duel_test_check_invariants();
}
TEST(ActivationHeuristics, ManaMarkerDoesNotResolveNonmanaModesAcrossResetAndSnapshots) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    EXPECT_EQ(tapped_for_mana_color,-1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,8130,0); // Skarrg.
    auto ally=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto twiddle=duel_test_add(owner,DUEL_ZONE_HAND,256,0);
    duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,0);
    duel_test_refresh();
    auto clean=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(duel_test_activate(source)); // Only the actual Add C mode is affordable.
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,0),1);
    EXPECT_TRUE(duel_test_inspect(source).tapped);EXPECT_EQ(tapped_for_mana_color,0);
    auto mana=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    duel_test_restore(clean.get());EXPECT_EQ(tapped_for_mana_color,-1);
    duel_test_restore(mana.get());EXPECT_EQ(tapped_for_mana_color,0);
    // Real untap, then a real paid nonmana activation in the same game.
    duel_test_set_mana(owner,2,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);
    ASSERT_TRUE(duel_test_cast(twiddle));
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);duel_test_resolve();
    EXPECT_FALSE(duel_test_inspect(source).tapped);
    duel_test_set_mana(owner,3,1);duel_test_set_mana(owner,4,1);
    duel_test_activation_mode_decision(owner,source,"Pump a creature",0,0);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,ally.card);
    auto before=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(before.get());
      ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_finish_activation_mode(),1);
      EXPECT_EQ(duel_test_stack_size(),1);EXPECT_EQ(duel_test_inspect(ally).power,2);
      EXPECT_EQ(duel_test_mana(owner,3),0);EXPECT_EQ(duel_test_mana(owner,4),0);
      EXPECT_TRUE(duel_test_inspect(source).tapped);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
      duel_test_resolve();EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_inspect(ally).power,3);EXPECT_EQ(duel_test_inspect(ally).toughness,3);
      if(!replay)result=observable_state();else EXPECT_EQ(observable_state(),result);
      duel_test_restore(pending.get());duel_test_resolve();EXPECT_EQ(observable_state(),result);
      duel_test_check_invariants();
    }
    // Seed the next fixture with the real mana receipt, proving reset isolation.
    duel_test_restore(mana.get());EXPECT_EQ(tapped_for_mana_color,0);
    load_fixture(refs,"empty_main",123);EXPECT_EQ(tapped_for_mana_color,-1);
  }
}
TEST(ActivationHeuristics, ManaBatteryHostOptionsSurviveQueriesAndPendingSnapshots) {
  for(int owner:{0,1})for(int id:{580,584,662,765,852,4516}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,id,0);
    duel_test_prepare_fixture();
    for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?10:0);
    duel_test_refresh();
    // The query parses both menu strings before it displays any menu.
    ASSERT_TRUE(duel_test_can_activate(source));
    EXPECT_EQ(duel_test_counter(source,"charge"),0);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,0),10);
    duel_test_activation_mode_decision(owner,source,"Charge battery (add counter).",0,1);
    ASSERT_TRUE(duel_test_activate(source));ASSERT_EQ(duel_test_finish_activation_mode(),1);
    EXPECT_EQ(duel_test_stack_size(),1);EXPECT_TRUE(duel_test_inspect(source).tapped);
    EXPECT_EQ(duel_test_counter(source,"charge"),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(pending.get());
      duel_test_resolve();EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_counter(source,"charge"),1);
      EXPECT_EQ(duel_test_mana(owner,0),id==4516?9:8);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    }
  }
}
TEST(ActivationHeuristics, DisabledGraveyardModeDoesNotPromptBeforeTradingPostChoice) {
  for(int owner:{0,1})for(int nonartifact_grave:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,12632,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0); // Grizzly Bears enables the creature cost; Post is the only artifact.
    duel_test_add(owner,DUEL_ZONE_HAND,145,0); // Lightning Bolt; discard mode is also legal.
    duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);
    if(nonartifact_grave)duel_test_add(owner,DUEL_ZONE_GRAVEYARD,145,0);
    duel_test_prepare_fixture();
    for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?1:0);
    duel_test_refresh();
    duel_test_activation_mode_decision(owner,source,"Draw a card.",0,0);
    if(owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string result;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_can_activate(source));ASSERT_TRUE(duel_test_activate(source));
      ASSERT_EQ(duel_test_finish_activation_mode(),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_FALSE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1+nonartifact_grave);
      duel_test_resolve();EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);
      EXPECT_EQ(duel_test_life(owner),20);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(!replay)result=observable_state();else EXPECT_EQ(observable_state(),result);
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),result);duel_test_check_invariants();
    }
  }
}
TEST(CastAnnouncement, RealHistoryAndCounterResolutionSurviveBothSnapshotBoundaries) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,12461,0); // Second Guess.
    auto precursor=duel_test_add(1-owner,DUEL_ZONE_HAND,514,0); // Ornithopter.
    auto parent=duel_test_add(1-owner,DUEL_ZONE_HAND,106,0); // Grizzly Bears.
    duel_test_prepare_fixture();
    for(int player:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(player,color,10);
    duel_test_refresh();
    EXPECT_EQ(manalinkeh_get_storm_count(),0);
    ASSERT_TRUE(duel_test_cast(precursor));duel_test_resolve();
    EXPECT_EQ(manalinkeh_get_storm_count(),1);
    ASSERT_TRUE(duel_test_cast(parent));ASSERT_EQ(duel_test_stack_size(),1);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> before(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(duel_test_announce_spell(parent));
    EXPECT_EQ(manalinkeh_get_storm_count(),2);EXPECT_EQ(duel_test_stack_size(),1);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> after(duel_test_capture(),duel_test_free_snapshot);
    std::string resolved;
    for(int replay=0;replay<3;++replay) {
      if(replay==1)duel_test_restore(after.get());
      if(replay==2) {duel_test_restore(before.get());ASSERT_TRUE(duel_test_announce_spell(parent));}
      ASSERT_TRUE(duel_test_cast_response(source));EXPECT_EQ(duel_test_stack_size(),2);
      duel_test_resolve_response();
      EXPECT_EQ(manalinkeh_get_storm_count(),3); // No second announcement of the parent.
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_FALSE(duel_test_inspect(parent).in_play);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      if(!replay)resolved=observable_state();else EXPECT_EQ(observable_state(),resolved);
    }
  }
}
TEST(CastAnnouncement, RealResponseParentContextSupportsRecursiveCounterCopiesAndReplay) {
  for(int owner:{0,1})for(bool paid:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" paid="<<paid);
    int defender=1-owner;
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(defender,0);
    auto precursor=duel_test_add(defender,DUEL_ZONE_HAND,514,0);
    auto parent=duel_test_add(defender,DUEL_ZONE_HAND,999,0); // Concentrate.
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,6540,0); // Hindering Touch, tax2.
    for(int csvid:{106,91,188})duel_test_add(defender,DUEL_ZONE_LIBRARY,csvid,0);
    duel_test_prepare_fixture();ASSERT_TRUE(duel_test_cast(precursor));duel_test_resolve();
    duel_test_set_mana(defender,0,2);duel_test_set_mana(defender,2,2);
    ASSERT_TRUE(duel_test_cast(parent));ASSERT_TRUE(duel_test_announce_spell(parent));
    ASSERT_EQ(manalinkeh_get_storm_count(),2);
    for(int player:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(player,color,0);
    duel_test_set_mana(defender,0,paid?6:2);
    duel_test_set_mana(owner,0,3);duel_test_set_mana(owner,2,1);
    ASSERT_TRUE(duel_test_cast_response(source));EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,2),0);
    for(int copy=0;copy<(paid?2:1);++copy)duel_test_decision(DUEL_CHOICE_DIALOG,defender,0,-1);
    auto before=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> announced(nullptr,duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<3;++replay) {
      if(replay==1)duel_test_restore(before.get());
      if(replay==2)duel_test_restore(announced.get());
      if(replay!=2)ASSERT_TRUE(duel_test_announce_spell(source));
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(manalinkeh_get_storm_count(),3);
      EXPECT_EQ(duel_test_mana(defender,0),paid?2:0);
      EXPECT_EQ(duel_test_stack_size(),paid?2:1);
      EXPECT_EQ(duel_test_zone_count(defender,DUEL_ZONE_GRAVEYARD),paid?0:1);
      if(!paid)EXPECT_EQ(duel_test_zone_csvid(defender,DUEL_ZONE_GRAVEYARD,0),999);
      if(!replay)announced.reset(duel_test_capture());
      if(paid) {
        duel_test_decision(DUEL_CHOICE_DIALOG,defender,0,-1);
        duel_test_resolve_response();
      } else duel_test_resolve();
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_mana(defender,0),0);EXPECT_EQ(manalinkeh_get_storm_count(),3);
      EXPECT_EQ(duel_test_zone_count(defender,DUEL_ZONE_LIBRARY),paid?0:3);
      EXPECT_EQ(duel_test_zone_count(defender,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
      if(!replay)completed=observable_state();else EXPECT_EQ(observable_state(),completed);
      duel_test_ai_roundtrip();EXPECT_EQ(observable_state(),completed);
    }
  }
}
TEST(CastAnnouncement, ActivationResponseUsesTheHeldSpellAndRealMorphPayment) {
  for (int owner : {0, 1}) {
    const int opponent = 1 - owner;
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 6457, 0); // Voidmage Apprentice.
    auto parent = duel_test_add(opponent, DUEL_ZONE_HAND, 106, 0); // Grizzly Bears.
    duel_test_prepare_fixture();
    duel_host_present_ai_dialogs(1);
    duel_test_set_turn(owner, 0);
    duel_test_set_mana(owner, 0, 3);
    duel_test_set_mana(owner, 2, 1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_TRUE(duel_test_cast(source));
    duel_test_resolve();
    ASSERT_EQ(duel_test_finish_choice_plan(), 0);
    ASSERT_EQ(duel_test_inspect(source).power, 2);

    duel_test_set_turn(opponent, 0);
    duel_test_set_mana(opponent, 0, 1);
    duel_test_set_mana(opponent, 3, 1);
    ASSERT_TRUE(duel_test_cast(parent));
    ASSERT_EQ(duel_test_stack_size(), 1);
    duel_test_set_mana(owner, 0, 2);
    duel_test_set_mana(owner, 2, 1);
    duel_test_refresh();
    EXPECT_FALSE(duel_test_activate_response(source));
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_inspect(source).power, 2);
    EXPECT_EQ(duel_test_mana(owner, 2), 1);

    duel_test_set_mana(owner, 2, 2);
    duel_test_refresh();
    ASSERT_TRUE(duel_test_activate_response(source));
    duel_test_resolve();
    EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(duel_test_inspect(source).power, 1);
    EXPECT_EQ(duel_test_mana(owner, 0), 0);
    EXPECT_EQ(duel_test_mana(owner, 2), 0);
    ASSERT_EQ(duel_test_zone_count(opponent, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(opponent, DUEL_ZONE_GRAVEYARD, 0), 106);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
  }
}
TEST(CastAnnouncement, StackObserverKeepsAbilityAfterSourceSacrifice) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,10880,DUEL_STATE_UNTAPPED); // Bloodthrone Vampire.
    auto other=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    if(owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
    ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_FALSE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_stack_size(),1); // The ability survives its sacrificed source.
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(pending.get());
      EXPECT_EQ(duel_test_stack_size(),1);duel_test_resolve();
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_TRUE(duel_test_inspect(other).in_play);
      EXPECT_EQ(duel_test_inspect(other).power,2);EXPECT_EQ(duel_test_inspect(other).toughness,2);
      if(!replay)completed=observable_state();else EXPECT_EQ(observable_state(),completed);
    }
  }
}
TEST(CastAnnouncement, NullPromptSpellUsesRealTargetSelectionAndSnapshotReplay) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,8571,0); // Ground Rift omits its prompt key.
    auto flyer=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,514,DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();duel_test_set_mana(owner,4,1);duel_test_refresh();
    EXPECT_FALSE(duel_test_can_cast(source)); // The null prompt does not relax targeting.
    auto target=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();duel_test_refresh();
    ASSERT_TRUE(duel_test_can_cast(source));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,target.player,target.card);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    std::string resolved;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_cast(source));
      EXPECT_EQ(duel_test_mana(owner,4),0);EXPECT_FALSE(duel_test_inspect(source).in_hand);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      duel_test_resolve();
      EXPECT_TRUE(duel_test_inspect(target).in_play);EXPECT_TRUE(duel_test_inspect(flyer).in_play);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
      if(!replay)resolved=observable_state();else EXPECT_EQ(observable_state(),resolved);
    }
  }
}
TEST(CharacteristicValues, ScriptedXUsesActualPaymentAndSpellResolutionForBothControllers) {
  for(int owner:{0,1})for(int x:{0,3,8}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,980,0); // Blaze: XR.
    duel_test_prepare_fixture();for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?12:c==4?1:0);duel_test_refresh();
    duel_test_decision(DUEL_CHOICE_X,owner,x,-1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    EXPECT_TRUE(duel_host_choice_ready(DUEL_CHOICE_X,owner));
    EXPECT_FALSE(duel_host_choice_ready(DUEL_CHOICE_X,1-owner));
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_mana(owner,0),12-x);EXPECT_EQ(duel_test_mana(owner,4),0);
    EXPECT_FALSE(duel_host_choice_ready(DUEL_CHOICE_X,owner));duel_test_resolve();
    EXPECT_EQ(duel_test_life(1-owner),20-x);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    auto after=observable_state();duel_test_restore(saved.get());
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();EXPECT_EQ(observable_state(),after);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(CharacteristicValues, ScriptedXCreatesRealEntryCountersIncludingZero) {
  for(int owner:{0,1})for(int x:{0,1,5}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,5585,0); // Ivy Elemental: XG.
    duel_test_prepare_fixture();for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?10:c==3?1:0);duel_test_refresh();
    duel_test_decision(DUEL_CHOICE_X,owner,x,-1);ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    EXPECT_EQ(duel_test_mana(owner,0),10-x);EXPECT_EQ(duel_test_mana(owner,3),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    auto state=duel_test_inspect(source);EXPECT_EQ(state.in_play,x!=0);
    if(x) {EXPECT_EQ(state.power,x);EXPECT_EQ(state.toughness,x);EXPECT_EQ(state.plus1_counters,x);}
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),x==0?1:0);
  }
}
TEST(CharacteristicValues, ScriptedMultiXUsesNormalManaPaymentIncludingZero) {
  for(int owner:{0,1})for(int count:{2,3})for(int x:{0,2,4})for(int fizzled:{-1,0}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?20:0);duel_test_refresh();g_max_x_value=-1;g_spell_fizzled=fizzled;
    duel_test_decision(DUEL_CHOICE_X,owner,x,-1);
    EXPECT_EQ(manalinkeh_charge_mana_for_multi_x(owner,0,count),count*x);
    EXPECT_EQ(g_spell_fizzled,fizzled);
    EXPECT_EQ(duel_test_mana(owner,0),20-count*x);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),0);
  }
}
TEST(CharacteristicValues, PlannedXDoesNotInterceptFixedCostsOrAiPolicyAndSurvivesSnapshots) {
  Refs refs;load_fixture(refs,"empty_main",123);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,106,0);duel_test_prepare_fixture();
  duel_test_decision(DUEL_CHOICE_X,0,3,-1);
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
  EXPECT_TRUE(duel_host_choice_ready(DUEL_CHOICE_X,0));duel_host_set_ai_choices(1);
  EXPECT_FALSE(duel_host_choice_ready(DUEL_CHOICE_X,0));duel_host_set_ai_choices(0);
  ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();EXPECT_TRUE(duel_host_choice_ready(DUEL_CHOICE_X,0));
  EXPECT_EQ(duel_test_finish_choice_plan(),1);duel_test_restore(saved.get());
  EXPECT_TRUE(duel_host_choice_ready(DUEL_CHOICE_X,0));EXPECT_EQ(duel_host_choose_x(0,3),3);EXPECT_EQ(duel_test_finish_choice_plan(),0);
}
TEST(CharacteristicValues, OutsideBattlefieldUsesCurrentCountsWithoutCreatingCards) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto initial=observable_state();
  EXPECT_EQ(duel_test_base_power(0,7682),4); // Kiyomaro: cards in its owner's hand.
  EXPECT_EQ(duel_test_base_toughness(0,7682),4);
  EXPECT_EQ(duel_test_base_power(0,15938),4); // Sage of Ancient Lore.
  EXPECT_EQ(duel_test_base_power(0,15939),8); // Werewolf: all players' hands.
  EXPECT_EQ(duel_test_base_power(0,14169),0); // Seraph: creatures you control.
  EXPECT_EQ(duel_test_base_power(0,15842),0); // Westvale Cult Leader.
  EXPECT_EQ(duel_test_base_power(0,20952),0); // Anax: devotion to red.
  EXPECT_EQ(observable_state(),initial);
  duel_test_add(0,DUEL_ZONE_BATTLEFIELD,9640,0); // Pyre Charger contributes RR.
  duel_test_prepare_fixture();
  EXPECT_EQ(duel_test_base_power(0,14169),1);
  EXPECT_EQ(duel_test_base_toughness(0,15842),1);
  EXPECT_EQ(duel_test_base_power(0,20952),2);
  EXPECT_EQ(duel_test_base_power(0,7682),4);
  EXPECT_EQ(duel_test_base_toughness(0,15939),8);
}
TEST(CharacteristicValues, NullBindingDoesNotCallAnAbsentCharacteristicCallback) {
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto initial=observable_state();
  // Imported placeholders retain null bindings; this verifies query safety,
  // not implementation of their missing printed abilities.
  EXPECT_EQ(duel_test_base_power(0,8740),0);
  EXPECT_EQ(duel_test_base_toughness(0,8740),0);
  EXPECT_EQ(observable_state(),initial);
}
TEST(SummoningSickness, SuspendHasteEndsOnControlLoss) {
  Refs refs; load_fixture(refs,"empty_main",123);
  auto creature=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,149,DUEL_STATE_SICK); // Llanowar Elves
  auto control=duel_test_add(1,DUEL_ZONE_HAND,44,0); // Control Magic
  auto effect=duel_test_suspend_haste(creature);
  duel_test_prepare_fixture();
  EXPECT_TRUE(duel_test_can_activate(creature));
  duel_test_cleanup(); duel_test_refresh();
  EXPECT_TRUE(duel_test_can_activate(creature))<<"Suspend haste survives cleanup";
  duel_test_set_turn(1,0);
  duel_test_decision(DUEL_CHOICE_TARGET,1,creature.player,creature.card);
  ASSERT_TRUE(duel_test_cast(control)); duel_test_resolve(); duel_test_refresh();
  DuelTestRef stolen={1,-1};
  for(int i=0;i<150;++i) {
    auto c=duel_test_inspect({1,i});
    if(c.in_play && c.csvid==149)stolen.card=i;
  }
  ASSERT_GE(stolen.card,0);
  EXPECT_FALSE(duel_test_inspect(effect).in_play);
  EXPECT_FALSE(duel_test_can_activate(stolen));
  EXPECT_FALSE(duel_test_attack(stolen));
  duel_test_destroy(control); duel_test_refresh();
  DuelTestRef returned={0,-1};
  for(int i=0;i<150;++i) {
    auto c=duel_test_inspect({0,i});
    if(c.in_play && c.csvid==149)returned.card=i;
  }
  ASSERT_GE(returned.card,0);
  EXPECT_FALSE(duel_test_can_activate(returned))<<"Regaining control must not revive the expired grant";
  EXPECT_FALSE(duel_test_attack(returned));
  duel_test_finish_decisions(); duel_test_check_invariants();
}
class TemplateTest:public testing::Test {
 const Template *spec;
 public: explicit TemplateTest(const Template *s):spec(s){}
 void TestBody() override {
  SCOPED_TRACE(std::string(spec->name)+" CSVID "+std::to_string(spec->csvid)+" Oracle "+spec->oracle_id);
  Refs refs; load_fixture(refs,"empty_main",123);
  auto card=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,spec->csvid,0); auto c=duel_test_inspect(card);
  EXPECT_EQ(c.power,spec->power); EXPECT_EQ(c.toughness,spec->toughness); EXPECT_TRUE(c.in_play);
  auto saved=duel_test_capture(); duel_test_cleanup(); duel_test_ai_roundtrip(); duel_test_restore(saved);
  EXPECT_EQ(duel_test_inspect(card).power,spec->power); duel_test_free_snapshot(saved);
  duel_test_check_invariants(); duel_test_finish_decisions();
 }
};
class SmokeTest:public testing::Test {
 const Smoke *spec;
 public: explicit SmokeTest(const Smoke *s):spec(s){}
 void TestBody() override {
  SCOPED_TRACE(std::string(spec->name)+" CSVID "+std::to_string(spec->csvid));
  Refs refs; load_fixture(refs,"stocked_zones",123);
  auto card=duel_test_add(0,DUEL_ZONE_HAND,spec->csvid,0);
  EXPECT_EQ(duel_test_inspect(card).csvid,spec->csvid);
  auto saved=duel_test_capture(); duel_test_ai_roundtrip(); duel_test_cleanup(); duel_test_restore(saved);
  EXPECT_EQ(duel_test_inspect(card).csvid,spec->csvid);
  duel_test_free_snapshot(saved); duel_test_check_invariants(); duel_test_finish_decisions();
 }
};
class BindingTest:public testing::Test {
 const Smoke *spec;
 public: explicit BindingTest(const Smoke *s):spec(s){}
 void TestBody() override {
  SCOPED_TRACE(std::string(spec->name)+" CSVID "+std::to_string(spec->csvid));
  EXPECT_TRUE(duel_test_handler_matches_override(spec->csvid));
 }
};
class AITest:public testing::Test {
 unsigned seed;
 public:explicit AITest(unsigned s):seed(s){}
 void TestBody() override {
  SCOPED_TRACE("AI seed "+std::to_string(seed));
  Refs refs;load_fixture(refs,"stocked_zones",seed);duel_test_prepare_fixture();
  for(int p=0;p<2;++p)for(int n=0;n<80;++n)duel_test_add(p,DUEL_ZONE_LIBRARY,n%3?91:106,0);
  std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
  auto initial=observable_state();
  duel_test_ai_turns(4);auto result=observable_state();
  EXPECT_NE(result,initial)<<"The AI made no observable progress";
  duel_test_restore(saved.get());EXPECT_EQ(observable_state(),initial);
  duel_test_ai_turns(4);EXPECT_EQ(observable_state(),result)<<"AI search changed a caller-owned fixture snapshot";
  duel_test_finish_decisions();std::cout<<"OBSERVATION: "<<result<<'\n';
 }
};
// OUT-ONLY: root integrates/red-greens after the engine19 valid7 pair gate.
// One new TEST/suite; no author compilation or execution. No selector bypass
// by card name, fabricated target, changed cancellation flag, or fake phase.
static bool prepare_paid_clock_selector_control(int owner, bool nonempty,
                                                DuelTestRef* clock_out) {
  Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
  for(int p:{0,1})for(int i=0;i<6;++i)duel_test_add(p,DUEL_ZONE_LIBRARY,91,0);
  *clock_out=duel_test_add(owner,DUEL_ZONE_HAND,7607,0); // Printed {4}.
  if(nonempty)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
  // A subsequent legal action is already present in the original fixture.
  // This HAND creature must not count as an eligible in-play permanent.
  duel_test_add(1-owner,DUEL_ZONE_HAND,106,0);
  duel_test_add(1-owner,DUEL_ZONE_HAND,88,0); // Printed {G} instant Fog.
  duel_test_prepare_fixture();
  for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
  duel_test_set_mana(owner,0,4);
  if(!duel_test_cast(*clock_out) || duel_test_stack_size()!=1)return false;
  for(int c=0;c<6;++c)if(duel_test_mana(owner,c)!=0)return false;
  duel_test_resolve();
  return duel_test_inspect(*clock_out).in_play && duel_test_finish_choice_plan()==0;
}

TEST(EmptyTargetSelection, PaidClockDeclineKeepsEmptyNonemptyReplayAndSubsequentActions) {
  for(int owner:{0,1})for(bool nonempty:{false,true}) {
    SCOPED_TRACE(owner);
    SCOPED_TRACE(nonempty);
    const int active=1-owner;
    DuelTestRef clock{};
    ASSERT_TRUE(prepare_paid_clock_selector_control(owner,nonempty,&clock));
    ASSERT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
    ASSERT_EQ(duel_test_zone_count(active,DUEL_ZONE_BATTLEFIELD),nonempty?1:0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(active));
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(
        duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay:{0,1}) {
      if(replay){duel_test_restore(ready.get());duel_test_ai_roundtrip();}
      // Actual active-player choice: decline paying2 life.
      duel_test_decision(DUEL_CHOICE_DIALOG,active,1,-1);
      if(nonempty) {
        auto chosen=duel_test_permanent_at(active,0);
        ASSERT_EQ(duel_test_inspect(chosen).csvid,106);
        // Nonempty must still consult the real mandatory selector: refusal
        // validates the fallback and increments the actual forced-choice count.
        duel_test_optional_target_decision(active,chosen);
      }
      // EMPTY: deliberately no target/cancel/optional-target plan. There is
      // still an opposing Clock in play and a Bear in hand, so the bridge must
      // use the complete real zone/controller/type predicate, not a shortcut.
      ASSERT_TRUE(duel_test_upkeep_step(active));
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_forced_target_choices(),nonempty?1:0);
      EXPECT_EQ(duel_test_life(owner),20);EXPECT_EQ(duel_test_life(active),20);
      EXPECT_EQ(duel_test_zone_count(active,DUEL_ZONE_BATTLEFIELD),0);
      ASSERT_EQ(duel_test_zone_count(active,DUEL_ZONE_HAND),nonempty?3:2);
      int bears=0,fogs=0;
      for(int i=0;i<duel_test_zone_count(active,DUEL_ZONE_HAND);++i) {
        int csvid=duel_test_zone_csvid(active,DUEL_ZONE_HAND,i);
        if(csvid==106)++bears;else {EXPECT_EQ(csvid,88);++fogs;}
      }
      EXPECT_EQ(bears,nonempty?2:1);EXPECT_EQ(fogs,1);
      EXPECT_TRUE(duel_test_inspect(clock).in_play);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),6);
      EXPECT_EQ(duel_test_zone_count(active,DUEL_ZONE_LIBRARY),6);
      if(!replay)completed=observable_state();
      else EXPECT_EQ(observable_state(),completed);
      EXPECT_FALSE(duel_test_upkeep_step(active));
      EXPECT_EQ(observable_state(),completed);
    }
    // A real exactly-paid instant in the actual completed upkeep. The hand
    // Bear stays out of play throughout; no manufactured main phase/turn.
    DuelTestRef followup{};bool found_fog=false;
    for(int i=0;i<duel_test_zone_count(active,DUEL_ZONE_HAND);++i) {
      auto candidate=duel_test_hand_at(active,i);
      if(duel_test_inspect(candidate).csvid==88){followup=candidate;found_fog=true;break;}
    }
    ASSERT_TRUE(found_fog);ASSERT_EQ(duel_test_inspect(followup).csvid,88);
    duel_test_set_mana(active,3,1);
    ASSERT_TRUE(duel_test_cast(followup));EXPECT_EQ(duel_test_stack_size(),1);
    EXPECT_EQ(duel_test_mana(active,3),0);
    duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_zone_count(active,DUEL_ZONE_BATTLEFIELD),0);
    EXPECT_EQ(duel_test_zone_count(active,DUEL_ZONE_HAND),nonempty?2:1);
    for(int i=0;i<duel_test_zone_count(active,DUEL_ZONE_HAND);++i)
      EXPECT_EQ(duel_test_zone_csvid(active,DUEL_ZONE_HAND,i),106);
    EXPECT_EQ(duel_test_zone_count(active,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_zone_csvid(active,DUEL_ZONE_GRAVEYARD,0),88);
    EXPECT_TRUE(duel_test_inspect(clock).in_play);
    EXPECT_EQ(duel_test_life(owner),20);EXPECT_EQ(duel_test_life(active),20);
    duel_test_finish_decisions();duel_test_check_invariants();
  }
}

static const Setup input_control_0_cards[] = {{"source",0,0,13740,0},{"host",1,0,106,0},{"library_0_0",0,2,91,0},{"library_0_1",0,2,91,0},{"library_0_2",0,2,91,0},{"library_1_0",1,2,91,0},{"library_1_1",1,2,91,0},{"library_1_2",1,2,91,0},{"wrong_host",1,1,106,0}};
static const Step input_control_0_steps[] = {{"turn","","","",1,0,0,0,0},{"present_ai_dialogs","","","",0,1,0,0,0},{"set_mana","","","",1,1,0,0,0},{"set_mana","","","",1,0,0,0,1},{"set_mana","","","",1,0,0,0,2},{"set_mana","","","",1,1,0,0,3},{"set_mana","","","",1,0,0,0,4},{"set_mana","","","",1,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"cast","host","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","sick",0,1,0,0,0},{"advance_turn","","","",0,0,0,0,0},{"present_ai_dialogs","","","",0,1,0,0,0},{"set_mana","","","",0,1,0,0,0},{"set_mana","","","",0,0,0,0,1},{"set_mana","","","",0,0,0,0,2},{"set_mana","","","",0,1,0,0,3},{"set_mana","","","",0,0,0,0,4},{"set_mana","","","",0,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"can_cast","source","","",0,1,0,0,0},{"choose_target","host","","",0,0,0,0,0},{"cast","source","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,0,0,0,0},{"assert_zone","","","",0,1,0,0,0},{"refresh","","","",0,0,0,0,0},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"advance_turn","","","",0,0,0,0,0},{"assert_card","host","","sick",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"can_activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"can_activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"can_activate_granted_mana","host","host","",0,0,0,0,0},{"activate_granted_mana","host","host","",0,0,0,0,0},{"can_activate_granted_mana","source","source","",0,0,0,0,0},{"activate_granted_mana","source","source","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"can_activate_granted_mana","host","source","",0,1,0,0,0},{"capture","","","",0,0,0,0,0},{"choose_color","","","",1,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,1,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"restore","","","",0,0,0,0,0},{"ai_roundtrip","","","",0,0,0,0,0},{"choose_color","","","",1,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,1,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"destroy","source","","",0,0,0,0,0},{"resolve","","","",0,0,0,0,0},{"refresh","","","",0,0,0,0,0},{"assert_card","source","","in_play",0,0,0,0,0},{"assert_zone_multiplicity","","","",0,1,3,13740,0},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_mana","","","",1,1,0,0,3},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0}};
static const Case input_control_0 = {"GrantedManaControl_0_fresh","Karametra's Favor","fc3e48c9-e303-435c-bdb1-7dc7881a9858","Enchant creature\nWhen this Aura enters, draw a card.\nEnchanted creature has \"{T}: Add one mana of any color.\"","empty_main",123,input_control_0_cards,9,input_control_0_steps,108};
static const Setup input_control_1_cards[] = {{"source",0,0,13740,0},{"host",1,1,106,8},{"library_0_0",0,2,91,0},{"library_0_1",0,2,91,0},{"library_0_2",0,2,91,0},{"library_1_0",1,2,91,0},{"library_1_1",1,2,91,0},{"library_1_2",1,2,91,0},{"wrong_host",1,1,106,0}};
static const Step input_control_1_steps[] = {{"set_mana","","","",1,0,0,0,0},{"set_mana","","","",1,0,0,0,1},{"set_mana","","","",1,0,0,0,2},{"set_mana","","","",1,0,0,0,3},{"set_mana","","","",1,0,0,0,4},{"set_mana","","","",1,0,0,0,5},{"turn","","","",0,0,0,0,0},{"present_ai_dialogs","","","",0,1,0,0,0},{"set_mana","","","",0,1,0,0,0},{"set_mana","","","",0,0,0,0,1},{"set_mana","","","",0,0,0,0,2},{"set_mana","","","",0,1,0,0,3},{"set_mana","","","",0,0,0,0,4},{"set_mana","","","",0,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"can_cast","source","","",0,1,0,0,0},{"choose_target","host","","",0,0,0,0,0},{"cast","source","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,0,0,0,0},{"assert_zone","","","",0,1,0,0,0},{"refresh","","","",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"can_activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"can_activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"can_activate_granted_mana","host","host","",0,0,0,0,0},{"activate_granted_mana","host","host","",0,0,0,0,0},{"can_activate_granted_mana","source","source","",0,0,0,0,0},{"activate_granted_mana","source","source","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"can_activate_granted_mana","host","source","",0,1,0,0,0},{"capture","","","",0,0,0,0,0},{"choose_color","","","",1,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,1,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"restore","","","",0,0,0,0,0},{"ai_roundtrip","","","",0,0,0,0,0},{"choose_color","","","",1,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,1,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"destroy","source","","",0,0,0,0,0},{"resolve","","","",0,0,0,0,0},{"refresh","","","",0,0,0,0,0},{"assert_card","source","","in_play",0,0,0,0,0},{"assert_zone_multiplicity","","","",0,1,3,13740,0},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_mana","","","",1,1,0,0,3},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0}};
static const Case input_control_1 = {"GrantedManaControl_0_ready","Karametra's Favor","fc3e48c9-e303-435c-bdb1-7dc7881a9858","Enchant creature\nWhen this Aura enters, draw a card.\nEnchanted creature has \"{T}: Add one mana of any color.\"","empty_main",123,input_control_1_cards,9,input_control_1_steps,95};
static const Setup input_control_2_cards[] = {{"source",1,0,13740,0},{"host",0,0,106,0},{"library_0_0",0,2,91,0},{"library_0_1",0,2,91,0},{"library_0_2",0,2,91,0},{"library_1_0",1,2,91,0},{"library_1_1",1,2,91,0},{"library_1_2",1,2,91,0},{"wrong_host",0,1,106,0}};
static const Step input_control_2_steps[] = {{"turn","","","",0,0,0,0,0},{"present_ai_dialogs","","","",0,1,0,0,0},{"set_mana","","","",0,1,0,0,0},{"set_mana","","","",0,0,0,0,1},{"set_mana","","","",0,0,0,0,2},{"set_mana","","","",0,1,0,0,3},{"set_mana","","","",0,0,0,0,4},{"set_mana","","","",0,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"cast","host","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","sick",0,1,0,0,0},{"advance_turn","","","",0,0,0,0,0},{"present_ai_dialogs","","","",0,1,0,0,0},{"set_mana","","","",1,1,0,0,0},{"set_mana","","","",1,0,0,0,1},{"set_mana","","","",1,0,0,0,2},{"set_mana","","","",1,1,0,0,3},{"set_mana","","","",1,0,0,0,4},{"set_mana","","","",1,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"can_cast","source","","",0,1,0,0,0},{"choose_target","host","","",1,0,0,0,0},{"cast","source","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,0,0,0,0},{"assert_zone","","","",1,1,0,0,0},{"refresh","","","",0,0,0,0,0},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"advance_turn","","","",0,0,0,0,0},{"assert_card","host","","sick",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"can_activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"can_activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"can_activate_granted_mana","host","host","",0,0,0,0,0},{"activate_granted_mana","host","host","",0,0,0,0,0},{"can_activate_granted_mana","source","source","",0,0,0,0,0},{"activate_granted_mana","source","source","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"can_activate_granted_mana","host","source","",0,1,0,0,0},{"capture","","","",0,0,0,0,0},{"choose_color","","","",0,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,1,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"restore","","","",0,0,0,0,0},{"ai_roundtrip","","","",0,0,0,0,0},{"choose_color","","","",0,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,1,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"destroy","source","","",0,0,0,0,0},{"resolve","","","",0,0,0,0,0},{"refresh","","","",0,0,0,0,0},{"assert_card","source","","in_play",0,0,0,0,0},{"assert_zone_multiplicity","","","",1,1,3,13740,0},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_mana","","","",0,1,0,0,3},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0}};
static const Case input_control_2 = {"GrantedManaControl_1_fresh","Karametra's Favor","fc3e48c9-e303-435c-bdb1-7dc7881a9858","Enchant creature\nWhen this Aura enters, draw a card.\nEnchanted creature has \"{T}: Add one mana of any color.\"","empty_main",123,input_control_2_cards,9,input_control_2_steps,108};
static const Setup input_control_3_cards[] = {{"source",1,0,13740,0},{"host",0,1,106,8},{"library_0_0",0,2,91,0},{"library_0_1",0,2,91,0},{"library_0_2",0,2,91,0},{"library_1_0",1,2,91,0},{"library_1_1",1,2,91,0},{"library_1_2",1,2,91,0},{"wrong_host",0,1,106,0}};
static const Step input_control_3_steps[] = {{"set_mana","","","",0,0,0,0,0},{"set_mana","","","",0,0,0,0,1},{"set_mana","","","",0,0,0,0,2},{"set_mana","","","",0,0,0,0,3},{"set_mana","","","",0,0,0,0,4},{"set_mana","","","",0,0,0,0,5},{"turn","","","",1,0,0,0,0},{"present_ai_dialogs","","","",0,1,0,0,0},{"set_mana","","","",1,1,0,0,0},{"set_mana","","","",1,0,0,0,1},{"set_mana","","","",1,0,0,0,2},{"set_mana","","","",1,1,0,0,3},{"set_mana","","","",1,0,0,0,4},{"set_mana","","","",1,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"can_cast","source","","",0,1,0,0,0},{"choose_target","host","","",1,0,0,0,0},{"cast","source","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,0,0,0,0},{"assert_zone","","","",1,1,0,0,0},{"refresh","","","",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"can_activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"activate_granted_mana","wrong_host","source","",0,0,0,0,0},{"can_activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"activate_granted_mana","host","wrong_host","",0,0,0,0,0},{"can_activate_granted_mana","host","host","",0,0,0,0,0},{"activate_granted_mana","host","host","",0,0,0,0,0},{"can_activate_granted_mana","source","source","",0,0,0,0,0},{"activate_granted_mana","source","source","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"can_activate_granted_mana","host","source","",0,1,0,0,0},{"capture","","","",0,0,0,0,0},{"choose_color","","","",0,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,1,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"record_state","","","",0,0,0,0,0},{"restore","","","",0,0,0,0,0},{"ai_roundtrip","","","",0,0,0,0,0},{"choose_color","","","",0,3,0,0,0},{"activate_granted_mana","host","source","",0,1,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_card","host","","tapped",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","wrong_host","","tapped",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,1,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0},{"destroy","source","","",0,0,0,0,0},{"resolve","","","",0,0,0,0,0},{"refresh","","","",0,0,0,0,0},{"assert_card","source","","in_play",0,0,0,0,0},{"assert_zone_multiplicity","","","",1,1,3,13740,0},{"can_activate_granted_mana","host","source","",0,0,0,0,0},{"activate_granted_mana","host","source","",0,0,0,0,0},{"assert_mana","","","",0,1,0,0,3},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0}};
static const Case input_control_3 = {"GrantedManaControl_1_ready","Karametra's Favor","fc3e48c9-e303-435c-bdb1-7dc7881a9858","Enchant creature\nWhen this Aura enters, draw a card.\nEnchanted creature has \"{T}: Add one mana of any color.\"","empty_main",123,input_control_3_cards,9,input_control_3_steps,95};
static const Setup input_control_4_cards[] = {{"source",0,0,3690,0},{"generic_land",0,1,15719,0},{"green_land",0,1,91,0},{"library_0_0",0,2,91,0},{"library_0_1",0,2,91,0},{"library_0_2",0,2,91,0},{"library_0_3",0,2,91,0},{"library_1_0",1,2,91,0},{"library_1_1",1,2,91,0},{"library_1_2",1,2,91,0},{"library_1_3",1,2,91,0}};
static const Step input_control_4_steps[] = {{"turn","","","",0,0,0,0,0},{"set_mana","","","",0,1,0,0,0},{"set_mana","","","",0,0,0,0,1},{"set_mana","","","",0,0,0,0,2},{"set_mana","","","",0,1,0,0,3},{"set_mana","","","",0,0,0,0,4},{"set_mana","","","",0,0,0,0,5},{"set_mana","","","",1,0,0,0,0},{"set_mana","","","",1,0,0,0,1},{"set_mana","","","",1,0,0,0,2},{"set_mana","","","",1,0,0,0,3},{"set_mana","","","",1,0,0,0,4},{"set_mana","","","",1,0,0,0,5},{"refresh","","","",0,0,0,0,0},{"cast","source","","",0,1,0,0,0},{"assert_stack","","","",0,1,0,0,0},{"resolve","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"assert_life","","","",0,20,0,0,0},{"assert_zone","","","",0,0,3,0,0},{"assert_zone","","","",0,4,2,0,0},{"assert_life","","","",1,20,0,0,0},{"assert_zone","","","",1,0,3,0,0},{"assert_zone","","","",1,4,2,0,0},{"assert_zone","","","",0,0,0,0,0},{"assert_zone","","","",0,3,1,0,0},{"assert_card","source","","in_play",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","generic_land","","in_play",0,1,0,0,0},{"assert_card","generic_land","","tapped",0,0,0,0,0},{"assert_card","green_land","","in_play",0,1,0,0,0},{"assert_card","green_land","","tapped",0,0,0,0,0},{"assert_card","source","","power",0,2,0,0,0},{"assert_card","source","","toughness",0,4,0,0,0},{"advance_turn","","","",0,0,0,0,0},{"untap_step","","","",1,0,0,0,0},{"upkeep_step","","","",1,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"assert_life","","","",0,20,0,0,0},{"assert_zone","","","",0,0,3,0,0},{"assert_zone","","","",0,4,2,0,0},{"assert_life","","","",1,20,0,0,0},{"assert_zone","","","",1,0,3,0,0},{"assert_zone","","","",1,4,2,0,0},{"assert_zone","","","",0,0,0,0,0},{"assert_zone","","","",0,3,1,0,0},{"assert_card","source","","in_play",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","generic_land","","in_play",0,1,0,0,0},{"assert_card","generic_land","","tapped",0,0,0,0,0},{"assert_card","green_land","","in_play",0,1,0,0,0},{"assert_card","green_land","","tapped",0,0,0,0,0},{"assert_card","source","","power",0,2,0,0,0},{"assert_card","source","","toughness",0,4,0,0,0},{"turn","","","",1,0,0,0,0},{"advance_turn","","","",0,0,0,0,0},{"untap_step","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"assert_life","","","",0,20,0,0,0},{"assert_zone","","","",0,0,3,0,0},{"assert_zone","","","",0,4,2,0,0},{"assert_life","","","",1,20,0,0,0},{"assert_zone","","","",1,0,3,0,0},{"assert_zone","","","",1,4,2,0,0},{"assert_zone","","","",0,0,0,0,0},{"assert_zone","","","",0,3,1,0,0},{"assert_card","source","","in_play",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","generic_land","","in_play",0,1,0,0,0},{"assert_card","generic_land","","tapped",0,0,0,0,0},{"assert_card","green_land","","in_play",0,1,0,0,0},{"assert_card","green_land","","tapped",0,0,0,0,0},{"assert_card","source","","power",0,2,0,0,0},{"assert_card","source","","toughness",0,4,0,0,0},{"assert_card","source","","sick",0,0,0,0,0},{"choose_dialog","","","",0,0,0,0,0},{"choose_mana_source","generic_land","","",0,0,0,0,0},{"choose_mana_source","green_land","","",0,0,0,0,0},{"capture","","","",0,0,0,0,0},{"upkeep_step","","","",0,0,0,0,0},{"assert_unused_choices","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"assert_life","","","",0,20,0,0,0},{"assert_zone","","","",0,0,3,0,0},{"assert_zone","","","",0,4,2,0,0},{"assert_life","","","",1,20,0,0,0},{"assert_zone","","","",1,0,3,0,0},{"assert_zone","","","",1,4,2,0,0},{"assert_zone","","","",0,0,0,0,0},{"assert_zone","","","",0,3,1,0,0},{"assert_card","source","","in_play",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","generic_land","","in_play",0,1,0,0,0},{"assert_card","generic_land","","tapped",0,1,0,0,0},{"assert_card","green_land","","in_play",0,1,0,0,0},{"assert_card","green_land","","tapped",0,1,0,0,0},{"assert_card","source","","power",0,2,0,0,0},{"assert_card","source","","toughness",0,4,0,0,0},{"record_state","","","",0,0,0,0,0},{"restore","","","",0,0,0,0,0},{"ai_roundtrip","","","",0,0,0,0,0},{"upkeep_step","","","",0,0,0,0,0},{"assert_unused_choices","","","",0,0,0,0,0},{"assert_stack","","","",0,0,0,0,0},{"assert_choices_consumed","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,0},{"assert_mana","","","",0,0,0,0,1},{"assert_mana","","","",0,0,0,0,2},{"assert_mana","","","",0,0,0,0,3},{"assert_mana","","","",0,0,0,0,4},{"assert_mana","","","",0,0,0,0,5},{"assert_mana","","","",1,0,0,0,0},{"assert_mana","","","",1,0,0,0,1},{"assert_mana","","","",1,0,0,0,2},{"assert_mana","","","",1,0,0,0,3},{"assert_mana","","","",1,0,0,0,4},{"assert_mana","","","",1,0,0,0,5},{"assert_life","","","",0,20,0,0,0},{"assert_zone","","","",0,0,3,0,0},{"assert_zone","","","",0,4,2,0,0},{"assert_life","","","",1,20,0,0,0},{"assert_zone","","","",1,0,3,0,0},{"assert_zone","","","",1,4,2,0,0},{"assert_zone","","","",0,0,0,0,0},{"assert_zone","","","",0,3,1,0,0},{"assert_card","source","","in_play",0,1,0,0,0},{"assert_card","source","","tapped",0,0,0,0,0},{"assert_card","generic_land","","in_play",0,1,0,0,0},{"assert_card","generic_land","","tapped",0,1,0,0,0},{"assert_card","green_land","","in_play",0,1,0,0,0},{"assert_card","green_land","","tapped",0,1,0,0,0},{"assert_card","source","","power",0,2,0,0,0},{"assert_card","source","","toughness",0,4,0,0,0},{"assert_recorded_state","","","",0,0,0,0,0}};
static const Case input_control_4 = {"ManaSourceControl_RealEchoPaymentReplay","Acridian","c6d0f1bc-b82a-4e64-a4bc-11ad3f54c71a","Echo {1}{G} (At the beginning of your upkeep, if this came under your control since the beginning of your last upkeep, sacrifice it unless you pay its echo cost.)","empty_main",123,input_control_4_cards,11,input_control_4_steps,186};
TEST(ManaSourceInput, PaysRealEchoFromLandsWithZeroPoolAndReplays) {
  const Case* controls[] = {&input_control_4};
  for (const Case* control:controls) {
    SCOPED_TRACE(control->name);
    BehaviorTest scenario(control);
    scenario.TestBody();
    ASSERT_FALSE(HasFatalFailure());
  }
}
TEST(GrantedManaProvider, UsesActualHostControllerAndPreservesNativeRestrictions) {
  const Case* controls[] = {&input_control_0,&input_control_1,&input_control_2,&input_control_3};
  for (const Case* control:controls) {
    SCOPED_TRACE(control->name);
    BehaviorTest scenario(control);
    scenario.TestBody();
    ASSERT_FALSE(HasFatalFailure());
  }
}

// Root integration fragment only. No counter setters or synthetic events.
// Real pilot sources: Yavimaya Ants2385 (2GG cast, cumulative GG) and
// Gallowbraid2980 (3BB cast, cumulative pay1 life). Both source controllers.
TEST(AgeCounters, RealPaidCumulativeUpkeepAndSnapshotHistory) {
  for(int owner:{0,1})for(int csvid:{2385,2980}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" source="<<csvid);
    const bool mana=csvid==2385;
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    for(int p:{0,1})for(int i=0;i<6;++i)duel_test_add(p,DUEL_ZONE_LIBRARY,91,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);
    std::vector<DuelTestRef> lands;
    if(mana)for(int i=0;i<6;++i)lands.push_back(duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0));
    duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,mana?2:3);
    duel_test_set_mana(owner,mana?3:1,2);
    duel_test_refresh();ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);
    duel_test_resolve();ASSERT_EQ(duel_test_stack_size(),0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_counter(source,"age"),0);
    for(int p:{0,1})for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(p,color),0);
    for(auto land:lands)EXPECT_FALSE(duel_test_inspect(land).tapped);

    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    ASSERT_TRUE(duel_test_upkeep_step(1-owner));EXPECT_EQ(duel_test_counter(source,"age"),0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1); // Actual payable offer.
    if(mana && owner==0)for(int i=0;i<2;++i)
      duel_test_decision(DUEL_CHOICE_MANA,owner,lands[i].card,-1);
    ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_counter(source,"age"),1);EXPECT_EQ(duel_test_life(owner),mana?20:19);
    EXPECT_FALSE(duel_test_upkeep_step(owner)); // Cannot age twice in one phase.

    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    ASSERT_TRUE(duel_test_upkeep_step(1-owner));EXPECT_EQ(duel_test_counter(source,"age"),1);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    duel_test_ai_roundtrip();EXPECT_EQ(duel_test_counter(source,"age"),1);
    auto pay_second=[&](){
      duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
      if(mana && owner==0)for(int i=0;i<4;++i)
        duel_test_decision(DUEL_CHOICE_MANA,owner,lands[i].card,-1);
      ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_counter(source,"age"),2);EXPECT_EQ(duel_test_life(owner),mana?20:17);
      for(int p:{0,1})for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(p,color),0);
      if(mana){int tapped=0;for(auto land:lands)tapped+=!!duel_test_inspect(land).tapped;EXPECT_EQ(tapped,4);}
    };
    pay_second();auto completed=observable_state();
    duel_test_restore(ready.get());EXPECT_EQ(duel_test_counter(source,"age"),1);
    pay_second();EXPECT_EQ(observable_state(),completed);EXPECT_EQ(duel_test_counter(source,"age"),2);

    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    ASSERT_TRUE(duel_test_upkeep_step(1-owner));EXPECT_EQ(duel_test_counter(source,"age"),2);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1); // Third cost is payable; real decline.
    ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_life(owner),mana?20:17);EXPECT_EQ(duel_test_life(1-owner),20);
    // The retired source is observed by its exact owner zone, never its old instance ref.
    duel_test_check_invariants();
  }
}

// Generated OUT-only from four frozen countdown observer scenarios.
// Root may insert after pre-hook diagnostic review. No old test is changed.
static const Setup countdown_observer_0_cards[] = {
  {"source",0,0,4673,0},
};
static const Step countdown_observer_0_steps[] = {
  {"turn","","","",0,0,0,0,0},
  {"present_ai_dialogs","","","",0,1,0,0,0},
  {"set_mana","","","",0,0,0,0,0},
  {"set_mana","","","",0,0,0,0,1},
  {"set_mana","","","",0,0,0,0,2},
  {"set_mana","","","",0,0,0,0,3},
  {"set_mana","","","",0,0,0,0,4},
  {"set_mana","","","",0,0,0,0,5},
  {"set_mana","","","",1,0,0,0,0},
  {"set_mana","","","",1,0,0,0,1},
  {"set_mana","","","",1,0,0,0,2},
  {"set_mana","","","",1,0,0,0,3},
  {"set_mana","","","",1,0,0,0,4},
  {"set_mana","","","",1,0,0,0,5},
  {"set_mana","","","",0,2,0,0,0},
  {"set_mana","","","",0,0,0,0,1},
  {"set_mana","","","",0,0,0,0,2},
  {"set_mana","","","",0,2,0,0,3},
  {"set_mana","","","",0,0,0,0,4},
  {"set_mana","","","",0,0,0,0,5},
  {"refresh","","","",0,0,0,0,0},
  {"cast","source","","",0,1,0,0,0},
  {"resolve","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"capture","","","",0,0,0,0,0},
  {"ai_roundtrip","","","",0,0,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"restore","","","",0,0,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,2,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,2,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,1,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,1,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,0,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,0,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"assert_zone_multiplicity","","","",0,1,3,4673,0},
};
static const Case countdown_observer_0 = {"CountdownObserver_4673_0","Blastoderm","d6ee8bd6-0207-46ee-9892-c1d1b23b934e","Shroud (This creature can't be the target of spells or abilities.)\nFading 3 (This creature enters with three fade counters on it. At the beginning of your upkeep, remove a fade counter from it. If you can't, sacrifice it.)","empty_main",123,countdown_observer_0_cards,1,countdown_observer_0_steps,90};

static const Setup countdown_observer_1_cards[] = {
  {"source",1,0,4673,0},
};
static const Step countdown_observer_1_steps[] = {
  {"turn","","","",1,0,0,0,0},
  {"present_ai_dialogs","","","",0,1,0,0,0},
  {"set_mana","","","",0,0,0,0,0},
  {"set_mana","","","",0,0,0,0,1},
  {"set_mana","","","",0,0,0,0,2},
  {"set_mana","","","",0,0,0,0,3},
  {"set_mana","","","",0,0,0,0,4},
  {"set_mana","","","",0,0,0,0,5},
  {"set_mana","","","",1,0,0,0,0},
  {"set_mana","","","",1,0,0,0,1},
  {"set_mana","","","",1,0,0,0,2},
  {"set_mana","","","",1,0,0,0,3},
  {"set_mana","","","",1,0,0,0,4},
  {"set_mana","","","",1,0,0,0,5},
  {"set_mana","","","",1,2,0,0,0},
  {"set_mana","","","",1,0,0,0,1},
  {"set_mana","","","",1,0,0,0,2},
  {"set_mana","","","",1,2,0,0,3},
  {"set_mana","","","",1,0,0,0,4},
  {"set_mana","","","",1,0,0,0,5},
  {"refresh","","","",0,0,0,0,0},
  {"cast","source","","",0,1,0,0,0},
  {"resolve","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"capture","","","",0,0,0,0,0},
  {"ai_roundtrip","","","",0,0,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"restore","","","",0,0,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,3,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,2,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,2,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,1,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,1,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,0,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","fade",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,0,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"assert_zone_multiplicity","","","",1,1,3,4673,0},
};
static const Case countdown_observer_1 = {"CountdownObserver_4673_1","Blastoderm","d6ee8bd6-0207-46ee-9892-c1d1b23b934e","Shroud (This creature can't be the target of spells or abilities.)\nFading 3 (This creature enters with three fade counters on it. At the beginning of your upkeep, remove a fade counter from it. If you can't, sacrifice it.)","empty_main",123,countdown_observer_1_cards,1,countdown_observer_1_steps,90};

static const Setup countdown_observer_2_cards[] = {
  {"source",0,0,8753,0},
};
static const Step countdown_observer_2_steps[] = {
  {"turn","","","",0,0,0,0,0},
  {"present_ai_dialogs","","","",0,1,0,0,0},
  {"set_mana","","","",0,0,0,0,0},
  {"set_mana","","","",0,0,0,0,1},
  {"set_mana","","","",0,0,0,0,2},
  {"set_mana","","","",0,0,0,0,3},
  {"set_mana","","","",0,0,0,0,4},
  {"set_mana","","","",0,0,0,0,5},
  {"set_mana","","","",1,0,0,0,0},
  {"set_mana","","","",1,0,0,0,1},
  {"set_mana","","","",1,0,0,0,2},
  {"set_mana","","","",1,0,0,0,3},
  {"set_mana","","","",1,0,0,0,4},
  {"set_mana","","","",1,0,0,0,5},
  {"set_mana","","","",0,2,0,0,0},
  {"set_mana","","","",0,0,0,0,1},
  {"set_mana","","","",0,0,0,0,2},
  {"set_mana","","","",0,0,0,0,3},
  {"set_mana","","","",0,0,0,0,4},
  {"set_mana","","","",0,2,0,0,5},
  {"refresh","","","",0,0,0,0,0},
  {"cast","source","","",0,1,0,0,0},
  {"resolve","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"capture","","","",0,0,0,0,0},
  {"ai_roundtrip","","","",0,0,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"restore","","","",0,0,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,3,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,3,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,2,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,2,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,1,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,1,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,0,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"assert_zone_multiplicity","","","",0,1,3,8753,0},
};
static const Case countdown_observer_2 = {"CountdownObserver_8753_0","Calciderm","329d53eb-d443-4376-ae5a-4be7dfb1fc91","Shroud (This creature can't be the target of spells or abilities.)\nVanishing 4 (This creature enters with four time counters on it. At the beginning of your upkeep, remove a time counter from it. When the last is removed, sacrifice it.)","empty_main",123,countdown_observer_2_cards,1,countdown_observer_2_steps,90};

static const Setup countdown_observer_3_cards[] = {
  {"source",1,0,8753,0},
};
static const Step countdown_observer_3_steps[] = {
  {"turn","","","",1,0,0,0,0},
  {"present_ai_dialogs","","","",0,1,0,0,0},
  {"set_mana","","","",0,0,0,0,0},
  {"set_mana","","","",0,0,0,0,1},
  {"set_mana","","","",0,0,0,0,2},
  {"set_mana","","","",0,0,0,0,3},
  {"set_mana","","","",0,0,0,0,4},
  {"set_mana","","","",0,0,0,0,5},
  {"set_mana","","","",1,0,0,0,0},
  {"set_mana","","","",1,0,0,0,1},
  {"set_mana","","","",1,0,0,0,2},
  {"set_mana","","","",1,0,0,0,3},
  {"set_mana","","","",1,0,0,0,4},
  {"set_mana","","","",1,0,0,0,5},
  {"set_mana","","","",1,2,0,0,0},
  {"set_mana","","","",1,0,0,0,1},
  {"set_mana","","","",1,0,0,0,2},
  {"set_mana","","","",1,0,0,0,3},
  {"set_mana","","","",1,0,0,0,4},
  {"set_mana","","","",1,2,0,0,5},
  {"refresh","","","",0,0,0,0,0},
  {"cast","source","","",0,1,0,0,0},
  {"resolve","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"capture","","","",0,0,0,0,0},
  {"ai_roundtrip","","","",0,0,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"restore","","","",0,0,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,4,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,3,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,3,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,2,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,2,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,1,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",0,0,0,0,0},
  {"upkeep_step","","","",0,0,0,0,0},
  {"turn","","","",0,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,1,0,0,0},
  {"assert_counter","source","","time",0,1,0,0,0},
  {"advance_turn","","","",0,0,0,0,0},
  {"untap_step","","","",1,0,0,0,0},
  {"upkeep_step","","","",1,0,0,0,0},
  {"turn","","","",1,0,0,0,0},
  {"assert_choices_consumed","","","",0,0,0,0,0},
  {"assert_card","source","","in_play",0,0,0,0,0},
  {"assert_stack","","","",0,0,0,0,0},
  {"assert_zone_multiplicity","","","",1,1,3,8753,0},
};
static const Case countdown_observer_3 = {"CountdownObserver_8753_1","Calciderm","329d53eb-d443-4376-ae5a-4be7dfb1fc91","Shroud (This creature can't be the target of spells or abilities.)\nVanishing 4 (This creature enters with four time counters on it. At the beginning of your upkeep, remove a time counter from it. When the last is removed, sacrifice it.)","empty_main",123,countdown_observer_3_cards,1,countdown_observer_3_steps,90};

TEST(CountdownCounterObservation, FadingZeroSurvivesUntilNextFailedRemoval) {
  const Case* controls[] = {&countdown_observer_0,&countdown_observer_1};
  for (const Case* control:controls) {
    SCOPED_TRACE(control->name);
    BehaviorTest scenario(control);
    scenario.TestBody();
    ASSERT_FALSE(HasFatalFailure());
  }
}

TEST(CountdownCounterObservation, VanishingLastRemovalSacrificesOnSameUpkeep) {
  const Case* controls[] = {&countdown_observer_2,&countdown_observer_3};
  for (const Case* control:controls) {
    SCOPED_TRACE(control->name);
    BehaviorTest scenario(control);
    scenario.TestBody();
    ASSERT_FALSE(HasFatalFailure());
  }
}

TEST(OrdinaryLandPlay, OneLandPerTurnWithSnapshotAndNewTurn) {
  for (int player : {0, 1}) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto first = duel_test_add(player, DUEL_ZONE_HAND, 91, 0);
    auto second = duel_test_add(player, DUEL_ZONE_HAND, 126, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(player, 0);
    ASSERT_TRUE(duel_test_play_land(first));
    EXPECT_TRUE(duel_test_inspect(first).in_play);
    EXPECT_EQ(duel_test_stack_size(), 0);

    std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> played(
        duel_test_capture(), duel_test_free_snapshot);
    EXPECT_FALSE(duel_test_play_land(second));
    EXPECT_TRUE(duel_test_inspect(second).in_hand);
    duel_test_advance_turn();
    duel_test_advance_turn();
    ASSERT_TRUE(duel_test_play_land(second));
    EXPECT_TRUE(duel_test_inspect(second).in_play);
    EXPECT_EQ(duel_test_stack_size(), 0);

    duel_test_restore(played.get());
    EXPECT_FALSE(duel_test_play_land(second));
    EXPECT_TRUE(duel_test_inspect(second).in_hand);
  }
}

TEST(OrdinaryLandPlay, RejectsWrongActorPhaseStackAndCardWithoutUsingAllowance) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  auto forest = duel_test_add(0, DUEL_ZONE_HAND, 91, 0);
  auto bear = duel_test_add(0, DUEL_ZONE_HAND, 106, 0);
  duel_test_prepare_fixture();
  duel_test_set_turn(1, 0);
  EXPECT_FALSE(duel_test_play_land(forest));
  duel_test_set_turn(0, 1);
  EXPECT_FALSE(duel_test_play_land(forest));
  duel_test_set_turn(0, 0);
  EXPECT_FALSE(duel_test_play_land(bear));
  duel_test_set_mana(0, 0, 1);
  duel_test_set_mana(0, 3, 1);
  ASSERT_TRUE(duel_test_cast(bear));
  ASSERT_EQ(duel_test_stack_size(), 1);
  EXPECT_FALSE(duel_test_play_land(forest));
  EXPECT_TRUE(duel_test_inspect(forest).in_hand);
  duel_test_resolve();
  ASSERT_TRUE(duel_test_play_land(forest));
  EXPECT_TRUE(duel_test_inspect(forest).in_play);
  EXPECT_EQ(duel_test_stack_size(), 0);
}

static void resolve_impulse_with_real_exile(int owner) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  auto impulse = duel_test_add(owner, DUEL_ZONE_HAND, 14063, 0);
  for (int csvid : {106, 91, 126}) duel_test_add(owner, DUEL_ZONE_LIBRARY, csvid, 0);
  duel_test_add(owner, DUEL_ZONE_EXILE, 188, 0);
  duel_test_prepare_fixture();
  duel_test_set_turn(owner, 0);
  for (int color = 0; color < 6; ++color) duel_test_set_mana(owner, color, 0);
  duel_test_set_mana(owner, 0, 2);
  duel_test_set_mana(owner, 4, 1);
  ASSERT_TRUE(duel_test_cast(impulse));
  duel_test_resolve();
  ASSERT_EQ(duel_test_stack_size(), 0);
  ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 4);
  EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), 188);
  EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 0);
}

TEST(ExiledPlayPermission, UsesLiveSpellPermissionAndRealCostsAcrossReplay) {
  for (int owner : {0, 1}) {
    ASSERT_NO_FATAL_FAILURE(resolve_impulse_with_real_exile(owner));
    EXPECT_FALSE(duel_test_can_play_exiled(owner, owner, 106));
    EXPECT_FALSE(duel_test_play_exiled(owner, owner, 106));
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 4);
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 3, 1);
    duel_test_refresh();
    auto start = observable_state();
    EXPECT_FALSE(duel_test_can_play_exiled(1 - owner, 1 - owner, 106));
    EXPECT_FALSE(duel_test_can_play_exiled(owner, 1 - owner, 106));
    EXPECT_FALSE(duel_test_play_exiled(1 - owner, owner, 106));
    EXPECT_FALSE(duel_test_play_exiled(owner, owner, 188));
    ASSERT_TRUE(duel_test_can_play_exiled(owner, owner, 106));
    EXPECT_EQ(observable_state(), start);
    std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> ready(
        duel_test_capture(), duel_test_free_snapshot);
    std::string result;
    for (int attempt = 0; attempt < 2; ++attempt) {
      ASSERT_TRUE(duel_test_play_exiled(owner, owner, 106));
      duel_test_resolve();
      EXPECT_FALSE(duel_test_can_play_exiled(owner, owner, 106));
      ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 1);
      EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_BATTLEFIELD, 0), 106);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 3);
      EXPECT_EQ(duel_test_mana(owner, 0), 0);
      EXPECT_EQ(duel_test_mana(owner, 3), 0);
      if (attempt == 0) {
        result = observable_state();
        duel_test_restore(ready.get());
      } else {
        EXPECT_EQ(observable_state(), result);
      }
    }
    duel_test_finish_decisions();
  }
}

TEST(ExiledPlayPermission, UsesActualLandAllowanceAndExpiresAtCleanup) {
  for (int owner : {0, 1}) {
    ASSERT_NO_FATAL_FAILURE(resolve_impulse_with_real_exile(owner));
    ASSERT_TRUE(duel_test_can_play_exiled(owner, owner, 91));
    ASSERT_TRUE(duel_test_play_exiled(owner, owner, 91));
    duel_test_resolve();
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_BATTLEFIELD, 0), 91);
    EXPECT_FALSE(duel_test_can_play_exiled(owner, owner, 126));
    EXPECT_FALSE(duel_test_play_exiled(owner, owner, 126));
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 3, 1);
    duel_test_refresh();
    ASSERT_TRUE(duel_test_can_play_exiled(owner, owner, 106));
    duel_test_cleanup();
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 3, 1);
    duel_test_refresh();
    EXPECT_FALSE(duel_test_can_play_exiled(owner, owner, 106));
    EXPECT_FALSE(duel_test_play_exiled(owner, owner, 106));
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 3);
    EXPECT_EQ(duel_test_mana(owner, 0), 1);
    EXPECT_EQ(duel_test_mana(owner, 3), 1);
    duel_test_finish_decisions();
  }
}

TEST(LandCounterObservation, DepletionComesFromLiveManaActivation) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  auto land = duel_test_add(1, DUEL_ZONE_HAND, 2012, 0);  // Land Cap.
  duel_test_prepare_fixture();
  duel_test_set_turn(1, 0);
  EXPECT_EQ(duel_test_counter(land, "depletion"), -1);
  ASSERT_TRUE(duel_test_play_land(land));
  EXPECT_FALSE(duel_test_inspect(land).tapped);
  EXPECT_EQ(duel_test_counter(land, "depletion"), 0);
  duel_test_set_mana(1, 5, 0);
  duel_test_decision(DUEL_CHOICE_COLOR, 1, 5, -1);
  ASSERT_TRUE(duel_test_activate(land));
  EXPECT_EQ(duel_test_finish_choice_plan(), 0);
  EXPECT_EQ(duel_test_mana(1, 5), 1);
  EXPECT_TRUE(duel_test_inspect(land).tapped);
  EXPECT_EQ(duel_test_stack_size(), 0);
  EXPECT_EQ(duel_test_counter(land, "depletion"), 1);
  EXPECT_EQ(duel_test_counter(land, "storage"), 0);
}

TEST(LandCounterObservation, StorageComesFromTappedLandOwnUpkeep) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  auto land = duel_test_add(0, DUEL_ZONE_HAND, 1791, 0);  // Hollow Trees.
  duel_test_prepare_fixture();
  for (int player : {0, 1})
    for (int color = 0; color < 6; ++color)
      duel_test_set_mana(player, color, 0);
  duel_test_set_turn(0, 0);
  EXPECT_EQ(duel_test_counter(land, "storage"), -1);
  ASSERT_TRUE(duel_test_play_land(land));
  EXPECT_TRUE(duel_test_inspect(land).tapped);
  EXPECT_EQ(duel_test_counter(land, "storage"), 0);
  duel_test_advance_turn();
  ASSERT_TRUE(duel_test_untap_step(1));
  ASSERT_TRUE(duel_test_upkeep_step(1));
  EXPECT_EQ(duel_test_counter(land, "storage"), 0);
  duel_test_advance_turn();
  ASSERT_TRUE(duel_test_untap_step(0));
  ASSERT_TRUE(duel_test_upkeep_step(0));
  EXPECT_EQ(duel_test_counter(land, "storage"), 1);
  EXPECT_EQ(duel_test_counter(land, "depletion"), 0);
}

TEST(RequiredAttackDeclaration, DeclinesDoneUntilTheRequiredCreatureAttacks) {
  for (int player : {0, 1}) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto required = duel_test_add(player, DUEL_ZONE_BATTLEFIELD, 6868, DUEL_STATE_UNTAPPED);
    auto other = duel_test_add(player, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    duel_test_set_turn(player, 0);
    duel_test_begin_required_attackers();
    EXPECT_FALSE(duel_test_can_finish_attackers());
    EXPECT_FALSE(duel_test_inspect(required).attacking);
    ASSERT_TRUE(duel_test_attack(other));
    EXPECT_FALSE(duel_test_can_finish_attackers());
    ASSERT_TRUE(duel_test_attack(required));
    EXPECT_TRUE(duel_test_can_finish_attackers());
    duel_test_finish_attackers();
    EXPECT_TRUE(duel_test_inspect(required).attacking);
    EXPECT_TRUE(duel_test_inspect(required).tapped);
    EXPECT_TRUE(duel_test_inspect(other).attacking);
  }
}

TEST(RequiredAttackDeclaration, TappedOrNewCreaturesDoNotBlockCompletion) {
  const int unavailable[] = {DUEL_STATE_TAPPED, DUEL_STATE_SICK | DUEL_STATE_UNTAPPED};
  for (int state : unavailable) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto required = duel_test_add(0, DUEL_ZONE_BATTLEFIELD, 6868, state);
    duel_test_prepare_fixture();
    duel_test_set_turn(0, 0);
    duel_test_begin_required_attackers();
    EXPECT_TRUE(duel_test_can_finish_attackers());
    EXPECT_FALSE(duel_test_attack(required));
    duel_test_finish_attackers();
    EXPECT_FALSE(duel_test_inspect(required).attacking);
  }
}

TEST(ScheduledTurn, ExtraTurnPreservesTheNormalRotationAcrossRestore) {
  for (int player : {0, 1}) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    auto spell = duel_test_add(player, DUEL_ZONE_HAND, 249, 0);  // Time Walk.
    duel_test_prepare_fixture();
    duel_test_set_turn(player, 0);
    for (int seat = 0; seat < 2; ++seat)
      for (int color = 0; color < 6; ++color)
        duel_test_set_mana(seat, color, 0);
    duel_test_set_mana(player, 0, 1);
    duel_test_set_mana(player, 2, 1);
    ASSERT_TRUE(duel_test_cast(spell));
    duel_test_resolve();
    ASSERT_EQ(duel_test_advance_scheduled_turn(), player);
    auto *extra_turn = duel_test_capture();
    EXPECT_EQ(duel_test_advance_scheduled_turn(), 1-player);
    EXPECT_EQ(duel_test_advance_scheduled_turn(), player);
    duel_test_restore(extra_turn);
    EXPECT_EQ(duel_test_advance_scheduled_turn(), 1-player);
    duel_test_free_snapshot(extra_turn);
  }
}

TEST(TurnControl, RoutesBothSeatsToControllerForOneTurnOnly) {
  for (int controller : {0, 1}) {
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    duel_test_prepare_fixture();
    duel_test_set_turn(controller, 0);
    int target = 1 - controller;
    control_next_turn(target);
    EXPECT_EQ(decision_player(target), target);
    ASSERT_EQ(duel_test_advance_scheduled_turn(), target);
    EXPECT_EQ(decision_player(target), controller);
    EXPECT_EQ(decision_player(controller), controller);
    ASSERT_EQ(duel_test_advance_scheduled_turn(), controller);
    EXPECT_EQ(decision_player(target), target);
    ASSERT_EQ(duel_test_advance_scheduled_turn(), target);
    EXPECT_EQ(decision_player(target), target);
  }
}

TEST(PaidAttackDeclaration, RequiresActualPaymentBeforeAnAttackerTaps) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  auto bear = duel_test_add(0, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
  duel_test_add(1, DUEL_ZONE_BATTLEFIELD, 3233, 0);  // Propaganda.
  duel_test_prepare_fixture();
  duel_test_set_turn(0, 0);
  for (int seat = 0; seat < 2; ++seat)
    for (int color = 0; color < 6; ++color)
      duel_test_set_mana(seat, color, 0);
  duel_test_begin_attackers();
  EXPECT_FALSE(duel_test_attack_with_tax(bear));
  EXPECT_FALSE(duel_test_inspect(bear).attacking);
  EXPECT_FALSE(duel_test_inspect(bear).tapped);
  duel_test_set_mana(0, 0, 2);
  duel_test_decision(DUEL_CHOICE_DIALOG, 0, 0, -1);
  ASSERT_TRUE(duel_test_attack_with_tax(bear));
  EXPECT_EQ(duel_test_mana(0, 0), 0);
  EXPECT_EQ(duel_test_finish_choice_plan(), 0);
  EXPECT_TRUE(duel_test_inspect(bear).attacking);
  EXPECT_TRUE(duel_test_inspect(bear).tapped);
}

int main(int argc,char**argv) {
#if defined(_WIN32) && !defined(__EMSCRIPTEN__)
 _set_error_mode(_OUT_TO_STDERR);
 _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
 _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
 std::string case_list,journal,case_data=DUEL_TEST_CASE_DATA;
 for(int i=1;i<argc;++i) {
  std::string arg=argv[i];
  if(arg.rfind("--duel-case-list=",0)==0)case_list=arg.substr(17);
  if(arg.rfind("--duel-batch-journal=",0)==0)journal=arg.substr(21);
  if(arg.rfind("--duel-case-data=",0)==0)case_data=arg.substr(17);
 }
 testing::InitGoogleTest(&argc,argv);
 std::unordered_set<std::string> requested;
 if(!case_list.empty()) {
  std::ifstream input(case_list);std::string entry,filter;
  if(!input) {std::cerr<<"DUEL_HARNESS_ERROR: cannot read batch case list\n";return 2;}
  while(std::getline(input,entry)) {
   if(!entry.empty() && entry.back()=='\r')entry.pop_back();
   if(entry.empty() || entry.find_first_of("*?:-")!=std::string::npos || !requested.insert(entry).second) {
    std::cerr<<"DUEL_HARNESS_ERROR: invalid or duplicate batch case\n";return 2;
   }
   if(!filter.empty())filter+=':';filter+=entry;
  }
  if(requested.empty()) {std::cerr<<"DUEL_HARNESS_ERROR: empty batch case list\n";return 2;}
  GTEST_FLAG_SET(filter,filter);
 }
 // The isolated runner requests one exact test. Avoid allocating tens of
 // thousands of unused GoogleTest factories in every fresh process. Complex
 // filters retain Google's normal full-registration matching behavior.
 const std::string filter=GTEST_FLAG_GET(filter);
 const auto dot=filter.find('.');
 const bool exact=dot!=std::string::npos && filter.find_first_of("*?:-")==std::string::npos;
 const std::string suite=exact?filter.substr(0,dot):"", name=exact?filter.substr(dot+1):"";
 auto selected=[&](const char *s,const char *n){return !requested.empty()?requested.count(std::string(s)+'.'+n)!=0:!exact || (suite==s && name==n);};
 if(!exact || suite=="Bindings")for(const auto &t:handler_bindings) { auto *s=&t; auto n="Card_"+std::to_string(t.csvid); if(selected("Bindings",n.c_str()))testing::RegisterTest("Bindings",n.c_str(),nullptr,nullptr,__FILE__,__LINE__,[s](){return new BindingTest(s);}); }
 if(!exact || suite=="AI")for(unsigned seed:{1u,123u,999u}) { auto n="Seed_"+std::to_string(seed); if(selected("AI",n.c_str()))testing::RegisterTest("AI",n.c_str(),nullptr,nullptr,__FILE__,__LINE__,[seed](){return new AITest(seed);}); }
 std::unique_ptr<CaseArchive> archive;
 if(!exact || suite=="Behavior") {
  archive.reset(new CaseArchive(case_data));
  for(const auto &entry:archive->entries)if(selected("Behavior",entry.name)) {
   auto *a=archive.get();auto *e=&entry;
   testing::RegisterTest("Behavior",entry.name,nullptr,nullptr,__FILE__,__LINE__,[a,e](){return new BehaviorTest(a,e);});
  }
 }
 if(!exact || suite=="Templates")for(const auto &t:templates) { auto *s=&t; auto n="Card_"+std::to_string(t.csvid); if(selected("Templates",n.c_str()))testing::RegisterTest("Templates",n.c_str(),nullptr,nullptr,__FILE__,__LINE__,[s](){return new TemplateTest(s);}); }
 if(!exact || suite=="Smoke")for(const auto &t:smoke_cards) { auto *s=&t; auto n="Card_"+std::to_string(t.csvid); if(selected("Smoke",n.c_str()))testing::RegisterTest("Smoke",n.c_str(),nullptr,nullptr,__FILE__,__LINE__,[s](){return new SmokeTest(s);}); }
 if(!requested.empty()) {
  auto remaining=requested;
  const auto &unit=*testing::UnitTest::GetInstance();
  for(int i=0;i<unit.total_test_suite_count();++i) {
   const auto &s=*unit.GetTestSuite(i);
   for(int j=0;j<s.total_test_count();++j)remaining.erase(std::string(s.name())+'.'+s.GetTestInfo(j)->name());
  }
  if(!remaining.empty()) {std::cerr<<"DUEL_HARNESS_ERROR: unregistered batch case "<<*remaining.begin()<<'\n';return 2;}
 }
 if(!journal.empty())testing::UnitTest::GetInstance()->listeners().Append(new BatchJournal(journal));
 if(GTEST_FLAG_GET(list_tests))return RUN_ALL_TESTS();
 if (!duel_test_initialize(DUEL_TEST_ASSETS)) { std::cerr<<"Missing real card database at "<<DUEL_TEST_ASSETS<<"\n"; return 2; }
 for(int i=1;i<argc;++i)if(!std::strcmp(argv[i],"--duel-presentation-probe"))duel_test_probe_presentation();
 return RUN_ALL_TESTS();
}

extern "C" int network_random(int player, int maximum);
extern "C" int g_active_player;
extern "C" int* shandalar_network_result(void);

TEST(NetworkRandomSnapshot, ResetRestoresRemotePacketAcrossCases) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  const int expected_remote = *shandalar_network_result();
  // An empty fixture has no prior remote result, independently of card effects.
  ASSERT_EQ(expected_remote, 0);
  int changed_remote = expected_remote;
  for (int attempt = 0; attempt < 64 && changed_remote == expected_remote; ++attempt) {
    network_random(g_active_player, 97);
    changed_remote = *shandalar_network_result();
  }
  ASSERT_NE(changed_remote, expected_remote);

  load_fixture(refs, "empty_main", 999);
  EXPECT_EQ(*shandalar_network_result(), expected_remote);
}

TEST(NetworkRandomSnapshot, RoundTripRestoresRemotePacket) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  network_random(g_active_player, 97);
  const int expected_remote = *shandalar_network_result();
  std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> saved(
      duel_test_capture(), duel_test_free_snapshot);
  ASSERT_NE(saved.get(), nullptr);
  int changed_remote = expected_remote;
  for (int attempt = 0; attempt < 64 && changed_remote == expected_remote; ++attempt) {
    network_random(g_active_player, 97);
    changed_remote = *shandalar_network_result();
  }
  ASSERT_NE(changed_remote, expected_remote);

  duel_test_restore(saved.get());
  EXPECT_EQ(*shandalar_network_result(), expected_remote);
}

TEST(NetworkRandomSnapshot, EitherHeadlessSeatConsumesTheSeededStream) {
  for (int player = 0; player < 2; ++player) {
    SCOPED_TRACE(player);
    Refs refs;
    load_fixture(refs, "empty_main", 123);
    uint32_t expected_state = 123;
    for (int draw = 0; draw < 3; ++draw) {
      SCOPED_TRACE(draw);
      expected_state ^= expected_state << 13;
      expected_state ^= expected_state >> 17;
      expected_state ^= expected_state << 5;
      const int expected = static_cast<int>(expected_state & 0x7fffffffu) % 97;
      EXPECT_EQ(network_random(player, 97), expected);
      EXPECT_EQ(*shandalar_network_result(), expected);
    }
  }
}

extern "C" int cant_be_responded_to;

TEST(ResponseWindowSnapshot, UnrespondableEntryDoesNotLeakAcrossResetOrReplay) {
  Refs refs;
  load_fixture(refs, "empty_main", 123);
  const int expected_response_flag = cant_be_responded_to;
  ASSERT_EQ(expected_response_flag, 0);
  std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> saved(
      duel_test_capture(), duel_test_free_snapshot);
  ASSERT_NE(saved.get(), nullptr);

  // Actual Captive Audience entry transfers control and marks its ETB unrespondable.
  duel_test_add(1, DUEL_ZONE_BATTLEFIELD, 19566, DUEL_STATE_UNTAPPED);
  ASSERT_EQ(cant_be_responded_to, 1);
  load_fixture(refs, "empty_main", 999);
  EXPECT_EQ(cant_be_responded_to, expected_response_flag);

  duel_test_add(1, DUEL_ZONE_BATTLEFIELD, 19566, DUEL_STATE_UNTAPPED);
  ASSERT_EQ(cant_be_responded_to, 1);
  duel_test_restore(saved.get());
  EXPECT_EQ(cant_be_responded_to, expected_response_flag);
}

// Private append-only regression snippet for duel_card_tests.cpp; not executed here.
// Requires the root-owned linked-legacy API declarations in duel_test_api.h.
// Armor Sliver3083: {2}{W}, 2/2; all Slivers have {2}: self +0/+1 until EOT.
// Virulent Sliver9050: implemented normal 1/1; poisonous is dormant without combat.
// tempest.c sliver_with_shared_shade_ability creates one real legacy per seat,
// each linked to the provider in targets[1], despite number_of_targets == 1.
// The selected Sliver is a cost/ability recipient, not an Oracle target.
extern "C" int network_random(int player, int maximum);

static void prepare_paid_linked_armor(Refs& refs, int owner, DuelTestRef& armor,
                                     DuelTestRef (&slivers)[2], DuelTestRef& wrong) {
  load_fixture(refs, "empty_main", 123);
  armor = duel_test_add(owner, DUEL_ZONE_HAND, 3083, 0);
  for (int actor = 0; actor < 2; ++actor)
    slivers[actor] = duel_test_add(actor, DUEL_ZONE_BATTLEFIELD, 9050, DUEL_STATE_UNTAPPED);
  wrong = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11238, DUEL_STATE_UNTAPPED);
  duel_test_prepare_fixture();
  duel_test_set_turn(owner, 0);
  for (int actor = 0; actor < 2; ++actor)
    for (int color = 0; color < 6; ++color)
      duel_test_set_mana(actor, color, 0);
  // A provider still in hand has not created a native linked effect.
  EXPECT_FALSE(duel_test_can_activate_linked_legacy(armor, 0, 1));
  EXPECT_FALSE(duel_test_can_activate_linked_legacy(armor, 1, 1));
  duel_test_set_mana(owner, 0, 2);
  duel_test_set_mana(owner, 5, 1);
  ASSERT_TRUE(duel_test_cast(armor));
  ASSERT_EQ(duel_test_stack_size(), 1);
  for (int actor = 0; actor < 2; ++actor)
    for (int color = 0; color < 6; ++color)
      EXPECT_EQ(duel_test_mana(actor, color), 0);
  duel_test_resolve();
  duel_test_refresh();
  ASSERT_EQ(duel_test_finish_choice_plan(), 0);
  ASSERT_EQ(duel_test_stack_size(), 0);
  ASSERT_TRUE(duel_test_inspect(armor).in_play);
  EXPECT_EQ(duel_test_inspect(armor).power, 2);
  EXPECT_EQ(duel_test_inspect(armor).toughness, 2);
  for (int actor = 0; actor < 2; ++actor) {
    EXPECT_EQ(duel_test_inspect(slivers[actor]).power, 1);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).toughness, 1);
  }
}

TEST(LinkedSliverLegacy, PaidEntryBothControllersQueryPurityAndReplay) {
  for (int owner : {0, 1}) for (int actor : {0, 1}) {
    SCOPED_TRACE(owner);
    SCOPED_TRACE(actor);
    Refs refs;
    DuelTestRef armor, slivers[2], wrong;
    prepare_paid_linked_armor(refs, owner, armor, slivers, wrong);
    ASSERT_FALSE(HasFatalFailure());

    duel_test_set_mana(actor, 0, 1);
    EXPECT_FALSE(duel_test_can_activate_linked_legacy(armor, actor, 1));
    duel_test_set_mana(actor, 0, 2);
    const std::string untouched = observable_state();
    const DuelTestRef absent = {-1, -1};
    for (DuelTestRef invalid : {absent, wrong}) {
      EXPECT_FALSE(duel_test_can_activate_linked_legacy(invalid, actor, 1));
      EXPECT_FALSE(duel_test_activate_linked_legacy(invalid, actor, 1));
    }
    for (int invalid_actor : {-1, 2}) {
      EXPECT_FALSE(duel_test_can_activate_linked_legacy(armor, invalid_actor, 1));
      EXPECT_FALSE(duel_test_activate_linked_legacy(armor, invalid_actor, 1));
    }
    for (int wrong_slot : {-1, 0, 20}) {
      EXPECT_FALSE(duel_test_can_activate_linked_legacy(armor, actor, wrong_slot));
      EXPECT_FALSE(duel_test_activate_linked_legacy(armor, actor, wrong_slot));
    }
    EXPECT_EQ(observable_state(), untouched);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);

    // The real legacy selector must consume this exact own-Sliver choice.
    duel_test_decision(DUEL_CHOICE_TARGET, actor, slivers[actor].player, slivers[actor].card);
    std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> ready(
        duel_test_capture(), duel_test_free_snapshot);
    ASSERT_NE(ready.get(), nullptr);
    EXPECT_TRUE(duel_test_can_activate_linked_legacy(armor, actor, 1));
    EXPECT_TRUE(duel_test_can_activate_linked_legacy(armor, actor, 1));
    EXPECT_EQ(observable_state(), untouched);
    const int after_queries = network_random(actor, 997);
    duel_test_restore(ready.get());
    EXPECT_EQ(network_random(actor, 997), after_queries);
    duel_test_restore(ready.get());

    ASSERT_TRUE(duel_test_activate_linked_legacy(armor, actor, 1));
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_mana(actor, 0), 0);
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).toughness, 1);
    duel_test_resolve();
    duel_test_refresh();
    ASSERT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).power, 1);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).toughness, 2);
    EXPECT_EQ(duel_test_inspect(slivers[1-actor]).toughness, 1);
    EXPECT_EQ(duel_test_inspect(armor).toughness, 2);
    const std::string resolved = observable_state();

    duel_test_restore(ready.get());
    ASSERT_TRUE(duel_test_activate_linked_legacy(armor, actor, 1));
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(observable_state(), resolved);
    duel_test_advance_turn();
    duel_test_refresh();
    EXPECT_EQ(duel_test_inspect(slivers[actor]).toughness, 1);
    EXPECT_EQ(duel_test_inspect(slivers[1-actor]).toughness, 1);
    EXPECT_EQ(duel_test_inspect(armor).toughness, 2);
  }
}

TEST(LinkedSliverLegacy, ProviderRemovalPreservesPaidActivationAndReplay) {
  for (int owner : {0, 1}) {
    SCOPED_TRACE(owner);
    const int actor = 1-owner;
    Refs refs;
    DuelTestRef armor, slivers[2], wrong;
    prepare_paid_linked_armor(refs, owner, armor, slivers, wrong);
    ASSERT_FALSE(HasFatalFailure());
    // Four real initial generic mana leaves two after the printed cost of two.
    // This keeps the later removed-provider query independently affordable.
    duel_test_set_mana(actor, 0, 4);
    duel_test_decision(DUEL_CHOICE_TARGET, actor, slivers[actor].player, slivers[actor].card);
    ASSERT_TRUE(duel_test_activate_linked_legacy(armor, actor, 1));
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_mana(actor, 0), 2);
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).toughness, 1);
    std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)> pending(
        duel_test_capture(), duel_test_free_snapshot);
    ASSERT_NE(pending.get(), nullptr);

    duel_test_destroy(armor);
    duel_test_refresh();
    ASSERT_FALSE(duel_test_inspect(armor).in_play);
    EXPECT_FALSE(duel_test_can_activate_linked_legacy(armor, actor, 1));
    EXPECT_FALSE(duel_test_activate_linked_legacy(armor, actor, 1));
    EXPECT_EQ(duel_test_mana(actor, 0), 2);
    ASSERT_EQ(duel_test_stack_size(), 1);
    duel_test_resolve();
    duel_test_refresh();
    ASSERT_EQ(duel_test_stack_size(), 0);
    EXPECT_TRUE(duel_test_inspect(slivers[actor]).in_play);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).power, 1);
    EXPECT_EQ(duel_test_inspect(slivers[actor]).toughness, 2);
    EXPECT_EQ(duel_test_inspect(slivers[owner]).toughness, 1);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    const std::string resolved = observable_state();

    duel_test_restore(pending.get());
    ASSERT_TRUE(duel_test_inspect(armor).in_play);
    ASSERT_EQ(duel_test_stack_size(), 1);
    duel_test_destroy(armor);
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(observable_state(), resolved);
  }
}

extern "C" void manalinkeh_add_counters_as_cost(int, int, int, int);
TEST(NamedCounterObservation, NativeTypesAndReplay) {
  // Native counter IDs from defs.h. This is an observer fixture, not a card
  // recipe: use distinct actual native stores so swapped aliases cannot pass.
  const int native_types[] = {62, 18, 81, 90};
  const char *names[] = {"javelin", "blaze", "pain", "pressure"};
  const int amounts[] = {3, 2, 5, 4};
  const int count = sizeof(native_types) / sizeof(native_types[0]);
  for (int owner : {0, 1}) {
    duel_test_reset(9004);
    DuelTestRef cards[4];
    for (int n = 0; n < count; ++n) cards[n] = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    auto other = duel_test_add(1-owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    duel_test_prepare_fixture();
    for (int n = 0; n < count; ++n)
      manalinkeh_add_counters_as_cost(cards[n].player, cards[n].card, native_types[n], amounts[n]);
    for (int n = 0; n < count; ++n) {
      EXPECT_EQ(duel_test_counter(cards[n], names[n]), amounts[n]);
      EXPECT_EQ(duel_test_counter(other, names[n]), 0);
      for (int k = 0; k < count; ++k) if (k != n) EXPECT_EQ(duel_test_counter(cards[n], names[k]), 0);
    }
    EXPECT_EQ(duel_test_counter(cards[0], "unknown_counter"), -1);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(saved);
    for (int n = 0; n < count; ++n) {
      manalinkeh_add_counters_as_cost(cards[n].player, cards[n].card, native_types[n], -amounts[n]);
      EXPECT_EQ(duel_test_counter(cards[n], names[n]), 0);
    }
    duel_test_restore(saved.get());
    for (int n = 0; n < count; ++n) EXPECT_EQ(duel_test_counter(cards[n], names[n]), amounts[n]);
    duel_test_reset(9004);
    auto clean = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    duel_test_prepare_fixture();
    for (const char *name : names) EXPECT_EQ(duel_test_counter(clean, name), 0);
  }
}

TEST(GraveyardReturnBridge, PaidModifiedReturnAndReplay) {
  for (int owner : {0, 1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 11165, 0);
    auto ordinary = duel_test_add(1-owner, DUEL_ZONE_GRAVEYARD, 106, 0);
    duel_test_prepare_fixture();
    duel_test_prepare_graveyard_abilities();
    EXPECT_FALSE(duel_test_can_activate_graveyard({owner, -1}));
    EXPECT_FALSE(duel_test_can_activate_graveyard(ordinary));
    EXPECT_FALSE(duel_test_can_activate_graveyard(source));
    duel_test_set_mana(owner, 0, 1);
    EXPECT_FALSE(duel_test_can_activate_graveyard(source));
    duel_test_set_mana(owner, 1, 1);
    duel_host_present_ai_dialogs(1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, 0);
    auto before = observable_state();
    ASSERT_TRUE(duel_test_can_activate_graveyard(source));
    ASSERT_TRUE(duel_test_can_activate_graveyard(source));
    EXPECT_EQ(observable_state(), before);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(ready.get());
      ASSERT_EQ(duel_test_activate_graveyard(source), 1);
      EXPECT_EQ(duel_test_stack_size(), 1);
      EXPECT_EQ(duel_test_mana(owner, 0), 0);
      EXPECT_EQ(duel_test_mana(owner, 1), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
      duel_test_resolve();
      duel_test_refresh();
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      EXPECT_EQ(duel_test_stack_size(), 0);
      ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 1);
      auto returned = duel_test_permanent_at(owner, 0);
      EXPECT_EQ(duel_test_inspect(returned).csvid, 11165);
      EXPECT_TRUE(duel_test_inspect(returned).tapped);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 0);
      if (replay) EXPECT_EQ(observable_state(), completed);
      else completed = observable_state();
      duel_test_ai_roundtrip();
      EXPECT_EQ(observable_state(), completed);
    }
  }
}

TEST(InternalEffectLookup, PaidUltimateLookupAndReplay) {
  for (int owner : {0, 1}) {
    duel_test_reset(9004);
    duel_test_set_turn(owner, 0);
    auto mountain = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 164, 0);
    auto koth = duel_test_add(owner, DUEL_ZONE_HAND, 11289, 0);
    duel_test_prepare_fixture();
    EXPECT_LT(duel_test_internal_effect(owner, 11290).card, 0);
    EXPECT_LT(duel_test_internal_effect(-1, 11290).card, 0);
    EXPECT_LT(duel_test_internal_effect(2, 11290).card, 0);
    EXPECT_LT(duel_test_internal_effect(owner, -1).card, 0);
    EXPECT_LT(duel_test_internal_effect(owner, 65536).card, 0);
    EXPECT_LT(duel_test_internal_effect(owner, 164).card, 0);
    duel_test_set_mana(owner, 0, 2);
    duel_test_set_mana(owner, 4, 2);
    duel_host_present_ai_dialogs(1);
    ASSERT_TRUE(duel_test_cast(koth));
    while (duel_test_stack_size() > 0) duel_test_resolve();
    ASSERT_EQ(duel_test_counter(koth, "loyalty"), 3);
    for (int n = 0; n < 3; ++n) {
      if (n) { duel_test_advance_turn(); duel_test_advance_turn(); }
      duel_test_activation_mode_decision(owner, koth, "Animate a land", 0, 0);
      duel_test_decision(DUEL_CHOICE_TARGET, owner, mountain.player, mountain.card);
      ASSERT_TRUE(duel_test_activate(koth));
      ASSERT_EQ(duel_test_finish_activation_mode(), 1);
      while (duel_test_stack_size() > 0) duel_test_resolve();
      ASSERT_EQ(duel_test_finish_choice_plan(), 0);
      ASSERT_EQ(duel_test_counter(koth, "loyalty"), 4+n);
      EXPECT_LT(duel_test_internal_effect(owner, 11290).card, 0);
    }
    duel_test_advance_turn(); duel_test_advance_turn();
    duel_test_activation_mode_decision(owner, koth, "Emblem", 0, 0);
    ASSERT_TRUE(duel_test_activate(koth));
    ASSERT_EQ(duel_test_finish_activation_mode(), 1);
    while (duel_test_stack_size() > 0) duel_test_resolve();
    ASSERT_EQ(duel_test_finish_choice_plan(), 0);
    auto effect = duel_test_internal_effect(owner, 11290);
    ASSERT_GE(effect.card, 0);
    EXPECT_EQ(effect.player, owner);
    EXPECT_EQ(duel_test_inspect(effect).csvid, 11290);
    EXPECT_TRUE(duel_test_inspect(effect).in_play);
    EXPECT_LT(duel_test_internal_effect(1-owner, 11290).card, 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 2);
    const std::string state = observable_state();
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> saved(duel_test_capture(),duel_test_free_snapshot);
    ASSERT_TRUE(saved);
    duel_test_reset(9004);
    EXPECT_LT(duel_test_internal_effect(owner, 11290).card, 0);
    duel_test_restore(saved.get());
    auto restored = duel_test_internal_effect(owner, 11290);
    EXPECT_EQ(restored.player, effect.player);
    EXPECT_EQ(restored.card, effect.card);
    EXPECT_EQ(observable_state(), state);
  }
}

TEST(DeferredTargetChoice, PaidCreationThenNativeTargetAndReplay) {
  for (int owner : {0,1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_HAND,106,0);
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);
    auto other=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    duel_test_prepare_fixture();
    duel_test_set_mana(owner,0,1);
    duel_test_set_mana(owner,3,1);
    duel_test_set_mana(owner,4,1);
    // No matching own permanent exists when this intent is queued.
    duel_test_target_csvid_decision(owner,owner,106);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for (int replay=0;replay<2;++replay) {
      if (replay) duel_test_restore(ready.get());
      ASSERT_TRUE(duel_test_cast(bear));
      duel_test_resolve();
      ASSERT_TRUE(duel_test_inspect(bear).in_play);
      ASSERT_TRUE(duel_test_cast(bolt));
      duel_test_resolve();
      duel_test_refresh();
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),2);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),0);
      EXPECT_TRUE(duel_test_inspect(other).in_play);
      EXPECT_EQ(duel_test_inspect(other).damage,0);
      for (int color=0;color<6;++color) EXPECT_EQ(duel_test_mana(owner,color),0);
      if (replay) EXPECT_EQ(observable_state(),completed);
      else completed=observable_state();
    }
  }
}

TEST(RegenerationShields, ProactiveActivationsConsumeOneShieldPerDestructionAndExpire) {
  for (int owner : {0, 1}) for (int shields : {1, 2}) for (int removal : {12594, 1471})
      for (bool cleanup : {false, true}) { // Murder or Terminate.
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " shields=" << shields
        << " removal=" << removal << " cleanup=" << cleanup);
    duel_test_reset(9006);
    duel_test_set_turn(owner, 0);
    auto victim = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 3691, DUEL_STATE_UNTAPPED); // Albino Troll.
    duel_test_prepare_fixture();
    duel_test_set_mana(owner, 0, shields);
    duel_test_set_mana(owner, 3, shields);
    for (int i = 0; i < shields; ++i) {
      ASSERT_TRUE(duel_test_can_activate(victim));
      ASSERT_TRUE(duel_test_activate(victim));
      duel_test_resolve();
    }
    EXPECT_FALSE(duel_test_inspect(victim).tapped);
    EXPECT_EQ(duel_test_mana(owner, 0), 0);
    EXPECT_EQ(duel_test_mana(owner, 3), 0);
    if (cleanup) duel_test_cleanup();
    const int survived = cleanup || removal == 1471 ? 0 : shields;
    if (survived) {
      auto shock = duel_test_add(1-owner, DUEL_ZONE_HAND, 1147, 0);
      duel_test_set_mana(1-owner, 4, 1);
      duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, victim.player, victim.card);
      ASSERT_TRUE(duel_test_cast(shock));
      duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(victim).damage, 2);
      EXPECT_FALSE(duel_test_inspect(victim).tapped);
      duel_test_begin_attackers();
      ASSERT_TRUE(duel_test_attack(victim));
      duel_test_finish_attackers();
      ASSERT_TRUE(duel_test_inspect(victim).attacking);
    }
    for (int i = 0; i <= survived; ++i) {
      auto spell = duel_test_add(1-owner, DUEL_ZONE_HAND, removal, 0);
      duel_test_set_mana(1-owner, 0, removal == 12594 ? 1 : 0);
      duel_test_set_mana(1-owner, 1, removal == 12594 ? 2 : 1);
      duel_test_set_mana(1-owner, 4, removal == 1471 ? 1 : 0);
      duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, victim.player, victim.card);
      ASSERT_TRUE(duel_test_cast(spell));
      duel_test_resolve();
      EXPECT_EQ(!!duel_test_inspect(victim).in_play, i < survived);
      if (i < survived) {
        EXPECT_TRUE(duel_test_inspect(victim).tapped);
        EXPECT_EQ(duel_test_inspect(victim).damage, 0);
        EXPECT_FALSE(duel_test_inspect(victim).attacking);
      }
    }
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 3691);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

TEST(RegenerationModes, IndependentPumpAndGrandeurRemainSelectable) {
  for (int owner : {0, 1}) {
    duel_test_reset(9007);
    duel_test_set_turn(owner, 0);
    auto dragon = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 1538, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    for (int color : {1, 3, 4}) duel_test_set_mana(owner, color, 1);
    duel_host_present_ai_dialogs(1);
    duel_test_activation_mode_decision(owner, dragon, "Pump", 0, 0);
    ASSERT_TRUE(duel_test_activate(dragon));
    EXPECT_EQ(duel_test_finish_activation_mode(), 1);
    duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(dragon).power, 9);
    EXPECT_EQ(duel_test_inspect(dragon).toughness, 8);
    EXPECT_EQ(duel_test_mana(owner, 4), 0);
    EXPECT_EQ(duel_test_mana(owner, 1), 1);
    EXPECT_EQ(duel_test_mana(owner, 3), 1);

    duel_test_reset(9008);
    duel_test_set_turn(owner, 0);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 239, DUEL_STATE_UNTAPPED); // Swamp.
    auto korlash = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 8956, DUEL_STATE_UNTAPPED);
    duel_test_add(owner, DUEL_ZONE_HAND, 8956, 0); // Available Grandeur cost.
    duel_test_prepare_fixture();
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 1, 1);
    duel_host_present_ai_dialogs(1);
    duel_test_activation_mode_decision(owner, korlash, "Regenerate", 0, 0);
    ASSERT_TRUE(duel_test_activate(korlash));
    EXPECT_EQ(duel_test_finish_activation_mode(), 1);
    duel_test_resolve();
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_mana(owner, 0), 0);
    EXPECT_EQ(duel_test_mana(owner, 1), 0);
    auto murder = duel_test_add(1-owner, DUEL_ZONE_HAND, 12594, 0);
    duel_test_set_mana(1-owner, 0, 1);
    duel_test_set_mana(1-owner, 1, 2);
    duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, korlash.player, korlash.card);
    ASSERT_TRUE(duel_test_cast(murder));
    duel_test_resolve();
    EXPECT_TRUE(duel_test_inspect(korlash).in_play);
    EXPECT_TRUE(duel_test_inspect(korlash).tapped);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

TEST(RegenerationTargets, SacrificedSourceShieldsAnArtifactAcrossControllers) {
  for (int owner : {0, 1}) for (int target_owner : {0, 1}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " target_owner=" << target_owner);
    duel_test_reset(9009);
    duel_test_set_turn(owner, 0);
    auto jar = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 6836, DUEL_STATE_UNTAPPED);
    auto ring = duel_test_add(target_owner, DUEL_ZONE_BATTLEFIELD, 230, DUEL_STATE_UNTAPPED); // Sol Ring.
    duel_test_prepare_fixture();
    ASSERT_TRUE(duel_test_can_activate(jar));
    duel_test_decision(DUEL_CHOICE_TARGET, owner, ring.player, ring.card);
    ASSERT_TRUE(duel_test_activate(jar));
    EXPECT_FALSE(duel_test_inspect(jar).in_play);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 6836);
    duel_test_resolve();
    EXPECT_FALSE(duel_test_inspect(ring).tapped);
    for (int attempt = 0; attempt < 2; ++attempt) {
      auto disenchant = duel_test_add(1-owner, DUEL_ZONE_HAND, 64, 0);
      duel_test_set_mana(1-owner, 0, 1);
      duel_test_set_mana(1-owner, 5, 1);
      duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, ring.player, ring.card);
      ASSERT_TRUE(duel_test_cast(disenchant));
      duel_test_resolve();
      EXPECT_EQ(!!duel_test_inspect(ring).in_play, attempt == 0);
      if (!attempt) EXPECT_TRUE(duel_test_inspect(ring).tapped);
    }
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

TEST(RegenerationCosts, ProactiveDiscardPaysOnceAndCreatesAConsumableShield) {
  for (int owner : {0, 1}) {
    duel_test_reset(9010);
    duel_test_set_turn(owner, 0);
    auto gnomes = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 3224, DUEL_STATE_UNTAPPED);
    duel_test_add(owner, DUEL_ZONE_HAND, 91, 0); // Forest pays the discard cost.
    duel_test_prepare_fixture();
    duel_test_set_discard_policy(1);
    ASSERT_TRUE(duel_test_activate(gnomes));
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 0);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 91);
    duel_test_resolve();
    EXPECT_FALSE(duel_test_inspect(gnomes).tapped);
    for (int attempt = 0; attempt < 2; ++attempt) {
      auto murder = duel_test_add(1-owner, DUEL_ZONE_HAND, 12594, 0);
      duel_test_set_mana(1-owner, 0, 1);
      duel_test_set_mana(1-owner, 1, 2);
      duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, gnomes.player, gnomes.card);
      ASSERT_TRUE(duel_test_cast(murder));
      duel_test_resolve();
      EXPECT_EQ(!!duel_test_inspect(gnomes).in_play, attempt == 0);
    }
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 2);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

TEST(RegenerationCosts, SelfSacrificeRemainsLegalDuringOrdinaryPriority) {
  for (int owner : {0, 1}) {
    duel_test_reset(9011);
    duel_test_set_turn(owner, 0);
    auto slasher = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11517, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    ASSERT_TRUE(duel_test_can_activate(slasher));
    if (!owner) duel_test_decision(DUEL_CHOICE_TARGET, owner, slasher.player, slasher.card);
    ASSERT_TRUE(duel_test_activate(slasher));
    EXPECT_FALSE(duel_test_inspect(slasher).in_play);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 11517);
    EXPECT_EQ(duel_test_stack_size(), 1);
    duel_test_resolve();
    EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

static void fund_bloodthirst_control() {
  for (int p : {0, 1}) for (int color = 0; color < 6; ++color)
    duel_test_set_mana(p, color, 10);
}

static void bloodthirst_bolt(int recipient, bool response) {
  auto bolt = duel_test_add(0, DUEL_ZONE_HAND, 145, 0);
  duel_test_decision(DUEL_CHOICE_TARGET, 0, recipient, -1);
  ASSERT_TRUE(response ? duel_test_cast_response(bolt) : duel_test_cast(bolt));
}

TEST(BloodthirstTiming, PendingSpellsHaveNoCountersAndEntryIncludesLaterDamage) {
  for (int owner : {0, 1}) for (int csvid : {11783, 8105}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " csvid=" << csvid);
    duel_test_reset(9013);
    duel_test_set_turn(owner, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, csvid, 0);
    duel_test_prepare_fixture();
    fund_bloodthirst_control();
    bloodthirst_bolt(1-owner, false);
    duel_test_resolve();
    ASSERT_TRUE(duel_test_cast(source));
    ASSERT_TRUE(duel_test_announce_spell(source));
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_inspect(source).plus1_counters, 0);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      bloodthirst_bolt(1-owner, true);
      ASSERT_EQ(duel_test_stack_size(), 2);
      duel_test_resolve();
      EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_inspect(source).plus1_counters, csvid == 8105 ? 6 : 1);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(BloodthirstGrants, CastGrantsSurviveTheirSourcesAndSnapshotRestore) {
  for (int owner : {0, 1}) for (int grants : {1, 2}) for (bool scales : {false, true}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " grants=" << grants << " scales=" << scales);
    duel_test_reset(9014);
    duel_test_set_turn(owner, 0);
    std::vector<DuelTestRef> lords;
    for (int i = 0; i < grants; ++i)
      lords.push_back(duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11784, DUEL_STATE_UNTAPPED));
    if (scales) duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 14279, 0);
    auto child = duel_test_add(owner, DUEL_ZONE_HAND, 10398, 0);
    duel_test_prepare_fixture();
    fund_bloodthirst_control();
    ASSERT_TRUE(duel_test_cast(child));
    ASSERT_TRUE(duel_test_announce_spell(child));
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_inspect(child).plus1_counters, 0);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      bloodthirst_bolt(1-owner, true);
      for (auto lord : lords) {
        auto bounce = duel_test_add(0, DUEL_ZONE_HAND, 260, 0);
        duel_test_decision(DUEL_CHOICE_TARGET, 0, lord.player, lord.card);
        ASSERT_TRUE(duel_test_cast_response(bounce));
      }
      ASSERT_EQ(duel_test_stack_size(), grants + 2);
      duel_test_resolve();
      for (auto lord : lords) EXPECT_FALSE(duel_test_inspect(lord).in_play);
      EXPECT_TRUE(duel_test_inspect(child).in_play);
      EXPECT_EQ(duel_test_inspect(child).plus1_counters, grants * (scales ? 4 : 3));
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(BloodthirstTiming, CloneEntryAppliesTheCopiedAbilityExactlyOnce) {
  for (int owner : {0, 1}) {
    duel_test_reset(9016);
    duel_test_set_turn(owner, 0);
    auto original = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 8120, DUEL_STATE_UNTAPPED);
    auto clone = duel_test_add(owner, DUEL_ZONE_HAND, 10399, 0);
    duel_test_prepare_fixture();
    fund_bloodthirst_control();
    bloodthirst_bolt(1-owner, false);
    duel_test_resolve();
    duel_test_decision(DUEL_CHOICE_TARGET, owner, original.player, original.card);
    ASSERT_TRUE(duel_test_cast(clone));
    duel_test_resolve();
    EXPECT_TRUE(duel_test_inspect(clone).in_play);
    EXPECT_EQ(duel_test_inspect(clone).plus1_counters, 2);
    EXPECT_EQ(duel_test_inspect(clone).power, 3);
    EXPECT_EQ(duel_test_inspect(original).plus1_counters, 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

TEST(BloodthirstGrants, NoncastVampiresDoNotReceiveTheCastTrigger) {
  for (int owner : {0, 1}) {
    duel_test_reset(9015);
    duel_test_set_turn(owner, 0);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11784, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    fund_bloodthirst_control();
    bloodthirst_bolt(1-owner, false);
    duel_test_resolve();
    auto child = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 10398, DUEL_STATE_UNTAPPED);
    EXPECT_TRUE(duel_test_inspect(child).in_play);
    EXPECT_EQ(duel_test_inspect(child).plus1_counters, 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

TEST(ScavengeTiming, SelectsBeforePriorityAndValidatesTheSameTargetAtResolution) {
  for (int owner : {0, 1}) for (int csvid : {12699, 12826}) for (int response = 0; response < 3; ++response) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " csvid=" << csvid << " response=" << response);
    duel_test_reset(9017);
    auto source = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, csvid, 0);
    auto target = duel_test_add(1-owner, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
    auto spare = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    duel_test_prepare_graveyard_abilities();
    duel_test_set_turn(owner, 0);
    duel_host_present_ai_dialogs(1);
    for (int p : {0, 1}) for (int color = 0; color < 6; ++color) duel_test_set_mana(p, color, 10);
    ASSERT_TRUE(duel_test_can_activate_graveyard(source));
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, -1);
    duel_test_decision(DUEL_CHOICE_TARGET, owner, target.player, target.card);
    ASSERT_GT(duel_test_activate_graveyard(source), 0);
    ASSERT_EQ(duel_test_finish_choice_plan(), 0); // Target chosen before priority.
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_inspect(target).plus1_counters, 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 0);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), csvid);
    EXPECT_EQ(duel_test_mana(owner, 0), csvid == 12699 ? 6 : 10);
    EXPECT_EQ(duel_test_mana(owner, 3), csvid == 12699 ? 8 : 10);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      if (response) {
        int caster = response == 1 ? 0 : 1-owner;
        auto spell = duel_test_add(caster, DUEL_ZONE_HAND, response == 1 ? 260 : 12050, 0);
        duel_test_decision(DUEL_CHOICE_TARGET, caster, target.player, target.card);
        ASSERT_TRUE(duel_test_cast(spell));
        ASSERT_EQ(duel_test_stack_size(), 2);
      }
      duel_test_resolve();
      if (response == 1) EXPECT_FALSE(duel_test_inspect(target).in_play);
      else EXPECT_EQ(duel_test_inspect(target).plus1_counters, response ? 0 : csvid == 12699 ? 5 : 1);
      EXPECT_EQ(duel_test_inspect(spare).plus1_counters, 0); // No replacement recipient.
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 1);
      EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), csvid);
      EXPECT_EQ(duel_test_mana(owner, 0), csvid == 12699 ? 6 : 10);
      EXPECT_EQ(duel_test_mana(owner, 3), csvid == 12699 ? 8 : 10);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(ScavengeTiming, ConsecutiveActivationsKeepIndependentRecipientsAndAmounts) {
  for (int owner : {0, 1}) {
    duel_test_reset(9018);
    duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 12699, 0);
    duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 12826, 0);
    auto first = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
    auto second = duel_test_add(1-owner, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    duel_test_prepare_graveyard_abilities();
    duel_test_set_turn(owner, 0);
    duel_host_present_ai_dialogs(1);
    for (int color = 0; color < 6; ++color) duel_test_set_mana(owner, color, 10);
    for (int activation = 0; activation < 2; ++activation) {
      int csvid = activation ? 12826 : 12699;
      int index = -1;
      for (int i = 0; i < duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD); ++i)
        if (duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, i) == csvid) index = i;
      ASSERT_GE(index, 0);
      DuelTestRef source{owner, index}, target = activation ? second : first;
      ASSERT_TRUE(duel_test_can_activate_graveyard(source));
      duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, -1);
      duel_test_decision(DUEL_CHOICE_TARGET, owner, target.player, target.card);
      ASSERT_GT(duel_test_activate_graveyard(source), 0);
      ASSERT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(first).plus1_counters, 5);
      EXPECT_EQ(duel_test_inspect(second).plus1_counters, activation ? 1 : 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), activation + 1);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(GraveyardTargets, SelectedCopiesKeepTheirIdentityAcrossResponsesAndSnapshots) {
  for (int owner : {0, 1}) for (int response = 0; response < 3; ++response) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " response=" << response);
    duel_test_reset(9019);
    if (response == 1) duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 91, 0);
    auto selected = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 106, 0);
    auto unselected = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 106, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 11485, 0);
    auto reclaim = duel_test_add(owner, DUEL_ZONE_HAND, 3544, 0);
    DuelTestRef scour{owner, -1};
    if (response == 2) {
      scour = duel_test_add(owner, DUEL_ZONE_HAND, 12276, 0);
      duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
      duel_test_add(owner, DUEL_ZONE_LIBRARY, 126, 0);
    }
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    duel_host_present_ai_dialogs(1);
    for (int color = 0; color < 6; ++color) duel_test_set_mana(owner, color, 10);
    int selected_identity = graveyard_source[owner][selected.card];
    int unselected_identity = graveyard_source[owner][unselected.card];
    ASSERT_NE(selected_identity, unselected_identity);
    duel_test_decision(DUEL_CHOICE_ZONE, owner, -3, 106);
    duel_test_decision(DUEL_CHOICE_ZONE, owner, -1, -1); // Select only the first copy.
    ASSERT_TRUE(duel_test_cast(source));
    ASSERT_EQ(duel_test_stack_size(), 1);
    ASSERT_EQ(duel_test_finish_choice_plan(), 0);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      if (response == 2) {
        // Reclaim resolves first, then Scour mills that selected card back into
        // the graveyard before the original recovery spell resolves.
        duel_test_decision(DUEL_CHOICE_TARGET, owner, owner, -1);
        ASSERT_TRUE(duel_test_cast_response(scour));
      }
      duel_test_decision(DUEL_CHOICE_ZONE, owner, -3, response == 1 ? 91 : 106);
      ASSERT_TRUE(duel_test_cast_response(reclaim));
      duel_test_resolve_response();
      EXPECT_EQ(duel_test_stack_size(), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), response == 0 ? 0 : 1);
      if (response == 1) {
        EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_HAND, 0), 106);
        EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_LIBRARY, 0), 91);
      } else if (response == 2) {
        EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_HAND, 0), 126);
        EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 2), 106);
        EXPECT_NE(graveyard_source[owner][2], selected_identity);
      } else {
        EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_LIBRARY, 0), 106);
      }
      EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 106);
      EXPECT_EQ(graveyard_source[owner][0], unselected_identity);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

extern "C" int can_activate_mana_source(int, int, int);

TEST(EggResponseWindows, CounteringKeepsPaidCostsAndPreventsBothManaAndDraw) {
  for (int owner : {0, 1}) for (int id : {4962, 5529, 5622, 5692, 5700, 5721}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " id=" << id);
    duel_test_reset(9020);
    auto source = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, id, DUEL_STATE_UNTAPPED);
    auto stifle = duel_test_add(1-owner, DUEL_ZONE_HAND, 6585, 0);
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    duel_host_present_ai_dialogs(1);
    duel_test_set_mana(owner, 0, id == 4962 ? 1 : 2);
    duel_test_set_mana(1-owner, 2, 1);
    EXPECT_FALSE(can_activate_mana_source(owner, source.card, 0));
    ASSERT_TRUE(duel_test_activate(source));
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), id);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 1);
    for (int color = 0; color < 6; ++color) EXPECT_EQ(duel_test_mana(owner, color), 0);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_cast(stifle));
      ASSERT_EQ(duel_test_stack_size(), 2);
      duel_test_resolve();
      EXPECT_EQ(duel_test_stack_size(), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 1);
      for (int color = 0; color < 6; ++color) EXPECT_EQ(duel_test_mana(owner, color), 0);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(EggResponseWindows, SeparateDeathDrawTriggersRemainManaPaymentSources) {
  for (int owner : {0, 1}) for (int id : {8501, 7984, 230}) {
    duel_test_reset(9021);
    auto source = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, id, DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    duel_test_set_mana(owner, 0, 2);
    EXPECT_TRUE(can_activate_mana_source(owner, source.card, 0));
    EXPECT_TRUE(duel_test_can_activate(source));
  }
}

TEST(GuildLocketCosts, DrawPaysItsTaxOnceWhileManaRemainsFree) {
  for (int owner : {0, 1}) for (int draw : {0, 1}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " draw=" << draw);
    duel_test_reset(9022);
    auto source = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 19299, DUEL_STATE_UNTAPPED);
    auto ring = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 230, draw ? DUEL_STATE_UNTAPPED : DUEL_STATE_TAPPED);
    duel_test_add(1-owner, DUEL_ZONE_BATTLEFIELD, 7975, 0); // Suppression Field.
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 126, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    duel_host_present_ai_dialogs(1);
    duel_test_set_mana(owner, 5, 4);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      if (draw || owner == 0)
        duel_test_activation_mode_decision(owner, source, draw ? "Draw 2 cards" : "Get mana", 4, draw);
      if (draw) {
        if (owner == 0) duel_test_decision(DUEL_CHOICE_MANA, owner, ring.card, -1);
      } else duel_test_decision(DUEL_CHOICE_COLOR, owner, 4, -1);
      ASSERT_TRUE(duel_test_activate(source));
      if (draw || owner == 0) ASSERT_EQ(duel_test_finish_activation_mode(), draw);
      EXPECT_EQ(duel_test_stack_size(), draw);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 2);
      EXPECT_EQ(duel_test_mana(owner, 0), 0);
      EXPECT_EQ(duel_test_mana(owner, 4), draw ? 0 : 1);
      EXPECT_EQ(duel_test_mana(owner, 5), draw ? 0 : 4);
      EXPECT_TRUE(duel_test_inspect(ring).tapped);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), draw);
      if (draw) {
        duel_test_resolve();
        EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 2);
        EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 0);
      } else EXPECT_TRUE(duel_test_inspect(source).tapped);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(LibrarySearchResolution, ZeroQuantityAfterAResponseStillShufflesAcrossSnapshots) {
  for (int owner : {0, 1}) for (int id : {12547, 16933, 17334}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " id=" << id);
    duel_test_reset(9023);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, id, 0);
    bool land = id == 12547;
    auto context = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, land ? 91 : 106,
                                 land ? DUEL_STATE_UNTAPPED : DUEL_STATE_TAPPED);
    auto response = duel_test_add(1-owner, DUEL_ZONE_HAND, land ? 585 : 12594, 0);
    for (int card : {91, 126, 164}) duel_test_add(owner, DUEL_ZONE_LIBRARY, card, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    for (int player : {0, 1}) for (int color = 0; color < 6; ++color)
      duel_test_set_mana(player, color, 10);
    ASSERT_TRUE(duel_test_cast(source));
    ASSERT_EQ(duel_test_shuffle_count(owner), 0);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, owner, context.card);
      ASSERT_TRUE(duel_test_cast_response(response));
      ASSERT_EQ(duel_test_stack_size(), 2);
      duel_test_resolve_response();
      EXPECT_EQ(duel_test_stack_size(), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 3);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), land ? 1 : 0);
      EXPECT_EQ(duel_test_shuffle_count(owner), 1);
      EXPECT_EQ(duel_test_shuffle_count(1-owner), 0);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(OptionalTriggerSelection, SearchMayBeAcceptedOrDeclinedByEitherSeatAcrossSnapshots) {
  for (int owner : {0, 1}) for (int accept : {0, 1}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " accept=" << accept);
    duel_test_reset(9024);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 15634, 0); // Loam Larva.
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 126, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 3, 1);
    ASSERT_TRUE(duel_test_cast(source));
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      if (accept) {
        duel_test_decision(DUEL_CHOICE_PRIORITY, owner, -3, 15634);
        duel_test_decision(DUEL_CHOICE_ZONE, owner, -3, 126);
      }
      duel_test_resolve();
      EXPECT_EQ(duel_test_stack_size(), 0);
      EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 2);
      EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_LIBRARY, 0), accept ? 126 : 91);
      EXPECT_EQ(duel_test_shuffle_count(owner), accept);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

extern "C" int manalinkeh_get_specific_storm_count(int);

TEST(CommittedCastHistory, FirstAndSecondTriggersSeePendingAndCounteredCastsAcrossSnapshots) {
  for (int owner : {0, 1}) for (int turn : {0, 1}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " turn=" << turn);
    duel_test_reset(9025);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 15621, 0); // Jori En.
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 16487, 0); // Rashmi.
    auto first = duel_test_add(owner, DUEL_ZONE_HAND, 88, 0);
    auto second = duel_test_add(owner, DUEL_ZONE_HAND, 88, 0);
    auto third = duel_test_add(owner, DUEL_ZONE_HAND, 88, 0);
    auto counter = duel_test_add(1-owner, DUEL_ZONE_HAND, 48, 0);
    for (int n = 0; n < 8; ++n) duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(turn, 0);
    for (int player : {0, 1}) for (int color = 0; color < 6; ++color)
      duel_test_set_mana(player, color, 20);
    ASSERT_TRUE(duel_test_cast(first));
    ASSERT_EQ(manalinkeh_get_specific_storm_count(owner), 0);
    if (owner == 0) duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1); // Rashmi's reveal notice.
    ASSERT_TRUE(duel_test_announce_spell(first));
    ASSERT_EQ(manalinkeh_get_specific_storm_count(owner), 1);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 7);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_cast_response(second));
      ASSERT_TRUE(duel_test_announce_spell(second));
      ASSERT_EQ(manalinkeh_get_specific_storm_count(owner), 2);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 6);
      ASSERT_TRUE(duel_test_cast_response(counter));
      duel_test_resolve_response();
      EXPECT_EQ(manalinkeh_get_specific_storm_count(owner), 2);
      EXPECT_EQ(manalinkeh_get_specific_storm_count(1-owner), 1);
      ASSERT_TRUE(duel_test_cast(third));
      ASSERT_TRUE(duel_test_announce_spell(third));
      EXPECT_EQ(manalinkeh_get_specific_storm_count(owner), 3);
      duel_test_resolve();
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 6);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 2);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 3);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(CommittedCastHistory, StormCopiesUsePriorSpellsAndDoNotBecomeAdditionalCasts) {
  for (int owner : {0, 1}) for (int csvid : {8532,17937}) {
    duel_test_reset(9026);
    auto first = duel_test_add(owner, DUEL_ZONE_HAND, 88, 0);
    auto second = duel_test_add(owner, DUEL_ZONE_HAND, 88, 0);
    auto storm = duel_test_add(owner, DUEL_ZONE_HAND, csvid, 0); // Empty the Warrens / Crow Storm.
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    for (int color = 0; color < 6; ++color) duel_test_set_mana(owner, color, 20);
    for (auto spell : {first, second}) {
      ASSERT_TRUE(duel_test_cast(spell));
      duel_test_resolve();
    }
    ASSERT_EQ(manalinkeh_get_specific_storm_count(owner), 2);
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_cast(storm));
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
      ASSERT_TRUE(duel_test_announce_spell(storm));
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), csvid==8532?4:2);
      duel_test_resolve();
      EXPECT_EQ(manalinkeh_get_specific_storm_count(owner), 3);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), csvid==8532?6:3);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(CommittedCastHistory, NestedFreeCastKeepsTheOriginalOrdinalAndPriorSpellCount) {
  for (int owner : {0, 1}) for (int turn : {0, 1}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " turn=" << turn);
    duel_test_reset(9027);
    // Rashmi resolves first and casts Fog before the other sources collect
    // their triggers for the original Divination.
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 16487, 0);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 19506, 0);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 15621, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 10405, 0);
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 88, 0);
    for (int n = 0; n < 8; ++n) duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(turn, 0);
    duel_host_present_ai_dialogs(1);
    for (int color = 0; color < 6; ++color) duel_test_set_mana(owner, color, 20);
    ASSERT_TRUE(duel_test_cast(source));
    auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay = 0; replay < 2; ++replay) {
      if (replay) duel_test_restore(saved.get());
      duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1); // Reveal notice before the play choice.
      duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1); // Cast the revealed Fog.
      ASSERT_TRUE(duel_test_announce_spell(source));
      EXPECT_EQ(manalinkeh_get_specific_storm_count(owner), 2);
      duel_test_resolve();
      // One second-spell draw and the original Divination's two cards.
      // Fog's storm copy is not another cast; Divination has no prior spell.
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 5);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 3);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 2);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      duel_test_check_invariants();
    }
  }
}

TEST(CommittedCastHistory, RashmiRequiresStrictlyLowerManaValueThanTheTriggeringSpell) {
  for (int owner : {0, 1}) {
    duel_test_reset(9028);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 16487, 0); // Rashmi has mana value four.
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 88, 0); // Fog has mana value one.
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 88, 0); // Equal value: draw it, without a cast offer.
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_prepare_fixture();
    duel_test_set_turn(owner, 0);
    duel_test_set_mana(owner, 3, 1);
    ASSERT_TRUE(duel_test_cast(source));
    if (owner == 0) duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_TRUE(duel_test_announce_spell(source));
    EXPECT_EQ(manalinkeh_get_specific_storm_count(owner), 1);
    duel_test_resolve();
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_LIBRARY, 0), 91);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_HAND, 0), 88);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    duel_test_check_invariants();
  }
}

static std::vector<DuelTestRef> cleanup_recipients;
static int observe_cleanup_context(int player, int card, int event) {
  if (event == 0x22) { // EVENT_CLEANUP.
    EXPECT_EQ(g_affected_card_controller, player);
    EXPECT_EQ(g_affected_card, card);
    cleanup_recipients.push_back({player, card});
    // A nested ordinary query must restore this recipient's cleanup context.
    manalinkeh_dispatch_event_to_single_card(1-player, 0, 0x73, player, -1); // EVENT_CAN_ACTIVATE.
    EXPECT_EQ(g_affected_card_controller, player);
    EXPECT_EQ(g_affected_card, card);
  }
  return 0;
}

TEST(CleanupDispatch, EachInvisibleLegacyReceivesItsOwnContextAndRestoresTheCaller) {
  duel_test_reset(9012);
  duel_test_set_turn(0, 0);
  std::vector<DuelTestRef> expected;
  for (int owner : {0, 1}) {
    auto source = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, DUEL_STATE_UNTAPPED);
    for (int i = 0; i < 2; ++i) {
      int legacy = manalinkeh_create_legacy_effect(owner, source.card, observe_cleanup_context);
      ASSERT_GE(legacy, 0);
      expected.push_back({owner, legacy});
    }
  }
  duel_test_prepare_fixture();
  cleanup_recipients.clear();
  g_affected_card_controller = 1;
  g_affected_card = 0;
  dispatch_event(-1, -1, 0x22); // Production cleanup broadcast.
  EXPECT_EQ(g_affected_card_controller, 1);
  EXPECT_EQ(g_affected_card, 0);
  ASSERT_EQ(cleanup_recipients.size(), expected.size());
  for (size_t i = 0; i < expected.size(); ++i) {
    EXPECT_EQ(cleanup_recipients[i].player, expected[i].player);
    EXPECT_EQ(cleanup_recipients[i].card, expected[i].card);
  }
  duel_test_check_invariants();
}

TEST(CascadeZones, ScansPastRemovedPrefixAndPreservesExistingExile) {
  for (int owner : {0, 1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 10246, 0); // Bloodbraid Elf, 2RG.
    for (int id : {91, 91, 91, 106, 188})
      duel_test_add(owner, DUEL_ZONE_LIBRARY, id, 0);
    duel_test_add(owner, DUEL_ZONE_EXILE, 91, 0);
    duel_test_add(owner, DUEL_ZONE_EXILE, 106, 0);
    duel_test_prepare_fixture();
    duel_test_set_mana(owner, 0, 2);
    duel_test_set_mana(owner, 3, 1);
    duel_test_set_mana(owner, 4, 1);
    duel_host_present_ai_dialogs(1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_TRUE(duel_test_cast(source));
    ASSERT_TRUE(duel_test_announce_spell(source));
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 2);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 4);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_LIBRARY, 0), 188);
    for (int i = 1; i < 4; ++i)
      EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_LIBRARY, i), 91);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 2);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), 91);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 1), 106);
    for (int color = 0; color < 6; ++color)
      EXPECT_EQ(duel_test_mana(owner, color), 0);
  }
}

TEST(TemporaryPowerToughnessSwitch, AlternatingCastersComposeAndExpire) {
  for (int owner : {0, 1}) for (int first_caster : {0, 1}) for (int repetitions : {1, 2, 3}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " first_caster=" << first_caster
                                  << " repetitions=" << repetitions);
    duel_test_reset(9005);
    duel_test_set_turn(owner, 0);
    auto creature = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11091, 0); // Armored Cancrix, 2/5.
    DuelTestRef spells[3];
    int mana[2] = {0, 0};
    for (int i = 0; i < repetitions; ++i)
    {
      int caster = (i + first_caster) % 2 ? 1-owner : owner;
      spells[i] = duel_test_add(caster, DUEL_ZONE_HAND, 3966, 0); // About Face.
      ++mana[caster];
    }
    for (int seat : {0, 1}) for (int i = 0; i < 3; ++i)
      duel_test_add(seat, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_prepare_fixture();
    duel_test_set_mana(owner, 4, mana[owner]);
    duel_test_set_mana(1-owner, 4, mana[1-owner]);
    for (int i = 0; i < repetitions; ++i) {
      duel_test_decision(DUEL_CHOICE_TARGET, spells[i].player, creature.player, creature.card);
      ASSERT_TRUE(duel_test_cast(spells[i]));
      duel_test_resolve();
      duel_test_refresh();
      EXPECT_EQ(duel_test_inspect(creature).power, i % 2 ? 2 : 5);
      EXPECT_EQ(duel_test_inspect(creature).toughness, i % 2 ? 5 : 2);
    }
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_mana(owner, 4), 0);
    EXPECT_EQ(duel_test_mana(1-owner, 4), 0);
    duel_test_advance_turn();
    duel_test_refresh();
    EXPECT_EQ(duel_test_inspect(creature).power, 2);
    EXPECT_EQ(duel_test_inspect(creature).toughness, 5);
  }
}

TEST(DepartureTriggers, ExtractorDemonTracksOtherCreaturesFromANonzeroSlot) {
  for (int owner : {0, 1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner, 0);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11586, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 10141, 0);
    auto bear = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    auto shock = duel_test_add(owner, DUEL_ZONE_HAND, 1147, 0);
    auto murder = duel_test_add(1-owner, DUEL_ZONE_HAND, 12594, 0);
    duel_test_add(1-owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_add(1-owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_prepare_fixture();
    duel_test_set_mana(owner, 4, 1);
    duel_test_decision(DUEL_CHOICE_TARGET, owner, bear.player, bear.card);
    if (owner == 0) duel_test_source_trigger_decision(owner, source);
    duel_test_decision(DUEL_CHOICE_TARGET, owner, 1-owner, -1);
    ASSERT_TRUE(duel_test_cast(shock));
    duel_test_resolve();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_zone_count(1-owner, DUEL_ZONE_LIBRARY), 0);
    EXPECT_EQ(duel_test_zone_count(1-owner, DUEL_ZONE_GRAVEYARD), 2);
    EXPECT_TRUE(duel_test_inspect(source).in_play);
    duel_test_set_mana(1-owner, 0, 1);
    duel_test_set_mana(1-owner, 1, 2);
    duel_test_decision(DUEL_CHOICE_TARGET, 1-owner, source.player, source.card);
    ASSERT_TRUE(duel_test_cast(murder));
    duel_test_resolve();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_zone_count(1-owner, DUEL_ZONE_GRAVEYARD), 3);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 3);
  }
}

TEST(EquipmentCosts, ZeroEquipAndMetalcraftApplyTaxAndReductionOnce) {
  for (int owner : {0, 1}) for (int metalcraft : {0, 1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner, 0);
    auto equipment = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, metalcraft ? 11195 : 7557, 0);
    auto bear = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 106, 0);
    duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 6616, 0); // Auriok Steelshaper.
    duel_test_add(1-owner, DUEL_ZONE_BATTLEFIELD, 7975, 0); // Suppression Field.
    if (metalcraft) {
      duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11667, 0); // Puresteel Paladin.
      duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11586, 0);
      duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 11586, 0);
    }
    duel_test_prepare_fixture();
    EXPECT_FALSE(duel_test_can_activate(equipment));
    duel_test_set_mana(owner, 0, 1);
    ASSERT_TRUE(duel_test_can_activate(equipment));
    duel_test_decision(DUEL_CHOICE_TARGET, owner, bear.player, bear.card);
    ASSERT_TRUE(duel_test_activate(equipment));
    EXPECT_EQ(duel_test_mana(owner, 0), 0);
    duel_test_resolve();
    duel_test_refresh();
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_inspect(bear).power, metalcraft ? 2 : 3);
    EXPECT_EQ(duel_test_inspect(bear).toughness, metalcraft ? 5 : 2);
  }
}

TEST(GraveyardReturnBridge, ExiledSourceDoesNotReturnAnotherCopy) {
  for (int owner : {0, 1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 11165, 0);
    duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 11165, 0);
    auto purify = duel_test_add(owner, DUEL_ZONE_HAND, 12046, 0);
    duel_test_prepare_fixture();
    duel_test_prepare_graveyard_abilities();
    duel_test_set_mana(owner, 0, 1);
    duel_test_set_mana(owner, 1, 1);
    duel_test_set_mana(owner, 5, 1);
    duel_host_present_ai_dialogs(1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, -1);
    ASSERT_EQ(duel_test_activate_graveyard(source), 1);
    ASSERT_EQ(duel_test_stack_size(), 1);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 2);
    duel_test_decision(DUEL_CHOICE_ZONE, owner, 0, -1);
    ASSERT_TRUE(duel_test_cast(purify));
    ASSERT_EQ(duel_test_stack_size(), 2);
    duel_test_resolve();
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), 11165);
    EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 11165);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 1);
  }
}

TEST(GraveyardReturnBridge, PaidTopLibraryModeAndReplay) {
  for (int owner : {0,1}) {
    duel_test_reset(9005);
    duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,13675,0);
    duel_test_prepare_fixture();
    duel_test_prepare_graveyard_abilities();
    duel_test_set_mana(owner,0,5);
    duel_test_set_mana(owner,1,2);
    ASSERT_TRUE(duel_test_can_activate_graveyard(source));
    duel_host_present_ai_dialogs(1);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
    std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)> ready(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for (int replay=0;replay<2;++replay) {
      if (replay) duel_test_restore(ready.get());
      ASSERT_EQ(duel_test_activate_graveyard(source),1);
      EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);
      EXPECT_EQ(duel_test_mana(owner,1),0);
      duel_test_resolve();
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),1);
      EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_LIBRARY,0),13675);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),0);
      if (replay) EXPECT_EQ(observable_state(),completed);
      else completed=observable_state();
    }
  }
}

TEST(RuntimeAssets, CanonicalRarityFileIsReadable) {
  std::ifstream file("rarity.dat",std::ios::binary);
  ASSERT_TRUE(file.good());
  unsigned char header[8]{};
  file.read(reinterpret_cast<char*>(header),8);
  ASSERT_EQ(file.gcount(),8);
  auto little32=[&](int offset) {
    return static_cast<unsigned>(header[offset]) | static_cast<unsigned>(header[offset+1])<<8 |
           static_cast<unsigned>(header[offset+2])<<16 | static_cast<unsigned>(header[offset+3])<<24;
  };
  EXPECT_EQ(little32(0),24941u);
  EXPECT_EQ(little32(4),219u);
  file.seekg(0,std::ios::end);
  EXPECT_EQ(static_cast<std::streamoff>(file.tellg()),8+24941*((219*3+7)/8));
  std::ifstream menus("menus.txt",std::ios::binary);
  ASSERT_TRUE(menus.good());
  std::string menu_text((std::istreambuf_iterator<char>(menus)),std::istreambuf_iterator<char>());
  EXPECT_NE(menu_text.find("@EXPANSIONCATEGORIES"),std::string::npos);
  std::ifstream watermarks("watermarks.csv",std::ios::binary);
  ASSERT_TRUE(watermarks.good());
  std::string first_line;
  std::getline(watermarks,first_line);
  EXPECT_EQ(first_line.find("id;watermark;"),0u);
  // INI misses silently default, so verify the real parsed metadata as well.
  EXPECT_EQ(duel_test_watermark_matches(17902,"leagueofdastardlydoom"),1);
  EXPECT_EQ(duel_test_watermark_matches(17902,"agentsofsneak"),0);
  EXPECT_EQ(duel_test_watermark_matches(91,"green"),0); // decorative, saturation0
}

static bool conditional_step(const Step& s,DuelTestRef ref) {
  const std::string op=s.op;
  if(op=="choose_dialog_if_offered")duel_test_dialog_if_offered(s.player,s.value,s.property,s.other,s.index);
  else if(op=="choose_zone_if_offered")duel_test_zone_if_offered(s.player,s.value,s.property);
  else if(op=="choose_target_if_offered")duel_test_target_if_offered(s.player,ref,s.value,s.property);
  else if(op=="choose_x_if_offered")duel_test_x_if_offered(s.player,ref,s.index,s.value,s.property);
  else if(op=="seal_conditional_choice")duel_test_seal_conditional_choice();
  else if(op=="finish_conditional_choice") { const int selected=duel_test_finish_conditional_choice(); if(s.value < -1 || s.value > 1)duel_host_fail("conditional finish receipt must be -1, 0 or 1"); if(s.value!=-1) { EXPECT_EQ(selected,s.value); } }
  else return false;
  return true;
}

// Conditional input boundary controls. Raw UI calls below qualify the input
// adapter itself; real paid card controls separately prove legal engine flow.
extern "C" int do_dialog(int,int,int,int,int,const char*,int);
static void conditional_wallet(int player,int generic,int black,int blue,int green) {
  for(int c=0;c<6;++c)duel_test_set_mana(player,c,c==0?generic:c==1?black:c==2?blue:c==3?green:0);
}
TEST(ConditionalChoice, MandatoryBriefingSelectsRealCardAndReplaysForEitherSeat) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);
    duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,19434,0);
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,1147,0);
    duel_test_prepare_fixture();conditional_wallet(owner,0,0,2,0);
    ASSERT_TRUE(duel_test_cast(source));
    duel_test_zone_if_offered(owner,1147,"Select target instant or sorcery card.");
    duel_test_seal_conditional_choice();
    auto snapshot=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(snapshot.get());
      duel_test_resolve();
      EXPECT_EQ(duel_test_finish_conditional_choice(),1);
      EXPECT_EQ(duel_test_offered_selection_required(),1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),2);
      auto permission=duel_test_internal_effect(owner,902);
      EXPECT_GE(permission.card,0);EXPECT_TRUE(duel_test_inspect(permission).in_play);
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    }
  }
}
TEST(ConditionalChoice, PaidTargetStillUsesNativeLegalityAndPhysicalPump) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto growth=duel_test_add(owner,DUEL_ZONE_HAND,97,0);
    duel_test_prepare_fixture();conditional_wallet(owner,0,0,0,1);
    duel_test_target_if_offered(owner,bear,106,"Select target creature.");
    duel_test_seal_conditional_choice();
    ASSERT_TRUE(duel_test_cast(growth));EXPECT_EQ(duel_test_finish_conditional_choice(),1);
    EXPECT_EQ(duel_test_stack_size(),1);duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(bear).power,5);EXPECT_EQ(duel_test_inspect(bear).toughness,5);
    EXPECT_EQ(duel_test_mana(owner,3),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ConditionalChoice, AutomaticUniqueLegalSearchCanFinishWithoutHostRequest) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);duel_test_set_turn(owner,0);
    auto tutor=duel_test_add(owner,DUEL_ZONE_HAND,1017,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,106,0);duel_test_prepare_fixture();
    conditional_wallet(owner,2,2,0,0);ASSERT_TRUE(duel_test_cast(tutor));
    duel_test_zone_if_offered(owner,106,"Select a card.");duel_test_seal_conditional_choice();
    // Existing native automatic-choice path; only one actual legal library card.
    duel_host_set_ai_choices(1);duel_test_resolve();duel_host_set_ai_choices(0);
    EXPECT_EQ(duel_test_finish_conditional_choice(),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),106);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ConditionalChoice, DisplayedCardDialogIdentityAndRequiredFollowupReplay) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,97,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    duel_test_prepare_fixture();conditional_wallet(owner,0,0,0,1);
    duel_test_dialog_if_offered(owner,97," Cast\n Pass","Cast",0);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,bear.player,bear.card);
    duel_test_seal_conditional_choice();
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      EXPECT_EQ(do_dialog(owner,source.player,source.card,-1,-1," Cast\n Pass",1),0);
      ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_finish_conditional_choice(),1);
      duel_test_resolve();EXPECT_EQ(duel_test_inspect(bear).power,5);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
    }
  }
}
TEST(ConditionalChoice, PaidFirstDrawMiracleUsesActualFullcardTemporaryDisplayIdentity) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);duel_test_set_turn(owner,0);
    auto cantrip=duel_test_add(owner,DUEL_ZONE_HAND,7353,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,12482,0);duel_test_prepare_fixture();
    // Actual U cantrip leaves the printed1U Miracle payment in the pool.
    conditional_wallet(owner,1,0,2,0);ASSERT_TRUE(duel_test_cast(cantrip));
    duel_test_dialog_if_offered(owner,12482," Cast\n Pass","Cast",0);
    duel_test_seal_conditional_choice();duel_test_resolve();
    EXPECT_EQ(duel_test_finish_conditional_choice(),1);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_EXILE),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_EXILE,0),12482);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),7353);
    for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_advance_scheduled_turn(),owner);
  }
}
TEST(ConditionalChoice, NativeDialogHeaderSeparatorsAndDisabledIndexesSelectCorrectEnabledAnswer) {
  struct Example {const char *prompt,*answer;int index;};
  const Example examples[]={
    {"Heading\n Cast\n Pass","Cast",0},
    {"Cast\n Cast\n Pass","Cast",0}, // Header equal to answer is not an option.
    {"Heading\n\n Cast\n\nPass","Pass",1},
    {"Heading\n\n Cast\n\n Pass"," Pass",1}, // Exact native post-separator whitespace.
    {"Heading\n >Cast\n Pass","Cast",0},
    {" _Locked\n Cast\n Pass","Cast",1} // Disabled option still occupies index0.
  };
  for(int owner:{0,1})for(const auto &example:examples) {
    Refs refs;load_fixture(refs,"empty_main",813);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,97,0);duel_test_prepare_fixture();
    auto before=observable_state();
    duel_test_dialog_if_offered(owner,97,example.prompt,example.answer,example.index);
    duel_test_seal_conditional_choice();
    EXPECT_EQ(do_dialog(owner,source.player,source.card,-1,-1,example.prompt,0),example.index);
    EXPECT_EQ(duel_test_finish_conditional_choice(),1);
    EXPECT_EQ(observable_state(),before);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ConditionalChoice, DeclaredSamePromptDialogFromDifferentDisplayedCardAndReplay) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);
    auto root=duel_test_add(owner,DUEL_ZONE_HAND,97,0);
    auto child=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);duel_test_prepare_fixture();
    const auto before=observable_state();
    duel_test_dialog_if_offered(owner,97," Cast\n Pass","Cast",0);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);duel_test_seal_conditional_choice();
    EXPECT_EQ(do_dialog(owner,root.player,root.card,-1,-1," Cast\n Pass",0),0);
    auto selected=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(selected.get());
      EXPECT_EQ(do_dialog(owner,child.player,child.card,-1,-1," Cast\n Pass",0),1);
      EXPECT_EQ(duel_test_finish_conditional_choice(),1);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(observable_state(),before);
    }
  }
}
TEST(ConditionalChoice, PaidCommonBondDeclaredTwoTargetsSharePromptAndRetainNativeValidation) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",813);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto giant=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,110,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,12687,0);duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==0 || color==3 || color==5 ? 1:0);
    duel_test_target_if_offered(owner,bear,106,"Select target creature.");
    duel_test_decision(DUEL_CHOICE_TARGET,owner,giant.player,giant.card);duel_test_seal_conditional_choice();
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_cast(spell));EXPECT_EQ(duel_test_finish_conditional_choice(),1);
      EXPECT_EQ(duel_test_stack_size(),1);duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(bear).plus1_counters,1);EXPECT_EQ(duel_test_inspect(giant).plus1_counters,1);
      EXPECT_EQ(duel_test_inspect(bear).power,3);EXPECT_EQ(duel_test_inspect(giant).power,4);
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    }
  }
}
TEST(ConditionalChoice, AbsentBranchDoesNotConsumeEarlierOrLaterOrdinaryInputsAndResetClearsIt) {
  Refs refs;load_fixture(refs,"empty_main",813);
  duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);
  duel_test_zone_if_offered(0,106,"Select a card.");
  duel_test_decision(DUEL_CHOICE_TARGET,0,0,0);duel_test_seal_conditional_choice();
  EXPECT_EQ(duel_host_choose(DUEL_CHOICE_DIALOG,0,"Earlier ordinary input",0,nullptr,nullptr),0);
  const Step neutral={"finish_conditional_choice","","","",0,-1,0,0,0}; EXPECT_TRUE(conditional_step(neutral,{-1,-1}));
  duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);
  EXPECT_EQ(duel_test_finish_choice_plan(),1); // Ordinary input was not retired.
  duel_test_zone_if_offered(0,106,"Select a card.");duel_test_seal_conditional_choice();
  duel_test_reset(813);EXPECT_EQ(duel_test_finish_choice_plan(),0); exercise_selected_neutral_dispatch();
}
static DuelTestRef conditional_reject_fixture() {
  Refs refs;load_fixture(refs,"empty_main",813);
  auto bear=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,106,0);duel_test_prepare_fixture();return bear;
}
TEST(DISABLED_ConditionalChoiceReject, WrongKind) {
  auto b=conditional_reject_fixture();duel_test_target_if_offered(0,b,106,"Select target creature.");
  duel_test_seal_conditional_choice();duel_host_choose(DUEL_CHOICE_NUMBER,0,"Select target creature.",2,nullptr,nullptr);
}
TEST(DISABLED_ConditionalChoiceReject, WrongActor) {
  auto b=conditional_reject_fixture();duel_test_target_if_offered(0,b,106,"Select target creature.");
  duel_test_seal_conditional_choice();int c;duel_host_choose_target(1,"Select target creature.",0,&c);
}
TEST(DISABLED_ConditionalChoiceReject, WrongPrompt) {
  auto b=conditional_reject_fixture();duel_test_target_if_offered(0,b,106,"Select target creature.");
  duel_test_seal_conditional_choice();int c;duel_host_choose_target(0,"Select target creature. ",0,&c);
}
TEST(DISABLED_ConditionalChoiceReject, WrongDialogCard) {
  auto b=conditional_reject_fixture();duel_test_dialog_if_offered(0,97," Cast\n Pass","Cast",0);
  duel_test_seal_conditional_choice();do_dialog(0,b.player,b.card,-1,-1," Cast\n Pass",1);
}
TEST(DISABLED_ConditionalChoiceReject, WrongAnswer) {
  auto b=conditional_reject_fixture();duel_test_dialog_if_offered(0,106," Cast\n Pass","Cast",1);
  duel_test_seal_conditional_choice();do_dialog(0,b.player,b.card,-1,-1," Cast\n Pass",1);
}
TEST(DISABLED_ConditionalChoiceReject, WrongMandatoryCardNeverCancels) {
  Refs refs;load_fixture(refs,"empty_main",813);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,19434,0);duel_test_add(0,DUEL_ZONE_GRAVEYARD,1147,0);
  duel_test_prepare_fixture();conditional_wallet(0,0,0,2,0);ASSERT_TRUE(duel_test_cast(source));
  duel_test_zone_if_offered(0,91,"Select target instant or sorcery card.");duel_test_seal_conditional_choice();duel_test_resolve();
}
TEST(DISABLED_ConditionalChoiceReject, StaleTarget) {
  auto b=conditional_reject_fixture();duel_test_target_if_offered(0,b,106,"Select target creature.");
  duel_test_seal_conditional_choice();duel_test_destroy(b);int c;duel_host_choose_target(0,"Select target creature.",0,&c);
}
TEST(DISABLED_ConditionalChoiceReject, OfferedIllegalCardStillRejectedByNativeValidator) {
  Refs refs;load_fixture(refs,"empty_main",813);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,19434,0);
  duel_test_add(0,DUEL_ZONE_GRAVEYARD,1147,0);duel_test_add(0,DUEL_ZONE_GRAVEYARD,91,0);
  duel_test_prepare_fixture();conditional_wallet(0,0,0,2,0);ASSERT_TRUE(duel_test_cast(source));
  duel_test_zone_if_offered(0,91,"Select target instant or sorcery card.");
  duel_test_seal_conditional_choice();duel_test_resolve();
}
TEST(DISABLED_ConditionalChoiceReject, IllegalProtectedTargetStillRejectedByNativeValidator) {
  Refs refs;load_fixture(refs,"empty_main",813);
  auto protected_creature=duel_test_add(1,DUEL_ZONE_BATTLEFIELD,1310,0);
  duel_test_add(0,DUEL_ZONE_BATTLEFIELD,106,0); // Independent legal target keeps admission valid.
  auto growth=duel_test_add(0,DUEL_ZONE_HAND,97,0);duel_test_prepare_fixture();
  conditional_wallet(0,0,0,0,1);
  duel_test_target_if_offered(0,protected_creature,1310,"Select target creature.");
  duel_test_seal_conditional_choice();duel_test_cast(growth);
}
TEST(DISABLED_ConditionalChoiceReject, RequiredFollowupMissing) {
  auto b=conditional_reject_fixture();duel_test_dialog_if_offered(0,106," Cast\n Pass","Cast",0);
  duel_test_decision(DUEL_CHOICE_TARGET,0,b.player,b.card);duel_test_seal_conditional_choice();
  do_dialog(0,b.player,b.card,-1,-1," Cast\n Pass",1);duel_test_finish_conditional_choice();
}
TEST(DISABLED_ConditionalChoiceReject, SecondRequest) {
  auto b=conditional_reject_fixture();duel_test_dialog_if_offered(0,106," Cast\n Pass","Cast",0);
  duel_test_seal_conditional_choice();do_dialog(0,b.player,b.card,-1,-1," Cast\n Pass",1);
  do_dialog(0,b.player,b.card,-1,-1," Cast\n Pass",1);
}
TEST(DISABLED_ConditionalChoiceReject, OrdinaryUnusedStillFails) {
  conditional_reject_fixture();duel_test_zone_if_offered(0,106,"Select a card.");
  duel_test_seal_conditional_choice();duel_test_finish_conditional_choice();
  duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);duel_test_finish_decisions();
}
TEST(DISABLED_ConditionalChoiceReject, ActiveFrameCannotBeFinishedByOrdinaryPlan) {
  conditional_reject_fixture();duel_test_zone_if_offered(0,106,"Select a card.");
  duel_test_seal_conditional_choice();duel_test_finish_choice_plan();
}
TEST(DISABLED_ConditionalChoiceReject, UnsealedFrameCannotAnswer) {
  auto b=conditional_reject_fixture();duel_test_dialog_if_offered(0,106," Cast\n Pass","Cast",0);
  do_dialog(0,b.player,b.card,-1,-1," Cast\n Pass",1);
}
TEST(DISABLED_ConditionalChoiceReject, HeaderPhysicalLineIndexIsNotNativeOptionIndex) {
  conditional_reject_fixture();
  duel_test_dialog_if_offered(0,97,"Heading\n Cast\n Pass","Cast",1);
}
TEST(DISABLED_ConditionalChoiceReject, BlankSeparatorDoesNotShiftNativeOptionIndex) {
  conditional_reject_fixture();
  duel_test_dialog_if_offered(0,97,"Heading\n\n Cast\n Pass","Cast",2);
}
TEST(DISABLED_ConditionalChoiceReject, DisabledUnderscoreOptionCannotBeSelected) {
  conditional_reject_fixture();
  duel_test_dialog_if_offered(0,97," _Cast\n Pass","_Cast",0);
}
TEST(DISABLED_ConditionalChoiceReject, HeaderTextIsNeverAnOption) {
  conditional_reject_fixture();
  duel_test_dialog_if_offered(0,97,"Heading\n Pass","Heading",0);
}

// Same existing test group exercises neutral cleanup after both absent and
// selected roots. Required declared followups must still be consumed first.
static void exercise_selected_neutral_dispatch() {
  Refs refs;load_fixture(refs,"empty_main",813);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,97,0);duel_test_prepare_fixture();
  const auto before=observable_state();
  duel_test_dialog_if_offered(0,97," Cast\n Pass","Cast",0);
  duel_test_decision(DUEL_CHOICE_DIALOG,0,1,-1);duel_test_seal_conditional_choice();
  EXPECT_EQ(do_dialog(0,source.player,source.card,-1,-1," Cast\n Pass",0),0);
  EXPECT_EQ(do_dialog(0,source.player,source.card,-1,-1," Cast\n Pass",0),1);
  const Step neutral={"finish_conditional_choice","","","",0,-1,0,0,0};
  EXPECT_TRUE(conditional_step(neutral,{-1,-1}));
  EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(observable_state(),before);
}

static void conditional_x_wallet(int owner,int generic,int red,int green=0,int white=0) {
  for(int p=0;p<2;++p)for(int c=0;c<6;++c)
    duel_test_set_mana(p,c,p==owner?(c==0?generic:c==4?red:c==3?green:c==5?white:0):0);
}
static void conditional_x_target(int owner,DuelTestRef target) {
  duel_test_decision(DUEL_CHOICE_TARGET,owner,target.player,target.card);
}
TEST(ConditionalX, ActualZeroAndPositivePaidCastsForEitherSeat) {
  for(int owner:{0,1})for(int x:{0,2}) {
    Refs refs;load_fixture(refs,"empty_main",837);duel_test_set_turn(owner,0);
    auto target=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,110,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,14246,0);duel_test_prepare_fixture();
    conditional_x_wallet(owner,x,1);
    duel_test_x_if_offered(owner,source,14246,x,"Choose X");conditional_x_target(owner,target);duel_test_seal_conditional_choice();
    ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_finish_conditional_choice(),1);
    EXPECT_EQ(duel_test_spell_target_count(source),1);EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,4),0);
    duel_test_resolve();EXPECT_EQ(duel_test_inspect(target).damage,x);EXPECT_EQ(duel_test_life(0),20);EXPECT_EQ(duel_test_life(1),20);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ConditionalX, ActualUnfundedCastDenialRetiresOnlyDeclaredBranch) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",837);duel_test_set_turn(owner,0);
    auto target=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,110,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,14246,0);duel_test_prepare_fixture();conditional_x_wallet(owner,0,0);
    duel_test_x_if_offered(owner,source,14246,0,"Choose X");conditional_x_target(owner,target);duel_test_seal_conditional_choice();
    const auto before=observable_state();EXPECT_FALSE(duel_test_cast(source));EXPECT_EQ(duel_test_finish_conditional_choice(),0);
    EXPECT_EQ(observable_state(),before);EXPECT_TRUE(duel_test_inspect(source).in_hand);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ConditionalX, ActualFixedCostCastHasNoXRequest) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",837);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,106,0);duel_test_prepare_fixture();conditional_x_wallet(owner,1,0,1);
    duel_test_x_if_offered(owner,source,106,2,"Choose X");duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);duel_test_seal_conditional_choice();
    ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_finish_conditional_choice(),0);EXPECT_EQ(duel_test_spell_target_count(source),0);
    duel_test_resolve();EXPECT_TRUE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_inspect(source).power,2);
    EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,3),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(ConditionalX, SourceBoundSealedIntentSurvivesSnapshotAndAIRoundtrip) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",837);duel_test_set_turn(owner,0);
    auto target=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,110,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,14246,0);duel_test_prepare_fixture();conditional_x_wallet(owner,2,1);
    duel_test_x_if_offered(owner,source,14246,2,"Choose X");conditional_x_target(owner,target);duel_test_seal_conditional_choice();
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string expected;
    for(int replay=0;replay<2;++replay) {
      if(replay)duel_test_restore(saved.get());
      ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_finish_conditional_choice(),1);duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(target).damage,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      const auto before=observable_state();manalinkeh_backup_data_for_ai();manalinkeh_restore_data_for_ai();EXPECT_EQ(observable_state(),before);
      if(!replay)expected=before;else EXPECT_EQ(before,expected);
    }
  }
}
TEST(ConditionalX, EarlierAndLaterOrdinaryInputsRemainIndependentAndResetClearsIntent) {
  Refs refs;load_fixture(refs,"empty_main",837);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,106,0);duel_test_prepare_fixture();conditional_x_wallet(0,0,0);
  duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);
  duel_test_x_if_offered(0,source,106,0,"Choose X");duel_test_decision(DUEL_CHOICE_TARGET,0,1,-1);duel_test_seal_conditional_choice();
  EXPECT_EQ(duel_host_choose(DUEL_CHOICE_DIALOG,0,"Earlier ordinary input",0,nullptr,nullptr),0);
  EXPECT_FALSE(duel_test_cast(source));EXPECT_EQ(duel_test_finish_conditional_choice(),0);
  duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);EXPECT_EQ(duel_test_finish_choice_plan(),1);
  duel_test_x_if_offered(0,source,106,0,"Choose X");duel_test_seal_conditional_choice();duel_test_reset(837);EXPECT_EQ(duel_test_finish_choice_plan(),0);
}
TEST(ConditionalX, TypedDispatchUsesRealResponseCastAndKeepsParentTargetObservationReadOnly) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",837);duel_test_set_turn(owner,0);
    auto parent=duel_test_add(1-owner,DUEL_ZONE_HAND,1147,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,19611,0);duel_test_prepare_fixture();conditional_x_wallet(1-owner,0,1);
    duel_test_decision(DUEL_CHOICE_TARGET,1-owner,owner,-1);ASSERT_TRUE(duel_test_cast(parent));
    conditional_x_wallet(owner,2,2);
    const Step root={"choose_x_if_offered","source","","Choose X",owner,2,0,19611,0};EXPECT_TRUE(conditional_step(root,source));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);duel_test_seal_conditional_choice();
    ASSERT_TRUE(duel_test_cast_response(source));EXPECT_EQ(duel_test_finish_conditional_choice(),1);
    const auto before=observable_state();EXPECT_EQ(duel_test_spell_target_count(parent),1);EXPECT_EQ(duel_test_spell_target_count(source),1);EXPECT_EQ(observable_state(),before);
    duel_test_resolve_response();EXPECT_EQ(duel_test_life(0),18);EXPECT_EQ(duel_test_life(1),18);EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(PendingSpellTargets, CountsTwoRealTargetsWithoutMutatingThePendingSpell) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",837);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0), giant=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,110,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,12687,0);duel_test_prepare_fixture();conditional_x_wallet(owner,1,0,1,1);
    conditional_x_target(owner,bear);conditional_x_target(owner,giant);ASSERT_TRUE(duel_test_cast(source));
    const auto before=observable_state();EXPECT_EQ(duel_test_spell_target_count(source),2);EXPECT_EQ(duel_test_spell_target_count(source),2);EXPECT_EQ(observable_state(),before);
    duel_test_resolve();EXPECT_EQ(duel_test_inspect(bear).plus1_counters,1);EXPECT_EQ(duel_test_inspect(giant).plus1_counters,1);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(PendingSpellTargets, CountsZeroOnARealUntargetedSpell) {
  Refs refs;load_fixture(refs,"empty_main",837);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,106,0);duel_test_prepare_fixture();conditional_x_wallet(0,1,0,1);
  ASSERT_TRUE(duel_test_cast(source));const auto before=observable_state();EXPECT_EQ(duel_test_spell_target_count(source),0);EXPECT_EQ(observable_state(),before);
  duel_test_resolve();EXPECT_TRUE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_finish_choice_plan(),0);
}
static DuelTestRef conditional_x_reject_fixture(int generic=2) {
  Refs refs;load_fixture(refs,"empty_main",837);
  auto source=duel_test_add(0,DUEL_ZONE_HAND,14246,0);duel_test_prepare_fixture();conditional_x_wallet(0,generic,1);return source;
}
TEST(DISABLED_ConditionalXReject, WrongSource) {
  auto source=conditional_x_reject_fixture();auto other=duel_test_add(0,DUEL_ZONE_HAND,65,0);
  duel_test_x_if_offered(0,source,14246,0,"Choose X");duel_test_seal_conditional_choice();duel_test_cast(other);
}
TEST(DISABLED_ConditionalXReject, WrongActor) {auto s=conditional_x_reject_fixture();duel_test_x_if_offered(1,s,14246,0,"Choose X");}
TEST(DISABLED_ConditionalXReject, WrongCard) {auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,65,0,"Choose X");}
TEST(DISABLED_ConditionalXReject, NotInHand) {
  conditional_x_reject_fixture();auto s=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,106,0);duel_test_x_if_offered(0,s,106,0,"Choose X");
}
TEST(DISABLED_ConditionalXReject, WrongPrompt) {auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,0,"Choose X ");}
TEST(DISABLED_ConditionalXReject, NegativeValue) {auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,-1,"Choose X");}
TEST(DISABLED_ConditionalXReject, AboveNativeMaximum) {
  Refs refs;load_fixture(refs,"empty_main",837);
  auto s=duel_test_add(0,DUEL_ZONE_HAND,2032,0);duel_test_prepare_fixture();conditional_x_wallet(0,1,1);
  duel_test_x_if_offered(0,s,2032,3,"Choose X");duel_test_seal_conditional_choice();duel_test_cast(s);
}
TEST(DISABLED_ConditionalXReject, WrongKind) {
  auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,0,"Choose X");duel_test_seal_conditional_choice();duel_host_choose(DUEL_CHOICE_NUMBER,0,"Choose X",2,nullptr,nullptr);
}
TEST(DISABLED_ConditionalXReject, OutsideCast) {
  auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,0,"Choose X");duel_test_seal_conditional_choice();duel_host_choose_x(0,2);
}
TEST(DISABLED_ConditionalXReject, MissingRequiredTarget) {
  auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,2,"Choose X");duel_test_seal_conditional_choice();duel_test_cast(s);
}
TEST(DISABLED_ConditionalXReject, UnusedRequiredChild) {
  auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,2,"Choose X");
  duel_test_decision(DUEL_CHOICE_TARGET,0,1,-1);duel_test_decision(DUEL_CHOICE_TARGET,0,1,-1);duel_test_seal_conditional_choice();duel_test_cast(s);duel_test_finish_conditional_choice();
}
TEST(DISABLED_ConditionalXReject, NoCompletedCast) {
  auto s=conditional_x_reject_fixture();duel_test_x_if_offered(0,s,14246,0,"Choose X");duel_test_seal_conditional_choice();duel_test_finish_conditional_choice();
}
TEST(DISABLED_ConditionalXReject, SecondCastBeforeFinish) {
  auto s=conditional_x_reject_fixture(0);conditional_x_wallet(0,0,0);
  duel_test_x_if_offered(0,s,14246,0,"Choose X");duel_test_seal_conditional_choice();duel_test_cast(s);duel_test_cast(s);
}
TEST(DISABLED_PendingSpellTargetsReject, HandCardIsNotAPendingSpell) {auto s=conditional_x_reject_fixture();duel_test_spell_target_count(s);}

TEST(NextUntapRestriction, SharedFinalityExpiresAfterOneActualUntapAcrossUpkeepHistories) {
  for(int owner:{0,1})for(int csvid:{17190,17094,17209,17149,17164})for(bool skip_upkeep:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" csvid="<<csvid<<" skip_upkeep="<<skip_upkeep);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    for(int p:{0,1})for(int i=0;i<8;++i)duel_test_add(p,DUEL_ZONE_LIBRARY,91,0);
    auto land0=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto land1=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,126,DUEL_STATE_TAPPED);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,DUEL_STATE_TAPPED);
    auto other_land=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto other_ring=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,230,0);
    if(skip_upkeep)duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,7048,0); // Eon Hub: engine skips upkeep.
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);
    duel_test_prepare_fixture();
    if(csvid==17164)duel_test_decision(DUEL_CHOICE_TARGET,owner,other_ring.player,other_ring.card);
    if(csvid==17149)duel_test_decision(DUEL_CHOICE_ZONE,0,-1,-1); // Exile-list notice.
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
    EXPECT_FALSE(duel_test_inspect(other_land).tapped);EXPECT_TRUE(duel_test_inspect(land0).tapped);
    duel_test_advance_turn();
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto two_untaps=[&](){
      ASSERT_TRUE(duel_test_untap_step(owner));
      EXPECT_TRUE(duel_test_inspect(land0).tapped);EXPECT_TRUE(duel_test_inspect(land1).tapped);
      EXPECT_FALSE(duel_test_inspect(ring).tapped);ASSERT_TRUE(duel_test_upkeep_step(owner));
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
      EXPECT_FALSE(duel_test_inspect(land0).tapped);EXPECT_FALSE(duel_test_inspect(land1).tapped);
      ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    two_untaps();auto completed=observable_state();
    duel_test_restore(ready.get());duel_test_ai_roundtrip();two_untaps();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(NextUntapRestriction, SkippingTheWholeStepDoesNotConsumeTheRestriction) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto land=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto stasis=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,233,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,17209,0); // Rhonas's Last Stand.
    auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,585,0);
    duel_test_prepare_fixture();ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));EXPECT_TRUE(duel_test_inspect(land).tapped);
    duel_test_set_mana(owner,2,2);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,stasis.player,stasis.card);
    ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));EXPECT_TRUE(duel_test_inspect(land).tapped);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));EXPECT_FALSE(duel_test_inspect(land).tapped);
    duel_test_check_invariants();
  }
}

TEST(SpellTargetSelection, StriveResolvesWithNoTargetsOnAnEmptyBattlefield) {
  // Printed base payments from the pinned Oracle; no extra targets are chosen.
  static const int cards[][7] = {
    {13836,0,0,1,0,0,0},
    {13839,0,0,0,0,0,1},
    {13851,0,0,0,0,1,0},
    {13857,2,0,0,1,0,0},
    {13858,2,0,0,1,0,0},
    {13860,0,1,0,0,0,0},
    {13870,0,0,0,0,1,1},
    {13905,1,0,0,0,2,0},
    {13908,2,0,1,0,0,0},
    {13920,0,0,1,0,0,0},
    {13926,0,0,0,0,0,1},
    {13935,0,0,0,1,0,0},
    {13945,2,0,0,0,0,1},
    {13952,2,0,1,0,0,0},
    {13966,0,0,0,0,1,0},
    {13971,1,0,0,1,0,0},
    {13976,2,2,0,0,0,0},
    {13979,1,0,0,1,0,0},
    {14001,1,0,0,0,1,0}
  };
  for(int owner:{0,1})for(const auto& entry:cards) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" csvid="<<entry[0]);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,entry[0],0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,p==owner?entry[color+1]:0);
    EXPECT_TRUE(duel_test_can_cast(source));ASSERT_TRUE(duel_test_cast(source));
    EXPECT_EQ(duel_test_spell_target_count(source),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    duel_test_resolve();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_zone_count(0,DUEL_ZONE_BATTLEFIELD),0);EXPECT_EQ(duel_test_zone_count(1,DUEL_ZONE_BATTLEFIELD),0);
    auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();
    duel_test_resolve();EXPECT_EQ(observable_state(),completed);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_check_invariants();
  }
}
TEST(SpellTargetSelection, StriveCanFinishBeforePickingOnAPopulatedBattlefield) {
  for(int owner:{0,1})for(int csvid:{13857,13905}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto own=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto other=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,csvid==13857?2:1);duel_test_set_mana(owner,csvid==13857?3:4,csvid==13857?1:2);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,-1,-2); // Done, distinct from canceling the cast.
    ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_spell_target_count(source),0);duel_test_resolve();
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_TRUE(duel_test_inspect(own).tapped);EXPECT_TRUE(duel_test_inspect(other).tapped);
    EXPECT_EQ(duel_test_inspect(own).power,2);EXPECT_EQ(duel_test_inspect(other).power,2);
    for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);duel_test_check_invariants();
  }
}
TEST(SpellTargetSelection, ZeroTargetXDoesNotRelaxRequiredTargetsOrCreateRedirectTargets) {
  for(int owner:{0,1})for(int targets:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,388,0); // Word of Binding.
    auto required=duel_test_add(owner,DUEL_ZONE_HAND,12340,0); // Death Wind still needs a creature.
    auto deflection=duel_test_add(1-owner,DUEL_ZONE_HAND,1013,0);
    duel_test_prepare_fixture();EXPECT_FALSE(duel_test_can_cast(required));
    auto first=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto second=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,110,0);duel_test_refresh();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,2);duel_test_set_mana(owner,1,2);duel_test_set_mana(1-owner,0,3);duel_test_set_mana(1-owner,2,1);
    if(targets)duel_test_decision(DUEL_CHOICE_TARGET,owner,first.player,first.card);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,-1,-2);
    ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_spell_target_count(source),targets);
    ASSERT_TRUE(duel_test_announce_spell(source));
    auto before_query=observable_state();
    EXPECT_EQ(!!duel_test_can_cast_response(deflection),!!targets);
    EXPECT_EQ(observable_state(),before_query);EXPECT_TRUE(duel_test_inspect(deflection).in_hand);
    duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(!!duel_test_inspect(first).tapped,!!targets);EXPECT_FALSE(duel_test_inspect(second).tapped);
    EXPECT_EQ(duel_test_mana(owner,0),2-targets);EXPECT_EQ(duel_test_mana(owner,1),0);duel_test_check_invariants();
  }
}
TEST(SpellTargetSelection, RayTapsOnActualControlLossBeforeCleanup) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto creature=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto first=duel_test_add(owner,DUEL_ZONE_HAND,2075,0);
    auto second=duel_test_add(1-owner,DUEL_ZONE_HAND,2075,0);duel_test_prepare_fixture();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,creature.player,creature.card);
    ASSERT_TRUE(duel_test_cast(first));duel_test_resolve();
    DuelTestRef stolen={-1,-1};
    for(int c=0;c<150;++c){auto card=duel_test_inspect({owner,c});if(card.in_play&&card.csvid==106)stolen={owner,c};}
    ASSERT_GE(stolen.card,0);EXPECT_FALSE(duel_test_inspect(stolen).tapped);
    duel_test_decision(DUEL_CHOICE_TARGET,1-owner,stolen.player,stolen.card);
    ASSERT_TRUE(duel_test_cast(second));duel_test_resolve();
    int found=0;for(int c=0;c<150;++c){auto card=duel_test_inspect({1-owner,c});if(card.in_play&&card.csvid==106){++found;EXPECT_TRUE(card.tapped);}}
    EXPECT_EQ(found,1);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

static std::vector<DuelTestRef> created_tokens(int owner,int csvid) {
  std::vector<DuelTestRef> result;
  for(int c=0;c<150;++c){DuelTestRef r={owner,c};auto card=duel_test_inspect(r);
    if(card.in_play&&card.csvid==csvid&&duel_test_token_characteristic(r,"token"))result.push_back(r);}
  return result;
}
static void exact_token_pool(int owner,int generic,int green=0,int blue=0,int white=0,int red=0) {
  for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
  duel_test_set_mana(owner,0,generic);duel_test_set_mana(owner,2,blue);duel_test_set_mana(owner,3,green);
  duel_test_set_mana(owner,4,red);duel_test_set_mana(owner,5,white);
}
TEST(IntrinsicTokenCharacteristics, PopulateReusesEnchantmentTemplatesAndKeepsPlainSoldiersSeparate) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto general=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,13724,DUEL_STATE_TAPPED);
    auto guildmage=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,12867,0);
    auto twiddle=duel_test_add(0,DUEL_ZONE_HAND,256,0);
    auto alarm=duel_test_add(owner,DUEL_ZONE_HAND,1450,0);duel_test_prepare_fixture();
    duel_test_decision(DUEL_CHOICE_TARGET,0,general.player,general.card);
    duel_test_decision(DUEL_CHOICE_DIALOG,0,1,-1);duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    ASSERT_TRUE(duel_test_cast(twiddle));duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
    ASSERT_EQ(created_tokens(owner,18822).size(),2u);
    auto first=created_tokens(owner,18822)[0];EXPECT_TRUE(duel_test_token_characteristic(first,"enchantment"));
    auto ready=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto populate_many=[&](){
      for(int i=0;i<18;++i){
        exact_token_pool(owner,2,1,0,1);duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
        if(owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,first.player,first.card);
        ASSERT_TRUE(duel_test_activate(guildmage));ASSERT_EQ(duel_test_stack_size(),1);
        for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),0);
        duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);
        EXPECT_EQ(created_tokens(owner,18822).size(),3u+i);
      }
      exact_token_pool(owner,1,0,0,1);ASSERT_TRUE(duel_test_cast(alarm));duel_test_resolve();
      int enchantments=0,ordinary=0;
      for(auto token:created_tokens(owner,18822)){
        enchantments+=!!duel_test_token_characteristic(token,"enchantment");ordinary+=!duel_test_token_characteristic(token,"enchantment");
        EXPECT_EQ(duel_test_inspect(token).power,1);EXPECT_EQ(duel_test_inspect(token).toughness,1);
      }
      EXPECT_EQ(enchantments,20);EXPECT_EQ(ordinary,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    populate_many();auto completed=observable_state();duel_test_restore(ready.get());duel_test_ai_roundtrip();
    populate_many();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(IntrinsicTokenCharacteristics, CopiesKeepTheCreatedBodyAndExcludeTemporaryPumps) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto weaver=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,13957,0);
    auto growth=duel_test_add(owner,DUEL_ZONE_HAND,97,0);auto copy=duel_test_add(owner,DUEL_ZONE_HAND,11897,0);
    auto expedite=duel_test_add(owner,DUEL_ZONE_HAND,15597,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);
    duel_test_prepare_fixture();exact_token_pool(owner,1,1);ASSERT_TRUE(duel_test_activate(weaver));duel_test_resolve();
    auto spiders=created_tokens(owner,18827);ASSERT_EQ(spiders.size(),1u);auto original=spiders[0];
    EXPECT_TRUE(duel_test_token_characteristic(original,"enchantment"));
    exact_token_pool(owner,0,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,original.player,original.card);
    ASSERT_TRUE(duel_test_cast(growth));duel_test_resolve();EXPECT_EQ(duel_test_inspect(original).power,4);
    exact_token_pool(owner,0,0,0,0,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,original.player,original.card);
    ASSERT_TRUE(duel_test_cast(expedite));duel_test_resolve();
    exact_token_pool(owner,1,0,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,original.player,original.card);
    ASSERT_TRUE(duel_test_cast(copy));duel_test_resolve();spiders=created_tokens(owner,18827);ASSERT_EQ(spiders.size(),2u);
    DuelTestRef copied={-1,-1};
    for(auto token:spiders){if(token.card!=original.card)copied=token;EXPECT_TRUE(duel_test_token_characteristic(token,"enchantment"));
      EXPECT_EQ(duel_test_inspect(token).power,token.card==original.card?4:1);EXPECT_EQ(duel_test_inspect(token).toughness,token.card==original.card?6:3);}
    ASSERT_GE(copied.card,0);duel_test_begin_attackers();EXPECT_FALSE(duel_test_attack(copied));EXPECT_TRUE(duel_test_attack(original));
    duel_test_cleanup();for(auto token:spiders){EXPECT_EQ(duel_test_inspect(token).power,1);EXPECT_EQ(duel_test_inspect(token).toughness,3);}
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(IntrinsicTokenCharacteristics, ExternalEnchantedEveningIsNotAnIntrinsicCopyType) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto mage=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,11822,0);
    auto evening=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9527,0);
    auto copy=duel_test_add(owner,DUEL_ZONE_HAND,11897,0);auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,585,0);
    auto disenchant=duel_test_add(owner,DUEL_ZONE_HAND,64,0);duel_test_prepare_fixture();
    exact_token_pool(owner,2,1);ASSERT_TRUE(duel_test_activate(mage));duel_test_resolve();
    auto tokens=created_tokens(owner,18813); // Saproling ID is filled from the pinned registry below.
    ASSERT_EQ(tokens.size(),1u);auto original=tokens[0];EXPECT_TRUE(duel_test_token_characteristic(original,"enchantment"));
    exact_token_pool(owner,1,0,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,original.player,original.card);
    ASSERT_TRUE(duel_test_cast(copy));duel_test_resolve();
    exact_token_pool(owner,0,0,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,evening.player,evening.card);
    ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();duel_test_refresh();
    tokens=created_tokens(owner,18813);ASSERT_EQ(tokens.size(),2u);
    for(auto token:tokens)EXPECT_FALSE(duel_test_token_characteristic(token,"enchantment"));
    exact_token_pool(owner,1,0,0,1);EXPECT_FALSE(duel_test_can_cast(disenchant));
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(IntrinsicTokenCharacteristics, MyrSireVariantIsCopyableWithoutChangingTurbineMyr) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto sire=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,11487,0);auto turbine=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,11488,0);
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);auto copy=duel_test_add(owner,DUEL_ZONE_HAND,11897,0);duel_test_prepare_fixture();
    exact_token_pool(owner,0,0,0,0,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,sire.player,sire.card);
    ASSERT_TRUE(duel_test_cast(bolt));duel_test_resolve();auto myr=created_tokens(owner,18792);ASSERT_EQ(myr.size(),1u);auto variant=myr[0];
    EXPECT_TRUE(duel_test_token_characteristic(variant,"subtype_Phyrexian"));
    if(owner==1)duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    ASSERT_TRUE(duel_test_activate(turbine));duel_test_resolve();
    exact_token_pool(owner,1,0,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,variant.player,variant.card);
    ASSERT_TRUE(duel_test_cast(copy));duel_test_resolve();myr=created_tokens(owner,18792);ASSERT_EQ(myr.size(),3u);
    int phyrexian=0;for(auto token:myr){phyrexian+=!!duel_test_token_characteristic(token,"subtype_Phyrexian");
      EXPECT_TRUE(duel_test_token_characteristic(token,"artifact"));EXPECT_EQ(duel_test_inspect(token).power,1);EXPECT_EQ(duel_test_inspect(token).toughness,1);}
    EXPECT_EQ(phyrexian,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(IntrinsicTokenCharacteristics, DivineVisitationReplacesOriginalTypeAndSubtypeCharacteristics) {
  for(int owner:{0,1})for(int csvid:{13957,11487}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,19343,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);auto natural=duel_test_add(owner,DUEL_ZONE_HAND,15645,0);duel_test_prepare_fixture();
    if(csvid==13957){exact_token_pool(owner,1,1);ASSERT_TRUE(duel_test_activate(source));}
    else{exact_token_pool(owner,0,0,0,0,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);ASSERT_TRUE(duel_test_cast(bolt));}
    duel_test_resolve();auto angels=created_tokens(owner,18687);ASSERT_EQ(angels.size(),1u);
    EXPECT_FALSE(duel_test_token_characteristic(angels[0],"enchantment"));EXPECT_FALSE(duel_test_token_characteristic(angels[0],"artifact"));
    EXPECT_FALSE(duel_test_token_characteristic(angels[0],"subtype_Phyrexian"));EXPECT_EQ(duel_test_inspect(angels[0]).power,4);EXPECT_EQ(duel_test_inspect(angels[0]).toughness,4);
    exact_token_pool(owner,0,1);EXPECT_FALSE(duel_test_can_cast(natural));EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

TEST(DeathCollectorHistory, EarlierDeathsDoNotRepeatWhenTheSourceLaterDiesInEitherSlotOrder) {
  for(int owner:{0,1})for(int csvid:{15679,6243})for(bool source_first:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" csvid="<<csvid<<" source_first="<<source_first);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    DuelTestRef source={-1,-1};if(source_first)source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    int victim_id=csvid==6243?11190:106;
    auto earlier=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,victim_id,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,victim_id,0);
    if(!source_first)source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,victim_id,0);
    auto bolt=duel_test_add(owner,DUEL_ZONE_HAND,145,0);auto wrath=duel_test_add(owner,DUEL_ZONE_HAND,290,0);
    duel_test_prepare_fixture();exact_token_pool(owner,0,0,0,0,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,earlier.player,earlier.card);
    ASSERT_TRUE(duel_test_cast(bolt));duel_test_resolve();
    int token_id=csvid==6243?18860:18724;
    ASSERT_EQ(created_tokens(owner,token_id).size(),1u);
    exact_token_pool(owner,2,0,0,2);ASSERT_TRUE(duel_test_cast(wrath));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto resolve_wrath=[&](){
      duel_test_resolve();EXPECT_EQ(created_tokens(owner,token_id).size(),csvid==6243?3u:1u);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),5);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve_wrath();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();
    resolve_wrath();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(KindredSpellSubtypes, ElfAndGoblinSpellsKeepTheirTypesThroughAnnouncementAndSnapshots) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto huntmaster=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9203,0);
    auto victim=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto elf=duel_test_add(owner,DUEL_ZONE_HAND,9125,0);auto goblin=duel_test_add(owner,DUEL_ZONE_HAND,9282,0);
    duel_test_prepare_fixture();EXPECT_TRUE(duel_test_token_characteristic(elf,"subtype_Elf"));
    EXPECT_TRUE(duel_test_token_characteristic(goblin,"subtype_Goblin"));EXPECT_FALSE(duel_test_token_characteristic(goblin,"subtype_Elf"));
    exact_token_pool(owner,2);duel_test_set_mana(owner,1,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,victim.player,victim.card);
    ASSERT_TRUE(duel_test_cast(elf));EXPECT_TRUE(duel_test_token_characteristic(elf,"subtype_Elf"));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto announce_and_resolve=[&](){
      if(owner==0)duel_test_source_trigger_decision(owner,huntmaster);
      ASSERT_TRUE(duel_test_announce_spell(elf));EXPECT_EQ(created_tokens(owner,18732).size(),1u);
      duel_test_resolve();EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);
    };
    announce_and_resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();
    EXPECT_TRUE(duel_test_token_characteristic(elf,"subtype_Elf"));announce_and_resolve();EXPECT_EQ(observable_state(),completed);
    exact_token_pool(owner,0,0,0,0,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    ASSERT_TRUE(duel_test_cast(goblin));duel_test_resolve();EXPECT_EQ(created_tokens(owner,18732).size(),1u);
    EXPECT_EQ(duel_test_life(1-owner),18);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(AnnihilatorHistory, ModalActivationDoesNotTurnOtherAttackersIntoTheSource) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,11047,0);
    auto other=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto land=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,91,0);duel_test_prepare_fixture();
    exact_token_pool(owner,4);duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    ASSERT_TRUE(duel_test_activate(source));duel_test_resolve();
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(other));duel_test_finish_attackers();
    EXPECT_TRUE(duel_test_inspect(other).in_play);EXPECT_TRUE(duel_test_inspect(land).in_play);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),3);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_begin_blockers();duel_test_advance_combat();duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    duel_test_set_turn(owner,0);duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(source));
    if(1-owner==0)duel_test_decision(DUEL_CHOICE_TARGET,0,land.player,land.card);
    duel_test_finish_attackers();EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),1);
    EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_BATTLEFIELD),1);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),3);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(LandfallTriggerHistory, BalothsCreatesMandatoryTokensOnlyForItsControllersLand) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,10644,0);
    auto own_atlas=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,10860,0);
    auto other_atlas=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,10860,0);
    duel_test_add(owner,DUEL_ZONE_HAND,91,0);duel_test_add(1-owner,DUEL_ZONE_HAND,91,0);duel_test_prepare_fixture();
    exact_token_pool(owner,0);ASSERT_TRUE(duel_test_activate(own_atlas));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto enter_land=[&](){duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,91);duel_test_resolve();
      auto beasts=created_tokens(owner,18695);ASSERT_EQ(beasts.size(),1u);EXPECT_EQ(duel_test_inspect(beasts[0]).power,4);
      EXPECT_EQ(duel_test_inspect(beasts[0]).toughness,4);EXPECT_EQ(duel_test_finish_choice_plan(),0);};
    enter_land();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();enter_land();EXPECT_EQ(observable_state(),completed);
    ASSERT_TRUE(duel_test_activate(other_atlas));duel_test_decision(DUEL_CHOICE_ZONE,1-owner,-3,91);duel_test_resolve();
    EXPECT_EQ(created_tokens(owner,18695).size(),1u);EXPECT_EQ(created_tokens(1-owner,18695).size(),0u);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

TEST(EnchantmentDeathQueue, ProwessUsesGraveyardOwnershipAndExcludesTokensAndItself) {
  for(int owner:{0,1})for(int controller:{0,1})for(int card_owner:{0,1})for(int victim_kind:{0,1,2}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" controller="<<controller<<" card_owner="<<card_owner<<" victim_kind="<<victim_kind);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9240,0);
    int state=controller==card_owner?0:DUEL_STATE_OPPONENT_OWNED;
    if(victim_kind==2)state|=DUEL_STATE_TOKEN;
    auto victim=duel_test_add(controller,DUEL_ZONE_BATTLEFIELD,victim_kind==1?4755:9240,state);
    auto removal=duel_test_add(owner,DUEL_ZONE_HAND,64,0);
    auto self_removal=duel_test_add(owner,DUEL_ZONE_HAND,64,0);
    duel_test_prepare_fixture();exact_token_pool(owner,1,0,0,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,victim.player,victim.card);
    ASSERT_TRUE(duel_test_cast(removal));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    size_t expected=victim_kind==0&&card_owner==owner?1u:0u;
    auto resolve_death=[&](){
      if(expected&&owner==0)duel_test_source_trigger_decision(owner,source);
      duel_test_resolve();EXPECT_FALSE(duel_test_inspect(victim).in_play);
      EXPECT_EQ(created_tokens(owner,18732).size(),expected);
      EXPECT_EQ(created_tokens(1-owner,18732).size(),0u);
      EXPECT_EQ(duel_test_zone_count(card_owner,DUEL_ZONE_GRAVEYARD),(victim_kind==2?0:1)+(card_owner==owner?1:0));
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve_death();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();
    resolve_death();EXPECT_EQ(observable_state(),completed);
    exact_token_pool(owner,1,0,0,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
    ASSERT_TRUE(duel_test_cast(self_removal));duel_test_resolve();
    EXPECT_FALSE(duel_test_inspect(source).in_play);EXPECT_EQ(created_tokens(owner,18732).size(),expected);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

struct InspiredTokenProfile { int source, token, color, land, count; };
static const InspiredTokenProfile inspired_token_profiles[] = {
  {13657,18696,2,126,1}, {13718,18860,1,239,1}, {13724,18822,5,188,2},
  {13782,18708,3,91,1}, {13795,18726,4,164,1}
};
TEST(InspiredTokenTiming, UntapDefersPaymentUntilRealUpkeepAndReplaysAcceptanceAndDecline) {
  for(int owner:{0,1})for(auto profile:inspired_token_profiles)for(bool pay:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" source="<<profile.source<<" pay="<<pay);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,profile.source,DUEL_STATE_TAPPED);
    std::vector<DuelTestRef> lands;
    for(int i=0;i<3;++i)lands.push_back(duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,profile.land,DUEL_STATE_TAPPED));
    duel_test_prepare_fixture();duel_host_present_ai_dialogs(1);exact_token_pool(owner,0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_FALSE(duel_test_inspect(source).tapped);EXPECT_EQ(created_tokens(owner,profile.token).size(),0u);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto upkeep=[&](){
      duel_test_decision(DUEL_CHOICE_DIALOG,owner,pay?0:1,-1);
      if(pay&&owner==0)for(auto land:lands)duel_test_decision(DUEL_CHOICE_MANA,owner,land.card,-1);
      ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(created_tokens(owner,profile.token).size(),pay?profile.count:0u);
      for(auto land:lands)EXPECT_EQ(!!duel_test_inspect(land).tapped,pay);
      for(int p:{0,1})for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(p,color),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    upkeep();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();upkeep();
    EXPECT_EQ(observable_state(),completed);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));ASSERT_TRUE(duel_test_upkeep_step(owner));
    EXPECT_EQ(created_tokens(owner,profile.token).size(),pay?profile.count:0u);EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(InspiredTokenTiming, MainPhaseTriggerAllowsSourceRemovalBeforePaymentAndRetainsItsController) {
  for(int owner:{0,1})for(auto profile:inspired_token_profiles) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(0,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,profile.source,DUEL_STATE_TAPPED);
    auto twiddle=duel_test_add(0,DUEL_ZONE_HAND,256,0);
    auto removal=duel_test_add(1-owner,DUEL_ZONE_HAND,240,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,10);
    duel_test_decision(DUEL_CHOICE_TARGET,0,source.player,source.card);duel_test_decision(DUEL_CHOICE_DIALOG,0,1,-1);
    ASSERT_TRUE(duel_test_cast(twiddle));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto resolve=[&](){
      duel_test_decision(DUEL_CHOICE_PRIORITY,1-owner,removal.card,-1);
      duel_test_decision(DUEL_CHOICE_TARGET,1-owner,source.player,source.card);
      duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
      duel_test_resolve();EXPECT_FALSE(duel_test_inspect(source).in_play);
      EXPECT_EQ(created_tokens(owner,profile.token).size(),profile.count);EXPECT_EQ(created_tokens(1-owner,profile.token).size(),0u);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_EXILE),1);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),owner==0?1:2);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();resolve();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(InspiredTokenTiming, CounteredTriggerDoesNotReappearOrConsumeThePaymentChoice) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(0,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,13657,DUEL_STATE_TAPPED);
    auto twiddle=duel_test_add(0,DUEL_ZONE_HAND,256,0);auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,6585,0);
    auto later=duel_test_add(0,DUEL_ZONE_HAND,145,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,10);
    duel_test_decision(DUEL_CHOICE_TARGET,0,source.player,source.card);duel_test_decision(DUEL_CHOICE_DIALOG,0,1,-1);
    ASSERT_TRUE(duel_test_cast(twiddle));duel_test_decision(DUEL_CHOICE_PRIORITY,1-owner,counter.card,-1);
    duel_test_resolve();EXPECT_EQ(created_tokens(owner,18696).size(),0u);EXPECT_TRUE(duel_test_inspect(source).in_play);
    EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),owner==0?1:2);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_decision(DUEL_CHOICE_TARGET,0,1,-1);ASSERT_TRUE(duel_test_cast(later));duel_test_resolve();
    EXPECT_EQ(created_tokens(owner,18696).size(),0u);EXPECT_EQ(duel_test_life(1),17);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(InspiredTokenTiming, CopiedAndOriginalSourcesKeepIndependentPendingUpkeepAbilities) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(0,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,13657,DUEL_STATE_TAPPED);
    std::vector<DuelTestRef> lands;for(int i=0;i<6;++i)lands.push_back(duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,126,DUEL_STATE_TAPPED));
    auto counterpart=duel_test_add(owner,DUEL_ZONE_HAND,11897,0);auto tap=duel_test_add(0,DUEL_ZONE_HAND,256,0);
    duel_test_prepare_fixture();exact_token_pool(owner,1,0,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
    ASSERT_TRUE(duel_test_cast(counterpart));duel_test_resolve();auto copies=created_tokens(owner,13657);ASSERT_EQ(copies.size(),1u);
    duel_test_set_mana(0,2,1);duel_test_decision(DUEL_CHOICE_TARGET,0,copies[0].player,copies[0].card);
    duel_test_decision(DUEL_CHOICE_DIALOG,0,0,-1);ASSERT_TRUE(duel_test_cast(tap));duel_test_resolve();
    exact_token_pool(owner,0);duel_test_set_turn(1-owner,0);duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));
    EXPECT_EQ(created_tokens(owner,18696).size(),0u);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto upkeep=[&](){
      for(int i=0;i<2;++i){duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
        if(owner==0)for(int j=0;j<3;++j)duel_test_decision(DUEL_CHOICE_MANA,owner,lands[3*i+j].card,-1);}
      ASSERT_TRUE(duel_test_upkeep_step(owner));EXPECT_EQ(created_tokens(owner,18696).size(),2u);
      for(auto land:lands)EXPECT_TRUE(duel_test_inspect(land).tapped);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    upkeep();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();upkeep();EXPECT_EQ(observable_state(),completed);
  }
}

TEST(InspiredTokenTiming, AnUntapAndDrawSpellFinishesBeforeTheInspiredResponseWindow) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,13657,DUEL_STATE_TAPPED);
    auto draught=duel_test_add(owner,DUEL_ZONE_HAND,16589,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,240,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,10);
    ASSERT_TRUE(duel_test_cast(draught));
    duel_test_spell_response_decision(owner,240);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);duel_test_resolve();
    EXPECT_FALSE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),2);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_EXILE),1);
    EXPECT_EQ(created_tokens(owner,18696).size(),1u);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

TEST(StormGraveyardTargets, ReapingTracksTheSelectedPhysicalCardAcrossReorderingAndReentry) {
  for(int owner:{0,1})for(int response:{0,1,2}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" response="<<response);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,91,0);
    auto selected=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,106,0);
    auto duplicate=duel_test_add(owner,DUEL_ZONE_GRAVEYARD,106,0);
    auto reaping=duel_test_add(owner,DUEL_ZONE_HAND,6567,0);auto reclaim=duel_test_add(owner,DUEL_ZONE_HAND,3544,0);
    DuelTestRef scour={-1,-1};if(response==2){
      scour=duel_test_add(owner,DUEL_ZONE_HAND,12276,0);
      duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,126,0);
    }
    duel_test_prepare_fixture();duel_host_present_ai_dialogs(1);
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,10);
    int selected_identity=graveyard_source[owner][selected.card],duplicate_identity=graveyard_source[owner][duplicate.card];
    ASSERT_NE(selected_identity,duplicate_identity);
    duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,106);ASSERT_TRUE(duel_test_cast(reaping));
    ASSERT_TRUE(duel_test_announce_spell(reaping));ASSERT_EQ(duel_test_finish_choice_plan(),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto resolve=[&](){
      if(response==2){duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,-1);ASSERT_TRUE(duel_test_cast_response(scour));}
      duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,response==0?91:106);ASSERT_TRUE(duel_test_cast_response(reclaim));
      duel_test_resolve_response();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),response==1?0:1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),response==0?3:response==1?4:7);
      if(response==0){EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),106);EXPECT_EQ(graveyard_source[owner][0],duplicate_identity);}
      else {EXPECT_EQ(graveyard_source[owner][1],duplicate_identity);
        if(response==1)EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_LIBRARY,0),106);
        else {EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),126);EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,3),106);EXPECT_NE(graveyard_source[owner][3],selected_identity);}}
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();resolve();EXPECT_EQ(observable_state(),completed);
  }
}

struct StaticBonusProfile { int source, power, toughness; bool both_players; };
static const StaticBonusProfile static_bonus_profiles[] = {
  {564,1,1,false}, {10010,1,1,false}, {12321,0,2,false}, {8676,0,1,false},
  {2146,2,0,false}, {11142,0,1,false}, {13321,1,1,false}, {10939,2,0,true}
};
TEST(StaticContinuous, PendingSourcesDoNotBuffOtherCreaturesAndResolvedSourcesDo) {
  for(int owner:{0,1})for(auto profile:static_bonus_profiles)for(bool tapped:{false,true})for(bool low_life:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" source="<<profile.source<<" tapped="<<tapped<<" low_life="<<low_life);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto own=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,6964,tapped?DUEL_STATE_TAPPED:0);
    auto other=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6964,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,profile.source,0);
    auto removal=duel_test_add(owner,DUEL_ZONE_HAND,profile.source==8676?240:64,0);
    duel_test_prepare_fixture();duel_test_set_life(owner,low_life?19:20);
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,20);
    auto base=[&](){for(auto target:{own,other}){EXPECT_EQ(duel_test_inspect(target).power,2);EXPECT_EQ(duel_test_inspect(target).toughness,4);}};
    base();if(profile.source==10010){EXPECT_EQ(duel_test_base_power(owner,10010),1);EXPECT_EQ(duel_test_base_toughness(owner,10010),1);}
    ASSERT_TRUE(duel_test_cast(source));base();
    if(profile.source==10010){EXPECT_EQ(duel_test_base_power(owner,10010),1);EXPECT_EQ(duel_test_base_toughness(owner,10010),1);}
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto resolve=[&](){
      duel_test_resolve();int power=profile.power,toughness=profile.toughness;
      if((profile.source==12321&&tapped)||(profile.source==13321&&low_life))power=toughness=0;
      EXPECT_EQ(duel_test_inspect(own).power,2+power);EXPECT_EQ(duel_test_inspect(own).toughness,4+toughness);
      EXPECT_EQ(duel_test_inspect(other).power,2+(profile.both_players?profile.power:0));
      EXPECT_EQ(duel_test_inspect(other).toughness,4+(profile.both_players?profile.toughness:0));
      if(profile.source==10010){EXPECT_EQ(duel_test_inspect(source).power,2);EXPECT_EQ(duel_test_inspect(source).toughness,2);}
      if(profile.source==2146){duel_test_set_turn(1-owner,0);EXPECT_EQ(duel_test_inspect(own).power,2);EXPECT_EQ(duel_test_inspect(own).toughness,2);}
      duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);ASSERT_TRUE(duel_test_cast(removal));duel_test_resolve();base();
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();resolve();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(StaticContinuous, CommonCauseUsesOneGlobalColorAcrossBothControllersAndExcludesArtifacts) {
  for(int owner:{0,1}) {
    int order[]={0,1,2};do {
      SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" order="<<order[0]<<order[1]<<order[2]);
      Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
      const int guild_ids[]={7779,7952,8065};DuelTestRef guilds[3];
      for(int i=0;i<3;++i)guilds[order[i]]=duel_test_add(i%2?1-owner:owner,DUEL_ZONE_BATTLEFIELD,guild_ids[order[i]],0);
      auto artifact=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6964,0);
      auto cause=duel_test_add(owner,DUEL_ZONE_HAND,4434,0);auto removal=duel_test_add(owner,DUEL_ZONE_HAND,240,0);
      auto colorless=duel_test_add(owner,DUEL_ZONE_HAND,15439,0);duel_test_prepare_fixture();
      for(int color=0;color<6;++color)duel_test_set_mana(owner,color,20);
      ASSERT_TRUE(duel_test_cast(cause));duel_test_resolve();
      for(auto creature:guilds){EXPECT_EQ(duel_test_inspect(creature).power,2);EXPECT_EQ(duel_test_inspect(creature).toughness,2);}
      EXPECT_EQ(duel_test_inspect(artifact).power,2);EXPECT_EQ(duel_test_inspect(artifact).toughness,4);
      duel_test_decision(DUEL_CHOICE_TARGET,owner,guilds[0].player,guilds[0].card);ASSERT_TRUE(duel_test_cast(removal));duel_test_resolve();
      for(int i:{1,2}){EXPECT_EQ(duel_test_inspect(guilds[i]).power,4);EXPECT_EQ(duel_test_inspect(guilds[i]).toughness,4);}
      EXPECT_EQ(duel_test_inspect(artifact).power,2);EXPECT_EQ(duel_test_inspect(artifact).toughness,4);
      ASSERT_TRUE(duel_test_cast(colorless));EXPECT_EQ(duel_test_inspect(colorless).power,0);EXPECT_EQ(duel_test_inspect(colorless).toughness,4);
      for(int i:{1,2})EXPECT_EQ(duel_test_inspect(guilds[i]).power,4);
      auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
      auto resolve=[&](){duel_test_resolve();
        for(int i:{1,2}){EXPECT_EQ(duel_test_inspect(guilds[i]).power,2);EXPECT_EQ(duel_test_inspect(guilds[i]).toughness,2);}
        EXPECT_EQ(duel_test_inspect(colorless).power,0);EXPECT_EQ(duel_test_inspect(colorless).toughness,4);
        EXPECT_EQ(duel_test_inspect(artifact).power,2);EXPECT_EQ(duel_test_inspect(artifact).toughness,4);
        EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();};
      resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();resolve();EXPECT_EQ(observable_state(),completed);
    } while(std::next_permutation(order,order+3));
  }
}

TEST(CyclingDispatch, CounteringTheAbilityKeepsTheDiscardAndPayment) {
  for(int owner:{0,1})for(int id:{17171,4050}) {
    SCOPED_TRACE(testing::Message()<<"owner="<<owner<<" source="<<id);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,id,0);
    auto disallow=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);duel_test_prepare_fixture();duel_host_present_ai_dialogs(1);
    for(int player:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(player,color,0);
    duel_test_set_mana(owner,id==17171?1:0,id==17171?1:2);duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    ASSERT_TRUE(duel_test_can_activate_hand(source));duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
    ASSERT_TRUE(duel_test_activate_hand(source));ASSERT_EQ(duel_test_stack_size(),1);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),id);
    for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto counter=[&](){
      ASSERT_TRUE(duel_test_can_cast(disallow));ASSERT_TRUE(duel_test_cast(disallow));ASSERT_EQ(duel_test_stack_size(),2);duel_test_resolve();
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),1);EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),id);
      EXPECT_EQ(library_state(owner),std::vector<int>({91}));EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    counter();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();counter();EXPECT_EQ(observable_state(),completed);
  }
}

TEST(CyclingDispatch, RepopulateStillCastsAndShufflesOnlyTargetPlayersCreatureCards) {
  for(int owner:{0,1})for(int target:{0,1})for(bool creatures:{false,true})for(int library_size:{0,1,2}) {
    SCOPED_TRACE(testing::Message()<<"owner="<<owner<<" target="<<target<<" creatures="<<creatures<<" library="<<library_size);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,4050,0);
    for(int player:{0,1}) {
      if(library_size>0)duel_test_add(player,DUEL_ZONE_LIBRARY,91,0);if(library_size>1)duel_test_add(player,DUEL_ZONE_LIBRARY,126,0);
      duel_test_add(player,DUEL_ZONE_GRAVEYARD,9083,0);duel_test_add(player,DUEL_ZONE_GRAVEYARD,164,0);
      if(creatures){duel_test_add(player,DUEL_ZONE_GRAVEYARD,106,0);duel_test_add(player,DUEL_ZONE_GRAVEYARD,106,0);duel_test_add(player,DUEL_ZONE_GRAVEYARD,6964,0);}
    }
    duel_test_prepare_fixture();for(int player:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(player,color,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,3,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,target,-1);ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);
    std::vector<int> initial_library;if(library_size>0)initial_library.push_back(91);if(library_size>1)initial_library.push_back(126);
    EXPECT_EQ(library_state(0),initial_library);EXPECT_EQ(library_state(1),initial_library);
    for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto resolve=[&](){
      duel_test_resolve();EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);
      for(int player:{0,1}) {
        auto actual=library_state(player);std::sort(actual.begin(),actual.end());
        auto expected=initial_library;if(creatures&&player==target)expected.insert(expected.end(),{106,106,6964});std::sort(expected.begin(),expected.end());
        EXPECT_EQ(actual,expected);EXPECT_EQ(duel_test_shuffle_count(player),player==target?1:0);
        std::vector<int> grave;for(int i=0;i<duel_test_zone_count(player,DUEL_ZONE_GRAVEYARD);++i)grave.push_back(duel_test_zone_csvid(player,DUEL_ZONE_GRAVEYARD,i));
        std::sort(grave.begin(),grave.end());std::vector<int> expected_grave={164,9083};
        if(creatures&&player!=target)expected_grave.insert(expected_grave.end(),{106,106,6964});if(player==owner)expected_grave.push_back(4050);
        std::sort(expected_grave.begin(),expected_grave.end());EXPECT_EQ(grave,expected_grave);
      }
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();resolve();EXPECT_EQ(observable_state(),completed);
  }
}

static int live_basic_land_types(DuelTestRef land) {
  const subtype_t types[]={SUBTYPE_SWAMP,SUBTYPE_ISLAND,SUBTYPE_FOREST,SUBTYPE_MOUNTAIN,SUBTYPE_PLAINS};
  int mask=0;for(int i=0;i<5;++i)if(manalinkeh_has_subtype(land.player,land.card,types[i]))mask|=1<<(i+1);
  return mask;
}
static void domain_is(DuelTestRef creature,int value) {
  EXPECT_EQ(duel_test_inspect(creature).power,value);EXPECT_EQ(duel_test_inspect(creature).toughness,value);
}
TEST(LandTypeRefresh, ReplacementKeepsNonbasicStatusAndOtherCardTypesAcrossManaAndRecalculation) {
  for(int owner:{0,1})for(int id:{299,1261})for(int land_id:{1713,1216,6870,8916}) {
    SCOPED_TRACE(testing::Message()<<"owner="<<owner<<" source="<<id<<" land="<<land_id);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    if(land_id==1713){duel_host_present_ai_dialogs(1);duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);}
    auto land=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,land_id,0);auto basic=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);
    auto own=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1619,0);duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,188,0);
    auto opposing_land=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,1217,0);auto foe=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,1619,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,id,0);auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,585,0);duel_test_prepare_fixture();
    const int original=land_id==1713?36:land_id==8916?8:0;
    EXPECT_EQ(live_basic_land_types(land),original);ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(live_basic_land_types(land),original);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto resolve=[&](){
      duel_test_resolve();
      for(int pass=0;pass<3;++pass){
        duel_test_refresh();EXPECT_EQ(live_basic_land_types(land),16);EXPECT_EQ(live_basic_land_types(opposing_land),16);
        EXPECT_EQ(live_basic_land_types(basic),8);EXPECT_FALSE(manalinkeh_is_basic_land(land.player,land.card));
        EXPECT_FALSE(manalinkeh_has_subtype(land.player,land.card,SUBTYPE_BASIC));domain_is(own,2);domain_is(foe,2);
        int physical=0;for(int i=0;i<duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD);++i)physical+=duel_test_physical_csvid(duel_test_permanent_at(owner,i))==land_id;
        EXPECT_EQ(physical,1);
      }
      EXPECT_EQ(duel_test_token_characteristic(land,"artifact"),land_id==1216||land_id==6870);
      if(land_id==8916){EXPECT_TRUE(manalinkeh_has_subtype(land.player,land.card,SUBTYPE_DRYAD));domain_is(land,1);}
      for(int color=0;color<6;++color)duel_test_set_mana(owner,color,0);
      ASSERT_TRUE(duel_test_activate(land));EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(owner,4),1);
      EXPECT_EQ(live_basic_land_types(land),16);domain_is(own,2);domain_is(foe,2);
      duel_test_set_mana(owner,2,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();
      EXPECT_EQ(live_basic_land_types(land),original);EXPECT_EQ(live_basic_land_types(opposing_land),0);
      domain_is(own,land_id==1713?3:1);domain_is(foe,1);EXPECT_FALSE(manalinkeh_is_basic_land(land.player,land.card));
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    resolve();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();resolve();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(LandTypeRefresh, AdditionsReapplyToEachLandAndEndWithTheirSource) {
  for(int owner:{0,1})for(int id:{8870,2673,9632,11178}) {
    SCOPED_TRACE(testing::Message()<<"owner="<<owner<<" source="<<id);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    auto forest=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);auto seat=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1216,0);
    auto own=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1619,0);auto plains=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,188,0);
    auto tree=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,1217,0);auto foe=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,1619,0);
    auto hand_land=duel_test_add(owner,DUEL_ZONE_HAND,1216,0);auto source=duel_test_add(owner,id==8870?DUEL_ZONE_BATTLEFIELD:DUEL_ZONE_HAND,id,0);
    auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,585,0);duel_test_prepare_fixture();
    if(id!=8870){EXPECT_EQ(live_basic_land_types(seat),0);ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(live_basic_land_types(seat),0);duel_test_resolve();}
    auto active=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto exercise=[&](){
      const int added=id==9632?62:id==11178?4:2;const bool global=id!=9632;
      for(int pass=0;pass<3;++pass){
        duel_test_refresh();EXPECT_EQ(live_basic_land_types(forest),8|added);EXPECT_EQ(live_basic_land_types(seat),added);
        EXPECT_EQ(live_basic_land_types(plains),32|(global?added:0));EXPECT_EQ(live_basic_land_types(tree),global?added:0);
        EXPECT_EQ(live_basic_land_types(hand_land),0);domain_is(own,id==9632?5:2);domain_is(foe,global?2:1);
      }
      if(id==8870){
        for(int color=0;color<6;++color)duel_test_set_mana(owner,color,0);
        ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_stack_size(),0);
        for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),color==1?1:0);
      }
      duel_test_set_mana(owner,2,2);duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();
      EXPECT_EQ(live_basic_land_types(forest),8);EXPECT_EQ(live_basic_land_types(seat),0);EXPECT_EQ(live_basic_land_types(plains),32);EXPECT_EQ(live_basic_land_types(tree),0);
      domain_is(own,1);domain_is(foe,1);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    exercise();auto completed=observable_state();duel_test_restore(active.get());duel_test_ai_roundtrip();exercise();EXPECT_EQ(observable_state(),completed);
  }
}
TEST(LandTypeRefresh, PresenceUsesActualLandSubtypesAndOtherAurasSurviveRemoval) {
  for(int owner:{0,1})for(int target:{0,1})for(bool two:{false,true}) {
    SCOPED_TRACE(testing::Message()<<"owner="<<owner<<" target="<<target<<" two="<<two);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);
    duel_test_add(0,DUEL_ZONE_BATTLEFIELD,91,0);duel_test_add(1,DUEL_ZONE_BATTLEFIELD,188,0);
    auto p0=duel_test_add(0,DUEL_ZONE_BATTLEFIELD,1619,0);auto p1=duel_test_add(1,DUEL_ZONE_BATTLEFIELD,1619,0);
    auto land=duel_test_add(target,DUEL_ZONE_BATTLEFIELD,1216,0);auto first=duel_test_add(owner,DUEL_ZONE_HAND,13500,0);
    auto second=two?duel_test_add(owner,DUEL_ZONE_HAND,13500,0):DuelTestRef{-1,-1};
    auto bounce1=duel_test_add(owner,DUEL_ZONE_HAND,585,0);auto bounce2=two?duel_test_add(owner,DUEL_ZONE_HAND,585,0):DuelTestRef{-1,-1};
    duel_test_add(owner,DUEL_ZONE_LIBRARY,126,0);if(two)duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);duel_test_prepare_fixture();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,land.player,land.card);ASSERT_TRUE(duel_test_cast(first));EXPECT_EQ(live_basic_land_types(land),0);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    auto exercise=[&](){
      duel_test_resolve();
      if(two){duel_test_decision(DUEL_CHOICE_TARGET,owner,land.player,land.card);ASSERT_TRUE(duel_test_cast(second));duel_test_resolve();}
      EXPECT_EQ(live_basic_land_types(land),62);domain_is(p0,target==0?5:1);domain_is(p1,target==1?5:1);
      EXPECT_FALSE(manalinkeh_is_basic_land(land.player,land.card));EXPECT_EQ(duel_test_token_characteristic(land,"artifact"),1);
      duel_test_decision(DUEL_CHOICE_TARGET,owner,first.player,first.card);ASSERT_TRUE(duel_test_cast(bounce1));duel_test_resolve();
      EXPECT_EQ(live_basic_land_types(land),two?62:0);domain_is(target==0?p0:p1,two?5:1);
      if(two){duel_test_decision(DUEL_CHOICE_TARGET,owner,second.player,second.card);ASSERT_TRUE(duel_test_cast(bounce2));duel_test_resolve();}
      EXPECT_EQ(live_basic_land_types(land),0);domain_is(p0,1);domain_is(p1,1);
      for(int color=0;color<6;++color)duel_test_set_mana(target,color,0);
      ASSERT_TRUE(duel_test_activate(land));EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_mana(target,2),1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
    };
    exercise();auto completed=observable_state();duel_test_restore(pending.get());duel_test_ai_roundtrip();exercise();EXPECT_EQ(observable_state(),completed);
  }
}

// Pinned Oracle: Laccolith Grunt4705, Wall of Stone272, Giant Growth97,
// Unsummon260, Disallow16692, Assault Strobe11202, Skullcrack13064,
// Weakness280 and Relentless Assault1129. All actions use ordinary engine paths.
static void laccolith_start_block(DuelTestRef source, DuelTestRef blocker) {
  duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(source));
  duel_test_finish_attackers();duel_test_begin_blockers();ASSERT_TRUE(duel_test_block(blocker,source));
}
TEST(LaccolithTrigger, ResponsesUseTheAnnouncedTargetAndCurrentOrLastKnownPower) {
  for(int owner:{0,1})for(int response:{0,1,2,3,4,5,6}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" response="<<response);
    Refs refs;load_fixture(refs,"empty_main",331);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4705,0);
    auto blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto victim=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    const int spell=response==1?97:response==4?16692:260;
    if(response>=1 && response<=4)duel_test_add(1-owner,DUEL_ZONE_HAND,spell,0);
    DuelTestRef growth={-1,-1};
    if(response==6){growth=duel_test_add(1-owner,DUEL_ZONE_HAND,97,0);duel_test_add(1-owner,DUEL_ZONE_HAND,260,0);}
    duel_test_prepare_fixture();for(int color=0;color<6;++color)duel_test_set_mana(1-owner,color,10);
    if(response==6){
      duel_test_decision(DUEL_CHOICE_TARGET,1-owner,source.player,source.card);
      ASSERT_TRUE(duel_test_cast(growth));duel_test_resolve();ASSERT_EQ(duel_test_inspect(source).power,5);}
    laccolith_start_block(source,blocker);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,victim.player,victim.card);
    if(response>=1 && response<=4) {
      duel_test_spell_response_decision(1-owner,spell);
      if(response!=4)duel_test_decision(DUEL_CHOICE_TARGET,1-owner,
                                      response==3?victim.player:source.player,response==3?victim.card:source.card);
    }
    if(response==6){
      duel_test_spell_response_decision(1-owner,260);duel_test_decision(DUEL_CHOICE_TARGET,1-owner,source.player,source.card);
    }
    if(response!=3 && response!=4)duel_test_decision(DUEL_CHOICE_DIALOG,owner,response==5?1:0,-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_advance_combat();duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(victim).in_play,response!=3);
      if(response!=3)EXPECT_EQ(duel_test_inspect(victim).damage,response==1 || response==6?5:response==0 || response==2?2:0);
      EXPECT_EQ(duel_test_inspect(source).in_play,response!=2 && response!=6);
      EXPECT_EQ(duel_test_can_activate(source),0);EXPECT_EQ(duel_test_stack_size(),0);
      duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
      EXPECT_EQ(duel_test_inspect(blocker).damage,response>=3 && response<=5?2:0);
      EXPECT_EQ(duel_test_life(1-owner),20);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(LaccolithTrigger, MultipleBlockersMakeOneAbilityAndUnpreventableDoubleStrikeAssignsNothing) {
  for(int owner:{0,1})for(int double_strike:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",331);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4705,0);
    auto first=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto second=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto victim=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto strobe=duel_test_add(owner,DUEL_ZONE_HAND,11202,0);
    auto crack=duel_test_add(owner,DUEL_ZONE_HAND,13064,0);duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,10);
    if(double_strike){duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
      ASSERT_TRUE(duel_test_cast(strobe));duel_test_resolve();}
    laccolith_start_block(source,first);ASSERT_TRUE(duel_test_block(second,source));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,victim.player,victim.card);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);duel_test_advance_combat();duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(victim).damage,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);ASSERT_TRUE(duel_test_cast(crack));duel_test_resolve();
    EXPECT_EQ(duel_test_life(1-owner),17);
    duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_inspect(first).damage,0);EXPECT_EQ(duel_test_inspect(second).damage,0);
    EXPECT_EQ(duel_test_inspect(victim).damage,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(LaccolithTrigger, ChoosingZeroDamageStillSuppressesAfterLaterPowerGrowth) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",331);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4705,0);
    auto blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto weakness=duel_test_add(owner,DUEL_ZONE_HAND,280,0);
    auto growth=duel_test_add(owner,DUEL_ZONE_HAND,97,0);duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,10);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);ASSERT_TRUE(duel_test_cast(weakness));duel_test_resolve();
    ASSERT_EQ(duel_test_inspect(source).power,0);laccolith_start_block(source,blocker);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,blocker.player,blocker.card);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);duel_test_advance_combat();duel_test_resolve();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);ASSERT_TRUE(duel_test_cast(growth));duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(source).power,3);duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_inspect(blocker).damage,0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(LaccolithTrigger, AssignmentRestrictionLastsThroughAnotherCombatButEndsAtCleanup) {
  for(int owner:{0,1})for(int blocked_again:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",331);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4705,0);
    auto blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto victim=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto later_blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,260,0);
    auto assault=duel_test_add(owner,DUEL_ZONE_HAND,1129,0);duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,10);
    laccolith_start_block(source,blocker);duel_test_decision(DUEL_CHOICE_TARGET,owner,victim.player,victim.card);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);duel_test_advance_combat();duel_test_resolve();
    duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    // Remove the first blocker through a real spell between combats. The old
    // host retains stale blocking indexes until cleanup; this witness avoids
    // depending on that separate extra-combat bookkeeping defect.
    duel_test_decision(DUEL_CHOICE_TARGET,owner,blocker.player,blocker.card);
    ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();
    ASSERT_TRUE(duel_test_cast(assault));duel_test_resolve();EXPECT_FALSE(duel_test_inspect(source).tapped);
    ASSERT_TRUE(duel_test_attack(source));duel_test_finish_attackers();duel_test_begin_blockers();
    if(blocked_again){ASSERT_TRUE(duel_test_block(later_blocker,source));
      duel_test_decision(DUEL_CHOICE_TARGET,owner,victim.player,victim.card);duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);}
    duel_test_advance_combat();duel_test_resolve();duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_life(1-owner),20);EXPECT_EQ(duel_test_inspect(later_blocker).damage,0);
    EXPECT_EQ(duel_test_inspect(victim).damage,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_advance_turn();duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(owner));duel_test_set_turn(owner,0);
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(source));duel_test_finish_attackers();
    duel_test_begin_blockers();duel_test_advance_combat();duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_life(1-owner),18);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

TEST(LaccolithTrigger, NoLegalTargetEndsTheTriggerWithoutSuppressingCombatDamage) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",331);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4705,0);
    auto blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,10374,0); // Wall of Denial, shroud.
    auto immunity=duel_test_add(owner,DUEL_ZONE_HAND,1321,0);duel_test_prepare_fixture();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,10);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
    ASSERT_TRUE(duel_test_cast(immunity));duel_test_resolve(); // Diplomatic Immunity grants shroud.
    EXPECT_FALSE(duel_test_can_target_creature(source,source));EXPECT_FALSE(duel_test_can_target_creature(source,blocker));
    laccolith_start_block(source,blocker);duel_test_advance_combat();duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(blocker).damage,0);EXPECT_EQ(duel_test_stack_size(),0);
    duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_inspect(blocker).damage,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

struct BloodthirstHistoryProfile { int csvid, amount, power, toughness; };
static const BloodthirstHistoryProfile bloodthirst_history_profiles[] = {
  {8022,1,4,3}, {8028,1,3,1}, {8056,3,2,3}, {8113,1,1,1}, {8131,3,3,3}
};
static DuelTestRef bloodthirst_hand(int owner, int csvid) {
  for(int n=0;n<duel_test_zone_count(owner,DUEL_ZONE_HAND);++n) {
    auto ref=duel_test_hand_at(owner,n);if(duel_test_inspect(ref).csvid==csvid)return ref;
  }
  return {-1,-1};
}
TEST(BloodthirstHistory, DeckOnlySourcesRetainEarlyDamageAndRejectNonqualifyingHistory) {
  // Each fixture has exactly one Bloodthirst card, initially only in the library.
  // No class13 creature or hand/graveyard menu can mask missing deck registration.
  // Pinned Oracle: Divination10405, Bolt145, Stings7620, Safe Passage10462,
  // Scaled Wurm2085 and Plains188. Profiles above pin printed counters and stats.
  for(int owner:{0,1})for(auto profile:bloodthirst_history_profiles)for(int mode=0;mode<8;++mode) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" source="<<profile.csvid<<" mode="<<mode);
    Refs refs;load_fixture(refs,"empty_main",925);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,profile.csvid,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,188,0);
    auto draw=duel_test_add(owner,DUEL_ZONE_HAND,10405,0);
    int damage_caster=mode==3?owner:0;
    auto bolt=duel_test_add(damage_caster,DUEL_ZONE_HAND,mode==3?7620:145,0);
    DuelTestRef victim={-1,-1},shield={-1,-1};
    if(mode==4)victim=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,2085,0);
    if(mode==5)shield=duel_test_add(1-owner,DUEL_ZONE_HAND,10462,0);
    duel_test_prepare_fixture();fund_bloodthirst_control();
    for(int p:{0,1})duel_test_set_mana(p,0,20);
    if(mode==5){ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();}
    if(mode!=1 && mode!=6) {
      int recipient=mode==2?owner:1-owner;
      duel_test_decision(DUEL_CHOICE_TARGET,damage_caster,mode==4?victim.player:recipient,mode==4?victim.card:-1);
      ASSERT_TRUE(duel_test_cast(bolt));duel_test_resolve();
    }
    if(mode==7){
      for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
      duel_test_advance_turn();duel_test_advance_turn();fund_bloodthirst_control();
    }
    ASSERT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_LIBRARY,0),profile.csvid);
    ASSERT_TRUE(duel_test_cast(draw));duel_test_resolve();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),0);
    auto source=bloodthirst_hand(owner,profile.csvid);ASSERT_GE(source.card,0);
    ASSERT_TRUE(duel_test_cast(source));ASSERT_TRUE(duel_test_announce_spell(source));
    EXPECT_EQ(duel_test_inspect(source).plus1_counters,0);ASSERT_EQ(duel_test_stack_size(),1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      if(mode==6){duel_test_decision(DUEL_CHOICE_TARGET,0,1-owner,-1);ASSERT_TRUE(duel_test_cast_response(bolt));}
      duel_test_resolve();int amount=mode==0 || mode==6?profile.amount:0;
      EXPECT_TRUE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_inspect(source).plus1_counters,amount);
      EXPECT_EQ(duel_test_inspect(source).power,profile.power+amount);
      EXPECT_EQ(duel_test_inspect(source).toughness,profile.toughness+amount);
      EXPECT_EQ(duel_test_life(1-owner),mode==0 || mode==6 || mode==7?17:mode==3?19:20);
      EXPECT_EQ(duel_test_life(owner),mode==2?17:mode==3?21:20);
      if(mode==4)EXPECT_EQ(duel_test_inspect(victim).damage,3);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(BloodthirstHistory, FirebirdKeepsItsPaidGraveyardReturnAndNeedsActualOpponentDamage) {
  // Firebird's imported class9 also enables its graveyard menu. Preserve it.
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto bird=duel_test_add(owner,DUEL_ZONE_HAND,8131,0);
    auto self_bolt=duel_test_add(0,DUEL_ZONE_HAND,145,0);
    auto prevented_bolt=duel_test_add(0,DUEL_ZONE_HAND,145,0);
    auto stings=duel_test_add(owner,DUEL_ZONE_HAND,7620,0);
    auto shield=duel_test_add(1-owner,DUEL_ZONE_HAND,10462,0);
    auto actual_bolt=duel_test_add(0,DUEL_ZONE_HAND,145,0);duel_test_prepare_fixture();fund_bloodthirst_control();
    ASSERT_TRUE(duel_test_cast(bird));duel_test_resolve();EXPECT_EQ(duel_test_inspect(bird).plus1_counters,0);
    duel_test_destroy(bird);DuelTestRef grave={owner,0};ASSERT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),8131);
    EXPECT_FALSE(duel_test_can_activate_graveyard(grave));
    duel_test_decision(DUEL_CHOICE_TARGET,0,owner,-1);ASSERT_TRUE(duel_test_cast(self_bolt));duel_test_resolve();
    EXPECT_FALSE(duel_test_can_activate_graveyard(grave));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);ASSERT_TRUE(duel_test_cast(stings));duel_test_resolve();
    EXPECT_FALSE(duel_test_can_activate_graveyard(grave));
    ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();
    duel_test_decision(DUEL_CHOICE_TARGET,0,1-owner,-1);ASSERT_TRUE(duel_test_cast(prevented_bolt));duel_test_resolve();
    EXPECT_EQ(duel_test_life(1-owner),19);EXPECT_FALSE(duel_test_can_activate_graveyard(grave));
    // End the prevention effect through a real turn transition; the graveyard
    // ability is an instant-speed ability and remains available off turn.
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_advance_turn();fund_bloodthirst_control();
    EXPECT_FALSE(duel_test_can_activate_graveyard(grave));
    duel_test_decision(DUEL_CHOICE_TARGET,0,1-owner,-1);ASSERT_TRUE(duel_test_cast(actual_bolt));duel_test_resolve();
    EXPECT_EQ(duel_test_life(1-owner),16);
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==4?2:0);
    EXPECT_FALSE(duel_test_can_activate_graveyard(grave));duel_test_set_mana(owner,4,3);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      auto before=observable_state();ASSERT_TRUE(duel_test_can_activate_graveyard(grave));
      ASSERT_TRUE(duel_test_can_activate_graveyard(grave));EXPECT_EQ(observable_state(),before);
      ASSERT_GT(duel_test_activate_graveyard(grave),0);EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_mana(owner,4),0);duel_test_resolve();
      auto returned=bloodthirst_hand(owner,8131);ASSERT_GE(returned.card,0);
      EXPECT_EQ(duel_test_inspect(returned).plus1_counters,0);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

static void fund_prevention_control() {
  for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,color==0?20:10);
}
static void prevention_target_player(int caster, int recipient) {
  duel_test_decision(DUEL_CHOICE_TARGET,caster,recipient,-1);
}
TEST(UnpreventableDamage, SkullcrackOverridesEarlierAndLaterShieldsAndExpiresAtCleanup) {
  for(int caster:{0,1})for(int shield_first:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(caster,0);
    auto shield=duel_test_add(1-caster,DUEL_ZONE_HAND,10462,0);
    auto crack=duel_test_add(caster,DUEL_ZONE_HAND,13064,0);
    auto before=duel_test_add(caster,DUEL_ZONE_HAND,145,0),after=duel_test_add(caster,DUEL_ZONE_HAND,145,0);
    auto next_shield=duel_test_add(1-caster,DUEL_ZONE_HAND,10462,0);
    auto next_bolt=duel_test_add(caster,DUEL_ZONE_HAND,145,0);duel_test_prepare_fixture();fund_prevention_control();
    if(shield_first){ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();
      prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(before));duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),20);}
    prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(crack));ASSERT_TRUE(duel_test_announce_spell(crack));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),17);
      if(!shield_first){ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();}
      prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(after));duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),14);
      for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
      duel_test_advance_turn();fund_prevention_control();ASSERT_TRUE(duel_test_cast(next_shield));duel_test_resolve();
      prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(next_bolt));duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),14);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(UnpreventableDamage, FiniteShieldSurvivesUnpreventableDamageAndWorksAfterRestrictionRemoval) {
  for(int caster:{0,1})for(int restriction_first:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(caster,0);
    auto leyline=duel_test_add(caster,DUEL_ZONE_HAND,11140,0);
    auto festival=duel_test_add(1-caster,DUEL_ZONE_HAND,7839,0);
    auto disenchant=duel_test_add(1-caster,DUEL_ZONE_HAND,64,0);
    duel_test_add(1-caster,DUEL_ZONE_LIBRARY,188,0);
    std::vector<DuelTestRef> bolts;for(int i=0;i<3;++i)bolts.push_back(duel_test_add(caster,DUEL_ZONE_HAND,145,0));
    duel_test_prepare_fixture();fund_prevention_control();
    if(restriction_first){ASSERT_TRUE(duel_test_cast(leyline));duel_test_resolve();}
    duel_test_decision(DUEL_CHOICE_X,1-caster,5,-1);ASSERT_TRUE(duel_test_cast(festival));duel_test_resolve();
    if(!restriction_first){ASSERT_TRUE(duel_test_cast(leyline));duel_test_resolve();}
    prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(bolts[0]));duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),17);
    duel_test_decision(DUEL_CHOICE_TARGET,1-caster,leyline.player,leyline.card);ASSERT_TRUE(duel_test_cast(disenchant));duel_test_resolve();
    EXPECT_FALSE(duel_test_inspect(leyline).in_play);
    prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(bolts[1]));duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),17);
    prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(bolts[2]));duel_test_resolve();EXPECT_EQ(duel_test_life(1-caster),16);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);duel_test_check_invariants();
  }
}
TEST(UnpreventableDamage, RedirectionStillMovesDamageThroughPariah) {
  for(int defender:{0,1})for(int shield_first:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(defender,0);
    auto wall=duel_test_add(defender,DUEL_ZONE_BATTLEFIELD,272,0);
    auto pariah=duel_test_add(defender,DUEL_ZONE_HAND,3847,0);
    auto shield=duel_test_add(defender,DUEL_ZONE_HAND,10462,0);
    auto crack=duel_test_add(1-defender,DUEL_ZONE_HAND,13064,0),bolt=duel_test_add(1-defender,DUEL_ZONE_HAND,145,0);
    duel_test_prepare_fixture();fund_prevention_control();
    if(shield_first){ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();}
    duel_test_decision(DUEL_CHOICE_TARGET,defender,wall.player,wall.card);ASSERT_TRUE(duel_test_cast(pariah));duel_test_resolve();
    if(!shield_first){ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();}
    prevention_target_player(1-defender,defender);ASSERT_TRUE(duel_test_cast(crack));duel_test_resolve();
    EXPECT_EQ(duel_test_life(defender),20);EXPECT_EQ(duel_test_inspect(wall).damage,3);
    prevention_target_player(1-defender,defender);ASSERT_TRUE(duel_test_cast(bolt));duel_test_resolve();
    EXPECT_EQ(duel_test_life(defender),20);EXPECT_EQ(duel_test_inspect(wall).damage,6);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);duel_test_check_invariants();
  }
}
TEST(UnpreventableDamage, CreatureRestrictionIsSourceSpecificAndLosesToHumility) {
  for(int attacker:{0,1})for(int humiliated:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(attacker,0);
    auto source=duel_test_add(attacker,DUEL_ZONE_BATTLEFIELD,7836,0),bear=duel_test_add(attacker,DUEL_ZONE_BATTLEFIELD,106,0);
    auto humility=duel_test_add(attacker,DUEL_ZONE_HAND,3173,0),fog=duel_test_add(1-attacker,DUEL_ZONE_HAND,672,0);
    duel_test_prepare_fixture();fund_prevention_control();
    if(humiliated){ASSERT_TRUE(duel_test_cast(humility));duel_test_resolve();}
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(source));ASSERT_TRUE(duel_test_attack(bear));duel_test_finish_attackers();
    duel_test_begin_blockers();duel_test_advance_combat();ASSERT_TRUE(duel_test_cast(fog));duel_test_resolve();
    duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_life(1-attacker),humiliated?20:13);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(DeferredPriority, NamedPreventionResponseWaitsForTheActualDamageWindow) {
  for(int defender:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(1-defender,0);
    auto victim=duel_test_add(defender,DUEL_ZONE_BATTLEFIELD,272,0);
    auto shield=duel_test_add(defender,DUEL_ZONE_HAND,10663,0),bolt=duel_test_add(1-defender,DUEL_ZONE_HAND,145,0);
    duel_test_prepare_fixture();fund_prevention_control();duel_test_set_mana(defender,5,1);
    duel_test_decision(DUEL_CHOICE_TARGET,1-defender,victim.player,victim.card);ASSERT_TRUE(duel_test_cast(bolt));
    duel_test_priority_decision(shield);duel_test_damage_decision(defender,victim);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_inspect(victim).damage,0);EXPECT_EQ(duel_test_mana(defender,5),0);
      EXPECT_FALSE(duel_test_inspect(shield).in_hand);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(DeferredPriority, UnavailableNamedActionIsNotForcedOrConsumed) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_HAND,106,0);
    auto shield=duel_test_add(1-owner,DUEL_ZONE_HAND,10663,0);duel_test_prepare_fixture();fund_prevention_control();
    ASSERT_TRUE(duel_test_cast(bear));duel_test_priority_decision(shield);duel_test_resolve();
    EXPECT_TRUE(duel_test_inspect(bear).in_play);EXPECT_TRUE(duel_test_inspect(shield).in_hand);
    EXPECT_EQ(duel_test_finish_choice_plan(),1);EXPECT_EQ(duel_test_stack_size(),0);duel_test_check_invariants();
  }
}

TEST(UnpreventableDamage, ProtectionStillRestrictsTargetsButCannotPreventUnpreventableSweeperDamage) {
  for(int caster:{0,1})for(int unpreventable:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",926);duel_test_set_turn(caster,0);
    auto knight=duel_test_add(1-caster,DUEL_ZONE_BATTLEFIELD,1238,0); // Silver Knight2/2, protection from red.
    auto bear=duel_test_add(caster,DUEL_ZONE_BATTLEFIELD,106,0);
    auto crack=duel_test_add(caster,DUEL_ZONE_HAND,13064,0);
    auto bolt=duel_test_add(caster,DUEL_ZONE_HAND,145,0),clasm=duel_test_add(caster,DUEL_ZONE_HAND,1121,0);
    duel_test_prepare_fixture();fund_prevention_control();
    if(unpreventable){prevention_target_player(caster,1-caster);ASSERT_TRUE(duel_test_cast(crack));duel_test_resolve();}
    EXPECT_FALSE(duel_test_can_target_creature(bolt,knight));
    ASSERT_TRUE(duel_test_cast(clasm));duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(knight).in_play,!unpreventable);EXPECT_FALSE(duel_test_inspect(bear).in_play);
    if(!unpreventable)EXPECT_EQ(duel_test_inspect(knight).damage,0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_test_stack_size(),0);duel_test_check_invariants();
  }
}

TEST(CurrentFaceTypes, MorphIsAnonymousBeforeTypeEffectsAndRestoresPrintedTypesWhenTurnedUp) {
  for(int owner:{0,1})for(bool mayor:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",927);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    if(mayor)duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,12017,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,8554,0);
    auto lignify=duel_test_add(owner,DUEL_ZONE_HAND,9200,0),disenchant=duel_test_add(owner,DUEL_ZONE_HAND,64,0);
    duel_test_prepare_fixture();fund_prevention_control();duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    auto anonymous=[&](){
      EXPECT_EQ(duel_test_inspect(source).csvid,13252);domain_is(source,2);
      EXPECT_FALSE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_HUMAN));
      EXPECT_FALSE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_ROGUE));
    };
    anonymous();duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
    ASSERT_TRUE(duel_test_cast(lignify));duel_test_resolve();
    for(int pass=0;pass<3;++pass){duel_test_refresh();
      EXPECT_TRUE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_TREEFOLK));
      EXPECT_FALSE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_HUMAN));
      EXPECT_EQ(duel_test_inspect(source).power,0);EXPECT_EQ(duel_test_inspect(source).toughness,4);
    }
    duel_test_decision(DUEL_CHOICE_TARGET,owner,lignify.player,lignify.card);ASSERT_TRUE(duel_test_cast(disenchant));duel_test_resolve();
    anonymous();EXPECT_FALSE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_TREEFOLK));
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==4?2:0);
    auto hidden=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(hidden.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_activate(source));duel_test_resolve();EXPECT_EQ(duel_test_mana(owner,4),0);
      for(int pass=0;pass<3;++pass){duel_test_refresh();
        EXPECT_EQ(duel_test_inspect(source).csvid,8554);
        EXPECT_EQ(duel_test_inspect(source).power,mayor?1:0);EXPECT_EQ(duel_test_inspect(source).toughness,mayor?2:1);
        EXPECT_TRUE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_HUMAN));
        EXPECT_TRUE(manalinkeh_has_subtype(owner,source.card,SUBTYPE_ROGUE));
      }
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CurrentFaceTypes, AnimatedSkeletonKeepsTribalBonusAndLandTypesThroughMoonRemovalAndCleanup) {
  for(int owner:{0,1})for(bool baron_first:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",928);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    if(baron_first)duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9946,0);
    auto pool=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4062,DUEL_STATE_UNTAPPED);
    if(!baron_first)duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9946,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);auto domain=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1619,0);
    auto moon=duel_test_add(owner,DUEL_ZONE_HAND,299,0);
    duel_test_prepare_fixture();fund_prevention_control();EXPECT_FALSE(manalinkeh_has_subtype(owner,pool.card,SUBTYPE_SKELETON));
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);ASSERT_TRUE(duel_test_activate(pool));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();
      auto animated=[&](){duel_test_refresh();domain_is(pool,2);
        EXPECT_TRUE(manalinkeh_has_subtype(owner,pool.card,SUBTYPE_SKELETON));
        EXPECT_TRUE(duel_test_inspect(pool).in_play);EXPECT_FALSE(manalinkeh_is_basic_land(owner,pool.card));
      };
      for(int pass=0;pass<3;++pass)animated();domain_is(domain,1);
      ASSERT_TRUE(duel_test_cast(moon));duel_test_resolve();
      for(int pass=0;pass<3;++pass){animated();EXPECT_EQ(live_basic_land_types(pool),16);domain_is(domain,2);}
      auto disenchant=duel_test_add(owner,DUEL_ZONE_HAND,64,0);
      EXPECT_TRUE(duel_test_token_characteristic(moon,"enchantment"));
      duel_test_target_csvid_decision(owner,owner,299);ASSERT_TRUE(duel_test_cast(disenchant));duel_test_resolve();
      EXPECT_FALSE(duel_test_inspect(moon).in_play);
      animated();EXPECT_EQ(live_basic_land_types(pool),0);domain_is(domain,1);
      for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
      duel_test_advance_turn();duel_test_refresh();EXPECT_EQ(duel_test_inspect(pool).csvid,4062);
      EXPECT_FALSE(manalinkeh_has_subtype(owner,pool.card,SUBTYPE_SKELETON));EXPECT_EQ(live_basic_land_types(pool),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CurrentFaceTypes, TransformRebuildsBothFacesAfterActualLootAndEndStep) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",929);duel_test_set_turn(owner,0);
    auto scholar=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,11903,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,106,0);duel_test_prepare_fixture();
    EXPECT_TRUE(manalinkeh_has_subtype(owner,scholar.card,SUBTYPE_ADVISOR));
    ASSERT_TRUE(duel_test_activate(scholar));duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,106);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);
      EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_GRAVEYARD,0),106);
      for(int pass=0;pass<3;++pass){duel_test_refresh();
        EXPECT_EQ(duel_test_inspect(scholar).csvid,11904);EXPECT_EQ(duel_test_inspect(scholar).power,5);
        EXPECT_FALSE(duel_test_inspect(scholar).tapped);EXPECT_TRUE(manalinkeh_has_subtype(owner,scholar.card,SUBTYPE_MUTANT));
        EXPECT_FALSE(manalinkeh_has_subtype(owner,scholar.card,SUBTYPE_ADVISOR));
      }
      duel_test_advance_turn();duel_test_refresh();EXPECT_EQ(duel_test_inspect(scholar).csvid,11903);
      EXPECT_EQ(duel_test_inspect(scholar).power,0);EXPECT_EQ(duel_test_inspect(scholar).toughness,1);
      EXPECT_TRUE(duel_test_inspect(scholar).tapped);EXPECT_TRUE(manalinkeh_has_subtype(owner,scholar.card,SUBTYPE_ADVISOR));
      EXPECT_FALSE(manalinkeh_has_subtype(owner,scholar.card,SUBTYPE_MUTANT));
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CustomEffectIdentity, IreShamanPermissionKeepsItsCallbackAfterRefreshSourceRemovalAndReplay) {
  for(int owner:{0,1})for(int witness:{91,145,106})for(bool expire:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",930);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,14942,0),bounce=duel_test_add(owner,DUEL_ZONE_HAND,260,0);
    duel_test_add(owner,DUEL_ZONE_LIBRARY,witness,0);duel_test_prepare_fixture();fund_prevention_control();
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==4?1:0);
    ASSERT_TRUE(duel_test_activate(source));duel_test_resolve();EXPECT_EQ(duel_test_mana(owner,4),0);
    EXPECT_EQ(duel_test_inspect(source).plus1_counters,1);
    for(int pass=0;pass<3;++pass){duel_test_refresh();
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
      EXPECT_EQ(duel_test_inspect(source).power,3);EXPECT_EQ(duel_test_inspect(source).toughness,2);
    }
    EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_EXILE,0),witness);
    EXPECT_FALSE(duel_test_can_play_exiled(1-owner,owner,witness));
    auto fund_card=[&](){for(int color=0;color<6;++color){
      int amount=witness==145?(color==4):witness==106?(color==0||color==3):0;
      duel_test_set_mana(owner,color,amount);
    }};
    fund_card();ASSERT_TRUE(duel_test_can_play_exiled(owner,owner,witness));
    auto active=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(active.get());duel_test_ai_roundtrip();}
      duel_test_set_mana(owner,2,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,source.player,source.card);
      ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),14942);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),0);fund_card();
      ASSERT_TRUE(duel_test_can_play_exiled(owner,owner,witness));
      if(expire){
        for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
        duel_test_advance_turn();duel_test_advance_turn();fund_card();
        EXPECT_FALSE(duel_test_can_play_exiled(owner,owner,witness));
        EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_EXILE,0),witness);
      } else {
        if(witness==145)duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
        ASSERT_TRUE(duel_test_play_exiled(owner,owner,witness));duel_test_resolve();
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_EXILE),0);
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),witness==145?0:1);
        if(witness==145)EXPECT_EQ(duel_test_life(1-owner),17);
        else EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_BATTLEFIELD,0),witness);
        for(int color=0;color<6;++color)EXPECT_EQ(duel_test_mana(owner,color),0);
      }
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CustomEffectIdentity, FaceUpPumpIsAnEffectAndSurvivesItsCreatureLeaving) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",931);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto patron=duel_test_add(owner,DUEL_ZONE_HAND,6421,0),bounce=duel_test_add(owner,DUEL_ZONE_HAND,260,0);
    duel_test_prepare_fixture();fund_prevention_control();duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    ASSERT_TRUE(duel_test_cast(patron));duel_test_resolve();
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,color==0?2:color==3?1:0);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,bear.player,bear.card);
    auto hidden=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(hidden.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_activate(patron));duel_test_resolve();
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,3),0);
      for(int pass=0;pass<3;++pass){duel_test_refresh();
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),2);domain_is(bear,5);domain_is(patron,1);
      }
      duel_test_set_mana(owner,2,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,patron.player,patron.card);
      ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);EXPECT_EQ(duel_test_zone_csvid(owner,DUEL_ZONE_HAND,0),6421);
      domain_is(bear,5);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
      for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
      duel_test_advance_turn();domain_is(bear,2);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CastUntapTriggers, AllTalismanColorsAcceptAnyCasterAndAnyTargetAndAllowFundedDecline) {
  struct ColorCase {int source,spell,color,generic;};
  const ColorCase cases[]={{1966,10423,4,1},{2013,3732,2,1},{2026,106,3,1},{2047,10469,5,1},{2053,214,1,2}};
  for(auto row:cases)for(int owner:{0,1})for(int caster:{0,1})for(bool enemy:{false,true})
    for(bool tapped:{false,true})for(bool pay:{false,true}) {
    SCOPED_TRACE(testing::Message()<<row.source<<" owner="<<owner<<" caster="<<caster<<" enemy="<<enemy<<" tapped="<<tapped<<" pay="<<pay);
    Refs refs;load_fixture(refs,"empty_main",932);duel_test_set_turn(caster,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,row.source,0);
    auto target=duel_test_add(enemy?1-owner:owner,DUEL_ZONE_BATTLEFIELD,106,tapped?DUEL_STATE_TAPPED:0);
    auto spell=duel_test_add(caster,DUEL_ZONE_HAND,row.spell,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,3+(caster==owner?row.generic:0));
    if(caster!=owner)duel_test_set_mana(caster,0,row.generic);
    duel_test_set_mana(caster,row.color,1);ASSERT_TRUE(duel_test_cast(spell));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,target.player,target.card);duel_test_decision(DUEL_CHOICE_DIALOG,owner,pay?0:1,-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_announce_spell(spell));EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_inspect(target).tapped,tapped&&!pay);EXPECT_EQ(duel_test_mana(owner,0),pay?0:3);
      duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CastUntapTriggers, AnnouncedTargetRespondsNormallyAndPaymentWaitsForResolution) {
  for(int owner:{0,1})for(int response:{0,1,2}) {
    Refs refs;load_fixture(refs,"empty_main",933);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1966,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto witness=duel_test_add(owner,DUEL_ZONE_HAND,10423,0);
    int response_id=response==0?260:response==1?64:16692;
    duel_test_add(1-owner,DUEL_ZONE_HAND,response_id,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,4);duel_test_set_mana(owner,4,1);
    duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);duel_test_set_mana(1-owner,5,1);
    ASSERT_TRUE(duel_test_cast(witness));duel_test_decision(DUEL_CHOICE_TARGET,owner,target.player,target.card);
    duel_test_spell_response_decision(1-owner,response_id);
    if(response<2)duel_test_decision(DUEL_CHOICE_TARGET,1-owner,owner,response==0?target.card:source.card);
    if(response==1)duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_announce_spell(witness));EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_inspect(target).in_play,response!=0);
      if(response!=0)EXPECT_EQ(duel_test_inspect(target).tapped,response==2);
      EXPECT_EQ(duel_test_inspect(source).in_play,response!=1);
      EXPECT_EQ(duel_test_mana(owner,0),response==1?0:3);
      duel_test_resolve();EXPECT_TRUE(duel_test_inspect(witness).in_play);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CastUntapTriggers, NestedMatchingCastKeepsTheTwoAnnouncedTargetsSeparate) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",934);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1966,0);
    auto first=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto second=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto witness=duel_test_add(owner,DUEL_ZONE_HAND,10423,0);duel_test_add(owner,DUEL_ZONE_HAND,145,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,7);duel_test_set_mana(owner,4,2);ASSERT_TRUE(duel_test_cast(witness));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,first.player,first.card);
    duel_test_spell_response_decision(owner,145);duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,-1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,second.player,second.card);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_announce_spell(witness));EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_FALSE(duel_test_inspect(first).tapped);EXPECT_FALSE(duel_test_inspect(second).tapped);
      EXPECT_EQ(duel_test_life(1-owner),17);EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,4),0);
      duel_test_resolve();EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CastUntapTriggers, ParadoxEngineExcludesLandArtifactsAndLandCreaturesAndUsesOnlyItsControllersCasts) {
  for(int owner:{0,1})for(int caster:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",935);duel_test_set_turn(caster,0);
    auto engine=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,16763,DUEL_STATE_TAPPED);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,DUEL_STATE_TAPPED);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,DUEL_STATE_TAPPED);
    auto seal=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4755,DUEL_STATE_TAPPED);
    auto walker=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,16315,DUEL_STATE_TAPPED);
    auto forest=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,DUEL_STATE_TAPPED);
    auto arbor=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,8916,DUEL_STATE_TAPPED);
    auto seat=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1216,DUEL_STATE_TAPPED);
    auto opposing=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,230,DUEL_STATE_TAPPED);
    auto spell=duel_test_add(caster,DUEL_ZONE_HAND,2537,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(caster,0,2);ASSERT_TRUE(duel_test_cast(spell));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_announce_spell(spell));EXPECT_EQ(duel_test_stack_size(),1);
      for(auto permanent:{engine,bear,ring,seal,walker})EXPECT_EQ(duel_test_inspect(permanent).tapped,caster!=owner);
      for(auto land:{forest,arbor,seat})EXPECT_TRUE(duel_test_inspect(land).tapped);
      EXPECT_TRUE(duel_test_inspect(opposing).tapped);duel_test_resolve();EXPECT_TRUE(duel_test_inspect(spell).tapped);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

static std::vector<DuelTestRef> reanimation_permanents(int owner, int csvid) {
  std::vector<DuelTestRef> result;
  for(int c=0;c<151;++c){DuelTestRef r={owner,c};auto state=duel_test_inspect(r);
    if(state.in_play&&state.csvid==csvid)result.push_back(r);}
  return result;
}
static int reanimation_zone_copies(int owner,int zone,int csvid) {
  int count=0;for(int i=0;i<duel_test_zone_count(owner,zone);++i)
    count+=duel_test_zone_csvid(owner,zone,i)==csvid;
  return count;
}
TEST(ReanimationIdentity, GrimReturnSelectsEitherGraveyardAndOnlyTheActualDeadCopy) {
  for(int owner:{0,1})for(int grave:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",940);duel_test_set_turn(owner,0);
    auto old=duel_test_add(grave,DUEL_ZONE_GRAVEYARD,106,0);
    duel_test_add(grave,DUEL_ZONE_GRAVEYARD,145,0);
    auto dead=duel_test_add(grave,DUEL_ZONE_BATTLEFIELD,106,0);
    auto other=duel_test_add(1-grave,DUEL_ZONE_BATTLEFIELD,110,0);
    auto artifact=duel_test_add(grave,DUEL_ZONE_BATTLEFIELD,230,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,13296,0);duel_test_prepare_fixture();
    duel_test_reset_death_history();duel_test_destroy(dead);duel_test_destroy(other);duel_test_destroy(artifact);
    int old_identity=graveyard_source[grave][old.card];
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,2);duel_test_set_mana(owner,1,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,grave,-1);
    duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,106);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      ASSERT_EQ(reanimation_permanents(owner,106).size(),1u);
      EXPECT_TRUE(duel_test_inspect(reanimation_permanents(owner,106)[0]).sick);
      EXPECT_EQ(reanimation_zone_copies(grave,DUEL_ZONE_GRAVEYARD,106),1);
      EXPECT_EQ(graveyard_source[grave][0],old_identity);
      EXPECT_EQ(reanimation_zone_copies(1-grave,DUEL_ZONE_GRAVEYARD,110),1);
      EXPECT_EQ(reanimation_zone_copies(grave,DUEL_ZONE_GRAVEYARD,230),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,1),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ReanimationIdentity, GrimReturnSurvivesReorderingButRejectsRemovalAndMilledReentry) {
  for(int owner:{0,1})for(int response:{0,1,2}) {
    Refs refs;load_fixture(refs,"empty_main",941);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,91,0);duel_test_add(owner,DUEL_ZONE_GRAVEYARD,106,0);
    auto dead=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,13296,0);
    auto later=duel_test_add(owner,DUEL_ZONE_HAND,13296,0);
    auto reclaim=duel_test_add(owner,DUEL_ZONE_HAND,3544,0);
    auto scour=duel_test_add(owner,DUEL_ZONE_HAND,12276,0);
    for(int id:{91,126,164})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();duel_test_reset_death_history();duel_test_destroy(dead);
    for(int color=0;color<6;++color)duel_test_set_mana(owner,color,10);
    duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,106);ASSERT_TRUE(duel_test_cast(spell));
    ASSERT_TRUE(duel_test_announce_spell(spell));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      if(response==2){duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,-1);ASSERT_TRUE(duel_test_cast_response(scour));}
      duel_test_decision(DUEL_CHOICE_ZONE,owner,response==0?0:2,-1);
      ASSERT_TRUE(duel_test_cast_response(reclaim));duel_test_resolve_response();
      EXPECT_EQ(reanimation_permanents(owner,106).size(),response==0?1u:0u);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,106),response==2?2:1);
      EXPECT_FALSE(duel_test_can_cast(later));EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ReanimationIdentity, RestoreUsesNormalCastingAndReturnsEitherPlayersLandUnderItsCastersControl) {
  for(int owner:{0,1})for(int grave:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",942);duel_test_set_turn(owner,0);
    duel_test_add(0,DUEL_ZONE_GRAVEYARD,91,0);duel_test_add(1,DUEL_ZONE_GRAVEYARD,91,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,13635,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,3,1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,grave,-1);duel_test_decision(DUEL_CHOICE_ZONE,owner,-3,91);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      EXPECT_EQ(reanimation_permanents(owner,91).size(),1u);EXPECT_EQ(reanimation_permanents(1-owner,91).size(),0u);
      EXPECT_EQ(reanimation_zone_copies(grave,DUEL_ZONE_GRAVEYARD,91),0);
      EXPECT_EQ(reanimation_zone_copies(1-grave,DUEL_ZONE_GRAVEYARD,91),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,3),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ReanimationIdentity, RallyCreatesOneCounterableDelayedExileAtItsCastersNextUpkeepWithoutHaste) {
  for(int owner:{0,1})for(bool own_turn:{false,true})for(bool counter:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" own_turn="<<own_turn<<" counter="<<counter);
    Refs refs;load_fixture(refs,"empty_main",943);duel_test_set_turn(own_turn?owner:1-owner,0);
    for(int id:{106,514,110,230})duel_test_add(owner,DUEL_ZONE_GRAVEYARD,id,0);
    auto control=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,14607,0);
    std::vector<DuelTestRef> islands;
    if(counter){duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);for(int i=0;i<3;++i)islands.push_back(duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,126,0));}
    duel_test_prepare_fixture();for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,2);duel_test_set_mana(owner,5,2);duel_test_decision(DUEL_CHOICE_X,owner,2,-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      for(int id:{106,514}){ASSERT_EQ(reanimation_permanents(owner,id).size(),1u);EXPECT_TRUE(duel_test_inspect(reanimation_permanents(owner,id)[0]).sick);}
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,110),1);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,230),1);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_EXILE,14607),1);
      duel_test_cleanup();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),2);
      duel_test_advance_turn();
      if(own_turn){ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
        EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),2);duel_test_advance_turn();}
      ASSERT_TRUE(duel_test_untap_step(owner));
      if(counter){duel_test_spell_response_decision(1-owner,16692);
        if(1-owner==0)for(auto land:islands)duel_test_decision(DUEL_CHOICE_MANA,1-owner,land.card,-1);}
      ASSERT_TRUE(duel_test_upkeep_step(owner));
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),counter?2:0);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_EXILE,106),counter?0:1);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_EXILE,514),counter?0:1);
      EXPECT_TRUE(duel_test_inspect(control).in_play);
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));ASSERT_TRUE(duel_test_upkeep_step(owner));
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),counter?2:0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ReanimationIdentity, CleansingMeditationCompletesDestructionBeforeReturningOnlyNewlyDestroyedOwnedEnchantments) {
  for(int owner:{0,1})for(bool threshold:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",944);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,966,0);
    for(int i=0;i<(threshold?6:5);++i)duel_test_add(owner,DUEL_ZONE_GRAVEYARD,91,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,966,0);duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,966,0);
    auto mine=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto theirs=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,5793,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,5,2);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      EXPECT_EQ(reanimation_permanents(owner,966).size(),threshold?1u:0u);
      EXPECT_EQ(reanimation_permanents(1-owner,966).size(),0u);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,966),threshold?1:2);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,966),1);
      EXPECT_EQ(duel_test_inspect(mine).power,threshold?3:2);EXPECT_EQ(duel_test_inspect(theirs).power,2);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(ReanimationIdentity, RallyDoesNotExileABouncedAndReplayedCreature) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",945);duel_test_set_turn(owner,0);
    for(int id:{106,514})duel_test_add(owner,DUEL_ZONE_GRAVEYARD,id,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,14607,0);
    auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,260,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,2);duel_test_set_mana(owner,5,2);
    duel_test_decision(DUEL_CHOICE_X,owner,2,-1);ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
    ASSERT_EQ(reanimation_permanents(owner,106).size(),1u);auto original=reanimation_permanents(owner,106)[0];
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_set_mana(owner,2,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,original.player,original.card);
      ASSERT_TRUE(duel_test_cast(bounce));duel_test_resolve();
      ASSERT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);auto returned=duel_test_hand_at(owner,0);
      ASSERT_EQ(duel_test_inspect(returned).csvid,106);
      duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,3,1);ASSERT_TRUE(duel_test_cast(returned));duel_test_resolve();
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
      duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(owner));ASSERT_TRUE(duel_test_upkeep_step(owner));
      EXPECT_EQ(reanimation_permanents(owner,106).size(),1u);EXPECT_EQ(reanimation_permanents(owner,514).size(),0u);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_EXILE,106),0);EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_EXILE,514),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ReanimationIdentity, DeathProvenanceRestoresWithBothSnapshotsAndExpiresOnTheNextTurn) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",946);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_GRAVEYARD,106,0);auto dead=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,13296,0);duel_test_prepare_fixture();duel_test_reset_death_history();
    EXPECT_FALSE(duel_test_can_cast(spell));duel_test_destroy(dead);EXPECT_TRUE(duel_test_can_cast(spell));
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    duel_test_reset_death_history();EXPECT_FALSE(duel_test_can_cast(spell));
    duel_test_restore(pending.get());EXPECT_TRUE(duel_test_can_cast(spell));
    manalinkeh_backup_data_for_ai_0();duel_test_reset_death_history();EXPECT_FALSE(duel_test_can_cast(spell));
    manalinkeh_restore_data_for_ai_0();EXPECT_TRUE(duel_test_can_cast(spell));
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_advance_turn();ASSERT_TRUE(duel_test_untap_step(1-owner));ASSERT_TRUE(duel_test_upkeep_step(1-owner));
    EXPECT_FALSE(duel_test_can_cast(spell));EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

TEST(PreventionCorrections, PrintedActivationCostsAndTapCostsArePaidInTheActualDamageWindow) {
  for(int owner:{0,1})for(int csvid:{42,7280}) {
    Refs refs;load_fixture(refs,"empty_main",950);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    auto bolt=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,csvid==42?3:0);duel_test_set_mana(1-owner,4,1);
    prevention_target_player(1-owner,owner);ASSERT_TRUE(duel_test_cast(bolt));
    duel_test_priority_decision(source);duel_test_damage_decision(owner,DuelTestRef{owner,-1});
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_life(owner),csvid==42?19:18);
      EXPECT_TRUE(duel_test_inspect(source).tapped);EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(PreventionCorrections, UnfundedTappedAndSummoningSickSourcesAreNotForcedIntoActivation) {
  for(int owner:{0,1})for(int mode:{0,1,2,3}) {
    int csvid=mode<2?42:7280;
    int state=mode==1||mode==2?DUEL_STATE_TAPPED:mode==3?DUEL_STATE_SICK:0;
    Refs refs;load_fixture(refs,"empty_main",951);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,state);
    auto bolt=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    int mana=mode==0?2:mode==1?3:0;duel_test_set_mana(owner,0,mana);duel_test_set_mana(1-owner,4,1);
    prevention_target_player(1-owner,owner);ASSERT_TRUE(duel_test_cast(bolt));duel_test_priority_decision(source);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_life(owner),17);EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_inspect(source).tapped,mode==1||mode==2);EXPECT_EQ(duel_test_mana(owner,0),mana);
      EXPECT_EQ(duel_test_finish_choice_plan(),1);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(PreventionCorrections, BalmModesAreExclusiveAndCannotPreventUnpreventableDamage) {
  for(int owner:{0,1})for(int mode:{0,1})for(bool unpreventable:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" mode="<<mode<<" unpreventable="<<unpreventable);
    Refs refs;load_fixture(refs,"empty_main",952);duel_test_set_turn(1-owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1751,0);
    auto bolt=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0),crack=duel_test_add(1-owner,DUEL_ZONE_HAND,13064,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(1-owner,0,unpreventable?1:0);duel_test_set_mana(1-owner,4,unpreventable?2:1);
    if(unpreventable){prevention_target_player(1-owner,owner);ASSERT_TRUE(duel_test_cast(crack));duel_test_resolve();}
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      if(mode==0){duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);ASSERT_TRUE(duel_test_activate(source));
        EXPECT_EQ(duel_test_life(owner),unpreventable?17:20);duel_test_resolve();}
      prevention_target_player(1-owner,1-owner);
      if(mode==1){
        if(owner==0)duel_test_decision(DUEL_CHOICE_PRIORITY,owner,-2,-1);
        duel_test_priority_decision(source);duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
        prevention_target_player(owner,1-owner);
      }
      ASSERT_TRUE(duel_test_cast(bolt));duel_test_resolve();
      EXPECT_EQ(duel_test_life(owner),unpreventable?17:mode==0?22:20);
      EXPECT_EQ(duel_test_life(1-owner),mode==1&&!unpreventable?19:17);
      EXPECT_FALSE(duel_test_inspect(source).in_play);EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,1751),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(PreventionCorrections, DarkSpherePreventsHalfRoundedDownForOneThroughFiveDamage) {
  const struct {int spell,amount,generic;} hits[]={{2895,1,0},{1147,2,0},{145,3,0},{1066,5,4}};
  for(int owner:{0,1})for(auto hit:hits) {
    Refs refs;load_fixture(refs,"empty_main",953);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,369,0);
    auto spell=duel_test_add(1-owner,DUEL_ZONE_HAND,hit.spell,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(1-owner,0,hit.generic);duel_test_set_mana(1-owner,4,1);
    prevention_target_player(1-owner,owner);ASSERT_TRUE(duel_test_cast(spell));
    duel_test_priority_decision(source);duel_test_damage_decision(owner,DuelTestRef{owner,-1});
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_life(owner),20-hit.amount+hit.amount/2);
      EXPECT_FALSE(duel_test_inspect(source).in_play);EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,369),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(PreventionCorrections, CandlesGlowCreditsItsCasterForActualPreventionAcrossRecipientsAndExpiration) {
  for(int owner:{0,1})for(int target:{0,1,2,3})for(int mode:{0,1,2}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" target="<<target<<" mode="<<mode);
    int recipient=target%2;bool player_target=target<2;
    Refs refs;load_fixture(refs,"empty_main",954);duel_test_set_turn(1-owner,0);
    auto victim=duel_test_add(recipient,DUEL_ZONE_BATTLEFIELD,272,0);
    auto shield=duel_test_add(owner,DUEL_ZONE_HAND,7180,0);
    auto shock=duel_test_add(1-owner,DUEL_ZONE_HAND,1147,0);
    auto bolt=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0),again=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0);
    auto crack=duel_test_add(1-owner,DUEL_ZONE_HAND,13064,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,5,1);
    duel_test_set_mana(1-owner,0,mode==2?1:0);duel_test_set_mana(1-owner,4,mode==2?2:3);
    if(mode==2){prevention_target_player(1-owner,owner);ASSERT_TRUE(duel_test_cast(crack));duel_test_resolve();}
    duel_test_decision(DUEL_CHOICE_TARGET,owner,recipient,player_target?-1:victim.card);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(shield));duel_test_resolve();
      int life[2]={20,20};if(mode==2)life[owner]-=3;
      int remaining=3,damage=0;DuelTestRef spells[]={shock,bolt,again};int amounts[]={2,3,3};
      for(int i=0;i<(mode==2?1:3);++i){
        if(i==1&&mode==1){duel_test_cleanup();remaining=0;damage=0;}
        duel_test_decision(DUEL_CHOICE_TARGET,1-owner,recipient,player_target?-1:victim.card);
        ASSERT_TRUE(duel_test_cast(spells[i]));duel_test_resolve();
        int prevented=mode==2?0:(std::min)(remaining,amounts[i]);remaining-=prevented;life[owner]+=prevented;
        if(player_target)life[recipient]-=amounts[i]-prevented;else damage+=amounts[i]-prevented;
        EXPECT_EQ(duel_test_life(0),life[0]);EXPECT_EQ(duel_test_life(1),life[1]);
        if(!player_target)EXPECT_EQ(duel_test_inspect(victim).damage,damage);
      }
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,7180),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,5),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(PreventionCorrections, BalmCanPrepareAFutureShieldAndCounteringTheAbilityLeavesItsCostsPaid) {
  for(int owner:{0,1})for(bool creature:{false,true})for(bool counter:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",955);duel_test_set_turn(owner,0);duel_host_present_ai_dialogs(1);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1751,0);
    auto victim=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,272,0);
    auto disallow=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    auto bolt=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0),again=duel_test_add(1-owner,DUEL_ZONE_HAND,145,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(1-owner,0,counter?1:0);
    duel_test_set_mana(1-owner,2,counter?2:0);duel_test_set_mana(1-owner,4,2);
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,creature?owner:1-owner,creature?victim.card:-1);
    auto pending=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(pending.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_stack_size(),1);
      EXPECT_FALSE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_mana(owner,0),0);
      if(counter){ASSERT_TRUE(duel_test_can_cast(disallow));duel_test_spell_response_decision(1-owner,16692);}
      duel_test_resolve();
      for(auto spell:{bolt,again}){
        duel_test_decision(DUEL_CHOICE_TARGET,1-owner,creature?owner:1-owner,creature?victim.card:-1);
        ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      }
      EXPECT_EQ(duel_test_life(owner),20);EXPECT_EQ(duel_test_life(1-owner),creature?20:counter?14:16);
      if(creature)EXPECT_EQ(duel_test_inspect(victim).damage,counter?6:4);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,1751),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(ModalActivationCorrections, HeartWardenDrawHasNoTapCostAndCostsExactlyTwoMana) {
  for(int owner:{0,1})for(int state:{0,int(DUEL_STATE_TAPPED),int(DUEL_STATE_SICK),DUEL_STATE_TAPPED|DUEL_STATE_SICK})for(int budget:{1,2}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" state="<<state<<" budget="<<budget);
    Refs refs;load_fixture(refs,"empty_main",960);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,4138,state);
    for(int id:{91,106,188})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,budget);duel_test_refresh();
    bool payable=budget==2||state==0;
    EXPECT_EQ(duel_test_can_activate(source)!=0,payable);
    if(budget==1){EXPECT_TRUE(duel_test_inspect(source).in_play);continue;}
    duel_test_activation_mode_decision(owner,source,"Sac & draw a card",3,1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_finish_activation_mode(),1);
      EXPECT_EQ(duel_test_stack_size(),1);EXPECT_FALSE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,3),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);duel_test_resolve();
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),2);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,4138),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(ModalActivationCorrections, LandLifeModesSpendThePrintedFeeAndWaitOnTheStack) {
  for(int owner:{0,1})for(int csvid:{11653,7696})for(bool funded:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" csvid="<<csvid<<" funded="<<funded);
    int fee=csvid==11653?1:3;
    Refs refs;load_fixture(refs,"empty_main",961);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    auto victim=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid==11653?514:106,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,fee-(funded?0:1));duel_test_refresh();
    duel_test_activation_mode_decision(owner,source,csvid==11653?"Sac artifact & gain life":"Sac and gain life",0,1);
    if(owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,victim.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_finish_activation_mode(),funded?1:0);
      EXPECT_TRUE(duel_test_inspect(source).tapped);EXPECT_EQ(duel_test_life(owner),20);
      EXPECT_EQ(duel_test_stack_size(),funded?1:0);EXPECT_EQ(duel_test_mana(owner,0),funded?0:fee);
      EXPECT_EQ(duel_test_inspect(victim).in_play,!funded);duel_test_resolve();
      EXPECT_EQ(duel_test_life(owner),funded?(csvid==11653?21:22):20);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(ModalActivationCorrections, CounteredNonmanaModesKeepTheirManaTapAndSacrificeCosts) {
  for(int owner:{0,1})for(int csvid:{11653,7696,4138}) {
    Refs refs;load_fixture(refs,"empty_main",962);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    auto victim=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid==11653?514:106,0);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    for(int id:{91,106,188})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    int fee=csvid==11653?1:csvid==7696?3:2;
    duel_test_set_mana(owner,0,fee);duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    duel_test_activation_mode_decision(owner,source,csvid==11653?"Sac artifact & gain life":csvid==7696?"Sac and gain life":"Sac & draw a card",csvid==4138?3:0,1);
    if(csvid!=4138&&owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,victim.card);
    ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_finish_activation_mode(),1);
    ASSERT_EQ(duel_test_stack_size(),1);EXPECT_EQ(duel_test_mana(owner,0),0);
    EXPECT_EQ(duel_test_inspect(source).in_play,csvid!=4138);
    if(csvid!=4138){EXPECT_TRUE(duel_test_inspect(source).tapped);EXPECT_FALSE(duel_test_inspect(victim).in_play);}
    ASSERT_TRUE(duel_test_can_cast(counter));duel_test_spell_response_decision(1-owner,16692);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_life(owner),20);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),3);EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,16692),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(ModalActivationCorrections, WretchUntapPaysItsCounterBeforeResolutionAndMayBeCountered) {
  for(int owner:{0,1})for(bool countered:{false,true})for(bool tapped:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",963);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9497,DUEL_STATE_SICK|(tapped?DUEL_STATE_TAPPED:0));
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    duel_test_activation_mode_decision(owner,source,"Untap Cinderhaze Wretch",0,0);
    ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_finish_activation_mode(),1);
    EXPECT_EQ(duel_test_inspect(source).minus1_counters,1);EXPECT_EQ(duel_test_inspect(source).tapped,tapped);
    ASSERT_EQ(duel_test_stack_size(),1);
    if(countered){ASSERT_TRUE(duel_test_can_cast(counter));duel_test_spell_response_decision(1-owner,16692);}
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      duel_test_resolve();EXPECT_EQ(duel_test_inspect(source).tapped,tapped&&countered);
      EXPECT_EQ(duel_test_inspect(source).minus1_counters,1);EXPECT_EQ(duel_test_inspect(source).toughness,1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CostTimingCorrections, RingDiscardIsAnEffectAndCounteringLeavesTheHandIntact) {
  for(int owner:{0,1})for(int hand:{0,1,2})for(bool countered:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" hand="<<hand<<" countered="<<countered);
    Refs refs;load_fixture(refs,"empty_main",970);duel_test_set_turn(owner,0);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1816,0);
    for(int i=0;i<hand;++i)duel_test_add(owner,DUEL_ZONE_HAND,i?106:91,0);
    for(int id:{126,188,161})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,5);duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_can_activate(ring));ASSERT_TRUE(duel_test_activate(ring));
      EXPECT_EQ(duel_test_stack_size(),1);EXPECT_TRUE(duel_test_inspect(ring).tapped);EXPECT_EQ(duel_test_mana(owner,0),0);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),hand);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),0);
      if(countered){ASSERT_TRUE(duel_test_can_cast(counter));duel_test_spell_response_decision(1-owner,16692);}
      duel_test_resolve();
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),countered?hand:hand+2-(hand>0));
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),countered?3:1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),!countered&&hand>0?1:0);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,16692),countered?1:0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CostTimingCorrections, RingDiscardsTheCardThatArrivesWhileItsAbilityIsPending) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",971);duel_test_set_turn(owner,0);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1816,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto bounce=duel_test_add(owner,DUEL_ZONE_HAND,260,0);
    for(int id:{126,188,161})duel_test_add(owner,DUEL_ZONE_LIBRARY,id,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,5);duel_test_set_mana(owner,2,1);
    ASSERT_TRUE(duel_test_activate(ring));EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,bear.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(bounce));ASSERT_EQ(duel_test_stack_size(),2);duel_test_resolve();
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,106),1);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,260),1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),2);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(duel_test_mana(owner,2),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CostTimingCorrections, SacrificeNeedsOnlyOneCreatureAndSavesItsManaValueBeforeItDies) {
  for(int owner:{0,1})for(int csvid:{514,106,110})for(bool countered:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" csvid="<<csvid<<" countered="<<countered);
    Refs refs;load_fixture(refs,"empty_main",972);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,210,0);
    auto fodder=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,DUEL_STATE_TAPPED|DUEL_STATE_SICK);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,1,1);duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    if(owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,fodder.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_can_cast(source));ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);
      EXPECT_FALSE(duel_test_inspect(fodder).in_play);EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,csvid),1);
      EXPECT_EQ(duel_test_mana(owner,1),0);
      if(countered){
        ASSERT_TRUE(duel_test_announce_spell(source));ASSERT_TRUE(duel_test_can_cast_response(counter));
        ASSERT_TRUE(duel_test_cast_response(counter));duel_test_resolve_response();
      }else duel_test_resolve();
      EXPECT_EQ(duel_test_mana(owner,1),countered?0:csvid==514?0:csvid==106?2:4);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,210),1);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,16692),countered?1:0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(CostTimingCorrections, TraffickerPaysItsManaFeeAndTaxBeforeSacrificingTheArtifact) {
  for(int owner:{0,1})for(bool taxed:{false,true})for(bool countered:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" taxed="<<taxed<<" countered="<<countered);
    Refs refs;load_fixture(refs,"empty_main",973);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,16540,DUEL_STATE_TAPPED|DUEL_STATE_SICK);
    auto fodder=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,514,DUEL_STATE_TAPPED|DUEL_STATE_SICK);
    if(taxed)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,7975,0);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    int fee=taxed?3:1;duel_test_set_mana(owner,0,fee-1);EXPECT_FALSE(duel_test_can_activate(source));
    EXPECT_TRUE(duel_test_inspect(fodder).in_play);duel_test_set_mana(owner,0,fee);
    duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    if(owner==0)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,fodder.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_can_activate(source));ASSERT_TRUE(duel_test_activate(source));ASSERT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_FALSE(duel_test_inspect(fodder).in_play);
      EXPECT_EQ(duel_test_inspect(source).plus1_counters,0);EXPECT_TRUE(duel_test_inspect(source).tapped);
      if(countered){ASSERT_TRUE(duel_test_can_cast(counter));duel_test_spell_response_decision(1-owner,16692);}
      duel_test_resolve();EXPECT_EQ(duel_test_inspect(source).plus1_counters,countered?0:1);
      EXPECT_EQ(duel_test_inspect(source).power,countered?3:4);EXPECT_EQ(duel_test_inspect(source).toughness,countered?1:2);
      duel_test_destroy(source);EXPECT_EQ(duel_test_inspect(source).in_play,!countered);
      duel_test_cleanup();if(!countered)duel_test_destroy(source);EXPECT_FALSE(duel_test_inspect(source).in_play);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,514),1);
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,16540),1);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,16692),countered?1:0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

extern "C" int duel_spell_mana_colors_paid(int, int);
extern "C" int manalinkeh_get_cmc(int, int);

TEST(SpentColorCorrections, CrawlerPaysOnceAndEachCastCountsOnlyItsActualColors) {
  for(int owner:{0,1})for(int mode:{0,1,4}) {
    Refs refs;load_fixture(refs,"empty_main",980);duel_test_set_turn(owner,0);
    auto first=duel_test_add(owner,DUEL_ZONE_HAND,16597,0),second=duel_test_add(owner,DUEL_ZONE_HAND,16597,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    for(int c=0;c<6;++c)duel_test_set_mana(owner,c,mode==0?(c==0?8:0):mode==1?(c==3?8:0):(c>=1&&c<=4?2:0));
    if(mode)for(int c=1;c<=5;++c)for(int i=0;i<(mode==1?(c==3?4:0):(c<=4?1:0));++i)
      duel_test_decision(DUEL_CHOICE_MANA,owner,-3,c);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(first));EXPECT_EQ(duel_test_stack_size(),1);
      int total=0;for(int c=0;c<6;++c)total+=duel_test_mana(owner,c);EXPECT_EQ(total,4);
      if(mode==4)for(int c=1;c<=4;++c)EXPECT_EQ(duel_test_mana(owner,c),1);
      EXPECT_EQ(duel_spell_mana_colors_paid(owner,first.card),0);duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(first).plus1_counters,mode);EXPECT_EQ(duel_test_inspect(first).power,1+mode);
      EXPECT_EQ(duel_test_inspect(first).toughness,1+mode);
      for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?4:0);
      ASSERT_TRUE(duel_test_cast(second));duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(second).plus1_counters,0);EXPECT_EQ(duel_test_inspect(second).power,1);
      EXPECT_EQ(duel_test_inspect(first).plus1_counters,mode);EXPECT_EQ(duel_test_mana(owner,0),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(SpentColorCorrections, SkyriderKeepsItsChosenXAndCountsBothTheVariableAndFixedPayments) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",981);duel_test_set_turn(owner,0);
    const struct {int csvid,value;} printed[]={{15443,2},{84,1},{65,1},{6640,2},{15144,0},{16822,0},{7046,0},{13670,0}};
    for(auto spell:printed){auto source=duel_test_add(owner,DUEL_ZONE_HAND,spell.csvid,0);
      EXPECT_EQ(manalinkeh_get_cmc(owner,source.card),spell.value);}
    duel_test_check_invariants();
  }
  for(int owner:{0,1})for(int mode:{0,1,2,3}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" mode="<<mode);
    Refs refs;load_fixture(refs,"empty_main",981);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,15443,0);
    auto island=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,126,0),forest=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    int x=mode==0?0:mode==1?1:3;
    if(mode==1)duel_test_set_mana(owner,1,1);
    if(mode==2)for(int c:{1,4,5})duel_test_set_mana(owner,c,1);
    if(mode==3)duel_test_set_mana(owner,0,3);
    duel_test_decision(DUEL_CHOICE_X,owner,x,-1);
    if(owner==0){duel_test_decision(DUEL_CHOICE_MANA,owner,island.card,-1);duel_test_decision(DUEL_CHOICE_MANA,owner,forest.card,-1);}
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(manalinkeh_get_cmc(owner,source.card),2+x);
      EXPECT_TRUE(duel_test_inspect(island).tapped);EXPECT_TRUE(duel_test_inspect(forest).tapped);
      for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_resolve();int colors=mode==1?3:mode==2?5:2;
      EXPECT_TRUE(duel_test_inspect(source).in_play);EXPECT_EQ(duel_test_inspect(source).plus1_counters,colors);
      EXPECT_EQ(duel_test_inspect(source).power,colors);EXPECT_EQ(duel_test_inspect(source).toughness,colors);
      EXPECT_EQ(manalinkeh_get_cmc(owner,source.card),2);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(SpentColorCorrections, ManaSpentToActivateASignetDoesNotCountTowardSunburst) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",982);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,7122,0);
    auto signet=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,1724,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,3);duel_test_set_mana(owner,4,1);
    duel_test_decision(DUEL_CHOICE_MANA,owner,signet.card,-1);duel_test_decision(DUEL_CHOICE_MANA,owner,-3,4);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_stack_size(),1);EXPECT_TRUE(duel_test_inspect(signet).tapped);
      for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);
      duel_test_resolve();EXPECT_TRUE(duel_test_inspect(source).in_play);
      EXPECT_EQ(duel_test_inspect(source).plus1_counters,2);EXPECT_EQ(duel_test_inspect(source).power,2);
      EXPECT_EQ(duel_test_inspect(source).toughness,2);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(SpentColorCorrections, SunburstCountsActualTaxPaymentsAndRespectsReducedCosts) {
  for(int owner:{0,1})for(int mode:{0,1,2}) {
    Refs refs;load_fixture(refs,"empty_main",983);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,7099,0);
    if(mode==0)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,3566,0);
    else for(int i=0;i<mode;++i)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,2719,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    int colors=mode==0?3:mode==1?1:0;
    for(int c=1;c<=colors;++c){duel_test_set_mana(owner,c,1);duel_test_decision(DUEL_CHOICE_MANA,owner,-3,c);}
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_stack_size(),1);duel_test_resolve();
      EXPECT_EQ(duel_test_counter(source,"charge"),colors);for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(SpentColorCorrections, CounteredConvergeAndOpponentPaymentsDoNotLeakIntoTheNextCast) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",984);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,16597,0),next=duel_test_add(owner,DUEL_ZONE_HAND,16597,0);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    for(int c=1;c<=4;++c){duel_test_set_mana(owner,c,1);duel_test_decision(DUEL_CHOICE_MANA,owner,-3,c);}
    duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    ASSERT_TRUE(duel_test_cast(source));ASSERT_TRUE(duel_test_announce_spell(source));
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast_response(counter));duel_test_resolve_response();
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,16597),1);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,16692),1);
      for(int p:{0,1})for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(p,c),0);
      duel_test_set_mana(owner,0,4);ASSERT_TRUE(duel_test_cast(next));duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(next).plus1_counters,0);EXPECT_EQ(duel_test_inspect(next).power,1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(SpentColorCorrections, CancelledColorSelectionRefundsTheCostAndLeavesNoColorsForTheNextCast) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",985);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,16597,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    for(int c=1;c<=4;++c)duel_test_set_mana(owner,c,1);
    duel_test_decision(DUEL_CHOICE_MANA,owner,-3,1);duel_test_decision(DUEL_CHOICE_MANA,owner,-2,-1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      EXPECT_FALSE(duel_test_cast(source));EXPECT_EQ(duel_test_stack_size(),0);EXPECT_TRUE(duel_test_inspect(source).in_hand);
      for(int c=1;c<=4;++c)EXPECT_EQ(duel_test_mana(owner,c),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);EXPECT_EQ(duel_spell_mana_colors_paid(owner,source.card),0);
      for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==3?4:0);
      for(int i=0;i<4;++i)duel_test_decision(DUEL_CHOICE_MANA,owner,-3,3);
      ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
      EXPECT_EQ(duel_test_inspect(source).plus1_counters,1);EXPECT_EQ(duel_test_inspect(source).power,2);
      EXPECT_EQ(duel_test_mana(owner,3),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(MultipleXCosts, OneChoicePaysThePrintedCostAndKeepsXInTheStackManaValue) {
  for(int owner:{0,1})for(int csvid:{15144,16822,13670})for(int x:{0,1,2,3}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" source="<<csvid<<" X="<<x);
    Refs refs;load_fixture(refs,"empty_main",990);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);int symbols=csvid==13670?3:2;
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,symbols*x+2);duel_test_decision(DUEL_CHOICE_X,owner,x,-1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_mana(owner,0),2);EXPECT_EQ(manalinkeh_get_cmc(owner,source.card),symbols*x);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_resolve();
      bool alive=csvid==13670||x>0;EXPECT_EQ(duel_test_inspect(source).in_play,alive);
      if(alive){EXPECT_EQ(duel_test_counter(source,csvid==13670?"charge":"plus1"),x);EXPECT_EQ(manalinkeh_get_cmc(owner,source.card),0);}
      else EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,csvid),1);
      duel_test_check_invariants();if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(MultipleXCosts, TaxesReductionsAndTheThreeManaFloorChangeTheFeeWithoutChangingX) {
  for(int owner:{0,1})for(int csvid:{15144,16822,13670})for(int mode:{0,1,2,3,4})for(int x:{0,1,2}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" source="<<csvid<<" mode="<<mode<<" X="<<x);
    Refs refs;load_fixture(refs,"empty_main",991);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);int symbols=csvid==13670?3:2;
    if(mode==0)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,3566,0);
    if(mode==1||mode==2)for(int i=0;i<mode;++i)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,2719,0);
    if(mode>=3)duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6983,mode==4?DUEL_STATE_TAPPED:0);
    int fee=symbols*x+(mode==0?1:mode==1?-1:mode==2?-2:0);if(fee<0)fee=0;if(mode==3&&fee<3)fee=3;
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,fee);duel_test_decision(DUEL_CHOICE_X,owner,x,-1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);
      EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(manalinkeh_get_cmc(owner,source.card),symbols*x);duel_test_resolve();
      bool alive=csvid==13670||x>0;EXPECT_EQ(duel_test_inspect(source).in_play,alive);
      if(alive)EXPECT_EQ(duel_test_counter(source,csvid==13670?"charge":"plus1"),x);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(MultipleXCosts, AiTaxedBallistaKeepsTheChosenXRatherThanDividingTheTaxIntoItsCounters) {
  Refs refs;load_fixture(refs,"empty_main",992);duel_test_set_turn(1,0);
  auto source=duel_test_add(1,DUEL_ZONE_HAND,16822,0);duel_test_add(0,DUEL_ZONE_BATTLEFIELD,3566,0);
  duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
  duel_test_set_mana(1,0,5);duel_test_decision(DUEL_CHOICE_X,1,2,-1);
  ASSERT_TRUE(duel_test_cast(source));EXPECT_EQ(duel_test_mana(1,0),0);EXPECT_EQ(manalinkeh_get_cmc(1,source.card),4);
  duel_test_resolve();EXPECT_EQ(duel_test_inspect(source).plus1_counters,2);EXPECT_EQ(duel_test_inspect(source).power,2);
  EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
}

TEST(MultipleXCosts, CounteredCastsKeepTheirSingleCastingPaymentAndCreateNoPermanents) {
  for(int owner:{0,1})for(int csvid:{15144,16822,13670}) {
    Refs refs;load_fixture(refs,"empty_main",993);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0),counter=duel_test_add(1-owner,DUEL_ZONE_HAND,16692,0);
    int fee=csvid==13670?6:4;duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,0,fee);duel_test_set_mana(1-owner,0,1);duel_test_set_mana(1-owner,2,2);
    duel_test_decision(DUEL_CHOICE_X,owner,2,-1);ASSERT_TRUE(duel_test_cast(source));
    EXPECT_EQ(duel_test_mana(owner,0),0);ASSERT_TRUE(duel_test_announce_spell(source));
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast_response(counter));duel_test_resolve_response();
      EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,csvid),1);
      EXPECT_EQ(reanimation_zone_copies(1-owner,DUEL_ZONE_GRAVEYARD,16692),1);
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),0);
      for(int p:{0,1})for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(p,c),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

TEST(MultipleXCosts, CancellingTheWholePaymentRefundsItAndTheNextCastChoosesANewX) {
  for(int owner:{0,1})for(int csvid:{15144,16822,13670}) {
    Refs refs;load_fixture(refs,"empty_main",994);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,csvid,0);int symbols=csvid==13670?3:2;
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    duel_test_set_mana(owner,1,1);duel_test_set_mana(owner,3,2*symbols-1);
    duel_test_decision(DUEL_CHOICE_X,owner,2,-1);duel_test_decision(DUEL_CHOICE_MANA,owner,-3,1);
    duel_test_decision(DUEL_CHOICE_MANA,owner,-2,-1);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay){
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      EXPECT_FALSE(duel_test_cast(source));EXPECT_EQ(duel_test_stack_size(),0);EXPECT_TRUE(duel_test_inspect(source).in_hand);
      EXPECT_EQ(duel_test_mana(owner,1),1);EXPECT_EQ(duel_test_mana(owner,3),2*symbols-1);EXPECT_EQ(duel_test_finish_choice_plan(),0);
      for(int c=0;c<6;++c)duel_test_set_mana(owner,c,c==0?symbols:0);
      duel_test_decision(DUEL_CHOICE_X,owner,1,-1);ASSERT_TRUE(duel_test_cast(source));duel_test_resolve();
      EXPECT_EQ(duel_test_counter(source,csvid==13670?"charge":"plus1"),1);EXPECT_EQ(duel_test_mana(owner,0),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}

extern "C" int manalinkeh_get_abilities(int, int, int, int);
extern "C" int manalinkeh_get_special_abilities(int, int);
static int normal_keywords(DuelTestRef ref) {
  return manalinkeh_get_abilities(ref.player,ref.card,0x34,-1);
}
TEST(AttachedAbilityLoss, LignifyRemovesFlyingAndVigilanceInActualCombatAndRestoresThemWhenItLeaves) {
  for(int owner:{0,1})for(int caster:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1000);duel_test_set_turn(caster,0);
    auto angel=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,221,0);
    auto blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,106,0);
    auto aura=duel_test_add(caster,DUEL_ZONE_HAND,9200,0);
    duel_test_prepare_fixture();fund_prevention_control();
    duel_test_decision(DUEL_CHOICE_TARGET,caster,owner,angel.card);ASSERT_TRUE(duel_test_cast(aura));duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(angel).power,0);EXPECT_EQ(duel_test_inspect(angel).toughness,4);
    EXPECT_EQ(normal_keywords(angel)&(1<<5),0);EXPECT_EQ(manalinkeh_get_special_abilities(owner,angel.card)&8,0);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);
    std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      duel_test_set_turn(owner,0);duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(angel));duel_test_finish_attackers();
      EXPECT_TRUE(duel_test_inspect(angel).tapped);duel_test_begin_blockers();EXPECT_TRUE(duel_test_block(blocker,angel));
      duel_test_advance_combat();duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();EXPECT_EQ(duel_test_life(1-owner),20);EXPECT_EQ(duel_test_inspect(angel).damage,2);
      duel_test_destroy(aura);duel_test_refresh();EXPECT_EQ(duel_test_inspect(angel).power,4);EXPECT_EQ(duel_test_inspect(angel).toughness,4);
      EXPECT_NE(normal_keywords(angel)&(1<<5),0);EXPECT_NE(manalinkeh_get_special_abilities(owner,angel.card)&8,0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(AttachedAbilityLoss, FlyingGrantsApplyInTimestampOrderAndPowerBonusesSurviveRemoval) {
  for(int owner:{0,1})for(int grant_first:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1001);duel_test_set_turn(owner,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),blocker=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,1057,0);
    auto flight=duel_test_add(owner,DUEL_ZONE_HAND,87,0),lignify=duel_test_add(owner,DUEL_ZONE_HAND,9200,0),strength=duel_test_add(owner,DUEL_ZONE_HAND,112,0);
    duel_test_prepare_fixture();fund_prevention_control();
    for(auto aura:grant_first?std::vector<DuelTestRef>{flight,lignify,strength}:std::vector<DuelTestRef>{lignify,flight,strength}) {
      duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,bear.card);ASSERT_TRUE(duel_test_cast(aura));duel_test_resolve();
    }
    EXPECT_EQ(duel_test_inspect(bear).power,1);EXPECT_EQ(duel_test_inspect(bear).toughness,6);
    EXPECT_EQ((normal_keywords(bear)&(1<<5))!=0,!grant_first);
    duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(bear));duel_test_finish_attackers();duel_test_begin_blockers();
    EXPECT_EQ(duel_test_block(blocker,bear),grant_first);duel_test_advance_combat();duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    EXPECT_EQ(duel_test_life(1-owner),grant_first?20:19);
    duel_test_destroy(lignify);duel_test_refresh();EXPECT_NE(normal_keywords(bear)&(1<<5),0);
    EXPECT_EQ(duel_test_inspect(bear).power,3);EXPECT_EQ(duel_test_inspect(bear).toughness,4);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(AttachedAbilityLoss, ArrestDisablesActivatedAbilitiesWithoutRemovingKeywordsOrAffectingOtherCreatures) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1002);duel_test_set_turn(owner,0);
    auto angel=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,221,0),other=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,221,0);
    auto aura=duel_test_add(owner,DUEL_ZONE_HAND,4386,0);duel_test_prepare_fixture();fund_prevention_control();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,angel.card);ASSERT_TRUE(duel_test_cast(aura));duel_test_resolve();
    for(auto target:{angel,other}) {EXPECT_NE(normal_keywords(target)&(1<<5),0);EXPECT_NE(manalinkeh_get_special_abilities(target.player,target.card)&8,0);}
    duel_test_begin_attackers();EXPECT_FALSE(duel_test_attack(angel));duel_test_finish_attackers();duel_test_begin_blockers();
    duel_test_advance_combat();duel_test_combat_damage();duel_test_resolve();duel_test_end_combat();
    duel_test_destroy(aura);duel_test_refresh();duel_test_set_turn(owner,0);duel_test_begin_attackers();ASSERT_TRUE(duel_test_attack(angel));duel_test_finish_attackers();
    EXPECT_FALSE(duel_test_inspect(angel).tapped);duel_test_begin_blockers();duel_test_advance_combat();duel_test_combat_damage();duel_test_resolve();
    duel_test_end_combat();EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(AttachedAbilityLoss, DarksteelMutationKeepsItsGrantedIndestructibleAndReleasesTheOriginalAbilities) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1003);duel_test_set_turn(owner,0);
    auto angel=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,221,0),aura=duel_test_add(owner,DUEL_ZONE_HAND,13613,0);
    duel_test_prepare_fixture();fund_prevention_control();duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,angel.card);
    ASSERT_TRUE(duel_test_cast(aura));duel_test_resolve();EXPECT_EQ(duel_test_inspect(angel).power,0);EXPECT_EQ(duel_test_inspect(angel).toughness,1);
    EXPECT_EQ(normal_keywords(angel)&(1<<5),0);EXPECT_EQ(manalinkeh_get_special_abilities(owner,angel.card)&8,0);
    duel_test_destroy(angel);EXPECT_TRUE(duel_test_inspect(angel).in_play);duel_test_destroy(aura);duel_test_refresh();
    EXPECT_EQ(duel_test_inspect(angel).power,4);EXPECT_EQ(duel_test_inspect(angel).toughness,4);
    EXPECT_NE(normal_keywords(angel)&(1<<5),0);EXPECT_NE(manalinkeh_get_special_abilities(owner,angel.card)&8,0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

struct StaticProviderControl { int csvid, normal, special, natural; };
static const StaticProviderControl static_provider_controls[] = {
  {13662,1<<7,0,17370},{13663,1<<8,0,3459},{13664,0,1<<23,11170},
  {13665,0,1<<9,10544},{13666,1<<5,0,217}
};
static bool provider_keyword(DuelTestRef ref, const StaticProviderControl &kind) {
  int normal=normal_keywords(ref);
  return kind.normal?(normal&kind.normal)!=0:(manalinkeh_get_special_abilities(ref.player,ref.card)&kind.special)!=0;
}
TEST(StaticProviderLoss, HumbleStopsBothArchetypeTeamEffectsAndCleanupRestoresThemForEitherTimestampOrder) {
  for(auto kind:static_provider_controls)for(int owner:{0,1})for(int provider_first:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"source="<<kind.csvid<<" owner="<<owner<<" provider_first="<<provider_first);
    Refs refs;load_fixture(refs,"empty_main",1010);duel_test_set_turn(owner,0);DuelTestRef source;
    if(provider_first)source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.csvid,0);
    auto ally=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),enemy=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,kind.natural,0);
    if(!provider_first)source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.csvid,0);
    auto humble=duel_test_add(owner,DUEL_ZONE_HAND,3808,0);duel_test_prepare_fixture();fund_prevention_control();
    EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(humble));duel_test_resolve();EXPECT_EQ(duel_test_inspect(source).power,0);EXPECT_EQ(duel_test_inspect(source).toughness,1);
      EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_TRUE(provider_keyword(enemy,kind));
      duel_test_cleanup();EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(StaticProviderLoss, EachUnblankedDuplicateContinuesToGrantAndRestrictItsKeyword) {
  for(auto kind:static_provider_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1011);duel_test_set_turn(owner,0);
    auto first=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.csvid,0),second=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.csvid,0);
    auto ally=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),enemy=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,kind.natural,0);
    auto one=duel_test_add(owner,DUEL_ZONE_HAND,3808,0),two=duel_test_add(owner,DUEL_ZONE_HAND,3808,0);
    duel_test_prepare_fixture();fund_prevention_control();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,first.card);ASSERT_TRUE(duel_test_cast(one));duel_test_resolve();
    EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,second.card);ASSERT_TRUE(duel_test_cast(two));duel_test_resolve();
    EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_TRUE(provider_keyword(enemy,kind));
    duel_test_cleanup();EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(StaticProviderLoss, ConditionalSizeAbilitiesAreRemovedWhileOtherPowerBonusesRemain) {
  for(int csvid:{17400,19083})for(int owner:{0,1})for(int loss_id:{3808,9200,3173}) {
    Refs refs;load_fixture(refs,"empty_main",1012);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,csvid,0);
    if(csvid==17400)duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,17370,0);
    else for(int i=0;i<10;++i)duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,91,0);
    auto loss=duel_test_add(owner,DUEL_ZONE_HAND,loss_id,0),strength=duel_test_add(owner,DUEL_ZONE_HAND,112,0);
    duel_test_prepare_fixture();fund_prevention_control();int boosted=csvid==17400?3:15;
    EXPECT_EQ(duel_test_inspect(source).power,boosted);EXPECT_EQ(duel_test_inspect(source).toughness,boosted);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);ASSERT_TRUE(duel_test_cast(strength));duel_test_resolve();
    if(loss_id!=3173)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);
    ASSERT_TRUE(duel_test_cast(loss));duel_test_resolve();
    EXPECT_EQ(duel_test_inspect(source).power,loss_id==3173?2:1);EXPECT_EQ(duel_test_inspect(source).toughness,loss_id==9200?6:3);
    if(loss_id==3808)duel_test_cleanup();else duel_test_destroy(loss);
    duel_test_refresh();EXPECT_EQ(duel_test_inspect(source).power,boosted+1);EXPECT_EQ(duel_test_inspect(source).toughness,boosted+2);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(StaticProviderLoss, ActivatedAbilityRestrictionsDoNotRemoveArchetypeStaticEffects) {
  for(auto kind:static_provider_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1013);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.csvid,0);
    auto ally=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),enemy=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,kind.natural,0);
    auto arrest=duel_test_add(owner,DUEL_ZONE_HAND,4386,0);duel_test_prepare_fixture();fund_prevention_control();
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);ASSERT_TRUE(duel_test_cast(arrest));duel_test_resolve();
    EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));duel_test_destroy(arrest);duel_test_refresh();
    EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(StaticProviderLoss, OpposingProvidersRestrictEachOtherOnlyAfterResolutionAndEachCanLoseItsEffectsIndependently) {
  for(auto kind:static_provider_controls)for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"source="<<kind.csvid<<" owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",1014);duel_test_set_turn(owner,0);
    auto ally=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),enemy=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,kind.natural,0);
    auto opposing=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,kind.csvid,0),source=duel_test_add(owner,DUEL_ZONE_HAND,kind.csvid,0);
    auto one=duel_test_add(owner,DUEL_ZONE_HAND,3808,0),two=duel_test_add(owner,DUEL_ZONE_HAND,3808,0);
    duel_test_prepare_fixture();fund_prevention_control();EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_TRUE(provider_keyword(enemy,kind));
    ASSERT_TRUE(duel_test_cast(source));duel_test_refresh();EXPECT_EQ(duel_test_stack_size(),1);
    EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_TRUE(provider_keyword(enemy,kind));
    duel_test_resolve();EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,1-owner,opposing.card);ASSERT_TRUE(duel_test_cast(one));duel_test_resolve();
    EXPECT_TRUE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));duel_test_cleanup();
    EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));duel_test_set_turn(owner,0);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,source.card);ASSERT_TRUE(duel_test_cast(two));duel_test_resolve();
    EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_TRUE(provider_keyword(enemy,kind));duel_test_ai_roundtrip();
    EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_TRUE(provider_keyword(enemy,kind));duel_test_cleanup();
    EXPECT_FALSE(provider_keyword(ally,kind));EXPECT_FALSE(provider_keyword(enemy,kind));
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

static void expect_creature_types(DuelTestRef ref, const std::vector<subtype_t>& types, bool all) {
  for(auto type:{SUBTYPE_BEAR,SUBTYPE_ELF,SUBTYPE_GOBLIN,SUBTYPE_FROG,SUBTYPE_DRAGON,SUBTYPE_ILLUSION,SUBTYPE_ELEPHANT,SUBTYPE_SHAPESHIFTER})
    EXPECT_EQ(manalinkeh_has_subtype(ref.player,ref.card,type)!=0,all||std::find(types.begin(),types.end(),type)!=types.end())<<"subtype="<<type;
}
TEST(ChangelingTypeOrder, TypeReplacementOverridesEarlierChangelingAndCleanupRestoresIt) {
  for(int owner:{0,1})for(int target_id:{9294,106})for(int spell_id:{11862,14155,14878,15603}) {
    int caster=spell_id==14155?1-owner:owner;
    Refs refs;load_fixture(refs,"empty_main",1020);duel_test_set_turn(caster,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,target_id,0),spell=duel_test_add(caster,DUEL_ZONE_HAND,spell_id,0);
    duel_test_prepare_fixture();fund_prevention_control();expect_creature_types(target,{SUBTYPE_BEAR},target_id==9294);
    duel_test_decision(DUEL_CHOICE_TARGET,caster,owner,spell_id==14155?-1:target.card);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      std::vector<subtype_t> types=spell_id==14878?std::vector<subtype_t>{SUBTYPE_DRAGON,SUBTYPE_ILLUSION}:std::vector<subtype_t>{spell_id==15603?SUBTYPE_ELEPHANT:SUBTYPE_FROG};
      expect_creature_types(target,types,false);int size=spell_id==14878?4:spell_id==15603?3:1;
      EXPECT_EQ(duel_test_inspect(target).power,size);EXPECT_EQ(duel_test_inspect(target).toughness,size);
      duel_test_cleanup();expect_creature_types(target,{SUBTYPE_BEAR},target_id==9294);
      EXPECT_EQ(duel_test_inspect(target).power,target_id==9294?1:2);EXPECT_EQ(duel_test_inspect(target).toughness,target_id==9294?4:2);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ChangelingTypeOrder, LosingAbilitiesAlonePreservesTypesEstablishedInTheEarlierLayer) {
  for(int owner:{0,1})for(int spell_id:{3808,3173}) {
    Refs refs;load_fixture(refs,"empty_main",1021);duel_test_set_turn(owner,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9294,0),spell=duel_test_add(owner,DUEL_ZONE_HAND,spell_id,0);
    duel_test_prepare_fixture();fund_prevention_control();
    if(spell_id==3808)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,target.card);
    ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();expect_creature_types(target,{},true);
    EXPECT_EQ(duel_test_inspect(target).power,spell_id==3808?0:1);EXPECT_EQ(duel_test_inspect(target).toughness,1);
    if(spell_id==3808)duel_test_cleanup();else duel_test_destroy(spell);
    duel_test_refresh();expect_creature_types(target,{},true);EXPECT_EQ(duel_test_inspect(target).toughness,4);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ChangelingTypeOrder, AllTypeGrantsAndReplacementsApplyInTimestampOrderForSpellsAndEquipment) {
  for(int owner:{0,1})for(int grant_first:{0,1})for(int grant_id:{9313,9247}) {
    Refs refs;load_fixture(refs,"empty_main",1022);duel_test_set_turn(owner,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),frog=duel_test_add(owner,DUEL_ZONE_HAND,11862,0),grant=duel_test_add(owner,DUEL_ZONE_HAND,grant_id,0);
    duel_test_prepare_fixture();fund_prevention_control();
    for(auto spell:grant_first?std::vector<DuelTestRef>{grant,frog}:std::vector<DuelTestRef>{frog,grant}) {
      if(spell.card!=grant.card||grant_id!=9247)duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,target.card);
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
      if(spell.card==grant.card&&grant_id==9247) {
        duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,target.card);ASSERT_TRUE(duel_test_activate(grant));duel_test_resolve();
      }
    }
    expect_creature_types(target,{SUBTYPE_FROG},!grant_first);
    EXPECT_EQ(duel_test_inspect(target).power,grant_id==9247?2:grant_first?1:4);
    EXPECT_EQ((normal_keywords(target)&(1<<5))!=0,grant_id==9313&&!grant_first);
    duel_test_cleanup();expect_creature_types(target,{SUBTYPE_BEAR},grant_id==9247);
    EXPECT_EQ(duel_test_inspect(target).power,grant_id==9247?3:2);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ChangelingTypeOrder, AmoeboidCanRemoveAllTypesFromAChangelingWithoutChangingItsOwnTypes) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1023);duel_test_set_turn(owner,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9294,0),source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9059,0);
    duel_test_prepare_fixture();duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,target.card);duel_test_decision(DUEL_CHOICE_DIALOG,owner,1,-1);
    ASSERT_TRUE(duel_test_activate(source));duel_test_resolve();EXPECT_TRUE(duel_test_inspect(source).tapped);
    expect_creature_types(target,{},false);expect_creature_types(source,{},true);
    duel_test_cleanup();expect_creature_types(target,{},true);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
extern "C" int manalinkeh_has_subtype_by_id(int, int, subtype_t);
TEST(ChangelingTypeOrder, KindredChangelingSpellsHaveEveryCreatureTypeInHandAndOnTheStack) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1024);duel_test_set_turn(owner,0);
    auto target=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),spell=duel_test_add(owner,DUEL_ZONE_HAND,9313,0);
    duel_test_prepare_fixture();fund_prevention_control();expect_creature_types(spell,{},true);
    for(int p:{0,1})for(auto type:{SUBTYPE_BEAR,SUBTYPE_ELF,SUBTYPE_GOBLIN})EXPECT_TRUE(manalinkeh_has_subtype_by_id(p,9313,type));
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,target.card);ASSERT_TRUE(duel_test_cast(spell));ASSERT_EQ(duel_test_stack_size(),1);
    expect_creature_types(spell,{},true);duel_test_resolve();expect_creature_types(target,{},true);
    duel_test_cleanup();expect_creature_types(target,{SUBTYPE_BEAR},false);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

struct RestrictedManaControl { int source,resource,color,amount,fee; bool tap_source,tap_resource,sac_self; };
static const RestrictedManaControl restricted_mana_controls[] = {
  {5691,149,3,1,0,false,true,false},{6265,0,4,1,0,false,false,true},
  {6906,131,4,2,0,true,false,false},{1778,0,5,1,1,false,false,false},
  {1806,0,1,1,1,false,false,false},{549,131,1,4,0,true,false,false},
  {8484,0,1,2,0,false,false,true},{5057,106,3,1,0,false,false,false}
};
static void restricted_mana_cost_choice(int owner, const RestrictedManaControl& kind, DuelTestRef source, DuelTestRef resource) {
  if(kind.tap_resource||((kind.resource||kind.sac_self)&&owner==0)) {
    auto selected=kind.sac_self?source:resource;duel_test_decision(DUEL_CHOICE_TARGET,owner,selected.player,selected.card);
  }
  if(kind.source==5057)duel_test_decision(DUEL_CHOICE_COLOR,owner,kind.color,-1);
}
TEST(ManaAbilityRestrictions, EachManaAbilityPaysItsCostsAndResolvesImmediatelyUnderDampingMatrix) {
  for(auto kind:restricted_mana_controls)for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"source="<<kind.source<<" owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",1030);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.source,0);
    DuelTestRef resource=kind.resource?duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.resource,0):DuelTestRef{-1,-1};
    auto matrix=duel_test_add(1-owner,DUEL_ZONE_HAND,6645,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);duel_test_set_mana(1-owner,0,3);
    ASSERT_TRUE(duel_test_cast(matrix));duel_test_resolve();duel_test_set_turn(owner,0);duel_test_set_mana(owner,0,kind.fee);
    restricted_mana_cost_choice(owner,kind,source,resource);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_stack_size(),0);
      for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),c==kind.color?kind.amount:0);
      EXPECT_EQ(duel_test_inspect(source).in_play,!kind.sac_self);
      if(!kind.sac_self)EXPECT_EQ(duel_test_inspect(source).tapped,kind.tap_source);
      if(kind.resource) {
        EXPECT_EQ(duel_test_inspect(resource).in_play,kind.tap_resource);
        if(kind.tap_resource)EXPECT_TRUE(duel_test_inspect(resource).tapped);
      }
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),kind.sac_self||(kind.resource&&!kind.tap_resource)?1:0);
      EXPECT_TRUE(duel_test_inspect(matrix).in_play);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
      if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ManaAbilityRestrictions, AllAbilityRestrictionsStillBlockManaWithoutSpendingItsCosts) {
  for(auto kind:restricted_mana_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1031);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.source,0);
    DuelTestRef resource=kind.resource?duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.resource,0):DuelTestRef{-1,-1};
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6645,0);
    auto ban=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,kind.source==5057?3018:2444,0);duel_test_prepare_fixture();
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);duel_test_set_mana(owner,0,kind.fee);
    EXPECT_FALSE(duel_test_activate(source));EXPECT_TRUE(duel_test_inspect(source).in_play);EXPECT_FALSE(duel_test_inspect(source).tapped);
    if(kind.resource){EXPECT_TRUE(duel_test_inspect(resource).in_play);EXPECT_FALSE(duel_test_inspect(resource).tapped);}
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),0);EXPECT_EQ(duel_test_mana(owner,0),kind.fee);EXPECT_EQ(duel_test_stack_size(),0);
    duel_test_destroy(ban);duel_test_refresh();restricted_mana_cost_choice(owner,kind,source,resource);ASSERT_TRUE(duel_test_activate(source));
    EXPECT_EQ(duel_test_mana(owner,kind.color),kind.amount);EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ManaAbilityRestrictions, MatrixStillBlocksOrdinaryAbilitiesAndRemovingItRestoresThem) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1032);duel_test_set_turn(owner,0);
    auto tome=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,131,0),ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,0);
    auto matrix=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6645,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,126,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);duel_test_set_mana(owner,0,4);
    EXPECT_FALSE(duel_test_activate(tome));EXPECT_FALSE(duel_test_inspect(tome).tapped);EXPECT_EQ(duel_test_mana(owner,0),4);
    ASSERT_TRUE(duel_test_activate(ring));EXPECT_EQ(duel_test_mana(owner,0),6);EXPECT_EQ(duel_test_stack_size(),0);
    duel_test_destroy(matrix);duel_test_refresh();ASSERT_TRUE(duel_test_activate(tome));EXPECT_EQ(duel_test_mana(owner,0),2);EXPECT_EQ(duel_test_stack_size(),1);
    duel_test_resolve();EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),1);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_HAND),1);
    EXPECT_TRUE(duel_test_inspect(tome).tapped);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ManaAbilityRestrictions, UrzaManaModeRemainsLegalWhileItsLibraryModeIsForbidden) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1033);duel_test_set_turn(owner,0);
    auto urza=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,20248,0),tome=duel_test_add(owner,DUEL_ZONE_HAND,131,0);
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6645,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,126,0);duel_test_add(owner,DUEL_ZONE_LIBRARY,91,0);
    duel_test_prepare_fixture();
    // Remove Urza's real entry Construct to isolate the two ability modes.
    std::vector<DuelTestRef> constructs;
    for(int i=0;i<duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD);++i) {
      auto ref=duel_test_permanent_at(owner,i);if(ref.card!=urza.card&&duel_test_token_characteristic(ref,"subtype_Construct"))constructs.push_back(ref);
    }
    for(auto ref:constructs)duel_test_destroy(ref);duel_test_refresh();ASSERT_EQ(duel_test_zone_count(owner,DUEL_ZONE_BATTLEFIELD),1);
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);duel_test_set_mana(owner,0,5);
    EXPECT_FALSE(duel_test_activate(urza));EXPECT_EQ(duel_test_mana(owner,0),5);ASSERT_TRUE(duel_test_cast(tome));duel_test_resolve();
    if(owner==1)duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,tome.card);ASSERT_TRUE(duel_test_activate(urza));EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_EQ(duel_test_mana(owner,0),1);EXPECT_EQ(duel_test_mana(owner,2),1);EXPECT_TRUE(duel_test_inspect(tome).tapped);EXPECT_FALSE(duel_test_inspect(urza).tapped);
    duel_test_set_mana(owner,0,5);EXPECT_FALSE(duel_test_activate(urza));EXPECT_EQ(duel_test_mana(owner,0),5);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),2);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ManaAbilityRestrictions, TheManaExemptionDoesNotWaivePaymentOrSacrificeResources) {
  for(int owner:{0,1})for(int source_id:{1778,1806,6906,549}) {
    Refs refs;load_fixture(refs,"empty_main",1034);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,source_id,0);duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6645,0);
    duel_test_prepare_fixture();for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
    EXPECT_FALSE(duel_test_activate(source));EXPECT_FALSE(duel_test_inspect(source).tapped);EXPECT_TRUE(duel_test_inspect(source).in_play);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_GRAVEYARD),0);
    for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

extern "C" int manalinkeh_generic_activated_ability(int,int,int,int,int,int,int,int,int,int,uint32_t,void*,const char*);
extern "C" int manalinkeh_is_humiliated(int,int,int);
static int ordinary_free_admission(DuelTestRef source) {
  return manalinkeh_generic_activated_ability(source.player,source.card,0x73,0,0,0,0,0,0,0,0,nullptr,nullptr);
}
static bool cast_splendor_control(DuelTestRef aura, int recipient) {
  duel_test_set_turn(aura.player,0);for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
  duel_test_set_mana(aura.player,0,6);duel_test_set_mana(aura.player,5,2);
  duel_test_decision(DUEL_CHOICE_TARGET,aura.player,recipient,-1);
  if(!duel_test_cast(aura))return false;duel_test_resolve();return duel_test_inspect(aura).in_play;
}
static bool attempt_jace_draw(DuelTestRef jace) {
  duel_test_activation_mode_decision(jace.player,jace,"Both players draw",0,1);
  bool activated=duel_test_activate(jace);EXPECT_EQ(duel_test_finish_activation_mode(),activated?1:0);return activated;
}
static void add_draw_control_libraries() {
  for(int p:{0,1})for(int id:{126,91,164})duel_test_add(p,DUEL_ZONE_LIBRARY,id,0);
}
TEST(PlayerAbilityRestrictions, SplendorDeniesOrdinaryCostsAndItsRemovalRestoresTheRealAbility) {
  for(int owner:{0,1})for(int caster:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1040);
    auto tome=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,131,0),other=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,131,0);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,0),elf=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,149,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),aura=duel_test_add(caster,DUEL_ZONE_HAND,17194,0);
    add_draw_control_libraries();duel_test_prepare_fixture();ASSERT_TRUE(cast_splendor_control(aura,owner));duel_test_set_turn(owner,0);duel_test_set_mana(owner,0,4);duel_test_set_mana(1-owner,0,4);
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      EXPECT_FALSE(duel_test_activate(tome));EXPECT_FALSE(duel_test_inspect(tome).tapped);EXPECT_EQ(duel_test_mana(owner,0),4);EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_TRUE(duel_test_can_activate(other));EXPECT_FALSE(duel_test_activate(elf));EXPECT_FALSE(duel_test_inspect(elf).tapped);
      EXPECT_EQ(duel_test_inspect(bear).power,1);EXPECT_EQ(duel_test_inspect(bear).toughness,1);
      ASSERT_TRUE(duel_test_activate(ring));EXPECT_EQ(duel_test_mana(owner,0),6);EXPECT_EQ(duel_test_stack_size(),0);
      duel_test_destroy(aura);duel_test_refresh();EXPECT_EQ(duel_test_inspect(bear).power,2);EXPECT_EQ(duel_test_inspect(bear).toughness,2);
      ASSERT_TRUE(duel_test_activate(tome));EXPECT_TRUE(duel_test_inspect(tome).tapped);EXPECT_EQ(duel_test_mana(owner,0),2);EXPECT_EQ(duel_test_stack_size(),1);duel_test_resolve();
      EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),2);ASSERT_TRUE(duel_test_activate(elf));EXPECT_EQ(duel_test_mana(owner,3),1);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(PlayerAbilityRestrictions, SplendorAllowsLoyaltyAndArtifactManaWithoutRestoringLostCreatureMana) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1041);
    auto aura=duel_test_add(1-owner,DUEL_ZONE_HAND,17194,0),jace=duel_test_add(owner,DUEL_ZONE_HAND,9185,0);
    auto ring=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,230,0),elf=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,149,0);
    add_draw_control_libraries();duel_test_prepare_fixture();ASSERT_TRUE(cast_splendor_control(aura,owner));duel_test_set_turn(owner,0);
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,2,2);ASSERT_TRUE(duel_test_cast(jace));duel_test_resolve();ASSERT_EQ(duel_test_counter(jace,"loyalty"),3);
    EXPECT_FALSE(ordinary_free_admission(jace));EXPECT_FALSE(duel_test_activate(elf));ASSERT_TRUE(duel_test_activate(ring));EXPECT_EQ(duel_test_mana(owner,0),2);
    ASSERT_TRUE(attempt_jace_draw(jace));EXPECT_EQ(duel_test_counter(jace,"loyalty"),5);EXPECT_EQ(duel_test_stack_size(),1);EXPECT_EQ(duel_test_mana(owner,0),2);
    duel_test_resolve();for(int p:{0,1}){EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_LIBRARY),2);EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_HAND),1);}
    EXPECT_FALSE(duel_test_inspect(elf).tapped);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(PlayerAbilityRestrictions, ImmortalSunBlocksBothPlayersLoyaltyAndLeavesOrdinaryAdmissionAvailable) {
  for(int caster:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1042);duel_test_set_turn(caster,0);
    DuelTestRef walkers[2]={duel_test_add(0,DUEL_ZONE_BATTLEFIELD,9185,0),duel_test_add(1,DUEL_ZONE_BATTLEFIELD,9185,0)};
    auto sun=duel_test_add(caster,DUEL_ZONE_HAND,18314,0);add_draw_control_libraries();duel_test_prepare_fixture();
    for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);duel_test_set_mana(caster,0,6);
    ASSERT_TRUE(duel_test_cast(sun));duel_test_refresh();ASSERT_EQ(duel_test_stack_size(),1);
    for(auto jace:walkers)EXPECT_FALSE(manalinkeh_is_humiliated(jace.player,jace.card,32));
    duel_test_resolve();
    for(auto jace:walkers) {
      duel_test_set_turn(jace.player,0);EXPECT_TRUE(ordinary_free_admission(jace));ASSERT_FALSE(attempt_jace_draw(jace));
      EXPECT_EQ(duel_test_counter(jace,"loyalty"),3);EXPECT_EQ(duel_test_stack_size(),0);
    }
    duel_test_destroy(sun);duel_test_refresh();
    for(auto jace:walkers) {
      duel_test_set_turn(jace.player,0);ASSERT_TRUE(attempt_jace_draw(jace));EXPECT_EQ(duel_test_counter(jace,"loyalty"),5);duel_test_resolve();
    }
    for(int p:{0,1})EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_LIBRARY),1);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(PlayerAbilityRestrictions, LoyaltyStillChecksCostAdmissionTurnTimingStackAndOncePerTurnLimits) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1043);
    auto jace=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,9185,0),field=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,7975,0);
    auto bear=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,106,0),growth=duel_test_add(owner,DUEL_ZONE_HAND,97,0),aura=duel_test_add(1-owner,DUEL_ZONE_HAND,17194,0);
    add_draw_control_libraries();duel_test_prepare_fixture();ASSERT_TRUE(cast_splendor_control(aura,owner));duel_test_set_turn(owner,0);
    ASSERT_FALSE(attempt_jace_draw(jace));duel_test_set_mana(owner,0,1);ASSERT_FALSE(attempt_jace_draw(jace));EXPECT_EQ(duel_test_counter(jace,"loyalty"),3);
    duel_test_destroy(field);duel_test_refresh();duel_test_set_turn(1-owner,0);ASSERT_FALSE(attempt_jace_draw(jace));
    duel_test_set_turn(owner,0);duel_test_set_mana(owner,3,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,bear.card);ASSERT_TRUE(duel_test_cast(growth));
    ASSERT_FALSE(attempt_jace_draw(jace));EXPECT_EQ(duel_test_stack_size(),1);EXPECT_EQ(duel_test_counter(jace,"loyalty"),3);duel_test_resolve();
    ASSERT_TRUE(attempt_jace_draw(jace));EXPECT_EQ(duel_test_counter(jace,"loyalty"),5);duel_test_resolve();ASSERT_FALSE(attempt_jace_draw(jace));
    EXPECT_EQ(duel_test_counter(jace,"loyalty"),5);EXPECT_EQ(duel_test_mana(owner,0),1);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

extern "C" void count_mana(void);
extern "C" int has_mana(int,int,int);
struct ManaGrantProviderControl { int source,recipient,amount,generic,green; bool choose_color; };
static const ManaGrantProviderControl mana_grant_provider_controls[] = {
  {3725,106,1,3,1,false},{7364,1027,2,2,2,false},
  {8559,13337,1,1,1,true},{13311,13337,1,1,1,true}
};
static void clear_grant_control_mana() {
  for(int p:{0,1})for(int c=0;c<6;++c)duel_test_set_mana(p,c,0);
}
static bool cast_provider_blank(DuelTestRef blank, DuelTestRef provider, bool global) {
  duel_test_set_turn(blank.player,0);clear_grant_control_mana();
  duel_test_set_mana(blank.player,0,global?2:1);duel_test_set_mana(blank.player,global?5:3,global?2:1);
  if(!global)duel_test_decision(DUEL_CHOICE_TARGET,blank.player,provider.player,provider.card);
  if(!duel_test_cast(blank))return false;duel_test_resolve();clear_grant_control_mana();duel_test_set_turn(provider.player,0);
  return duel_test_inspect(blank).in_play;
}
static void grant_provider_target(const ManaGrantProviderControl& kind,DuelTestRef source,DuelTestRef recipient) {
  duel_test_decision(DUEL_CHOICE_TARGET,source.player,recipient.player,recipient.card);
  if(kind.choose_color)duel_test_decision(DUEL_CHOICE_COLOR,source.player,3,-1);
}
TEST(ManaGrantProviders, LosingTheStaticProviderDeniesRealFixedColorActionsAndRemovalRestoresThem) {
  for(auto kind:mana_grant_provider_controls)if(!kind.choose_color)for(int owner:{0,1})for(bool global:{false,true}) {
    SCOPED_TRACE(::testing::Message()<<"source="<<kind.source<<" owner="<<owner<<" global="<<global);
    Refs refs;load_fixture(refs,"empty_main",1050);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.source,0),recipient=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.recipient,0);
    auto blank=duel_test_add(1-owner,DUEL_ZONE_HAND,global?3173:9200,0);duel_test_prepare_fixture();ASSERT_TRUE(cast_provider_blank(blank,source,global));
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_FALSE(duel_test_can_activate(source));EXPECT_FALSE(duel_test_activate(source));
      EXPECT_FALSE(duel_test_inspect(source).tapped);EXPECT_FALSE(duel_test_inspect(recipient).tapped);EXPECT_EQ(duel_test_stack_size(),0);
      for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);
      duel_test_destroy(blank);duel_test_refresh();grant_provider_target(kind,source,recipient);ASSERT_TRUE(duel_test_activate(source));
      EXPECT_EQ(duel_test_mana(owner,3),kind.amount);EXPECT_TRUE(duel_test_inspect(recipient).tapped);EXPECT_FALSE(duel_test_inspect(source).tapped);EXPECT_EQ(duel_test_stack_size(),0);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ManaGrantProviders, RemovedProvidersDeclareNoManaInEitherSharedGrantHelper) {
  for(auto kind:mana_grant_provider_controls)for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"source="<<kind.source<<" owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",1051);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.source,0),recipient=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.recipient,0);
    auto blank=duel_test_add(1-owner,DUEL_ZONE_HAND,9200,0);duel_test_prepare_fixture();ASSERT_TRUE(cast_provider_blank(blank,source,false));
    count_mana();EXPECT_FALSE(has_mana(owner,3,1));EXPECT_EQ(duel_test_mana(owner,3),0);
    EXPECT_FALSE(duel_test_inspect(recipient).tapped);EXPECT_FALSE(duel_test_inspect(source).tapped);
    duel_test_destroy(blank);duel_test_refresh();count_mana();EXPECT_TRUE(has_mana(owner,3,kind.amount));EXPECT_EQ(duel_test_mana(owner,3),0);
    grant_provider_target(kind,source,recipient);ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_mana(owner,3),kind.amount);
    EXPECT_TRUE(duel_test_inspect(recipient).tapped);EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ManaGrantProviders, AProviderOnTheStackCannotGrantButItsFreshlyResolvedStaticAbilityCan) {
  for(auto kind:mana_grant_provider_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1052);duel_test_set_turn(owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_HAND,kind.source,0),recipient=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.recipient,0);
    duel_test_prepare_fixture();clear_grant_control_mana();duel_test_set_mana(owner,0,kind.generic);duel_test_set_mana(owner,3,kind.green);
    ASSERT_TRUE(duel_test_cast(source));ASSERT_EQ(duel_test_stack_size(),1);EXPECT_FALSE(duel_test_can_activate(source));
    count_mana();EXPECT_FALSE(has_mana(owner,3,1));EXPECT_FALSE(duel_test_inspect(recipient).tapped);
    duel_test_resolve();ASSERT_TRUE(duel_test_inspect(source).in_play);count_mana();EXPECT_TRUE(has_mana(owner,3,kind.amount));
    grant_provider_target(kind,source,recipient);ASSERT_TRUE(duel_test_activate(source));EXPECT_EQ(duel_test_mana(owner,3),kind.amount);
    EXPECT_TRUE(duel_test_inspect(recipient).tapped);EXPECT_FALSE(duel_test_inspect(source).tapped);EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ManaGrantProviders, TappingTheProviderLeavesItsRecipientsManaAbilityUsable) {
  for(auto kind:mana_grant_provider_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1053);duel_test_set_turn(1-owner,0);
    auto source=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.source,0),recipient=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.recipient,0);
    auto icy=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,119,0);duel_test_prepare_fixture();clear_grant_control_mana();duel_test_set_mana(1-owner,0,1);
    duel_test_decision(DUEL_CHOICE_TARGET,1-owner,owner,source.card);ASSERT_TRUE(duel_test_activate(icy));ASSERT_EQ(duel_test_stack_size(),1);duel_test_resolve();
    ASSERT_TRUE(duel_test_inspect(source).tapped);duel_test_set_turn(owner,0);grant_provider_target(kind,source,recipient);ASSERT_TRUE(duel_test_activate(source));
    EXPECT_EQ(duel_test_mana(owner,3),kind.amount);EXPECT_TRUE(duel_test_inspect(recipient).tapped);EXPECT_TRUE(duel_test_inspect(source).tapped);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}

struct CounterGrantControl { int provider,spell; int mana[6]; };
static const CounterGrantControl counter_grant_controls[] = {
  {6431,1385,{0,0,0,0,0,1}},{10352,1156,{4,0,0,1,0,0}},
  {14395,106,{1,0,0,1,0,0}},{16997,106,{1,0,0,1,0,0}},
  {15686,11865,{0,0,1,0,0,0}}
};
static void fund_counter_grant_spell(const CounterGrantControl& kind,int owner) {
  for(int c=0;c<6;++c)duel_test_set_mana(owner,c,kind.mana[c]);
}
static void add_counter_grant_libraries() {
  for(int p:{0,1})for(int id:{126,91,164})duel_test_add(p,DUEL_ZONE_LIBRARY,id,0);
}
TEST(ContinuousCounterProtection, TargetedCountersPayAndKeepTheirOtherEffectsWithoutCountering) {
  for(auto kind:counter_grant_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1060);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.provider,0);auto spell=duel_test_add(owner,DUEL_ZONE_HAND,kind.spell,0);
    bool draw=kind.provider!=15686;auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,draw?1529:48,0);
    add_counter_grant_libraries();duel_test_prepare_fixture();clear_grant_control_mana();fund_counter_grant_spell(kind,owner);
    duel_test_set_mana(1-owner,0,draw?2:0);duel_test_set_mana(1-owner,2,draw?1:2);
    ASSERT_TRUE(duel_test_cast(spell));ASSERT_TRUE(duel_test_announce_spell(spell));
    auto saved=std::unique_ptr<DuelTestSnapshot,decltype(&duel_test_free_snapshot)>(duel_test_capture(),duel_test_free_snapshot);std::string completed;
    for(int replay=0;replay<2;++replay) {
      if(replay){duel_test_restore(saved.get());duel_test_ai_roundtrip();}
      ASSERT_TRUE(duel_test_cast_response(counter));EXPECT_EQ(duel_test_stack_size(),2);
      EXPECT_EQ(duel_test_mana(1-owner,0),0);EXPECT_EQ(duel_test_mana(1-owner,2),0);duel_test_resolve_response();
      EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_GRAVEYARD),1);
      EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_HAND),draw?1:0);EXPECT_EQ(duel_test_zone_count(1-owner,DUEL_ZONE_LIBRARY),draw?2:3);
      EXPECT_EQ(duel_test_inspect(spell).in_play,draw);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),draw?3:2);
      EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();if(replay)EXPECT_EQ(observable_state(),completed);else completed=observable_state();
    }
  }
}
TEST(ContinuousCounterProtection, LosingTheOnlyProviderDuringTheResponseRemovesItsGrant) {
  for(auto kind:counter_grant_controls)for(int owner:{0,1})for(bool blank:{false,true}) {
    Refs refs;load_fixture(refs,"empty_main",1061);duel_test_set_turn(owner,0);
    auto provider=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.provider,0),spell=duel_test_add(owner,DUEL_ZONE_HAND,kind.spell,0);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,48,0),answer=duel_test_add(owner,DUEL_ZONE_HAND,blank?3808:260,0);
    add_counter_grant_libraries();duel_test_prepare_fixture();clear_grant_control_mana();fund_counter_grant_spell(kind,owner);duel_test_set_mana(1-owner,2,2);
    ASSERT_TRUE(duel_test_cast(spell));ASSERT_TRUE(duel_test_announce_spell(spell));ASSERT_TRUE(duel_test_cast_response(counter));
    duel_test_set_mana(owner,0,blank?1:0);duel_test_set_mana(owner,blank?5:2,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,provider.card);
    ASSERT_TRUE(duel_test_cast_response(answer));ASSERT_EQ(duel_test_stack_size(),3);duel_test_resolve_top_response();
    ASSERT_EQ(duel_test_stack_size(),2);duel_test_resolve_response();
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_FALSE(duel_test_inspect(spell).in_play);
    EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_GRAVEYARD,kind.spell),1);EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),3);
    if(blank){EXPECT_TRUE(duel_test_inspect(provider).in_play);EXPECT_EQ(duel_test_inspect(provider).power,0);EXPECT_EQ(duel_test_inspect(provider).toughness,1);}
    else EXPECT_EQ(reanimation_zone_copies(owner,DUEL_ZONE_HAND,kind.provider),1);
    EXPECT_EQ(duel_test_mana(1-owner,2),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ContinuousCounterProtection, AnotherProviderStillProtectsWhenOneLosesItsAbilities) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1062);duel_test_set_turn(owner,0);
    auto provider=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,14395,0);duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,16997,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,106,0),counter=duel_test_add(1-owner,DUEL_ZONE_HAND,48,0),humble=duel_test_add(owner,DUEL_ZONE_HAND,3808,0);
    duel_test_prepare_fixture();clear_grant_control_mana();duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,3,1);duel_test_set_mana(1-owner,2,2);
    ASSERT_TRUE(duel_test_cast(spell));ASSERT_TRUE(duel_test_announce_spell(spell));ASSERT_TRUE(duel_test_cast_response(counter));
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,5,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,provider.card);
    ASSERT_TRUE(duel_test_cast_response(humble));duel_test_resolve_top_response();ASSERT_EQ(duel_test_stack_size(),2);
    duel_test_resolve_response();EXPECT_TRUE(duel_test_inspect(spell).in_play);
    EXPECT_EQ(duel_test_inspect(provider).power,0);EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ContinuousCounterProtection, ANewFlashProviderProtectsAnAlreadyPendingSpell) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1063);duel_test_set_turn(owner,0);
    auto provider=duel_test_add(owner,DUEL_ZONE_HAND,14395,0),spell=duel_test_add(owner,DUEL_ZONE_HAND,106,0),counter=duel_test_add(1-owner,DUEL_ZONE_HAND,48,0);
    duel_test_prepare_fixture();clear_grant_control_mana();duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,3,1);duel_test_set_mana(1-owner,2,2);
    ASSERT_TRUE(duel_test_cast(spell));ASSERT_TRUE(duel_test_announce_spell(spell));ASSERT_TRUE(duel_test_cast_response(counter));
    duel_test_set_mana(owner,0,2);for(int c:{2,3,4})duel_test_set_mana(owner,c,1);
    ASSERT_TRUE(duel_test_cast_response(provider));ASSERT_EQ(duel_test_stack_size(),3);duel_test_resolve_top_response();
    ASSERT_EQ(duel_test_stack_size(),2);EXPECT_TRUE(duel_test_inspect(provider).in_play);duel_test_resolve_response();
    EXPECT_TRUE(duel_test_inspect(provider).in_play);EXPECT_TRUE(duel_test_inspect(spell).in_play);EXPECT_EQ(duel_test_stack_size(),0);
    for(int c=0;c<6;++c)EXPECT_EQ(duel_test_mana(owner,c),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ContinuousCounterProtection, NontargetedCounterTriggersRespectEachLiveGrant) {
  for(auto kind:counter_grant_controls)for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1064);duel_test_set_turn(owner,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,kind.provider,0);auto decree=duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,6506,0);
    auto spell=duel_test_add(owner,DUEL_ZONE_HAND,kind.spell,0);add_counter_grant_libraries();duel_test_prepare_fixture();clear_grant_control_mana();fund_counter_grant_spell(kind,owner);
    ASSERT_TRUE(duel_test_cast(spell));ASSERT_TRUE(duel_test_announce_spell(spell));duel_test_resolve();
    EXPECT_EQ(duel_test_counter(decree,"depletion"),1);EXPECT_EQ(duel_test_inspect(spell).in_play,kind.provider!=15686);
    EXPECT_EQ(duel_test_zone_count(owner,DUEL_ZONE_LIBRARY),kind.provider==15686?2:3);EXPECT_EQ(duel_test_stack_size(),0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}
TEST(ContinuousCounterProtection, IntrinsicProtectionSurvivesLossOfTheContinuousProvider) {
  for(int owner:{0,1}) {
    Refs refs;load_fixture(refs,"empty_main",1065);duel_test_set_turn(owner,0);
    auto provider=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,14395,0),spell=duel_test_add(owner,DUEL_ZONE_HAND,3266,0);
    auto counter=duel_test_add(1-owner,DUEL_ZONE_HAND,48,0),humble=duel_test_add(owner,DUEL_ZONE_HAND,3808,0);
    duel_test_prepare_fixture();clear_grant_control_mana();duel_test_set_mana(owner,0,4);duel_test_set_mana(owner,3,1);duel_test_set_mana(1-owner,2,2);
    ASSERT_TRUE(duel_test_cast(spell));ASSERT_TRUE(duel_test_announce_spell(spell));ASSERT_TRUE(duel_test_cast_response(counter));
    duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,5,1);duel_test_decision(DUEL_CHOICE_TARGET,owner,owner,provider.card);
    ASSERT_TRUE(duel_test_cast_response(humble));duel_test_resolve_top_response();ASSERT_EQ(duel_test_stack_size(),2);
    duel_test_resolve_response();EXPECT_TRUE(duel_test_inspect(spell).in_play);
    EXPECT_EQ(duel_test_stack_size(),0);EXPECT_EQ(duel_test_finish_choice_plan(),0);duel_test_check_invariants();
  }
}


TEST(ZoneActions, HandCastCancelAndCyclingWithoutRulesEngine) {
  for (int owner : {0, 1}) {
    duel_test_reset(9021); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1); duel_test_prepare_fixture();
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 4050, 0);
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_set_mana(owner, 0, 2);
    ASSERT_EQ(manalinkeh_get_rules_engine_infos(owner), 0);
    EXPECT_TRUE(manalinkeh_zone_action_available(owner, 0, source.card));
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 2, -1);
    EXPECT_EQ(duel_handle_zone_action_selection(owner, source.card), 1);
    EXPECT_TRUE(duel_test_inspect(source).in_hand); EXPECT_EQ(duel_test_mana(owner, 0), 2);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    EXPECT_EQ(duel_handle_zone_action_selection(owner, source.card), 0);
    EXPECT_TRUE(duel_test_inspect(source).in_hand); EXPECT_EQ(duel_test_mana(owner, 0), 2);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, -1);
    EXPECT_EQ(duel_handle_zone_action_selection(owner, source.card), 1);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_HAND, 0), 91);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 4050);
    EXPECT_EQ(duel_test_mana(owner, 0), 0); EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(manalinkeh_get_rules_engine_infos(owner), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}

TEST(ZoneActions, SelectedGraveyardReturnWithoutRulesEngine) {
  for (int owner : {0, 1}) {
    duel_test_reset(9022); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1); duel_test_prepare_fixture();
    duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 106, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 11165, 0);
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 1, source.card));
    duel_test_set_mana(owner, 0, 1); duel_test_set_mana(owner, 1, 1);
    EXPECT_TRUE(manalinkeh_zone_action_available(owner, 1, source.card));
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 1, 0));
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x10000 + source.card), 1);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 1);
    auto returned = duel_test_permanent_at(owner, 0);
    EXPECT_EQ(duel_test_inspect(returned).csvid, 11165); EXPECT_TRUE(duel_test_inspect(returned).tapped);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 106);
    EXPECT_EQ(manalinkeh_get_rules_engine_infos(owner), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}

TEST(ZoneActions, FlashbackWithoutRulesEngine) {
  for (int owner : {0, 1}) {
    duel_test_reset(9023); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1); duel_test_prepare_fixture();
    auto source = duel_test_add(owner, DUEL_ZONE_GRAVEYARD, 5800, 0);
    for (int id : {91, 188, 106}) duel_test_add(owner, DUEL_ZONE_LIBRARY, id, 0);
    duel_test_set_mana(owner, 0, 1); duel_test_set_mana(owner, 2, 1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    duel_test_decision(DUEL_CHOICE_TARGET, owner, owner, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x10000 + source.card), 1);
    EXPECT_EQ(duel_test_life(owner), 17); EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 2);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_GRAVEYARD), 0);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), 5800);
    EXPECT_EQ(manalinkeh_get_rules_engine_infos(owner), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}


TEST(ZoneActions, CyclingCanBeCounteredWithoutRulesEngine) {
  for (int owner : {0, 1}) {
    duel_test_reset(9024); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1); duel_test_prepare_fixture();
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 4050, 0);
    auto counter = duel_test_add(1-owner, DUEL_ZONE_HAND, 16692, 0);
    duel_test_add(owner, DUEL_ZONE_LIBRARY, 91, 0);
    duel_test_set_mana(owner, 0, 2);
    duel_test_set_mana(1-owner, 0, 1); duel_test_set_mana(1-owner, 2, 2);
    int proxy = manalinkeh_prepare_zone_action(owner, 0, source.card);
    ASSERT_GE(proxy, 0); ASSERT_TRUE(activate(owner, owner, proxy));
    ASSERT_EQ(duel_test_stack_size(), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 4050);
    EXPECT_EQ(duel_test_mana(owner, 0), 0);
    auto pending = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
    for (int replay : {0, 1}) {
      if (replay) duel_test_restore(pending.get());
      ASSERT_TRUE(duel_test_can_cast(counter));
      ASSERT_TRUE(duel_test_cast(counter)); ASSERT_EQ(duel_test_stack_size(), 2); duel_test_resolve();
      EXPECT_EQ(duel_test_stack_size(), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_HAND), 0);
      EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_LIBRARY), 1);
      EXPECT_EQ(duel_test_mana(owner, 0), 0);
      EXPECT_EQ(manalinkeh_get_rules_engine_infos(owner), 0);
      EXPECT_EQ(duel_test_finish_choice_plan(), 0);
      manalinkeh_release_zone_action(owner, proxy); duel_test_check_invariants();
    }
  }
}


TEST(ExileZoneActions, IntrinsicCastingPaysAndConsumesOneCopyWithoutRulesEngine) {
  for (int owner : {0, 1}) for (int id : {16091, 12426, 18516}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " id=" << id);
    duel_test_reset(9030); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1);
    duel_test_prepare_fixture();
    auto source = duel_test_add(owner, DUEL_ZONE_EXILE, id, 0);
    duel_test_add(owner, DUEL_ZONE_EXILE, id, 0);
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 2, source.card));
    duel_test_set_mana(owner, 0, id == 16091 ? 3 : id == 12426 ? 2 : 1);
    if (id == 12426) duel_test_set_mana(owner, 2, 2);
    if (id == 18516) duel_test_set_mana(owner, 4, 2);
    ASSERT_TRUE(manalinkeh_zone_action_available(owner, 2, source.card));
    EXPECT_FALSE(manalinkeh_zone_action_available(1-owner, 3, source.card));
    duel_test_set_turn(1-owner, 0);
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 2, source.card));
    duel_test_set_turn(owner, 0);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, -1);
    EXPECT_EQ(duel_handle_zone_action_selection(owner, 0x20000 + source.card), 1);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 2);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x20000 + source.card), 1);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_BATTLEFIELD, 0), id);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_EXILE, 0), id);
    for (int c = 0; c < 6; ++c) EXPECT_EQ(duel_test_mana(owner, c), 0);
    EXPECT_EQ(duel_test_stack_size(), 0); EXPECT_EQ(manalinkeh_get_rules_engine_infos(owner), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}

TEST(ExileZoneActions, IntrinsicCreatureIsCounteredAsASpell) {
  for (int owner : {0, 1}) for (int counter_id : {48, 16692}) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " counter=" << counter_id);
    duel_test_reset(9031); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1);
    duel_test_prepare_fixture();
    auto source = duel_test_add(owner, DUEL_ZONE_EXILE, 12426, 0);
    duel_test_add(1-owner, DUEL_ZONE_HAND, counter_id, 0);
    duel_test_set_mana(owner, 0, 2); duel_test_set_mana(owner, 2, 2); duel_test_set_mana(1-owner, 2, 2); duel_test_set_mana(1-owner, 0, counter_id == 48 ? 0 : 1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    duel_test_spell_response_decision(1-owner, counter_id);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x20000 + source.card), 1);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 0);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_GRAVEYARD, 0), 12426);
    EXPECT_EQ(duel_test_zone_csvid(1-owner, DUEL_ZONE_GRAVEYARD, 0), counter_id);
    EXPECT_EQ(duel_test_mana(owner, 0), 0); EXPECT_EQ(duel_test_stack_size(), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}

TEST(ExileZoneActions, LiveGrantKeepsCostsCancellationAndExpiry) {
  for (int owner : {0, 1}) {
    ASSERT_NO_FATAL_FAILURE(resolve_impulse_with_real_exile(owner));
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 2, 1));
    duel_test_set_mana(owner, 0, 1); duel_test_set_mana(owner, 3, 1); duel_test_refresh();
    ASSERT_TRUE(manalinkeh_zone_action_available(owner, 2, 1));
    duel_host_present_ai_dialogs(1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 1, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x20001), 1);
    EXPECT_TRUE(manalinkeh_zone_action_available(owner, 2, 1));
    EXPECT_EQ(duel_test_mana(owner, 0), 1); EXPECT_EQ(duel_test_mana(owner, 3), 1);
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x20001), 1);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_BATTLEFIELD, 0), 106);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 3);
    EXPECT_EQ(duel_test_mana(owner, 0), 0); EXPECT_EQ(duel_test_mana(owner, 3), 0);
    ASSERT_TRUE(manalinkeh_zone_action_available(owner, 2, 1)); // Forest is now at index 1.
    duel_test_cleanup();
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 2, 1));
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}


TEST(ExileZoneActions, ForeignExileRequiresTheActorsOwnLiveGrant) {
  for (int owner : {0, 1}) {
    duel_test_reset(9032); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1);
    duel_test_prepare_fixture();
    auto provider = duel_test_add(owner, DUEL_ZONE_BATTLEFIELD, 91, 0);
    auto source = duel_test_add(1-owner, DUEL_ZONE_EXILE, 106, 0);
    EXPECT_FALSE(manalinkeh_zone_action_available(owner, 3, source.card));
    // Install the production permission effect as fixture state: free, until end of turn.
    ASSERT_GE(manalinkeh_create_may_play_card_from_exile_effect(owner, provider.card, 1-owner, 106, 9), 0);
    ASSERT_TRUE(manalinkeh_zone_action_available(owner, 3, source.card));
    EXPECT_FALSE(manalinkeh_zone_action_available(1-owner, 2, source.card));
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x20000 + 500 + source.card), 1);
    EXPECT_EQ(duel_test_zone_count(1-owner, DUEL_ZONE_EXILE), 0);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 2);
    EXPECT_EQ(duel_test_zone_csvid(owner, DUEL_ZONE_BATTLEFIELD, 1), 106);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}

TEST(ExileZoneActions, TorrentElementalUsesItsReturnAbility) {
  for (int owner : {0, 1}) {
    duel_test_reset(9033); duel_test_set_turn(owner, 0); duel_host_present_ai_dialogs(1);
    duel_test_prepare_fixture();
    auto source = duel_test_add(owner, DUEL_ZONE_EXILE, 14645, 0);
    duel_test_set_mana(owner, 0, 3); duel_test_set_mana(owner, 1, 2);
    ASSERT_TRUE(manalinkeh_zone_action_available(owner, 2, source.card));
    duel_test_decision(DUEL_CHOICE_DIALOG, owner, 0, -1);
    ASSERT_EQ(duel_handle_zone_action_selection(owner, 0x20000 + source.card), 1);
    ASSERT_EQ(duel_test_zone_count(owner, DUEL_ZONE_BATTLEFIELD), 1);
    auto returned = duel_test_permanent_at(owner, 0);
    EXPECT_EQ(duel_test_inspect(returned).csvid, 14645); EXPECT_TRUE(duel_test_inspect(returned).tapped);
    EXPECT_EQ(duel_test_zone_count(owner, DUEL_ZONE_EXILE), 0);
    EXPECT_EQ(duel_test_mana(owner, 0), 0); EXPECT_EQ(duel_test_mana(owner, 1), 0);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}


TEST(ZoneActionPresentation, RealCardCancelLastAndPromptSurviveTheDialog) {
  struct Receipt { int calls = 0, source = -1, cancel; std::string prompt; };
  for (int zone : {0, 1, 2}) {
    duel_test_reset(9034); duel_test_set_turn(0, 0); duel_test_prepare_fixture();
    int id = zone == 0 ? 4050 : zone == 1 ? 5800 : 12426;
    auto source = duel_test_add(0, zone == 0 ? DUEL_ZONE_HAND : zone == 1 ? DUEL_ZONE_GRAVEYARD : DUEL_ZONE_EXILE, id, 0);
    duel_test_set_mana(0, 0, 2); duel_test_set_mana(0, 2, 2);
    Receipt receipt; receipt.cancel = zone == 0 ? 2 : 1;
    DuelHost host = {&receipt, [](void* context, const DuelChoiceRequest* request, DuelChoiceAnswer* answer) -> int {
      if (request->kind != DUEL_CHOICE_DIALOG) return 0;
      auto& r = *static_cast<Receipt*>(context);
      ++r.calls; r.source = request->source_csvid; r.prompt = request->prompt;
      // Native do_dialog and mana payment reuse this scratch buffer.
      std::strcpy(g_ui_message_buffer, "|B|U|G|R|W");
      answer->value = r.cancel; answer->card = -1;
      return 1;
    }, nullptr, nullptr};
    duel_host_install(&host, 9034, 100000);
    const char* original = "Cast spells, play a land, or activate abilities.";
    std::strcpy(g_ui_message_buffer, original);
    int selected = source.card + (zone == 1 ? 0x10000 : zone == 2 ? 0x20000 : 0);
    EXPECT_EQ(duel_handle_zone_action_selection(0, selected), 1);
    EXPECT_EQ(receipt.calls, 1); EXPECT_EQ(receipt.source, id);
    EXPECT_EQ(receipt.prompt.substr(receipt.prompt.size() - 8), " Cancel\n");
    EXPECT_EQ(receipt.prompt.find("Cancel"), receipt.prompt.rfind("Cancel"));
    if (zone == 0) EXPECT_EQ(receipt.prompt, " Cast\n Cycle\n Cancel\n");
    if (zone == 1) EXPECT_EQ(receipt.prompt, " Flashback Deep Analysis\n Cancel\n");
    EXPECT_STREQ(g_ui_message_buffer, original);
    EXPECT_EQ(duel_test_zone_count(0, DUEL_ZONE_HAND), zone == 0 ? 1 : 0);
    EXPECT_EQ(duel_test_stack_size(), 0); duel_test_check_invariants();
  }
  duel_test_reset(9034); // Restore the ordinary scripted input host.
}


TEST(DebugMana, AddsEveryPrintedColorAndKeepsExistingMana) {
  struct Cost { int id; int mana[6]; };
  const Cost costs[] = {
    {1357, {0, 0, 1, 1, 0, 1}},  // Rhox War Monk: GWU.
    {1503, {0, 3, 2, 0, 2, 0}},  // Cruel Ultimatum: UUBBBRR.
    {10408, {1, 1, 0, 0, 0, 0}}  // Doom Blade: 1B.
  };
  for (int owner : {0, 1}) for (const auto& cost : costs) {
    SCOPED_TRACE(testing::Message() << "owner=" << owner << " card=" << cost.id);
    duel_test_reset(9040); duel_test_set_turn(owner, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, cost.id, 0);
    duel_test_prepare_fixture(); duel_test_set_mana(owner, 4, 2);
    duel_debug_add_mana_for_card(owner, source.card);
    for (int color = 0; color < 6; ++color)
      EXPECT_EQ(duel_test_mana(owner, color), cost.mana[color] + (color == 4 ? 2 : 0));
    duel_test_check_invariants();
  }
}

TEST(DebugMana, MulticolorCreatureCanActuallyBeCastWithTheAddedMana) {
  for (int owner : {0, 1}) {
    duel_test_reset(9041); duel_test_set_turn(owner, 0);
    auto source = duel_test_add(owner, DUEL_ZONE_HAND, 1357, 0);
    duel_test_prepare_fixture();
    duel_debug_add_mana_for_card(owner, source.card);
    ASSERT_TRUE(duel_test_cast(source));
    for (int color = 0; color < 6; ++color) EXPECT_EQ(duel_test_mana(owner, color), 0);
    duel_test_resolve(); EXPECT_TRUE(duel_test_inspect(source).in_play);
    EXPECT_EQ(duel_test_stack_size(), 0); duel_test_check_invariants();
  }
}

namespace {
struct WishCollectionGuard {
  int entries[500], mode = g_duel_mode_flags, creature = g_duel_creature_type;
  WishCollectionGuard() { std::copy(deck, deck + 500, entries); }
  ~WishCollectionGuard() {
    std::copy(entries, entries + 500, deck);
    g_duel_mode_flags = mode; g_duel_creature_type = creature;
  }
};
}

TEST(WishCollection, CampaignUsesSpareCopiesAndSnapshotsRestoreAvailability) {
  duel_test_reset(9042); duel_test_set_turn(0, 0);
  WishCollectionGuard collection;
  auto wish = duel_test_add(0, DUEL_ZONE_HAND, 5929, 0);
  duel_test_prepare_fixture();
  g_duel_mode_flags = 1; g_duel_creature_type = 0;
  std::fill(deck, deck + 500, -1);
  int bears = manalinkeh_get_internal_card_id_from_csv_id(106);
  int bolt = manalinkeh_get_internal_card_id_from_csv_id(188);
  ASSERT_GE(bears, 0); ASSERT_GE(bolt, 0);
  deck[0] = bears | 0x80000; deck[1] = bolt | 0x10000;
  EXPECT_EQ(manalinkeh_wish_collection_slot(bolt), -1);
  EXPECT_EQ(manalinkeh_wish_collection_slot(bears), 0);
  duel_debug_add_mana_for_card(0, wish.card);
  duel_test_decision(DUEL_CHOICE_CARD_NAME, 0, 106, -1);
  auto saved = std::unique_ptr<DuelTestSnapshot, decltype(&duel_test_free_snapshot)>(duel_test_capture(), duel_test_free_snapshot);
  for (int replay = 0; replay < 2; ++replay) {
    if (replay) duel_test_restore(saved.get());
    EXPECT_EQ(manalinkeh_wish_collection_slot(bears), 0);
    ASSERT_TRUE(duel_test_cast(wish)); duel_test_resolve();
    EXPECT_EQ(duel_test_life(0), 10);
    EXPECT_EQ(duel_test_zone_count(0, DUEL_ZONE_HAND), 1);
    EXPECT_EQ(duel_test_zone_csvid(0, DUEL_ZONE_HAND, 0), 106);
    EXPECT_EQ(manalinkeh_wish_collection_slot(bears), -1);
    duel_test_ai_roundtrip();
    EXPECT_EQ(manalinkeh_wish_collection_slot(bears), -1);
    EXPECT_EQ(deck[0], bears | 0x80000);
    EXPECT_EQ(deck[1], bolt | 0x10000);
    EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
  }
}

TEST(WishCollection, StandaloneWishRetainsTheFullImplementedPool) {
  duel_test_reset(9043); duel_test_set_turn(0, 0);
  WishCollectionGuard collection;
  auto wish = duel_test_add(0, DUEL_ZONE_HAND, 5929, 0);
  duel_test_prepare_fixture();
  g_duel_mode_flags = 1; g_duel_creature_type = -1;
  std::fill(deck, deck + 500, -1);
  duel_debug_add_mana_for_card(0, wish.card);
  duel_test_decision(DUEL_CHOICE_CARD_NAME, 0, 188, -1);
  ASSERT_TRUE(duel_test_cast(wish)); duel_test_resolve();
  ASSERT_EQ(duel_test_zone_count(0, DUEL_ZONE_HAND), 1);
  EXPECT_EQ(duel_test_zone_csvid(0, DUEL_ZONE_HAND, 0), 188);
  EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
}

TEST(WishCollection, DuplicateCopiesAreConsumedSeparatelyAndEmptyPoolCanBeCancelled) {
  duel_test_reset(9044); duel_test_set_turn(0, 0);
  WishCollectionGuard collection;
  DuelTestRef wishes[3];
  for (auto& wish : wishes) wish = duel_test_add(0, DUEL_ZONE_HAND, 5929, 0);
  duel_test_prepare_fixture();
  g_duel_mode_flags = 1; g_duel_creature_type = 0;
  std::fill(deck, deck + 500, -1);
  int bears = manalinkeh_get_internal_card_id_from_csv_id(106);
  deck[0] = deck[1] = bears | 0x80000;
  for (int i = 0; i < 3; ++i) {
    duel_debug_add_mana_for_card(0, wishes[i].card);
    duel_test_decision(DUEL_CHOICE_CARD_NAME, 0, i < 2 ? 106 : -1, -1);
    ASSERT_TRUE(duel_test_cast(wishes[i])); duel_test_resolve();
    EXPECT_EQ(manalinkeh_wish_collection_slot(bears), i == 0 ? 1 : -1);
  }
  EXPECT_EQ(duel_test_zone_count(0, DUEL_ZONE_HAND), 2);
  EXPECT_EQ(duel_test_life(0), 2);
  EXPECT_EQ(deck[0], bears | 0x80000); EXPECT_EQ(deck[1], bears | 0x80000);
  EXPECT_EQ(duel_test_finish_choice_plan(), 0); duel_test_check_invariants();
}

TEST(MulliganPresentation, StatusUsesExplicitArgumentsAndBoundsTheMessage) {
  char text[200];
  format_duel_mulligan_status(text, sizeof(text), "Saltrem Tor", 0);
  EXPECT_STREQ(text, "Saltrem Tor keeps their opening hand");
  EXPECT_EQ(std::string(text).find("(null)"), std::string::npos);
  for (int reason : {1, 2, 3}) {
    format_duel_mulligan_status(text, sizeof(text), "Opponent %s", reason);
    EXPECT_EQ(std::string(text).find("Opponent %s"), 0);
    EXPECT_NE(std::string(text).find("mulligan"), std::string::npos);
  }
  struct { char text[8]; char guard[8]; } bounded;
  std::memset(&bounded, 'X', sizeof(bounded));
  format_duel_mulligan_status(bounded.text, sizeof(bounded.text), "A very long opponent name", 0);
  EXPECT_EQ(bounded.text[7], '\0');
  EXPECT_EQ(std::string(bounded.guard, sizeof(bounded.guard)), "XXXXXXXX");
}

extern "C" void produce_nonspell_mana(int player, int amount);
extern "C" int g_nonspell_mana[2];
static void empty_mana_pools() { for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0); }

TEST(SpellRestrictedMana, CannotPayForSpellsButPaysAbilities) {
  for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);empty_mana_pools();
    auto engine=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,492,DUEL_STATE_UNTAPPED); // Dragon Engine, {2}: +1/+0.
    auto stone=duel_test_add(owner,DUEL_ZONE_HAND,3009,0); // Mind Stone, {2}.
    duel_test_prepare_fixture();
    produce_nonspell_mana(owner,2);
    EXPECT_FALSE(duel_test_cast(stone));
    EXPECT_TRUE(duel_test_inspect(stone).in_hand);
    EXPECT_EQ(duel_test_mana(owner,0),2);EXPECT_EQ(g_nonspell_mana[owner],2);
    ASSERT_TRUE(duel_test_can_activate(engine));
    ASSERT_TRUE(duel_test_activate(engine));duel_test_resolve();duel_test_refresh();
    EXPECT_EQ(duel_test_inspect(engine).power,2);
    EXPECT_EQ(duel_test_mana(owner,0),0);EXPECT_EQ(g_nonspell_mana[owner],0);
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
  }
}
TEST(SpellRestrictedMana, OtherManaStillPaysForSpellsAndTheRestStaysRestricted) {
  for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);empty_mana_pools();
    auto stone=duel_test_add(owner,DUEL_ZONE_HAND,3009,0);
    auto second=duel_test_add(owner,DUEL_ZONE_HAND,3009,0);
    duel_test_prepare_fixture();
    duel_test_set_mana(owner,0,2);produce_nonspell_mana(owner,2);
    ASSERT_TRUE(duel_test_cast(stone));duel_test_resolve();
    EXPECT_TRUE(duel_test_inspect(stone).in_play);
    EXPECT_EQ(duel_test_mana(owner,0),2);EXPECT_EQ(g_nonspell_mana[owner],2);
    EXPECT_FALSE(duel_test_cast(second));
    EXPECT_EQ(duel_test_mana(owner,0),2);EXPECT_EQ(g_nonspell_mana[owner],2);
    duel_test_ai_roundtrip();EXPECT_EQ(g_nonspell_mana[owner],2);
  }
}
TEST(Fatigue, EachCopySkipsItsOwnDrawStep) {
  for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner);
    const int victim=1-owner;
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);empty_mana_pools();
    auto first=duel_test_add(owner,DUEL_ZONE_HAND,4124,0);
    auto second=duel_test_add(owner,DUEL_ZONE_HAND,4124,0);
    for(int i=0;i<6;++i)for(int p:{0,1})duel_test_add(p,DUEL_ZONE_LIBRARY,0,0);
    duel_test_prepare_fixture();
    for(auto spell:{first,second}) {
      duel_test_set_mana(owner,0,1);duel_test_set_mana(owner,2,1);
      duel_test_decision(DUEL_CHOICE_TARGET,owner,victim,-1);
      ASSERT_TRUE(duel_test_cast(spell));duel_test_resolve();
    }
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
    const int expected[3]={0,0,1};
    for(int turn=0;turn<3;++turn) {
      duel_test_advance_turn();
      ASSERT_TRUE(duel_test_untap_step(victim));ASSERT_TRUE(duel_test_upkeep_step(victim));
      const int before=duel_test_zone_count(victim,DUEL_ZONE_HAND);
      ASSERT_TRUE(duel_test_draw_step(victim));
      EXPECT_EQ(duel_test_zone_count(victim,DUEL_ZONE_HAND)-before,expected[turn])<<"draw step "<<turn;
      duel_test_advance_turn();
    }
  }
}
TEST(ThranTurbine, TriggersInItsControllersUpkeep) {
  for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(1-owner,0);empty_mana_pools();
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,3926,DUEL_STATE_UNTAPPED);
    duel_test_prepare_fixture();
    duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(owner));
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,0,-1);
    ASSERT_TRUE(duel_test_upkeep_step(owner));
    EXPECT_EQ(duel_test_finish_choice_plan(),0); // The offer was made and answered.
    EXPECT_EQ(duel_test_mana(owner,0),0); // Unused mana drains with the step.
  }
}
TEST(ThranTurbine, AddsUpToTwoManaThatSpellsCannotUse) {
  for(int owner:{0,1})for(int choice:{0,1,2}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" choice="<<choice);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(owner,0);empty_mana_pools();
    auto turbine=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,3926,DUEL_STATE_UNTAPPED);
    auto stone=duel_test_add(owner,DUEL_ZONE_HAND,3009,0);
    duel_test_prepare_fixture();
    duel_test_decision(DUEL_CHOICE_DIALOG,owner,choice,-1);
    manalinkeh_dispatch_event_to_single_card(turbine.player,turbine.card,0xa00,1-owner,-1); // EVENT_UPKEEP_TRIGGER_ABILITY.
    EXPECT_EQ(duel_test_finish_choice_plan(),0);
    EXPECT_EQ(duel_test_mana(owner,0),2-choice);
    EXPECT_EQ(g_nonspell_mana[owner],2-choice);
    EXPECT_FALSE(duel_test_cast(stone));
    EXPECT_EQ(duel_test_mana(owner,0),2-choice);
  }
}

TEST(PandorasBox, DoesNothingWhenNoLibraryHoldsANonartifactCreature) {
  for(int owner:{0,1})for(unsigned seed=1;seed<=8;++seed) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner<<" seed="<<seed);
    Refs refs;load_fixture(refs,"empty_main",seed);duel_test_set_turn(owner,0);
    auto box=duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,863,DUEL_STATE_UNTAPPED);
    for(int p:{0,1})duel_test_add(p,DUEL_ZONE_LIBRARY,3009,0); // Mind Stone: no creatures anywhere.
    duel_test_prepare_fixture();
    duel_test_set_mana(owner,0,3);
    const int before[2]={duel_test_zone_count(0,DUEL_ZONE_BATTLEFIELD),duel_test_zone_count(1,DUEL_ZONE_BATTLEFIELD)};
    ASSERT_TRUE(duel_test_activate(box));duel_test_resolve();duel_test_refresh();
    EXPECT_TRUE(duel_test_inspect(box).in_play);
    for(int p:{0,1})EXPECT_EQ(duel_test_zone_count(p,DUEL_ZONE_BATTLEFIELD),before[p]);
  }
}
TEST(PowerStruggle, ExchangesTheOnlyEligiblePermanent) {
  for(int owner:{0,1}) {
    SCOPED_TRACE(::testing::Message()<<"owner="<<owner);
    Refs refs;load_fixture(refs,"empty_main",123);duel_test_set_turn(1-owner,0);
    for(int p:{0,1})for(int color=0;color<6;++color)duel_test_set_mana(p,color,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,867,0);
    duel_test_add(owner,DUEL_ZONE_BATTLEFIELD,492,DUEL_STATE_UNTAPPED); // Dragon Engine.
    duel_test_add(1-owner,DUEL_ZONE_BATTLEFIELD,3009,DUEL_STATE_UNTAPPED); // Mind Stone.
    for(int p:{0,1})duel_test_add(p,DUEL_ZONE_LIBRARY,0,0);
    duel_test_prepare_fixture();
    duel_test_advance_turn();
    ASSERT_TRUE(duel_test_untap_step(owner));
    ASSERT_TRUE(duel_test_upkeep_step(owner));duel_test_resolve();duel_test_refresh();
    auto controls=[](int player,int csvid) {
      for(int index=0;index<duel_test_zone_count(player,DUEL_ZONE_BATTLEFIELD);++index)
        if(duel_test_inspect(duel_test_permanent_at(player,index)).csvid==csvid)return true;
      return false;
    };
    EXPECT_TRUE(controls(owner,3009));
    EXPECT_TRUE(controls(1-owner,492));
  }
}
