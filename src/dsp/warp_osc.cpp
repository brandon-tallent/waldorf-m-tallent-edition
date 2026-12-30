/* The oscillator warps: attachment to the voice loop, parameters and amounts. */
#include "warp_osc.h"
#include "warp_state.h"
#include "fastmath.h"
#include "detune_mod.h"
#include "mod_sources.h"
#include "part_float_params.h"
#include "part_params.h"
#include "regen.h"
#include "voice.h"
#include "wave_build.h"

extern MDualOsc mdual_osc_voice[8];

namespace warp {

Ram ram FEATURE_RAM;

namespace {

constexpr float KNOB_SMOOTHING = 0.06f;		/* part of the way to the Meta parameter in a block: 7 ms */
constexpr float KNOB_NEAR = 0.0005f;
constexpr float WEIGHT_ONE = 32767.0f;
constexpr float WINDOW_ONE = 4096.0f;
constexpr float OUT_LIMIT = 0.9999f;		/* output range and centre of 1.11 */
constexpr float OUT_SCALE = 24575.25f;
constexpr float OUT_CENTRE = 32767.0f;
constexpr float SEMITONES = 12;
constexpr uint16_t SILENCE = 0x8000;
constexpr int TRANSITION_ON = 1;		/* Classic then plays a recording in the place of oscillator 2 */
constexpr float CENTRE = 0.5f;			/* 64 of 128 */

struct MetaIds {
	int amount, depth;		/* of part_float_params */
};
constexpr MetaIds META[2] = {
	{ SF_WAVE1_METAPARAM, SF_WAVE1_METAPARAM_MOD_AMOUNT },
	{ SF_WAVE2_METAPARAM, SF_WAVE2_METAPARAM_MOD_AMOUNT },
};

/* The amount of the law: the knob 0-127 as 0 to 1, for the centred modes 0-64-127 as -1 to 1. */
float law_amount(int mode, float knob)
{
	knob = fminf(fmaxf(knob, 0.0f), FULL_KNOB);
	if (!is_centred(mode))
		return fminf(knob * (1 / FULL_KNOB), 1.0f);
	float a = (knob - CENTRE) * 2;
	return a > 0 ? fminf(a * (0.5f / (FULL_KNOB - CENTRE)), 1.0f) : a;
}

}

ITCM_CODE void begin_osc(Osc &o, int voice, int part, int n, int mode, bool start)
{
	const PartParams &pp = part_params[part];
	const float *pf = part_float_params[part];
	OscState &s = ram.voice[voice].osc[n];
	int source_id = n ? pp.wave2_metaparam_mod_src : pp.wave1_metaparam_mod_src;
	float knob = pf[META[n].amount], source = mod_sources[source_id].values[voice];

	start |= s.mode != mode;
	float left = knob - s.knob;
	s.knob = start || fabsf(left) < KNOB_NEAR ? knob : s.knob + left * KNOB_SMOOTHING;
	float amount = law_amount(mode, s.knob + pf[META[n].depth] * source);
	if (start) {
		s.mode = mode;
		s.amount = amount;
		s.law = make_law(mode, amount);
		s.step = 0;
		s.last = s.before = s.held = 0;
	}
	o.state = &s;
	o.mode = mode;
	o.amount = amount;
	o.plain = is_plain(mode, s.amount) && is_plain(mode, amount);
	o.from = o.to = &s.law;
	if (amount != s.amount) {
		o.last = s.law;
		o.from = &o.last;
		s.law = make_law(mode, amount);
	}
	s.amount = amount;
}

namespace {

/* One oscillator of the glide: the factor is that of the position at the start of the block. */
void glide(uint8_t &active, uint8_t &done, float &position, float &now, float from, float pitch, float to, float coef, int steps)
{
	if (active != 1)
		return;
	float factor = fastpow2(position * pitch * (1.0f / SEMITONES));
	for (int i = 0; i < steps && active; i++) {
		if (position >= 1.0f) {
			active = 0;
			done = 1;
			now = to;
		} else {
			now = from * factor;
			position += coef;
		}
	}
}

}

void step_glides(MDualOsc *o, int steps)
{
	glide(o->glide_active_1, o->glide_done_1, o->glide_pos_1, o->glide_cur_1, o->glide_start_1, o->glide_pitch_1,
		o->glide_target_1, o->glide_coef, steps);
	glide(o->glide_active_2, o->glide_done_2, o->glide_pos_2, o->glide_cur_2, o->glide_start_2, o->glide_pitch_2,
		o->glide_target_2, o->glide_coef, steps);
}

namespace {

constexpr uint32_t NOISE_MUL = 1664525, NOISE_ADD = 1013904223;
constexpr float VNOISE_LEVEL = 0.5f;		/* as 1.11 fills the source */

}

/* Four generators take turns, each four steps of the first one ahead. */
ITCM_CODE void fill_noise(float *out, int count, float level, uint32_t &generator)
{
	constexpr uint32_t MUL2 = NOISE_MUL * NOISE_MUL, ADD2 = NOISE_ADD * (NOISE_MUL + 1), MUL4 = MUL2 * MUL2, ADD4 = ADD2 * (MUL2 + 1);
	uint32_t a = generator, b = a * NOISE_MUL + NOISE_ADD, c = a * MUL2 + ADD2, d = b * MUL2 + ADD2;
	for (int i = 0; i < count; i += 4) {
		float fa = float_register(a), fb = float_register(b), fc = float_register(c), fd = float_register(d);
		a = a * MUL4 + ADD4;
		b = b * MUL4 + ADD4;
		c = c * MUL4 + ADD4;
		d = d * MUL4 + ADD4;
		out[i] = level * from_fixed<31>(fa);
		out[i + 1] = level * from_fixed<31>(fb);
		out[i + 2] = level * from_fixed<31>(fc);
		out[i + 3] = level * from_fixed<31>(fd);
	}
	generator = a;
}

ITCM_CODE void mix_noise(float *out, float *extra, float level, uint32_t &generator)
{
	if (level != 0) {
		fill_noise(out, OUT, level, generator);
	} else {
		for (int i = 0; i < OUT; i++)
			out[i] = 0;
	}
	generator = generator * NOISE_MUL + NOISE_ADD;
	*extra = from_fixed<31>(generator) * VNOISE_LEVEL;
}

ITCM_CODE void store_block(uint16_t *out, const float *mix, float gain)
{
	/* Four samples at a time: each instruction then has the results of the one before ready. */
	const float scale = OUT_SCALE * gain, centre = OUT_CENTRE;
	for (int i = 0; i < OUT; i += 4) {
		float a = fmaxf(mix[i], -OUT_LIMIT), b = fmaxf(mix[i + 1], -OUT_LIMIT), c = fmaxf(mix[i + 2], -OUT_LIMIT), d = fmaxf(mix[i + 3], -OUT_LIMIT);
		a = fminf(a, OUT_LIMIT), b = fminf(b, OUT_LIMIT), c = fminf(c, OUT_LIMIT), d = fminf(d, OUT_LIMIT);
		a = centre + a * scale, b = centre + b * scale, c = centre + c * scale, d = centre + d * scale;
		uint32_t ia = (uint32_t)a, ib = (uint32_t)b, ic = (uint32_t)c, id = (uint32_t)d;
		out[i] = (uint16_t)ia;
		out[i + 1] = (uint16_t)ib;
		out[i + 2] = (uint16_t)ic;
		out[i + 3] = (uint16_t)id;
	}
}

}

void warp_init()
{
	using namespace warp;
	/* 1.11 goes from one sample to the next along a half cosine. */
	for (int i = 0; i < WEIGHTS; i++) {
		float s = half_sine((float)i * (0.5f / WEIGHTS));
		uint32_t second = (uint32_t)(fminf(s * s, 1.0f) * WEIGHT_ONE + 0.5f);
		ram.weights[i] = second << 16 | ((uint32_t)WEIGHT_ONE - second);
	}
	for (int i = 0; i < WINDOW_STEPS; i++) {
		uint32_t phase = (uint32_t)(((float)i + 0.5f) * (CYCLE / WINDOW_STEPS));
		ram.window[0][i] = (int16_t)(window(WARP_SYNC_WINDOW, phase) * WINDOW_ONE);
		ram.window[1][i] = (int16_t)(window(WARP_SYNC_HALF, phase) * WINDOW_ONE);
	}
	for (int v = 0; v < VOICES; v++)
		ram.voice[v].noise = v + 1;
}

int warp_param_set(int part, int id, int16_t value)
{
	wavetable_chosen_by(part);
	if (id != SOUNDINT_WAVE1_WARP && id != SOUNDINT_WAVE2_WARP)
		return detune_param_set(part, id, value) || regen_param_set(part, id, value);
	int16_t mode = value >= 0 && value < WARP_MODES ? value : (int16_t)WARP_OFF;
	if (id == SOUNDINT_WAVE1_WARP)
		part_params[part].wave1_warp = mode;
	else
		part_params[part].wave2_warp = mode;
	return 1;
}

int warp_voice(int voice, uint16_t *out, float *extra_noise)
{
	if (!waves_aim(voice)) {
		for (int i = 0; i < warp::OUT; i++)
			out[i] = warp::SILENCE;
		*extra_noise = 0;
		return 1;
	}
	const VoiceState &vs = voice_state[voice];
	int part = vs.part;
	const PartParams &pp = part_params[part];
	bool transition = vs.render_path == MDualOsc::ENGINE_CLASSIC && pp.transition_enable == warp::TRANSITION_ON;
	int mode1 = pp.wave1_warp, mode2 = transition ? (int)WARP_OFF : pp.wave2_warp;
	if (mode1 == WARP_OFF && mode2 == WARP_OFF)
		return 0;
	MDualOsc *osc = &mdual_osc_voice[voice];
	if (vs.render_path == MDualOsc::ENGINE_MODERN)
		warp::render_modern(voice, part, osc, out, extra_noise, mode1, mode2);
	else if (transition)
		warp::render_transition(voice, part, osc, out, extra_noise, mode1);
	else if (vs.render_path == MDualOsc::ENGINE_CLASSIC)
		warp::render_classic(voice, part, osc, out, extra_noise, mode1, mode2);
	else
		return 0;
	return 1;
}
