# Waldorf M Tallent Edition

An unofficial firmware extension for the Waldorf M. It fixes faults of firmware 1.11 and adds oscillator warps, effects,
Voice Spread, and a few things to the panel and to MIDI. The sound engine is by Waldorf; the additions and the fixes
attach to it.

Fixed, among others:

* The arpeggiator keeps time with MIDI Clock: Auto follows the incoming clock, and Int ignores it. In 1.11 it ran on both
  clocks at once.
* Held notes and the pedal are separate for each part of a Multi, so mono parts no longer drone or miss notes.
* The arpeggiator plays the notes of an MPE keyboard.
* Bank Select and Program Change load one sound together. In 1.11 each of them loaded one.
* Notes received while a sound is stored are not lost, and notes right behind a program change play with the new sound.
* User wavetables and sounds loaded one after another arrive complete. The DSPs lost parts of them.
* A new sound plays about 10 ms after the Program Change, also with user wavetables or a Transition, and the other parts of
  a Multi play on meanwhile. The M starts in one second.
* The M plays on while it stores, loads arrangements or answers an editor. In 1.11 it stood still for up to five seconds.
* LFO 1 works on every note with LFO 1 Sync on and its Decay at 0. In 1.11 it stayed tied to one voice, and the other notes
  often had none.
* LFO 2 with a Phase Shift moves in all voices when LFO 1 Sync is on.
* Pages, knobs and pots show on the display three to four times as fast.
* The display changes without flicker, and values changed over MIDI show at once.
* A sound bank loads from the SD card in three seconds. In 1.11 it took more than three minutes.

Added:

* Oscillator warps: 17 modes for each oscillator in the Classic and Modern modes, among them Sync, Bend, PWM, Asym, Flip,
  Mirror, Quantize, and FM, AM and RM between the oscillators. The amount can be modulated, and the display shows the wave.
* A stereo effect in each sound: Spiral, Crystal, Hall or Room, as in the Microwave XT Tallent Edition. Every setting can
  be modulated. An effect plays through two of every eight voices.
* Voice Spread, a modulation source that gives each new note a fixed value, for chords that spread in pan, pitch or
  cutoff.
* Detune as a modulation destination, with a source and an amount for each oscillator.
* Regen envelopes: an Attack Curve and a Decay Curve in each sound, from log to exponential, for all four envelopes.
* Poly, a value of LFO 1 Sync: the voices share one LFO 1, and each note has its own LFO envelope.
* Ringing notes go on unchanged through a Program Change. A setting brings back the way of 1.11, where they stop.
* Knob modes for the panel: Jump, Pickup and Scale, set for Single and Multi mode separately.
* Shortcuts with Shift: through all pages of the panel, and through the modulation sources by group.
* Parameters that have no effect with the current settings are gray. They stay editable.
* NRPN for every sound parameter.
* Editors can read and set each part of a Multi without storing it.
* A voice limit for each sound in Single mode, so that a new chord can cut the release of the last one.
* A part can use all 16 voices of a unit with the voice expansion.
* Later versions install over USB, without the SD card. Transitions go in and out over USB too.
* A bank of 128 sounds that show off the new features.

[CHANGELOG.md](CHANGELOG.md) has the whole list, and the
[New Features Guide](https://brandon-tallent.github.io/waldorf-m-tallent-edition/manual.html) explains how everything
works.

## Installing

**[Open the installer](https://brandon-tallent.github.io/waldorf-m-tallent-edition/)** in a current browser.

1. Download firmware 1.11, `M_FW_1_11.zip`, from [the Waldorf download page](https://waldorfmusic.com/downloads/).
2. Select the zip file in the installer and download `M_Host_Firmware.dfu`.
3. Copy it to the top level of the SD card for the M. Keep the file name.
4. Switch the M off, put the card in, hold both **Bank/Part** buttons and switch it on.
5. The display shows `Firmware v1.11 found on card`. Press **OK** to start the update. Leave the M on until it is done,
   then press **OK** again to restart it.
6. Delete the file from the card.
7. Install over USB, as described below. This adds the second firmware file.

An M that already runs the Tallent Edition takes everything over USB: select the zip file in the installer, click
**Connect to MIDI**, choose the ports of the M and click **Install over USB**. This needs Chrome, Edge or Firefox. It
takes less than a minute. The M makes no sound during that time and restarts. Store the sound you are editing first.

If your M runs a firmware before 1.11, install 1.11 from Waldorf first, with both files. The M has two firmware files:
the host file runs the panel, the display and MIDI, and the DSP file makes the sound. A 16-voice M has a second DSP, which
takes the same DSP file.

`M_DSP_Firmware.dfu` also installs from the SD card, for example on a computer without USB MIDI:

1. Copy it to the top level of the SD card. Keep the file name.
2. Press the **Sound/System** encoder, press **LFO** and turn the **Sound/System** encoder to **System Service**.
3. Select **Update DSP Firmware** and press **OK**. The display shows the version of the file. Press **OK** again.

The M installs the file in less than ten seconds, on a 16-voice M in both DSPs, and restarts by itself.

Your file stays in your browser; nothing is uploaded. To use the installer offline, click **Save this tool for offline
use** on the page, then open the downloaded HTML file.

To go back, install both files of the Waldorf zip file from the SD card: the DSP file first, then the host file. Sounds,
Multis and settings stay in either direction.

## Sounds

The installer page also loads the Tallent Edition Sounds. Connect the M over USB, choose a bank and click **Load sounds**. The
page saves the old bank to your computer before it replaces it, and it can load that file again. The guide has
[a list of the sounds](https://brandon-tallent.github.io/waldorf-m-tallent-edition/manual.html#sounds).

`tallent-edition-sounds.syx` has the same sounds for a SysEx application. They go into bank 16.

## If an installation stops

The boot loader is never written, so the M can always read the SD card again: switch it on with both **Bank/Part**
buttons held.

Over USB the M checks the whole host file before it replaces anything. If the transfer stops, the old firmware stays. Only
a power failure in the few seconds of `Installing` needs the SD card.

The DSPs check the file too before they replace anything, over USB and from the SD card. If the power fails while the
display shows `Writing`, the M still starts but makes no sound. Do the installation again.

## Versions

The installer shows the version at the top of the page, and the M on the first line of the System pages:
`1.11-Tallent-1.0.0` is Tallent Edition 1.0.0 for Waldorf firmware 1.11. A version ending in `-dev` is a build between
releases.

The boot loader has room for the Waldorf number only. It shows 1.11 for the Waldorf file and for this one.

[CHANGELOG.md](CHANGELOG.md) lists the changes in each release.
[Releases](https://github.com/brandon-tallent/waldorf-m-tallent-edition/releases) has the installer for each release.

## Writing an editor

[PROTOCOL.md](PROTOCOL.md) describes the System Exclusive messages and controllers this firmware adds.

## Building from source

The code is compiled with the GNU toolchain for Arm (`arm-none-eabi-g++`). The published patch is built with two versions:
[7-2018-q2](https://developer.arm.com/downloads/-/gnu-rm) for the host and
[14.2.Rel1](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) for the DSP. Another version makes a patch
with other bytes. The tools need Python 3.

```sh
make PREFIX=/path/to/7-2018-q2/bin/arm-none-eabi- DSP_PREFIX=/path/to/14.2.rel1/bin/arm-none-eabi-
```

`make` writes `build/waldorf-m.wmpatch`. `patcher.py` applies it to the Waldorf download and writes both firmware files:

```sh
python3 patcher.py M_FW_1_11.zip build/waldorf-m.wmpatch
```

Apply the patch with both patchers and compare them (needs Node), and build the installer page:

```sh
make check M_FIRMWARE=/path/to/M_FW_1_11.zip
make release M_FIRMWARE=/path/to/M_FW_1_11.zip
```

`make release` writes `dist/waldorf-m-tallent-edition-patcher.html`, the installer page with your build inside it.

## File layout

- `src/` the added code for the host, C++, and `src/dsp/` the code for the DSP
- `src/patch_layout.json` and `src/dsp/patch_layout.json` the places in firmware 1.11 where the code attaches, the space it
  takes over, and the addresses it uses
- `include/` and `include/dsp/` the names and fields of firmware 1.11 that the code uses
- `lib/` headers of the open-source libraries in the firmware
- `tools/make_patch.py` links the code into those places and writes the patch; `patcher.py` and `web/` apply it

## License

Our original work is MIT licensed. No rights to Waldorf's firmware are granted by this repository.
[NOTICE.md](NOTICE.md) lists the libraries.
