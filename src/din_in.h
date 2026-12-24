/* MIDI in on DIN. */
#pragma once
#include "feature.h"

/* True while a message has no room; the bytes then wait in the receive ring. */
bool din_queue_full() LABEL(din_queue_full);
/* A status byte within a SysEx ends it. */
void din_sysex_end() LABEL(din_sysex_end);
