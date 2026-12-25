/* The LED of the Single/Multi encoder. */
#pragma once
#include <stdint.h>

extern uint8_t multi_led_fades;	/* Global parameter 57: 0 Blink, 1 Fade */
/* In every round of the main loop. */
void mode_led_update();
