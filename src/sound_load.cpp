/* A whole sound into a part. */
#include "sound_load.h"
#include "arp.h"
#include "platform.h"
#include "dsp_files.h"
#include "dsp_send.h"
#include "host_data.h"
#include "lfo_led.h"
#include "midi.h"
#include "notice.h"
#include "sound.h"
#include "storage_files.h"
#include "system.h"
#include "tune_voice.h"
#include "ui_views.h"
#include "voices.h"

enum { CENTER = 64 };

FEATURE_RAM static uint32_t polled_ms;
FEATURE_RAM static bool loading;
FEATURE_RAM static bool just_loaded;	/* the buffer still has the sound of the title that is drawn next */

void sound_load_poll()
{
	if (!loading)
		return;
	uint32_t now = Milliseconds::now();

	if (now == polled_ms)
		return;
	polled_ms = now;
	midi_in_and_panel_poll();
}

/* The M has one arpeggiator and one clock sync of the global LFO. The first enabled part sets both. */
static bool part_sets_arp(const PartRecord *part)
{
	for (const PartRecord &first : part_records)
		if (first.enable)
			return &first == part;
	return true;
}

/* 1.11 did only one of the two for some of the arpeggiator parameters. */
void sound_recall_param(PartRecord *part, int32_t param, int32_t value)
{
	sound_set_param(part, param, value);
	if (param >= SP_ARP_MODE && param <= SP_GLOBAL_LFO_MIDISYNCBARVALUE && part_sets_arp(part))
		sound_param_apply_arp_lfo(param, value);
}

/* The engine and its wavetables, so that the DSPs build each of them once. In 1.11 they built six for a sound. They begin with
   the start waves, so these go first. */
static void engine_apply(PartRecord *part)
{
	static const uint8_t in_order[] = {SP_WAVE1_WAVETABLE, SP_WAVE2_WAVETABLE};

	sound_set_param(part, SP_WAVE1_STARTWAVE, part->params[SP_WAVE1_STARTWAVE]);
	sound_set_param(part, SP_WAVE2_STARTWAVE, part->params[SP_WAVE2_STARTWAVE]);
	part_engine_send(*part, false);
	for (int param : in_order)
		sound_set_param(part, param, part->params[param]);
}

static void lfo_leds_apply(const int16_t *params)
{
	lfo_led_field<uint16_t>(k::LFO_STATE_LFO1_RANGE) = params[SP_LFO1_RANGE];
	lfo_led_field<uint16_t>(k::LFO_STATE_LFO2_RANGE) = params[SP_LFO2_RANGE];
	lfo_led_field<uint16_t>(k::LFO_STATE_LFO1_SHAPE) = params[SP_LFO1_SHAPE];
	lfo_led_field<uint16_t>(k::LFO_STATE_LFO2_SHAPE) = params[SP_LFO2_SHAPE];
	lfo_led_field<float>(k::LFO_STATE_LFO1_RATE) = params[SP_LFO1_RATE] * LFOLED_RATE_SCALE;
	lfo_led_field<float>(k::LFO_STATE_LFO2_RATE) = params[SP_LFO2_RATE] * LFOLED_RATE_SCALE;
	lfo_led_set_lfo1_symmetry(params[SP_LFO1_SYMMETRY] + CENTER);
	lfo_led_set_lfo2_symmetry(params[SP_LFO2_SYMMETRY] + CENTER);
}

/* The DSPs learn first what the notes do and which files the sound plays, so that they are ready for the blocks when these
   come. All parameters follow in a batch, and then what the next note begins with. 1.11 waited 4 ms after the notes and 15 us
   after each parameter, and held the panel, MIDI and the screen for 50 ms. */
void sound_apply(const char *name, const int16_t *params, const SoundExtra &extra, PartRecord *part)
{
	/* What the notes and the files need to know. */
	static const uint8_t first[] = {SP_MMWMODE, SP_PLAYMODE, SP_WAVE1_WAVETABLE, SP_WAVE2_WAVETABLE, SP_WAVE1_STARTWAVE,
		SP_WAVE2_STARTWAVE, SP_TRANSITION_ENABLE, SP_TRANSITION_NUMBER, SP_TRANSITION_LOOP_TYPE, SP_TRANSITION_START_SAMPLE,
		SP_TRANSITION_END_SAMPLE};

	loading = true;
	for (int param : first)
		sound_set_param_clamped(part, param, params[param]);
	part_sound_changes(*part);
	part_files_choose(*part);
	sound_copy_name(part->name, name);
	dsp_batch_begin();
	engine_apply(part);
	for (int param = 0; param < SOUND_PARAM_COUNT; param++)
		if (param != SP_WAVE1_WAVETABLE && param != SP_WAVE2_WAVETABLE)
			sound_recall_param(part, param, params[param]);
	if (part->params[SP_CURVE_LOCK] == 0)
		curves_apply(part, extra.curves);
	else
		curves_own(*part) = extra.curves;
	if (part->params[SP_EFFECT_LOCK] == 0)
		effect_apply(part, extra.effect);
	else
		effect_own(*part) = extra.effect;
	dsp_batch_end();
	part_files_first(*part);
	lfo_leds_apply(part->params);
	loading = false;
}

/* 1.11 left a Modern sound or a Transition silent until it was loaded again. */
void autotune_done()
{
	for (PartRecord &part : part_records)
		if (part.enable) {
			part_files_choose(part);
			engine_apply(&part);
		}
	popup_stay();
}

/* The value of a parameter in a random sound: around the one of the Init Sound, or around the middle. */
static int random_value(int32_t param, int32_t center)
{
	if (random_settings.def_middle) {
		const int32_t type = param_type(param);
		const Range range = param_type_range(type);

		center = (range.max - range.min) / 2;
	}
	return sound_param_randomized(param, center);
}

/* The Init Sound or a random one in the current part. 1.11 then sent the engine of part 1, whichever the part, ended the
   notes of all parts and waited 8 ms. */
void sound_reset_and_apply(int32_t randomize)
{
	PartRecord *part = &part_records[part_state[k::SEL_PART]];

	for (int32_t param = 0; param < SOUND_PARAM_COUNT; param++) {
		const int32_t value = sound_param_default(param);

		sound_set_param_clamped(part, param, randomize ? random_value(param, value) : value);
	}
	sound_apply(randomize ? str_init_random_ram : str_init_sound_ram, part->params, extra_defaults, part);
}

int sound_slot_load_apply(SoundIo *io, int bank, int slot, void *name, PartRecord *part)
{
	loading = true;
	int result = sound_slot_read(io, bank, slot, name);

	if (result == 0) {
		SoundExtra extra;

		extra_read(io->record, io->record.params, extra);
		sound_apply(io->record.name, io->record.params, extra, part);
	}
	loading = false;
	just_loaded = result == 0;
	return result;
}

void stored_name(SoundIo *io, int bank, int slot, char *name)
{
	name[0] = 0;
	if (just_loaded)
		sound_copy_name(name, io->record.name);
	else
		sound_slot_read(io, bank, slot, name);
	just_loaded = false;
}

void start_sound(void *view, int bank, int slot, int part)
{
	/* A part that Multi turns on before it has a sound has the Init Sound. */
	for (PartRecord &each : part_records)
		effect_apply(&each, effect_defaults);
	for (uint32_t dsp = 0; dsp < system_dsp_count; dsp++)
		dsp_send_global_param(DSP_VCF_TUNE_VOICE, NO_VOICE, dsp);
	part_assign_sound(view, bank, slot, part);
	if (global_settings.multi_mode)
		sound_view_refresh_titles(view, 0);
	else
		sound_view_show_sound_name(view);
}
