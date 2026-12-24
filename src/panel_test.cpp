/* The panel test, run in place of the instrument while the Global parameter Test mode is on. Four
   steps: every button, every encoder push, every encoder turn, both ends of every pot. The first use
   of a control toggles its LED; the two LFO LEDs follow the encoder steps and the pots. Shift with
   Cancel ends it early. */
#include <string.h>
#include "feature.h"
#include "app_task.h"
#include "global_param.h"
#include "midi.h"
#include "panel.h"
#include "storage_files.h"
#include "ui.h"

enum {
	BUTTON_CANCEL = 8,
	BUTTON_SHIFT = 10,
	BUTTON_PREV = 14,
	BUTTON_NEXT = 15,
	BUTTON_ENV_SELECT = 17,
	ENV_SELECT_LEDS = 5,	/* one press for each */
	PUSH_FIRST = 19,	/* code of the first encoder push */
	LED_BLINKING = 2,
	POT_END = 1023,
	CONTROLS_MAX = 25,
	POPUP_TITLE = 16, POPUP_STEP = 68, POPUP_HINT = 120,
};

struct Step {
	const char *title, *hint;
	const uint8_t *leds;	/* the LED of each control */
	uint8_t event, first, count;
	uint8_t uses;		/* times each control has to be used */
};

static const uint8_t button_leds[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18 };
static const uint8_t env_select_leds[ENV_SELECT_LEDS] = { 24, 17, 23, 22, 21 };
static const uint8_t push_leds[] = { 8, 9, 10, 11, 25, 26, 19, 20, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7, 27 };
static const uint8_t turn_leds[] = { 8, 9, 21, 22, 10, 11, 23, 24, 18, 17, 19, 20, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5,
	6, 7, 27 };
static const uint8_t pot_leds[] = { 2, 3, 4, 5, 0, 1, 21, 24, 23, 22, 7, 8, 11, 10, 9, 13, 12, 16, 20, 6 };

static const Step steps[] = {
	{ S(str_panel_test_phase0), S(str_panel_test_press_btns), button_leds, UI_EVT_BUTTON, 0, sizeof button_leds, 1 },
	{ S(str_panel_test_phase1), S(str_panel_test_push_encs), push_leds, UI_EVT_BUTTON, PUSH_FIRST, sizeof push_leds, 1 },
	{ S(str_panel_test_phase2), S(str_panel_test_turn_encs), turn_leds, UI_EVT_ENCODER, 0, sizeof turn_leds, 1 },
	{ S(str_panel_test_phase3), S(str_panel_test_turn_pots), pot_leds, UI_EVT_POT, 0, sizeof pot_leds, 2 },
};

static void show(const char *step, const char *hint)
{
	uint8_t *popup = reinterpret_cast<uint8_t *>(&popup_window);

	ui_set_text(reinterpret_cast<LabelWidget *>(popup + POPUP_TITLE), S(str_panel_test_title));
	ui_set_text(reinterpret_cast<LabelWidget *>(popup + POPUP_STEP), step);
	ui_set_text(reinterpret_cast<LabelWidget *>(popup + POPUP_HINT), hint);
	screen_queue_post_redraw();
}

/* Runs one step; false when Shift with Cancel ended the test. */
static bool run_step(const Step &step, uint8_t lit[PANEL_LED_COUNT])
{
	bool buttons = step.leds == button_leds, moves = step.event != UI_EVT_BUTTON;
	bool shift = false;
	uint8_t left[CONTROLS_MAX];
	unsigned remaining = step.count;

	memset(left, step.uses, sizeof left);
	if (buttons)
		left[BUTTON_ENV_SELECT] = ENV_SELECT_LEDS;
	/* The first two steps start from the LEDs as they are. */
	if (moves)
		memset(lit, 0, PANEL_LED_COUNT);
	show(step.title, step.hint);
	while (remaining != 0) {
		SystemEvent e;

		midi_in_and_panel_poll();
		if (system_event_pop(&e) && e.type == step.event) {
			unsigned control = e.code - step.first;
			int value = static_cast<int>(e.value);
			bool used = value == 1;

			if (step.event == UI_EVT_ENCODER) {
				lit[LED_LFO1] = value < 0 ? -value * 63 : 0;
				lit[LED_LFO2] = value > 0 ? value * 63 : 0;
				used = true;
			} else if (step.event == UI_EVT_POT) {
				lit[LED_LFO1] = (POT_END - value) >> 2;
				lit[LED_LFO2] = value >> 2;
				used = value == 0 || value == POT_END;
			}
			if (buttons && control == BUTTON_SHIFT)
				shift = used;
			if (shift && used && control == BUTTON_CANCEL)
				return false;
			if (used && control < step.count && left[control] != 0) {
				unsigned n = --left[control];
				unsigned led = buttons && control == BUTTON_ENV_SELECT ? env_select_leds[n] : step.leds[control];

				if (n == 0)
					remaining--;
				if (n == 0 || buttons)
					lit[led] = lit[led] ? 0 : 0xff;
			}
		}
		for (unsigned i = 0; i < PANEL_LED_COUNT; i++)
			button_led[i].mode = lit[i] != 0;
		panel_led_set_level(LED_LFO1, 1, lit[LED_LFO1]);
		panel_led_set_level(LED_LFO2, 1, lit[LED_LFO2]);
		vTaskDelay(1);
	}
	return true;
}

void panel_test_run()
{
	uint8_t lit[PANEL_LED_COUNT];
	bool passed = true;

	ui_task_ctx.root = &popup_window;
	memset(lit, 0xff, sizeof lit);
	for (const Step &step : steps)
		passed = passed && run_step(step, lit);
	global_param_set(GLOBAL_PARAM_TEST_MODE, 0);
	globals_save_with_progress();
	show(S(passed ? str_tests_passed : str_tests_aborted), S(str_restart_the));
	for (unsigned i = 0; i < PANEL_LED_COUNT; i++)
		button_led[i].mode = i == BUTTON_PREV || i == BUTTON_NEXT ? LED_BLINKING : 0;
	panel_led_set_level(LED_LFO1, 1, 0);
	panel_led_set_level(LED_LFO2, 1, 0);
	for (;;) {
		midi_in_and_panel_poll();
		vTaskDelay(1);
	}
}
