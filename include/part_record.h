/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
constexpr int PART_COUNT = 4;
constexpr int SOUND_PARAM_COUNT = 238;
constexpr int SOUND_NAME_SIZE = 26;
constexpr int SOUND_NAME_LEN = 25;	/* characters of a name, without the NUL */

// A Sound: name and 238 signed halfword parameters (the record of a patch, 502 bytes).
struct SoundRecord {
	char name[SOUND_NAME_SIZE];
	int16_t params[SOUND_PARAM_COUNT];  // +26: parameter N at 26 + 2 * N
};

static_assert(sizeof(SoundRecord) == 502, "sound record");

// A Sound, then the part's Multi fields.
struct PartRecord : SoundRecord {
	PartRecord();
	uint8_t reserved502[66];
	uint8_t voice;                     // +568: allocated voice slot, 255 none
	uint8_t last_note;                 // +569
	uint8_t mono_started;              // +570
	uint8_t mono_spare;                // +571
	uint8_t reserved572;
	uint8_t index;                     // +573: the part's own number
	uint8_t enable;                    // +574
	uint8_t midi_channel;              // +575
	uint8_t bank;                      // +576
	uint8_t sound_slot;                // +577
	uint8_t volume;                    // +578
	uint8_t aux_out;                   // +579
	int16_t pan;                       // +580
	uint8_t pan_mod;                   // +582
	uint8_t key_low;                   // +583
	uint8_t key_high;                  // +584
	uint8_t velocity_low;              // +585
	uint8_t velocity_high;             // +586
	uint8_t reserved587;
	int16_t transpose;                 // +588
	int16_t detune;                    // +590
	uint8_t steal_mode;                // +592
	uint8_t voices;                    // +593
	uint8_t velocity_curve;            // +594
	uint8_t lock_vcf;                  // +595
	uint8_t filter_pitch_bend;         // +596
	uint8_t filter_mod_wheel;          // +597
	uint8_t filter_volume;             // +598
	uint8_t filter_pan;                // +599
	uint8_t filter_bank_select;        // +600
	uint8_t filter_program_change;     // +601
	uint8_t filter_channel_pressure;   // +602
	uint8_t filter_poly_pressure;      // +603
	uint8_t reserved604[8];
};

static_assert(sizeof(PartRecord) == 612, "part record");

/* Multi (part) field numbers of part_set_field. */
enum {
	MP_MIDI_CHANNEL = 0, MP_VOLUME = 1, MP_BANK = 2, MP_SOUND = 3, MP_ENABLE = 4, MP_AUX_OUT = 5,
	MP_PAN = 6, MP_PAN_MOD = 7, MP_KEY_LOW = 8, MP_KEY_HIGH = 9, MP_VELOCITY_LOW = 10,
	MP_VELOCITY_HIGH = 11, MP_TRANSPOSE = 12, MP_DETUNE = 13, MP_VELOCITY_CURVE = 14,
	MP_FILTER_BANK_SELECT = 15, MP_FILTER_PROGRAM_CHANGE = 16, MP_FILTER_PITCH_BEND = 17,
	MP_FILTER_MOD_WHEEL = 18, MP_FILTER_CHANNEL_PRESSURE = 19, MP_FILTER_POLY_PRESSURE = 20,
	MP_FILTER_VOLUME = 21, MP_FILTER_PAN = 22, MP_UNUSED = 23, MP_VOICE_STEAL = 24,
	MP_VOICE_TOTAL = 25, MP_LOCK_VCF = 26
};

constexpr uint8_t PART_FIELD_PAN = 1;

/* A pan of -64 to 63 for the DSP, which has its right end at 128. 1.11 sent 127 for R63, and the left output
   kept 1.6 % of the sound. */
constexpr int PAN_RIGHT_END = 63;

inline uint8_t pan_to_dsp(int pan) { return pan + 64 + (pan == PAN_RIGHT_END); }
extern PartRecord part_records[PART_COUNT];  // 0x20009ff8

// One per voice (8 with one DSP, 16 with two), 16 bytes.
struct VoiceObject {
	uint8_t state;       // 1 sounding, 0 idle
	uint8_t reserved1[3];
	uint32_t note;
	uint32_t number;
	uint8_t dsp_port;    // 0 main, 1 expansion
	uint8_t local_index; // voice number on that DSP
	uint8_t reserved14[2];
};

static_assert(sizeof(VoiceObject) == 16, "voice object");
extern VoiceObject voice_objects[16];  // 0x2000a9a4
