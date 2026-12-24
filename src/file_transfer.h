/* Files of the internal flash over SysEx: commands of the update protocol (host_update.h). */
#pragma once
#include <stdint.h>

enum {
	FILE_BEGIN = 0x15,	/* length, CRC, name: the blocks that follow go to that file */
	FILE_CRC = 0x18,	/* name; answered with CRC_REPLY: length and CRC of the file */
	FILE_READ = 0x19,	/* block number from 1, name; answered with FILE_DATA */
	FILE_DATA = 0x1A,	/* the block number, then 256 bytes packed, zeros past the end */
	FILE_NAME_BYTES = 24,	/* the longest name, without its terminator */
};

/* Sees a message that starts F0 7D 4D; false when the command is not about files. */
bool file_message(const uint8_t *message, unsigned length);
/* The name from `at` up to the F7: printable ASCII, 1 to FILE_NAME_BYTES long. */
bool file_name_read(const uint8_t *message, unsigned at, unsigned length, char *name);
