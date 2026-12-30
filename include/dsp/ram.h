/* What src/ uses of firmware 1.11. */
#pragma once
#include <stdint.h>

extern float curve_ram[];

// Voice audio output, calibration and test-mode state, shared by several files.
extern uint8_t *capture_buf;   // 1.11: pointer to the 256 KiB scratch RAM: SAI input capture, 2 x 64 K samples, and the transition slots

extern uint8_t test_mode;
extern float calib_fft_im[4096];
extern "C" volatile uint32_t uwTick;   // HAL millisecond tick (C linkage, as the HAL header declares it)
extern float voice_dac_cutoff[8];
extern float voice_dac_res[8];
extern float voice_vca_gain_left[8];
extern float voice_vca_gain_right[8];
extern float voice_vca_scale[8];
extern int16_t sai_tx_buffer[2048];	// what goes to the codec: frames of a sample of voice 7 to voice 0
extern uint16_t sai_a_buf_offset;	// of the half to render
extern uint8_t master_volume;
extern volatile float master_gain;   // master volume squared times a constant, multiplied into the VCA DAC values
extern int16_t *part_wave_buf_osc1[4];
extern int16_t *part_wave_buf_osc2[4];
