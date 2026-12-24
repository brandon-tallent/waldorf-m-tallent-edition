/* Files of the internal flash over SysEx, in the blocks of the firmware update: a Transition is the file trans00 to
   trans63 (PROTOCOL.md). */
#include <string.h>
#include "file_transfer.h"
#include "host_update.h"
#include "part_record.h"
#include "sound.h"
#include "storage.h"
#include "storage_files.h"
#include "system.h"
#include "transfer.h"

enum {
	NAME_AT = U_ARGS + LENGTH_DIGITS + CRC_DIGITS,	/* in FILE_BEGIN */
	FILE_MAX_BYTES = 0x100000,
	DATA_MASK = 0x7F,
};

FEATURE_RAM static File *incoming;		/* the file while it arrives, else null */
FEATURE_RAM static char incoming_name[FILE_NAME_BYTES + 1];

/* Packs bytes 7 in 8 for MIDI, as unpack reads them. */
static uint8_t *pack(const uint8_t *in, uint8_t *out, unsigned count)
{
	for (unsigned i = 0; i < count; i += 7) {
		uint8_t *high = out++;

		*high = 0;
		for (unsigned j = 0; j < 7 && i + j < count; j++) {
			*high |= ((in[i + j] >> 7) & 1) << j;
			*out++ = in[i + j] & DATA_MASK;
		}
	}
	return out;
}

/* The file name from `at` up to the F7 ending the message: printable ASCII, 1 to FILE_NAME_BYTES long. */
bool file_name_read(const uint8_t *b, unsigned at, unsigned length, char *name)
{
	unsigned count = length - 1 - at;

	if (length < at + 2 || count > FILE_NAME_BYTES)
		return false;
	for (unsigned i = 0; i < count; i++) {
		if (b[at + i] < ' ')
			return false;
		name[i] = static_cast<char>(b[at + i]);
	}
	name[count] = '\0';
	return true;
}

/* ---- a file arrives ---- */

/* A Transition whose file changed plays at once in the parts that use it. */
static void transition_reload(int number)
{
	int parts = global_settings.multi_mode == 1 ? PART_COUNT : 1;

	for (int i = 0; i < parts; i++) {
		const PartRecord &part = part_records[i];

		if (part.params[SP_TRANSITION_ENABLE] == 1 && part.params[SP_MMWMODE] == 0 &&
		    part.params[SP_TRANSITION_NUMBER] == number)
			transition_send_to_dsp(number, part.index);
	}
}

static void file_changed(const char *name)
{
	static const char PREFIX[] = "trans";
	const unsigned prefix = sizeof(PREFIX) - 1;

	if (strncmp(name, PREFIX, prefix) || strlen(name) != prefix + 2 || name[prefix] < '0' || name[prefix] > '9' ||
	    name[prefix + 1] < '0' || name[prefix + 1] > '9')
		return;
	transition_reload((name[prefix] - '0') * 10 + name[prefix + 1] - '0');
}

static bool file_store(uint32_t, const uint8_t *data)
{
	return incoming->write(data, UPDATE_BLOCK_BYTES) == UPDATE_BLOCK_BYTES;
}

/* The CRC of the file as written: read back block by block. */
static uint32_t file_crc(uint32_t length)
{
	uint8_t data[UPDATE_BLOCK_BYTES];
	uint32_t crc = 0;

	incoming->close();
	incoming->open(incoming_name, LFS_O_RDONLY);
	for (uint32_t done = 0; done < length; done += UPDATE_BLOCK_BYTES) {
		if (incoming->read(data, UPDATE_BLOCK_BYTES) != UPDATE_BLOCK_BYTES)
			return 0;
		crc = crc32_update(crc, data, UPDATE_BLOCK_BYTES);
	}
	return crc;
}

static void file_free()
{
	if (!incoming)
		return;
	File_dtor(incoming);
	vPortFree(incoming);
	incoming = nullptr;
}

static void file_finish(bool good)
{
	incoming->close();
	file_free();
	if (good)
		file_changed(incoming_name);
}

static const UpdateTarget file_target = {incoming_name, file_store, file_crc, file_finish};

static void file_begin(const uint8_t *b, unsigned length)
{
	uint32_t size = update_digits(b + U_ARGS, LENGTH_DIGITS);

	if (incoming)		/* the last transfer broke off */
		incoming->close();
	file_free();
	if (length <= NAME_AT || size == 0 || size % UPDATE_BLOCK_BYTES != 0 || size > FILE_MAX_BYTES ||
	    !file_name_read(b, NAME_AT, length, incoming_name)) {
		update_reply(0, UPDATE_BAD_LENGTH);
		return;
	}
	incoming = static_cast<File *>(pvPortMalloc(sizeof(File)));
	if (incoming)
		File_ctor(incoming);
	if (!incoming || incoming->open(incoming_name, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC) < 0) {
		file_free();
		update_reply(0, UPDATE_FLASH_ERROR);
		return;
	}
	update_begin(&file_target, size, update_digits(b + U_ARGS + LENGTH_DIGITS, CRC_DIGITS));
}

/* ---- a file is read ---- */

/* Opens a file to read; null when it is missing. The caller closes it with close_read. */
static File *open_read(const char *name)
{
	File *file = static_cast<File *>(pvPortMalloc(sizeof(File)));

	if (!file)
		return nullptr;
	File_ctor(file);
	if (file->open(name, LFS_O_RDONLY) >= 0)
		return file;
	File_dtor(file);
	vPortFree(file);
	return nullptr;
}

static void close_read(File *file)
{
	file->close();
	File_dtor(file);
	vPortFree(file);
}

static void file_crc_query(const uint8_t *b, unsigned length)
{
	char name[FILE_NAME_BYTES + 1];
	uint8_t data[UPDATE_BLOCK_BYTES], args[LENGTH_DIGITS + CRC_DIGITS];
	uint32_t crc = 0, size = 0;
	int got;

	if (!file_name_read(b, U_ARGS, length, name)) {
		update_reply(0, UPDATE_BAD_LENGTH);
		return;
	}
	File *file = open_read(name);

	if (!file) {
		update_reply(0, UPDATE_NO_FILE);
		return;
	}
	while ((got = file->read(data, UPDATE_BLOCK_BYTES)) > 0) {
		crc = crc32_update(crc, data, static_cast<uint32_t>(got));
		size += static_cast<uint32_t>(got);
	}
	close_read(file);
	update_put_digits(update_put_digits(args, size, LENGTH_DIGITS), crc, CRC_DIGITS);
	update_send(UPDATE_CRC_REPLY, args, sizeof(args));
}

static void file_read(const uint8_t *b, unsigned length)
{
	char name[FILE_NAME_BYTES + 1];
	uint8_t data[UPDATE_BLOCK_BYTES] = {}, args[BLOCK_DIGITS + UPDATE_PACKED_BYTES];
	uint32_t index = update_digits(b + U_ARGS, BLOCK_DIGITS);

	if (index == 0 || !file_name_read(b, U_ARGS + BLOCK_DIGITS, length, name)) {
		update_reply(index, UPDATE_BAD_LENGTH);
		return;
	}
	File *file = open_read(name);

	if (!file) {
		update_reply(index, UPDATE_NO_FILE);
		return;
	}
	bool ok = file->seek_set((index - 1) * UPDATE_BLOCK_BYTES) >= 0 && file->read(data, UPDATE_BLOCK_BYTES) >= 0;

	close_read(file);
	if (!ok) {
		update_reply(index, UPDATE_FLASH_ERROR);
		return;
	}
	pack(data, update_put_digits(args, index, BLOCK_DIGITS), UPDATE_BLOCK_BYTES);
	update_send(FILE_DATA, args, sizeof(args));
}

bool file_message(const uint8_t *b, unsigned length)
{
	switch (b[U_COMMAND]) {
	case FILE_BEGIN: file_begin(b, length); break;
	case FILE_CRC: file_crc_query(b, length); break;
	case FILE_READ: file_read(b, length); break;
	default: return false;
	}
	return true;
}
