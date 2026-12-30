/* Sounds, Multis and the settings into their files. 1.11 waited 0.7 to 1.6 s for the progress bar alone. */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "bank_files.h"
#include "effect_slot.h"
#include "file_change.h"
#include "host_data.h"
#include "notice.h"
#include "panel_settings.h"
#include "sound.h"
#include "system.h"
#include "ui.h"

enum { STORED = 0, NOT_STORED = -3 };

static const char str_not_stored[] = "Not saved!";

/* In a flash without room littlefs does it, in seconds, and the title shows meanwhile. */
static int store(const char *title, const char *path, uint32_t at, const void *record, uint32_t size)
{
	bool stored = file_change(path, at, record, size);

	if (!stored) {
		progress_dialog_open();
		ui_set_text(&popup_window.line1, title);
		popup_window.line1.LabelWidget::draw();
		stored = file_rewrite(path, at, record, size);
	}
	notice_show(stored ? str_done : str_not_stored);
	return stored ? STORED : NOT_STORED;
}

/* ---- sounds ---- */

/* The bytes behind the parameters have the effect by now. */
static int sound_write(const char *title, SoundIo *io, int bank, int slot, const SoundRecord &sound)
{
	SoundSlot &record = io->record;

	memset(record.name, 0, sizeof record.name);
	strncpy(record.name, sound.name, SOUND_NAME_LEN);
	record.valid = 1;
	record.sum = 0;
	for (int i = 0; i < SOUND_PARAM_COUNT; i++) {
		record.params[i] = sound.params[i];
		record.sum += sound.params[i];
	}
	snprintf(io->path, sizeof io->path, fmt_sbank_04i, bank);
	return store(title, io->path, slot * sizeof record, &record, sizeof record);
}

int sound_slot_write(SoundIo *io, int bank, int slot, const SoundRecord *sound)
{
	extra_store(io, bank, sound);
	return sound_write(str_saving_sound, io, bank, slot, *sound);
}

int sound_slot_erase(SoundIo *io, int bank, int slot)
{
	SoundRecord sound;

	extra_erase(io, bank);
	sound_clear(&sound);
	sound_init_default(&sound);
	return sound_write(str_deleting_sound, io, bank, slot, sound);
}

/* ---- Multis ---- */

/* 64 bytes with the name, eight parts of which the M reads four, and zeros. */
struct MultiSlot {
	uint8_t head[MULTI_SLOT_HEADER_SIZE];
	MultiSlotPart parts[MULTI_SLOT_PART_RECORDS];
	uint8_t tail[MULTI_SLOT_TAIL_SIZE];
};
static_assert(sizeof(MultiSlot) == MULTI_SLOT_SIZE, "MultiSlot");

/* The bytes around the name are the same in all Multis; multi_rec has the head of the last one read. */
static int multi_write(const char *title, int slot, const char *name, MultiSlot &multi)
{
	memcpy(multi.head, multi_rec, sizeof multi.head);
	strncpy(reinterpret_cast<char *>(multi.head) + MULTI_SLOT_NAME, name, SOUND_NAME_LEN);
	multibank_ensure();
	return store(title, str_multisbank, slot * sizeof multi, &multi, sizeof multi);
}

int multi_slot_store(int slot, const char *name, const MultiSlotPart *parts)
{
	MultiSlot multi = {};

	for (int i = 0; i < MULTI_SLOT_PART_RECORDS; i++)
		multi.parts[i] = parts[i < PART_COUNT ? i : PART_COUNT - 1];
	return multi_write(str_saving_arrangement, slot, name, multi);
}

int multi_slot_write(uint8_t *, int slot, const char *name)
{
	MultiSlotPart parts[PART_COUNT];
	int i = 0;

	for (const PartRecord &part : part_records)
		parts[i++] = {
			.enable = part.enable,
			.midi_channel = part.midi_channel,
			.bank = part.bank,
			.sound = part.sound_slot,
			.key_low = part.key_low,
			.key_high = part.key_high,
			.velocity_low = part.velocity_low,
			.velocity_high = part.velocity_high,
			.velocity_curve = part.velocity_curve,
			.reserved9 = 0,
			.transpose = part.transpose,
			.detune = part.detune,
			.filter_bank_select = part.filter_bank_select,
			.volume = part.volume,
			.pan = part.pan,
			.pan_mod = part.pan_mod,
			.aux_out = part.aux_out,
			.filter_program_change = part.filter_program_change,
			.filter_pitch_bend = part.filter_pitch_bend,
			.filter_mod_wheel = part.filter_mod_wheel,
			.filter_channel_pressure = part.filter_channel_pressure,
			.filter_poly_pressure = part.filter_poly_pressure,
			.filter_volume = part.filter_volume,
			.filter_pan = part.filter_pan,
			.reserved27 = 0,
			.steal_mode = part.steal_mode,
			.voices = part.voices,
			.lock_vcf = part.lock_vcf,
			.reserved31 = 0,
		};
	return multi_slot_store(slot, name, parts);
}

int multi_slot_erase(uint8_t *, int slot)
{
	MultiSlot multi = {};

	for (MultiSlotPart &part : multi.parts)
		multi_part_default(part);
	return multi_write(str_deleting_arrangement, slot, str_default_arrangement, multi);
}

/* ---- the settings ---- */

#define SETTING(param, field) {param, offsetof(GlobalsRec, field), sizeof(GlobalsRec::field)}
/* Global parameters with a byte or a halfword of the record. */
static const struct {
	uint8_t param, at, size;
} settings[] = {
	SETTING(GLOBAL_PARAM_DISPLAY_BRIGHTNESS, display_brightness),
	SETTING(GLOBAL_PARAM_LEDS_BRIGHTNESS, leds_brightness), SETTING(GLOBAL_PARAM_POPUP_TIME, popup_time),
	SETTING(GLOBAL_PARAM_MASTER_TUNE, master_tune), SETTING(GLOBAL_PARAM_TRANSPOSE, transpose),
	SETTING(GLOBAL_PARAM_MIDI_CHANNEL, midi_channel), SETTING(GLOBAL_PARAM_DEVICE_ID, device_id),
	SETTING(GLOBAL_PARAM_VELOCITY_CURVE, velocity_curve), SETTING(GLOBAL_PARAM_MIDI_CLOCK_MODE, midi_clock_mode),
	SETTING(GLOBAL_PARAM_CONTROL_SEND, control_send), SETTING(GLOBAL_PARAM_CONTROL_RECEIVE, control_receive),
	SETTING(GLOBAL_PARAM_STEREO_WIDTH, stereo_width), SETTING(GLOBAL_PARAM_ARP_NOTES_OUT, arp_notes_out),
	SETTING(GLOBAL_PARAM_MIDI_CLOCK_SEND, midi_clock_send), SETTING(GLOBAL_PARAM_CTRL_A, ctrl[0]),
	SETTING(GLOBAL_PARAM_CTRL_B, ctrl[1]), SETTING(GLOBAL_PARAM_CTRL_C, ctrl[2]),
	SETTING(GLOBAL_PARAM_CTRL_D, ctrl[3]), SETTING(GLOBAL_PARAM_CTRL_W, ctrl[4]),
	SETTING(GLOBAL_PARAM_CTRL_X, ctrl[5]), SETTING(GLOBAL_PARAM_CTRL_Y, ctrl[6]),
	SETTING(GLOBAL_PARAM_CTRL_Z, ctrl[7]), SETTING(GLOBAL_PARAM_WT_LOAD_SLOT, wt_load_slot),
	SETTING(GLOBAL_PARAM_WT_LOAD_SKIP, wt_load_skip), SETTING(GLOBAL_PARAM_TEST_MODE, test_mode),
	SETTING(GLOBAL_PARAM_MASTER_VOLUME, master_volume), SETTING(GLOBAL_PARAM_TRANSITION_FILE, transition_file),
	SETTING(GLOBAL_PARAM_TRANSITION_SLOT, transition_slot),
	SETTING(GLOBAL_PARAM_LFO_LEDS_BRIGHTNESS, lfo_leds_brightness),
	SETTING(GLOBAL_PARAM_GLOBAL_PC_FILTER, global_pc_filter), SETTING(GLOBAL_PARAM_RND_DEF_MIDDLE, rnd_def_middle),
	SETTING(GLOBAL_PARAM_MPE_ENABLED, mpe_enabled), SETTING(GLOBAL_PARAM_MPE_BENDRANGE, mpe_bendrange),
	SETTING(GLOBAL_PARAM_MPE_BEND_OVERRIDE, mpe_bend_override), SETTING(GLOBAL_PARAM_TT_NOTE, tt_note),
	SETTING(GLOBAL_PARAM_TT_FREQ_INT, tt_freq_int), SETTING(GLOBAL_PARAM_TT_FREQ_FRAC, tt_freq_frac),
	SETTING(GLOBAL_PARAM_TT_FILE_NUM, tt_file_num),
	SETTING(GLOBAL_PARAM_MPE_MASTER_PITCHBEND_ADD, mpe_master_pitchbend_add),
};

int globals_save_with_progress()
{
	GlobalsRec &record = globals_rec;

	for (const auto &setting : settings) {
		const int value = global_param_get(setting.param);

		memcpy(reinterpret_cast<uint8_t *>(&record) + setting.at, &value, setting.size);
	}
	memcpy(record.vcf_tune, autotune_vcf_values, sizeof record.vcf_tune);
	memcpy(record.vca_scale, vca_scale_values, sizeof record.vca_scale);
	memcpy(record.serial_digits, serial_digits, sizeof record.serial_digits);
	memcpy(record.rnd, &random_settings, sizeof record.rnd);
	record.instant_load = ss_instant_load;
	panel_settings_store();
	return store(str_saving_settings, str_globalsset, 0, &record, sizeof record);
}
