# Mono Super

Six tracks of the Elektron Monomachine in one CLAP instrument for Bitwig
(macOS, universal binary), mixed as the unit's two DSPs mix them. Each track
is a machine with everything the unit puts after it: EQ, filter with key
tracking and its envelope, DIST, the AMP envelope, SRR, the tempo-synced delay,
LEVEL, and the three LFOs, with 128 patterns of up to 64 steps.

The DSP is a fixed-point C port of Monomachine OS 1.32B, written from its
DSP56300 kernels and machines. The LFOs, knob smoothing and sequencer are a
port of its main-CPU code. Both were checked against that code running in
emulators. No firmware code is in this repository. Its tables are generated
from formulas at start-up, except the oscillators' band-limited impulse (515
words, used by SWAVE and RINGMOD), which no formula reproduces and which is
copied from the firmware (the same table Mono Ringmod, Mono SWAVE and Mono
Track ship).

The code began as [Mono Track](https://github.com/nerazin/mono-track-clap)
0.25.0, where each track is a plug-in of its own and the six-track one is
called Mono Track SUPER. Mono Super goes on from there towards the whole
instrument; Mono Track keeps its SUPER as it is. A track's editor, patterns,
data pages and values are described in Mono Track's README and are the same
here.

## Controls

- **Tracks 1-3 and 4-6 are two groups**, as the unit has two DSPs of three tracks.
- **MACHINE** (per track): GND SIN, GND NOIS, SWAVE SAW, SWAVE PULS, SWAVE ENS, FM+ STAT, FM+ PAR, FM+ DYN, VO-6, and
  the FX machines THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER and FLANGER. A new machine is assigned as the unit
  assigns one from its list: the SYN knobs take the machine's defaults, and AMP, FILT, EFX and the three LFOs go
  back to theirs; LEVEL, KIT ASSIGN and the patterns stay. The track keeps running: its filter, envelope, SRR and
  delay go on, and only the machine starts anew. In the editor the machine's name at the top left is a button: a
  click lists the machines, a click on one takes it, Up, Down and Return work as in the LFOs' lists, and a click
  elsewhere or Esc closes it.
- **OUT AB, OUT CD, OUT EF** (per track): the buses the track is added to. They are the plug-in's three stereo
  outputs, A/B the main one. Every sum goes through the unit's 24-bit limiter.
- **INPUT** (per track, read by an FX machine):
  - **NEIBOR**: the track before. Tracks 1 and 4 are the first of their group and have none: they get the third
    track of their own group, two or three blocks late.
  - **INP A, INP B, INP A+B**: the plug-in's audio input.
  - **BUS AB, BUS CD, BUS EF**: that bus as it stands when the track runs. On tracks 1-3 that is the earlier tracks
    of the group; on 4-6 it is all of tracks 1-3 and the earlier ones of 4-6. A track that also goes out to the
    bus it reads replaces it: an insert.
- **ROUTING**: NORMAL; AB=MIX, all three buses summed on A/B; 6xMONO, track n alone on output n, A to F.
- **Notes** reach the track of their MIDI channel, 1 to 6. A note-on from outside ends the notes the track's own
  sequencer still holds, as on the unit. A track keeps the keys held in the order pressed, as the unit does: the
  newest sounds, and when it is let go the one under it sounds on, at its pitch, **with no new trig**.
- **PORTAMENTO** (per track; the unit's KIT > TRIG): **ALWAYS**, every note glides by the AMP page's PORT;
  **ONLY LEGATO**, a note played alone does not glide and a note played over a held one does. The unit does this
  by sending PORT as 0 from a note played alone until its next knob slew (9 ms at most) and letting it come back
  from there, a quarter of the way each slew: PORT is back at nine tenths after about 50 ms, so a note played over
  another sooner than that glides faster than the knob says.
- **LEGATO AMP, LEGATO FILT, LEGATO LFO** (per track, ON unless set; the unit's LEGATO TRIG MODES): whether a note
  played over a held one trigs the AMP envelope, the filter envelope and the LFOs. A note played alone trigs all
  three. They act on notes from outside and on the sequencer's alike (a sequencer's note over a key held from
  outside is such a note).
- **TRIG POS** (per track: OFF, 1 to 6): the track's notes, from outside and from its sequencer, also play the
  track named, and on along the chain if that track has a TRIG POS too. A track that names itself names none.
- **MULTI TRIG CH** (OFF, 1 to 16; 7 unless set, as the unit): notes on it play several tracks at once, by
  **MULTI MODE**:
  - **ALL TRK**: all six. These notes also run **MULTI ENV**, one more envelope over the level of all six tracks:
    **MULTI ENV ATK, DEC, SUS, REL**. A note on the channel starts its attack, the last one let go its release;
    REL 127 holds. It is fully open until the first such note, and notes on other channels leave it alone.
  - **SPLIT KEY**: keys below **SPLIT KEY** play the tracks before **SPLIT TRACK**, the others that track and
    those after it. MULTI ENV does not move.
- **PATTERN BANK, PATTERN NUMBER, PATTERN CHANGE**: the pattern all six tracks play, A01 to H16: the unit has one
  pattern for its six tracks, with one length, one speed and one playhead. A change waits for the pattern's end;
  with CHANGE at NOW it happens at once. BANK and NUMBER can be modulated.
  - Each track's own `n PATTERN BANK`, `n PATTERN NUMBER` and `n PATTERN CHANGE` are then the same three by
    another name: moving one, in the host or in a track's editor (its pattern grid), moves SUPER's and the other
    tracks'.
  - A pattern's length and speed (the editor's SCALE row) are the same on all six: changing them on one track
    changes them on the others. Until one is changed they are track 1's.
- **PATTERNS**: **ALL TRACKS**, as above; **PER TRACK**, each track plays the pattern its own parameters name, with
  its own length and speed, and SUPER's three do nothing. A project saved by 0.5.0 or earlier opens at PER TRACK,
  as it played.
- **TRANSPOSE** (the unit's TRANSPOSE window). These are settings of the pattern, as on the unit: the parameters
  show those of the pattern playing and change with it, and moving one changes that pattern.
  - **PATTERN TRANSPOSE** (-64 to +63 semitones): moves the notes of every track.
  - **n TRANSPOSE**: moves track n's notes.
  - **n SCALE**: `---`, the sum of both; **FIX**, only the track's own (for a track of drums, which a transposed
    pattern should leave alone); **MAJ** and **MIN**, the sum, and a note that then lies off the major or minor
    scale of **n KEY** plays a semitone lower.
  - They move the notes a track plays, from the sequencer and from outside alike, and a step's pitch that comes
    with no trig; a note moved out of the MIDI range is not played. TRIG POS passes a note on as it came, and each track it reaches transposes it its own way.
  - A change waits until the track has no key held, so a held note is let go as the note it began as.
- **SWING** (50% to 80%; the pattern's, as TRANSPOSE's settings are): the steps in a track's swing track run
  later by that much of the way to the next step: at 80%, 0.6 of a step. The swing track of every track is the
  unit's cleared one, every second step from step 2, until the editor can set it.
- **Slide** (the unit's slide track): a parameter locked on a step of a track's slide track moves from there to
  the value it is next locked to, a step each MIDI clock, and arrives when that step does. What moves is the knob's
  target, which the sound follows as it follows a knob. The slide tracks are stored with each pattern, but
  nothing can set one yet: a slide track comes only from a saved state until the editor has it.
- **The arpeggiators**, one a track, their settings the pattern's (the parameters show the pattern playing's):
  - **n ARP MODE**: OFF; **KEY**, the keys held, a key let go leaves the cycle, the last one stops it; **SID**, a
    chord goes on playing after its keys are let go, until a new key (one key alone does not arpeggiate); **ADD**,
    keys add to the cycle until all are let go.
  - **n ARP SPD** (1 to 96): MIDI clocks a step; 6 is a 16th.
  - **n ARP PLAY**: TRUE (the order played), UP, DOWN, CYCLE (up and down), RND.
  - **n ARP RNGE** (1 to 9 octaves) and **n ARP OJMP** (how many steps before the chord's end the octave moves on).
  - **n ARP TRIG AMP, FILT, LFO**: whether each note trigs them. With all three on a note is a note-off and a
    note-on; with one off the pitch moves and the trigs that are on are set. A cycle's first note trigs all.
  - **n ARP LEN** (1 to 16): the length of the rhythm and offset track. The track itself (which steps rest, and each
    step's offset in semitones) is stored with the pattern but cannot be edited yet: every step plays, none is moved.
  - A pattern change silences a cycle that is playing: the new pattern's arpeggiator is taken at the next note,
    and the old one rests until then. So does the unit.
  - The sequencer's notes go into the arpeggiator as keys do. Its notes are transposed as any (TRANSPOSE).
  - Its clock is the host's while that plays, and runs on at the host's tempo while it is stopped, as the unit's
    does.
- **The joystick** (the unit's KIT > ASSIGN, tabs JOY R/L and JOY U/D). From MIDI the stick is the pitch bend
  (right and left), controller 1, the mod wheel (up), and controller 2, breath (down). Each of the four
  directions has two rows, **n JOY R 1 PAGE, DEST, ADD** and so on: the page and the parameter it moves (DEST 1 to 8,
  the knob's place on the page; on PTCH the range, as BEND) and by how much at the stick's end.
  - **n JOY MIRR R/L, U/D**: on, the second direction of the pair (left, down) takes the first one's rows with ADD
    the other way; off, it has its own.
  - As a new kit has them: right and left bend the pitch a whole tone each way (MIRR on); up closes the filter's
    WDTH, down raises its BASE.
  - A track's **BEND** is JOY R's first DEST by another name.
  - On a track's own channel the stick moves that track; on MULTI TRIG's channel all six; on AUTO TRACK's the track
    shown; in POLY the poly track's channel moves every voice.
- **MUTE** (per track): the unit's mute. MIDI controller 3 on a track's channel sets it, as on the unit (0 opens
  the track, any other value mutes it). A muted track's sequencer plays no step and sets no lock, and MULTI TRIG
  passes it by. Muting ends the notes its sequencer holds; if it holds none, the AMP envelope is released, a key
  held from outside too. Notes on the track's own channel still play it. TRIG POS does not pass the sequencer's
  notes on to a muted track.
- **POLY**: the track shown plays with six voices, which take the six tracks' places on the two DSPs (the first
  note the sixth). The other tracks and their sequencers stand still, and notes on their channels play nothing.
  The poly track is the one shown: showing another moves it. Turning it on or off ends every held note.
- **AUTO TRACK CH** (OFF, 1 to 16): the unit's auto track channel. Notes on it play the track shown (the lit TRACK
  button); a note's release goes to the track that got the note. It is 1 unless set, where the unit has 9, because
  a host sends channel 1 unless told otherwise. With it at 1, track 1 is played by channel only while it is the one
  shown; set it to 9 or OFF to play track 1 on channel 1 at all times, as on the unit. (The unit asks for a track's
  own channel first, so there the two never meet.)
- **TRACK 1 to 6**, in the editor: the track the window shows, the lit one. It is the EDIT TRACK parameter in the
  host.
- **TRIGS / SLD SWG**, in the editor, left of the page's CPY: what the lanes over the pads are. At TRIGS they are the
  AMP, FILT and LFO trigs, as in Mono Track. At SLD SWG the first is the track's **slide track** and the second its
  **swing track**: a click on a cell puts the step in or takes it out (an undo step).
- **The pattern grid's CPY and PST** take the whole pattern at PATTERNS = ALL TRACKS: all six tracks' steps and
  locks, their swing and slide tracks and arpeggiators, TRANSPOSE's settings, the swing amount and the pattern's
  kit, as the unit's PATTERN COPY does. At PER TRACK they take the track shown's alone, as in Mono Track.

A track's parameters carry its number in the host: `3 AMP ATK`, in `TRACK 3/AMP`.

### The kit memory, patterns and SysEx

The parameters are the kit being played, as the unit's current kit is. Beside them the plug-in keeps the unit's
memory of 128 kits, each in the unit's own 698 bytes, so a kit dumped from a Monomachine goes in and comes out
byte for byte. A pattern dumped from the unit becomes the six tracks' pattern of its number.

- **In the editor**, the size sign's menu (bottom left):
  - **Import SysEx…** reads a `.syx` file. Every kit dump in it goes to its place in the memory, every pattern
    dump into the six tracks' pattern of its number. A file with one kit loads that kit too: it becomes the kit
    being played. With several, the kit being played is loaded again if its place was among them.
  - **Export Kit as SysEx…** saves the kit being played at its place in the memory and writes its dump to a file.
  - **Export Pattern as SysEx…** writes the dump of the pattern the editor shows.
  - **Load Kit…** and **Save Kit As…** ask for a number, 1 to 128: a kit of the memory becomes the one being
    played (nothing happens if nothing was put there), or the kit being played is saved there.
- **From MIDI** (where the host passes SysEx to a plug-in; the answers go out on the plug-in's MIDI Out), the
  unit's own messages: a kit's dump (ID `52`) goes into the memory at its number and is not played until loaded,
  as on the unit; **load kit** (`58`) puts a kit of the memory into the parameters; **save kit** (`59`) puts the
  parameters into the memory; a **kit request** (`53`) is answered with the dump of the memory's kit (a new kit
  where nothing was put). A **pattern's dump** (`67`) is taken at its number, a **pattern request** (`68`) is
  answered with the pattern as it is now, and **load pattern** (`57`) sets PATTERN BANK and NUMBER.
- **What a pattern's dump holds**: for each track its AMP, FILT and LFO trigs, NOTE OFF and trigless steps, pitches,
  chord notes, the parameter locks of its seven pages, its swing track, its slide track and its arpeggiator with
  the rhythm track; for the pattern its length and speed, TRANSPOSE's settings, the swing amount and its kit. So a
  dump is also the way to set the swing, slide and rhythm tracks, which the editor cannot edit yet. The MIDI
  tracks' part has no place here; it is kept as it came and goes back out with the pattern.
- **A pattern's kit.** On the unit every pattern names a kit, which is loaded when the pattern begins. Here a
  pattern names a kit only if its dump was received: when such a pattern begins, and its kit is in the memory and
  is not the one being played, that kit is loaded. As on the unit, what was changed in the kit being played and
  not saved is gone then. Patterns made in the plug-in name no kit and leave the kit alone. In a dump such a
  pattern names the kit being played (the unit's pattern always names one), and names it from then on if that
  dump is taken again.
- **What a kit holds**: each track's machine, its seven data pages, level, key tracking, outputs and input, all of
  KIT ASSIGN (the joystick's rows with MIRR, VEL, KEY), PORTAMENTO and the LEGATO trigs, TRIG POS, MULTI MODE with
  the split, and MULTI ENV. What Mono Super has no parameter for (the kit's name, the MIDI tracks' page, TIMING)
  stays as it came and goes back out with the kit: saving writes only what a parameter says otherwise.
- **A track whose machine is not built here** (GND GND, SID 6581, the four DigiPRO ones) loads empty: GND SIN at
  level 0, with the kit's other pages. Saved untouched, it goes out as the machine it was; with its level raised,
  it is the GND SIN that plays.
- The channels, ROUTING, POLY, the mutes and everything of the patterns are not the kit's, on the unit or here.

### VO-6

The unit's voice machine: a pulse and noise through four formants, with a consonant in front of the vowel at each
trig. Its SYN knobs:

- **VOC1, VOC2**: the first and second formant, which between them make the vowel.
- **V-SW**: ON from 64 up, the vowel sounds after the consonant; OFF, it is cut short, for words that end on a
  consonant. With no consonant the vowel sounds either way.
- **VOIC**: from a voice (the pulse) to a whisper (noise).
- **CONS**: the consonant, one of `-` (none), B, D, F, G, H, J, K, L, M, N, P, R, RR, S, SJ, T, TJ, TH, V, Z. The
  knob's value is shown as its name, and a name can be typed.
- **CLEN, CVOL**: the consonant's length and volume, for those that have them.
- **TUNE**.

A trig starts the consonant; while it sounds, the formants and the pitch stay where the last vowel left them. The
machine follows the track's AMP envelope: once that has fallen away, the vowel does too.

## How it behaves

- The plug-in runs the unit's 16-sample blocks at 44.1 kHz. At other rates it resamples; the latency it reports is
  exact.
- What an FX machine makes of the plug-in's input comes out one block (16 samples at 44.1 kHz) late; at other rates
  the input is not aligned to the sample.
- Knobs move as the main CPU sends them: every third block, with its slew.
- The state holds every track's parameters and patterns, and the kit memory. States saved by any pushed version
  load and sound as saved; one from before 0.12.0 loads with no kit in the memory, one from before 0.13.0 with no
  pattern naming a kit.

## Differences from the hardware

- **A new machine starts at once.** The unit starts it, and takes the new knob values, at the track's next
  note-on: its DSP looks at the machine only when a note trigs. Here the trig goes out by itself at the next
  frame (48 samples), so an effect needs no note.
- **An effect is held open.** At an assign the unit puts AMP's DEC and REL at 64 for every machine, and an effect
  sounds only while its envelope is trigged. Here an effect gets DEC and REL 127 and an open envelope.
- **After a machine change the first moments can differ from the unit** (see Accuracy).
- **A loaded kit's values move at once**, through the knobs' slew (about 50 ms). The unit holds each track's back
  until that track's next note, so there a sounding note ends with the old kit's values.
- **MULTI ENV is one for the six tracks.** In the unit's kit every track has its own four values, and the DSPs use
  track 1's (for tracks 1-3) and track 4's (for 4-6). A kit is loaded with track 1's, and a MULTI ENV moved here is
  saved to all six. A kit whose track 4 has other values plays tracks 4-6 with track 1's here.
- **A kit with MULTI MODE at SEQ START or SEQ TRNSP** plays as ALL TRK (those two are not built); it goes back out
  as it came unless MULTI MODE is moved. **A TRIG POS aimed at a MIDI track** loads as OFF.
- **SysEx so far is kits and patterns**: songs and the global settings are not read or written yet. A dump goes
  to its own number; the unit's choice of another place to receive at is not built.
- **Only patterns of dump version 6** (OS 1.3x) are taken. The unit also takes versions 2 to 5 and converts them;
  those conversions are not built.
- **A pattern's kit is loaded a moment after the pattern begins**, not on its first step: the kit memory is the
  main thread's, so the load waits for the host's next callback. (The unit, in turn, holds each track's new values
  back until its next note.) A kit loaded by hand does not become the playing pattern's kit; on the unit it does.
- **A pattern's dump has 62 lock slots for all six tracks**, as the unit's pattern has. Here each track can lock
  all 56 parameters; of more than 62 locked parameters in a pattern the last (by track, page, parameter) are left
  out of its dump. The dump's length and speed are track 1's (at PATTERNS = ALL TRACKS all six have the same).
- **A cleared pattern's swing track.** The unit's has every second step of the first 32 only (the rest comes with
  its page copy at a longer LEN); here all 64 steps have it. A received pattern has what its dump says.
- **The new parameters have no controls in the editor yet**: MULTI TRIG, MULTI ENV, TRIG POS, POLY, PORTAMENTO,
  the LEGATO trigs, the mutes, PATTERNS, TRANSPOSE and the joystick's rows are host parameters. The editor's
  pattern grid picks the pattern.
- **A row of JOY R or JOY U edited with its MIRR on and the stick off centre** leaves the direction across with the
  stick's value until the stick next crosses to that side, so the two rows cancel each other meanwhile. The unit
  does this (its setter hands the first direction's value to the second), and so does the plug-in.
- **TRANSPOSE at PER TRACK** is that of track 1's pattern for all six; SWING is each track's own pattern's.
- **The arpeggiators' rhythm tracks cannot be edited in the editor yet**: unless a pattern's dump brought one, an
  arpeggiator plays every step with no offset. (The swing and slide tracks have their lanes since 0.14.0.)
- **The unit's TRACK COPY, CLEAR TRACK, CLEAR PATTERN and SUPER COPY's choices** (melody, machine) are not built.
  The editor copies and pastes a step, a page and a pattern; pasting a pattern that has nothing clears one.
- **No arpeggiator in POLY**, and none for the MIDI tracks (there are none yet).
- **An arpeggiator's first note on track 1 or 4 opens MULTI ENV**, as on the unit: the OS writes its "first note"
  mark where the DSP of tracks 1-3 or 4-6 reads MULTI ENV's command.
- **With more than 32 keys in an arpeggiator** the unit writes into the next track's list; here the 33rd is not
  taken.
- **A slide on an LFO page** reaches the LFO up to 8 frames (9 ms) early: the unit hands an LFO page's knobs to its
  LFOs only at each knob slew, the plug-in at each frame.
- **Swing follows the host's clock to the sample**, as the unit's own clock does; the unit on an external MIDI
  clock rounds it to clocks.
- **The song's transposes** (a song row's, which the unit adds) are not built: there are no songs yet.
- **One pattern for all six is six sequencers given the same**, not the unit's one. They cannot drift: each runs
  the unit's clock routine from the same clock. But what the unit does to all tracks at once is still done to the
  track shown only: lengthening a pattern fills the new pages on that track, and the grid's CPY and PST copy that
  track's part of the pattern.
- **AUTO TRACK's note 127 can lose its note-off**, as on the unit: the OS keeps where that note came from in a byte
  that track 1's list of held keys also writes, so after a key played alone on track 1 (note 32 or higher) the
  note-off of a G9 held on the AUTO TRACK channel goes nowhere, until that note is played again. (With a note
  below 32 there the OS does something else, which is not ported: the note-off then arrives as usual.)
- **With a LEGATO trig off, two keys pressed in the same 48 samples can lose the first one's trig.** The unit
  writes a trig it does not give as "none", which takes back one still waiting for the next frame; so does the
  plug-in. A host that sends a chord's notes at one instant meets this more often than hands on a keyboard do.
- **POLY's switch empties every track's list of held keys.** The unit clears only their counts, which leaves a
  key held through the switch dead for one press.
- **From 0.4.0 a key let go no longer retrigs the key under it** (it did, as in Mono Track, up to 0.3.0). A
  project saved before sounds different where it relied on that.
- **MULTI TRIG's SEQ START and SEQ TRNSP, and MULTI MAP, are not built.** On the unit their notes start, restart
  and stop its sequencer, at a step and with a loop of their choosing. The plug-in's sequencers are placed by the
  host's transport and have no transport of their own to start. The DSP's part of them is in: the second pitch
  glide, to the transpose those modes send, at MULTI ENV's PORT speed. Nothing sends that transpose yet.
- **SID 6581 is not in it.** Its MIXED waveform reads a table of 4096 values sampled from a real chip, which no
  formula gives, and this repository copies no table from the firmware beyond the oscillators' impulse.
- Not built yet: songs, kits, the MIDI sequencer and sysex.
  The four DigiPRO machines (WAVE, BBOX, DDRW, DENS) are not planned.
- The step timing is the host's transport, not the unit's clock.
- The analog stages after the DACs are not modelled.

## Accuracy

| What | Checked against | Amount | Result |
|---|---|---|---|
| Three tracks on one DSP, any machines, with NEIBOR, the inputs, bus sums, inserts, AB=MIX and 6xMONO, from random block words | each of the firmware's two kernels in a DSP56300 emulator, with its own track loop and mix | 1.2 M blocks, 211 M words | 0 differ¹ |
| The second pitch glide (the sequencer's transpose, block word 34, at the speed of word 28), in the same three-track runs with both words at random | the same | 12 runs, 300,000 blocks | 0 differ¹ |
| MULTI ENV: its level and stage, and the three tracks under it, with its four knobs and commands at random | the same | 800,000 blocks, 142 M words | 0 differ¹ |
| The plug-in's own code: six tracks with random knobs, LFOs, notes on the tracks' and MULTI TRIG's channels, MULTI ENV, TRIG POS, bends, tempo, routing and input | both kernels, joined as below | 12 runs, 240,000 blocks, 23 M words | 0 differ¹ in 11 runs; 1 differs² |
| The same in POLY: one instrument's six voices on the six tracks | the same | 6 runs, 120,000 blocks, 11.5 M words | 0 differ¹ |
| The same handler with the tracks' own note-on and release running, tracks muted and opened through the OS's setter, TRANSPOSE's settings changing at random, steps' pitches sent alone, and the arpeggiators (their settings through the OS's setter, keys and the sequencer's notes into their lists, their clock at random): the messages, each arpeggiator's whole state and RND's words, the lists of held keys, the trig each track is left with, the mute states, what moves each track's notes | the main OS's handler, voice routines, mute setter and transpose routines | 16 runs, 240,000 events | 0 differ (a few events set aside: the unported case of AUTO TRACK's note 127 above) |
| Where a note goes: every note-on and release the handler hands to the tracks, in order, and its counts and marks, with notes from MIDI and from the sequencer, MULTI MODE, the split, TRIG POS and the track shown changing at random | the main OS's note handler, TRIG POS setter and MULTI TRIG routines in a 68020 emulator | 180,000 events, 277,000 note-ons and releases | 0 differ |
| A track's held keys and KIT > TRIG: what each note-on and release writes (trigs, pitch, velocity, KIT ASSIGN's KEY and VEL), the lists and PORTAMENTO's flag, on six tracks at random, notes 0 and 127 among them | the main OS's own note-on, release and setters in a 68020 emulator | 12 runs, 180,000 events | 0 differ |
| PORTAMENTO's flag through the frames: every word of the track's block, with locks on PORT and LFOs and KIT ASSIGN rows aimed at it | the main OS's frame code (its two lines that clear PORT, the undo, the adding, the slew) | 8 runs, 400,000 frames | 0 differ |
| KIT ASSIGN's twelve rows with the stick moving, rows of all six sources edited and MIRR switched: every word of the track's block | the main OS's stick routines, row and MIRR setters, and its frame code | 8 runs, 400,000 frames | 0 differ |
| Swing: when each track's step runs, with the amount, six swing masks, tempo, speed and length at random | the main OS's clock routine on its own timer | 30 runs of 70 steps on six tracks | 0 differ (to a clock's rounding) |
| Slide: what the lock routine sets up for each locked parameter of a step (the increment, the start, the clocks), with slide and swing tracks, amount, length and speed at random, and the clock routine's stepping of it | the main OS's lock routine, and the clock routine's slide loop run in place | 12 runs, 48,000 steps, 54,740 slides set up, 1.34 M clock steps | 0 differ |
| A kit's SysEx dump: random kit memory (runs, bytes of 0x80 and more, plain kits) packed, framed and summed, then unpacked | the main OS's own sender, and its receiver taking the plug-in's message | 12 runs, 4,800 kits each way | 0 differ |
| What a kit means: each track's machine, the 56 knobs, level, routing word (outputs, key tracking, input), KIT > TRIG, TRIG POS, MULTI MODE and the split, MULTI ENV, the KIT ASSIGN rows and MIRR, after a load; and again after parameters were moved at random, saved and dumped | the main OS loading the same kit (its kit load and each track's reload), then loading the plug-in's dump | 12 runs, 57,600 track loads each way | 0 differ |
| A pattern's SysEx dump in: random patterns (trigs, pitches, chords, locks with the MIDI page's among them, swing and slide tracks, arpeggiators, TRANSPOSE, length, speed, kit) written into the OS's pattern memory in the layout its lock, step, clock and note routines read, with random bytes in the MIDI tracks' part; taken, compared field by field, asked back, and given to the OS again | the main OS's own pattern sender and receiver | 12 runs, 1,800 patterns | 0 differ; the bytes asked back are the OS's |
| A pattern's dump out, from patterns set in the plug-in (some with more than 62 locked parameters), and a pattern never touched | the OS's receiver, its memory against the same pattern written over a pattern its own clear made, and its own lock slot routine finding every locked parameter's values | 12 runs, 1,800 patterns | 0 differ |
| A machine change on a running track | each kernel, with random changes | see below | partly |
| Each track alone, and the main CPU's parts (LFOs, slew, POLY's allocator, locks, the clock routine, pattern changes, page copy, recording, a step's notes, KIT ASSIGN's VEL and KEY) | the firmware and the main OS in emulators, as listed in Mono Track's README | as there | 0 differ |
| VO-6: the whole track from random block words, with trigs, every consonant, CLEN and V-SW moving, dense and sparse | the firmware in the emulator | 800,000 blocks, 25.6 M samples | 0 differ¹ |
| VO-6's tables as the formulas build them: the four formant gain curves and the level follower's logarithm | the firmware's tables | 6,528 entries | 0 differ |
| VO-6 as a single track of the plug-in's own code, with random knobs, LFOs, notes, bends, tempo | the firmware through the host model | 240,000 blocks, 7.7 M samples | 0 differ¹ |
| VO-6 among the six tracks, and two VO-6 tracks on one DSP | both kernels | 120,000 and 160,000 blocks | 0 differ¹ but one run of six, which met the delay's difference² on another track |
| Regression hashes (`tests/test_core.c`) | hashes from the firmware | every machine | pass |

¹ With the scratch words SRR reads after a knob drop set to 0 in the firmware too. In a group of three tracks those
words are partly another track's, so after an SRR knob drop the unit's one block of SRR output can differ.

² **A rare difference in the track delay.** One of the twelve runs differs from its block 1069 on. It was traced to
the delay of one track (the code Mono Delay and Mono Track share): the tempo fell while DTIM was long, the delay
line slowed down, and the first differing block is the first in which the line runs at less than half speed while
its speed is still gliding. The delay's time and speed themselves match. The cause is not found yet. A second run
(with VO-6 on another track) met it the same way. The same
happens with Mono Track 0.25.0's code on a run it had not had before (1 of 20 new runs), so about one run in
thirty of 20,000 blocks (7 minutes of sound with knobs, tempo and notes moving at random) meets it.

**A machine change** was run against the firmware with random changes on running tracks. The track around the
machine goes on bit for bit. The machine itself matches when its own start writes everything it then reads (as
between FM+ STAT and GND SIN, or between two effects into THRU). Two things do not match, and are not built:

- The unit's machines share one memory. What a new machine reads before writing it is what the old one left there;
  here it is zero, as after power-on. An oscillator can so start at another phase. About nine of ten random changes
  differ this way.
- While a mono machine plays, the unit's right channel stands still in part: its EQ, resonators and resamplers
  take the left channel's state (ported), but the two poles behind the clipper and the DC blocker keep running on
  memory that the three tracks of a DSP share. After a change from a mono machine to a stereo one the right
  channel can therefore differ from the unit until its DC blocker has settled: up to −17 dBFS was measured.

**Not verified:**

- **Not opened in a host.** Mono Track SUPER, the same code, was tried by hand in Bitwig; this bundle was not.
- **A dump from a real unit.** The dumps the kit and pattern code was checked with were made by the unit's own
  senders running in the emulator, from memory written at random; no file from a Monomachine was at hand.
- **What a pattern's bytes mean** rests on the checks made when each part was built (the lock and step routines,
  the clock routine, the note handler with TRANSPOSE and the arpeggiators): the pattern check writes the OS's
  memory the way those wrote it. That a pattern's kit is loaded when it begins is read from the OS (its pattern
  select and clock routine), and tested in the plug-in only.
- **Whether the host passes SysEx to the plug-in.** Not tried in Bitwig; the editor's menu reads and writes files
  for that reason. The two file panels themselves are not run by a test (what they call is).
- **The unit's MULTI ENV window.** Whether it writes one track's four values or all six tracks' is not traced;
  saving here writes all six.
- It has not been compared with a real Monomachine.
- **The link between the two DSPs.** It is read from the firmware, not run: the emulator has one DSP. As read,
  tracks 1-3 reach the outputs two blocks (32 samples) after tracks 4-6, and one block after in 6xMONO. How the
  unit times the two DSPs' parameters against each other is not known, so the real offset may be a block off.
- **MULTI ENV's timing against the notes.** Its command reaches the DSPs in the frame after the note, as the
  notes' own trigs do; which of the two the unit sends first within a frame was not traced.
- **POLY across the two DSPs** was run with the six voices on the tracks from the start. Turning POLY on or off
  while it sounds is a machine change on five tracks (above).
- **Which channels move the stick** is read from the OS (the bend's and the controllers' handlers), not run; AUTO
  TRACK's channel moving the track shown is the plug-in's, as for notes.
- **A pattern change with the arpeggiators on.** The settings are taken as the unit's pattern select has them
  taken (at the next note into the list, the cycle silent meanwhile); run against the OS with one pattern only.
- **The arpeggiators' clock against the sequencer's steps** within a MIDI clock is as the unit's clock routine
  orders them (steps first); not run against it.
- **KIT > TRIG in POLY.** As the OS is written, a voice takes PORTAMENTO and the LEGATO trigs of the track whose
  place it plays on, not the poly track's. Built so; whether the unit copies the settings at POLY's switch was not
  traced.
- **One pattern for all six** is tested in the plug-in only (the parameters, a track's own moved, the lengths,
  older states); the clock routine itself was checked on one track.
- **A muted track's sequencer.** That its steps and locks are skipped is read from the OS (two early returns)
  and tested in the plug-in, not run against the OS. The song's own mutes are not built.
- **RINGMOD's EXT** takes the plug-in's input one sample late; the firmware's offset comes from buffer positions the
  emulator does not fill as the unit does.
- What Mono Track's README lists as not verified for a single track holds here too.

## Build

```bash
./build_macos.sh
cp -R "build/Mono Super.clap" ~/Library/Audio/Plug-Ins/CLAP/
```

## Tests

```bash
tests/check.sh
```

runs all of them on the bundle in `build/` at once, each native, on Intel (Rosetta) and under AddressSanitizer and
UBSan, and `clap-trap` at 44.1, 48 and 96 kHz if it is installed. `gui_test` needs the window server.

- `tests/test_core.c` needs no firmware: tables (VO-6's too) and every machine's track against hashes taken from the firmware,
  the values' formulas measured on the machines, and MULTI ENV, the note handler and KIT > TRIG against hashes of
  their own, taken when they matched the firmware and the main OS; a kit's SysEx dump against the hash of the
  message the unit's own sender makes of the same memory, and a cleared pattern's against the unit's dump of a
  pattern it cleared.
- `tests/super_test.c` loads Mono Super from the bundle: its parameters, which track a note's channel and a
  parameter reach, the outputs, NEIBOR, the input, MACHINE and what an assign resets, MULTI TRIG's two modes,
  MULTI ENV, TRIG POS and its chain, a key let go under another, the LEGATO trigs, PORTAMENTO in both settings,
  one pattern for all six and PER TRACK, TRANSPOSE (the track's, the pattern's, FIX, MAJ, MIN, a change under a
  held key, each pattern its own, POLY), the joystick (the bend's range both ways, the controllers, a row aimed
  elsewhere, the channels), swing (a swung step's place at 80%, the next step's, 50%), slide (VOL rising between two locks, through a
  step that does not lock it, to the same end), the arpeggiators (KEY with UP, RNGE, the stop, SID, the trig
  switches, the rate, each pattern its own, a rhythm track from a state), the mutes (the envelope's release, MULTI TRIG, a muted track's
  pattern), POLY, a machine change while it sounds, its state (the older versions' too: 0.1.0's loads with MULTI
  TRIG off, as it played, 0.3.0's with PORTAMENTO ALWAYS and the LEGATO trigs on, 0.4.0's with no track muted,
  0.5.0's with each track's patterns its own, 0.6.0's with no transpose, 0.7.1's with the controllers moving
  nothing, 0.8.0's with no swing, 0.9.0's, 0.10.0's with no arpeggiator, 0.11.1's with no kit in the memory), the
  kit memory and SysEx (a kit in and out byte for byte, LOAD KIT into the parameters with the host told, a
  DigiPRO track empty and back out as it came, SAVE KIT writing only what moved, wrong checksums, lengths and
  versions refused, the memory in the state), a pattern's SysEx (a cleared pattern, one made by hand in and out
  byte for byte with its MIDI track's part, played with its lock, its settings in the parameters, its kit brought
  when it begins and not otherwise, other versions and checksums refused, the patterns' kits and images in the
  state, 0.12.0's state with none) and another sample rate.
- `tests/gui_test.m`'s part "super" also takes the kit being played from the editor as a dump, changes it and gives
  it back: it is played, as undo steps, and the editor is made anew only after the call. The same with the pattern
  playing, which the editor then shows. The lanes as the slide and swing tracks (a cell, the third lane, a name,
  what is drawn), the grid's CPY and PST with another track's trigs and the pattern's tracks, and a kit saved and
  loaded by number.
- `tests/clap_test.c` and `tests/gui_test.m` are Mono Track's: they check a single track and its editor. The
  bundle lists Mono Super alone; the tests reach the single tracks through a factory of their own
  (`works.reconstruction.monosuper.tracks`), which no host asks for.

## License

GPL-3.0-only. The CLAP headers in `vendor/clap` are under their own MIT
license. Elektron and Monomachine are trademarks of Elektron Music Machines;
this project is not affiliated with them.
