/* SysEx: mode, state, Global parameters, Single dumps and Part settings. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "sysex_in.h"
#include "bank_files.h"
#include "din_out.h"
#include "dsp_update.h"
#include "effect_slot.h"
#include "file_transfer.h"
#include "host_update.h"
#include "host_data.h"
#include "main_loop.h"
#include "midi_edit.h"
#include "notice.h"
#include "platform.h"
#include "sound.h"
#include "sound_load.h"
#include "storage_files.h"
#include "sysex.h"
#include "system.h"
#include "ui.h"
#include "ui_views.h"

enum {
	ID_REQ_STATE = 0x60,
	ID_REQ_MODE = 0x64,
	ID_REQ_SINGLE = 0x74,
	ID_REQ_GLOBAL_PARAM = 0x7C,
	ID_GLOBAL_PARAM = 0x7D,
	LENGTH_REQUEST = 9,

	/* Bytes of a message. */
	B_MAKER = 1, B_MODEL = 2, B_ID = 4, B_PART = 5, B_PARAM = 6, B_NAME = 6, B_VALUE = 8, B_UPDATE = 10,
	B_BANK = 32, B_SLOT = 33, B_EDIT = 34, B_HIGH_BITS = 35, B_DATA = 36,
	PART_MASK = 3,
	/* B_HIGH_BITS: bit 0 is Smooth Scan, bits 1 and 2 are bit 14 of the transition start and end. */
	START_BIT = 1, END_BIT = 2, FULLRES_SHIFT = 14,

	ENCODER_MULTI = 26,
	SOUND_VIEW = 24,		/* the sound view in the UI context */
	BANK_MASK = 15,
	BANK_WITH_SLOT = 1,		/* 73h: byte 33 has the slot */
	SAVED_TEXT = 32,

	/* A Single dump with an effect has its parameters between the fill byte and F7, two bytes each like the others. 1.11
	   and the editors made for it take only the length without them. */
	EFFECT_AT = SYSEX_LEN_SINGLE_DUMP - 1,
	SYSEX_LEN_EFFECT_DUMP = SYSEX_LEN_SINGLE_DUMP + 2 * EFFECT_PARAMS,
	CURVES_AT = EFFECT_AT + 2 * EFFECT_PARAMS,
	SYSEX_LEN_CURVES_DUMP = SYSEX_LEN_EFFECT_DUMP + 2 * 2,	/* the effect, on or Off, and the envelope curves */

	PART_BLOCK = 64,		/* bytes of a part in an arrangement dump */
	PART_FIELDS = 27,
};

static int read14(const uint8_t *b)
{
	return b[0] | b[1] << 7;
}

static void put14(uint8_t *b, int value)
{
	b[0] = value & MIDI_DATA_MAX;
	b[1] = value >> 7 & MIDI_DATA_MAX;
}

static bool full_resolution(int param)
{
	return param == SP_TRANSITION_START_SAMPLE || param == SP_TRANSITION_END_SAMPLE;
}

/* ---- answers, on DIN and USB ---- */

struct Reply {
	uint16_t length;
	uint8_t b[SYSEX_LEN_PARAM];
};

static void reply(Reply &r)
{
	r.length = sizeof r.b;
	din_message(midi_din_tx_ring_ptr, r.b, sizeof r.b);
	usb_midi_send_sysex(usb_midi_device.tx, &r.length);
}

void sysex_send_part_sound(const SoundRecord *sound, uint8_t byte5)
{
	static const uint8_t header[] = {MIDI_STATUS_SYSEX, SYSEX_MFR_WALDORF, SYSEX_DEV_M, 0, SYSEX_ID_SINGLE_DUMP};
	const int16_t *params = sound->params;
	struct {
		uint16_t length;
		uint8_t b[SYSEX_LEN_CURVES_DUMP];
	} m = {};
	SoundExtra extra;

	memcpy(m.b, header, sizeof header);
	m.b[B_PART] = byte5;
	strncpy(reinterpret_cast<char *>(&m.b[B_NAME]), sound->name, SOUND_NAME_LEN);
	m.b[B_HIGH_BITS] = (params[SP_SMOOTH_SCAN_WT] & 1) |
		(params[SP_TRANSITION_START_SAMPLE] >> FULLRES_SHIFT & 1) << START_BIT |
		(params[SP_TRANSITION_END_SAMPLE] >> FULLRES_SHIFT & 1) << END_BIT;
	for (int i = 0; i < SOUND_PARAMS_SENT; i++)
		put14(&m.b[B_DATA + 2 * i], params[i] + (full_resolution(i) ? 0 : SYSEX_PARAM_BIAS));
	m.b[SYSEX_LEN_SINGLE_DUMP - 2] = SYSEX_DUMP_FILL;
	m.length = SYSEX_LEN_SINGLE_DUMP;
	extra_read(sound_file_rec.record, params, extra);
	const bool curved = extra.curves.attack != 0 || extra.curves.decay != 0;

	if (curved || extra.effect.v[EFFECT_TYPE] != EFFECT_OFF) {
		for (int i = 0; i < EFFECT_PARAMS; i++)
			put14(&m.b[EFFECT_AT + 2 * i], extra.effect.v[i] + SYSEX_PARAM_BIAS);
		m.length = SYSEX_LEN_EFFECT_DUMP;
	}
	if (curved) {
		put14(&m.b[CURVES_AT], extra.curves.attack + SYSEX_PARAM_BIAS);
		put14(&m.b[CURVES_AT + 2], extra.curves.decay + SYSEX_PARAM_BIAS);
		m.length = SYSEX_LEN_CURVES_DUMP;
	}
	m.b[m.length - 1] = MIDI_STATUS_EOX;
	din_message(midi_din_tx_ring_ptr, m.b, m.length);
	usb_midi_send_sysex(usb_midi_device.tx, &m.length);
}

void sysex_send_single_sound(const SoundRecord *sound)
{
	sysex_send_part_sound(sound, SYSEX_DUMP_BYTE5);
}

/* ---- Global parameters ---- */

/* Their numbers in a message. 0 answers 1; 1 to 26 are the ids 0 to 25, then come the VCF tunes, the serial
   number, the random spreads, Instant Load, two of the transition loader, and from 65 on the id plus 1. 1.11 knows
   them up to 80. 94 is the LED of the Single/Multi encoder, 95 the notes at a change of the sound, 96 and 97 the
   places of the encoders, 98 the pages of the envelopes. */
enum {
	WIRE_VCF_TUNES = 27,
	WIRE_SERIAL = 43,
	WIRE_RANDOM = 54,
	WIRE_INSTANT_LOAD = 62,
	WIRE_TRANSITION_FILE = 63,
	WIRE_TRANSITION_SLOT = 64,
	WIRE_VCA_SCALES = 65,
	WIRE_MULTI_LED = GLOBAL_PARAM_TT_FILE_NUM + 2,
	WIRE_PROGRAM_CHANGE,
	WIRE_MAIN_ENCODERS,
	WIRE_ENVELOPE_DIALS,
	WIRE_ENVELOPE_PAGES,
	WIRE_MAX = WIRE_ENVELOPE_PAGES,
};

static int wire_id(unsigned n)
{
	if (n >= WIRE_MULTI_LED)
		return n - WIRE_MULTI_LED + GLOBAL_PARAM_MULTI_LED;
	if (n >= WIRE_VCA_SCALES || n < WIRE_VCF_TUNES)
		return n - 1;
	if (n < WIRE_SERIAL)
		return n - WIRE_VCF_TUNES + GLOBAL_PARAM_VCF_TC_VOICE00;
	if (n < WIRE_INSTANT_LOAD)
		return n - WIRE_RANDOM + GLOBAL_PARAM_MOD_RND_ENABLE;
	return n - WIRE_INSTANT_LOAD + GLOBAL_PARAM_INSTANT_LOAD;
}

static bool wire_serial(unsigned n)
{
	return n >= WIRE_SERIAL && n < WIRE_RANDOM;
}

static void global_param_send(const uint8_t *b, unsigned n)
{
	int value = n == 0 ? 1 : wire_serial(n) ? serial_digits[n - WIRE_SERIAL] : global_param_get(wire_id(n));
	Reply r = {0, {MIDI_STATUS_SYSEX, SYSEX_MFR_WALDORF, SYSEX_DEV_M, 0, ID_GLOBAL_PARAM, 0, b[B_PARAM], b[B_PARAM + 1],
		0, 0, 1, MIDI_STATUS_EOX}};

	put14(&r.b[B_VALUE], value + SYSEX_PARAM_BIAS);
	reply(r);
}

/* As the System pages do, limited and at once. 1.11 stored a VCF tune, a VCA scale or a random spread as it came
   and told the DSPs nothing. */
static void global_param_receive(const uint8_t *b, unsigned n)
{
	if (n == 0 || n == GLOBAL_PARAM_DEVICE_ID + 1 || n == GLOBAL_PARAM_TEST_MODE + 1 || wire_serial(n) ||
	    n == WIRE_TRANSITION_FILE || n == WIRE_TRANSITION_SLOT)
		return;
	global_param_set(wire_id(n), read14(&b[B_VALUE]) - SYSEX_PARAM_BIAS);
}

/* ---- dumps ---- */

static void ignored(const char *message, const char *advice)
{
	popup_say(str_sysex_utility, message, advice);
	popup_stay();
}

/* 74h: the sound of a part or of a slot. 1.11 ended all notes for one from a slot. */
static void sound_request(const uint8_t *b)
{
	const int bank = b[B_PARAM], slot = b[B_PARAM + 1] & MIDI_DATA_MAX;

	if (b[B_PART] & SYSEX_PART_FLAG) {
		sysex_send_part_sound(&part_records[b[B_PART] & PART_MASK], SYSEX_PART_FLAG | (b[B_PART] & PART_MASK));
		return;
	}
	if (bank == 0 && slot == 0) {
		sysex_send_single_sound(&part_records[part_state[PS_PART]]);
		return;
	}
	SoundRecord sound;

	sound_clear(&sound);
	if (sound_slot_read(&sound_file_rec, (bank - 1) & BANK_MASK, slot, sound.name) == 0)
		memcpy(sound.params, sound_file_rec.record.params, sizeof sound.params);
	sysex_send_single_sound(&sound);
}

static void dump_sound(const uint8_t *b, unsigned length, SoundRecord *sound, SoundExtra &extra)
{
	int high = b[B_HIGH_BITS];

	sound_clear(sound);
	memcpy(sound->name, &b[B_NAME], SOUND_NAME_LEN);
	for (int i = 0; i < SOUND_PARAMS_SENT; i++) {
		int value = read14(&b[B_DATA + 2 * i]);

		if (full_resolution(i))
			value |= (high >> (i == SP_TRANSITION_END_SAMPLE ? END_BIT : START_BIT) & 1) << FULLRES_SHIFT;
		else
			value -= SYSEX_PARAM_BIAS;
		sound_set_param_clamped(sound, i, value);
	}
	sound_set_param_clamped(sound, SP_SMOOTH_SCAN_WT, high & 1);
	auto value = [&](int param, int at) { return param_limited(param, read14(&b[at]) - SYSEX_PARAM_BIAS); };

	extra = extra_defaults;
	for (int i = 0; length >= SYSEX_LEN_EFFECT_DUMP && i < EFFECT_PARAMS; i++)
		extra.effect.v[i] = value(SP_EFFECT + i, EFFECT_AT + 2 * i);
	if (length == SYSEX_LEN_CURVES_DUMP) {
		extra.curves.attack = value(SP_ATTACK_CURVE, CURVES_AT);
		extra.curves.decay = value(SP_DECAY_CURVE, CURVES_AT + 2);
	}
}

/* 72h. Bank 0, sound 0 is the sound being played; with byte 34 at 0 it is stored in its slot too. Any other
   number is only stored. Byte 5 as 10h plus a part plays the sound in that part, also in Multi mode. */
static void single_dump(uint8_t *ui_context, const uint8_t *b, unsigned length)
{
	FEATURE_RAM static char saved[SAVED_TEXT];	/* the popup keeps the pointer */
	int bank = b[B_BANK], slot = b[B_SLOT], part = part_state[PS_PART];
	bool plays = bank == 0 && slot == 0, to_part = b[B_PART] & SYSEX_PART_FLAG;
	SoundRecord sound;
	SoundExtra extra;

	if (to_part) {
		part = b[B_PART] & PART_MASK;
		if (!plays || (part != 0 && global_settings.multi_mode == 0))
			return;
	} else if (global_settings.multi_mode != 0) {
		ignored(str_msg72_ignored, str_switch_to_single_mode);
		return;
	}
	dump_sound(b, length, &sound, extra);
	extra_write(sound_file_rec.record, sound.params, extra);	/* for a store */
	if (!plays) {
		bank = (bank - 1) & BANK_MASK;
		if (sound_slot_write(&sound_file_rec, bank, slot, &sound) < 0)
			return;
		snprintf(saved, sizeof saved, str_saved_n_of_m, bank, slot);
		notice_show(saved);
		return;
	}
	sound_apply(sound.name, sound.params, extra, &part_records[part]);
	if (!to_part && b[B_EDIT] == 0 &&
	    sound_slot_write(&sound_file_rec, part_state[k::PS_BANK], part_state[k::PS_SOUND], &sound) >= 0)
		notice_show(str_single_sound_saved);
	if (global_settings.multi_mode == 0)
		sound_view_show_sound_name(ui_context + SOUND_VIEW);
	else if (part == part_state[PS_PART])
		sound_view_refresh_titles(ui_context + SOUND_VIEW, 0);
}

static int part_value(const uint8_t *b, int part, int i)
{
	return read14(&b[B_DATA + PART_BLOCK * part + 2 * i]) - SYSEX_PARAM_BIAS;
}

/* 73h with byte 32 at 2: the settings of the four parts, without a store and without loading their sounds. */
static void parts_dump(const uint8_t *b)
{
	/* The part field of each value in a dump. */
	static const uint8_t fields[PART_FIELDS] = {
		MP_ENABLE, MP_MIDI_CHANNEL, MP_BANK, MP_SOUND, MP_KEY_LOW, MP_KEY_HIGH, MP_VELOCITY_LOW, MP_VELOCITY_HIGH,
		MP_VELOCITY_CURVE, MP_TRANSPOSE, MP_DETUNE, MP_FILTER_BANK_SELECT, MP_VOLUME, MP_PAN, MP_PAN_MOD, MP_AUX_OUT,
		MP_FILTER_PROGRAM_CHANGE, MP_FILTER_PITCH_BEND, MP_FILTER_MOD_WHEEL, MP_FILTER_CHANNEL_PRESSURE,
		MP_FILTER_POLY_PRESSURE, MP_FILTER_VOLUME, MP_FILTER_PAN, MP_UNUSED, MP_VOICE_STEAL, MP_VOICE_TOTAL,
		MP_LOCK_VCF};

	part_state[k::PS_LOADING] = 1;	/* the voice map goes to the DSPs once, at the end */
	for (int part = 0; part < PART_COUNT; part++)
		for (int i = 0; i < PART_FIELDS; i++)
			part_set_field(&part_records[part], fields[i], part_value(b, part, i));
	part_state[k::PS_LOADING] = 0;
	dsp_resend_voice_map_and_engine_modes();
}

/* A part of a dump as a slot has it: the same values in the same order, three of them with two bytes. */
static void stored_part(MultiSlotPart &stored, const uint8_t *b, int part)
{
	static const uint8_t at[PART_FIELDS] = {0, 1, 2, 3, 4, 5, 6, 7, 8, offsetof(MultiSlotPart, transpose),
		offsetof(MultiSlotPart, detune), 14, 15, offsetof(MultiSlotPart, pan), 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28,
		29, 30};

	stored = {};
	for (int i = 0; i < PART_FIELDS; i++) {
		const int16_t value = part_value(b, part, i);
		const bool wide = at[i] == offsetof(MultiSlotPart, transpose) || at[i] == offsetof(MultiSlotPart, detune) ||
			at[i] == offsetof(MultiSlotPart, pan);

		memcpy(reinterpret_cast<uint8_t *>(&stored) + at[i], &value, wide ? 2 : 1);
	}
}

/* 73h with byte 32 at 1: an arrangement for the slot in byte 33, else for the one that is open. 1.11 put it into the parts
   first and then read the open one again, without the changes made to it. */
static void arrangement_dump(uint8_t *ui_context, const uint8_t *b)
{
	const int open = part_state[k::PS_MULTI], slot = b[B_BANK] == BANK_WITH_SLOT ? b[B_SLOT] & MIDI_DATA_MAX : open;
	MultiSlotPart parts[PART_COUNT];
	char name[SOUND_NAME_SIZE] = {};

	for (int part = 0; part < PART_COUNT; part++)
		stored_part(parts[part], b, part);
	memcpy(name, &b[B_NAME], SOUND_NAME_LEN);
	multi_slot_store(slot, name, parts);
	if (slot == open)
		arrangement_open(ui_context + SOUND_VIEW, slot);
}

bool sysex_only_stores(const uint8_t *message)
{
	const unsigned length = message[0] | message[1] << 8;
	const uint8_t *b = message + sizeof(uint16_t);

	if (length <= B_SLOT)
		return false;
	return b[B_ID] == SYSEX_ID_SINGLE_DUMP ? b[B_BANK] != 0 || b[B_SLOT] != 0 :
		b[B_ID] == SYSEX_ID_ARRANGEMENT_DUMP && b[B_BANK] == BANK_WITH_SLOT && b[B_SLOT] != part_state[k::PS_MULTI];
}

/* The encoder switches the mode on the sound page only: the page that is open closes, as with its own button. */
static void sound_page_open(uint8_t *ui_context)
{
	const int page = at<int32_t>(part_state, k::SEL_PAGE);

	if (page != k::SEL_PAGE_SOUND_EDIT)
		ui_dispatch_event(ui_context, page == k::SEL_PAGE_SYSTEM ? k::BTN_SYSTEM_ENCODER : static_cast<int>(BTN_CANCEL), 1, UI_EVT_BUTTON);
}

bool sysex_message(uint8_t *ui_context, const uint8_t *message)
{
	unsigned length = message[0] | message[1] << 8;
	const uint8_t *b = message + sizeof(uint16_t);
	const bool ours = b[B_MAKER] == SYSEX_NON_COMMERCIAL && b[B_MODEL] == UPDATE_ID && length > U_ARGS;

	if (dsp_updating()) {
		if (ours)
			dsp_update_message(b, length);
		return true;
	}
	waiting_events_handle(ui_context);
	if (ours)
		return update_message(b, length) || file_message(b, length);
	if (b[B_MAKER] != SYSEX_MFR_WALDORF)
		return false;
	switch (b[B_ID]) {
	case ID_REQ_STATE:
		if (length == LENGTH_REQUEST && b[B_PART] == 1) {
			Reply r;

			midi_state_bytes(r.b);
			reply(r);
		}
		return true;
	case ID_REQ_MODE:
		/* At once, so that the messages behind it find the new mode. 1.11 queued a press of the encoder, which
		   came after them. */
		if (length == LENGTH_REQUEST && b[B_PART] != global_settings.multi_mode) {
			sound_page_open(ui_context);
			ui_dispatch_event(ui_context, ENCODER_MULTI, 1, UI_EVT_BUTTON);
		}
		return true;
	case ID_REQ_SINGLE:
		if (length == LENGTH_REQUEST)
			sound_request(b);
		return true;
	case ID_REQ_GLOBAL_PARAM:
	case ID_GLOBAL_PARAM: {
		unsigned n = read14(&b[B_PARAM]) - SYSEX_PARAM_BIAS;

		if (length == SYSEX_LEN_PARAM && n <= WIRE_MAX)
			(b[B_ID] == ID_GLOBAL_PARAM ? global_param_receive : global_param_send)(b, n);
		return true;
	}
	case SYSEX_ID_SINGLE_DUMP:
		if ((length == SYSEX_LEN_SINGLE_DUMP || length == SYSEX_LEN_EFFECT_DUMP || length == SYSEX_LEN_CURVES_DUMP) &&
		    b[B_MODEL] == SYSEX_DEV_M) {
			single_dump(ui_context, b, length);
			screen_queue_post_redraw();
		}
		return true;
	case SYSEX_ID_ARRANGEMENT_DUMP:
		if (length != SYSEX_LEN_ARRANGEMENT_DUMP || b[B_MODEL] != SYSEX_DEV_M)
			return true;
		if (global_settings.multi_mode != 1)
			ignored(str_msg73_ignored, str_switch_to_multi_mode);
		else if (b[B_BANK] == SYSEX_ARRANGEMENT_LIVE)
			parts_dump(b);
		else
			arrangement_dump(ui_context, b);
		screen_queue_post_redraw();
		return true;
	}
	return false;
}
