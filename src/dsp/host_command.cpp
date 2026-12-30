/* Frames from the host that 1.11 ignores or gets wrong. */
#include "amp_level.h"
#include "host_command.h"
#include "../dsp_block.h"
#include "../effect.h"
#include "../sound_change.h"
#include "debug_printf.h"
#include "dsp_link.h"
#include "effects.h"
#include "host_link.h"
#include "kept_notes.h"
#include "link.h"
#include "mod_sources.h"
#include "part_params.h"
#include "ram.h"
#include "sample_files.h"
#include "wave_build.h"

enum {
	FRAME_NOTE_ON = 2,
	FRAME_NOTE_LEGATO = 5,
	FRAME_PITCH_BEND = 8,
	FRAME_MOD_WHEEL = 9,
	FRAME_CONTROLLER = 13,
	FRAME_GLOBAL_PARAM = 17,
	FRAME_VOICE_TO_PART = 18,
	FRAME_ALL_NOTES_OFF = 20,
	FRAME_CHANNEL_PRESSURE = 21,
	FRAME_PART_PARAM = 23,
	FRAME_POLY_PRESSURE = 24,
	GLOBAL_TEST_MODE = 0,	/* on or off: Auto Tune writes over the RAM of the effects */
	GLOBAL_VERSION = 12,
	VERSION_OF_BUILD = 1,	/* a value of GLOBAL_VERSION; 1.11 prints "0111" for all of them */
	/* Global parameters that hold a voice at a fixed tone: the pages VCF Tune and VCA Scale. */
	GLOBAL_VCF_TUNE_VOICE = 14,
	GLOBAL_VCA_SCALE_VOICE = 17,
	ENGINE_MODERN = 1,
	VOICE_MASK = 7,		/* in the second byte of a note */
};

FEATURE_RAM static struct {
	uint32_t tick;		/* the last one with time for frames */
	bool begun;		/* a block, since the last look at the frames */
} block_turn;

void block_begin()
{
	sai_a_block_ready = 0;
	block_turn.begun = true;
	amp_level_begin(sai_a_buf_offset);
	kept_notes_end();
}

/* A block of sound that is due goes before the frames, but after each block these have up to a millisecond in any case. */
static bool block_goes_first()
{
	const uint32_t now = uwTick;

	if (sai_a_block_ready && !block_turn.begun)
		return now != block_turn.tick;
	block_turn = {now, false};
	return false;
}

/* The frame needs something that the DSP does not have yet. */
static bool frame_waits(const uint8_t *frame)
{
	unsigned part;

	switch (frame[0]) {
	case FRAME_FILE:
		return sample_file_waits(frame[1], frame[2] | frame[3] << 8);
	case FRAME_VOICE_PLACE:		/* comes before each note */
	case FRAME_NOTE_ON:
	case FRAME_NOTE_LEGATO:
		part = voice_home(frame[1] & VOICE_MASK);
		return part_params[part].mode == ENGINE_MODERN && wave_start_waits(part);
	default:
		return false;
	}
}

/* The frames of a batch, one after the other. True: one of them has to wait. */
static bool batch_waits()
{
	while (const uint8_t *frame = host_batch_frame()) {
		if (block_goes_first() || frame_waits(frame))
			return true;
		if (test_mode != 1)
			dsp_cmd_dispatch(frame[0], frame[1], frame[2], frame[3]);
		host_batch_next();
	}
	return false;
}

bool host_frame_waits()
{
	const uint8_t *frame = &host_msg_ring[host_msg_ring[HOST_MSG_RING_TAIL] * HOST_FRAME_SIZE];

	if (frame[0] == FRAME_BLOCK_CHECK)
		return batch_waits();
	return block_goes_first() || frame_waits(frame);
}

/* Returns whether the frame is done. */
static bool own_command(uint8_t type, uint8_t index, uint8_t parameter, uint8_t value)
{
	switch (type) {
	case FRAME_VOICE_PLACE:
		voice_go_home(index & VOICE_MASK);
		voice_place_set(index, parameter);
		return true;
	case FRAME_ADDED_SOURCE:
		if (value < MOD_SOURCES)
			sound_param_int_set(index, parameter, value);
		return true;
	case FRAME_EFFECT_PARAM:
		effect_param_set(index, parameter, static_cast<int8_t>(value));
		return true;
	case FRAME_EFFECT_VOICES:
		effect_voices_set(index, parameter);
		return true;
	case FRAME_FILE:
		sample_file(index, parameter | value << 8);
		return true;
	case FRAME_BLOCK_CHECK:
		return true;
	case FRAME_SOUND_CHANGE:
		sound_change(index, parameter, value);
		return true;
	case FRAME_PITCH_BEND:
	case FRAME_MOD_WHEEL:
	case FRAME_CONTROLLER:
	case FRAME_CHANNEL_PRESSURE:
	case FRAME_PART_PARAM:
	case FRAME_POLY_PRESSURE:
		kept_notes_follow(type, index, parameter, value);
		return false;
	case FRAME_ALL_NOTES_OFF:
		kept_notes_forget();
		return false;
	case FRAME_VOICE_TO_PART:
		voice_give(index & VOICE_MASK, parameter);
		return true;
	default:
		return false;
	}
}

bool host_command(uint8_t type, uint8_t index, uint8_t parameter, uint8_t value)
{
	if (own_command(type, index, parameter, value))
		return true;
	if (type != FRAME_GLOBAL_PARAM)
		return false;
	if (parameter == GLOBAL_TEST_MODE) {
		kept_notes_forget();
		wave_tables_lost();
		effect_ram_lost();
	}
	/* 1.11 has no case for the VCA Scale pages, so they stayed silent. */
	if (parameter == GLOBAL_VCA_SCALE_VOICE) {
		dsp_cmd_dispatch(type, index, GLOBAL_VCF_TUNE_VOICE, value);
		return true;
	}
	if (parameter == GLOBAL_VERSION && value == VERSION_OF_BUILD) {
		debug_printf(build_text);
		return true;
	}
	return false;
}
