/* The Multi parameter page (Shift + Mode). */
#pragma once
#include "feature.h"

/* An event before the page takes it; true when it is done. Always true for all but buttons and encoders: the patch reuses
   the code 1.11 has for the rest. */
bool multi_page_event(void *view, int code, int value, int type) LABEL(multi_page_event);
