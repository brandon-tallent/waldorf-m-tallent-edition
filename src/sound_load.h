/* A whole sound into a part: from a slot, a dump, or Init and Random Sound. */
#pragma once
#include "feature.h"
#include "part_record.h"

/* One parameter of such a sound: into the part and the DSPs, and for the arpeggiator and the clock sync of the
   global LFO also into the engine. */
void sound_recall_param(PartRecord *part, int32_t param, int32_t value) LABEL(sound_recall_param);
/* A name and 238 parameters into a part: the DSPs, the user wavetables, the transition and the LFO LEDs. */
void sound_apply(const char *name, const int16_t *params, PartRecord *part);
/* The sound of the start-up, in place of part_assign_sound. The page is open by then: 1.11 left it with the values of an
   empty sound. A restart without power-off, as after an update, also ends the tone that a tuning page held. */
void start_sound(void *view, int bank, int slot, int part) LABEL(start_sound);
/* While a sound loads, once a millisecond: reads the panel and DIN. A load holds the main loop for 50 ms, with user
   wavetables for a second, and 1.11 lost the encoder steps of that time. Before each read of the serial flash and each
   frame to the DSPs. */
void sound_load_poll() LABEL(sound_load_poll);
