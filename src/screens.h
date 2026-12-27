/* What the features change on the sound edit screens. */
#pragma once
#include "feature.h"
#include "ui.h"

/* ---- drawing (screens.cpp) ---- */
/* Moves the readout to the top row and the two titles to just above the encoder cells, beside the values
   they name. Runs once, before the Screen Task. */
void sound_edit_layout();
/* The sound name was drawn: draws the readout again if it shows, which shares the top row. 1.11 left the
   name over the parameter and its value beside it. */
void sound_edit_readout_on_top();
/* The main view is about to draw: clears its change marks first, so a change the App task makes meanwhile
   draws again on the next update. 1.11 cleared them afterwards and lost it. */
void main_view_marks_clear(MainView *view) LABEL(main_view_marks_clear);

/* ---- the sound view (sound_view.cpp) ---- */
/* Sees every event of the sound view first; true when it is done. */
bool sound_view_event(SoundView *view, int code, int value, int type) LABEL(sound_view_event);
/* Another step of this encoder is in the event queue. */
bool encoder_waits(unsigned code);
/* The title of a sound was drawn: draws the Recall row for the same sound. */
void sound_view_recall_row(void *view) LABEL(sound_view_recall_row);
/* part_assign_sound for MIDI Bank Select in Multi mode: `link` is the sound of the part, which counts from
   1; 1.11 passed it as a card slot, which counts from 0. */
void part_assign_linked(void *view, int bank, int link, int part) LABEL(part_assign_linked);

/* ---- parameters without effect (param_inactive.cpp) ---- */
/* Whether the current settings of a part leave a sound parameter without effect. */
bool sound_param_inactive(const PartRecord *part, int param);
/* Before an encoder cell draws: grey for a parameter without effect. */
void param_cell_dim(ParamCell *cell) LABEL(param_cell_dim);
/* Sees every event of a section page first; true when it is done. */
bool section_page_event(SectionPage *page, int code, int value, int type) LABEL(section_page_event);

/* ---- the voice limit of a sound (voice_limit.cpp) ---- */
extern const char str_v_max[];
/* The value text of the voice limit at 0; false for any other value or parameter. */
bool voice_limit_text(const int *param, int value, char *text) LABEL(voice_limit_text);
/* Before the value bar draws. */
void voice_limit_bar_scale(BarWidget *bar);

/* ---- knob pickup (knob_pickup.cpp) ---- */
extern uint8_t knob_modes[2];	/* Global parameters 86 and 87: Single, Multi */
/* Draws the value bar, with a white mark at the knob while it has not reached the value. */
void value_bar_draw(BarWidget *bar) LABEL(value_bar_draw);
/* The names of the parts that are off are drawn again after the main view has cleared its area. */
void main_view_parts_forget(MainView *view) LABEL(main_view_parts_forget);
/* The strncpy at the start of a name edit: the name to the undo copy, with spaces up to the cursor. */
char *name_undo_copy(char *undo, const char *name, size_t length) LABEL(name_undo_copy);
