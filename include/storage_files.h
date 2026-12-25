/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "label.h"
#include "storage.h"
#include "ram.h"
#include "ui.h"
#include "sound.h"
#include "part_record.h"
#include "dsp_link.h"
#include "transfer.h"
#include "host_data.h"
#include "storage_api.h"
#include "dfuse.h"
#include "global_param.h"
#include "lfo_led.h"
#include "event_ring.h"
#include "qspi_command.h"
#include "delay.h"
#include "FreeRTOS.h"
#include "task.h"

/* ---- constants ---- */
constexpr int32_t TUNING_PATH_SIZE = 22;

constexpr int32_t TUNING_LINE_SIZE = 15;
constexpr int32_t MIDI_NOTE_COUNT = 128;

/* ---- crc32.cpp ---- */
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t length) LABEL(crc32_update);

constexpr int32_t GLOBALS_REC_SIZE = 278;

/* The "globalsset" file, by field; each is the Global parameter of the same name. */
/* The settings record starts at the factory settings. */
struct GlobalsRec {
	GlobalsRec();
	uint8_t unused0;
	uint8_t display_brightness;
	uint8_t leds_brightness;
	uint8_t popup_time;
	uint8_t midi_channel;
	uint8_t device_id;
	uint16_t master_tune;
	int16_t transpose;
	uint8_t velocity_curve;
	uint8_t midi_clock_mode;
	uint8_t control_send;
	uint8_t control_receive;
	uint8_t stereo_width;
	uint8_t arp_notes_out;
	uint8_t midi_clock_send;
	uint8_t ctrl[8];                /* A, B, C, D, W, X, Y, Z */
	uint8_t wt_load_slot;
	uint8_t wt_load_skip;
	uint8_t test_mode;
	uint8_t master_volume;
	uint8_t unused29;
	int16_t vcf_tune[16];
	uint8_t serial_digits[11];
	uint8_t rnd[8];                 /* mod enable, LFO, ENV, OSC, WAV, MIX, VCF, VCA spreads */
	uint8_t instant_load;
	uint16_t transition_file;
	uint8_t transition_slot;
	uint8_t unused85;
	int16_t vca_scale[16];
	uint8_t lfo_leds_brightness;
	uint8_t global_pc_filter;
	uint8_t rnd_def_middle;
	uint8_t mpe_enabled;
	uint8_t mpe_bendrange;
	uint8_t mpe_bend_override;
	uint8_t tt_note;
	uint8_t unused125;
	uint16_t tt_freq_int;
	uint16_t tt_freq_frac;
	uint8_t tt_file_num;
	uint8_t mpe_master_pitchbend_add;
	uint8_t knobs_single;		/* 132: knob pickup, 0 Jump (also an older file) */
	uint8_t knobs_multi;		/* 133 */
	uint8_t standby_minutes;	/* 134: 0 off (also an older file) */
	uint8_t multi_led_fades;	/* 135: 0 Blink (also an older file) */
	uint8_t unused136[GLOBALS_REC_SIZE - 136];
};

static_assert(sizeof(GlobalsRec) == GLOBALS_REC_SIZE, "globals record size");
extern GlobalsRec globals_rec;

/* Fields of system_state the settings file copies (SS_VCF_TC_VOICE00 +64, SS_VCA_SCALE_VOICE00 +96,
   SS_MOD_RND_ENABLE +128, SS_SERIAL_DIGITS +137, SS_INSTANT_LOAD +148). */
extern uint8_t serial_digits[11] __attribute__((aligned(1)));

int globals_save_with_progress(void) LABEL(globals_save_with_progress);

/* ---- sound banks (default_sound_bank.cpp, sound_bank_files.cpp) ---- */
constexpr int32_t SOUND_SLOT_SIZE = 1024;

constexpr int32_t SOUNDIO_PATH_SIZE = 10;

/* The first 64 bytes of a stored sound: the name, the valid flag and the parameter sum. Starts empty and
   marked valid. */
struct SoundHeader {
	char name[26];              /* NUL-terminated, up to SOUND_NAME_LEN characters */
	uint8_t valid;              /* +26: 1 once stored */
	uint8_t reserved27;
	uint32_t sum;               /* +28: sum of the SOUND_PARAM_COUNT parameters */
	uint8_t reserved32[32];
};

/* A sound as stored in "sbank%04i": SOUND_SLOT_SIZE bytes. */
struct SoundSlot : SoundHeader {
	int16_t params[SOUND_PARAM_COUNT];  /* +64, SysEx parameter order */
	uint8_t unused[SOUND_SLOT_SIZE - 64 - 2 * SOUND_PARAM_COUNT];
};

static_assert(sizeof(SoundSlot) == SOUND_SLOT_SIZE, "sound slot size");
constexpr int32_t MULTI_SLOT_HEADER_SIZE = 64;

/* multi_rec (96 bytes): the boot default multi header and part record, and scratch for multibank copies. */
extern uint8_t multi_rec[96];

/* ---- sound_and_multi_slots.cpp ---- */
constexpr int32_t USER_WAVETABLE_FIRST = 96;

constexpr int32_t MULTI_DEFAULT_CHANNEL = 1;
constexpr int32_t MULTI_DEFAULT_KEY_LOW = 1;
constexpr int32_t MULTI_DEFAULT_KEY_HIGH = 108;
constexpr int32_t MULTI_DEFAULT_VELOCITY_LOW = 1;
constexpr int32_t MULTI_DEFAULT_VELOCITY_HIGH = 127;
constexpr int32_t MULTI_DEFAULT_VOLUME = 100;
constexpr int32_t MULTI_SLOT_NAME = 1;

/* A part record inside a multisbank slot (MULTI_SLOT_PART_SIZE bytes, after the 64-byte header). */
struct MultiSlotPart {
	uint8_t enable;                 /* +0 */
	uint8_t midi_channel;
	uint8_t bank;
	uint8_t sound;
	uint8_t key_low;
	uint8_t key_high;
	uint8_t velocity_low;
	uint8_t velocity_high;
	uint8_t velocity_curve;         /* +8 */
	uint8_t reserved9;
	int16_t transpose;              /* +10 */
	int16_t detune;                 /* +12 */
	uint8_t filter_bank_select;     /* +14 */
	uint8_t volume;                 /* +15 */
	int16_t pan;                    /* +16 */
	uint8_t pan_mod;                /* +18 */
	uint8_t aux_out;
	uint8_t filter_program_change;  /* +20 */
	uint8_t filter_pitch_bend;
	uint8_t filter_mod_wheel;
	uint8_t filter_channel_pressure;
	uint8_t filter_poly_pressure;
	uint8_t filter_volume;
	uint8_t filter_pan;
	uint8_t field_23;               /* +27: no part field; written as 0 and read back ignored */
	uint8_t steal_mode;             /* +28 */
	uint8_t voices;
	uint8_t lock_vcf;
	uint8_t reserved31;
};

/* The I/O buffer of the sound slot calls: the 1024-byte record, then the path string at +1088. */
struct SoundIo {
	SoundSlot record;
	SoundHeader header;             /* SOUNDIO_HEADER (+1024) */
	char path[SOUNDIO_PATH_SIZE];   /* SOUNDIO_PATH (+1088): "sbank%04i" */
};

/* The sound I/O buffer of the sound views, the SysEx handler and the bank copies. */
extern SoundIo sound_file_rec;
