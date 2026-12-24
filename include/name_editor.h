/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include "ui.h"

enum NameEditorLimits {
	NE_NAME_COPY_LEN = 31,
	NE_MARKER_LENGTH = 22,
	NE_LABEL_SIZE = 20,
};

class NameEditor : public Page {
public:
	// methods of NameEditor
	void handle_event(int code, int value, int type) override LABEL(name_editor_event);
	void leave() override LABEL(hint_text_clear);
	void enter() override LABEL(param_slots_reset);
	void open() override LABEL(hint_text_from_buffer);
	char undo[NE_NAME_COPY_LEN];	/* +4: scratch copy of the name; the character setters edit it */
	char reserved35;
	char marker[NE_MARKER_LENGTH];	/* +36: cursor marker line ("-" under the cursor) */
	char reserved58[10];
	char labels[4][NE_LABEL_SIZE];	/* +68: row labels */
	char name[NE_NAME_COPY_LEN];	/* +148: name being edited */
	char reserved179;
	char marker_copy[NE_NAME_COPY_LEN]; /* +180 */
	char reserved211;
	uint16_t cursor;		/* +212: 0..21 */
	uint16_t letter;		/* +214: index into kbd_chars_upper / kbd_chars_lower */
	uint16_t letter_upper;		/* +216: 1 = upper case */
	uint16_t digit;			/* +218: index into kbd_chars_digits / kbd_chars_symbols */
	uint16_t symbols;		/* +220: 1 = symbols instead of digits */
	uint16_t edit_func;		/* +222: 0 delete, 1 replace with space, 2 insert space */
	uint8_t *widgets;		/* +224: the widget block */
};

static_assert(sizeof(NameEditor) == 228, "NameEditor");
static_assert(__builtin_offsetof(NameEditor, name) == 148, "NameEditor");
static_assert(__builtin_offsetof(NameEditor, cursor) == 212, "NameEditor");
