/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "label.h"
#include "host_constants.h"
#include "ram.h"
#include "part_record.h"
#include "sound.h"
#include "dsp_link.h"
#include "transfer.h"
#include "storage.h"
#include "ui.h"
#include "display.h"
#include "micros.h"
#include "storage_api.h"
#include "sysex_send.h"
#include "sound_titles.h"
#include "lfo_led.h"

/* Storage, DSP link and views called from several files. */
void sound_view_refresh_titles(void *view, uint32_t publish_lfo) LABEL(sound_view_refresh_titles);

/* Sound and Multi slot storage, the name editor and the screen queue. */
void sound_view_select_page(void *view, uint32_t page) LABEL(sound_view_select_page);

/* Row `row` of a settings page shows Global parameter `param`: its name and value. */
void system_page_row_set(void *page, uint32_t row, uint32_t param) LABEL(system_page_row_set);

void sound_view_show_sound_name(void *view) LABEL(sound_view_show_sound_name);
/* The Recall row in Single mode, from the bank, the sound and the name in the view. */
void sound_view_recall_draw(void *view) LABEL(sound_view_recall_draw);
void part_assign_sound(void *page, int bank, int sound, int part) LABEL(part_assign_sound);

/* The views hold their widgets as raw objects; these overloads pass them on to the typed functions of ui.h. */
static inline void ui_set_text(void *widget, const char *text)
{
	ui_set_text(static_cast<LabelWidget *>(widget), text);
}

static inline void list_page_mark_row(void *page)
{
	list_page_mark_row(static_cast<ListPage *>(page));
}

/* System menu helpers: popup, input, storage, tuning and DSP link. */
void widget_clear(void *panel) LABEL(widget_clear);
