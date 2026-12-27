/* The sound view: events 1.11 has no answer to, and the ones it gets wrong. */
#include <stdlib.h>
#include "screens.h"
#include "event_ring.h"
#include "midi.h"
#include "system.h"
#include "ui_views.h"

using namespace k;

/* Shift + page encoder: one subpage a detent, also for a quick one, which the panel multiplies by 4 or 8. Past the
   first or last subpage of a section it moves to the last or first subpage of the section before or after it (ARP to
   VCA, no wrap). False on a page that is no section. */
static bool shift_page_step(void *view, int step)
{
	void *page = at<void *>(view, SV_CHILD_PAGE);
	int section = at<int>(view, SV_PAGE_NUMBER);
	int target = page ? at<int>(page, PAGE_SUBPAGE) + step : 0;

	if (!page || section > SV_PAGE_VCA)
		return false;
	if (target >= 0 && target < at<int>(page, PAGE_SUBPAGE_COUNT)) {
		static_cast<SectionPage *>(page)->set_subpage(target);
		return true;
	}
	if (section == (step < 0 ? SV_PAGE_ARP : SV_PAGE_VCA))
		return true;
	sound_view_select_page(view, step < 0 ? section - 1 : section + 1);
	page = at<void *>(view, SV_CHILD_PAGE);
	static_cast<SectionPage *>(page)->set_subpage(step < 0 ? at<int>(page, PAGE_SUBPAGE_COUNT) - 1 : 0);
	return true;
}

bool encoder_waits(unsigned code)
{
	const EventQueue &ring = system_event_ring;

	for (int i = 0; i < ring.count; i++) {
		const SystemEvent &event = ring.buffer[(ring.read + i) % ring.capacity];

		if (event.type == UI_EVT_ENCODER && event.code == code)
			return true;
	}
	return false;
}

bool sound_view_event(SoundView *view, int code, int value, int type)
{
	if (type == UI_EVT_ENCODER && code == ENC_PAGE && part_state[SEL_SHIFT_HELD])
		return shift_page_step(view, value < 0 ? -1 : 1);
	/* One sound or arrangement a detent. The panel multiplies quick detents by 4 or 8, and 1.11 ignored
	   those, so a quick turn lost them. Only the last sound of a turn loads. */
	if (type == UI_EVT_ENCODER && code == BTN_RECALL) {
		bool instant = ss_instant_load, more = instant && encoder_waits(code);

		if (abs(value) > 1 || more) {
			ss_instant_load = instant && !more;
			view->SoundView::handle_event(code, value > 0 ? 1 : -1, type);
			ss_instant_load = instant;
			return true;
		}
	}
	/* A pot moved without changing its parameter: the readout, without a controller message. */
	if (type == UI_EVT_KNOB_HELD) {
		view->SoundView::handle_event(code, value, UI_EVT_KNOB);
		return true;
	}
	/* The page on screen follows a change from MIDI. */
	if (type == UI_EVT_PARAM_CHANGED) {
		at<View *>(view, SV_CHILD_PAGE)->param_changed(code);
		screen_queue_post_update();
		return true;
	}
	return false;
}

/* 1.11 drew the row only for the Sound encoder and the bank buttons. After a Store, the System page or a program change
   it still named another sound than Recall loaded. */
void sound_view_recall_row(void *view)
{
	char *name = &at<char>(view, SV_RECALL_NAME);

	name[0] = 0;
	sound_slot_read(at<SoundIo *>(view, SV_SOUND_IO), at<int16_t>(view, SV_BANK), at<int16_t>(view, SV_SOUND), name);
	sound_view_recall_draw(view);
}

/* part_assign_sound stores the slot it loads as the link, so the link goes back. */
void part_assign_linked(void *view, int bank, int link, int part)
{
	part_assign_sound(view, bank, link - 1, part);
	part_set_field(&part_records[part], MP_SOUND, link);
}
