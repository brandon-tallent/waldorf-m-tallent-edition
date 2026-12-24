/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdio.h>
#include <stdint.h>
#include "label.h"
#include "sysex.h"
#include "regs.h"
#include "ui.h"
#include "sound.h"
#include "dsp_link.h"
#include "storage.h"
#include "global_param.h"

struct GlobalBrightness {
	uint8_t display;
	uint8_t leds;
	uint8_t lfo_leds;
	uint8_t unused;
};

// The block from app_ctx + MR_GLOBAL_MIDI_CHANNEL (3944); the 8 bytes before it are popup_time_us.
struct GlobalSettings {
	uint8_t midi_channel;                  // 1..16
	uint8_t device_id;
	uint8_t wt_load_slot;
	uint8_t wt_load_skip;
	uint8_t test_mode;
	uint8_t unused5;
	uint16_t master_tune;                  // Hz
	int16_t transpose;
	uint8_t velocity_curve;
	uint8_t midi_clock_mode;               // 0 Auto, 1 Int, 2 Ext
	uint8_t control_send;
	uint8_t control_receive;
	uint8_t stereo_width;
	uint8_t arp_notes_out;
	uint8_t midi_clock_send;
	uint8_t ctrl[8];                       // A, B, C, D, W, X, Y, Z
	uint8_t master_volume;
	uint16_t transition_file;
	uint8_t transition_slot;
	uint8_t global_pc_filter;
	uint8_t mpe_enabled;
	uint8_t mpe_bendrange;
	uint8_t mpe_bend_override;
	uint8_t mpe_master_pitchbend_add;
	uint8_t tt_note;
	uint8_t unused35;
	uint16_t tt_freq_int;
	uint16_t tt_freq_frac;
	uint8_t tt_file_num;
	uint8_t lfo_midisynced;                // GLOBAL_LFO_MIDISYNCED
	uint8_t lfo_sync_bar;                  // GLOBAL_LFO_MIDISYNCBARVALUE, 0-28
	uint8_t unused43;
	uint8_t multi_mode;                    // PARTS_MULTI_MODE: 0 single, 1 multi
	uint8_t unused45[3];
};

extern GlobalBrightness global_brightness;
extern GlobalSettings global_settings;

struct SsBrightness {
	// system_state + SS_DISPLAY_BRIGHTNESS
	uint8_t display;
	uint8_t leds;
	uint8_t lfo_leds;
};

extern SsBrightness ss_brightness;
extern uint8_t ss_instant_load;
