/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "delay.h"
#include "drivers.h"
uint64_t micros_since_boot() LABEL(micros_since_boot);

static inline __attribute__((always_inline)) uint64_t micros_since_boot_inline()
{
	return mcu::SysTick::get().getClockCycles() / (mcu::RCC::get().getSYSCLKFreq() / US_PER_SECOND);
}
