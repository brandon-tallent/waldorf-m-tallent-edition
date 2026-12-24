/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "platform.h"
#include "usb.h"
#include "uart_ring.h"
extern mcu::Timer_Channel *led_pwm_channel;	/* board + CTX_LED_PWM */
