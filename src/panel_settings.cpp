/* Global parameters 57 and 86 to 88, which 1.11 numbers but does not use: the LED of the Single/Multi encoder, the knobs in
   Single and in Multi mode, and standby. */
#include <stdio.h>
#include "panel_settings.h"
#include "mode_led.h"
#include "screens.h"
#include "global_param.h"
#include "storage_files.h"
#include "ui_views.h"

enum { KNOB_MODES = 3, LED_MODES = 2, STANDBY_MINUTES_MAX = 120, FIRST_ROW = 4 };

const char str_mpe_panel[] = "S4 MPE/Panel";
/* Row names fill 18 columns, as those of 1.11 do: the colons stand in line. */
const char str_knobs_single[] = "Knobs in Single   ";
const char str_knobs_multi[] = "Knobs in Multi    ";
const char str_standby[] = "Standby           ";
const char str_multi_led[] = "Single/Multi LED  ";

/* In the order of the rows on page S4 and of the bytes in the settings file. */
static const struct {
	uint8_t param, highest;
	uint8_t *value;
} settings[] = {
	{GLOBAL_PARAM_KNOBS_SINGLE, KNOB_MODES - 1, &knob_modes[0]},
	{GLOBAL_PARAM_KNOBS_MULTI, KNOB_MODES - 1, &knob_modes[1]},
	{GLOBAL_PARAM_STANDBY, STANDBY_MINUTES_MAX, &standby_minutes},
	{GLOBAL_PARAM_MULTI_LED, LED_MODES - 1, &multi_led_fades},
};

bool panel_setting_set(int param, int value)
{
	if (param <= GLOBAL_PARAM_LEDS_BRIGHTNESS)
		standby_wake();		/* a new brightness shows */
	for (const auto &setting : settings)
		if (setting.param == param) {
			*setting.value = value < 0 ? 0 : value > setting.highest ? setting.highest : value;
			return true;
		}
	return false;
}

int panel_setting(int param)
{
	for (const auto &setting : settings)
		if (setting.param == param)
			return *setting.value;
	return 0;
}

#ifdef WM_PATCH
/* The end of 1.11's global_param_get for a number it does not know, still in r0. Its callers count on r1
   and r2. */
extern "C" __attribute__((naked)) void panel_setting_return()
{
	__asm__("push {r1, r2}\n\tbl panel_setting\n\tpop {r1, r2}\n\tpop {r3, pc}");
}
#endif

void panel_setting_text(int param, int value, char text[8])
{
	static const char modes[KNOB_MODES][8] = {"Jump", "Pickup", "Scale"};

	switch (param) {
	case GLOBAL_PARAM_KNOBS_SINGLE:
	case GLOBAL_PARAM_KNOBS_MULTI:
		snprintf(text, 8, modes[value]);
		break;
	case GLOBAL_PARAM_STANDBY:
		snprintf(text, 8, value ? "%3i min" : "off", value);
		break;
	case GLOBAL_PARAM_MULTI_LED:
		snprintf(text, 8, value ? "Fade" : "Blink");
		break;
	}
}

void panel_setting_rows(void *page, uint32_t row, uint32_t param)
{
	system_page_row_set(page, row, param);
	row = FIRST_ROW;
	for (const auto &setting : settings)
		system_page_row_set(page, row++, setting.param);
}

void panel_settings_store(int percent)
{
	uint8_t *stored = &globals_rec.knobs_single;

	for (const auto &setting : settings)
		*stored++ = *setting.value;
	progress_bar_draw(percent);
}

void panel_settings_recall(File *file)
{
	const uint8_t *stored = &globals_rec.knobs_single;

	for (const auto &setting : settings)
		panel_setting_set(setting.param, *stored++);
	File_dtor(file);
}
