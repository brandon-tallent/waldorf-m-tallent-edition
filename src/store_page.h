/* The Store page. */
#pragma once
#include <stddef.h>
#include "feature.h"
#include "ui.h"

/* The slot chosen for a sound (bank, sound) and for an arrangement, and the slots they came from. */
struct StorePage : Page {
	uint8_t reserved4[256];
	int16_t bank, sound, arrangement;	/* +260; all count from 0 */
	int16_t from_bank, from_sound, from_arrangement;
	uint8_t elsewhere;			/* +272: the chosen slot is not the one it came from */
};
static_assert(offsetof(StorePage, bank) == 260, "StorePage");
static_assert(offsetof(StorePage, elsewhere) == 272, "StorePage");

/* Sees every event of the page first; true when it is done. */
bool store_page_event(StorePage *page, int code, int value, int type) LABEL(store_page_event);
/* The sound or the arrangement was written; a negative result is an error. */
void store_page_stored(StorePage *page, int result) LABEL(store_page_stored);
/* Reads the name in the chosen slot and shows it, with the question above it. */
void store_page_show_slot(StorePage *page) LABEL(store_page_show_slot);

/* The question for the slot a sound or an arrangement came from, and for any other. */
extern const char str_store_sound[], str_store_arrangement[], str_replace_sound[], str_replace_arrangement[];
