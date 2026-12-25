/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include "label.h"

/* Global parameter numbers. 29-31 and 58-63 store nothing. */
enum GlobalParam {
	GLOBAL_PARAM_LEDS_BRIGHTNESS = 1,
	GLOBAL_PARAM_MIDI_CHANNEL = 5,
	GLOBAL_PARAM_DEVICE_ID = 6,
	GLOBAL_PARAM_CONTROL_SEND = 9,
	GLOBAL_PARAM_TEST_MODE = 24,
	GLOBAL_PARAM_INSTANT_LOAD = 26,
	GLOBAL_PARAM_VCF_TC_VOICE00 = 32,
	GLOBAL_PARAM_MOD_RND_ENABLE = 48,
	GLOBAL_PARAM_MULTI_LED = 57,	/* the LED of the Single/Multi encoder: 0 Blink, 1 Fade */
	GLOBAL_PARAM_MPE_ENABLED = 82,
	GLOBAL_PARAM_KNOBS_SINGLE = 86,	/* knob pickup in Single mode: 0 Jump, 1 Pickup, 2 Scale */
	GLOBAL_PARAM_KNOBS_MULTI = 87,	/* the same in Multi mode */
	GLOBAL_PARAM_STANDBY = 88,	/* minutes without panel input before the panel goes dark, 0 off */
	GLOBAL_PARAM_TT_FILE_NUM = 92,
};

int global_param_get(int parameter) LABEL(global_param_get);
void global_param_set(int parameter, int value) LABEL(global_param_set);
