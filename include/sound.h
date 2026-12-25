/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "part_record.h"

/* Sound parameter numbers (SP_*): index into SoundRecord::params, the SysEx and DSP parameter number. */
enum SoundParam {
	SP_DIGIVCF_CUTOFF = 12,
	SP_DIGIVCF_RESONANCE = 13,
	SP_OSC2_OCTAVE = 14,
	SP_OSC_ASICBUG = 26,
	SP_DIGIVCF_TYPE = 27,
	SP_WAVE1_WAVETABLE = 30,
	SP_WAVE1_WAVETRAVELMODE = 41,
	SP_DIGIVCF_MOD2_SOURCE = 42,
	SP_WAVE2_WAVETABLE = 43,
	SP_WAVE2_WAVETRAVELMODE = 54,
	SP_DIGIVCF_MOD2_AMOUNT = 55,
	SP_DIGIVCF_ENABLED = 70,
	SP_INSTRUMENT_VOLUME = 82,
	SP_VCA_PAN = 91,
	SP_LFO1_RATE = 161,
	SP_LFO1_SHAPE = 162,
	SP_LFO1_SYMMETRY = 163,
	SP_LFO1_RANGE = 172,
	SP_LFO2_RATE = 173,
	SP_LFO2_SHAPE = 174,
	SP_LFO2_SYMMETRY = 175,
	SP_LFO2_RANGE = 178,
	SP_ARP_MODE = 184,
	SP_ARP_PATTERN_IDX = 187,
	SP_VOICE_LIMIT = 196,	/* unused in 1.11: the most notes of the arpeggiator */
	SP_GLOBAL_LFO_MIDISYNCBARVALUE = 199,
	SP_MMWMODE = 200,
	SP_PLAYMODE = 201,
	SP_VOICESTEALMODE = 202,
	SP_DIGIVCF_EXTRA_MOD_SRC = 204,
	SP_DIGIVCF_EXTRA_MOD_AMOUNT = 205,
	SP_WAVE1_METAPARAM_ALGO = 206,
	SP_WAVE2_METAPARAM_MOD_AMOUNT = 213,
	SP_FM_ENABLE_MM = 216,
	SP_FM_DEPTH_MM = 217,
	SP_DIGIVCF_ENV_AMOUNT = 220,
	SP_DIGIVCF_RESMOD_AMOUNT = 227,
	SP_DIGIVCF_EXTRAPARAM = 228,
	SP_TRANSITION_ENABLE = 229,
	SP_TRANSITION_NUMBER = 230,
	SP_TRANSITION_START_SAMPLE = 233,
	SP_TRANSITION_END_SAMPLE = 234,
	SP_OSCS_DEREZ = 236,
	SP_SMOOTH_SCAN_WT = 237,
};

// A {minimum, maximum} pair; param_type_range returns it through a hidden pointer, the type by reference.
struct Range {
	int32_t min;
	int32_t max;
};

Range param_type_range(const int32_t &type) LABEL(param_type_range);
void sound_copy_name(char *destination, const char *source) LABEL(sound_copy_name);
void sound_set_param_clamped(SoundRecord *sound, int32_t param, int32_t value) LABEL(sound_set_param_clamped);
SoundRecord *sound_clear(SoundRecord *sound) LABEL(sound_clear);
void sound_param_send_dsp(PartRecord *record, int32_t param, int32_t value, uint32_t dsp) LABEL(sound_param_send_dsp);
void sound_set_param(PartRecord *record, int32_t param, int32_t value);
void sound_edit_param(PartRecord *record, int32_t param, int32_t value) LABEL(sound_edit_param);
void part_set_field(PartRecord *record, int32_t field, int32_t value) LABEL(part_set_field);
int32_t part_get_field(PartRecord *record, int32_t field) LABEL(part_get_field);
