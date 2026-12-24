/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "ring.h"
#include "ram.h"

/* Event types (SystemEvent.type): ui_dispatch_event passes each to the active page and the select view. */
enum UiEvent {
	UI_EVT_BUTTON = 0,	/* code = button number, value 1 press / 0 release */
	UI_EVT_ENCODER = 1,	/* code = ENC_*, value = signed step */
	UI_EVT_POT = 2,	/* code = pot slot, value = scaled reading */
	UI_EVT_KNOB = 5,	/* code = sound parameter number, value = new value; also selects the envelope */
	UI_EVT_PARAM_CHANGED = 6,	/* code = sound parameter that changed */
	UI_EVT_MIDI_PROGRAM_CHANGE = 9,	/* code = channel 0-15, value = program */
	UI_EVT_MIDI_BANK_SELECT = 10,	/* code = channel 0-15, value = CC 32 value */
	UI_EVT_SET_SOUND_PARAM = 11,	/* from SysEx */
	UI_EVT_KNOB_HELD = 14,	/* code = sound parameter a pot moved without changing it */
};

struct SystemEvent {
	uint32_t code;
	uint32_t value;
	uint32_t type;	/* UI_EVT_* */
};

/* A cell of the event queue: {-1, 0, -1} when the queue is made. */
struct QueuedEvent : SystemEvent {
};

/* The event queue of system_state (event_queue_vtable): 256 events. */
typedef OwnedRing<QueuedEvent, 256> EventQueue;

template <> EventQueue::OwnedRing();	/* stores the fields in 1.11's order (ui_events.cpp) */
extern EventQueue system_event_ring;	/* system_state + 0 */

/* Posts an event unless the ring is full. */
static inline void post_system_event(uint32_t code, uint32_t value, uint32_t type)
{
	EventQueue &ring = system_event_ring;

	if (ring.count == ring.capacity)
		return;
	SystemEvent &event = ring.buffer[ring.write];
	event.code = code;
	event.value = value;
	event.type = type;
	int32_t head = ring.write + 1;
	ring.write = ring.capacity <= head ? 0 : head;
	ring.count = ring.count + 1;
}

/* Clock interval ring: microsecond intervals between MIDI Clock bytes, filled by the USART2 receive code
   and usb_midi_rx_packets, taken by midi_realtime_handler. */
constexpr uint8_t CLOCK_RING_CELLS = 32;

struct SystemClockRing {
	union {
		uint32_t header;	/* head, read and count 0, capacity in the top byte */
		struct {
			volatile uint8_t head;
			volatile uint8_t read;
			volatile uint8_t count;
			uint8_t capacity;
		};
	};
	uint32_t reserved4;
	uint32_t *cells;
	uint32_t storage[CLOCK_RING_CELLS];	/* +12 */
};

extern SystemClockRing system_clock_ring;	/* system_state + SS_CLOCK_RING_HEAD */
