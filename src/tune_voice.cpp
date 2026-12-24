/* The VCF Tune and VCA Scale pages of System. */
#include "tune_voice.h"
#include "dsp_link.h"

enum {
	DSP_VCA_SCALE_VOICE = 17,
	TUNING_PAGE_FIRST = 7,	/* VCF tune and VCA scale of DSP 0, then of DSP 1 */
	TUNING_PAGES = 4,
	VOICES = 8,
};

/* The DSP holds the voice of the marked row at a fixed tone. 1.11 selected it only when the mark moved, so a page opened
   with its first voice marked and silent. */
void settings_row_mark(ListPage *page)
{
	unsigned tuning = page->number - TUNING_PAGE_FIRST, row = page->selected_row;

	list_page_mark_row(page);
	if (tuning < TUNING_PAGES && row < VOICES)
		dsp_send_global_param(tuning & 1 ? DSP_VCA_SCALE_VOICE : DSP_VCF_TUNE_VOICE, row, tuning >> 1);
}
