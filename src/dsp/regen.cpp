/* Regen envelopes, with the law of the Microwave XT Tallent Edition: a stage moves at the rate of its time multiplied by
   e^(k x), x being what is left of its way, and k comes from the curve. The rate is scaled so that the time of a stage does
   not depend on the curve. From where a stage is, the law gives the next tick in closed form, so a time, a sustain level or a
   curve can change while it runs. With a curve at 0 the code of 1.11 runs. */
#include <math.h>
#include "amp_level.h"
#include "regen.h"
#include "fastmath.h"
#include "part_params.h"
#include "voice.h"

enum { CURVE_BIAS = 64, BEND_STOCK = 64, BEND_MOST = 192, STEEP_END = 64, VOICES = 8, SEGMENT_ENVELOPES = 2 };
static constexpr float LOG2_E = 1.44269504f;
static constexpr float OCTAVES_PER_BEND = 6.0f / 128 * LOG2_E;	/* k is 6 at a bend of 128 */
/* The length of a stage in time constants of 1.11: its attack ends at 0.99, and its decay is at -35 dB after 4. */
static constexpr float ATTACK_LENGTH = 4.60517f, FALL_LENGTH = 4.0f;
static constexpr float SMALL = 1.0f / 16;

int regen_param_set(int part, int id, int16_t value)
{
	PartParams &pp = part_params[part];

	switch (id) {
	case SOUNDINT_ATTACK_CURVE:
		pp.attack_curve = value - CURVE_BIAS;
		return 1;
	case SOUNDINT_DECAY_CURVE:
		pp.decay_curve = value - CURVE_BIAS;
		return 1;
	}
	return 0;
}

/* log2(1 + x), exact for a small x too. */
static float log2_1p(float x)
{
	return fabsf(x) < SMALL ? x * (1.0f - x * (0.5f - x * (1.0f / 3))) * LOG2_E : fastlog2(1.0f + x);
}

/* What the law needs of each bend. */
struct Bend {
	float octaves, factor, inverse;		/* k as octaves, 1 - e^-k and 1 / octaves */
};
struct Bends {
	Bend bend[2 * BEND_MOST + 1];

	constexpr Bends()
		: bend{}
	{
		for (int i = -BEND_MOST; i <= BEND_MOST; i++)
			if (i != 0) {
				const double octaves = i * OCTAVES_PER_BEND;

				bend[i + BEND_MOST] = {static_cast<float>(octaves), static_cast<float>(1 - __builtin_exp2(-octaves)),
						       static_cast<float>(1 / octaves)};
			}
	}
};
static constexpr Bends bends;

/* How far a stage goes on with a part of its time when `left` of its way, 0 to 1, is left. `left` or more: it ends. */
static ITCM_CODE float step_of(float left, int bend, float part)
{
	if (bend == 0)
		return part;
	const Bend &b = bends.bend[bend + BEND_MOST];
	const float x = part * fastpow2(b.octaves * left) * b.factor;

	return x > -1.0f ? log2_1p(x) * b.inverse : 1.0f;
}

/* The stages of 1.11 are exponential. Theirs is a bend of 64: a curve leads from there to 127 at +63 as on the XT and on to
   191 at +127, to a straight line at -32 and to -128 at -64. An attack takes the curve with the other sign, down to -191. */
static int bend_of_fall(int curve)
{
	if (curve > 0)
		return BEND_STOCK + curve;
	const int bend = BEND_STOCK + 2 * curve;

	return curve < -STEEP_END ? curve - STEEP_END : bend < 0 ? 2 * bend : bend;
}

/* A segment is straight in 1.11. At the ends it has the bend of a stage. */
static int bend_of_segment(int curve)
{
	return curve > STEEP_END ? curve + STEEP_END : curve < -STEEP_END ? curve - STEEP_END : 2 * curve;
}

/* A factor of the last tick and its logarithm: most times stay as they are. */
struct Factor {
	float factor, log;
};
FEATURE_RAM static Factor amp_factor[VOICES], filter_factor[VOICES];

/* The part of a stage that a tick takes, for the factor by which 1.11 multiplies the distance. */
static inline float part_of(float factor, float length, Factor &last)
{
	if (factor <= 0)
		return 1.0f;
	if (last.factor != factor)
		last = {factor, log2_1p(factor - 1.0f)};
	return -last.log * (1.0f / LOG2_E) / length;
}

/* The value as a float holds it: fast math would take the rounding of a sum for 0. */
static inline float rounded(float x)
{
	__asm__("" : "+t"(x));
	return x;
}

/* What the last tick was too small to add to a level. */
FEATURE_RAM static float amp_rest[VOICES], filter_rest[VOICES];

/* The fields of the two classes that have other names. */
struct AmpFields {
	static float &missing(ADSR &env) { return env.remain; }
	static float &missing_factor(ADSR &env) { return env.coef_attack; }
	static float &decay_factor(ADSR &env) { return env.coef_decay; }
	static float &release_factor(ADSR &env) { return env.coef_release; }
	static float &end(ADSR &env) { return env.switch_level; }
};
struct FilterFields {
	static float &missing(HADSR &env) { return env.complement; }
	static float &missing_factor(HADSR &env) { return env.rate; }
	static float &decay_factor(HADSR &env) { return env.decay_coef; }
	static float &release_factor(HADSR &env) { return env.release_coef; }
	static float &end(HADSR &env) { return env.threshold; }
};

/* 1.11 multiplies the level, or in an attack what is missing, by a factor, and ends the stage at a level. The level here is
   the one after the tick already, and the factor is 1. voice_control_update sets the factors again after each tick. */
template <class Fields, class Env> static inline __attribute__((always_inline)) void stage_tick(Env &env, const PartParams &pp, float &rest, Factor &last)
{
	const int state = env.state;

	if (state == Env::STAGE_ATTACK) {
		if (pp.attack_curve == 0)
			return;
		/* An attack is a fall of what is missing, so that + is the exponential side of both. */
		const float left = 1.0f - env.out;
		const float step = step_of(left, bend_of_fall(-pp.attack_curve), part_of(env.attack_set, ATTACK_LENGTH, last));
		const float missing = step >= left ? 0.0f : rounded(1.0f - (env.out + (step + rest))), to = rounded(1.0f - missing);

		rest = step >= left ? 0.0f : rest + step - rounded(to - env.out);
		Fields::missing(env) = missing;
		Fields::missing_factor(env) = 1.0f;
		Fields::end(env) = 1.0f;
	} else if (state == Env::STAGE_DECAY || state == Env::STAGE_RELEASE) {
		const bool release = state == Env::STAGE_RELEASE;
		const float floor = release ? 0.0f : env.sustain, range = 1.0f - floor, way = env.out - floor;

		if (pp.decay_curve == 0 || way <= 0)
			return;
		const float left = way / range;
		const float step = step_of(left, bend_of_fall(pp.decay_curve), part_of(release ? env.release_set : env.decay_set, FALL_LENGTH, last));
		const float down = step * range + rest, to = step >= left ? floor : rounded(env.out - down);

		rest = step >= left ? 0.0f : down - rounded(env.out - to);
		env.out = to;
		(release ? Fields::release_factor(env) : Fields::decay_factor(env)) = 1.0f;
	}
}

/* ---- the Wave and the Free envelope ---- */

/* The segment that runs. 1.11 keeps no start of it: another number, or a level that this did not leave, is a new one. */
struct Segment {
	float start, level, rest;
	int number;
};
FEATURE_RAM static Segment segments[SEGMENT_ENVELOPES][VOICES];

/* 1.11 adds `slope` to the level, starts the next segment when the level passes the target, and sets `slope` to the rate of
   the segment again after each tick. */
template <class Env> static void segment_tick(Env &env, Segment &s, const PartParams &pp)
{
	const int number = env.stage;

	if (number >= static_cast<int>(env.stage_count))
		return;
	if (number != s.number || env.level != s.level)
		s = {env.level, env.level, 0, number};

	const float range = env.target - s.start, way = env.target - env.level;
	const int curve = range < 0 ? pp.decay_curve : -pp.attack_curve;

	if (curve != 0 && way * range > 0) {
		const float left = fminf(way / range, 1.0f);
		const float step = step_of(left, bend_of_segment(curve), fabsf(env.slope / range));

		if (step >= left) {
			env.slope = 2 * way;	/* past the target */
			s.rest = 0;
		} else {
			env.slope = step * range + s.rest;
			s.rest = env.slope - rounded(rounded(env.level + env.slope) - env.level);
		}
	}
	s.level = rounded(env.level + env.slope);
}

void regen_run()
{
	amp_level_note();
	for (int voice = 0; voice < VOICES; voice++) {
		const PartParams &pp = part_params[voice_state[voice].part];

		if ((pp.attack_curve | pp.decay_curve) == 0)
			continue;
		stage_tick<AmpFields>(adsr_voice[voice], pp, amp_rest[voice], amp_factor[voice]);
		stage_tick<FilterFields>(hadsr_voice[voice], pp, filter_rest[voice], filter_factor[voice]);
		segment_tick(mtimelevel8_voice[voice], segments[0][voice], pp);
		segment_tick(mtimelevel4_voice[voice], segments[1][voice], pp);
	}
}
