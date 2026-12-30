/* Edits of sound parameters on the panel: the encoders of a page, the dials, and their pushes. 1.11 had the rules of an edit
   in each of the three places. Shift steps through the modulation sources by group. */
#include "panel_edit.h"
#include "arp.h"
#include "dsp_files.h"
#include "effect_slot.h"
#include "feature.h"
#include "mod_source.h"
#include "screens.h"
#include "storage_files.h"
#include "ui.h"
#include "ui_views.h"
#include "voice_spread.h"
#include "voices.h"

using namespace k;

enum { VALUE_ENCODERS = 4, SHIFT_SAMPLES = 128 };

static PartRecord &current_part()
{
	return part_records[part_state[SEL_PART]];
}

static bool chooses_file(int param)
{
	return param == SP_WAVE1_WAVETABLE || param == SP_WAVE2_WAVETABLE || param == SP_TRANSITION_NUMBER || param == SP_TRANSITION_ENABLE;
}

void sound_edit_apply(PartRecord *part, int param, int value)
{
	if (param >= SP_ARP_MODE)
		sound_param_apply_arp_lfo(param, value);	/* it limits the value itself, and knows a turn below "off" */
	value = param_limited(param, value);
	/* The first samples go before the parameter: the DSPs play the file as soon as they have that. */
	if (chooses_file(param)) {
		sound_set_param_clamped(part, param, value);
		part_file_choose(*part, param);
		part_files_first(*part);
	}
	sound_edit_param(part, param, value);
}

/* ---- on the panel: the part that is selected, and the readout ---- */

static void panel_edit(int param, int value)
{
	PartRecord &part = current_part();
	const int old_effect = part.params[SP_EFFECT];

	sound_edit_apply(&part, param, value);
	if (param == SP_EFFECT)
		effect_settings_rest(&part, old_effect);
	event_post(param, part.params[param], UI_EVT_KNOB);
}

void sound_param_reset_default(int param)
{
	panel_edit(param, param >= SP_EFFECT ? effect_param_default(param) : sound_param_default(param));
}

/* A detent of a dial. With Shift the Wavetable dials turn the types of the warps and the Wave dials their amounts. In the MVA
   engine these are 1.11's: the Wavetable dials turn the algorithms, and with Shift the Wave dials the Meta parameters. */
void sound_param_step(int32_t param, int32_t step)
{
	const int16_t *params = current_part().params;
	const bool mva = params[SP_MMWMODE] == ENGINE_MVA, shift = part_state[SEL_SHIFT_HELD];

	if (param == SP_WAVE1_WAVETABLE && (mva || shift))
		param = mva ? SP_WAVE1_METAPARAM_ALGO : SP_WAVE1_WARP;
	else if (param == SP_WAVE2_WAVETABLE && (mva || shift))
		param = mva ? SP_WAVE2_METAPARAM_ALGO : SP_WAVE2_WARP;
	else if (param == SP_WAVE1_STARTWAVE && shift)
		param = SP_WAVE1_METAPARAM;	/* the amount of a warp outside the MVA engine */
	else if (param == SP_WAVE2_STARTWAVE && shift)
		param = SP_WAVE2_METAPARAM;
	panel_edit(param, params[param] + step);
}

/* First source of each group in the modulation source list: off, wheel and bend, LFOs, envelopes, MIDI
   controllers, assignable controllers, keyboard, global LFO, MAX, min, per-note sources, MPE Y, Voice Spread. */
static const uint8_t mod_source_groups[] = {0, 1, 3, 5, 10, 16, 24, 29, 30, 31, 32, 37, MOD_SOURCE_VOICE_SPREAD};
enum { MOD_SOURCE_GROUPS = sizeof mod_source_groups };

/* One group up or down. */
static int mod_source_group_step(int source, int step)
{
	int group = 0;

	while (group + 1 < MOD_SOURCE_GROUPS && mod_source_groups[group + 1] <= source)
		group++;
	if (step < 0 && source > mod_source_groups[group])
		step++;		/* inside a group the first detent back goes to its start */
	group += step;
	if (group < 0)
		group = 0;
	if (group >= MOD_SOURCE_GROUPS)
		group = MOD_SOURCE_GROUPS - 1;
	return mod_source_groups[group];
}

static void subpage_step(SectionPage *page, int step)
{
	int subpage = at<int>(page, PAGE_SUBPAGE), last = at<int>(page, PAGE_SUBPAGE_COUNT) - 1, next = subpage + step;

	next = next < 0 ? 0 : next > last ? last : next;
	if (next != subpage)
		page->set_subpage(next);
}

void SectionPage::handle_event(int code, int value, int type)
{
	const bool press = type == UI_EVT_BUTTON && value == 1;
	const unsigned slot = code - (press ? BTN_ENCODER0 : ENC_VALUE0);

	if (type == UI_EVT_ENCODER && code == ENC_PAGE)
		subpage_step(this, value);
	if ((type != UI_EVT_ENCODER && !press) || slot >= VALUE_ENCODERS)
		return;
	const int param = (&at<int>(this, PAGE_PARAMS))[slot];
	const PartRecord &part = current_part();

	if (param == SP_NONE)
		return;
	if (press) {
		sound_param_reset_default(param);
		return;
	}
	if (sound_param_inactive(&part, param))
		return;
	if (part_state[SEL_SHIFT_HELD]) {
		/* One group a detent: the panel multiplies quick ones by 4 or 8. */
		if (is_mod_source(param)) {
			panel_edit(param, mod_source_group_step(part.params[param], value < 0 ? -1 : 1));
			return;
		}
		if (param == SP_TRANSITION_START_SAMPLE || param == SP_TRANSITION_END_SAMPLE)
			value *= SHIFT_SAMPLES;
	}
	panel_edit(param, part.params[param] + value);
}
