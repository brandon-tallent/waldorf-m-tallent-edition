/* The ARP page: the header with the clock source, and the beat. */
#include <stdio.h>
#include "arp_midi.h"
#include "display.h"
#include "host_constants.h"
#include "host_data.h"
#include "host_update.h"
#include "lcd_frame.h"
#include "micros.h"
#include "midi.h"
#include "sound_edit_consts.h"
#include "sound_edit_ui.h"
#include "ui.h"

enum {
	TEXT_HEIGHT = 18,
	SOURCE_X = 120,
	SOURCE_CLEAR_X = 10,
	SOURCE_CLEAR_WIDTH = 220,
	SOURCE_TEXT_SIZE = 12,
	RIGHT_X = 300,
	TRANSPORT_CLEAR_X = 235,
	TRANSPORT_CLEAR_WIDTH = 75,
	TEMPO_CLEAR_WIDTH = 65,
	HEADER_Y = 1,		/* from the top of the main view */
	TEMPO_Y = 81,
	/* The beat lamp lies in one tile of the frame, left of three digits of tempo. */
	LAMP_X = 229,
	LAMP_Y = 88,
	LAMP_RADIUS = 4,
	LAMP_US = 100000,

	US_PER_TENTH = 600000000,	/* a beat at a tenth of a BPM */
	KEEP_TENTHS = 7,		/* an external tempo this near to the number on the page leaves it */
	TEMPO_TEXT_SIZE = 8,
};

FEATURE_RAM static struct {
	bool lit;
	uint32_t external;	/* the clock the header names */
	uint32_t since;		/* microseconds */
} lamp;

FEATURE_RAM static uint32_t tempo;	/* the BPM in the header; 0: none */

/* The BPM of the clock in use: the internal one while it runs, an external one while it arrives. */
static uint32_t tempo_in_use()
{
	if (!midi_clock.external)
		return midi_clock.running ? midi_clock.tempo_bpm : 0;
	uint32_t beat = midi_clock_beat_us();

	if (!beat)
		return 0;
	int tenths = (US_PER_TENTH + beat / 2) / beat;
	int off = tenths - static_cast<int>(10 * tempo);

	return off > -KEEP_TENTHS && off < KEEP_TENTHS ? tempo : (tenths + 5) / 10;
}

/* With Auto the header also names the clock in use. 1.11 showed the tempo only after a Start, cut to whole BPM. */
void main_view_header_draw(void *main_view)
{
	MainView *view = static_cast<MainView *>(main_view);
	LcdBus *d = view->display;
	int y = view->y + HEADER_Y;
	char source[SOURCE_TEXT_SIZE], bpm[TEMPO_TEXT_SIZE];

	lamp.external = midi_clock.external;
	snprintf(source, sizeof source, midi_clock.automatic ? "%s (%s)" : "%s", view->clock_source.bytes,
		 lamp.external ? str_ext : str_int);
	lcd_hold();
	lcd_fill_rect(d, SOURCE_CLEAR_X, y, SOURCE_CLEAR_WIDTH, TEXT_HEIGHT, COLOR_BLACK);
	lcd_text_din16(SOURCE_X, y, str_midiclock, COLOR_LIGHT_YELLOW, 0, WIDGET_ALIGN_RIGHT);
	lcd_text_din16(SOURCE_X, y, source, COLOR_GOLD, 0, WIDGET_ALIGN_LEFT);
	lcd_fill_rect(d, TRANSPORT_CLEAR_X, y, TRANSPORT_CLEAR_WIDTH, TEXT_HEIGHT, COLOR_BLACK);
	lcd_text_din16(RIGHT_X, y, view->transport_text.bytes, view->transport_running ? COLOR_LIGHT_YELLOW : COLOR_GOLD, 0,
		       WIDGET_ALIGN_RIGHT);
	y = view->y + TEMPO_Y;
	lcd_fill_rect(d, TRANSPORT_CLEAR_X, y, TEMPO_CLEAR_WIDTH, TEXT_HEIGHT, COLOR_BLACK);
	if (tempo) {
		snprintf(bpm, sizeof bpm, fmt_3i_space, static_cast<int>(tempo));
		lcd_text_din16(RIGHT_X, y, bpm, COLOR_GOLD, 0, WIDGET_ALIGN_RIGHT);
	}
	lcd_release();
}

/* The page is on the display, and the Screen Task is not about to draw it. */
static bool page_shown()
{
	return ui_task_ctx.root == &sound_edit_page && stat_flags.kind == GRAPH_ARP && !stat_flags.full_redraw &&
	       !stat_flags.data_changed && !update_active();
}

static void lamp_set(bool lit)
{
	MainView &view = stat_flags;

	lamp.lit = lit;
	lamp.since = micros_since_boot();
	if (!page_shown())
		return;
	lcd_hold();
	if (lit)
		lcd_fill_circle(view.display, LAMP_X, view.y + LAMP_Y, LAMP_RADIUS, COLOR_YELLOW);
	else
		lcd_fill_rect(view.display, LAMP_X - LAMP_RADIUS, view.y + LAMP_Y - LAMP_RADIUS, 2 * LAMP_RADIUS + 1,
			      2 * LAMP_RADIUS + 1, COLOR_BLACK);
	lcd_release();
}

/* 1.11 cleared the three texts and drew them again on the LCD with every beat. */
void arp_page_beat(void *main_view)
{
	if (page_shown())
		main_view_header_draw(main_view);
	lamp_set(midi_clock.running);
}

void arp_page_check()
{
	if (lamp.lit && static_cast<uint32_t>(micros_since_boot()) - lamp.since >= LAMP_US)
		lamp_set(false);
	uint32_t in_use = tempo_in_use();
	bool changed = in_use != tempo || lamp.external != midi_clock.external;

	tempo = in_use;
	if (changed && page_shown()) {
		clock_header_text_build(&stat_flags);
		main_view_header_draw(&stat_flags);
	}
}
