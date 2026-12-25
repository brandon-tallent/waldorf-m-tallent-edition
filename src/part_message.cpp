/* The MIDI channel messages of a part. 1.11 drops the bend, slide and pressure an MPE sender sets before a Note On,
   and tests the key and velocity range of part 1 in Single mode too. */
#include "event_ring.h"
#include "midi_edit.h"
#include "part_midi.h"
#include "system.h"
#include "voices.h"

enum {
	CHANNELS = 16,
	BEND_CENTER = 8192,
	KEY_FIRST = 1,		/* the keys Single plays */
	KEY_LAST = 108,
};
enum MpeExpression { MPE_BEND, MPE_SLIDE, MPE_PRESSURE, MPE_EXPRESSIONS };

/* The last bend, slide and pressure of each MPE channel. The DSP gives them to sounding voices only, so a new
   note gets them after its Note On. The bend is kept less its centre, so that 0 is the right start for all. */
FEATURE_RAM static uint16_t expression[MPE_EXPRESSIONS][CHANNELS];

static void expression_send(unsigned kind, unsigned channel)
{
	unsigned value = expression[kind][channel] ^ (kind == MPE_BEND ? BEND_CENTER : 0);

	dsps_send(DSP_MSG_MPE_PITCH_BEND + kind, channel, value, value >> 8);
}

static void expression_set(unsigned kind, unsigned channel, unsigned value)
{
	expression[kind][channel] = value;
	expression_send(kind, channel);
}

/* The controllers that are modulation sources of the DSP, and their setting there. */
struct ControlSource {
	uint8_t controller, setting;
};
static const ControlSource control_sources[] = {
	{MIDI_CC_SUSTAIN, DSP_CTRL_SUSTAIN},
	{MIDI_CC_VOLUME, DSP_CTRL_VOLUME},
	{MIDI_CC_PAN, DSP_CTRL_PAN},
	{MIDI_CC_BREATH, DSP_CTRL_BREATH},
	{MIDI_CC_FOOT, DSP_CTRL_FOOT},
	{MIDI_CC_EXPRESSION, DSP_CTRL_EXPRESSION},
};

static void source_send(const PartRecord &part, unsigned controller, unsigned value)
{
	for (ControlSource source : control_sources)
		if (source.controller == controller) {
			dsps_send(DSP_MSG_PART_SETTING, part.index, source.setting, value);
			return;
		}
	for (unsigned i = 0; i < sizeof global_settings.ctrl; i++)
		if (global_settings.ctrl[i] == controller) {
			dsps_send(DSP_MSG_PART_SETTING, part.index, DSP_CTRL_A + i, value);
			return;
		}
}

/* Program Change and Bank Select. The view loads the sounds of all parts on the channel for one event, so only the first
   part that takes the message posts it. In 1.11 each of them did, and four parts loaded their sounds four times. */
static void load_post(const PartRecord &part, unsigned channel, unsigned value, unsigned type, bool multi, uint8_t PartRecord::*filter)
{
	if (global_settings.global_pc_filter || (multi && part.*filter))
		return;
	for (const PartRecord *other = part_records; multi && other != &part; other++)
		if (other->enable && other->midi_channel == part.midi_channel && !(other->*filter))
			return;
	event_post(channel, value, type);
}

static void control_change(PartRecord &part, unsigned channel, unsigned controller, unsigned value, bool multi, bool mpe)
{
	unsigned mapped = controller - MIDI_CC_MAP_FIRST, offset = controller - MIDI_CC_OFFSET_FIRST;

	switch (controller) {
	case MIDI_CC_MOD_WHEEL:
		if (!(multi && part.filter_mod_wheel))
			dsps_send(DSP_MSG_MOD_WHEEL, part.index, value);
		return;
	case MIDI_CC_BANK_LSB:
		load_post(part, channel, value, UI_EVT_MIDI_BANK_SELECT, multi, &PartRecord::filter_bank_select);
		return;
	}
	if (!mpe && global_settings.control_receive == 0)
		return;
	if (midi_nrpn(&part, channel, controller, value))
		return;
	if (mapped < MIDI_CC_MAP_COUNT && midi_cc_param_table[mapped] >= 0) {
		midi_control_edit(&part, midi_cc_param_table[mapped],
			value - (offset < MIDI_CC_OFFSET_COUNT ? midi_cc_value_base_table[offset] : 0));
		return;
	}
	switch (controller) {
	case MIDI_CC_ALL_NOTES_OFF:
		part_notes_end(part);
		return;
	case MIDI_CC_PAN:
		if (multi && part.filter_pan)
			return;
		sound_edit_param(&part, SP_VCA_PAN, value - MIDI_CENTER);
		break;
	case MIDI_CC_VOLUME:
		if (multi && part.filter_volume)
			return;
		sound_edit_param(&part, SP_INSTRUMENT_VOLUME, value);
		break;
	case MIDI_CC_SUSTAIN:
		part_pedal(part, value > MIDI_SWITCH_THRESHOLD);
		break;
	}
	source_send(part, controller, value);
}

/* message = status | data 1 << 8 | data 2 << 16. The arpeggiator calls this for every enabled part. Single takes the
   Global channel, or with MPE all of them, of which the first is the master; Multi takes the channel of the part,
   and only there its filters and ranges count. */
void midi_part_channel_message(PartRecord *record, uint32_t message)
{
	PartRecord &part = *record;
	unsigned type = message & MIDI_STATUS_TYPE_MASK, channel = message & MIDI_STATUS_CHANNEL_MASK;
	unsigned data1 = static_cast<uint8_t>(message >> 8), data2 = static_cast<uint8_t>(message >> 16);
	bool multi = global_settings.multi_mode != 0, mpe = !multi && global_settings.mpe_enabled == 1;
	bool master = channel == 0;

	if (!mpe) {
		if (channel + 1 != (multi ? part.midi_channel : global_settings.midi_channel))
			return;
		master = true;
	}
	switch (type) {
	case MIDI_NOTE_ON:
		if (multi ? data1 < part.key_low || data1 > part.key_high || data2 < part.velocity_low || data2 > part.velocity_high :
		    data1 < KEY_FIRST || data1 > KEY_LAST || data2 == 0)
			return;
		part_note_on(part, data1, data2, mpe ? channel : 0);
		if (mpe)
			for (unsigned kind = 0; kind < MPE_EXPRESSIONS; kind++)
				expression_send(kind, channel);
		return;
	case MIDI_NOTE_OFF:
		part_note_off(part, data1, data2, mpe ? channel : 0);
		return;
	case MIDI_POLY_PRESSURE:
		if (!mpe && !(multi && part.filter_poly_pressure))
			dsps_send(DSP_MSG_POLY_PRESSURE, part.index, data1, data2);
		return;
	case MIDI_CONTROL_CHANGE:
		if (mpe && data1 == MIDI_CC_SLIDE)
			expression_set(MPE_SLIDE, channel, data2);
		else if (master)
			control_change(part, channel, data1, data2, multi, mpe);
		return;
	case MIDI_PROGRAM_CHANGE:
		if (master)
			load_post(part, channel, data1, UI_EVT_MIDI_PROGRAM_CHANGE, multi, &PartRecord::filter_program_change);
		return;
	case MIDI_CHANNEL_PRESSURE:
		if (mpe)
			expression_set(MPE_PRESSURE, channel, data1);
		else if (!(multi && part.filter_channel_pressure))
			dsps_send(DSP_MSG_CHANNEL_PRESSURE, part.index, data1);
		return;
	case MIDI_PITCH_BEND:
		data1 |= data2 << 7;
		if (!master)
			expression_set(MPE_BEND, channel, data1 ^ BEND_CENTER);
		else if (!(multi && part.filter_pitch_bend))
			dsps_send(DSP_MSG_PITCH_BEND, part.index, data1, data1 >> 8);
		return;
	}
}
