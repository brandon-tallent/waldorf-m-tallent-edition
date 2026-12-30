/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

class MDualOsc {
	public:
	// Engines.
	enum {
		ENGINE_CLASSIC = 0,
		ENGINE_MODERN = 1,
	};
	virtual ~MDualOsc();
	virtual void slot1();
	virtual void set_engine(int engine) LABEL(MDualOsc_set_engine);
	virtual void slot3();
	virtual void slot4();
	virtual void reset_phase1(float start) LABEL(MDualOsc_reset_phase1);
	virtual void reset_phase2(float start) LABEL(MDualOsc_reset_phase2);
	virtual void slot7();
	virtual void slot8();
	virtual void slot9();
	virtual void slot10();
	virtual void slot11();
	virtual void slot12();
	virtual void slot13();
	virtual void slot14();
	virtual void slot15();
	virtual void set_wave_bases(const uint8_t *base_1, const uint8_t *base_2) LABEL(MDualOsc_set_wave_bases);
	virtual void slot17();
	virtual void slot18();
	virtual void slot19();
	virtual void slot20();
	virtual void slot21();
	virtual void slot22();
	virtual void slot23();
	virtual void slot24();
	virtual void slot25();
	virtual void slot26();
	uint32_t other4[5];
	uint8_t band_1;               // mip band 0-6
	uint8_t band_2;
	const uint8_t *wave_base;     // 64 waves of 128 bytes
	const uint8_t *wave_base_2;
	int pending_wave_1;
	int pending_wave_1_valid;
	int pending_wave_2;
	int pending_wave_2_valid;
	uint32_t other52;
	int octave_shift2;
	uint8_t resolution_shift;     // bits cleared from each sample
	float wave_pos_1;
	float wave_pos_2;
	int16_t wave_idx_1;
	int16_t wave_idx_2;
	int16_t wave_next_1;
	int16_t wave_next_2;
	float wave_frac_1;
	float wave_frac_2;
	int16_t osc2_sync;            // restart oscillator 2 at each wrap of oscillator 1
	int16_t amp_current;          // classic amplitudes, level * 112
	int16_t amp_current_2;
	int16_t amp_pending;          // taken over at the next wrap
	int16_t amp_pending_2;
	float amp_f1;                 // amplitudes of the other engines
	float amp_f2;
	float mix_osc1;
	float mix_osc2;
	float mix_noise;
	float mix_ringmod;
	uint32_t other124[5];
	float freq_out_2;
	float freq_mult_1;
	float freq_mult_2;
	uint32_t other156[2];
	uint32_t phase_1;
	uint32_t other168[3];
	uint32_t phase_2;
	uint32_t other184;
	uint32_t phase_inc_1;
	uint32_t phase_inc_2;
	float glide_coef;             // glide position step per block
	float glide_pitch_1;
	float glide_pos_1;
	float glide_start_1;
	float glide_cur_1;
	float glide_target_1;
	float glide_pitch_2;
	float glide_pos_2;
	float glide_start_2;
	float glide_cur_2;
	float glide_target_2;
	uint8_t other240;
	uint8_t glide_active_1;
	uint8_t glide_done_1;
	uint8_t glide_active_2;
	uint8_t glide_done_2;
	uint8_t other245;
	uint16_t other246;
	uint32_t other248[13];
	float digivcf_mix;
	uint8_t digivcf_enable;
	uint8_t digivcf_type;
	uint8_t digivcf_extra;
	uint8_t other307;
	uint32_t other308[3];
	float digivcf_mod;
	float sample_pos;
	float sample_base_freq;
	uint16_t sample_start;
	uint16_t sample_end;
	uint8_t sample_mode;
	uint8_t sample_looped;
	uint8_t wave_pos_changed;
	uint8_t other339;
	uint32_t other340[25];
};

// Per mip band of the wavetable engine.
struct WtBand {
	uint16_t other0;
	uint16_t offset;    // of the band in a wave frame
	uint16_t shift;     // phase shift
	uint16_t mask;      // phase mask
	uint32_t other8;
};

extern MDualOsc mdual_osc_voice[8];
extern const WtBand wt_band_table[9];
