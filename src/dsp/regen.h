/* Regen envelopes: the Attack Curve and the Decay Curve of a sound. */
#pragma once
#include "dsp_feature.h"
#include "adsr.h"
#include "envelopes.h"

/* Takes the two integer parameters, which 1.11 ignores; 0 for any other. */
int regen_param_set(int part, int id, int16_t value);
/* Before the eight voices of a block: gives their envelopes the levels and steps that 1.11 then takes. One pass over all voices:
   a call in the loop of each voice cost 4 % of a DSP with the curves at 0, for the code left the cache between two voices. */
void regen_run() LABEL(regen_run);
