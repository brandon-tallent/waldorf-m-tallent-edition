# MIDI and System Exclusive protocol

The Waldorf M Tallent Edition answers all messages in Waldorf's SysEx specification for firmware 1.11 and adds the ones
described here.

- [Messages](#messages)
- [State](#state)
- [Switching the mode](#switching-the-mode)
- [Sound of a part](#sound-of-a-part)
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

`64` with 0 for Single or 1 for Multi takes effect at once: messages right behind it find the new mode.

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

## What the panel sends

As **Controls Send** selects:

- A parameter without a controller goes out as a Sound Parameter message (`71`).
- A setting of a part goes out as a Multi Parameter message (`7B`) with the number of the part.
- A sound loaded on the panel goes out as Bank Select (controller 32) and Program Change.

## NRPN

NRPN reaches every sound parameter, 0 to 237, in every enabled part on the MIDI channel. **Control Receive** has to be
on.

| Controller | Meaning |
| --- | --- |
| 99, 98 | the parameter: controller 99 × 128 + controller 98 |
| 6 | the high 7 bits of the value plus 8192 |
| 38 | the low 7 bits; the parameter changes when it arrives |
| 101 or 100, any value | ends the selection |

This sets parameter 69 to 11 on channel 1:

```text
B0 63 00   B0 62 45   B0 06 40   B0 26 0B
```

Parameter 196, which Waldorf's specification lists as not used, is the voice limit V.MAX: 1 to 15, or 0 for all voices. Sound
dumps contain it too.

While a parameter is selected, controllers 6 and 38 are data entry only. Without a selection they are what they are in
firmware 1.11. For Transition Start and End, which need 15 bits, the message carries the low 14 bits.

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

Packed data goes in groups of 8: one byte with the high bits, bit 0 for the first, then the low 7 bits of 7 bytes. The
last group is shorter.

1. Pad the image with `FF` to a multiple of 256 bytes, at most 245,760. The image is the part of `M_Host_Firmware.dfu`
   that goes to address 08008000.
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
| 2 | last block stored, CRC right |
| 3 | out of order; the block number is the one expected |
| 4 | no transfer has begun |
| 5 | writing failed |
| 6 | CRC wrong |
| 7 | wrong length |
| 8 | installing |
| 9 | no such file |
| 10 | this unit has no room for an update over USB |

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
