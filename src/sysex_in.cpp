/* SysEx: mode, state, Global parameters, Single dumps and Part settings. */
#include <stdio.h>
#include <string.h>
#include "sysex_in.h"
#include "file_transfer.h"
#include "host_update.h"
#include "host_data.h"
#include "midi_edit.h"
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
	REPLY_GAP_MS = 3,		/* DIN to USB */
	SAVED_MS = 200,
	IGNORED_MS = 1000,
	SAVED_TEXT = 32,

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
	midi_din_tx_ring_ptr->transmit(r.b, sizeof r.b);
	vTaskDelay(REPLY_GAP_MS);
	usb_midi_send_sysex(usb_midi_device.tx, &r.length);
}

void sysex_send_part_sound(const SoundRecord *sound, uint8_t byte5)
{
	static const uint8_t header[] = {MIDI_STATUS_SYSEX, SYSEX_MFR_WALDORF, SYSEX_DEV_M, 0, SYSEX_ID_SINGLE_DUMP};
	const int16_t *params = sound->params;
	struct {
		uint16_t length;
		uint8_t b[SYSEX_LEN_SINGLE_DUMP];
	} m = {};

	memcpy(m.b, header, sizeof header);
	m.b[B_PART] = byte5;
	strncpy(reinterpret_cast<char *>(&m.b[B_NAME]), sound->name, SOUND_NAME_LEN);
	m.b[B_HIGH_BITS] = (params[SP_SMOOTH_SCAN_WT] & 1) |
		(params[SP_TRANSITION_START_SAMPLE] >> FULLRES_SHIFT & 1) << START_BIT |
		(params[SP_TRANSITION_END_SAMPLE] >> FULLRES_SHIFT & 1) << END_BIT;
	for (int i = 0; i < SOUND_PARAMS_SENT; i++)
		put14(&m.b[B_DATA + 2 * i], params[i] + (full_resolution(i) ? 0 : SYSEX_PARAM_BIAS));
	m.b[SYSEX_LEN_SINGLE_DUMP - 2] = SYSEX_DUMP_FILL;
	m.b[SYSEX_LEN_SINGLE_DUMP - 1] = MIDI_STATUS_EOX;
	m.length = SYSEX_LEN_SINGLE_DUMP;
	midi_din_tx_ring_ptr->transmit(m.b, SYSEX_LEN_SINGLE_DUMP);
	usb_midi_send_sysex(usb_midi_device.tx, &m.length);
}

void sysex_send_single_sound(const SoundRecord *sound)
{
	sysex_send_part_sound(sound, SYSEX_DUMP_BYTE5);
}

/* ---- Global parameters ---- */

/* Their numbers in a message. 0 answers 1; 1 to 26 are the ids 0 to 25, then come the VCF tunes, the serial
   number, the random spreads, Instant Load, two of the transition loader, and from 65 on the id plus 1. 1.11 knows
   them up to 80. 94 is the LED of the Single/Multi encoder. */
enum {
	WIRE_VCF_TUNES = 27,
	WIRE_SERIAL = 43,
	WIRE_RANDOM = 54,
	WIRE_INSTANT_LOAD = 62,
	WIRE_TRANSITION_FILE = 63,
	WIRE_TRANSITION_SLOT = 64,
	WIRE_VCA_SCALES = 65,
	WIRE_MULTI_LED = GLOBAL_PARAM_TT_FILE_NUM + 2,
	WIRE_MAX = WIRE_MULTI_LED,
};

static int wire_id(unsigned n)
{
	if (n == WIRE_MULTI_LED)
		return GLOBAL_PARAM_MULTI_LED;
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

static void popup(const char *line1, const char *line2, int ms)
{
	ui_set_text(&popup_window.title, str_sysex_utility);
	ui_set_text(&popup_window.line1, line1);
	ui_set_text(&popup_window.line2, line2);
	popup_window.StatusPanel::draw();
	delay_ms(ms);
	widget_clear(&popup_window);
}

static void dump_sound(const uint8_t *b, SoundRecord *sound)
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
}

/* 72h. Bank 0, sound 0 is the sound being played; with byte 34 at 0 it is stored in its slot too. Any other
   number is only stored. Byte 5 as 10h plus a part plays the sound in that part, also in Multi mode. */
static void single_dump(uint8_t *ui_context, const uint8_t *b)
{
	FEATURE_RAM static char saved[SAVED_TEXT];	/* the popup keeps the pointer */
	int bank = b[B_BANK], slot = b[B_SLOT], part = part_state[PS_PART];
	bool plays = bank == 0 && slot == 0, to_part = b[B_PART] & SYSEX_PART_FLAG;
	SoundRecord sound;

	if (to_part) {
		part = b[B_PART] & PART_MASK;
		if (!plays || (part != 0 && global_settings.multi_mode == 0))
			return;
	} else if (global_settings.multi_mode != 0) {
		popup(str_msg72_ignored, str_switch_to_single_mode, IGNORED_MS);
		return;
	}
	dump_sound(b, &sound);
	if (!plays) {
		bank = (bank - 1) & BANK_MASK;
		sound_slot_write(&sound_file_rec, bank, slot, &sound);
		snprintf(saved, sizeof saved, str_saved_n_of_m, bank, slot);
		popup(str_msg72_processed, saved, SAVED_MS);
		return;
	}
	sound_apply(sound.name, sound.params, &part_records[part]);
	if (!to_part && b[B_EDIT] == 0) {
		sound_slot_write(&sound_file_rec, part_state[k::PS_BANK], part_state[k::PS_SOUND], &sound);
		popup(str_msg72_processed, str_single_sound_saved, SAVED_MS);
	}
	if (global_settings.multi_mode == 0)
		sound_view_show_sound_name(ui_context + SOUND_VIEW);
	else if (part == part_state[PS_PART])
		sound_view_refresh_titles(ui_context + SOUND_VIEW, 0);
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
			part_set_field(&part_records[part], fields[i],
				       read14(&b[B_DATA + PART_BLOCK * part + 2 * i]) - SYSEX_PARAM_BIAS);
	part_state[k::PS_LOADING] = 0;
	dsp_resend_voice_map_and_engine_modes();
}

bool sysex_message(uint8_t *ui_context, const uint8_t *message)
{
	unsigned length = message[0] | message[1] << 8;
	const uint8_t *b = message + sizeof(uint16_t);

	if (b[B_MAKER] == SYSEX_NON_COMMERCIAL && b[B_MODEL] == UPDATE_ID && length > U_ARGS)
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
		if (length == LENGTH_REQUEST && b[B_PART] != global_settings.multi_mode)
			ui_dispatch_event(ui_context, ENCODER_MULTI, 1, UI_EVT_BUTTON);
		return true;
	case ID_REQ_SINGLE:
		if (length != LENGTH_REQUEST || !(b[B_PART] & SYSEX_PART_FLAG))
			return false;
		sysex_send_part_sound(&part_records[b[B_PART] & PART_MASK], SYSEX_PART_FLAG | (b[B_PART] & PART_MASK));
		return true;
	case ID_REQ_GLOBAL_PARAM:
	case ID_GLOBAL_PARAM: {
		unsigned n = read14(&b[B_PARAM]) - SYSEX_PARAM_BIAS;

		if (length == SYSEX_LEN_PARAM && n <= WIRE_MAX)
			(b[B_ID] == ID_GLOBAL_PARAM ? global_param_receive : global_param_send)(b, n);
		return true;
	}
	case SYSEX_ID_SINGLE_DUMP:
		if (length == SYSEX_LEN_SINGLE_DUMP && b[B_MODEL] == SYSEX_DEV_M) {
			single_dump(ui_context, b);
			screen_queue_post_redraw();
		}
		return true;
	case SYSEX_ID_ARRANGEMENT_DUMP:
		if (length != SYSEX_LEN_ARRANGEMENT_DUMP || b[B_MODEL] != SYSEX_DEV_M || b[B_BANK] != SYSEX_ARRANGEMENT_LIVE ||
		    global_settings.multi_mode != 1)
			return false;
		parts_dump(b);
		screen_queue_post_redraw();
		return true;
	}
	return false;
}
