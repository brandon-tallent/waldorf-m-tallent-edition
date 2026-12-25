/* The LED of the Single/Multi encoder. Blink is what 1.11 does: on in Multi mode, blinking in Single mode with MPE. Fade:
   it fades slowly in Multi mode and is on in Single mode with MPE. Both leave it dark in Single mode without MPE. */
#include "mode_led.h"
#include "feature.h"
#include "host_constants.h"
#include "micros.h"
#include "panel.h"
#include "ram.h"

enum {
	STEP_SHIFT = 13,	/* a step of the fade is 2^13 us, a cycle of 512 steps 4.2 s */
	LEVEL_MIN = 16,		/* the dimmest the LED shows: it has 16 steps, and below this it is dark */
	LEVEL_MAX = 255,
	CYCLE_MASK = 2 * LEVEL_MAX + 1,
};

FEATURE_RAM uint8_t multi_led_fades;

/* 1.11 writes the mode of the LED every 200 ms, before this in the same round. */
void mode_led_update()
{
	PanelLedRecord &led = button_led[LED_MULTI];

	led.level = LEVEL_MAX;
	if (!multi_led_fades)
		return;
	if (part_state[k::SEL_MULTI_ACTIVE]) {
		unsigned step = (micros_since_boot() >> STEP_SHIFT) & CYCLE_MASK;
		unsigned rise = step <= LEVEL_MAX ? step : CYCLE_MASK - step;

		led.level = LEVEL_MIN + rise * (LEVEL_MAX - LEVEL_MIN) / LEVEL_MAX;
	} else if (led.mode == LED_BLINKING) {
		led.mode = LED_ON;
	}
}
