/* The SysEx messages that differ from 1.11, or that 1.11 does not have. */
#pragma once
#include "feature.h"
#include "part_record.h"

/* Sees every SysEx message before sysex_dispatch: {u16 length, bytes from F0}. True when it is dealt with. */
bool sysex_message(uint8_t *ui_context, const uint8_t *message) LABEL(sysex_message);
