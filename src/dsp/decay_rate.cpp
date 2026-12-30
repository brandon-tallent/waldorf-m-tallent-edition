/* The decay stages of the ADSR and the HADSR. 1.11 sets them again in each voice and block, with a library for doubles; here
   the FPU does it, with the same result. */
#include "adsr.h"
#include "envelopes.h"
#include "decay_rate.h"

void adsr_set_decay(ADSR *env)
{
	const float sustain = env->sustain, factor = env->decay_set;

	env->switch_level = sustain;
	env->coef_decay = factor;
	env->coef_attack = fall_rate(sustain, factor);
}

void hadsr_set_decay(HADSR *env)
{
	const float sustain = env->sustain, factor = env->decay_set;

	env->threshold = sustain;
	env->decay_coef = factor;
	env->rate = fall_rate(sustain, factor);
}
