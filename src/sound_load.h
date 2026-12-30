/* A whole sound into a part: from a slot, a dump, or Init and Random Sound. */
#pragma once
#include "effect_slot.h"
#include "feature.h"
#include "part_record.h"

/* One parameter of such a sound: into the part and the DSPs, and for the arpeggiator and the clock sync of the
   global LFO also into the engine. */
void sound_recall_param(PartRecord *part, int32_t param, int32_t value) LABEL(sound_recall_param);
/* A name, 238 parameters and an effect into a part: the DSPs, the user wavetables, the transition and the LFO LEDs. */
void sound_apply(const char *name, const int16_t *params, const SoundExtra &extra, PartRecord *part);
/* The sound of the start-up, in place of part_assign_sound. The page is open by then: 1.11 left it with the values of an
   empty sound. A restart without power-off, as after an update, also ends the tone that a tuning page held. */
void start_sound(void *view, int bank, int slot, int part) LABEL(start_sound);
/* The name of a stored sound, for the title. Right after its load without another read of the flash, which a note behind a
   Program Change would wait for. */
void stored_name(SoundIo *io, int bank, int slot, char *name);
/* The end of AutoTune VCFs, with its popup: the DSPs have recorded it over the Modern wavetables and the Transitions. */
void autotune_done() LABEL(autotune_done);
/* While a sound loads, once a millisecond: reads the panel and DIN. A load holds the main loop, in 1.11 for 50 ms, and it
   lost the encoder steps of that time. Before each read of the serial flash and each frame to the DSPs. */
void sound_load_poll() LABEL(sound_load_poll);
