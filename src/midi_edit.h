/* Sound and Multi edits over MIDI, in and out. */
#pragma once
#include "feature.h"
#include "part_record.h"

/* ---- out (midi_out_panel.cpp): what the panel changes, to the outputs Controls Send selects ---- */
/* The control change of a knob; 1.11's function. CC 38 is the data entry of an NRPN, so Osc 2 Octave, which
   1.11 sends as CC 38, goes out as a Sound Parameter message. */
void midi_send_control_change(uint32_t controller, uint32_t value) LABEL(midi_send_control_change);
/* A sound parameter event before it is dispatched: a parameter without a controller goes out as a Sound
   Parameter message (71h), one MIDI has set goes nowhere. Returns the parameter number. */
uint32_t midi_knob_out(uint32_t code, int value);
/* part_set_field for the encoders of the Multi page: also sends the Multi Parameter message (7Bh). */
void part_set_field_out(PartRecord *record, int field, int value) LABEL(part_set_field_out);
/* part_assign_sound for a sound loaded on the panel: also sends Bank Select (CC 32) and Program Change. */
void part_assign_sound_out(void *view, int bank, int slot, int part) LABEL(part_assign_sound_out);
/* Sends the State message (61h) when the mode or the selected part has changed. */
void midi_state_out();
/* F0 3E 30 00 61, mode (0 Single, 1 Multi), bank, sound, arrangement slot, voice count, selected part, F7. */
void midi_state_bytes(uint8_t out[12]);

/* ---- in (midi_edit.cpp) ---- */
/* Event UI_EVT_SET_SOUND_PARAM, code = part << 8 | parameter: writes a sound parameter that came as SysEx or
   NRPN. The arpeggiator, a user wavetable and the transition follow, as they do on the panel. */
void midi_edit_apply(uint32_t code, int value);
/* sound_edit_param for a control change: the page on screen follows. */
void midi_control_edit(PartRecord *part, int param, int value) LABEL(midi_control_edit);
/* The NRPN controllers of a channel; false for any other. CC 99 and 98 select a sound parameter, CC 6 takes
   the high 7 bits of the value and CC 38 the low 7 and applies it. The value is that of the Sound Parameter
   message: 8192 plus the value; for Transition Start and End its low 14 bits, bit 14 stays. CC 101 or 100, or
   the number 127/127, deselects. */
bool midi_nrpn(PartRecord *part, unsigned channel, unsigned controller, unsigned value) LABEL(midi_nrpn);
