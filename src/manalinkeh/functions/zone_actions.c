#include "manalink.h"
#include "../zone_actions.h"
#include "magic/src/duel_host.h"

extern int hack_allow_sorcery_if_rules_engine_is_only_effect;
int effect_may_play_card_from_exile(int player, int card, event_t event);
unsigned int refresh_duel_display_cache(void);

/* Use an ordinary card instance for presentation, as DLG_FULLCARD_ID does.
 * An activation legacy has different naming and full-card drawing rules. */
static int zone_action_dialog(int player, int iid, const char* options, int cancel_choice)
{
  int preview = add_card_to_hand(player, iid);
  if (preview < 0) return cancel_choice;
  get_card_instance(player, preview)->state |= STATE_INVISIBLE;
  --hand_count[player];
  if (!duel_host_is_headless()) refresh_duel_display_cache();
  int choice = do_dialog(player, player, preview, -1, -1, options, 0);
  obliterate_card_and_recycle(player, preview);
  return choice;
}

static int exile_card_iid(int player, int zone, int index)
{
  int owner = zone == 2 ? player : 1 - player;
  return index >= 0 && index < count_rfg(owner) ? rfg_ptr[owner][index] : -1;
}

/* Existing permission effects own their costs, duration and casting policy.
 * Face-down cards are deliberately excluded from the public exile list. */
static int exile_permission_available(int player, int card, int owner, int csvid)
{
  card_instance_t* instance = get_card_instance(player, card);
  return in_play(player, card) && instance->info_slot_fn == effect_may_play_card_from_exile
    && instance->targets[0].player == owner && instance->targets[0].card == csvid
    && !(instance->targets[1].player & MPCFE_FACE_DOWN)
    && call_card_function(player, card, EVENT_CAN_ACTIVATE);
}

static int exile_matches(int player, int zone, int index, int csvid)
{
  return zone == -1 || (zone == 2 && exile_card_iid(player, zone, index) >= 0
    && cards_data[exile_card_iid(player, zone, index)].id == csvid);
}

/* -1 selects the intrinsic action, -2 cancels, other values are live permission
 * effects. Selecting a grant never broadens that grant's legal targets. */
static int choose_exile_action(int player, int zone, int index)
{
  int iid = exile_card_iid(player, zone, index);
  int owner = zone == 2 ? player : 1 - player;
  int csvid = cards_data[iid].id;
  char prompt[16384];
  int options[152], count = 0;
  int pos = scnprintf(prompt, sizeof(prompt), "");
  if (zone == 2 && zone_actions(player, 0, EVENT_CAN_ACTIVATE, zone, index))
  {
    pos += scnprintf(prompt + pos, sizeof(prompt) - pos, " %s %s\n",
      csvid == CARD_ID_TORRENT_ELEMENTAL ? "Return" : "Cast", cards_ptr[csvid]->name);
    options[count++] = -1;
  }
  for (int card = 0; card < active_cards_count[player] && count < 152; ++card)
    if (exile_permission_available(player, card, owner, csvid))
    {
      card_instance_t* permission = get_card_instance(player, card);
      int picture = permission->display_pic_csv_id;
      const char* provider = picture >= 0 && cards_ptr[picture] ? cards_ptr[picture]->name : "exile permission";
      pos += scnprintf(prompt + pos, sizeof(prompt) - pos, " Play %s via %s\n", cards_ptr[csvid]->name, provider);
      options[count++] = card;
    }
  scnprintf(prompt + pos, sizeof(prompt) - pos, " Cancel\n");
  int choice = zone_action_dialog(player, iid, prompt, count);
  return choice >= 0 && choice < count ? options[choice] : -2;
}

static int hand_action_available(int player, int card)
{
  if (!in_hand(player, card) || (player_bits[player] & PB_HAND_ABILITIES_DISABLED)) return 0;
  card_instance_t* hand = get_card_instance(player, card);
  card_data_t* data = &cards_data[hand->internal_card_id];
  int category = data->cc[2];
  int special = data->id == CARD_ID_MARSHALING_CRY || data->id == CARD_ID_SILENT_BLADE_ONI
    || data->id == CARD_ID_VISCERA_DRAGGER || data->id == CARD_ID_DRAGON_WINGS;
  if (category == 16 && !(current_turn == player && current_phase == PHASE_UPKEEP
      && count_upkeeps(player) && hand->info_slot == 0)) return 0;
  if (!(special || category == 4 || category == 16 || category == 23
      || (has_subtype(player, card, SUBTYPE_SLIVER) && check_battlefield_for_id(ANYBODY, CARD_ID_HOMING_SLIVER)))) return 0;
  return call_card_function(player, card, EVENT_CAN_ACTIVATE_FROM_HAND);
}

const char* manalinkeh_hand_action_label(int player, int card)
{
  int category = get_card_data(player, card)->cc[2];
  const char* text = cards_ptr[get_id(player, card)]->rules_text;
  if (category == 16) return "Forecast";
  if (text && (strstr(text, "ycling") || strstr(text, "ycle"))) return "Cycle";
  if (text && strstr(text, "ransmute")) return "Transmute";
  if (text && strstr(text, "injutsu")) return "Ninjutsu";
  if (text && strstr(text, "loodrush")) return "Bloodrush";
  if (text && strstr(text, "hannel")) return "Channel";
  if (text && strstr(text, "einforce")) return "Reinforce";
  return "Activate from hand";
}

static int selected_zone_action(int player, int card, event_t event)
{
  card_instance_t* instance = get_card_instance(player, card);
  if (event == EVENT_CAN_ACTIVATE || event == EVENT_ACTIVATE || event == EVENT_RESOLVE_ACTIVATION)
    return zone_actions(player, card, event, instance->targets[18].player, instance->targets[18].card);
  return 0;
}

int manalinkeh_is_zone_action(int player, int card)
{
  return player >= 0 && player < 2 && card >= 0 && card < active_cards_count[player]
    && get_card_instance(player, card)->info_slot_fn == selected_zone_action;
}

int manalinkeh_prepare_zone_action(int player, int zone, int index)
{
  if (!manalinkeh_zone_action_available(player, zone, index)) return -1;
  if (zone >= 2)
  {
    int permission = choose_exile_action(player, zone, index);
    if (permission == -2) return -1;
    if (permission >= 0) return permission;
  }
  int iid = zone == 0 ? get_card_instance(player, index)->internal_card_id
    : zone == 1 ? get_grave(player)[index] : exile_card_iid(player, zone, index);
  int proxy = create_legacy_activate_from_iid(player, iid, selected_zone_action, -1, -1);
  if (proxy < 0) return -1;
  card_instance_t* instance = get_card_instance(player, proxy);
  instance->state |= STATE_INVISIBLE;
  instance->targets[18].player = zone;
  instance->targets[18].card = index;
  return proxy;
}

void manalinkeh_release_zone_action(int player, int card)
{
  if (manalinkeh_is_zone_action(player, card)) obliterate_card_and_recycle(player, card);
}

int manalinkeh_zone_action_available(int player, int zone, int index)
{
  if (player < 0 || player > 1 || index < 0 || zone < 0 || zone > 3) return 0;
  if (zone == 0 && index >= active_cards_count[player]) return 0;
  if (zone == 1 && index >= count_graveyard(player)) return 0;
  if (zone >= 2)
  {
    int iid = exile_card_iid(player, zone, index);
    if (iid < 0) return 0;
    int owner = zone == 2 ? player : 1 - player;
    for (int card = 0; card < active_cards_count[player]; ++card)
      if (exile_permission_available(player, card, owner, cards_data[iid].id)) return 1;
  }
  /* CAN_ACTIVATE does not use the dispatcher's card instance. Avoid creating
   * a legacy here: its artwork selection can consume the game's RNG. */
  return zone_actions(player, 0, EVENT_CAN_ACTIVATE, zone, index);
}

int manalinkeh_has_zone_actions(int player)
{
  if (zone_actions(player, 0, EVENT_CAN_ACTIVATE, 0, -1)
      || zone_actions(player, 0, EVENT_CAN_ACTIVATE, 1, -1)) return 1;
  for (int zone = 2; zone <= 3; ++zone)
    for (int i = 0; i < count_rfg(zone == 2 ? player : 1 - player); ++i)
      if (manalinkeh_zone_action_available(player, zone, i)) return 1;
  return 0;
}

void manalinkeh_zone_actions_cleanup(void)
{
  for (int player = 0; player < 2; ++player)
    for (int card = 0; card < active_cards_count[player]; ++card)
      if (in_hand(player, card) && get_card_data(player, card)->cc[2] == 16)
        get_card_instance(player, card)->info_slot = 0;
}

static int has_native_graveyard_action(const card_data_t* card_d)
{
  return (card_d->cc[2] == 9 || card_d->id == CARD_ID_HOGAAK_ARISEN_NECROPOLIS ||
          card_d->id == CARD_ID_GRYFFS_BOON || card_d->id == CARD_ID_VINEWEFT ||
          card_d->id == CARD_ID_MARSHALING_CRY || card_d->id == CARD_ID_SKARRGAN_FIREBIRD ||
          card_d->cc[2] == 10 || card_d->id == CARD_ID_VISCERA_DRAGGER ||
          card_d->id == CARD_ID_HAAKON_STROMGALD_SCOURGE ||
          card_d->id == CARD_ID_UNDEAD_GLADIATOR || card_d->cc[2] == 27 ||
          card_d->id == CARD_ID_DIHADAS_PLOY || card_d->cc[2] == 17 || card_d->cc[2] == 21 ||
          (card_d->cc[2] >= 23 && card_d->cc[2] <= 25));
}

static int sedris_available(int player)
{
  return check_battlefield_for_id(player, CARD_ID_SEDRIS_THE_TRAITOR_KING)
         && unearth(player, EVENT_GRAVEYARD_ABILITY, MANACOST_XB(2, 1));
}

static int graveyard_modes(int player, int iid, int sedris)
{
  card_data_t* data = &cards_data[iid];
  int modes = sedris && (data->type & TYPE_CREATURE) ? GA_UNEARTH : 0;
  if (!has_native_graveyard_action(data))
    return modes;
  int fake = add_card_to_hand(player, iid);
  if (fake < 0)
    return modes;
  add_state(player, fake, STATE_INVISIBLE);
  --hand_count[player];
  int result = data->code_pointer(player, fake, EVENT_GRAVEYARD_ABILITY);
  type_t type = get_type_with_iid(player, fake, iid);
  obliterate_card_and_recycle(player, fake);
  if ((result & (GA_PLAYABLE_FROM_GRAVE | GA_ESCAPE))
      && grafdiggers_cages(ANYBODY, type, TUTOR_FROM_GRAVE))
    return modes;
  return modes | result;
}

int manalinkeh_graveyard_action_modes(int player, int index)
{
  if (index < 0 || index >= count_graveyard(player) || (player_bits[player] & PB_GY_ABILITIES_DISABLED))
    return 0;
  int saved = land_can_be_played & LCBP_ACTIVATING_FROM_HAND;
  land_can_be_played |= LCBP_ACTIVATING_FROM_HAND;
  int modes = graveyard_modes(player, get_grave(player)[index], sedris_available(player));
  land_can_be_played = (land_can_be_played & ~LCBP_ACTIVATING_FROM_HAND) | saved;
  return modes;
}

/* Shared payment and resolution for hand, graveyard and legacy exile actions.
 * zone -1 retains the old all-cards menu for existing callers and AI. */
int zone_actions(int player, int card, event_t event, int zone, int selected_index)
{
  if (zone == -1 && IS_AI(player) && !get_setting(SETTING_AI_USES_RULES_ENGINE))
    return 0;
  card_instance_t *instance = get_card_instance(player, card);
  int saved_hand_flag = land_can_be_played & LCBP_ACTIVATING_FROM_HAND;
  int saved_timing_proxy = hack_allow_sorcery_if_rules_engine_is_only_effect;
  int i;
  if (event == EVENT_CAN_ACTIVATE)
  {
    land_can_be_played |= LCBP_ACTIVATING_FROM_HAND;
    int available = 0;
    if ((zone == -1 || zone == 0) && hand_count[player] > 0 && !(player_bits[player] & PB_HAND_ABILITIES_DISABLED))
    {
      for (i = 0; i < active_cards_count[player]; ++i)
      {
        if (zone == 0 && selected_index >= 0 && i != selected_index) continue;
        card_instance_t *hand = get_card_instance(player, i);
        if ((hand->state & (STATE_INVISIBLE | STATE_IN_PLAY)) || hand->internal_card_id < 0)
          continue;
        int result = hand_action_available(player, i);
        if (result)
        {
          available = result;
          if (result == 99)
            goto can_return;
        }
      }
      if (available)
        goto can_return;
    }
    const int *graveyard = get_grave(player);
    if ((zone == -1 || zone == 1) && graveyard[0] != -1 && !(player_bits[player] & PB_GY_ABILITIES_DISABLED))
    {
      int sedris = sedris_available(player);
      int count = count_graveyard(player);
      for (i = 0; i < count; ++i)
      {
        if (zone == 1 && selected_index >= 0 && i != selected_index) continue;
        int modes = graveyard_modes(player, graveyard[i], sedris);
        if (modes & GA_INTERRUPT_ABILITY)
        {
          available = 99;
          goto can_return;
        }
        if (modes)
          available = modes;
      }
      if (available)
        goto can_return;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_TORRENT_ELEMENTAL) && check_rfg(player, CARD_ID_TORRENT_ELEMENTAL) && can_sorcery_be_played(player, event) &&
        has_mana_hybrid(player, 2, COLOR_BLACK, COLOR_GREEN, 3))
    {
      available = 1;
      goto can_return;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_ETERNAL_SCOURGE) && check_rfg(player, CARD_ID_ETERNAL_SCOURGE) &&
        can_legally_play_csvid_now(player, CARD_ID_ETERNAL_SCOURGE, event) &&
        has_mana_to_cast_id(player, event, CARD_ID_ETERNAL_SCOURGE))
    {
      available = 1;
      goto can_return;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_SQUEE_THE_IMMORTAL) && check_rfg(player, CARD_ID_SQUEE_THE_IMMORTAL) &&
        can_legally_play_csvid_now(player, CARD_ID_SQUEE_THE_IMMORTAL, event) &&
        has_mana_to_cast_id(player, event, CARD_ID_SQUEE_THE_IMMORTAL))
    {
      available = 1;
      goto can_return;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_MISTHOLLOW_GRIFFIN) && check_rfg(player, CARD_ID_MISTHOLLOW_GRIFFIN) &&
        can_legally_play_csvid_now(player, CARD_ID_MISTHOLLOW_GRIFFIN, event) &&
        has_mana_to_cast_id(player, event, CARD_ID_MISTHOLLOW_GRIFFIN))
      available = 1;
  can_return:
    land_can_be_played = (land_can_be_played & ~LCBP_ACTIVATING_FROM_HAND) | saved_hand_flag;
    return available;
  }
  if (event == EVENT_ACTIVATE)
  {
    land_can_be_played |= LCBP_ACTIVATING_FROM_HAND;
    hack_allow_sorcery_if_rules_engine_is_only_effect = 1;
    unsigned int cb = 3000;
    char buffer[cb];
    // Reserve space for up to four exile options and one complete graveyard entry.
    enum { MAX_OPTIONS = 100, EXILE_OPTIONS = 4, MODES_PER_CARD = 8 };
    int opts[MAX_OPTIONS][2];
    int sedris_choice[MAX_OPTIONS] = {0};
    int opts_count = 1;
    int pos = scnprintf(buffer, cb, "%s", zone == -1 ? " Cancel\n" : "");
    if ((zone == -1 || zone == 0) && !(player_bits[player] & PB_HAND_ABILITIES_DISABLED))
    {
      for (i = 0; i < active_cards_count[player] && opts_count < MAX_OPTIONS - EXILE_OPTIONS; i++)
      {
        if (zone == 0 && selected_index >= 0 && i != selected_index) continue;
        card_instance_t *hand_instance = get_card_instance(player, i);
        if (!(hand_instance->state & STATE_INVISIBLE) && !(hand_instance->state & STATE_IN_PLAY))
        {
          int id = hand_instance->internal_card_id;
          if (id > -1)
          {
            if (hand_action_available(player, i))
            {
              card_ptr_t *c = cards_ptr[get_id(player, i)];
              pos += scnprintf(buffer + pos, cb - pos, " Activate %s\n", c->name);
              opts[opts_count][0] = i;
              opts[opts_count][1] = GA_EXTRA_ACTIVATE_FROM_HAND;
              opts_count++;
            }
          }
        }
      }

      // also check for cards in the graveyard
    }
    const int *graveyard = get_grave(player);
    int creature_cage = grafdiggers_cages(ANYBODY, TYPE_CREATURE, TUTOR_FROM_GRAVE);
    int spell_cage = grafdiggers_cages(ANYBODY, TYPE_SPELL, TUTOR_FROM_GRAVE);
    if ((zone == -1 || zone == 1) && !(player_bits[player] & PB_GY_ABILITIES_DISABLED))
    {
      int sedris = sedris_available(player);
      int count = count_graveyard(player);
      for (i = 0; i < count && opts_count <= MAX_OPTIONS - EXILE_OPTIONS - MODES_PER_CARD; ++i)
      {
        if (zone == 1 && selected_index >= 0 && i != selected_index) continue;
        card_data_t *card_d = &cards_data[graveyard[i]];
        if (sedris && (card_d->type & TYPE_CREATURE))
        {
          pos += scnprintf(buffer + pos, cb - pos, " Unearth %s (Sedris)\n", cards_ptr[card_d->id]->name);
          sedris_choice[opts_count] = 1;
          opts[opts_count][0] = i;
          opts[opts_count++][1] = GA_UNEARTH;
        }
        if (!has_native_graveyard_action(card_d))
          continue;
        int fake = add_card_to_hand(player, graveyard[i]);
        if (fake < 0)
          continue;
        add_state(player, fake, STATE_INVISIBLE);
        --hand_count[player];
        int result = call_card_function(player, fake, EVENT_GRAVEYARD_ABILITY);
        if (result)
        {
          const char *name = cards_ptr[card_d->id]->name;
          if (card_d->type & (TYPE_CREATURE | TYPE_LAND))
          {
            if (!creature_cage || !(card_d->type & TYPE_CREATURE) || !(result & (GA_PLAYABLE_FROM_GRAVE | GA_ESCAPE)))
            {
              if (result & GA_PLAYABLE_FROM_GRAVE)
              {
                pos += scnprintf(buffer + pos, cb - pos, " Play %s\n", name);
                opts[opts_count][0] = i;
                opts[opts_count++][1] = result;
              }
              if (result & GA_UNEARTH)
              {
                pos += scnprintf(buffer + pos, cb - pos, " Unearth %s\n", name);
                opts[opts_count][0] = i;
                opts[opts_count++][1] = result;
              }
              if (result & GA_ESCAPE)
              {
                pos += scnprintf(buffer + pos, cb - pos, " Escape %s\n", name);
                opts[opts_count][0] = i;
                opts[opts_count++][1] = result;
              }
              if (result & GA_RETURN_TO_PLAY)
              {
                pos += scnprintf(buffer + pos, cb - pos, " Return %s to play\n", name);
                opts[opts_count][0] = i;
                opts[opts_count++][1] = result;
              }
            }
            if (result & GA_BASIC)
            {
              const char *fmt = result & GA_EMBALM                      ? " Embalm %s\n"
                                : result & GA_ETERNALIZE                ? " Eternalize %s\n"
                                : (result & GA_SCAVENGE) == GA_SCAVENGE ? " Scavenge %s\n"
                                                                        : " Activate %s\n";
              pos += scnprintf(buffer + pos, cb - pos, fmt, name);
              opts[opts_count][0] = i;
              opts[opts_count++][1] = result;
            }
            if (result & GA_RETURN_TO_HAND)
            {
              pos += scnprintf(buffer + pos, cb - pos, " Return %s to hand\n", name);
              opts[opts_count][0] = i;
              opts[opts_count++][1] = result;
            }
            if (result & GA_PUT_ON_TOP_OF_DECK)
            {
              pos += scnprintf(buffer + pos, cb - pos, " Put %s on top of deck\n", name);
              opts[opts_count][0] = i;
              opts[opts_count++][1] = result;
            }
          }
          else if (!spell_cage || !(card_d->type & TYPE_SPELL) || (result & GA_RETURN_TO_HAND))
          {
            const char *fmt = NULL;
            if (result & GA_RETURN_TO_HAND)
              fmt = " Return %s to hand\n";
            else if (card_d->cc[2] == 24)
              fmt = " Pay %s's Aftermath\n";
            else if (result & GA_ESCAPE)
              fmt = " Escape %s\n";
            else if (can_legally_play_iid(player, graveyard[i]))
            {
              if (card_d->cc[2] == 10)
                fmt = " Retrace %s\n";
              else if (card_d->cc[2] == 25 || card_d->id == CARD_ID_DIHADAS_PLOY)
                fmt = " Jump-start %s\n";
              else
                fmt = " Flashback %s\n";
            }
            if (fmt)
            {
              pos += scnprintf(buffer + pos, cb - pos, fmt, name);
              opts[opts_count][0] = i;
              opts[opts_count++][1] = result;
            }
          }
        }
        obliterate_card_and_recycle(player, fake);
      }
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_TORRENT_ELEMENTAL) && check_rfg(player, CARD_ID_TORRENT_ELEMENTAL) && can_sorcery_be_played(player, event) &&
        has_mana_hybrid(player, 2, COLOR_BLACK, COLOR_GREEN, 3))
    {
      pos += scnprintf(buffer + pos, cb - pos, " Return Torrent Elemental to play\n");
      opts[opts_count][0] = CARD_ID_TORRENT_ELEMENTAL;
      opts[opts_count++][1] = 0;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_ETERNAL_SCOURGE) && check_rfg(player, CARD_ID_ETERNAL_SCOURGE) &&
        can_legally_play_csvid_now(player, CARD_ID_ETERNAL_SCOURGE, event) &&
        has_mana_to_cast_id(player, event, CARD_ID_ETERNAL_SCOURGE))
    {
      pos += scnprintf(buffer + pos, cb - pos, " Cast Eternal Scourge\n");
      opts[opts_count][0] = CARD_ID_ETERNAL_SCOURGE;
      opts[opts_count][1] = 0;
      ++opts_count;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_SQUEE_THE_IMMORTAL) && check_rfg(player, CARD_ID_SQUEE_THE_IMMORTAL) &&
        can_legally_play_csvid_now(player, CARD_ID_SQUEE_THE_IMMORTAL, event) &&
        has_mana_to_cast_id(player, event, CARD_ID_SQUEE_THE_IMMORTAL))
    {
      pos += scnprintf(buffer + pos, cb - pos, " Cast Squee, the Immortal\n");
      opts[opts_count][0] = CARD_ID_SQUEE_THE_IMMORTAL;
      opts[opts_count][1] = 0;
      ++opts_count;
    }
    if (exile_matches(player, zone, selected_index, CARD_ID_MISTHOLLOW_GRIFFIN) && check_rfg(player, CARD_ID_MISTHOLLOW_GRIFFIN) &&
        can_legally_play_csvid_now(player, CARD_ID_MISTHOLLOW_GRIFFIN, event) &&
        has_mana_to_cast_id(player, event, CARD_ID_MISTHOLLOW_GRIFFIN))
    {
      pos += scnprintf(buffer + pos, cb - pos, " Cast Misthollow Griffin\n");
      opts[opts_count][0] = CARD_ID_MISTHOLLOW_GRIFFIN;
      opts[opts_count++][1] = 0;
    }

    instance->number_of_targets = 0;
    for (i = 0; i < 5; ++i)
      instance->targets[i].player = instance->targets[i].card = -1;
    int choice;
    if ((zone == 0 || zone == 2) && opts_count == 2)
      choice = 1;
    else if (zone == -1)
      choice = do_dialog(player, player, card, -1, -1, buffer, opts_count > 1 ? 1 : 0);
    else
    {
      scnprintf(buffer + pos, cb - pos, " Cancel\n");
      int iid = zone == 1 ? graveyard[selected_index]
        : get_card_instance(player, selected_index)->internal_card_id;
      int selected = zone_action_dialog(player, iid, buffer, opts_count - 1);
      choice = selected >= 0 && selected < opts_count - 1 ? selected + 1 : 0;
    }
    if (choice <= 0 || choice >= opts_count)
      goto activate_failed;
    int mode = opts[choice][1];
    int selected = opts[choice][0];
    if (mode == 0)
    {
      if (selected == CARD_ID_TORRENT_ELEMENTAL)
      {
        if (charge_mana_hybrid(player, card, 2, COLOR_BLACK, COLOR_GREEN, 3))
        {
          remove_card_from_rfg(player, selected);
          instance->targets[2].player = 0;
          instance->targets[2].card = selected;
        }
      }
      else if (charge_mana_from_id(player, -1, event, selected))
      {
        /* Casting is the action, not the resolution of a counterable dummy
         * activation. The casting helper removes exactly one exiled copy. */
        int added = play_card_in_exile_for_free(player, player, selected);
        if (added >= 0 && selected == CARD_ID_SQUEE_THE_IMMORTAL)
        {
          int commander = get_commander_id(player, 1);
          if (commander >= 0 && cards_data[commander].id == CARD_ID_SQUEE_THE_IMMORTAL)
            commander_enters_the_battlefield(player, locate_edh_card(player), player, added, 1);
        }
        cant_be_responded_to = 1;
      }
    }
    else if (mode == GA_EXTRA_ACTIVATE_FROM_HAND)
    {
      card_instance_t *hand = get_card_instance(player, selected);
      int iid = hand->internal_card_id;
      CardFunction fn = cards_data[iid].code_pointer;
      if (!fn(player, selected, EVENT_CAN_ACTIVATE_FROM_HAND))
        goto activate_failed;
      int result = fn(player, selected, EVENT_ACTIVATE_FROM_HAND);
      if (!result)
        goto activate_failed;
      if (result == 2){
        dispatch_xtrigger2(player, XTRIGGER_CYCLING, "A card was cycled.", 1, player, iid);
        activate_astral_slide();
      }
      if (cards_data[iid].cc[2] == 16)
        get_card_instance(player, selected)->info_slot = 1;
      hand->number_of_targets = 0;
      instance->targets[0] = hand->targets[0];
      instance->targets[2].player = GA_EXTRA_ACTIVATE_FROM_HAND;
      instance->targets[2].card = selected;
    }
    else if (mode & GA_GRAVE_ABILITY_MASK)
    {
      // Payment can exile the source itself (Salvage Titan).
      int source_iid = graveyard[selected];
      int fake = add_card_to_hand(player, source_iid);
      if (fake < 0)
        goto activate_failed;
      add_state(player, fake, STATE_INVISIBLE);
      --hand_count[player];
      int source = graveyard_source[player][selected];
      get_card_instance(player, fake)->targets[3].card = source;
      get_card_instance(player, fake)->targets[3].player = selected;
      int casting = (mode & (GA_PLAYABLE_FROM_GRAVE | GA_ESCAPE)) != 0;
      int previous = set_paying_for_spell(casting);
      int paid = sedris_choice[choice] ? unearth(player, EVENT_PAY_FLASHBACK_COSTS, MANACOST_XB(2, 1))
                                       : call_card_function(player, fake, EVENT_PAY_FLASHBACK_COSTS);
      set_paying_for_spell(previous);
      if (!paid || spell_fizzled == 1)
      {
        obliterate_card(player, fake);
        goto activate_failed;
      }
      selected = find_in_graveyard_by_source(player, source, selected);
      if (mode & GA_PLAYABLE_FROM_GRAVE)
      {
        if (paid == GAPAID_REMOVE)
          play_card_in_grave_for_free(player, player, selected);
        else if (paid == GAPAID_EXILE)
          flashback_spell(player, selected);
        cant_be_responded_to = 1;
      }
      else if (mode & GA_ESCAPE)
      {
        if (paid == GAPAID_REMOVE)
          escape_spell(player, selected);
      }
      else
      {
        instance->targets[2].player = mode;
        instance->targets[2].card = source_iid;
        if ((mode & GA_SCAVENGE) == GA_SCAVENGE)
        {
          card_instance_t *activation = get_card_instance(player, fake);
          instance->targets[0] = activation->targets[0];
          instance->targets[1].card = activation->info_slot;
          instance->number_of_targets = activation->number_of_targets;
        }
        if (paid == GAPAID_REMOVE
            && (mode & (GA_RETURN_TO_HAND | GA_RETURN_TO_PLAY | GA_UNEARTH | GA_PUT_ON_TOP_OF_DECK)))
        {
          // Returning the source is the effect, not a cost.  Preserve its
          // identity so a response that moves it prevents the return.
          instance->targets[3].player = selected;
          instance->targets[3].card = source;
          instance->targets[4].player = GAPAID_REMOVE;
          instance->targets[4].card = get_card_instance(player, fake)->info_slot;
        }
        else if (paid == GAPAID_REMOVE)
          remove_card_from_grave(player, selected);
        else if (paid == GAPAID_EXILE)
          rfg_card_from_grave(player, selected);
      }
      obliterate_card(player, fake);
    }
    land_can_be_played = (land_can_be_played & ~LCBP_ACTIVATING_FROM_HAND) | saved_hand_flag;
    hack_allow_sorcery_if_rules_engine_is_only_effect = saved_timing_proxy;
    return 0;
  activate_failed:
    land_can_be_played = (land_can_be_played & ~LCBP_ACTIVATING_FROM_HAND) | saved_hand_flag;
    spell_fizzled = 1;
    hack_allow_sorcery_if_rules_engine_is_only_effect = saved_timing_proxy;
    return 0;
  }
  if (event == EVENT_RESOLVE_ACTIVATION)
  {
    int iid = instance->targets[2].card;
    if (iid < 0)
      return 0;
    if (iid == CARD_ID_TORRENT_ELEMENTAL)
    {
      int added = add_card_to_hand(player, get_internal_card_id_from_csv_id(iid));
      add_state(player, added, STATE_TAPPED);
      put_into_play(player, added);
      return 0;
    }
    if (iid == CARD_ID_ETERNAL_SCOURGE || iid == CARD_ID_MISTHOLLOW_GRIFFIN)
    {
      play_card_in_exile_for_free(player, player, iid);
      return 0;
    }
    if (iid == CARD_ID_SQUEE_THE_IMMORTAL)
    {
      int added = play_card_in_exile_for_free(player, player, iid);
      if (cards_data[get_commander_id(player, 1)].id == CARD_ID_SQUEE_THE_IMMORTAL)
        commander_enters_the_battlefield(player, locate_edh_card(player), player, added, 1);
      return 0;
    }
    int mode = instance->targets[2].player;
    if (mode & GA_EXTRA_ACTIVATE_FROM_HAND)
    {
      card_instance_t *hand = get_card_instance(player, iid);
      card_data_t *data = get_card_data(player, iid);
      call_card_fn(data->code_pointer, hand, player, iid, EVENT_RESOLVE_ACTIVATION_FROM_HAND);
      if (data->cc[2] == 16)
        hand->info_slot = 1;
      return 0;
    }
    if (instance->targets[4].player == GAPAID_REMOVE)
    {
      int selected = find_in_graveyard_by_source(player, instance->targets[3].card,
                                                instance->targets[3].player);
      if (selected < 0)
        return 0;
      // Cage restricts entry, so check both battlefields when the ability resolves.
      if ((mode & (GA_RETURN_TO_PLAY | GA_UNEARTH)) && (cards_data[iid].type & TYPE_CREATURE)
          && grafdiggers_cages(ANYBODY, TYPE_CREATURE, TUTOR_FROM_GRAVE))
        return 0;
      remove_card_from_grave(player, selected);
    }
    int added = add_card_to_hand(player, iid);
    if (instance->targets[4].player == GAPAID_REMOVE)
      get_card_instance(player, added)->info_slot = instance->targets[4].card;
    add_state(player, added, STATE_INVISIBLE);
    --hand_count[player];
    if (mode & GA_BASIC)
    {
      if ((mode & GA_SCAVENGE) == GA_SCAVENGE)
      {
        card_instance_t *activation = get_card_instance(player, added);
        activation->targets[0] = instance->targets[0];
        activation->number_of_targets = instance->number_of_targets;
        activation->info_slot = instance->targets[1].card;
      }
      call_card_function(player, added, EVENT_RESOLVE_ACTIVATED_GRAVEYARD_ABILITY);
      obliterate_card(player, added);
    }
    if (mode & GA_RETURN_TO_HAND)
    {
      remove_state(player, added, STATE_INVISIBLE);
      ++hand_count[player];
    }
    if (mode & GA_PUT_ON_TOP_OF_DECK)
    {
      remove_state(player, added, STATE_INVISIBLE);
      ++hand_count[player];
      put_on_top_of_deck(player, added);
    }
    if ((mode & GA_RETURN_TO_PLAY_MODIFIED) == GA_RETURN_TO_PLAY_MODIFIED)
      call_card_function(player, added, EVENT_RETURN_TO_PLAY_FROM_GRAVE_MODIFIED);
    if (mode & GA_UNEARTH)
    {
      convert_to_token(player, added);
      set_special_flags(player, added, SF_UNEARTH | SF_NOT_CAST);
      set_special_flags3(player, added, SF3_REANIMATED);
    }
    if (mode & (GA_RETURN_TO_PLAY | GA_UNEARTH | GA_ESCAPE))
    {
      remove_state(player, added, STATE_INVISIBLE);
      ++hand_count[player];
      put_into_play(player, added);
    }
    if (mode & GA_UNEARTH)
      create_targetted_legacy_effect(player, added, effect_unearth, player, added);
    if ((mode & GA_RETURN_TO_PLAY_WITH_EFFECT) == GA_RETURN_TO_PLAY_WITH_EFFECT)
      call_card_function(player, added, EVENT_RESOLVE_ACTIVATED_GRAVEYARD_ABILITY);
    if (mode & (GA_BASIC | GA_RETURN_TO_HAND | GA_PUT_ON_TOP_OF_DECK | GA_RETURN_TO_PLAY |
                GA_UNEARTH | GA_ESCAPE))
      for (i = 0; i < active_cards_count[player]; ++i)
        if (in_play(player, i) && get_id(player, i) == CARD_ID_LABORATORY_DRUDGE)
          get_card_instance(player, i)->info_slot = 66;
    return 0;
  }
  return 0;
}
