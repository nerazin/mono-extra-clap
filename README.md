# Mono Extra

The Elektron Monomachine SFX-60 as one CLAP instrument for Bitwig (macOS,
universal binary): six synth tracks, six MIDI tracks, its sequencer, songs,
kits and menus, behind a panel laid out like the unit's, with its LCD, keys,
LEDs and knobs. The computer keyboard plays the panel's keys.

The sound is [Mono Super](https://github.com/nerazin/mono-super-clap)'s
engine: a fixed-point C port of Monomachine OS 1.32B's DSP56300 kernels and
machines, six tracks mixed as the unit's two DSPs mix them, with a port of
its main-CPU code for the LFOs, knob smoothing, note handling and sequencer.
What Mono Extra adds is the unit around that engine: the front end's logic is
ported from the main OS routine by routine and was compared with the OS
running in an emulator (see Accuracy for what was and was not).

No firmware code is in this repository. Tables are generated from formulas at
start-up, except the oscillators' band-limited impulse (515 words, used by
SWAVE and RINGMOD), which no formula reproduces and which is copied from the
firmware, as in Mono Super, Mono Track, Mono SWAVE and Mono Ringmod. The LCD's
fonts and pictures are this project's own, drawn to the unit's layouts.

This is 0.1.0. It passes its tests but has not yet been played in a host by
anyone; read "Differences from the hardware" and "Accuracy" before relying on
a detail.

## Controls

The editor is the panel. Click a key to press it; drag up and down on a knob's
dial, or scroll over it, to turn it (the knobs are encoders, a click at a
time). The window resizes from half to twice its size.

Every key of the panel is on the computer keyboard while the editor has the
keyboard focus. Keys are by position, so the layout holds on any keyboard.
Holding works as on the unit: hold Shift and press J for FUNCTION + REC.

| Panel | Keyboard |
|---|---|
| TRIG 1-8 | `1` `2` `3` `4` `5` `6` `7` `8` |
| TRIG 9-16 | `Q` `W` `E` `R` `T` `Y` `U` `I` |
| TRACK 1-6 | `F1` - `F6` |
| FUNCTION | Shift |
| ENTER/YES, EXIT/NO | Return or Enter, Delete |
| Arrows | the arrow keys |
| REC, PLAY, STOP | `J`, `K` or Space, `L` |
| KIT/SONG, PATTERN/SONG | `O`, `P` |
| BANK GROUP, BANK A/E B/F C/G D/H | `B`, then `Z` `X` `C` `V` |
| SCALE, TRIG SELECT, TEMPO | `N`, `M`, `\` |
| Data pages SYN AMP FILT EFX LFO1 LFO2 LFO3 | `A` `S` `D` `F` `G` `H` `;` |
| DATA PAGE previous, next | `[`, `]` |

Escape, or the editor losing the focus, lets go of every key held.

What the keys do is the unit's, and the Monomachine manual describes it. In
short:

- **Main screen.** TRACK selects a track, FUNCTION + TRACK mutes it. The eight
  DATA ENTRY knobs edit the page shown, LEVEL the track's level. The TRIG keys
  play the track (velocity 80, with FUNCTION 127); UP and DOWN set their
  octave. A BANK key held with a TRIG key picks a pattern; with that TRIG key
  still down, more TRIG keys chain patterns.
- **Transport.** PLAY starts, pauses and goes on; STOP stops, and stopped
  already silences everything. TEMPO opens the tempo window (LEVEL whole BPM,
  UP and DOWN tenths), FUNCTION + TEMPO taps it, LEFT and RIGHT nudge it.
- **Recording.** REC is GRID RECORDING (TRIG keys place trigs, a held trig
  shows the small keyboard, arrows move its note and build its chord, knobs
  lock its parameters, FUNCTION + TRIG makes NOTE OFF and trigless trigs).
  REC + PLAY is LIVE RECORDING (notes and knob turns; EXIT/NO held erases).
  STOP + REC is STEP RECORDING.
- **Copy, clear, paste.** FUNCTION + REC, PLAY, STOP, and the same key again
  to undo: a held trig's note, a track page (SCALE held), and by what is open
  an arpeggiator, transpose, swing or slide track, a kit, the assigns, a
  GLOBAL slot, a song row or a song. Elsewhere SUPER COPY: hold the key to
  choose MACHINE, MELODY, TRACK or PATTERN.
- **KIT.** LOAD and SAVE with naming and the UNDO KIT, EDIT KIT (machine, OUT
  BUS, INPUT), ASSIGN (VEL and KEY), TRIG TRACK (TRIG POS, PORTAMENTO, LEGATO)
  and MULTI TRIG (ALL TRK, SPLIT KEY, SEQ START, SEQ TRNSP with TIMING).
- **FUNCTION + a BANK key.** ARPEGGIATOR, TRANSPOSE, SWING, SLIDE of the track
  in focus. FUNCTION + BANK GROUP: MUTE. FUNCTION + SCALE: SCALE SETUP. Both
  DATA PAGE keys: MULTI ENV. FUNCTION + PATTERN/SONG: POLY.
- **GLOBAL** (FUNCTION + KIT/SONG). Eight slots: MASTER TUNE, ROUTING
  (3xSTEREO, with AB=MIX, 6xMONO), the MIDI channels, CONTROL OUT1 and OUT2,
  CONTROL IN, MULTIMAP EDIT, MECH SETTINGS, MIDISEQ SET.
- **SONG MODE** (PATTERN/SONG). KIT/SONG opens LOAD, SAVE, EDIT and CLR. EDIT
  SONG has rows of pattern, repeats, transpose, offset and length, with LOOP,
  JUMP, HALT and END, a row's mutes and tempo (SONG XTRA) and its track
  transposes (SONG TRN). On the main screen UP and DOWN point at a row and
  ENTER/YES sends the song there.
- **MIDI SEQ mode** (FUNCTION + TRIG SELECT). The six MIDI tracks: the MIDI
  page (LEN, VEL, PB, PCHG, CC 1-4) with locks, the track's LFO pages, GRID,
  LIVE and STEP RECORDING, their own arpeggiators, transposes, swing and
  slide tracks and mutes.

### Machines

GND SIN and NOIS; SWAVE SAW, PULS and ENS; FM+ STAT, PAR and DYN; VO VO-6; FX
THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER and FLANGER.

## How it behaves

- **Audio.** One stereo input (the unit's inputs A and B) and three stereo
  outputs, A/B, C/D and E/F. Each output is hard clipped at 0 dBFS, which is
  where the unit's own 24-bit limiter stops. MASTER VOLUME acts after the
  clip, on A/B only.
- **Clock and transport.** GLOBAL > CONTROL IN decides. With TEMPO SYNC at EXT
  MIDI CLK and TRANSPORT at ACCEPT, which is how a new instance starts, the
  host is the unit's MIDI clock: its tempo is the tempo ("EXT" on the screen),
  its start starts the sequencer and its position is the sequencer's. STOP on
  the panel while the host plays stops the unit until the host starts again
  or PLAY is pressed. With both off the unit runs on its own tempo and keys.
- **MIDI in.** Notes on the tracks' channels (base channel and span), the
  MULTI TRIG, MULTI MAP and auto track channels and the MIDI tracks' channels;
  the parameters' controllers and NRPN as the manual's appendix B lists them;
  pitch bend and controllers 1 and 2 as the joystick; controller 3 as a
  track's mute; program change as a pattern.
- **MIDI out.** A MIDI output port carries the MIDI tracks, and by CONTROL
  OUT1 and OUT2 the sequencer's, arpeggiators' and TRIG keys' notes, start,
  continue, stop, the clock, a pattern's program change, and a knob turned as
  its controller.
- **Parameters and state.** The host sees the engine's 798 parameters (each
  track's pages, level, machine and so on). What belongs to the unit and not
  to a track is in the plug-in's state and has no parameter: the GLOBAL
  slots, the songs, the MIDI tracks, the tempo, MASTER VOLUME, the modes. The
  kit and pattern memory is in the state too.

## Differences from the hardware

Left out on purpose:

- **Machines not ported:** SID, the DigiPRO machines (WAVE, BBOX, DDRW, DENS)
  and GND GND. They are not in EDIT KIT's list.
- **SFX-6 only:** its keyboard, joystick and MULTI TRIG key. ASSIGN has the
  VEL and KEY tabs only; MIDI bend and controllers 1 and 2 still move the
  stick through a kit's rows.
- **+DRIVE, SysEx menus and TURBO:** GLOBAL's FILE row is absent.
- **The analog output stage** is not modelled; MASTER VOLUME's taper is a
  square law, not measured from a unit.
- **The knobs have no push.** A single lock cannot be removed by clicking its
  knob (CLEAR NOTE LOCKS removes a step's), and there is no accelerated
  turning. A turned knob's value is written under its dial for three seconds.

Different by design:

- A new GLOBAL slot has TEMPO SYNC at EXT MIDI CLK and TRANSPORT at ACCEPT,
  where the unit's default is INTERNAL and IGNORE.
- The LCD's fonts and pictures are not the unit's. Layouts were measured on
  the unit's screens; some are approximate (the GLOBAL menu's spacing, the
  ARPEGGIATOR window, the pictures in the KIT and SONG windows). The song
  panel stands open at once where the unit slides it up.

Not built or simplified:

- **An LFO's MIDI page** (an LFO moving PB or a CC of a MIDI track).
- **A MIDI track's step holds six notes at most**; the unit's list holds 400
  for the pattern.
- **STEP RECORDING's chord list** cannot be edited with the arrows while a
  key is held.
- **Song Position Pointer in** is the host's position; none is read from
  MIDI.
- **A row's tempo** applies when the row begins; the unit already takes it
  for the last step of the row before.
- **The tempo nudge** steps 1% each tenth of a second to 10%; the unit's own
  ramp was not measured.
- Bytes the unit leaves stale in unused places (a song row's 22nd byte, a
  name's tail, four bytes of a pattern) are zero here.

## Accuracy

Two kinds of check were made, against two emulators. Nothing was compared
with a physical unit, and the plug-in has not been opened in a host.

**The engine against the firmware**, with Mono Extra's own code (the DSP
kernels in a DSP56300 emulator, the main OS in a 68k emulator), every one with
0 differences:

| What | How much |
|---|---|
| The plug-in's six tracks against both kernels, every block word | 360,000 blocks, 6 seeds |
| A single track's audio, each of the 16 machines | 15,000 blocks each |
| The note handler (0x24c3fa) | 30,000 events |
| Voices, legato and portamento | 20,000 events |
| Kit dump, receive and load | 600 kits |
| Pattern dump, receive and clear | 300 patterns |

The DSP cores, the six-track mix and the main-CPU host model are byte for
byte Mono Super's files, whose own checks (kernel level, LFOs, slew, swing,
slide) were not run again.

**The front end against the whole unit.** The OS ran in an emulator of the
complete unit; the same key presses, knob turns and MIDI went to it and to the
plug-in, and what both left was compared: the unit's memory (kit, kit memory,
patterns, songs, GLOBAL slots), the player's state, the LEDs, and MIDI out.
The LCD was compared by eye.

| Area | Result |
|---|---|
| Start state, GRID, LIVE and STEP RECORDING of the tracks | same memory |
| Copy, clear, paste and undo: note, page, machine, melody, track, pattern, SUPER COPY | same memory |
| KIT: load, save, name, undo; MULTI TRIG, TRIG TRACK, ASSIGN, EDIT KIT | same memory |
| ARPEGGIATOR, TRANSPOSE, SWING, SLIDE, MUTE, MULTI ENV, SCALE SETUP | same memory |
| GLOBAL slots and their settings | same, but for the two CONTROL IN defaults |
| Song editing; song playback with repeats, mutes, tempo, END | same memory and the same row, pattern and state at each sample |
| LOOP, JUMP, HALT, a row asked for while playing, pattern mode during a song | same |
| Song row and song copy, clear, paste, undo | same memory and messages |
| Pattern chains | same |
| SEQ START and SEQ TRNSP, with and without TIMING | same steps, transposes and held keys |
| MULTI MAP, at once and timed | same |
| MIDI out: TRIG keys, knob controllers, start, continue, stop | same messages |
| MIDI tracks: grid editing, locks, playback, slide, transposes, swing, one arpeggiator case | same memory and messages |

"Same" leaves out the stale bytes listed above, samples taken exactly on a
step's boundary, and LED flashes, whose phase could not be compared.

Not compared with the unit, written from the manual or from a reading of the
OS alone:

- NRPN and controller 120 in; a track rotated by FUNCTION + LEFT or RIGHT;
  the TRIG LEDs while a BANK key is held; a tempo edit that waits for
  FUNCTION.
- LIVE and STEP RECORDING of a MIDI track's notes; the MIDI tracks'
  arpeggiators beyond one case (they run the tracks' arpeggiator code, which
  the OS's own was read to resemble).
- The song's position going out at STOP; following the host's position in
  SONG MODE.
- MULTI MAP's insert and delete of a range; HPF and LPF on ASSIGN's KEY tab.
- Timing to the sample: the comparisons sampled state every few thousand
  samples, so a difference of a MIDI clock would not always show.
- The audio of the complete emulated unit was not compared with the
  plug-in's; the engine comparison above is against the DSP kernels.

## Build

```bash
./build_macos.sh
```

The bundle is `build/Mono Extra.clap`; copy it to
`~/Library/Audio/Plug-Ins/CLAP/`.

## Tests

```bash
tests/check.sh
```

runs everything on the bundle in `build/`, each native, on Intel (Rosetta)
and under AddressSanitizer and UBSan, and `clap-trap` at 44.1, 48 and 96 kHz
if it is installed. The editor tests need the window server.

- `tests/test_core.c` needs no firmware: the tables and every machine's track
  against hashes taken from the firmware, and the main-CPU parts against
  hashes taken when they matched the OS.
- `tests/super_test.c` checks the six-track engine through the bundle:
  parameters, channels, routing, the note handler, kits, patterns and state.
- `tests/panel_run.sh` runs the key scripts in `tests/panel/` on the front
  end (`tests/panel_script.c`) and compares what each prints with the file
  beside it. They are the scripts that were compared with the emulated unit;
  the expected output is the plug-in's own from then, so this guards against
  a change and does not prove the unit again. Scripts named `own_` were never
  compared with the unit.
- `tests/keys_test.c` checks the keyboard map, `tests/font_test.c` the LCD's
  fonts and drawing, `tests/panel_test.m` the panel view with real AppKit
  events.
- `tests/clap_test.c` and `tests/gui_test.m` are Mono Track's and check a
  single track and its old editor, which the bundle keeps only for them,
  behind a factory of their own (`works.reconstruction.monoextra.tracks`)
  that no host asks for.

## License

GPL-3.0-only. The CLAP headers in `vendor/clap` are under their own MIT
license. Elektron and Monomachine are trademarks of Elektron Music Machines;
this project is not affiliated with them.
