/* Sound edits that arrive over MIDI: SysEx, NRPN and control changes. */
#include "midi_edit.h"
#include "effect_slot.h"
#include "event_ring.h"
#include "midi_event.h"
#include "panel_edit.h"
#include "platform.h"
#include "part_midi.h"
#include "sysex.h"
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
	RPN_BEND_RANGE = 0,
	DATA_BIAS = SYSEX_PARAM_BIAS >> 7,
};

/* The NRPN of each channel. Both are kept so that 0, their value after start-up, is the right start. */
FEATURE_RAM static struct {
	uint16_t number;	/* MSB * 128 + LSB with every bit inverted: 0 is 127/127, nothing selected */
	uint8_t data;		/* high 7 bits of the value, less those of 8192 */
} nrpn[CHANNELS];

/* The RPN of each channel, inverted in the same way. */
FEATURE_RAM static uint16_t rpn[CHANNELS];

/* The sound view takes a knob event for the selected part, and sends the engine of that one. */
void midi_edit_apply(uint32_t code, int value)
{
	PartRecord *part = &part_records[(code >> EDIT_PART_SHIFT) & 3];
	int param = code & ((1 << EDIT_PART_SHIFT) - 1);
	const int16_t *params = part->params;
	const int engine = params[SP_MMWMODE];

	if (param >= SP_SOUND_END)
		return;
	sound_edit_apply(part, param, value);
	if (params[SP_MMWMODE] != engine)
		part_engine_changed(*part);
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

bool midi_rpn(PartRecord *part, unsigned channel, unsigned controller, unsigned value)
{
	uint16_t &selected = rpn[channel];

	switch (controller) {
	case CC_NRPN_MSB:
	case CC_NRPN_LSB:
		selected = 0;
		return false;
	case CC_RPN_MSB:
		selected = (selected & MIDI_DATA_MAX) | (value ^ MIDI_DATA_MAX) << 7;
		return false;
	case CC_RPN_LSB:
		selected = (selected & ~MIDI_DATA_MAX) | (value ^ MIDI_DATA_MAX);
		return false;
	case CC_DATA_MSB:
		if (part && (selected ^ NUMBER_MASK) == RPN_BEND_RANGE)
			part_bend_range_set(part, value);
		return selected != 0;
	case CC_DATA_LSB:
		return selected != 0;
	}
	return false;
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
		if (param < SP_SOUND_END) {
			int data = (selected.data ^ DATA_BIAS) << 7 | value;

			if (param == SP_TRANSITION_START_SAMPLE || param == SP_TRANSITION_END_SAMPLE)
				data |= part->params[param] & SOUND_FULLRES_BIT;
			else
				data -= SYSEX_PARAM_BIAS;
			event_post(part->index << EDIT_PART_SHIFT | param, data, UI_EVT_SET_SOUND_PARAM);
		}
		return true;
	}
	return false;
}
