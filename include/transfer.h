/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "storage.h"
#include "ui.h"
int32_t transition_send_to_dsp(uint32_t number, uint32_t slot) LABEL(transition_send_to_dsp);
int32_t wtslot_send_to_dsp(uint32_t slot, uint32_t wave) LABEL(wtslot_send_to_dsp);
