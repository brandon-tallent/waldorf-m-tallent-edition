/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "label.h"
#include "midi.h"
#include "host_data.h"
constexpr int32_t ARP_OUT_ENTRIES = 256;	/* both ring indices wrap at this count */
constexpr uint32_t ARP_HELD_MAX = 16;
constexpr uint32_t ARP_SOUNDING_MAX = 16;

/* Settings bytes the engine reads, written by sound_param_apply_arp_lfo and by reset. */
struct ArpSettings {
	uint8_t active;	/* 0 stops the clock tick; 1 also sends the ring contents to DIN and USB */
	uint8_t mode;	/* 0 off, 1 normal, 2 one shot, 3 hold */
	uint8_t clock;	/* index into the clock tick tables */
	uint8_t reserved3;
	uint16_t tempo;	/* BPM */
	uint8_t reserved6;
	uint8_t direction;	/* ARP_DIR_* */
	uint8_t octave_range;	/* highest octave offset, 0-9 */
	uint8_t reserved9;
	uint8_t sort_order;	/* 0 as played, 1 reversed, 2 key ascending, 3 key descending, 4 velocity ascending, 5 velocity descending, 6 random */
	uint8_t reserved11;
	uint8_t velocity_mode;	/* 0 from the key, 1 first key, 2 newest key, 3-6 fixed 32 64 100 127 */
	uint8_t last_step;	/* highest pattern step index */
	uint8_t pattern_reset;	/* nonzero restarts the note sequence on each pattern pass */
	uint8_t max_notes;	/* the arpeggio uses the newest max_notes + 1 held notes */
	uint8_t thru_realtime;	/* nonzero also queues MIDI clock, start and stop for output */
	uint8_t thru_pedal;	/* nonzero also queues CC 64 for output */
};

struct ArpHeldNote {
	uint8_t note;
	uint8_t velocity;
	uint8_t key_down;
};

struct ArpSoundingNote {
	uint8_t note;
	uint8_t reserved[3];
	int32_t end_tick;
};

/* The arpeggiator part of app_ctx, from app_ctx + 96 to the settings record at +1180. */
struct ArpState {
	ArpState();
	QueuedTriplet out_ring[ARP_OUT_ENTRIES];	/* +96: messages arp_process_message releases, drained by arp_out_flush */
	int32_t out_read;	/* +864 */
	int32_t out_write;	/* +868 */
	ArpHeldNote held[ARP_HELD_MAX];	/* +872: in the order played */
	ArpSoundingNote sounding[ARP_SOUNDING_MAX];	/* +920 */
	uint8_t list_by_key[16];	/* +1048: held-note positions sorted by note number, ascending */
	uint8_t list_by_velocity[16];	/* +1064: sorted by velocity, ascending */
	ArpSettings *settings_ptr;	/* +1080 */
	int32_t run_mode;	/* +1084: settings mode as last seen by the clock tick; 0 off */
	int32_t keys_down;	/* +1088: held keys counted by the note handlers */
	int32_t held_count;	/* +1092 */
	int32_t zigzag_step;	/* +1096 */
	int32_t sounding_count;	/* +1100 */
	int32_t wrap_flags;	/* +1104: ARP_WRAP_* */
	int32_t octave_offset;	/* +1108: octave being played */
	int32_t held_cursor;	/* +1112: position in the held-note list of the note played last */
	int32_t reserved1116;
	int32_t step_index;	/* +1120: index of the pattern step being played */
	int32_t alt_phase;	/* +1124: phase of the alternating directions */
	int32_t next_note_tick;	/* +1128 */
	int32_t earliest_end;	/* +1132: smallest end tick in the sounding list, or ARP_NO_END_TIME */
	uint8_t restart;	/* +1136: 1 restarts the sequence at the next step */
	uint8_t reserved1137[3];
	int32_t last_velocity;	/* +1140 */
	int32_t first_velocity;	/* +1144 */
	int32_t pedal_value;	/* +1148: last sustain pedal value seen; above 63 is down */
	int32_t channel;	/* +1152: MIDI channel of the arpeggiator output */
	int32_t tick_count;	/* +1156: clock ticks counted since reset */
	int32_t gate_ticks;	/* +1160: note length in clock ticks */
	uint8_t step_accent;	/* +1164: written, never read */
	uint8_t reserved1165[3];
	int32_t step_shape;	/* +1168: bits 0-2 of the first pattern byte of the step */
	int32_t pass_count;	/* +1172: pattern passes since the chord started */
	const uint8_t *pattern;	/* +1176: the active 32-byte pattern */
	ArpSettings settings;	/* +1180: the record sound_param_apply_arp_lfo writes */
	/* The mode, clock, tempo, direction and octave range parameters are bytes of the settings record. */
	
};

static_assert(offsetof(ArpState, out_read) == 864 - 96, "arp layout");
static_assert(offsetof(ArpState, held) == 872 - 96, "arp layout");
static_assert(offsetof(ArpState, sounding) == 920 - 96, "arp layout");
static_assert(offsetof(ArpState, settings_ptr) == 1080 - 96, "arp layout");
static_assert(offsetof(ArpState, restart) == 1136 - 96, "arp layout");
static_assert(offsetof(ArpState, step_accent) == 1164 - 96, "arp layout");
static_assert(offsetof(ArpState, pattern) == 1176 - 96, "arp layout");
static_assert(offsetof(ArpState, settings) == 1180 - 96, "arp layout");
extern ArpState arp;	/* app_ctx + 96 */
void sound_param_apply_arp_lfo(uint32_t parameter, int32_t value) LABEL(sound_param_apply_arp_lfo);
