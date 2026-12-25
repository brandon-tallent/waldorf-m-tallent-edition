/* Knob pickup: how a front-panel pot takes over a sound parameter whose stored value differs from the
   knob position. Jump writes the knob value at once (1.11); Pickup leaves the value until the knob
   passes it; Scale moves the value toward the end the knob turns to, so both reach it together. */
#include "screens.h"
#include "sound.h"
#include "arp.h"
#include "event_ring.h"
#include "host_constants.h"

enum KnobMode : uint8_t { KNOB_JUMP = 0, KNOB_PICKUP = 1, KNOB_SCALE = 2 };
enum {
	POTS = 20,
	POT_STEPS = 1023,
	BIPOLAR_TYPE = 1,
	BIPOLAR_DETENT = 5,
	FRACTION_BITS = 8,	/* Scale keeps the value in 1/256 steps so small knob moves add up */
	MARK_TRAVEL = 126,	/* columns a mark of two pixels has on the bar */
	MARK_TOP = 2,
	MARK_HEIGHT = 11,
	BAR_INSIDE = 128,	/* columns between the frame lines at the ends of the bar */
};

/* written: the value this pot last left the parameter at; knob: the last knob value; part: the part it
   was on. A changed part or value (patch load, MIDI, encoder) starts a new pickup. */
struct KnobState {
	int32_t fraction;
	int16_t written;
	int16_t knob;
	uint8_t param;		/* 0: free. No pot sets sound parameter 0 */
	uint8_t part;
	bool caught;
};

FEATURE_RAM uint8_t knob_modes[2];
FEATURE_RAM static KnobState knobs[POTS];
/* The knob that has not reached its parameter: the parameter (0: none), the value and the knob. */
FEATURE_RAM static struct {
	int16_t param, value, knob;
} mark;

static Range range_of(int param)
{
	int32_t type = static_cast<int8_t>(sound_param_type_table[param + 1]);

	return param_type_range(type);
}

/* Value of a sound parameter for a pot position (0..1023): the position over the range of the parameter.
   Bipolar parameters have a centre detent: positions within 5 of zero give 0, and each side is stretched
   over the rest of its half. */
static int pot_value(int param, int position, const Range &range)
{
	int value = range.min + position * (range.max - range.min) / POT_STEPS;

	if (static_cast<int8_t>(sound_param_type_table[param + 1]) != BIPOLAR_TYPE)
		return value;
	if (value < -BIPOLAR_DETENT)
		return range.min + (value - range.min) * -range.min / (-BIPOLAR_DETENT - range.min);
	if (value > BIPOLAR_DETENT)
		return (value - BIPOLAR_DETENT) * range.max / (range.max - BIPOLAR_DETENT);
	return 0;
}

static int sign(int value)
{
	return (value > 0) - (value < 0);
}

/* The value after the knob went from s.knob to `knob`: `stored` while the knob has not reached it. */
static int pick_up(KnobState &s, int knob, int stored, bool scale, const Range &range)
{
	if (s.caught)
		return knob;
	s.caught = sign(s.knob - stored) != sign(knob - stored);
	if (s.caught || !scale)
		return s.caught ? knob : stored;
	/* Up, the distance to the top shrinks in proportion to the knob's; down, the distance to the bottom. */
	int end = knob > s.knob ? range.max : range.min;

	if (end != s.knob)
		s.fraction += (knob - s.knob) * ((end << FRACTION_BITS) - s.fraction) / (end - s.knob);
	int value = (s.fraction + (1 << (FRACTION_BITS - 1))) >> FRACTION_BITS;

	s.caught = sign(knob - value) != sign(knob - stored);
	return s.caught ? knob : value;
}

/* A pot of the panel moved to `position` for a sound parameter of the current part. */
void pot_param_set(int param, int position)
{
	int part = part_state[k::SEL_PART];
	PartRecord *record = &part_records[part];
	const Range range = range_of(param);
	int knob = pot_value(param, position, range);
	int stored = record->params[param], value = knob;
	int mode = knob_modes[part_state[k::SEL_MULTI_ACTIVE] == 1];
	KnobState *s = knobs;

	while (s->param != param && s->param != 0 && s != &knobs[POTS - 1])
		s++;
	if (mode != KNOB_JUMP) {
		if (s->param != param || s->part != part || s->written != stored) {
			if (s->param != param)
				s->knob = knob;
			s->param = param;
			s->part = part;
			s->caught = knob == stored;
			s->fraction = stored << FRACTION_BITS;
		}
		value = pick_up(*s, knob, stored, mode == KNOB_SCALE, range);
	}
	if (s->param == param)
		s->knob = knob;		/* in Jump too: the other mode can have Pickup */
	if (value != stored || mode == KNOB_JUMP) {
		sound_edit_param(record, param, value);
		if (param >= SP_ARP_MODE)
			sound_param_apply_arp_lfo(param, value);
		event_post(param, record->params[param], UI_EVT_KNOB);
	} else {
		event_post(param, value, UI_EVT_KNOB_HELD);	/* the readout shows the bar and the mark */
	}
	if (mode != KNOB_JUMP) {
		s->written = record->params[param];
		if (!s->caught)
			mark = {static_cast<int16_t>(param), s->written, static_cast<int16_t>(knob)};
	}
	if (mark.param == param && (mode == KNOB_JUMP || s->caught))
		mark.param = 0;
}

void value_bar_draw(BarWidget *bar)
{
	bool marked = mark.param != 0 && bar->param == mark.param && bar->value == mark.value;

	/* The line inside the frame at the top and bottom, where 1.11 left bits of a longer readout. */
	lcd_draw_hline(bar->display, bar->x + 1, bar->y + 1, BAR_INSIDE, COLOR_BLACK);
	lcd_draw_hline(bar->display, bar->x + 1, bar->y + bar->height - 1, BAR_INSIDE, COLOR_BLACK);
	voice_limit_bar_scale(bar);
	widget_scale_value(bar);
	if (marked) {
		const Range range = range_of(mark.param);
		int column = (mark.knob - range.min) * MARK_TRAVEL / (range.max - range.min);

		lcd_fill_rect(bar->display, bar->x + column, bar->y + MARK_TOP, 2, MARK_HEIGHT, COLOR_WHITE);
	}
}
