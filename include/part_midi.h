/* Declarations of firmware 1.11 that src/ uses. */
#pragma once
#include <stdint.h>
#include "label.h"
#include "midi.h"
#include "sound.h"
#include "voice_alloc.h"
constexpr uint8_t MIDI_CC_MOD_WHEEL = 1;
constexpr uint8_t MIDI_CC_BREATH = 2;
constexpr uint8_t MIDI_CC_FOOT = 4;
constexpr uint8_t MIDI_CC_VOLUME = 7;
constexpr uint8_t MIDI_CC_PAN = 10;
constexpr uint8_t MIDI_CC_EXPRESSION = 11;
constexpr uint8_t MIDI_CC_BANK_LSB = 32;
constexpr uint8_t MIDI_CC_SUSTAIN = 64;
constexpr uint8_t MIDI_CC_SLIDE = 74;
constexpr uint8_t MIDI_CC_ALL_NOTES_OFF = 123;
constexpr uint8_t MIDI_CC_MAP_FIRST = 5;	/* first controller in midi_cc_param_table */
constexpr uint8_t MIDI_CC_MAP_COUNT = 88;
constexpr uint8_t MIDI_CC_OFFSET_FIRST = 33;	/* first controller in midi_cc_value_base_table */
constexpr uint8_t MIDI_CC_OFFSET_COUNT = 47;
constexpr uint8_t MIDI_CENTER = 64;
constexpr uint8_t MIDI_SWITCH_THRESHOLD = 63;	/* a switch controller is on above this value */
constexpr uint32_t DSP_CTRL_SUSTAIN = 0;
constexpr uint32_t DSP_CTRL_VOLUME = 1;
constexpr uint32_t DSP_CTRL_PAN = 2;
constexpr uint32_t DSP_CTRL_BREATH = 3;
constexpr uint32_t DSP_CTRL_FOOT = 4;
constexpr uint32_t DSP_CTRL_EXPRESSION = 5;
constexpr uint32_t DSP_CTRL_A = 6;	/* A-D, then W-Z at 10 */
constexpr uint32_t DSP_MSG_CHANNEL_PRESSURE = 21;	/* [21, part, value, 0] */
constexpr uint32_t DSP_MSG_POLY_PRESSURE = 24;	/* [24, part, note, pressure] */
constexpr uint32_t DSP_MSG_MPE_PITCH_BEND = 30;	/* [30, channel, bend low, bend high] */
