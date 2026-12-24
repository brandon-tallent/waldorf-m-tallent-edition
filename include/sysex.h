/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "midi.h"
#include "sysex_send.h"
#include "uart_ring.h"
#include "usb.h"

enum {
	SYSEX_MFR_WALDORF = 0x3E,
	SYSEX_DEV_M = 0x30,
	SYSEX_ID_SINGLE_DUMP = 0x72,
	SYSEX_ID_ARRANGEMENT_DUMP = 0x73,
	SYSEX_LEN_PARAM = 12,
	SYSEX_LEN_SINGLE_DUMP = 512,
	SYSEX_LEN_ARRANGEMENT_DUMP = 320,
	SYSEX_PARAM_BIAS = 8192,	// values travel as 14 bits plus this bias
	SYSEX_DUMP_BYTE5 = 1,	// byte 5 of the dumps the M sends; the specification does not describe it
	SYSEX_DUMP_FILL = 0x7F,
	SYSEX_PART_FLAG = 0x10,	// byte 5 of 72h and 74h: 10h plus a part (0-3) loads or reads that part's sound
	SYSEX_ARRANGEMENT_LIVE = 2,	// byte 32 of 73h: apply the Part settings, no card write            // last byte before F7 of the two dumps
	SOUND_FULLRES_BIT = 0x4000,	// bit 14 of the full-resolution parameters 233 and 234
	SOUND_PARAMS_SENT = 237,	// sound parameters 0..236 are in the single dump; 237 is the smooth scan flag
};

#include "part_record.h"
#include "ram.h"
#include "host_constants.h"
#include "lfo_led.h"
void sysex_dispatch(uint8_t *ui_context, uint8_t *message) LABEL(sysex_dispatch);
