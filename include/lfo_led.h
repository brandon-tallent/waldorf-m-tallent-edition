/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "host_constants.h"
#include "label.h"
extern uint8_t lfo_led_model[72];
constexpr float LFOLED_RATE_SCALE = 0x1.f75104p-14f;	/* float 0x38fba882: LFO rate parameter to model rate */

/* A field of the model at one of the LFO_STATE_* offsets. */
template <typename T>
static inline T &lfo_led_field(unsigned offset)
{
	return *reinterpret_cast<T *>(lfo_led_model + offset);
}

/* One step of both LFOs and their LEDs. */
void lfo_leds_update() LABEL(lfo_leds_update);
