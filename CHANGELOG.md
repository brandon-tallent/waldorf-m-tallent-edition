# Changelog

Versions are MAJOR.MINOR.PATCH. Major: breaks sounds or the editor protocol.
Minor: features. Patch: fixes.

## Unreleased

## 1.6.0 — 2027-01-02

### Added

- Envelope Pages on page S6: Stay keeps the current page when you turn an
  envelope dial (#11, #15). Stock is the default.
- A Repeat line in the Wave and Free envelope pictures shows where the loop
  starts repeating (#11).

### Changed

- ENV Curves draws a fixed shape instead of the amp envelope, so you can see both
  curves in any sound (#15).
- Turning an envelope dial no longer leaves ENV Curves (#15).
- Pressing ENV after the Free envelope goes to ENV Curves (#15).

Thanks to @RadekPilich for the suggestions.

## 1.5.1 — 2027-01-01

### Fixed

- Overlapping parameter names on the MIX>EffectMod1 page

## 1.5.0 — 2027-01-01

### Added

- Poly, a new value for LFO 1 Sync. All voices share one LFO 1, but each note has
  its own LFO envelope. Use it to fade in vibrato on each note (#12).

### Changed

- Gray parameters are now editable (#12).
- Additional gray parameters: Rate, Humanize and Range of LFO 2 when it has a
  Phase Shift, and Global LFO settings when off or synced to MIDI clock (#12).

### Fixed: LFOs

- With LFO 1 Sync on and LFO 1 envelope Decay set to 0 (which is the default),
  LFO 1 now affects every note. In 1.11 it stayed tied to one voice: when you
  released that voice's note, LFO 1 stopped for all the others until the M used
  that voice again (#12).
- Relatedly, LFO 2 with a Phase Shift affects all voices when LFO 1 Sync is on
  instead of the first voice only.

Thanks to @RadekPilich for the detailed bug reports and suggestions for this
release.

## 1.4.1 — 2026-12-31

### Fixed

- Zippering with non-zero DECCRV values

## 1.4.0 — 2026-12-30

This version updates the DSP too. The installer sends both files over USB.

### Added

- The new **ENV Curves** page has Attack and Decay curves that bend envelope
  responses from log to exponential. Turn up Decay Curve for snappier plucks. 0
  is the stock shape. Existing sounds are unchanged.
- LOCK on ENV Curves keeps the current curves as you browse presets.
- With a curve, the amp envelope updates on every sample instead of every 3.2 ms,
  so fast attacks and decays are smoother.
- Detune is a modulation destination. The new **OSC1&2>Detune mod** page has a
  source and an amount for each oscillator, so you can drift or spread the tuning
  of your voices without giving up a pitch modulation slot. Try it with Voice
  Spread.

## 1.3.0 — 2026-12-28

### Added

- Main Encoders on page S6: Swapped selects sounds with the Sound/System encoder
  and pages with the Single/Multi encoder (#11). Stock is the default.
- Envelope Dials on page S6: Grouped puts the four times of the Wave and Free
  envelopes on the left dials and the four levels on the right dials (#11).
  Stock is the default.

## 1.2.1 — 2026-12-28

### Fixed

- The Aux outputs of a Multi follow the Aux setting of each part again. In 1.2.0
  parts could play on another output than the one set, or not be heard (#10).

## 1.2.0 — 2026-12-27

This version updates the DSP too. The installer sends both files over USB.

### Added

- Oscillator warps for the Classic and Modern modes, with the same warp types
  found in Xfer Serum: Sync, SyncHalf, SyncWin, Bend, PWM, Asym, Flip, Mirror,
  Quantize, FM, AM, RM and FM Noise. Mode, amount and modulation are separate
  for each oscillator, and the display shows the wave.
- Voice Spread, a modulation source that gives each new note a different offset.
  Use it to spread voices in pan, pitch, cutoff or anything else.
- Stereo effects from the Microwave XT Tallent Edition: Spiral, Crystal, Hall and
  Room. Every setting takes modulation. An effect uses two of every eight voices.
- LOCK on MIX>Effect2 keeps the current effect as you browse presets.
- Shift and the Wavetable or Wave dial changes the warp mode or amount from any
  page.
- Press Store on the open Store page to go to the slot you stored to last.
- Sounding voices are held when presets are changed, like the Microwave XT. New
  notes have the new sound. There's a system preference for the old behavior if
  you prefer it for some reason.
- RPN 0 sets the pitch bend range of a part.
- Tallent Edition Sounds: a bank of 128 sounds that show off the new features.
- The installer page loads sounds over USB: the Tallent Edition Sounds, or a bank
  file from your computer. It saves the old bank first.

### Fixed: MIDI

- Bend range messages no longer change Osc 2 Octave.
- SysEx and NRPN edits take effect right away and in order.
- SysEx edits sent right after a program change no longer get lost.
- A Program Change for layered parts loads each sound once. With four parts, 1.11
  loaded each one four times and held up MIDI for a third of a second or more.
- Editors can switch between Single and Multi while a System, Store or Multi page
  is open.
- The M no longer stops playing when a connected computer doesn't read from USB.
- The arpeggiator no longer stops after 50 days without a restart.

### Fixed: panel and display

- Envelope pictures show the actual curves, times and loops.
- The VCA Scale pages play the selected voice, like the VCF Tune pages.
- The Recall row always names the sound that Recall loads.
- Pressing the dial on a Transition number loads that Transition.
- AutoTune VCFs no longer silences sounds in the Modern mode or with a
  Transition.

### Changed

- Presets load in about 10 ms, even with user wavetables or a Transition. 1.11
  took up to 1.3 seconds.
- Loading a sound in one part of a Multi no longer interrupts the others.
- Bank Select waits for the next Program Change.
- The M starts in one second instead of six.
- User wavetables and Transitions load without the Transferring dialog, and
  sounding notes continue when you change a user wavetable.
- The panel and display are faster:

  | | 1.11 | This version |
  | --- | --- | --- |
  | Another page of the panel | 60 to 90 ms | 15 to 20 ms |
  | Knob under the display | 10 to 45 ms | 2 to 10 ms |
  | Pot, for example Cutoff | 100 to 130 ms | 25 to 30 ms |
  | Program Change | 125 ms | 10 ms |
  | Store page and System page | 220 ms | 30 to 40 ms |

- The sound follows a pot in 2 to 3 ms instead of 8 to 11.
- The LEDs of Mode, Glide, Osc 2 Sync and Multi respond right away.
- Storing takes less than 10 ms and doesn't interrupt the sound. 1.11 froze for
  one to five seconds. If the power fails, the slot has either the old or the new
  sound, and all other slots are safe.
- You can send a whole bank of sounds over USB without pauses.
- Arrangements open in 50 ms, and switching between Single and Multi takes 15 ms.
  1.11 took more than a second.
- Init Sound, Random Sound and changing the oscillator mode leave the other parts
  of a Multi alone.
- Editors can read a sound in 3 ms and a bank in half a second, without
  interrupting the sound.
- Done! and other System messages no longer freeze the M.
- SD card functions are faster:

  | | 1.11 | This version |
  | --- | --- | --- |
  | Load Current Bank | 3.6 minutes | 3 seconds |
  | Load Multi Bank | 2 minutes | 1.5 seconds |
  | Restore all from SD | about an hour | 1 minute |
  | Import 8bit or 16bit User WT | 32 seconds | 0.8 seconds |
  | Import Transition | 12 seconds | 1.7 seconds |
  | Save Current Bank | 3.5 seconds | 0.9 seconds |
  | Dump all sounds to SD | 1 minute | 15 seconds |
  | Update DSP Firmware, 16 voices | 10 minutes | 10 seconds |

- Update DSP Firmware updates both DSPs of a 16-voice M and restarts it. Flush all
  transitions replaces Update EXP Firmware.
- Fast knob movements no longer lag behind on DIN MIDI.

### Fixed: sounds and parts

- Transitions with a backward loop at or near sample 0 no longer distort.
- BWD loops no longer add noise at low notes.
- The wavetable Wave22 PSax plays the right waves.
- User wavetables in the Modern mode are clean and as loud as the factory tables.
  1.11 added a loud false overtone and played them 6 dB quieter.
- Humanize works for LFO 2.
- The Global LFO stays in time with MIDI clock. 1.11 ran up to 1% slow.

### Fixed

- The installer no longer stops with "The M refused the update (status 0)" right
  after you power on an 8-voice M.

Thanks to Nick Breinich for three of the fixes: SysEx after a program change,
layered parts and the Recall row.

## 1.1.0 — 2026-12-25

### Added

- V.MAX on the Voice Allocator page limits the voices a sound can use in Single
  mode. It's saved with the sound.
- V.STEAL and V.MAX are gray where they have no effect.
- Single/Multi LED on page S4: Blink works as in 1.11, and Fade is a slow fade.

### Changed

- The Store page says sound or arrangement instead of record.

### Fixed

- A full SysEx queue over USB no longer garbles messages or loses notes.
- Restarting a file transfer no longer stops the M, and the last block can be sent
  again if the reply got lost.
- Engine and Glide edits over MIDI reach the right part, on every page.
- NRPN works with MPE on.
- Knob Pickup and Scale keep track of knobs you moved in a mode with Jump.
- Shift with the page encoder or on a modulation source moves one step per
  detent.

### Fixed: panel and display

- The Store page follows fast turns of the Sound encoder.
- The Store page no longer warns about the slot you just stored to.
- An arrangement stored to another slot takes the new slot number.

Thanks to Nick Breinich for the fixes and the Fade LED.

## 1.0.0 — 2026-12-23

First public release of the Waldorf M Tallent Edition, for units with firmware
1.11.

### Fixed: MIDI

- With MIDI Clock Mode at Auto, the arpeggiator follows the incoming clock. 1.11
  ran at double speed.
- With MIDI Clock Mode at Int, the arpeggiator ignores external clock.
- Switching MIDI Clock Mode from Ext to Int or Auto no longer plays a burst of
  notes.
- Incoming clock is timed to the microsecond.
- The arpeggiator goes back to the internal tempo when external clock stops.
- Notes right after a program change or a SysEx message play with the new sound.
- Bank Select in Multi mode loads the right sound, not the one after it.
- Program changes reach the other parts of a Multi too, even while the Multi page
  is open.
- SysEx messages sent without pauses no longer overwrite each other, and an
  unfinished one no longer silences DIN MIDI.
- The M keeps up to 512 messages while it stores a sound, so notes no longer go
  missing or hang.
- Reading a sound over SysEx no longer stops MIDI for half a second.
- Multi dumps go out on DIN once instead of twice.
- Switching between Single and Multi over SysEx takes effect before the messages
  after it.
- Transitions changed over SysEx play right away.
- Every Global parameter can be read and set over SysEx.

### Fixed: sounds and parts

- Held notes and the sustain pedal are separate for each mono part, so parts of a
  Multi no longer drone or miss notes.
- Mono parts return to a held note with the original velocity.
- Changing the play mode no longer leaves notes hanging.
- All Notes Off works in the mono play modes.
- Parts without voices stay silent instead of playing on the voices of other
  parts.
- Lock VCF gives the other parts the right Env Amount, Env Velocity and Keytrack.
- Parts with Lock VCF have the right filter when a Multi loads.
- The Global LFO syncs to clock with the arpeggiator off, and runs at the rate you
  set without sync.
- Recall also restores the arpeggiator and LFO sync settings.
- Sounds loaded in quick succession arrive complete.
- User wavetables arrive complete. One lost sample used to shift all of the waves.
- Changing Voices, Enable or Aux in a Multi no longer drops notes.
- Sounds in the Modern mode load in 0.15 s instead of 0.4 s.
- Pan R63 is all the way to the right.
- Single mode uses the whole keyboard and the Global velocity curve after a split
  Multi.
- The arpeggiator works with MPE keyboards, and notes start with the bend, slide
  and pressure already set on the channel.
- An arpeggiator that's off no longer stops a sequencer or blocks the keys.
- No more stuck voices after a Recall, an engine change or a Multi change.
- Parts with different user wavetables each play the right ones.
- The parts of an erased arrangement respond to pitch bend, controllers and
  program changes.

### Fixed: panel and display

- The display no longer flickers, and edits over MIDI show up right away.
- Fast turns of the Sound encoder count every step and load only the last sound.
- The first page after power-on shows the values of the sound.
- The ARP page no longer flickers with the beat. A dot next to the tempo blinks
  instead.
- The ARP page shows the active clock, AUTO (INT) or AUTO (EXT), and a steady
  tempo for external clock.
- The sound name no longer prints over the parameter readout in Multi mode.
- The ARP button blinks on the beat after a Stop and a Start.
- BPM starts at 40, the lowest tempo the arpeggiator plays.
- The LFO LEDs work in every range and symmetry.
- Characters past the end of a name are saved.
- There's a gap between the slot number and the sound name.
- The value bar no longer leaves pixels of the sound name behind.
- The Multi map always shows which parts are off.
- The first voice sounds as soon as a VCF Tune page opens.

### Fixed: files

- Tuning files accept decimals, and a tuning table is active as soon as you load
  it.
- Storing works after a Format. 1.11 lost the sound.

### Added

- Knob modes: Jump, Pickup and Scale, separate for Single and Multi mode.
- Shift and the Sound/System encoder goes through all pages of the panel.
- Shift and a display dial jumps between groups of modulation sources.
- Parameters the oscillator mode doesn't use are gray.
- Page titles next to the values.
- Standby for the display and the LEDs.
- NRPN for every sound parameter.
- The panel sends parameters without a controller as SysEx, and Bank Select and
  Program Change when you load a sound.
- SysEx messages for editors to read and set each part without storing it.
- Up to 16 voices for a part with the voice expansion.
- Firmware updates over USB from the installer page.
- SysEx messages to read and write files on the internal flash, such as
  Transitions.
