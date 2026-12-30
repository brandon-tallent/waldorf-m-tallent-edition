/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdint.h>
#include "dual_osc.h"
#include "fastmath.h"
#include "label.h"
#include <math.h>
#include "filter.h"
#include "render_osc.h"

void render_wavetable_osc(MDualOsc *osc, uint16_t *out, const int16_t *wt, int smooth, float *extra_noise) LABEL(render_wavetable_osc);

// Per sample interpolation weights {a, b}, indexed by the top 8 bits of the fractional phase.
extern const float wt_interp_table[256][2];

// One glide step of an oscillator: the pitch ratio at the glide position, then the position moves
// on by glide_coef. 1/12 turns the pitch in semitones into octaves.
static inline void wt_glide_step(float &pos, float pitch, float start, float coef, float &cur)
{
	float p = pos;
	pos = coef + p;
	cur = start * fastpow2(p * pitch * (1.0f / 12.0f));
}

// Constants of the wavetable renderers.
static const int WT_BANDS = 7;

static const uint32_t WT_BAND_MAX_INC[WT_BANDS - 1] = {
	0x007aaaaa, 0x00f55555, 0x01eaaaaa, 0x03d55555, 0x07aaaaaa, 0x0f555555
};

static const uint32_t WT_STEP_MAX = 0x80000000;   // half the sample rate: 1.11 has no band above it and takes the first
static const int WT_FRAME_SHIFT = 10;
static const int WT_WAVES_PER_TABLE = 64;
static const int WT_SAMPLES = 16;
static const float WT_NOISE_GAIN = 0.33f;

// Output clamp, and the scale and centre of the unsigned halfword.
static const float WT_CLAMP = 0.9999f;

static const float WT_OUT_SCALE = 24575.25f;
static const float WT_OUT_CENTRE = 32767.0f;

// Resocomp output scale: 1 + mix * 0.333 * clamp(mod).
static const float WT_RESOCOMP_GAIN = 0.333f;

static inline int wt_select_band(uint32_t inc)
{
	int b = 0;
	while (b < WT_BANDS - 1 && inc > WT_BAND_MAX_INC[b])
		b++;
	return inc > WT_STEP_MAX ? 0 : b;
}

static inline void wt_block_start(MDualOsc *o)
{
	o->band_1 = wt_select_band(o->phase_inc_1);
	o->band_2 = wt_select_band(o->phase_inc_2);
	if (o->wave_pos_changed) {
		float p1 = o->wave_pos_1, p2 = o->wave_pos_2;
		o->wave_pos_changed = 0;
		uint16_t w1 = (uint32_t)p1, w2 = (uint32_t)p2;
		o->wave_idx_1 = w1;
		o->wave_idx_2 = w2;
		o->wave_frac_1 = p1 - (float)(int)w1;
		o->wave_frac_2 = p2 - (float)(int)w2;
	}
	o->wave_next_1 = ((uint16_t)o->wave_idx_1 + 1) & (WT_WAVES_PER_TABLE - 1);
	o->wave_next_2 = ((uint16_t)o->wave_idx_2 + 1) & (WT_WAVES_PER_TABLE - 1);
	if (o->glide_active_1 == 1) {
		if (o->glide_pos_1 >= 1.0f) {
			o->glide_active_1 = 0;
			o->glide_done_1 = 1;
			o->glide_cur_1 = o->glide_target_1;
		} else {
			wt_glide_step(o->glide_pos_1, o->glide_pitch_1, o->glide_start_1, o->glide_coef, o->glide_cur_1);
		}
	}
	if (o->glide_active_2 == 1) {
		if (o->glide_pos_2 >= 1.0f) {
			o->glide_active_2 = 0;
			o->glide_done_2 = 1;
			o->glide_cur_2 = o->glide_target_2;
		} else {
			wt_glide_step(o->glide_pos_2, o->glide_pitch_2, o->glide_start_2, o->glide_coef, o->glide_cur_2);
		}
	}
}
