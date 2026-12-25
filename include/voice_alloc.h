/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include <string.h>
#include "label.h"
#include "part_record.h"
constexpr uint8_t VOICE_NONE = 255;	/* no voice, or an unassigned part entry */
constexpr uint8_t STEAL_LATE = 0;	/* reuse the voice given out last */
constexpr uint8_t STEAL_EARLY = 1;	/* the voice with the oldest note on */
constexpr uint8_t STEAL_HIGHEST = 3;	/* the voice sounding the highest note */
constexpr uint32_t VOICE_ALLOC_MAX = 16;

struct VoiceAllocTable {
	uint8_t busy[16];            // +0: busy flag per voice
	uint64_t note_on_time[16];   // +16: a count of the notes started
	uint64_t release_time[16];   // +144: not used
	uint8_t note[16];            // +272
	uint8_t part[16];            // +288: part of each voice (the voice map), VOICE_NONE unassigned
	uint8_t spare[16];           // +304: MIDI channel of an MPE note, else 0
	uint8_t count;               // +320: voice count, 8 or 16
	uint8_t next;                // +321: where the next free-voice search starts
	uint8_t last;                // +322: voice given out last without a part map
	uint8_t steal_type;          // +323
	uint8_t part_map_valid;      // +324: 1 after dsp_send_voice_map
	uint8_t last_per_part[4];    // +325
};

extern VoiceAllocTable voice_alloc_table;

/* Releases every note of a part and starts its mono modes afresh (features/voices.cpp). */
void part_notes_end(PartRecord &part);
