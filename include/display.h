/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "host_data.h"
#include "pin.h"

/* The main display object (`lcd`, 8-bit parallel bus; widget +12 points at it). */
struct LcdBus {
	LcdBus();
	Pin data;			/* +0: the first of the eight data pins */
	Pin cs;				/* +8 */
	Pin rs;				/* +16 */
	Pin wr;				/* +24 */
	Pin rd;				/* +32 */
	Pin reset;			/* +40 */
	uint32_t bus_shift;		/* +48: bit position of the data byte in the port */
	mcu::GPIO_Registers::Block *bus_port;	/* +52 */
	uint16_t reserved56;		/* 0xfd55. UNKNOWN: reader */
	uint16_t reserved58;		/* 0x4000. UNKNOWN: reader */
	uint32_t reserved60;
	mcu::Timer *backlight_timer;	/* +64 */
	mcu::Timer_Channel *backlight_channel;	/* +68: the backlight PWM, also set by the brightness parameter */
};

static_assert(__builtin_offsetof(LcdBus, bus_port) == 52, "LcdBus");
static_assert(sizeof(LcdBus) == 72, "LcdBus");

enum LcdCommand {
	LCD_CMD_RAMWR = 0x2c,
};

extern LcdBus lcd;

/* RGB565 colours of the UI. */
enum Color : uint16_t {
	COLOR_BLACK = 0x0000,
	COLOR_WHITE = 0xffff,
	COLOR_RULE = 0x8410,	/* grey separator lines */
	COLOR_GOLD = 0xdb20,
	COLOR_YELLOW = 0xff60,
	COLOR_LIGHT_YELLOW = 0xfe65,
	COLOR_LIGHT_GREY = 0xdefb,
	COLOR_INACTIVE = 0x6b4d,	/* encoder cell text of a parameter the oscillator mode does not use */
};

/* A fixed-cell bitmap font: the cell size and the bits of one row of a glyph (set bit = foreground). */
class BitmapFont {
public:
	virtual int cell_width() = 0;
	virtual int cell_height() = 0;
	virtual int glyph_row(int glyph, int row) = 0;
};

/* LCD bus and primitives. */
void lcd_write_bytes(LcdBus *d, const uint8_t *bytes, int count) LABEL(lcd_write_bytes);

void lcd_set_window(LcdBus *d, int x0, int y0, int x1, int y1) LABEL(lcd_set_window);

void lcd_draw_glyph_string(LcdBus *d, int x, int y, const char *text, BitmapFont *font,
			   uint32_t foreground, uint32_t background) LABEL(lcd_draw_glyph_string);

void lcd_fill_rect(LcdBus *d, int x, int y, int width, int height, uint32_t color) LABEL(lcd_fill_rect);
void lcd_draw_vline(LcdBus *d, int x, int y, int length, uint32_t color) LABEL(lcd_draw_vline);
void lcd_draw_hline(LcdBus *d, int x, int y, int length, uint32_t color) LABEL(lcd_draw_hline);
void lcd_draw_pixel(LcdBus *d, int x, int y, uint32_t color) LABEL(lcd_draw_pixel);
void lcd_fill_circle(LcdBus *d, int cx, int cy, int radius, uint32_t color) LABEL(lcd_fill_circle);
void lcd_draw_line(LcdBus *d, int x0, int y0, int x1, int y1, uint32_t color) LABEL(lcd_draw_line);
void lcd_draw_line_from_x240(LcdBus *d, int y0, int x1, int y1) LABEL(lcd_draw_line_from_x240);
void lcd_text_din16(int x, int y, const char *text, int color, int unused, int align) LABEL(lcd_text_din16);
