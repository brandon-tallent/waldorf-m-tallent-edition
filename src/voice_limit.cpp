/* The voice limit of a sound, on the Voice Allocator page: parameter 196, which 1.11 stores with every sound and does
   not use. voices.cpp applies it. */
#include <string.h>
#include "screens.h"
#include "sound.h"

const char str_v_max[] = "V.MAX";

bool voice_limit_text(const int *param, int value, char *text)
{
	if (*param != SP_VOICE_LIMIT || value != 0)
		return false;
	memcpy(text, "All", sizeof "All");
	return true;
}

/* 1.11 has no scale for the parameter and left the bar of the last one. */
void voice_limit_bar_scale(BarWidget *bar)
{
	if (bar->param == SP_VOICE_LIMIT)
		bar->param = SP_ARP_PATTERN_IDX;	/* 0 to 15 too */
}
