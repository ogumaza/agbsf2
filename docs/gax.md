# The GAX Sound Engine

Shin'en Multimedia's GAX Sound Engine is a tracker for the GBA. Each game
keeps the library in its cartridge with the text `GAX Sound Engine <version>
(<date>)`. The library plays a song's patterns through a software mixer and
writes 8-bit samples for FIFO A, in mono. `agbsf2` converts the songs of the
builds from 3.01 on, and of two earlier builds: 2.01D of Sep 28 2001 and 2.11
of Jan 4 2002. The other earlier builds keep their songs in the earlier
layout too, with differences that `agbsf2` doesn't model, and `agbsf2` reports
that their songs don't convert yet. This document describes the engine as
`agbsf2` models it. "The builds before 3.0" below gives what differs in them.

## Detection

Detection reads the version from the library's text. It then finds the songs
by their headers: a header whose pattern tables, patterns and fields are all
whole and in range is a song. In the builds before 3.0, it finds them by their
lists of handlers. The songs come in the order of their headers'
addresses. Detection also finds each copy of the library's code in the
cartridge, and the copy whose init routine the game's code calls.

A few things that the game passes to the library don't come from the song:
the music volume, the mixer's rate where the game overrides the song's, and
the set of sound effects with its channels. The games read so far set them
from tables in their code, and `agbsf2` takes them from a table of those games.
A game that the table doesn't name plays at the library's defaults: the full
music volume and the song's rate. Two games raise the music volume from 0 by
0x10 before each frame's play, up to 0x100, which the library plays as 0xFF:
*Crash Bandicoot Purple* and *Crash Nitro Kart*. *Ice Age* starts each song at
0 and raises the music volume by 8 after each frame's play, up to 0xF8, then
to 0xFF.

## The song header

The game passes the header's address to the library's init routine. The
header has 0xA4 bytes, then the echo's fields:

| Offset | Size | Field |
|---|---|---|
| 0x00 | u16 | channels (0 for a set of sound effects) |
| 0x02 | u16 | steps of a pattern |
| 0x04 | u16 | length: the patterns that each channel plays in turn |
| 0x06 | u16 | restart: the place that the song loops to |
| 0x08 | u16 | volume, 0x100 for unity |
| 0x0C | u32 | address that the patterns' offsets count from |
| 0x10 | u32 | table of instrument addresses (instrument 0 is unused) |
| 0x14 | u32 | table of waves: 8 bytes each, address and size. Entry 0 is no wave |
| 0x18 | u16 | mixer rate in Hz. The library takes the lowest of its 13 rates that isn't below it |
| 0x1A | u16 | rate of a second mixer for sound effects, or 0 |
| 0x1C | u8 | channels for sound effects |
| 0x20 | u32 × 32 | each channel's pattern table |
| 0xA0 | u32 | channels that play into the echo |
| 0xA4 | u32 × 3 | the echo's taps: delays in milliseconds |
| 0xB0 | u32 × 3 | the echo's taps: levels in 16ths |
| 0xC0 | u32 | the echo's buffer in milliseconds, 0 for no echo |

Above a volume of 0x100, the mixer drops 1 bit of each channel's volume, and
above 0x200 2 bits.

The song's text, `"name" © author` in ISO 8859-1, sits before the song's first
pattern table. `agbsf2` prints the name and the author with each song.

## Patterns

A pattern table has an entry for each place in the song: a u16 offset of the
pattern, an s8 transposition in semitones and a zero byte. A pattern whose
first byte isn't 0 is empty. Otherwise its steps follow:

- `80`: an empty step
- `FF nn`: nn empty steps
- `80|note, instrument`: a note from 1 to 0x79
- `80|n, effect, operand`: an effect alone, for n above 0x79
- `note, instrument, effect, operand`: a first byte below 0x80

Note 1 is a note-off. The notes from 2 play: the pitch is (note - 2) × 32, in
32nds of a semitone.

The step effects are 1 and 2, a slide up and down by the operand each frame,
3, a slide to the note over the operand's frames, 7, two speeds in turn, A and
B, a volume slide up and down, C, the step's volume, D, a pattern break, E with
an operand of Dx, a note delayed by x frames, and F, the speed in frames a
step. A song starts at 6 frames a step. A speed of 0 stops the steps: the
channels go on until their sounds end.

## Instruments

An instrument has a header of 0x18 bytes and four wave settings of 24 bytes:

- 0x00: the empty flag
- 0x01 to 0x04: the wave numbers of the four slots
- 0x08 to 0x0A: the vibrato's wait, depth and speed
- 0x0C: the address of the envelope
- 0x10 and 0x11: the frames of a row of the performance list, and its rows
- 0x14: the address of the performance list

A wave setting has an s16 fine tune in pitch units, a u8 modulate flag, a u8
ping-pong flag, the u32 start, loop start and loop end, the s32 size of the
window, its u16 step and its u16 frames. A wave's points are unsigned 8-bit
values. A ping-pong loop plays forwards and backwards, and its turn plays no
end point twice.

With `modulate`, a window of the wave moves by its step every so many frames.
It turns round at the loop's ends, and the mixer loops within the window. The
moving window is part of the instrument's timbre.

The envelope has a count of points, a sustain point, a loop's start and end
(0xFF for none), then 8 bytes a point: a u16 frame, an s16 slope from the point
before in 256ths of a level a frame, and a u8 level. The sustain point holds
until the note-off, and a last point at level 0 ends the sound.

The performance list runs a row every so many frames. A row has 8 bytes: a
note (0 for none), a flag that makes the row's note the whole pitch, a wave
slot from 1 (0 for no change), a pad byte, and two effects of an operand and a
number. The effects are 1 and 2, a pitch slide, 5, a jump to a row, 6, a count
of jumps, A and B, a volume slide, C, the volume, and F, the speed.

## Pitch, volume and timing

The pitch is the row's pitch, the vibrato and the fine tune, plus the note's
pitch and 32 times the transposition unless the row's note is the whole pitch.
It's held within 0 to 0xEF1. A table of 384 rates covers the octave from 0xC00,
16 times 8372.02 Hz. The mixer's step is that rate over the mixer's rate, in
2048ths of a point a sample.

A channel's volume is the product of the envelope, the list's volume, the
step's volume, the channel's volume and the music volume, each product
shifted down by 8 bits, then times the song's volume shifted down by 8 bits.
The mixer plays a wave at unity gain at a volume of 0x100. It adds each point
to a 16-bit mix without interpolation, and the output stage clips the sum and
keeps 8 bits of it.

The library runs once a frame, 59.727 times a second, and mixes the rate ×
1000 / 59727 samples of the frame.

## The builds before 3.0

The builds 2.01D and 2.11 play the same patterns, envelopes and performance
lists. The rest differs:

- **The song.** The game passes init a list of handlers: a count, the
  mixer's handler, the header's handler, a list of jingles and a handler for
  each channel. A handler has 7 words: three routines, a count and a list of
  the handlers that it depends on, the size of its record and its data. The
  header's data is the header, the data of a channel's handler is its pattern
  table, and the mixer's data gives the echo.
- **The header** has 0x1C bytes: the channels, the steps of a pattern, the
  length, the restart and the volume, as from 3.0 on, then the addresses of the
  patterns, the instruments and the waves at 0x0C, 0x10 and 0x14, the mixer
  rate at 0x18, the channels for sound effects at 0x1A, and a flag at 0x1B that
  selects a longer copy of the mixer, which plays the same.
- **Instruments** have 0x8C bytes: the empty flag, the four wave numbers and
  the vibrato as from 3.0 on, then four wave settings of 28 bytes from 0x0C,
  the envelope's address at 0x7C, and the performance list's speed, rows and
  address at 0x84, 0x85 and 0x88. A wave setting has the modulate and
  ping-pong flags, the start, the loop's start and end, the window's size, its
  signed step and its frames, then the fine tune at 0x1A.
- **Waves** are signed 8-bit points.
- **Rates.** The table has 12 rates: 9079 Hz isn't one. The pitches come from
  a table in the cartridge.
- **The player.** The frames to the next step, the vibrato's wait and the
  window's frames count down as unsigned bytes. A note-off for an instrument
  whose envelope has no sustain point keeps the instrument. 2.01D never clears
  the flag of the song's end. A channel's volume skips each factor of 0xFF and
  plays an envelope level of 0xFF as 0x100.
- **The mixer** adds each point times the volume, shifted down by 8 bits, to a
  16-bit mix that it doesn't clip. The output stage multiplies the mix by
  (channels + channels for sound effects + 8) × 64, shifts it down by 10 bits
  and clips it to 8 bits. The channels for sound effects therefore change the
  music's level.
- **The echo** takes the mix of the first channels that the mixer's data
  names, with up to three taps of a delay in milliseconds and a level in 16ths.
  The songs of the two games use the first tap only.

## The conversion

A step of a pattern is a row of the MIDI file, 120 ticks long. A note starts
where a channel starts a wave, at a step's note or a row of the performance
list, and ends where the channel stops or starts another. Each frame sets the
note's expression and bend. The loop is where a place, a step and the speed
come back. In a song whose music volume rises, the search counts only the steps
that start after the rise. A song that stops its steps ends with its last
sound, or 10 seconds after the last change that its notes make to a channel. A
vibrato, or an envelope or performance list that keeps cycling, doesn't count
as a change.

Each wave is a sample of the SoundFont, with its loop and its fine tune. A
ping-pong loop is written out both ways. A wave whose window moves becomes a
sample for each pitch that starts a note: the points that the mixer reads
while the window moves at that pitch, as long as the longest such note or one
cycle of the window. The sample loops over the cycle only where a note lasts
longer than the cycle.

A song whose volume and music volume play a voice above a sample's full scale
converts with every level lower by one constant. In the builds before 3.0, the
output stage's gain counts too. The loudest voice then plays at full scale,
and the balance and the envelopes stay as they are. Where the output stage
clips a sum, the files play it unclipped.

The channels that play into the echo send to CC91: 8 for each 16th of the
levels of the taps that play, at most 127. The other channels send 0. A file
with a note on such a channel starts with General MIDI 2's Reverb Type and
Reverb Time. The time is that of the echo's recursion in floating point on an
impulse: the time in which it falls by 60 dB. The driver's 16-bit line keeps
the same decay. A player's reverb stands in for the separate repeats. The
README's [Accuracy](../README.md#accuracy) lists what the files play other
than the game.
