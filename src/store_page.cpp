/* The Store page: the slot encoder, and what the page shows once the sound or the arrangement is stored. */
#include "store_page.h"
#include "event_ring.h"
#include "host_constants.h"
#include "screens.h"
#include "selection_log.h"

using namespace k;

enum {
	SLOTS = 128,		/* in a bank of sounds, and of arrangements */
	SHIFT_STEP = 16,
	/* From the Store page to the number of the arrangement in the sound view; the App task holds both. */
	VIEW_ARRANGEMENT = 0x18 + 0x160 - 0x440,
};

const char str_store_sound[] = "Store sound to:";
const char str_store_arrangement[] = "Store arrangement to:";
const char str_replace_sound[] = "Replace another sound?";
const char str_replace_arrangement[] = "Replace another arrangement?";

/* One slot a detent. The panel multiplies quick detents by 4 or 8, and 1.11 ignored those, so a quick turn lost them.
   Only the last slot of a turn is read from the flash. */
bool store_page_event(StorePage *page, int code, int value, int type)
{
	if (type != UI_EVT_ENCODER || code != BTN_RECALL || value == 0)
		return false;

	int16_t &slot = part_state[SEL_MULTI_ACTIVE] ? page->arrangement : page->sound;
	int step = part_state[SEL_SHIFT_HELD] ? SHIFT_STEP : 1;
	int next = slot + (value > 0 ? step : -step);

	slot = next < 0 ? SLOTS - 1 : next % SLOTS;
	page->elsewhere = page->bank != page->from_bank || page->sound != page->from_sound ||
			  page->arrangement != page->from_arrangement;
	if (!encoder_waits(code))
		store_page_show_slot(page);
	return true;
}

/* What was stored now belongs to its new slot. 1.11 went on asking about another slot, and kept the old number of an
   arrangement: the next Store offered the slot of the original. */
void store_page_stored(StorePage *page, int result)
{
	if (result < 0)
		return;
	page->from_bank = page->bank;
	page->from_sound = page->sound;
	page->from_arrangement = page->arrangement;
	page->elsewhere = 0;
	if (part_state[SEL_MULTI_ACTIVE]) {
		part_state[PS_MULTI] = page->arrangement;
		at<int16_t>(page, VIEW_ARRANGEMENT) = page->arrangement;
	}
	selection_log_later();
	store_page_show_slot(page);
}
