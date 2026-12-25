/* The App task's main loop: where the features see each event and each round. */
#include "main_loop.h"
#include "app_task.h"
#include "arp_midi.h"
#include "event_ring.h"
#include "host_update.h"
#include "midi.h"
#include "midi_edit.h"
#include "mode_led.h"
#include "panel_settings.h"
#include "part_midi.h"
#include "selection_log.h"
#include "ui_views.h"
#include "usb_midi_in.h"

void main_loop_event(uint8_t *frame, uint32_t code, uint32_t value, uint32_t type)
{
	if (type <= UI_EVT_POT && standby_input(type, value))
		return;
	if (type == UI_EVT_SET_SOUND_PARAM) {
		midi_edit_apply(code, value);
		return;
	}
	if (type == UI_EVT_KNOB)
		code = midi_knob_out(code, value);
	ui_dispatch_event(frame, code, value, type);
}

/* The clock of another device is none for the arpeggiator while the internal one runs: 1.11 played it on both. A program
   change loads its sound at once: in 1.11 the notes behind it played first, and the load ended them. */
void midi_in_message(uint8_t *frame, uint32_t message)
{
	unsigned type = message & MIDI_STATUS_TYPE_MASK, data1 = static_cast<uint8_t>(message >> 8);
	SystemEvent event;

	if (static_cast<uint8_t>(message) == MIDI_CLOCK && !midi_clock.external)
		return;
	midi_event_queue_and_flush(reinterpret_cast<uintptr_t>(frame), message);
	if (type == MIDI_PROGRAM_CHANGE || (type == MIDI_CONTROL_CHANGE && data1 == MIDI_CC_BANK_LSB))
		while (system_event_pop(&event))
			main_loop_event(frame, event.code, event.value, event.type);
}

void usb_in_message(uint8_t *frame, uint32_t message)
{
	usb_sysex_before(frame);
	midi_in_message(frame, message);
}

void main_loop_end(uint32_t ticks)
{
	standby_check();
	mode_led_update();
	arp_page_check();
	lfo_sync_check();
	update_check();
	selection_log_check();
	midi_state_out();
	vTaskDelay(ticks);
}
