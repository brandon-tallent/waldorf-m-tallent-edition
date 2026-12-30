/* The detune modulation on the OSC page: a source and an amount for each oscillator. features/dsp/detune_mod.cpp applies them. */
#include "detune_page.h"
#include "sound_edit_ui.h"
#include "ui_views.h"

using namespace k;

enum {
	DETUNE_SUBPAGE = 12,		/* 1.11 has twelve */
	SLOTS = 4,
	PAGE_GROUP = 33,		/* page byte: the group of the picture */
	SHARED_GROUP = 4,		/* both oscillators, no picture */
};

bool detune_param_name(int param, const char **name)
{
	static const char names[SLOTS][8] = {"O1DETS", "O1DETA", "O2DETS", "O2DETA"};

	if (!is_detune_mod(param))
		return false;
	*name = names[param - SP_OSC1_DETUNE_MOD_SOURCE];
	return true;
}

bool detune_page_set_subpage(SectionPage *page, unsigned subpage)
{
	at<uint32_t>(page, PAGE_SUBPAGE_COUNT) = DETUNE_SUBPAGE + 1;
	if (subpage != DETUNE_SUBPAGE)
		return false;
	page_set_title(page, "OSC1&2>Detune mod");
	for (int slot = 0; slot < SLOTS; slot++)
		page_bind_slot(page, slot, SP_OSC1_DETUNE_MOD_SOURCE + slot);
	at<uint8_t>(page, PAGE_GROUP) = SHARED_GROUP;
	at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
	page->update_graph();
	screen_queue_post_update();
	return true;
}
