/* mono_track_super.h - Mono Track SUPER: six tracks on the unit's two DSP kernels.
 *
 * Part of mono_track_clap.c (included there). Each track is a whole Mono Track
 * (a Plugin: its parameters, sequencer, patterns, editor model), created here
 * and never given to the host. This file keeps the six, gives each a machine,
 * and runs their block words through the kernels of mono_six.h, which add what
 * lies between tracks: NEIBOR, the mix buses, AB=MIX and 6xMONO.
 *
 * Parameter ids: track t's parameter i is t x 256 + i; SUPER's own start at
 * 6 x 256. Notes go where the unit's note handler sends them (mono_six_host.h):
 * by MIDI channel 1-6, on the auto track channel to the track shown, on the
 * MULTI TRIG channel to all six or to a side of the keyboard, and on by TRIG
 * POS. POLY gives the six tracks to the voices of the track shown. The editor
 * is the one of the track EDIT TRACK names.
 * SPDX-License-Identifier: GPL-3.0-only */

enum { SU_TRACKS = 2 * MK_TRACKS, SU_STRIDE = 256, SU_OWN = SU_TRACKS * SU_STRIDE };
enum { SU_KITS = 128, SU_NO_KIT = 0xff, SU_SYSEX = 1 << 18, SU_SYSEX_OUT = MX_MESSAGE(MX_PATTERN_SIZE) };
enum { SU_MACHINE, SU_OUT_AB, SU_OUT_CD, SU_OUT_EF, SU_INPUT, SU_PER,   /* a track's */
       SU_ROUTING = SU_TRACKS * SU_PER, SU_EDIT, SU_AUTO,
       SU_MULTI_CH, SU_MULTI_MODE, SU_SPLIT_KEY, SU_SPLIT_TRACK, SU_MENV, SU_POLY = SU_MENV + 4, SU_TRIG_POS,
       SU_PORTA = SU_TRIG_POS + SU_TRACKS, SU_LEGATO = SU_PORTA + SU_TRACKS,   /* KIT > TRIG: PORTAMENTO, then LEGATO AMP, FILT, LFO, six of each */
       SU_MUTE = SU_LEGATO + 3 * SU_TRACKS,
       SU_PAT_BANK = SU_MUTE + SU_TRACKS, SU_PAT_NUMBER, SU_PAT_NOW, SU_PAT_LINK,
       SU_TR, SU_TR_TRACK = SU_TR + 1, SU_TR_SCALE = SU_TR_TRACK + SU_TRACKS, SU_TR_KEY = SU_TR_SCALE + SU_TRACKS,   /* TRANSPOSE: the pattern's, then six of each */
       SU_JOY = SU_TR_KEY + SU_TRACKS,   /* KIT ASSIGN's joystick, 26 a track: JOY R, L, U, D x two rows x PAGE, DEST, ADD, then MIRR R/L and U/D */
       SU_JOY_PER = 26, SU_JOY_MIRR = 24, SU_SWING = SU_JOY + SU_JOY_PER * SU_TRACKS,
       SU_ARP,   /* the arpeggiators, nine a track: MODE, SPD, PLAY, OJMP, RNGE, LEN, TRIG AMP, TRIG FILT, TRIG LFO */
       SU_ARP_PER = 9, SU_PARAMS = SU_ARP + SU_ARP_PER * SU_TRACKS };
enum { A_MODE, A_SPD, A_PLAY, A_OJMP, A_RNGE, A_LEN, A_TRIG };
/* A pattern's settings that are not a track's steps, one byte each: TRANSPOSE's nineteen in the parameters' order, then
 * the swing amount, then the arpeggiators' nine a track. A pattern's record in a state: the first twenty, the six tracks'
 * swing masks, their slide masks, the arpeggiators' settings, and their rhythm and offset tracks of 16 bytes. */
enum { SU_SCENE_V10 = SU_JOY - SU_TR + 1, SU_SCENE = SU_SCENE_V10 + SU_ARP_PER * SU_TRACKS,
       SU_RECORD_V9 = SU_SCENE_V10 + 8 * SU_TRACKS, SU_RECORD_V10 = SU_RECORD_V9 + 8 * SU_TRACKS,
       SU_RECORD = SU_RECORD_V10 + SU_ARP_PER * SU_TRACKS + 16 * SU_TRACKS };
static int su_scene_param(int i) { return i < SU_JOY - SU_TR ? SU_TR + i : i < SU_SCENE_V10 ? SU_SWING : SU_ARP + i - SU_SCENE_V10; }   /* a pattern's settings that are not a track's steps: one byte each, in the parameters' order */
enum { SU_PARAMS_V1 = SU_AUTO, SU_PARAMS_V2 = SU_MULTI_CH, SU_PARAMS_V3 = SU_PORTA, SU_PARAMS_V4 = SU_MUTE, SU_PARAMS_V5 = SU_PAT_BANK, SU_PARAMS_V6 = SU_TR, SU_PARAMS_V7 = SU_JOY, SU_PARAMS_V8 = SU_SWING, SU_PARAMS_V10 = SU_ARP };   /* Mono Track 0.24.0 had no AUTO TRACK CH; Mono Super 0.1.0 nothing after it; 0.2.0 no KIT > TRIG; 0.4.0 no mutes; 0.5.0 no pattern of its own */
static const char *const su_own[SU_JOY - SU_ROUTING] = {"ROUTING", "EDIT TRACK", "AUTO TRACK CH", "MULTI TRIG CH", "MULTI MODE", "SPLIT KEY",
   "SPLIT TRACK", "MULTI ENV ATK", "MULTI ENV DEC", "MULTI ENV SUS", "MULTI ENV REL", "POLY",
   "1 TRIG POS", "2 TRIG POS", "3 TRIG POS", "4 TRIG POS", "5 TRIG POS", "6 TRIG POS",
   "1 PORTAMENTO", "2 PORTAMENTO", "3 PORTAMENTO", "4 PORTAMENTO", "5 PORTAMENTO", "6 PORTAMENTO",
   "1 LEGATO AMP", "2 LEGATO AMP", "3 LEGATO AMP", "4 LEGATO AMP", "5 LEGATO AMP", "6 LEGATO AMP",
   "1 LEGATO FILT", "2 LEGATO FILT", "3 LEGATO FILT", "4 LEGATO FILT", "5 LEGATO FILT", "6 LEGATO FILT",
   "1 LEGATO LFO", "2 LEGATO LFO", "3 LEGATO LFO", "4 LEGATO LFO", "5 LEGATO LFO", "6 LEGATO LFO",
   "1 MUTE", "2 MUTE", "3 MUTE", "4 MUTE", "5 MUTE", "6 MUTE", "PATTERN BANK", "PATTERN NUMBER", "PATTERN CHANGE", "PATTERNS",
   "PATTERN TRANSPOSE", "1 TRANSPOSE", "2 TRANSPOSE", "3 TRANSPOSE", "4 TRANSPOSE", "5 TRANSPOSE", "6 TRANSPOSE",
   "1 SCALE", "2 SCALE", "3 SCALE", "4 SCALE", "5 SCALE", "6 SCALE", "1 KEY", "2 KEY", "3 KEY", "4 KEY", "5 KEY", "6 KEY"};
static const unsigned char su_own_hi[SU_JOY - SU_ROUTING] = {2, SU_TRACKS - 1, 16, 16, 3 /* Mono Extra: SEQ START and SEQ TRNSP too */, 127, SU_TRACKS - 1, 127, 127, 127, 127, 1, 6, 6, 6, 6, 6, 6,
   1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 7, 15, 1, 1,
   127, 127, 127, 127, 127, 127, 127, 3, 3, 3, 3, 3, 3, 11, 11, 11, 11, 11, 11};
static const unsigned char su_own_def[SU_JOY - SU_ROUTING] = {0, 0, 1, 7, 0, 60, 3, 0, 0, 127, 127, 0, 0, 0, 0, 0, 0, 0,   /* the unit's kit and channels, but AUTO TRACK CH */
   1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,   /* PORTAMENTO ALWAYS, every legato trig on */
   0, 0, 0, 0, 0, 0, 0, 0, 0, 1,   /* no mute; pattern A01, a change at the end, one pattern for all six */
   64, 64, 64, 64, 64, 64, 64, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};   /* no transpose (64 is 0), SCALE ---, KEY C */
/* A joystick parameter's place in its track's 26: 0-23 a row's PAGE, DEST or ADD (source x 6 + row x 3 + which), 24 and 25 MIRR. */
static int su_joy(int k) { return k >= SU_JOY && k < SU_SWING ? (k - SU_JOY) % SU_JOY_PER : -1; }
/* An arpeggiator parameter's place in its track's nine, A_MODE.., the three trig switches from A_TRIG. */
static int su_arp(int k) { return k >= SU_ARP ? (k - SU_ARP) % SU_ARP_PER : -1; }
/* Shown one more than kept: SPD (the clock's period), RNGE (octaves), LEN (steps). */
static bool su_plus1(int k) { return su_arp(k) == A_SPD || su_arp(k) == A_RNGE || su_arp(k) == A_LEN; }
static bool su_signed(int k) { return (k >= SU_TR && k < SU_TR_SCALE) || (su_joy(k) >= 0 && su_joy(k) < SU_JOY_MIRR && su_joy(k) % 3 == 2); }   /* a transpose, a row's ADD: 64 is 0 */
static bool su_number(int k) { return k == SU_SPLIT_KEY || (k >= SU_MENV && k < SU_MENV + 4) || su_signed(k) || k == SU_SWING || su_plus1(k) || su_arp(k) == A_OJMP; }
/* A new kit's joystick rows (0x251aa0): the bend a whole tone each way, up closes the filter's width, down opens its base. */
static const unsigned char su_joy_def[SU_JOY_PER] = {0, 1, 64 + 63, 0, 0, 64,  0, 1, 64 - 63, 0, 0, 64,  3, 1, 64 - 63, 0, 0, 64,  3, 0, 64 + 63, 0, 0, 64,  1, 0};
static const char *const su_input[7] = {"NEIBOR", "INP A", "INP B", "INP A+B", "BUS AB", "BUS CD", "BUS EF"};
static const char *const su_routing[3] = {"NORMAL", "AB=MIX", "6xMONO"};
static const char *const su_per[SU_PER] = {"MACHINE", "OUT AB", "OUT CD", "OUT EF", "INPUT"};
static const unsigned char su_first[SU_TRACKS] = {MT_SAW, MT_PULS, MT_ENS, MT_STAT, MT_PAR, MT_DYN};

/* Input conversion needs at most 40 host samples at 8 kHz, or 221 native
 * samples. Fewer than 16 blocks can be waiting at any supported rate. */
enum { SU_PIPE = 16, SU_TRANSFER = 2 * MT_FRAMES };
typedef struct {
   Voice *voice[SU_TRACKS];
   Plugin *owner[SU_TRACKS];
   VoiceInit init[SU_TRACKS];
   int32_t w[SU_TRACKS][MT_WORDS];
   bool frame_start;
} SuBlock;

typedef struct {
   clap_plugin_t plugin;
   const clap_host_t *host;
   Plugin *track[SU_TRACKS];
   struct Extra *extra;               /* Mono Extra: the unit's front end (mono_extra_unit.h) */
   uint8_t new_level;                 /* a new kit's tracks' LEVEL: the unit's 90; Mono Extra's own 127 (mx_new) */
   _Atomic uint64_t value[SU_PARAMS];
   _Atomic bool changed;              /* a machine or EDIT TRACK changed: the host rescans, the editor follows */
   _Atomic uint8_t told;              /* tracks whose MACHINE the editor set: the host is told as of a knob, begin, value, end */
   /* main thread */
   int shown;                         /* the track whose editor is open */
   bool gui, hidden;                  /* hidden: the host hid the editor and has not shown it since */
   void *parent;
   /* audio thread */
   bool active, direct;
   uint32_t latency;
   uint64_t captured, rendered;
   SuBlock pipe[SU_PIPE];
   uint32_t frame;                    /* Mono Extra: the sample of the block being made, for what goes out of MIDI */
   bool halt;                         /* Mono Extra: the song ended in this block: the sequencers run no further */
   int pos;
   MonoSix six;
   MonoSixHost cpu;                   /* where a note goes */
   int8_t pos_set[SU_TRACKS];         /* TRIG POS as the handler has it, to see a parameter move */
   int8_t trig_set[4][SU_TRACKS];     /* and PORTAMENTO and the three LEGATO TRIG MODES */
   bool mute_set[SU_TRACKS];          /* and the mutes */
   const M6Msg *msg;                  /* the handler's message being handed to a track, with what the track's list made of it */
   double pat_seen[3];                /* PATTERN BANK, NUMBER and CHANGE as last given to the tracks */
   uint8_t scale[2][UI_PATTERNS];     /* each pattern's length and speed as last given to them, 0xff not yet */
   _Atomic uint8_t pat_told;          /* which of the three a track's own moved: the host is told SUPER's new value */
   _Atomic bool stale;                /* the tracks' own were moved here: the host reads the values again */
   _Atomic uint32_t meter_peak[SU_TRACKS][2];   /* Mono Extra: each track's output since the editor last looked: its largest sample, */
   _Atomic uint64_t meter_sq[SU_TRACKS][2];     /* the sum of its samples' squares (each >> 8), */
   _Atomic uint64_t meter_n;                    /* over so many samples (mx_meters) */
   _Atomic bool pat_fresh;            /* a state was loaded: SUPER's pattern and track 1's lengths are the ones to give */
   _Atomic bool scale_fresh;          /* a pattern was received or pasted: its lengths as the tracks have them are the ones to keep */
   _Atomic bool scene_fresh;          /* and the playing pattern's settings the ones to show */
   bool linked;                       /* PATTERNS as it was at the last look */
   MtJoy joy[SU_TRACKS];              /* the joystick as each track has it (in POLY: each voice's place) */
   int8_t joy_set[SU_TRACKS][SU_JOY_PER];   /* the joystick's rows and MIRR as last looked at */
   _Atomic bool joy_fresh;            /* a state was loaded: they are the ones to go by */
   _Atomic int8_t scene[UI_PATTERNS][SU_SCENE];   /* each pattern's TRANSPOSE settings and swing amount, as the unit keeps them in the pattern */
   _Atomic uint64_t swing[UI_PATTERNS][SU_TRACKS];   /* and each track's swing mask, a bit a step */
   _Atomic uint64_t slide[UI_PATTERNS][SU_TRACKS];   /* and its slide mask */
   _Atomic int8_t rhythm[UI_PATTERNS][SU_TRACKS][16];   /* and its arpeggiator's rhythm and offset track: -1 a rest, else the offset + 64 */
   double arp_clock;                  /* the MIDI clock the arpeggiators last ran (playing), or the part of one gone by (stopped) */
   int scene_at;                      /* the pattern whose settings the parameters show, -1 none yet */
   double scene_seen[SU_SCENE];       /* and the parameters as last taken */
   bool poly;                         /* the six tracks are the voices of track poly_track */
   int poly_track;
   int32_t adc[MK_BUS], ext[2][MT_FRAMES], ext_last[2];   /* the input block being collected; RINGMOD's EXT, one sample behind */
   double out[3][2][MT_FRAMES];
   Resampler up, down[3];
   /* main thread: the unit's kit memory */
   uint8_t kit[SU_KITS][MX_KIT_SIZE]; /* the kits as the unit keeps them, byte for byte */
   uint8_t kit_has[SU_KITS];          /* the ones that were saved or received */
   uint8_t kit_now[MX_KIT_SIZE];      /* the image the parameters were last loaded from or saved to: what no parameter says stays in it */
   uint8_t kit_at;                    /* and its number */
   uint8_t *pat_raw[UI_PATTERNS];     /* a pattern's image as it was received: what there is no place for here (the MIDI tracks) goes back out with it */
   _Atomic uint8_t pat_kit[UI_PATTERNS];   /* each pattern's kit, as the unit's pattern names one; SU_NO_KIT: none, the kit stays */
   _Atomic int kit_wanted;            /* the kit of the pattern that began, for the main thread to load; -1 none */
   int pat_played;                    /* audio thread: the pattern as last looked at for its kit */
   /* the copied pattern's part that is not a track's (main thread; each track's own is in its MtUi.pat_clip) */
   bool clip_full;
   int8_t clip_scene[SU_SCENE], clip_rhythm[SU_TRACKS][16];
   uint64_t clip_swing[SU_TRACKS], clip_slide[SU_TRACKS];
   uint8_t clip_kit, *clip_raw;
   /* SysEx on its way to the main thread (the audio thread writes at sx_head) and messages on their way out */
   uint8_t sx_in[SU_SYSEX];
   _Atomic uint32_t sx_head, sx_tail;
   uint8_t sx_out[SU_SYSEX_OUT];      /* main thread writes, audio thread sends: one message at a time */
   _Atomic uint32_t sx_out_size;      /* 0: none waiting */
} Super;

#ifdef MT_CHECK   /* the lab's firmware comparison sees every block of the six */
void (*mt_super_hook)(const int32_t words[SU_TRACKS][MT_WORDS], const int32_t *adc, const int32_t bus[3][MK_BUS]);
#endif

static double su_value(const Super *u, int k) { return bits_to(atomic_load_explicit(&u->value[k], memory_order_relaxed)); }
static double su_hi(int k) {
   const int j = su_joy(k);
   if (k == SU_SWING) return 30;   /* 50% to 80% */
   if (k >= SU_ARP) { static const unsigned char hi[SU_ARP_PER] = {3, 95, 4, 15 /* OJMP's four bits (seen on the unit, Mono Extra) */, 8, 15, 1, 1, 1}; return hi[su_arp(k)]; }
   if (j >= 0) return j >= SU_JOY_MIRR ? 1 : j % 3 == 0 ? 8 : j % 3 == 1 ? 7 : 127;
   return k >= SU_ROUTING ? su_own_hi[k - SU_ROUTING] : k % SU_PER == SU_MACHINE ? MT_MACHINES - 1 : k % SU_PER == SU_INPUT ? 6 : 1;
}
static double su_def(int k) {
   if (k == SU_SWING) return 0;
   if (k >= SU_ARP) { static const unsigned char def[SU_ARP_PER] = {0, 5, 0, 0, 0, 7, 1, 1, 1}; return def[su_arp(k)]; }   /* a cleared pattern's: off, 16ths, eight steps */
   if (k >= SU_JOY) return su_joy_def[su_joy(k)];
   if (k >= SU_ROUTING) return su_own_def[k - SU_ROUTING];   /* AUTO TRACK CH 1: what a host sends unless told otherwise */
   return k % SU_PER == SU_MACHINE ? su_first[k / SU_PER] : k % SU_PER == SU_OUT_AB ? 1 : k % SU_PER == SU_INPUT ? 3 : 0;
}

/* EDIT KIT and SysEx can explicitly reinitialise a machine already in use. A repeated host parameter
 * or a kit load leaves it alone. Only a different machine needs to start at the next note-on. */
typedef enum { MACHINE_HOST, MACHINE_ALL, MACHINE_SYN } MachineInit;
static void assign_machine(Plugin *s, int m, MachineInit init) {
   const bool changed = m != s->machine;
   if (!changed && init == MACHINE_HOST) return;
   if (changed) {
      s->machine = m;
      s->plugin.desc = &descriptors[m];
   }
   const int end = init == MACHINE_SYN ? P_AMP : P_LEVEL;
   for (int id = 0; id < end; ++id) {
      /* The host defaults hold an effect open. The unit gives it the usual AMP envelope. */
      set_value(s, id, init == MACHINE_ALL && id >= P_AMP && id < P_FILT ? knob_def[0][id - P_AMP] : def_of(m, id));
      atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);
   }
   if (!changed) return;
   atomic_store_explicit(&s->start_note, start_of(m, 7), memory_order_relaxed);
   for (int i = 0; i < MT_VOICES; ++i) s->voice[i].assign = true;
}
static void set_machine(Plugin *s, int m) { assign_machine(s, m, MACHINE_HOST); }

static void su_changed(Super *u) {
   atomic_store(&u->changed, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
}
static void su_machine(Super *u, int t, double x, MachineInit init) {
   atomic_store_explicit(&u->value[SU_PER * t + SU_MACHINE], to_bits(x), memory_order_relaxed);
   assign_machine(u->track[t], (int)lrint(x), init);
   su_changed(u);
}

static void su_pattern_sync(Super *u);
static void su_scene_sync(Super *u);
static void su_set(Super *u, int k, double x) {
   x = clamp(x, 0, su_hi(k));
   if (k < SU_ROUTING && k % SU_PER == SU_MACHINE) { su_machine(u, k / SU_PER, x, MACHINE_HOST); return; }
   if (k >= SU_TR) su_scene_sync(u);   /* first what a load or another pattern put there: the move is of that */
   atomic_store_explicit(&u->value[k], to_bits(x), memory_order_relaxed);
   /* Changing speed also changes the loop length. JOY ADD follows PAGE and DEST. */
   const int j = su_joy(k);
   if (su_arp(k) == A_SPD || (j >= 0 && j < SU_JOY_MIRR && j % 3 != 2))
      atomic_store_explicit(&u->track[0]->text_due, true, memory_order_relaxed);
   if (k >= SU_PAT_BANK && k < SU_TR) su_pattern_sync(u);
   if (k >= SU_PAT_BANK) su_scene_sync(u);   /* a setting moved, or another pattern's are the ones to show */
   if (k == SU_EDIT) su_changed(u);
}

/* Word 37's bits that are not the track's own: the buses it goes to, an FX machine's input, the unit's routing mode. */
static uint32_t su_route(const Super *u, int t) {
   static const uint32_t input[7] = {MK_AUX_IN, MK_AUX_IN | MK_ADC_L, MK_AUX_IN | MK_ADC_R, MK_AUX_IN | MK_ADC_L | MK_ADC_R,
      MK_BUS_IN | MK_BUS_AB, MK_BUS_IN | MK_BUS_CD, MK_BUS_IN | MK_BUS_EF};
   const int mode = (int)lrint(su_value(u, SU_ROUTING));
   uint32_t r = mode == 1 ? MK_AB_MIX : mode == 2 ? MK_6_MONO : 0;
   if (MT_FX(u->track[t]->machine)) r |= input[(int)lrint(su_value(u, SU_PER * t + SU_INPUT))];
   for (int b = 0; b < 3; ++b)
      if (su_value(u, SU_PER * t + SU_OUT_AB + b) >= 0.5) r |= 1u << b;
   return r;
}

/* ---- the kit: the unit's 0x2ba bytes and the parameters -----------------------------------------------------------
 * The parameters are the kit being played, as the unit's current kit is. Its 128 kits in memory are kept in the unit's
 * own layout (mono_six_sysex.h), so a dump from the unit goes in and out byte for byte; LOAD puts one into the
 * parameters and SAVE the parameters into one. What a kit holds that Mono Super has no parameter for (its name, the
 * MIDI tracks' page, TIMING, MULTI MODE's two sequencer modes) stays in the image the parameters came from and goes
 * back out with them: a byte is written only when its parameter no longer says what the byte says.
 * A track whose machine is not built here (GND GND) loads empty: GND SIN at level 0,
 * with the kit's other pages. Saved untouched, it is the kit's machine again.
 * Not as the unit: a loaded kit's values move at once, through the knobs' slew, where the unit holds each track's
 * back until its next note; MULTI ENV is one for the six (track 1's is taken, all six written). */
static const uint8_t su_unit_machine[MT_MACHINES] = {1, 2, 4, 5, 14, 8, 9, 10, 12, 13, 15, 16, 17, 18, 19, 11, 3, 6, 7, 32, 33, 0};   /* the unit's numbers */
/* A new kit, as the unit makes it (0x24333a). */
static const uint8_t su_kit_pages[9][8] = {{0, 0, 0, 0, 0, 0, 0, 64}, {0, 0, 64, 64, 64, 64, 64, 0}, {0, 127, 0, 0, 0, 32, 64, 64}, {64, 64, 0, 64, 64, 28, 0, 127},
      {0, 64, 0, 0, 1, 64, 0, 0}, {0, 64, 0, 0, 1, 64, 0, 0}, {0, 64, 0, 0, 1, 64, 0, 0}, {6, 100, 64, 0, 0, 0, 0, 0}, {0, 0, 127, 127, 0, 0, 0, 0}};
static void su_kit_new(uint8_t *b, uint8_t level) {   /* level: the tracks' LEVEL, the unit's 90 (Mono Extra: 127) */
   static const int8_t row[6][2][3] = {{{0, 1, 63}}, {{0, 1, -63}}, {{3, 1, -63}}, {{3, 0, 63}}, {{2, 5, 0}}, {{1, 0, 0}}};
   memset(b, 0, MX_KIT_SIZE);
   b[XK_NAME] = 0xff;
   for (int t = 0; t < SU_TRACKS; ++t) {
      b[XK_LEVEL + t] = level;
      memcpy(b + XK_PAGES + XK_PER * t, su_kit_pages, sizeof su_kit_pages);
      b[XK_MACHINE + t] = b[XK_ROUTE + t] = 1;
      b[XK_TRIG_POS + t] = 0xff;
      for (int i = 0; i < 12; ++i) {
         b[XK_ROW_PAGE + 12 * t + i] = (uint8_t)row[i / 2][i % 2][0];
         b[XK_ROW_DEST + 12 * t + i] = (uint8_t)row[i / 2][i % 2][1];
         b[XK_ROW_ADD + 12 * t + i] = (uint8_t)row[i / 2][i % 2][2];
      }
   }
   b[XK_BUS_SEL + 1] = 1;
   b[XK_MIRR] = b[XK_LP_KEY] = b[XK_HP_KEY] = b[XK_PORTA] = b[XK_LEGATO] = b[XK_LEGATO + 1] = b[XK_LEGATO + 2] = 0x3f;
   b[XK_SPLIT_KEY] = 60;
   b[XK_SPLIT_TRACK] = 3;
}
typedef struct { Super *u; uint8_t *b; bool load; } SuKit;
/* A parameter (a track's, or with t < 0 one of SUPER's own) against what the image says for it, v. Loading, the parameter
 * takes v. Saving, true when the parameter says otherwise, and *now what it says: the caller writes that. */
static bool kit_par(SuKit *k, int t, int id, int v, int *now) {
   const double x = clamp(v, 0, t < 0 ? su_hi(id) : hi_of(id));
   if (k->load) {
      if (t < 0) atomic_store_explicit(&k->u->value[id], to_bits(x), memory_order_relaxed); else set_value(k->u->track[t], id, x);
      return false;
   }
   *now = (int)lrint(t < 0 ? su_value(k->u, id) : value(k->u->track[t], id));
   return *now != (int)x;
}
static void kit_bit(SuKit *k, int t, int id, int at, int bit) {
   int x;
   if (kit_par(k, t, id, k->b[at] >> bit & 1, &x)) k->b[at] = (uint8_t)((k->b[at] & ~(1 << bit)) | (x ? 1 << bit : 0));
}
static void kit_byte(SuKit *k, int t, int id, int at) {
   int x;
   if (kit_par(k, t, id, k->b[at], &x)) k->b[at] = (uint8_t)x;
}
static void kit_row(SuKit *k, int t, int id, int at) {   /* a KIT ASSIGN row: PAGE, DEST, ADD (the parameter is ADD + 64) */
   int x;
   kit_byte(k, t, id, XK_ROW_PAGE + at);
   kit_byte(k, t, id + 1, XK_ROW_DEST + at);
   if (kit_par(k, t, id + 2, (int8_t)k->b[XK_ROW_ADD + at] + 64, &x)) k->b[XK_ROW_ADD + at] = (uint8_t)(x - 64);
}
static void mx_kit_taken(Super *u, const uint8_t *b);
static void su_kit_walk(Super *u, uint8_t *b, bool load) {
   static const uint8_t input[7] = {MK_AUX_IN, MK_AUX_IN | MK_ADC_L, MK_AUX_IN | MK_ADC_R, MK_AUX_IN | MK_ADC_L | MK_ADC_R, MK_BUS_IN, MK_BUS_IN, MK_BUS_IN};
   SuKit k = {u, b, load};
   int x;
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      int m = -1;
      for (int i = 0; i < MT_MACHINES; ++i) if (su_unit_machine[i] == b[XK_MACHINE + t]) m = i;
      const bool none = m < 0;   /* a machine not built here: the track empty */
      if (load) {
         atomic_store_explicit(&u->value[SU_PER * t + SU_MACHINE], to_bits(none ? MT_SIN : m), memory_order_relaxed);
         set_machine(s, none ? MT_SIN : m);   /* the same machine goes on as it is (the kernel starts one only when word 36 names another) */
         for (int id = 0; none && id < P_AMP; ++id) set_value(s, id, def_of(MT_SIN, id));
      } else if (s->machine != (none ? MT_SIN : m)) b[XK_MACHINE + t] = su_unit_machine[m = s->machine];
      const bool kept = none && m < 0 && (load || value(s, P_LEVEL) == 0);   /* empty and left so: its machine's page and level stay the kit's */
      if (none && m < 0 && !kept) b[XK_MACHINE + t] = su_unit_machine[MT_SIN];   /* put to use: it is the GND SIN that plays */
      for (int id = kept ? P_AMP : 0; id < P_LEVEL; ++id) {
         const int at = XK_PAGES + XK_PER * t + id, n = id >= P_LFO ? lfo_size[(id - P_LFO) % 8] : 0;   /* an LFO's lists: the kit has the raw value */
         if (kit_par(&k, t, id, n ? b[at] * n >> 7 : b[at], &x)) b[at] = (uint8_t)(n ? lfo_raw((id - P_LFO) % 8, x) : x);
      }
      if (kept && load) set_value(s, P_LEVEL, 0); else if (!kept) kit_byte(&k, t, P_LEVEL, XK_LEVEL + t);
      kit_bit(&k, t, P_LPKEY, XK_LP_KEY, t);
      kit_bit(&k, t, P_HPKEY, XK_HP_KEY, t);
      for (int src = 0; src < MT_SOURCES; ++src)
         for (int slot = 0; slot < 2; ++slot)
            if (src < 4) kit_row(&k, -1, SU_JOY + SU_JOY_PER * t + 6 * src + 3 * slot, 12 * t + 2 * src + slot);
            else kit_row(&k, t, P_ASSIGN + 6 * (src - 4) + 3 * slot, 12 * t + 2 * src + slot);
      if (load) set_value(s, P_BEND, su_value(u, SU_JOY + SU_JOY_PER * t + 1));   /* the same by another name */
      for (int i = 0; i < 2; ++i) kit_bit(&k, -1, SU_JOY + SU_JOY_PER * t + SU_JOY_MIRR + i, XK_MIRR + i, t);
      for (int i = 0; i < 3; ++i) kit_bit(&k, -1, SU_PER * t + SU_OUT_AB + i, XK_ROUTE + t, i);
      /* what an FX track reads: the routing byte's flags, and for a bus the two bits that name it */
      const int r = b[XK_ROUTE + t], sel = (b[XK_BUS_SEL] << 8 | b[XK_BUS_SEL + 1]) >> 2 * t & 3;
      const int in = r & MK_BUS_IN ? (sel ? 3 + sel : 0) : r & MK_AUX_IN ? (r >> 6 & 3) : 0;
      if (kit_par(&k, -1, SU_PER * t + SU_INPUT, in, &x)) {
         const int word = ((b[XK_BUS_SEL] << 8 | b[XK_BUS_SEL + 1]) & ~(3 << 2 * t)) | (x > 3 ? x - 3 : 0) << 2 * t;
         b[XK_ROUTE + t] = (uint8_t)((r & 7) | input[x]);
         b[XK_BUS_SEL] = (uint8_t)(word >> 8);
         b[XK_BUS_SEL + 1] = (uint8_t)word;
      }
      kit_bit(&k, -1, SU_PORTA + t, XK_PORTA, t);
      for (int i = 0; i < 3; ++i) kit_bit(&k, -1, SU_LEGATO + SU_TRACKS * i + t, XK_LEGATO + i, t);
      if (kit_par(&k, -1, SU_TRIG_POS + t, b[XK_TRIG_POS + t] < SU_TRACKS ? b[XK_TRIG_POS + t] + 1 : 0, &x)) b[XK_TRIG_POS + t] = (uint8_t)(x - 1);   /* 0xff: none; a MIDI track: none here */
   }
   if (kit_par(&k, -1, SU_MULTI_MODE, b[XK_MODE] <= 3 ? b[XK_MODE] : 0, &x)) b[XK_MODE] = (uint8_t)x;   /* ALL TRK, SPLIT KEY, SEQ START, SEQ TRNSP (the last two play in Mono Extra, which has the unit's transport) */
   kit_byte(&k, -1, SU_SPLIT_KEY, XK_SPLIT_KEY);
   kit_byte(&k, -1, SU_SPLIT_TRACK, XK_SPLIT_TRACK);
   for (int i = 0; i < 4; ++i) {   /* MULTI ENV: each track has one in the kit and the DSPs use tracks 1 and 4's */
      const int at = XK_PAGES + 64 + i;
      if (kit_par(&k, -1, SU_MENV + i, b[at], &x))
         for (int t = 0; t < SU_TRACKS; ++t) b[at + XK_PER * t] = (uint8_t)x;
   }
   if (load) mx_kit_taken(u, b);   /* Mono Extra: what of a kit has no parameter (mono_extra_kit.h) */
}
/* The parameters into the image they came from; and that image into kit n of the memory. Main thread. */
static void su_kit_save(Super *u, int n) {
   su_kit_walk(u, u->kit_now, false);
   memcpy(u->kit[n], u->kit_now, MX_KIT_SIZE);
   u->kit_has[n] = 1;
   u->kit_at = (uint8_t)n;
}
/* Kit n of the memory into the parameters; false if nothing was ever put there. Main thread. */
static bool su_kit_load(Super *u, int n) {
   if (!u->kit_has[n] && !u->extra) return false;
   if (u->kit_has[n]) memcpy(u->kit_now, u->kit[n], MX_KIT_SIZE); else su_kit_new(u->kit_now, u->new_level);   /* Mono Extra: a place never used is a new kit, as on the unit */
   u->kit_at = (uint8_t)n;
   su_kit_walk(u, u->kit_now, true);
   atomic_store(&u->joy_fresh, true);
   atomic_store(&u->changed, true);   /* the host reads the parameters again, the editor is made anew: at the next on_main_thread */
   if (u->host->request_callback) u->host->request_callback(u->host);
   return true;
}
/* The kit memory or the kit being played changed with no parameter event: an undo step where the host has undo (Bitwig
 * rebuilds a crashed plug-in from those), else the state is dirty. */
static void su_state_changed(Super *u, const char *what) {
#ifndef MT_CHECK   /* the lab's build has no host to tell */
   const Plugin *s = u->track[0];
   const clap_host_undo_t *h = host_undo(s);
   if (h) h->change_made(u->host, what, NULL, 0, false); else mark_dirty(s);
#else
   (void)u; (void)what;
#endif
}
/* ---- a pattern: the unit's 0x1978 bytes and the six tracks' pattern k ---------------------------------------------
 * Taken: each track's trigs (AMP, FILT, LFO, NOTE OFF, trigless), pitches, chord notes (where the chord mask has the
 * step), parameter locks of the seven pages (an LFO's lists as entries), its swing and slide tracks and its
 * arpeggiator with the rhythm track; the pattern's length and speed for all six, TRANSPOSE's settings, the swing
 * amount, and its kit. The MIDI tracks' part has no place here: it stays in the image kept (pat_raw). */
static const int su_mask_at[UI_MASKS] = {XP_AMP, XP_FILT, XP_LFO, XP_OFF, XP_NONE};
static int su_lock_of(int id, int byte) {   /* a lock's value of a slot's byte: -1 none */
   const int n = id >= P_LFO ? lfo_size[(id - P_LFO) % 8] : 0;
   return byte > 127 ? -1 : n ? byte * n >> 7 : byte;
}
static void su_pat_take(Super *u, int k, const uint8_t *b) {
   const int length = b[XP_LENGTH] < 2 ? 2 : b[XP_LENGTH] > UI_STEPS ? UI_STEPS : b[XP_LENGTH];
   int slot = 0;
   for (int t = 0; t < SU_TRACKS; ++t) {
      MtPattern *q = &u->track[t]->ui.pat[k];
      for (int m = 0; m < UI_MASKS; ++m) atomic_store_explicit(&q->mask[m], mx_mask(b + su_mask_at[m] + 8 * t), memory_order_relaxed);
      atomic_store_explicit(&q->length, (int8_t)length, memory_order_relaxed);
      atomic_store_explicit(&q->speed, (int8_t)(b[XP_SPEED] & 3), memory_order_relaxed);
      for (int i = 0; i < UI_STEPS; ++i) {
         atomic_store_explicit(&q->pitch[i], b[XP_PITCH + 64 * t + i] < 128 ? b[XP_PITCH + 64 * t + i] : UI_NO_PITCH, memory_order_relaxed);
         for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&q->chord[i][c], UI_NO_PITCH, memory_order_relaxed);
      }
      for (int id = 0; id < 64; ++id) {   /* eight pages: the eighth is the MIDI track's, and still takes its slots */
         const bool has = b[XP_SLOTS + 8 * t + id / 8] >> id % 8 & 1;
         for (int i = 0; i < UI_STEPS && id < UI_LOCKS; ++i)
            atomic_store_explicit(&q->lock[i][id], (int8_t)(has && slot < XP_LOCK_SLOTS ? su_lock_of(id, b[XP_LOCKS + 64 * slot + i]) : -1), memory_order_relaxed);
         slot += has;
      }
      atomic_store_explicit(&u->swing[k][t], mx_mask(b + XP_SWING + 8 * t), memory_order_relaxed);
      atomic_store_explicit(&u->slide[k][t], mx_mask(b + XP_SLIDE + 8 * t), memory_order_relaxed);
      for (int i = 0; i < 16; ++i) atomic_store_explicit(&u->rhythm[k][t][i], (int8_t)(b[XP_ARP_STEPS + 16 * t + i] > 127 ? -1 : b[XP_ARP_STEPS + 16 * t + i]), memory_order_relaxed);
      int8_t *a = (int8_t[SU_ARP_PER]){0}, play = (int8_t)(b[XP_ARP_PLAY + t] & 7);
      a[A_MODE] = (int8_t)(b[XP_ARP_MODE + t] & 3);
      a[A_SPD] = (int8_t)(b[XP_ARP_SPEED + t] > 95 ? 95 : b[XP_ARP_SPEED + t]);
      a[A_PLAY] = (int8_t)(play > 4 ? 4 : play);
      a[A_OJMP] = (int8_t)(b[XP_ARP_PLAY + t] >> 3 & 15);   /* four bits */
      a[A_RNGE] = (int8_t)(b[XP_ARP_RANGE + t] > 8 ? 8 : b[XP_ARP_RANGE + t]);
      a[A_LEN] = (int8_t)(b[XP_ARP_LENGTH + t] < 1 ? 0 : b[XP_ARP_LENGTH + t] > 16 ? 15 : b[XP_ARP_LENGTH + t] - 1);
      for (int i = 0; i < 3; ++i) a[A_TRIG + i] = (int8_t)(b[XP_ARP_TRIGS + t] >> i & 1);
      for (int i = 0; i < SU_ARP_PER; ++i) atomic_store_explicit(&u->scene[k][SU_SCENE_V10 + SU_ARP_PER * t + i], a[i], memory_order_relaxed);
      const int tr = (int8_t)b[XP_TR_TRACK + t];
      atomic_store_explicit(&u->scene[k][1 + t], (int8_t)(tr < -64 ? -64 : tr > 63 ? 63 : tr), memory_order_relaxed);
      atomic_store_explicit(&u->scene[k][1 + SU_TRACKS + t], (int8_t)(b[XP_TR_SCALE + t] & 3), memory_order_relaxed);
      atomic_store_explicit(&u->scene[k][1 + 2 * SU_TRACKS + t], (int8_t)(b[XP_TR_KEY + t] > 11 ? 11 : b[XP_TR_KEY + t]), memory_order_relaxed);
      atomic_store_explicit(&u->track[t]->pattern_loaded, true, memory_order_relaxed);   /* the locks sounding are stale */
   }
   for (int i = 0, n = b[XP_CHORDS] > XP_CHORD_MAX ? XP_CHORD_MAX : b[XP_CHORDS]; i < n; ++i) {
      const int e = b[XP_CHORD_LIST + 2 * i] << 8 | b[XP_CHORD_LIST + 2 * i + 1], step = e & 63, t = e >> 6 & 7;
      if (t >= SU_TRACKS || !(mx_mask(b + XP_CHORD + 8 * t) >> step & 1)) continue;   /* the step routine reads a chord only on a chord step */
      MtPattern *q = &u->track[t]->ui.pat[k];
      for (int c = 0; c < UI_CHORD; ++c)
         if (atomic_load_explicit(&q->chord[step][c], memory_order_relaxed) == UI_NO_PITCH) { atomic_store_explicit(&q->chord[step][c], (uint8_t)(e >> 9), memory_order_relaxed); break; }
   }
   const int tr = (int8_t)b[XP_TR], amount = b[XP_AMOUNT + 3];
   atomic_store_explicit(&u->scene[k][0], (int8_t)(tr < -64 ? -64 : tr > 63 ? 63 : tr), memory_order_relaxed);
   atomic_store_explicit(&u->scene[k][SU_SCENE_V10 - 1], (int8_t)(b[XP_AMOUNT] || b[XP_AMOUNT + 1] || b[XP_AMOUNT + 2] || amount > 30 ? 30 : amount), memory_order_relaxed);
   atomic_store_explicit(&u->pat_kit[k], b[XP_KIT] < SU_KITS ? b[XP_KIT] : SU_NO_KIT, memory_order_relaxed);
   atomic_store(&u->scale_fresh, true);   /* the tracks' lengths are the ones to keep; the parameters show the pattern's settings */
   atomic_store(&u->scene_fresh, true);
}
static int mx_ms_lock(const Super *u, int k, int m, int i, int step);   /* Mono Extra: a MIDI track's lock, -1 none (mono_extra_mseq.h) */
/* The reverse, into an image that holds what the pattern was received as, or a cleared pattern. A lock's byte stays as
 * it was while it still says the lock's value (an LFO's list keeps the raw value the unit had); the MIDI tracks' locks
 * keep their slots. The unit has 62 slots for all six tracks: of more locked parameters the last are left out. The
 * length and speed are track 1's. */
static void su_pat_give(const Super *u, int k, uint8_t *b) {
   static uint8_t was[XP_LOCK_SLOTS * 64];   /* main thread only */
   static int8_t at[SU_TRACKS * 64];        /* each parameter's old slot, -1 none */
   int slot = 0, chords = 0;
   memcpy(was, b + XP_LOCKS, sizeof was);
   for (int i = 0; i < SU_TRACKS * 64; ++i) {
      const bool has = b[XP_SLOTS + i / 8] >> i % 8 & 1;
      at[i] = (int8_t)(has && slot < XP_LOCK_SLOTS ? slot : -1);
      slot += has;
   }
   memset(b + XP_SLOTS, 0, SU_TRACKS * 8);
   memset(b + XP_LOCKS, 0xff, sizeof was);
   slot = 0;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const MtPattern *q = &u->track[t]->ui.pat[k];
      uint64_t chord = 0;
      for (int m = 0; m < UI_MASKS; ++m) mx_put_mask(b + su_mask_at[m] + 8 * t, atomic_load_explicit(&q->mask[m], memory_order_relaxed));
      for (int i = 0; i < UI_STEPS; ++i) {
         b[XP_PITCH + 64 * t + i] = atomic_load_explicit(&q->pitch[i], memory_order_relaxed);
         if (atomic_load_explicit(&q->chord[i][0], memory_order_relaxed) != UI_NO_PITCH) chord |= 1ull << i;
      }
      mx_put_mask(b + XP_CHORD + 8 * t, chord);
      mx_put_mask(b + XP_SWING + 8 * t, atomic_load_explicit(&u->swing[k][t], memory_order_relaxed));
      mx_put_mask(b + XP_SLIDE + 8 * t, atomic_load_explicit(&u->slide[k][t], memory_order_relaxed));
      for (int id = 0; id < 64; ++id) {
         const int old = at[64 * t + id];
         const bool midi = id >= UI_LOCKS && u->extra;   /* Mono Extra: the MIDI page's locks are its MIDI track's (mono_extra_mseq.h) */
         bool has = id >= UI_LOCKS && !midi && old >= 0;   /* the MIDI page's: as it was */
         for (int i = 0; i < UI_STEPS && id < UI_LOCKS; ++i) has |= atomic_load_explicit(&q->lock[i][id], memory_order_relaxed) >= 0;
         for (int i = 0; i < UI_STEPS && midi; ++i) has |= mx_ms_lock(u, k, t, id - UI_LOCKS, i) >= 0;
         if (!has || slot >= XP_LOCK_SLOTS) continue;
         b[XP_SLOTS + 8 * t + id / 8] |= (uint8_t)(1 << id % 8);
         for (int i = 0; i < UI_STEPS; ++i) {
            const int v = id < UI_LOCKS ? atomic_load_explicit(&q->lock[i][id], memory_order_relaxed) : midi ? mx_ms_lock(u, k, t, id - UI_LOCKS, i) : -1, n = id >= P_LFO && id < UI_LOCKS ? lfo_size[(id - P_LFO) % 8] : 0;
            uint8_t *byte = b + XP_LOCKS + 64 * slot + i;
            if (old >= 0 && !midi && (id >= UI_LOCKS || su_lock_of(id, was[64 * old + i]) == v)) *byte = was[64 * old + i];
            else *byte = (uint8_t)(v < 0 ? 0xff : n && u->extra ? 128 * v / n + 64 / n : n ? lfo_raw((id - P_LFO) % 8, v) : v);   /* Mono Extra: an LFO's list lock where the unit's knob leaves it, its entry's middle */
         }
         ++slot;
      }
      const _Atomic int8_t *a = u->scene[k] + SU_SCENE_V10 + SU_ARP_PER * t;
      b[XP_ARP_MODE + t] = (uint8_t)atomic_load_explicit(&a[A_MODE], memory_order_relaxed);
      b[XP_ARP_SPEED + t] = (uint8_t)atomic_load_explicit(&a[A_SPD], memory_order_relaxed);
      b[XP_ARP_PLAY + t] = (uint8_t)(atomic_load_explicit(&a[A_PLAY], memory_order_relaxed) | atomic_load_explicit(&a[A_OJMP], memory_order_relaxed) << 3);
      b[XP_ARP_RANGE + t] = (uint8_t)atomic_load_explicit(&a[A_RNGE], memory_order_relaxed);
      b[XP_ARP_LENGTH + t] = (uint8_t)(atomic_load_explicit(&a[A_LEN], memory_order_relaxed) + 1);
      b[XP_ARP_TRIGS + t] = (uint8_t)(atomic_load_explicit(&a[A_TRIG], memory_order_relaxed) | atomic_load_explicit(&a[A_TRIG + 1], memory_order_relaxed) << 1 | atomic_load_explicit(&a[A_TRIG + 2], memory_order_relaxed) << 2);
      for (int i = 0; i < 16; ++i) b[XP_ARP_STEPS + 16 * t + i] = (uint8_t)atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
      b[XP_TR_TRACK + t] = (uint8_t)atomic_load_explicit(&u->scene[k][1 + t], memory_order_relaxed);
      b[XP_TR_SCALE + t] = (uint8_t)atomic_load_explicit(&u->scene[k][1 + SU_TRACKS + t], memory_order_relaxed);
      b[XP_TR_KEY + t] = (uint8_t)atomic_load_explicit(&u->scene[k][1 + 2 * SU_TRACKS + t], memory_order_relaxed);
   }
   for (int i = 0; i < UI_STEPS; ++i)   /* the chords' notes, by step */
      for (int t = 0; t < SU_TRACKS; ++t)
         for (int c = 0; c < UI_CHORD && chords < XP_CHORD_MAX; ++c) {
            const int note = atomic_load_explicit(&u->track[t]->ui.pat[k].chord[i][c], memory_order_relaxed);
            if (note == UI_NO_PITCH) break;
            const int e = i | t << 6 | note << 9;
            b[XP_CHORD_LIST + 2 * chords] = (uint8_t)(e >> 8);
            b[XP_CHORD_LIST + 2 * chords++ + 1] = (uint8_t)e;
         }
   b[XP_CHORDS] = (uint8_t)chords;
   b[XP_LENGTH] = (uint8_t)pat_length(&u->track[0]->ui.pat[k]);
   b[XP_SPEED] = (uint8_t)pat_speed(&u->track[0]->ui.pat[k]);
   b[XP_TR] = (uint8_t)atomic_load_explicit(&u->scene[k][0], memory_order_relaxed);
   memset(b + XP_AMOUNT, 0, 3);
   b[XP_AMOUNT + 3] = (uint8_t)atomic_load_explicit(&u->scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   b[XP_LOCKS - 1] = (uint8_t)slot;   /* how many slots are taken (+0x556): the unit's lock routines count by it (Mono Extra, seen on the unit) */
   /* the unit's pattern always names a kit: one that names none here goes out with the kit being played, which leaves the kit alone when it comes back */
   b[XP_KIT] = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed) != SU_NO_KIT ? atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed) : u->kit_at;
}
/* Pattern k as its image: what it was received as, or a cleared pattern, with the pattern as it is now. */
static void su_pat_image(const Super *u, int k, uint8_t *b) {
   if (u->pat_raw[k]) memcpy(b, u->pat_raw[k], MX_PATTERN_SIZE); else mx_pattern_clear(b);
   su_pat_give(u, k, b);
}

/* A SysEx message of the unit's, n bytes from f0 to f7 (main thread): a kit's dump goes into the memory at its number,
 * and into the parameters too when that is the kit being played (0x245ada, then the OS's own reload); LOAD KIT and
 * SAVE KIT do as they say; a request for a kit is answered with the dump of the memory's (a new kit where none is).
 * False for anything else, a dump of another version or one that does not hold. */
static void mx_pattern_upgrade(uint8_t *b, int version);   /* Mono Extra (mono_extra_sysex.h): a pattern of versions 2 to 5 made a 6, */
static void mx_sysex_pattern(Super *u, int k);             /* a pattern's MIDI tracks, in */
static void mx_sysex_image(Super *u, int k, uint8_t *b);   /* and out, */
static bool mx_sysex(Super *u, const uint8_t *msg, int n); /* and the dumps of a song and of a GLOBAL slot */
static bool su_sysex(Super *u, const uint8_t *msg, int n) {
   static uint8_t mem[MX_PATTERN_SIZE], runs[2 * MX_PATTERN_SIZE];   /* main thread only */
   int version, number;
   switch (mx_id(msg, n)) {
   case MX_PATTERN: {   /* into the six tracks' pattern of that number; the one playing brings its kit, as on the unit (0x24982e) */
      static uint8_t in[MX_PATTERN_SIZE];
      const int size = mx_open(msg, n, &version, &number, in, MX_PATTERN_SIZE);
      if (size < 0 || version < 2 || version > MX_PATTERN_VERSION || number >= UI_PATTERNS) return false;   /* Mono Extra: the older versions too, as the unit */
      if (!u->pat_raw[number]) {
         if (!(u->pat_raw[number] = malloc(MX_PATTERN_SIZE))) return false;
         su_pat_image(u, number, u->pat_raw[number]);   /* a shorter dump leaves the rest as it is */
      }
      memcpy(u->pat_raw[number], in, (size_t)size);
      mx_pattern_upgrade(u->pat_raw[number], version);   /* Mono Extra */
      su_pat_take(u, number, u->pat_raw[number]);
      mx_sysex_pattern(u, number);
      const int kit = atomic_load_explicit(&u->pat_kit[number], memory_order_relaxed);
      if (number == u->track[0]->seq.pat && kit != SU_NO_KIT && kit != u->kit_at) su_kit_load(u, kit);
#ifndef MT_CHECK
      if (u->gui) mt_gui_loaded(u->track[u->shown]->gui);
#endif
      return true;
   }
   case MX_PATTERN_ASK:
      if (n != 9 || msg[7] >= UI_PATTERNS || atomic_load(&u->sx_out_size)) return false;
      su_pat_image(u, msg[7], mem);
      mx_sysex_image(u, msg[7], mem);   /* Mono Extra */
      atomic_store(&u->sx_out_size, (uint32_t)mx_dump(MX_PATTERN, MX_PATTERN_VERSION, msg[7], mem, MX_PATTERN_SIZE, u->sx_out, runs));
      return true;
   case MX_LOAD_PATTERN:   /* the pattern to play, as PATTERN BANK and NUMBER set it */
      if (n != 9 || msg[7] >= UI_PATTERNS) return false;
      su_set(u, SU_PAT_BANK, msg[7] / 16);
      su_set(u, SU_PAT_NUMBER, msg[7] % 16);
      atomic_store(&u->stale, true);
      if (u->host->request_callback) u->host->request_callback(u->host);
      return true;
   case MX_KIT: {
      memset(mem, 0, sizeof mem);
      const int size = mx_open(msg, n, &version, &number, mem, MX_KIT_SIZE);
      if (size < 0 || version != MX_KIT_VERSION || number >= SU_KITS) return false;
      memcpy(u->kit[number], mem, (size_t)size);   /* a shorter one leaves the rest, as the unit's copy does */
      if (!u->kit_has[number] && size < MX_KIT_SIZE) { su_kit_new(mem, u->new_level); memcpy(u->kit[number] + size, mem + size, (size_t)(MX_KIT_SIZE - size)); }
      u->kit_has[number] = 1;   /* the kit being played stays as it is until it is loaded, as on the unit */
      return true;
   }
   case MX_LOAD_KIT: return n == 9 && msg[7] < SU_KITS && su_kit_load(u, msg[7]);
   case MX_SAVE_KIT:
      if (n != 9 || msg[7] >= SU_KITS) return false;
      su_kit_save(u, msg[7]);
      return true;
   case MX_KIT_ASK:
      if (n != 9 || msg[7] >= SU_KITS || atomic_load(&u->sx_out_size)) return false;   /* one answer at a time */
      if (u->kit_has[msg[7]]) memcpy(mem, u->kit[msg[7]], MX_KIT_SIZE);   /* the memory's, as the unit: the one being played is saved first */
      else su_kit_new(mem, u->new_level);
      atomic_store(&u->sx_out_size, (uint32_t)mx_dump(MX_KIT, MX_KIT_VERSION, msg[7], mem, MX_KIT_SIZE, u->sx_out, runs));
      return true;
   default: return mx_sysex(u, msg, n);   /* Mono Extra */
   }
}

/* A SysEx message from the host, on the audio thread: kept for the main thread, which has the kit memory. One that does
 * not fit while others wait is dropped. */
static void su_sysex_in(Super *u, const uint8_t *b, uint32_t n) {
   const uint32_t head = atomic_load_explicit(&u->sx_head, memory_order_relaxed), tail = atomic_load_explicit(&u->sx_tail, memory_order_acquire);
   if (!b || n < 8 || n > SU_SYSEX_OUT || n + 4 > SU_SYSEX - (head - tail)) return;
   for (uint32_t i = 0; i < 4; ++i) u->sx_in[(head + i) % SU_SYSEX] = (uint8_t)(n >> (8 * i));
   for (uint32_t i = 0; i < n; ++i) u->sx_in[(head + 4 + i) % SU_SYSEX] = b[i];
   atomic_store_explicit(&u->sx_head, head + 4 + n, memory_order_release);
   if (u->host->request_callback) u->host->request_callback(u->host);
}
static void su_sysex_drain(Super *u) {   /* main thread */
   static uint8_t msg[SU_SYSEX_OUT];
   for (;;) {
      const uint32_t tail = atomic_load_explicit(&u->sx_tail, memory_order_relaxed);
      if (tail == atomic_load_explicit(&u->sx_head, memory_order_acquire)) return;
      uint32_t n = 0;
      for (uint32_t i = 0; i < 4; ++i) n |= (uint32_t)u->sx_in[(tail + i) % SU_SYSEX] << (8 * i);
      for (uint32_t i = 0; i < n; ++i) msg[i] = u->sx_in[(tail + 4 + i) % SU_SYSEX];
      atomic_store_explicit(&u->sx_tail, tail + 4 + n, memory_order_release);
      if (su_sysex(u, msg, (int)n) && mx_id(msg, (int)n) != MX_KIT_ASK && mx_id(msg, (int)n) != MX_PATTERN_ASK && mx_id(msg, (int)n) != MX_SONG_ASK && mx_id(msg, (int)n) != MX_GLOBAL_ASK) su_state_changed(u, "SysEx");
   }
}

static void su_deliver(Super *u, const M6Msg *m, int n);
/* What the note handler is set to: the channels (base 1, as the unit's first), MULTI TRIG's mode and split, the track shown. */
static int mx_base(const Super *u);   /* in mono_extra_unit.h */
static bool mx_midi(Super *u, const uint8_t *data);
static void su_cpu_sync(Super *u) {
   MonoSixHost *c = &u->cpu;
   c->base = mx_base(u);   /* Mono Extra: GLOBAL's BASE CHANNEL; 0 elsewhere */
   c->auto_first = 1;
   c->multi_ch = (int)lrint(su_value(u, SU_MULTI_CH)) - 1;
   c->auto_ch = (int)lrint(su_value(u, SU_AUTO)) - 1;
   c->mode = (int)lrint(su_value(u, SU_MULTI_MODE));
   c->split_key = (int)lrint(su_value(u, SU_SPLIT_KEY));
   c->split_track = (int)lrint(su_value(u, SU_SPLIT_TRACK));
   c->shown = (int)lrint(su_value(u, SU_EDIT));
   for (int t = 0; t < SU_TRACKS; ++t) {   /* TRIG POS through the unit's setter, in track order as a kit load does it */
      for (int k = 0; k < 4; ++k) {   /* KIT > TRIG through its setters, PORTAMENTO first */
         const int on = su_value(u, SU_PORTA + SU_TRACKS * k + t) >= 0.5;
         if (on == u->trig_set[k][t]) continue;
         u->trig_set[k][t] = (int8_t)on;
         if (k) m6_legato(c, t, k - 1, on); else m6_portamento(c, t, on);
      }
      const int pos = (int)lrint(su_value(u, SU_TRIG_POS + t)) - 1;
      if (pos != u->pos_set[t]) {
         u->pos_set[t] = (int8_t)pos;
         m6_trig_pos(c, t, pos);
      }
      const bool mute = su_value(u, SU_MUTE + t) >= 0.5;
      if (mute != u->mute_set[t]) {   /* through the unit's setter: muting ends the sequencer's notes, or releases the envelope */
         M6Msg m[M6_OUT];
         u->mute_set[t] = mute;
         su_deliver(u, m, m6_mute(c, t, mute, m, 0));
      }
   }
}

/* PATTERNS at ALL TRACKS. The unit has one pattern for its six tracks, with one length and speed, and one playhead. Here
 * each track has its sequencer, and the six stay one by being given the same: SUPER's PATTERN BANK, NUMBER and CHANGE
 * go into every track's own three, and the length and speed of the pattern playing and of the one waiting are made the
 * same on all six. A track's own of these moved elsewhere (its editor's grid, SCALE row, or the host) is taken as the
 * move: it becomes SUPER's and all six tracks'. A pattern's length and speed not seen yet are track 1's.
 * At PER TRACK nothing is done: each track keeps its own, as up to 0.5.0. */
static void su_pattern_sync(Super *u) {
   const bool on = su_value(u, SU_PAT_LINK) >= 0.5;
   if (atomic_exchange(&u->pat_fresh, false) || (on && !u->linked)) {   /* SUPER's go to the tracks, whatever they hold */
      for (int i = 0; i < 3; ++i) u->pat_seen[i] = -1;
      memset(u->scale, 0xff, sizeof u->scale);
   }
   if (atomic_exchange(&u->scale_fresh, false)) memset(u->scale, 0xff, sizeof u->scale);
   u->linked = on;
   if (!on) return;
   static const int id[3] = {P_BANK, P_NUMBER, P_PAT_NOW};
   bool moved = false;
   for (int i = 0; i < 3; ++i) {
      double g = su_value(u, SU_PAT_BANK + i);
      if (g == u->pat_seen[i])
         for (int t = 0; t < SU_TRACKS; ++t) {
            const double v = value(u->track[t], id[i]);
            if (v == g) continue;
            g = v;
            atomic_store_explicit(&u->value[SU_PAT_BANK + i], to_bits(g), memory_order_relaxed);
            atomic_fetch_or(&u->pat_told, (uint8_t)(1u << i));
            break;
         }
      u->pat_seen[i] = g;
      for (int t = 0; t < SU_TRACKS; ++t)
         if (value(u->track[t], id[i]) != g) { set_value(u->track[t], id[i], g); moved = true; }
   }
   if (moved) {
      for (int t = 0; t < SU_TRACKS; ++t) seq_pattern(u->track[t]);
      atomic_store(&u->stale, true);
      if (u->host->request_callback) u->host->request_callback(u->host);
   }
   for (int j = 0; j < 2; ++j) {
      const int k = j ? u->track[0]->seq.next : u->track[0]->seq.pat;
      for (int f = 0; f < 2; ++f) {
         int g = u->scale[f][k];
         for (int t = 0; t < SU_TRACKS; ++t) {
            const MtPattern *q = &u->track[t]->ui.pat[k];
            const int v = f ? pat_speed(q) : pat_length(q);
            if (v != g) { g = v; break; }
         }
         u->scale[f][k] = (uint8_t)g;
         for (int t = 0; t < SU_TRACKS; ++t) {
            MtPattern *q = &u->track[t]->ui.pat[k];
            if (f) { if (pat_speed(q) != g) atomic_store_explicit(&q->speed, (int8_t)g, memory_order_relaxed); }
            else if (pat_length(q) != g) atomic_store_explicit(&q->length, (int8_t)g, memory_order_relaxed);
         }
      }
   }
}

/* KIT ASSIGN's joystick settings of track t, looked at once a frame. A track's own BEND is the DEST of JOY R's first row
 * by another name (the range of the bend, while that row's PAGE is PTCH): whichever of the two moved is the other's.
 * A row of JOY R or JOY U set with its MIRR on, or the MIRR turned on, gives the direction across the first one's
 * value, as the unit's setter does (mt_joy_mirror). */
static int su_joy_value(const Super *u, int t, int j) { return (int)lrint(su_value(u, SU_JOY + SU_JOY_PER * t + j)); }
static void su_joy_sync(Super *u, int t) {
   Plugin *s = u->track[t];
   const int bend = (int)lrint(value(s, P_BEND)), was = u->joy_set[t][1];
   if (su_joy_value(u, t, 1) == was && bend != was) {
      atomic_store_explicit(&u->value[SU_JOY + SU_JOY_PER * t + 1], to_bits(bend), memory_order_relaxed);
      atomic_store(&u->stale, true);
   } else if (bend != su_joy_value(u, t, 1)) {
      set_value(s, P_BEND, su_joy_value(u, t, 1));
      atomic_store(&u->stale, true);
   }
   for (int pair = 0; pair < 2; ++pair) {
      bool moved = false;
      for (int j = 12 * pair; j < 12 * pair + 6; ++j) moved |= su_joy_value(u, t, j) != u->joy_set[t][j];
      moved |= su_joy_value(u, t, SU_JOY_MIRR + pair) != u->joy_set[t][SU_JOY_MIRR + pair];
      if (moved && su_joy_value(u, t, SU_JOY_MIRR + pair))
         for (int i = 0; i < SU_TRACKS; ++i) if (i == t || (u->poly && t == u->poly_track)) mt_joy_mirror(&u->joy[i], pair);
   }
   for (int j = 0; j < SU_JOY_PER; ++j) u->joy_set[t][j] = (int8_t)su_joy_value(u, t, j);
}
static void su_joy_sync_all(Super *u) {
   if (atomic_exchange(&u->joy_fresh, false))
      for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < SU_JOY_PER; ++j) u->joy_set[t][j] = (int8_t)su_joy_value(u, t, j);
   for (int t = 0; t < SU_TRACKS; ++t) su_joy_sync(u, t);
   if (atomic_load(&u->stale) && u->host->request_callback) u->host->request_callback(u->host);
}
/* A frame's KIT ASSIGN rows of a track's voice (control_frame): all twelve, the joystick's from SUPER's settings and
 * the stick as the voice's place has it, VEL's and KEY's from the track's own. */
static int su_list(const Plugin *s, const Voice *v);
static void su_assign(void *super, const Plugin *s, const Voice *v, MtHost *h) {
   const Super *u = super;
   const int t = s->base / SU_STRIDE;
   MtRow row[MT_SOURCES][2];
   int ctl[MT_SOURCES];
   for (int src = 0; src < 4; ++src) {
      ctl[src] = u->joy[su_list(s, v)].v[src];
      for (int slot = 0; slot < 2; ++slot)
         row[src][slot] = (MtRow){(int8_t)su_joy_value(u, t, 6 * src + 3 * slot), (int8_t)su_joy_value(u, t, 6 * src + 3 * slot + 1), (int8_t)(su_joy_value(u, t, 6 * src + 3 * slot + 2) - 64)};
   }
   for (int i = 0; i < 4; ++i) {   /* VEL 1, KEY 1, VEL 2, KEY 2 */
      const int id = P_ASSIGN + 6 * (i & 1) + 3 * (i >> 1);
      row[MT_SRC_VEL + (i & 1)][i >> 1] = (MtRow){(int8_t)lrint(value(s, id)), (int8_t)lrint(value(s, id + 1)), (int8_t)((int)lrint(value(s, id + 2)) - 64)};
   }
   ctl[MT_SRC_VEL] = v->vel;
   ctl[MT_SRC_KEY] = v->key;
   const int mirror[2] = {su_joy_value(u, t, SU_JOY_MIRR), su_joy_value(u, t, SU_JOY_MIRR + 1)};
   h->bend = 0;   /* the bend is JOY R's and JOY L's rows here */
   mt_assign_rows(h, (const MtRow (*)[2])row, ctl, mirror);
}
/* The stick moved, from MIDI on a channel (0x24ae2a, 0x24bb50): a track's own channel moves that track's, in POLY the
 * poly track's channel all six; MULTI TRIG's channel all six; AUTO TRACK's the track shown. dir: MT_JOY_U or MT_JOY_D,
 * or -1 for a pitch bend, v its top 8 bits. */
static void su_stick(Super *u, int channel, int dir, int v) {
   const MonoSixHost *c = &u->cpu;
   int from = 0, to = SU_TRACKS;
   if (channel != c->multi_ch) {
      const int t = channel == c->auto_ch ? c->shown : channel;
      if (t < 0 || t >= SU_TRACKS || (u->poly && t != u->poly_track)) return;
      if (!u->poly) { from = t; to = t + 1; }
   }
   for (int t = from; t < to; ++t) if (dir < 0) mt_joy_bend(&u->joy[t], v); else mt_joy(&u->joy[t], dir, v);
}

/* TRANSPOSE's settings are the pattern's, as on the unit. The parameters show those of the pattern playing (track 1's at
 * PER TRACK): another pattern puts its own into them, and a parameter moved goes into the pattern. The handler then
 * takes what changed, each track's when its last key is up (0x22f3ae). */
static void su_scene_sync(Super *u) {
   MonoSixHost *c = &u->cpu;
   const int k = u->track[0]->seq.pat;
   const bool fresh = atomic_exchange(&u->scene_fresh, false);
   unsigned set = 0;   /* the tracks with an arpeggiator setting moved by its parameter */
   if (fresh || k != u->scene_at) {
      for (int i = 0; i < SU_SCENE; ++i) {
         u->scene_seen[i] = atomic_load_explicit(&u->scene[k][i], memory_order_relaxed) + (su_signed(su_scene_param(i)) ? 64 : 0);
         if (su_value(u, su_scene_param(i)) == u->scene_seen[i]) continue;
         atomic_store_explicit(&u->value[su_scene_param(i)], to_bits(u->scene_seen[i]), memory_order_relaxed);
         atomic_store(&u->stale, true);
      }
      u->scene_at = k;
      if (atomic_load(&u->stale) && u->host->request_callback) u->host->request_callback(u->host);
   } else
      for (int i = 0; i < SU_SCENE; ++i) {
         const double v = su_value(u, su_scene_param(i));
         if (v == u->scene_seen[i]) continue;
         if (i >= SU_SCENE_V10) set |= 1u << (i - SU_SCENE_V10) / SU_ARP_PER;
         u->scene_seen[i] = v;
         atomic_store_explicit(&u->scene[k][i], (int8_t)((int)lrint(v) - (su_signed(su_scene_param(i)) ? 64 : 0)), memory_order_relaxed);
      }
   int8_t v[SU_SCENE];
   for (int i = 0; i < SU_SCENE; ++i) v[i] = atomic_load_explicit(&u->scene[k][i], memory_order_relaxed);
   const bool all = c->tr_pat != v[0];
   c->tr_pat = v[0];
   for (int t = 0; t < SU_TRACKS; ++t) {
      const bool moved = all || c->tr_track[t] != v[1 + t] || c->tr_scale[t] != v[1 + SU_TRACKS + t] || c->tr_key[t] != v[1 + 2 * SU_TRACKS + t];
      c->tr_track[t] = v[1 + t];
      c->tr_scale[t] = v[1 + SU_TRACKS + t];
      c->tr_key[t] = v[1 + 2 * SU_TRACKS + t];
      if (moved) for (int i = 0; i < SU_TRACKS; ++i) if (i == t || u->poly) m6_transpose(c, i);   /* in POLY the poly track's are every voice's */
   }
   /* the arpeggiators: another pattern's settings are taken as the unit's pattern select has them taken (0x232ef6), a
      setting moved as its window's setter takes it (0x232f54); the rhythm tracks are read as they stand */
   M6Msg m[M6_OUT];
   int n = 0;
   const bool other = k != c->pattern || fresh;
   c->pattern = k;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int8_t *a = v + SU_SCENE_V10 + SU_ARP_PER * t;
      M6ArpSet want = {(int8_t)(a[A_PLAY] | a[A_OJMP] << 3), a[A_MODE], a[A_RNGE], a[A_SPD], (int8_t)(a[A_TRIG] | a[A_TRIG + 1] << 1 | a[A_TRIG + 2] << 2), (int8_t)(a[A_LEN] + 1), {0}};
      for (int i = 0; i < 16; ++i) want.step[i] = atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
      if (other) { c->arp_set[k][t] = want; n = m6_arp_changed(c, t, m, n); }
      else if (set >> t & 1) n = m6_arp_settings(c, t, &want, m, n);
      else memcpy(c->arp_set[k][t].step, want.step, sizeof want.step);
   }
   su_deliver(u, m, n);
}

/* POLY on, off, or on another track (0x24a342, 0x2479fa): the track shown gives its sound to six voices, which take the
 * six tracks' places on the two DSPs; the other tracks stand still, their sequencers too. Every held note is let go. */
static void su_poly_sync(Super *u) {
   const bool on = su_value(u, SU_POLY) >= 0.5;
   const int track = (int)lrint(su_value(u, SU_EDIT));
   if (on == u->poly && (!on || track == u->poly_track)) return;
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      set_value(s, P_POLY, on && t == track);
      if (!s->poly) {   /* poly_sync lets a POLY track's notes go */
         s->voice[0].nheld = 0;
         voice_release(&s->voice[0]);
         s->voice[0].pending |= PEND_OFF;
      }
      while (s->seq_nheld) --s->seq_nheld;
      memset(s->host_down, 0, sizeof s->host_down);
      s->host_ndown = 0;
      poly_sync(s);
   }
   memset(u->cpu.held, 0, sizeof u->cpu.held);
   memset(u->cpu.keys, 0, sizeof u->cpu.keys);
   memset(u->cpu.sent, 0, sizeof u->cpu.sent);
   memset(u->cpu.auto_key, -1, sizeof u->cpu.auto_key);
   u->cpu.multi_held = 0;
   /* the tracks' lists empty. The unit's track reset (0x24a29a) clears only their counts: a key held through the switch
      is then dead for one press. */
   memset(u->cpu.count, 0, sizeof u->cpu.count);
   memset(u->cpu.in, 0, sizeof u->cpu.in);
   memset(u->cpu.top, -1, sizeof u->cpu.top);
   memset(u->cpu.low, -1, sizeof u->cpu.low);
   memset(u->cpu.high, -1, sizeof u->cpu.high);
   u->poly = on;
   u->poly_track = track;
   u->cpu.poly = on;
   u->cpu.poly_track = track;
   for (int t = 0; t < SU_TRACKS; ++t) m6_transpose(&u->cpu, t);   /* each voice takes the poly track's transpose, or its own again (0x24a596) */
}

/* Latch the CPU words on the input timeline, after this sample's events.
 * Initialize at time zero. Start the regular 48-sample clock on block 1
 * to match Monomodule One's FX phase after its 80-block warm-up. */
static void su_capture(Super *u) {
   SuBlock *p = &u->pipe[u->captured % SU_PIPE];
   const bool frame_start = p->frame_start = u->captured == 0 || u->captured % 3 == 1;
   if (frame_start) { su_cpu_sync(u); su_poly_sync(u); su_scene_sync(u); su_pattern_sync(u); su_joy_sync_all(u); }
   if (frame_start && u->track[0]->seq.pat != u->pat_played) {   /* another pattern began: its kit, if it names one (0x233dc0, 0x23913c) */
      const int kit = atomic_load_explicit(&u->pat_kit[u->pat_played = u->track[0]->seq.pat], memory_order_relaxed);
      if (kit != SU_NO_KIT) {
         atomic_store(&u->kit_wanted, kit);
         if (u->host->request_callback) u->host->request_callback(u->host);
      }
   }
   int32_t (*w)[MT_WORDS] = p->w;
   const int env = frame_start ? u->cpu.env : 0, env_a = frame_start ? u->cpu.env_a : 0;   /* MULTI ENV's commands: one frame carries them (0x247dbe) */
   if (frame_start) u->cpu.env = u->cpu.env_a = 0;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int track = u->poly ? u->poly_track : t;
      Plugin *s = p->owner[t] = u->track[track];
      Voice *v = p->voice[t] = &s->voice[u->poly ? t : 0];
      if (frame_start) {   /* PORTAMENTO ONLY LEGATO's flag: a note sets it, the frame's slew ends it */
         v->cpu.no_port = u->cpu.no_port[t];
         /* POLY at power-on: all six voices wait for their own first trig.
          * A quick assignment is for switching POLY on while running. */
         if (!u->captured && u->poly) v->quick = false;
         control_frame(s, v, &p->init[t]);
         u->cpu.no_port[t] = v->cpu.no_port;
      }
      memcpy(w[t], v->cpu.block, sizeof w[t]);
      w[t][W_ROUTE] = (int32_t)(((uint32_t)w[t][W_ROUTE] & (MT_LP_KEY | MT_HP_KEY)) | su_route(u, track));
      for (int k = 0; k < 4; ++k) w[t][W_MATK + k] = (int32_t)lrint(su_value(u, SU_MENV + k)) << 16;
      w[t][W_MPORT] = (int32_t)u->kit_now[XK_PAGES + 64 + 4] << 16;   /* Mono Extra: MULTI ENV's PORT, the glide of a sequence's transpose (the kit's page 8) */
      w[t][W_TRN] = u->cpu.trn[track];   /* Mono Extra: a played sequence's transpose (mono_extra_start.h) */
      w[t][W_MCMD] = t < MK_TRACKS ? env : env_a;
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      p->voice[t]->cpu.block[W_NOTE] = p->voice[t]->cpu.block[W_FTRIG] = 0;   /* one-shots: only the frame's first block carries them */
      Plugin *s = u->track[t];
      if (!frame_start || (u->poly && t != u->poly_track)) continue;
      publish_lfos(s);
      if (s->queued) { memset(s->queue, QUEUE_NONE, sizeof s->queue); s->queued = false; }
   }
   u->captured++;
}

/* The ADC block corresponding to those words is now complete. */
static void su_render(Super *u) {
   SuBlock *p = &u->pipe[u->rendered++ % SU_PIPE];
   int32_t (*w)[MT_WORDS] = p->w, bus[3][MK_BUS];
   for (int t = 0; t < SU_TRACKS; ++t) {
      Voice *v = p->voice[t];
      if (p->frame_start) apply_init(p->owner[t], v, &p->init[t], w[t]);
      memcpy(v->track.ext, u->ext, sizeof u->ext);
      (t < MK_TRACKS ? u->six.b.track : u->six.a.track)[t % MK_TRACKS] = &v->track;
   }
   /* Mono Extra: a kernel's first track is sent the other kernel's last track's pitch (the OS peeks its X:$701), which SID's and
    * WAVE's PRCH follow there: track 1 hears track 6, track 4 track 3. Taken a block late; the OS's own timing is not traced. */
   w[0][39] = u->six.a.track[MK_TRACKS - 1]->pitch;
   w[MK_TRACKS][39] = u->six.b.track[MK_TRACKS - 1]->pitch;
   m6_block(&u->six, (const int32_t (*)[MT_WORDS])w, u->adc, bus);
   if (u->extra) {   /* Mono Extra: each track's level, for the editor's meters, until mx_ui_panel takes it */
      for (int t = 0; t < SU_TRACKS; ++t)
         for (int c = 0; c < 2; ++c) {
            const MonoKernel *k = t < MK_TRACKS ? &u->six.b : &u->six.a;
            const uint32_t pk = (uint32_t)k->peak[t % MK_TRACKS][c];
            uint32_t was = atomic_load_explicit(&u->meter_peak[t][c], memory_order_relaxed);
            while (pk > was && !atomic_compare_exchange_weak_explicit(&u->meter_peak[t][c], &was, pk, memory_order_relaxed, memory_order_relaxed)) {}
            atomic_fetch_add_explicit(&u->meter_sq[t][c], k->sq[t % MK_TRACKS][c], memory_order_relaxed);
         }
      atomic_fetch_add_explicit(&u->meter_n, MT_FRAMES, memory_order_relaxed);
   }
#ifdef MT_CHECK
   if (mt_super_hook) mt_super_hook((const int32_t (*)[MT_WORDS])w, u->adc, (const int32_t (*)[MK_BUS])bus);
#endif
   for (int b = 0; b < 3; ++b)
      for (int i = 0; i < MK_BUS; ++i) u->out[b][i & 1][i >> 1] = bus[b][i] / 8388608.0;
}

static void su_collect(Super *u, const double in[2]) {
   for (int c = 0; c < 2; ++c) {
      u->adc[2 * u->pos + c] = word_of(in[c]);
      u->ext[c][u->pos] = u->ext_last[c];
      u->ext_last[c] = u->adc[2 * u->pos + c];
   }
   if (++u->pos != MT_FRAMES) return;
   u->pos = 0;
   su_render(u);
   if (!u->direct)
      for (int b = 0; b < 3; ++b)
         for (int i = 0; i < MT_FRAMES; ++i)
            rs_push(&u->down[b], (Frame){{u->out[b][0][i], u->out[b][1][i]}});
}

static void su_frame(Super *u, const double in[2], double out[3][2]) {
   if (u->direct) {
      if (!u->captured || (u->pos == MT_FRAMES - 1 && u->captured == u->rendered)) su_capture(u);
      for (int b = 0; b < 3; ++b) { out[b][0] = u->out[b][0][u->pos]; out[b][1] = u->out[b][1][u->pos]; }
      su_collect(u, in);
      return;
   }
   rs_push(&u->up, (Frame){{in[0], in[1]}});
   /* The same sample position as rs_ready, without the FIR lookahead.
    * Capture the controls now, render only when real input is available. */
   const uint64_t last = (u->captured + 1) * MT_FRAMES - 1;
   if (!u->captured || (int64_t)floor((double)last * u->up.ratio) <= u->up.last) su_capture(u);
   while (rs_ready(&u->up)) {
      const Frame f = rs_pop(&u->up);
      su_collect(u, f.x);
   }
   /* The offset covers both FIRs and a complete input block, including
    * startup where negative indices in rs_pop read as silence. */
   for (int b = 0; b < 3; ++b) {
      const Frame f = rs_pop(&u->down[b]);
      out[b][0] = f.x[0];
      out[b][1] = f.x[1];
   }
}

/* The editor's machine picks to the host: a whole gesture each, so they are edits it can undo. */
static void su_ui_flush(Super *u, const clap_output_events_t *out) {
   if (!out || !out->try_push) return;
   for (int t = 0; t < SU_TRACKS; ++t) {
      if (!(atomic_load_explicit(&u->told, memory_order_acquire) >> t & 1)) continue;
      const clap_id id = (clap_id)(SU_OWN + SU_PER * t + SU_MACHINE);
      const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, su_value(u, SU_PER * t + SU_MACHINE)};
      if (!push_gesture(out, CLAP_EVENT_PARAM_GESTURE_BEGIN, (int)id) || !out->try_push(out, &e.header)
          || !push_gesture(out, CLAP_EVENT_PARAM_GESTURE_END, (int)id)) return;   /* a full queue: again at the next flush */
      atomic_fetch_and_explicit(&u->told, (uint8_t)~(1u << t), memory_order_acq_rel);
   }
   for (int i = 0; i < 3; ++i) {   /* a track's own pattern parameter became SUPER's */
      if (!(atomic_load_explicit(&u->pat_told, memory_order_acquire) >> i & 1)) continue;
      const clap_id id = (clap_id)(SU_OWN + SU_PAT_BANK + i);
      const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, su_value(u, SU_PAT_BANK + i)};
      if (!push_gesture(out, CLAP_EVENT_PARAM_GESTURE_BEGIN, (int)id) || !out->try_push(out, &e.header)
          || !push_gesture(out, CLAP_EVENT_PARAM_GESTURE_END, (int)id)) return;
      atomic_fetch_and_explicit(&u->pat_told, (uint8_t)~(1u << i), memory_order_acq_rel);
   }
}

static void su_reset(Super *u) {
   MonoTrack *at[SU_TRACKS];
   for (int t = 0; t < SU_TRACKS; ++t) {
      reset(u->track[t]);
      at[t] = &u->track[t]->voice[0].track;
   }
   m6_reset(&u->six, at);
   u->captured = u->rendered = 0;
   u->pos = 0;
   m6_host_reset(&u->cpu);
   memset(u->pos_set, -1, sizeof u->pos_set);
   memset(u->trig_set, -1, sizeof u->trig_set);
   memset(u->mute_set, 0, sizeof u->mute_set);
   memset(u->joy, 0, sizeof u->joy);
   u->linked = false;   /* SUPER's pattern goes to the tracks again */
   for (int t = 0; t < SU_TRACKS; ++t) { u->cpu.seq_held[t] = u->track[t]->seq_held; u->cpu.seq_n[t] = &u->track[t]->seq_nheld; }
   u->poly = false;
   u->poly_track = 0;
   for (int t = 0; t < SU_TRACKS; ++t) set_value(u->track[t], P_POLY, 0);
   su_cpu_sync(u);
   su_poly_sync(u);
   memset(u->adc, 0, sizeof u->adc);
   memset(u->ext, 0, sizeof u->ext);
   memset(u->ext_last, 0, sizeof u->ext_last);
   memset(u->out, 0, sizeof u->out);
   rs_reset(&u->up);
   for (int b = 0; b < 3; ++b) rs_reset(&u->down[b]);
}

static void su_free(Super *u) {
   free(u->up.kernel);
   u->up.kernel = NULL;
   for (int b = 0; b < 3; ++b) { free(u->down[b].kernel); u->down[b].kernel = NULL; }
}

static bool su_init(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) plug_init(&u->track[t]->plugin);
   return true;
}
static void su_destroy(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   for (int t = 0; t < SU_TRACKS; ++t) plug_destroy(&u->track[t]->plugin);
   su_free(u);
   for (int k = 0; k < UI_PATTERNS; ++k) free(u->pat_raw[k]);
   free(u->clip_raw);
   free(u);
}
static bool su_activate(const clap_plugin_t *p, double rate, uint32_t min, uint32_t max) {
   (void)min; (void)max;
   Super *u = p->plugin_data;
   if (u->active || !isfinite(rate) || rate < 8000 || rate > 768000) return false;
   u->direct = rate == NATIVE;
   if (!u->direct) {
      bool ok = rs_prepare(&u->up, rate, NATIVE);
      for (int b = 0; b < 3; ++b) ok = ok && rs_prepare(&u->down[b], NATIVE, rate);
      if (!ok) { su_free(u); return false; }
   }
   for (int t = 0; t < SU_TRACKS; ++t) { u->track[t]->rate = rate; u->track[t]->direct = true; }
   su_reset(u);
   u->active = true;
   /* Reference the stereo path through tracks 1-3. Its two-block transfer
    * stays in m6_block. Keep one report for all machines and routing changes.
    * The fractional part of the wait belongs in the output converter. */
   uint32_t latency = MT_FRAMES + SU_TRANSFER;
   if (!u->direct) {
      latency = u->up.half + (uint32_t)ceil((u->down[0].half + latency) * rate / NATIVE);
      for (int b = 0; b < 3; ++b) u->down[b].offset = latency * NATIVE / rate - SU_TRANSFER;
   }
   if (latency != u->latency) {
      u->latency = latency;
      const clap_host_latency_t *hl = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_LATENCY) : NULL;
      if (hl && hl->changed) hl->changed(u->host);
   }
   return true;
}
static void su_deactivate(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   su_free(u);
   u->active = false;
}
static void su_plug_reset(const clap_plugin_t *p) { su_reset(p->plugin_data); }

/* A note through the unit's handler, then what it makes of it to the tracks: a note from outside as a host's note to a
 * track alone (the editor learns it), one passed on by TRIG POS with the track's MIDI TRIGS, the sequencer's with all three. */
static void mx_arp_out(Super *u);   /* in mono_extra_out.h */
static void su_deliver(Super *u, const M6Msg *m, int n) {
   if (n > M6_OUT) n = M6_OUT;
   for (int i = 0; i < n; ++i) {
      Plugin *s = u->track[m[i].track];
      const bool outside = (m[i].src & 7) == 0;
      u->msg = &m[i];
      if (m[i].on == M6_CUT) {   /* a mute: the envelope's release, the keys as they are; in POLY the voice in the track's place */
         Voice *v = u->poly ? &u->track[u->poly_track]->voice[m[i].track] : &s->voice[0];
         v->pending = (v->pending & ~(unsigned)PEND_ON) | PEND_OFF;
         v->gate = false;
      } else if (m[i].on == M6_PITCH) s->voice[0].note = m[i].key;   /* an arpeggiator with a trig switch off: the pitch alone */
      else if (m[i].on == M6_TRIGS)                                  /* and the trigs that are on */
         voice_trig(&s->voice[0], (m[i].key & M6_AMP ? PEND_ON : 0u) | (m[i].key & M6_FILT ? PEND_FILT : 0u) | (m[i].key & M6_LFO ? PEND_LFO : 0u));
      else if (m[i].on) {   /* the note as it came: the track's list has the transposed one already (su_voice_on) */
         if (outside) note_on(s, m[i].raw, m[i].vel);
         else note_play(s, m[i].raw, m[i].vel, m[i].src == M6_SRC_SEQ || m[i].src == M6_SRC_ARP ? PEND_ON | PEND_FILT | PEND_LFO : midi_trigs(s));
      } else if (outside) host_off(s, m[i].raw);
      else note_off(s, m[i].raw);
   }
   u->msg = NULL;
   mx_arp_out(u);   /* Mono Extra: what the arpeggiators sent to MIDI out meanwhile */
}
static bool mx_note_in(Super *u, int channel, int key, int vel, int src);   /* in mono_extra_rec.h */
static void su_note(Super *u, int channel, int key, int vel, int src) {
   M6Msg m[M6_OUT];
   if (mx_note_in(u, channel, key, vel, src)) return;   /* Mono Extra: LIVE RECORDING takes a note from outside */
   su_deliver(u, m, m6_note(&u->cpu, channel, key, vel, src, m, 0));
}
static void su_seq_note(void *super, Plugin *s, int key, int vel) {
   Super *u = super;
   if (u->track[0]->seq.pat != u->scene_at) su_scene_sync(u);   /* a new pattern's transposes before its first notes (0x233dfc) */
   su_note(u, s->base / SU_STRIDE, key, vel, M6_SRC_SEQ);
}
/* The list a voice's notes are in: the track's, in POLY the one of the kernel track the voice plays on. */
static int su_list(const Plugin *s, const Voice *v) { return s->poly ? (int)(v - s->voice) : s->base / SU_STRIDE; }
/* What the track's list makes of a note: the handler has asked it already, but in POLY, where the allocator picks the voice. */
/* key: the note as it came in, the note the track plays out (TRANSPOSE). */
static int su_voice_on(void *super, const Plugin *s, const Voice *v, int *key) {
   Super *u = super;
   if (u->msg && u->msg->r != M6_LATER) { *key = u->msg->key; return u->msg->r; }
   const int list = su_list(s, v), note = m6_moved(&u->cpu, list, *key);   /* POLY: each voice transposes, as the allocator's replay does */
   if (note < 0) return 0;
   /* and takes the played sequence's transpose (word 34) with the sequencer's note, or an arpeggiator's that the sequencer fed; any other ends it */
   if (u->msg) u->cpu.trn[list] = u->msg->src == M6_SRC_SEQ || (u->msg->src == M6_SRC_ARP && u->cpu.arp_seq) ? u->cpu.seq_tr[list] * 2048 / 12 : 0;
   *key = note;
   return m6_voice_on(&u->cpu, list, note);
}
static int su_voice_off(void *super, const Plugin *s, const Voice *v, int key, int *back) {
   Super *u = super;
   if (u->msg && u->msg->r != M6_LATER) { *back = u->msg->back; return u->msg->r; }
   const int note = m6_moved(&u->cpu, su_list(s, v), key);
   return note < 0 ? 0 : m6_voice_off(&u->cpu, su_list(s, v), note, back);
}
/* Swing: how late a step of the track's pattern runs, in steps: the pattern's amount if the step is in the track's mask. */
static double su_swing(void *super, const Plugin *s, int step) {
   const Super *u = super;
   const int k = s->seq.pat;
   if (!(atomic_load_explicit(&u->swing[k][s->base / SU_STRIDE], memory_order_relaxed) >> step & 1)) return 0;
   return atomic_load_explicit(&u->scene[k][SU_SCENE_V10 - 1], memory_order_relaxed) / 50.0;
}
/* Slide: is the step in the track's slide track? With the pattern's swing, which the slide's length allows for. */
static bool su_slide(void *super, const Plugin *s, int step, int *amount, uint64_t *swing) {
   const Super *u = super;
   const int k = s->seq.pat, t = s->base / SU_STRIDE;
   *amount = atomic_load_explicit(&u->scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   *swing = atomic_load_explicit(&u->swing[k][t], memory_order_relaxed);
   return atomic_load_explicit(&u->slide[k][t], memory_order_relaxed) >> step & 1;
}
/* Mono Extra: a track's page was filled from a lower one as the pattern grew (0x23cb3a): the page's steps of its swing
 * and slide tracks are ORed in too (seen on the unit). */
static void su_page_filled(void *super, const Plugin *s, int src, int dst) {
   Super *u = super;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed), t = s->base / SU_STRIDE;
   if (!u->extra) return;
   atomic_fetch_or(&u->swing[k][t], (atomic_load(&u->swing[k][t]) >> (16 * src) & 0xffff) << (16 * dst));
   atomic_fetch_or(&u->slide[k][t], (atomic_load(&u->slide[k][t]) >> (16 * src) & 0xffff) << (16 * dst));
}
static int su_seq_pitch(void *super, const Plugin *s, int note) { return m6_moved(&((Super *)super)->cpu, s->base / SU_STRIDE, note); }
static bool mx_song_muted(const Super *u, int t);   /* Mono Extra: a song row's mutes (mono_extra_song.h) */
/* Keys from outside are down on the track (0x2c02aa): its sequencer's notes and trigs wait (seq_step). */
static bool su_keys_held(void *super, const Plugin *s) { return ((Super *)super)->cpu.keys[s->base / SU_STRIDE] != 0; }
static bool su_arp_set(void *super, const Plugin *s) { const MonoSixHost *c = &((Super *)super)->cpu; return c->arp_set[c->pattern][s->base / SU_STRIDE].mode != 0; }
static bool su_muted(void *super, const Plugin *s) { return ((Super *)super)->cpu.mute[s->base / SU_STRIDE] != 0 || mx_song_muted(super, s->base / SU_STRIDE); }

/* A parameter event goes to its track with the track's own id; a note where the unit's handler sends it. */
static void su_event(Super *u, const clap_event_header_t *h) {
   if (!h || h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
   const bool is_value = h->type == CLAP_EVENT_PARAM_VALUE && h->size >= sizeof(clap_event_param_value_t);
   if (is_value || (h->type == CLAP_EVENT_PARAM_MOD && h->size >= sizeof(clap_event_param_mod_t))) {
      union { clap_event_param_value_t value; clap_event_param_mod_t mod; } e;
      memcpy(&e, h, is_value ? sizeof e.value : sizeof e.mod);
      const clap_id id = is_value ? e.value.param_id : e.mod.param_id;
      const bool linked = su_value(u, SU_PAT_LINK) >= 0.5;
      if (id >= SU_OWN) {
         const int k = (int)(id - SU_OWN);
         if (is_value && k < SU_PARAMS && isfinite(e.value.value)) su_set(u, k, e.value.value);
         if (!is_value && linked && (k == SU_PAT_BANK || k == SU_PAT_NUMBER)) {   /* its modulation is every track's */
            e.mod.param_id = k == SU_PAT_BANK ? P_BANK : P_NUMBER;
            for (int t = 0; t < SU_TRACKS; ++t) event(u->track[t], &e.mod.header);
         }
         return;
      }
      if (id % SU_STRIDE == P_POLY) return;   /* POLY is the unit's own six tracks: not within one of them */
      if (is_value) e.value.param_id = id % SU_STRIDE; else e.mod.param_id = id % SU_STRIDE;
      if (!is_value && linked && is_pattern((int)(id % SU_STRIDE))) {   /* one pattern for all six: so is a track's modulation of it */
         for (int t = 0; t < SU_TRACKS; ++t) event(u->track[t], &e.mod.header);
         return;
      }
      event(u->track[id / SU_STRIDE], &e.value.header);
      if (is_value && id % SU_STRIDE >= P_BANK) su_pattern_sync(u);
      return;
   }
   if (h->type == CLAP_EVENT_MIDI_SYSEX && h->size >= sizeof(clap_event_midi_sysex_t)) {
      const clap_event_midi_sysex_t *e = (const void *)h;
      su_sysex_in(u, e->buffer, e->size);
      return;
   }
   int channel, key = -1;   /* key: a note's, on or off */
   bool on = false;
   if ((h->type == CLAP_EVENT_NOTE_ON || h->type == CLAP_EVENT_NOTE_OFF) && h->size >= sizeof(clap_event_note_t)) {
      const clap_event_note_t *e = (const void *)h;
      channel = e->channel;
      key = e->key;
      on = h->type == CLAP_EVENT_NOTE_ON;
   } else if (h->type == CLAP_EVENT_MIDI && h->size >= sizeof(clap_event_midi_t)) {
      const clap_event_midi_t *e = (const void *)h;
      channel = e->data[0] & 0x0f;
      if ((e->data[0] & 0xe0) == 0x80) { key = e->data[1] & 0x7f; on = (e->data[0] & 0xf0) == 0x90 && e->data[2] > 0; }
   } else return;
   if (channel < 0) channel = 0;
   if (key < 0) {   /* the joystick: a pitch bend right and left, controller 1 up, controller 2 down */
      const clap_event_midi_t *e = (const void *)h;
      if (h->type != CLAP_EVENT_MIDI) return;
      if (mx_midi(u, e->data)) return;   /* Mono Extra: a program change */
      su_cpu_sync(u);
      if ((e->data[0] & 0xf0) == 0xe0) su_stick(u, channel, -1, (e->data[2] & 0x7f) * 2 + ((e->data[1] & 0x7f) >> 6));
      else if ((e->data[0] & 0xf0) == 0xb0 && (e->data[1] == 1 || e->data[1] == 2)) su_stick(u, channel, e->data[1] == 1 ? MT_JOY_U : MT_JOY_D, e->data[2] & 0x7f);
      else if ((e->data[0] & 0xf0) == 0xb0 && e->data[1] == 3 && channel < SU_TRACKS) {   /* controller 3 on a track's channel mutes it, 0 opens it (0x24bb50) */
         atomic_store_explicit(&u->value[SU_MUTE + channel], to_bits((e->data[2] & 0x7f) != 0), memory_order_relaxed);
         atomic_store(&u->stale, true);
         if (u->host->request_callback) u->host->request_callback(u->host);
         su_cpu_sync(u);
      }
      return;
   }
   int vel = 0;
   if (on) vel = h->type == CLAP_EVENT_MIDI ? ((const clap_event_midi_t *)(const void *)h)->data[2] & 0x7f
      : (int)lrint(clamp(isfinite(((const clap_event_note_t *)(const void *)h)->velocity) ? ((const clap_event_note_t *)(const void *)h)->velocity : 0, 0, 1) * 127);
   if (on && !vel) vel = 1;   /* a note-on stays one */
   su_cpu_sync(u);
   su_note(u, channel, key, vel, M6_SRC_MIDI);
}

static void mx_clock(Super *u, uint32_t frames, bool *playing, double *beat, double *per_frame);   /* in mono_extra_unit.h */
static void mx_out_tick(Super *u);   /* in mono_extra_out.h */
static void mx_out_flush(Super *u, const clap_output_events_t *out);
static clap_process_status su_process(const clap_plugin_t *p, const clap_process_t *pr) {
   Super *u = p->plugin_data;
   if (!u->active || !pr || pr->audio_outputs_count < 1) return CLAP_PROCESS_ERROR;
   for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
      const clap_audio_buffer_t *o = &pr->audio_outputs[b];
      if (o->channel_count < 2 || (!o->data32 && !o->data64)) return CLAP_PROCESS_ERROR;
   }
   bool playing = false;
   double beat = 0, per_frame = 0;
   for (int t = 0; t < SU_TRACKS; ++t) playing = process_begin(u->track[t], pr, &beat, &per_frame);
   mx_clock(u, pr->frames_count, &playing, &beat, &per_frame);   /* Mono Extra: the unit's own transport, when the host's is not followed */
   u->halt = false;
   const clap_input_events_t *ev = pr->in_events;
   const uint32_t count = ev && ev->size && ev->get ? ev->size(ev) : 0;
   uint32_t next = 0;
   for (uint32_t n = 0; n < pr->frames_count; ++n) {
      /* shortcut: no seq_ahead here, so a PATTERN change on the very sample its step starts is late by the unit's rule;
       * give each track its own view of the events if that matters. */
      u->frame = n;
      if (playing)
         for (int t = 0; t < SU_TRACKS; ++t)
            if (!u->halt && (!u->poly || t == u->poly_track)) seq_advance(u->track[t], (beat + n * per_frame) * 24.0, per_frame * 24.0);   /* POLY: the poly track's alone (0x2313c4) */
      for (; next < count; ++next) {
         const clap_event_header_t *h = ev->get(ev, next);
         if (h && h->time > n) break;
         su_event(u, h);
      }
      /* The arpeggiators' clock: the host's MIDI clocks while it plays, after the steps of the same clock as in the unit's
         clock routine; stopped, clocks of their own at the host's tempo, since the unit's clock never stops. */
      bool tick;
      if (playing) { const double c = floor((beat + n * per_frame) * 24.0); tick = c != u->arp_clock; u->arp_clock = c; }
      else { u->arp_clock = (u->arp_clock < 0 || u->arp_clock >= 1 ? 0 : u->arp_clock) + per_frame * 24.0; tick = u->arp_clock >= 1; }
      if (tick) {
         mx_out_tick(u);
         M6Msg m[M6_OUT];
         int k = 0;
         for (int t = 0; t < SU_TRACKS; ++t) if (u->cpu.arp[t].mode) k = m6_arp_clock(&u->cpu, t, m, k);
         su_deliver(u, m, k);
      }
      double x[2] = {0, 0}, y[3][2];
      if (pr->audio_inputs_count) {   /* a missing input is silence */
         const clap_audio_buffer_t *b = &pr->audio_inputs[0];
         for (uint32_t c = 0; c < 2 && c < b->channel_count; ++c)
            x[c] = b->data32 && b->data32[c] ? b->data32[c][n] : b->data64 && b->data64[c] ? b->data64[c][n] : 0;
      }
      su_frame(u, x, y);
      for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
         clap_audio_buffer_t *o = &pr->audio_outputs[b];
         for (int c = 0; c < 2; ++c)
            if (o->data32) o->data32[c][n] = (float)y[b][c]; else o->data64[c][n] = y[b][c];
      }
   }
   for (; next < count; ++next) su_event(u, ev->get(ev, next));
   for (int t = 0; t < SU_TRACKS; ++t) ui_flush(u->track[t], pr->out_events);
   su_ui_flush(u, pr->out_events);
   mx_out_flush(u, pr->out_events);   /* Mono Extra: the block's MIDI out */
   const uint32_t answer = atomic_load_explicit(&u->sx_out_size, memory_order_acquire);
   if (answer && pr->out_events && pr->out_events->try_push) {   /* a dump that was asked for: the host copies it */
      const clap_event_midi_sysex_t e = {{sizeof e, pr->frames_count ? pr->frames_count - 1 : 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_MIDI_SYSEX, 0}, 0, u->sx_out, answer};
      pr->out_events->try_push(pr->out_events, &e.header);
      atomic_store_explicit(&u->sx_out_size, 0, memory_order_release);
   }
   for (uint32_t b = 0; b < pr->audio_outputs_count; ++b) pr->audio_outputs[b].constant_mask = 0;
   return CLAP_PROCESS_CONTINUE;
}

/* ---- ports: the unit's input A/B and its outputs A/B, C/D, E/F ----------------- */

static uint32_t su_ports_count(const clap_plugin_t *p, bool input) { (void)p; return input ? 1 : 3; }
static bool su_ports_get(const clap_plugin_t *p, uint32_t i, bool input, clap_audio_port_info_t *port) {
   static const char *const out[3] = {"Out A/B", "Out C/D", "Out E/F"};
   if (i >= su_ports_count(p, input) || !port) return false;
   memset(port, 0, sizeof *port);
   port->id = i;
   snprintf(port->name, sizeof port->name, "%s", input ? "In A/B" : out[i]);
   port->flags = (i ? 0 : CLAP_AUDIO_PORT_IS_MAIN) | CLAP_AUDIO_PORT_SUPPORTS_64BITS | CLAP_AUDIO_PORT_REQUIRES_COMMON_SAMPLE_SIZE;
   port->channel_count = 2;
   port->port_type = CLAP_PORT_STEREO;
   port->in_place_pair = CLAP_INVALID_ID;
   return true;
}
static const clap_plugin_audio_ports_t su_ports = {su_ports_count, su_ports_get};

/* ---- parameters ---------------------------------------------------------------- */

static uint32_t su_params_count(const clap_plugin_t *p) { (void)p; return SU_TRACKS * NPARAM + SU_PARAMS; }
static bool su_params_info(const clap_plugin_t *p, uint32_t i, clap_param_info_t *pi) {
   const Super *u = p->plugin_data;
   if (i >= su_params_count(p) || !pi) return false;
   char name[sizeof pi->name], module[sizeof pi->module];
   if (i < SU_TRACKS * NPARAM) {
      const int t = (int)i / NPARAM, id = (int)i % NPARAM;
      if (!params_info(&u->track[t]->plugin, (uint32_t)id, pi)) return false;
      pi->id = (clap_id)(t * SU_STRIDE + id);
      if (id == P_POLY) pi->flags = CLAP_PARAM_IS_HIDDEN;
      snprintf(name, sizeof name, "%d %s", t + 1, pi->name);
      snprintf(module, sizeof module, "TRACK %d/%s", t + 1, pi->module);
      memcpy(pi->name, name, sizeof name);
      memcpy(pi->module, module, sizeof module);
      return true;
   }
   const int k = (int)i - SU_TRACKS * NPARAM, f = k % SU_PER;
   memset(pi, 0, sizeof *pi);
   pi->id = (clap_id)(SU_OWN + k);
   pi->max_value = su_hi(k);
   pi->default_value = su_def(k);
   /* all automatable, MACHINE and EDIT TRACK too: Bitwig lists no parameter that is not, and they have no other control yet */
   pi->flags = CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_REQUIRES_PROCESS | (su_hi(k) > 1 && !su_number(k) ? CLAP_PARAM_IS_ENUM : 0)
             | (k == SU_PAT_BANK || k == SU_PAT_NUMBER ? CLAP_PARAM_IS_MODULATABLE : 0);
   if (k >= SU_ARP) {
      static const char *const which[SU_ARP_PER] = {"MODE", "SPD", "PLAY", "OJMP", "RNGE", "LEN", "TRIG AMP", "TRIG FILT", "TRIG LFO"};
      snprintf(pi->name, sizeof pi->name, "%d ARP %s", (k - SU_ARP) / SU_ARP_PER + 1, which[su_arp(k)]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ARP", (k - SU_ARP) / SU_ARP_PER + 1);
   } else if (k == SU_SWING) {
      snprintf(pi->name, sizeof pi->name, "SWING");
      snprintf(pi->module, sizeof pi->module, "SUPER/PATTERN");
   } else if (k >= SU_JOY) {
      static const char *const which[3] = {"PAGE", "DEST", "ADD"};
      const int j = su_joy(k), t = (k - SU_JOY) / SU_JOY_PER + 1;
      if (j >= SU_JOY_MIRR) snprintf(pi->name, sizeof pi->name, "%d JOY MIRR %s", t, j == SU_JOY_MIRR ? "R/L" : "U/D");
      else snprintf(pi->name, sizeof pi->name, "%d JOY %c %d %s", t, "RLUD"[j / 6], j / 3 % 2 + 1, which[j % 3]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ASSIGN", t);
   } else if (k >= SU_ROUTING) {
      snprintf(pi->name, sizeof pi->name, "%s", su_own[k - SU_ROUTING]);
      snprintf(pi->module, sizeof pi->module, k >= SU_TR_TRACK ? "TRACK %d/TRANSPOSE" : k >= SU_PAT_BANK ? "SUPER/PATTERN" : k >= SU_MUTE ? "TRACK %d" : k >= SU_PORTA ? "TRACK %d/TRIG" : k >= SU_TRIG_POS ? "TRACK %d/ROUTING" : k >= SU_MULTI_CH && k < SU_POLY ? "SUPER/MULTI TRIG" : "SUPER",
               (k >= SU_TR_TRACK ? k - SU_TR_TRACK : k - SU_TRIG_POS) % SU_TRACKS + 1);
   } else {
      snprintf(pi->name, sizeof pi->name, "%d %s", k / SU_PER + 1, su_per[f]);
      snprintf(pi->module, sizeof pi->module, "TRACK %d/ROUTING", k / SU_PER + 1);
   }
   return true;
}
static bool su_params_get(const clap_plugin_t *p, clap_id id, double *v) {
   const Super *u = p->plugin_data;
   if (!v) return false;
   if (id >= SU_OWN) {
      if (id - SU_OWN >= SU_PARAMS) return false;
      *v = su_value(u, (int)(id - SU_OWN));
      return true;
   }
   return params_get(&u->track[id / SU_STRIDE]->plugin, id % SU_STRIDE, v);
}
static const char *su_name(int k, int v) {
   if (k == SU_ROUTING) return su_routing[v];
   static const char *const number[17] = {"OFF", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16"};
   static const char *const mode[4] = {"OFF", "KEY", "SID", "ADD"}, *const play[5] = {"TRUE", "UP", "DOWN", "CYCLE", "RND"};
   if (su_arp(k) == A_MODE) return mode[v];
   if (su_arp(k) == A_PLAY) return play[v];
   if (su_arp(k) >= A_TRIG) return v ? "ON" : "OFF";
   static const char *const page[9] = {"PTCH", "SYN", "AMP", "FILT", "EFX", "LFO1", "LFO2", "LFO3", "MIDI"};
   if (su_joy(k) >= SU_JOY_MIRR) return v ? "ON" : "OFF";
   if (su_joy(k) >= 0) return su_joy(k) % 3 ? number[v + 1] : page[v];
   static const char *const scale[4] = {"---", "FIX", "MAJ", "MIN"}, *const key[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
   if (k >= SU_TR_KEY) return key[v];
   if (k >= SU_TR_SCALE) return scale[v];
   static const char *const bank[8] = {"A", "B", "C", "D", "E", "F", "G", "H"};
   if (k == SU_PAT_BANK) return bank[v];
   if (k == SU_PAT_NUMBER) return number[v + 1];
   if (k == SU_PAT_NOW) return v ? "NOW" : "AT END";
   if (k == SU_PAT_LINK) return v ? "ALL TRACKS" : "PER TRACK";
   if (k >= SU_LEGATO) return v ? "ON" : "OFF";
   if (k >= SU_PORTA) return v ? "ALWAYS" : "ONLY LEGATO";
   if (k == SU_AUTO || k == SU_MULTI_CH || k >= SU_TRIG_POS) return number[v];
   if (k == SU_EDIT || k == SU_SPLIT_TRACK) return number[v + 1];
   if (k == SU_MULTI_MODE) return v == 1 ? "SPLIT KEY" : v == 2 ? "SEQ START" : v == 3 ? "SEQ TRNSP" : "ALL TRK";
   if (k == SU_POLY) return v ? "ON" : "OFF";
   return k % SU_PER == SU_MACHINE ? machines[v].name + strlen("Mono Track ") : k % SU_PER == SU_INPUT ? su_input[v] : v ? "ON" : "OFF";
}
/* One MIDI clock is 1/96 of a whole note. Keep unusual clock counts exact. */
static void su_clock_text(const Plugin *s, int clocks, char *out, size_t cap) {
   if (!clocks) { snprintf(out, cap, "instant"); return; }
   note_text(s, clocks / 96.0, false, out, cap);
   if (!strncmp(out, "\u2248", 3)) {
      int d = 96;
      while (clocks % d || 96 % d) --d;
      snprintf(out, cap, "%d/%d", clocks / d, 96 / d);
   }
}
static void su_key_text(int n, char *out, size_t cap) {
   static const char *const key[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
   snprintf(out, cap, "%s%d", key[n % 12], n / 12 - 1);
}
static MuKind su_units(const Super *u, int k, int32_t *side) {
   static const MuKind env[4] = {MU_ATK, MU_MFALL, MU_MSUS, MU_MFALL};
   if (k >= SU_MENV && k < SU_MENV + 4) return env[k - SU_MENV];
   const int j = su_joy(k);
   if (j >= 0 && j < SU_JOY_MIRR && j % 3 == 2 && lrint(su_value(u, k - 2)) == 0) {
      *side = knob_word(su_value(u, k - 1));
      return MU_ADD;
   }
   return MU_NONE;
}
static int su_clocks(const Super *u, int k) {
   return su_arp(k) == A_LEN ? 1 + (int)lrint(su_value(u, k - A_LEN + A_SPD)) : 1;
}
static void su_detail(const Super *u, int k, int n, char *out, size_t cap) {
   int32_t side = 0;
   const MuKind kind = su_units(u, k, &side);
   if (kind) mu_text(kind, mu_value(kind, n << 16, side), out, cap);
   else if (k == SU_SPLIT_KEY) su_key_text(n, out, cap);
   else if (su_arp(k) == A_SPD || su_arp(k) == A_LEN) su_clock_text(u->track[0], (n + 1) * su_clocks(u, k), out, cap);
   else if (su_arp(k) == A_RNGE) snprintf(out, cap, "%d oct", n + 1);
}
static bool su_params_to_text(const clap_plugin_t *p, clap_id id, double v, char *out, uint32_t cap) {
   const Super *u = p->plugin_data;
   if (!out || !cap) return false;
   if (id < SU_OWN) return params_to_text(&u->track[id / SU_STRIDE]->plugin, id % SU_STRIDE, v, out, cap);
   const int k = (int)(id - SU_OWN);
   if (k >= SU_PARAMS || !isfinite(v)) return false;
   if (k == SU_SWING) snprintf(out, cap, "%d%%", 50 + (int)lrint(clamp(v, 0, su_hi(k))));
   else if (su_number(k)) {
      const int n = (int)lrint(clamp(v, 0, su_hi(k)));
      char detail[32] = "", number[16];
      if (!mt_ui_precise_hidden()) su_detail(u, k, n, detail, sizeof detail);
      if (su_signed(k)) snprintf(number, sizeof number, "%+d", n - 64);
      else snprintf(number, sizeof number, "%d", n + su_plus1(k));
      if (*detail) snprintf(out, cap, "%s (%s)", number, detail);
      else snprintf(out, cap, "%s", number);
   } else snprintf(out, cap, "%s", su_name(k, (int)lrint(clamp(v, 0, su_hi(k)))));
   return true;
}
static bool su_params_from_text(const clap_plugin_t *p, clap_id id, const char *text, double *v) {
   const Super *u = p->plugin_data;
   if (!text || !v) return false;
   if (id < SU_OWN) return params_from_text(&u->track[id / SU_STRIDE]->plugin, id % SU_STRIDE, text, v);
   const int k = (int)(id - SU_OWN);
   if (k >= SU_PARAMS) return false;
   while (*text == ' ') ++text;
   if (su_number(k)) {
      int32_t side = 0;
      const MuKind kind = su_units(u, k, &side);
      if (kind && mu_typed(kind, text, side, v)) { *v = round(*v); return true; }
      if (k == SU_SPLIT_KEY && isalpha((unsigned char)*text)) {
         for (int i = 0; i <= 127; ++i) {
            char note[12];
            su_key_text(i, note, sizeof note);
            if (!strcasecmp(note, text)) { *v = i; return true; }
         }
         return false;
      }
      double whole;
      if ((su_arp(k) == A_SPD || su_arp(k) == A_LEN) && cycle_typed(u->track[0], text, &whole)) {
         const double n = round(whole * 96 / su_clocks(u, k)) - 1;
         if (!(n >= 0 && n <= su_hi(k))) return false;
         *v = n;
         return true;
      }
      char *end;
      const double x = strtod(text, &end) + (su_signed(k) ? 64 : k == SU_SWING ? -50 : su_plus1(k) ? -1 : 0);
      if (end == text || !isfinite(x) || x < 0 || x > su_hi(k)) return false;
      /* Accept the full display string. A rejected unit must not become a raw number. */
      while (*end == ' ') ++end;
      if ((kind || su_plus1(k)) && *end && *end != '(' && !(su_arp(k) == A_RNGE && !strcasecmp(end, "oct"))) return false;
      *v = lrint(x);
      return true;
   }
   for (int i = 0; i <= (int)su_hi(k); ++i)
      if (!strcasecmp(text, su_name(k, i))) { *v = i; return true; }
   return false;
}
static void su_params_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out) {
   Super *u = p->plugin_data;
   const uint32_t n = in && in->size && in->get ? in->size(in) : 0;
   for (uint32_t i = 0; i < n; ++i) {
      const clap_event_header_t *h = in->get(in, i);
      if (h && (h->type == CLAP_EVENT_PARAM_VALUE || h->type == CLAP_EVENT_PARAM_MOD)) su_event(u, h);
   }
   su_pattern_sync(u);
   for (int t = 0; t < SU_TRACKS; ++t) {
      seq_pattern(u->track[t]);
      ui_flush(u->track[t], out);
   }
   su_scene_sync(u);
   su_joy_sync_all(u);
   su_ui_flush(u, out);
}
static const clap_plugin_params_t su_params = {su_params_count, su_params_info, su_params_get, su_params_to_text, su_params_from_text, su_params_flush};

/* ---- state: "MTSU", a version, SUPER's own parameters, then each track's state behind its length. Version 1 (Mono Track
 * 0.24.0) has no AUTO TRACK CH and loads with it off, as it played; version 2 (Mono Super 0.1.0) has it and nothing after it,
 * and loads with MULTI TRIG CH off, as it played, and the rest as a new kit; version 3 (0.2.0, 0.3.0) lacks KIT > TRIG and
 * loads with a new kit's (PORTAMENTO ALWAYS, every legato trig on); version 4 (0.4.0) lacks the mutes; version 5 (0.5.0) lacks SUPER's
 * pattern and loads with PATTERNS at PER TRACK, each track's patterns its own as they played; version 6 (0.6.0) lacks
 * TRANSPOSE; version 7 has all: behind the parameters come the patterns' own settings, a record's size (which later
 * versions may make longer) and 128 records of TRANSPOSE's PAT, six TRACK, six SCALE, six KEY. Version 8 adds KIT
 * ASSIGN's joystick to the parameters; a version 7 loads with the bend as it played (each track's BEND its range) and
 * the two controllers moving nothing. Version 9 adds SWING and makes a pattern's record longer: the swing amount and
 * the six tracks' swing masks (a version 8 loads with no swing and the masks on every second step, as a cleared
 * pattern has them). Version 10 adds the six tracks' slide masks to the record (a version 9 loads with none). Version
 * 11 adds the arpeggiators: 54 parameters, and in the record their settings and rhythm tracks; the record's size is two
 * bytes from here on. A version 10 loads with every arpeggiator off. Version 12 adds the kit memory behind the tracks:
 * the number of the kit being played and how many kits follow, the image the parameters came from, then each kit that
 * was saved or received behind its number; an image is packed as a SysEx dump packs it, behind its packed size (two
 * bytes). A version 11 loads with no kit in the memory. Version 13 adds, behind the kits, each pattern's kit (128
 * bytes, 0xff none), then how many patterns' images follow and each image a pattern was received as, behind its number
 * and packed size. A version 12 loads with no pattern naming a kit. A state before version 4 was made
 * when a key let go retrigged the key held under it; from 0.4.0 that key sounds on with no trig, as on the unit. ------ */

typedef struct { uint8_t *at; uint64_t left; } SuBytes;
static int64_t su_write(const clap_ostream_t *st, const void *b, uint64_t size) {
   SuBytes *m = st->ctx;
   if (size > m->left) return -1;
   memcpy(m->at, b, size);
   m->at += size;
   m->left -= size;
   return (int64_t)size;
}
#define SU_HEAD (8 + 8 * SU_PARAMS)
#define SU_SCENES (2 + UI_PATTERNS * SU_RECORD)   /* version 7 on: a record's size (two bytes from version 11), then every pattern's record */
static bool su_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   const Super *u = p->plugin_data;
   uint8_t *head = calloc(1, SU_HEAD + SU_SCENES), *buf = malloc(4 + STATE_MAX);
   if (!head || !buf) { free(head); free(buf); return false; }
   memcpy(head, "MTSU\0\0\0\015", 8);   /* version 13 */
   head[SU_HEAD] = (uint8_t)(SU_RECORD & 0xff);
   head[SU_HEAD + 1] = (uint8_t)(SU_RECORD >> 8);
   for (int k = 0; k < UI_PATTERNS; ++k) {
      uint8_t *r = head + SU_HEAD + 2 + SU_RECORD * k;
      for (int i = 0; i < SU_SCENE; ++i)   /* the first twenty, then behind the masks the arpeggiators' */
         r[i < SU_SCENE_V10 ? i : SU_RECORD_V10 + i - SU_SCENE_V10] = (uint8_t)atomic_load_explicit(&u->scene[k][i], memory_order_relaxed);
      for (int t = 0; t < SU_TRACKS; ++t) {
         for (int b = 0; b < 8; ++b) {
            r[SU_SCENE_V10 + 8 * t + b] = (uint8_t)(atomic_load_explicit(&u->swing[k][t], memory_order_relaxed) >> (8 * b));
            r[SU_RECORD_V9 + 8 * t + b] = (uint8_t)(atomic_load_explicit(&u->slide[k][t], memory_order_relaxed) >> (8 * b));
         }
         for (int i = 0; i < 16; ++i) r[SU_RECORD - 16 * (SU_TRACKS - t) + i] = (uint8_t)atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
      }
   }
   for (int k = 0; k < SU_PARAMS; ++k)
      for (int b = 0; b < 8; ++b) head[8 + 8 * k + b] = (uint8_t)(to_bits(su_value(u, k)) >> (8 * b));
   bool ok = put(st, head, SU_HEAD + SU_SCENES);
   free(head);
   for (int t = 0; t < SU_TRACKS && ok; ++t) {
      SuBytes m = {buf + 4, STATE_MAX};
      const clap_ostream_t mem = {&m, su_write};
      ok = state_save_for(&u->track[t]->plugin, &mem, context);
      const uint32_t size = (uint32_t)(m.at - buf - 4);
      for (int b = 0; b < 4; ++b) buf[b] = (uint8_t)(size >> (8 * b));
      ok = ok && put(st, buf, 4 + size);
   }
   free(buf);
   /* the kit memory, from the main thread's side: the image the parameters came from as it is, not as they are now */
   static uint8_t packed[3 + MX_PACKED(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
   int count = 0;
   for (int k = 0; k < SU_KITS; ++k) count += u->kit_has[k];
   packed[0] = u->kit_at;
   packed[1] = (uint8_t)count;
   ok = ok && put(st, packed, 2);
   for (int k = -1; k < SU_KITS && ok; ++k) {
      if (k >= 0 && !u->kit_has[k]) continue;
      const int n = mx_pack(k < 0 ? u->kit_now : u->kit[k], MX_KIT_SIZE, packed + 3, runs);
      packed[0] = (uint8_t)k;
      packed[1] = (uint8_t)n;
      packed[2] = (uint8_t)(n >> 8);
      ok = put(st, packed + (k < 0), (uint64_t)n + 3 - (k < 0));
   }
   /* each pattern's kit, and the images the patterns were received as */
   static uint8_t links[UI_PATTERNS + 1], image[3 + MX_PACKED(MX_PATTERN_SIZE)], long_runs[2 * MX_PATTERN_SIZE];
   links[UI_PATTERNS] = 0;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      links[k] = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed);
      links[UI_PATTERNS] = (uint8_t)(links[UI_PATTERNS] + (u->pat_raw[k] != NULL));
   }
   ok = ok && put(st, links, sizeof links);
   for (int k = 0; k < UI_PATTERNS && ok; ++k) {
      if (!u->pat_raw[k]) continue;
      const int n = mx_pack(u->pat_raw[k], MX_PATTERN_SIZE, image + 3, long_runs);
      image[0] = (uint8_t)k;
      image[1] = (uint8_t)n;
      image[2] = (uint8_t)(n >> 8);
      ok = put(st, image, (uint64_t)n + 3);
   }
   return ok;
}
static void su_main(const clap_plugin_t *p);
static bool su_load_for(const clap_plugin_t *p, const clap_istream_t *st, uint32_t context) {
   Super *u = p->plugin_data;
   const uint64_t cap = SU_HEAD + 1 + UI_PATTERNS * 1023 + SU_TRACKS * (4 + (uint64_t)STATE_MAX) + 2 + (SU_KITS + 1) * (3 + MX_PACKED(MX_KIT_SIZE))
                      + UI_PATTERNS + 1 + UI_PATTERNS * (3 + (uint64_t)MX_PACKED(MX_PATTERN_SIZE));
   uint8_t *buf = malloc(cap + 1);   /* one more: a longer state is no state */
   uint64_t got = 0;
   while (buf && got < cap + 1) {
      const int64_t n = st && st->read ? st->read(st, buf + got, cap + 1 - got) : -1;
      if (n < 0) { free(buf); return false; }
      if (n == 0) break;
      got += (uint64_t)n;
   }
   const int count = buf && got >= 8 && buf[7] == 1 ? SU_PARAMS_V1 : buf && got >= 8 && buf[7] == 2 ? SU_PARAMS_V2 : buf && got >= 8 && buf[7] == 3 ? SU_PARAMS_V3 : buf && got >= 8 && buf[7] == 4 ? SU_PARAMS_V4 : buf && got >= 8 && buf[7] == 5 ? SU_PARAMS_V5 : buf && got >= 8 && buf[7] == 6 ? SU_PARAMS_V6 : buf && got >= 8 && buf[7] == 7 ? SU_PARAMS_V7 : buf && got >= 8 && buf[7] == 8 ? SU_PARAMS_V8 : buf && got >= 8 && buf[7] <= 10 ? SU_PARAMS_V10 : SU_PARAMS;
   _Static_assert(SU_PARAMS == SU_ARP + SU_ARP_PER * SU_TRACKS, "a parameter added: a count for the versions before it");
   const uint64_t params = 8 + 8 * (uint64_t)count;
   bool ok = buf && got >= params && got <= cap && !memcmp(buf, "MTSU\0\0\0", 7) && buf[7] >= 1 && buf[7] <= 13;
   /* the patterns' own settings, from version 7: a record's size, which may grow, then 128 records */
   /* a record's size is one byte up to version 10, two from 11 (low byte first) */
   const uint64_t wide = ok && buf[7] >= 11, record = ok && buf[7] >= 7 && got > params + wide ? buf[params] | (wide ? (uint64_t)buf[params + 1] << 8 : 0) : 0,
                  records = params + 1 + wide, head = params + (ok && buf[7] >= 7 ? 1 + wide + UI_PATTERNS * record : 0);
   static int8_t scene[UI_PATTERNS][SU_SCENE], rhythm[UI_PATTERNS][SU_TRACKS][16];   /* main thread only */
   static uint64_t swing[UI_PATTERNS][SU_TRACKS], slide[UI_PATTERNS][SU_TRACKS];
   memset(scene, 0, sizeof scene);
   memset(rhythm, 64, sizeof rhythm);
   /* versions 7 and 8 have TRANSPOSE's nineteen bytes a pattern; 9 the swing amount and masks too. What is not there
      is a cleared pattern's: no swing, the masks on every second step. */
   const int known = buf && got >= 8 && buf[7] >= 11 ? SU_SCENE : buf && got >= 8 && buf[7] >= 9 ? SU_SCENE_V10 : SU_SCENE_V10 - 1;
   ok = ok && got >= head && (buf[7] < 7 || record >= (uint64_t)(buf[7] >= 11 ? SU_RECORD : buf[7] == 10 ? SU_RECORD_V10 : buf[7] == 9 ? SU_RECORD_V9 : known));
   for (int k = 0; k < UI_PATTERNS; ++k) {
      for (int t = 0; t < SU_TRACKS; ++t) { swing[k][t] = 0xaaaaaaaaaaaaaaaaull; slide[k][t] = 0; }
      for (int i = SU_SCENE_V10; i < SU_SCENE; ++i) scene[k][i] = (int8_t)su_def(su_scene_param(i));   /* an arpeggiator not there is a cleared pattern's */
      if (!ok || !record) continue;
      const uint8_t *r = buf + records + record * k;
      for (int i = 0; i < known; ++i) {
         scene[k][i] = (int8_t)r[i < SU_SCENE_V10 ? i : SU_RECORD_V10 + i - SU_SCENE_V10];
         const int hi = (int)su_hi(su_scene_param(i));
         ok = ok && (su_signed(su_scene_param(i)) ? scene[k][i] >= -64 && scene[k][i] <= 63 : scene[k][i] >= 0 && scene[k][i] <= hi);
      }
      if (buf[7] < 9) continue;
      for (int t = 0; t < SU_TRACKS; ++t) {
         swing[k][t] = 0;
         for (int b = 0; b < 8; ++b) swing[k][t] |= (uint64_t)r[SU_SCENE_V10 + 8 * t + b] << (8 * b);
         for (int b = 0; b < 8 && buf[7] >= 10; ++b) slide[k][t] |= (uint64_t)r[SU_RECORD_V9 + 8 * t + b] << (8 * b);
         for (int i = 0; i < 16 && buf[7] >= 11; ++i) {
            rhythm[k][t][i] = (int8_t)r[SU_RECORD - 16 * (SU_TRACKS - t) + i];
            ok = ok && rhythm[k][t][i] >= -1;
         }
      }
   }
   uint64_t at = head, size[SU_TRACKS];
   double own[SU_PARAMS];
   for (int k = 0; k < SU_PARAMS; ++k) own[k] = k == SU_AUTO || k == SU_MULTI_CH || k == SU_PAT_LINK ? 0 : su_def(k);   /* what an older state lacks: its channels off, each track's patterns its own */
   for (int k = 0; k < count && ok; ++k) {
      uint64_t bits = 0;
      for (int b = 0; b < 8; ++b) bits |= (uint64_t)buf[8 + 8 * k + b] << (8 * b);
      own[k] = bits_to(bits);
      ok = isfinite(own[k]) && own[k] >= 0 && own[k] <= su_hi(k);
   }
   for (int t = 0; t < SU_TRACKS && ok; ++t) {   /* whole before any of it is taken */
      ok = got - at >= 4;
      if (!ok) break;
      size[t] = buf[at] | (uint64_t)buf[at + 1] << 8 | (uint64_t)buf[at + 2] << 16 | (uint64_t)buf[at + 3] << 24;
      at += 4;
      ok = size[t] >= 8 && got - at >= size[t] && !memcmp(buf + at, machines[(int)lrint(own[SU_PER * t + SU_MACHINE])].magic, 4);
      at += size[t];
   }
   /* the kit memory, from version 12; before it none */
   static uint8_t kit[SU_KITS][MX_KIT_SIZE], has[SU_KITS], now[MX_KIT_SIZE];   /* main thread only */
   memset(has, 0, sizeof has);
   su_kit_new(now, u->new_level);
   int kit_at = 0;
   if (ok && buf[7] >= 12) {
      ok = got - at >= 2 && buf[at] < SU_KITS && buf[at + 1] <= SU_KITS;
      const int count = ok ? buf[at + 1] : 0;
      kit_at = ok ? buf[at] : 0;
      at += 2;
      for (int j = -1, last = -1; j < count && ok; ++j) {   /* the image first, with no number */
         const int k = j < 0 ? -1 : got - at >= 1 ? buf[at] : SU_KITS;
         at += j >= 0;
         ok = k < SU_KITS && (j < 0 || k > last) && got - at >= 2;
         const uint64_t n = ok ? buf[at] | (uint64_t)buf[at + 1] << 8 : 0;
         ok = ok && got - at - 2 >= n && mx_unpack(buf + at + 2, (int)n, k < 0 ? now : kit[k], MX_KIT_SIZE) == MX_KIT_SIZE;
         if (ok && k >= 0) has[last = k] = 1;
         at += 2 + n;
      }
   }
   /* the patterns' kits and images, from version 13; before it none */
   uint64_t links = 0, images = 0;   /* where they are */
   static uint8_t scratch[MX_PATTERN_SIZE];
   if (ok && buf[7] >= 13) {
      ok = got - at >= UI_PATTERNS + 1 && buf[at + UI_PATTERNS] <= UI_PATTERNS;
      links = at;
      for (int k = 0; k < UI_PATTERNS && ok; ++k) ok = buf[at + k] < SU_KITS || buf[at + k] == SU_NO_KIT;
      const int count = ok ? buf[at + UI_PATTERNS] : 0;
      images = at += UI_PATTERNS + 1;
      for (int j = 0, last = -1; j < count && ok; ++j) {
         ok = got - at >= 3 && buf[at] < UI_PATTERNS && buf[at] > last;
         const uint64_t n = ok ? buf[at + 1] | (uint64_t)buf[at + 2] << 8 : 0;
         ok = ok && got - at - 3 >= n && mx_unpack(buf + at + 3, (int)n, scratch, MX_PATTERN_SIZE) == MX_PATTERN_SIZE;
         if (ok) last = buf[at];
         at += 3 + n;
      }
   }
   ok = ok && at == got;
   if (ok) {   /* from here on something is taken: a track's state that does not hold leaves the others loaded */
      for (int k = 0; k < UI_PATTERNS; ++k) {
         atomic_store_explicit(&u->pat_kit[k], links ? buf[links + k] : SU_NO_KIT, memory_order_relaxed);
         free(u->pat_raw[k]);
         u->pat_raw[k] = NULL;
      }
      for (uint64_t i = images, j = 0; links && j < buf[links + UI_PATTERNS]; ++j) {
         const uint64_t n = buf[i + 1] | (uint64_t)buf[i + 2] << 8;
         if ((u->pat_raw[buf[i]] = malloc(MX_PATTERN_SIZE))) mx_unpack(buf + i + 3, (int)n, u->pat_raw[buf[i]], MX_PATTERN_SIZE);
         i += 3 + n;
      }
      memcpy(u->kit, kit, sizeof kit);
      memcpy(u->kit_has, has, sizeof has);
      memcpy(u->kit_now, now, sizeof now);
      u->kit_at = (uint8_t)kit_at;
      at = head;
      for (int k = 0; k < SU_PARAMS; ++k) atomic_store_explicit(&u->value[k], to_bits(own[k]), memory_order_relaxed);
      for (int k = 0; k < UI_PATTERNS; ++k)
         for (int i = 0; i < SU_SCENE; ++i) atomic_store_explicit(&u->scene[k][i], scene[k][i], memory_order_relaxed);
      for (int k = 0; k < UI_PATTERNS; ++k)
         for (int t = 0; t < SU_TRACKS; ++t) {
            atomic_store_explicit(&u->swing[k][t], swing[k][t], memory_order_relaxed);
            atomic_store_explicit(&u->slide[k][t], slide[k][t], memory_order_relaxed);
            for (int i = 0; i < 16; ++i) atomic_store_explicit(&u->rhythm[k][t][i], rhythm[k][t][i], memory_order_relaxed);
         }
      for (int t = 0; t < SU_TRACKS; ++t) {
         set_machine(u->track[t], (int)lrint(own[SU_PER * t + SU_MACHINE]));
         ok = state_take(u->track[t], buf + at + 4, size[t], context) && ok;
         at += 4 + size[t];
         if (buf[7] >= 8) continue;   /* before 0.8.0: the bend had the track's BEND as its range, the controllers did nothing */
         const int j = SU_JOY + SU_JOY_PER * t;
         atomic_store_explicit(&u->value[j + 1], to_bits(value(u->track[t], P_BEND)), memory_order_relaxed);
         atomic_store_explicit(&u->value[j + 12 + 2], to_bits(64), memory_order_relaxed);
         atomic_store_explicit(&u->value[j + 18 + 2], to_bits(64), memory_order_relaxed);
      }
      atomic_store(&u->pat_fresh, true);
      atomic_store(&u->scene_fresh, true);
      atomic_store(&u->joy_fresh, true);
      atomic_store(&u->changed, true);
      su_main(p);
   }
   free(buf);
   return ok;
}
static bool su_save(const clap_plugin_t *p, const clap_ostream_t *st) { return su_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool su_load(const clap_plugin_t *p, const clap_istream_t *st) { return su_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t su_state = {su_save, su_load};
static const clap_plugin_state_context_t su_state_context = {su_save_for, su_load_for};

/* ---- remote controls: each track's eight pages ------------------------------------ */

static uint32_t su_remote_count(const clap_plugin_t *p) { (void)p; return SU_TRACKS * 8; }
static bool su_remote_get(const clap_plugin_t *p, uint32_t i, clap_remote_controls_page_t *page) {
   const Super *u = p->plugin_data;
   const Plugin *s = i < su_remote_count(p) ? u->track[i / 8] : NULL;
   if (!s || !remote_get(&s->plugin, i % 8, page)) return false;
   snprintf(page->section_name, sizeof page->section_name, "%u %s", i / 8 + 1, machines[s->machine].name + strlen("Mono Track "));
   page->page_id = i;
   for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k)
      if (page->param_ids[k] == P_POLY) page->param_ids[k] = CLAP_INVALID_ID;   /* hidden here */
      else if (page->param_ids[k] != CLAP_INVALID_ID) page->param_ids[k] += (i / 8) * SU_STRIDE;
   return true;
}
static const clap_plugin_remote_controls_t su_remote = {su_remote_count, su_remote_get};
static uint32_t su_latency_get(const clap_plugin_t *p) { return ((const Super *)p->plugin_data)->latency; }
static const clap_plugin_latency_t su_latency = {su_latency_get};

/* ---- the editor: the one of the track EDIT TRACK names ----------------------------- */

#ifndef MT_CHECK
static const clap_plugin_t *su_shown(const clap_plugin_t *p) { const Super *u = p->plugin_data; return &u->track[u->shown]->plugin; }
static bool su_gui_create(const clap_plugin_t *p, const char *api, bool floating) {
   Super *u = p->plugin_data;
   if (u->gui) return false;
   u->shown = (int)lrint(su_value(u, SU_EDIT));
   u->gui = gui_create(su_shown(p), api, floating);
   return u->gui;
}
static void su_gui_destroy(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   gui_destroy(su_shown(p));
   u->gui = u->hidden = false;
   u->parent = NULL;
}
static bool su_gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { return gui_get_size(su_shown(p), w, h); }
static bool su_gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { return gui_adjust(su_shown(p), w, h); }
static bool su_gui_set_size(const clap_plugin_t *p, uint32_t w, uint32_t h) { return gui_set_size(su_shown(p), w, h); }
static bool su_gui_set_parent(const clap_plugin_t *p, const clap_window_t *w) {
   Super *u = p->plugin_data;
   if (!gui_set_parent(su_shown(p), w)) return false;
   u->parent = w->cocoa;
   return true;
}
static bool su_gui_show(const clap_plugin_t *p) { Super *u = p->plugin_data; u->hidden = false; return gui_show(su_shown(p)); }
static bool su_gui_hide(const clap_plugin_t *p) { Super *u = p->plugin_data; u->hidden = true; return gui_hide(su_shown(p)); }
static const clap_plugin_gui_t su_gui_ext = {
   gui_supported, gui_preferred, su_gui_create, su_gui_destroy, gui_set_scale, su_gui_get_size, gui_can_resize, gui_hints,
   su_gui_adjust, su_gui_set_size, su_gui_set_parent, gui_set_transient, gui_suggest_title, su_gui_show, su_gui_hide,
};
int mt_ui_track(const clap_plugin_t *p) { const Plugin *s = p->plugin_data; return s->super ? s->base / SU_STRIDE : -1; }
const char *mt_ui_machine_name(int m) { return m >= 0 && m < MT_MACHINES ? machines[m].name + strlen("Mono Track ") : NULL; }
void mt_ui_show_track(const clap_plugin_t *p, int t) {
   const Plugin *s = p->plugin_data;
   if (s->super && t >= 0 && t < SU_TRACKS) su_set(s->super, SU_EDIT, t);
}
void mt_ui_set_machine(const clap_plugin_t *p, int m) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || m < 0 || m >= MT_MACHINES) return;
   su_set(u, SU_PER * (s->base / SU_STRIDE) + SU_MACHINE, m);
   atomic_fetch_or_explicit(&u->told, (uint8_t)(1u << (s->base / SU_STRIDE)), memory_order_acq_rel);
   ui_request_flush(s);
}
/* A .syx file's bytes, from the editor: every message of the unit's in it is taken as from MIDI; how many were. A file
 * of one kit is that kit to play: it is loaded too. With more, the kit being played is loaded again if it was among
 * them. The editor is made anew a moment later, not within this call. */
int mt_ui_sysex_import(const clap_plugin_t *p, const uint8_t *bytes, size_t n) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   int taken = 0, kits = 0, last = -1;
   bool mine = false;
   if (!u) return 0;
   for (size_t i = 0; i < n; ++i) {
      if (bytes[i] != 0xf0) continue;
      size_t end = i + 1;
      while (end < n && bytes[end] != 0xf7 && bytes[end] != 0xf0) ++end;
      if (end >= n || bytes[end] != 0xf7 || end - i + 1 > SU_SYSEX_OUT) { i = end - 1; continue; }
      const int size = (int)(end - i + 1);
      if (su_sysex(u, bytes + i, size)) {
         ++taken;
         if (mx_id(bytes + i, size) == MX_KIT) { ++kits; last = bytes[i + 9]; mine |= last == u->kit_at; }
      }
      i = end;
   }
   if (kits == 1 || mine) su_kit_load(u, kits == 1 ? last : u->kit_at);
   if (taken) su_state_changed(u, "Import SysEx");
   return taken;
}
/* The kit being played as a dump (MX_MESSAGE(MX_KIT_SIZE) bytes at most): saved at its place in the memory first, as the
 * unit's own dump is of the memory. Its length. */
_Static_assert(MX_MESSAGE(MX_PATTERN_SIZE) <= MT_UI_SYSEX, "the editor's room for a dump");
int mt_ui_sysex_kit(const clap_plugin_t *p, uint8_t *out) {
   static uint8_t runs[2 * MX_KIT_SIZE];   /* main thread only */
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u) return 0;
   su_kit_save(u, u->kit_at);
   su_state_changed(u, "Save Kit");
   return mx_dump(MX_KIT, MX_KIT_VERSION, u->kit_at, u->kit[u->kit_at], MX_KIT_SIZE, out, runs);
}
/* The editor's pattern CPY and PST at PATTERNS = ALL TRACKS, where a pattern is one for the six: all six tracks' steps
 * and the pattern's own settings, swing and slide tracks, arpeggiators, kit and what it was received as, as the unit's
 * PATTERN COPY has it. False at PER TRACK: there the track shown's alone is copied, as before. Main thread. */
static bool su_copy_pattern(void *super, int k) {
   Super *u = super;
   if (su_value(u, SU_PAT_LINK) < 0.5) return false;
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      pat_save(s, k, s->ui.pat_clip, true);
      s->ui.pat_full = 1;
      u->clip_swing[t] = atomic_load_explicit(&u->swing[k][t], memory_order_relaxed);
      u->clip_slide[t] = atomic_load_explicit(&u->slide[k][t], memory_order_relaxed);
      for (int i = 0; i < 16; ++i) u->clip_rhythm[t][i] = atomic_load_explicit(&u->rhythm[k][t][i], memory_order_relaxed);
   }
   for (int i = 0; i < SU_SCENE; ++i) u->clip_scene[i] = atomic_load_explicit(&u->scene[k][i], memory_order_relaxed);
   u->clip_kit = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed);
   free(u->clip_raw);
   u->clip_raw = NULL;
   if (u->pat_raw[k] && (u->clip_raw = malloc(MX_PATTERN_SIZE))) memcpy(u->clip_raw, u->pat_raw[k], MX_PATTERN_SIZE);
   return u->clip_full = true;
}
static bool su_paste_pattern(void *super, int k) {
   Super *u = super;
   if (su_value(u, SU_PAT_LINK) < 0.5 || !u->clip_full) return false;   /* copied at PER TRACK: that one track's is pasted */
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      pat_load(&s->ui.pat[k], s->ui.pat_clip, MT_STEPS, 10, true, true);
      atomic_store_explicit(&u->swing[k][t], u->clip_swing[t], memory_order_relaxed);
      atomic_store_explicit(&u->slide[k][t], u->clip_slide[t], memory_order_relaxed);
      for (int i = 0; i < 16; ++i) atomic_store_explicit(&u->rhythm[k][t][i], u->clip_rhythm[t][i], memory_order_relaxed);
   }
   for (int i = 0; i < SU_SCENE; ++i) atomic_store_explicit(&u->scene[k][i], u->clip_scene[i], memory_order_relaxed);
   atomic_store_explicit(&u->pat_kit[k], u->clip_kit, memory_order_relaxed);
   if (u->clip_raw && !u->pat_raw[k]) u->pat_raw[k] = malloc(MX_PATTERN_SIZE);
   if (u->clip_raw && u->pat_raw[k]) memcpy(u->pat_raw[k], u->clip_raw, MX_PATTERN_SIZE);
   else { free(u->pat_raw[k]); u->pat_raw[k] = NULL; }
   atomic_store(&u->scale_fresh, true);
   atomic_store(&u->scene_fresh, true);
   return true;
}
/* A track's slide (0) or swing (1) track of the pattern its editor shows, a bit a step; and a step of it switched, an
 * undo step. */
uint64_t mt_ui_track_mask(const clap_plugin_t *p, int which) {
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed), t = s->base / SU_STRIDE;
   return !u ? 0 : atomic_load_explicit(which ? &u->swing[k][t] : &u->slide[k][t], memory_order_relaxed);
}
void mt_ui_track_toggle(const clap_plugin_t *p, int which, int step) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed), t = s->base / SU_STRIDE;
   if (!u || step < 0 || step >= UI_STEPS) return;
   atomic_fetch_xor_explicit(which ? &u->swing[k][t] : &u->slide[k][t], 1ull << step, memory_order_relaxed);
   mt_ui_pattern_changed(p, which ? "Swing Track" : "Slide Track");
}
/* The kit memory by number, 0-127: which kit is being played; that kit loaded (false if nothing was put there; the
 * editor is made anew soon after); the kit being played saved there. */
int mt_ui_kit(const clap_plugin_t *p) { const Plugin *s = p->plugin_data; return s->super ? ((const Super *)s->super)->kit_at : -1; }
bool mt_ui_kit_load(const clap_plugin_t *p, int n) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || n < 0 || n >= SU_KITS || !su_kit_load(u, n)) return false;
   su_state_changed(u, "Load Kit");
   return true;
}
bool mt_ui_kit_save(const clap_plugin_t *p, int n) {
   const Plugin *s = p->plugin_data;
   Super *u = s->super;
   if (!u || n < 0 || n >= SU_KITS) return false;
   su_kit_save(u, n);
   su_state_changed(u, "Save Kit");
   return true;
}
/* The pattern playing as a dump (MT_UI_SYSEX bytes at most): what it was received as, or a cleared pattern, with the six
 * tracks' pattern as it is now. Its length. */
int mt_ui_sysex_pattern(const clap_plugin_t *p, uint8_t *out) {
   static uint8_t mem[MX_PATTERN_SIZE], runs[2 * MX_PATTERN_SIZE];   /* main thread only */
   const Plugin *s = p->plugin_data;
   const Super *u = s->super;
   if (!u) return 0;
   const int k = atomic_load_explicit(&s->ui.cur, memory_order_relaxed);   /* the one the editor shows */
   su_pat_image(u, k, mem);
   return mx_dump(MX_PATTERN, MX_PATTERN_VERSION, k, mem, MX_PATTERN_SIZE, out, runs);
}
/* Another track, or the same with another machine, in the window that is open: its editor in place of the old one. */
static void su_show(Super *u, int t) {
   Plugin *old = u->track[u->shown], *s = u->track[t];
   u->shown = t;
   if (!u->gui) return;
   const uint32_t w = old->gui_w, h = old->gui_h;
   gui_destroy(&old->plugin);
   s->gui_w = w;
   s->gui_h = h;
   u->gui = gui_create(&s->plugin, CLAP_WINDOW_API_COCOA, false);
   if (!u->gui) return;
   if (u->parent) mt_gui_set_parent(s->gui, u->parent);
   if (u->hidden) mt_gui_hide(s->gui);
}
#endif

static void su_main(const clap_plugin_t *p) {
   Super *u = p->plugin_data;
   su_sysex_drain(u);
   const int kit = atomic_exchange(&u->kit_wanted, -1);
   if (kit >= 0 && kit != u->kit_at) su_kit_load(u, kit);   /* the kit of the pattern that began; nothing if none was put there */
   for (int t = 0; t < SU_TRACKS; ++t) plug_on_main(&u->track[t]->plugin);
   const clap_host_params_t *hp = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_PARAMS) : NULL;
   if (atomic_exchange(&u->stale, false) && hp && hp->rescan) hp->rescan(u->host, CLAP_PARAM_RESCAN_VALUES);
   if (!atomic_exchange(&u->changed, false)) return;
   if (hp && hp->rescan) hp->rescan(u->host, CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
   const clap_host_remote_controls_t *hr = u->host->get_extension ? u->host->get_extension(u->host, CLAP_EXT_REMOTE_CONTROLS) : NULL;
   if (hr && hr->changed) hr->changed(u->host);
#ifndef MT_CHECK
   su_show(u, (int)lrint(su_value(u, SU_EDIT)));
#endif
}

/* The unit's MIDI in and out: the out carries the dumps that were asked for. */
static uint32_t su_notes_count(const clap_plugin_t *p, bool input) { (void)p; (void)input; return 1; }
static bool su_notes_get(const clap_plugin_t *p, uint32_t i, bool input, clap_note_port_info_t *port) {
   if (input) return notes_get(p, i, input, port);
   if (i || !port) return false;
   memset(port, 0, sizeof *port);
   port->supported_dialects = port->preferred_dialect = CLAP_NOTE_DIALECT_MIDI;
   snprintf(port->name, sizeof port->name, "MIDI Out");
   return true;
}
static const clap_plugin_note_ports_t su_notes = {su_notes_count, su_notes_get};

static const void *su_extension(const clap_plugin_t *p, const char *id) {
   (void)p;
   if (!id) return NULL;
   if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &su_ports;
   if (!strcmp(id, CLAP_EXT_PARAMS)) return &su_params;
   if (!strcmp(id, CLAP_EXT_STATE)) return &su_state;
   if (!strcmp(id, CLAP_EXT_STATE_CONTEXT)) return &su_state_context;
   if (!strcmp(id, CLAP_EXT_REMOTE_CONTROLS) || !strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT)) return &su_remote;
   if (!strcmp(id, CLAP_EXT_LATENCY)) return &su_latency;
   if (!strcmp(id, CLAP_EXT_NOTE_PORTS)) return &su_notes;
#ifndef MT_CHECK
   if (!strcmp(id, CLAP_EXT_GUI)) return &su_gui_ext;
#endif
   return NULL;
}

static const char *const su_features[] = {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, NULL};
static const clap_plugin_descriptor_t su_descriptor = { .clap_version = CLAP_VERSION_INIT, .id = "works.reconstruction.monoextra",
   .name = "Mono Extra", .vendor = "Independent DSP", .url = "", .manual_url = "", .support_url = "", .version = MT_VERSION,
   .description = "Six Monomachine tracks on its two DSP kernels, with NEIBOR, the mix buses, AB=MIX and 6xMONO, ported from its code",
   .features = su_features };

static Plugin *plugin_new(const clap_host_t *host, int m);
static const clap_plugin_t *su_new(const clap_host_t *host) {
   Super *u = calloc(1, sizeof *u);
   if (!u) return NULL;
   u->host = host;
   for (int k = 0; k < SU_PARAMS; ++k) atomic_init(&u->value[k], to_bits(su_def(k)));
   atomic_init(&u->changed, false);
   atomic_init(&u->stale, false);
   for (int t = 0; t < SU_TRACKS; ++t) for (int c = 0; c < 2; ++c) { atomic_init(&u->meter_peak[t][c], 0); atomic_init(&u->meter_sq[t][c], 0); }
   atomic_init(&u->meter_n, 0);
   atomic_init(&u->pat_fresh, false);
   atomic_init(&u->scale_fresh, false);
   atomic_init(&u->scene_fresh, false);
   for (int k = 0; k < UI_PATTERNS; ++k) for (int i = 0; i < SU_SCENE; ++i) atomic_init(&u->scene[k][i], i < SU_SCENE_V10 ? 0 : (int8_t)su_def(su_scene_param(i)));
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t) for (int i = 0; i < 16; ++i) atomic_init(&u->rhythm[k][t][i], 64);
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t) { atomic_init(&u->swing[k][t], 0xaaaaaaaaaaaaaaaaull); atomic_init(&u->slide[k][t], 0); }
   u->scene_at = -1;
   for (int t = 0; t < SU_TRACKS; ++t) for (int j = 0; j < SU_JOY_PER; ++j) u->joy_set[t][j] = (int8_t)su_joy_def[j];
   atomic_init(&u->joy_fresh, false);
   atomic_init(&u->pat_told, 0);
   memset(u->scale, 0xff, sizeof u->scale);
   for (int i = 0; i < 3; ++i) u->pat_seen[i] = su_def(SU_PAT_BANK + i);   /* as the tracks have them: a track's own moved first is taken as the move, with no block run yet */
   u->linked = true;
   atomic_init(&u->told, 0);
   atomic_init(&u->sx_head, 0);
   atomic_init(&u->sx_tail, 0);
   atomic_init(&u->sx_out_size, 0);
   atomic_init(&u->kit_wanted, -1);
   for (int k = 0; k < UI_PATTERNS; ++k) atomic_init(&u->pat_kit[k], SU_NO_KIT);
   u->pat_played = -1;
   u->new_level = 90;
   su_kit_new(u->kit_now, u->new_level);
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t] = plugin_new(host, su_first[t]);
      if (!s) {
         while (t--) free(u->track[t]);
         free(u);
         return NULL;
      }
      s->base = t * SU_STRIDE;
      s->super = u;
      set_value(s, P_POLY, 0);
   }
   u->plugin = (clap_plugin_t){
      .desc = &su_descriptor, .plugin_data = u, .init = su_init, .destroy = su_destroy,
      .activate = su_activate, .deactivate = su_deactivate, .start_processing = plug_start,
      .stop_processing = plug_stop, .reset = su_plug_reset, .process = su_process,
      .get_extension = su_extension, .on_main_thread = su_main,
   };
   return &u->plugin;
}
