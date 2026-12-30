/* The amplifier level of a voice with an envelope curve, sample by sample. */
#pragma once
#include "dsp_feature.h"

/* The main loop starts to render eight blocks, for this half of the output buffer. */
void amp_level_begin(uint16_t offset);
/* Before the voices of a block, and once after the last block: the levels of the block before. */
void amp_level_note();
/* After the eight blocks and before the converters of the amplifiers get their levels. */
void amp_level_run() LABEL(amp_level_run);
