/* The voices of the DSPs: which part plays each one, and the notes of the parts. 1.11 has one list of held notes
   and one pedal for all four parts, keeps its busy voices after the DSPs reset theirs, plays the note of a part
   without voices on the voice of another part, and goes back to a held note with the release velocity. */
#include "voices.h"
#include "dsp_queue.h"
#include "micros.h"
#include "midi.h"
#include "platform.h"
#include "sound.h"
#include "storage_files.h"
#include "system.h"

enum {
	VOICES_PER_DSP = 8,
	HELD_MAX = 8,
	CHANNEL_SHIFT = 4,	/* of the channel in the voice byte of a Note On */
	TOGGLE_SHIFT = 7,	/* of the bit in its note byte that flips with every Note On */
	FRAME_GAP_US = 20,
	TRANSITION_NEITHER = 2,	/* not off (0), not on (1) */
};
enum PlayMode { PLAY_POLY, PLAY_RETRIGGER, PLAY_LEGATO };

/* What a part holds in the mono modes, oldest first. */
struct HeldNotes {
	uint8_t note[HELD_MAX], velocity[HELD_MAX];
	uint8_t count;
	bool pedal;
};
FEATURE_RAM static HeldNotes held_notes[PART_COUNT];
FEATURE_RAM static uint32_t notes_started;	/* orders the voices by age */

void dsps_send(unsigned message, unsigned index, unsigned low, unsigned high)
{
	DspFrame frame = {static_cast<uint8_t>(message), static_cast<uint8_t>(index), static_cast<uint8_t>(low), static_cast<uint8_t>(high)};

	for (uint32_t dsp = 0; dsp < system_dsp_count; dsp++)
		dsp_link_send(&frame, dsp);
}

static void voice_send(unsigned voice, unsigned message, unsigned low, unsigned high, unsigned channel = 0)
{
	const VoiceObject &object = voice_objects[voice];
	DspFrame frame = {static_cast<uint8_t>(message), static_cast<uint8_t>(object.local_index | channel << CHANNEL_SHIFT),
		static_cast<uint8_t>(low), static_cast<uint8_t>(high)};

	dsp_link_send(&frame, object.dsp_port);
}

static void voice_send_on(unsigned voice, unsigned note, unsigned velocity, unsigned channel)
{
	note_on_toggle ^= 1;
	voice_send(voice, DSP_MSG_NOTE_ON, note | note_on_toggle << TOGGLE_SHIFT, velocity, channel);
}

static bool voice_serves(unsigned voice, const PartRecord &part)
{
	return !voice_alloc_table.part_map_valid || voice_alloc_table.part[voice] == part.index;
}

/* The voices that new notes of a part can take are those below this number. A Multi has its own voice map. */
static unsigned voice_limit(const PartRecord &part)
{
	unsigned limit = voice_alloc_table.part_map_valid ? 0 : part.params[SP_VOICE_LIMIT];

	return limit ? limit : VOICE_ALLOC_MAX;
}

/* A voice for a note: the next free one of the part, else the one its steal mode takes, else none. */
static unsigned voice_take(const PartRecord &part, unsigned note, unsigned channel)
{
	VoiceAllocTable &table = voice_alloc_table;
	uint8_t &last = table.part_map_valid ? table.last_per_part[part.index] : table.last;
	unsigned mode = table.part_map_valid ? part.steal_mode : table.steal_type;
	unsigned limit = voice_limit(part), voice = table.next, taken = VOICE_NONE;
	uint32_t lowest = UINT32_MAX;

	for (unsigned left = table.count; left != 0; left--) {
		unsigned next = voice + 1 < table.count ? voice + 1 : 0;

		if (voice < limit && voice_serves(voice, part)) {
			uint32_t key = table.note[voice];

			if (!table.busy[voice]) {
				table.next = next;
				taken = voice;
				break;
			}
			if (mode == STEAL_LATE)
				key = voice != last;
			else if (mode == STEAL_EARLY)
				key = table.note_on_time[voice];
			else if (mode == STEAL_HIGHEST)
				key = MIDI_DATA_MAX - key;
			if (key < lowest) {
				lowest = key;
				taken = voice;
			}
		}
		voice = next;
	}
	if (taken != VOICE_NONE) {
		last = taken;
		table.busy[taken] = 1;
		table.note[taken] = note;
		table.spare[taken] = channel;
		table.note_on_time[taken] = ++notes_started;
	}
	return taken;
}

/* Sounds the newest held note of a part. */
static void mono_play(const PartRecord &part, bool legato)
{
	const HeldNotes &held = held_notes[part.index];
	unsigned top = held.count - 1;

	if (legato)
		voice_send(part.voice, DSP_MSG_NOTE_LEGATO, held.note[top], held.velocity[top]);
	else
		voice_send_on(part.voice, held.note[top], held.velocity[top], 0);
}

static unsigned held_find(const HeldNotes &held, unsigned note)
{
	unsigned i = 0;

	while (i < held.count && held.note[i] != note)
		i++;
	return i;
}

static void held_remove(HeldNotes &held, unsigned i)
{
	for (held.count--; i < held.count; i++) {
		held.note[i] = held.note[i + 1];
		held.velocity[i] = held.velocity[i + 1];
	}
}

static void mono_note_on(PartRecord &part, HeldNotes &held, bool legato, unsigned note, unsigned velocity)
{
	bool more = held.count != 0;

	if (held_find(held, note) < held.count)
		return;
	if (part.voice == VOICE_NONE) {
		part.voice = voice_take(part, note, 0);
		if (part.voice == VOICE_NONE)
			return;
		legato = false;
	}
	if (held.count == HELD_MAX)
		held_remove(held, 0);
	held.note[held.count] = note;
	held.velocity[held.count++] = velocity;
	mono_play(part, legato && (more || held.pedal));
	if (more)
		voice_send(part.voice, DSP_MSG_VOICE_SYNC_HOLD, note, velocity);
}

static void mono_note_off(PartRecord &part, HeldNotes &held, bool legato, unsigned note, unsigned velocity)
{
	unsigned i = held_find(held, note);

	if (i == held.count)
		return;
	held_remove(held, i);
	if (held.count == 0) {
		voice_send(part.voice, DSP_MSG_NOTE_OFF, note, velocity);
	} else if (i == held.count) {
		mono_play(part, legato);
		voice_send(part.voice, DSP_MSG_VOICE_SYNC_HOLD, note, velocity);
	}
}

static unsigned play_mode(const PartRecord &part)
{
	return global_settings.multi_mode == 0 && global_settings.mpe_enabled == 1 ? PLAY_POLY : part.params[SP_PLAYMODE];
}

bool part_is_poly(const PartRecord &part)
{
	return play_mode(part) == PLAY_POLY;
}

void part_note_on(PartRecord &part, unsigned note, unsigned velocity, unsigned channel)
{
	unsigned mode = play_mode(part);

	if (mode != PLAY_POLY) {
		mono_note_on(part, held_notes[part.index], mode != PLAY_RETRIGGER, note, velocity);
		return;
	}
	unsigned voice = voice_take(part, note, channel);

	if (voice != VOICE_NONE)
		voice_send_on(voice, note, velocity, channel);
}

void part_note_off(PartRecord &part, unsigned note, unsigned velocity, unsigned channel)
{
	VoiceAllocTable &table = voice_alloc_table;
	unsigned mode = play_mode(part);

	if (mode != PLAY_POLY) {
		mono_note_off(part, held_notes[part.index], mode != PLAY_RETRIGGER, note, velocity);
		return;
	}
	for (unsigned voice = 0; voice < table.count; voice++)
		if (table.busy[voice] && table.note[voice] == note && table.spare[voice] == channel && voice_serves(voice, part)) {
			table.busy[voice] = 0;
			voice_send(voice, DSP_MSG_NOTE_OFF, note, velocity);
			return;
		}
}

void part_pedal(PartRecord &part, bool down)
{
	held_notes[part.index].pedal = down;
}

static void mono_reset(PartRecord &part)
{
	held_notes[part.index].count = 0;
	part.voice = VOICE_NONE;
}

/* The DSPs have reset their voices: no voice is busy and no part holds a note. */
static void notes_forget()
{
	memset(voice_alloc_table.busy, 0, sizeof voice_alloc_table.busy);
	for (PartRecord &part : part_records)
		mono_reset(part);
}

void part_notes_end(PartRecord &part)
{
	VoiceAllocTable &table = voice_alloc_table;

	for (unsigned voice = 0; voice < table.count; voice++)
		if (table.busy[voice] && voice_serves(voice, part)) {
			table.busy[voice] = 0;
			voice_send(voice, DSP_MSG_NOTE_OFF, table.note[voice], MIDI_RELEASE_VELOCITY_DEFAULT);
		}
	mono_reset(part);
}

void dsp_send_all_notes_off(uint32_t dsp)
{
	DspFrame frame = {DSP_MSG_ALL_NOTES_OFF, 0, 0, 0};

	notes_forget();
	dsp_link_send(&frame, dsp);
}

void dsp_all_notes_off()
{
	notes_forget();
	dsps_send(DSP_MSG_ALL_NOTES_OFF, 0);
}

static void aux_out_send(unsigned part, bool multi, bool known)
{
	unsigned aux_out = multi ? part_records[part].aux_out : 0;

	if (known && dsps_have_aux_out(part, aux_out))
		return;
	dsps_send(DSP_MSG_PART_AUX_OUT, part, aux_out);
	delay_us64(FRAME_GAP_US);
}

/* The part of each voice and the aux output of each part to the DSPs. Single plays on output 0. An aux output stops a
   DSP for 32 ms, and 1.11 sent all four each time: only what changed goes out. */
static void voice_parts_send(bool multi)
{
	for (unsigned voice = 0; voice < voice_alloc_table.count; voice++) {
		voice_send(voice, DSP_MSG_VOICE_TO_PART, voice_alloc_table.part[voice], 0);
		delay_us64(FRAME_GAP_US);
	}
	for (unsigned part = 0; part < PART_COUNT; part++)
		aux_out_send(part, multi, true);
	if (!dsps_shifted_aux_out())
		aux_out_send(0, multi, false);
}

/* Multi: the enabled parts in turn get as many voices as they ask for. The voices left over go to part 1. */
void dsp_send_voice_map(uint32_t count)
{
	VoiceAllocTable &table = voice_alloc_table;
	unsigned voice = 0;

	dsp_all_notes_off();
	table.count = count;
	memset(table.part, 0, sizeof table.part);
	for (unsigned part = 0; part < PART_COUNT; part++)
		if (part_records[part].enable)
			for (unsigned left = part_records[part].voices; left != 0 && voice < count; left--)
				table.part[voice++] = part;
	voice_parts_send(true);
	table.part_map_valid = 1;
}

/* Single: part 1 alone, with every voice and without the Multi settings. */
void dsp_send_default_part_params()
{
	static const uint8_t neutral[] = {127, 64, 24, 64, 1};	/* volume, pan, transpose, detune, pan modulation */
	VoiceAllocTable &table = voice_alloc_table;

	dsp_all_notes_off();
	table.count = system_dsp_count * VOICES_PER_DSP;
	table.part_map_valid = 0;
	memset(table.part, 0, sizeof table.part);
	for (unsigned field = 0; field < sizeof neutral; field++)
		dsps_send(DSP_MSG_PART_PARAM, 0, field, neutral[field]);
	dsps_send(DSP_MSG_PART_PARAM, 0, sizeof neutral, global_settings.velocity_curve);
	for (PartRecord &part : part_records)
		part.enable = &part == part_records;
	voice_parts_send(false);
	global_settings.multi_mode = 0;
}

/* With the transition off or on the DSPs build the wavetables of the part too. */
void part_engine_send(const PartRecord &part, bool build)
{
	unsigned transition = part.params[SP_TRANSITION_ENABLE];

	dsps_send(DSP_MSG_SOUND_PARAM_INT, part.index, k::DSP_INT_TRANSITION_ENABLE, build ? transition : TRANSITION_NEITHER);
	dsps_send(DSP_MSG_PART_OSC_MODE, part.index, part.params[SP_MMWMODE]);
	dsps_send(DSP_MSG_SOUND_PARAM_INT, part.index, k::DSP_INT_TRANSITION_ENABLE, transition);
}

/* The voice map, then the engine of each part for its new voices. In 1.11 the DSPs built all wavetables again here,
   half a second without sound. They have one user wavetable for each oscillator, the one sent last, so all parts with
   user wavetables then played those of the last part. */
void dsp_resend_voice_map_and_engine_modes()
{
	dsp_send_voice_map(voice_alloc_table.count);
	for (const PartRecord &part : part_records)
		part_engine_send(part, !dsps_have_wavetables(part.index, part.params[SP_MMWMODE]));
}

bool part_pan_set(PartRecord *part, int pan)
{
	part->pan = pan;
	dsps_send(DSP_MSG_PART_PARAM, part->index, PART_FIELD_PAN, pan_to_dsp(pan));
	return true;
}
