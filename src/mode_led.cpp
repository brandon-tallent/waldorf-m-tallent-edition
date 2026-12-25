/* The LED of the Single/Multi encoder: it fades slowly in Multi mode. In Single mode it is on with MPE and off without;
   1.11 blinked for MPE all the time (the site at 0x08026b7a). */
#include "mode_led.h"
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

void mode_led_update()
{
	unsigned step = (micros_since_boot() >> STEP_SHIFT) & CYCLE_MASK;
	unsigned rise = step <= LEVEL_MAX ? step : CYCLE_MASK - step;
	unsigned level = LEVEL_MIN + rise * (LEVEL_MAX - LEVEL_MIN) / LEVEL_MAX;

	button_led[LED_MODE].level = part_state[k::SEL_MULTI_ACTIVE] ? level : LEVEL_MAX;
}
