/* What the panel changes, sent as MIDI to the outputs the Global parameter Controls Send selects. */
#include <string.h>
#include "din_out.h"
#include "effect_slot.h"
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

/* What waits for the DIN output, with the newest value of each parameter. A SysEx message takes 4 ms there and a pot
   moves on every 2 ms; 1.11 put all of them in a ring of 1024 bytes, late by up to 0.3 s, and wrote over what was still in it. */
enum {
	LATER_MAX = 8,
	DIN_AHEAD = 12,			/* bytes in the ring */
	DIN_SPARE = 64,			/* what a dump leaves free there for notes and the clock */
	SYSEX_VALUE_AT = 8,
	CONTROLLER_VALUE_AT = 2,
	PROGRAM_CHANGE_LENGTH = 2,
};
FEATURE_RAM static struct {
	uint8_t count;
	ShortSysex messages[LATER_MAX];
} later;

struct TxRing : mcu::UART_Transmitter_INT {
	static int waiting(mcu::UART_Transmitter_INT &ring) { return (ring.*(&TxRing::txBuffer)).count; }
	static int room(mcu::UART_Transmitter_INT &ring) { return (ring.*(&TxRing::txBuffer)).length - waiting(ring); }
};

void din_message(mcu::UART_Transmitter_INT *ring, const uint8_t *bytes, int length)
{
	if (TxRing::room(*ring) >= length + DIN_SPARE)
		ring->transmit(const_cast<uint8_t *>(bytes), length);
}

static void later_first_out()
{
	midi_din_tx_ring_ptr->transmit(later.messages[0].bytes, later.messages[0].length);
	later.count--;
	memmove(&later.messages[0], &later.messages[1], later.count * sizeof later.messages[0]);
}

void midi_later_out()
{
	while (later.count != 0 && TxRing::waiting(*midi_din_tx_ring_ptr) < DIN_AHEAD)
		later_first_out();
}

/* The same but for the value. */
static bool same_target(const ShortSysex &a, const ShortSysex &b)
{
	unsigned i = a.length == SYSEX_LEN_PARAM ? SYSEX_VALUE_AT : CONTROLLER_VALUE_AT;

	if (a.length != b.length)
		return false;
	while (i-- != 0)
		if (a.bytes[i] != b.bytes[i])
			return false;
	return true;
}

static void send_din(const ShortSysex &m)
{
	/* Nothing goes past a program change. */
	for (unsigned i = later.count; i-- != 0 && later.messages[i].length != PROGRAM_CHANGE_LENGTH;)
		if (same_target(later.messages[i], m)) {
			later.messages[i] = m;
			return;
		}
	if (later.count == LATER_MAX) {
		while (TxRing::room(*midi_din_tx_ring_ptr) < DIN_SPARE)		/* behind a dump */
			vTaskDelay(1);
		later_first_out();
	}
	later.messages[later.count++] = m;
	midi_later_out();
}

/* A SysEx message of 12 bytes, or a channel message of two or three. */
static void send(ShortSysex &m)
{
	int output = global_param_get(GLOBAL_PARAM_CONTROL_SEND);

	if (output & OUTPUT_DIN)
		send_din(m);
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

void midi_sound_param_out(int param, int value)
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
		midi_sound_param_out(SP_OSC2_OCTAVE, value - OCTAVE_OFFSET);
	else
		send_channel(MIDI_CONTROL_CHANGE, controller, value, 3);
}

uint32_t midi_knob_out(uint32_t code, int value)
{
	uint32_t param = code & ~EDIT_FROM_MIDI;
	bool from_midi = code != param;

	part_state[k::SEL_SKIP_NEXT_CC] = from_midi;	/* 1.11 sends the control change unless this is set */
	if (!from_midi && param < SP_SOUND_END &&
	    (param >= KNOBS_WITH_CC || static_cast<int8_t>(knob_cc_table[param]) <= 0))
		midi_sound_param_out(param, value);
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
	send_channel(MIDI_PROGRAM_CHANGE, slot, 0, PROGRAM_CHANGE_LENGTH);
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
