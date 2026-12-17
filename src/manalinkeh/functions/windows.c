// -*- c-basic-offset:2 -*-
#include <windows.h>
#include <time.h>
#include <SDL3/SDL_timer.h>

#include "manalink.h"
/* MOK 0x0046c8f0 is owned by magic/src/cardlist.c. */
extern INT_PTR CALLBACK dlgfunc_show_deck(HWND hwnd, UINT msg, WPARAM wparam_dc, LPARAM lparam_data);
#include "magic/src/duel_host.h"

EXPANSION_t hack_show_deck_force_expansion;
/* Drawcardlib owns the currently selected legacy title buffer. */

color_test_t debug_addcard_last_color = COLOR_TEST_ANY;
type_t debug_addcard_last_type = TYPE_ANY;

static const int cardclass_offset_player = 0;
static const int cardclass_offset_card = 4;
static const int cardclass_offset_unk1 = 8;
static const int cardclass_offset_instance_copy = 12;
static const int territoryclass_offset_card_hwnds = 0;
static const int territoryclass_offset_card_hwnd_length = 4;

#define critical_section_for_display		g_duel_render_lock
#define critical_section_for_drawing		global_critical_section_for_drawing
#define hdc_4EB7AC							global_screen_dc
#define hwnd_FullCardClass					g_duel_card_preview_window_hwnd
#define hwnd_TerritoryClass_opponent		g_duel_help_owner_hwnd
#define hwnd_TerritoryClass_player			g_duel_player_battlefield_window_hwnd
#define path_CardArt						global_cardart_path
#define pen_autotap_blue					global_pen_palette_5d
#define display_dblbfr_hdc g_shared_offscreen_dc
#define display_critical_section_for_painting &g_card_render_lock
#define display_tick_adjustment g_duel_tick_adjustment

#define str_Damage							gs_cardtitle_damage_008cfd30
#define str_MultiBlock_Creature				gs_multiblock_creature_008cf040
static const char strs_Colorless_Black_Blue_Green_Red_White[6][20] = {"Colorless", "Black", "Blue", "Green", "Red", "White"};

// from Drawcardlib.dll
#define DLLIMPORT __attribute__((dllimport))
DLLIMPORT int DrawSmallCard(HDC hdc, const RECT* card_rect, const card_ptr_t* cp, int version, int mode, int player, int card);
/* Native 2022 callers supply the image version as a ninth argument. */
DLLIMPORT int DrawSmallCardTitle(HDC hdc, const RECT* dest_rect, const char* card_title, int color, int controlled_by_owner, const card_ptr_t* cp, int player, int card, int version);
DLLIMPORT int DrawCardBack(HDC hdc, const RECT* dest_rect, int mode);
DLLIMPORT void draw_special_counters(HDC hdc, const RECT* rect, int player, int card);
DLLIMPORT void draw_standard_counters(HDC hdc, const RECT* rect, int player, int card);
int DrawSmallCardEx(HDC hdc, const RECT *rect, const card_ptr_t *cp, int version, int mode, int player, int card, int expansion);
void draw_smallcard_activation_card(HDC hdc, RECT *rect, int csvid, int player, int card, int parent_player, int parent_card);
void draw_smallcard_special_effect_card(HDC hdc, RECT *rect, int csvid, int player, int card);
void draw_smallcard_normal(HDC hdc, RECT *rect, int player, int card, int unused_a5, int unused_a6, int unused_a7, int force_to_activation, int force_to_upkeep);

#define card_is_valid_for_leftclick			card_window_matches_action_request
#define card_leftclick						post_card_action_selection
#define get_displayed_abilities				get_displayed_card_regen_status
#define get_displayed_csvid					get_displayed_card_id
#define get_displayed_power					get_displayed_card_power
#define get_displayed_toughness				get_displayed_card_toughness
#define get_displayed_type					get_displayed_card_type
#define get_displayed_unknown0x70			get_displayed_card_title_flags
#define memcpy_displayed_card_instance_t	copy_displayed_card_snapshot
#define read_graphics_file					load_pic
#define return_displayed_bitfield_of_1summonsick_2tapped_4attacking_8blocking_10damage_target_player_and_damage_target_card_20oublietted	get_displayed_card_ui_flags
#define set_palette_and_stretch_mode		ApplyCardArtPaletteToDc

// Not in mingw includes.  Perplexing.
WINGDIAPI BOOL WINAPI AlphaBlend(HDC,int,int,int,int,HDC,int,int,int,int,BLENDFUNCTION);

static void stretchblt_from_bmp(HDC hdc, RECT* dest, HBITMAP src_bmp, int src_x, int src_y, int src_wid, int src_hgt)
{
  if (!(hdc && dest && src_bmp))
    return;

  EnterCriticalSection(&critical_section_for_drawing);
  int saved_dc = SaveDC(hdc);
  SelectObject(hdc_4EB7AC, src_bmp);
  int dest_x = dest->left;
  int dest_y = dest->top;
  int dest_wid = dest->right < dest->left ? src_wid : dest->right - dest->left;
  int dest_hgt = dest->bottom < dest->top ? src_hgt : dest->bottom - dest->top;

  BLENDFUNCTION blend;
  blend.BlendOp = AC_SRC_OVER;
  blend.BlendFlags = 0;
  blend.SourceConstantAlpha = 255;
  blend.AlphaFormat = AC_SRC_ALPHA;

  AlphaBlend(hdc, dest_x, dest_y, dest_wid, dest_hgt, hdc_4EB7AC, src_x, src_y, src_wid, src_hgt, blend);

  // Shouldn't we reselect the old object first?

  RestoreDC(hdc, saved_dc);

  LeaveCriticalSection(&critical_section_for_drawing);
}

static void stretchblt_bmp(HDC hdc, RECT* dest, HBITMAP src_bmp)
{
  if (!src_bmp)
    return;

  BITMAP bmp;
  GetObject(src_bmp, sizeof(BITMAP), &bmp);
  stretchblt_from_bmp(hdc, dest, src_bmp, 0, 0, bmp.bmWidth, bmp.bmHeight);
}

static void premultiply_alpha_bitmap(BITMAP* bmp)
{
  unsigned char* bits = (unsigned char*)bmp->bmBits;
  int sz = bmp->bmWidth * bmp->bmHeight;
  int px;
  for (px = 0; px < sz; ++px)
    {
      bits[0] = bits[0] * bits[3] / 256;
      bits[1] = bits[1] * bits[3] / 256;
      bits[2] = bits[2] * bits[3] / 256;
      bits += 4;
    }
}

static void premultiply_alpha_hbitmap(HBITMAP hbmp)
{
  BITMAP bmp;
  GetObject(hbmp, sizeof(BITMAP), &bmp);
  premultiply_alpha_bitmap(&bmp);
}

STATIC_ASSERT(sizeof(uint64_t) == sizeof(unsigned long long), unsigned_long_long_is_exactly_64_bits);

//[[[ bitset128: A poor man's version of C++'s std::bitset<128>
typedef struct
{
  unsigned long long ull[2];
} bitset128;

// Sets the given bit.  Precondition: bit < 128.  Absolutely no errorchecking is done.
static inline void bitset128_set(bitset128* bs, unsigned int bit)
{
  if (bit < 64)
	bs->ull[0] |= 1ULL << bit;
  else
	bs->ull[1] |= 1ULL << (bit - 64);
}

// Sets all bits.
static inline void bitset128_set_all(bitset128* bs)
{
  bs->ull[0] = -1ULL;
  bs->ull[1] = -1ULL;
}

static inline int bitset128_isset(bitset128* bs, unsigned int bit)
{
  if (bit < 64)
	return bs->ull[0] & (1ULL << bit);
  else
	return bs->ull[1] & (1ULL << (bit - 64));
}

// Clears all bits.
static inline void bitset128_reset_all(bitset128* bs)
{
  bs->ull[0] = 0;
  bs->ull[1] = 0;
}

// Returns true iff all bits are cleared.
static inline int bitset128_empty(const bitset128* bs)
{
  return bs->ull[0] == 0 && bs->ull[1] == 0;
}

// Returns the position of the first set bit, and unsets it.  Returns -1 if none set.
static inline int bitset128_ffs_and_reset(bitset128* bs)
{
  int f;
  if (bs->ull[0])
	f = 0;
  else
	f = 1;

  unsigned int bit = __builtin_ffsll(bs->ull[f]);
  if (!bit)
	return -1;

  --bit;
  bs->ull[f] &= ~(1ULL<<bit);

  return bit + f*64;
};
//]]]

static bitset128 get_icons(int player, int card, int is_damage_card)
{
  bitset128 rval;
  bitset128_reset_all(&rval);

  if (player < 0 || player > 1 || card < 0 || card >= 150)
	return rval;

  if (get_setting(SETTING_ABILITY_ICON_MAX) < 0)
	{
	  bitset128_set_all(&rval);
	  return rval;
	}

  keyword_t kw = 0;
  int spkw = 0;
  int sf2 = 0, sf3 = 0;
  int not_valid_card = 0;
  type_t typ;
  {
    card_instance_t* instance = get_displayed_card_instance(player, card);

    EnterCriticalSection(&critical_section_for_display);

    iid_t iid = instance->internal_card_id;

	/* This check is the equivalent of !in_play(player, card), using instance instead of calling get_card_instance()
	 * internally. */
    if (iid >= 0
		  && (instance->state & (STATE_OUBLIETTED|STATE_INVISIBLE|STATE_IN_PLAY)) == STATE_IN_PLAY)
      {
		if (is_damage_card == -1)	// i.e., caller doesn't know
		  is_damage_card = cards_data[iid].id == 901;

		if (is_damage_card)
		  {
			spkw = instance->ext->sp_keywords & (SP_KEYWORD_DEATHTOUCH | SP_KEYWORD_LIFELINK | SP_KEYWORD_WITHER);

			if (instance->regen_status & KEYWORD_INFECT)
			  bitset128_set(&rval, ICON_INFECT);

			if (instance->token_status & STATUS_FIRST_STRIKE_DAMAGE)
			  bitset128_set(&rval, ICON_FIRST_STRIKE);

			if (instance->token_status & STATUS_TRAMPLE_DAMAGE)
			  bitset128_set(&rval, ICON_TRAMPLE);

			typ = TYPE_EFFECT;
		  }
		else
		  {
			kw = (keyword_t)instance->regen_status;
			spkw = get_special_abilities_by_instance(instance);
			if (spkw == -1)
			  spkw = 0;
			//untap_status = (untap_status_t)instance->untap_status;

			typ = (type_t)cards_data[iid].type;

			// This is mildly dangerous; cards_data can change during speculation.  But it's rare, and magic.exe already does it lots.
			// const card_data_t* cd = &cards_data[iid];
			// if ((typ & (TYPE_INSTANT|TYPE_INTERRUPT)) && (cd->type & TYPE_PERMANENT))
			// bitset128_set(&rval, ICON_FLASH);	// won't actually show up in Manalink since all icons are suppressed while off battlefield

			if (is_humiliated_by_instance(instance, AL_ALL))
			  bitset128_set(&rval, ICON_LOST_ABILITIES);
			else if (!can_use_activated_abilities_by_instance(instance))
			  bitset128_set(&rval, ICON_CANT_ACTIVATE);

			sf2 = get_special_flags2_by_instance(instance);
			sf3 = get_special_flags3_by_instance(instance);
		  }
      }
	else
	  not_valid_card = 1;

    LeaveCriticalSection(&critical_section_for_display);
  }

  if (is_damage_card || not_valid_card || (typ & TYPE_EFFECT))
    return rval;

  if (kw)
    {
      // Infuriating that display order doesn't match keyword order.
      if (kw & (KEYWORD_FLYING | KEYWORD_REACH | KEYWORD_BANDING | KEYWORD_PROT_CREATURES | KEYWORD_TRAMPLE | KEYWORD_DEFENDER))
		{
		  if (kw & KEYWORD_FLYING)
			bitset128_set(&rval, ICON_FLYING);
		  if (kw & KEYWORD_REACH)
			bitset128_set(&rval, ICON_REACH);
		  if (kw & KEYWORD_BANDING)
			bitset128_set(&rval, ICON_BANDING);
		  if (kw & KEYWORD_TRAMPLE)
			bitset128_set(&rval, ICON_TRAMPLE);
		  if (kw & KEYWORD_PROT_CREATURES)
		  bitset128_set(&rval, ICON_PROT_CREATURES);
		  if (kw & KEYWORD_DEFENDER)
			bitset128_set(&rval, ICON_DEFENDER);
		}

      if (kw & (KEYWORD_REGENERATION | KEYWORD_DOUBLE_STRIKE | KEYWORD_FIRST_STRIKE | KEYWORD_SHROUD | KEYWORD_INFECT))
		{
		  if (kw & KEYWORD_DOUBLE_STRIKE)
			bitset128_set(&rval, ICON_DOUBLE_STRIKE);
		  else if (kw & KEYWORD_FIRST_STRIKE)
			bitset128_set(&rval, ICON_FIRST_STRIKE);

		  if (kw & KEYWORD_REGENERATION)
			bitset128_set(&rval, ICON_REGENERATION);
		  if (kw & KEYWORD_SHROUD)
			bitset128_set(&rval, ICON_SHROUD);
		  if (kw & KEYWORD_INFECT)
			bitset128_set(&rval, ICON_INFECT);
		}

      if (kw & KEYWORD_BASIC_LANDWALK)
		rval.ull[0] |= (kw & KEYWORD_BASIC_LANDWALK) << ICON_SWAMPWALK;	// KEYWORD_SWAMPWALK is the first, so this is right

      if (kw & (KEYWORD_PROT_COLORED | KEYWORD_PROT_ARTIFACTS))
		rval.ull[0] |= (kw & (KEYWORD_PROT_COLORED | KEYWORD_PROT_ARTIFACTS)) << 4;	// KEYWORD PROT_BLACK 1<<11 to ICON_PROT_BLACK 15
    }

  if (sf3 & SF3_RENOWNED)
	bitset128_set(&rval, ICON_RENOWNED);
  if (sf2 & SF2_MONSTROUS)
	bitset128_set(&rval, ICON_MONSTROUS);
  if ((sf2 & SF2_KATABATIC_WINDS)
	  && !bitset128_isset(&rval, ICON_CANT_ACTIVATE))
	bitset128_set(&rval, ICON_CANT_ACTIVATE_TAP);
  if (sf2 & SF2_PAIRED)
	bitset128_set(&rval, ICON_SOULBOND);

  if (spkw)	// All the icons that can't be shown in Manalink are commented-out in here, too, though they obviously won't all fit in sp_keyword_t
    {
	  if (spkw & SP_KEYWORD_VIGILANCE)
		bitset128_set(&rval, ICON_VIGILANCE);
      //if (spkw & SP_KEYWORD_MADNESS)	// no bit assigned, and can't display anyway in Manalink since all icons are suppress while off battlefield
	  //bitset128_set(&rval, ICON_MADNESS);
	  if (spkw & SP_KEYWORD_CANNOT_BLOCK)
		bitset128_set(&rval, ICON_CANT_BLOCK);
	  if (spkw & SP_KEYWORD_UNBLOCKABLE)
		bitset128_set(&rval, ICON_UNBLOCKABLE);
	  if (spkw & SP_KEYWORD_SHADOW)
		bitset128_set(&rval, ICON_SHADOW);
	  if (spkw & SP_KEYWORD_HORSEMANSHIP)
		bitset128_set(&rval, ICON_HORSEMANSHIP);
	  if (spkw & SP_KEYWORD_FEAR)
		bitset128_set(&rval, ICON_FEAR);
	  if (spkw & SP_KEYWORD_INTIMIDATE)
		bitset128_set(&rval, ICON_INTIMIDATE);
	  if (spkw & SP_KEYWORD_DEATHTOUCH)
		bitset128_set(&rval, ICON_DEATHTOUCH);
	  if (spkw & SP_KEYWORD_LIFELINK)
		bitset128_set(&rval, ICON_LIFELINK);
	  if (spkw & SP_KEYWORD_FLANKING)
		bitset128_set(&rval, ICON_FLANKING);
	  //if (spkw & SP_KEYWORD_RAMPAGE)	// no bit assigned
	  //bitset128_set(&rval, ICON_RAMPAGE);
	  if (spkw & SP_KEYWORD_BUSHIDO)
		bitset128_set(&rval, ICON_BUSHIDO);
	  if (spkw & SP_KEYWORD_WITHER)
		bitset128_set(&rval, ICON_WITHER);
	  //if (spkw & SP_KEYWORD_EXALTED)	// no bit assigned
	  //bitset128_set(&rval, ICON_EXALTED);
	  if (spkw & SP_KEYWORD_INDESTRUCTIBLE)
		bitset128_set(&rval, ICON_INDESTRUCTIBLE);
	  if (spkw & SP_KEYWORD_HASTE)
		bitset128_set(&rval, ICON_HASTE);
	  if (spkw & SP_KEYWORD_HEXPROOF)
		bitset128_set(&rval, ICON_HEXPROOF);
      //if (spkw & SP_KEYWORD_PROWESS)	// no bit assigned
	  //bitset128_set(&rval, ICON_PROWESS);
	  //if (spkw & SP_KEYWORD_DOESNT_UNTAP)	// no bit assigned
	  //bitset128_set(&rval, ICON_DOESNT_UNTAP);
      //if (spkw & SP_KEYWORD_PERSIST)	// no bit assigned
	  //bitset128_set(&rval, ICON_PERSIST);
      //if (spkw & SP_KEYWORD_UNDYING)	// no bit assigned
	  //bitset128_set(&rval, ICON_UNDYING);
      //if (spkw & SP_KEYWORD_NINJUTSU)	// no bit assigned, and can't display anyway in Manalink since all icons are suppressed while off battlefield
	  //bitset128_set(&rval, ICON_NINJUTSU);
      //if (spkw & SP_KEYWORD_CANT_BE_COUNTERED)	// no bit assigned, and can't display anyway in Manalink since all icons are suppressed while off battlefield
	  //bitset128_set(&rval, ICON_CANT_BE_COUNTERED);
      //if (spkw & (SP_KEYWORD_PROT_MISC | SP_KEYWORD_GRANTED_PROT_MISC))	// no bit assigned
	  //bitset128_set(&rval, ICON_PROT_MISC);
      if (spkw & SP_KEYWORD_SKULK)
		bitset128_set(&rval, ICON_SKULK);
      if (spkw & SP_KEYWORD_MENACE)
		bitset128_set(&rval, ICON_MENACE);
	  //if (spkw & SP_KEYWORD_MORPH)	// no bit assigned
	  //bitset128_set(&rval, ICON_MORPH);
	  //if (spkw & SP_KEYWORD_MANIFEST)	// no bit assigned.  SF2_FACE_DOWN_DUE_TO_MANIFEST is closest, but gives away information - it's not set on manifested cards whose front has morph.
	  //bitset128_set(&rval, ICON_MANIFEST);
	  //if (spkw & SP_KEYWORD_DELVE)	// no bit assigned
	  //bitset128_set(&rval, ICON_DELVE);
	  //if (spkw & SP_KEYWORD_IMPROVISE)	// no bit assigned
	  //bitset128_set(&rval, ICON_IMPROVISE);
	  //if (spkw & SP_KEYWORD_CONVOKE)	// no bit assigned
	  //bitset128_set(&rval, ICON_CONVOKE);
	  //if (spkw & SP_KEYWORD_CANT_ATTACK)	// no bit assigned
	  //bitset128_set(&rval, ICON_CANT_ATTACK);
	  //if (spkw & SP_KEYWORD_REBOUND)	// no bit assigned
	  //bitset128_set(&rval, ICON_REBOUND);
	  //if (spkw & SP_KEYWORD_STORM)	// no bit assigned
	  //bitset128_set(&rval, ICON_STORM);
	  //if (spkw & SP_KEYWORD_PROVOKE)	// no bit assigned
	  //bitset128_set(&rval, ICON_PROVOKE);
	  //if (spkw & SP_KEYWORD_REPLICATE)	// no bit assigned
	  //bitset128_set(&rval, ICON_REPLICATE);
	  //if (spkw & SP_KEYWORD_PHASING)	// no bit assigned
	  //bitset128_set(&rval, ICON_PHASING);
	  if (spkw & SP_KEYWORD_SQUIRRELLINK)	// no bit assigned
		bitset128_set(&rval, ICON_SQUIRRELLINK);
	  //if (spkw & SP_KEYWORD_SPLIT_SECOND)	// no bit assigned
	  //bitset128_set(&rval, ICON_SPLIT_SECOND);
	  //if (spkw & SP_KEYWORD_HEXPROOF_MONOCOLORED)	// no bit assigned
	  //bitset128_set(&rval, ICON_HEXPROOF_MISC);
	  //if (spkw & SP_KEYWORD_HEXPROOF_BLACK)	// no bit assigned
	  //bitset128_set(&rval, ICON_HEXPROOF_BLACK);
	  //if (spkw & SP_KEYWORD_HEXPROOF_BLUE)	// no bit assigned
	  //bitset128_set(&rval, ICON_HEXPROOF_BLUE);
	  //if (spkw & SP_KEYWORD_HEXPROOF_GREEN)	// no bit assigned
	  //bitset128_set(&rval, ICON_HEXPROOF_GREEN);
	  //if (spkw & SP_KEYWORD_HEXPROOF_RED)	// no bit assigned
	  //bitset128_set(&rval, ICON_HEXPROOF_RED);
	  //if (spkw & SP_KEYWORD_HEXPROOF_WHITE)	// no bit assigned
	  //bitset128_set(&rval, ICON_HEXPROOF_WHITE);
	  //if (spkw & SP_KEYWORD_WARD)	// no bit assigned
	  //bitset128_set(&rval, ICON_WARD);
	  //if (spkw & SP_KEYWORD_DECAYED)	// no bit assigned
	  //bitset128_set(&rval, ICON_DECAYED);
    }

  return rval;
}

/* The executable version has prototype void copy_rect_for_ability(RECT* dest, keyword_t keyword_bit, RECT* src,
 * keyword_t displayable_keyword_bits), instead of letting the caller sanely compute the position itself. */
static void copy_rect_for_ability(RECT* dest, const RECT* src, int pos)
{
  if (!dest)
    return;

  int max_icons = get_setting(SETTING_ABILITY_ICON_MAX);
  if (max_icons < 0)
    max_icons = ICON_MAX + 1;
  if (!src || pos >= max_icons)
    {
      SetRect(dest, 0,0, 0,0);
      return;
    }

  int size_plus_1 = get_setting(SETTING_ABILITY_ICON_SIZE);
  if (size_plus_1 > 0)
    size_plus_1 += 1;
  else
    size_plus_1 = 16 * (src->right - src->left) / 100 + 1;	// originally 17*, reduced to 16 so it can fit 6 across on upper rows

  int x = src->left + 1;
  int y = src->bottom - size_plus_1;

  int right_border = src->right - size_plus_1 - 26 * (src->right - src->left) / 100;
  int full_width = FALSE;
  int i;
  for (i = 0; i < pos; ++i)
    {
      x += size_plus_1;
      if (x >= right_border)
		{
		  x = src->left + 1;
		  y -= size_plus_1;
		  if (!full_width && y < src->bottom - (src->bottom - src->top) / 3)
			{
			  full_width = TRUE;
			  right_border = src->right - size_plus_1;
			}
		}
    }

  SetRect(dest, x,y, x + size_plus_1 - 1,y + size_plus_1 - 1);
}

static HBITMAP bmp_abilities_pic = NULL;

// The executable version had prototype void draw_abilities(HDC hdc, RECT* rect, keyword_t keyword_bits_to_display).
static void draw_abilities(HDC hdc, RECT* rect, int player, int card, int is_damage_card)
{
  if (!hdc || !rect || !option_ShowAbilitiesOnCards)
	return;

  static int once = 1;
  if (once)
    {
      once = 0;

	  char path[MAX_PATH];
	  intptr_t ability_icon_file_as_int = get_setting(SETTING_ABILITY_ICON_FILE);
	  scnprintf(path, MAX_PATH, "%s\\%s", path_CardArt, (const char*)ability_icon_file_as_int);
	  bmp_abilities_pic = read_graphics_file2(path);
	  premultiply_alpha_hbitmap(bmp_abilities_pic);
	}

  if (!bmp_abilities_pic)
	return;

  bitset128 icons = get_icons(player, card, is_damage_card ? 1 : 0);
  if (bitset128_empty(&icons))
    return;

  int saved_dc = SaveDC(hdc);

  BITMAP bmp;
  GetObject(bmp_abilities_pic, sizeof(BITMAP), &bmp);

  int src_size = bmp.bmHeight / 5;

  RECT dest;

  int pos = 0;
  int bit;
  while ((bit = bitset128_ffs_and_reset(&icons)) >= 0)
    {
      int src_x = (bit / 5) * src_size;
      int src_y = (bit % 5) * src_size;

      copy_rect_for_ability(&dest, rect, pos++);
      if (bit > ICON_MAX || dest.right == 0)
		break;

      stretchblt_from_bmp(hdc, &dest,
						  bmp_abilities_pic, src_x, src_y, src_size, src_size);
    }

  RestoreDC(hdc, saved_dc);
}

static int card_instances_will_have_same_icons(card_instance_t* inst1, card_instance_t* inst2)
{
  // By the time we get here, we already know that the cards have the same iid, so no change in flash.
  if ((inst1->regen_status ^ inst2->regen_status)
      & (((KEYWORD_SHROUD<<1)-1) | KEYWORD_PROT_CREATURES | KEYWORD_DEFENDER | KEYWORD_INFECT | KEYWORD_DOUBLE_STRIKE))
    return 0;

  //if ((inst1->untap_status ^ inst2->untap_status) & UNTAP_STATUS_DOESNT_UNTAP)	// no bit assigned
  //return 0;

  if (is_humiliated_by_instance(inst1, AL_ALL) != is_humiliated_by_instance(inst2, AL_ALL))
	return 0;

  int spkw1 = get_special_abilities_by_instance(inst1);
  if (spkw1 == -1)
	spkw1 = 0;
  int spkw2 = get_special_abilities_by_instance(inst2);
  if (spkw2 == -1)
	spkw2 = 0;

  if ((spkw1 ^ spkw2) & (SP_KEYWORD_VIGILANCE | SP_KEYWORD_CANNOT_BLOCK | SP_KEYWORD_UNBLOCKABLE | SP_KEYWORD_SHADOW
						 | SP_KEYWORD_HORSEMANSHIP | SP_KEYWORD_FEAR | SP_KEYWORD_INTIMIDATE | SP_KEYWORD_DEATHTOUCH
						 | SP_KEYWORD_LIFELINK | SP_KEYWORD_FLANKING | SP_KEYWORD_BUSHIDO | SP_KEYWORD_WITHER
						 | SP_KEYWORD_INDESTRUCTIBLE | SP_KEYWORD_HASTE | SP_KEYWORD_HEXPROOF | SP_KEYWORD_SKULK
						 | SP_KEYWORD_MENACE))
    return 0;

  if ((get_special_flags3_by_instance(inst1) ^ get_special_flags3_by_instance(inst2)) & SF3_RENOWNED)
	return 0;
  if ((get_special_flags2_by_instance(inst1) ^ get_special_flags2_by_instance(inst2)) & SF2_MONSTROUS)
	return 0;

  if (can_use_activated_abilities_by_instance(inst1) != can_use_activated_abilities_by_instance(inst2))
	return 0;

  return 1;
}

static char* ability_tooltip_names[ICON_MAX + 1] = { 0 };
char* counter_names[COUNTER_end + 1] = { 0 };

// Prerequisite: load_text(0, "ABILITYWORDS") has already been called.
// This is currently the earliest C function called by the exe.
void initialize_ability_tooltip_names(void)
{
  if (!ability_tooltip_names[0])
	{
	  int i;
	  for (i = 0; i <= ICON_MAX; ++i)
		{
		  ability_tooltip_names[i] = strdup(text_lines[i]);	// won't ever be freed
		  ASSERT(strlen(ability_tooltip_names[i]) <= 49 && "initialize_ability_tooltip_names(): ability name too long; must be 49 characters or less");
		}

	  // Now copy the original ones to where the exe expects them
	  ability_icon_t internal_from_icon[17] =
		{
		  ICON_FLYING,
		  ICON_REACH,
		  ICON_BANDING,
		  ICON_TRAMPLE,
		  ICON_FIRST_STRIKE,
		  ICON_REGENERATION,
		  ICON_SWAMPWALK,
		  ICON_ISLANDWALK,
		  ICON_FORESTWALK,
		  ICON_MOUNTAINWALK,
		  ICON_PLAINSWALK,
		  ICON_PROT_BLACK,
		  ICON_PROT_BLUE,
		  ICON_PROT_GREEN,
		  ICON_PROT_RED,
		  ICON_PROT_WHITE,
		  ICON_PROT_ARTIFACTS
		};
	  for (i = 0; i < 17; ++i)
		{
		  strncpy(ability_tooltip_names_exe[i], ability_tooltip_names[internal_from_icon[i]], 49);
		  ability_tooltip_names_exe[i][49] = '\0';
		}

	  // Counter names
	  load_text(0, "CUECARD_COUNTERS_SPECIAL");
	  for (i = 0; i <= COUNTER_end; ++i)
		counter_names[i] = strdup(text_lines[i]);	// won't ever be freed
	}

  init_subtype_text();
}

/* The executable version is inlined and results in an index into UIStrings.txt::ABILITYWORDS, which is later looked
 * up.  Skip the middleman. */
static const char* get_name_for_ability_icon_at_point(const RECT* rect, int player, int card, int x, int y)
{
  if (!rect || !option_ShowAbilitiesOnCards)
    return NULL;

  bitset128 icons = get_icons(player, card, -1);
  if (bitset128_empty(&icons))
    return NULL;

  RECT dest;
  POINT pt;	pt.x = x;	pt.y = y;

  int pos = 0;
  int bit;
  while ((bit = bitset128_ffs_and_reset(&icons)) >= 0)
    {
      copy_rect_for_ability(&dest, rect, pos++);
      if (bit > ICON_MAX || dest.right == 0)
		break;

      if (PtInRect(&dest, pt))
		return ability_tooltip_names[bit];
    }
  return NULL;
}

struct inst_and_ext_t
{
  card_instance_t inst;
  card_ext_t ext;
};

LRESULT __stdcall wndproc_CardClass_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
  int player, card;
  inst_and_ext_t xactual;
  card_instance_t *actual = &xactual.inst;

  switch (msg)
  {
  case WM_CREATE:
  {
    target_t *target = ((CREATESTRUCT *)lparam)->lpCreateParams;
    if (!target)
      return -1;
    SetWindowLongA(hwnd, cardclass_offset_player, target->player);
    SetWindowLongA(hwnd, cardclass_offset_card, target->card);
    SetWindowLongA(hwnd, cardclass_offset_unk1, 0);
    inst_and_ext_t *xstashed = calloc(1, sizeof(inst_and_ext_t));
    SetWindowLongPtrA(hwnd, cardclass_offset_instance_copy, (LONG_PTR)xstashed);
    SetWindowLongA(hwnd, 16, 0);
    if (!xstashed)
      return -1;
    xstashed->inst.ext = &xstashed->ext;
    return 0;
  }
  case WM_DESTROY:
    free((void *)GetWindowLongPtrA(hwnd, cardclass_offset_instance_copy));
    return 0;
  case WM_PAINT:
  {
    player = GetWindowLongA(hwnd, cardclass_offset_player);
    card = GetWindowLongA(hwnd, cardclass_offset_card);
    if (SendMessageA(hwnd, WM_USER + 4, 0, 0))
      InvalidateRect(hwnd, NULL, FALSE);
    EnterCriticalSection(display_critical_section_for_painting);
    unsigned int tickcount = GetTickCount();
    RECT card_rect;
    GetClientRect(hwnd, &card_rect);
    PAINTSTRUCT paint;
    HDC hdc = BeginPaint(hwnd, &paint);
    if (hdc)
    {
      set_palette_and_stretch_mode(hdc);
      if (player == -1 && card == -1)
        DrawCardBack(hdc, &card_rect, 0);
      else if (card == -1)
      {
        draw_duel_face_window(hdc, &card_rect, player);
        FrameRect(hdc, &card_rect, GetStockObject(BLACK_BRUSH));
      }
      else
      {
        int csvid = get_displayed_csvid(player, card);
        if (csvid >= 0 && csvid < available_slots)
        {
          switch (csvid)
          {
          case 901:
          case 902:
          case 903:
          case 905:
          case 907:
            draw_smallcard_special_effect_card(hdc, &card_rect, csvid, player, card);
            break;
          case 904:
            DrawCardBack(hdc, &card_rect, 0);
            DrawSmallCardTitle(hdc, &card_rect, str_Draw_a_card,
                               get_displayed_unknown0x70(player, card), 1, NULL, -1, -1, 0);
            break;
          case 906:
            draw_smallcard_activation_card(hdc, &card_rect, csvid, player, card, -1, -1);
            break;
          default:
            draw_smallcard_normal(display_dblbfr_hdc, &card_rect, player, card, 0, 0, 0, 0, 0);
            BitBlt(hdc, 0, 0, card_rect.right, card_rect.bottom, display_dblbfr_hdc, 0, 0, SRCCOPY);
            break;
          }
          inst_and_ext_t *xstashed =
              (inst_and_ext_t *)GetWindowLongPtrA(hwnd, cardclass_offset_instance_copy);
          memcpy_displayed_inst_and_ext(xstashed, player, card);
          if (g_duel_dialog_refresh_state)
            draw_card_debug_id_tag(hdc, &card_rect, player, card);
        }
      }
      EndPaint(hwnd, &paint);
    }
    display_tick_adjustment += GetTickCount() - tickcount;
    LeaveCriticalSection(display_critical_section_for_painting);
    return 0;
  }
  case WM_USER + 4:
  {
    player = GetWindowLongA(hwnd, cardclass_offset_player);
    card = GetWindowLongA(hwnd, cardclass_offset_card);
    if (card == -1 && player != -1)
      return 0;
    inst_and_ext_t *xstashed =
        (inst_and_ext_t *)GetWindowLongPtrA(hwnd, cardclass_offset_instance_copy);
    memcpy_displayed_inst_and_ext(&xactual, player, card);
    // Compare the records after accounting for each snapshot's own extension pointer.
    xactual.inst.ext = xstashed->inst.ext;
    return memcmp(xstashed, &xactual, sizeof(xactual));
  }

  case WM_COMMAND: // Popup menu
    switch (LOWORD(wparam))
    {
    case 0x72: // Card name from Original Type submenu
    {
      player = GetWindowLongA(hwnd, cardclass_offset_player);
      card = GetWindowLongA(hwnd, cardclass_offset_card);

      card_instance_t *instance = get_displayed_card_instance(player, card);
      int oici = instance->original_internal_card_id;
      int csvid = cards_data[oici].id;
      SendMessage(hwnd_FullCardClass, 0x401, csvid, 0);
    }
      return 0;

    case 0x265: // Toggle summoning sickness in debug mode.
      if (debug_mode)
      {
        player = GetWindowLongA(hwnd, cardclass_offset_player);
        card = GetWindowLongA(hwnd, cardclass_offset_card);
        card_instance_t *instance = get_card_instance(player, card);
        if (instance->state & STATE_SUMMON_SICK)
          instance->state &= ~(STATE_SUMMON_SICK | STATE_SUMMON_SICK_BACKUP);
        else
          instance->state |= STATE_SUMMON_SICK | STATE_SUMMON_SICK_BACKUP;
        TENTATIVE_redisplay_all(0, 0xff);
      }
      return 0;

    case 0x264: // Bury this card
      if (debug_mode)
      {
        int old_phasestopper = option_PhaseStoppers[current_turn][current_phase];
        option_PhaseStoppers[current_turn][current_phase] &= ~1;

        player = GetWindowLongA(hwnd, cardclass_offset_player);
        card = GetWindowLongA(hwnd, cardclass_offset_card);

        card_instance_t *instance = get_card_instance(player, card);
        instance->token_status |= STATUS_OBLITERATED; // prevents it from being put into graveyard

        if (in_play(player, card) && is_what(player, card, TYPE_PERMANENT))
          kill_card(player, card, KILL_STATE_BASED_ACTION); // Added
        else
          kill_card(player, card, KILL_BURY);

        option_PhaseStoppers[current_turn][current_phase] = old_phasestopper;
      }
      return 0;
    }
    break; // And fall through to call to wndproc_CardClass() below

  case WM_LBUTTONDOWN:
  {

    HWND attachedto = (HWND)GetWindowLongPtr(hwnd, cardclass_offset_unk1);
    Sleep(GetDoubleClickTime() - (GetMessageTime() - GetTickCount()));

    MSG ignore;
    int saw_dblclk = PeekMessage(&ignore, hwnd, WM_LBUTTONDBLCLK, WM_LBUTTONDBLCLK, PM_NOREMOVE);

    int ignore_clk;
    HWND parent = GetParent(hwnd);
    if (parent != hwnd_TerritoryClass_player && parent != hwnd_TerritoryClass_opponent)
      ignore_clk = FALSE;
    else
    {
      if (!attachedto)
        attachedto = hwnd;
      else
        for (;;)
        {
          HWND next = (HWND)GetWindowLongPtr(attachedto, cardclass_offset_unk1);
          if (next)
            attachedto = next;
          else
            break;
        }

      RECT orig;
      GetWindowRect(attachedto, &orig);
      HWND insert_after = GetWindow(attachedto, GW_HWNDPREV);
      SendMessage(attachedto, WM_SYSCOMMAND, 0xF012, 0);
      RECT curr;
      GetWindowRect(attachedto, &curr);
      if (abs(curr.top - orig.top) + abs(curr.right - orig.right) >= 1)
      {
        ignore_clk = TRUE;
        BringWindowToTop(attachedto);
      }
      else
      {
        ignore_clk = FALSE;
        SetWindowPos(attachedto, insert_after, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
      }
    }

    if (!ignore_clk && g_duel_modal_action_active && card_is_valid_for_leftclick(hwnd))
    {
      ldoubleclicked = saw_dblclk;
      card_leftclick(hwnd);
    }
    return 0;
  }

  case 0x432: // redraw title
    if (!IsWindowVisible(hwnd))
      return 0;

    player = GetWindowLong(hwnd, cardclass_offset_player);
    card = GetWindowLong(hwnd, cardclass_offset_card);
    if (card == -1 && player != -1)
      return 0;


    card_instance_t *stashed = (card_instance_t *)GetWindowLongPtr(hwnd, cardclass_offset_instance_copy);
    memcpy_displayed_inst_and_ext(&xactual, player, card);
    if (!card_instances_should_be_displayed_identically(stashed, actual) ||
        (option_ShowAbilitiesOnCards && !card_instances_will_have_same_icons(stashed, actual)))
    {
      InvalidateRect(hwnd, 0, 0);
      return 0;
    }

    if (stashed->unknown0x70 == actual->unknown0x70) // highlight color
      return 0;

    if (actual->unknown0x70 == 0)
    {
      /* i.e., the default color - in modern frames, this is drawn without a shadow, while
       * can-activate/ must-activate are drawn with one, so always redraw the whole card if the new
       * color is default */
      InvalidateRect(hwnd, 0, 0);
      return 0;
    }

    if ((actual->state & STATE_TAPPED) || actual->internal_card_id == -1)
    {
      InvalidateRect(hwnd, 0, 0);
      return 0;
    }

    int csvid = cards_data[actual->internal_card_id].id;
    if (csvid >= 901 && csvid <= 907)
    {
      InvalidateRect(hwnd, 0, 0);
      return 0;
    }

    HDC hdc = GetDC(hwnd);
    set_palette_and_stretch_mode(hdc);
    RECT r;
    GetClientRect(hwnd, &r);
    int controlled_by_owner = !(actual->state & STATE_OWNED_BY_OPPONENT) == !player;
    uint32_t title_hilit = actual->unknown0x70;
    const card_ptr_t *cp = cards_ptr[csvid];
    uint16_t version = (unsigned)(cp->id - 901) < 7 ? actual->display_pic_num
                                                    : get_card_image_number(cp->id, player, card);
    DrawSmallCardTitle(hdc, &r, cp->name, title_hilit, controlled_by_owner | 0x8, cp, player, card,
                       version);
    ReleaseDC(hwnd, hdc);
    stashed->unknown0x70 = actual->unknown0x70;

    return 0;

  case 0x437: // tooltips
      ;
    char tooltip[100];
    tooltip[0] = 0;

    player = GetWindowLongA(hwnd, cardclass_offset_player);
    card = GetWindowLongA(hwnd, cardclass_offset_card);
    POINT pt;
    pt.x = LOWORD(lparam);
    pt.y = HIWORD(lparam);

    if (player != -1 && card == -1)
      strcpy(tooltip, gs_cuecard_smallcard_damage_to_player); // CUECARD_SMALLCARD[0] = Damage to player
    else
    {
      RECT client_rect, rect;
      GetClientRect(hwnd, &client_rect);

      memcpy_displayed_inst_and_ext(&xactual, player, card);
      card_instance_t *instance = actual;

      if (instance->state & STATE_TAPPED)
      {
        int rotate = pt.x;
        pt.x = pt.y;
        pt.y = client_rect.bottom - rotate;
      }

      const char *ability_tooltip;

      if (((instance->untap_status & (UNTAP_STATUS_COULD_UNTAP | UNTAP_STATUS_WILL_UNTAP)) ==
           (UNTAP_STATUS_COULD_UNTAP | UNTAP_STATUS_WILL_UNTAP)) &&
          (get_will_untap_overlay_rect(&rect, &client_rect), // copy_untap_status_rect()
           PtInRect(&rect, pt)))
        strcpy(tooltip, gs_cuecard_smallcard_will_untap); // CUECARD_SMALLCARD[1] = This card will untap
      else if ((ability_tooltip =
                    get_name_for_ability_icon_at_point(&client_rect, player, card, pt.x, pt.y)))
      {
        /* Replace detection of ability icon tooltips.  Magic.exe inlines the logic to get an index
         * into Text.res::ABILITYWORDS, (which, much later, it dereferences), or -1 if the mouse
         * isn't over an ability icon.  We instead put it all into one function,
         * get_name_for_ability_icon_at_point(), which returns either the strings or NULL.
         * get_name_for_ability_icon_at_point() also checks option_ShowAbilitiesOnCards and works
         * correctly for the icons on damage cards, both of which the exe version neglects to do. */

        strcpy(tooltip, ability_tooltip);
      }
      else if (instance->damage_on_card > 0 &&
               (get_damage_overlay_rect(&rect, &client_rect), // copy_damage_rect()
                PtInRect(&rect, pt)))
        sprintf(tooltip, gs_cuecard_smallcard_damage,
                instance->damage_on_card); // CUECARD_SMALLCARD[2] = Damage: %d
      else if (instance->special_counters_byte > 0 &&
               (copy_special_counter_rect(
                    &rect, &client_rect, instance->special_counters_byte), // copy_special_counter_rect()
                PtInRect(&rect, pt)))
        get_counter_name_by_type(tooltip, instance->special_counter_type,
                                 instance->special_counters_byte);
      else if (instance->counters2 && 90 * client_rect.bottom / 256 < pt.y &&
               pt.y < 159 * client_rect.bottom / 256 &&
               client_rect.left + 2 * (client_rect.right - client_rect.left) / 3 <= pt.x)
        get_counter_name_by_type(tooltip, BYTE0(instance->targets[18].player), instance->counters2);
      else if (instance->counters3 && 90 * client_rect.bottom / 256 < pt.y &&
               pt.y < 159 * client_rect.bottom / 256 &&
               client_rect.left + (client_rect.right - client_rect.left) / 3 <= pt.x &&
               pt.x < client_rect.left + 2 * (client_rect.right - client_rect.left) / 3)
        get_counter_name_by_type(tooltip, BYTE1(instance->targets[18].player), instance->counters3);
      else if (instance->counters4 && 90 * client_rect.bottom / 256 < pt.y &&
               pt.y < 159 * client_rect.bottom / 256 &&
               pt.x < client_rect.left + (client_rect.right - client_rect.left) / 3)
        get_counter_name_by_type(tooltip, BYTE2(instance->targets[18].player), instance->counters4);
      else if (instance->counters5 && 53 * client_rect.bottom / 100 < pt.y &&
               pt.y < 89 * client_rect.bottom / 100 &&
               (client_rect.right + client_rect.left) / 2 <= pt.x)
        get_counter_name_by_type(tooltip, BYTE3(instance->targets[18].player), instance->counters5);
      else if ((instance->counters_byte || instance->counters_m1m1) &&
               53 * client_rect.bottom / 100 < pt.y && pt.y < 89 * client_rect.bottom / 100 &&
               pt.x < (client_rect.right + client_rect.left) / 2)
      {
        if (instance->counters_m1m1 == 0)
          get_counter_name_by_type(tooltip, COUNTER_P1_P1, instance->counters_byte);
        else if (instance->counters_byte == 0)
          get_counter_name_by_type(tooltip, COUNTER_M1_M1, instance->counters_m1m1);
        else
        {
          char m1m1[100];
          get_counter_name_by_type(m1m1, COUNTER_M1_M1, instance->counters_m1m1);
          char p1p1[100];
          get_counter_name_by_type(p1p1, COUNTER_P1_P1, instance->counters_byte);
          scnprintf(tooltip, 100, "%s; %s", m1m1, p1p1);
        }
      }
      else if (!(instance->state & STATE_OWNED_BY_OPPONENT) != !player &&
               pt.y < 12 * client_rect.bottom / 100)
        strcpy(tooltip,
               gs_cuecard_smallcard_not_controlled_by_owner); // CUECARD_SMALLCARD[3] = Card is not controlled by owner
      else if (5 * client_rect.right / 100 < pt.x && 95 * client_rect.right / 100 > pt.x &&
               15 * client_rect.bottom / 100 < pt.y && 95 * client_rect.bottom / 100 > pt.y)
      {
        if (instance->state & (STATE_TARGETTED | STATE_CANNOT_TARGET))
        {
          switch (instance->state & (STATE_TARGETTED | STATE_CANNOT_TARGET))
          {
          case STATE_TARGETTED | STATE_CANNOT_TARGET:
            strcpy(tooltip, gs_cuecard_smallcard_target_cannot_target_again);
            break; // CUECARD_SMALLCARD[6] = Is a target, can't target again
          case STATE_TARGETTED:
            strcpy(tooltip, gs_cuecard_smallcard_is_target);
            break; // CUECARD_SMALLCARD[4] = Is a target
          case STATE_CANNOT_TARGET:
            strcpy(tooltip, gs_cuecard_smallcard_cannot_target);
            break; // CUECARD_SMALLCARD[5] = Can't target this
          }
        }
        else if (instance->kill_code == KILL_DESTROY)
          strcpy(tooltip, gs_cuecard_smallcard_dying); // CUECARD_SMALLCARD[7] = Dying
        else
        {
          int is_summonsick = ((instance->state & STATE_SUMMONSICK_BOTH) &&
                               (option_ShowAllCardsSummonSickness ||
                                (cards_data[instance->internal_card_id].type & TYPE_CREATURE)));
          int is_phased = instance->state & STATE_OUBLIETTED;
          if (is_summonsick && is_phased)
            sprintf(tooltip, "%s, %s",
                    gs_cuecard_smallcard_summoning_sickness,  // CUECARD_SMALLCARD[8] = Summoning sickness
                    gs_cuecard_smallcard_phased); // CUECARD_SMALLCARD[9] = Phased
          else if (is_summonsick)
            strcpy(tooltip, gs_cuecard_smallcard_summoning_sickness); // CUECARD_SMALLCARD[8] = Summoning sickness
          else if (is_phased)
            strcpy(tooltip, gs_cuecard_smallcard_phased); // CUECARD_SMALLCARD[9] = Phased
        }
      }
    }

    if (tooltip[0])
      strcpy((char *)wparam, tooltip);

    if (option_Layout != 2)
      SendMessageA(hwnd, WM_COMMAND, 0x6E, 0);
    return tooltip[0] != 0;
  }

  return wndproc_CardClass(hwnd, msg, wparam, lparam); // wndproc_CardClass()
}

/* October 2022 deck-dialog hook: disjoint DWARF body, 0x2657b00/0x2710000. */
INT_PTR __stdcall dlgproc_show_deck_hook(HWND hdlg, UINT msg, WPARAM wparam, LPARAM lparam)
{
  DLGPROC original = dlgfunc_show_deck;
  if (msg == WM_INITDIALOG)
  {
    INT_PTR result = original(hdlg, msg, wparam, lparam);
    SetWindowPos(hdlg, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    return result;
  }
  if (msg == WM_KEYDOWN && (wparam == VK_END || wparam == VK_HOME))
  {
    SendMessageA(hdlg, WM_VSCROLL, wparam == VK_END ? SB_BOTTOM : SB_TOP, 0);
    return TRUE;
  }
  if (msg == WM_LBUTTONDOWN)
    return FALSE;
  if (msg == WM_VSCROLL || msg == WM_MOUSEWHEEL)
  {
    int pos = GetScrollPos(hdlg, SB_VERT);
    int minpos, maxpos;
    RECT r;
    GetScrollRange(hdlg, SB_VERT, &minpos, &maxpos);
    GetClientRect(hdlg, &r);
    int hgt_per_card = g_showlist_scroll_max + g_showlist_card_width;
    int newpos = pos;
    if (msg == WM_MOUSEWHEEL)
      newpos -= hgt_per_card * ((short)HIWORD(wparam) / WHEEL_DELTA);
    else
    {
      switch (LOWORD(wparam))
      {
        case SB_LINEUP: newpos -= hgt_per_card; break;
        case SB_LINEDOWN: newpos += hgt_per_card; break;
        case SB_PAGEUP: newpos -= r.bottom - g_showlist_card_width; break;
        case SB_PAGEDOWN: newpos += r.bottom - g_showlist_card_width; break;
        case SB_THUMBPOSITION:
        case SB_THUMBTRACK: newpos = HIWORD(wparam); break;
        case SB_TOP: newpos = minpos; break;
        case SB_BOTTOM: newpos = maxpos; break;
      }
    }
    if (newpos < minpos)
      newpos = minpos;
    if (newpos > maxpos)
      newpos = maxpos;
    ScrollWindow(hdlg, 0, pos - newpos, NULL, NULL);
    SetScrollPos(hdlg, SB_VERT, newpos, TRUE);
    return TRUE;
  }
  return original(hdlg, msg, wparam, lparam);
}

LRESULT __stdcall wndproc_MainClass_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
  if (msg == WM_COMMAND && LOWORD(wparam) >= 0x26b && LOWORD(wparam) <= 0x26e)
  {
    if (!debug_mode)
      return 0;
    int cmd = LOWORD(wparam);
    int player = cmd == 0x26b || cmd == 0x26d ? HUMAN : AI;
    int onto_bf = cmd == 0x26b || cmd == 0x26c;
    char *prompt = onto_bf ? (player == HUMAN ? "Pick a card to put on battlefield"
                                              : "Pick a card to put on opponent's battlefield")
                           : (player == HUMAN ? "Pick a card to put in your hand"
                                              : "Pick a card to put in opponent's hand");
    type_t allowable_types = (onto_bf ? TYPE_PERMANENT : TYPE_NONEFFECT) | TARGET_TYPE_PLANESWALKER;
    int csvid = choose_a_card_allow_cancel_with_defaults(
        prompt, COLOR_TEST_ANY, allowable_types, debug_addcard_last_color, debug_addcard_last_type);
    choose_a_card_get_last_options(&debug_addcard_last_color, &debug_addcard_last_type);
    if (csvid < 0)
      return 0;
    int iid = get_internal_card_id_from_csv_id(csvid);
    int old_phasestopper = option_PhaseStoppers[current_turn][current_phase];
    option_PhaseStoppers[current_turn][current_phase] &= ~1;
    int added = add_card_to_hand(player, iid);
    if (added != -1)
    {
      update_rules_engine(check_card_for_rules_engine(iid));
      if (onto_bf)
        put_into_play(player, added);
    }
    option_PhaseStoppers[current_turn][current_phase] = old_phasestopper;
    TENTATIVE_redisplay_all(0, 0xff);
    return 0;
  }
  return wndproc_MAGICGAME_MainClass(hwnd, msg, wparam, lparam);
}

//[[[ display experience counters
#define copy_opponent_name_until_dash		copy_opponent_name_prefix
#define stretchblt_with_transparency_where_stencil_is_right_half	draw_masked_bitmap_left_half_to_rect

static HBITMAP get_bmp_energy(void)
{
  static HBITMAP bmp_energy_pic = NULL;
  if (!bmp_energy_pic)
    {
      char path[264];
      sprintf(path, "%s\\energy.pic", path_CardArt);
      bmp_energy_pic = read_graphics_file(path);
      premultiply_alpha_hbitmap(bmp_energy_pic);
    }
  return bmp_energy_pic;
}

static HBITMAP get_bmp_experience(void)
{
  static HBITMAP bmp_experience_pic = NULL;
  if (!bmp_experience_pic)
    {
      char path[264];
      sprintf(path, "%s\\exper.pic", path_CardArt);
      bmp_experience_pic = read_graphics_file(path);
      premultiply_alpha_hbitmap(bmp_experience_pic);
    }
  return bmp_experience_pic;
}

static void paint_one_counter_type(HDC hdc, int width, int height, HBITMAP bmp, int num_counters, void (*blt_fn)(HDC, RECT*, HBITMAP))
{
  // Is this ever overengineered.
  int counter_width = width;
  int counter_height = (4 * height) / 3;
  if (num_counters <= 12)
    {
      counter_width /= 4;
      counter_height /= 4;	// height/3
    }
  else if (num_counters <= 15)
    {
      counter_width /= 5;
      counter_height /= 5;	// 4height/15: < 1/3
    }
  else if (num_counters <= 24)
    {
      counter_width /= 6;
      counter_height /= 6;	// 4height/18: < 1/4
    }
  else if (num_counters <= 35)
    {
      counter_width /= 7;
      counter_height /= 7;	// 4height/21: < 1/5
    }
  else if (num_counters <= 48)
    {
      counter_width /= 8;
      counter_height /= 8;	// height/6
    }
  else if (num_counters <= 54)
    {
      counter_width /= 9;
      counter_height /= 9;	// 4height/27: < 1/6
    }
  else if (num_counters <= 70)
    {
      counter_width /= 10;
      counter_height /= 10;	// 4height/30: < 1/7
    }
  else if (num_counters <= 88)
    {
      counter_width /= 11;
      counter_height /= 11;	// 4height/33: < 1/8
    }
  else if (num_counters <= 108)
    {
      counter_width /= 12;
      counter_height /= 12;	// height/9
    }
  else if (num_counters <= 117)
    {
      counter_width /= 13;
      counter_height /= 13;	// 4height/39: < 1/9
    }
  else if (num_counters <= 140)
    {
      counter_width /= 14;
      counter_height /= 14;	// 4height/42: < 1/10
    }
  else if (num_counters <= 165)
    {
      counter_width /= 15;
      counter_height /= 15;	// 4height/45: < 1/11
    }
  else if (num_counters <= 192)
    {
      counter_width /= 16;
      counter_height /= 16;	// height/12
    }
  else if (num_counters <= 204)
    {
      counter_width /= 17;
      counter_height /= 17;	// 4height/51: < 1/12
    }
  else if (num_counters <= 234)
    {
      counter_width /= 18;
      counter_height /= 18;	// 4height/54: < 1/13
    }
  else	// up to 266
    {
      counter_width /= 19;
      counter_height /= 19;	// 4height/57: < 1/14
    }

  int x = 0;
  int y = 0;
  RECT rc;
  int i;
  for (i = 0; i < num_counters; ++i)
    {
      SetRect(&rc, x, y, x + counter_width, y + counter_height);
      blt_fn(hdc, &rc, bmp);
      x += counter_width;
      if (x + counter_width > width)
		{
		  x = 0;
		  y += counter_height;
		}
    }
}

static void paint_half_of_two_counter_types(HDC hdc, int width, int height, int offset_x,
											HBITMAP bmp, int num_counters, void (*blt_fn)(HDC, RECT*, HBITMAP))
{
  int counter_width = width;
  int counter_height = (4 * height) / 3;
  // width is halved for this, hence e.g. /10 becomes 5 across
  if (num_counters <= 6)
    {
      counter_width /= 4;
      counter_height /= 4;	// height/3
    }
  else if (num_counters <= 12)
    {
      counter_width /= 6;
      counter_height /= 6;	// 4height/18: < 1/4
    }
  else if (num_counters <= 24)
    {
      counter_width /= 8;
      counter_height /= 8;	// height/6
    }
  else if (num_counters <= 35)
    {
      counter_width /= 10;
      counter_height /= 10;	// 4height/30: < 1/7
    }
  else if (num_counters <= 54)
    {
      counter_width /= 12;
      counter_height /= 12;	// height/9
    }
  else if (num_counters <= 70)
    {
      counter_width /= 14;
      counter_height /= 14;	// 4height/42: < 1/10
    }
  else if (num_counters <= 96)
    {
      counter_width /= 16;
      counter_height /= 16;	// height/12
    }
  else if (num_counters <= 117)
    {
      counter_width /= 18;
      counter_height /= 18;	// 4height/54: < 1/13
    }
  else if (num_counters <= 150)
    {
      counter_width /= 20;
      counter_height /= 20;	// height/15
    }
  else if (num_counters <= 176)
    {
      counter_width /= 22;
      counter_height /= 22;	// 4height/66: < 1/16
    }
  else if (num_counters <= 216)
    {
      counter_width /= 24;
      counter_height /= 24;	// height/18
    }
  else if (num_counters <= 247)
    {
      counter_width /= 26;
      counter_height /= 26;	// 4height/78: < 1/19
    }
  else // up to 294
    {
      counter_width /= 28;
      counter_height /= 28;	// height/21
    }

  int x = 0;
  int y = 0;
  RECT rc;
  int i;
  width /= 2;
  for (i = 0; i < num_counters; ++i)
    {
      SetRect(&rc, offset_x + x, y, offset_x + x + counter_width, y + counter_height);
      blt_fn(hdc, &rc, bmp);
      x += counter_width;
      if (x + counter_width > width)
		{
		  x = 0;
		  y += counter_height;
		}
    }
}

static void paint_quarter_of_four_counter_types(HDC hdc, int width, int height, int offset_x, int offset_y,
												HBITMAP bmp, int num_counters, void (*blt_fn)(HDC, RECT*, HBITMAP))
{
  int counter_width = width;
  int counter_height = (4 * height) / 3;
  // width and width are 1/2 for this, hence e.g. /10 becomes 5 across and /3 becomes 1.5 high
  if (num_counters <= 2)
	{
	  counter_width /= 4;
	  counter_height /= 4;      // 4height/6 < 1/1
	}
  else if (num_counters <= 6)
	{
	  counter_width /= 6;
	  counter_height /= 6;      // 4height/9: < 1/2
	}
  else if (num_counters <= 12)
	{
	  counter_width /= 8;
	  counter_height /= 8;      // height/3
	}
  else if (num_counters <= 15)
	{
	  counter_width /= 10;
	  counter_height /= 10;     // 4height/15: < 1/3
	}
  else if (num_counters <= 24)
	{
	  counter_width /= 12;
	  counter_height /= 12;     // 2height/9: < 1/4
	}
  else if (num_counters <= 35)
	{
	  counter_width /= 14;
	  counter_height /= 14;     // 4height/21: < 1/5
	}
  else if (num_counters <= 48)
	{
	  counter_width /= 16;
	  counter_height /= 16;     // height/6
	}
  else if (num_counters <= 54)
	{
	  counter_width /= 18;
	  counter_height /= 18;     // 4height/27: < 1/6
	}
  else if (num_counters <= 70)
	{
	  counter_width /= 20;
	  counter_height /= 20;     // 4height/30: < 1/7
	}
  else if (num_counters <= 88)
	{
	  counter_width /= 22;
	  counter_height /= 22;     // 4height/33: < 1/8
	}
  else if (num_counters <= 108)
	{
	  counter_width /= 24;
	  counter_height /= 24;     // height/9
	}
  else if (num_counters <= 117)
	{
	  counter_width /= 26;
	  counter_height /= 26;     // 4height/39: < 1/9
	}
  else if (num_counters <= 140)
	{
	  counter_width /= 28;
	  counter_height /= 28;     // 4height/42: < 1/10
	}
  else if (num_counters <= 165)
	{
	  counter_width /= 30;
	  counter_height /= 26;     // 4height/45: < 1/11
	}
  else if (num_counters <= 192)
	{
	  counter_width /= 32;
	  counter_height /= 28;     // height/12
	}
  else if (num_counters <= 204)
	{
	  counter_width /= 34;
	  counter_height /= 26;     // 4height/51: < 1/12
	}
  else if (num_counters <= 234)
	{
	  counter_width /= 36;
	  counter_height /= 28;     // 4height/54: < 1/13
	}
  else  // up to 266
	{
	  counter_width /= 38;
	  counter_height /= 26;     // 4height/57: < 1/14
	}

  int x = 0;
  int y = 0;
  RECT rc;
  width /= 2;
  int i;
  for (i = 0; i < num_counters; ++i)
	{
	  SetRect(&rc, offset_x + x, offset_y + y, offset_x + x + counter_width, offset_y + y + counter_height);
	  blt_fn(hdc, &rc, bmp);
	  x += counter_width;
	  if (x + counter_width > width)
		{
		  x = 0;
		  y += counter_height;
		}
	}
}

static void paint_two_counter_types(HDC hdc, int width, int height,
									HBITMAP bmp1, int num_counters1, void (*blt_fn1)(HDC, RECT*, HBITMAP),
									HBITMAP bmp2, int num_counters2, void (*blt_fn2)(HDC, RECT*, HBITMAP))
{
  paint_half_of_two_counter_types(hdc, width, height,         0, bmp1, num_counters1, blt_fn1);
  paint_half_of_two_counter_types(hdc, width, height, width / 2, bmp2, num_counters2, blt_fn2);
}

static void paint_three_counter_types(HDC hdc, int width, int height,
									  HBITMAP bmp1, int num_counters1, void (*blt_fn1)(HDC, RECT*, HBITMAP),
									  HBITMAP bmp2, int num_counters2, void (*blt_fn2)(HDC, RECT*, HBITMAP),
									  HBITMAP bmp3, int num_counters3, void (*blt_fn3)(HDC, RECT*, HBITMAP))
{
  paint_quarter_of_four_counter_types(hdc, width, height, 0,          0, bmp1, num_counters1, blt_fn1);
  paint_half_of_two_counter_types(hdc, width, height, width / 2, bmp2, num_counters2, blt_fn2);
  paint_quarter_of_four_counter_types(hdc, width, height, 0, height / 2, bmp3, num_counters3, blt_fn3);
}

typedef enum
{
  PCT_0				= 0,
  PCT_POISON		= 0x1,
  PCT_ENERGY		= 0x2,
  PCT_EXPERIENCE	= 0x4,

  // All combinations, so the compiler will warn if we forget one.
  PCT_3 = 0x3,
  PCT_5 = 0x5,
  PCT_6 = 0x6,
  PCT_7 = 0x7,
} PlayerCounterTypes;

STATIC_ASSERT(sizeof(PlayerCounters) == sizeof(int), PlayerCounters_wrong_size);

void paint_player_counters(HDC hdc, int width, int height, int player_counters_cast_to_int)
{
  PlayerCounters counters;
  // This gets optimized to a no-op, but is required for strict aliasing
  memcpy(&counters, &player_counters_cast_to_int, sizeof(int));

  PlayerCounterTypes pct = ((counters.poison_ > 0 ? PCT_POISON : PCT_0)
							| (counters.energy_ > 0 ? PCT_ENERGY : PCT_0)
							| (counters.experience_ > 0 ? PCT_EXPERIENCE : PCT_0));

  switch (pct)
	{
      case PCT_0:
		break;

      case PCT_POISON:
		paint_one_counter_type(hdc, width, height, bmp_poison_pic, counters.poison_,
							   stretchblt_with_transparency_where_stencil_is_right_half);
		break;
      case PCT_EXPERIENCE:
        paint_one_counter_type(hdc, width, height, get_bmp_experience(), counters.experience_, stretchblt_bmp);
		break;
      case PCT_ENERGY:
		paint_one_counter_type(hdc, width, height, get_bmp_energy(), counters.energy_, stretchblt_bmp);
		break;

      case PCT_POISON | PCT_ENERGY:
		paint_two_counter_types(hdc, width, height,
								bmp_poison_pic, counters.poison_,
									stretchblt_with_transparency_where_stencil_is_right_half,
								get_bmp_energy(), counters.energy_, stretchblt_bmp);
		break;
      case PCT_POISON | PCT_EXPERIENCE:
		paint_two_counter_types(hdc, width, height,
								bmp_poison_pic, counters.poison_,
									stretchblt_with_transparency_where_stencil_is_right_half,
								get_bmp_experience(), counters.experience_, stretchblt_bmp);
		break;
      case PCT_ENERGY | PCT_EXPERIENCE:
		paint_two_counter_types(hdc, width, height,
								get_bmp_energy(), counters.energy_, stretchblt_bmp,
								get_bmp_experience(), counters.experience_, stretchblt_bmp);
		break;

      case PCT_POISON | PCT_ENERGY | PCT_EXPERIENCE:
		paint_three_counter_types(hdc, width, height,
								  bmp_poison_pic, counters.poison_,
									stretchblt_with_transparency_where_stencil_is_right_half,
								  get_bmp_energy(), counters.energy_, stretchblt_bmp,
								  get_bmp_experience(), counters.experience_, stretchblt_bmp);
		break;
	}
}

LRESULT __stdcall wndproc_LifeClass_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
  switch (msg)
    {
      // Also, part of WM_PAINT is replaced with a call to paint_player_counters() above.

      case WM_USER + 0x37:	// hover
		;
		char dest[300];	// so there's no worries of overflow here
		*dest = 0;
		char* p = dest;

		if (hwnd == hwnd_LifeClass_player)
		  p += sprintf(p, "Your life: ");
		else
		  {
			copy_opponent_name_until_dash(p);
			while (*p)
			  ++p;
			p += sprintf(p, "'s life: ");
		  }

		if (GetWindowLong(hwnd, lifeclass_offset_liched))
		  p += sprintf(p, "LICH");
		else
		  p += sprintf(p, "%ld", GetWindowLong(hwnd, lifeclass_offset_life));

		int stored_player_counters_cast_to_int = GetWindowLong(hwnd, lifeclass_offset_player_counters);
		PlayerCounters stored_player_counters;
		// This gets optimized to a no-op, but is required for strict aliasing
		memcpy(&stored_player_counters, &stored_player_counters_cast_to_int, sizeof(int));

		if (stored_player_counters.poison_)
		  p += sprintf(p, " Poison counters: %d", stored_player_counters.poison_);
		if (stored_player_counters.energy_)
		  p += sprintf(p, " Energy counters: %d", stored_player_counters.energy_);
		if (stored_player_counters.experience_)
		  p += sprintf(p, " Experience counters: %d", stored_player_counters.experience_);

		dest[99] = 0;	// actual maximum length

		strcpy((char*)wparam, dest);
		return 1;
    }
  return wndproc_MAGICGAME_LifeClass(hwnd, msg, wparam, lparam);	// wndproc_LifeClass()
}
//]]]

#define smallcard_width		g_showlist_smallcard_width
#define smallcard_height	g_showlist_smallcard_height

int set_smallcard_size(int mainwindow_width)
{
  int setting_smallcard_size;
  read_settings();	// Since this function is usually called before the others that call read_settings() (pregame() and after_load_game())
  /* Read each time: the settings screen can change it during a duel. */
  setting_smallcard_size = get_setting(SETTING_SMALLCARD_SIZE);
  if (setting_smallcard_size == 0)	// set to default
	setting_smallcard_size = -8;

  int sz = setting_smallcard_size;
  if (sz < 0)
    sz = mainwindow_width / -sz;

  smallcard_width = smallcard_height = sz;

  return sz;
}

void update_hand_window(HWND hwnd)
{
  int num_cards;
  HWND* card_hwnds;

  /* This entry can be reached before set_smallcard_size() in the static host.
   * Ensure defaults such as SETTING_HAND_SIZE are installed before using
   * them to decide how many card windows should be visible. */
  read_settings();num_cards = GetWindowLong(hwnd, 4);
   card_hwnds = (HWND *)GetWindowLongPtr(hwnd, 0);

  int v19, v22, v2, v3;
  calculate_hand_window_layout(smallcard_width, smallcard_height,
								 GetWindowLong(hwnd, 8),
								 GetWindowLong(hwnd, 12),
								 GetWindowLong(hwnd, 16),
								 GetWindowLong(hwnd, 20),
								 &v19, &v22, &v2, &v3);

  int hand_window_width = smallcard_width + 2*(v2 + v3);
  int hand_window_height = v19 + v22;

  if (hwnd == hwnd_HandClass_player	// hwnd_HandClass_player
	  || (hwnd == hwnd_HandClass_opponent	// hwnd_HandClass_opponent
		  && ((g_duel_state_008cfd20 & 2) || g_opponent_hand_window_update_flag)))
	{
	  int cards_to_show = MIN(num_cards, get_setting(SETTING_HAND_SIZE));

	  if (cards_to_show > 0)
		{
		  int offset = g_hand_window_card_vertical_offset;

		  hand_window_height += smallcard_height + offset * (cards_to_show - 1);

		  int x = v2 + v3;
		  int y = hand_window_height - v22 - smallcard_height;
		  int j = GetWindowLong(hwnd, 28);
		  HWND hwnd_after = NULL;

		  int i;
		  for (i = 1; i <= cards_to_show; ++i)
			{
			  MoveWindow(card_hwnds[j], x, y, smallcard_width, smallcard_height, 1);

			  if (hwnd_after)
				SetWindowPos(card_hwnds[j], hwnd_after, 0, 0, 0, 0, SWP_NOSIZE|SWP_NOMOVE);
			  else
				BringWindowToTop(card_hwnds[j]);

			  hwnd_after = card_hwnds[j];

			  if (--j < 0)
				j = num_cards - 1;

			  y -= offset;
			}

		  for (i = cards_to_show; i < num_cards; ++i)
			{
			  MoveWindow(card_hwnds[j], -1, -1, 0, 0, 1);

			  if (--j < 0)
				j = num_cards - 1;
			}
		}
	  UpdateWindow(hwnd);
	  SetWindowPos(hwnd, 0, 0, 0, hand_window_width, hand_window_height, SWP_NOZORDER|SWP_NOMOVE);
	}
  else
	{
	  int i;
	  for (i = 0; i < num_cards; ++i)
		MoveWindow(card_hwnds[i], -1, -1, 0, 0, 1);
	  SetWindowPos(hwnd, 0, 0, 0, hand_window_width, hand_window_height, SWP_NOZORDER|SWP_NOMOVE);
	}
}

// Sound effects.  Somewhat misplaced here, but this is as close as Manalink comes to "UI"
static const char* wav_filenames[WAV_HIGHEST + 1] =
{
  "artifact.wav",
  "buried.wav",
  "draw.wav",
  "enchant.wav",
  "endphase.wav",
  "endturn.wav",
  "instant.wav",
  "interupt.wav",
  "GREY.wav",
  "BLACK.wav",
  "BLUE.wav",
  "GREEN.wav",
  "RED.wav",
  "WHITE.wav",
  "lifeloss.wav",
  "sacrfice.wav",
  "sorcery.wav",
  "summon.wav",
  "tap.wav",
  "untap.wav",
  "attack2.wav",
  "block2.wav",
  "damage.wav",
  "destroy.wav",
  "discard.wav",
  "kill.wav",
  "regen.wav",
  "BLACKRED.wav",
  "GREENBLACK.wav",
  "WHITERED.wav",
  "WHITEGREEN.wav",
  "BLACKWHITE.wav",
  "GREENRED.wav",
  "GREENBLUE.wav",
  "WHITEBLUE.wav",
  "BLUEBLACK.wav",
  "REDBLUE.wav",
  "counter.wav",
  "fastfx.wav",
  "changec.wav",
  "changet.wav",
  "control.wav",
  "manaburn.wav",
  "shuffle.wav",
  "shell_loseduel.wav",
  "shell_winduel.wav",
  "aswanjag.wav",
  "callgrav.wav",
  "faerdrag.wav",
  "gembazar.wav",
  "necrazar.wav",
  "polkamix.wav",
  "pandora.wav",
  "prsmdrag.wav",
  "pwrstrgl.wav",
  "catatap.wav",
  "orcart.wav",
  "whimsy.wav",
  "rainbowk.wav",
  "toss.wav",
  "shell_shandalar.wav",
  "shell_tooltime.wav",
  "shell_helpme.wav",
  "shell_hallofrecords.wav",
  "shell_duelmenow.wav",
  "exp1_openfoil.wav",
  "exp1_openbox.wav",
  "exp1_outofpack.wav",
  "exp1_backinpack.wav",
  "Bloodthirst.wav",
  "Devour.wav",
  "Monstrosity.wav",
  "Evolve.wav",
  "Plus_Counter.wav",
  "Minus_Counter.wav",
  "Mill.wav",
  "Raise_Dead.wav",
  "Bushido.wav",
  "Equip.wav",
  "LifeGain.wav",
  "Transform.wav",
  "Scheme.wav",
  "Monarch.wav",
  "Ascend.wav",
  "Snow.wav",
  "Poison.wav",
  "Energy_plus.wav",
  "Energy_minus.wav",
  "Dice.wav",
};

int play_sound_effect(wav_t soundnum)
{
  if (duel_host_is_headless()) return 0;
  if (MANALINKEH_IS_AI_SPECULATING())
    return 0;

  typedef struct
  {
    int volume;
    int frequency;
    int field_8;
    int field_C;
    int field_10;
    int field_14;
    int soundnum;
    int field_1C;
  } sound_t;

  sound_t snd;
  snd.volume = 400;
  snd.frequency = 0;
  snd.field_8 = 0;
  snd.field_C = 0;
  snd.field_10 = 0;
  snd.field_14 = 0;
  snd.soundnum = soundnum;
  snd.field_1C = 0;

  if (soundnum >= WAV_ASWANJAG && soundnum <= WAV_TOSS)
  {
    if (soundnum == WAV_CATATAP)
      snd.field_14 = -1;
    else
      snd.field_1C |= 4;
  }
  else if (soundnum == WAV_DICE)
    snd.volume = 300;

  wav_t adj_soundnum = soundnum;
  if (!sound_is_loaded(soundnum, &adj_soundnum)) // call_IsSndLoaded()
  {
    char path[300];
    strcpy(path, global_duelsounds_path); // path_DuelSounds
    strcat(path, "\\");
    strcat(path, wav_filenames[soundnum]);
    sound_load(path, adj_soundnum, &snd); // call_LoadSnd()
  }

  sound_play(adj_soundnum, &snd); // call_PlaySnd()

  return 1;
}

int get_displayed_pic_num_and_pic_csv_id_of_parent_playercard(target_t* ret_parent, int player, int card)
{
  if (player < 0 || player > 1
	  || card < 0 || card >= 150)
	{
	  ret_parent->player = ret_parent->card = -1;
	  return -1;
	}

  card_instance_t* inst = get_displayed_card_instance(player, card);
  ret_parent->player = inst->parent_controller;
  ret_parent->card = inst->parent_card;

  int csvid = inst->display_pic_csv_id;
  int num = get_card_image_number(csvid, inst->parent_controller, inst->parent_card);
  return ((num << 16) & 0xFFFF0000) | (csvid & 0xFFFF);
}

#define path_DuelArt		global_duelart_path
void load_startduel_assets(HGDIOBJ* a1, COLORREF* a2, HGDIOBJ* a3, HGDIOBJ* a4, HGDIOBJ* a5, COLORREF* a6,
						   COLORREF* a7)
{
  char path[297];

  sprintf(path, "%s\\WINBK_StartDuel.bmp", path_DuelArt);
  *a1 = read_graphics_file(path);
  *a2 = 0;
  sprintf(path, "%s\\WINBK_StartDuelButtonNormal.bmp", path_DuelArt);
  *a3 = read_graphics_file(path);
  sprintf(path, "%s\\WINBK_StartDuelButtonDepressed.bmp", path_DuelArt);
  *a4 = read_graphics_file(path);
  sprintf(path, "%s\\WINBK_StartDuelButtonDisabled.pic", path_DuelArt);
  *a5 = read_graphics_file(path);
  *a6 = 0x1000001;
  *a7 = 0x10000BF;
}

void load_startduel_assets2(HGDIOBJ* a1, COLORREF* a2, HGDIOBJ* a3, HGDIOBJ* a4, COLORREF* a5, COLORREF* a6)
{
  char path[297];

  sprintf(path, "%s\\WINBK_StartDuel2.bmp", path_DuelArt);
  *a1 = read_graphics_file(path);
  *a2 = 0;
  sprintf(path, "%s\\WINBK_StartDuelButtonNormal.bmp", path_DuelArt);
  *a3 = read_graphics_file(path);
  sprintf(path, "%s\\WINBK_StartDuelButtonDepressed.bmp", path_DuelArt);
  *a4 = read_graphics_file(path);
  *a5 = 0x1000001;
  *a6 = 0x10000BF;
}

// no need to link gdi32 just for this function when Magic.exe does it already anyway.
#define manalink_CreatePen			CreatePen
#define manalink_CreateSolidBrush	CreateSolidBrush
#define manalink_GetStockObject		GetStockObject
void load_endduel_assets(HGDIOBJ *a1, COLORREF *a2, COLORREF *a3, HBRUSH *a4, HPEN *a5, HPEN *a6, COLORREF *a7,
						 COLORREF *a8)
{
  char path[297];

  sprintf(path, "%s\\WINBK_EndDuel.bmp", path_DuelArt);
  *a1 = read_graphics_file(path);
  *a2 = 0x1000040u;
  *a3 = 0x1000040u;
  if (!(*a4 = manalink_CreateSolidBrush(0x100001Au)))
    *a4 = manalink_GetStockObject(GRAY_BRUSH);
  if (!(*a5 = manalink_CreatePen(0, 0, 0x100008Cu)))
    *a5 = manalink_GetStockObject(WHITE_PEN);
  if (!(*a6 = manalink_CreatePen(0, 0, 0x1000001u)))
    *a6 = manalink_GetStockObject(BLACK_PEN);
  *a7 = 0x1000040u;
  *a8 = 0x10000BFu;
}
#undef manalink_CreatePen
#undef manalink_CreateSolidBrush
#undef manalink_GetStockObject
#undef read_graphics_file
#undef path_DuelArt

/* The static application owns shutdown; the obsolete external MCU launcher is omitted. */
void copy_to_display_start(void)
{
  EnterCriticalSection(&critical_section_for_display);
  for (int player = 0; player < 2; ++player)
    for (int card = 0; card < 151; ++card)
      raw_displayed_card_instances[player][card].ext = &card_ext[player][card];
}

int copy_to_display_end(int any_changes)
{
  if (memcmp(disp_card_ext, card_ext, sizeof(card_ext)) != 0)
  {
    memcpy(disp_card_ext, card_ext, sizeof(card_ext));
    any_changes = 1;
  }
  for (int player = 0; player < 2; ++player)
    for (int card = 0; card < 151; ++card)
      raw_displayed_card_instances[player][card].ext = &disp_card_ext[player][card];
  LeaveCriticalSection(&critical_section_for_display);
  return any_changes;
}

void make_smallcard_visible(int player, int card)
{
  if (MANALINKEH_IS_AI_SPECULATING() || !in_play(player, card))
    return;

  HWND territory_hwnds[2] = { hwnd_TerritoryClass_player, hwnd_TerritoryClass_opponent };
  int i;
  for (i = 0; i < 2; ++i)
    {
      HWND terr = territory_hwnds[i];
      HWND* cards = (HWND*)GetWindowLongPtr(terr, territoryclass_offset_card_hwnds);
      int numcards = GetWindowLong(terr, territoryclass_offset_card_hwnd_length);
	  int j;
      for (j = 0; j < numcards; ++j)
		if (!IsWindowVisible(cards[j])
			&& card == GetWindowLong(cards[j], cardclass_offset_card)
			&& player == GetWindowLong(cards[j], cardclass_offset_player))
		  {
			ShowWindow(cards[j], SW_SHOW);
			return;
		  }
    }
}

void draw_smallcard_activation_card(HDC hdc, RECT *card_rect, int csvidraw, int player, int card,
                                    int parent_player, int parent_card)
{
  if (!hdc && !card_rect)
    return;

  card_instance_t *dispinst = get_displayed_card_instance(player, card);
  card_instance_t inst;
  EnterCriticalSection(&critical_section_for_display);
  memcpy(&inst, dispinst, sizeof(inst));
  LeaveCriticalSection(&critical_section_for_display);

  if (csvidraw == 906 && (int)inst.original_internal_card_id == iid_draw_a_card)
  {
    DrawCardBack(hdc, card_rect, 0);
    DrawSmallCardTitle(hdc, card_rect, str_Activation, 0, 1, NULL, -1, -1, 0);
    return;
  }

  card_ptr_t cp;
  memset(&cp, 0, sizeof(cp));

  cp.id = inst.display_pic_csv_id;
  uint16_t version = inst.display_pic_num;

  static char name[128];
  if (csvidraw == 906)
    strcpy(name, str_Activation);
  else
    name[0] = 0;

  cp.name = name;
  cp.full_name = name;
  cp.expansion = -1;
  cp.color = -1;
  cp.card_type = -1;
  cp.subtype1 = -1;
  cp.subtype2 = -1;
  cp.db_card_type_2 = -1;

  static char emptystr[1]; // Probably useless, but definitely harmless
  emptystr[0] = 0;
  cp.rules_text = emptystr;
  cp.flavor_text = emptystr;

  DrawSmallCardEx(hdc, card_rect, &cp, version, 1, player, card, 0);
  draw_manastripes(hdc, card_rect, inst.parent_controller, inst.parent_card);

  int controlled_by_owner = !(inst.state & STATE_OWNED_BY_OPPONENT) == !player;
  uint32_t title_hilit = inst.unknown0x70;
  DrawSmallCardTitle(hdc, card_rect, cp.name, title_hilit, controlled_by_owner | 0x8, &cp, player,
                     card, version);
  if (inst.state & (STATE_TARGETTED | STATE_CANNOT_TARGET))
    draw_target_canttarget(hdc, card_rect, inst.state & STATE_TARGETTED,
                                                  !(inst.state & STATE_CANNOT_TARGET));
  if ((*shandalar_option_show_id_tags()))
    draw_id_tag(hdc, card_rect, inst.parent_controller,
                                                       inst.parent_card, (*shandalar_option_show_id_tags()));
}

void draw_smallcard_special_effect_card(HDC hdc, RECT *card_rect, int csvidraw, int player,
                                        int card)
{
  if (!hdc || !card_rect)
    return;

  card_ptr_t cp;
  memset(&cp, 0, sizeof(cp));

  card_instance_t *dispinst = get_displayed_card_instance(player, card);
  card_instance_t inst;
  EnterCriticalSection(&critical_section_for_display);
  memcpy(&inst, dispinst, sizeof(inst));
  LeaveCriticalSection(&critical_section_for_display);

  csvid_t src_csvid = inst.display_pic_csv_id;
  uint16_t version = inst.display_pic_num;

  static char card_name[100]; // Shandalar only assigns 52 bytes, so should be plenty.
  switch (csvidraw)
  {
  case 901:;
    int l = sprintf(card_name, "%s: %d", str_Damage, inst.info_slot);
    color_test_t cols = inst.color & COLOR_TEST_ANY_COLORED;
    if (num_bits_set(cols) > 1)
      strcpy(card_name + l, " (Multi)");
    else if (cols)
      sprintf(card_name + l, " (%s)",
              strs_Colorless_Black_Blue_Green_Red_White[single_color_test_bit_to_color(cols)]);
    break;

  case 902:
    strcpy(card_name, shandalar_legacy_title(src_csvid));
    break;

  case 903:;
    const char *src = shandalar_effect_title(src_csvid)
      ;

    if (src_csvid == CARD_ID_FAERIE_DRAGON || src_csvid == CARD_ID_WHIMSY)
      strcpy(card_name, src);
    else if (inst.eot_toughness > 0)
    {
      strcpy(card_name, src);
      legacy_name(card_name, player, card);
    }
    else
      strcpy(card_name, src);

    if (!*card_name)
      strcpy(card_name, cards_ptr[src_csvid]->name);
    break;

  case 905:
    strcpy(card_name, get_card_or_subtype_name(inst.info_slot));
    break;

  case 906:
    strcpy(card_name, str_Activation);
    break;

  case 907:
    strcpy(card_name, str_MultiBlock_Creature);
    break;

  default:
    card_name[0] = 0;
    break;
  }

  cp.id = src_csvid;
  cp.full_name = card_name;
  cp.name = card_name;
  cp.expansion = -1;
  cp.color = CP_COLOR_SPECIAL;
  cp.card_type = -1;
  cp.subtype1 = -1;
  cp.subtype2 = -1;
  cp.db_card_type_2 = -1;

  DrawSmallCardEx(hdc, card_rect, &cp, version, 73, player, card, 0);

  draw_manastripes(hdc, card_rect, player, card);

  int controlled_by_owner = !(inst.state & STATE_OWNED_BY_OPPONENT) == !player;
  uint32_t title_hilit = inst.unknown0x70;

  DrawSmallCardTitle(hdc, card_rect, cp.name, title_hilit, controlled_by_owner | 0x8, &cp, player,
                     card, version);

  if (csvidraw == 901)
    draw_abilities(hdc, card_rect, player, card, 1);
  if (inst.token_status & STATUS_RED_BORDER)
    draw_card_highlight_frame(hdc, card_rect, STATUS_RED_BORDER);
  if (inst.state & (STATE_TARGETTED | STATE_CANNOT_TARGET))
    draw_target_canttarget(hdc, card_rect, inst.state & STATE_TARGETTED,
                                                  !(inst.state & STATE_CANNOT_TARGET));
  if ((*shandalar_option_show_id_tags()))
    draw_id_tag(
        hdc, card_rect, inst.damage_source_player, inst.damage_source_card, (*shandalar_option_show_id_tags()));
}

void draw_smallcard_normal(HDC hdc, RECT *card_rect, int player, int card, int unused_a5,
                           int unused_a6, int unused_a7, int force_to_activation,
                           int force_to_upkeep)
{
  // unused_a5 is a redundantly-fetched copy of inst.unknown0x70.
  // unused_a6 is a redundantly-fetched 4 if inst is attacking and this card isn't being drawn in
  // the attack window. unused_a7 is a redundantly-fetched copy of inst.blocking if this card isn't
  // being drawn in the attack window. force_to_activation and force_to_upkeep are never set to
  // nonzero.

  if (!hdc || !card_rect)
    return;

  card_instance_t inst;
  card_instance_t *dispinst = get_displayed_card_instance(player, card);
  EnterCriticalSection(&critical_section_for_display);
  memcpy(&inst, dispinst, sizeof(inst));
  LeaveCriticalSection(&critical_section_for_display);
  int csvid = cards_data[inst.internal_card_id].id;

  int saved_dc = SaveDC(hdc);

  card_ptr_t cp;
  memcpy(&cp, cards_ptr[csvid], sizeof(card_ptr_t));

  if ((unsigned)player <= 1)
    cp.color = (((unsigned int)card & 0xFFFF) << 16) | (player ? 1 : 0) |
               0xC3D4; // magic number for drawcardlib

  if (force_to_activation)
  {
    cp.name = cp.full_name = str_Activation;
    cp.color = -1;
  }

  if (force_to_upkeep)
  {
    cp.name = cp.full_name = str_Upkeep;
    cp.color = -1;
  }

  int version = get_card_image_number(csvid, player, card);

  DrawSmallCardEx(hdc, card_rect, &cp, version, 1, player, card, 0);

  if (1) // (!(player & (TARGET_ZONE_GRAVEYARD | TARGET_ZONE_EXILE)))
  {
    draw_manastripes(hdc, card_rect, player, card);

    type_t typ = get_displayed_type(player, card);

    if (option_ShowPowerToughnessOnCards && (typ & TYPE_CREATURE))
    {
      int tgh = inst.toughness;
      int pow = inst.power;
      draw_powertoughness_on_smallcard(hdc, card_rect, pow, tgh);
    }

    if (((typ & TYPE_CREATURE) || option_ShowAllCardsSummonSickness) &&
        (inst.state & STATE_SUMMON_SICK))
      blt_summon_pic(hdc, card_rect);

    if (inst.state & STATE_OUBLIETTED)
      draw_oublietted_effect(hdc, card_rect);

    if ((typ & TYPE_PERMANENT) && inst.kill_code == KILL_DESTROY)
      blt_dying_pic(hdc, card_rect);

    draw_abilities(hdc, card_rect, player, card, 0);

    int dmg = inst.damage_on_card;
    if (dmg)
      draw_damage(hdc, card_rect, dmg);

    RECT rect_counter;
    rect_counter.left = 7 * (card_rect->right - card_rect->left) / 100 + card_rect->left;
    rect_counter.right = card_rect->right - 10 * (card_rect->right - card_rect->left) / 100;
    rect_counter.top = 8 * (card_rect->bottom - card_rect->top) / 100 + card_rect->top;
    rect_counter.bottom = 35 * (card_rect->bottom - card_rect->top) / 100 + card_rect->top;

    draw_special_counters(hdc, card_rect, player, card);

    rect_counter.top = 35 * (card_rect->bottom - card_rect->top) / 100 + card_rect->top;
    rect_counter.bottom = 62 * (card_rect->bottom - card_rect->top) / 100 + card_rect->top;

    draw_standard_counters(hdc, &rect_counter, player, card);

    int controlled_by_owner = !(inst.state & STATE_OWNED_BY_OPPONENT) == !player;
    uint32_t title_hilit = inst.unknown0x70;

    DrawSmallCardTitle(hdc, card_rect, cp.name, title_hilit, controlled_by_owner | 0x8, &cp, player,
                       card, version);

    if (player == HUMAN && (inst.state & STATE_NO_AUTO_TAPPING))
    {
      HGDIOBJ old_pen = SelectObject(hdc, pen_autotap_blue);
      HGDIOBJ brush = GetStockObject(HOLLOW_BRUSH);
      HGDIOBJ old_brush = SelectObject(hdc, brush);
      Rectangle(hdc, card_rect->left, card_rect->top, card_rect->right, card_rect->bottom);
      SelectObject(hdc, old_brush);
      SelectObject(hdc, old_pen);
    }
  }

  RestoreDC(hdc, saved_dc);
  if (inst.token_status & STATUS_RED_BORDER)
    draw_card_highlight_frame(hdc, card_rect, STATUS_RED_BORDER);
  if (inst.state & (STATE_TARGETTED | STATE_CANNOT_TARGET))
    draw_target_canttarget(hdc, card_rect, inst.state & STATE_TARGETTED,
                                                  !(inst.state & STATE_CANNOT_TARGET));
  draw_will_untap_overlay(hdc, card_rect, inst.untap_status);
  if ((*shandalar_option_show_id_tags()))
    draw_id_tag(hdc, card_rect, player, card,
                                                       (*shandalar_option_show_id_tags()));
  if (inst.state & STATE_TAPPED)
    rotate_dib_rect_clockwise(&g_duel_backbuffer_bmi,
                                                            g_shared_offscreen_bits, card_rect);
}

char *localtime_date(void)
{
  static char buf[18];
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  if (local) strftime(buf, sizeof(buf), "%m/%d/%Y", local);
  else buf[0] = 0;
  return buf;
}
int localtime_hour_minute(void)
{
  time_t now = time(NULL);
  struct tm *local = localtime(&now);
  return local ? (local->tm_hour << 16) | local->tm_min : 0;
}
int localtime_hour(void)
{
  return localtime_hour_minute() >> 16;
}


int time_in_ms(void)
{
  return (int)GetTickCount();
}


void sleepms(int ms)
{
  Sleep(ms);
}


#include <ctype.h>
static const char *kws_strs[32], *spkws_strs[32];

#define display_last_hover_hwnd g_show_card_list_last_preview_hwnd

#define display_draw_numeral draw_card_list_count
#define display_get_infoslot get_displayed_card_special_counters
#define display_get_counters get_displayed_card_counter_power_toughness
#define display_get_color get_displayed_card_color_flags
#define display_draw_full_activation draw_displayed_card_overlaid_full_card
#define display_draw_full_instance draw_displayed_full_card
#define display_sleight_text apply_displayed_card_sleight_words
#define display_hack_text apply_displayed_card_hack_words
#define display_replace_text replace_text_token

DLLIMPORT int DrawFullCard(HDC hdc, const RECT *rect, const card_ptr_t *cp, int version, int style, int expanded_text, const char *illustrator);
int DrawFullCardEx(HDC hdc, const RECT *rect, const card_ptr_t *cp, int version, int style, int expanded_text, const char *illustrator, int expansion);
void effect_card_text_replace_pipe_n(char *buf, int pow, int tgh);
void draw_fullcard_special_effect_card(HDC hdc, RECT *rect, int csvid, int player, int card);
LRESULT CALLBACK wndproc_ShowListCard_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
LRESULT CALLBACK wndproc_FullCardClass_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);


int memcpy_displayed_inst_and_ext(inst_and_ext_t *dest, int player, int card)
{
  if (!dest || (unsigned)player >= 2 || (unsigned)card >= 150)
    return 0;
  card_instance_t *src = get_displayed_card_instance(player, card);
  EnterCriticalSection(&critical_section_for_display);
  memcpy(&dest->ext, src->ext, sizeof(dest->ext));
  memcpy(&dest->inst, src, sizeof(dest->inst));
  LeaveCriticalSection(&critical_section_for_display);
  dest->inst.ext = &dest->ext;
  return 1;
}


LRESULT CALLBACK wndproc_ShowListCard_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
  if (msg == WM_PAINT)
  {
    int csvid = GetWindowLongA(hwnd, g_showlist_card_csvid_window_long_offset);
    int show_numeral = GetWindowLongA(hwnd, g_showlist_card_show_count_window_long_offset);
    int numeral = GetWindowLongA(hwnd, g_showlist_card_count_window_long_offset);
    EnterCriticalSection(display_critical_section_for_painting);
    RECT rect;
    GetClientRect(hwnd, &rect);
    FillRect(display_dblbfr_hdc, &rect, GetStockObject(4));
    if (csvid == 904)
      DrawCardBack(display_dblbfr_hdc, &rect, 0);
    else
      DrawSmallCardEx(display_dblbfr_hdc, &rect, cards_ptr[csvid], 0, 0, -1, -1,
                      hack_show_deck_force_expansion);
    if (show_numeral)
      display_draw_numeral(display_dblbfr_hdc, &rect, numeral);
    PAINTSTRUCT paint;
    HDC hdc = BeginPaint(hwnd, &paint);
    if (hdc)
    {
      set_palette_and_stretch_mode(hdc);
      BitBlt(hdc, 0, 0, rect.right, rect.bottom, display_dblbfr_hdc, 0, 0, SRCCOPY);
      EndPaint(hwnd, &paint);
    }
    LeaveCriticalSection(display_critical_section_for_painting);
    return 0;
  }
  if (msg == 0x437)
  {
    if (option_Layout != 2)
    {
      int expansion = hack_show_deck_force_expansion;
      int forced = (unsigned)(expansion - 1) < 197;
      int csvid = GetWindowLongA(hwnd, g_showlist_card_csvid_window_long_offset);
      SendMessageA(hwnd_FullCardClass, 0x401, forced ? csvid | 0x40000000 : csvid,
                   forced ? expansion : 0);
    }
    return 0;
  }
  if (msg == WM_MOUSEMOVE || msg == WM_RBUTTONDOWN)
  {
    if ((option_Layout == 2) != (msg == WM_MOUSEMOVE) && display_last_hover_hwnd != hwnd)
    {
      int expansion = hack_show_deck_force_expansion;
      int forced = (unsigned)(expansion - 1) < 197;
      int csvid = GetWindowLongA(hwnd, g_showlist_card_csvid_window_long_offset);
      SendMessageA(hwnd_FullCardClass, 0x401, forced ? csvid | 0x40000000 : csvid,
                   forced ? expansion : 0);
      display_last_hover_hwnd = hwnd;
      if (msg == WM_RBUTTONDOWN)
        SetActiveWindow(GetParent(hwnd));
    }
    return 0;
  }
  return wndproc_ShowListCard(hwnd, msg, wparam, lparam);
}

void legacy_name_or_text(char* str, int player, int card, event_t event)
{
  ASSERT(event == EVENT_SET_LEGACY_EFFECT_NAME || event == EVENT_SET_LEGACY_EFFECT_TEXT);

  card_instance_t* instance = get_displayed_card_instance(player, card);
  // These aren't technically the same as EVENT_SET_LEGACY_EFFECT_NAME and EVENT_SET_LEGACY_EFFECT_TEXT, but the numbers are chosen to coincide
  int call_fn = instance->eot_toughness & event;
  int alternative = BYTE0(instance->eot_toughness);

  if (call_fn
	  && (instance->internal_card_id == LEGACY_EFFECT_CUSTOM
		  || instance->internal_card_id == LEGACY_EFFECT_ACTIVATED))
	{
	  set_legacy_effect_name_addr = str;
	  (*(CardFunction)(instance->info_slot))(player, card, event);
	  set_legacy_effect_name_addr[event == EVENT_SET_LEGACY_EFFECT_NAME ? 51 : 399] = 0;
  }
  if (alternative > 0 && alternative <= 9)	// highest currently used is 4
	{
	  // The following is the equivalent of copy_string_alternative_by_pipe_hash_digit()
	  const char *p = str;
	  while (1)
		{
		  while (*p && strncmp(p, "|#", 2))
			++p;

		  if (!*p)
			return;	// never found a matching |# code

		  p += 2;
		  if (atoi(p) == alternative)
			{
			  char tmp[2000];
			  char* q = tmp;
			  ++p;
			  while (*p && strncmp(p, "|#", 2))
				*q++ = *p++;

			  *q = 0;
			  strcpy(str, tmp);
			  return;
			}
		}
	}
}

void legacy_name(char *name, int player, int card)
{
  extern int shandalar_is_legacy_effect_text_buffer(const char *text);
  legacy_name_or_text(name, player, card, shandalar_is_legacy_effect_text_buffer(name)
                      ? EVENT_SET_LEGACY_EFFECT_TEXT : EVENT_SET_LEGACY_EFFECT_NAME);
}


void effect_card_text_replace_pipe_n(char* buf, int pow, int tgh)
{
  /* Mingw doesn't come with posix regex.h, and using c++11's std::regex and std::string (which it requires) increases
   * object size by a full sixth.  That's unacceptable if we only need it for this function, so suffer through doing
   * it manually. */

  char* begin_repl = strstr(buf, "|n");
  if (!begin_repl)	// No |n to replace
	return;

  // We may have to start replacing earlier than this.  The furthest we have to go back is four bytes, for "+0/+|n".
  begin_repl -= 4;
  if (begin_repl < buf)
	begin_repl = buf;

  /* We have to match "[+-]?\|n/", "/[+-]?\|n", and "[+-]?n" to deal with existing data.  Replace is complicated
   * slightly by 0's, which have to be properly signed to match the other value. */
  char* p = begin_repl;

  char replacement[400];	// size of the original buffer
  char* q = replacement;
  while (*p)
	{
	  // We only look for sequences starting with +, -, |, and \.
	  if (!strchr("+-|/\\", *p))
		{
		  *q++ = *p++;
		  continue;
		}

	  // Power
	  if (!strncmp(p, "+|n/", 4)
		  || !strncmp(p, "-|n/", 4)
		  || !strncmp(p, "|n/", 3))
		{
		  // move p to the / (so it'll match the signed toughness pattern in the next iteration)
		  if (*p == '|')
			p += 2;
		  else
			p += 3;

		  if (pow == 0 && tgh < 0)
			q += sprintf(q, "-0");
		  else
			q += sprintf(q, "%+d", pow);
		}
	  // Toughness
	  else if (!strncmp(p, "/+|n", 4)
			   || !strncmp(p, "/-|n", 4)
			   || !strncmp(p, "/|n", 3))
		{
		  // move p past the end
		  if (*(p+1) == '|')
			p += 3;
		  else
			p += 4;

		  if (tgh == 0 && pow < 0)
			q += sprintf(q, "/-0");
		  else
			q += sprintf(q, "/%+d", tgh);
		}
	  /* Power and toughness, with no explicit sign for 0 or positive numbers.  Typically for effects that set base
	   * power and toughness, like Shape Stealer. */
	  else if (!strncmp(p, "|n\\|n", 5))
		{
		  p += 5;
		  q += sprintf(q, "%d/%d", pow, tgh);
		}
	  // Power with no explicit sign for 0 or positive.  Evra, Halcyon Witness is an example.
	  else if (!strncmp(p, "\\|n", 3))
		{
		  p += 3;
		  q += sprintf(q, "%d", pow);
		}
	  /* Toughness, with no explicit sign for 0 or positive.  Used by many cards for a generic number, not necessarily
	   * toughness, though they still have to set counter_toughness to that value.  Wall of Tombstones is an example
	   * that's actually toughness; Mana Drain is a non-toughness example. */
	  else if (!strncmp(p, "|n", 2))
		{
		  p += 2;
		  q += sprintf(q, "%d", tgh);
		}
	  // Non-matching
	  else
		*q++ = *p++;
	}
  *q = 0;

  strcpy(begin_repl, replacement);
}


void
keywords_to_str(char* dest, keyword_t keywords, sp_keyword_t spkeywords)
{
  // initialize kws_strs[] and spkws_strs[]
  if (!kws_strs[0])
	{
	  kws_strs[0] = ability_tooltip_names[ICON_SWAMPWALK];
	  kws_strs[1] = ability_tooltip_names[ICON_ISLANDWALK];
	  kws_strs[2] = ability_tooltip_names[ICON_FORESTWALK];
	  kws_strs[3] = ability_tooltip_names[ICON_MOUNTAINWALK];
	  kws_strs[4] = ability_tooltip_names[ICON_PLAINSWALK];
	  kws_strs[5] = ability_tooltip_names[ICON_FLYING];
	  kws_strs[6] = ability_tooltip_names[ICON_BANDING];
	  kws_strs[7] = ability_tooltip_names[ICON_TRAMPLE];
	  kws_strs[8] = ability_tooltip_names[ICON_FIRST_STRIKE];
	  kws_strs[9] = ability_tooltip_names[ICON_REGENERATION];
	  kws_strs[10] = ability_tooltip_names[ICON_REACH];
	  kws_strs[11] = ability_tooltip_names[ICON_PROT_BLACK];
	  kws_strs[12] = ability_tooltip_names[ICON_PROT_BLUE];
	  kws_strs[13] = ability_tooltip_names[ICON_PROT_GREEN];
	  kws_strs[14] = ability_tooltip_names[ICON_PROT_RED];
	  kws_strs[15] = ability_tooltip_names[ICON_PROT_WHITE];
	  kws_strs[16] = ability_tooltip_names[ICON_PROT_ARTIFACTS];
	  kws_strs[17] = ability_tooltip_names[ICON_SHROUD];
	  kws_strs[18] = "";	// KEYWORD_PROT_INSTANTS
	  kws_strs[19] = "";	// KEYWORD_CHANGELING
	  kws_strs[20] = "";	// KEYWORD_PROT_SORCERIES
	  kws_strs[21] = ability_tooltip_names[ICON_PROT_CREATURES];
	  kws_strs[22] = "";	// KEYWORD_PROT_LANDS
	  kws_strs[23] = ability_tooltip_names[ICON_DEFENDER];
	  kws_strs[24] = "";	// KEYWORD_RECALC_CHANGE_TYPE
	  kws_strs[25] = "";	// KEYWORD_RECALC_TOUGHNESS
	  kws_strs[26] = "";	// KEYWORD_RECALC_POWER
	  kws_strs[27] = "";	// KEYWORD_RECALC_ABILITIES
	  kws_strs[28] = "";	// KEYWORD_RECALC_SET_COLOR
	  kws_strs[29] = ability_tooltip_names[ICON_INFECT];
	  kws_strs[30] = ability_tooltip_names[ICON_DOUBLE_STRIKE];
	  kws_strs[31] = "";	// Murk Dweller power adjustment "keyword"

	  spkws_strs[0] = ability_tooltip_names[ICON_FEAR];
	  spkws_strs[1] = ability_tooltip_names[ICON_LIFELINK];
	  spkws_strs[2] = ability_tooltip_names[ICON_HASTE];
	  spkws_strs[3] = ability_tooltip_names[ICON_VIGILANCE];
	  spkws_strs[4] = ability_tooltip_names[ICON_UNBLOCKABLE];
	  spkws_strs[5] = ability_tooltip_names[ICON_CANT_BLOCK];
	  spkws_strs[6] = ability_tooltip_names[ICON_RAMPAGE];
	  spkws_strs[7] = "";	// SP_KEYWORD_CANNOT_ATTACK
	  spkws_strs[8] = ability_tooltip_names[ICON_SHADOW];
	  spkws_strs[9] = ability_tooltip_names[ICON_DEATHTOUCH];
	  spkws_strs[10] = "";	// SP_KEYWORD_MUST_ATTACK
	  spkws_strs[11] = ability_tooltip_names[ICON_INDESTRUCTIBLE];
	  spkws_strs[12] = "";	// SP_KEYWORD_MUST_BE_BLOCKED
	  spkws_strs[13] = ability_tooltip_names[ICON_FLANKING];
	  spkws_strs[14] = ability_tooltip_names[ICON_WITHER];
	  spkws_strs[15] = ability_tooltip_names[ICON_BUSHIDO];
	  spkws_strs[16] = ability_tooltip_names[ICON_MENACE];
	  spkws_strs[17] = ability_tooltip_names[ICON_SKULK];
	  spkws_strs[18] = "";	// SP_KEYWORD_TRAMPLE_OVER_PWS
	  spkws_strs[19] = "";	// SP_KEYWORD_MINBLOCKERS_3
	  spkws_strs[20] = "";	// SP_KEYWORD_RFG_WHEN_DAMAGE
	  spkws_strs[21] = "";	// SP_KEYWORD_MAXBLOCKERS_1
	  spkws_strs[22] = "";	// SP_KEYWORD_LURE
	  spkws_strs[23] = ability_tooltip_names[ICON_HEXPROOF];
	  spkws_strs[24] = "";	// SP_KEYWORD_FREEZE_WHEN_DAMAGE
	  spkws_strs[25] = ability_tooltip_names[ICON_INTIMIDATE];
	  spkws_strs[26] = "";	// SP_KEYWORD_MUST_BLOCK
	  spkws_strs[27] = "";	// SP_KEYWORD_SHADOW_HOSER
	  spkws_strs[28] = "";	// SP_KEYWORD_DIE_AT_EOT
	  spkws_strs[29] = ability_tooltip_names[ICON_SQUIRRELLINK];
	  spkws_strs[30] = ability_tooltip_names[ICON_HORSEMANSHIP];
	  spkws_strs[31] = "";	// SP_KEYWORD_DOES_NOT_END_AT_EOT
	}

  unsigned int kw = keywords, kw2 = spkeywords;

  const char* strs[65];	// 2*32+1
  int num_strs = 0;

  int bit;
  while ((bit = __builtin_ffs(kw)))
    {
      --bit;
      kw &= ~(1<<bit);

      if (kws_strs[bit][0])
		strs[num_strs++] = kws_strs[bit];
    }

  while ((bit = __builtin_ffs(kw2)))
    {
      --bit;
      kw2 &= ~(1<<bit);
      if (spkws_strs[bit][0])
		strs[num_strs++] = spkws_strs[bit];
    }

  if (num_strs == 0)
	{
	  dest[0] = '\0';
	  return;
	}

  if (num_strs == 1)
    {
      strcpy(dest, strs[0]);
      dest[0] = tolower(dest[0]);
      return;
    }

  sort_ArrayConstCharPtr(strs, num_strs);

  if (num_strs == 2)
    {
      sprintf(dest, "%c%s and %c%s",
			  tolower(strs[0][0]), &strs[0][1],
			  tolower(strs[1][0]), &strs[1][1]);
      return;
    }

  char* p = dest;
  for (int i = 0; i < num_strs - 1; ++i)
    p += sprintf(p, "%c%s, ", tolower(strs[i][0]), &strs[i][1]);
  p += sprintf(p, "and %c%s", tolower(strs[num_strs - 1][0]), &strs[num_strs - 1][1]);
}


static void draw_fullcard_special_effect_card_impl(HDC hdc, RECT *rect, int csvid, int player,
                                                 int card)
{
  card_ptr_t cp;
  memset(&cp, 0, sizeof(cp));
  card_instance_t *dispinst = get_displayed_card_instance(player, card), inst;
  EnterCriticalSection(&critical_section_for_display);
  memcpy(&inst, dispinst, sizeof(inst));
  LeaveCriticalSection(&critical_section_for_display);
  int src_csvid = inst.display_pic_csv_id, version = inst.display_pic_num;
  char card_name[100], rules_text[2000];
  const char *type_text;
  switch (csvid)
  {
  case 901:
  {
    int l = sprintf(card_name, "%s: %d", str_Damage, inst.info_slot);
    color_test_t cols = inst.color & COLOR_TEST_ANY_COLORED;
    if (num_bits_set(cols) > 1)
      strcpy(card_name + l, " (Multi)");
    else if (cols)
      sprintf(card_name + l, " (%s)",
              strs_Colorless_Black_Blue_Green_Red_White[single_color_test_bit_to_color(cols)]);
    strcpy(rules_text, shandalar_legacy_damage_text(src_csvid));
    type_text = "Damage";
    unsigned token_status = inst.token_status, spkw = inst.ext->sp_keywords;
    if ((token_status & 0x1c0000) || (inst.regen_status & 0x20000000) || (spkw & 0x4202))
    {
      char *end = rules_text + strlen(rules_text);
      if (end != rules_text && end[-1] != '\n')
        *end++ = '\n', *end = 0;
      if (token_status & 0x140000)
        strcpy(end, "Combat damage\n"), end += 14;
      if (spkw & 0x200)
        end += sprintf(end, "%s\n", ability_tooltip_names[29]);
      if (token_status & 0x100000)
        end += sprintf(end, "%s\n", ability_tooltip_names[5]);
      if (inst.regen_status & 0x20000000)
        end += sprintf(end, "%s\n", ability_tooltip_names[40]);
      if (spkw & 2)
        end += sprintf(end, "%s\n", ability_tooltip_names[30]);
      if (token_status & 0x80000)
        end += sprintf(end, "%s\n", ability_tooltip_names[3]);
      if (spkw & 0x4000)
        sprintf(end, "%s\n", ability_tooltip_names[34]);
    }
    break;
  }
  case 902:
    strcpy(card_name, shandalar_legacy_title(src_csvid));
    strcpy(rules_text, shandalar_legacy_text(src_csvid));
    type_text = "Effect";
    if (inst.eot_toughness)
      legacy_name_or_text(rules_text, player, card, EVENT_SET_LEGACY_EFFECT_TEXT);
    break;
  case 903:
  {

    strcpy(card_name, shandalar_effect_title(src_csvid));
    if (inst.eot_toughness && (unsigned)(src_csvid - 864) > 1)
    {
      legacy_name_or_text(card_name, player, card, EVENT_SET_LEGACY_EFFECT_NAME);

    }
    if (!*card_name)
      strcpy(card_name, cards_ptr[src_csvid]->name);
    strcpy(rules_text, shandalar_effect_text(src_csvid));
    type_text = "Effect";
    if (inst.eot_toughness)
      legacy_name_or_text(rules_text, player, card, EVENT_SET_LEGACY_EFFECT_TEXT);
    break;
  }
  case 905:
    strcpy(card_name, get_card_or_subtype_name(inst.info_slot));
    strcpy(rules_text, shandalar_effect_text(src_csvid));
    type_text = "Effect";
    break;
  case 907:
    strcpy(card_name, str_MultiBlock_Creature);
    strcpy(rules_text, gs_multiblock_shadow_blocker_00925e70);
    type_text = "Blocker";
    break;
  default:
    *card_name = *rules_text = 0;
    type_text = NULL;
    break;
  }
  char *first_pipe = strchr(rules_text, '|');
  if (first_pipe)
  {
    if (inst.token_status & 0x2000000)
      player = inst.damage_source_player, card = inst.damage_source_card;
    char *pipe_s = strstr(rules_text, "|S");
    if (pipe_s)
    {
      display_sleight_text(player, card, pipe_s);
      pipe_s = strstr(first_pipe, "|S");
      if (pipe_s)
      {
        display_replace_text(pipe_s, "|S1", 1, "");
        display_replace_text(pipe_s, "|S2", 1, "");
        display_replace_text(pipe_s, "|S3", 1, "");
        display_replace_text(pipe_s, "|S4", 1, "");
        display_replace_text(pipe_s, "|S", 1, "");
      }
    }
    char *pipe_h = strstr(rules_text, "|H");
    if (pipe_h)
    {
      display_hack_text(player, card, pipe_h);
      pipe_h = strstr(pipe_h, "|H");
      if (pipe_h)
      {
        display_replace_text(pipe_h, "|H1", 1, "");
        display_replace_text(pipe_h, "|H2", 1, "");
        display_replace_text(pipe_h, "|H3", 1, "");
        display_replace_text(pipe_h, "|H4", 1, "");
        display_replace_text(pipe_h, "|H", 1, "");
      }
    }
    char *pipe_a = strstr(first_pipe, "|a");
    if (pipe_a)
    {
      if (inst.info_slot_fn == undying_legacy)
        display_replace_text(pipe_a, "|a", 1, "undying");
      else
      {
        char kwstr[1000];
        keyword_t kw = inst.targets[1].player == -1 ? 0 : inst.targets[1].player;
        sp_keyword_t spkw = inst.targets[1].card == -1 ? 0 : inst.targets[1].card;
        keywords_to_str(kwstr, kw, spkw);
        display_replace_text(pipe_a, "|a", 1, kwstr);
      }
    }
    char *pipe_e = strstr(first_pipe, "|e");
    if (pipe_e)
    {
      char et[15];
      char *pipe_e0 = strstr(pipe_e, "|e0");
      if (pipe_e0)
      {
        sprintf(et, "%d", inst.eot_toughness & 255);
        display_replace_text(pipe_e0, "|N", 1, et);
      }
      char *pipe_e1 = strstr(pipe_e, "|e1");
      if (pipe_e1)
      {
        sprintf(et, "%d", (inst.eot_toughness >> 8) & 255);
        display_replace_text(pipe_e1, "|N", 1, et);
      }
      char *pipe_e2 = strstr(pipe_e, "|e2");
      if (pipe_e2)
      {
        unsigned saved_eot = inst.eot_toughness;
        sprintf(et, "%d", (saved_eot >> 16) & 255);
        display_replace_text(pipe_e2, "|N", 1, et);
        char *pipe_e3 = strstr(pipe_e, "|e3");
        sprintf(et, "%d", saved_eot >> 24);
        display_replace_text(pipe_e3, "|N", 1, et);
      }
      pipe_e = strstr(pipe_e, "|e");
      if (pipe_e)
      {
        sprintf(et, "%d", (int)inst.eot_toughness);
        display_replace_text(pipe_e, "|N", 1, et);
      }
    }
    char *pipe_N = strstr(first_pipe, "|N");
    if (pipe_N)
    {
      char pt[15];
      sprintf(pt, "%d", inst.counter_power);
      display_replace_text(pipe_N, "|N", 1, pt);
    }
    char *pipe_n = strstr(first_pipe, "|n");
    if (pipe_n)
      effect_card_text_replace_pipe_n(rules_text < pipe_n - 4 ? pipe_n - 4 : rules_text,
                                      inst.counter_power, inst.counter_toughness);
  }
  cp.expansion = -1;
  cp.id = src_csvid;
  cp.name = cp.full_name = card_name;
  cp.color = -1;
  cp.type_text = type_text;
  cp.card_type = 0;
  cp.db_card_type_2 = -1;
  char emptystr = 0;
  cp.flavor_text = &emptystr;
  cp.rules_text = rules_text;
  cp.subtype1 = cp.subtype2 = -1;
  DrawFullCard(hdc, rect, &cp, version, 2, (*shandalar_option_expand_fullcard_text()), gs_illus_00789130);
}


void draw_fullcard_special_effect_card(HDC hdc, RECT *rect, int csvid, int player, int card)
{
  if (hdc && rect)
    draw_fullcard_special_effect_card_impl(hdc, rect, csvid, player, card);
}


LRESULT CALLBACK wndproc_FullCardClass_hook(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam)
{
  static EXPANSION_t hack_force_expansion = 0;
  if (msg != WM_PAINT)
  {
    if (msg == 0x401 && (wparam & 0x40000000))
    {
      hack_force_expansion = lparam;
      wparam &= ~0x40000000u;
      lparam = 0;
    }
    else if (msg == 0x401 || msg == WM_CREATE)
      hack_force_expansion = 0;
    return wndproc_MAGICGAME_FullCardClass(hwnd, msg, wparam, lparam);
  }
  int csvid = GetWindowLongA(hwnd, g_full_card_card_id_window_long_offset);
  int player = GetWindowLongA(hwnd, g_full_card_player_window_long_offset);
  int card = GetWindowLongA(hwnd, g_full_card_card_window_long_offset);
  int infoslot_pt = GetWindowLongA(hwnd, g_full_card_counters_window_long_offset);
  int col = GetWindowLongA(hwnd, g_full_card_color_window_long_offset);
  if ((csvid == 904 || csvid < 0 || csvid >= available_slots) && option_Layout == 2 &&
      hwnd_FullCardClass == hwnd)
  {
    SendMessageA(hwnd, WM_TIMER, 1, 0);
    return DefWindowProcA(hwnd, msg, wparam, lparam);
  }
  int new_infoslot_pt = 0;
  if (csvid == 901)
    new_infoslot_pt = display_get_infoslot(player, card);
  else if (csvid == 903)
  {
    int counter_power, counter_toughness;
    display_get_counters(player, card, &counter_power, &counter_toughness);
    new_infoslot_pt = (counter_power & 65535) | ((unsigned)counter_toughness << 16);
  }
  int color_changed = 0;
  if (player != -1 && card != -1)
  {
    int newcol = single_color_test_bit_to_color(display_get_color(player, card));
    color_changed = newcol != col;
    col = newcol;
  }
  if (new_infoslot_pt != infoslot_pt || color_changed)
    InvalidateRect(hwnd, NULL, FALSE);
  EnterCriticalSection(display_critical_section_for_painting);
  unsigned tick_count = GetTickCount();
  RECT rect;
  PAINTSTRUCT paint;
  GetClientRect(hwnd, &rect);
  HDC hdc = BeginPaint(hwnd, &paint);
  if (hdc)
  {
    set_palette_and_stretch_mode(hdc);
    FillRect(display_dblbfr_hdc, &rect, GetStockObject(4));
    if (csvid == 904 || csvid < 0 || csvid >= available_slots)
      DrawCardBack(display_dblbfr_hdc, &rect, 0);
    else if ((unsigned)(csvid - 901) < 7)
    {
      if (get_displayed_csvid(player, card) < 0)
        DrawCardBack(display_dblbfr_hdc, &rect, 0);
      else if (csvid == 906)
        display_draw_full_activation(display_dblbfr_hdc, &rect, player, card);
      else if (display_dblbfr_hdc)
        draw_fullcard_special_effect_card_impl(display_dblbfr_hdc, &rect, csvid, player,
                                                    card);
    }
    else if (player == -1 || card == -1)
    {
      int rval = DrawFullCardEx(display_dblbfr_hdc, &rect, cards_ptr[csvid], 0, 0,
                                (*shandalar_option_expand_fullcard_text()), gs_illus_00789130, hack_force_expansion);
      if (!rval)
        DrawFullCardEx(display_dblbfr_hdc, &rect, cards_ptr[csvid], 0, 2, (*shandalar_option_expand_fullcard_text()),
                       gs_illus_00789130, hack_force_expansion);
    }
    else
    {
      int rval;
      if (get_displayed_csvid(player, card) < 0)
        rval = DrawFullCardEx(display_dblbfr_hdc, &rect, cards_ptr[csvid], 0, 0,
                              (*shandalar_option_expand_fullcard_text()), gs_illus_00789130, hack_force_expansion);
      else
        rval = display_draw_full_instance(display_dblbfr_hdc, &rect, cards_ptr[csvid],
                                               player, card, 0, (*shandalar_option_expand_fullcard_text()));
      if (!rval)
      {
        if (get_displayed_csvid(player, card) < 0)
          DrawFullCardEx(display_dblbfr_hdc, &rect, cards_ptr[csvid], 0, 2,
                         (*shandalar_option_expand_fullcard_text()), gs_illus_00789130, hack_force_expansion);
        else
          display_draw_full_instance(display_dblbfr_hdc, &rect, cards_ptr[csvid], player,
                                          card, 2, (*shandalar_option_expand_fullcard_text()));
      }
    }
    BitBlt(hdc, 0, 0, rect.right, rect.bottom, display_dblbfr_hdc, 0, 0, SRCCOPY);
    EndPaint(hwnd, &paint);
    SetWindowLongA(hwnd, g_full_card_counters_window_long_offset, new_infoslot_pt);
    SetWindowLongA(hwnd, g_full_card_color_window_long_offset, col);
  }
  display_tick_adjustment += GetTickCount() - tick_count;
  LeaveCriticalSection(display_critical_section_for_painting);
  return 0;
}
