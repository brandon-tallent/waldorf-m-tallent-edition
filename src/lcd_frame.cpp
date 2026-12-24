/* The shadow frame: one palette index per pixel, 16 x 16 pixel tiles marked when drawn, and the flush
   that sends a marked tile only when its pixels differ from what it last sent. A widget that clears its
   rectangle and draws the same text again sends nothing; one that changes sends its final pixels once. */
#include <string.h>
#include "feature.h"
#include "lcd_frame.h"
#include "panel_settings.h"
#include "screens.h"
#include "ui.h"

enum {
	TILE = 16,
	TILES_X = FRAME_WIDTH / TILE,
	TILES_Y = FRAME_HEIGHT / TILE,
	TILE_COUNT = TILES_X * TILES_Y,
	PALETTE_SIZE = 256,
	/* Rows above .bss (the linker script checks the room); the rest come from the FreeRTOS heap. */
	TOP_ROWS = 195,
	BOTTOM_ROWS = FRAME_HEIGHT - TOP_ROWS,
	PIXEL_BYTES = 2,
	LINE_START_X = 240,
	LINE_DOT = 2,
	RULE_TITLE_Y = 22,
	RULE_LIST_Y = 59,
	FRAME_MS = 40,			/* between two drawings */
};

static const uint32_t HASH_START = 2166136261u;	/* FNV-1a */
static const uint32_t HASH_PRIME = 16777619u;

FEATURE_RAM static uint8_t frame_top[TOP_ROWS * FRAME_WIDTH];
FEATURE_RAM static struct {
	uint8_t *bottom;
	unsigned palette_count;		/* colours after the first, which is black */
	unsigned last_index;
	unsigned hold;			/* lcd_hold nesting */
	bool ready;
	volatile bool sending;		/* the Screen Task is using the LCD bus */
	volatile bool redraw_wanted, update_wanted;	/* for the Screen Task */
	volatile uint8_t blank_y, blank_height;		/* rows of the value bar; height 0: none */
	uint16_t palette[PALETTE_SIZE];
	/* Tiles drawn by the Screen Task and by other tasks: bytes, set and cleared without a lock. */
	uint8_t dirty_screen[TILE_COUNT];
	uint8_t dirty_other[TILE_COUNT];
	uint8_t sent[TILE_COUNT];	/* hash holds what the LCD shows */
	uint32_t hash[TILE_COUNT];
} frame;

BaseType_t screen_task_create(TaskFunction_t entry, const char *name, uint16_t stack_words, UBaseType_t priority,
			      TaskHandle_t *handle)
{
	frame.bottom = static_cast<uint8_t *>(pvPortMalloc(BOTTOM_ROWS * FRAME_WIDTH));
	memset(frame.bottom, 0, BOTTOM_ROWS * FRAME_WIDTH);
	sound_edit_layout();
	lfo_leds_release();
	return task_create(entry, name, stack_words, priority, handle);
}

static bool in_screen_task()
{
	return pxCurrentTCB == ui_task_ctx.task;
}

static uint8_t *frame_row(int y)
{
	return y < TOP_ROWS ? frame_top + y * FRAME_WIDTH : frame.bottom + (y - TOP_ROWS) * FRAME_WIDTH;
}

/* The palette index of an RGB565 colour, added on first use. The UI uses a few dozen colours; past 256
   a new colour draws as black. */
static uint8_t frame_index(uint32_t color)
{
	uint16_t c = static_cast<uint16_t>(color);
	unsigned i = frame.last_index;

	if (frame.palette[i] == c)
		return static_cast<uint8_t>(i);
	/* The App task can draw while the Screen Task searches. */
	__asm__ volatile("cpsid i" ::: "memory");
	for (i = 0; i <= frame.palette_count && frame.palette[i] != c; i++)
		;
	if (i > frame.palette_count) {
		if (i < PALETTE_SIZE) {
			frame.palette[i] = c;
			frame.palette_count = i;
		} else {
			i = 0;
		}
	}
	__asm__ volatile("cpsie i" ::: "memory");
	frame.last_index = i;
	return static_cast<uint8_t>(i);
}

/* Fills the on-screen part of a rectangle and marks its tiles. */
static void frame_fill(int x, int y, int width, int height, uint32_t color)
{
	int x1 = x + width < FRAME_WIDTH ? x + width : FRAME_WIDTH;
	int y1 = y + height < FRAME_HEIGHT ? y + height : FRAME_HEIGHT;

	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;
	if (x >= x1 || y >= y1)
		return;
	uint8_t index = frame_index(color);
	uint8_t *dirty = in_screen_task() ? frame.dirty_screen : frame.dirty_other;

	for (int row = y; row < y1; row++)
		memset(frame_row(row) + x, index, x1 - x);
	for (int ty = y / TILE; ty <= (y1 - 1) / TILE; ty++)
		memset(dirty + ty * TILES_X + x / TILE, 1, (x1 - 1) / TILE - x / TILE + 1);
}

/* A primitive has drawn. The Screen Task sends after each message, another task now. */
static void drawn()
{
	if (frame.hold == 0 && !in_screen_task())
		lcd_flush();
}

void lcd_hold()
{
	if (!in_screen_task())
		frame.hold++;
}

void lcd_release()
{
	if (!in_screen_task() && --frame.hold == 0)
		lcd_flush();
}

/* ---- the primitives ---- */

void lcd_fill_rect(LcdBus *, int x, int y, int width, int height, uint32_t color)
{
	frame_fill(x, y, width, height, color);
	drawn();
}

void lcd_draw_vline(LcdBus *d, int x, int y, int length, uint32_t color)
{
	lcd_fill_rect(d, x, y, 1, length, color);
}

void lcd_draw_hline(LcdBus *d, int x, int y, int length, uint32_t color)
{
	lcd_fill_rect(d, x, y, length, 1, color);
}

void lcd_draw_pixel(LcdBus *d, int x, int y, uint32_t color)
{
	lcd_fill_rect(d, x, y, 1, 1, color);
}

/* A zero-terminated string in a bitmap font, one cell after another to the right: the background, then
   the set bits of each row. */
void lcd_draw_glyph_string(LcdBus *, int x, int y, const char *text, BitmapFont *font, uint32_t foreground,
			   uint32_t background)
{
	int width = font->cell_width(), height = font->cell_height();
	int cells = static_cast<int>(strlen(text));

	frame_fill(x, y, cells * width, height, background);
	uint8_t index = frame_index(foreground);

	for (int i = 0; i < cells * width; i += width, text++) {
		for (int row = 0; row < height; row++) {
			unsigned bits = font->glyph_row(static_cast<uint8_t>(*text), row);

			if (static_cast<unsigned>(y + row) >= FRAME_HEIGHT)
				continue;
			for (int px = x + i; bits != 0 && px < x + i + width; px++, bits >>= 1)
				if ((bits & 1) && static_cast<unsigned>(px) < FRAME_WIDTH)
					frame_row(y + row)[px] = index;
		}
	}
	drawn();
}

/* The golden lines of the VCA page, from (240, y0) to (x1, y1), drawn with a dot two pixels square. */
void lcd_draw_line_from_x240(LcdBus *d, int y0, int x1, int y1)
{
	for (int dot = 0; dot < LINE_DOT * LINE_DOT; dot++) {
		int dx = dot % LINE_DOT, dy = dot / LINE_DOT;

		lcd_draw_line(d, LINE_START_X + dx, y0 + dy, x1 + dx, y1 + dy, COLOR_GOLD);
	}
}

/* ---- the LCD ---- */

void lcd_frame_start(LcdBus *d, int x, int y, int width, int height, uint32_t color)
{
	lcd_fill_rect(d, x, y, width, height, color);
	frame.ready = true;
	lcd_flush();
}

void screen_queue_post_redraw()
{
	frame.redraw_wanted = true;
}

void screen_queue_post_update()
{
	frame.update_wanted = true;
}

void value_bar_blank(LcdBus *, int, int y, int, int height, uint32_t)
{
	frame.blank_y = y;
	frame.blank_height = height;
}

void screen_task_run()
{
	const void *shown = nullptr;

	frame.redraw_wanted = true;
	for (;;) {
		bool redraw = frame.redraw_wanted;

		if (!redraw && !frame.update_wanted) {
			vTaskDelay(1);
			continue;
		}
		/* Only what was seen: the App task can ask between the two lines. */
		if (redraw)
			frame.redraw_wanted = false;
		frame.update_wanted = false;
		int blank = frame.blank_height;

		frame.blank_height = 0;
		WidgetBase *root = static_cast<WidgetBase *>(ui_task_ctx.root);

		if (!root)
			continue;
		/* Another screen: from black, whatever the last one left, with the two rules the lists of 1.11 only
		   show because the sound page drew them. A popup lies on the screen before it. */
		if (root != shown && root != &popup_window) {
			frame_fill(0, 0, FRAME_WIDTH, FRAME_HEIGHT, COLOR_BLACK);
			frame_fill(0, RULE_TITLE_Y, FRAME_WIDTH, 1, COLOR_RULE);
			frame_fill(0, RULE_LIST_Y, FRAME_WIDTH, 1, COLOR_RULE);
			redraw = true;
		} else if (blank && root == &sound_edit_page) {
			frame_fill(0, frame.blank_y, FRAME_WIDTH, blank, COLOR_BLACK);
		}
		shown = root;
		/* draw() makes the next update() do nothing: 1.11 always had one queued behind it. Here that one is
		   part of the redraw, so the update after a redraw always runs, and the next change shows. */
		bool name_drawn = root == &sound_edit_page && (redraw || sound_edit_page.sound_name.dirty);

		if (redraw)
			root->draw();
		root->update();
		if (name_drawn)
			sound_edit_readout_on_top();
		lcd_flush();
		vTaskDelay(FRAME_MS);
	}
}

/* Takes the tile's marks and tells whether its pixels differ from what it last sent. The marks are
   cleared before the pixels are read, so a task drawing meanwhile marks it again. Another task's flush
   takes only the tiles that task drew: what the Screen Task has half drawn stays off the LCD unless
   it shares a tile with them. */
static bool tile_changed(int tile, bool screen)
{
	bool marked = frame.dirty_other[tile] || (screen && frame.dirty_screen[tile]);

	if (!marked)
		return false;
	frame.dirty_other[tile] = 0;
	if (screen)
		frame.dirty_screen[tile] = 0;
	int x = (tile % TILES_X) * TILE, y = (tile / TILES_X) * TILE;
	uint32_t hash = HASH_START;

	for (int row = y; row < y + TILE; row++) {
		const uint8_t *p = frame_row(row) + x;

		for (int i = 0; i < TILE; i++)
			hash = (hash ^ p[i]) * HASH_PRIME;
	}
	if (frame.sent[tile] && frame.hash[tile] == hash)
		return false;
	frame.hash[tile] = hash;
	frame.sent[tile] = 1;
	return true;
}

static void send_command(uint8_t command)
{
	lcd.rs.low();
	lcd_write_bytes(&lcd, &command, 1);
	lcd.rs.high();
}

/* Sends the tiles first .. last of tile row ty as one window. */
static void send_tiles(int ty, int first, int last)
{
	uint8_t bytes[FRAME_WIDTH * PIXEL_BYTES];
	int x0 = first * TILE, x1 = (last + 1) * TILE - 1, y0 = ty * TILE;

	lcd_set_window(&lcd, x0, y0, x1, y0 + TILE - 1);
	send_command(LCD_CMD_RAMWR);
	for (int row = y0; row < y0 + TILE; row++) {
		const uint8_t *p = frame_row(row);
		uint8_t *out = bytes;

		for (int x = x0; x <= x1; x++) {
			uint16_t c = frame.palette[p[x]];

			*out++ = static_cast<uint8_t>(c >> 8);
			*out++ = static_cast<uint8_t>(c);
		}
		lcd_write_bytes(&lcd, bytes, static_cast<int>(out - bytes));
	}
}

/* The App task runs over the Screen Task: it waits until a window the Screen Task has open is done. The
   Screen Task never finds the bus taken. */
static void take_bus(bool screen)
{
	while (!screen && frame.sending)
		vTaskDelay(1);
	frame.sending = screen;
}

void lcd_flush()
{
	if (!frame.ready)
		return;
	bool screen = in_screen_task();

	take_bus(screen);
	for (int ty = 0; ty < TILES_Y; ty++) {
		int first = -1;

		for (int tx = 0; tx <= TILES_X; tx++) {
			bool changed = tx < TILES_X && tile_changed(ty * TILES_X + tx, screen);

			if (changed && first < 0)
				first = tx;
			if (!changed && first >= 0) {
				send_tiles(ty, first, tx - 1);
				first = -1;
			}
		}
	}
	frame.sending = false;
}

void lcd_frame_command(uint8_t command, const uint8_t *data, unsigned count)
{
	if (!frame.ready)
		return;
	take_bus(in_screen_task());
	send_command(command);
	lcd_write_bytes(&lcd, data, static_cast<int>(count));
	frame.sending = false;
}
