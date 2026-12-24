/* What the panel changes, sent as MIDI to the outputs the Global parameter Controls Send selects. */
#include <string.h>
#include "midi_edit.h"
#include "event_ring.h"
#include "host_data.h"
#include "midi_event.h"
#include "part_midi.h"
#include "storage_files.h"
#include "sysex.h"
#include "system.h"
#include "ui_views.h"

enum {
	SOUND_PARAM_ID = 0x71,
	MULTI_PARAM_ID = 0x7B,
	STATE_ID = 0x61,
	CC_OSC2_OCTAVE = 38,
	OCTAVE_OFFSET = 2,		/* control change value of octave 0 */
	PART_TOP_BIT_SHIFT = 8,		/* bit 14 of a 15-bit value travels as bit 6 of the part byte */
	KNOBS_WITH_CC = 181,		/* 1.11 sends no control change for a higher parameter */
	BANK_MASK = 15,
	STATE_KNOWN = 0x80,
};

struct ShortSysex {
	uint16_t length;
	uint8_t bytes[SYSEX_LEN_PARAM];
};

/* A SysEx message of 12 bytes, or a channel message of two or three. */
static void send(ShortSysex &m)
{
	int output = global_param_get(GLOBAL_PARAM_CONTROL_SEND);

	if (output & OUTPUT_DIN)
		midi_din_tx_ring_ptr->transmit(m.bytes, m.length);
	if (!(output & OUTPUT_USB))
		return;
	if (m.length == SYSEX_LEN_PARAM)
		usb_midi_send_sysex(usb_midi_device.tx, &m.length);
	else
		usb_midi_send_short(usb_midi_device.tx, m.bytes[0] | m.bytes[1] << 8 | m.bytes[2] << 16);
}

/* On the channel of the current part in Multi mode, else the Global channel, or channel 1 with MPE on. */
static void send_channel(int kind, int data1, int data2, int length)
{
	int channel = 1;

	if (global_settings.multi_mode)
		channel = part_records[part_state[PS_PART]].midi_channel;
	else if (global_param_get(GLOBAL_PARAM_MPE_ENABLED) != 1)
		channel = global_param_get(GLOBAL_PARAM_MIDI_CHANNEL);
	ShortSysex m = {static_cast<uint16_t>(length), {static_cast<uint8_t>(kind | ((channel - 1) & MIDI_STATUS_CHANNEL_MASK)),
		static_cast<uint8_t>(data1), static_cast<uint8_t>(data2)}};

	send(m);
}

/* Number and value travel as 14 bits, the number plus 8192. */
static void send_param(int id, int part, int number, int value)
{
	number += SYSEX_PARAM_BIAS;
	ShortSysex m = {SYSEX_LEN_PARAM, {MIDI_STATUS_SYSEX, SYSEX_MFR_WALDORF, SYSEX_DEV_M, 0, static_cast<uint8_t>(id),
		static_cast<uint8_t>(part), static_cast<uint8_t>(number & MIDI_DATA_MAX), static_cast<uint8_t>(number >> 7),
		static_cast<uint8_t>(value & MIDI_DATA_MAX), static_cast<uint8_t>((value >> 7) & MIDI_DATA_MAX), 0,
		MIDI_STATUS_EOX}};

	send(m);
}

static void send_sound_param(int param, int value)
{
	int part = global_settings.multi_mode ? part_state[PS_PART] : 0;

	if (param == SP_TRANSITION_START_SAMPLE || param == SP_TRANSITION_END_SAMPLE)
		part |= (value & SOUND_FULLRES_BIT) >> PART_TOP_BIT_SHIFT;
	else
		value += SYSEX_PARAM_BIAS;
	send_param(SOUND_PARAM_ID, part, param, value);
}

void midi_send_control_change(uint32_t controller, uint32_t value)
{
	if (controller == CC_OSC2_OCTAVE)
		send_sound_param(SP_OSC2_OCTAVE, value - OCTAVE_OFFSET);
	else
		send_channel(MIDI_CONTROL_CHANGE, controller, value, 3);
}

uint32_t midi_knob_out(uint32_t code, int value)
{
	uint32_t param = code & ~EDIT_FROM_MIDI;
	bool from_midi = code != param;

	part_state[k::SEL_SKIP_NEXT_CC] = from_midi;	/* 1.11 sends the control change unless this is set */
	if (!from_midi && param < SOUND_PARAM_COUNT &&
	    (param >= KNOBS_WITH_CC || static_cast<int8_t>(knob_cc_table[param]) <= 0))
		send_sound_param(param, value);
	return param;
}

void part_set_field_out(PartRecord *record, int field, int value)
{
	part_set_field(record, field, value);
	send_param(MULTI_PARAM_ID, record->index, field, part_get_field(record, field) + SYSEX_PARAM_BIAS);
}

void part_assign_sound_out(void *view, int bank, int slot, int part)
{
	part_assign_sound(view, bank, slot, part);
	send_channel(MIDI_CONTROL_CHANGE, MIDI_CC_BANK_LSB, bank, 3);
	send_channel(MIDI_PROGRAM_CHANGE, slot, 0, 2);
}

void midi_state_bytes(uint8_t out[SYSEX_LEN_PARAM])
{
	const uint8_t bytes[SYSEX_LEN_PARAM] = {MIDI_STATUS_SYSEX, SYSEX_MFR_WALDORF, SYSEX_DEV_M, 0, STATE_ID,
		static_cast<uint8_t>(global_settings.multi_mode & 1),
		static_cast<uint8_t>(part_state[k::PS_BANK] & BANK_MASK),
		static_cast<uint8_t>(part_state[k::PS_SOUND] & MIDI_DATA_MAX),
		static_cast<uint8_t>(part_state[k::PS_MULTI] & MIDI_DATA_MAX),
		static_cast<uint8_t>(voice_alloc_table.count), part_state[PS_PART], MIDI_STATUS_EOX};

	memcpy(out, bytes, sizeof bytes);
}

void midi_state_out()
{
	FEATURE_RAM static uint8_t sent;
	uint8_t state = STATE_KNOWN | (global_settings.multi_mode & 1) << 2 | part_state[PS_PART];

	if (sent != 0 && sent != state) {
		ShortSysex m = {SYSEX_LEN_PARAM, {}};

		midi_state_bytes(m.bytes);
		send(m);
	}
	sent = state;
}
