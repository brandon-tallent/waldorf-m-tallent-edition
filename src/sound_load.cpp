/* A whole sound into a part. */
#include "sound_load.h"
#include "arp.h"
#include "delay.h"
#include "platform.h"
#include "dsp_link.h"
#include "lfo_led.h"
#include "micros.h"
#include "midi.h"
#include "sound.h"
#include "storage_files.h"
#include "system.h"
#include "transfer.h"
#include "tune_voice.h"
#include "ui_views.h"
#include "voices.h"

enum {
	NOTES_OFF_MS = 4,
	PARAM_GAP_US = 15,
	SETTLE_MS = 10,
	CENTER = 64,
};

FEATURE_RAM static uint32_t polled_ms;
FEATURE_RAM static bool loading;

void sound_load_poll()
{
	if (!loading)
		return;
	uint32_t now = static_cast<uint32_t>(micros_since_boot() / 1000);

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

static void notes_off()
{
	dsp_send_all_notes_off(0);
	dsp_send_all_notes_off(1);
}

/* The wavetable of an oscillator: a user wavetable goes to the DSPs first. */
static void wavetable_apply(PartRecord *part, int param, int oscillator)
{
	uint8_t number = part->params[param];

	if (number >= USER_WAVETABLE_FIRST) {
		wtslot_send_to_dsp(number - USER_WAVETABLE_FIRST, oscillator);
		delay_ms(SETTLE_MS);
	}
	sound_set_param(part, param, number);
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

/* The wavetables go last, so that the DSPs build each of them once. 1.11 had them built six times, 370 ms for a sound of
   the Modern engine, and held the panel, MIDI and the screen for 50 ms. */
void sound_apply(const char *name, const int16_t *params, PartRecord *part)
{
	const int16_t *stored = part->params;

	loading = true;
	notes_off();
	delay_ms(NOTES_OFF_MS);
	sound_copy_name(part->name, name);
	notes_off();
	for (int param = 0; param < SOUND_PARAM_COUNT; param++) {
		if (param == SP_WAVE1_WAVETABLE || param == SP_WAVE2_WAVETABLE)
			sound_set_param_clamped(part, param, params[param]);
		else
			sound_recall_param(part, param, params[param]);
		delay_us64(PARAM_GAP_US);
	}
	part_engine_send(*part, false);
	wavetable_apply(part, SP_WAVE1_WAVETABLE, 1);
	wavetable_apply(part, SP_WAVE2_WAVETABLE, 2);
	if (stored[SP_TRANSITION_ENABLE] == 1 && stored[SP_MMWMODE] == 0) {
		transition_send_to_dsp(stored[SP_TRANSITION_NUMBER], part->index);
		delay_ms(SETTLE_MS);
	}
	lfo_leds_apply(stored);
	loading = false;
}

int sound_slot_load_apply(SoundIo *io, int bank, int slot, void *name, PartRecord *part)
{
	loading = true;
	int result = sound_slot_read(io, bank, slot, name);

	if (result == 0)
		sound_apply(io->record.name, io->record.params, part);
	loading = false;
	return result;
}

void start_sound(void *view, int bank, int slot, int part)
{
	for (uint32_t dsp = 0; dsp < system_dsp_count; dsp++)
		dsp_send_global_param(DSP_VCF_TUNE_VOICE, NO_VOICE, dsp);
	part_assign_sound(view, bank, slot, part);
	if (global_settings.multi_mode)
		sound_view_refresh_titles(view, 0);
	else
		sound_view_show_sound_name(view);
}
