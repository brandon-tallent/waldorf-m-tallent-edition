/* The bank files of the flash. */
#pragma once
#include "storage_files.h"

/* Before a store: makes the file of the bank if the flash has none. Both return 0. */
int sound_bank_ensure(SoundIo *io, int bank) LABEL(sound_bank_ensure);
int multibank_ensure() LABEL(multibank_ensure);
