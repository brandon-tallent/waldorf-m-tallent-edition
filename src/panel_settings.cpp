/* Global parameters 86 to 88, which 1.11 numbers but does not use: the knobs in Single and in Multi mode,
   and standby. */
#include <stdio.h>
#include "panel_settings.h"
#include "screens.h"
#include "global_param.h"
#include "storage_files.h"
#include "ui_views.h"

enum { KNOB_MODES = 3, STANDBY_MINUTES_MAX = 120, FIRST_ROW = 4 };

const char str_mpe_panel[] = "S4 MPE/Panel";
/* Row names fill 18 columns, as those of 1.11 do: the colons stand in line. */
const char str_knobs_single[] = "Knobs in Single   ";
const char str_knobs_multi[] = "Knobs in Multi    ";
const char str_standby[] = "Standby           ";

bool panel_setting_set(int param, int value)
{
	unsigned index = param - GLOBAL_PARAM_KNOBS_SINGLE;
	bool standby = param == GLOBAL_PARAM_STANDBY;
	int highest = standby ? STANDBY_MINUTES_MAX : KNOB_MODES - 1;

	if (param <= GLOBAL_PARAM_LEDS_BRIGHTNESS)
		standby_wake();		/* a new brightness shows */
	if (index > GLOBAL_PARAM_STANDBY - GLOBAL_PARAM_KNOBS_SINGLE)
		return false;
	value = value < 0 ? 0 : value > highest ? highest : value;
	(standby ? standby_minutes : knob_modes[index]) = value;
	return true;
}

int panel_setting(int param)
{
	unsigned index = param - GLOBAL_PARAM_KNOBS_SINGLE;

	return param == GLOBAL_PARAM_STANDBY ? standby_minutes : index < 2 ? knob_modes[index] : 0;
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

	if (static_cast<unsigned>(param - GLOBAL_PARAM_KNOBS_SINGLE) < 2)
		snprintf(text, 8, modes[value]);
	else if (param == GLOBAL_PARAM_STANDBY)
		snprintf(text, 8, value ? "%3i min" : "off", value);
}

void panel_setting_rows(void *page, uint32_t row, uint32_t param)
{
	system_page_row_set(page, row, param);
	for (int i = GLOBAL_PARAM_KNOBS_SINGLE; i <= GLOBAL_PARAM_STANDBY; i++)
		system_page_row_set(page, i - GLOBAL_PARAM_KNOBS_SINGLE + FIRST_ROW, i);
}

void panel_settings_store(int percent)
{
	globals_rec.knobs_single = knob_modes[0];
	globals_rec.knobs_multi = knob_modes[1];
	globals_rec.standby_minutes = standby_minutes;
	progress_bar_draw(percent);
}

void panel_settings_recall(File *file)
{
	const uint8_t *stored = &globals_rec.knobs_single;

	for (int i = GLOBAL_PARAM_KNOBS_SINGLE; i <= GLOBAL_PARAM_STANDBY; i++)
		panel_setting_set(i, *stored++);
	File_dtor(file);
}
