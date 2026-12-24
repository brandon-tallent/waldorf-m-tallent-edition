/* The App task's main loop: where the features see each event and each round. */
#pragma once
#include "feature.h"

/* ui_dispatch_event for the main loop. */
void main_loop_event(uint8_t *frame, uint32_t code, uint32_t value, uint32_t type) LABEL(main_loop_event);
/* midi_event_queue_and_flush for a message from DIN, and for one from USB: what came before it has taken effect. */
void midi_in_message(uint8_t *frame, uint32_t message) LABEL(midi_in_message);
void usb_in_message(uint8_t *frame, uint32_t message) LABEL(usb_in_message);
/* The wait between two rounds. */
void main_loop_end(uint32_t ticks) LABEL(main_loop_end);
