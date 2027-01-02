/* The effect on the MIX page: sub-pages 8 to 13, behind the digital filter. */
#include <stdio.h>
#include <string.h>
#include "effect_slot.h"
#include "host_constants.h"
#include "midi_edit.h"
#include "screens.h"
#include "sound_edit_ui.h"
#include "ui_views.h"

using namespace k;

enum {
	DIGIVCF_SUBPAGE = 3,
	EFFECT_SUBPAGE = 8,		/* 1.11 has eight */
	SUBPAGES = 6,
	SLOTS = 4,
	KNOB_SUBPAGES = 2,
	PAGE_LAST_GROUP = 32,		/* page bytes: the group of the picture before and now */
	PAGE_GROUP = 33,
	EFFECT_GROUP = 3,
	NAME_SIZE = 8,
	TEXT_SIZE = 10,
};

static int current_type()
{
	return part_records[part_state[SEL_PART]].params[SP_EFFECT];
}

/* Where a setting does nothing: at its middle, or at 0. Shift, Pitch, Window and Tone count from their middle. */
static int rest_of(int type, int setting)
{
	enum { TANK = 1 << EFFECT_DAMPING };
	static const uint8_t centred[EFFECT_TYPES] = {0, 1 << EFFECT_SHIFT, 1 << EFFECT_SHIFT | 1 << EFFECT_SPREAD, TANK, TANK};

	return setting < EFFECT_KNOBS && centred[type] >> setting & 1 ? EFFECT_CENTRE : 0;
}

static int default_of(int type, int setting)
{
	const int rest = rest_of(type, setting);

	return rest != 0 ? rest : effect_defaults.v[setting];
}

int effect_param_default(int param)
{
	return param >= SP_ATTACK_CURVE ? 0 : default_of(current_type(), param - SP_EFFECT);
}

bool effect_param_name(int param, const char **name)
{
	/* The first three letters also name the source and the amount of a setting. */
	static const char names[][NAME_SIZE] = {"TIME", "FEEDBCK", "MIX", "SHIFT", "DAMPING", "SPREAD",
						"PITCH", "WINDOW", "SIZE", "SHIMMER", "TONE", "LOWCUT", "DECAY", "CHORUS"};
	enum { TIME, FEEDBACK, MIX, SHIFT, DAMPING, SPREAD, PITCH, WINDOW, SIZE, SHIMMER, TONE, LOW_CUT, DECAY, CHORUS };
	static const uint8_t used[EFFECT_TYPES][EFFECT_KNOBS - EFFECT_TIME] = {
		{TIME, FEEDBACK, MIX, SHIFT, DAMPING, SPREAD}, {TIME, FEEDBACK, MIX, SHIFT, DAMPING, SPREAD},
		{TIME, FEEDBACK, MIX, PITCH, DAMPING, WINDOW},
		{SIZE, FEEDBACK, MIX, SHIMMER, TONE, LOW_CUT}, {SIZE, DECAY, MIX, CHORUS, TONE, LOW_CUT}};
	FEATURE_RAM static char mod_names[EFFECT_PARAMS - EFFECT_KNOBS][NAME_SIZE];
	const uint8_t *row = used[current_type()];
	int n = param - SP_EFFECT, mod = n - EFFECT_KNOBS, pair = mod / 2;

	if (param < SP_EFFECT)
		return false;
	if (param >= SP_SOUND_END) {
		*name = "LOCK";
	} else if (is_curve_param(param)) {
		*name = param == SP_ATTACK_CURVE ? "ATTCRV" : "DECCRV";
	} else if (param == SP_EFFECT) {
		*name = "EFFECT";
	} else if (mod < 0) {
		*name = names[row[n - EFFECT_TIME]];
	} else {
		/* SIZMOD1, SIZAMT1, SIZMOD2, SIZAMT2, FEEMODS, FEEMODA */
		static const char endings[][5] = {"MODS", "AMT"};
		char *text = mod_names[mod];

		memcpy(text, names[row[pair < 2 ? 0 : pair - 1]], 3);
		memcpy(text + 3, endings[pair < 2 && mod % 2 != 0], sizeof endings[0]);
		if (pair < 2)
			text[6] = '1' + pair;
		else if (mod % 2)
			text[6] = 'A';
		*name = text;
	}
	return true;
}

bool effect_param_text(int param, int value, char *out)
{
	static const char types[EFFECT_TYPES][NAME_SIZE] = {"Off", "Spiral", "Crystal", "Hall", "Room"};
	int like = param_like(param);

	if (is_curve_param(param)) {
		sound_param_format_value(&like, value, out);
		return true;
	}
	if (!is_effect_param(param))
		return false;
	const int rest = rest_of(current_type(), param - SP_EFFECT);

	if (rest != 0) {
		like = SP_VCF_MOD2_AMOUNT;
		value -= rest;
	}
	if (param == SP_EFFECT && static_cast<unsigned>(value) < EFFECT_TYPES)
		memcpy(out, types[value], NAME_SIZE);
	else if (param == SP_EFFECT + EFFECT_MIX)	/* the sound and the effect */
		snprintf(out, TEXT_SIZE, "%d:%d", 127 - value, value);
	else
		sound_param_format_value(&like, value, out);
	return true;
}

void effect_bar_scale(BarWidget *bar)
{
	if (is_curve_param(bar->param)) {
		const bool lock = bar->param == SP_CURVE_LOCK;

		bar->param = param_like(bar->param);
		if (bar->value > 0 && !lock)	/* the upper half has twice as many values */
			bar->value = (bar->value + 1) / 2;
	}
	if (!is_effect_param(bar->param))
		return;
	if (rest_of(current_type(), bar->param - SP_EFFECT) != 0) {
		bar->param = SP_VCF_MOD2_AMOUNT;
		bar->value -= EFFECT_CENTRE;
	} else {
		if (bar->param == SP_EFFECT)
			bar->value = bar->value * 127 / (EFFECT_TYPES - 1);
		bar->param = param_like(bar->param);
	}
}

bool effect_page_set_subpage(SectionPage *page, unsigned subpage)
{
	static const char titles[SUBPAGES][16] = {"MIX>Effect", "MIX>Effect2", "MIX>EffectMod1", "MIX>EffectMod2",
						  "MIX>EffectMod3", "MIX>EffectMod4"};
	unsigned n = subpage - EFFECT_SUBPAGE;
	int param = SP_EFFECT + SLOTS * n;
	MainView *view = sound_edit_page.main_view;

	at<uint32_t>(page, PAGE_SUBPAGE_COUNT) = EFFECT_SUBPAGE + SUBPAGES;
	if (n >= SUBPAGES)
		return false;
	page_set_title(page, titles[n]);
	if (n >= KNOB_SUBPAGES)
		param -= KNOB_SUBPAGES * SLOTS - EFFECT_KNOBS;
	for (int slot = 0; slot < SLOTS; slot++) {
		int bound = param++;

		if (n == KNOB_SUBPAGES - 1 && slot == SLOTS - 1)
			bound = SP_EFFECT_LOCK;
		else if (bound >= SP_EFFECT + EFFECT_PARAMS)
			bound = SP_NONE;
		cell_forget(slot);
		page_bind_slot(page, slot, bound);
	}
	view->full_redraw = 1;
	main_view_text_build(view, &part_records[part_state[SEL_PART]], GRAPH_EFFECT);
	at<uint8_t>(page, PAGE_LAST_GROUP) = at<uint8_t>(page, PAGE_GROUP);
	at<uint8_t>(page, PAGE_GROUP) = EFFECT_GROUP;
	at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
	screen_queue_post_update();
	return true;
}

void effect_settings_rest(PartRecord *part, int old_type)
{
	for (int i = EFFECT_TIME; i < EFFECT_KNOBS; i++) {
		const int param = SP_EFFECT + i, before = default_of(old_type, i), now = default_of(part->params[SP_EFFECT], i);

		if (now != before && part->params[param] == before) {
			sound_set_param(part, param, now);
			midi_sound_param_out(param, now);
		}
	}
}

/* The levels draw their picture again after an edit, and so does the effect. */
void MixPage::param_changed(int param)
{
	const PartRecord *part = &part_records[part_state[SEL_PART]];
	MainView *view = sound_edit_page.main_view;

	if (at<uint32_t>(this, PAGE_SUBPAGE) >= EFFECT_SUBPAGE) {
		if (param == SP_EFFECT)
			for (int slot = 0; slot < SLOTS; slot++)
				cell_forget(slot);
		if (is_effect_param(param))
			view->drawn = 0;
	} else if (at<uint8_t>(this, PAGE_GROUP) != 0) {
		main_view_text_build(view, part, GRAPH_NONE);
	} else if (param >= SP_MIX_OSC1_LEVEL && param <= SP_MIX_NOISE_LEVEL) {
		main_view_text_build(view, part, GRAPH_MIX);
	}
}

int mix_page_next_subpage(int subpage)
{
	return subpage < DIGIVCF_SUBPAGE ? DIGIVCF_SUBPAGE : subpage < EFFECT_SUBPAGE ? EFFECT_SUBPAGE : 0;
}

#ifdef WM_PATCH
bool mix_page_next_group(SectionPage *page)
{
	page->set_subpage(mix_page_next_subpage(at<int>(page, PAGE_SUBPAGE)));
	return true;
}
#endif
