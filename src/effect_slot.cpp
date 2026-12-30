/* The effect slot and the envelope curves of a sound: their parameters in a part, in a slot of a bank file and on the way to the DSPs. */
#include <string.h>
#include "bank_files.h"
#include "effect_slot.h"
#include "host_constants.h"
#include "host_data.h"
#include "voices.h"

/* Time 26 ms, Feedback 90, and with Mix 64 all of the sound and all of a Spiral or Crystal. */
const EffectValues effect_defaults = {{EFFECT_OFF, 80, 90, EFFECT_CENTRE}};
const SoundExtra extra_defaults = {{{EFFECT_OFF, 80, 90, EFFECT_CENTRE}}, {0, 0}};

int param_like(int param)
{
	unsigned n = param - SP_EFFECT;

	if (param >= SP_SOUND_END)
		return SP_DIGIVCF_ENABLED;	/* a lock: off, on */
	if (is_curve_param(param))
		return SP_VCF_MOD2_AMOUNT;
	if (!is_effect_param(param))
		return param;
	if (n < EFFECT_KNOBS)
		return SP_VCF_CUTOFF;
	return (n - EFFECT_KNOBS) % 2 ? SP_VCF_MOD2_AMOUNT : SP_VCF_MOD2_SOURCE;
}

int param_type(int param)
{
	return static_cast<int8_t>(sound_param_type_table[param_like(param) + 1]);
}

void sound_set_param_clamped(SoundRecord *sound, int32_t param, int32_t value)
{
	sound->params[param] = param_limited(param, value);
}

int param_limited(int param, int value)
{
	const int32_t type = param_type(param);
	Range range = param_type_range(type);

	if (param == SP_EFFECT)
		range.max = EFFECT_TYPES - 1;
	else if (is_curve_param(param) && param != SP_CURVE_LOCK)
		range.max = CURVE_MAX;
	return value < range.min ? range.min : value > range.max ? range.max : value;
}

/* ---- behind the sound in its slot ---- */

/* 1.11 and the releases before this one write a slot with whatever was behind the last sound. The check belongs to the
   238 parameters too, so that the effect of another sound is not taken. */
struct StoredExtra {
	uint32_t check;
	EffectValues effect;
	uint32_t curves_check;		/* the releases before the curves know nothing of this */
	EnvelopeCurves curves;
};
static_assert(sizeof(StoredExtra) <= sizeof(SoundSlot::unused), "behind a sound");

static StoredExtra &stored_extra(SoundSlot &slot)
{
	return *reinterpret_cast<StoredExtra *>(slot.unused);
}

template <class Values> static uint32_t check_of(const int16_t *params, const Values &values)
{
	enum { SEED = 5381, FACTOR = 33 };	/* the string hash of D. J. Bernstein */
	uint32_t check = SEED;

	for (int i = 0; i < SOUND_PARAM_COUNT; i++)
		check = check * FACTOR ^ static_cast<uint16_t>(params[i]);
	for (unsigned i = 0; i < sizeof values; i++)
		check = check * FACTOR ^ reinterpret_cast<const uint8_t *>(&values)[i];
	return check;
}

void extra_read(const SoundSlot &slot, const int16_t *params, SoundExtra &extra)
{
	const StoredExtra &stored = stored_extra(const_cast<SoundSlot &>(slot));

	for (const PartRecord &part : part_records)
		if (params == part.params) {
			extra = {effect_heard(part), curves_of(part)};
			return;
		}
	extra.effect = stored.check == check_of(params, stored.effect) ? stored.effect : effect_defaults;
	extra.curves = stored.curves_check == check_of(params, stored.curves) ? stored.curves : extra_defaults.curves;
}

void extra_write(SoundSlot &slot, const int16_t *params, const SoundExtra &extra)
{
	stored_extra(slot) = {check_of(params, extra.effect), extra.effect, check_of(params, extra.curves), extra.curves};
}

void extra_store(SoundIo *io, int bank, const SoundRecord *sound)
{
	SoundExtra extra;

	extra_read(io->record, sound->params, extra);
	for (const PartRecord &part : part_records)
		if (sound->params == part.params) {
			effect_edited(part);
			extra.effect = effect_own(part);
			curves_edited(part);
			extra.curves = curves_own(part);
		}
	sound_bank_ensure(io, bank);
	extra_write(io->record, sound->params, extra);
}

void extra_erase(SoundIo *io, int bank)
{
	stored_extra(io->record).check = 0;
	stored_extra(io->record).curves_check = 0;
	sound_bank_ensure(io, bank);
}

/* ---- in a part ---- */

FEATURE_RAM static EffectValues own_effects[PART_COUNT];

EffectValues effect_heard(const PartRecord &part)
{
	EffectValues effect;

	for (int i = 0; i < EFFECT_PARAMS; i++)
		effect.v[i] = part.params[SP_EFFECT + i];
	return effect;
}

EffectValues &effect_own(const PartRecord &part)
{
	return own_effects[part.index];
}

void effect_edited(const PartRecord &part)
{
	if (part.params[SP_EFFECT_LOCK] == 0)
		effect_own(part) = effect_heard(part);
}

/* The type goes last: the DSPs then start an effect with its values. */
void effect_apply(PartRecord *part, const EffectValues &effect)
{
	for (int i = EFFECT_PARAMS - 1; i >= 0; i--)
		sound_set_param(part, SP_EFFECT + i, effect.v[i]);
}

/* ---- the envelope curves ---- */

FEATURE_RAM static EnvelopeCurves own_curves[PART_COUNT];

EnvelopeCurves curves_of(const PartRecord &part)
{
	return {static_cast<int8_t>(part.params[SP_ATTACK_CURVE]), static_cast<int8_t>(part.params[SP_DECAY_CURVE])};
}

EnvelopeCurves &curves_own(const PartRecord &part)
{
	return own_curves[part.index];
}

void curves_edited(const PartRecord &part)
{
	if (part.params[SP_CURVE_LOCK] == 0)
		curves_own(part) = curves_of(part);
}

void curves_apply(PartRecord *part, const EnvelopeCurves &curves)
{
	sound_set_param(part, SP_ATTACK_CURVE, curves.attack);
	sound_set_param(part, SP_DECAY_CURVE, curves.decay);
}
