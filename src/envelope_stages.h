/* The stages of an envelope of a sound, as the DSP runs them. */
#pragma once
#include <stdint.h>

enum { LEVEL_BITS = 15, LEVEL_ONE = 1 << LEVEL_BITS };

/* From the level where the last stage ended to another one. */
struct Stage {
	int to;
	int halvings;		/* 0: a straight line. Otherwise how often the distance to the aim halves, times 4096; the aim is
				   level 1 for a rise and 0 for a fall */
	int bend;		/* not 0: the curve of dsp/regen.cpp for what is left of the way, 128 for k = 6 */
	int skipped;		/* the part of that curve that lies before the stage, times 32768 */
	uint32_t weight;	/* the root of 64 times its ticks, 2500 a second */
};

struct Stages {
	enum { MOST = 9 };
	Stage stage[MOST];
	int count, level;	/* the level at the end */
	uint32_t weight;	/* of all */

	void add(int to, uint32_t ticks, int halvings = 0, int bend = 0, int skipped = 0);
};

struct Envelope {
	Stages stages, loop;	/* loop: runs while the key is held, if it has stages */
	int held;		/* the stage that lasts as long as the key; its weight is 0 */
};

/* kind: GRAPH_AMP_ENV to GRAPH_FREE_ENV. */
void envelope_read(const int16_t *params, int kind, Envelope &e);
/* What the curves do: a rise and a fall of the same width, the same for every sound. */
void curves_read(const int16_t *params, Stages &s);
/* The level after a part of a stage. */
int stage_level(int from, const Stage &stage, int part, int whole);
