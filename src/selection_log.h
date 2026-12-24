/* The sound and Multi of the last session, in m.log on the SD card. */
#pragma once
#include "feature.h"

/* Before m.log is written: true puts it off to a second after the last change of the selection. 1.11 wrote it with each
   load, 25 ms in which it lost the steps of the encoders. */
bool selection_log_later() LABEL(selection_log_later);
/* In each round of the main loop. */
void selection_log_check();
