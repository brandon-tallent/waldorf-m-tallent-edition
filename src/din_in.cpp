/* MIDI in on DIN. A store or a load holds the App task for up to two seconds, and a sequencer with MIDI Clock sends
   more in that time than the 64 messages 1.11 has room for. */
#include "din_in.h"
#include "midi.h"
#include "ring.h"

/* Nor is there room behind a SysEx message: 1.11 took the next one into the same buffer, and handled notes first. */
bool din_queue_full()
{
	return sysex_in_len != 0 || din_event_queue.count >= din_event_queue.capacity;
}

/* In 1.11 a SysEx without its end took the data bytes of the next 12288 with it. */
void din_sysex_end()
{
	midi_sysex_active = 0;
}

#ifdef WM_PATCH
/* The constructor of the DIN and USB queues, with room for BTQ_ENTRIES messages. */
extern const uint8_t byte_triplet_queue_vtable[] LABEL(byte_triplet_queue_vtable);
struct QueueImage {
	const void *vtable;
	void *buffer;
	int32_t capacity, read, write, count;
};
QueueImage *byte_triplet_queue_ctor(QueueImage *queue) LABEL(byte_triplet_queue_ctor);
QueueImage *byte_triplet_queue_ctor(QueueImage *queue)
{
	constexpr uint32_t bytes = BTQ_ENTRIES * sizeof(QueuedTriplet);

	*queue = {byte_triplet_queue_vtable, pvPortMalloc(bytes), BTQ_ENTRIES, 0, 0, 0};
	memset(queue->buffer, 0, bytes);
	return queue;
}
#endif
