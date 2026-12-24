/* The arpeggiator, the MIDI clock and what they share with other devices. */
#pragma once
#include "feature.h"

/* The arpeggiator goes on with the clock stopped, or goes off. */
void arp_transport_start() LABEL(arp_transport_start);
void arp_transport_end() LABEL(arp_transport_end);
/* True for a note the arpeggiator takes although it is not on the Global channel. */
bool arp_takes_note(uint32_t status) LABEL(arp_takes_note);
/* A MIDI Clock has come. */
void midi_clock_stamp() LABEL(midi_clock_stamp);
/* The internal clock takes over, at the tempo of the sound: 0.3 s after the last external clock, and with MIDI Clock
   Mode set to Int or Auto. */
void midi_clock_own_tempo() LABEL(midi_clock_own_tempo);
/* Microseconds of a beat of the external clock; 0 until 13 clocks have come, and 0.3 s after the last. */
uint32_t midi_clock_beat_us();
/* Each round of the main loop: the DSPs get a change of the clock sync of the Global LFO, or of its tempo while no clock
   runs. 1.11 sent it on the beats of a running clock alone: without arpeggiator a synced LFO ran free, and a free LFO
   stayed synced behind a synced sound. */
void lfo_sync_check();
/* A clock tick has come and is not counted yet: sets the count of ticks since the last beat in the App task's frame. */
void clock_beats_align(uint8_t *frame) LABEL(clock_beats_align);

/* ---- the ARP page (arp_page.cpp) ---- */
/* A beat or a Stop, with the texts of the header set. */
void arp_page_beat(void *main_view) LABEL(arp_page_beat);
/* Each round of the main loop: the lamp goes off, and the header follows a change of the clock in use. */
void arp_page_check();
