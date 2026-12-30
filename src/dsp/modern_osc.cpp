/* The oscillators of the Modern engine, 16 samples of a voice. The samples are those of 1.11, whose loop takes
   more cycles: it does both oscillators in turn, with most values on the stack, and gets the weights through the FPU. Here an
   oscillator runs alone from one change of its wave to the next. */
#include <arm_acle.h>
#include <math.h>
#include "filter.h"
#include "random.h"
#include "render_wt.h"

namespace {

enum {
	WEIGHT_BITS = 8,		/* of the phase behind the sample number: the entry of wt_interp_table */
	WEIGHT_SIZE_SHIFT = 3,		/* an entry has two floats */
	WEIGHT_MASK = ((1 << WEIGHT_BITS) - 1) << WEIGHT_SIZE_SHIFT,
	FLOAT_ROUNDING = 0x80,		/* half of the last place of a float for a phase of 32 bits */
	STEEP = 1u << 31,		/* from this step on a phase can wrap and stay in its sample */
};

/* A shift by the register: 32 and more give 0, which C leaves open. */
inline uint32_t shifted(uint32_t x, uint32_t by)
{
	__asm__("lsr %0, %1, %2" : "=r"(x) : "r"(x), "r"(by));
	return x;
}

struct Osc {
	uint32_t phase, step;
	const WtBand *band;
	const int16_t *wave, *next;
	float mix;			/* of the next wave */
	int coarse;			/* RESOLUTION: bits cleared in a sample */
};

/* `count` samples of one wave, or of a mix of two. The fused steps are in the order of 1.11. */
template <bool SMOOTH, bool COARSE> inline void run(Osc &o, float *out, int count)
{
	const uint32_t shift = o.band->shift, mask = o.band->mask, step = o.step;
	const uint32_t weight_shift = shift - WEIGHT_BITS - WEIGHT_SIZE_SHIFT;
	const char *const weights = reinterpret_cast<const char *>(wt_interp_table);
	const int16_t *const a = o.wave, *const b = o.next;
	const int keep = -1 << o.coarse;
	const float mix = o.mix;
	uint32_t phase = o.phase;
	const auto tap = [keep](const int16_t *wave, uint32_t i) { return static_cast<float>(COARSE ? wave[i] & keep : wave[i]); };

#pragma GCC unroll 2
	for (float *const end = out + count; out != end; out++) {
		/* 1.11 takes the phase as a float, whose rounding can carry into the weight. */
		const uint32_t round = phase + shifted(FLOAT_ROUNDING, __clz(phase));
		const float *w = reinterpret_cast<const float *>(weights + (round >> weight_shift & WEIGHT_MASK));
		const uint32_t i = phase >> shift, j = (i + 1) & mask;
		float x = fmaf(tap(a, i), w[0], tap(a, j) * w[1]);

		phase += step;
		if (SMOOTH)
			x = fmaf(fmaf(tap(b, j), w[1], fmaf(tap(b, i), w[0], -x)), mix, x);
		*out = x;
	}
	o.phase = phase;
}

typedef void Run(Osc &o, float *out, int count);

template <bool SMOOTH, bool COARSE> __attribute__((noinline)) void run_far(Osc &o, float *out, int count)
{
	run<SMOOTH, COARSE>(o, out, count);
}

/* The samples up to and with the one after which the phase wraps, `count` at most; `wraps` tells which it was. */
inline int up_to_wrap(const Osc &o, int count, bool &wraps)
{
	if (o.step >= STEEP) {
		wraps = (o.phase + o.step) >> o.band->shift < o.phase >> o.band->shift;
		return 1;
	}
	const uint32_t n = o.step != 0 ? ~o.phase / o.step + 1 : WT_SAMPLES + 1;

	wraps = n <= static_cast<uint32_t>(count);
	return wraps ? n : count;
}

/* What one oscillator has in MDualOsc. */
struct Place {
	int &pending;
	const float &position;
	int16_t &wave, &next;
	float &mix, &amp;
	const float &level;
	int first_wave;
};

inline const int16_t *wave_at(const int16_t *waves, const Osc &o, const Place &p, unsigned wave)
{
	return waves + o.band->offset + ((wave + p.first_wave) << WT_FRAME_SHIFT);
}

/* The wave that the controls chose comes in where the phase wraps. */
inline void take_wave(Osc &o, const Place &p, const int16_t *waves, bool smooth)
{
	const float position = p.position;
	const uint16_t wave = static_cast<uint32_t>(position);

	p.pending = 0;
	p.amp = p.level;
	p.wave = wave;
	o.wave = wave_at(waves, o, p, wave);
	if (smooth) {
		const uint16_t next = (wave + 1) & (WT_WAVES_PER_TABLE - 1);

		p.next = next;
		o.next = wave_at(waves, o, p, next);
		o.mix = p.mix = position - static_cast<float>(static_cast<int>(wave));
	}
}

/* 16 samples. `sync` has a bit for each sample before which the phase starts again, and `wrapped` gets one for each after
   which it wrapped; it is null when nobody asks. */
void run_osc(Osc &o, const Place &p, const int16_t *waves, bool smooth, float *out, unsigned sync, unsigned *wrapped)
{
	static Run *const runs[2][2] = {{run_far<false, false>, run_far<false, true>}, {run_far<true, false>, run_far<true, true>}};
	Run *const go = runs[smooth][o.coarse != 0];

	o.wave = wave_at(waves, o, p, static_cast<uint16_t>(p.wave));
	o.next = wave_at(waves, o, p, static_cast<uint16_t>(p.next));
	o.mix = p.mix;
	for (int at = 0; at < WT_SAMPLES;) {
		int count = WT_SAMPLES - at;

		if (sync >> at & 1)
			o.phase = 0;
		if (sync >> at >> 1)
			count = __builtin_ctz(sync >> at >> 1) + 1;
		bool wraps = false;

		if (p.pending || wrapped != nullptr)
			count = up_to_wrap(o, count, wraps);
		go(o, out + at, count);
		at += count;
		if (wraps) {
			if (p.pending)
				take_wave(o, p, waves, smooth);
			if (wrapped != nullptr)
				*wrapped |= 1u << (at - 1);
		}
	}
}

/* The noise, the ring modulation and the levels. */
inline void mix_block(const MDualOsc *o, float *mix, const float *osc1, const float *osc2, float *extra_noise)
{
	static constexpr float NOISE_SCALE = 1.0f / 2147483648.0f, EXTRA_SCALE = 1.0f / 4294967296.0f;
	const float noise = o->mix_noise * WT_NOISE_GAIN * NOISE_SCALE;
	const float amp1 = o->amp_f1, amp2 = o->mix_osc2, ring = o->mix_ringmod + o->mix_ringmod;
	int32_t a = random_state_a, b = random_state_b;

#pragma GCC unroll 2
	for (int i = 0; i < WT_SAMPLES; i++) {
		const float n = a * noise, y = osc2[i];

		b ^= a;
		a += b;
		mix[i] = fmaf(osc1[i], fmaf(y, ring, amp1), fmaf(amp2, y, n));
	}
	*extra_noise = a * EXTRA_SCALE;
	b ^= a;
	random_state_a = a + b;
	random_state_b = b;
}

}

void render_wavetable_osc(MDualOsc *o, uint16_t *out, const int16_t *waves, int smooth, float *extra_noise)
{
	float osc1[WT_SAMPLES], osc2[WT_SAMPLES], mix[WT_SAMPLES];
	unsigned wraps = 0;

	wt_block_start(o);
	Osc one = {o->phase_1, o->phase_inc_1, &wt_band_table[o->band_1], nullptr, nullptr, 0, o->resolution_shift};
	Osc two = {o->phase_2, o->phase_inc_2, &wt_band_table[o->band_2], nullptr, nullptr, 0, o->resolution_shift};

	run_osc(one, {o->pending_wave_1_valid, o->wave_pos_1, o->wave_idx_1, o->wave_next_1, o->wave_frac_1, o->amp_f1, o->mix_osc1, 0},
		waves, smooth, osc1, 0, o->osc2_sync ? &wraps : nullptr);
	run_osc(two, {o->pending_wave_2_valid, o->wave_pos_2, o->wave_idx_2, o->wave_next_2, o->wave_frac_2, o->amp_f2, o->mix_osc2,
		      WT_WAVES_PER_TABLE},
		waves, smooth, osc2, wraps, nullptr);
	o->phase_1 = one.phase;
	o->phase_2 = two.phase;

	mix_block(o, mix, osc1, osc2, extra_noise);
	o->amp_f2 = o->mix_osc2;
	o->digivcf_mix = o->digivcf_extra * (1.0f / 128);
	float scale = WT_OUT_SCALE;

	if (o->digivcf_enable) {
		digivcf_block(o, mix, osc2, waves);
		if (o->digivcf_type == DIGIVCF_RESOCOMP)
			scale *= fmaf(o->digivcf_mix * WT_RESOCOMP_GAIN, fminf(fmaxf(o->digivcf_mod, 0.0f), 1.0f), 1.0f);
	}
#pragma GCC unroll 4
	for (int i = 0; i < WT_SAMPLES; i++)
		out[i] = static_cast<uint32_t>(fmaf(fminf(fmaxf(mix[i], -WT_CLAMP), WT_CLAMP), scale, WT_OUT_CENTRE));
}
