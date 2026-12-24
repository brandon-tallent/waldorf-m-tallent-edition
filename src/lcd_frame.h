/* The shadow frame: the drawing primitives write into it, and the pixels that changed go to the LCD. */
#pragma once
#include <stdint.h>
#include "display.h"
#include "feature.h"

enum {
	FRAME_WIDTH = 320,
	FRAME_HEIGHT = 240,
};

/* Creates the Screen Task with the frame behind it (all black, nothing sent) and the screen layout set. */
BaseType_t screen_task_create(TaskFunction_t entry, const char *name, uint16_t stack_words, UBaseType_t priority,
			      TaskHandle_t *handle) LABEL(screen_task_create);
/* The LCD controller is set up: fills the screen and sends every tile. */
void lcd_frame_start(LcdBus *d, int x, int y, int width, int height, uint32_t color) LABEL(lcd_frame_start);
/* The Screen Task after it has set the LCD up: draws or updates the bound screen on request, at most every
   40 ms. */
void screen_task_run() LABEL(screen_task_run) __attribute__((noreturn));

/* The value bar has been shown for its time: the Screen Task blanks these rows with the update that follows. 1.11 drew
   them black from the App task, and the Screen Task, halfway through the bar, went on over them. */
void value_bar_blank(LcdBus *d, int x, int y, int width, int height, uint32_t color) LABEL(value_bar_blank);

/* Sends the tiles whose pixels differ from what the LCD shows: from the Screen Task every drawn tile,
   from another task the tiles that task drew. Does nothing before lcd_frame_start. */
void lcd_flush() LABEL(lcd_flush);

/* Outside the Screen Task each primitive is sent at once, except between these two: a popup's
   background and text reach the LCD in one piece. */
void lcd_hold() LABEL(lcd_hold);
void lcd_release() LABEL(lcd_release);

/* Sends a controller command and its parameters between flushes. */
void lcd_frame_command(uint8_t command, const uint8_t *data, unsigned count);
