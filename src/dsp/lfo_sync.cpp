/* LFO 1 Sync: one LFO 1 for the voices of a part. A voice runs it and the others read it. In 1.11 a voice keeps it after its
   note when Decay is 0, and the notes of the others have no LFO 1. Nor does 1.11 give them its phase, so their LFO 2 stands
   still with a Phase Shift. */
#include "voice.h"

extern int16_t part_lfo_resync[4];	/* the voice that runs LFO 1 of a part; -1 after a new Sync setting */
extern float dsp_modsrc_LFO1[8];

/* LFO 1 of a voice goes on where that of another one is. */
static void lfo1_take(MDualLFO &to, const MDualLFO &from)
{
	to.phase_1 = from.phase_1;
	to.out1 = from.out1;
	to.cycle_flag_1 = from.cycle_flag_1;
	to.random_current_1 = from.random_current_1;
	to.random_target_1 = from.random_target_1;
}

/* A voice without a key has no more use for LFO 1. With SYNC_ON the others have its fade, so it ends first; without a fade
   out the level is the amplifier envelope of this voice alone. */
static bool lfo1_free(const MDualLFO &lfo, int sync)
{
	return !lfo.note_gate && (sync == MDualLFO::SYNC_POLY || lfo.state <= 0 || lfo.state == MDualLFO::STATE_STEADY);
}

/* Each block, behind process and before the modulation is read. A voice with a key takes LFO 1 from one that is done with it. */
void MDualLFO::set_flags(int sync, int lfo2_off, int voice, int16_t *resync)
{
	lfo2_skip = lfo2_off;
	key_sync = sync;
	if (!sync)
		return;

	const int part = resync - part_lfo_resync, runs = *resync;

	if (runs >= 0 && runs != voice)
		lfo1_take(*this, mdual_lfo_voice[runs]);
	if (runs < 0 || voice_state[runs].part != part || (note_gate && lfo1_free(mdual_lfo_voice[runs], sync)))
		*resync = voice;
	resync_owner = *resync == voice;
	/* process gives this voice LFO 1 with the fade of the other one. */
	if (!resync_owner && sync == SYNC_POLY)
		dsp_modsrc_LFO1[voice] = (state == STATE_STEADY ? steady_level : fade_level) * out1 * amplitude;
}
