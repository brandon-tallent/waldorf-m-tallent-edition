/* The envelopes of the ENV page, with the times and the curves of the DSP. The width of a stage goes with the square root of
   its time, so that one of some milliseconds still shows beside one of seconds. The stage that lasts as long as the key has
   a sixth of the width or more: a quick envelope leaves it the rest. 1.11 drew straight lines, as wide as the value of the
   parameter. The code of the host has no floating point. */
#include "effect_slot.h"
#include "envelope_stages.h"
#include "host_constants.h"
#include "host_data.h"
#include "screens.h"
#include "sound_edit_ui.h"
#include "ui_views.h"

using namespace k;

enum {
	LEFT = 10,
	COLUMNS = 300,
	PART = 16,			/* positions count sixteenths of a column */
	WIDTH = COLUMNS * PART,
	ROOM = WIDTH * 5 / 6,		/* without the least width of the held stage */
	FLOOR = 86,			/* the line of level 0 */
	PIXELS = 82,			/* from there to level 1 */
	LABEL_Y = 89,
	LABEL_WIDTH = 56,		/* with a gap; the least width of the held stage has room for it */
	FULL_WEIGHT = 2263,		/* four stages of two seconds take all of the room */
	LOOPS_SHOWN = 3,
	LOCK_WIDTH = 32,
};

FEATURE_RAM static bool curves_shown;	/* the sub-page of the curves */

/* Goes through the columns of pixels. One is drawn when it is left, with all the heights that the curve had in it: a peak
   keeps its height, however thin it is. */
struct Pen {
	const MainView *view;
	int at, level, low, high;

	void draw(const Stage &s, int to)
	{
		int from = at, first = level;

		do {
			int step = PART - at % PART;

			at += step < to - at ? step : to - at;
			level = stage_level(first, s, at - from, to - from);
			int height = level * PIXELS >> LEVEL_BITS;

			low = height < low ? height : low;
			high = height > high ? height : high;
			if (at != from && at % PART == 0) {
				int x = view->x + LEFT - 1 + at / PART, y = view->y + FLOOR;

				lcd_draw_vline(view->display, x, y - low, low, COLOR_GOLD);
				lcd_draw_vline(view->display, x, y - high, high - low + 1, COLOR_YELLOW);
				low = high = height;
			}
		} while (at < to);
	}
	void draw(const Stages &s, int width)
	{
		for (int i = 0; i < s.count; i++)
			draw(s.stage[i], at + s.stage[i].weight * width / s.weight);
	}
};

bool envelope_picture_draw(MainView *view, int kind)
{
	if (kind < GRAPH_AMP_ENV || kind > GRAPH_FREE_ENV)
		return false;

	Envelope e;

	envelope_read(part_records[part_state[SEL_PART]].params, kind, e);
	uint32_t scale = e.stages.weight > FULL_WEIGHT ? e.stages.weight : FULL_WEIGHT;
	int held_width = WIDTH - e.stages.weight * ROOM / scale;

	lcd_fill_rect(view->display, view->x, view->y, view->width, view->height, COLOR_BLACK);
	Pen pen = {view, 0, 0, 0, 0};
	int lock_x = LEFT;

	for (int i = 0; i < e.stages.count; i++) {
		const Stage &s = e.stages.stage[i];

		if (i != e.held) {
			pen.draw(s, pen.at + (s.weight * ROOM + scale - 1) / scale);
			continue;
		}
		int end = pen.at + held_width;

		for (int n = 0; n < LOOPS_SHOWN; n++)
			pen.draw(e.loop, held_width / LOOPS_SHOWN);
		pen.draw(s, end);
		int x = LEFT + end / PART;

		picture_ruler(view, x);
		if (x < LEFT + LOCK_WIDTH + LABEL_WIDTH)	/* the label is there */
			lock_x = LEFT + COLUMNS - LOCK_WIDTH;
		lcd_draw_glyph_string(view->display, x - LABEL_WIDTH, view->y + LABEL_Y, str_note_off, &font_main, COLOR_YELLOW,
				      COLOR_BLACK);
	}
	if (curves_shown && part_records[part_state[SEL_PART]].params[SP_CURVE_LOCK] != 0)
		lcd_draw_glyph_string(view->display, lock_x, view->y + LABEL_Y, "LOCK", &font_main, COLOR_YELLOW, COLOR_BLACK);
	return true;
}

bool envelope_picture_choose(MainView *view, const PartRecord *, int kind)
{
	if (kind < GRAPH_AMP_ENV || kind > GRAPH_FREE_ENV)
		return false;
	view->kind = kind;
	view->drawn = 0;
	return true;
}

/* ---- the ENV page ---- */

void EnvPage::update_graph()
{
	/* The last one is the sub-page with the parameters that the envelopes share. */
	static const uint8_t kinds[] = {GRAPH_FILTER_ENV, GRAPH_AMP_ENV, GRAPH_WAVE_ENV, GRAPH_FREE_ENV, GRAPH_AMP_ENV};
	enum { OLD_GROUP = 33, GROUP = 34 };	/* page bytes: the envelope of the sub-page before and of this one */
	int group = at<uint8_t>(this, GROUP);

	if (group != at<uint8_t>(this, OLD_GROUP))
		main_view_text_build(sound_edit_page.main_view, &part_records[part_state[SEL_PART]], kinds[group]);
}

void EnvPage::param_changed(int param)
{
	if ((param >= SP_AENV_ATTACK && param <= SP_FREEENV_RELEASE_LEVEL) || is_curve_param(param))
		sound_edit_page.main_view->drawn = 0;
}

bool env_curves_set_subpage(SectionPage *page, unsigned subpage)
{
	enum {
		CURVES_SUBPAGE = 18,		/* 1.11 has eighteen */
		SLOTS = 4,
		OLD_GROUP = 33, GROUP = 34, SHARED = 4,
	};

	at<uint32_t>(page, PAGE_SUBPAGE_COUNT) = CURVES_SUBPAGE + 1;
	if (curves_shown != (subpage == CURVES_SUBPAGE)) {
		curves_shown = !curves_shown;
		sound_edit_page.main_view->drawn = 0;	/* LOCK comes or goes */
	}
	if (!curves_shown)
		return false;
	page_set_title(page, "ENV Curves");
	static const int16_t bound[SLOTS] = {SP_ATTACK_CURVE, SP_DECAY_CURVE, SP_NONE, SP_CURVE_LOCK};

	for (int slot = 0; slot < SLOTS; slot++)
		page_bind_slot(page, slot, bound[slot]);
	at<uint8_t>(page, OLD_GROUP) = at<uint8_t>(page, GROUP);
	at<uint8_t>(page, GROUP) = SHARED;
	at<uint32_t>(page, PAGE_SUBPAGE) = subpage;
	page->update_graph();
	screen_queue_post_update();
	return true;
}
