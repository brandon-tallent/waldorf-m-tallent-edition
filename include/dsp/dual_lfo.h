/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

class MDualLFO {
	public:
	enum {
		SYNC_POLY = 2,
	};
	// Fade envelope states.
	enum {
		STATE_STEADY = 2,
	};
	virtual ~MDualLFO();
	virtual void slot1();
	virtual void slot2();
	virtual void slot3();
	virtual void slot4();
	virtual void slot5();
	virtual void slot6();
	virtual void slot7();
	virtual void slot8();
	virtual void slot9();
	virtual void slot10();
	virtual void slot11();
	virtual void slot12();
	virtual void set_flags(int sync, int lfo2_off, int voice, int16_t *resync) LABEL(MDualLFO_set_flags);
	uint16_t other4;
	uint8_t other6;
	bool key_sync;         // the voices of a part share one LFO 1
	bool resync_owner;     // this voice runs the shared LFO 1
	bool note_gate;
	bool lfo2_skip;        // LFO 2 is not computed
	uint8_t other11;
	uint32_t other12;
	float phase_1;
	uint32_t other20[2];
	float out1;
	uint32_t other32[2];
	float amplitude;       // 0-1, scales the LFO 1 result
	float steady_level;    // fade level in STATE_STEADY
	int16_t cycle_flag_1;  // the random or held value of this cycle was drawn
	uint16_t other50;
	uint32_t other52[7];
	float fade_level;
	uint32_t other84[4];
	int16_t state;
	uint16_t other102;
	uint32_t other104[6];
	float random_target_1;
	uint32_t other132;
	float random_current_1;
	uint32_t other140;
};
