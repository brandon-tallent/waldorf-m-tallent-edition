# MIDI and System Exclusive protocol

The Waldorf M Tallent Edition answers all messages in Waldorf's SysEx specification for firmware 1.11 and adds the ones
described here.

- [Messages](#messages)
- [State](#state)
- [Switching the mode](#switching-the-mode)
- [Sound of a part](#sound-of-a-part)
- [Oscillator warps](#oscillator-warps)
- [Voice Spread](#voice-spread)
- [Detune modulation](#detune-modulation)
- [Regen envelopes](#regen-envelopes)
- [Effect](#effect)
- [Order of messages](#order-of-messages)
- [Part settings](#part-settings)
- [Global parameters](#global-parameters)
- [What the panel sends](#what-the-panel-sends)
- [NRPN](#nrpn)
- [Firmware update](#firmware-update)
- [Files](#files)

## Messages

Every message starts with `F0 3E 30 00`: Waldorf, the M, device 0. The messages for firmware and files start with
`F0 7D 4D`. Message bytes are hexadecimal; parameter numbers,
values and counts are decimal.

A number or a value goes as two bytes of 7 bits, the low byte first, with 8192 added, as in Waldorf's messages: 5 is
`05 40` and −1 is `7F 3F`.

The M takes messages sent one behind the other without pauses.

## State

`60 01` asks for the state. The M also sends it when the mode or the selected part changes, on the outputs that
**Controls Send** selects.

```text
F0 3E 30 00 60 01 00 00 F7
F0 3E 30 00 61 <mode> <bank> <sound> <multi> <voices> <part> 00 F7
```

| Byte | Meaning |
| --- | --- |
| mode | 0 Single, 1 Multi |
| bank, sound | the sound of Single mode |
| multi | the slot of the Multi |
| voices | 8, or 16 with the voice expansion |
| part | the selected part, 0 to 3 |

Firmware 1.11 answers with 0 for the mode, also in Multi mode, and with 0 for the voices and the part. A number of
voices therefore shows that this firmware runs.

## Switching the mode

`64` with 0 for Single or 1 for Multi takes effect at once: messages right behind it find the new mode. A System, Store or
Multi page that is open closes.

```text
F0 3E 30 00 64 01 00 00 F7
```

## Sound of a part

Byte 5 of a sound dump (`72`) and of its request (`74`) as `10` plus the part (0 to 3) means the sound that part plays.

```text
F0 3E 30 00 74 12 00 00 F7           asks for the sound of the third part
F0 3E 30 00 72 12 …                  the answer, and the same message sets it
```

A dump to a part needs 0 in the bank and sound bytes (32 and 33). It works for all parts in Multi mode and for part 0 in
Single mode. Nothing is stored and the display shows no message. With `01` in byte 5 the messages work as in Waldorf's
specification.

## Oscillator warps

These sound parameters set the warps in the Classic and Modern engines. They are part of a sound dump, and a Sound
Parameter message (`71`), NRPN and the controllers set them.

| Oscillator 1 | Oscillator 2 | Parameter | Values | Controller |
| --- | --- | --- | --- | --- |
| 190 | 191 | Warp, the mode | 0 to 17 | 80, 82 |
| 207 | 211 | Amount | 0 to 127 | 81, 83 |
| 208 | 212 | Mod source | as the other modulation sources | |
| 209 | 213 | Mod amount | −64 to 63 | |

In the MVA engine 190 and 191 have no effect, and 206 to 213 are the Meta parameters of firmware 1.11.

| Mode | Name | Mode | Name | Mode | Name |
| --- | --- | --- | --- | --- | --- |
| 0 | Off | 6 | Bend+/- | 12 | Mirror |
| 1 | Sync | 7 | PWM | 13 | Quantize |
| 2 | SyncHalf | 8 | Asym+ | 14 | FM by the other oscillator |
| 3 | SyncWin | 9 | Asym- | 15 | AM by the other oscillator |
| 4 | Bend+ | 10 | Asym+/- | 16 | RM by the other oscillator |
| 5 | Bend- | 11 | Flip | 17 | FM Noise |

The panel shows the amount of modes 6 and 10 as −64 to +63; 64 in a message is 0 there.

A Sound Parameter message, NRPN or a controller with a higher mode sets 17. A higher mode in a sound dump stays in the
sound and plays as Off.

## Voice Spread

The modulation source parameters take one more value: 38, Voice Spread, after 37, MPE Y. The panel shows `Spread`. In
firmware 1.11 the highest value is 37, and 38 becomes 37.

Each new note of a part takes the next of six places and keeps it until its voice starts another note:

| Note | 1 | 2 | 3 | 4 | 5 | 6 |
| --- | --- | --- | --- | --- | --- | --- |
| Value | −1 | +1 | −0.6 | +0.6 | −0.2 | +0.2 |

The seventh note takes the first place again. Each part counts its own notes. A legato note does not take a new place.

## LFO 1 Sync

Parameter 168 takes one more value: 2, Poly. In firmware 1.11 the highest value is 1, and 2 becomes 1, On.

## Detune modulation

Sound parameters 192 to 195, which Waldorf's specification lists as not used, modulate the detune of each oscillator. They
are part of a sound dump, and a Sound Parameter message (`71`) and NRPN set them.

| Oscillator 1 | Oscillator 2 | Parameter | Values |
| --- | --- | --- | --- |
| 192 | 194 | Mod source | as the other modulation sources |
| 193 | 195 | Mod amount | −64 to 63 |

The amount counts in steps of the DETUNE dial, 1/64 semitone: a source at 1 adds the whole amount to Detune. An amount of
32 is 50 cents.

## Regen envelopes

Parameters 259 and 260 bend all four envelopes of a sound. A Sound Parameter message (`71`) and NRPN set them.

| Parameter | Meaning | Values |
| --- | --- | --- |
| 259 | Attack Curve: the attacks, and the rising segments of the Wave and Free envelopes | −64 to 127 |
| 260 | Decay Curve: the decays, the releases, and the falling segments of the Wave and Free envelopes | −64 to 127 |

At 0 a stage has the shape of 1.11. Above 0 it is more exponential, below 0 more logarithmic. A stage takes the same time at
every curve.

A sound dump (`72`) of a sound with a curve other than 0 has 558 bytes: the 21 values of the [effect](#effect) from byte 511
on, also when the effect is Off, then the two curves, two bytes each, then `F7`. Without these bytes both curves are 0.
Releases up to 1.3.0 ignore a dump of 558 bytes.

LOCK on the page ENV Curves keeps the curves of a part, as LOCK of the [effect](#effect) keeps its effect: no message sets or
reads it, and a dump of the edit buffer has the curves that play.

## Effect

A sound has one effect. Parameters 238 to 258 set it. They come from a Sound Parameter message (`71`) or NRPN.

| Parameter | Meaning | Values |
| --- | --- | --- |
| 238 | Type: 0 Off, 1 Spiral, 2 Crystal, 3 Hall, 4 Room | 0 to 4 |
| 239 to 244 | Six settings, below | 0 to 127 |
| 245 to 248 | 239: two mod sources, each with its amount | source, −64 to 63 |
| 249, 250 | 240: mod source and amount | source, −64 to 63 |
| 251, 252 | 241: mod source and amount | source, −64 to 63 |
| 253, 254 | 242: mod source and amount | source, −64 to 63 |
| 255, 256 | 243: mod source and amount | source, −64 to 63 |
| 257, 258 | 244: mod source and amount | source, −64 to 63 |

| Parameter | Spiral | Crystal | Hall | Room |
| --- | --- | --- | --- | --- |
| 239 | Time | Time | Size | Size |
| 240 | Feedback | Feedback | Feedback | Decay |
| 241 | Mix | Mix | Mix | Mix |
| 242 | Shift * | Pitch * | Shimmer | Chorus |
| 243 | Damping | Damping | Tone * | Tone * |
| 244 | Spread | Window * | Low Cut | Low Cut |

The settings with * count from the middle: 64 is 0. Pitch is in semitones. A step of Time is a semitone too: 12 steps
double the delay, which is 0.25 ms at 0 and 388 ms at 127.

A sound dump (`72`) of a sound with an effect has 42 bytes more: from byte 511 on the 21 values, two bytes each as the
values before them, then `F7`. Without these bytes the sound has no effect. A value out of range is limited.

LOCK on the page MIX>Effect2 keeps the effect of a part. While it is on, a dump or a Program Change changes the sound and leaves
238 to 258 as they are. A Sound Parameter message still sets them. Store on the panel writes the effect that came with the
sound, and a dump of the edit buffer has the effect that plays. The lock itself has no parameter number, and no message
reports it.

## Order of messages

Each message takes effect before the next one. A note or a dump right behind an edit finds the new value. In firmware
1.11 an edit waited up to a millisecond for each edit before it, and a dump behind it could get the edit.

## Part settings

A Multi dump (`73`) with 2 in byte 32 sets the settings of all four parts at once, in Multi mode. Nothing is stored, the
sounds stay, and the name is ignored. The message has 320 bytes, as Waldorf's.

Part setting 25, Voices, goes up to the number of voices of the unit.

## Global parameters

`7C` asks for a Global parameter and `7D` sets one. A value that arrives with `7D` is limited to the range of the
parameter and takes effect at once.

```text
F0 3E 30 00 7C 00 <number> 00 00 00 F7
F0 3E 30 00 7D 00 <number> <value> 01 F7
```

These numbers are new:

| Number | Parameter |
| --- | --- |
| 81 | LFO LED brightness |
| 82 | Program Change filter |
| 83 | MPE |
| 84 | MPE bend range |
| 85 | MPE bend override |
| 86 | MPE master bend |
| 87 | Knobs in Single: 0 Jump, 1 Pickup, 2 Scale |
| 88 | Knobs in Multi: the same |
| 89 | Standby |
| 90 | Tuning note |
| 91 | Tuning, Hz |
| 92 | Tuning, thousandths of Hz |
| 93 | Tuning file |
| 94 | Single/Multi LED: 0 Blink, 1 Fade |
| 95 | Program Change: 0 Tallent, 1 Stock |
| 96 | Main Encoders: 0 Stock, 1 Swapped |
| 97 | Envelope Dials: 0 Stock, 1 Grouped |
| 98 | Envelope Pages: 0 Stock, 1 Stay |

## What the panel sends

As **Controls Send** selects:

- A parameter without a controller goes out as a Sound Parameter message (`71`).
- A setting of a part goes out as a Multi Parameter message (`7B`) with the number of the part.
- A sound loaded on the panel goes out as Bank Select (controller 32) and Program Change.
- When DIN cannot keep up with a control, values are left out. The last value of each control always goes out, and all of
  them go out before a Bank Select or Program Change that comes later.

## NRPN

NRPN reaches every sound parameter, 0 to 258, in every enabled part on the MIDI channel. **Control Receive** has to be
on.

| Controller | Meaning |
| --- | --- |
| 99, 98 | the parameter: controller 99 × 128 + controller 98 |
| 6 | the high 7 bits of the value plus 8192 |
| 38 | the low 7 bits; the parameter changes when it arrives |
| 101 or 100, any value | ends the selection, and selects a registered parameter |

This sets parameter 69 to 11 on channel 1:

```text
B0 63 00   B0 62 45   B0 06 40   B0 26 0B
```

Parameters 192 to 195 are the [detune modulation](#detune-modulation). Parameter 196, which Waldorf's specification lists as not used, is the voice limit V.MAX: 1 to 15, or 0 for all voices. Sound
dumps contain it too.

While a parameter is selected, controllers 6 and 38 are data entry only. Without a selection they are what they are in
firmware 1.11. For Transition Start and End, which need 15 bits, the message carries the low 14 bits.

## Bend range

The registered parameter 0 (RPN 0, Pitch Bend Sensitivity) sets how far the pitch bend moves both oscillators of every
enabled part on the MIDI channel. It works with Control Receive off.

| Controller | Meaning |
| --- | --- |
| 101, 100 | 0 and 0 select the bend range |
| 6 | 0 to 96 semitones; 127 uses the Bend values of the sound again |
| 38 | the cents, ignored |
| 101, 100 | 127 and 127 end the selection |

The range stays until the next message or until you switch the M off, also when another sound loads. The Bend values of the
sound do not change. With MPE on, the message counts on every channel but the first, and MPE bend override goes before it.

While a registered parameter is selected, controllers 6 and 38 are data entry only.

## Firmware update

These messages start with `F0 7D 4D` and a command. The M answers them on USB only. Numbers go in digits of 7 bits, the
high digit first. A CRC is CRC-32 as in zip files, in 5 digits.

| Command | Direction | Bytes after the command |
| --- | --- | --- |
| `10` Begin | to the M | length (4 digits), CRC (5 digits) |
| `01` Block | to the M | block (2 digits, from 1), 256 bytes packed into 293 |
| `11` Reply | from the M | block (2 digits), status |
| `14` Install | to the M | none |
| `12` CRC request | to the M | length (4 digits) |
| `13` CRC | from the M | length (4 digits), CRC (5 digits) |
| `1C` DSP Wanted | from the M | see [Firmware of the DSPs](#firmware-of-the-dsps) |
| `1D` DSP Begin | to the M | see [Firmware of the DSPs](#firmware-of-the-dsps) |
| `1E` DSP versions request | to the M | none |
| `1F` DSP versions | from the M | DSPs in use (1 or 2), then for each of the two its text and `00` |

Packed data goes in groups of 8: one byte with the high bits, bit 0 for the first, then the low 7 bits of 7 bytes. The
last group is shorter.

1. Pad the image with `FF` to a multiple of 256 bytes, at most 245,760. The image is the part of `M_Host_Firmware.dfu`
   that goes to address 08008000. Its first word is 20028000.
2. Send Begin and wait for status 0.
3. Send each block and wait for its reply. If no reply comes, send the block again. After 10 seconds without a message
   the M ends the transfer.
4. The reply to the last block is status 2 when the CRC of the whole image is right. Send Install. The M answers with
   status 8, replaces its firmware and restarts.
5. Send a CRC request with the length of the image until the M answers. The CRC is that of the firmware it runs.

| Status | Meaning |
| --- | --- |
| 0 | ready for block 1 |
| 1 | block stored |
| 2 | last block stored, CRC right; the DSPs have the image |
| 3 | out of order; the block number is the one expected |
| 4 | no transfer has begun |
| 5 | writing failed |
| 6 | CRC wrong |
| 7 | wrong length |
| 8 | installing |
| 9 | no such file |
| 10 | this unit has no room for an update over USB |
| 11 | no image for a DSP |
| 12 | a DSP does not answer |

### Firmware of the DSPs

The M has a main DSP, and a second one on the voice expansion. Both run the image that `M_DSP_Firmware.dfu` carries for
address 08000000, and both take it at once. The M asks for the blocks that a DSP does not have yet. There is no sound
from DSP Begin until the M has restarted.

Pad the image with `FF` to a multiple of 256 bytes, at most 1,048,576. The table behind it has the CRC of each block of
256 bytes, 4 bytes each, the low byte first.

| Command | Bytes after it |
| --- | --- |
| `1D` DSP Begin | length of the image (4 digits), its first word, always 20080000 (5 digits), its second word, an address in the image (5 digits), CRC of the table (5 digits) |
| `1C` DSP Wanted | number of the first block (2 digits, from 1), how many blocks: 0 to 32 |

1. Send DSP Begin. The M refuses an image that is not for a DSP with status 7 or 11, before it stops anything.
2. The M sends DSP Wanted. Send these blocks one behind the other as `01` Block. The M does not acknowledge them. Blocks
   behind the end of the image are those of the table, with zeros behind its last CRC. The M wants the whole table first.
3. Go on until the M sends Reply for block 0. A block that did not arrive is wanted again after half a second.
4. DSP Wanted with 0 blocks says that the DSPs have all they need and write it into their flash. This takes 3 seconds, 13
   at most. Do not switch the M off. An image that changes much takes up to three rounds, with more blocks between them.
5. The Reply for block 0 has status 2 when the CRC of every block in the flash is right. The M then restarts by itself,
   after a failure too.
6. Send a DSP versions request until the M answers with a text for each DSP in use, and compare the texts. The first
   answers can have empty texts or `MOVR!`, because the DSPs start after the M does. A version begins with a digit. Give
   up after 30 seconds.

A DSP takes the table and each block only with the right CRC, and erases nothing before it has all it needs. So when the
blocks stop coming, the DSPs keep their firmware, unless the first of several rounds is over. The M ends the transfer
after 10 seconds without a block. When the power fails while the DSPs write, they do not start, and the display shows
**DSP0 NOT FOUND!** while the M starts. The M still takes messages: begin again. DSP Begin also works in the middle of
another transfer. Until the restart the M answers no other message.

A DSP with this firmware has its version and the CRC of its code as the text, such as `1.1.0 1a2b3c4d`. The image has
the same text once, with a line end behind it. A DSP with firmware 1.11 has the text `0111`. A DSP that does not run has
an empty text. The sound goes on during the request.

## Files

The M keeps its sounds, Multis, user wavetables and Transitions as files in its internal flash. These commands write and
read them. A name has 1 to 24 ASCII characters.

| Command | Direction | Bytes after the command |
| --- | --- | --- |
| `15` Write | to the M | length (4 digits), CRC (5 digits), name |
| `18` CRC request | to the M | name; the M answers with `13` |
| `19` Read | to the M | block (2 digits, from 1), name |
| `1A` Data | from the M | block (2 digits), 256 bytes packed, zeros after the end of the file |

After Write the data goes in blocks as for the firmware, and its length is a multiple of 256 bytes, at most 1,048,576.
Status 2 says that the file is in the flash and reads back right. Write replaces a file of that name from its first
block on, so send the file again if a transfer stops.

Transition 0 to 63 is the file `trans00` to `trans63`: 32,768 samples of 16 bits, signed, the low byte first. Pad a
shorter one with zeros. A Transition plays at once in the parts that use it.
