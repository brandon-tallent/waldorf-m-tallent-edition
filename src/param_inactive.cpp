/* Sound parameters that the current settings of a part leave without effect, as the DSP renders them:
   the panel greys their cells and ignores their encoders. And the modulation source lists, which Shift steps
   through by group. */
#include "screens.h"
#include "sound.h"
#include "host_constants.h"
#include "system.h"
#include "voices.h"

using namespace k;

enum { VALUE_ENCODERS = 4, CELL_SOUND = 0 /* ParamCell::kind */ };
enum { ENGINE_CLASSIC = 0, ENGINE_MODERN = 1, ENGINE_MVA = 2 };

static bool between(int param, int first, int last)
{
	return param >= first && param <= last;
}

static bool transition_param(int param)
{
	return between(param, SP_TRANSITION_NUMBER, SP_TRANSITION_END_SAMPLE);
}

/* The digital filter parameters only the Modern and MVA paths read. */
static bool digivcf_modern_param(int param)
{
	return between(param, SP_DIGIVCF_ENV_AMOUNT, SP_DIGIVCF_RESMOD_AMOUNT) || param == SP_DIGIVCF_EXTRA_MOD_SRC
		|| param == SP_DIGIVCF_EXTRA_MOD_AMOUNT;
}

static bool digivcf_param(int param)
{
	return param == SP_DIGIVCF_CUTOFF || param == SP_DIGIVCF_RESONANCE || param == SP_DIGIVCF_TYPE
		|| param == SP_DIGIVCF_MOD2_SOURCE || param == SP_DIGIVCF_MOD2_AMOUNT || param == SP_DIGIVCF_EXTRAPARAM
		|| digivcf_modern_param(param);
}

static bool algorithm_param(int param)
{
	return between(param, SP_WAVE1_METAPARAM_ALGO, SP_WAVE2_METAPARAM_MOD_AMOUNT);
}

bool sound_param_inactive(const PartRecord *part, int param)
{
	const int16_t *p = part->params;
	int engine = p[SP_MMWMODE];
	bool transition = engine == ENGINE_CLASSIC && p[SP_TRANSITION_ENABLE] == 1;
	bool fm = engine == ENGINE_MODERN && p[SP_FM_ENABLE_MM] == 1;

	if (digivcf_param(param) && p[SP_DIGIVCF_ENABLED] == 0)
		return true;
	if (param == SP_VOICESTEALMODE || param == SP_VOICE_LIMIT)
		return global_settings.multi_mode != 0 || !part_is_poly(*part);
	if (algorithm_param(param))
		return engine != ENGINE_MVA;
	if (param == SP_TRANSITION_ENABLE)
		return engine != ENGINE_CLASSIC;
	if (transition_param(param))
		return !transition;
	if (param == SP_OSC_ASICBUG)
		return engine != ENGINE_CLASSIC || transition;
	if (param == SP_FM_ENABLE_MM)
		return engine != ENGINE_MODERN;
	if (param == SP_FM_DEPTH_MM)
		return !fm;
	if (param == SP_SMOOTH_SCAN_WT)
		return engine != ENGINE_MODERN || fm;
	if (param == SP_OSCS_DEREZ)
		return engine != ENGINE_MODERN;
	if (param == SP_WAVE1_WAVETRAVELMODE || param == SP_WAVE2_WAVETRAVELMODE || digivcf_modern_param(param))
		return engine == ENGINE_CLASSIC;
	if (param == SP_WAVE1_WAVETABLE)
		return engine == ENGINE_MVA;
	if (param == SP_WAVE2_WAVETABLE)
		return engine == ENGINE_MVA || transition;
	return false;
}

void param_cell_dim(ParamCell *cell)
{
	bool dimmed = cell->kind == CELL_SOUND && cell->param >= 0 && cell->record && sound_param_inactive(cell->record, cell->param);

	if (dimmed == cell->dimmed)
		return;
	cell->dimmed = dimmed;
	for (LabelWidget *label : {&cell->name_label, &cell->value_label}) {
		label->foreground = dimmed ? COLOR_INACTIVE : COLOR_LIGHT_GREY;
		label->dirty = 1;
	}
	cell->name_done = 0;
}

/* First source of each group in the modulation source list: off, wheel and bend, LFOs, envelopes, MIDI
   controllers, assignable controllers, keyboard, global LFO, MAX, min, per-note sources, MPE Y. */
static const uint8_t mod_source_groups[] = {0, 1, 3, 5, 10, 16, 24, 29, 30, 31, 32, 37};
enum { PARAM_TYPE_MOD_SOURCE = 7, MOD_SOURCE_GROUPS = sizeof mod_source_groups };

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

bool section_page_event(SectionPage *page, int code, int value, int type)
{
	unsigned slot = code - ENC_VALUE0;

	if (type != UI_EVT_ENCODER || slot >= VALUE_ENCODERS)
		return false;
	int param = reinterpret_cast<int *>(reinterpret_cast<uint8_t *>(page) + PAGE_PARAMS)[slot];
	PartRecord *part = &part_records[part_state[SEL_PART]];

	if (param < 0)
		return false;
	if (sound_param_inactive(part, param))
		return true;
	if (!part_state[SEL_SHIFT_HELD] || static_cast<int8_t>(sound_param_type_table[param + 1]) != PARAM_TYPE_MOD_SOURCE)
		return false;
	/* One group a detent: the panel multiplies quick ones by 4 or 8. */
	sound_edit_param(part, param, mod_source_group_step(part->params[param], value < 0 ? -1 : 1));
	event_post(param, part->params[param], UI_EVT_KNOB);
	return true;
}
