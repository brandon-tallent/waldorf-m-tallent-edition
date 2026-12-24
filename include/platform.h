/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "drivers.h"
#include "delay.h"
void delay_ms(uint32_t ms) LABEL(delay_ms);
