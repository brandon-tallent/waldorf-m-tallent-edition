/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "lfo_led.h"
#include "label.h"
#include "ui.h"
#include "event_ring.h"
#include "ring.h"
constexpr unsigned FRAME_CLOCK_BEATS = 2160;	/* u16: MIDI clock ticks since the last beat, 0..23 */

/* Runs the panel test (features/panel_test.cpp); never returns. */
void panel_test_run() LABEL(panel_test_run) __attribute__((noreturn));

/* Takes the oldest event off the system_state event ring. */
static inline bool system_event_pop(SystemEvent *event)
{
	EventQueue &ring = system_event_ring;
	uint32_t count = ring.count;

	if (count == 0)
		return false;
	uint32_t read = ring.read;

	*event = ring.buffer[read];
	read++;
	ring.read = read >= (uint32_t)ring.capacity ? 0 : read;
	ring.count = count - 1;
	return true;
}

extern float lfo_sine_table[256];
