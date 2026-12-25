# Changelog

Versions are MAJOR.MINOR.PATCH. Major: breaks sounds or the editor protocol.
Minor: features. Patch: fixes. The installer and the System pages of the M show
the version.

## Unreleased

### Fixed

- A Program Change or Bank Select for several parts of a Multi on one channel
  loads each sound once. In 1.11 four parts loaded theirs four times, which held
  up MIDI for a third of a second or more.

## 1.1.0 — 2026-12-25

### Added

- V.MAX on the Voice Allocator page limits the voices a sound plays in Single
  mode. With 3, the next chord of three notes cuts the release of the last one.
  The limit is stored with the sound; firmware 1.11 ignores it.
- V.STEAL and V.MAX are gray where they have no effect: in Multi mode, which has
  its own voice settings, and in the mono play modes.
- Single/Multi LED on page S4 sets what the LED of the Single/Multi encoder does.
  Blink is as in 1.11: on in Multi mode, blinking in Single mode with MPE. With
  Fade it fades slowly in Multi mode and is on in Single mode with MPE.

### Changed

- The Store page says sound or arrangement in every line, not record.

### Fixed

- A full queue of SysEx over USB no longer garbles the messages that wait in it.
  A message is lost only when there is no room for it, and notes are not lost
  with it.
- A file transfer that starts again with a wrong request no longer stops the M.
  The last block of a file can be sent again when its reply got lost.
- An engine or Glide edit over MIDI reaches the part it names, not the part
  selected on the panel, and works on every page.
- NRPN works with MPE on. It changed Osc 2 Octave.
- Knob Pickup and Scale know where a knob is after it moved in a mode with Jump.
- Shift with the page encoder, or on a modulation source, takes one step a
  detent, also when you turn fast.

### Fixed: panel and display

- The Store page takes every step of a fast turn of the Sound encoder. 1.11
  took only one.
- After you store to another slot, the Store page no longer warns about that
  slot.
- An arrangement stored to another slot takes its number. 1.11 kept the old one,
  so the next Store offered the slot of the original.

The fixes and the Fade LED are the work of Nick Breinich.

## 1.0.0 — 2026-12-23

First public release of the Waldorf M Tallent Edition, for units with firmware
1.11.

### Fixed: MIDI

- MIDI Clock Mode Auto follows the incoming clock. In 1.11 the arpeggiator ran
  at double speed, on a tempo cut to whole BPM.
- With MIDI Clock Mode Int the arpeggiator ignores the clock of other devices.
  1.11 played on both clocks, too fast and uneven.
- A change of MIDI Clock Mode from Ext to Int or Auto keeps time. In 1.11 the
  clock first ran through all the ticks of the time spent in Ext, and the
  arpeggiator played a burst of notes.
- A received clock is timed to the microsecond. Some were 1 ms off.
- The arpeggiator goes back to its own tempo when an external clock ends. In
  1.11 it kept the last tempo of the clock.
- Notes right behind a program change or a SysEx message play with the new
  sound. 1.11 played them first, and the load cut them off.
- Bank Select in Multi mode loads the sound the part is set to, not the one
  after it. The other parts of the Multi get their program changes too, also
  while the Multi page is open.
- SysEx messages sent without pauses no longer overwrite each other, and a
  SysEx message without its end no longer silences DIN MIDI.
- Up to 512 messages received while a sound is stored are kept. 1.11 kept 64, so
  notes went missing or hung.
- Reading a sound over SysEx no longer stops MIDI for half a second.
- A Multi dump goes out on DIN once instead of twice.
- A change of Single and Multi mode over SysEx takes effect before the messages
  behind it.
- A Transition switched on or changed over SysEx plays at once.
- Every Global parameter can be read and set over SysEx, limited to its range
  and at once.

### Fixed: sounds and parts

- Each part with a mono play mode has its own held notes and pedal. In a Multi
  they were shared, so parts droned or missed notes.
- A mono part returns to a held note with the velocity of that note.
- A change of the play mode ends the notes of the part. They droned before.
- All Notes Off reaches the mono play modes. It did nothing there.
- A part without voices stays silent. It played on the voices of other parts.
- Lock VCF gives the other parts the right Env Amount, Env Velocity and
  Keytrack. All three were 64 too low.
- Parts with Lock VCF keep the filter of their own sounds when a Multi loads.
  They got that of the last sound.
- The clock sync of the Global LFO works with the arpeggiator off, and a sound
  without sync runs at its own rate. In 1.11 the setting only took effect on
  the beats of a running clock.
- A recalled sound brings its arpeggiator and LFO sync settings. Those of the
  sound before stayed on.
- Sounds loaded one right after another arrive complete. The DSPs lost
  parameters and wavetables of the second one.
- User wavetables arrive complete. A lost sample shifted all waves of the
  oscillator until the next restart.
- A change of Voices, Enable or Aux in a Multi no longer swallows the notes of
  the next tenth of a second.
- A sound with the Modern engine is ready 0.15 s after you choose it instead of
  0.4 s.
- Pan R63 is all the way to the right. The left output kept 1.6 % of the sound.
- Single mode plays the whole keyboard and the Global velocity curve after a
  split Multi.
- The arpeggiator plays the notes of an MPE keyboard, and an MPE note starts
  with the bend, slide and pressure its channel already has.
- An arpeggiator that is off no longer stops a sequencer, and no longer takes
  the keys while the clock stands.
- No voice stays busy or hangs after a Recall, an engine change or a change of
  the Multi.
- Parts of a Multi with different user wavetables each play their own. All of
  them played those of the last part.
- The parts of an erased arrangement take pitch bend, controllers and program
  changes.

### Fixed: panel and display

- The display changes without flicker, and no change is lost: names and values
  edited over MIDI show at once.
- The Sound encoder takes every step of a fast turn and loads only the last
  sound of it. No encoder loses a step while a sound loads.
- The page after power-on shows the values of the sound. In 1.11 it showed
  those of an empty sound until you opened it again.
- The ARP page no longer flickers with the beat. A dot beside the tempo blinks
  instead.
- With MIDI Clock Mode Auto the ARP page names the clock in use: AUTO (INT) or
  AUTO (EXT).
- The ARP page shows the tempo of an external clock as a steady number. 1.11
  showed it only after a Start, and the number jumped.
- In Multi mode the sound name no longer prints over the parameter readout.
- The ARP button blinks on the beat after a Stop and a Start. It kept the count
  from before the Stop.
- The BPM value of the ARP page starts at 40, the lowest tempo the arpeggiator
  plays. It went down to 30.
- The LFO LEDs run in every range and symmetry and go fully dark. They froze in
  some settings.
- A character set past the end of a name stays. 1.11 lost it.
- The slot number and the name of a sound have a gap between them. "00.001" and
  "1st Pad" read as one number before.
- The value bar opens on a clear background. Pixels of the sound name stayed
  above it.
- A Multi map names the parts that are off every time it opens.
- The first voice sounds when a VCF Tune page opens. The page was silent until
  you chose another voice.

### Fixed: files

- Tuning files read fractions as decimals: 440.5 is 440.5 Hz. A tuning table
  plays as soon as it is loaded.
- Storing makes the bank file when the internal flash has none, as after a
  Format. 1.11 lost the sound.

### Added

- Knob modes: Jump, Pickup and Scale, for Single and Multi mode separately.
- Shift and the Sound/System encoder walk through all pages of the panel.
- Shift and a value encoder walk through the modulation sources by group.
- Parameters that the oscillator mode does not use are gray, and the encoders
  leave them alone.
- Page titles beside the values.
- Standby: the display and the LEDs go dark after a time without input.
- NRPN for every sound parameter.
- The panel sends parameters without a controller as SysEx, and Bank Select and
  Program Change when it loads a sound.
- SysEx messages to read and set the sound and the settings of each part
  without storing them, and the state of the unit.
- A part can use all 16 voices of a unit with the voice expansion.
- Firmware updates over USB, from the installer page. The M checks the whole
  file before it replaces anything.
- SysEx messages to write and read files of the internal flash, such as
  Transitions.
