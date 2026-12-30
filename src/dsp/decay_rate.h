/* The decay stages of the envelopes. */
#pragma once
#include "adsr.h"
#include "envelopes.h"

void adsr_set_decay(ADSR *env) LABEL(adsr_set_decay);
void hadsr_set_decay(HADSR *env) LABEL(hadsr_set_decay);
