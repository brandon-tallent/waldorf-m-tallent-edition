/* 1.11 gives the amplifiers a level every 3.2 ms, the last of eight. A steep curve is over in that time, so for a voice with an
   Attack Curve or a Decay Curve the samples carry what the amplifier leaves out. The amplifier follows the level as in 1.11,
   but closes slowly. The samples pass the filter before the amplifier, and nothing says when exactly an amplifier has its new
   level. So the samples never jump to make up for a step of it: they get the level against a straight line from one level of
   the amplifier to the next, and that is close to 1 in a slow stage. Without a curve a voice is as in 1.11. */
#include <math.h>
#include "amp_level.h"
#include "part_params.h"
#include "ram.h"
#include "voice.h"

enum { VOICES = 8, BLOCKS = 8, BLOCK = 16, FRAME = VOICES, CENTRE = 0x7FFF, SAMPLE_MAX = 0xFFFF, GAIN_BITS = 15, LINE_BITS = 24 };
static constexpr float CLOSING = 0.85f;		/* the least part of its level that an amplifier keeps: -1.4 dB in 3.2 ms */
static constexpr float CLOSED = 1.0f / 65536;
static constexpr float CODE_MAX = 65535;
static constexpr float GAIN_MOST = 1.25f;	/* a voice fills 3/4 of the range of the samples */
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

/* 16 samples of a voice on a line between two gains. */
static void scale_line(uint16_t *sample, int from, int to)
{
	const int step = (to - from) / BLOCK;

	for (int i = 0; i < BLOCK; i++, sample += FRAME) {
		from += step;
		const int scaled = CENTRE + (((*sample - CENTRE) * (from >> (LINE_BITS - GAIN_BITS)) + (1 << (GAIN_BITS - 1))) >> GAIN_BITS);

		*sample = scaled < 0 ? 0 : scaled > SAMPLE_MAX ? SAMPLE_MAX : scaled;
	}
}

static void level_voice(Levels &l, int voice)
{
	const float most = CODE_MAX / fmaxf(voice_vca_scale[voice] * master_gain, 1);
	uint16_t *sample = reinterpret_cast<uint16_t *>(sai_tx_buffer) + output_offset + VOICES - 1 - voice;
	float peak = 0;

	for (float &level : l.block) {
		level = fminf(level, most);
		peak = fmaxf(peak, level);
	}

	float before = fminf(l.amplifier, most), amplifier = fmaxf(l.block[BLOCKS], before * CLOSING);

	if (amplifier < CLOSED)
		amplifier = 0;
	/* A level that rises too fast for the line: the amplifier opens at once. */
	for (int block = 0; block <= BLOCKS; block++)
		if (l.block[block] > GAIN_MOST * (before + (amplifier - before) * block / BLOCKS)) {
			before = amplifier = fmaxf(peak, amplifier);
			break;
		}
	l.amplifier = amplifier;

	int from = 0;

	for (int block = 0; block <= BLOCKS; block++) {
		const float line = before + (amplifier - before) * block / BLOCKS;
		const int to = line > 0 ? static_cast<int>(l.block[block] / line * ONE) : 0;

		if (block > 0) {
			if (from != ONE || to != ONE)
				scale_line(sample, from, to);
			sample += BLOCK * FRAME;
		}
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
