/* Firmware update over SysEx: the image arrives in blocks of 256 bytes, each acknowledged, in the upper half of the
   program flash. Its CRC is checked there. Then a copier in RAM programs the application pages from it and resets. The
   boot loader is never written, and its SD card install is the way back when the power fails during that copy.

   Chips with 256 KB in their size register hold 512 KB as well; the update proves it on each unit before it erases. */
#include <stdio.h>
#include <string.h>
#include "drivers.h"
#include "host_update.h"
#include "micros.h"
#include "midi.h"
#include "storage_files.h"
#include "sysex_in.h"
#include "ui.h"
#include "ui_views.h"
#include "usb.h"

enum {
	/* Program flash (RM0394 section 3): 2 KiB pages, programmed a double word at a time. */
	FLASH_BASE = 0x08000000,
	PAGE_BYTES = 2048,
	PAGE_SHIFT = 11,
	APP_BASE = 0x08008000,		/* after the 32 KiB boot loader */
	STAGE_BASE = 0x08044000,	/* the upper half of what follows the boot loader */
	FLASH_END = 0x08080000,
	FLASH_HALF = 0x00040000,
	APP_BYTES = STAGE_BASE - APP_BASE,
	DOUBLE_WORD = 8,
	PROBE_PAGE = FLASH_END - PAGE_BYTES,
	PROBE = FLASH_END - DOUBLE_WORD,

	PROGRESS_EVERY = 16,		/* blocks between progress redraws */
	REPLY_DRAIN_MS = 20,		/* lets the last reply leave before the copy */
	FAILURE_SHOW_MS = 2000,
	SILENCE_US = 10000000,		/* a transfer without a message for this long has broken off */
	COPIER_WORDS = 64,		/* room on the stack for the RAM copier */
	DIGIT_BITS = 7,
	DIGIT_MASK = 0x7F,

	BEGIN_MESSAGE = U_ARGS + LENGTH_DIGITS + CRC_DIGITS + 1,
	BLOCK_MESSAGE = U_ARGS + BLOCK_DIGITS + UPDATE_PACKED_BYTES + 1,
	CRC_QUERY_MESSAGE = U_ARGS + LENGTH_DIGITS + 1,
	INSTALL_MESSAGE = U_ARGS + 1,
};

/* Flash interface registers (RM0394 section 3.7). */
struct FlashRegs {
	volatile uint32_t acr, pdkeyr, keyr, optkeyr, sr, cr;
};
static const uintptr_t FLASH_R_BASE = 0x40022000;
static FlashRegs &FLASH_R = *reinterpret_cast<FlashRegs *>(FLASH_R_BASE);
static const uint32_t FLASH_KEY1 = 0x45670123, FLASH_KEY2 = 0xCDEF89AB;
static const uint32_t CR_PG = 1u << 0, CR_PER = 1u << 1, CR_PNB_SHIFT = 3, CR_STRT = 1u << 16, CR_LOCK = 1u << 31;
static const uint32_t SR_BSY = 1u << 16, SR_ERRORS = 0xC3FA;	/* OPERR .. FASTERR, RDERR, OPTVERR */
static const uint32_t ACR_DCEN = 1u << 10, ACR_DCRST = 1u << 12;

/* System control block (PM0214 section 4.4). */
static volatile uint32_t &SCB_CCR = *reinterpret_cast<volatile uint32_t *>(0xE000ED14);
static volatile uint32_t &SCB_CFSR = *reinterpret_cast<volatile uint32_t *>(0xE000ED28);
static const uint32_t CCR_BFHFNMIGN = 1u << 8, CFSR_BUS_FAULTS = 0xFF00;

FEATURE_RAM static struct {
	const UpdateTarget *target;
	uint32_t length, crc, blocks, next;
	uint32_t heard;			/* microseconds, the last message */
	bool active, verified;
	bool finished;			/* the last transfer went well; its last block can come again */
	char progress[24];
} update;

/* Room for the longest message the unit sends. */
FEATURE_RAM static struct {
	uint16_t length;
	uint8_t bytes[U_ARGS + UPDATE_ARGS_MAX + 1];
} outgoing;

/* ---- the RAM copier ---- */

/* Copies r2 bytes (whole pages) from r1 (staging) to r0 (application) page by page, erasing each
   application page first, then resets. Interrupts off. It erases the code that called it, so it runs
   from a copy in RAM; it is position independent: no literal pool and no calls. */
extern "C" const uint16_t install_copier_start[], install_copier_end[];
__asm__(
	"	.section .text.install_copier,\"ax\",%progbits\n"
	"	.syntax unified\n"
	"	.thumb\n"
	"	.balign 4\n"
	"	.equ COPIER_FLASH_R, 0x40022000\n"
	"	.equ COPIER_FLASH_SR, 0x10\n"
	"	.equ COPIER_FLASH_CR, 0x14\n"
	"	.equ COPIER_CR_PG, 0x1\n"
	"	.equ COPIER_CR_PER, 0x2\n"
	"	.equ COPIER_CR_STRT, 0x10000\n"
	"	.equ COPIER_PNB_SHIFT, 3\n"
	"	.equ COPIER_SR_BSY, 0x10000\n"
	"	.equ COPIER_SR_ERRORS, 0xC3FA\n"
	"	.equ COPIER_FLASH_BASE, 0x08000000\n"
	"	.equ COPIER_PAGE_SHIFT, 11\n"
	"	.equ COPIER_PAGE_BYTES, 2048\n"
	"	.equ COPIER_DWORDS_PER_PAGE, 256\n"
	"	.equ COPIER_SCB_AIRCR, 0xE000ED0C\n"
	"	.equ COPIER_AIRCR_RESET, 0x05FA0004\n"		/* VECTKEY, SYSRESETREQ */
	/* A plain label: the code is copied as data and called at its RAM address with the Thumb bit. */
	"	.global install_copier_start\n"
	"install_copier_start:\n"
	"	cpsid	i\n"
	"	movw	r3, #:lower16:COPIER_FLASH_R\n"
	"	movt	r3, #:upper16:COPIER_FLASH_R\n"
	"	movw	r4, #:lower16:COPIER_SR_ERRORS\n"
	"	str	r4, [r3, #COPIER_FLASH_SR]\n"
	"1:	sub	r4, r0, #COPIER_FLASH_BASE\n"
	"	lsrs	r4, r4, #COPIER_PAGE_SHIFT\n"
	"	lsls	r4, r4, #COPIER_PNB_SHIFT\n"
	"	orr	r4, r4, #COPIER_CR_PER\n"
	"	str	r4, [r3, #COPIER_FLASH_CR]\n"
	"	orr	r4, r4, #COPIER_CR_STRT\n"
	"	str	r4, [r3, #COPIER_FLASH_CR]\n"
	"2:	ldr	r4, [r3, #COPIER_FLASH_SR]\n"
	"	tst	r4, #COPIER_SR_BSY\n"
	"	bne	2b\n"
	"	movs	r4, #COPIER_CR_PG\n"
	"	str	r4, [r3, #COPIER_FLASH_CR]\n"
	"	mov	r5, #COPIER_DWORDS_PER_PAGE\n"
	"3:	ldr	r4, [r1], #4\n"
	"	str	r4, [r0], #4\n"
	"	ldr	r4, [r1], #4\n"
	"	str	r4, [r0], #4\n"
	"4:	ldr	r4, [r3, #COPIER_FLASH_SR]\n"
	"	tst	r4, #COPIER_SR_BSY\n"
	"	bne	4b\n"
	"	subs	r5, r5, #1\n"
	"	bne	3b\n"
	"	movs	r4, #0\n"
	"	str	r4, [r3, #COPIER_FLASH_CR]\n"
	"	subs	r2, r2, #COPIER_PAGE_BYTES\n"
	"	bhi	1b\n"
	"	dsb\n"
	"	movw	r3, #:lower16:COPIER_SCB_AIRCR\n"
	"	movt	r3, #:upper16:COPIER_SCB_AIRCR\n"
	"	movw	r4, #:lower16:COPIER_AIRCR_RESET\n"
	"	movt	r4, #:upper16:COPIER_AIRCR_RESET\n"
	"	str	r4, [r3]\n"
	"	dsb\n"
	"5:	b	5b\n"
	"	.balign 4\n"
	"	.global install_copier_end\n"
	"install_copier_end:\n"
	"	.text\n");

/* ---- flash ---- */

static void flash_unlock()
{
	if (FLASH_R.cr & CR_LOCK) {
		FLASH_R.keyr = FLASH_KEY1;
		FLASH_R.keyr = FLASH_KEY2;
	}
	FLASH_R.sr = SR_ERRORS;
}

static bool flash_wait()
{
	while (FLASH_R.sr & SR_BSY)
		;
	return (FLASH_R.sr & SR_ERRORS) == 0;
}

/* The data cache may hold what a page read before it was written. */
static void flash_cache_reset()
{
	FLASH_R.acr &= ~ACR_DCEN;
	FLASH_R.acr |= ACR_DCRST;
	FLASH_R.acr &= ~ACR_DCRST;
	FLASH_R.acr |= ACR_DCEN;
}

static bool flash_erase_page(uint32_t address)
{
	flash_unlock();
	FLASH_R.cr = CR_PER | ((address - FLASH_BASE) >> PAGE_SHIFT) << CR_PNB_SHIFT;
	FLASH_R.cr |= CR_STRT;
	bool ok = flash_wait();

	FLASH_R.cr = 0;
	return ok;
}

static bool flash_program(uint32_t address, const uint8_t *data, uint32_t length)
{
	flash_unlock();
	FLASH_R.cr = CR_PG;
	bool ok = true;

	for (uint32_t i = 0; ok && i < length; i += 8) {
		uint32_t words[2];

		memcpy(words, data + i, sizeof(words));
		reinterpret_cast<volatile uint32_t *>(address + i)[0] = words[0];
		reinterpret_cast<volatile uint32_t *>(address + i)[1] = words[1];
		ok = flash_wait();
	}
	FLASH_R.cr = 0;
	flash_cache_reset();
	for (uint32_t i = 0; i < length; i++)
		ok = ok && reinterpret_cast<const volatile uint8_t *>(address)[i] == data[i];
	return ok;
}

static uint32_t flash_word(uint32_t address)
{
	return *reinterpret_cast<const volatile uint32_t *>(address);
}

/* True when the upper half of the flash is there. On a chip without it, the page number of the first staged page could
   name a page of the boot loader. So the last double word is programmed first, then its page erased: the double word
   256 KB below, which no image reaches, has to stay as it is. Zeros can be programmed over anything. A bus fault is
   recorded instead of taken. */
static bool upper_flash_present()
{
	static const uint8_t zeros[DOUBLE_WORD] = {};
	uint32_t ccr = SCB_CCR, below = flash_word(PROBE - FLASH_HALF);

	__asm__ volatile("cpsid f" ::: "memory");
	SCB_CCR = ccr | CCR_BFHFNMIGN;
	SCB_CFSR = CFSR_BUS_FAULTS;
	__asm__ volatile("dsb\n isb" ::: "memory");
	bool present = flash_program(PROBE, zeros, sizeof zeros) && flash_word(PROBE - FLASH_HALF) == below && below != 0 &&
		       flash_erase_page(PROBE_PAGE);

	flash_cache_reset();
	present = present && flash_word(PROBE) == ~0u && flash_word(PROBE - FLASH_HALF) == below;
	__asm__ volatile("dsb\n isb" ::: "memory");
	present = present && (SCB_CFSR & CFSR_BUS_FAULTS) == 0;
	SCB_CFSR = CFSR_BUS_FAULTS;
	SCB_CCR = ccr;
	__asm__ volatile("dsb\n isb\n cpsie f" ::: "memory");
	return present;
}

/* ---- messages ---- */

uint32_t update_digits(const uint8_t *p, unsigned count)
{
	uint32_t value = 0;

	for (unsigned i = 0; i < count; i++)
		value = value << DIGIT_BITS | (p[i] & DIGIT_MASK);
	return value;
}

uint8_t *update_put_digits(uint8_t *p, uint32_t value, unsigned count)
{
	for (unsigned i = 0; i < count; i++)
		*p++ = (value >> (DIGIT_BITS * (count - 1 - i))) & DIGIT_MASK;
	return p;
}

void update_send(uint8_t command, const uint8_t *args, unsigned count)
{
	outgoing.bytes[0] = MIDI_STATUS_SYSEX;
	outgoing.bytes[U_MAKER] = SYSEX_NON_COMMERCIAL;
	outgoing.bytes[U_ID] = UPDATE_ID;
	outgoing.bytes[U_COMMAND] = command;
	memcpy(outgoing.bytes + U_ARGS, args, count);
	outgoing.bytes[U_ARGS + count] = MIDI_STATUS_EOX;
	outgoing.length = U_ARGS + count + 1;
	usb_midi_send_sysex(usb_midi_device.tx, &outgoing.length);
}

void update_reply(uint32_t block, UpdateStatus status)
{
	uint8_t args[BLOCK_DIGITS + 1];

	update_put_digits(args, block, BLOCK_DIGITS);
	args[BLOCK_DIGITS] = status;
	update_send(UPDATE_REPLY, args, sizeof args);
}

/* Unpacks groups of 8 MIDI bytes: the high bits of up to 7 bytes (bit 0 for the first), then the bytes. */
static void unpack(const uint8_t *in, uint8_t *out, unsigned count)
{
	for (unsigned i = 0; i < count; i += 7, in += 8) {
		for (unsigned j = 0; j < 7 && i + j < count; j++)
			out[i + j] = (in[1 + j] & DIGIT_MASK) | (((in[0] >> j) & 1) << 7);
	}
}

/* ---- the popup ---- */

static void show(const char *line1, const char *line2)
{
	ui_set_text(&popup_window.title, update.target->title);
	ui_set_text(&popup_window.line1, line1);
	ui_set_text(&popup_window.line2, line2);
	popup_window.StatusPanel::draw();
}

static void show_progress()
{
	snprintf(update.progress, sizeof update.progress, "%i of %i KB",
		 static_cast<int>((update.next - 1) * UPDATE_BLOCK_BYTES / 1024), static_cast<int>(update.length / 1024));
	ui_set_text(&popup_window.line2, update.progress);
	popup_window.line2.LabelWidget::draw();
}

bool update_active()
{
	return update.active;
}

/* The popup goes, and the screen behind it is drawn again. */
static void end(bool good)
{
	update.active = update.verified = false;
	update.finished = good;
	widget_clear(&popup_window);
	if (update.target->finish)
		update.target->finish(good);
	screen_queue_post_redraw();
}

static void fail(uint32_t block, UpdateStatus status, const char *text)
{
	update_reply(block, status);
	show("Update failed", text);
	vTaskDelay(FAILURE_SHOW_MS);
	end(false);
}

/* ---- the firmware image ---- */

static bool stage_store(uint32_t offset, const uint8_t *data)
{
	uint32_t address = STAGE_BASE + offset;

	return (address % PAGE_BYTES != 0 || flash_erase_page(address)) && flash_program(address, data, UPDATE_BLOCK_BYTES);
}

static uint32_t stage_crc(uint32_t length)
{
	return crc32_update(0, reinterpret_cast<const uint8_t *>(STAGE_BASE), length);
}

static const UpdateTarget firmware = {"Firmware Update", stage_store, stage_crc, nullptr};

static void begin_firmware(const uint8_t *b, unsigned length)
{
	uint32_t size = update_digits(b + U_ARGS, LENGTH_DIGITS);

	if (length != BEGIN_MESSAGE || size == 0 || size % UPDATE_BLOCK_BYTES != 0 || size > APP_BYTES)
		update_reply(0, UPDATE_BAD_LENGTH);
	else if (!upper_flash_present())
		update_reply(0, UPDATE_NO_ROOM);
	else
		update_begin(&firmware, size, update_digits(b + U_ARGS + LENGTH_DIGITS, CRC_DIGITS));
}

static void crc_query(const uint8_t *b, unsigned length)
{
	uint32_t size = update_digits(b + U_ARGS, LENGTH_DIGITS);
	uint8_t args[LENGTH_DIGITS + CRC_DIGITS];

	if (length != CRC_QUERY_MESSAGE || size > APP_BYTES) {
		update_reply(0, UPDATE_BAD_LENGTH);
		return;
	}
	update_put_digits(update_put_digits(args, size, LENGTH_DIGITS),
		   crc32_update(0, reinterpret_cast<const uint8_t *>(APP_BASE), size), CRC_DIGITS);
	update_send(UPDATE_CRC_REPLY, args, sizeof(args));
}

/* The DSPs restart too: they would keep the tuning, the controllers and the LFO sync of the time before, which the new
   host knows nothing of. */
static void dsps_reset(uint32_t level)
{
	dsp_pin_a_write(0, level);
	dsp_pin_a_write(1, level);
}

static void install()
{
	uint32_t copier[COPIER_WORDS];
	uint32_t bytes = reinterpret_cast<uintptr_t>(install_copier_end) - reinterpret_cast<uintptr_t>(install_copier_start);
	uint32_t length = (update.length + PAGE_BYTES - 1) & ~(PAGE_BYTES - 1);

	if (bytes > sizeof copier) {
		fail(update.blocks, UPDATE_FLASH_ERROR, "Copier too large");
		return;
	}
	update_reply(update.blocks, UPDATE_INSTALLING);
	show("Installing", "Keep the power on");
	dsps_reset(0);
	vTaskDelay(REPLY_DRAIN_MS);
	dsps_reset(1);
	memcpy(copier, install_copier_start, bytes);
	flash_unlock();
	__asm__ volatile("dsb\n isb" ::: "memory");
	reinterpret_cast<void (*)(uint32_t, uint32_t, uint32_t)>(reinterpret_cast<uintptr_t>(copier) | 1)(APP_BASE, STAGE_BASE, length);
}

/* ---- a transfer ---- */

void update_cancel(const UpdateTarget *target)
{
	if (update.active && update.target == target)
		end(false);
	update.finished = false;
}

void update_begin(const UpdateTarget *target, uint32_t length, uint32_t crc)
{
	if (update.active)
		update_cancel(update.target);
	update.finished = false;
	update.target = target;
	update.length = length;
	update.crc = crc;
	update.blocks = length / UPDATE_BLOCK_BYTES;
	update.next = 1;
	update.active = true;
	update.verified = false;
	show("Receiving", "");
	show_progress();
	update_reply(0, UPDATE_READY);
}

static void block(const uint8_t *b, unsigned length)
{
	uint32_t index = update_digits(b + U_ARGS, BLOCK_DIGITS);
	uint8_t data[UPDATE_BLOCK_BYTES];

	if (!update.active) {
		bool repeat = update.finished && index == update.blocks;	/* the reply to the last block got lost */

		update_reply(index, repeat ? UPDATE_VERIFIED : UPDATE_NOT_STARTED);
		return;
	}
	if (index + 1 == update.next) {		/* a repeat of the block just written */
		update_reply(index, update.verified ? UPDATE_VERIFIED : UPDATE_STORED);
		return;
	}
	if (index != update.next || index > update.blocks) {
		update_reply(update.next, UPDATE_OUT_OF_ORDER);
		return;
	}
	if (length != BLOCK_MESSAGE) {
		update_reply(index, UPDATE_BAD_LENGTH);
		return;
	}
	unpack(b + U_ARGS + BLOCK_DIGITS, data, UPDATE_BLOCK_BYTES);
	if (!update.target->store((index - 1) * UPDATE_BLOCK_BYTES, data)) {
		fail(index, UPDATE_FLASH_ERROR, "Flash error");
		return;
	}
	update.next++;
	if (index < update.blocks) {
		if (index % PROGRESS_EVERY == 0)
			show_progress();
		update_reply(index, UPDATE_STORED);
		return;
	}
	if (update.target->crc(update.length) != update.crc) {
		fail(index, UPDATE_VERIFY_FAILED, "Check failed");
		return;
	}
	if (update.target->finish) {
		end(true);
	} else {
		update.verified = true;
		show_progress();
	}
	/* Last: SysEx that comes while the popup clears is lost. */
	update_reply(index, UPDATE_VERIFIED);
}

void update_check()
{
	if (update.active && static_cast<uint32_t>(micros_since_boot()) - update.heard >= SILENCE_US)
		end(false);
}

bool update_message(const uint8_t *b, unsigned length)
{
	update.heard = micros_since_boot();
	switch (b[U_COMMAND]) {
	case UPDATE_BEGIN: begin_firmware(b, length); break;
	case UPDATE_BLOCK: block(b, length); break;
	case UPDATE_CRC_QUERY: crc_query(b, length); break;
	case UPDATE_INSTALL:
		if (length == INSTALL_MESSAGE && update.verified)
			install();
		else
			update_reply(0, UPDATE_NOT_STARTED);
		break;
	default: return false;
	}
	return true;
}
