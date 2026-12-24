/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
struct SoundIo;
struct PartRecord;
struct SoundRecord;
int sound_slot_load_apply(SoundIo *io, int bank, int slot, void *name, PartRecord *part) LABEL(sound_slot_load_apply);
int sound_slot_read(SoundIo *io, int bank, int slot, void *name) LABEL(sound_slot_read);
int sound_slot_write(SoundIo *io, int bank, int slot, const SoundRecord *sound) LABEL(sound_slot_write);
int fs_create_default_sound_bank(int bank) LABEL(fs_create_default_sound_bank);
int fs_multibank_create_default(void) LABEL(fs_multibank_create_default);
int tuning_table_load(int file) LABEL(tuning_table_load);
int tuning_table_save(int file) LABEL(tuning_table_save);
int sd_write_m_log(void) LABEL(sd_write_m_log);
