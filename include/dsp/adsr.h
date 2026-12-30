/* What src/ uses of firmware 1.11. otherN: what src/ leaves alone, from byte N on. */
#pragma once
#include <stdint.h>
#include "label.h"

// (sustain - 1) * factor, in double precision like 1.11, whose compiler took it for a chip without a double FPU.
static inline float fall_rate(float sustain, float factor)
{
	float rate;
	__asm__(".fpu fpv5-d16\n\t"
		"vpush {d6}\n\t"
		"vmov.f64 d6, #1.0\n\t"
		"vmov s14, %1\n\t"
		"vcvt.f64.f32 d7, s14\n\t"
		"vsub.f64 d7, d7, d6\n\t"
		"vmov s12, %2\n\t"
		"vcvt.f64.f32 d6, s12\n\t"
		"vmul.f64 d7, d7, d6\n\t"
		"vcvt.f32.f64 s14, d7\n\t"
		"vpop {d6}\n\t"
		"vmov %0, s14\n\t"
		".fpu fpv5-sp-d16" : "=r"(rate) : "r"(sustain), "r"(factor) : "s14", "s15");
	return rate;
}

class ADSR {
	public:
	// Stage bits of state; 0 is idle.
	enum {
		STAGE_RELEASE = 4,
		STAGE_DECAY = 16,
		STAGE_ATTACK = 32,
	};
	virtual ~ADSR();
	virtual void slot1();
	virtual void slot2();
	virtual void set_stage(int stage) LABEL(ADSR_set_stage);
	virtual void slot4();
	virtual void slot5();
	virtual void slot6();
	virtual void slot7();
	float out;            // output level 0-1
	float remain;         // 1 - level during the attack
	int state;            // STAGE_*, 0 idle
	float coef_attack;    // multiplier of the running stage
	float coef_decay;
	float coef_release;
	float switch_level;   // level that ends the running stage
	float attack_set;
	float decay_set;
	float sustain;
	float release_set;
	uint32_t other48[2];
};
