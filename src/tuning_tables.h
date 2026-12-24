/* Tuning tables on the SD card. */
#pragma once
#include "feature.h"

extern const char str_tuning_missing[], str_tuning_not_written[];	/* popups; the first takes the file number */

/* Loads a file and plays it at once: 1.11 only filled the table, and nothing changed until "Transfer full tuning
   table". Returns 0, or -1 when the file is missing. */
int tuning_load_and_play(int file) LABEL(tuning_load_and_play);
/* Every note to the DSPs. */
void tuning_send_all_notes();
