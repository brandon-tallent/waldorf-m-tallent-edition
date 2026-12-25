/* The voices of the DSPs: which part plays each one, and the notes of the parts. */
#pragma once
#include "feature.h"
#include "dsp_link.h"
#include "part_record.h"
#include "voice_alloc.h"

/* One frame to every DSP. */
void dsps_send(unsigned message, unsigned index, unsigned low = 0, unsigned high = 0);
/* A note of a part. The channel tells notes of MPE apart; it is 0 without MPE. */
void part_note_on(PartRecord &part, unsigned note, unsigned velocity, unsigned channel);
void part_note_off(PartRecord &part, unsigned note, unsigned velocity, unsigned channel);
/* Whether each note of a part takes a voice of its own. */
bool part_is_poly(const PartRecord &part);
/* The sustain pedal of a part, for its legato mode. */
void part_pedal(PartRecord &part, bool down);
/* The oscillator mode of a part to the DSPs; build: they also build its wavetables. */
void part_engine_send(const PartRecord &part, bool build);
/* The pan of a part, -64 to 63: into the part and the DSPs. */
bool part_pan_set(PartRecord *part, int pan) LABEL(part_pan_set);
