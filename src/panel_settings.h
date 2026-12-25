/* The settings 1.11 does not have: how the knobs take over a value, standby, and the LED of the Single/Multi encoder. */
#pragma once
#include "feature.h"
#include "storage.h"

extern const char fmt_firmware_version[];	/* first line of the System pages: 1, 1, 1 and the serial number */
extern const char str_mpe_panel[];	/* title of settings page S4 */
extern const char str_knobs_single[], str_knobs_multi[], str_standby[], str_multi_led[];

/* ---- Global parameters 57 and 86 to 88 (panel_settings.cpp) ---- */
/* Sees every Global parameter set; true for these four. */
bool panel_setting_set(int param, int value) LABEL(panel_setting_set);
/* Their value; 0 for any other number. */
int panel_setting(int param) LABEL(panel_setting);
/* The value text of a settings row of these four; leaves the text of any other row alone. */
void panel_setting_text(int param, int value, char text[8]) LABEL(panel_setting_text);
/* Page S4: sets its last row, and the four below it. */
void panel_setting_rows(void *page, uint32_t row, uint32_t param) LABEL(panel_setting_rows);
/* The settings file keeps them in bytes 1.11 writes as 0: into the record before it is written, and out of
   it after it was read. */
void panel_settings_store(int percent) LABEL(panel_settings_store);
void panel_settings_recall(File *file) LABEL(panel_settings_recall);

/* ---- standby (standby.cpp): the display and every panel LED go dark after a set time without panel
   input; the next knob, encoder or button wakes them ---- */
extern uint8_t standby_minutes;		/* 0 off */
void standby_wake();
/* Takes the two LFO LEDs out of the refresh of the button LEDs, which set them to full for a moment in every
   round of the main loop: they never went dark. Runs once, after the LED records are set up. */
void lfo_leds_release();
/* A panel event (button, encoder or pot) came: wakes the panel. True when the event has then done its work: the
   button press or encoder step that wakes. A knob acts as well. */
bool standby_input(uint32_t type, uint32_t value);
/* In every round of the main loop: goes to standby when the time is up. */
void standby_check();
