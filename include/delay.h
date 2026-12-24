/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "ram.h"
#include "regs.h"
void delay_us64(uint64_t microseconds) LABEL(delay_us64);  /* r1:r0 microseconds, no yield */
