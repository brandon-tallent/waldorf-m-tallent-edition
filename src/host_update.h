/* Firmware update over SysEx (PROTOCOL.md): a message is F0 7D 4D COMMAND ... F7. */
#pragma once
#include <stdint.h>
#include "feature.h"

enum {
	SYSEX_NON_COMMERCIAL = 0x7D,
	UPDATE_ID = 0x4D,		/* 'M' */
	/* Bytes of a message. */
	U_MAKER = 1, U_ID = 2, U_COMMAND = 3, U_ARGS = 4,

	UPDATE_BLOCK = 0x01,		/* number from 1, 256 bytes packed; answered with REPLY */
	UPDATE_BEGIN = 0x10,		/* length, CRC; answered with REPLY for block 0 */
	UPDATE_REPLY = 0x11,		/* block, status */
	UPDATE_CRC_QUERY = 0x12,	/* length: asks for the CRC of that much of the running image */
	UPDATE_CRC_REPLY = 0x13,	/* length, CRC */
	UPDATE_INSTALL = 0x14,

	UPDATE_BLOCK_BYTES = 256,
	UPDATE_PACKED_BYTES = (UPDATE_BLOCK_BYTES * 8 + 6) / 7,	/* 7 data bytes in 8 MIDI bytes */
	LENGTH_DIGITS = 4,		/* numbers go in digits of 7 bits, the high digit first */
	CRC_DIGITS = 5,
	BLOCK_DIGITS = 2,
	UPDATE_ARGS_MAX = BLOCK_DIGITS + UPDATE_PACKED_BYTES,
};

enum UpdateStatus : uint8_t {
	UPDATE_READY = 0,
	UPDATE_STORED = 1,
	UPDATE_VERIFIED = 2,
	UPDATE_OUT_OF_ORDER = 3,	/* the block number is the one expected */
	UPDATE_NOT_STARTED = 4,
	UPDATE_FLASH_ERROR = 5,
	UPDATE_VERIFY_FAILED = 6,
	UPDATE_BAD_LENGTH = 7,
	UPDATE_INSTALLING = 8,
	UPDATE_NO_FILE = 9,
	UPDATE_NO_ROOM = 10,		/* this unit has no flash for a second image */
};

/* Where the blocks of a transfer go. */
struct UpdateTarget {
	const char *title;		/* of the popup */
	bool (*store)(uint32_t offset, const uint8_t *data);
	uint32_t (*crc)(uint32_t length);	/* of what was stored */
	void (*finish)(bool good);	/* or null: a good transfer waits for INSTALL */
};

/* Sees a message that starts F0 7D 4D; false when the command is not one of the update. */
bool update_message(const uint8_t *message, unsigned length);
/* Starts a transfer and answers. */
void update_begin(const UpdateTarget *target, uint32_t length, uint32_t crc);
/* Ends a transfer to this target that has not come to its end. */
void update_cancel(const UpdateTarget *target);
/* The popup of a transfer is on the display. */
bool update_active();
/* Each round of the main loop: ends a transfer that has broken off. */
void update_check();

uint32_t update_digits(const uint8_t *p, unsigned count);
uint8_t *update_put_digits(uint8_t *p, uint32_t value, unsigned count);
void update_send(uint8_t command, const uint8_t *args, unsigned count);
void update_reply(uint32_t block, UpdateStatus status);
