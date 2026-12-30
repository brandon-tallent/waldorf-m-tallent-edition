/* The modulation of the detune of each oscillator: sound parameters 192 to 195. */
#pragma once
#include "sound.h"
#include "ui.h"

inline bool is_detune_mod(int param)
{
	return param >= SP_OSC1_DETUNE_MOD_SOURCE && param <= SP_OSC2_DETUNE_MOD_AMOUNT;
}
bool detune_param_name(int param, const char **name);
/* The last sub-page of the OSC page, behind those of 1.11; true when it is done. */
bool detune_page_set_subpage(SectionPage *page, unsigned subpage) LABEL(detune_page_set_subpage);
