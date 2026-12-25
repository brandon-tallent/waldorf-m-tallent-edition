# Waldorf M Tallent Edition

An unofficial firmware extension for the Waldorf M. It fixes faults of firmware 1.11 and adds a few things to the panel
and to MIDI. The sound engine is Waldorf's, unchanged.

Fixed, among others:

* The arpeggiator keeps time with MIDI Clock: Auto follows the incoming clock, and Int ignores it. In 1.11 it ran on both
  clocks at once.
* Each part of a Multi keeps its own held notes and pedal, so mono parts no longer drone or miss notes.
* The arpeggiator plays the notes of an MPE keyboard.
* Bank Select in Multi mode loads the sound the part is set to, not the one after it.
* Notes received while a sound is stored are not lost, and notes right behind a program change play with the new sound.
* User wavetables and sounds loaded one after another arrive complete. The DSPs lost parts of them.
* The display changes without flicker, and values changed over MIDI show at once.

Added:

* Knob modes for the panel: Jump, Pickup and Scale, set for Single and Multi mode separately.
* Shortcuts with Shift: through all pages of the panel, and through the modulation sources by group.
* Parameters the oscillator mode does not use are gray, and the encoders leave them alone.
* NRPN for every sound parameter.
* Editors can read and set each part of a Multi without storing it.
* A voice limit for each sound in Single mode, so that a new chord can cut the release of the last one.
* A part can use all 16 voices of a unit with the voice expansion.
* Later versions install over USB, without the SD card. Transitions go in and out over USB too.

[CHANGELOG.md](CHANGELOG.md) has the whole list, and the
[New Features Guide](https://brandon-tallent.github.io/waldorf-m-tallent-edition/manual.html) explains how everything
works.

## Installing

**[Open the installer](https://brandon-tallent.github.io/waldorf-m-tallent-edition/)** in a current browser.

1. Download firmware 1.11, `M_FW_1_11.zip`, from [Waldorf's download page](https://waldorfmusic.com/downloads/).
2. Select the zip file in the installer. `M_Host_Firmware.dfu` downloads automatically.
3. Copy `M_Host_Firmware.dfu` to the top level of the M's SD card. Keep the file name.
4. Switch the M off, put the card in, hold both **Bank/Part** buttons and switch it on.
5. The display shows `Firmware v1.11 found on card`. Press **OK** to start the update. Leave the M on until it is done,
   then press **OK** again to restart it.
6. Delete the file from the card.

An M that already runs the Tallent Edition takes the next version over USB: select the zip file in the installer, click
**Connect to MIDI**, choose the ports of the M and click **Install over USB**. This needs Chrome, Edge or Firefox. Store
the sound you are editing first, because the M restarts.

If your M runs a firmware before 1.11, install Waldorf's 1.11 first with both of its files. The M has two firmware files:
the host file, which this extension replaces, and the DSP file, which stays as it is.

Your file stays in your browser; nothing is uploaded. To use the installer offline, click **Save this tool for offline
use** on the page, then open the downloaded HTML file.

To go back, install the `M_Host_Firmware.dfu` from Waldorf's zip file from the SD card. Sounds, Multis and settings stay in
either direction.

## If an installation stops

The boot loader is never written, so the M can always read the SD card again: switch it on with both **Bank/Part**
buttons held.

Over USB the M checks the whole file before it replaces anything. If the transfer stops, the old firmware stays. Only a
power failure in the few seconds of `Installing` needs the SD card.

## Versions

The installer shows the version at the top of the page, and the M on the first line of its System pages:
`1.11-Tallent-1.0.0` is Tallent Edition 1.0.0 for Waldorf's firmware 1.11. A version ending in `-dev` is a build between
releases.

The boot loader has room for Waldorf's number only. It shows 1.11 for Waldorf's file and for this one.

[CHANGELOG.md](CHANGELOG.md) lists the changes in each release.
[Releases](https://github.com/brandon-tallent/waldorf-m-tallent-edition/releases) has the installer for each release.

## Writing an editor

[PROTOCOL.md](PROTOCOL.md) describes the System Exclusive messages and controllers this firmware adds to Waldorf's.

## Building from source

The code is compiled with the
[GNU Arm Embedded Toolchain](https://developer.arm.com/downloads/-/gnu-rm) (`arm-none-eabi-g++`). The published patch is
built with version 7-2018-q2; another version makes a working patch with other bytes. The tools need Python 3.

```sh
make
```

`make` writes `build/waldorf-m.wmpatch`. `patcher.py` applies it to Waldorf's download:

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

- `src/` the added code, C++
- `src/patch_layout.json` the places in firmware 1.11 where the code attaches, the space it takes over, and the addresses
  it uses
- `include/` the names and record layouts of firmware 1.11 that the code uses
- `lib/` headers of the open-source libraries in the firmware
- `tools/make_patch.py` links the code into those places and writes the patch; `patcher.py` and `web/` apply it

## License

Our original work is MIT licensed. No rights to Waldorf's firmware are granted by this repository.
[NOTICE.md](NOTICE.md) lists the libraries.
