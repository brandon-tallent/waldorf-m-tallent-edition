/* What a sound has beyond 1.11: the effect slot with its 21 parameters from SP_EFFECT on, and the two envelope curves. */
#pragma once
#include "effect.h"
#include "sound.h"
#include "storage_files.h"
#include "ui.h"

/* 1.11 has 238 parameters. The others lie behind them in a part record, where 1.11 has nothing: params[] of a part goes
   on to SP_SOUND_END. A SoundRecord alone ends before them. */
enum {
	SP_EFFECT = SOUND_PARAM_COUNT,
	SP_ATTACK_CURVE = SP_EFFECT + EFFECT_PARAMS,	/* Regen envelopes (dsp/regen.cpp): -64 to CURVE_MAX, 0 as in 1.11 */
	SP_DECAY_CURVE,
	SP_SOUND_END
};
enum { CURVE_MAX = 127 };
/* On: another sound in the part leaves the effect or the curves as they are, and a store gives the sound its own. A lock belongs
   to the part and to no sound, only the panel sets it, and it is off after power-on. */
enum { SP_EFFECT_LOCK = SP_SOUND_END, SP_CURVE_LOCK };
struct EffectValues {
	int8_t v[EFFECT_PARAMS];
};
struct EnvelopeCurves {
	int8_t attack, decay;
};
struct SoundExtra {
	EffectValues effect;
	EnvelopeCurves curves;
};

inline bool is_effect_param(int param)
{
	return param >= SP_EFFECT && (param < SP_ATTACK_CURVE || param == SP_EFFECT_LOCK);
}
/* The curves and their lock. */
inline bool is_curve_param(int param)
{
	return param >= SP_ATTACK_CURVE && param != SP_EFFECT_LOCK;
}
/* A parameter of 1.11 with the same value text and bar, and but for the effect type and the curves the same range. */
int param_like(int param);
/* The type of a parameter (sound_param_type_table). */
int param_type(int param);
/* A value within the range of its parameter. */
int param_limited(int param, int value);

extern const EffectValues effect_defaults;
extern const SoundExtra extra_defaults;
/* The effect and the curves of the sound with these parameters: of a part, or behind the sound in the slot; Off for a sound that was
   stored without one, and curves of 0. */
void extra_read(const SoundSlot &slot, const int16_t *params, SoundExtra &extra);
/* Puts them behind the sound in the slot. */
void extra_write(SoundSlot &slot, const int16_t *params, const SoundExtra &extra);
/* Into a part and the DSPs, whether it is locked or not. */
void effect_apply(PartRecord *part, const EffectValues &effect);
EnvelopeCurves curves_of(const PartRecord &part);
void curves_apply(PartRecord *part, const EnvelopeCurves &curves);
/* As effect_own and effect_edited. */
EnvelopeCurves &curves_own(const PartRecord &part);
void curves_edited(const PartRecord &part);
/* The effect that plays in a part. */
EffectValues effect_heard(const PartRecord &part);
/* The effect that belongs to the sound of a part. It is another one than plays when the sound came with the lock on. */
EffectValues &effect_own(const PartRecord &part);
/* After a change of the effect: without the lock it belongs to the sound. */
void effect_edited(const PartRecord &part);
/* Before a sound goes into a slot of a bank, and before a slot gets the Init Sound. */
void extra_store(SoundIo *io, int bank, const SoundRecord *sound);
void extra_erase(SoundIo *io, int bank);

/* ---- the panel (effect_page.cpp) ---- */
enum { GRAPH_EFFECT = 22 };	/* the main view with the picture of the effect, after GRAPH_WARP2 */
/* The sub-pages of the effect follow those of the digital filter on the MIX page; true when it is done. */
bool effect_page_set_subpage(SectionPage *page, unsigned subpage) LABEL(effect_page_set_subpage);
/* The MIX button on the MIX page: mixer, digital filter, effect. */
int mix_page_next_subpage(int subpage);
bool mix_page_next_group(SectionPage *page) LABEL(mix_page_next_group);
/* These three take the curves too. */
bool effect_param_name(int param, const char **name);
/* The sub-page of the curves follows those of 1.11 on the ENV page (envelope_picture.cpp). */
bool env_curves_set_subpage(SectionPage *page, unsigned subpage) LABEL(env_curves_set_subpage);
/* Sees every event of the ENV page first; true when it is done. */
bool env_page_event(SectionPage *page, int code, int value, int type) LABEL(env_page_event);
bool effect_param_text(int param, int value, char *out);
/* Before the value bar draws. */
void effect_bar_scale(BarWidget *bar);
bool effect_picture_draw(MainView *view, int kind);
/* The panel has changed the type: settings 4 to 6 that stood where they do nothing do so again. */
void effect_settings_rest(PartRecord *part, int old_type);
/* The value that a push of the dial gives. */
int effect_param_default(int param);
