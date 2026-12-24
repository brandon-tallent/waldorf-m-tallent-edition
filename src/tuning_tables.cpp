/* Tuning tables on the SD card: /TTABLES/tuningNN.txt, one line a note, "<note> <Hz>[.<fraction>]".
   Lines that do not start with a number are comments. A comma is read as a decimal point. */
#include <stdio.h>
#include <string.h>
#include "tuning_tables.h"
#include "dsp_link.h"
#include "storage_files.h"

const char str_tuning_missing[] = "No TTABLES/tuning%02d.txt";
const char str_tuning_not_written[] = "Write error in /TTABLES";

enum {
	FRACTION_DIGITS_MAX = 6,	/* more digits than a float holds are ignored */
	THOUSANDTHS_DIGITS = 3,
	THOUSANDTHS = 1000,
	DECIMAL = 10,
};

/* What the character read last belongs to. */
enum TuningField : uint8_t { LINE_START, NOTE, GAP, HERTZ, FRACTION, COMMENT };

struct TuningReader {
	uint32_t note, hertz, fraction, scale;
	uint8_t digits;				/* of the fraction */
	uint8_t notes_read;
	bool zero_first, thousandths_seen;	/* over the whole file */
	uint8_t digits_of[MIDI_NOTE_COUNT];
};

static void tuning_store(TuningReader &r)
{
	if (r.note >= MIDI_NOTE_COUNT || (r.hertz == 0 && r.fraction == 0))
		return;
	note_frequency[r.note] = static_cast<float>(r.hertz) + static_cast<float>(r.fraction) / static_cast<float>(r.scale);
	r.digits_of[r.note] = r.digits;
	r.notes_read++;
}

static TuningField tuning_character(TuningReader &r, TuningField field, char c)
{
	uint32_t digit = static_cast<uint32_t>(c - '0');
	bool is_digit = digit < DECIMAL, is_blank = c == ' ' || c == '\t';

	switch (field) {
	case LINE_START:
		r.note = r.hertz = r.fraction = r.digits = 0;
		r.scale = 1;
		if (is_blank)
			return LINE_START;
		if (!is_digit)
			return COMMENT;
		/* fall through */
	case NOTE:
		if (is_digit) {
			r.note = r.note * DECIMAL + digit;
			return NOTE;
		}
		return is_blank || c == ',' ? GAP : COMMENT;
	case GAP:
		if (is_blank)
			return GAP;
		if (!is_digit)
			return COMMENT;
		/* fall through */
	case HERTZ:
		if (is_digit) {
			r.hertz = r.hertz * DECIMAL + digit;
			return HERTZ;
		}
		if (c == '.' || c == ',')
			return FRACTION;
		break;
	case FRACTION:
		if (is_digit) {
			if (r.digits == FRACTION_DIGITS_MAX)
				return FRACTION;
			if (r.digits == 1 && r.fraction == 0)
				r.zero_first = true;
			r.fraction = r.fraction * DECIMAL + digit;
			r.scale *= DECIMAL;
			if (++r.digits == THOUSANDTHS_DIGITS)
				r.thousandths_seen = true;
			return FRACTION;
		}
		break;
	case COMMENT:
		return COMMENT;
	}
	tuning_store(r);
	return COMMENT;
}

/* 1.11 saves a fraction as a count of thousandths, so .045 as ".45". Its files list every note and have
   fractions of three digits but none with a zero in front. */
static void tuning_correct_saved_by_1_11(const TuningReader &r)
{
	if (r.notes_read != MIDI_NOTE_COUNT || r.zero_first || !r.thousandths_seen)
		return;
	for (int note = 0; note < MIDI_NOTE_COUNT; note++) {
		float &f = note_frequency[note];
		float whole = static_cast<float>(static_cast<uint32_t>(f));

		for (int digits = r.digits_of[note]; digits != 0 && digits < THOUSANDTHS_DIGITS; digits++)
			f = whole + (f - whole) / DECIMAL;
	}
}

/* Reads a file into note_frequency; notes it does not list keep their frequency. Returns 0, or -1 when the
   file is missing. */
int tuning_table_load(int file)
{
	char path[TUNING_PATH_SIZE];
	FIL fil;
	TuningReader r = {};
	TuningField field = LINE_START;
	UINT got;

	snprintf(path, sizeof(path), str_ttables_tuningn_txt, file);
	if (f_open(&fil, path, FA_READ))
		return -1;
	do {
		char c;

		if (f_read(&fil, &c, 1, &got) != FR_OK || got != 1) {
			got = 0;
			c = '\n';
		}
		field = tuning_character(r, field, c);
		if (c == '\n' || c == '\r')
			field = LINE_START;
	} while (got == 1);
	tuning_correct_saved_by_1_11(r);
	return 0;
}

static bool write_text(FIL &file, const char *text)
{
	UINT length = strlen(text), written;

	return f_write(&file, text, length, &written) == FR_OK && written == length;
}

/* Writes a comment line (1.11 skips the first line of a file), then the 128 notes. Returns 0, or -1 when the
   file cannot be created or written. */
int tuning_table_save(int file)
{
	char path[TUNING_PATH_SIZE], line[TUNING_LINE_SIZE];
	FIL fil;

	snprintf(path, sizeof(path), str_ttables_tuningn_txt, file);
	if (f_open(&fil, path, FA_WRITE | FA_CREATE_ALWAYS))
		return -1;
	bool written = write_text(fil, "#Note Hz\n");

	for (int note = 0; note < MIDI_NOTE_COUNT && written; note++) {
		/* The fraction by itself: thousandths of a high note need more bits than a float has. */
		int whole = static_cast<int>(note_frequency[note]);
		int thousandths = static_cast<int>((note_frequency[note] - static_cast<float>(whole)) * THOUSANDTHS + 0.5f);

		if (thousandths == THOUSANDTHS) {
			whole++;
			thousandths = 0;
		}
		snprintf(line, sizeof(line), "%i %i.%03i\n", note, whole, thousandths);
		written = write_text(fil, line);
	}
	return f_sync(&fil) == FR_OK && written ? 0 : -1;
}

void tuning_send_all_notes()
{
	for (int note = 0; note < MIDI_NOTE_COUNT; note++)
		tuning_note_send_to_dsp(note);
}

int tuning_load_and_play(int file)
{
	int result = tuning_table_load(file);

	if (result == 0)
		tuning_send_all_notes();
	return result;
}
