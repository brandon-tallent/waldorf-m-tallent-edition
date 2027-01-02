/* The settings 1.11 does not have: how the knobs take over a value, standby, the LED of the Single/Multi encoder, what
   notes do when the sound changes, and the places of the encoders. */
#pragma once
#include "feature.h"
#include "storage.h"

extern const char fmt_firmware_version[];	/* first line of the System pages: 1, 1, 1 and the serial number */
extern const char str_mpe_panel[];	/* title of settings page S4 */
extern const char str_tuning_encoders[];	/* title of settings page S6 */
extern const char str_knobs_single[], str_knobs_multi[], str_standby[], str_multi_led[], str_program_change[],
	str_main_encoders[], str_envelope_dials[], str_envelope_pages[];

/* ---- Global parameters 57 to 61 and 86 to 88 (panel_settings.cpp) ---- */
/* Sees every Global parameter set; true for these eight. */
bool panel_setting_set(int param, int value) LABEL(panel_setting_set);
/* Their value; 0 for any other number. */
int panel_setting(int param) LABEL(panel_setting);
/* The value text of a settings row of these eight; leaves the text of any other row alone. */
void panel_setting_text(int param, int value, char text[8]) LABEL(panel_setting_text);
/* Page S4: sets its last row, and the four below it. */
void panel_setting_rows(void *page, uint32_t row, uint32_t param) LABEL(panel_setting_rows);
/* Page S6: sets the last row of the tuning file, and the three of the encoders below it. */
void encoder_setting_rows(void *page, uint32_t row, uint32_t param) LABEL(encoder_setting_rows);
/* The settings file keeps them in bytes 1.11 writes as 0: into the record before it is written, and out of
   it after it was read. */
void panel_settings_store();
void panel_settings_recall(File *file) LABEL(panel_settings_recall);

/* ---- standby (standby.cpp): the display and every panel LED go dark after a set time without panel
   input; the next knob, encoder or button wakes them ---- */
extern uint8_t standby_minutes;		/* 0 off */
void standby_wake();
/* A panel event (button, encoder or pot) came: wakes the panel. True when the event has then done its work: the
   button press or encoder step that wakes. A knob acts as well. */
bool standby_input(uint32_t type, uint32_t value);
/* In every round of the main loop: goes to standby when the time is up. */
void standby_check();
