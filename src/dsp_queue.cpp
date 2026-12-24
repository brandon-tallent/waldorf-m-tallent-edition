/* The queue of a DSP. It takes frames one after the other, keeps 255 waiting and loses the rest. Two kinds of frame
   hold it up: a wavetable for the Modern engine takes 61 ms, and the aux output of a part 32 ms, because all voices go
   out to a shift register at 2 ms a bit. 1.11 had six wavetables built for each sound, and sent four aux outputs with
   each voice map: what came soon after arrived with gaps. This file follows the frames to know when a DSP is busy. */
#include "dsp_queue.h"
#include "host_constants.h"
#include "micros.h"
#include "part_record.h"
#include "sound_load.h"
#include "system.h"
#include "voice_alloc.h"

enum {
	DSPS = 2,
	OSCILLATORS = 2,
	/* 1.5, 61 and 32 ms, and the block of sound that can come before the next frame */
	CLASSIC_US = 4500,
	MODERN_US = 66000,
	AUX_OUT_US = 35000,
	AUX_BITS = 2,
	AUX_MASK = (1 << AUX_BITS) - 1,
	WAITING_MAX = 128,	/* half the queue; frames from before the busy time can wait there too */
	TRANSITION_OFF = 0,
	TRANSITION_ON = 1,
};
enum Engine { ENGINE_CLASSIC, ENGINE_MODERN, ENGINE_MVA };

/* What a DSP knows of a part. The second one misses the first frames: the host finds it later. */
struct DspPart {
	uint8_t engine, transition;
	uint8_t built[OSCILLATORS];	/* the engine of each wavetable + 1; 0: none yet */
	uint8_t aux_out;		/* + 1; 0: not sent yet */
};
struct Dsp {
	uint64_t ready_us;		/* when it is done; 0: not busy */
	uint32_t aux_shifted;		/* the aux outputs of the voices in the shift register */
	uint8_t waiting;		/* frames sent since it is busy */
	DspPart parts[PART_COUNT];

	void busy(unsigned us);
	void builds(DspPart &part, unsigned oscillator);
	void follow(const DspFrame &frame);
	uint32_t aux_of_voices() const;
};
FEATURE_RAM static Dsp dsps[DSPS];

void Dsp::busy(unsigned us)
{
	uint64_t now = micros_since_boot();

	if (ready_us < now) {
		ready_us = now;
		waiting = 0;
	}
	ready_us += us;
}

void Dsp::builds(DspPart &part, unsigned oscillator)
{
	if (part.engine == ENGINE_MVA)
		return;
	part.built[oscillator] = part.engine + 1;
	busy(part.engine == ENGINE_MODERN ? MODERN_US : CLASSIC_US);
}

uint32_t Dsp::aux_of_voices() const
{
	uint32_t selects = 0;

	for (uint8_t part : voice_alloc_table.part)
		selects = selects << AUX_BITS | ((parts[part % PART_COUNT].aux_out - 1) & AUX_MASK);
	return selects;
}

/* The frames that make a DSP build: a wavetable number, and the engine with the transition off (both wavetables) or
   on (the first one, Classic only). */
void Dsp::follow(const DspFrame &frame)
{
	DspPart &part = parts[frame.index % PART_COUNT];

	if (frame.message == DSP_MSG_PART_OSC_MODE) {
		part.engine = frame.value_low;
		if (part.transition == TRANSITION_OFF || (part.transition == TRANSITION_ON && part.engine == ENGINE_CLASSIC))
			builds(part, 0);
		if (part.transition == TRANSITION_OFF)
			builds(part, 1);
	} else if (frame.message == DSP_MSG_SOUND_PARAM_INT) {
		if (frame.value_low == k::DSP_INT_TRANSITION_ENABLE)
			part.transition = frame.value_high;
		else if (frame.value_low == k::DSP_INT_WAVE1_WAVETABLE)
			builds(part, 0);
		else if (frame.value_low == k::DSP_INT_WAVE2_WAVETABLE)
			builds(part, 1);
	} else if (frame.message == DSP_MSG_PART_AUX_OUT) {
		part.aux_out = frame.value_low + 1;
		aux_shifted = aux_of_voices();
		busy(AUX_OUT_US);
	}
}

void dsp_queue_frame(const DspFrame *frame, uint32_t index)
{
	Dsp &dsp = dsps[index % DSPS];

	sound_load_poll();
	if (dsp.ready_us != 0) {
		if (++dsp.waiting >= WAITING_MAX)
			while (micros_since_boot() < dsp.ready_us) {
				sound_load_poll();
				vTaskDelay(1);
			}
		if (micros_since_boot() >= dsp.ready_us)
			dsp.ready_us = 0;
	}
	dsp.follow(*frame);
}

bool dsps_have_wavetables(unsigned part, unsigned engine)
{
	for (unsigned i = 0; engine != ENGINE_MVA && i < system_dsp_count; i++)
		if (dsps[i].parts[part].built[0] != engine + 1 || dsps[i].parts[part].built[1] != engine + 1)
			return false;
	return true;
}

bool dsps_have_aux_out(unsigned part, unsigned aux_out)
{
	for (unsigned i = 0; i < system_dsp_count; i++)
		if (dsps[i].parts[part].aux_out != aux_out + 1)
			return false;
	return true;
}

bool dsps_shifted_aux_out()
{
	for (unsigned i = 0; i < system_dsp_count; i++)
		if (dsps[i].aux_shifted != dsps[i].aux_of_voices())
			return false;
	return true;
}
