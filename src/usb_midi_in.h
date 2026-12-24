/* MIDI from USB. SysEx messages wait in a queue, oldest first: 1.11 has room for one, and a message that came
   while another was handled was written over it. */
#pragma once
#include "feature.h"

/* Handles the SysEx messages that came before the channel message just taken from the queue. */
void usb_sysex_before(uint8_t *ui_context);
/* Hands every waiting SysEx message to sysex_dispatch. The App task's side of the queue. */
void usb_sysex_dispatch(uint8_t *ui_context) LABEL(usb_sysex_dispatch);
