/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "part_record.h"

/* Sound parameter numbers (SP_*): index into SoundRecord::params, the SysEx and DSP parameter number. */
enum SoundParam {
	SP_NONE = -1,	/* unbound encoder slot */
	SP_OSC1_BEND_RANGE = 3,
	SP_DIGIVCF_CUTOFF = 12,
	SP_DIGIVCF_RESONANCE = 13,
	SP_OSC2_OCTAVE = 14,
	SP_OSC2_BEND_RANGE = 17,
	SP_OSC_ASICBUG = 26,
	SP_DIGIVCF_TYPE = 27,
	SP_WAVE1_WAVETABLE = 30,
	SP_WAVE1_STARTWAVE = 31,
	SP_WAVE1_WAVETRAVELMODE = 41,
	SP_DIGIVCF_MOD2_SOURCE = 42,
	SP_WAVE2_WAVETABLE = 43,
	SP_WAVE2_STARTWAVE = 44,
	SP_WAVE2_WAVETRAVELMODE = 54,
	SP_DIGIVCF_MOD2_AMOUNT = 55,
	SP_MIX_OSC1_LEVEL = 57,
	SP_MIX_NOISE_LEVEL = 60,
	SP_VCF_CUTOFF = 69,
	SP_DIGIVCF_ENABLED = 70,
	SP_VCF_MOD2_SOURCE = 78,
	SP_VCF_MOD2_AMOUNT = 79,
	SP_INSTRUMENT_VOLUME = 82,
	SP_VCA_PAN = 91,
	SP_AENV_ATTACK = 94,
	SP_ENV_TIMERESOLUTION = 107,
	SP_FENV_ATTACK = 109,
	SP_FREEENV_LOOP = 123,
	SP_WENV_P1_TIME = 125,
	SP_WENV_KEYOFF_POINT = 145,
	SP_WENV_LOOP_MODE = 146,
	SP_WENV_LOOP_BEGIN = 147,
	SP_FREEENV_TIME1 = 149,
	SP_FREEENV_RELEASE_LEVEL = 156,
	SP_LFO1_RATE = 161,
	SP_LFO1_SHAPE = 162,
	SP_LFO1_SYMMETRY = 163,
	SP_LFO1_SYNC = 168,
	SP_LFO1_RANGE = 172,
	SP_LFO2_RATE = 173,
	SP_LFO2_SHAPE = 174,
	SP_LFO2_SYMMETRY = 175,
	SP_LFO2_HUMANIZE = 176,
	SP_LFO2_PHASE_SHIFT = 177,
	SP_LFO2_RANGE = 178,
	SP_GLOBAL_LFO_HUMANISE = 182,
	SP_GLOBAL_LFO_RATE = 183,
	SP_ARP_MODE = 184,
	SP_ARP_PATTERN_IDX = 187,
	SP_WAVE1_WARP = 190,	/* WarpMode; 1.11 kept 190 and 191 for the arpeggiator and used neither */
	SP_WAVE2_WARP = 191,
	SP_OSC1_DETUNE_MOD_SOURCE = 192,	/* 192 to 195 are unused in 1.11: arpeggiator settings */
	SP_OSC2_DETUNE_MOD_SOURCE = 194,
	SP_OSC2_DETUNE_MOD_AMOUNT = 195,
	SP_VOICE_LIMIT = 196,	/* unused in 1.11: the most notes of the arpeggiator */
	SP_GLOBAL_LFO_ENABLE = 197,
	SP_GLOBAL_LFO_MIDISYNCED = 198,
	SP_GLOBAL_LFO_MIDISYNCBARVALUE = 199,
	SP_MMWMODE = 200,
	SP_PLAYMODE = 201,
	SP_VOICESTEALMODE = 202,
	SP_GLOBAL_LFO_SHAPE = 203,
	SP_DIGIVCF_EXTRA_MOD_SRC = 204,
	SP_DIGIVCF_EXTRA_MOD_AMOUNT = 205,
	SP_WAVE1_METAPARAM_ALGO = 206,
	SP_WAVE1_METAPARAM = 207,
	SP_WAVE1_METAPARAM_MOD_AMOUNT = 209,
	SP_WAVE2_METAPARAM_ALGO = 210,
	SP_WAVE2_METAPARAM = 211,
	SP_WAVE2_METAPARAM_MOD_AMOUNT = 213,
	SP_FM_ENABLE_MM = 216,
	SP_FM_DEPTH_MM = 217,
	SP_DIGIVCF_ENV_AMOUNT = 220,
	SP_DIGIVCF_RESMOD_AMOUNT = 227,
	SP_DIGIVCF_EXTRAPARAM = 228,
	SP_TRANSITION_ENABLE = 229,
	SP_TRANSITION_NUMBER = 230,
	SP_TRANSITION_LOOP_TYPE = 232,
	SP_TRANSITION_START_SAMPLE = 233,
	SP_TRANSITION_END_SAMPLE = 234,
	SP_GLOBAL_LFO_SYMMETRY = 235,
	SP_OSCS_DEREZ = 236,
	SP_SMOOTH_SCAN_WT = 237,
};

// A {minimum, maximum} pair; param_type_range returns it through a hidden pointer, the type by reference.
struct Range {
	int32_t min;
	int32_t max;
};

struct RandomSettings {
	uint8_t other0[8];
	uint8_t def_middle;  // randomize around the middle of each range, not around the default
};

extern RandomSettings random_settings;
Range param_type_range(const int32_t &type) LABEL(param_type_range);
int16_t sound_param_default(const int32_t &param) LABEL(sound_param_default);
int32_t sound_param_randomized(const int32_t &param, int32_t center) LABEL(sound_param_randomized);
void sound_copy_name(char *destination, const char *source) LABEL(sound_copy_name);
void sound_set_param_clamped(SoundRecord *sound, int32_t param, int32_t value) LABEL(sound_set_param_clamped);
void sound_init_default(SoundRecord *sound) LABEL(sound_init_default);
SoundRecord *sound_clear(SoundRecord *sound) LABEL(sound_clear);
void sound_set_param(PartRecord *record, int32_t param, int32_t value);
void sound_edit_param(PartRecord *record, int32_t param, int32_t value) LABEL(sound_edit_param);
void part_set_field(PartRecord *record, int32_t field, int32_t value) LABEL(part_set_field);
int32_t part_get_field(PartRecord *record, int32_t field) LABEL(part_get_field);
void sound_reset_and_apply(int32_t randomize) LABEL(sound_reset_and_apply);
void sound_param_step(int32_t param, int32_t step) LABEL(sound_param_step);
