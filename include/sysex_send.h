/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
struct SoundRecord;
void sysex_send_single_sound(const SoundRecord *sound_record) LABEL(sysex_send_single_sound);

/* Sends a sound as a Single dump (72h) at once. 1.11 paused 2 ms after each parameter, half a second in which MIDI
   and the panel waited. byte5: 1, or 10h plus the part. */
void sysex_send_part_sound(const SoundRecord *sound_record, uint8_t byte5);
