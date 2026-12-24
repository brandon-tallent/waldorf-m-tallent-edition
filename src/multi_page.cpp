/* The Multi parameter page (Shift + Mode). */
#include "multi_page.h"
#include "event_ring.h"
#include "screens.h"
#include "sound.h"
#include "sound_edit_ui.h"
#include "storage_files.h"
#include "ui_views.h"

/* Program change or bank select on a channel: every part on it loads its sound. 1.11 loaded that of the part on the page
   only. */
bool multi_page_event(void *view, int channel, int value, int type)
{
	bool bank = type == UI_EVT_MIDI_BANK_SELECT;
	int field = bank ? MP_BANK : MP_SOUND;

	if (type == UI_EVT_BUTTON || type == UI_EVT_ENCODER)
		return false;
	if (!bank && type != UI_EVT_MIDI_PROGRAM_CHANGE) {	/* 1.11 has only the redraw for these */
		screen_queue_post_update();
		return true;
	}
	for (PartRecord &part : part_records) {
		if (part.midi_channel != channel + 1 || (bank ? part.filter_bank_select : part.filter_program_change))
			continue;
		part_set_field(&part, field, bank ? value : value + 1);
		sound_slot_load_apply(at<SoundIo *>(view, k::PARTSEL_SOUND_IO), part.bank, part.sound_slot - 1, &part, &part);
	}
	part_title_set(view);
	event_post(field, part_get_field(&part_records[part_state[k::SEL_PART]], field), UI_EVT_PARAM_CHANGED);
	screen_queue_post_update();
	return true;
}
