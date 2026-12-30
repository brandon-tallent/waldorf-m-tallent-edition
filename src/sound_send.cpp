/* The sound parameters of a part: storing one and sending it to the DSPs. */
#include "dsp_link.h"
#include "effect_slot.h"
#include "host_constants.h"
#include "midi_edit.h"
#include "mod_source.h"
#include "part_record.h"
#include "sound.h"
#include "sound_load.h"
#include "system.h"
#include "voice_alloc.h"
#include "voice_spread.h"
#include "voices.h"
#include "warp.h"
#include "warp_page.h"

enum : uint8_t {
	SEND_REAL = 0x80,	/* flag of id: a float parameter of the DSP, else an integer one */
	SEND_VCF = 0x80,	/* flag of bias: an edit also goes to the parts with Lock VCF on */
	TRANSITION_RANGE_END = 8,	/* bit 3 of the part byte: the value is the end sample */
};

/* How a parameter travels: its number on the DSP, and what makes the value unsigned. {} is not sent. */
struct SendEntry {
	uint8_t id, bias;
};
constexpr SendEntry whole(int id, int bias = 0) { return {static_cast<uint8_t>(id), static_cast<uint8_t>(bias)}; }
constexpr SendEntry real(int id, int bias = 0) { return {static_cast<uint8_t>(id | SEND_REAL), static_cast<uint8_t>(bias)}; }
constexpr SendEntry vcf(int id, int bias = 0) { return {static_cast<uint8_t>(id | SEND_REAL), static_cast<uint8_t>(bias | SEND_VCF)}; }

static const SendEntry send_table[SOUND_PARAM_COUNT] = {
	/* 0 OSC1_OCTAVE */ whole(k::DSP_INT_OSC1_OCTAVE, 2),
	/* 1 OSC1_SEMITONE */ whole(k::DSP_INT_OSC1_SEMITONE, 12),
	/* 2 OSC1_DETUNE */ whole(k::DSP_INT_OSC1_DETUNE, 64),
	/* 3 OSC1_BEND_RANGE */ real(k::DSP_FLT_OSC1_BEND_RANGE),
	/* 4 OSC1_PITCH_MODE */ whole(k::DSP_INT_OSC1_PITCH_MODE),
	/* 5 OSC1_FIXEDPITCH */ whole(k::DSP_INT_OSC1_FIXEDPITCH, 36),
	/* 6 OSC1_MOD1_SOURCE */ whole(k::DSP_INT_OSC1_MOD1_SOURCE),
	/* 7 OSC1_MOD1_CONTROL */ whole(k::DSP_INT_OSC1_MOD1_CONTROL),
	/* 8 OSC1_MOD1_AMOUNT */ real(k::DSP_FLT_OSC1_MOD1_AMOUNT, 64),
	/* 9 OSC1_MOD2_SOURCE */ whole(k::DSP_INT_OSC1_MOD2_SOURCE),
	/* 10 OSC1_MOD2_AMOUNT */ real(k::DSP_FLT_OSC1_MOD2_AMOUNT, 64),
	/* 11 OSC1_MOD2_QUANTIZE */ whole(k::DSP_INT_OSC1_MOD2_QUANTIZE),
	/* 12 DIGIVCF_CUTOFF */ real(k::DSP_FLT_DIGIVCF_CUTOFF),
	/* 13 DIGIVCF_RESONANCE */ real(k::DSP_FLT_DIGIVCF_RESONANCE),
	/* 14 OSC2_OCTAVE */ whole(k::DSP_INT_OSC2_OCTAVE, 2),
	/* 15 OSC2_SEMITONE */ whole(k::DSP_INT_OSC2_SEMITONE, 12),
	/* 16 OSC2_DETUNE */ whole(k::DSP_INT_OSC2_DETUNE, 64),
	/* 17 OSC2_BEND_RANGE */ real(k::DSP_FLT_OSC2_BEND_RANGE),
	/* 18 OSC2_PITCH_MODE */ whole(k::DSP_INT_OSC2_PITCH_MODE),
	/* 19 OSC2_FIXEDPITCH */ whole(k::DSP_INT_OSC2_FIXEDPITCH, 36),
	/* 20 OSC2_MOD1_SOURCE */ whole(k::DSP_INT_OSC2_MOD1_SOURCE),
	/* 21 OSC2_MOD1_CONTROL */ whole(k::DSP_INT_OSC2_MOD1_CONTROL),
	/* 22 OSC2_MOD1_AMOUNT */ real(k::DSP_FLT_OSC2_MOD1_AMOUNT, 64),
	/* 23 OSC2_MOD2_SOURCE */ whole(k::DSP_INT_OSC2_MOD2_SOURCE),
	/* 24 OSC2_MOD2_AMOUNT */ real(k::DSP_FLT_OSC2_MOD2_AMOUNT, 64),
	/* 25 OSC2_MOD2_QUANTIZE */ whole(k::DSP_INT_OSC2_MOD2_QUANTIZE),
	/* 26 OSC_ASICBUG */ whole(k::DSP_INT_OSC_ASICBUG),
	/* 27 DIGIVCF_TYPE */ whole(k::DSP_INT_DIGIVCF_TYPE),
	/* 28 OSC2_SYNC_TO_OSC1 */ whole(k::DSP_INT_OSC2_SYNC_TO_OSC1),
	/* 29 OSC2_LINK_OSC1_MODS */ whole(k::DSP_INT_OSC2_LINK_OSC1_MODS),
	/* 30 WAVE1_WAVETABLE */ whole(k::DSP_INT_WAVE1_WAVETABLE),
	/* 31 WAVE1_STARTWAVE */ whole(k::DSP_INT_WAVE1_STARTWAVE),
	/* 32 WAVE1_STARTPHASE */ real(k::DSP_FLT_WAVE1_STARTPHASE),
	/* 33 WAVE1_ENV_AMOUNT */ real(k::DSP_FLT_WAVE1_ENV_AMOUNT, 64),
	/* 34 WAVE1_ENV_VELOCITY */ real(k::DSP_FLT_WAVE1_ENV_VELOCITY, 64),
	/* 35 WAVE1_KEYTRACK */ real(k::DSP_FLT_WAVE1_KEYTRACK, 64),
	/* 36 WAVE1_MOD1_SOURCE */ whole(k::DSP_INT_WAVE1_MOD1_SOURCE),
	/* 37 WAVE1_MOD1_CONTROL */ whole(k::DSP_INT_WAVE1_MOD1_CONTROL),
	/* 38 WAVE1_MOD1_AMOUNT */ real(k::DSP_FLT_WAVE1_MOD1_AMOUNT, 64),
	/* 39 WAVE1_MOD2_SOURCE */ whole(k::DSP_INT_WAVE1_MOD2_SOURCE),
	/* 40 WAVE1_MOD2_AMOUNT */ real(k::DSP_FLT_WAVE1_MOD2_AMOUNT, 64),
	/* 41 WAVE1_WAVETRAVELMODE */ whole(k::DSP_INT_WAVE1_WAVETRAVELMODE),
	/* 42 DIGIVCF_MOD2_SOURCE */ whole(k::DSP_INT_DIGIVCF_MOD2_SOURCE),
	/* 43 WAVE2_WAVETABLE */ whole(k::DSP_INT_WAVE2_WAVETABLE),
	/* 44 WAVE2_STARTWAVE */ whole(k::DSP_INT_WAVE2_STARTWAVE),
	/* 45 WAVE2_STARTPHASE */ real(k::DSP_FLT_WAVE2_STARTPHASE),
	/* 46 WAVE2_ENV_AMOUNT */ real(k::DSP_FLT_WAVE2_ENV_AMOUNT, 64),
	/* 47 WAVE2_ENV_VELOCITY */ real(k::DSP_FLT_WAVE2_ENV_VELOCITY, 64),
	/* 48 WAVE2_KEYTRACK */ real(k::DSP_FLT_WAVE2_KEYTRACK, 64),
	/* 49 WAVE2_MOD1_SOURCE */ whole(k::DSP_INT_WAVE2_MOD1_SOURCE),
	/* 50 WAVE2_MOD1_CONTROL */ whole(k::DSP_INT_WAVE2_MOD1_CONTROL),
	/* 51 WAVE2_MOD1_AMOUNT */ real(k::DSP_FLT_WAVE2_MOD1_AMOUNT, 64),
	/* 52 WAVE2_MOD2_SOURCE */ whole(k::DSP_INT_WAVE2_MOD2_SOURCE),
	/* 53 WAVE2_MOD2_AMOUNT */ real(k::DSP_FLT_WAVE2_MOD2_AMOUNT, 64),
	/* 54 WAVE2_WAVETRAVELMODE */ whole(k::DSP_INT_WAVE2_WAVETRAVELMODE),
	/* 55 DIGIVCF_MOD2_AMOUNT */ real(k::DSP_FLT_DIGIVCF_MOD2_AMOUNT, 64),
	/* 56 WAVE2_LINK_WAVE1_MODS */ whole(k::DSP_INT_WAVE2_LINK_WAVE1_MODS),
	/* 57 MIX_OSC1_LEVEL */ real(k::DSP_FLT_MIX_OSC1_LEVEL),
	/* 58 MIX_OSC2_LEVEL */ real(k::DSP_FLT_MIX_OSC2_LEVEL),
	/* 59 MIX_RINGMOD_LEVEL */ real(k::DSP_FLT_MIX_RINGMOD_LEVEL),
	/* 60 MIX_NOISE_LEVEL */ real(k::DSP_FLT_MIX_NOISE_LEVEL),
	/* 61 MIX_OSC1_MOD_SOURCE */ whole(k::DSP_INT_MIX_OSC1_MOD_SOURCE),
	/* 62 MIX_OSC1_MOD_AMOUNT */ real(k::DSP_FLT_MIX_OSC1_MOD_AMOUNT, 64),
	/* 63 MIX_OSC2_MOD_SOURCE */ whole(k::DSP_INT_MIX_OSC2_MOD_SOURCE),
	/* 64 MIX_OSC2_MOD_AMOUNT */ real(k::DSP_FLT_MIX_OSC2_MOD_AMOUNT, 64),
	/* 65 MIX_RINGMOD_MOD_SOURCE */ whole(k::DSP_INT_MIX_RINGMOD_MOD_SOURCE),
	/* 66 MIX_RINGMOD_MOD_AMOUNT */ real(k::DSP_FLT_MIX_RINGMOD_MOD_AMOUNT, 64),
	/* 67 MIX_NOISE_MOD_SOURCE */ whole(k::DSP_INT_MIX_NOISE_MOD_SOURCE),
	/* 68 MIX_NOISE_MOD_AMOUNT */ real(k::DSP_FLT_MIX_NOISE_MOD_AMOUNT, 64),
	/* 69 VCF_CUTOFF */ vcf(k::DSP_FLT_VCF_CUTOFF),
	/* 70 DIGIVCF_ENABLED */ whole(k::DSP_INT_DIGIVCF_ENABLED),
	/* 71 VCF_RESONANCE */ vcf(k::DSP_FLT_VCF_RESONANCE),
	/* 72 VCF_ENV_AMOUNT */ vcf(k::DSP_FLT_VCF_ENV_AMOUNT, 64),
	/* 73 VCF_ENV_VELOCITY */ vcf(k::DSP_FLT_VCF_ENV_VELOCITY, 64),
	/* 74 VCF_KEYTRACK */ vcf(k::DSP_FLT_VCF_KEYTRACK, 64),
	/* 75 VCF_MOD1_SOURCE */ whole(k::DSP_INT_VCF_MOD1_SOURCE),
	/* 76 VCF_MOD1_CONTROL */ whole(k::DSP_INT_VCF_MOD1_CONTROL),
	/* 77 VCF_MOD1_AMOUNT */ real(k::DSP_FLT_VCF_MOD1_AMOUNT, 64),
	/* 78 VCF_MOD2_SOURCE */ whole(k::DSP_INT_VCF_MOD2_SOURCE),
	/* 79 VCF_MOD2_AMOUNT */ real(k::DSP_FLT_VCF_MOD2_AMOUNT, 64),
	/* 80 VCF_RES_MOD_SOURCE */ whole(k::DSP_INT_VCF_RES_MOD_SOURCE),
	/* 81 VCF_RES_MOD_AMOUNT */ real(k::DSP_FLT_VCF_RES_MOD_AMOUNT, 64),
	/* 82 INSTRUMENT_VOLUME */ real(k::DSP_FLT_INSTRUMENT_VOLUME),
	/* 83 VCA_ENV_AMOUNT */ real(k::DSP_FLT_VCA_ENV_AMOUNT, 64),
	/* 84 VCA_ENV_VELOCITY */ real(k::DSP_FLT_VCA_ENV_VELOCITY, 64),
	/* 85 VCA_KEYTRACK */ real(k::DSP_FLT_VCA_KEYTRACK, 64),
	/* 86 VCA_MOD1_SOURCE */ whole(k::DSP_INT_VCA_MOD1_SOURCE),
	/* 87 VCA_MOD1_CONTROL */ whole(k::DSP_INT_VCA_MOD1_CONTROL),
	/* 88 VCA_MOD1_AMOUNT */ real(k::DSP_FLT_VCA_MOD1_AMOUNT, 64),
	/* 89 VCA_MOD2_SOURCE */ whole(k::DSP_INT_VCA_MOD2_SOURCE),
	/* 90 VCA_MOD2_AMOUNT */ real(k::DSP_FLT_VCA_MOD2_AMOUNT, 64),
	/* 91 VCA_PAN */ real(k::DSP_FLT_VCA_PAN, 64),
	/* 92 VCA_PAN_MOD_SOURCE */ whole(k::DSP_INT_VCA_PAN_MOD_SOURCE),
	/* 93 VCA_PAN_MOD_AMOUNT */ real(k::DSP_FLT_VCA_PAN_MOD_AMOUNT, 64),
	/* 94 AENV_ATTACK */ real(k::DSP_FLT_AENV_ATTACK),
	/* 95 AENV_DECAY */ real(k::DSP_FLT_AENV_DECAY),
	/* 96 AENV_SUSTAIN */ real(k::DSP_FLT_AENV_SUSTAIN),
	/* 97 AENV_RELEASE */ real(k::DSP_FLT_AENV_RELEASE),
	/* 98 AENV_ATTACK_MOD_SOURCE */ whole(k::DSP_INT_AENV_ATTACK_MOD_SOURCE),
	/* 99 AENV_ATTACK_MOD_AMOUNT */ real(k::DSP_FLT_AENV_ATTACK_MOD_AMOUNT, 64),
	/* 100 AENV_DECAY_MOD_SOURCE */ whole(k::DSP_INT_AENV_DECAY_MOD_SOURCE),
	/* 101 AENV_DECAY_MOD_AMOUNT */ real(k::DSP_FLT_AENV_DECAY_MOD_AMOUNT, 64),
	/* 102 AENV_SUSTAIN_MOD_SOURCE */ whole(k::DSP_INT_AENV_SUSTAIN_MOD_SOURCE),
	/* 103 AENV_SUSTAIN_MOD_AMOUNT */ real(k::DSP_FLT_AENV_SUSTAIN_MOD_AMOUNT, 64),
	/* 104 AENV_RELEASE_MOD_SOURCE */ whole(k::DSP_INT_AENV_RELEASE_MOD_SOURCE),
	/* 105 AENV_RELEASE_MOD_AMOUNT */ real(k::DSP_FLT_AENV_RELEASE_MOD_AMOUNT, 64),
	/* 106 TIMELEVELMODMODE */ whole(k::DSP_INT_TIMELEVELMODMODE),
	/* 107 ENV_TIMERESOLUTION */ whole(k::DSP_INT_ENV_TIMERESOLUTION),
	/* 108 FENV_DELAY */ real(k::DSP_FLT_FENV_DELAY),
	/* 109 FENV_ATTACK */ real(k::DSP_FLT_FENV_ATTACK),
	/* 110 FENV_DECAY */ real(k::DSP_FLT_FENV_DECAY),
	/* 111 FENV_SUSTAIN */ real(k::DSP_FLT_FENV_SUSTAIN),
	/* 112 FENV_RELEASE */ real(k::DSP_FLT_FENV_RELEASE),
	/* 113 FENV_DELAY_MOD_SOURCE */ whole(k::DSP_INT_FENV_DELAY_MOD_SOURCE),
	/* 114 FENV_DELAY_MOD_AMOUNT */ real(k::DSP_FLT_FENV_DELAY_MOD_AMOUNT, 64),
	/* 115 FENV_ATTACK_MOD_SOURCE */ whole(k::DSP_INT_FENV_ATTACK_MOD_SOURCE),
	/* 116 FENV_ATTACK_MOD_AMOUNT */ real(k::DSP_FLT_FENV_ATTACK_MOD_AMOUNT, 64),
	/* 117 FENV_DECAY_MOD_SOURCE */ whole(k::DSP_INT_FENV_DECAY_MOD_SOURCE),
	/* 118 FENV_DECAY_MOD_AMOUNT */ real(k::DSP_FLT_FENV_DECAY_MOD_AMOUNT, 64),
	/* 119 FENV_SUSTAIN_MOD_SOURCE */ whole(k::DSP_INT_FENV_SUSTAIN_MOD_SOURCE),
	/* 120 FENV_SUSTAIN_MOD_AMOUNT */ real(k::DSP_FLT_FENV_SUSTAIN_MOD_AMOUNT, 64),
	/* 121 FENV_RELEASE_MOD_SOURCE */ whole(k::DSP_INT_FENV_RELEASE_MOD_SOURCE),
	/* 122 FENV_RELEASE_MOD_AMOUNT */ real(k::DSP_FLT_FENV_RELEASE_MOD_AMOUNT, 64),
	/* 123 FREEENV_LOOP */ whole(k::DSP_INT_FREEENV_LOOP),
	/* 124 FREEENV_LOOP_AT_RELEASE */ whole(k::DSP_INT_FREEENV_LOOP_AT_RELEASE),
	/* 125 WENV_P1_TIME */ real(k::DSP_FLT_WENV_P1_TIME),
	/* 126 WENV_P1_LEVEL */ real(k::DSP_FLT_WENV_P1_LEVEL),
	/* 127 WENV_P2_TIME */ real(k::DSP_FLT_WENV_P2_TIME),
	/* 128 WENV_P2_LEVEL */ real(k::DSP_FLT_WENV_P2_LEVEL),
	/* 129 WENV_P3_TIME */ real(k::DSP_FLT_WENV_P3_TIME),
	/* 130 WENV_P3_LEVEL */ real(k::DSP_FLT_WENV_P3_LEVEL),
	/* 131 WENV_P4_TIME */ real(k::DSP_FLT_WENV_P4_TIME),
	/* 132 WENV_P4_LEVEL */ real(k::DSP_FLT_WENV_P4_LEVEL),
	/* 133 WENV_P5_TIME */ real(k::DSP_FLT_WENV_P5_TIME),
	/* 134 WENV_P5_LEVEL */ real(k::DSP_FLT_WENV_P5_LEVEL),
	/* 135 WENV_P6_TIME */ real(k::DSP_FLT_WENV_P6_TIME),
	/* 136 WENV_P6_LEVEL */ real(k::DSP_FLT_WENV_P6_LEVEL),
	/* 137 WENV_P7_TIME */ real(k::DSP_FLT_WENV_P7_TIME),
	/* 138 WENV_P7_LEVEL */ real(k::DSP_FLT_WENV_P7_LEVEL),
	/* 139 WENV_P8_TIME */ real(k::DSP_FLT_WENV_P8_TIME),
	/* 140 WENV_P8_LEVEL */ real(k::DSP_FLT_WENV_P8_LEVEL),
	/* 141 WENV_TIME_MOD_SOURCE */ whole(k::DSP_INT_WENV_TIME_MOD_SOURCE),
	/* 142 WENV_TIME_MOD_AMOUNT */ real(k::DSP_FLT_WENV_TIME_MOD_AMOUNT, 64),
	/* 143 WENV_LEVEL_MOD_SOURCE */ whole(k::DSP_INT_WENV_LEVEL_MOD_SOURCE),
	/* 144 WENV_LEVEL_MOD_AMOUNT */ real(k::DSP_FLT_WENV_LEVEL_MOD_AMOUNT, 64),
	/* 145 WENV_KEYOFF_POINT */ whole(k::DSP_INT_WENV_KEYOFF_POINT),
	/* 146 WENV_LOOP_MODE */ whole(k::DSP_INT_WENV_LOOP_MODE),
	/* 147 WENV_LOOP_BEGIN */ whole(k::DSP_INT_WENV_LOOP_BEGIN),
	/* 148 WENV_LOOP_END */ {},
	/* 149 FREEENV_TIME1 */ real(k::DSP_FLT_FREEENV_TIME1),
	/* 150 FREEENV_LEVEL1 */ real(k::DSP_FLT_FREEENV_LEVEL1),
	/* 151 FREEENV_TIME2 */ real(k::DSP_FLT_FREEENV_TIME2),
	/* 152 FREEENV_LEVEL2 */ real(k::DSP_FLT_FREEENV_LEVEL2),
	/* 153 FREEENV_TIME3 */ real(k::DSP_FLT_FREEENV_TIME3),
	/* 154 FREEENV_SUSTAIN_LEVEL */ real(k::DSP_FLT_FREEENV_SUSTAIN_LEVEL),
	/* 155 FREEENV_RELEASE_TIME */ real(k::DSP_FLT_FREEENV_RELEASE_TIME),
	/* 156 FREEENV_RELEASE_LEVEL */ real(k::DSP_FLT_FREEENV_RELEASE_LEVEL),
	/* 157 FREEENV_TIME_MOD_SOURCE */ whole(k::DSP_INT_FREEENV_TIME_MOD_SOURCE),
	/* 158 FREEENV_TIME_MOD_AMOUNT */ real(k::DSP_FLT_FREEENV_TIME_MOD_AMOUNT, 64),
	/* 159 FREEENV_LEVEL_MOD_SOURCE */ whole(k::DSP_INT_FREEENV_LEVEL_MOD_SOURCE),
	/* 160 FREEENV_LEVEL_MOD_AMOUNT */ real(k::DSP_FLT_FREEENV_LEVEL_MOD_AMOUNT, 64),
	/* 161 LFO1_RATE */ real(k::DSP_FLT_LFO1_RATE),
	/* 162 LFO1_SHAPE */ whole(k::DSP_INT_LFO1_SHAPE),
	/* 163 LFO1_SYMMETRY */ whole(k::DSP_INT_LFO1_SYMMETRY, 64),
	/* 164 LFO1_HUMANIZE */ whole(k::DSP_INT_LFO1_HUMANIZE),
	/* 165 LFO1_RATE_MOD_SOURCE */ whole(k::DSP_INT_LFO1_RATE_MOD_SOURCE),
	/* 166 LFO1_RATE_MOD_AMOUNT */ real(k::DSP_FLT_LFO1_RATE_MOD_AMOUNT, 64),
	/* 167 LFO1_LEVEL_MOD_SOURCE */ whole(k::DSP_INT_LFO1_LEVEL_MOD_SOURCE),
	/* 168 LFO1_SYNC */ whole(k::DSP_INT_LFO1_SYNC),
	/* 169 LFO1_EG_DELAY */ whole(k::DSP_INT_LFO1_EG_DELAY),
	/* 170 LFO1_EG_ATTACK */ whole(k::DSP_INT_LFO1_EG_ATTACK),
	/* 171 LFO1_EG_DECAY */ whole(k::DSP_INT_LFO1_EG_DECAY),
	/* 172 LFO1_RANGE */ whole(k::DSP_INT_LFO1_RANGE),
	/* 173 LFO2_RATE */ whole(k::DSP_INT_LFO2_RATE),
	/* 174 LFO2_SHAPE */ whole(k::DSP_INT_LFO2_SHAPE),
	/* 175 LFO2_SYMMETRY */ whole(k::DSP_INT_LFO2_SYMMETRY, 64),
	/* 176 LFO2_HUMANIZE */ whole(k::DSP_INT_LFO2_HUMANIZE),
	/* 177 LFO2_PHASE_SHIFT */ whole(k::DSP_INT_LFO2_PHASE_SHIFT),
	/* 178 LFO2_RANGE */ whole(k::DSP_INT_LFO2_RANGE),
	/* 179 GLIDE */ whole(k::DSP_INT_GLIDE),
	/* 180 GLIDE_RATE */ whole(k::DSP_INT_GLIDE_RATE),
	/* 181 GLIDE_MODE */ whole(k::DSP_INT_GLIDE_MODE),
	/* 182 GLOBAL_LFO_HUMANISE */ whole(k::DSP_INT_GLOBAL_LFO_HUMANISE),
	/* 183 GLOBAL_LFO_RATE */ real(k::DSP_FLT_GLOBAL_LFO_RATE),
	/* 184 ARP_MODE */ {},
	/* 185 ARP_CLOCK */ {},
	/* 186 ARP_TEMPO */ {},
	/* 187 ARP_PATTERN_IDX */ {},
	/* 188 ARP_PLAY_DIR */ {},
	/* 189 ARP_OCTAVE_RANGE */ {},
	/* 190 WAVE1_WARP */ whole(k::DSP_INT_WAVE1_WARP),
	/* 191 WAVE2_WARP */ whole(k::DSP_INT_WAVE2_WARP),
	/* 192 OSC1_DETUNE_MOD_SOURCE */ whole(k::DSP_INT_OSC1_DETUNE_MOD_SOURCE),
	/* 193 OSC1_DETUNE_MOD_AMOUNT */ whole(k::DSP_INT_OSC1_DETUNE_MOD_AMOUNT, 64),
	/* 194 OSC2_DETUNE_MOD_SOURCE */ whole(k::DSP_INT_OSC2_DETUNE_MOD_SOURCE),
	/* 195 OSC2_DETUNE_MOD_AMOUNT */ whole(k::DSP_INT_OSC2_DETUNE_MOD_AMOUNT, 64),
	/* 196 ___ARP_MAX_NOTES_RESERVED */ {},
	/* 197 GLOBAL_LFO_ENABLE */ whole(k::DSP_INT_GLOBAL_LFO_ENABLE),
	/* 198 GLOBAL_LFO_MIDISYNCED */ {},
	/* 199 GLOBAL_LFO_MIDISYNCBARVALUE */ {},
	/* 200 MMWMODE */ {},
	/* 201 PLAYMODE */ {},
	/* 202 VOICESTEALMODE */ {},
	/* 203 GLOBAL_LFO_SHAPE */ whole(k::DSP_INT_GLOBAL_LFO_SHAPE),
	/* 204 DIGIVCF_EXTRA_MOD_SRC */ whole(k::DSP_INT_DIGIVCF_EXTRA_MOD_SRC),
	/* 205 DIGIVCF_EXTRA_MOD_AMOUNT */ real(k::DSP_FLT_DIGIVCF_EXTRA_MOD_AMOUNT, 64),
	/* 206 WAVE1_METAPARAM_ALGO */ whole(k::DSP_INT_WAVE1_METAPARAM_ALGO),
	/* 207 WAVE1_METAPARAM */ real(k::DSP_FLT_WAVE1_METAPARAM),
	/* 208 WAVE1_METAPARAM_MOD_SRC */ whole(k::DSP_INT_WAVE1_METAPARAM_MOD_SRC),
	/* 209 WAVE1_METAPARAM_MOD_AMOUNT */ real(k::DSP_FLT_WAVE1_METAPARAM_MOD_AMOUNT, 64),
	/* 210 WAVE2_METAPARAM_ALGO */ whole(k::DSP_INT_WAVE2_METAPARAM_ALGO),
	/* 211 WAVE2_METAPARAM */ real(k::DSP_FLT_WAVE2_METAPARAM),
	/* 212 WAVE2_METAPARAM_MOD_SRC */ whole(k::DSP_INT_WAVE2_METAPARAM_MOD_SRC),
	/* 213 WAVE2_METAPARAM_MOD_AMOUNT */ real(k::DSP_FLT_WAVE2_METAPARAM_MOD_AMOUNT, 64),
	/* 214 ANVCF_MPE_PB_TRACK_ENABLE */ whole(k::DSP_INT_ANVCF_MPE_PB_TRACK_ENABLE),
	/* 215 ANVCF_MPE_PB_TRACK_AMOUNT */ real(k::DSP_FLT_ANVCF_MPE_PB_TRACK_AMOUNT),
	/* 216 FM_ENABLE_MM */ whole(k::DSP_INT_FM_ENABLE_MM),
	/* 217 FM_DEPTH_MM */ real(k::DSP_FLT_FM_DEPTH_MM),
	/* 218 GLIDE_MOD_SOURCE */ whole(k::DSP_INT_GLIDE_MOD_SOURCE),
	/* 219 GLIDE_MOD_AMOUNT */ real(k::DSP_FLT_GLIDE_MOD_AMOUNT, 64),
	/* 220 DIGIVCF_ENV_AMOUNT */ real(k::DSP_FLT_DIGIVCF_ENV_AMOUNT, 64),
	/* 221 DIGIVCF_ENV_VELOCITY */ real(k::DSP_FLT_DIGIVCF_ENV_VELOCITY, 64),
	/* 222 DIGIVCF_KEYTRACK */ real(k::DSP_FLT_DIGIVCF_KEYTRACK, 64),
	/* 223 DIGIVCF_MOD1_SOURCE */ whole(k::DSP_INT_DIGIVCF_MOD1_SOURCE),
	/* 224 DIGIVCF_MOD1_CONTROL */ whole(k::DSP_INT_DIGIVCF_MOD1_CONTROL),
	/* 225 DIGIVCF_MOD1_AMOUNT */ real(k::DSP_FLT_DIGIVCF_MOD1_AMOUNT, 64),
	/* 226 DIGIVCF_RESMOD_SOURCE */ whole(k::DSP_INT_DIGIVCF_RESMOD_SOURCE),
	/* 227 DIGIVCF_RESMOD_AMOUNT */ real(k::DSP_FLT_DIGIVCF_RESMOD_AMOUNT, 64),
	/* 228 DIGIVCF_EXTRAPARAM */ whole(k::DSP_INT_DIGIVCF_EXTRAPARAM),
	/* 229 TRANSITION_ENABLE */ whole(k::DSP_INT_TRANSITION_ENABLE),
	/* 230 TRANSITION_NUMBER */ {},
	/* 231 TRANSITION_BASE */ whole(k::DSP_INT_TRANSITION_BASE, 36),
	/* 232 TRANSITION_LOOP_TYPE */ whole(k::DSP_INT_TRANSITION_LOOP_TYPE),
	/* 233 TRANSITION_START_SAMPLE */ {},
	/* 234 TRANSITION_END_SAMPLE */ {},
	/* 235 GLOBAL_LFO_SYMMETRY */ whole(k::DSP_INT_GLOBAL_LFO_SYMMETRY, 64),
	/* 236 OSCS_DEREZ */ whole(k::DSP_INT_OSCS_DEREZ),
	/* 237 SMOOTH_SCAN_WT */ whole(k::DSP_INT_SMOOTH_SCAN_WT),
};

/* The parts whose DSP parameters had a warp mode, a bit for each oscillator. The DSPs start with Off, so a sound without
   warps sends what 1.11 sends until then. */
FEATURE_RAM static uint8_t warps_sent;

/* The mode for the DSP: Off for a number this version does not know, which stays in the sound. False: nothing to send. */
static bool warp_to_send(const PartRecord *part, int param, int32_t &mode)
{
	unsigned bit = 1 << (part->index * 2 + (param == SP_WAVE2_WARP));

	if (mode >= WARP_MODES)
		mode = WARP_OFF;
	if (mode != WARP_OFF)
		warps_sent |= bit;
	return warps_sent & bit;
}

/* The bend range MIDI set for a part, + 1; 0 uses those of the sound. */
FEATURE_RAM static uint8_t bend_range[4];

enum { CURVE_BIAS = 64 };

static void param_send(const PartRecord *part, int32_t param, int32_t value)
{
	if ((param == SP_OSC1_BEND_RANGE || param == SP_OSC2_BEND_RANGE) && bend_range[part->index] != 0)
		value = bend_range[part->index] - 1;
	if (is_effect_param(param)) {
		if (param != SP_EFFECT_LOCK)
			dsps_send(FRAME_EFFECT_PARAM, part->index, param - SP_EFFECT, value);
		return;
	}
	if (is_curve_param(param)) {
		if (param != SP_CURVE_LOCK)
			dsps_send(DSP_MSG_SOUND_PARAM_INT, part->index,
				  param == SP_ATTACK_CURVE ? k::DSP_INT_ATTACK_CURVE : k::DSP_INT_DECAY_CURVE, value + CURVE_BIAS);
		return;
	}
	if (is_warp_mode(param) && !warp_to_send(part, param, value))
		return;
	SendEntry entry = send_table[param];
	uint8_t sent = param == SP_VCA_PAN ? pan_to_dsp(value) : value + (entry.bias & ~SEND_VCF);

	if (param == SP_TRANSITION_START_SAMPLE || param == SP_TRANSITION_END_SAMPLE) {
		unsigned end = param == SP_TRANSITION_END_SAMPLE ? TRANSITION_RANGE_END : 0;

		dsps_send(DSP_MSG_TRANSITION_RANGE, part->index | end, value, value >> 8);
	} else if (entry.id & SEND_REAL) {
		dsps_send(DSP_MSG_SOUND_PARAM_FLOAT, part->index, entry.id & ~SEND_REAL, sent);
	} else if (entry.id != 0) {
		bool added = value == MOD_SOURCE_VOICE_SPREAD && is_mod_source(param);

		/* A DSP that still has Waldorf's file would read past its table: there the source is off. */
		dsps_send(DSP_MSG_SOUND_PARAM_INT, part->index, entry.id, added ? static_cast<uint8_t>(MOD_SOURCE_OFF) : sent);
		if (added)
			dsps_send(FRAME_ADDED_SOURCE, part->index, entry.id, sent);
	}
}

void part_bend_range_set(PartRecord *part, unsigned semitones)
{
	bend_range[part->index] = semitones == BEND_RANGE_OF_SOUND ? 0 :
		(semitones > BEND_RANGE_MAX ? BEND_RANGE_MAX : semitones) + 1;
	param_send(part, SP_OSC1_BEND_RANGE, part->params[SP_OSC1_BEND_RANGE]);
	param_send(part, SP_OSC2_BEND_RANGE, part->params[SP_OSC2_BEND_RANGE]);
}

void sound_set_param(PartRecord *part, int32_t param, int32_t value)
{
	int16_t &stored = part->params[param];

	if (param == SP_PLAYMODE && value != stored)
		part_notes_end(*part);
	sound_set_param_clamped(part, param, value);
	param_send(part, param, stored);
	if (param == SP_VOICESTEALMODE)
		voice_alloc_table.steal_type = stored;
	if (param == SP_EFFECT)
		effect_voices_update();
	if (is_effect_param(param) && param != SP_EFFECT_LOCK)
		effect_edited(*part);
	if (is_curve_param(param) && param != SP_CURVE_LOCK)
		curves_edited(*part);
}

/* 1.11 gave the parts with Lock VCF on the five VCF controls while a sound loaded too, so all of them got the
   filter of the last one; and it told only the DSPs, without the bias that makes a value unsigned. */
void sound_edit_param(PartRecord *part, int32_t param, int32_t value)
{
	if (is_warp_mode(param) && value >= WARP_MODES)
		value = WARP_MODES - 1;
	sound_set_param(part, param, value);
	if (param >= SP_EFFECT || !(send_table[param].bias & SEND_VCF) || global_settings.multi_mode != 1)
		return;
	for (PartRecord &other : part_records)
		if (&other != part && other.lock_vcf == 1)
			sound_set_param(&other, param, value);
}
