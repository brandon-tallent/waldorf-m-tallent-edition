/* The modulation of the detune of each oscillator. */
#pragma once
#include "dsp_feature.h"

/* Takes the integer parameters of the detune modulation, which 1.11 ignores; 0 for any other. */
int detune_param_set(int part, int id, int16_t value);
/* After voice_control_update has set the frequency factors of the oscillators from Detune, before their pitch is set. */
void detune_mod(int voice) LABEL(detune_mod);
