# Mono Extra

![Mono Extra playing step 4 with a lock, host modulation and LFO3 together on SUBX](docs/screenshot.png)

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
start-up, except these, which are data no formula makes and are copied from
the unit:

- the oscillators' band-limited impulse (515 words, used by SWAVE and
  RINGMOD), as in Mono Super, Mono Track, Mono SWAVE and Mono Ringmod;
- SID's combined waveform, the one its WAVE calls MIX (4096 bytes,
  `source/cores/mono_sid_mix.h`);
- DPRO WAVE's waveform memory and BBOX's 24 drum samples (71,520 words,
  `source/cores/mono_dpro_rom.h`);
- the factory Digibank, the 64 waveforms DDRW and DENS play (131,072 words,
  `source/cores/mono_dpro_bank.h`);
- the interpolator DDRW and DENS read their waves through (five taps, 32
  phases; 81 words, one half of its symmetric kernel, and five words that say
  how its steps were rounded: `dp_kern`, `dp_step` in
  `source/cores/mono_dpro.h`). It is near a sinc of cutoff 0.22 under a Kaiser
  window, with a remainder of some hundred parts in five million that no rule
  was found for. From 0.2.0 to 0.9.2 that design alone stood here, and DDRW
  and DENS were not bit-exact (89 to 95 dB below the signal away from the
  unit at ordinary settings, 66 to 77 dB with DIST and resonance driven
  hard). Since 0.9.3 they are.

The LCD's fonts and pictures are this project's own, drawn to the unit's
layouts. Since 0.4.0 the editor paints the screen in colour from them (see
"The screen").

This is 0.25.0. 0.2.0 added the SID machine and the four DigiPRO machines.
0.2.1 lets an effect on track 4 hear track 3 (NEIBOR across the two DSPs),
which earlier versions left silent, and starts a machine as the unit does: at
its track's next note, so an effect passes nothing until its track has been
trigged once. 0.3.0 reads a file of the unit's SysEx dumps into the memory
(kits, patterns, songs, GLOBAL slots) and gives the editor a menu: its sizes,
the version, the import, and the kit memory by number. 0.4.0 paints the
screen in colour, with smooth text, and writes under each knob of the main
screen what its value does in real units (Hz, dB, ms, note lengths), as Mono
Track and Mono Super do; the menu hides them. 0.4.1 draws the list knobs
(an LFO's TRIG and MULT, SID's and DPRO's lists and switches) as the unit
does, a slotted disc turned to the entry, and refines the screen: drawn
icons for the KIT and SONG menus and the ASSIGN window, real tabs, lighter
type, everything on the main screen on one grid. 0.4.2 turns an LFO's list
knobs (PAGE, DEST, TRIG, WAVE, MULT) as the unit does, an entry every four
clicks, and lets a list knob's clicks toward its next entry go as the unit
does. 0.4.3 makes a knob's turn one undo step in the host, keeps the unit's
value in the middle of every dial, and stops PAGE and MULT from making the
host read every parameter's text again at each click. 0.5.0: a click on a
knob removes its lock from the held trig's step. 0.6.0: Esc closes the
editor, the keys' letters are larger, a new instance starts at 120.0 BPM with
every track at LEVEL 127, the boxes under the tempo count the beats, and the
step playing shows while recording. 0.7.0 puts a level meter beside each
track's key, where the unit prints MUTE, and names the tracks T1-T6. 0.8.0:
Option turns a knob five times finer, and a double click on a knob puts its
value back to the default. 0.8.1 makes the track keys and their meters taller
and the meters quicker. 0.9.0 writes on each TRIG key what it stands for:
the step's trigs, locks, notes, slide and swing, the step playing, and in the
windows the arpeggiator's steps, the tracks, the patterns or the lengths.
0.9.1 makes the TRIG keys round, with the trigs and locks on a ring round
each. 0.9.3 makes DDRW and DENS bit-exact: their interpolator's table is
the firmware's now, not a formula's, so a project with those two machines
sounds minutely different from before. 0.10.0 adds four things of the unit's:
GND GND, the machine that makes no sound; the joystick's tabs in KIT >
ASSIGN (JOY RL, JOY U, JOY D, with MIRR); TRACK PAGE COPY of a MIDI track;
and a click on a knob with a trig held locks it at the kit's value where it
had no lock. 0.10.1 mends the arpeggiator in POLY, where a key went past it
and sounded as one held note: it takes the keys and plays into the voices
now, as on the unit. With it, the arpeggiators' notes go to MIDI out when
CONTROL OUT1's ARP says so (they never did), and a track's sequencer is
silent while a key is held on that track, as the unit's is. 0.10.2 settles
small differences from the unit that those comparisons turned up: UP and
DOWN move a held trig's note only once its small keyboard is shown; a knob
the machine does not use can be locked; the sequencer's and an arpeggiator's
pitch, trigs and release alone go to MIDI out as NRPNs; a stop sends the
last note-offs before its message; the trigs NRPN coming in is read with the
unit's bits; a locked step's LED blinks as the unit's; six tabs in ASSIGN
keep their full names. 0.11.0 writes the memory out as a SysEx file (Export
SysEx in the menu: all of it, the kit being played, the pattern playing with
its kit, or the songs with their patterns and kits) and answers a request
for a song or a GLOBAL slot over MIDI. 0.12.0 takes a user's DigiPRO
waveforms: their SysEx dumps go into the Digibank's places, DDRW and DENS
play them, the project keeps them, and they go out again as they came.
0.13.0 has an LFO's MIDI page: with PAGE at MIDI an LFO moves the pitch
bend, the program or a controller of the MIDI track with its track's number.
0.14.0 lets a MIDI track's step hold as many notes as the pattern's list of
400 has room for (six before), and in STEP RECORDING the arrows edit the
step's chord while a key or a TRIG key is held, as with a held trig in GRID
RECORDING. It also fixes a MIDI track's note lasting a clock too long.
0.15.0: the unit's SysEx commands (kit name, GLOBAL slot, assign machine,
routing, tempo, status asked for and set), Empty Reset in the menu, Control
held turns a knob seven clicks a click (the unit's knob pressed while it
turns), the unit's three own letters in names, and a song row's tempo and
the tempo nudge timed as measured on the unit. 0.15.1: a step's chord is
what the track's arpeggiator plays out of POLY too (before, only the step's
own note reached it). 0.16.0: Import SysEx can put the dumps at places of
your choosing or only verify them, and Export SysEx can send a range.
0.17.0: the windows the KIT key opens (KIT, SONG and GLOBAL, and everything
under them) are redrawn in the editor; what they do has not changed.
0.17.1: ASSIGN's picture for KEY TRK is an octave of a keyboard with one key
lit (before, a box with blocks that ran over its edge). 0.17.2: while
recording, the playhead in a bar the TRIG keys do not show is a blue LED
(before, red as a trig's). 0.18.0: each track's row by its TRACK key says
where the track's sound comes from and where it goes. 0.18.1: the column
with MASTER VOLUME is narrower and the tracks' wider, for that text; the
panel's corner no longer shows the commit, which the menu has. 0.18.2:
that column and the KIT and PATTERN keys under it start on one line.
0.18.3: the MASTER VOLUME knob stands just over its name. 0.18.4: a track's
LED and name stand by its key, its input and outputs left of them. 0.19.0:
the three LFO keys of the EDIT column are taller and show each LFO running.
0.19.1: lock marks no longer appear on a TRIG key whose step has none. While
such a step played, the marks of the same key's step on another page could
show (seen on macOS 27.2; the pattern itself was never touched). The editor
now redraws a TRIG key and its LED as one rectangle; checked in a window on
the screen with a saved project, a minute with none where there were 49, not
in a host. 0.20.0: an LFO can be dragged from its key's LED onto a
parameter, as in Mono Track and Mono Super. 0.20.1: knobs of few values
(lists, switches, ASSIGN's PAGE and DEST) turn slower under the mouse, and a
list's disc on the screen turns to its place a little faster. 0.20.2: a
knob's drag or scroll stops turning when the trig held for its lock is let
go, as in Mono Track and Mono Super. 0.20.3: an arpeggiator's OJMP above 7
in a pattern's dump (a track's or a MIDI track's) comes in whole; its top bit
was cut. In 0.20.4, Shift+Enter in EDIT KIT changes machines while keeping
the track's settings outside SYN. Both ways of confirming also work when
you select the current machine again. In 0.21.1 parameter locks appear
on the display as you edit and play a pattern. The DATA ENTRY knobs
keep their original appearance and point to the kit values.
0.21.2 aligns the incoming audio with the control clock and updates the
delay reported to the host. In POLY at startup, each voice now waits
for its first note before starting its machine.
0.22.0 adds three clickable LFO destinations below the display and
numbered markers on the corresponding LCD tiles.
0.23.0 shows live LFO movement and host modulation around the LCD dials,
alongside parameter locks.
0.23.1 applies host modulation of LEVEL in the next 48-sample frame, as
for the other parameters. Earlier it went through the knob smoothing,
which took about 30 ms.
0.24.0 added INTL to the graphs on all three LFO keys. In 0.24.1 the
gated waveform scrolls in place of the dot. 0.24.2 corrects the HALF
marker for RMP and IRMP. 0.24.3 keeps that correction and restores the
original ramp outline. 0.25.0 adds [precise values](#precise-values) for
the newer machines, mixer, setup controls and MIDI page.
Read
"Differences from the hardware" and
"Accuracy" before relying on a detail.

## Controls

The editor is the panel. Click a key to press it; drag up and down on a knob's
dial, or scroll over it, to turn it (the knobs are encoders, a click at a
time). What one drag turns, or one scroll until it rests 0.3 s, is one step of
the host's undo: one gesture for each parameter it moves, one change for the
locks of a held trig. A click that leaves the value as it was (three of a
list knob's four) tells the host nothing. A click on a DATA ENTRY knob's dial
(pressed and let go without turning it) while a trig is held, or while STEP
RECORDING enters a step, is the unit's knob pressed: a knob with no lock on
that step is locked at the kit's value, and one with a lock loses it; the
trig and its other locks stay. Hold Option while dragging or scrolling to turn a knob
five times finer (15 points of a drag a click instead of 3). A knob of few
values turns slower by itself (since 0.20.1; the plug-in's own, the unit's
encoder is as it was for the keys and for MIDI): its whole range takes at
least 280 points of a drag, one value at most 36. So an LFO's TRIG or MULT,
a switch, or an ARPEGGIATOR's MODE go a value every 36 points (12 before);
WAVE's eleven every 25; and ASSIGN's PAGE and DEST, which the unit moves an
entry a click, every 31 and 35 points (3 before). A scroll is slowed by the
same factor. Knobs of many values (0 to 127, the long lists of 24 and more)
are as they were, and Option still makes any of them five times finer.

A twist belongs to the step it made locks on when it began (since 0.20.2,
as in Mono Track and Mono Super): let the trig go while a DATA ENTRY knob is
still being dragged, or while a trackpad's scroll glides on, and the rest of
the twist does nothing, so a lock's turn cannot run on into the kit's value.
The other way too: a trig pressed under a twist that began on the kit's
value gets no lock from it. A drag is over then, and its release is no
click; a scroll turns again when the next one begins (a trackpad's next
touch, a wheel's next notch after 0.3 s). A double click
on a knob's dial puts what it turns back to its default, as one undo step:
MASTER VOLUME and LEVEL to 127, a DATA ENTRY knob's parameter on the main
screen to the parameter's default for the track's machine. It does nothing
in a window or on the MIDI page, nor while a trig is held or a step entered,
where its two clicks are a lock made and taken off again. The window resizes
from half to twice its size.

**Reading parameter locks on the display**

| Holding a trig | Playing the same locks |
| --- | --- |
| ![Filled amber parameter names mark the held step's locks](docs/held_display.png) | ![Amber outlines and outer arcs show the locks in effect](docs/playing_display.png) |

Hold a trig in GRID RECORDING. On the display, each locked parameter
has a filled amber name and shows the step's number or list entry.
On a dial a faint dot marks the kit value. The same display follows a
synth step while you enter it in STEP RECORDING.

During playback, an amber outline marks each active parameter and the
value appears in amber. The inner arc shows the kit setting. The amber
arc ends at the lock, with a dot even when the two values coincide.
The display follows slides and keeps showing a lock across empty steps
for as long as it applies. Holding a trig temporarily shows that step
instead. This also works on the MIDI page.

Every key of the panel is on the computer keyboard while the editor has the
keyboard focus. Keys are by position, so the layout holds on any keyboard.
Holding works as on the unit: hold Shift and press J for FUNCTION + REC.
Any other key goes on to the host: Space starts and stops its transport
as usual (before 0.9.2 Space was PLAY too).

| Panel | Keyboard |
|---|---|
| TRIG 1-8 | `1` `2` `3` `4` `5` `6` `7` `8` |
| TRIG 9-16 | `Q` `W` `E` `R` `T` `Y` `U` `I` |
| TRACK 1-6 | `F1` - `F6` |
| FUNCTION | Shift |
| ENTER/YES, EXIT/NO | Return or Enter, Delete |
| Arrows | the arrow keys |
| REC, PLAY, STOP | `J`, `K`, `L` |
| KIT/SONG, PATTERN/SONG | `O`, `P` |
| BANK GROUP, BANK A/E B/F C/G D/H | `B`, then `Z` `X` `C` `V` |
| SCALE, TRIG SELECT, TEMPO | `N`, `M`, `\` |
| Data pages SYN AMP FILT EFX LFO1 LFO2 LFO3 | `A` `S` `D` `F` `G` `H` `;` |
| DATA PAGE previous, next | `[`, `]` |

Beside each TRACK key, as tall as the key, is that track's level meter, left
and right, much as a DAW's track meter: the solid bar is the RMS (the power
over about 100 ms, so transients show), the faint one above it the peak, which falls 24 dB a
second; the scale runs from -60 dB to full scale, green, then yellow from
-6 dB. A track's output is limited to full scale by the DSP (after LEVEL, so
it counts the echoes of its delay too); a sample there lights the red lamp on
top of the meter, which stays lit until the meter is clicked. The meters show
each track's own output, before the mix buses and MASTER VOLUME, and move
only while the editor is open.

Left of a track's LED and name (T1 to T6), which stand by its key, two short
lines say how the track is routed, as EDIT KIT and GLOBAL's ROUTING set it (the plug-in's own;
the unit shows this only in EDIT KIT):

* `→` and the input, for an effect machine only (a synth machine has none,
  and its row has the one line below, beside its name): NEIBOR, INP A, INP B, INP A+B, BUS AB, BUS CD or
  BUS EF, as EDIT KIT names them. With NEIBOR the track it hears follows,
  faint: track 1 hears track 3 (two blocks late), every other track the one
  before it. This is how the unit's two DSPs pass the sound, and on the
  emulated unit an effect on each of the six tracks was heard to take its
  sound from that track.
* `←` and the three buses, AB CD EF, always written, each in its place: the
  ones the track is added to bright, the others faint (as EDIT KIT's three
  keys). In 6xMONO the line says
  the output the track has to itself instead, OUT A to OUT F (the left and
  right of the three outputs, A/B, C/D, E/F), since the buses are not heard
  then; they still feed an effect whose input is a bus, which EDIT KIT shows.
  AB=MIX changes nothing here: the buses are the same, Out A/B then plays
  all three.
* A track with GND GND, which makes no sound, has its row faint.
* In MIDI SEQ mode the rows stand for the six MIDI tracks: the line says
  only the MIDI channel the track sends on (GLOBAL's MIDISEQ SET), in the
  MIDI page's orange.

The lines change as soon as the routing does, from EDIT KIT, a kit loaded,
SysEx or the host's parameters. They are not buttons. The text is as large
as the tracks' names; to make room for it the column with MASTER VOLUME is
32 points narrower since 0.18.1, and the screen, the knobs and the EDIT keys
stand that much further left. The test checks what the panel reports for a synth
track, an effect, a changed input, a bus turned on, 6xMONO, GND GND and MIDI
SEQ mode, and that the row is redrawn with the change; NEIBOR's sources were
checked on the emulated unit in 0.2.1, the lines themselves were not compared
with anything of the unit's, which has no such display.

Each of the three taller LFO keys in the EDIT column shows a graph like the
one on Mono Super's tabs. These are the LFOs of the track in focus (in
POLY, of the track that sounds). With INTL off each graph shows one cycle
of the wave with a dot at the current position and a short plume behind it.

* From 4 to 12 cycles a second the dot fades out and the wave turns pink: a
  dot that fast only flickers.
* With TRIG at HOLD the dot stays where the last trig sampled the LFO, and a
  faint ring runs on where the next would.
* The ramp keeps its full outline, including the drop to zero at the
  midpoint. In HALF the dot stops at the tip, at the top for RMP and
  the bottom for IRMP. In ONE the dot continues along the zero line.
* With DPTH at 0 the graph is faint, as the LFO moves nothing; the graph of
  the page shown is a little brighter.
* RND shows its eight steps as last played.

**INTL on the LFO keys.** Choose the TRI wave and TRIG mode. Set MULT to 4X, SPD to 64 and DPTH to 36.
With INTL at 0 the dot follows the wave. Turn INTL up and the waveform itself scrolls
left. The line falls to zero wherever INTL cuts the modulation. Play a note at INTL 6
for about two cuts per cycle, then at 12 for about four.

The graph previews one cycle using the current speed and INTL timer, including locks,
retriggers and host modulation. A stopped wave or HOLD shows one second of pulses at
the current or sampled level. If more than five pulses would fit, the graph zooms in
to show five. To keep fast motion legible, the wave starts at a fixed phase from 4 Hz
and the cuts line up with an opening edge above 12 Hz.
An LFO assigned to MIDI keeps the ordinary graph because MIDI reads it before the gate.

**LFO destinations.** The strip below the main display shows all three
assignments on the current track. For example, `3 › SYN SUBX  D 38`
means LFO3 controls SUBX at depth 38. Click the readout to go to that
page. Hover over a readout or an LFO key to light the destination page
key and outline the tile when it is visible. Hover over a tile or its
DATA ENTRY knob to see every LFO driving that control.

* The numbers on the LCD identify the sources. A zero depth dims the
  readout and removes its number from the tile. The physical knobs keep
  pointing to the kit. Amber still shows parameter locks.
* `PTCH` shows the pitch range. Clicking it opens that LFO's page.
  An unavailable destination, such as a hidden synth slot or MIDI in
  POLY, shows a dash for depth and also takes you to the source.
* A jump to or from MIDI SEQ keeps the same track number. When that jump
  would release a held step or interrupt STEP RECORDING, the shortcut
  opens the source LFO in the current mode.
* The strip follows playing locks and modulation of PAGE, DEST or DPTH.
  Hold a trig in GRID or enter a step in STEP RECORDING to inspect its
  assignment instead. Unlocked fields come from the kit. The strip also
  previews a pin drag and hides while a menu is open.

**Read the LCD dial from the inside out.** During playback the inner arc
shows the kit value, amber ends at the lock and violet shows what the host
adds. The pink arc starts where the LFOs take over. Its moving dot shows
the result of all the LFOs on that control. Each addition can hit a limit.
When the LFOs cancel, the dot returns to the start of the arc. The value in
the middle stays on the kit or the lock so you can still read it.

For example, set FILT BASE to 24, lock a trig to 58 and add 24 with a
Bitwig modulator. While the step plays, amber ends at 58 and violet at 82.
Route all three LFOs to BASE to see one pink arc starting at 82, with the
numbers 1, 2 and 3 below it. The DATA ENTRY knob stays at 24.

In POLY the display follows the newest voice. The live arc hides when
you hold a different lock on that control. SONG's compact display keeps
the source numbers only. The MIDI page follows the instrument's MIDI
sender for pitch bend, program change and CC. When several LFOs address
one MIDI slot, the last source sets its offset.

**The pin** (the plug-in's own, since 0.20.0; Mono Track and Mono Super have
it): the LED beside each LFO key, ringed, is where that LFO can be taken and
pointed at a parameter.

* Drag from the LED to a DATA ENTRY knob, or to that knob's tile on the
  screen: the LFO's PAGE and DEST become what the knob turns on the page
  shown. It is heard as soon as the pointer is over the knob, and stays when
  the button is let go there. Let go anywhere else, or press Esc, and PAGE
  and DEST are as they were.
* The pages can be turned while dragging: `[` and `]` (DATA PAGE), or a page
  key's own computer key.
* PTCH, which no knob stands for, appears right of DATA ENTRY's name while a
  pin is out; DEST is then the range, kept if PAGE was PTCH already.
* Let go with no modifier and the page shown stays. Hold Option while
  letting go and the LFO's own page is shown after, for its SPD and DPTH.
* A right-click (or ctrl-click) on the LED takes the pin with no button
  held: it follows the pointer, a press on a knob or tile drops it there
  (Option as above), a press elsewhere does nothing, and another right-click
  or Esc puts it back.
* With a trig held in GRID RECORDING (or a step being entered in STEP
  RECORDING) the pin makes that step's locks of PAGE and DEST when it is let
  go, and the kit's values stay; nothing is heard while it hovers then.
* A knob the machine does not use takes no pin. There is none while a window
  is open or in MIDI SEQ mode, and none for PAGE's MIDI entry.
* The host hears of the two parameters when the pin is let go, as of a
  knob's turn. A state saved while it only hovers has them as they were.

The graphs move while the host processes audio and the editor is open.
Offscreen AppKit tests check the waveform, depth, scrolling INTL cuts and dense
pulses on the keys, including SPD 0, host modulation and the MIDI destination. The shared LFO model's
gate and countdown matched emulated OS 1.32B across 50,000 control frames.
In 0.24.3 the panel test checks the original ramp outline, both HALF endpoints,
a fast ramp and the return to zero in ONE. The LFO model matched emulated OS 1.32B across 6,144
control frames with INTL off and on. Audio matched all 25,344,000 output words
in 264,000 blocks. The drawing was checked offscreen only.

The TRIG keys are round, as Mono Super's pads, and each shows what it stands
for (the plug-in's own; the LED above it is the unit's):

- On the main screen and in most windows, the step it edits: on the page
  GRID or STEP RECORDING shows, else on the page playing. A ring round the
  key shows the step's trigs at the bottom (AMP, FILT, LFO from left to
  right, red where the step has one; all three yellow for a NOTE OFF, green
  for a trigless step) and its locks at the top, a piece for each data page
  in that page's colour on the screen: SYN, AMP, FILT and EFX over the top
  left, the three LFOs (pink) apart over the top right. In the key, under its
  letter, the note (C-4, with +2 for a chord of two more); beside it ↗ for
  slide and ~ for swing (swing only while the pattern swings, or in its
  window). The step playing is rimmed in white, STEP RECORDING's step in
  blue, and a step past the pattern's end is dim. Under the key is the step's
  number, 17-32 on the second page and so on. MIDI SEQ mode shows the MIDI
  track's.
- ARPEGGIATOR: the rhythm track's steps, each with its offset (0, +3) or
  REST, dim past its length.
- MUTE and SONG XTRA: T1-T6 on TRIG 1-6 with each track's machine, M1-M6 on
  TRIG 9-14; dim when muted, dashed while a mute waits for FUNCTION.
- A BANK key held: the bank's patterns, A01 to A16; ringed the one playing,
  dashed the one next, dim the empty ones.
- SCALE SETUP: the length each key sets, ringed the pattern's own.

Esc lets go of every key held, and with none held closes the editor, as in
Mono Track; the editor losing the focus lets go of them too. Each key's
computer key is written on it, large in the middle of the TRIG keys.

**The menu.** The two faint lines at the top left, the version and the
size, open a menu when clicked (its first line adds the commit the build
was made from):

- **50% to 150%** resizes the window; **Set as Default Size** makes the
  present size the one new instances open at (a line of
  `~/Library/Application Support/Mono Extra.settings`).
- **Import SysEx…** reads a `.syx` file of the unit's dumps. Every kit,
  pattern, song and GLOBAL slot in it goes to its own place in the memory and
  replaces what was there; the plug-in then says how many of each it took.
  See "How it behaves".
- **Hide Precise Values** hides the values in real units, on the screen and
  in the host's parameter texts, in every instance (a line of the same file,
  which Mono Track's editor in this bundle reads too).
- **Load Kit…** and **Save Kit As…** ask for a kit number, 1 to 128, and do
  what KIT > LOAD and KIT > SAVE do, the kit keeping its name.

**The screen.** It shows what the unit's LCD shows, in the same places, but
in colour and with smooth type. The main screen is drawn the plug-in's own
way: the tempo, the pattern's pages (the one playing lit), the track in focus
(or POLY), recording and the transport, the level as a meter, the kit, the
pattern playing and the next one, and the machine in its family's colour
(GND, SWAVE, FM+, FX, VO, SID, DPRO). The eight knobs of the data page are
tiles in the page's colour (SYN blue, AMP orange, FILT violet, EFX green, the
LFOs pink, MIDI orange): a dial, its value in the middle while it is being
turned, and under it the precise value. A locked knob is amber. A list knob
is a disc with a groove that points at its entry, as the unit's picture
does, and turns to the next one when the knob is turned. Windows are
cards over the screen. Since 0.17.0 the windows under the KIT key are laid
out the plug-in's own way too, on one grid, and say a little more than the
unit's:

- A window's bar names it at the left, and at the right the track it is
  for (EDIT KIT, ASSIGN, TRIG). The KIT and SONG menus' bars also name the
  kit or song, and GLOBAL's pages say where in the menu one is.
- The KIT, SONG and GLOBAL menus are tiles, each with its picture in a
  colour of its own; the cursor's tile is lit.
- In a list the entry in use is full and the cursor is a white ring. KIT and
  SONG LOAD and SAVE show the place's number faint, an empty place faint, a
  kit no pattern uses with a star, and a bar at the right for where the list
  is.
- A name is written a box a letter, the cursor's box full.
- EDIT KIT has its three columns as wells, the one with the cursor lit; the
  families are in their colours, and the three OUT BUS switches are keys
  (the unit writes AB or --).
- ASSIGN's captions carry the letter of the DATA ENTRY knob that sets each
  (A B C the first row, E F G the second, D and H the switches), PAGE is in
  its page's colour, and ADD's dial has its number, from -64 to +63.
- TRIG's and GLOBAL's settings are rows of a name, dots and the value, the
  cursor's value full; an ON or OFF is a switch.
- SONG XTRA shows the twelve tracks as keys, lit where the row lets them
  sound; SONG TRN a key a transpose.

![The KIT menu, EDIT KIT, ASSIGN, TRIG, GLOBAL's menu and KIT NAME](docs/windows.png)

Nothing of what the screen says has changed: the plug-in still draws
the unit's 128 x 64 pixels, the same as 0.3.0, and the editor paints from a
list of what was drawn there.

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
  to undo: a held trig's note, a track page (SCALE held; a MIDI track's too,
  and a page copied on one kind of track pastes onto the other), and by what is open
  an arpeggiator, transpose, swing or slide track, a kit, the assigns, a
  GLOBAL slot, a song row or a song. Elsewhere SUPER COPY: hold the key to
  choose MACHINE, MELODY, TRACK or PATTERN.
- **KIT.** LOAD and SAVE with naming and the UNDO KIT, EDIT KIT (machine, OUT
  BUS, INPUT), ASSIGN (the joystick's tabs, VEL and KEY), TRIG TRACK (TRIG
  POS, PORTAMENTO, LEGATO)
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

### Precise values

The knob keeps its original number. The second line shows what the setting
does. For example, on SID 6581, PW at 32 reads **25.0%**, PWAD at 64 reads
**1.35 Hz** and MFRQ at its centre reads **523 Hz**. The host shows the same
detail in parentheses. **Hide Precise Values** in the size menu hides these
readouts across instances. A host that supports text entry can still use
units such as `25%`, `523 Hz`, `-12 st`, `4 hits` or `10 bits`.

| Control | How to read it |
| --- | --- |
| SID 6581 | PW is the positive part of the pulse cycle before the PWAD sweep. It falls to zero at 64 and rises again. Typing a percentage keeps the current half of the sweep where possible. MFRQ is the internal modulation rate. PRCH takes pitch from the preceding track. |
| VO-6 | VOC1 and VOC2 are the vowel's target formant frequencies. VOIC shows the noise share. CLEN is the extra time the selected consonant uses, CVOL its gain. A control the consonant ignores reads **unused**. |
| DPRO WAVE | WP locates the window between two waves. WPM gives the rate of its sweep. SFRQ gives the internal sync rate rounded to whole processing blocks. |
| DPRO BBOX | PTCH is relative to 64. STRT is the fraction of the sample skipped, up to 49.6% before rounding. RTRG counts the first hit too, with **loop** at 127. RTIM is the gap between hits. |
| DPRO DDRW | MIX shows the share of WAV2. WID gives the two pitch offsets in cents, widest in the middle of MIX. TIME is the fade on changing waves, rounded to blocks at the current tempo. BR1 and BR2 show the effective bit depth inside each voice. |
| GND NOIS | TUNE changes the pitch used by key tracking and the next track's PRCH. The noise source itself has no fundamental pitch. |
| AMP PAN | The dB value is the difference between the two channel gains. At the nominal centre the right channel is about 0.1 dB louder. |

ARP SPD shows one step and LEN shows a full pass through the rhythm track.
MULTI ENV shows attack time, decay and release time to −60 dB from full
level, and sustain gain. Decay stops at sustain. A pitch assignment's ADD
shows its reach at full input. SPLIT KEY uses C4 for MIDI note 60.

The LCD shows track gain below LEV. MASTER VOLUME shows the gain on A/B
after clipping. At 127, LEVEL reads −0.1 dB and MASTER reads 0.0 dB. The
MIDI page shows the nominal note length, outgoing velocity, pitch bend as
a percentage and the controller or channel pressure assigned to each CC
slot. SONG keeps the CC values in the smaller space. The 1-bit LCD used
for hardware comparisons is unchanged.

Switches, wave names, intervals and ratios keep their existing labels.
HPQ and LPQ stay in knob steps because the resonance depends on the
moving cutoff. LFO DPTH and assignment ADD stay in steps for destinations
other than pitch. Their effect depends on the target and its current value.

### Machines

GND GND, SIN and NOIS; SWAVE SAW, PULS and ENS; SID 6581; DPRO WAVE, BBOX, DDRW and
DENS; FM+ STAT, PAR and DYN; VO VO-6; FX THRU, REVERB, CHORUS, DYNAMIX, RINGMOD,
PHASER and FLANGER. EDIT KIT lists them by family in the unit's order.

In **KIT → EDIT**, highlight a family or machine, then confirm with Return
or keypad Enter. Both keys act as ENTER/YES.

- **Shift+Enter** (FUNCTION + ENTER/YES) loads only the machine's SYN
  defaults. AMP, FILT, EFX and all three LFOs keep their settings.
- **Enter** resets all seven pages to their defaults.

Both keep the track's LEVEL. To reset just SYN on the current machine,
leave it selected and press Shift+Enter.

- **GND GND** makes no sound and has no knobs of its own. It is the machine a
  track has before any other: on a track that has played another machine,
  the filter, the delay and its echoes ring out under it.

- **SID 6581** runs twelve times oversampled: triangle, saw, pulse (PW, with
  PWAD's sweep), the chip's combined waveform or noise, with ring modulation
  and sync by MFRQ's oscillator or by the pitch of the track before (MSRC at
  PRCH).
- **DPRO WAVE** plays one of 32 waveforms; WP slides its window on into the
  next one and WPM sweeps it; SYNC restarts it at SFRQ or at the pitch of the
  track before.
- **DPRO BBOX** plays one of 24 drum samples, picked by the note (two octaves
  of them, repeating), with STRT, a pitch of its own (PTCH and the pitch's
  modulation; it ignores PORT and TUNE) and RTRG's retriggers.
- **DPRO DDRW** has two voices on Digibank waves, WAV1 and WAV2, detuned by
  WID and mixed by MIX; a newly picked wave fades in over TIME, and BR1 and
  BR2 reduce the bit depth of each voice.
- **DPRO DENS** has four voices of one Digibank wave at PCH2-4's intervals,
  with ENS's chorus.

The knobs that are lists on the unit (SID's WAVE, MOD and MSRC, WAVE's WAVE
and SYNC, the Digibank's waves by their names) read as those entries under
their dials and in the host; the unit's pictures for them are not drawn.

## How it behaves

- **Audio.** One stereo input (the unit's inputs A and B) and three stereo
  outputs, A/B, C/D and E/F. Each output is hard clipped at 0 dBFS, which is
  where the unit's own 24-bit limiter stops. MASTER VOLUME acts after the
  clip, on A/B only.
- **Input timing (0.21.2).** Audio, MIDI, automation and the sequencer share
  the 44.1 kHz engine clock. The plug-in saves each block's control settings
  while the input converter gathers the audio. After initialization, the
  first regular control update covers samples 16–31, then updates come every
  48 samples. A note or edit arriving by the last sample of an update block
  affects that block. Older projects can sound different on sharp attacks
  and filter sweeps.
- **Host delay compensation.** The CLAP report covers both converters when
  needed, a 16-sample input block and the two-block transfer from tracks 1–3
  to the stereo outputs. The report is 48, 140 and 280 host samples at 44.1,
  48 and 96 kHz respectively. It stays fixed when machines or routing change.
  Filter phase and effect tails belong to the sound. With equal processing,
  tracks 4–6 reach the stereo buses 32 engine samples earlier than tracks 1–3.
  In 6xMONO the difference is 16. The transfer from track 3 to track 4 via
  NEIBOR still takes two blocks.
- **A machine starts at its track's next note-on**, as on the unit, whose
  DSPs look at a track's machine only when a note trigs it. After the plug-in
  starts (a project opened, the host's reset) no track runs a machine yet,
  like the unit after power-on: an FX track passes nothing until it has had
  one note or trig, and a track's very first note comes up over 16 samples.
  A machine picked in EDIT KIT, or a kit loaded, is heard from the track's
  next note; until then the old machine goes on, with the new one's knobs.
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
- **Keys over a sequence.** While a key from outside is held on a track
  (MIDI, a TRIG key), that track's sequencer plays no notes and sets no trigs,
  as on the unit; its locks still apply. Not in POLY, where keys and the
  sequence share the voices.
- **The arpeggiator in POLY** takes the keys and the sequencer's notes on its
  track's channel as ever; the poly track's own plays into the six voices.
- **MIDI out.** A MIDI output port carries the MIDI tracks, and by CONTROL
  OUT1 and OUT2 the sequencer's, arpeggiators' and TRIG keys' notes, start,
  continue, stop, the clock, a pattern's program change, and a knob turned as
  its controller.
- **Parameters and state.** The host sees the engine's 798 parameters (each
  track's pages, level, machine and so on). What belongs to the unit and not
  to a track is in the plug-in's state and has no parameter: the GLOBAL
  slots, the songs, the MIDI tracks, the tempo, MASTER VOLUME, the modes. The
  kit and pattern memory is in the state too.

- **Import SysEx.** The dumps are taken as the unit's own receiver takes
  them: a kit of version 2, a song of version 2, a GLOBAL slot of version 2 or
  3, a pattern of versions 2 to 6. A pattern of an older version is made the
  newest as the unit makes it when its SYSEX RECEIVE window closes (chord
  notes reordered, a KEY of the third SCALE counted the other way). A dump
  with a wrong checksum or length, or of another version, is refused and
  counted. Each goes to the place its dump names (the unit's ORIG mode); a
  dump shorter than its memory replaces only as far as it reaches. Then the
  kit to play is loaded if the import changed it: the playing pattern's kit
  when that pattern came, else the kit being played when it came, else a
  file's only kit; the kit played until then is the UNDO KIT. The GLOBAL slot
  in use takes effect at once. A setting no window of the unit's can make (a
  damaged file's) is brought to the nearest it can. Where the host has undo,
  the import is one undo step. The same dumps are also taken from MIDI in.
- **User waveforms.** A DigiPRO waveform's dump (the unit's own, or one made
  by a program for it) in an imported file, or sent over MIDI, takes the
  place of the Digibank's 64 it names, in this instance only: DDRW and DENS
  play it, the knob reads its four letters, and the project keeps it. The
  dump holds the wave at all ten of its sizes as its maker computed them; the
  plug-in computes none. Export SysEx > The User Waveforms writes them out
  again, each dump as it came, and a request over MIDI is answered for a
  user's waveform, not for a factory one, as on the unit. Erase User
  Waveforms puts the factory's back in every place.
- **Export SysEx.** The menu's Export SysEx writes a file as the unit's SYSEX
  SEND makes it, with its four selections: all (128 kits, 128 patterns, 24
  songs, 8 GLOBAL slots, 288 dumps in the unit's order), the kit being
  played, the pattern playing and its kit, or the songs in the song memory
  with the patterns their rows name and those patterns' kits. A dump is of
  the memory, as on the unit: the kit being played is saved at its place
  first, and the song being edited goes only as it was last saved (SONG,
  SAVE). The unit's ranges of kits, patterns and songs are not offered. Over
  MIDI the requests for a kit, a pattern, a song and a GLOBAL slot are
  answered, and LOAD SONG and SAVE SONG by number are taken.

## Differences from the hardware

Left out on purpose:

- **DIGIPRO MGR** is not on the screen. A user's DigiPRO waveforms come in
  with Import SysEx or over MIDI and go out with Export SysEx (below); they
  can only be erased all at once, from the menu, and not renamed or moved to
  another place. There are no Digibanks to switch between (+DRIVE).
- **SFX-6 only:** its keyboard, joystick and MULTI TRIG key. KIT > ASSIGN has
  the joystick's tabs (since 0.10.0), and MIDI pitch bend moves the stick
  right and left, controller 1 up and controller 2 down.
- **+DRIVE, SysEx menus and TURBO:** GLOBAL's FILE row is absent. A file of
  dumps is read and written from the editor's menu instead. Import SysEx has
  the unit's three ways in its file dialog: to the dumps' own places (ORIG),
  to places starting at ones you type for kits, patterns, songs and slots
  (SPEC: the first dump of a kind goes there, the next to the place after;
  one past the last place is refused), or verify only (VERF). Export SysEx
  can send kits, patterns with their kits, or songs with their patterns and
  kits from one place to another (the unit's RANGE). These follow the manual;
  the unit's own windows were not run for them. Dumps that come over MIDI go
  to their own places. Over MIDI a request for a kit, a pattern, a song, a
  GLOBAL slot or a user's waveform is answered with its dump.
- **The analog output stage** is not modelled; MASTER VOLUME's taper is a
  square law, not measured from a unit.
- **A knob pressed** is a click on its dial here, and does what the unit's
  does with a trig held: a lock at the kit's value, or the lock taken off.
  Hold Control while dragging or scrolling for the unit's knob pressed
  while it turns: seven clicks a click (Option turns finer instead). There
  is no press to see a value: the screen keeps every dial's value in its
  middle.
- **EMPTY RESET** is in the editor's menu (the unit's is in its start-up
  menu). It leaves what a new Mono Extra has (120.0 BPM, LEVEL 127) and
  keeps the imported DigiPRO waveforms; whether the unit's keeps its user
  waveforms was not looked at. The host's undo brings everything back.

Different by design:

- A new instance starts at 120.0 BPM with every track at LEVEL 127, and a new
  kit (an empty place of the kit memory loaded) has its tracks at 127; the
  unit's EMPTY RESET leaves 120.5 and 90. The key scripts start as the unit
  does (see Tests).
- The four boxes under the tempo light the beat of the bar playing, four to
  the bar from the start, where the unit's screen marks the pattern's page
  playing. While GRID or STEP RECORDING shows the trigs and the sequencer
  plays, the TRIG key of the step playing has a white LED; the unit shows no
  playhead there. While the step playing is in another bar than the keys
  show, the unit lights that step's place red, as a trig; the editor has it
  blue (0.17.2).
- The level meters beside the TRACK keys are the plug-in's own; the unit
  prints MUTE there (FUNCTION + a TRACK key mutes it, as on the unit).

- A new GLOBAL slot has TEMPO SYNC at EXT MIDI CLK and TRANSPORT at ACCEPT,
  where the unit's default is INTERNAL and IGNORE.
- **Notes on MIDI channel 1 play the track in focus**, not always track 1
  as on the unit: the host parameter AUTO TRACK CH is 1 unless set, and it
  comes before a track's own channel. Channels 2-6 play their tracks.
- The screen is in colour, with smooth type, and the main screen and its
  knobs are laid out the plug-in's own way, with the values in real units
  that the unit does not show (the menu hides them). Underneath, the LCD's
  fonts and pictures are not the unit's either, except the list knobs' discs
  and the dials' circles (see Accuracy). Layouts were measured on
  the unit's screens; some are approximate (the GLOBAL menu's spacing, the
  ARPEGGIATOR window, the pictures in the KIT and SONG windows). The song
  panel stands open at once where the unit slides it up.

Not built or simplified:

- **At STOP the MIDI tracks' notes** end after the stop message; where the
  unit ends them was not compared.
- **A track's step holds six notes** (its own and five of its chord); the
  unit's chord list has room for 192 over the pattern's six tracks. A MIDI
  track's step is not limited so: its pattern holds 400 notes, as the unit's.
- **In STEP RECORDING a MIDI track takes the notes that come on its MIDI
  channel.** On the emulated unit those are sent on but not written; there
  only the SFX-6's keyboard enters a MIDI track's steps, and it is not built
  here. The chord editing of such a step could therefore not be compared; it
  is the same code as a track's.
- **The MIDI clock's tick** goes out after the notes of its step; the unit
  sends the tick first.
- **A note played from outside while a trig is held** in GRID RECORDING is
  written on the step and neither sounds nor is sent on, as on the unit
  (measured, 0.15.0). Its release is let through.
- **A track's pitch before its first note** is note 0, as the unit's tracks
  have it at power-on (measured, 0.15.0: a trig with no note yet sounds four
  octaves under what earlier versions played).
- **Song Position Pointer in** is the host's position; none is read from
  MIDI.
- **The SysEx assign of an effect** leaves the unit's track with no input
  until it is routed (EDIT KIT's assign gives it NEIBOR); here the track
  hears its NEIBOR at once.
- **SysEx over MIDI:** besides the dumps and their requests the unit's
  commands are taken: the kit's name (0x55), the GLOBAL slot (0x56), assign
  machine (0x5b; its third byte 0 starts only the SYN page anew, as the OS
  does, where the manual says none), a track's outputs and input (0x5c), the
  tempo (0x61), status asked for (0x70, answered with 0x72) and set (0x71).
  Setting POLY on puts MIDI SEQ mode and SONG MODE off, as on the unit.
- **COPY, CLEAR and PASTE in MIDI SEQ mode** mean the MIDI track only while
  recording, else the pattern (as the unit; before 0.15.0 always the track).
- **A machine that replaces another on a track that has played** starts
  from a clean memory here. On the unit it finds what the old machine left
  there (an oscillator's phase, say), and after a mono machine the right
  channel's last filter stages hold older sound. When the old machine was
  sounding behind a shut envelope, that first note starts with a thump on
  the unit and here; its shape differs.
- Bytes the unit leaves stale in unused places (a song row's 22nd byte, a
  name's tail, four bytes of a pattern) are zero here.

## Accuracy

### Precise values in 0.25.0

The readout tests measure the oscillator phases, sync and retrigger
counters, vowel filter coefficients, sample offsets, fade steps, detuning
and envelope gains in the native cores. The CLAP tests check formatting,
typed values and changes to related parameters. The editor tests check
all 21 machines with SYN controls. GND GND has none. The audio comparison
with emulated OS 1.32B matched all 25,344,000 output words in 264,000
blocks. The displays were checked offscreen in AppKit. These units are
calculated by the plug-in. They have not been measured on a physical unit.

### Hardware comparisons in the emulators

Two kinds of check were made, against two emulators. Nothing was compared
with a physical unit, and the plug-in has not been opened in a host.

**The engine against the firmware**, with Mono Extra's own code (the DSP
kernels in a DSP56300 emulator, the main OS in a 68k emulator), every one with
0 differences:

| What | How much |
|---|---|
| The plug-in's six tracks against both kernels, every block word | 360,000 blocks, 6 seeds |
| A single track's audio, each of the 21 machines that sound | 15,000 blocks each; SID and the DigiPRO machines 95,000 each; DDRW and DENS as they are since 0.9.3 160,000 each |
| SID, WAVE and BBOX alone: every output sample and every word of their memory | 600,000 blocks |
| Their whole tracks (filter, AMP, SRR, delay), any block words | 300,000 blocks |
| DDRW and DENS the same ways | 400,000 blocks alone, 200,000 as whole tracks, on 0.9.3 as it is (and as many before it, with the firmware's interpolator table put in place of the formula's) |
| The six tracks with those machines among them, SID and WAVE following the track before | 276,000 blocks, 9 seeds (DDRW and DENS then with the firmware's table put in); 240,000 blocks, 6 seeds on 0.9.3 as it is |
| GND GND's whole track: from power-on, and assigned over SIN, NOIS, SAW, PULS, ENS and the three FM+ machines while they sound, the filter's and the delay's tails ringing out under it | 580,000 blocks, 28 runs |
| GND GND in the plug-in's code: a single track; among the six tracks; and assigned over any machine while the six play (464 times) | 40,000 blocks; 90,000; 180,000 |
| The note handler (0x24c3fa) | 30,000 events |
| The note handler in POLY, on each of the six tracks as the poly track: what goes to the voice allocator (note, velocity, source) and the arpeggiators' whole state, with keys, the sequencer's notes, MULTI TRIG, AUTO TRACK and the arpeggiators' clock at random (0.10.1) | 315,000 events, 0 differ; 3 planted mistakes caught |
| Voices, legato and portamento | 20,000 events |
| Kit dump, receive and load | 600 kits |
| The SysEx commands (0.15.0): each sent to both, then the kit's and the pattern's memory, the tempo and the status answers | 90 lines, 0 differ |
| A song row's tempo: the step counter sampled every 345 samples round the row's change (0.15.0) | the same step lengths: the row's first step is one clock at the old tempo and five at the new (the step counter the plug-in shows runs about 1000 samples behind the unit's; the sound does not, see the next row) |
| A pattern of four notes with a lock, played for a bar and a half from PLAY: where each note starts in the main output, its level and its zero crossings (0.15.0) | every note starts within 70 samples of the unit's (the plug-in the earlier), levels within 4%, the same zero crossings |
| The tempo nudge held for three seconds, the tempo sampled every 50 ms (0.15.0) | the same values (1%, then 3, 5, 7, 9, 10%) within a sample of the same times |
| Naming a kit with the unit's own letters; the arpeggiator played from FUNCTION + TRIG keys; the TRIG LEDs under a held BANK key; a track rotated; a parameter's NRPN and controller in, a tempo edit that waits for FUNCTION, the song's place sent at STOP; COPY and PASTE MIDI TRACK and PATTERN in MIDI SEQ mode; a key in LIVE RECORDING on a MIDI track (0.15.0) | the same memory, LEDs and MIDI out |
| The sound of the main output on the emulated unit and here, stretch by stretch (0.15.1): each of the fifteen synth machines on three notes and its release; the seven effects on a sine at five pitches; a track's DIST, VOL, PAN, ATK, DEC, PORT, the filter's settings on a sine across the keyboard, EQ, SRR; an LFO on the pitch in TRIG, HOLD, ONE and HALF with four waves, in eight slices a note; each track alone and the six together | levels within 0.25 dB and the same zero crossings, but where an oscillator runs free: FM+'s three machines differ from note to note on both (up to 1.2 dB between the two), and the first note after one machine replaced another differs (SWAVE PULS after SAW: 5.5 dB) |
| The same way, after 0.16.0 (no fault found, nothing changed): every SYN knob of fourteen machines at a low and a high value; a pattern picked while another plays; a song of four rows with a transposed and a muted one; trigless locks of VOL, PAN and the filter through a held note; POLY with seven keys; two velocities | where the sound does not depend on a free-running phase: levels within 0.5 dB, the same zero crossings, notes within 68 samples. FM+'s knobs agree from a fresh start (levels within 0.02 dB) and differ once a machine was assigned over another or a detuning knob was moved (the operators' phases, which the unit keeps and nothing resets); DDRW's WID and SWAVE's unison likewise |
| And three more sweeps (no fault found): MULTI ENV on a MULTI TRIG note, as it is and with ATK, DEC, SUS and REL moved, in slices down to 512 samples; LFO1 in TRIG mode aimed at FILT BASE and WDTH, AMP VOL, PAN and DIST, EFFX SRR and SYNT PW, eight slices each; PORTAMENTO at ALWAYS and ONLY LEGATO and LEGATO AMP, FLT and LFO on and off, with tied notes and notes apart | 168 stretches: levels within 0.2 dB and the same zero crossings, but the slice in which an envelope's stage changes, where the plug-in is about 40 samples ahead of the unit as everywhere |
| A sixteen-step pattern played note by note: plain, with swing, with locks and a slide, with a second track of the other DSP; the delay's echoes; an arpeggio of held keys (0.15.1) | every note within 84 samples of the unit's (here the earlier), the echoes within 53; after the delay's time is turned the echoes stand up to 190 samples apart (the two count the knob's steps at other moments) |
| The arpeggio a step's chord makes, MIDI out (0.15.1) | the same notes in the same order (before 0.15.1 only the step's own note was played) |
| The sound of the main output, its level and zero crossings over seven stretches: a trig NRPN before any note, the release NRPN, the pitch NRPN with all trigs, a key, controller 120, a trig NRPN on another channel; and a key with a trig held (0.15.0) | levels within 0.6%, zero crossings within one; the held trig's key silent on both |
| Locks on an LFO's list knobs, on two steps: the pattern's lock slots (0.15.0) | 31 lines, 0 differ |
| STEP RECORDING's chord editing on a track (a key held, then the arrows, ENTER/YES and EXIT/NO; a TRIG key held), and EXIT/NO on a held trig with the small keyboard there: the pattern's memory and the screens against the emulated unit (0.14.0) | the same notes and chord list; the small keyboard's window the same size and lines in every screen looked at |
| A MIDI track's step with nine notes, entered on a held trig, edited, page-copied, rotated and played; eight keys in LIVE RECORDING and played back: the pattern's note list and MIDI out against the emulated unit (0.14.0) | the same |
| A MIDI track's note lengths 0, 2, 6 and 14 clocks, on two tracks: MIDI out with the clock's ticks against the emulated unit (0.14.0) | the same messages in the same order between the same ticks (the tick itself a message late, see above) |
| An LFO on the MIDI page: the pitch bend, program change and controller messages against the emulated unit's MIDI out, the sequencer running (0.13.0) | the same messages at rest; while a knob is being turned a message can come a clock apart (11 of 330) |
| A DigiPRO waveform's dump against the OS's own receiver and sender: taken or refused, the place, the words, the name, the dump made again (0.12.0) | 1,200 dumps, 0 differ |
| DDRW's and DENS's whole tracks with user waveforms of any words in half of the Digibank's places, against the firmware (0.12.0) | 150,000 blocks, 0 differ; a planted mistake caught |
| A song's and a GLOBAL slot's dump against the OS's own senders, byte for byte; the OS's receivers given the plug-in's dumps; the order of Export All against the OS's SYSEX SEND (0.11.0) | 1,800 dumps, 0 differ; a planted mistake caught |
| Pattern dump, receive and clear | 300 patterns |

The other DSP cores, the six-track mix and the main-CPU host model are Mono
Super's files (the track and the mix changed only to take the new machines),
whose own checks (kernel level, LFOs, slew, swing, slide) were not run again.

The interpolator's table as the plug-in builds it at start-up was compared
with the firmware's word by word: all 320 the same.

About the new machines, not verified:

- **DDRW's WID above a knob's 127.** With such a word, which the unit's main
  CPU never sends, the firmware reads past its tables; the plug-in holds the
  last entry. Found in the lab with words set at random.

- **The pitch a kernel's first track follows.** A SID or WAVE on track 1
  follows track 6's pitch and on track 4 track 3's, which the main CPU fetches
  from the other DSP and sends on. That is modelled a block late; the OS's own
  timing of it was read, not traced. On tracks 2, 3, 5 and 6 the pitch comes
  from the same DSP and was checked with it.
- **BBOX with the pitch modulated far down** reads the DSP's memory outside
  its table; the emulator returns zero there (the sample stands still) and so
  does the plug-in. A unit may do otherwise.
- **The Digibank** is what the unit's flash image holds and what the OS's
  loader sends to the DSPs; it was not compared with a unit's sound.
- The machines' level against the others on a real unit, and anything about
  the analog side.

**The front end against the whole unit.** The OS ran in an emulator of the
complete unit; the same key presses, knob turns and MIDI went to it and to the
plug-in, and what both left was compared: the unit's memory (kit, kit memory,
patterns, songs, GLOBAL slots), the player's state, the LEDs, and MIDI out.
The LCD was compared by eye.

**The list knobs' pictures (0.4.1).** The emulated unit's LCD was captured
with each entry of an LFO's MULT (7) and TRIG (5), SID's WAVE (5), MOD (4),
MSRC and PWRS (2) and DPRO WAVE's SYNC (3) and WPRS (2): all 32 discs are the
unit's to the pixel now (before, MULT always showed one picture and the
others showed patterns of the plug-in's own). The dials' circles had three
rows short on either side; they and the dials' end marks are the unit's now.
A dial's pointer is still the plug-in's (a dot where the unit draws a slightly
larger one). The banks of DPRO WAVE, DDRW and DENS (32 and 64 entries) show
a list's sheet, where the unit draws a picture of its own that was not
copied.

**List knobs (0.4.2).** On the emulated unit an LFO's list knob was turned a
click at a time, up and down, past both ends, on LFO1 to 3 and another track,
and as a lock on a held trig, with the kit's and the pattern's bytes read
after each click. It goes as SYN's lists do: the first click leaves the knob
on the middle of its entry (that is the kit's byte), every fourth click moves
it an entry. The clicks short of an entry are the knob's: they are dropped
when it rests about half a second, when a page key, a TRACK key or TEMPO is
pressed, and when a trig is pressed while recording (each hold of a trig for
locks starts from none); a trig played, FUNCTION, REC, STOP, YES, NO, the
arrows, BANK GROUP, another knob and the KIT menu keep them. 200 readings in
four sweeps, the same (now key scripts `lc1` to `lc4`), and 44 single cases,
the same but three that rest 0.483 s (below).
The unit drops the clicks after 0.464 to 0.494 s of rest, by the phase of its
own timer; here after 0.48 s, so a rest of 0.47 to 0.49 s may go either way.
SID's and the DigiPRO machines' lists keep or drop their clicks by the same
rule now; before, they kept them for ever. An LFO list's lock is stored on its
entry's middle, as the unit's knob leaves it; before, on the entry's start.

**The windows redrawn (0.17.0).** The 1-bit LCD is 0.16.0's: the 79 key
scripts print the same screens. What the editor paints was looked at, not
compared: 52 windows and states of them under the KIT key, and the seven
FUNCTION windows and TEMPO, each as a picture before and after. The
editor's test reads the list for the KIT menu and TRIG (entries, the
cursor's, the switches) and fails with either left out. Not looked at in a
host. A window's small texts are now set as whole words everywhere, so the
FUNCTION windows' texts stand a little closer than before.

**The screen in colour (0.4.0).** The 1-bit LCD the plug-in draws is the same
as 0.3.0's: the 39 key scripts were run with an LCD snapshot after every key,
turn and checkpoint (1,800 screens) on 0.3.0 and on 0.4.0, and the only
differences are the version number in the GLOBAL window. For 0.4.1 the same
comparison, with the menus', ASSIGN's and EDIT SONG's changes taken out,
gave the same 1,800 screens: those changes are the editor's alone. What the editor
paints from it was looked at, not compared: all 39 scripts were run through
the editor on a sanitizer build with a picture at each checkpoint (446,
129 of them different), none with an error. The precise values are Mono
Track's texts (the same functions); a value with none, a list's entry, or a
MIDI track's value shows none.

| Area | Result |
|---|---|
| Start state, GRID, LIVE and STEP RECORDING of the tracks | same memory |
| Copy, clear, paste and undo: note, page, machine, melody, track, pattern, SUPER COPY | same memory |
| KIT: load, save, name, undo; MULTI TRIG, TRIG TRACK, ASSIGN, EDIT KIT | same memory |
| EDIT KIT (0.20.4), FUNCTION + ENTER/YES across all 22 machines, including changes to and from FX, and reselecting with and without FUNCTION | All 31 comparisons of the kit from LEVEL onwards matched emulated OS 1.32B byte for byte. The editor test covers Shift+Return and Shift+keypad Enter. This checks kit settings. The audio limits during machine changes are described below. |
| ASSIGN's joystick tabs: the rows, MIRR splitting and joining the tabs, the tab kept from track to track; MIRR, HPF and LPF turned a click at a time (four clicks to switch) | same memory (0.10.0) |
| GND GND in EDIT KIT: its place in the list, what assigning it and leaving it writes, its knobs | same memory (0.10.0) |
| TRACK PAGE COPY, CLEAR and PASTE of a MIDI track; a page from a track onto a MIDI track and back; the note a new trig gets in each mode | same memory (0.10.0) |
| ARPEGGIATOR, TRANSPOSE, SWING, SLIDE, MUTE, MULTI ENV, SCALE SETUP | same memory |
| EDIT KIT with SID and the DigiPRO machines, its cursor from track to track, what an assign writes | same memory |
| The knobs that are lists (four clicks an entry, the value its middle): lists of 2, 4, 5, 33 and 64 | same memory |
| GLOBAL slots and their settings | same, but for the two CONTROL IN defaults |
| Song editing; song playback with repeats, mutes, tempo, END | same memory and the same row, pattern and state at each sample |
| LOOP, JUMP, HALT, a row asked for while playing, pattern mode during a song | same |
| Song row and song copy, clear, paste, undo | same memory and messages |
| Pattern chains | same |
| SEQ START and SEQ TRNSP, with and without TIMING | same steps, transposes and held keys |
| MULTI MAP, at once and timed | same |
| MIDI out: TRIG keys, knob controllers, start, continue, stop | same messages |
| MIDI tracks: grid editing, locks, playback, slide, transposes, swing, one arpeggiator case | same memory and messages |
| An arpeggiator's notes to MIDI out while the sequencer runs: a chord and single keys, and the sequencer's notes fed to it with a key played over them; each in POLY and not | same messages, window by window (0.10.1) |
| A key held over a playing sequence: the sequencer's notes stop, the note it held is let go | same messages (0.10.1; with the release NRPN and the order at STOP since 0.10.2) |
| A step's pitch, trigs and release alone as NRPNs out; an arpeggiator with a trig switch off; the note-offs before the stop message | same messages (0.10.2) |
| UP and DOWN on a held trig: at once, after the first press, after 0.8 s held, after a knob, from white and black keys | same memory (0.10.2) |
| A knob the machine does not use (GND SIN's SYN) locked on a held trig, turned again, played | same memory (0.10.2) |

"Same" leaves out the stale bytes listed above, samples taken exactly on a
step's boundary, and LED flashes, whose phase could not be compared.

Not compared with the unit, written from the manual or from a reading of the
OS alone:

- (The trigs, release and pitch NRPNs in and controller 120 were compared
  by their sound in 0.15.0, a parameter's NRPN and controller by the kit's
  memory: see the table.)
- STEP RECORDING of a MIDI track's notes (the unit takes none from MIDI
  there, see above); the MIDI tracks' arpeggiators beyond one case (they run
  the tracks' arpeggiator code, which the OS's own was read to resemble).
- Following the host's position in SONG MODE.
- MULTI MAP's insert and delete of a range.
- A knob pressed with a trig held (0.10.0): the emulated unit's panel takes
  no knob press from the lab's scripts, so the click follows a reading of the
  OS's two handlers (press 0x21058a, release 0x21074a) and was not run
  against them.
- TRACK PAGE COPY of a MIDI track beyond its first page, and its swing and
  slide steps; a page crossing between a track and a MIDI track with locks
  on it was compared (they do not cross), with chords it was not.
- Timing to the sample: the comparisons sampled state every few thousand
  samples, so a difference of a MIDI clock would not always show.
- The audio of the complete emulated unit was compared with the plug-in's
  only for NEIBOR (below); the engine comparison above is against the DSP
  kernels.

**NEIBOR against the whole unit (0.2.1).** The lab's kernel harness runs one
DSP, so what one DSP sends the other was read from the code, and one thing
was read wrong: beside its three buses, the DSP of tracks 1-3 also sends
track 3's output, which the other takes as track 4's NEIBOR input. With a
BBOX on one track heard only through a THRU on another, on the emulated unit
and in the plug-in by the same key script: tracks 2, 3, 4, 5 and 6 hear the
track before them, track 1 hears track 3 (two blocks late, its own DSP's last
track), and nothing hears track 6, the same on both. The sound's start falls
on the same sample relative to the other pairs, and the two recordings differ
by 36 dB below the signal, as they do for a track alone (that emulator
resamples its output, so it gives no sample-exact reference). A path one
block early or late differs by 11 dB. Not compared: the FX machines' other
inputs (INP A/B, the buses) and RINGMOD's EXT on the whole unit.

**A machine's start (0.2.1).** Until 0.2.1 a machine started the moment it
was assigned and an effect was opened with it, which let the filter's
settling through as a short sound; the unit is silent then. Now the six
tracks start as the DSPs' memory is at power-on (no machine, the level word
zero, the AMP's first attack begun) and take a machine at a note. The engine
comparison above runs from that power-on state with nothing set by hand:
0 differ on eight seeds (280,000 blocks). On the whole emulated unit: an
effect assigned makes no sound on either; a note held while another machine
is assigned goes on as the old machine on both and the next note plays the
new one (peaks 365,020 and 365,022); the first note after an assign on a
track that had not played starts alike (the first samples -26, -156, -681,
-2311 on the unit, -26, -154, -674, -2292 here). With machine changes
during the run the engine comparison differs, for the reasons under
"Differences": what the old machine leaves in memory is not modelled.

**Import SysEx (0.3.0).** The unpacking, a kit's dump and a pattern's of
version 6 are Mono Super's, checked there against the OS's own sender and
receiver. New here: the conversion of a pattern of versions 2 to 5 was run
against the OS's own four converters in the 68k emulator on 96,000 patterns
(made-up ones: chord lists such as the unit made them, with faults, and one
in eight of any bytes): 0 differ. Of 25 mistakes planted in the port the
check caught 23; the other two change nothing that can be seen. One thing is
the plug-in's own: behind a version 3 pattern's last chord note the unit
leaves whatever its scratch list held, the plug-in writes "no note". A song's
and a GLOBAL slot's dump are their memory unpacked, which the plug-in keeps
as the unit does; the versions taken and the four settings a slot of version
2 lacks were read from the OS's receivers, not run against them. **No dump
from a physical unit was at hand**: every file imported so far was made by
the tests. Files of valid dumps holding random bytes were imported into a
build with the sanitizers and then played and browsed by random key presses,
176 files; the faults that turned up are fixed (see below).

Three older faults came to light with it and are fixed in 0.3.0: a kit's
MULTI TRIG TIMING was shown but not used after a kit was loaded or a project
opened (only after it was set in the window); in POLY an arpeggiator's note
above the last key wrote past a table; a pattern's request over MIDI was
answered without the MIDI tracks' steps.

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
  hashes taken when they matched the OS. The older patterns' conversion is
  hashed over 256 patterns (`tests/old_pattern.h`) against what the OS's own
  converters make of them.
- `tests/super_test.c` checks the six-track engine through the bundle:
  parameters, channels, routing, the note handler, kits, patterns and state,
  and Mono Extra's SysEx import (each kind of dump, the older patterns, a
  file, values out of range). It measures impulse timing through both DSPs
  and 6xMONO, and checks notes and automation across control boundaries and
  resets at 44.1, 48 and 96 kHz with different host buffers.
- `tests/panel_run.sh` runs the key scripts in `tests/panel/` on the front
  end (`tests/panel_script.c`) and compares what each prints with the file
  beside it. They are the scripts that were compared with the emulated unit;
  the expected output is the plug-in's own from then, so this guards against
  a change and does not prove the unit again. Scripts named `own_` were never
  compared with the unit. They start where the unit's EMPTY RESET leaves it
  (120.5 BPM, LEVEL 90), not at the plug-in's own start.
- `tests/keys_test.c` checks the keyboard map, `tests/font_test.c` the LCD's
  fonts and drawing, `tests/panel_test.m` the panel view with real AppKit
  events and its menu (the sizes, the default size, precise values hidden and
  shown, a SysEx file, the kit memory by number), that the screen is listed
  and painted, the level meters (a note on track 1 moves only its meter,
  which falls back in silence; full scale lights its clip lamps, a click puts
  them out), Option's finer turns and the double click's default, what
  the TRIG keys show in each place (and that it is drawn), and the pin (a
  drag, `[` under it, Option, a right-click, Esc, a held trig's locks, a
  state saved and loaded under it), how far a drag or a scroll turns a
  list, a switch and ASSIGN's knobs, and that a drag and a trackpad's glide
  stop turning when the held trig changes under them. For the lock display
  in 0.21.1 it checks the parameter names, dots and arcs on the LCD, the
  change between held and playing locks, synth and MIDI slides, and the
  LFO readouts when PAGE and MULT are locked. It compares both rows of
  DATA ENTRY knobs pixel by pixel to check that locks leave them unchanged.
  In 0.22.0 it checks the routing strip, hover, shared targets, zero depth,
  pitch and MIDI jumps, track changes, pin previews and the priority of
  held steps over playing locks. These offscreen AppKit tests have not
  been repeated in Bitwig. The firmware audio comparison matched for
  240,000 blocks with fixed machines and 12,000 blocks with 183 changes
  to GND GND.
  In 0.23.0 the panel test checks the three colored dots over successive
  frames with a lock, CLAP modulation and three LFOs on BASE. It checks
  both limits, page changes, the return to the kit and the unchanged DATA
  ENTRY knobs. It also checks a fractional host offset on DEST and compares
  a MIDI dial with outgoing pitch bend. Core tests cover clipping after each addition, gates,
  cancellation and LFO-to-LFO modulation. The same firmware comparisons
  matched again. The new arcs have not been tested in Bitwig.
- `tests/clap_test.c` and `tests/gui_test.m` are Mono Track's and check a
  single track and its old editor, which the bundle keeps only for them,
  behind a factory of their own (`works.reconstruction.monoextra.tracks`)
  that no host asks for.

## License

GPL-3.0-only. The CLAP headers in `vendor/clap` are under their own MIT
license. Elektron and Monomachine are trademarks of Elektron Music Machines;
this project is not affiliated with them.
