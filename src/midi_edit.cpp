/* Sound edits that arrive over MIDI: SysEx, NRPN and control changes. */
#include "midi_edit.h"
#include "arp.h"
#include "event_ring.h"
#include "midi_event.h"
#include "platform.h"
#include "part_midi.h"
#include "storage_files.h"
#include "sysex.h"
#include "transfer.h"
#include "ui.h"
#include "voices.h"

enum {
	CC_DATA_MSB = 6,
	CC_DATA_LSB = 38,
	CC_NRPN_LSB = 98,
	CC_NRPN_MSB = 99,
	CC_RPN_LSB = 100,
	CC_RPN_MSB = 101,
	CHANNELS = 16,
	NUMBER_MASK = (1 << 14) - 1,
	DATA_BIAS = SYSEX_PARAM_BIAS >> 7,
	USER_WAVETABLES = 32,
	MODE_WITHOUT_WAVETABLES = 2,
	ENGINE_GAP_MS = 4,
};

/* The NRPN of each channel. Both are kept so that 0, their value after start-up, is the right start. */
FEATURE_RAM static struct {
	uint16_t number;	/* MSB * 128 + LSB with every bit inverted: 0 is 127/127, nothing selected */
	uint8_t data;		/* high 7 bits of the value, less those of 8192 */
} nrpn[CHANNELS];

static void user_wavetable_load(int number, int oscillator)
{
	int slot = number - USER_WAVETABLE_FIRST;

	if (slot < 0)
		return;
	wtslot_send_to_dsp(slot < USER_WAVETABLES ? slot : USER_WAVETABLES - 1, oscillator);
	screen_queue_post_update();
}

/* As the panel does it: the notes end first. */
static void engine_apply(const PartRecord &part)
{
	dsp_all_notes_off();
	delay_ms(ENGINE_GAP_MS);
	part_engine_send(part, true);
	delay_ms(ENGINE_GAP_MS);
}

/* The sound view takes a knob event for the selected part, and sends the engine of that one. */
void midi_edit_apply(uint32_t code, int value)
{
	PartRecord *part = &part_records[(code >> 8) & 3];
	int param = static_cast<uint8_t>(code);
	const int16_t *params = part->params;

	if (param >= SP_ARP_MODE)
		sound_param_apply_arp_lfo(param, value);
	else if (params[SP_MMWMODE] != MODE_WITHOUT_WAVETABLES) {
		if (param == SP_WAVE1_WAVETABLE)
			user_wavetable_load(value, 1);
		else if (param == SP_WAVE2_WAVETABLE)
			user_wavetable_load(value, 2);
	}
	sound_edit_param(part, param, value);
	if (param == SP_MMWMODE)
		engine_apply(*part);
	if ((param == SP_TRANSITION_ENABLE || param == SP_TRANSITION_NUMBER || param == SP_MMWMODE) &&
	    params[SP_TRANSITION_ENABLE] == 1 && params[SP_MMWMODE] == 0)
		transition_send_to_dsp(params[SP_TRANSITION_NUMBER], part->index);
	if (part->index != part_state[PS_PART])
		return;
	if (param == SP_MMWMODE)
		event_post(param, 0, UI_EVT_PARAM_CHANGED);
	else
		event_post(param | EDIT_FROM_MIDI, params[param], UI_EVT_KNOB);
}

void midi_control_edit(PartRecord *part, int param, int value)
{
	sound_edit_param(part, param, value);
	if (part->index == part_state[PS_PART])
		event_post(param, 0, UI_EVT_PARAM_CHANGED);
}

bool midi_nrpn(PartRecord *part, unsigned channel, unsigned controller, unsigned value)
{
	auto &selected = nrpn[channel];
	unsigned param = selected.number ^ NUMBER_MASK;

	switch (controller) {
	case CC_NRPN_MSB:
		selected.number = (selected.number & MIDI_DATA_MAX) | (value ^ MIDI_DATA_MAX) << 7;
		return true;
	case CC_NRPN_LSB:
		selected.number = (selected.number & ~MIDI_DATA_MAX) | (value ^ MIDI_DATA_MAX);
		return true;
	case CC_RPN_MSB:
	case CC_RPN_LSB:
		selected.number = 0;
		return false;
	case CC_DATA_MSB:
		selected.data = value ^ DATA_BIAS;
		return selected.number != 0;
	case CC_DATA_LSB:
		if (selected.number == 0)
			return false;
		if (param < SOUND_PARAM_COUNT) {
			int data = (selected.data ^ DATA_BIAS) << 7 | value;

			if (param == SP_TRANSITION_START_SAMPLE || param == SP_TRANSITION_END_SAMPLE)
				data |= part->params[param] & SOUND_FULLRES_BIT;
			else
				data -= SYSEX_PARAM_BIAS;
			event_post(part->index << 8 | param, data, UI_EVT_SET_SOUND_PARAM);
		}
		return true;
	}
	return false;
}
