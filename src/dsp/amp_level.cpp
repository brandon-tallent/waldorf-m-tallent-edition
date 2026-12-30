/* 1.11 gives the amplifiers a level every 3.2 ms, the last of eight. A steep curve is over in that time, so for a voice with an
   Attack Curve or a Decay Curve the samples get the level, on a straight line from one block to the next. The amplifier stays
   at the highest level of the eight blocks or above it, and closes slowly: what its circuit makes of a step is then small.
   Without a curve a voice is as in 1.11. */
#include <math.h>
#include "amp_level.h"
#include "part_params.h"
#include "ram.h"
#include "voice.h"

enum { VOICES = 8, BLOCKS = 8, BLOCK = 16, FRAME = VOICES, CENTRE = 0x7FFF, GAIN_BITS = 15, LINE_BITS = 24 };
static constexpr float CLOSING = 0.85f;		/* the least part of its level that an amplifier keeps: -1.4 dB in 3.2 ms */
static constexpr float CLOSED = 1.0f / 65536;
static constexpr float CODE_MAX = 65535;
static constexpr int ONE = 1 << LINE_BITS;

struct Levels {
	float block[BLOCKS + 1];	/* the louder side: before the first block and after each */
	float left, right, louder;	/* the last that were not 0 */
	float amplifier;
};
FEATURE_RAM static Levels levels[VOICES];
FEATURE_RAM static uint16_t output_offset;
FEATURE_RAM static uint8_t blocks;

void amp_level_begin(uint16_t offset)
{
	output_offset = offset;
	blocks = 0;
}

void amp_level_note()
{
	const int block = blocks;

	if (block > BLOCKS)
		return;
	blocks = block + 1;
	if (block == 0)
		return;
	for (int voice = 0; voice < VOICES; voice++) {
		Levels &l = levels[voice];
		const float left = voice_vca_gain_left[voice], right = voice_vca_gain_right[voice], louder = fmaxf(left, right);

		l.block[block] = fmaxf(louder, 0);
		if (louder > 0) {
			l.left = left;
			l.right = right;
			l.louder = louder;
		}
	}
}

/* 16 samples of a voice on a line between two levels. */
static void scale_line(uint16_t *sample, int from, int to)
{
	const int step = (to - from) / BLOCK;

	for (int i = 0; i < BLOCK; i++, sample += FRAME) {
		from += step;
		*sample = CENTRE + (((*sample - CENTRE) * (from >> (LINE_BITS - GAIN_BITS)) + (1 << (GAIN_BITS - 1))) >> GAIN_BITS);
	}
}

static void level_voice(Levels &l, int voice)
{
	const float most = CODE_MAX / fmaxf(voice_vca_scale[voice] * master_gain, 1);
	uint16_t *sample = reinterpret_cast<uint16_t *>(sai_tx_buffer) + output_offset + VOICES - 1 - voice;
	float amplifier = fminf(l.amplifier, most) * CLOSING;

	for (float &level : l.block) {
		level = fminf(level, most);
		amplifier = fmaxf(amplifier, level);
	}
	if (amplifier < CLOSED)
		amplifier = 0;
	l.amplifier = amplifier;

	const float part = amplifier > 0 ? ONE / amplifier : 0;
	int from = static_cast<int>(l.block[0] * part);

	for (int block = 1; block <= BLOCKS; block++, sample += BLOCK * FRAME) {
		const int to = static_cast<int>(l.block[block] * part);

		if (from != ONE || to != ONE)
			scale_line(sample, from, to);
		from = to;
	}
	if (l.louder > 0) {
		voice_vca_gain_left[voice] = l.left * (amplifier / l.louder);
		voice_vca_gain_right[voice] = l.right * (amplifier / l.louder);
	}
}

void amp_level_run()
{
	if (blocks != BLOCKS)		/* the test mode renders no voices */
		return;
	amp_level_note();
	for (int voice = 0; voice < VOICES; voice++) {
		Levels &l = levels[voice];
		const PartParams &pp = part_params[voice_state[voice].part];

		if ((pp.attack_curve | pp.decay_curve) == 0 || voice_state[voice].solo || master_volume == 0)
			l.amplifier = l.block[BLOCKS];
		else
			level_voice(l, voice);
		l.block[0] = l.block[BLOCKS];
	}
}
