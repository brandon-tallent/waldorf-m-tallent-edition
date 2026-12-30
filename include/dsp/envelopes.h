/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

class HADSR {
	public:
	// Stage bits of state; 0 is stopped.
	enum {
		STAGE_RELEASE = 2,
		STAGE_DECAY = 8,
		STAGE_ATTACK = 16,
	};
	virtual ~HADSR();
	virtual void slot1();
	virtual void slot2();
	virtual void slot3();
	virtual void slot4();
	virtual void slot5();
	virtual void slot6();
	virtual void slot7();
	float out;
	uint32_t other8;
	float complement;     // 1 - level
	int state;            // STAGE_*
	float rate;           // of the running stage
	float decay_coef;
	float release_coef;
	float threshold;      // level that ends the running stage
	uint32_t other36;
	float attack_set;
	float decay_set;
	float sustain;
	float release_set;
	uint32_t other56[2];
};

class MTimeLevel4 {
	public:
	virtual ~MTimeLevel4();
	virtual void slot1();
	virtual void slot2();
	float level;
	int stage_count;
	uint32_t other12[8];
	int stage;
	float slope;          // added to the level each tick
	float target;
	uint32_t other56[5];
	uint8_t other76;
};

class MTimeLevel8 {
	public:
	virtual ~MTimeLevel8();
	float level;
	uint16_t stage_count;
	uint16_t other10;
	uint32_t other12[16];
	uint16_t stage;
	float slope;
	float target;
	uint32_t other88[3];
	uint16_t other100;
};
