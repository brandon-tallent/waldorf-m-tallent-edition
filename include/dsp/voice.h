/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "adsr.h"
#include "envelopes.h"
#include "dual_lfo.h"

struct alignas(4) VoiceState {
	uint8_t aux_out;          // AUX OUT 0-3 of the voice's part
	uint8_t other1[31];
	uint8_t part;
	uint8_t render_path;      // oscillator engine
	uint8_t solo;             // held at fixed DAC values by global command 14
	uint8_t other35;
};

extern VoiceState voice_state[8];
extern float velocity_curve[4][128];   // per part, by velocity
extern ADSR adsr_voice[8];
extern HADSR hadsr_voice[8];
extern MTimeLevel8 mtimelevel8_voice[8];
extern MDualLFO mdual_lfo_voice[8];
extern MTimeLevel4 mtimelevel4_voice[8];
void voice_note_off(uint8_t voice, uint8_t velocity) LABEL(voice_note_off);
void voice_state_shift_out() LABEL(voice_state_shift_out);
