/* The arpeggiator, the MIDI clock and what they share with other devices. */
#include <stdlib.h>
#include "arp_midi.h"
#include "app_task.h"
#include "arp.h"
#include "micros.h"
#include "sound.h"
#include "system.h"

enum {
	CLOCK_GONE_US = 300000,
	CLOCKS_AVERAGED = 12,		/* 1.11 takes the tick from this many intervals; a pause among them spoils it */
	NEW_TEMPO_PART = 32,		/* a beat that differs by more than this part is another tempo */
	SMOOTHING = 16,
	US_PER_MINUTE = 60000000,
};

/* The external clock, for the page. */
FEATURE_RAM static struct {
	int beat_us;			/* smoothed */
	int clocks;			/* since the last pause, up to CLOCKS_AVERAGED + 1 */
} incoming;

/* The clock sync of the Global LFO as the DSPs have it. They keep it when only the host restarts, as after an update
   over USB, so the first one is always sent. */
struct LfoSync {
	uint16_t tempo;			/* BPM; a running clock sends its own with each beat */
	uint8_t synced, bar;
	uint8_t known;			/* sent since the start */
};
FEATURE_RAM static LfoSync lfo_sent;

/* A transport message to the clock, the arpeggiator and the outputs that MIDI Clock Send names. 1.11 sent it to both
   outputs in every case, so a sound without arpeggiator stopped the sequencer. */
static void transport_send(uint8_t status)
{
	uint8_t message[] = {status, 0, 0};

	midi_realtime_handler(status);
	arp_process_message(message);
	if (global_settings.midi_clock_send & OUTPUT_DIN)
		midi_din_tx_ring_ptr->transmit(message, 1);
	if (global_settings.midi_clock_send & OUTPUT_USB)
		usb_midi_send_short(usb_midi_device.tx, status);
}

void arp_transport_start()
{
	transport_send(MIDI_START);
}

/* The M stops its own clock; a clock that another device sends runs on. Without the Stop, 1.11 left the arpeggiator
   taking the keys until the next clock. */
void arp_transport_end()
{
	uint8_t stop[] = {MIDI_STOP, 0, 0};

	if (midi_clock.running && !midi_clock.external)
		transport_send(MIDI_STOP);
	else if (arp.run_mode)
		arp_process_message(stop);
}

/* With MPE on each key has its own channel. 1.11 took only the Global channel, and the notes of an MPE keyboard went
   past the arpeggiator. */
bool arp_takes_note(uint32_t status)
{
	return status < MIDI_POLY_PRESSURE && global_settings.mpe_enabled == 1 && global_settings.multi_mode == 0;
}

/* Clock Mode Auto takes its own tempo 0.3 s after the last clock. 1.11 never set this time, so Auto lost each clock at
   once and the arpeggiator ran on both. */
void midi_clock_stamp()
{
	uint64_t now = micros_since_boot();
	int beat = midi_clock.ppq * midi_clock.tick_us, off = beat - incoming.beat_us;

	if (now - midi_clock.last_clock_us > CLOCK_GONE_US)
		incoming.clocks = 0;
	else if (incoming.clocks <= CLOCKS_AVERAGED)
		incoming.clocks++;
	/* The tick is 0 at the first clock after a Start. */
	if (beat && abs(off) > incoming.beat_us / NEW_TEMPO_PART)
		incoming.beat_us = beat;
	else if (beat)
		incoming.beat_us += off / SMOOTHING;
	midi_clock.last_clock_us = now;
}

uint32_t midi_clock_beat_us()
{
	if (incoming.clocks <= CLOCKS_AVERAGED || micros_since_boot() - midi_clock.last_clock_us > CLOCK_GONE_US)
		return 0;
	return incoming.beat_us;
}

/* 1.11 ran on at the last tempo of the external clock, cut to whole BPM. After a change from Ext it also ran through
   every tick of the time spent there, as fast as it could. */
void midi_clock_own_tempo()
{
	int tempo = arp.settings.tempo;
	uint64_t now = micros_since_boot();

	if (midi_clock.next_tick_us < now)
		midi_clock.next_tick_us = now;
	midi_clock.tempo_bpm = tempo;
	midi_clock.tick_us = US_PER_MINUTE / (midi_clock.ppq * tempo);
}

/* The tempo of the clock in use; between two external clocks the one that was sent last. */
static int lfo_tempo()
{
	uint32_t beat = midi_clock.external ? midi_clock_beat_us() : 0;

	if (beat)
		return (US_PER_MINUTE + beat / 2) / beat;
	return midi_clock.external && lfo_sent.tempo ? lfo_sent.tempo : midi_clock.tempo_bpm;
}

void lfo_sync_check()
{
	int tempo = global_settings.lfo_midisynced ? lfo_tempo() : 0;
	LfoSync now = {static_cast<uint16_t>(midi_clock.running ? lfo_sent.tempo : tempo), global_settings.lfo_midisynced,
		       global_settings.lfo_midisynced ? global_settings.lfo_sync_bar : static_cast<uint8_t>(0), 1};

	if (lfo_sent.known && now.synced == lfo_sent.synced && now.bar == lfo_sent.bar && now.tempo == lfo_sent.tempo)
		return;
	now.tempo = tempo;
	lfo_sent = now;
	for (uint32_t dsp = 0; dsp < system_dsp_count; dsp++)
		dsp_send_global_lfo_sync(tempo, now.bar, now.synced, dsp);
}

/* A beat is every 24th tick from Start. 1.11 counted on over Stop and Start, so the Arp LED blinked beside the beat. */
void clock_beats_align(uint8_t *frame)
{
	*reinterpret_cast<uint16_t *>(frame + FRAME_CLOCK_BEATS) = (midi_clock.position_scaled - 1) % midi_clock.ppq;
}
