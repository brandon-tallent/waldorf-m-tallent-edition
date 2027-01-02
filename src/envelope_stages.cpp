/* The times and curves of the envelopes. The DSP moves them 2500 times a second. An attack, a decay or a release takes a fixed
   part of the distance that is left with each tick; the segments of the Wave and the Free envelope are straight lines. */
#include "effect_slot.h"
#include "envelope_stages.h"
#include "host_constants.h"
#include "sound.h"

enum {
	STEP_BITS = 8, STEPS = 16,	/* a halving counts 4096: 16 steps of 256 */
	HALVING_BITS = 12,
	ATTACK_HALVINGS = 27213,	/* to 1/100 from the top, where the DSP ends an attack */
	SILENCE_HALVINGS = 40820,	/* to -60 dB, where the picture ends a decay to 0 */
	AMP_RELEASE_HALVINGS = 81640,	/* from level 1 to 1/1000000, where the DSP ends a release */
	FILTER_RELEASE_HALVINGS = 68033,	/* to 1/100000 */
	FULL_VALUE = 127,		/* as a sustain it is level 1 */
	VALUE_SHIFT = LEVEL_BITS - 7,
	FAST = 1,			/* Envelope Range: 0 is Slow, 2 is Normal */
	WAVE_POINTS = 8, FREE_POINTS = 4, FREE_HELD = 3,
};

/* 1 halved, by 1/4096 of a halving. */
static int halved(uint32_t halvings)
{
	static const uint16_t steps[STEPS + 1] = {32768, 31379, 30048, 28774, 27554, 26386, 25268, 24197, 23170,
						  22188, 21247, 20347, 19484, 18658, 17867, 17109, 16384};
	const uint16_t *step = &steps[halvings >> STEP_BITS & (STEPS - 1)];
	int part = halvings & ((1 << STEP_BITS) - 1);

	return (step[0] - ((step[0] - step[1]) * part >> STEP_BITS)) >> (halvings >> HALVING_BITS);
}

/* How often 1 halves down to a level. */
static int halvings_to(int level)
{
	int halvings = 0;

	for (int bit = 1 << 14; bit != 0; bit >>= 1)
		if (halved(halvings + bit) >= level)
			halvings += bit;
	return halvings;
}

/* ---- an envelope with a curve ---- */

enum {
	OCTAVES_PER_BEND = 277,		/* 6 / 128 / ln 2, times 4096 */
	FALL_HALVINGS = 23638,		/* dsp/regen.cpp ends a fall after four time constants, an attack where 1.11 does */
	BEND_STOCK = 64,
	STEEP_END = 64,
};

/* 2^(octaves / 4096), times 32768. */
static uint32_t power(int octaves)
{
	int whole = (octaves + (1 << HALVING_BITS) - 1) >> HALVING_BITS;

	return static_cast<uint32_t>(halved((whole << HALVING_BITS) - octaves)) << whole;
}

/* What is left of the way after a part of the time, both times 32768. */
static int way_left(int bend, int part)
{
	if (bend == 0)
		return LEVEL_ONE - part;
	if (bend < 0)
		return LEVEL_ONE - way_left(-bend, LEVEL_ONE - part);

	const int octaves = bend * OCTAVES_PER_BEND;
	uint32_t sum = LEVEL_ONE + (static_cast<uint64_t>(power(octaves) - LEVEL_ONE) * part >> LEVEL_BITS);
	int passed = 1 << HALVING_BITS;

	for (; sum >= 2 * LEVEL_ONE; sum >>= 1)
		passed += 1 << HALVING_BITS;
	passed -= halvings_to(sum >> 1);
	const int left = LEVEL_ONE - (static_cast<uint32_t>(passed) << LEVEL_BITS) / octaves;

	return left > 0 ? left : 0;
}

/* The part of the time after which that much is left. */
static int part_at(int bend, int left)
{
	int part = 0;

	for (int bit = LEVEL_ONE >> 1; bit != 0; bit >>= 1)
		if (way_left(bend, part + bit) >= left)
			part += bit;
	return part;
}

static int bend_of_fall(int curve)
{
	if (curve > 0)
		return BEND_STOCK + curve;
	const int bend = BEND_STOCK + 2 * curve;

	return curve < -STEEP_END ? curve - STEEP_END : bend < 0 ? 2 * bend : bend;
}

static int bend_of_segment(int curve)
{
	return curve > STEEP_END ? curve + STEEP_END : curve < -STEEP_END ? curve - STEEP_END : 2 * curve;
}

/* Normal has the times of the Microwave: the part of the distance that a tick takes, in 2^-24, at some values. Between them
   it goes along a straight line. */
struct Rate {
	uint8_t value;
	uint16_t rate;		/* 12 digits and the zeros behind them */

	constexpr Rate(int value, uint32_t rate, int zeros = 0)
		: value(value), rate(0)
	{
		while (rate >> zeros >= 1 << 12)
			zeros++;
		this->rate = rate >> zeros << 4 | zeros;
	}
	uint32_t get() const { return rate >> 4 << (rate & 15); }
} __attribute__((packed));

static constexpr Rate normal_attack[] = {
	{0, 15033563}, {1, 8177044}, {2, 1659880}, {3, 1084945}, {8, 434822}, {11, 326174}, {16, 159700}, {24, 74255},
	{35, 40798}, {42, 21189}, {50, 10988}, {58, 6358}, {68, 4680}, {76, 2432}, {127, 2161}};
static constexpr Rate normal_decay[] = {
	{0, 10594864}, {1, 2715487}, {2, 1948848}, {3, 1475290}, {5, 336937}, {16, 122422}, {25, 60632}, {33, 30433},
	{38, 23756}, {45, 16888}, {46, 15743}, {47, 13454}, {55, 7129}, {61, 5303}, {66, 3338}, {74, 2079}, {82, 1274},
	{86, 1073}, {87, 922}, {93, 663}, {106, 251}, {127, 11}};

/* The ticks for a halving, times 256. */
static uint32_t half_life(int range, int value, bool attack)
{
	enum { FEWEST_STEPS = 9457862 };	/* the last value of Slow stands apart */

	if (range > FAST) {
		const Rate *r = attack ? normal_attack : normal_decay;

		while (r[1].value < value)
			r++;
		return 2977044471u / (r->get() - (r->get() - r[1].get()) * (value - r->value) / (r[1].value - r->value)) - 89;
	}
	/* The ticks down to 0.011: with Fast the seconds are value / 128, and 1 ms. */
	uint32_t ticks = range == FAST ? (2500 * value + 320) >> 7 : value == FULL_VALUE ? FEWEST_STEPS : 256 * value * (value + 1) + 128;

	return ticks * 315 >> 3;
}

/* The product of the ticks for a halving, or for a whole level, and their number, which counts 4096 for 1. */
static uint32_t ticks_for(uint32_t ticks, uint32_t number)
{
	return 1 + (static_cast<uint64_t>(ticks) * number >> (8 + HALVING_BITS));
}

/* A segment moves at the speed of its time, so it lasts as long as its way. */
static void add_segment(Stages &s, const int16_t *params, const int16_t *time_and_level)
{
	int time = time_and_level[0], to = time_and_level[1] << VALUE_SHIFT, way = to - s.level;
	uint32_t whole;		/* the ticks for the way from 0 to 1, times 256 */

	if (time < 9)
		whole = 12851 >> (8 - time);
	else if (time < 95)
		whole = (time + 7) * (time + 7) * (time + 7) * 1569 >> 8;
	else
		whole = 832660000 / (time < FULL_VALUE ? 4 * (FULL_VALUE - time) : 1);
	s.add(to, ticks_for(whole, (way < 0 ? -way : way) >> (LEVEL_BITS - HALVING_BITS)), 0,
	      bend_of_segment(way < 0 ? params[SP_DECAY_CURVE] : -params[SP_ATTACK_CURVE]));
}

void Stages::add(int to, uint32_t ticks, int halvings, int bend, int skipped)
{
	Stage &s = stage[count++];
	uint32_t root = 0;

	for (uint32_t bit = 1 << 15; bit != 0; bit >>= 1)
		if ((root + bit) * (root + bit) <= ticks * 64)
			root += bit;
	s = {to, halvings, bend, skipped, root};
	level = to;
	weight += root;
}

static void read_adsr(const int16_t *params, bool filter, Envelope &e)
{
	const int16_t *p = &params[filter ? SP_FENV_ATTACK : SP_AENV_ATTACK];
	Stages &s = e.stages;
	int sustain = p[2] == FULL_VALUE ? LEVEL_ONE : p[2] << VALUE_SHIFT;
	int fall = halvings_to(sustain != 0 ? sustain : 1 << VALUE_SHIFT);
	auto curve = [&](int value, int to, int halvings) {
		s.add(to, ticks_for(half_life(params[SP_ENV_TIMERESOLUTION], value, s.level < to), halvings), halvings);
	};
	auto bent = [&](int value, int to, int curve, int skipped) {
		const uint32_t halvings = s.level < to ? static_cast<uint32_t>(ATTACK_HALVINGS) : FALL_HALVINGS * (LEVEL_ONE - skipped) >> LEVEL_BITS;

		s.add(to, ticks_for(half_life(params[SP_ENV_TIMERESOLUTION], value, s.level < to), halvings), 0,
		      bend_of_fall(s.level < to ? -curve : curve), skipped);
	};
	const int attack_curve = params[SP_ATTACK_CURVE], decay_curve = params[SP_DECAY_CURVE];

	if (filter)
		s.add(0, 2 + (p[-1] * p[-1] * p[-1] * 1181u >> 16));
	if (attack_curve != 0)
		bent(p[0], LEVEL_ONE, attack_curve, 0);
	else
		curve(p[0], LEVEL_ONE, ATTACK_HALVINGS);
	if (decay_curve != 0 && sustain != LEVEL_ONE)
		bent(p[1], sustain, decay_curve, 0);
	else
		curve(p[1], sustain, sustain != 0 ? fall : SILENCE_HALVINGS);
	e.held = s.count;
	s.add(sustain, 0);
	if (decay_curve != 0)
		bent(p[3], 0, decay_curve, part_at(bend_of_fall(decay_curve), sustain));
	else
		curve(p[3], 0, (filter ? FILTER_RELEASE_HALVINGS : AMP_RELEASE_HALVINGS) - fall);
}

static void read_segments(const int16_t *params, const int16_t *p, int points, Envelope &e, int loop)
{
	for (int i = 0; i < points; i++) {
		add_segment(e.stages, params, &p[2 * i]);
		if (i + 1 != e.held)
			continue;
		e.stages.add(e.stages.level, 0);
		e.loop.level = e.stages.level;
		for (int n = loop; n <= i; n++)
			add_segment(e.loop, params, &p[2 * n]);
	}
}

void envelope_read(const int16_t *params, int kind, Envelope &e)
{
	enum { NO_LOOP = Stages::MOST };

	e = {};
	if (kind == k::GRAPH_WAVE_ENV) {
		int off = params[SP_WENV_KEYOFF_POINT], loop = params[SP_WENV_LOOP_BEGIN];

		e.held = off + 1;
		read_segments(params, &params[SP_WENV_P1_TIME], WAVE_POINTS, e, params[SP_WENV_LOOP_MODE] && loop != off ? loop : NO_LOOP);
	} else if (kind == k::GRAPH_FREE_ENV) {
		e.held = FREE_HELD;
		read_segments(params, &params[SP_FREEENV_TIME1], FREE_POINTS, e, params[SP_FREEENV_LOOP] ? 0 : NO_LOOP);
	} else {
		read_adsr(params, kind == k::GRAPH_FILTER_ENV, e);
	}
}

void curves_read(const int16_t *params, Stages &s)
{
	const int attack = params[SP_ATTACK_CURVE], decay = params[SP_DECAY_CURVE];

	s.add(LEVEL_ONE, 1, ATTACK_HALVINGS, attack != 0 ? bend_of_fall(-attack) : 0);
	s.add(0, 1, SILENCE_HALVINGS, decay != 0 ? bend_of_fall(decay) : 0);
}

int stage_level(int from, const Stage &s, int part, int whole)
{
	if (part >= whole)
		return s.to;
	if (s.bend != 0) {
		/* A release starts within a curve that comes from level 1. */
		const int top = s.skipped != 0 ? static_cast<int>(LEVEL_ONE) : from;
		const int left = way_left(s.bend, s.skipped + (LEVEL_ONE - s.skipped) * part / whole);

		return s.to + ((top - s.to) * left >> LEVEL_BITS);
	}
	if (s.halvings == 0)
		return from + (s.to - from) * part / whole;
	int left = halved(s.halvings * part / whole);

	return from < s.to ? LEVEL_ONE - left : from * left >> LEVEL_BITS;
}
