/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include "regs.h"
#include "mcu/uart/UART_Receiver_INT.h"
#include "mcu/uart/UART_Transmitter_INT.h"
extern mcu::UART_Transmitter_INT *midi_din_tx_ring_ptr;	/* board + CTX_DIN_MIDI: the DIN MIDI transmit ring */
