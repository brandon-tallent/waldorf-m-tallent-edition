/* The Warp sub-pages of the WAV page: Meta has them in the Classic and Modern engines, which make no use of the Meta
   parameters in 1.11. The mode takes the place of the algorithm; amount, source and depth are the Meta parameters. */
#include <stdio.h>
#include <string.h>
#include "detune_page.h"
#include "effect_slot.h"
#include "screens.h"
#include "sound.h"
#include "sound_edit_ui.h"
#include "ui_views.h"
#include "warp.h"
#include "warp_page.h"

using namespace k;

enum {
	OSCILLATORS = 2,
	OSCILLATOR_SUBPAGES = 5,	/* of the WAV page; Meta is the last */
	META_SUBPAGE = 4,
	PAGE_LAST_GROUP = 33,		/* page bytes: the group of the picture before and now */
	PAGE_GROUP = 34,
	META_GROUP = 2,
	OSCILLATOR_GROUPS = 3,
	CENTRE = 64,
	VALUE_TEXT_SIZE = 10,
};
/* The four parameters of the sub-page. The last three are Meta parameters, which go by fours too. */
enum WarpSlot { SLOT_MODE, SLOT_AMOUNT, SLOT_SOURCE, SLOT_DEPTH, SLOTS, SLOT_NONE = -1 };

/* In the order of WarpMode. FM, AM and RM get the direction from warp_param_text. */
static const char mode_names[] = "Off\0" "Sync\0" "SyncHalf\0" "SyncWin\0" "Bend+\0" "Bend-\0" "Bend+/-\0" "PWM\0"
	"Asym+\0" "Asym-\0" "Asym+/-\0" "Flip\0" "Mirror\0" "Quantize\0" "FM\0" "AM\0" "RM\0" "FM Noise";

static PartRecord &current_part()
{
	return part_records[part_state[SEL_PART]];
}

static bool meta_page()
{
	return current_part().params[SP_MMWMODE] == MMWMODE_MVA;
}

static int slot_of(int param)
{
	unsigned meta = param - SP_WAVE1_METAPARAM_ALGO;

	if (is_warp_mode(param))
		return SLOT_MODE;
	return meta < OSCILLATORS * SLOTS && meta % SLOTS != SLOT_MODE && !meta_page() ? static_cast<int>(meta % SLOTS) : SLOT_NONE;
}

static int oscillator_of(int param)
{
	return param == SP_WAVE2_WARP || param >= SP_WAVE2_METAPARAM_ALGO;
}

static bool centred(int mode)
{
	return mode == WARP_BEND_BOTH || mode == WARP_ASYM_BOTH;
}

static bool centred_amount(int param)
{
	return slot_of(param) == SLOT_AMOUNT && centred(current_part().params[SP_WAVE1_WARP + oscillator_of(param)]);
}

bool warp_param_name(const int *param, const char **name)
{
	static const char names[SLOTS][8] = {"WARP", "AMOUNT", "MODSRC", "MODAMT"};
	int slot = slot_of(*param);

	if (slot == SLOT_NONE)
		return detune_param_name(*param, name) || effect_param_name(*param, name);
	*name = names[slot];
	return true;
}

bool warp_param_text(const int *param, int value, char *out)
{
	static const int bipolar = SP_WAVE1_METAPARAM_MOD_AMOUNT;

	if (centred_amount(*param)) {
		sound_param_format_value(&bipolar, value - CENTRE, out);
		return true;
	}
	if (!is_warp_mode(*param) || static_cast<unsigned>(value) >= WARP_MODES)
		return false;
	const char *name = mode_names, *format = "%s";

	for (int i = 0; i < value; i++)
		name += strlen(name) + 1;
	if (value >= WARP_FM && value <= WARP_RM)
		format = *param == SP_WAVE1_WARP ? "%s 2>1" : "%s 1>2";
	snprintf(out, VALUE_TEXT_SIZE, format, name);
	return true;
}

const char *readout_section_label(const int *param)
{
	if (is_effect_param(*param))
		return "FX";
	if (is_curve_param(*param))
		return "ENV";
	if (is_detune_mod(*param))
		return *param < SP_OSC2_DETUNE_MOD_SOURCE ? S(str_osc1) : S(str_osc2);
	if (slot_of(*param) == SLOT_NONE)
		return sound_param_section_label(param);
	if (is_warp_mode(*param)) {
		sound_edit_page.readout.value.width = POPUP_WIDTH_NAME;
		sound_edit_page.readout.suppress_redraw = 1;
	}
	return oscillator_of(*param) ? S(str_wav2) : S(str_wav1);
}

void warp_bar_scale(BarWidget *bar)
{
	if (centred_amount(bar->param)) {
		bar->param = SP_WAVE1_METAPARAM_MOD_AMOUNT;
		bar->value -= CENTRE;
	}
}

bool warp_page_set_subpage(WavPage *page, unsigned subpage)
{
	static const char titles[OSCILLATORS][16] = {"WAV1>Wave1 Warp", "WAV2>Wave2 Warp"};
	unsigned oscillator = subpage / OSCILLATOR_SUBPAGES;
	MainView *view = sound_edit_page.main_view;

	if (oscillator >= OSCILLATORS || subpage % OSCILLATOR_SUBPAGES != META_SUBPAGE)
		return false;
	if (meta_page() && view->kind < GRAPH_WARP1)
		return false;
	for (int slot = 0; slot < SLOTS; slot++)
		cell_forget(slot);
	view->full_redraw = 1;
	if (meta_page()) {
		main_view_text_build(view, &current_part(), GRAPH_WAVE_SCOPE);
		return false;
	}
	main_view_text_build(view, &current_part(), GRAPH_WARP1 + oscillator);
	page_set_title(page, titles[oscillator]);
	page_bind_slot(page, SLOT_MODE, SP_WAVE1_WARP + oscillator);
	for (int slot = SLOT_AMOUNT; slot < SLOTS; slot++)
		page_bind_slot(page, slot, SP_WAVE1_METAPARAM_ALGO + oscillator * SLOTS + slot);
	at<uint8_t>(page, PAGE_LAST_GROUP) = at<uint8_t>(page, PAGE_GROUP);
	at<uint8_t>(page, PAGE_GROUP) = META_GROUP + oscillator * OSCILLATOR_GROUPS;
	at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
	screen_queue_post_update();
	return true;
}

void warp_page_param_changed(SoundView *view, int param)
{
	SectionPage *page = at<SectionPage *>(view, SV_CHILD_PAGE);

	if (at<int>(view, SV_PAGE_NUMBER) != SV_PAGE_WAV || !page)
		return;
	unsigned subpage = at<uint32_t>(page, PAGE_SUBPAGE);

	if (subpage % OSCILLATOR_SUBPAGES != META_SUBPAGE)
		return;
	if (param == SP_MMWMODE) {
		page->set_subpage(subpage);
	} else if (slot_of(param) != SLOT_NONE) {
		cell_forget(SLOT_AMOUNT);
		sound_edit_page.main_view->drawn = 0;
	}
}
