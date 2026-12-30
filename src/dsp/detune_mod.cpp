/* The detune modulation: a source at full level moves Detune by the amount, in steps of the DETUNE dial, 1/64 semitone. */
#include "detune_mod.h"
#include "dual_osc.h"
#include "fastmath.h"
#include "mod_sources.h"
#include "part_params.h"
#include "voice.h"

enum { AMOUNT_BIAS = 64 };
static constexpr float OCTAVES_PER_STEP = 1.0f / (64 * 12);

int detune_param_set(int part, int id, int16_t value)
{
	PartParams &pp = part_params[part];

	switch (id) {
	case SOUNDINT_OSC1_DETUNE_MOD_SOURCE:
		pp.osc1_detune_mod_source = value;
		return 1;
	case SOUNDINT_OSC1_DETUNE_MOD_AMOUNT:
		pp.osc1_detune_mod_amount = value - AMOUNT_BIAS;
		return 1;
	case SOUNDINT_OSC2_DETUNE_MOD_SOURCE:
		pp.osc2_detune_mod_source = value;
		return 1;
	case SOUNDINT_OSC2_DETUNE_MOD_AMOUNT:
		pp.osc2_detune_mod_amount = value - AMOUNT_BIAS;
		return 1;
	}
	return 0;
}

static void detune(float &factor, int source, int amount, int voice)
{
	if (amount != 0 && source != MOD_SOURCE_OFF)
		factor *= fastpow2(amount * OCTAVES_PER_STEP * mod_sources[source].values[voice]);
}

void detune_mod(int voice)
{
	const PartParams &pp = part_params[voice_state[voice].part];
	MDualOsc &osc = mdual_osc_voice[voice];

	detune(osc.freq_mult_1, pp.osc1_detune_mod_source, pp.osc1_detune_mod_amount, voice);
	detune(osc.freq_mult_2, pp.osc2_detune_mod_source, pp.osc2_detune_mod_amount, voice);
}
