/* The voices of the DSPs: which part plays each one, and the notes of the parts. 1.11 has one list of held notes
   and one pedal for all four parts, keeps its busy voices after the DSPs reset theirs, plays the note of a part
   without voices on the voice of another part, and goes back to a held note with the release velocity. */
#include "voices.h"
#include "dsp_files.h"
#include "dsp_send.h"
#include "effect_slot.h"
#include "micros.h"
#include "midi.h"
#include "part_midi.h"
#include "platform.h"
#include "sound.h"
#include "sound_change.h"
#include "sound_load.h"
#include "storage_files.h"
#include "system.h"
#include "voice_spread.h"

enum {
	VOICES_PER_DSP = 8,
	HELD_MAX = 8,
	CHANNEL_SHIFT = 4,	/* of the channel in the voice byte of a Note On */
	TOGGLE_SHIFT = 7,	/* of the bit in its note byte that flips with every Note On */
	TRANSITION_NEITHER = 2,	/* not off (0), not on (1) */
	TAIL_MS = 10000,	/* of an effect that no sound plays any more */
	BEND_CENTER = 8192,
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
FEATURE_RAM static uint8_t next_place[PART_COUNT];	/* of Voice Spread */
/* The effect that all voices of a DSP share (Spiral, Crystal, Hall, Room). */
FEATURE_RAM static bool effect_on;
FEATURE_RAM static bool effect_ends;	/* no part has one any more, but its tail still rings */
FEATURE_RAM static uint8_t effect_owner;	/* the part whose type and settings play */
FEATURE_RAM static uint32_t effect_end_ms;
FEATURE_RAM static uint8_t parts_known;	/* a bit for each part whose sound is in the DSPs, and no note from before a change */
FEATURE_RAM uint8_t notes_at_change;

void dsps_send(unsigned message, unsigned index, unsigned low, unsigned high)
{
	dsps_link_send({static_cast<uint8_t>(message), static_cast<uint8_t>(index), static_cast<uint8_t>(low), static_cast<uint8_t>(high)});
}

static void voice_send(unsigned voice, unsigned message, unsigned low, unsigned high, unsigned channel = 0)
{
	const VoiceObject &object = voice_objects[voice];
	DspFrame frame = {static_cast<uint8_t>(message), static_cast<uint8_t>(object.local_index | channel << CHANNEL_SHIFT),
		static_cast<uint8_t>(low), static_cast<uint8_t>(high)};

	dsp_link_send(&frame, object.dsp_port);
}

static void voice_send_on(const PartRecord &part, unsigned voice, unsigned note, unsigned velocity, unsigned channel)
{
	uint8_t &next = next_place[part.index];

	voice_send(voice, FRAME_VOICE_PLACE, next, 0);
	next = next + 1 < SPREAD_PLACES ? next + 1 : 0;
	note_on_toggle ^= 1;
	voice_send(voice, DSP_MSG_NOTE_ON, note | note_on_toggle << TOGGLE_SHIFT, velocity, channel);
}

static void mono_reset(PartRecord &part)
{
	held_notes[part.index].count = 0;
	part.voice = VOICE_NONE;
}

/* The voices for notes: all but the two of each DSP that play the effect. With two DSPs the voices take turns, so these
   are the first ones in both units. */
static unsigned note_voices()
{
	return effect_on ? voice_alloc_table.count * EFFECT_FIRST_VOICE / VOICES_PER_DSP : voice_alloc_table.count;
}

/* The first part with an effect that is on; PART_COUNT: none. */
static unsigned effect_part()
{
	unsigned part = 0;

	while (part < PART_COUNT && (!part_records[part].enable || part_records[part].params[SP_EFFECT] == EFFECT_OFF))
		part++;
	return part;
}

static bool voice_serves(unsigned voice, const PartRecord &part)
{
	return !voice_alloc_table.part_map_valid || voice_alloc_table.part[voice] == part.index;
}

/* The voices that new notes of a part can take are those below this number. A Multi has its own voice map. Those that
   play the effect are behind the others. */
static unsigned voice_limit(const PartRecord &part)
{
	unsigned limit = voice_alloc_table.part_map_valid ? 0 : part.params[SP_VOICE_LIMIT], most = note_voices();

	return limit != 0 && limit < most ? limit : most;
}

/* What each part gets of the voices: the enabled parts in turn as many as they ask for. The effect has its own from the rest,
   and then from the part with the most. Returns what is left over. */
static unsigned voices_divide(uint8_t *shares, unsigned for_effect)
{
	unsigned left = voice_alloc_table.count;

	for (const PartRecord &part : part_records) {
		const unsigned share = !part.enable ? 0 : part.voices < left ? part.voices : left;

		shares[part.index] = share;
		left -= share;
	}
	for (; for_effect != 0; for_effect--) {
		unsigned most = 0;

		if (left != 0) {
			left--;
			continue;
		}
		for (unsigned part = 1; part < PART_COUNT; part++)
			if (shares[part] >= shares[most])
				most = part;
		shares[most]--;
	}
	return left;
}

/* The parts one after another, and part 1 has what is left over, as in 1.11. */
static void voices_in_turn()
{
	uint8_t *voice = voice_alloc_table.part, shares[PART_COUNT];

	voices_divide(shares, 0);
	memset(voice, 0, sizeof voice_alloc_table.part);
	for (unsigned part = 0; part < PART_COUNT; voice += shares[part++])
		memset(voice, part, shares[part]);
}

/* What the effect takes or gives back changes the shares. A voice stays with its part as far as the share goes. */
static void voice_map_fill()
{
	VoiceAllocTable &table = voice_alloc_table;
	const unsigned count = note_voices();
	uint8_t shares[PART_COUNT];
	const unsigned left = voices_divide(shares, table.count - count);

	shares[0] += left;
	for (unsigned voice = 0; voice < count; voice++)
		if (shares[table.part[voice]] != 0)
			shares[table.part[voice]]--;
		else
			table.part[voice] = VOICE_NONE;
	for (unsigned voice = 0, part = 0; voice < count; voice++)
		if (table.part[voice] == VOICE_NONE) {
			while (shares[part] == 0)
				part++;
			shares[part]--;
			table.part[voice] = part;
		}
	/* The effect plays on the aux output of its part. */
	memset(&table.part[count], effect_owner, table.count - count);
}

/* The effect begins, ends or goes to another part. The voices that change hands lose their note, the others play on. */
static void voices_share()
{
	VoiceAllocTable &table = voice_alloc_table;
	uint8_t before[sizeof table.part];

	memcpy(before, table.part, sizeof before);
	voice_map_fill();
	dsps_send(FRAME_EFFECT_VOICES, effect_owner, effect_on);
	for (unsigned voice = 0; voice < table.count; voice++) {
		const bool moves = table.part[voice] != before[voice];

		if (!moves && voice < note_voices())
			continue;
		table.busy[voice] = 0;
		for (PartRecord &part : part_records)
			if (part.voice == voice)
				mono_reset(part);
		if (moves)
			voice_send(voice, DSP_MSG_VOICE_TO_PART, table.part[voice], 0);
	}
}

/* The last voices of each DSP play notes again. */
static void effect_end()
{
	effect_on = effect_ends = false;
	voices_share();
}

/* Without the tail the part has more voices. A voice limit of its sound leaves those of the tail alone. */
static bool tail_in_the_way(const PartRecord &part)
{
	uint8_t with[PART_COUNT], without[PART_COUNT];

	if (!voice_alloc_table.part_map_valid)
		return voice_limit(part) == note_voices();
	const unsigned left = voices_divide(with, voice_alloc_table.count - note_voices()), all_left = voices_divide(without, 0);

	return without[part.index] > with[part.index] || (part.index == 0 && all_left > left);
}

void effect_tail_check()
{
	if (effect_ends && Milliseconds::now() - effect_end_ms > TAIL_MS)
		effect_end();
}

/* A voice for a note: the next free one of the part, else the one its steal mode takes, else none. */
static unsigned voice_take(const PartRecord &part, unsigned note, unsigned channel)
{
	VoiceAllocTable &table = voice_alloc_table;
	uint8_t &last = table.part_map_valid ? table.last_per_part[part.index] : table.last;
	unsigned mode = table.part_map_valid ? part.steal_mode : table.steal_type;
	unsigned limit = voice_limit(part), voice = table.next, taken = VOICE_NONE;
	uint32_t lowest = UINT32_MAX;
	bool free = false;

	for (unsigned left = table.count; left != 0; left--) {
		unsigned next = voice + 1 < table.count ? voice + 1 : 0;

		if (voice < limit && voice_serves(voice, part)) {
			uint32_t key = table.note[voice];

			if (!table.busy[voice]) {
				table.next = next;
				taken = voice;
				free = true;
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
	if (!free && effect_ends && tail_in_the_way(part)) {
		effect_end();
		return voice_take(part, note, channel);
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
		voice_send_on(part, part.voice, held.note[top], held.velocity[top], 0);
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
		voice_send_on(part, voice, note, velocity, channel);
}

void part_note_off(PartRecord &part, unsigned note, unsigned velocity, unsigned channel)
{
	VoiceAllocTable &table = voice_alloc_table;
	unsigned mode = play_mode(part);

	/* In the mono modes these are notes from before a change of the sound. */
	for (unsigned voice = 0; voice < table.count; voice++)
		if (table.busy[voice] && table.note[voice] == note && table.spare[voice] == channel && voice != part.voice &&
		    voice_serves(voice, part)) {
			table.busy[voice] = 0;
			voice_send(voice, DSP_MSG_NOTE_OFF, note, velocity);
			return;
		}
	if (mode != PLAY_POLY)
		mono_note_off(part, held_notes[part.index], mode != PLAY_RETRIGGER, note, velocity);
}

void part_pedal(PartRecord &part, bool down)
{
	held_notes[part.index].pedal = down;
}

/* The voice of a mono part plays on by itself, until the key of its note goes up. */
static void mono_leave(PartRecord &part)
{
	const HeldNotes &held = held_notes[part.index];

	if (part.voice != VOICE_NONE) {
		voice_alloc_table.busy[part.voice] = held.count != 0;
		if (held.count != 0)
			voice_alloc_table.note[part.voice] = held.note[held.count - 1];
	}
	mono_reset(part);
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

/* ---- another sound ---- */

/* The DSPs have room for a sound in each part that is off: the notes that keep theirs go there. */
static unsigned parts_unused()
{
	unsigned parts = 0;

	for (const PartRecord &part : part_records)
		if (!part.enable)
			parts |= 1 << part.index;
	return parts;
}

/* A pedal that was down when notes of another part went there would stay down. */
static void controllers_reset(const PartRecord &part)
{
	dsps_send(DSP_MSG_PITCH_BEND, part.index, BEND_CENTER & 0xff, BEND_CENTER >> 8);
	dsps_send(DSP_MSG_MOD_WHEEL, part.index);
	dsps_send(DSP_MSG_CHANNEL_PRESSURE, part.index);
	dsps_send(DSP_MSG_PART_SETTING, part.index, DSP_CTRL_SUSTAIN);
}

static void sound_change_send(PartRecord &part, unsigned how)
{
	const unsigned unused = parts_unused() & ~(1 << part.index);

	if (how == NOTES_KEEP && unused == 0)
		how = NOTES_CUT;
	if (how == NOTES_KEEP) {
		parts_known &= ~unused;
		mono_leave(part);
	} else {
		part_notes_end(part);
	}
	dsps_send(FRAME_SOUND_CHANGE, part.index, how, unused);
}

void part_sound_changes(PartRecord &part)
{
	const unsigned known = parts_known;

	parts_known |= 1 << part.index;
	if (!(known >> part.index & 1))
		controllers_reset(part);
	sound_change_send(part, notes_at_change);
}

/* The sound and the settings of a part that was off, from its record. */
static void part_send(PartRecord &part)
{
	static const uint8_t fields[] = {MP_VOLUME, MP_PAN, MP_PAN_MOD, MP_TRANSPOSE, MP_DETUNE, MP_VELOCITY_CURVE};

	for (int field : fields)
		part_set_field(&part, field, part_get_field(&part, field));
	effect_apply(&part, effect_heard(part));
	curves_apply(&part, curves_of(part));
	sound_apply(part.name, part.params, {effect_own(part), curves_own(part)}, &part);
}

/* ---- the parts ---- */

static void effect_choose()
{
	const unsigned part = effect_part();

	effect_ends = false;
	effect_on = part < PART_COUNT;
	if (effect_on)
		effect_owner = part;
}

/* The part of each voice, and the aux output of each part. Single plays on output 0. */
static void voice_parts_send(bool multi)
{
	dsps_send(FRAME_EFFECT_VOICES, effect_owner, effect_on);
	dsps_send(FRAME_SOUND_CHANGE, 0, PARTS_UNUSED, parts_unused());
	for (unsigned voice = 0; voice < voice_alloc_table.count; voice++)
		voice_send(voice, DSP_MSG_VOICE_TO_PART, voice_alloc_table.part[voice], 0);
	for (unsigned part = 0; part < PART_COUNT; part++)
		dsps_send(DSP_MSG_PART_AUX_OUT, part, multi ? part_records[part].aux_out : 0);
}

/* Multi. */
void dsp_send_voice_map(uint32_t count)
{
	dsp_all_notes_off();
	voice_alloc_table.count = count;
	effect_choose();
	voices_in_turn();
	voice_map_fill();
	voice_parts_send(true);
	voice_alloc_table.part_map_valid = 1;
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
	effect_choose();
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

/* 1.11 ended the notes of all parts and waited 4 ms before and after. */
void part_engine_changed(PartRecord &part)
{
	sound_change_send(part, NOTES_CUT);
	part_files_choose(part);
	part_files_first(part);
	part_engine_send(part, true);
}

/* The voice map, then the engine of each part for its new voices. In 1.11 the DSPs built all wavetables again here,
   half a second without sound. They have one user wavetable for each oscillator, the one sent last, so all parts with
   user wavetables then played those of the last part. A part that was off gets its whole sound. */
void dsp_resend_voice_map_and_engine_modes()
{
	dsp_send_voice_map(voice_alloc_table.count);
	for (PartRecord &part : part_records)
		if (part.enable && !(parts_known >> part.index & 1))
			part_send(part);
		else
			part_engine_send(part, false);
}

void effect_voices_update()
{
	const unsigned part = effect_part();
	const bool on = part < PART_COUNT, was_on = effect_on && !effect_ends;

	if ((on == was_on && (!on || part == effect_owner)) || part_state[k::PS_LOADING])
		return;
	effect_ends = !on;
	effect_end_ms = Milliseconds::now();
	if (on) {
		effect_on = true;
		effect_owner = part;
		voices_share();
	}
}

bool part_pan_set(PartRecord *part, int pan)
{
	part->pan = pan;
	dsps_send(DSP_MSG_PART_PARAM, part->index, PART_FIELD_PAN, pan_to_dsp(pan));
	return true;
}
