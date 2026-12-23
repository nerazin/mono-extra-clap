/* Mono Super: six Monomachine tracks on its two DSP kernels, one CLAP plug-in
 * (mono_track_super.h, at the end of this file). The code began as Mono Track's
 * (mono-track-clap), where each track is a plug-in of its own: eight around the
 * synth machines and seven around the FX machines, which take the host's audio
 * as the track's input (INP A+B) and RINGMOD's EXT from a sidechain. Here a
 * host is given the six-track plug-in alone; a single track is still a plug-in
 * to the tests (SINGLES, at the factory), and keeps Mono Track's machine names.
 *
 * mono_track.h is the track, a fixed-point port of OS 1.32B: machine, EQ,
 * filter + DIST, AMP, SRR, delay, LEVEL, the filter envelope and key tracking,
 * and the main CPU's knob slew and three LFOs. This file adds what surrounds a
 * track in a DAW:
 *  - the notes: one voice, the last note held wins; releasing it returns to
 *    the previous note still held (a new trig), or ends the note. POLY runs six
 *    whole tracks from the firmware's voice allocator;
 *  - a pattern of up to 64 steps on the host's transport, with trigs and
 *    parameter locks, and SCALE SETUP's length and speed;
 *  - a Cocoa editor (mono_track_gui.m);
 *  - every hardware data page as a page of Bitwig remote controls;
 *  - MIDI pitch bend, as KIT ASSIGN JOY R/L would send it (MIRR on, PAGE PTCH,
 *    ADD +63) with DEST as Bend Range;
 *  - sample-rate conversion when the host does not run at 44.1 kHz.
 * SPDX-License-Identifier: GPL-3.0-only */
#include <clap/clap.h>
#include <clap/ext/draft/undo.h>
#include <clap/ext/state-context.h>
#include <ctype.h>
#include <math.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "mono_track.h"
#include "mono_six.h"
#include "mono_six_host.h"
#include "mono_six_sysex.h"
#include "mono_track_units.h"
#include "mono_track_ui.h"

typedef struct {
   const char *id, *name, *magic;
   const char *label[8];
   unsigned char def[8];
   unsigned unused, bipolar;   /* knobs the machine does not read (hidden); knobs shown as value - 64, as the unit flags them */
} Machine;
static const Machine machines[MT_MACHINES] = {
   {"works.reconstruction.monoextra.sin", "Mono Track GND SIN", "MTSN", {"-", "-", "-", "-", "-", "-", "-", "TUNE"}, {0, 0, 0, 0, 0, 0, 0, 64}, 0x7f, 0x80},
   {"works.reconstruction.monoextra.nois", "Mono Track GND NOIS", "MTNS", {"ST", "RED", "STON", "-", "-", "-", "-", "TUNE"}, {0, 0, 0, 0, 0, 0, 0, 64}, 0x78, 0x80},
   {"works.reconstruction.monoextra.saw", "Mono Track SWAVE SAW", "MTSW", {"UNIL", "UNIW", "UNIX", "-", "SUBX", "SUB1", "SUB2", "TUNE"}, {0, 0, 0, 0, 0, 0, 0, 64}, 0x08, 0x80},
   {"works.reconstruction.monoextra.puls", "Mono Track SWAVE PULS", "MTPL", {"UNIL", "UNIW", "SUB1", "SUB2", "PW", "PWAD", "PWRS", "TUNE"}, {0, 0, 0, 0, 64, 0, 0, 64}, 0, 0x90},
   {"works.reconstruction.monoextra.ens", "Mono Track SWAVE ENS", "MTEN", {"PCH2", "PCH3", "PCH4", "WAVE", "PW", "CHRL", "CHRW", "TUNE"}, {63, 63, 63, 0, 64, 0, 127, 64}, 0, 0x90},
   {"works.reconstruction.monoextra.fmstat", "Mono Track FM+ STAT", "MTFS", {"1FRQ", "1FIN", "1ENV", "1FB", "2FRQ", "2VOL", "TONE", "TUNE"}, {60, 64, 80, 30, 80, 64, 98, 64}, 0, 0x82},
   {"works.reconstruction.monoextra.fmpar", "Mono Track FM+ PAR", "MTFP", {"1FRQ", "1ENV", "2FRQ", "2ENV", "3FRQ", "3ENV", "TONE", "TUNE"}, {60, 64, 80, 64, 102, 80, 98, 64}, 0, 0x80},
   {"works.reconstruction.monoextra.fmdyn", "Mono Track FM+ DYN", "MTFD", {"1FRQ", "1FEN", "1VOL", "1VEN", "2FRQ", "2ENV", "2FB", "TUNE"}, {64, 64, 64, 64, 74, 80, 30, 64}, 0, 0x8a},
   {"works.reconstruction.monoextra.thru", "Mono Track FX THRU", "MTTH", {"-", "-", "-", "-", "-", "-", "-", "INP"}, {0, 0, 0, 0, 0, 0, 0, 64}, 0x7f, 0},
   {"works.reconstruction.monoextra.reverb", "Mono Track FX REVERB", "MTRV", {"DEC", "DAMP", "GATE", "MIX", "HP", "LP", "-", "INP"}, {64, 2, 127, 32, 0, 127, 0, 64}, 0x40, 0},
   {"works.reconstruction.monoextra.chorus", "Mono Track FX CHORUS", "MTCH", {"DEL", "DEP", "SPD", "MIX", "FB", "WID", "LP", "INP"}, {64, 64, 64, 127, 0, 0, 127, 64}, 0, 0x80},
   {"works.reconstruction.monoextra.dynamix", "Mono Track FX DYNAMIX", "MTDX", {"ATK", "REL", "THRS", "MIX", "RAT", "GAIN", "RMS", "INP"}, {64, 64, 64, 127, 0, 0, 0, 64}, 0, 0x80},
   {"works.reconstruction.monoextra.ringmod", "Mono Track FX RINGMOD", "MTRM", {"WAVE", "EXT", "-", "MIX", "-", "-", "-", "INP"}, {0, 0, 0, 0, 0, 0, 0, 64}, 0x74, 0x80},
   {"works.reconstruction.monoextra.phaser", "Mono Track FX PHASER", "MTPH", {"CNTR", "DEP", "SPD", "MIX", "FB", "WID", "-", "INP"}, {64, 64, 64, 127, 45, 0, 127, 64}, 0x40, 0x91},
   {"works.reconstruction.monoextra.flanger", "Mono Track FX FLANGER", "MTFL", {"DEL", "DEP", "SPD", "MIX", "FB", "WID", "-", "INP"}, {64, 64, 64, 127, 45, 0, 127, 64}, 0x40, 0x90},
   {"works.reconstruction.monoextra.vo6", "Mono Track VO-6", "MTV6", {"VOC1", "VOC2", "V-SW", "VOIC", "CONS", "CLEN", "CVOL", "TUNE"}, {64, 64, 96, 0, 0, 64, 64, 64}, 0, 0x80},
   /* Mono Extra: SID and the DigiPRO machines, their names, defaults and flags from the OS's machine records (0x257fce + 0xb0 x its place) */
   {"works.reconstruction.monoextra.sid", "Mono Track SID 6581", "MTSD", {"PW", "PWAD", "PWRS", "WAVE", "MOD", "MSRC", "MFRQ", "TUNE"}, {0, 0, 96, 0, 0, 0, 64, 64}, 0, 0xc0},
   {"works.reconstruction.monoextra.wave", "Mono Track DPRO WAVE", "MTDW", {"WAVE", "WP", "WPM", "WPRS", "SYNC", "SFRQ", "-", "TUNE"}, {0, 0, 0, 96, 0, 0, 0, 64}, 0x40, 0x80},
   {"works.reconstruction.monoextra.bbox", "Mono Track DPRO BBOX", "MTDB", {"PTCH", "STRT", "-", "-", "RTRG", "RTIM", "-", "-"}, {64, 0, 0, 0, 0, 0, 0, 0}, 0xcc, 0},
   {"works.reconstruction.monoextra.ddrw", "Mono Track DPRO DDRW", "MTDD", {"WAV1", "MIX", "WAV2", "TIME", "BR1", "WID", "BR2", "TUNE"}, {0, 64, 0, 0, 0, 0, 0, 64}, 0, 0x82},
   {"works.reconstruction.monoextra.dens", "Mono Track DPRO DENS", "MTDE", {"PCH2", "PCH3", "PCH4", "WAVE", "-", "CHRL", "CHRW", "TUNE"}, {63, 63, 63, 0, 0, 0, 0, 64}, 0x10, 0x80},
   /* Mono Extra 0.10.0: GND GND, the machine that makes no sound; no knob of SYN is its own (the OS's record 0x257fce) */
   {"works.reconstruction.monoextra.gnd", "Mono Track GND GND", "MTGG", {"-", "-", "-", "-", "-", "-", "-", "-"}, {0, 0, 0, 0, 0, 0, 0, 0}, 0xff, 0},
};
static const char *const page_name[4] = {"SYN", "AMP", "FILT", "EFX"};
static const char *const knob_label[3][8] = {
   {"ATK", "HOLD", "DEC", "REL", "DIST", "VOL", "PAN", "PORT"},
   {"BASE", "WDTH", "HPQ", "LPQ", "ATK", "DEC", "BOFS", "WOFS"},
   {"EQF", "EQG", "SRR", "DTIM", "DSND", "DFB", "DBAS", "DWID"},
};
static const unsigned char knob_def[3][8] = {{0, 0, 64, 64, 64, 64, 64, 0}, {0, 127, 0, 0, 0, 32, 64, 64}, {64, 64, 0, 64, 64, 28, 0, 127}};
static const unsigned char knob_bipolar[3] = {0x50, 0xc0, 0x12};   /* DIST PAN; BOFS WOFS; EQG DSND */
static const char *const lfo_label[8] = {"PAGE", "DEST", "TRIG", "WAVE", "MULT", "SPD", "INTL", "DPTH"};
/* PAGE DEST TRIG WAVE MULT are lists: the knob holds the entry, sent as the first raw value that selects it */
static const unsigned char lfo_def[8] = {0, 4, 0, 0, 0, 64, 0, 0};
static const unsigned char lfo_size[8] = {9, 8, 5, 11, 7, 0, 0, 0};
static const char *const lfo_page[9] = {"PTCH", "SYNT", "AMP", "FILT", "EFFX", "LFO1", "LFO2", "LFO3", "MIDI"};
static const char *const lfo_trig[5] = {"FREE", "TRIG", "HOLD", "ONE", "HALF"};
static const char *const lfo_wave[11] = {"TRI", "ITRI", "SAW", "ISAW", "SQR", "ISQR", "EXP", "IEXP", "RMP", "IRMP", "RND"};
static const char *const lfo_mult[7] = {"1X", "2X", "4X", "8X", "16X", "32X", "64X"};
static const char *const midi_label[8] = {"LEN", "VEL", "PB", "PCHG", "CC 1", "CC 2", "CC 3", "CC 4"};
static const char *const range_name[8] = {"1/12", "2/12", "7/12", "1OCT", "2OCT", "4OCT", "8OCT", "16OC"};
static const char *const track_label[10] = {"LEVEL", "LP KEY", "HP KEY", "BEND", "MASTER TUNE", "POLY", "MIDI TRIG AMP", "MIDI TRIG FILT", "MIDI TRIG LFO", "NOTE ENDS LOCK"};
/* KIT ASSIGN's KEY VEL and KEY TRK rows as a cleared kit has them (0x251aa0): VEL AMP VOL, KEY SYNT PAR1, then PTCH 1/12, all ADD 0 */
static const char *const assign_field[3] = {"PAGE", "DEST", "ADD"};
static const unsigned char assign_def[12] = {2, 5, 64, 0, 0, 64, 1, 0, 64, 0, 0, 64};

static const char *const features[MT_MACHINES][4] = {
#define SYNTH {CLAP_PLUGIN_FEATURE_INSTRUMENT, CLAP_PLUGIN_FEATURE_SYNTHESIZER, CLAP_PLUGIN_FEATURE_STEREO, NULL}
#define FX(f) {CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, f, CLAP_PLUGIN_FEATURE_STEREO, NULL}
   SYNTH, SYNTH, SYNTH, SYNTH, SYNTH, SYNTH, SYNTH, SYNTH,
   FX(CLAP_PLUGIN_FEATURE_FILTER), FX(CLAP_PLUGIN_FEATURE_REVERB), FX(CLAP_PLUGIN_FEATURE_CHORUS), FX(CLAP_PLUGIN_FEATURE_COMPRESSOR),
   FX(CLAP_PLUGIN_FEATURE_DISTORTION), FX(CLAP_PLUGIN_FEATURE_PHASER), FX(CLAP_PLUGIN_FEATURE_FLANGER), SYNTH,
   SYNTH, SYNTH, SYNTH, SYNTH, SYNTH, SYNTH,
#undef SYNTH
#undef FX
};
#define MT_VERSION "0.25.0"
#define DESCRIPTOR(m) { .clap_version = CLAP_VERSION_INIT, .id = machines[m].id, .name = machines[m].name, \
   .vendor = "Independent DSP", .url = "", .manual_url = "", .support_url = "", .version = MT_VERSION, \
   .description = MT_FX(m) ? "A whole Monomachine track around an FX machine: machine, EQ, filter, AMP, SRR, delay, LFOs, ported from its code" \
                           : "A whole Monomachine track: machine, EQ, filter, AMP, SRR, delay, LFOs, ported from its code", .features = features[m] }
static const clap_plugin_descriptor_t descriptors[MT_MACHINES] = {
   DESCRIPTOR(0), DESCRIPTOR(1), DESCRIPTOR(2), DESCRIPTOR(3), DESCRIPTOR(4), DESCRIPTOR(5), DESCRIPTOR(6), DESCRIPTOR(7),
   DESCRIPTOR(8), DESCRIPTOR(9), DESCRIPTOR(10), DESCRIPTOR(11), DESCRIPTOR(12), DESCRIPTOR(13), DESCRIPTOR(14), DESCRIPTOR(15),
   DESCRIPTOR(16), DESCRIPTOR(17), DESCRIPTOR(18), DESCRIPTOR(19), DESCRIPTOR(20), DESCRIPTOR(21),
};

#define NATIVE 44100.0
#define HISTORY 4096        /* resampler input ring */
#define PHASES 128
#define QUEUE 8192          /* FX at other rates: the output frames waiting (pending) */
#define NOIS_START 2048     /* blocks: NOIS's red integrator filling */
#define ENS_START 64        /* blocks: ENS's chorus unmuting */
#define RINGMOD_START 4     /* blocks: RINGMOD's first sine read, from outside its table */

static double clamp(double x, double lo, double hi) { return x < lo ? lo : x > hi ? hi : x; }
static double def_of(int m, int id) {
   if (id < P_AMP) return machines[m].def[id];
   if (MT_FX(m) && (id == P_AMP + W_DEC || id == P_AMP + W_REL)) return 127;   /* an effect: the envelope held open */
   if (id < P_LFO) return knob_def[id / 8 - 1][id % 8];
   if (id < P_LEVEL) return lfo_def[(id - P_LFO) % 8];
   if (id >= P_BANK) return 0;
   if (id >= P_ASSIGN) return assign_def[id - P_ASSIGN];
   return id == P_LEVEL ? 127 : id == P_MTUNE ? 440 : id == P_POLY ? 0 : 1;
}
static bool is_switch(int id) { return id == P_LPKEY || id == P_HPKEY || (id >= P_POLY && id < P_ASSIGN) || id == P_PAT_NOW; }
static bool is_assign(int id) { return id >= P_ASSIGN && id < P_BANK; }
static bool is_pattern(int id) { return id == P_BANK || id == P_NUMBER; }
static double lo_of(int id) { return id == P_MTUNE ? 400 : 0; }
static double hi_of(int id) {
   if (id >= P_LFO && id < P_LEVEL && lfo_size[(id - P_LFO) % 8]) return lfo_size[(id - P_LFO) % 8] - 1;
   if (is_assign(id)) return (int[]){8, 7, 127}[(id - P_ASSIGN) % 3];   /* PAGE, DEST, ADD + 64 */
   if (is_pattern(id)) return id == P_BANK ? UI_PATTERNS / 16 - 1 : 15;
   return id == P_MTUNE ? 499.9 : id == P_BEND ? 7 : is_switch(id) ? 1 : 127;
}
/* an LFO parameter's value as the kit byte the OS reads */
static int lfo_raw(int field, double v) {
   const int n = lfo_size[field], k = (int)lrint(v);
   return n ? (k * 128 + n - 1) / n : k;
}
static int32_t mod_word(int id, double amount) {
   const int n = id >= P_LFO ? lfo_size[(id - P_LFO) % 8] : 0;
   return amount == 0 ? 0 : (int32_t)lrint(amount * (n ? 128.0 / n : 1.0) * 65536.0);
}
/* A fractional host offset can cross a list boundary before or after
 * half a step. Use the same raw byte and fixed-point offset as the CPU. */
double mt_ui_mod_value(int id, double base, double mod) {
   if (id >= P_LFO && lfo_size[(id - P_LFO) % 8]) {
      const int field = (id - P_LFO) % 8;
      const int64_t w = (int64_t)lfo_raw(field, base) * 65536 + mod_word(id, mod);
      const int32_t sh = w < 0 ? 0 : w > 0x7f0000 ? 0x7f0000 : (int32_t)w;
      return field == L_DEST ? mt_dest(sh) : mt_list(sh, lfo_size[field]);
   }
   return clamp(base + mod, 0, 127);
}
static bool stepped(int id) { return (id >= P_LFO && id < P_LEVEL) || is_switch(id) || id == P_BEND || id >= P_ASSIGN; }
/* The list fields: an LFO's, and ASSIGN's PAGE and DEST, which read as an LFO's do. -1 for the others. */
static int list_field(int id) {
   if (id >= P_LFO && id < P_LEVEL) return (id - P_LFO) % 8;
   if (is_assign(id) && (id - P_ASSIGN) % 3 < 2) return (id - P_ASSIGN) % 3;
   return -1;
}

/* ---- sample-rate conversion (windowed sinc, as in Mono Delay) -------------- */

typedef struct { double x[2]; } Frame;
typedef struct {
   float *kernel;
   Frame history[HISTORY];
   double ratio, offset;   /* output n is the input at n x ratio - offset */
   int half, taps;
   int64_t last;
   uint64_t index;
} Resampler;

static bool rs_prepare(Resampler *r, double from, double to) {
   r->ratio = from / to;
   r->offset = 0;
   r->half = (int)ceil(40.0 * fmax(1.0, r->ratio));
   r->taps = 2 * r->half;
   if (r->taps + 2 >= HISTORY) return false;
   r->kernel = calloc((size_t)(PHASES + 1) * r->taps, sizeof(float));
   if (!r->kernel) return false;
   const double cutoff = 0.95 * fmin(1.0, to / from), pi = 3.14159265358979323846;
   for (int p = 0; p <= PHASES; ++p) {
      float *k = r->kernel + (size_t)p * r->taps;
      double sum = 0.0;
      for (int i = 0; i < r->taps; ++i) {
         const double d = (double)(i - r->half + 1) - (double)p / PHASES, x = d / r->half, u = pi * cutoff * d;
         const double window = fabs(x) <= 1.0 ? 0.42 + 0.5 * cos(pi * x) + 0.08 * cos(2.0 * pi * x) : 0.0;
         k[i] = (float)(cutoff * (fabs(u) < 1e-14 ? 1.0 : sin(u) / u) * window);
         sum += k[i];
      }
      for (int i = 0; i < r->taps; ++i) k[i] /= (float)sum;
   }
   return true;
}
static void rs_reset(Resampler *r) { memset(r->history, 0, sizeof r->history); r->last = -1; r->index = 0; }
static void rs_push(Resampler *r, Frame f) { r->history[(size_t)(++r->last) & (HISTORY - 1)] = f; }
static double rs_pos(const Resampler *r) { return (double)r->index * r->ratio - r->offset; }
static bool rs_ready(const Resampler *r) { return (int64_t)floor(rs_pos(r)) + r->half <= r->last; }
static Frame rs_pop(Resampler *r) {
   const double pos = rs_pos(r), pp = (pos - floor(pos)) * PHASES;
   r->index++;
   const int64_t base = (int64_t)floor(pos);
   const int phase = (int)fmin(PHASES - 1, (int)pp);
   const float *a = r->kernel + (size_t)phase * r->taps, *b = a + r->taps;
   Frame out = {{0, 0}};
   for (int i = 0; i < r->taps; ++i) {
      const int64_t at = base - r->half + 1 + i;
      if (at < 0) continue;
      const Frame *f = &r->history[(size_t)at & (HISTORY - 1)];
      const double w = a[i] + (b[i] - a[i]) * (pp - phase);
      for (int c = 0; c < 2; ++c) out.x[c] += f->x[c] * w;
   }
   return out;
}

/* ---- plug-in --------------------------------------------------------------- */

/* One DSP track. Mono uses the first; POLY all six. */
enum { PEND_ON = 1, PEND_OFF = 2, PEND_FILT = 4, PEND_LFO = 8 };   /* ON/OFF share the firmware's AMP cell: the last wins */
typedef struct {
   MtHost cpu;
   MonoTrack track;
   bool settled, quick, reload;       /* quick: assigned by POLY, so the machine starts from its init */
   bool assign;                       /* another machine was assigned: it starts at the next frame, the track going on */
   bool gate;                         /* a MIDI note started the AMP, so its release ends it */
   /* the keys held, in the order pressed; the note sounding; the frame's news */
   int held[128], nheld, note;        /* note -1: none yet, so start_note */
   int vel, key;                      /* KIT ASSIGN's controllers: the last note-on's velocity, the note sounding (0 until one) */
   unsigned pending;
   int32_t y[2][MT_FRAMES];
} Voice;

enum { UI_WANT = 1, UI_TOUCH = 2, UI_DIRTY = 4 };   /* the editor's gesture open; begun; a new value */
#define SEQ_STOPPED INT64_MIN
enum { QUEUE_NONE = -2, QUEUE_KIT = -1 };
/* In samples. A step starts this early, so its locks are in before a note on the same beat. */
#define SEQ_LEAD 2.0
/* In samples. A host position this far behind the last one is rounding, not a jump back. */
#define SEQ_SLACK 32.0

typedef struct Plugin {
   clap_plugin_t plugin;
   const clap_host_t *host;
   struct Plugin *next;               /* the process's other instances (main thread) */
   int machine;
   int base;                          /* SUPER's track: what its parameter ids start at for the host */
   void *super;                       /* and the SUPER it is in */
   _Atomic int start_note;            /* the track's note until one is played */
   bool from_zero;                    /* Mono Extra: that note is 0 whatever the machine, as the unit's tracks have it at power-on (measured: a trig with no note yet) */
   _Atomic uint64_t value[NPARAM];    /* parameter values (double bits): host thread and audio thread */
   _Atomic bool text_dirty;           /* a text changed without its value: DEST's by PAGE, SPD's by MULT, SPD's and DTIM's by the tempo or the bar */
   _Atomic bool text_due;             /* DEP's by DEL, which may be automated: the host is asked to look a few times a second */
   uint32_t text_wait;                /* samples until it may be asked again */
   _Atomic bool pattern_loaded;       /* new state: the sounding locks are stale */
   _Atomic uint8_t ui_flag[NPARAM];   /* editor -> host: see UI_* */
   bool ui_open[NPARAM];              /* gestures the host has been told about */
   bool undo_long;                    /* the host's undo has a change open (main thread) */
   char undo_name[64];                /* the open change's last edit */
   _Atomic bool rec_edited;           /* something was recorded that the host's undo has not been told of */
   _Atomic bool rec_ended;            /* the host stopped, which ended the recording */
   MtUi ui;
   void *gui;
   uint32_t gui_w, gui_h;             /* 0 until the editor is sized: it then opens at the default size */
   bool gui_opened;                   /* a state loaded from now on leaves the size alone */
   bool keys_off;                     /* KEYBOARD CAPTURE starts off in the editor, as DEFAULT kept it */
   double mod[NPARAM];
   /* audio thread */
   bool active, direct, poly;
   uint32_t latency, blocks, warmup;
   int pos;
   int bend;                          /* the pitch bend's top 8 bits, 128 at the centre */
   double tempo, rate;
   MtAlloc alloc;
   bool poly_held[128];               /* POLY: pitches held, through MIDI in (0x2bc018) or by the sequencer */
   uint8_t seq_held[MT_HELD];         /* the notes the sequencer holds, oldest first (0x2ab51c) */
   bool host_down[128];               /* the host's keys down, for the editor's chords */
   int host_ndown;
   int seq_nheld;
   const uint8_t *const *waves;     /* Mono Extra: the user's DigiPRO waveforms (64 places, NULL the factory's) and their names; NULL elsewhere */
   const char (*wave_names)[4];
   int64_t seq_clock;                 /* the MIDI clock (24 a beat) the playhead is in, SEQ_STOPPED when stopped */
   MtSeq seq;                         /* seq.pat: the pattern playing, published as ui.cur */
   bool seq_again;                    /* a pattern changed at once: its clock runs again, placed as at a jump */
   int seq_step;                      /* the step the playhead is in */
   MtSlide slide[MT_LOCKS];           /* locks sliding to their next value (Mono Super) */
   int swing_step;                    /* a swung step waiting for its time, -1 none */
   double swing_at;                   /* and that time, in MIDI clocks */
   uint8_t lock_on[7];                /* parameters away from the kit (0x2bc7c0) */
   int8_t queue[MT_LOCKS];            /* the next frame's locks: a value, QUEUE_KIT or QUEUE_NONE */
   bool queued;
   Voice voice[MT_VOICES];
   double out[2][MT_FRAMES];
   /* FX: the input of the block being collected (its first frame computes the block before) and EXT one sample behind */
   int32_t in[2][MT_FRAMES], ext[2][MT_FRAMES], ext_last[2];
   uint64_t frames, qread, qwrite;
   Resampler down, up, up_ext;
   Frame pending[QUEUE];
} Plugin;

#ifdef MT_CHECK   /* the lab's firmware comparison sees every block */
void (*mt_check_hook)(void *track, const int32_t *words, const int32_t out[2][MT_FRAMES]);
#endif

static double bits_to(uint64_t u) { double x; memcpy(&x, &u, sizeof x); return x; }
static uint64_t to_bits(double x) { uint64_t u; memcpy(&u, &x, sizeof u); return u; }
static double value(const Plugin *s, int id) { return bits_to(atomic_load_explicit(&s->value[id], memory_order_relaxed)); }
static void set_value(Plugin *s, int id, double x) { atomic_store_explicit(&s->value[id], to_bits(x), memory_order_relaxed); }

/* Block word 42 for a tempo, as the CPU sends it: 24 x BPM, the tempo kept to 30..300. */
static int32_t tick_of(double bpm) { return (int32_t)clamp(lround(24.0 * bpm), 720, 7200); }
/* An LFO's cycle in whole notes, as mt_lfo_step runs it: 512 / (SPD x MULT) beats. */
static double lfo_cycle(int spd, int mult) { return 128.0 / (spd << mult); }   /* SPD 0: infinite, it stands still */
static double cycle_hz(double whole, double bpm) { return tick_of(bpm) / (24.0 * 240.0) / whole; }
#define LFO_HZ 12.0   /* from here on a cycle reads in Hz: the editor's graph is all pink */
/* An echo's distance in whole notes, as md_target makes it: (DTIM + 1) / 256, DTIM rounded. */
static int32_t knob_word(double v) { return (int32_t)lrint(clamp(v, 0, 127) * 65536.0); }
static double echo_whole(double dtim) { return (((knob_word(dtim) + 0x8000) >> 16) + 1) / 256.0; }
static double echo_ms(double whole, double bpm) { return 24.0 * 240000.0 * whole / tick_of(bpm); }
#define ECHO_MS 30.0   /* below it an echo reads in ms: it runs into the sound, too close to be heard as a note value */

/* An effect starts on note 0, as the unit's tracks do, where the key tracking moves nothing one hears. The instruments play no
 * note before their first; they, and the effects saved before 0.15.0, start on C4. */
static int start_of(int machine, int state_version) { return MT_FX(machine) && state_version >= 7 ? 0 : 60; }
static int32_t pitch_word(const Plugin *s, const Voice *v) {
   return ((v->note < 0 ? (s->from_zero ? 0 : atomic_load_explicit(&s->start_note, memory_order_relaxed)) : v->note) << 11) / 12;
}

/* Keep the machine change with its control words. At non-native rates a
 * later note or kit change can arrive before this block reaches the DSP. */
typedef struct {
   bool start, quick, assign;
   int machine;
   int32_t pitch, pan, dtim, tick;
} VoiceInit;

/* The machine's own start, which on the unit is long over by the first note:
 * an FX machine's mute or gain ramp, run on silence. */
static void machine_start(MonoTrack *t, const VoiceInit *init, const int32_t *syn) {
#ifndef MT_NO_START
   int32_t x[2][MT_FRAMES] = {{0}};
   if (MT_FX(init->machine)) {
      static const short start[MT_MACHINES - MT_THRU] = {0, MR_START, MH_GATE, MX_SETTLE, RINGMOD_START, 0, MFL_GATE};
      const int32_t in[2][MT_FRAMES] = {{0}}, ext[2][MT_FRAMES] = {{0}};
      memcpy(t->in, in, sizeof in);
      memcpy(t->ext, ext, sizeof ext);
      mt_machine_init(t, syn);
      for (int n = 0; n < start[init->machine - MT_THRU]; ++n) mt_fx(t, syn, init->pitch + 340, x);
   } else if (init->machine == MT_NOIS)
      for (int n = 0; n < NOIS_START; ++n) mg_block(&t->gnd, syn, 0, x);
   else if (init->machine == MT_ENS) {
      int32_t pan[2];
      ms_pan(init->pan, pan);
      for (int n = 0; n < ENS_START; ++n) {
         memset(x, 0, sizeof x);
         ms_chorus(&t->sw, syn, pan, x);
      }
   }
#else
   (void)t; (void)init; (void)syn;
#endif
}

static void apply_init(Plugin *s, Voice *v, const VoiceInit *init, const int32_t *w) {
   MonoTrack *t = &v->track;
   const int m = init->machine;
   if (init->start) {
      if (s->super && !init->quick) mt_power_on(t, m);
      else {
         mt_reset(t, m, init->pitch);
         if (m == MT_GND) t->none = 1;
         if (MT_FX(m) && !init->quick) t->amp.stage = 0;
      }
      t->waves = s->waves;
      md_settle(&t->delay, init->dtim, (uint32_t)init->tick);
   }
   /* Reselecting the same machine leaves it running. An unassigned GND stays idle. */
   if (init->assign && (t->none ? m != MT_GND : t->machine != m)) mt_assign(t, m, init->pitch);
   if (init->start && !init->quick && !t->none) machine_start(t, init, w + W_SYN);
}

static double active_or(const Plugin *s, int id) {
   const int a = id < MT_LOCKS ? atomic_load_explicit(&s->ui.active[id], memory_order_relaxed) : -1;
   return a >= 0 ? a : value(s, id);
}
/* A lockable parameter's word: value << 16, an LFO list entry as its kit byte. */
static int32_t lock_word(int id, double v) {
   return id >= P_LFO ? lfo_raw((id - P_LFO) % 8, v) * 65536 : (int32_t)lrint(clamp(v, 0, 127) * 65536.0);
}

/* Two 14-bit triples in one atomic read. The upper half identifies the kit/lock
 * values that produced this reading, so edits work even with audio suspended. */
static uint32_t route_bits(unsigned page, unsigned dest, unsigned depth) {
   return (page << 10) | (dest << 7) | depth;
}

/* Each target gets one atomic reading, even if all three LFOs arrive there.
 * The first input and last output include the actual gates, order and limits.
 * The accumulator itself can already have advanced by the end of the frame. */
static void publish_motion(MtUi *ui, const MtHost *h) {
   unsigned used = 0;
   for (int l = 0; l < 3; ++l) {
      const MtLfo *first = &h->lfo[l];
      const int target = first->target;
      uint64_t motion = 0;
      if (target && !(used >> l & 1)) {
         unsigned sources = 1u << l;
         const MtLfo *last = first;
         for (int j = l + 1; j < 3; ++j) if (h->lfo[j].target == target) {
            sources |= 1u << j;
            last = &h->lfo[j];
         }
         used |= sources;
         /* ONLY LEGATO can override PORT after the LFOs. */
         if (target != 8 + P_AMP + 7 || h->block[W_PORT] == last->after)
            motion = ((uint64_t)target << 49) | ((uint64_t)sources << 46)
                   | ((uint64_t)first->before << 23) | (uint32_t)last->after;
      }
      atomic_store_explicit(&ui->lfo_motion[l], motion, memory_order_relaxed);
   }
}

/* The gate that was heard can differ from the timer after mt_host_frame.
 * A MIDI destination reads the accumulator directly, outside mt_lfo_apply.
 * The step (at most 127 * 1024 * 7200) fits below the closed flag. */
static uint64_t lfo_interlace(const MtHost *h, int l) {
   const MtLfo *o = &h->lfo[l];
   const int32_t intl = h->shadow[l][L_INTL];
   if (!intl || o->page == 8) return 0;
   const uint32_t step = (uint32_t)(intl >> 6) * (uint32_t)h->word[W_TICK];
   return ((uint64_t)!o->gate_open << 63) | ((uint64_t)step << 32) | (uint32_t)o->gate_count;
}

/* What the editor draws by each LFO tab: the newest voice's LFOs, and where each voice's held value was sampled. */
static void publish_lfos(Plugin *s) {
   _Static_assert(UI_VOICES == MT_VOICES, "one held value per voice");
   const MtHost *h = &s->voice[s->poly ? s->alloc.voice[0] : 0].cpu;
   publish_motion(&s->ui, h);
   const int holds = s->poly && s->alloc.count ? s->alloc.count : 1;
   atomic_store_explicit(&s->ui.lfo_holds, (int8_t)holds, memory_order_relaxed);
   for (int l = 0; l < 3; ++l) {
      atomic_store_explicit(&s->ui.lfo_mode[l], (int8_t)mt_list(h->shadow[l][L_TRIG], 5), memory_order_relaxed);
      for (int i = 0; i < holds; ++i) {
         const MtHost *voice = &s->voice[s->poly ? s->alloc.voice[i] : 0].cpu;
         const MtLfo *o = &voice->lfo[l];
         atomic_store_explicit(&s->ui.lfo_intl[l][i], lfo_interlace(voice, l), memory_order_relaxed);
         atomic_store_explicit(&s->ui.lfo_hold_pos[l][i], o->hold_pos, memory_order_relaxed);
         atomic_store_explicit(&s->ui.lfo_hold_val[l][i], o->hold, memory_order_relaxed);
      }
      const MtLfo *o = &h->lfo[l];
      const int wave = mt_list(h->shadow[l][L_WAVE], 11), depth = mt_hi16(h->shadow[l][L_DPTH]);
      atomic_store_explicit(&s->ui.lfo_pos[l], o->pos, memory_order_relaxed);
      atomic_store_explicit(&s->ui.lfo_inc[l], o->inc, memory_order_relaxed);
      atomic_store_explicit(&s->ui.lfo_wave[l], (int8_t)wave, memory_order_relaxed);
      atomic_store_explicit(&s->ui.lfo_depth[l], (int8_t)(depth < 0 ? 0 : depth > 127 ? 127 : depth), memory_order_relaxed);
      if (wave == 10 && o->pos != 0x400000 && o->pos != 0x800000)   /* not on an edge, where RND reads 0 */
         atomic_store_explicit(&s->ui.lfo_rnd[l][o->pos >> 20 & 7], (int8_t)(o->out >> 16), memory_order_relaxed);
   }
}

static void su_assign(void *super, const Plugin *s, const Voice *v, MtHost *h);   /* in Mono Super: KIT ASSIGN's twelve rows, the joystick's from SUPER */
/* Start of a control frame (three blocks): the words the main CPU sends. */
static void control_frame(Plugin *s, Voice *v, VoiceInit *init) {
   MtHost *h = &v->cpu;
   int32_t mod[MT_KNOBS + 24];
   bool any = false;
   for (int p = 0; p < P_LEVEL; ++p) {
      mod[p] = mod_word(p, s->mod[p]);
      any |= mod[p] != 0;
   }
   for (int p = 0; p < MT_KNOBS; ++p) h->knob[p] = (int32_t)lrint(clamp(active_or(s, p), 0, 127) * 65536.0);
   for (int l = 0; l < 3; ++l)
      for (int k = 0; k < 8; ++k) h->raw[l][k] = lfo_raw(k, active_or(s, P_LFO + 8 * l + k));
   h->level = (int32_t)lrint(clamp(value(s, P_LEVEL), 0, 127) * 65536.0);
   h->level_mod = (int32_t)lrint(s->mod[P_LEVEL] * 65536.0);   /* not slewed: Bitwig's modulation sounds at once, as on the other knobs */
   h->bend = mf_bend(s->bend, (int)lrint(value(s, P_BEND)));
   for (int i = 0; i < 4; ++i) {   /* VEL 1, KEY 1, VEL 2, KEY 2 */
      const int id = P_ASSIGN + 6 * (i & 1) + 3 * (i >> 1), page = (int)lrint(value(s, id)), dest = (int)lrint(value(s, id + 1));
      h->assign[MT_SOURCES * (i >> 1) + MT_SRC_VEL + (i & 1)] = (MtAssign){page, dest, mt_assign_value(i & 1 ? v->key : v->vel, page, dest, (int)lrint(value(s, id + 2)) - 64)};
   }
   if (s->super) su_assign(s->super, s, v, h);
   const bool start = !v->settled;
   if (start) mt_host_reset(h);
   const int32_t tick = tick_of(s->tempo);
   h->word[W_TICK] = tick;
   h->word[W_RECIP] = 0x800000 / tick;
   h->word[W_PITCH] = pitch_word(s, v);
   h->word[W_MTUNE] = mf_master_tune((int)lrint(clamp(value(s, P_MTUNE) * 10, 4000, 4999)));
   h->word[W_ROUTE] = 1 | (MT_FX(s->machine) ? MT_INP_AB : 0) | (value(s, P_LPKEY) >= 0.5 ? MT_LP_KEY : 0) | (value(s, P_HPKEY) >= 0.5 ? MT_HP_KEY : 0);
   *init = (VoiceInit){.start = start, .quick = v->quick, .machine = s->machine,
                      .pitch = h->word[W_PITCH], .dtim = h->knob[24 + 3], .tick = tick};
   const unsigned news = v->pending;
   h->word[W_NOTE] = news & PEND_ON ? 0x81 : news & PEND_OFF ? 0x02 : 0;
   h->word[W_FTRIG] = (news & PEND_FILT) != 0;
   if (news & PEND_LFO) h->lfo_trig = 1;
   v->pending = 0;
   if (v->reload && (news & PEND_ON)) {   /* POLY: the voice takes the sound at its next note, with no slew (0x24b998) */
      v->reload = false;
      for (int k = 0; k < MT_KNOBS; ++k) h->word[k < 8 ? W_SYN + k : k - 8] = h->knob[k];
      h->word[W_LEVEL] = h->level;
   }
   if (start && s->super && !v->quick) {
      /* Mono Extra: one of the six tracks starts as the unit's at power-on: no machine until its first note-on, which
         brings the kit's, and so an effect passes nothing before its first trig. */
      v->assign = true;
   } else if (start) {   /* the machine's assignment: its init and trig routines, the glide at the note, the AMP idle */
      v->assign = false;
      h->word[W_NOTE] |= 0x80;
   }
   if (v->assign && (news & PEND_ON)) {
      /* Another machine on the running track (the kernel's P:$e5, the OS's reload 0x242590): the machine's init and trig
         routines, the words straight at the kit's values. Mono Extra: at the track's next note-on, as on the unit, whose
         kernel looks at the machine's number only when the trig word's bit 7 is set; until then the old machine goes on
         with the new one's knobs, and an effect is opened by that note and no sooner. */
      init->assign = true;
      for (int k = 0; k < MT_KNOBS; ++k) h->word[k < 8 ? W_SYN + k : k - 8] = h->knob[k];
      h->word[W_LEVEL] = h->level;
      v->assign = false;
   }
   mt_host_begin(h);
   unsigned lfos = 0;
   if (s->queued)
      for (int id = 0; id < MT_LOCKS; ++id) {
         if (s->queue[id] == QUEUE_NONE) continue;
         mt_host_lock(h, id, lock_word(id, s->queue[id] >= 0 ? s->queue[id] : value(s, id)));
         if (id >= P_LFO) lfos |= 1u << ((id - P_LFO) / 8);
      }
   if (lfos) mt_host_locked_lfos(h, any ? mod : NULL, lfos);
   mt_host_frame(h, any ? mod : NULL);
   /* Pair a destination with the settings that produced it only when the LFO
    * actually ran, once per eight frames or when a step locked its controls. */
   if ((h->frame & 7) == 1) lfos = 7;
   if (lfos && v == &s->voice[s->poly ? s->alloc.voice[0] : 0]) {
      for (int l = 0; l < 3; ++l) if ((lfos >> l) & 1) {
         const int32_t *raw = h->raw[l];
         const uint32_t base = route_bits(raw[L_PAGE] * 9 / 128, raw[L_DEST] / 16, raw[L_DPTH]);
         const uint32_t heard = route_bits(h->lfo[l].page, h->lfo[l].dest, mt_hi16(h->shadow[l][L_DPTH]));
         atomic_store_explicit(&s->ui.lfo_route[l], ((base + 1) << 16) | heard, memory_order_relaxed);
      }
   }
   h->word[W_NOTE] = h->word[W_FTRIG] = 0;
   init->pan = h->word[W_PAN];
   v->quick = false;
   v->settled = true;
}

/* POLY on or off (0x24a342): every held note is released; on, the voices take the track's machine and sound. */
static void poly_sync(Plugin *s) {
   const bool on = value(s, P_POLY) >= 0.5;
   if (on == s->poly) return;
   s->poly = on;
   mt_alloc_reset(&s->alloc);
   memset(s->poly_held, 0, sizeof s->poly_held);
   for (int i = 0; i < MT_VOICES; ++i) {
      Voice *v = &s->voice[i];
      v->nheld = 0;
      v->gate = false;
      if (i == 0) { v->pending = PEND_OFF; v->reload = on; continue; }
      v->pending = 0;
      v->note = s->voice[0].note;
      v->vel = s->voice[0].vel;   /* each voice takes the poly track's controllers (0x242058) */
      v->key = s->voice[0].key;
      v->settled = false;
      v->quick = true;
      v->reload = false;
   }
}

static int32_t word_of(double x) { return (int32_t)lrint(clamp(isfinite(x) ? x : 0, -1.0, 0.99999988) * 8388608.0); }

/* One frame at 44.1 kHz; a block is computed at its first frame. An FX track's
 * block takes the 16 input frames before it: one block of latency. in: the
 * input and the sidechain (RINGMOD's EXT, read one sample behind). */
static void native_frame(Plugin *s, const double in[4], double out[2]) {
   const bool fx = MT_FX(s->machine);
   if (s->pos == 0) {
      const bool frame_start = s->blocks % 3 == 0;
      if (frame_start) poly_sync(s);
      const int voices = s->poly ? MT_VOICES : 1;
      s->blocks++;
      for (int n = 0; n < voices; ++n) {
         Voice *v = &s->voice[n];
         if (frame_start) {
            VoiceInit init;
            control_frame(s, v, &init);
            apply_init(s, v, &init, v->cpu.block);
         }
         if (fx) {
            memcpy(v->track.in, s->in, sizeof s->in);
            memcpy(v->track.ext, s->ext, sizeof s->ext);
         }
         mt_block(&v->track, v->cpu.block, v->y);
#ifdef MT_CHECK
         if (mt_check_hook) mt_check_hook(&v->track, v->cpu.block, (const int32_t (*)[MT_FRAMES])v->y);
#endif
         v->cpu.block[W_NOTE] = v->cpu.block[W_FTRIG] = 0;   /* one-shots: only the frame's first block carries them */
      }
      if (frame_start) publish_lfos(s);
      if (frame_start && s->queued) { memset(s->queue, QUEUE_NONE, sizeof s->queue); s->queued = false; }
      for (int c = 0; c < 2; ++c)
         for (int i = 0; i < MT_FRAMES; ++i) {
            int32_t sum = 0;   /* the bus mix: every running sum goes through the 24-bit limiter */
            for (int n = 0; n < voices; ++n) {
               sum += s->voice[n].y[c][i];
               sum = sum > 0x7fffff ? 0x7fffff : sum < -0x800000 ? -0x800000 : sum;
            }
            s->out[c][i] = sum / 8388608.0;
         }
   }
   if (fx)
      for (int c = 0; c < 2; ++c) {
         s->in[c][s->pos] = word_of(in[c]);
         s->ext[c][s->pos] = s->ext_last[c];
         s->ext_last[c] = word_of(in[2 + c]);
      }
   out[0] = s->out[0][s->pos];
   out[1] = s->out[1][s->pos];
   s->pos = (s->pos + 1) % MT_FRAMES;
}

/* One host frame. An instrument computes 44.1 kHz frames as the output needs
 * them; an effect takes its input through `up` (and `up_ext`) first and its
 * output reaches the host `latency` frames late. */
static void host_frame(Plugin *s, const double in[4], double out[2]) {
   static const double none[4] = {0, 0, 0, 0};
   if (s->direct) { native_frame(s, in, out); return; }
   if (!MT_FX(s->machine)) {
      while (!rs_ready(&s->down)) {
         Frame f;
         native_frame(s, none, f.x);
         rs_push(&s->down, f);
      }
      const Frame f = rs_pop(&s->down);
      out[0] = f.x[0];
      out[1] = f.x[1];
      return;
   }
   const bool ext = s->machine == MT_RINGMOD;
   rs_push(&s->up, (Frame){{in[0], in[1]}});
   if (ext) rs_push(&s->up_ext, (Frame){{in[2], in[3]}});
   while (rs_ready(&s->up)) {
      const Frame f = rs_pop(&s->up), g = ext ? rs_pop(&s->up_ext) : (Frame){{0, 0}};
      const double x[4] = {f.x[0], f.x[1], g.x[0], g.x[1]};
      Frame y;
      native_frame(s, x, y.x);
      rs_push(&s->down, y);
      while (rs_ready(&s->down))
         if (s->qwrite - s->qread < QUEUE) s->pending[(s->qwrite++) & (QUEUE - 1)] = rs_pop(&s->down);
         else rs_pop(&s->down);
   }
   out[0] = out[1] = 0;
   if (s->frames++ >= s->warmup && s->qread != s->qwrite) {
      const Frame f = s->pending[(s->qread++) & (QUEUE - 1)];
      out[0] = f.x[0];
      out[1] = f.x[1];
   }
}

static void seq_clear(Plugin *s) {
   for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&s->ui.active[i], -1, memory_order_relaxed);
   memset(s->lock_on, 0, sizeof s->lock_on);
   memset(s->queue, QUEUE_NONE, sizeof s->queue);
   s->queued = false;
}

static void reset(Plugin *s) {
   for (int l = 0; l < 3; ++l) {
      atomic_store_explicit(&s->ui.lfo_route[l], 0, memory_order_relaxed);
      atomic_store_explicit(&s->ui.lfo_motion[l], 0, memory_order_relaxed);
   }
   for (int i = 0; i < MT_VOICES; ++i) {
      Voice *v = &s->voice[i];
      v->settled = v->quick = v->reload = v->gate = v->assign = false;
      v->nheld = 0;
      v->note = -1;
      v->vel = v->key = 0;
      v->pending = 0;
   }
   s->poly = value(s, P_POLY) >= 0.5;
   mt_alloc_reset(&s->alloc);
   memset(s->poly_held, 0, sizeof s->poly_held);
   memset(s->host_down, 0, sizeof s->host_down);
   s->seq_nheld = s->host_ndown = 0;
   s->blocks = 0;
   s->pos = 0;
   s->bend = 128;
   s->seq_clock = SEQ_STOPPED;
   seq_clear(s);
   atomic_store_explicit(&s->ui.step, -1, memory_order_relaxed);
   memset(s->in, 0, sizeof s->in);
   memset(s->ext, 0, sizeof s->ext);
   memset(s->ext_last, 0, sizeof s->ext_last);
   memset(s->out, 0, sizeof s->out);
   s->frames = s->qread = s->qwrite = 0;
   rs_reset(&s->down);
   rs_reset(&s->up);
   rs_reset(&s->up_ext);
}

/* What a MIDI note trigs: the three MIDI TRIG switches. */
static unsigned midi_trigs(const Plugin *s) {
   return (value(s, P_TRIG_SYN) >= 0.5 ? PEND_ON : 0u) | (value(s, P_TRIG_FILT) >= 0.5 ? PEND_FILT : 0u)
        | (value(s, P_TRIG_LFO) >= 0.5 ? PEND_LFO : 0u);
}
static void voice_trig(Voice *v, unsigned t) {
   if (t & PEND_ON) v->pending &= ~(unsigned)PEND_OFF;
   v->pending |= t;
}
/* A key's release ends only a sound a key started: with MIDI TRIG AMP off, the trigs' sounds stay. */
static void voice_release(Voice *v) {
   if (v->gate) v->pending = (v->pending & ~(unsigned)PEND_ON) | PEND_OFF;
   v->gate = false;
}
static int su_voice_on(void *super, const Plugin *s, const Voice *v, int *key);   /* in Mono Super: the unit's own list of a track's held notes */
static int su_voice_off(void *super, const Plugin *s, const Voice *v, int key, int *back);
static bool su_muted(void *super, const Plugin *s);
static bool su_keys_held(void *super, const Plugin *s);
static bool su_arp_set(void *super, const Plugin *s);   /* the pattern has the track's arpeggiator on */
static bool mx_seq_nrpn(void *super, const Plugin *s, int kind, int a);   /* in mono_extra_out.h */
/* Mono Extra's song (mono_extra_song.h): found by the host's place; moved on at a pattern's end; its row's steps. */
static void mx_song_place(void *super, const Plugin *s, int64_t c);
static bool mx_song_end(void *super, const Plugin *s, int64_t c);
static void mx_song_range(void *super, Plugin *s, int64_t c, bool placed);
static void mx_pattern_began(void *super, const Plugin *s, int64_t c);   /* its pattern chain */
static bool mx_restart(void *super, const Plugin *s, int64_t c);   /* a sequence started by a note (mono_extra_start.h) */
static void mx_ms_clock(void *super, const Plugin *s, int64_t c, int step);   /* its MIDI tracks (mono_extra_mseq.h) */
static void mx_ms_late(void *super, const Plugin *s, double pos);
static int su_seq_pitch(void *super, const Plugin *s, int note);
static double su_swing(void *super, const Plugin *s, int step);   /* how late the step runs, in steps */
/* A note-on also sets KIT ASSIGN's KEY and VEL (0x246060). trigs: MIDI TRIGS' for a host's note, all three for the sequencer's. */
static void voice_on(Plugin *s, Voice *v, int key, int vel, unsigned trigs) {
   if (s->super) {   /* the unit's list, and KIT > TRIG's LEGATO TRIG MODES: each trig the note may give is written, given or not */
      const int r = su_voice_on(s->super, s, v, &key);   /* key: from here on the note the track plays (TRANSPOSE) */
      if (!r) return;
      v->note = v->key = key;
      v->vel = vel;
      unsigned p = v->pending;
      if (trigs & PEND_ON) p = (p & ~(unsigned)(PEND_ON | PEND_OFF)) | (r & M6_AMP ? PEND_ON : 0u);
      if (trigs & PEND_FILT) p = (p & ~(unsigned)PEND_FILT) | (r & M6_FILT ? PEND_FILT : 0u);
      if (trigs & PEND_LFO) p = (p & ~(unsigned)PEND_LFO) | (r & M6_LFO ? PEND_LFO : 0u);
      v->pending = p;
      if ((trigs & PEND_ON) && (r & M6_AMP)) v->gate = true;
      return;
   }
   for (int i = 0; i < v->nheld; ++i)
      if (v->held[i] == key) { memmove(v->held + i, v->held + i + 1, (size_t)(--v->nheld - i) * sizeof *v->held); break; }
   v->held[v->nheld++] = key;
   v->note = v->key = key;
   v->vel = vel;
   if (trigs & PEND_ON) v->gate = true;
   voice_trig(v, trigs);
}
static void voice_off(Plugin *s, Voice *v, int key) {
   if (s->super) {   /* the last note's release, or the note under the one that sounded sounds on: its pitch and KEY, no trig (0x24b6f6) */
      int back = -1;
      const int r = su_voice_off(s->super, s, v, key, &back);
      if (r & M6_RELEASE) voice_release(v);
      else if ((r & M6_NOTE) && back >= 0) v->note = v->key = back;
      return;
   }
   for (int i = 0; i < v->nheld; ++i)
      if (v->held[i] == key) {
         memmove(v->held + i, v->held + i + 1, (size_t)(--v->nheld - i) * sizeof *v->held);
         if (key != v->note) return;
         if (v->nheld) { v->note = v->key = v->held[v->nheld - 1]; voice_trig(v, midi_trigs(s)); }   /* KEY follows (0x24b6f6) */
         else voice_release(v);
         return;
      }
}
static void seq_note(Plugin *s);
static void su_seq_note(void *super, Plugin *s, int key, int vel);   /* in Mono Super a track's notes go through what lies between tracks */
static void event(Plugin *s, const clap_event_header_t *h);
/* The note handler (0x24c3fa), MIDI in's and the sequencer's: a voice, or in POLY the allocator's choice. */
static void note_play(Plugin *s, int key, int vel, unsigned trigs) {
   if (!s->poly) { voice_on(s, &s->voice[0], key, vel, trigs); return; }
   if (key < 0 || key > 127) return;   /* Mono Extra: an arpeggiator's note past the last key, which the handler passes on in POLY */
   if (s->poly_held[key]) return;   /* a repeat with no note-off */
   s->poly_held[key] = true;
   int stolen;
   Voice *v = &s->voice[mt_alloc_on(&s->alloc, key, &stolen)];
   if (stolen >= 0) voice_off(s, v, stolen);
   voice_on(s, v, key, vel, trigs);
}
/* A host's note; the editor learns it, with how many keys were down already, for a held step's pitch or chord. */
static void note_on(Plugin *s, int key, int vel) {
   seq_note(s);
   const uint32_t n = atomic_load_explicit(&s->ui.keys_count, memory_order_relaxed);
   atomic_store_explicit(&s->ui.keys_in[n % 8], (uint32_t)key | (uint32_t)s->host_ndown << 8, memory_order_relaxed);
   atomic_store_explicit(&s->ui.keys_count, n + 1, memory_order_release);
   if (!s->host_down[key]) { s->host_down[key] = true; ++s->host_ndown; }
   note_play(s, key, vel, midi_trigs(s));
}
static void note_off(Plugin *s, int key);
static void host_off(Plugin *s, int key) {
   if (s->host_down[key]) { s->host_down[key] = false; --s->host_ndown; }
   note_off(s, key);
}
static void note_off(Plugin *s, int key) {
   if (!s->poly) { voice_off(s, &s->voice[0], key); return; }
   if (key < 0 || key > 127 || !s->poly_held[key]) return;
   s->poly_held[key] = false;
   int freed[MT_VOICES];
   const int n = mt_alloc_off(&s->alloc, key, freed);
   for (int i = 0; i < n; ++i) voice_off(s, &s->voice[freed[i]], key);
}

/* ---- the pattern: up to 64 steps --------------------------------------------- */

static int pat_length(const MtPattern *q) { return atomic_load_explicit(&q->length, memory_order_relaxed); }
static int pat_speed(const MtPattern *q) { return atomic_load_explicit(&q->speed, memory_order_relaxed); }
static uint64_t pat_mask(const MtPattern *q, int m) { return atomic_load_explicit(&q->mask[m], memory_order_relaxed); }
/* A step's trig byte, as the unit's: AMP 1, FILT 2, LFO 4, NOTE OFF 8, trigless 0x40. */
static unsigned pat_bits(const MtPattern *q, int step) {
   static const unsigned bit[UI_MASKS] = {MT_TRIG_AMP, MT_TRIG_FILT, MT_TRIG_LFO, MT_TRIG_OFF, MT_TRIG_NONE};
   unsigned b = 0;
   for (int m = 0; m < UI_MASKS; ++m) if (pat_mask(q, m) >> step & 1) b |= bit[m];
   return b;
}
/* A step's notes as the unit's copies take them (0x23090c): its pitch, then its chord; none past a missing pitch. */
static void step_notes(const MtPattern *q, int step, uint8_t notes[1 + UI_CHORD]) {
   notes[0] = atomic_load_explicit(&q->pitch[step], memory_order_relaxed);
   for (int c = 0; c < UI_CHORD; ++c) notes[1 + c] = notes[0] == UI_NO_PITCH ? UI_NO_PITCH : atomic_load_explicit(&q->chord[step][c], memory_order_relaxed);
}
static void set_notes(MtPattern *q, int step, const uint8_t notes[1 + UI_CHORD]) {
   atomic_store_explicit(&q->pitch[step], notes[0], memory_order_relaxed);
   for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&q->chord[step][c], notes[1 + c], memory_order_relaxed);
}
static void pat_clear(MtPattern *q) {
   for (int m = 0; m < UI_MASKS; ++m) atomic_store_explicit(&q->mask[m], 0, memory_order_relaxed);
   atomic_store_explicit(&q->length, 16, memory_order_relaxed);
   atomic_store_explicit(&q->speed, 0, memory_order_relaxed);
   for (int t = 0; t < MT_STEPS; ++t) {
      atomic_store_explicit(&q->pitch[t], UI_NO_PITCH, memory_order_relaxed);
      for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&q->chord[t][c], UI_NO_PITCH, memory_order_relaxed);
      for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&q->lock[t][i], -1, memory_order_relaxed);
   }
}
/* The pattern playing (audio thread), and the one the editor shows (main thread): the same but for a moment. */
static MtPattern *pat_now(Plugin *s) { return &s->ui.pat[s->seq.pat]; }
static MtPattern *pat_shown(Plugin *s) { return &s->ui.pat[atomic_load_explicit(&s->ui.cur, memory_order_relaxed)]; }

/* ---- live recording ------------------------------------------------------------
 * The unit's LIVE RECORDING, for locks: a trig here plays no note to record. A turn is locked on the nearest step
 * (0x23136e at 0x2bc288, MtSeq.rec), a knob held down on every step the playhead comes to, and ERASE (the unit's NO)
 * takes that step's trig and locks away first (0x2011be, 0x2310c0). The unit moves the kit's value too. Here that is
 * the host's parameter and stays; the value sounds as a lock does, until locks end. */
/* A lock recorded on a step with none of the trigs 0x4f makes it a trigless one (0x22e9aa, 0x22e496), as on the unit. */
static void rec_mark(MtPattern *q, int step) {
   if (!(pat_bits(q, step) & 0x4f)) atomic_fetch_or_explicit(&q->mask[UI_NONE], 1ull << step, memory_order_relaxed);
}
static int rec_hold(const Plugin *s) { return atomic_load_explicit(&s->ui.rec, memory_order_relaxed) ? atomic_load_explicit(&s->ui.rec_hold, memory_order_relaxed) : -1; }
static void rec_arrive(Plugin *s) {
   if (!atomic_load_explicit(&s->ui.rec, memory_order_relaxed)) return;
   const int step = s->seq.rec, hold = rec_hold(s);
   MtPattern *q = pat_now(s);
   bool edited = hold >= 0;
   if (atomic_load_explicit(&s->ui.erase, memory_order_relaxed)) {
      for (int m = 0; m < UI_MASKS; ++m) edited |= atomic_fetch_and_explicit(&q->mask[m], ~(1ull << step), memory_order_relaxed) >> step & 1;   /* 0x4f on ALL */
      for (int i = 0; i < MT_LOCKS; ++i) edited |= atomic_exchange_explicit(&q->lock[step][i], -1, memory_order_relaxed) >= 0;
   }
   if (hold >= 0) {
      rec_mark(q, step);
      atomic_store_explicit(&q->lock[step][hold >> 8], (int8_t)(hold & 0xff), memory_order_relaxed);
   }
   if (edited) atomic_store_explicit(&s->rec_edited, true, memory_order_relaxed);
}
/* What was turned since the last block: it moves there as a knob does, not at once as a step's lock. */
static void rec_live(Plugin *s) {
   for (int i = 0; i < MT_LOCKS; ++i) {
      if (atomic_load_explicit(&s->ui.live[i], memory_order_relaxed) < 0) continue;
      const int v = atomic_exchange_explicit(&s->ui.live[i], -1, memory_order_relaxed);
      if (s->seq_clock == SEQ_STOPPED || v < 0) continue;
      s->lock_on[i >> 3] |= (uint8_t)(1 << (i & 7));
      atomic_store_explicit(&s->ui.active[i], (int8_t)v, memory_order_relaxed);
   }
}

static bool su_slide(void *super, const Plugin *s, int step, int *amount, uint64_t *swing);   /* is the step in the track's slide track? */
/* Has the pattern a lock anywhere on the page? At an AMP trig a slide of a parameter that returns to the kit ends only
 * if not: on a page with locks it goes on (the lock routine's two branches, 0x2313c4). */
static bool page_locked(const MtPattern *q, int page) {
   for (int k = 0; k < MT_STEPS; ++k)
      for (int i = 8 * page; i < 8 * page + 8; ++i)
         if (atomic_load_explicit(&q->lock[k][i], memory_order_relaxed) >= 0) return true;
   return false;
}
/* Queues what mt_step_locks found. only_returns: leave the step's own locks alone. */
static void seq_apply(Plugin *s, int step, bool trig, bool only_returns) {
   int8_t lock[MT_LOCKS];
   int ids[MT_LOCKS], values[MT_LOCKS];
   for (int i = 0; i < MT_LOCKS; ++i) lock[i] = atomic_load_explicit(&pat_now(s)->lock[step][i], memory_order_relaxed);
   const int hold = rec_hold(s);
   if (hold >= 0) lock[hold >> 8] = (int8_t)(hold & 0xff);   /* a knob held while recording sounds on, whatever ends locks */
   const int n = mt_step_locks(s->lock_on, lock, trig, ids, values);
   for (int i = 0; i < n; ++i) {
      if (only_returns && values[i] >= 0) continue;
      s->queue[ids[i]] = (int8_t)(values[i] >= 0 ? values[i] : QUEUE_KIT);
      s->queued = true;
      atomic_store_explicit(&s->ui.active[ids[i]], (int8_t)values[i], memory_order_relaxed);
      if (values[i] < 0 && s->slide[ids[i]].count && !page_locked(pat_now(s), ids[i] >> 3)) s->slide[ids[i]].count = 0;
   }
   /* Slide (Mono Super): each parameter the pattern locks on this step, if the step is in the track's slide track, starts
      for the step that next locks it (0x2313c4). */
   int amount;
   uint64_t swing;
   if (only_returns || !s->super || !su_slide(s->super, s, step, &amount, &swing)) return;
   const MtPattern *q = pat_now(s);
   for (int id = 0; id < MT_LOCKS; ++id) {
      if (atomic_load_explicit(&q->lock[step][id], memory_order_relaxed) < 0) continue;
      int8_t column[MT_STEPS];
      for (int k = 0; k < MT_STEPS; ++k) column[k] = atomic_load_explicit(&q->lock[k][id], memory_order_relaxed);
      mt_slide_set(&s->slide[id], column, step, pat_length(q), mt_clocks[s->seq.speed], amount, swing);
   }
}

/* One of a step's messages (mt_step_msgs). The pitch's and the trigs' reach the track's own voice, in POLY too (0x24bb50),
 * voice 0 here: the pitch word alone (CC 99 0x70+t), the AMP, FILT and LFO cells (0x7f), the AMP's release (0x7e). */
static void seq_msg(Plugin *s, MtMsg m) {
   Voice *v = &s->voice[0];
   switch (m.kind) {
   case MT_MSG_ON: if (s->super) su_seq_note(s->super, s, m.a, 100); else note_play(s, m.a, 100, PEND_ON | PEND_FILT | PEND_LFO); break;
   case MT_MSG_OFF: if (s->super) su_seq_note(s->super, s, m.a, 0); else note_off(s, m.a); break;
   case MT_MSG_PITCH: {   /* in Mono Super moved by TRANSPOSE as a note is, and dropped if that takes it out of range (0x24bb50) */
      if (s->super && mx_seq_nrpn(s->super, s, 0, m.a)) break;   /* Mono Extra: to MIDI out, and there alone */
      const int note = s->super ? su_seq_pitch(s->super, s, m.a) : m.a;
      if (note >= 0) v->note = note;
   } break;
   case MT_MSG_TRIGS:
      if (s->super && mx_seq_nrpn(s->super, s, 1, m.a & 7)) break;
      voice_trig(v, (m.a & MT_TRIG_AMP ? PEND_ON : 0u) | (m.a & MT_TRIG_FILT ? PEND_FILT : 0u) | (m.a & MT_TRIG_LFO ? PEND_LFO : 0u)); break;
   default:
      if (s->super && mx_seq_nrpn(s->super, s, 2, 0)) break;
      v->pending = (v->pending & ~(unsigned)PEND_ON) | PEND_OFF; v->gate = false; break;
   }
}
/* The playhead reaches a step (0x234062, its messages sent as 0x23901e sends them): its locks, then its notes and trigs,
 * which go where MIDI in's go. Locks end at an AMP trig. */
static void seq_step(Plugin *s, int step) {
   if (s->super && su_muted(s->super, s)) {   /* a muted track's step sets no lock and plays nothing (0x2313c4, 0x234062) */
      s->seq_step = step;
      atomic_store_explicit(&s->ui.step, step, memory_order_relaxed);
      return;
   }
   const MtPattern *q = pat_now(s);
   const unsigned bits = pat_bits(q, step);
   seq_apply(s, step, bits & MT_TRIG_AMP, false);
   _Static_assert(UI_CHORD == MT_CHORD && UI_PAT_BYTES == UI_MASKS * 8 + 2 + MT_STEPS * (1 + MT_CHORD + MT_LOCKS), "a step's sizes");
   uint8_t chord[MT_CHORD], midi[128] = {0};
   for (int c = 0; c < MT_CHORD; ++c) chord[c] = atomic_load_explicit(&q->chord[step][c], memory_order_relaxed);
   if (s->poly) {   /* what MIDI in holds: what is held, but not by the sequencer */
      for (int k = 0; k < 128; ++k) midi[k] = s->poly_held[k];
      for (int i = 0; i < s->seq_nheld; ++i) midi[s->seq_held[i]] = 0;
   }
   MtMsg msg[4 * MT_HELD];
   const int pitch = atomic_load_explicit(&q->pitch[step], memory_order_relaxed);
   /* a step's chord goes out in POLY, and to a track whose arpeggiator the pattern has on (0x234062 reads its MODE at
      the pattern's +0x452; measured on the unit: a chord on a step is what the arpeggiator plays) */
   const int n = mt_step_msgs(bits, pitch, chord, s->poly || (s->super && su_arp_set(s->super, s)), midi, s->seq_held, &s->seq_nheld, msg);
   if (s->super && su_keys_held(s->super, s)) {
      /* While a key from outside is held on the track, the clock routine sends none of the step's messages (0x23901e reads
         0x2c02aa): the keys have the track. A step with a note or a NOTE OFF still empties the list of what the sequencer
         holds, with no note-offs. */
      if ((pitch != 0xff && (bits & 7) == 7) || (bits & MT_TRIG_OFF)) s->seq_nheld = 0;
   } else
      for (int i = 0; i < n; ++i) seq_msg(s, msg[i]);
   s->seq_step = step;
   atomic_store_explicit(&s->ui.step, step, memory_order_relaxed);
}
/* The pattern BANK and NUMBER ask for, each with its modulation. */
static int pat_wanted(const Plugin *s) {
   return 16 * (int)lrint(clamp(value(s, P_BANK) + s->mod[P_BANK], 0, hi_of(P_BANK))) + (int)lrint(clamp(value(s, P_NUMBER) + s->mod[P_NUMBER], 0, hi_of(P_NUMBER)));
}
/* What the editor shows: the pattern playing and the one waiting. */
static void pat_publish(Plugin *s) {
   atomic_store_explicit(&s->ui.cur, (uint8_t)s->seq.pat, memory_order_relaxed);
   atomic_store_explicit(&s->ui.next, (uint8_t)s->seq.next, memory_order_relaxed);
}
static void pat_play(Plugin *s, int k) {
   s->seq.pat = s->seq.next = k;
   pat_publish(s);
}
/* BANK or NUMBER moved (0x233cf8): stopped, the pattern changes now; playing, at the end of the one playing, as on the unit,
 * or with PATTERN CHANGE at NOW now, placed as a jump places it. Asking for the one playing again takes a waiting change back. */
static void seq_pattern(Plugin *s) {
   const int want = pat_wanted(s);
   if (s->seq_clock != SEQ_STOPPED && value(s, P_PAT_NOW) < 0.5) { s->seq.next = want; pat_publish(s); return; }
   if (want == s->seq.pat) { s->seq.next = want; pat_publish(s); return; }
   pat_play(s, want);
   s->seq_again = s->seq_clock != SEQ_STOPPED;
}
/* Runs clock c. placed: as at a start or a jump, which take the pattern asked for at once. */
static void seq_run(Plugin *s, int64_t c, bool placed) {
   if (s->super && mx_restart(s->super, s, c)) placed = true;
   if (placed) {
      if (s->super) mx_song_place(s->super, s, c);
      pat_play(s, pat_wanted(s));
      mt_seq_at(&s->seq, c, pat_length(pat_now(s)), pat_speed(pat_now(s)));
      if (s->super) mx_song_range(s->super, s, c, true);
      s->seq_step = s->seq.step;
      s->seq_again = false;
      if (!s->seq.clock) rec_arrive(s);
   }
   s->seq_clock = c;
   const bool row_ends = s->super && mx_song_end(s->super, s, c);
   const MtPattern *next = &s->ui.pat[s->seq.next];
   const int was = s->seq.pat, step = mt_seq_clock(&s->seq, pat_speed(pat_now(s)), pat_length(next), pat_speed(next));
   if (row_ends) mx_song_range(s->super, s, c, false);
   if (s->seq.pat != was) { pat_publish(s); if (s->super) mx_pattern_began(s->super, s, c); }
   if (placed) { s->swing_step = -1; memset(s->slide, 0, sizeof s->slide); }
   /* Swing (Mono Super): a step in the track's swing mask runs later by the pattern's amount, a fiftieth of a step for each
      point from 50% (the clock routine's timers, 0x23901e). The step counter goes on meanwhile. */
   const double late = step >= 0 && s->super ? su_swing(s->super, s, step) : 0;
   if (late > 0) { s->swing_step = step; s->swing_at = (double)c + late * mt_clocks[s->seq.speed]; }
   else if (step >= 0) seq_step(s, step);
   if (s->super) mx_ms_clock(s->super, s, c, step);
   for (int id = 0; id < MT_LOCKS; ++id) {   /* the slides move a clock: the knob's target, which the word follows by the slew (0x23ada6) */
      const int v = mt_slide_clock(&s->slide[id]);
      if (v >= 0) atomic_store_explicit(&s->ui.active[id], (int8_t)v, memory_order_relaxed);
   }
   if (!s->seq.clock) rec_arrive(s);   /* one clock before the step, as the clock routine's message (0x23a82c) */
   atomic_store_explicit(&s->ui.rec_step, (int8_t)s->seq.rec, memory_order_relaxed);
}
/* pos, frame: the playhead and one sample, in MIDI clocks. Each clock it enters runs
 * the firmware's clock routine (mt_seq_clock). A start or a jump puts it where the
 * pattern would be had it played from the start of the song at its present length
 * and speed; it then waits for the next step to begin. A pattern changed at once runs
 * the clock it came in again, so placed: on a step's first clock that step plays. */
static void seq_advance(Plugin *s, double pos, double frame) {
   pos += SEQ_LEAD * frame;
   const int64_t c = (int64_t)floor(pos);
   const bool running = s->seq_clock != SEQ_STOPPED;
   if (running && s->swing_step >= 0 && pos >= s->swing_at) { const int step = s->swing_step; s->swing_step = -1; seq_step(s, step); }
   if (running && s->super) mx_ms_late(s->super, s, pos);
   if (running && s->seq_again) seq_run(s, s->seq_clock, true);
   if (running && c == s->seq_clock) return;
   if (running && c == s->seq_clock - 1 && (double)s->seq_clock - pos < SEQ_SLACK * frame) return;
   seq_run(s, c, !running || c != s->seq_clock + 1);
}
/* A PATTERN change as far ahead as the steps run: on the beat a step starts on, it is in before that step. */
static void seq_ahead(Plugin *s, const clap_input_events_t *ev, uint32_t from, uint32_t count, double until) {
   for (uint32_t i = from; i < count; ++i) {
      const clap_event_header_t *h = ev->get(ev, i);
      if (!h || h->time > until) return;
      if (h->space_id == CLAP_CORE_EVENT_SPACE_ID && ((h->type == CLAP_EVENT_PARAM_VALUE && h->size >= sizeof(clap_event_param_value_t)
            && is_pattern((int)((const clap_event_param_value_t *)h)->param_id)) || (h->type == CLAP_EVENT_PARAM_MOD
            && h->size >= sizeof(clap_event_param_mod_t) && is_pattern((int)((const clap_event_param_mod_t *)h)->param_id))))
         event(s, h);
   }
}
/* A MIDI note on the running pattern: shown under its step, and by default it ends
 * every lock except the ones its own step holds. */
static void seq_note(Plugin *s) {
   if (s->seq_clock == SEQ_STOPPED) return;
   const int step = s->seq_step;
   atomic_fetch_add_explicit(&s->ui.notes[step], 1, memory_order_relaxed);
   if (value(s, P_LOCK_END) >= 0.5) seq_apply(s, step, true, true);
}
static void seq_unlock(Plugin *s) {   /* 0x2358e6: every locked parameter returns to the kit */
   for (int id = 0; id < MT_LOCKS; ++id)
      if (s->lock_on[id >> 3] >> (id & 7) & 1) {
         s->queue[id] = QUEUE_KIT;
         s->queued = true;
         atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);
      }
   memset(s->lock_on, 0, sizeof s->lock_on);
}
static void seq_stop(Plugin *s) {
   while (s->seq_nheld) {   /* the sequencer's notes end */
      const int key = s->seq_held[--s->seq_nheld];
      if (s->super) su_seq_note(s->super, s, key, 0); else note_off(s, key);
   }
   seq_unlock(s);
   s->swing_step = -1;
   memset(s->slide, 0, sizeof s->slide);
   s->seq_clock = SEQ_STOPPED;
   atomic_store_explicit(&s->ui.step, -1, memory_order_relaxed);
}

static Plugin *instances;
static bool plug_init(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
#ifndef MT_CHECK
   mt_gui_read_settings();   /* first: the new one has shown no texts yet */
#endif
   s->next = instances;
   instances = s;
   return true;
}
static void plug_destroy(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
   for (Plugin **i = &instances; *i; i = &(*i)->next)
      if (*i == s) { *i = s->next; break; }
#ifndef MT_CHECK
   if (s->gui) mt_gui_destroy(s->gui);
#endif
   free(s->down.kernel);
   free(s->up.kernel);
   free(s->up_ext.kernel);
   free(s);
}
static bool plug_activate(const clap_plugin_t *p, double rate, uint32_t min, uint32_t max) {
   (void)min; (void)max;
   Plugin *s = p->plugin_data;
   if (s->active || !isfinite(rate) || rate < 8000 || rate > 768000) return false;
   s->direct = rate == NATIVE;
   s->rate = rate;
   const bool fx = MT_FX(s->machine);
   uint32_t latency = fx ? MT_FRAMES : 0, warmup = 0;
   if (!s->direct) {
      const bool ok = rs_prepare(&s->down, NATIVE, rate) && (!fx || rs_prepare(&s->up, rate, NATIVE))
                   && (s->machine != MT_RINGMOD || rs_prepare(&s->up_ext, rate, NATIVE));
      if (!ok) {
         free(s->down.kernel); free(s->up.kernel); free(s->up_ext.kernel);
         s->down.kernel = s->up.kernel = s->up_ext.kernel = NULL;
         return false;
      }
      if (fx) {   /* as the FX plug-ins: the block is 16 x rate / 44100 host frames, read that much earlier that it is whole */
         warmup = (uint32_t)(s->up.half + ceil(s->down.half * rate / NATIVE) + 2);
         const uint32_t block = (uint32_t)ceil(MT_FRAMES * rate / NATIVE - 1e-9);
         s->down.offset = block * NATIVE / rate - MT_FRAMES;
         latency = warmup + block;
      } else latency = (uint32_t)lround(s->down.half * rate / NATIVE);   /* the resampler reads that far ahead */
   }
   s->warmup = warmup;
   reset(s);
   s->active = true;
   if (latency != s->latency) {
      s->latency = latency;
      const clap_host_latency_t *hl = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_LATENCY) : NULL;
      if (hl && hl->changed) hl->changed(s->host);
   }
   return true;
}
static void plug_deactivate(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
   free(s->down.kernel); free(s->up.kernel); free(s->up_ext.kernel);
   s->down.kernel = s->up.kernel = s->up_ext.kernel = NULL;
   s->active = false;
}
static bool plug_start(const clap_plugin_t *p) { (void)p; return true; }
static void plug_stop(const clap_plugin_t *p) { (void)p; }
static void plug_reset(const clap_plugin_t *p) { reset(p->plugin_data); }
#ifndef MT_CHECK
static void rec_done(const clap_plugin_t *p);
#endif
static void rescan(const Plugin *s, clap_param_rescan_flags what) {
   const clap_host_params_t *hp = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_PARAMS) : NULL;
   if (hp && hp->rescan) hp->rescan(s->host, what);
}
static void plug_on_main(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
#ifndef MT_CHECK
   if (atomic_exchange(&s->rec_ended, false)) rec_done(p);
#endif
   if (atomic_exchange(&s->text_dirty, false)) rescan(s, CLAP_PARAM_RESCAN_TEXT);
}

static void texts_changed(Plugin *s) {
   atomic_store(&s->text_dirty, true);
   if (s->host->request_callback) s->host->request_callback(s->host);
}

/* A parameter was set to x: another's text may come from it. */
static void text_follows(Plugin *s, int id, double was, double x) {
   if (x == was) return;   /* Mono Extra: PAGE and MULT too (a rescan at each click of their knobs, mostly no change, stalled Bitwig's editor) */
   if (list_field(id) == L_PAGE || list_field(id) == L_MULT) texts_changed(s);
   else if (id == P_LPKEY || id == P_HPKEY) texts_changed(s);   /* WDTH's and BASE's: in Hz or to the note */
   else {
      bool due = list_field(id) == L_DEST || list_field(id) == L_WAVE;   /* DPTH's and ADD's on PTCH */
      for (int k = 0; k < P_LFO; ++k) due |= k != id && mu_beside(mu_kind(s->machine, k)) == id;
      if (due) atomic_store_explicit(&s->text_due, true, memory_order_relaxed);
   }
}

static void event(Plugin *s, const clap_event_header_t *h) {
   if (!h || h->space_id != CLAP_CORE_EVENT_SPACE_ID) return;
   if (h->type == CLAP_EVENT_PARAM_VALUE && h->size >= sizeof(clap_event_param_value_t)) {
      const clap_event_param_value_t *e = (const void *)h;
      if (e->param_id < NPARAM && e->note_id == -1 && e->port_index == -1 && e->channel == -1 && e->key == -1 && isfinite(e->value)) {
         const int id = (int)e->param_id;
         const double x = clamp(e->value, lo_of(id), hi_of(id)), was = value(s, id);
         if (id < MT_LOCKS && x != was) atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);   /* a new value replaces a sounding lock, as a knob does on the unit */
         set_value(s, id, x);
         text_follows(s, id, was, x);
         if (id >= P_BANK) seq_pattern(s);
      }
   } else if (h->type == CLAP_EVENT_PARAM_MOD && h->size >= sizeof(clap_event_param_mod_t)) {
      const clap_event_param_mod_t *e = (const void *)h;
      if ((e->param_id <= P_LEVEL || is_pattern((int)e->param_id)) && e->note_id == -1 && e->port_index == -1 && e->channel == -1 && e->key == -1 && isfinite(e->amount))
      {
         s->mod[e->param_id] = clamp(e->amount, -127, 127);
         atomic_store_explicit(&s->ui.mod[e->param_id], (float)s->mod[e->param_id], memory_order_relaxed);
         if (is_pattern((int)e->param_id)) seq_pattern(s);
      }
   } else if ((h->type == CLAP_EVENT_NOTE_ON || h->type == CLAP_EVENT_NOTE_OFF) && h->size >= sizeof(clap_event_note_t)) {
      const clap_event_note_t *e = (const void *)h;
      if (e->key >= 0 && e->key < 128) {
         if (h->type == CLAP_EVENT_NOTE_OFF) host_off(s, e->key);
         else note_on(s, e->key, (int)lrint(clamp(isfinite(e->velocity) ? e->velocity : 0, 0, 1) * 127));
      }
   } else if (h->type == CLAP_EVENT_MIDI && h->size >= sizeof(clap_event_midi_t)) {
      const clap_event_midi_t *e = (const void *)h;
      const int status = e->data[0] & 0xf0, key = e->data[1] & 0x7f;
      if (status == 0x90 && e->data[2] > 0) note_on(s, key, e->data[2] & 0x7f);
      else if (status == 0x80 || status == 0x90) host_off(s, key);
      else if (status == 0xe0) s->bend = (e->data[2] & 0x7f) * 2 + ((e->data[1] & 0x7f) >> 6);
   }
}

/* The editor's edits to the host: begin, the latest value, end. Nothing is lost
 * when the host's queue is full: the flags stay set for the next try. */
static bool push_gesture(const clap_output_events_t *out, uint16_t type, int id) {
   const clap_event_param_gesture_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, type, 0}, (clap_id)id};   /* id: the host's */
   return out->try_push(out, &e.header);
}
static void ui_flush(Plugin *s, const clap_output_events_t *out) {
   if (!out || !out->try_push) return;
   for (int i = 0; i < NPARAM; ++i) {
      const unsigned seen = atomic_load_explicit(&s->ui_flag[i], memory_order_acquire);
      if (!(seen & (UI_TOUCH | UI_DIRTY)) && ((seen & UI_WANT) != 0) == s->ui_open[i]) continue;
      const unsigned f = atomic_fetch_and_explicit(&s->ui_flag[i], (uint8_t)UI_WANT, memory_order_acq_rel);
      bool ok = true;
      if (!s->ui_open[i]) {
         ok = push_gesture(out, CLAP_EVENT_PARAM_GESTURE_BEGIN, s->base + i);
         s->ui_open[i] = ok;
      }
      if (ok && (f & UI_DIRTY)) {
         const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, (clap_id)(s->base + i), NULL, -1, -1, -1, -1, value(s, i)};
         ok = out->try_push(out, &e.header);
      }
      if (ok && !(f & UI_WANT)) {
         ok = push_gesture(out, CLAP_EVENT_PARAM_GESTURE_END, s->base + i);
         if (ok) s->ui_open[i] = false;
      }
      if (!ok) {
         atomic_fetch_or_explicit(&s->ui_flag[i], (uint8_t)(f & (UI_TOUCH | UI_DIRTY)), memory_order_acq_rel);
         return;
      }
   }
}

/* The tempo and bar the cycles, the echo, HOLD and PORT are written by. Their texts change with the bar, and with the
 * tempo only while one reads in Hz or ms. */
static void follow_tempo(Plugin *s, const clap_event_transport_t *tr) {
   const bool sig = tr && (tr->flags & CLAP_TRANSPORT_HAS_TIME_SIGNATURE) && tr->tsig_num && tr->tsig_denom;
   const float bpm = (float)s->tempo, bar = sig ? (float)tr->tsig_num / tr->tsig_denom : 1;
   const float bpm_was = atomic_exchange_explicit(&s->ui.bpm, bpm, memory_order_relaxed), bar_was = atomic_exchange_explicit(&s->ui.bar, bar, memory_order_relaxed);
   if (bpm == bpm_was && bar == bar_was) return;
   const double echo = echo_whole(value(s, P_DTIM));
   if (s->machine == MT_DDRW && tick_of(bpm) != tick_of(bpm_was))   /* TIME rounds the fade to blocks */
      atomic_store_explicit(&s->text_due, true, memory_order_relaxed);
   bool changed = bar != bar_was || echo_ms(echo, bpm) < ECHO_MS || echo_ms(echo, bpm_was) < ECHO_MS;
   for (int l = 0; l < 3; ++l) {
      const double whole = lfo_cycle((int)lrint(value(s, P_LFO + 8 * l + L_SPD)), (int)lrint(value(s, P_LFO + 8 * l + L_MULT)));
      changed |= cycle_hz(whole, bpm) >= LFO_HZ || cycle_hz(whole, bpm_was) >= LFO_HZ;
      if (bpm != bpm_was && knob_word(value(s, P_LFO + 8 * l + L_INTL)) >> 6)   /* INTL's note value moves a little with the tempo */
         atomic_store_explicit(&s->text_due, true, memory_order_relaxed);
   }
   for (int k = 0; k < 2; ++k) {
      const double whole = mu_value(k ? MU_PORT : MU_HOLD, knob_word(value(s, k ? P_AMP + W_PORT : P_AMP + W_HOLD)), 0);
      changed |= whole > 0 && (echo_ms(whole, bpm) < ECHO_MS || echo_ms(whole, bpm_was) < ECHO_MS);
   }
   if (changed) texts_changed(s);
}

/* What a process call does before its frames: the tempo, the texts due, a loaded pattern, a stop. Whether the host plays, and
 * where. */
static bool process_begin(Plugin *s, const clap_process_t *pr, double *at, double *step) {
   s->tempo = pr->transport && (pr->transport->flags & CLAP_TRANSPORT_HAS_TEMPO) && isfinite(pr->transport->tempo) ? pr->transport->tempo : 120.0;
   follow_tempo(s, pr->transport);
   s->text_wait -= s->text_wait < pr->frames_count ? s->text_wait : pr->frames_count;
   if (!s->text_wait && atomic_exchange_explicit(&s->text_due, false, memory_order_relaxed)) {
      texts_changed(s);
      s->text_wait = (uint32_t)(s->rate / 5);
   }
   if (atomic_exchange_explicit(&s->pattern_loaded, false, memory_order_relaxed)) {
      seq_clear(s);
      s->seq_clock = SEQ_STOPPED;   /* a new pattern: placed again at the next sample, as at a start */
      pat_play(s, pat_wanted(s));
   }
   const clap_event_transport_t *tr = pr->transport;
   const bool playing = tr && (tr->flags & CLAP_TRANSPORT_IS_PLAYING) && (tr->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
   *at = playing ? (double)tr->song_pos_beats / (double)CLAP_BEATTIME_FACTOR : 0.0;
   *step = s->tempo / (60.0 * s->rate);
   if (!playing && s->seq_clock != SEQ_STOPPED) {
      if (atomic_exchange_explicit(&s->ui.rec, false, memory_order_relaxed)) {   /* STOP ends live recording */
         atomic_store(&s->rec_ended, true);
         if (s->host->request_callback) s->host->request_callback(s->host);
      }
      seq_stop(s);
   }
   seq_pattern(s);   /* stopped, a change that waited happens */
   rec_live(s);
   return playing;
}

static clap_process_status plug_process(const clap_plugin_t *p, const clap_process_t *pr) {
   Plugin *s = p->plugin_data;
   if (!s->active || !pr || pr->audio_outputs_count < 1) return CLAP_PROCESS_ERROR;
   clap_audio_buffer_t *out = &pr->audio_outputs[0];
   if (out->channel_count < 2 || (!out->data32 && !out->data64)) return CLAP_PROCESS_ERROR;
   double beat, per_frame;
   const bool playing = process_begin(s, pr, &beat, &per_frame);
   const clap_input_events_t *ev = pr->in_events;
   const uint32_t count = ev && ev->size && ev->get ? ev->size(ev) : 0;
   uint32_t next = 0;
   for (uint32_t n = 0; n < pr->frames_count; ++n) {
      if (playing) {   /* before the events: a step's locks precede its notes */
         seq_ahead(s, ev, next, count, n + SEQ_LEAD);
         seq_advance(s, (beat + n * per_frame) * 24.0, per_frame * 24.0);
      }
      for (; next < count; ++next) {
         const clap_event_header_t *h = ev->get(ev, next);
         if (h && h->time > n) break;
         event(s, h);
      }
      double x[4] = {0, 0, 0, 0}, y[2];
      for (uint32_t port = 0; port < 2 && port < pr->audio_inputs_count && MT_FX(s->machine); ++port) {   /* a missing input is silence */
         const clap_audio_buffer_t *b = &pr->audio_inputs[port];
         for (uint32_t c = 0; c < 2 && c < b->channel_count; ++c)
            x[2 * port + c] = b->data32 && b->data32[c] ? b->data32[c][n] : b->data64 && b->data64[c] ? b->data64[c][n] : 0;
      }
      host_frame(s, x, y);
      for (int c = 0; c < 2; ++c)
         if (out->data32) out->data32[c][n] = (float)y[c]; else out->data64[c][n] = y[c];
   }
   for (; next < count; ++next) event(s, ev->get(ev, next));
   ui_flush(s, pr->out_events);
   out->constant_mask = 0;
   return CLAP_PROCESS_CONTINUE;
}

/* ---- extensions ------------------------------------------------------------ */

/* An effect has the main input, and RINGMOD a sidechain for EXT too. */
static uint32_t ports_count(const clap_plugin_t *p, bool input) {
   const int m = ((const Plugin *)p->plugin_data)->machine;
   return !input ? 1 : !MT_FX(m) ? 0 : m == MT_RINGMOD ? 2 : 1;
}
static bool ports_get(const clap_plugin_t *p, uint32_t i, bool input, clap_audio_port_info_t *port) {
   if (i >= ports_count(p, input) || !port) return false;
   memset(port, 0, sizeof *port);
   port->id = i;
   snprintf(port->name, sizeof port->name, "%s", !input ? "Stereo Out" : i ? "Ext In" : "Stereo In");
   port->flags = (i ? 0 : CLAP_AUDIO_PORT_IS_MAIN) | CLAP_AUDIO_PORT_SUPPORTS_64BITS | CLAP_AUDIO_PORT_REQUIRES_COMMON_SAMPLE_SIZE;
   port->channel_count = 2;
   port->port_type = CLAP_PORT_STEREO;
   port->in_place_pair = CLAP_INVALID_ID;
   return true;
}
static const clap_plugin_audio_ports_t ports = {ports_count, ports_get};

static bool hidden(int m, int id) { return id < 8 && (machines[m].unused >> id & 1); }
static void param_name(int m, int id, char *out, size_t cap) {
   if (id < P_AMP) snprintf(out, cap, "%s", machines[m].label[id]);
   else if (id < P_LFO) snprintf(out, cap, "%s %s", page_name[id / 8], knob_label[id / 8 - 1][id % 8]);
   else if (id < P_LEVEL) snprintf(out, cap, "LFO%d %s", (id - P_LFO) / 8 + 1, lfo_label[(id - P_LFO) % 8]);
   else if (id < P_ASSIGN) snprintf(out, cap, "%s", track_label[id - P_LEVEL]);
   else if (id >= P_BANK) snprintf(out, cap, "%s", id == P_BANK ? "PATTERN BANK" : id == P_NUMBER ? "PATTERN NUMBER" : "PATTERN CHANGE");
   else snprintf(out, cap, "%s %d %s", id - P_ASSIGN < 6 ? "VEL" : "KEY", (id - P_ASSIGN) / 3 % 2 + 1, assign_field[(id - P_ASSIGN) % 3]);
}

static uint32_t params_count(const clap_plugin_t *p) { (void)p; return NPARAM; }
static bool params_info(const clap_plugin_t *p, uint32_t i, clap_param_info_t *pi) {
   const Plugin *s = p->plugin_data;
   if (i >= NPARAM || !pi) return false;
   memset(pi, 0, sizeof *pi);
   pi->id = i;
   pi->flags = hidden(s->machine, (int)i) ? CLAP_PARAM_IS_HIDDEN
             : CLAP_PARAM_IS_AUTOMATABLE | CLAP_PARAM_REQUIRES_PROCESS | (i <= P_LEVEL || is_pattern((int)i) ? CLAP_PARAM_IS_MODULATABLE : 0)
               | (stepped((int)i) ? CLAP_PARAM_IS_STEPPED : 0);
   param_name(s->machine, (int)i, pi->name, sizeof pi->name);
   if (i < P_LFO) snprintf(pi->module, sizeof pi->module, "%s", page_name[i / 8]);
   else if (i < P_LEVEL) snprintf(pi->module, sizeof pi->module, "LFO%d", (int)(i - P_LFO) / 8 + 1);
   else snprintf(pi->module, sizeof pi->module, i < P_ASSIGN ? "TRACK" : i < P_BANK ? "ASSIGN" : "PATTERN");
   pi->min_value = lo_of((int)i);
   pi->max_value = hi_of((int)i);
   pi->default_value = def_of(s->machine, (int)i);
   return true;
}
static bool params_get(const clap_plugin_t *p, clap_id id, double *v) {
   if (id >= NPARAM || !v) return false;
   *v = value(p->plugin_data, (int)id);
   return true;
}

/* What an LFO's DEST names, on the page its PAGE selects. */
static const char *dest_name(int m, int page, int dest) {
   if (page == 0) return range_name[dest];
   if (page == 1) return machines[m].label[dest];
   if (page <= 4) return knob_label[page - 2][dest];
   if (page <= 7) return lfo_label[dest];
   return midi_label[dest];
}
MtLfoRoute mt_ui_lfo_route(const clap_plugin_t *p, int l, const int edit[3]) {
   const Plugin *s = p->plugin_data;
   const int id = P_LFO + 8 * l;
   int v[3];
   for (int i = 0; i < 3; ++i) {
      const int k = id + (i == 2 ? L_DPTH : i);
      const double x = !edit ? active_or(s, k) : edit[i] >= 0 ? edit[i] : value(s, k);
      v[i] = (int)lrint(clamp(x, 0, hi_of(k)));
   }
   const uint32_t live = atomic_load_explicit(&s->ui.lfo_route[l], memory_order_relaxed);
   if (!edit && (live >> 16) == route_bits(v[0], v[1], v[2]) + 1 && ((live >> 10) & 15) <= 8) {
      v[0] = (live >> 10) & 15;
      v[1] = (live >> 7) & 7;
      v[2] = live & 127;
   }
   const int page = v[0], dest = v[1];
   const char *group = page >= 1 && page <= 4 ? page_name[page - 1] : lfo_page[page];
   MtLfoRoute r = {.page = page, .dest = dest, .depth = v[2],
                   .available = !(page == 1 && hidden(s->machine, dest))};
   if (page == 1 && !r.available) snprintf(r.name, sizeof r.name, "SYN %c", 'A' + dest);
   else snprintf(r.name, sizeof r.name, "%s %s", group, dest_name(s->machine, page, dest));
   return r;
}
/* List knobs have one position per entry, although their backing words are
 * continuous. Use the same selection thresholds as mt_lfo_evaluate. */
static uint16_t motion_pos(int id, int32_t w) {
   if (id >= P_LFO) {
      const int field = (id - P_LFO) % 8, n = lfo_size[field];
      if (n) {
         const int i = field == L_DEST ? mt_dest(w) : mt_list(w, n);
         return (uint16_t)((12700 * i + (n - 1) / 2) / (n - 1));
      }
   }
   return (uint16_t)((w * 100 + 32768) >> 16);
}
void mt_ui_lfo_spans(const clap_plugin_t *p, const MtLfoRoute routes[3], MtLfoSpan out[UI_LOCKS]) {
   const Plugin *s = p->plugin_data;
   memset(out, 0, UI_LOCKS * sizeof *out);
   for (int l = 0; l < 3; ++l) {
      const uint64_t v = atomic_load_explicit(&s->ui.lfo_motion[l], memory_order_relaxed);
      const int id = (int)(v >> 49) - 8;
      if (id < 0 || id >= UI_LOCKS) continue;
      const unsigned sources = (v >> 46) & 7;
      const unsigned visible = sources & mt_lfo_sources(routes, 1 + id / 8, id % 8);
      if (!visible) continue;
      out[id] = (MtLfoSpan){motion_pos(id, (v >> 23) & 0x7fffff), motion_pos(id, v & 0x7fffff), visible};
   }
}
static bool bipolar(int m, int id) {
   if (id < P_AMP) return machines[m].bipolar >> id & 1;
   if (id >= P_ASSIGN) return is_assign(id) && (id - P_ASSIGN) % 3 == 2;   /* ADD: knob - 64 */
   return id < P_LFO && (knob_bipolar[id / 8 - 1] >> (id % 8) & 1);
}
/* ENS's PCH2-4: the step of ms_ens_steps a knob value selects, and its interval in semitones */
static bool is_ens_pitch(int m, int id) { return (m == MT_ENS || m == MT_DENS) && id >= P_SYN && id < P_SYN + 3; }   /* Mono Extra: DENS has ENS's PCH2-4 */
static int ens_step(double v) {
   int k = (int)(lrint(clamp(v, 0, 127) * 65536.0) >> 16), s = 0;
   while (k >= ms_ens_steps[s].run) k -= ms_ens_steps[s++].run;
   return s;
}
static double ens_semitones(int s) {
   return ms_ens_steps[s].num ? 12 * log2((double)ms_ens_steps[s].num / ms_ens_steps[s].den) : ms_ens_steps[s].semi;
}
/* SYN knobs the unit shows as words or ratios (the main OS's knob descriptors at
 * 0x258f58): STON and PWRS as OFF/ON; FM+ STAT's and PAR's xFRQ as one of the 24
 * listed ratios, DYN's 1FRQ (2 x knob) and 2FRQ (4 x knob^2) as the ratio. */
static bool is_onoff(int m, int id) {
   return (m == MT_NOIS && id == P_SYN + 2) || (m == MT_PULS && id == P_SYN + 6) || (m == MT_VO6 && id == P_SYN + MV_VSW) || (m == MT_SID && id == P_SYN + 2) || (m == MT_WAVE && id == P_SYN + 3);
}
/* Mono Extra: the lists of SID's and the DigiPRO machines' knobs, as the OS's machine records name them (0x259360..); an entry is
 * the knob's share of the list, which is also where the DSP's own thresholds lie. The Digibank's names are the factory waves', from
 * the unit's flash; six of them end in letters its font draws at the three codes after Z. */
static const char *const sid_wave[5] = {"TRI", "SAW", "PULS", "MIX", "NOIS"}, *const sid_mod[4] = {"OFF", "RING", "SYNC", "R+S"}, *const sid_msrc[2] = {"MFRQ", "PRCH"};
static const char *const dpro_sync[3] = {"OFF", "SFRQ", "PRCH"};
static const char *const dpro_wave[32] = {"S01", "S02", "S03", "S04", "S05", "S06", "S07", "S08", "S09", "S10", "S11", "S12", "S13", "S14", "S15", "S16",
   "S17", "S18", "S19", "S20", "S21", "S22", "S23", "S24", "S25", "S26", "S27", "S28", "S29", "S30", "S31", "S32"};
static const char *const dpro_bank[64] = {"SINE", "HSIN", "TRI", "ZOID", "SQR", "SAW", "ISAW", "RND", "SYN1", "SYN2", "SYN3", "SYN4", "SYN5", "SYN6", "SYN7", "SYN8",
   "ORG1", "ORG2", "ORG3", "ORG4", "ORG5", "ORG6", "ORG7", "ORG8", "ORG9", "ORGA", "ORGB", "ORGC", "ORGD", "ELP1", "ELP2", "ELP3",
   "STR1", "STR2", "STR3", "STR4", "STR5", "STR6", "STR7", "STR8", "WND1", "WND2", "WND3", "WND4", "WND5", "WND6", "WND7", "WND8",
   "MALA", "MALO", "MALU", "MAL[", "MALE", "MALI", "MAL\\", "MAL]", "FEMA", "FEMO", "FEMU", "FEM[", "FEME", "FEMI", "FEM\\", "FEM]"};
static int syn_list(int m, int id, const char *const **names) {
   if (m == MT_SID && id == P_SYN + 3) { *names = sid_wave; return 5; }
   if (m == MT_SID && id == P_SYN + 4) { *names = sid_mod; return 4; }
   if (m == MT_SID && id == P_SYN + 5) { *names = sid_msrc; return 2; }
   if (m == MT_WAVE && id == P_SYN + 0) { *names = dpro_wave; return 32; }
   if (m == MT_WAVE && id == P_SYN + 4) { *names = dpro_sync; return 3; }
   if ((m == MT_DDRW && (id == P_SYN + 0 || id == P_SYN + 2)) || (m == MT_DENS && id == P_SYN + 3)) { *names = dpro_bank; return 64; }
   return 0;
}
/* VO-6's CONS: one of its 21 by the knob (mv_index), named as the unit names them. */
static const char *const vo6_cons[21] = {"-", "B", "D", "F", "G", "H", "J", "K", "L", "M", "N", "P", "R", "RR", "S", "SJ", "T", "TJ", "TH", "V", "Z"};
static bool is_cons(int m, int id) { return m == MT_VO6 && id == P_SYN + MV_CONS; }
static bool is_listed(int m, int id) { return (m == MT_STAT && (id == 0 || id == 4)) || (m == MT_PAR && (id == 0 || id == 2 || id == 4)); }
static bool is_dyn_ratio(int m, int id) { return m == MT_DYN && (id == 0 || id == 4); }
static double dyn_ratio(int id, int32_t w) { const double x = w / 8388608.0; return id ? 4 * x * x : 2 * x; }
/* As the unit writes a ratio: these as fractions, others with three decimals
 * below 1 and two above, cut off, x.00 and x.50 shortened; the 24 listed ratios
 * of 1 and above as plain numbers. */
static void ratio_text(char *out, uint32_t cap, double r, bool listed) {
   static const unsigned char named[16][2] = {{1, 64}, {1, 32}, {1, 16}, {3, 32}, {1, 8}, {5, 32}, {3, 16}, {1, 4},
                                              {5, 16}, {3, 8}, {7, 16}, {1, 2}, {9, 16}, {5, 8}, {3, 4}, {7, 8}};
   for (int i = 0; i < 16; ++i)
      if (r * named[i][1] == named[i][0]) { snprintf(out, cap, "%d/%d", named[i][0], named[i][1]); return; }
   const int c = (int)floor(r * 100);
   if (listed) snprintf(out, cap, "%g", r);
   else if (r == 0) snprintf(out, cap, "0.0");
   else if (r < 1) snprintf(out, cap, ".%03d", (int)floor(r * 1000));
   else if (c % 100 == 0 || c % 100 == 50) snprintf(out, cap, "%d.%d", c / 100, c % 100 / 10);
   else snprintf(out, cap, "%d.%02d", c / 100, c % 100);
}
/* DYN's texts where the unit's own list departs from that rule */
static const char *dyn_fix(int id, int32_t w) {
   if (w & 0xffff) return NULL;
   const int k = w >> 16;
   return k == 127 ? (id ? "4.0" : "2.0") : !id ? NULL : k == 2 ? ".001" : k == 24 ? "9/64" : NULL;
}
/* a typed number or fraction ("3/2"); 2 when it was a fraction */
static int parse_number(const char *text, double *x) {
   char *end = NULL;
   *x = strtod(text, &end);
   if (end == text || !isfinite(*x)) return 0;
   if (*end != '/') return 1;
   const char *den = end + 1;
   const double d = strtod(den, &end);
   if (end == den || !(d > 0) || !isfinite(d)) return 0;
   *x /= d;
   return 2;
}
/* a signed number, without the sign when it reads as zero ("0.0", not "+0.0" or "-0.0") */
/* A01 to H16: eight banks of sixteen. */
static void signed_text(char *out, uint32_t cap, const char *fmt, double x) {
   snprintf(out, cap, fmt, x);
   if ((out[0] == '+' || out[0] == '-') && out[1] && strspn(out + 1, "0.") == strlen(out + 1)) memmove(out, out + 1, strlen(out));
}
/* A length: whole bars and their fractions, below a bar the nearest note value and how much
 * longer or shorter it is. brief: what fits an LFO tab. */
static void note_text(const Plugin *s, double whole, bool brief, char *out, uint32_t cap) {
   const double bar = atomic_load_explicit(&s->ui.bar, memory_order_relaxed);
   double near = bar;
   char name[16] = "";
   for (int d = 0; d < 9; ++d)
      for (int kind = 0; kind < 3; ++kind) {   /* straight, dotted, triplet */
         const double x = (kind == 1 ? 1.5 : kind == 2 ? 2.0 / 3 : 1) / (1 << d);
         if (x >= bar - 1e-9 || x > 1 || fabs(log(whole / x)) >= fabs(log(whole / near))) continue;
         near = x;
         if (kind == 1) snprintf(name, sizeof name, "3/%d", 2 << d);
         else snprintf(name, sizeof name, kind ? "1/%dT" : "1/%d", 1 << d);
      }
   if (!name[0]) {
      const double bars = whole / bar;
      snprintf(name, sizeof name, "%.*f", bars < 10 ? 2 - brief : bars < 100 && !brief, bars);
      if (strchr(name, '.')) {   /* 2, not 2.00 */
         size_t n = strlen(name);
         while (name[n - 1] == '0') name[--n] = 0;
         if (name[n - 1] == '.') name[--n] = 0;
      }
      snprintf(out, cap, "%s%s bar%s", fabs(bars - strtod(name, NULL)) > 1e-6 ? "\u2248" : "", name, strcmp(name, "1") ? "s" : "");
      return;
   }
   const int percent = (int)lrint(100 * (whole / near - 1));
   if (fabs(whole / near - 1) < 1e-6) snprintf(out, cap, "%s", name);
   else if (brief || !percent) snprintf(out, cap, "\u2248%s", name);
   else snprintf(out, cap, "\u2248%s %s%d%%", name, percent < 0 ? "\u2212" : "+", abs(percent));
}
/* An LFO's cycle, in Hz when it is fast. */
static void cycle_text(const Plugin *s, int spd, int mult, bool brief, char *out, uint32_t cap) {
   const double whole = lfo_cycle(spd, mult), hz = cycle_hz(whole, atomic_load_explicit(&s->ui.bpm, memory_order_relaxed));
   if (spd <= 0) snprintf(out, cap, "stopped");
   else if (hz >= LFO_HZ) snprintf(out, cap, "%.*f Hz", !brief, hz);
   else note_text(s, whole, brief, out, cap);
}
/* DTIM and how far apart its echoes are. */
static void echo_text(const Plugin *s, double v, char *out, uint32_t cap) {
   const double whole = echo_whole(v), ms = echo_ms(whole, atomic_load_explicit(&s->ui.bpm, memory_order_relaxed));
   const double x = lrint(clamp(v, 0, 127) * 10) / 10.0;
   char t[32];
   if (ms < ECHO_MS) snprintf(t, sizeof t, "%.1f ms", ms);
   else note_text(s, whole, false, t, sizeof t);
   snprintf(out, cap, "%.1f (%s)", x < 256 * whole - 0.5 ? x : x - 0.1, t);   /* 63.46 plays as 63 and reads 63.4: 63.5 plays as 64 */
}
/* A typed length in whole notes: "1/4", "3/16", "1/8T", "1/8.", "2 bars", "5 Hz", "250 ms". Not a plain number: that is the knob's own. */
static bool cycle_typed(const Plugin *s, const char *text, double *whole) {
   char *end = NULL;
   const double x = strtod(text, &end);
   if (end == text || !isfinite(x) || !(x > 0)) return false;
   if (*end == '/') {
      const char *den = end + 1;
      const long d = strtol(den, &end, 10);   /* an integer: the dot of "1/8." is not a decimal point */
      if (end == den || d <= 0) return false;
      *whole = x / d;
      if (*end == 'T' || *end == 't') { *whole *= 2.0 / 3; ++end; }
      else if (*end == '.' || *end == 'D' || *end == 'd') { *whole *= 1.5; ++end; }
   } else {
      while (*end == ' ') ++end;
      if (!strncasecmp(end, "bar", 3)) {
         *whole = x * atomic_load_explicit(&s->ui.bar, memory_order_relaxed);
         end += end[3] == 's' || end[3] == 'S' ? 4 : 3;
      } else if (!strncasecmp(end, "hz", 2)) {
         *whole = cycle_hz(x, atomic_load_explicit(&s->ui.bpm, memory_order_relaxed));   /* x cycles a second: hz and whole change places */
         end += 2;
      } else if (!strncasecmp(end, "ms", 2)) {
         *whole = cycle_hz(1000 / x, atomic_load_explicit(&s->ui.bpm, memory_order_relaxed));
         end += 2;
      } else return false;
   }
   while (*end == ' ') ++end;
   return !*end;
}
/* The SPD and MULT nearest to a cycle. Of equal ones the MULT it has now, then the lowest, where SPD is finest. */
static bool cycle_pick(double whole, int mult_now, int *spd, int *mult) {
   const double product = 128.0 / whole;
   if (!(product >= 0.5 && product <= 8192)) return false;   /* 256 bars of 4/4 to 1/64: what 1 to 8128 rounds to */
   double gap = 1e9;
   for (int i = -1; i < 7; ++i) {
      const int m = i < 0 ? mult_now : i, k = (int)clamp(round(product / (1 << m)), 1, 127);
      const double d = fabs(log((k << m) / product));
      if (d < gap - 1e-9) { gap = d; *spd = k; *mult = m; }
   }
   return true;
}
_Static_assert(MU_ID_BASE == P_FILT && MU_ID_DSND == P_EFX + 4 && MU_ID_DBAS == P_EFX + 6 && MU_ID_LFO == P_LFO && MU_ID_LEVEL == P_LEVEL && MU_ID_ASSIGN == P_ASSIGN, "ids");
/* The knobs that read in real units too, in brackets: SPD, DTIM and mono_track_units.h's. */
static bool precise(int m, int id) { return list_field(id) == L_SPD || id == P_DTIM || mu_kind(m, id); }
static _Atomic bool precise_hidden;   /* a setting of the editor's: none of them reads so, in any instance */
bool mt_ui_precise_hidden(void) { return atomic_load_explicit(&precise_hidden, memory_order_relaxed); }
/* The parameter such a text also comes from: MULT for an SPD, DEL for DEP, DPTH's and ADD's DEST. -1: none. */
static int beside(int m, int id) {
   const MuKind kind = mu_kind(m, id);
   if (list_field(id) == L_SPD) return id - L_SPD + L_MULT;
   return kind == MU_DPTH ? id - L_DPTH + L_DEST : kind == MU_ADD ? id - 1 : mu_beside(kind);
}
static void number_text(int m, int id, double v, char *out, uint32_t cap) {
   if (bipolar(m, id)) signed_text(out, cap, stepped(id) ? "%+.0f" : "%+.1f", v - 64);
   else snprintf(out, cap, stepped(id) ? "%.0f" : "%.1f", v);
}
/* What a knob's value is in: BASE's and WDTH's are to the note while the filter follows it; DPTH's and ADD's on PTCH alone. */
static MuKind depth_kind(int wave) {
   return wave < 6 ? MU_DPTH : wave == 10 ? MU_DPTH_RND : wave & 1 ? MU_DPTH_DOWN : MU_DPTH_UP;   /* EXP, IEXP, RMP and IRMP go one way */
}
static MuKind kind_of(const Plugin *s, int id) {
   const MuKind kind = mu_kind(s->machine, id);
   if (kind == MU_DPTH || kind == MU_ADD) {
      const int wave = kind == MU_DPTH ? (int)lrint(value(s, id - L_DPTH + L_WAVE)) : 0;
      if (lrint(value(s, kind == MU_DPTH ? id - L_DPTH + L_PAGE : id - 2)) != 0) return MU_NONE;
      return kind == MU_ADD ? kind : depth_kind(wave);
   }
   return kind == MU_BASE && value(s, P_HPKEY) >= 0.5 ? MU_BASE_KEY : kind == MU_WDTH && value(s, P_LPKEY) >= 0.5 ? MU_WDTH_KEY : kind;
}
static void real_text(const Plugin *s, MuKind kind, double x, char *out, uint32_t cap) {
   if (mu_unit(kind) != MU_NOTE) { mu_text(kind, x, out, cap); return; }
   const double ms = echo_ms(x, atomic_load_explicit(&s->ui.bpm, memory_order_relaxed));
   if (!(x > 0)) snprintf(out, cap, kind == MU_HOLD ? "none" : "off");
   else if (ms < ECHO_MS) snprintf(out, cap, "%.1f ms", ms);
   else note_text(s, x, false, out, cap);
}
/* A knob, and what it does at the value that reads so. */
static void unit_text(const Plugin *s, MuKind kind, int id, double v, double by, char *out, uint32_t cap) {
   double x = stepped(id) ? lrint(clamp(v, 0, 127)) : lrint(clamp(v, 0, 127) * 10) / 10.0;
   const int32_t side = kind == MU_INTL || kind == MU_DTIME ? tick_of(atomic_load_explicit(&s->ui.bpm, memory_order_relaxed)) : knob_word(by);   /* INTL and DDRW TIME use tempo */
   const int step = mu_step(kind, knob_word(v), side), reads = mu_step(kind, knob_word(x), side);
   x += step < reads ? -0.1 : step > reads ? 0.1 : 0;   /* 63.96 plays as 63 and reads 63.9 */
   char n[32], t[32];
   number_text(s->machine, id, x, n, sizeof n);
   if (kind == MU_WID_DD) mu_dd_text(knob_word(x), side, t, sizeof t);
   else real_text(s, kind, mu_value(kind, knob_word(x), side), t, sizeof t);
   snprintf(out, cap, "%s (%s)", n, t);
}
/* by: the value of the parameter beside() names. */
/* hide: the unit's own text alone (Mono Extra's LCD asks so whatever the setting). */
static void text_for(const Plugin *s, int id, double v, double by, char *out, uint32_t cap, bool hide) {
   const int m = s->machine;
   const MuKind kind = hide ? MU_NONE : kind_of(s, id);
   if (kind) unit_text(s, kind, id, v, by, out, cap);
   else if (list_field(id) >= 0) {
      const int k = (int)lrint(clamp(v, 0, hi_of(id)));
      switch (list_field(id)) {
      case L_PAGE: snprintf(out, cap, "%s", lfo_page[k]); break;
      case L_DEST: snprintf(out, cap, "%s", dest_name(m, (int)lrint(value(s, id - 1)), k)); break;
      case L_TRIG: snprintf(out, cap, "%s", lfo_trig[k]); break;
      case L_WAVE: snprintf(out, cap, "%s", lfo_wave[k]); break;
      case L_MULT: snprintf(out, cap, "%s", lfo_mult[k]); break;
      case L_SPD: {   /* the cycle beside it, as Mono Delay's Time has its milliseconds */
         char t[32];
         if (hide) { snprintf(out, cap, "%d", k); break; }
         cycle_text(s, k, (int)lrint(by), false, t, sizeof t);
         snprintf(out, cap, "%d (%s)", k, t);
         break;
      }
      default: snprintf(out, cap, "%d", k); break;
      }
   } else if (is_assign(id)) signed_text(out, cap, "%+.0f", (double)(lrint(clamp(v, 0, 127)) - 64));   /* ADD */
   else if (id == P_BANK) snprintf(out, cap, "%c", 'A' + (int)lrint(clamp(v, 0, hi_of(id))));
   else if (id == P_NUMBER) snprintf(out, cap, "%d", (int)lrint(clamp(v, 0, hi_of(id))) + 1);
   else if (id == P_PAT_NOW) snprintf(out, cap, "%s", v >= 0.5 ? "NOW" : "AT END");
   else if (is_switch(id)) snprintf(out, cap, "%s", v >= 0.5 ? "ON" : "OFF");
   else if (is_ens_pitch(m, id)) {   /* unison mutes the oscillator; the just intervals show their cents and ratio */
      const int st = ens_step(v);
      if (ms_ens_steps[st].num) snprintf(out, cap, "%+.2f st (%d/%d)", ens_semitones(st), ms_ens_steps[st].num, ms_ens_steps[st].den);
      else if (ms_ens_steps[st].semi) snprintf(out, cap, "%+d st", ms_ens_steps[st].semi);
      else snprintf(out, cap, "OFF");
   } else if (is_onoff(m, id)) snprintf(out, cap, "%s", knob_word(v) >= 0x400000 ? "ON" : "OFF");
   else if (syn_list(m, id, &(const char *const *){NULL})) {
      const char *const *names;
      const int n = syn_list(m, id, &names), e = (int)(((int64_t)knob_word(v) * n) >> 23);
      if (names == dpro_bank && s->waves && s->waves[e]) {   /* a user's waveform in the place: its own four letters */
         char own[5] = {0};
         for (int i = 0; i < 4; ++i) { const char c = s->wave_names[e][i]; own[i] = c >= 0x20 && c < 0x7f ? c : c ? '?' : 0; }
         snprintf(out, cap, "%s", own[0] ? own : "USER");
      } else snprintf(out, cap, "%s", names[e]);
   }
   else if (is_cons(m, id)) snprintf(out, cap, "%s", vo6_cons[mv_index(knob_word(v))]);
   else if (is_listed(m, id)) ratio_text(out, cap, mf_ratio_of(knob_word(v)) / 1048576.0, true);
   else if (is_dyn_ratio(m, id)) {
      const char *fix = dyn_fix(id, knob_word(v));
      if (fix) snprintf(out, cap, "%s", fix);
      else ratio_text(out, cap, dyn_ratio(id, knob_word(v)), false);
   } else if (id == P_BEND) snprintf(out, cap, "%s", range_name[(int)lrint(clamp(v, 0, 7))]);
   else if (id == P_MTUNE) snprintf(out, cap, "%.1f Hz", lrint(clamp(v, 400, 499.9) * 10) / 10.0);
   else if (id == P_DTIM && !hide) echo_text(s, v, out, cap);
   else number_text(m, id, v, out, cap);
}
static void text_of(const Plugin *s, int id, double v, double by, char *out, uint32_t cap) { text_for(s, id, v, by, out, cap, atomic_load_explicit(&precise_hidden, memory_order_relaxed)); }
static bool params_to_text(const clap_plugin_t *p, clap_id cid, double v, char *out, uint32_t cap) {
   const Plugin *s = p->plugin_data;
   if (cid >= NPARAM || !out || !cap || !isfinite(v)) return false;
   const int by = beside(s->machine, (int)cid);
   text_of(s, (int)cid, v, by < 0 ? 0 : value(s, by), out, cap);
   return true;
}
static int match(const char *text, const char *const *names, int n) {
   for (int i = 0; i < n; ++i)
      if (!strcasecmp(text, names[i])) return i;
   return -1;
}
static bool value_of(const Plugin *s, int id, const char *text, double by, double *v) {
   if (id == P_BANK) {   /* "A" to "H", "c" too */
      const int bank = toupper((unsigned char)text[0]) - 'A';
      if (bank < 0 || bank > hi_of(id) || text[1]) return false;
      *v = bank;
      return true;
   }
   if (id == P_NUMBER) {   /* "1" to "16", "05" too */
      char *end = NULL;
      const long n = isdigit((unsigned char)text[0]) ? strtol(text, &end, 10) : 0;
      if (n < 1 || n > 16 || *end) return false;
      *v = n - 1;
      return true;
   }
   if (id == P_PAT_NOW) {
      if (!strcasecmp(text, "at end") || !strcasecmp(text, "end")) { *v = 0; return true; }
      if (!strcasecmp(text, "now")) { *v = 1; return true; }
   }
   if (list_field(id) >= 0) {
      const char *const *list[8] = {lfo_page, NULL, lfo_trig, lfo_wave, lfo_mult, NULL, NULL, NULL};
      const int f = list_field(id);
      if (list[f]) {
         const int i = match(text, list[f], lfo_size[f]);
         if (i >= 0) { *v = i; return true; }
      } else if (f == L_DEST) {
         const int page = (int)lrint(value(s, id - 1));
         for (int d = 0; d < 8; ++d)
            if (!strcasecmp(text, dest_name(s->machine, page, d))) { *v = d; return true; }
      }
   }
   const int m = s->machine;
   const bool spd = list_field(id) == L_SPD;
   if (precise(m, id)) {
      double whole;
      const MuKind kind = kind_of(s, id);
      if (kind && mu_unit(kind) == MU_NOTE) {
         if (kind != MU_DTIME && !strcasecmp(text, kind == MU_HOLD ? "none" : "off")) { *v = 0; return true; }
         const int tick = kind == MU_INTL || kind == MU_DTIME ? tick_of(atomic_load_explicit(&s->ui.bpm, memory_order_relaxed)) : 0;
         if (cycle_typed(s, text, &whole)) return mu_find(kind, whole, tick, v);
         if (kind == MU_DTIME && !strncmp(text, "\u2248", 3)) {   /* an approximate note label pasted on its own */
            for (int k = 1; k <= 127; ++k) {
               char label[32];
               real_text(s, kind, mu_fade_whole(k << 16, tick), label, sizeof label);
               if (!strcasecmp(text, label)) { *v = k; return true; }
            }
         }
      } else if (kind) {
         if (mu_typed(kind, text, knob_word(by), v)) return true;
      } else if ((spd || id == P_DTIM) && cycle_typed(s, text, &whole)) {   /* a host types one parameter: the SPD for the MULT there is, if it reaches */
         const double k = spd ? 128.0 / whole / (1 << (int)lrint(by)) : 256 * whole;
         if (!(k >= 0.5 && (spd ? k <= 128 : k < 128.5))) return false;
         *v = spd ? clamp(round(k), 1, 127) : round(k) - 1;
         return true;
      }
      char *end = NULL;   /* else only its number, as "64" or "64 (2 bars)": a misspelt length is no value */
      strtod(text, &end);
      while (*end == ' ') ++end;
      if (*end && *end != '(') return false;
   }
   if (is_switch(id)) {
      if (!strcasecmp(text, "on")) { *v = 1; return true; }
      if (!strcasecmp(text, "off")) { *v = 0; return true; }
   }
   if (id == P_BEND) {
      const int i = match(text, range_name, 8);
      if (i >= 0) { *v = i; return true; }
   }
   if (is_onoff(m, id)) {
      if (!strcasecmp(text, "on")) { *v = 127; return true; }
      if (!strcasecmp(text, "off")) { *v = 0; return true; }
   }
   {   /* a list's entry: the first knob value of it */
      const char *const *names = NULL;
      const int n = syn_list(m, id, &names), i = n ? match(text, names, n) : -1;
      if (i >= 0) { *v = (128 * i + n - 1) / n; return true; }
   }
   if (is_cons(m, id)) {   /* the first knob value of that consonant */
      const int i = match(text, vo6_cons, 21);
      if (i >= 0) { *v = (128 * i + 20) / 21; return true; }
   }
   double x;
   const int kind = parse_number(text, &x);
   if (is_ens_pitch(m, id)) {   /* "OFF", semitones or a ratio: the first knob value of the nearest interval */
      const bool off = !strcasecmp(text, "off");
      if (!off && (!kind || (kind == 2 && !(x > 0)))) return false;
      if (kind == 2) x = 12 * log2(x);
      double gap = 1e9;
      for (int st = 0, k = 0; st < 33; k += ms_ens_steps[st++].run) {
         const double d = off ? (ms_ens_steps[st].num || ms_ens_steps[st].semi) : fabs(ens_semitones(st) - x);
         if (d < gap - 1e-9) { gap = d; *v = k; }
      }
      return true;
   }
   if (!kind) return false;
   if (is_listed(m, id)) {   /* the first knob value of the nearest listed ratio */
      if (!(x > 0)) return false;
      double gap = 1e9;
      for (int k = 0; k < 128; ++k) {
         const double d = fabs(log(mf_ratio_of(k << 16) / 1048576.0 / x));
         if (d < gap - 1e-9) { gap = d; *v = k; }
      }
      return true;
   }
   if (is_dyn_ratio(m, id)) {   /* rounded up to the next word, as the texts are cut off */
      const double k = id ? 64 * sqrt(fmax(x, 0)) : 64 * x;
      double w = ceil(k * 65536 - 1e-6);
      char t[CLAP_NAME_SIZE];   /* an exact ratio reads "1/8" or "0.0"; the cut-off ".125" or ".000" is the word above it */
      text_of(s, id, w / 65536, 0, t, sizeof t);
      if (strcmp(t, text)) {
         text_of(s, id, (w + 1) / 65536, 0, t, sizeof t);
         if (!strcmp(t, text)) ++w;
      }
      *v = clamp(w / 65536, 0, 127);
      return true;
   }
   *v = clamp(bipolar(m, id) ? x + 64 : x, lo_of(id), hi_of(id));
   return true;
}
static bool params_from_text(const clap_plugin_t *p, clap_id cid, const char *text, double *v) {
   const Plugin *s = p->plugin_data;
   if (cid >= NPARAM || !text || !v) return false;
   const int by = beside(s->machine, (int)cid);
   return value_of(s, (int)cid, text, by < 0 ? 0 : value(s, by), v);
}
static void params_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out) {
   const uint32_t n = in && in->size && in->get ? in->size(in) : 0;
   for (uint32_t i = 0; i < n; ++i) {
      const clap_event_header_t *h = in->get(in, i);
      if (h && (h->type == CLAP_EVENT_PARAM_VALUE || h->type == CLAP_EVENT_PARAM_MOD)) event(p->plugin_data, h);
   }
   seq_pattern(p->plugin_data);   /* the editor's PATTERN too, which comes to no event */
   ui_flush(p->plugin_data, out);
}
static const clap_plugin_params_t params = {params_count, params_info, params_get, params_to_text, params_from_text, params_flush};

/* Version 1 (0.1.0) held the first 61 parameters; version 2 (0.2.0) 65, then a
 * 16-step pattern: the trig mask and every step's locks; version 3 adds NOTE ENDS
 * LOCK. Version 4 (0.5.0) holds 64 steps: the trig mask (8 bytes), length, speed
 * and every step's locks. Version 5 (0.6.0) adds KIT ASSIGN's 12 parameters.
 * Version 6 (0.8.4) ends with the editor's width (2 bytes), 0 for the default.
 * Version 7 (0.15.0) is the same, of an effect that starts on note 0. One that came with an older state
 * starts on C4 for good, and is still saved as version 6: it sounds as it was saved.
 * Version 8 (0.17.7) adds a byte of flags: bit 0, KEYBOARD CAPTURE starts off (DEFAULT); bit 1, what version 7
 * says. Only an instance with bit 0 is saved so, and never in a preset: others still load in older versions.
 * Version 9 (0.19.0) holds every parameter, PATTERN and PATTERN AT ONCE too, then the width, the flags, and the
 * patterns that have something: their count (a byte), then each one's number and its bytes as version 4 has them.
 * Only an instance with more than A01, or those two parameters moved, is saved so. */
#define STATE_V1 (8 + 8 * 61)
#define PAT_BYTES (10 + MT_STEPS * MT_LOCKS)
#define STATE_16(n) (8 + 8 * (n) + 2 + 16 * MT_LOCKS)
#define STATE_64(n) (8 + 8 * (n) + PAT_BYTES)
#define STATE_V6 (STATE_64(P_BANK) + 2)
#define STATE_V8 (STATE_V6 + 1)
#define STATE_V9 (8 + 8 * (P_PAT_NOW + 1) + 4)   /* PATTERN (A01-H16) and AT ONCE as parameters 78 and 79 */
#define STATE_V10 (8 + 8 * NPARAM + 4)
#define PAT11 UI_PAT_BYTES   /* a pattern in version 11: its masks, length, speed, pitches, chords and locks */
enum { P11_LEN = UI_MASKS * 8, P11_PITCH = P11_LEN + 2, P11_CHORD = P11_PITCH + MT_STEPS, P11_LOCK = P11_CHORD + MT_STEPS * UI_CHORD };
#define STATE_MAX (STATE_V10 + UI_PATTERNS * (1 + PAT11))
/* The editor's size closest to this width: its own aspect, 0.5x to 2x. */
static void gui_fit(double width, uint32_t *w, uint32_t *h) {
   *w = (uint32_t)lround(clamp(width, MT_GUI_W * 0.5, MT_GUI_W * 2.0));
   *h = *w * MT_GUI_H / MT_GUI_W;
}
/* Whether versions before 11 hold it: trigs as theirs were (FILT, LFO and trigless together), no AMP, NOTE OFF, pitch or chord. */
static bool pat_old(const MtPattern *q) {
   const uint64_t f = pat_mask(q, UI_FILT);
   if (pat_mask(q, UI_AMP) || pat_mask(q, UI_OFF) || pat_mask(q, UI_LFO) != f || pat_mask(q, UI_NONE) != f) return false;
   for (int t = 0; t < MT_STEPS; ++t)
      for (int c = 0; c <= UI_CHORD; ++c)
         if ((c ? atomic_load_explicit(&q->chord[t][c - 1], memory_order_relaxed) : atomic_load_explicit(&q->pitch[t], memory_order_relaxed)) != UI_NO_PITCH) return false;
   return true;
}
static bool pat_has(const MtPattern *q) {
   if (pat_mask(q, UI_FILT) || !pat_old(q) || pat_length(q) != 16 || pat_speed(q)) return true;
   for (int t = 0; t < MT_STEPS; ++t)
      for (int i = 0; i < MT_LOCKS; ++i)
         if (atomic_load_explicit(&q->lock[t][i], memory_order_relaxed) >= 0) return true;
   return false;
}
/* Pattern k as a state holds it: version 11's layout, or with v11 false the older one, its trig mask FILT's (pat_old).
 * Where a pin only hovers, what was there is saved. */
static void pat_save(const Plugin *s, int k, uint8_t *out, bool v11) {
   const MtPattern *q = &s->ui.pat[k];
   const int at = v11 ? P11_LEN : 8, lock = v11 ? P11_LOCK : 10;
   for (int m = 0; m < (v11 ? UI_MASKS : 1); ++m) {
      const uint64_t bits = pat_mask(q, v11 ? m : UI_FILT);
      for (int b = 0; b < 8; ++b) out[8 * m + b] = (uint8_t)(bits >> (8 * b));
   }
   out[at] = (uint8_t)pat_length(q);
   out[at + 1] = (uint8_t)pat_speed(q);
   for (int t = 0; v11 && t < MT_STEPS; ++t) {
      out[P11_PITCH + t] = atomic_load_explicit(&q->pitch[t], memory_order_relaxed);
      for (int c = 0; c < UI_CHORD; ++c) out[P11_CHORD + t * UI_CHORD + c] = atomic_load_explicit(&q->chord[t][c], memory_order_relaxed);
   }
   for (int t = 0; t < MT_STEPS; ++t)
      for (int i = 0; i < MT_LOCKS; ++i) out[lock + t * MT_LOCKS + i] = (uint8_t)atomic_load_explicit(&q->lock[t][i], memory_order_relaxed);
   for (int j = 0; j < 2 && s->ui.pin >= 0 && k == s->ui.pin_pat; ++j)
      for (int t = 0; t < MT_STEPS; ++t)
         if (s->ui.pin_steps >> t & 1) out[lock + t * MT_LOCKS + P_LFO + 8 * s->ui.pin + j] = (uint8_t)s->ui.pin_lock[t][j];
}
/* Checks a pattern's bytes, from a state of this many steps; head: where the locks start in the older layouts. */
static bool pat_valid(const uint8_t *b, int steps, int head, bool scale, bool v11) {
   const int at = v11 ? P11_LEN : 8;
   if (v11) head = P11_LOCK;
   if (scale && (b[at] < 2 || b[at] > MT_STEPS || b[at + 1] > 3)) return false;
   for (int t = 0; v11 && t < MT_STEPS; ++t)
      for (int c = 0; c <= UI_CHORD; ++c) {
         const int x = c ? b[P11_CHORD + t * UI_CHORD + c - 1] : b[P11_PITCH + t];
         if (x > 127 && x != UI_NO_PITCH) return false;
      }
   for (int t = 0; t < steps; ++t)
      for (int i = 0; i < MT_LOCKS; ++i) {
         const int x = (int8_t)b[head + t * MT_LOCKS + i];
         if (x < -1 || x > hi_of(i)) return false;
      }
   return true;
}
/* An older state's trig was FILT and LFO, with no pitch (what it played), on a step placed as on the unit (trigless). */
static void pat_load(MtPattern *q, const uint8_t *b, int steps, int head, bool scale, bool v11) {
   const int at = v11 ? P11_LEN : 8;
   if (v11) head = P11_LOCK;
   for (int m = 0; m < UI_MASKS; ++m) {
      uint64_t bits = 0;
      if (v11) for (int i = 0; i < 8; ++i) bits |= (uint64_t)b[8 * m + i] << (8 * i);
      else if (m != UI_AMP && m != UI_OFF) for (int i = 0; i < steps / 8; ++i) bits |= (uint64_t)b[i] << (8 * i);
      atomic_store_explicit(&q->mask[m], bits, memory_order_relaxed);
   }
   atomic_store_explicit(&q->length, (int8_t)(scale ? b[at] : 16), memory_order_relaxed);
   atomic_store_explicit(&q->speed, (int8_t)(scale ? b[at + 1] : 0), memory_order_relaxed);
   for (int t = 0; t < MT_STEPS; ++t) {
      atomic_store_explicit(&q->pitch[t], v11 ? b[P11_PITCH + t] : UI_NO_PITCH, memory_order_relaxed);
      for (int c = 0; c < UI_CHORD; ++c) atomic_store_explicit(&q->chord[t][c], v11 ? b[P11_CHORD + t * UI_CHORD + c] : UI_NO_PITCH, memory_order_relaxed);
      for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&q->lock[t][i], t < steps ? (int8_t)b[head + t * MT_LOCKS + i] : -1, memory_order_relaxed);
   }
}
static bool put(const clap_ostream_t *st, const uint8_t *b, uint64_t size) {
   for (uint64_t done = 0; done < size;) {
      const int64_t n = st && st->write ? st->write(st, b + done, size - done) : -1;
      if (n <= 0) return false;
      done += (uint64_t)n;
   }
   return true;
}
/* A preset holds no editor size and no KEYBOARD CAPTURE: what is loaded from one opens as it would. */
static bool state_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   const Plugin *s = p->plugin_data;
   uint8_t buf[STATE_V8] = {0};
   const bool zero = MT_FX(s->machine) && !atomic_load_explicit(&s->start_note, memory_order_relaxed), off = s->keys_off && context != CLAP_STATE_CONTEXT_FOR_PRESET;
   bool v11 = false;   /* the step model of 0.22.0: older versions cannot hold it */
   for (int k = 0; k < UI_PATTERNS && !v11; ++k) v11 = !pat_old(&s->ui.pat[k]);
   bool many = v11;
   for (int i = P_BANK; i < NPARAM; ++i) many |= value(s, i) != def_of(s->machine, i);
   for (int k = 1; k < UI_PATTERNS && !many; ++k) many = pat_has(&s->ui.pat[k]);
   const int count = many ? NPARAM : P_BANK;
   memcpy(buf, machines[s->machine].magic, 4);
   buf[7] = v11 ? 11 : many ? 10 : off ? 8 : zero ? 7 : 6;
   for (int i = 0; i < count; ++i)
      for (int b = 0; b < 8; ++b) buf[8 + 8 * i + b] = (uint8_t)(to_bits(value(s, i)) >> (8 * b));
   for (int k = 0; k < 2 && s->ui.pin >= 0 && !s->ui.pin_steps; ++k) {   /* where a pin only hovers, what it was is saved */
      const int id = P_LFO + 8 * s->ui.pin + k;
      for (int b = 0; b < 8; ++b) buf[8 + 8 * id + b] = (uint8_t)(to_bits(s->ui.pin_kit[k]) >> (8 * b));
   }
   uint8_t *tail = buf + (many ? STATE_V10 - 4 : STATE_V6 - 2);
   if (s->gui_w && context != CLAP_STATE_CONTEXT_FOR_PRESET) {
      uint32_t w, h;
      gui_fit(s->gui_w, &w, &h);
      tail[0] = (uint8_t)w;
      tail[1] = (uint8_t)(w >> 8);
   }
   if (!many) {
      pat_save(s, 0, buf + 8 + 8 * count, false);
      if (off) buf[STATE_V6] = 1 | (zero ? 2 : 0);
      return put(st, buf, off ? STATE_V8 : STATE_V6);
   }
   tail[2] = (off ? 1 : 0) | (zero ? 2 : 0);
   uint8_t list[UI_PATTERNS];   /* looked at once: live recording may change a pattern meanwhile, and the count must hold */
   int n = 0;
   for (int k = 0; k < UI_PATTERNS; ++k)
      if (pat_has(&s->ui.pat[k])) list[n++] = (uint8_t)k;
   tail[3] = (uint8_t)n;
   if (!put(st, buf, STATE_V10)) return false;
   for (int j = 0; j < n; ++j) {
      uint8_t one[1 + PAT11];
      one[0] = list[j];
      pat_save(s, list[j], one + 1, v11);
      if (!put(st, one, 1 + (v11 ? PAT11 : PAT_BYTES))) return false;
   }
   return true;
}
static bool state_take(Plugin *s, const uint8_t *buf, uint64_t got, uint32_t context);
static bool state_load_for(const clap_plugin_t *p, const clap_istream_t *st, uint32_t context) {
   Plugin *s = p->plugin_data;
   uint8_t *buf = malloc(STATE_MAX + 1);   /* one more: a longer state is no state */
   uint64_t got = 0;
   while (buf && got < STATE_MAX + 1) {
      const int64_t n = st && st->read ? st->read(st, buf + got, STATE_MAX + 1 - got) : -1;
      if (n < 0) { free(buf); return false; }
      if (n == 0) break;
      got += (uint64_t)n;
   }
   const bool ok = buf && state_take(s, buf, got, context);
   free(buf);
   return ok;
}
static bool state_take(Plugin *s, const uint8_t *buf, uint64_t got, uint32_t context) {
   if (got < 8 || memcmp(buf, machines[s->machine].magic, 4) || buf[4] || buf[5] || buf[6]) return false;
   const int version = buf[7];
   if (version < 1 || version > 11 || (version == 7 && !MT_FX(s->machine))) return false;
   const int count = version == 1 ? 61 : version == 2 ? 65 : version < 5 ? P_ASSIGN : version < 9 ? P_BANK : version == 9 ? P_PAT_NOW + 1 : NPARAM;
   const uint64_t top = version == 9 ? STATE_V9 : STATE_V10;   /* where the pattern list starts */
   const int n = version >= 9 && got >= top ? buf[top - 1] : 0, rec = 1 + (version == 11 ? PAT11 : PAT_BYTES);
   const uint64_t size = version == 1 ? STATE_V1 : version < 4 ? STATE_16(count) : version < 6 ? STATE_64(count) : version < 8 ? STATE_V6
                       : version == 8 ? STATE_V8 : top + (uint64_t)n * rec;
   if (got != size || n > UI_PATTERNS) return false;
   const int flags = version == 8 ? buf[STATE_V6] : version >= 9 ? buf[top - 2] : 0;
   if (flags & ~3 || (flags & 2 && !MT_FX(s->machine))) return false;
   double v[NPARAM];
   for (int i = 0; i < NPARAM; ++i) {
      if (i >= count) { v[i] = def_of(s->machine, i); continue; }
      uint64_t u = 0;
      for (int b = 0; b < 8; ++b) u |= (uint64_t)buf[8 + 8 * i + b] << (8 * b);
      v[i] = bits_to(u);
      if (!isfinite(v[i]) || v[i] < lo_of(i) || v[i] > (version == 9 && i == P_BANK ? UI_PATTERNS - 1 : hi_of(i))) return false;
   }
   if (version == 9) {   /* its PATTERN, A01-H16, is the bank and the number now */
      const int k = (int)lrint(v[P_BANK]);
      v[P_BANK] = k / 16;
      v[P_NUMBER] = k % 16;
   }
   /* the patterns: one before version 9, of 16 steps before version 4, at length 16 and 1X */
   const uint8_t *one = version >= 2 && version < 9 ? buf + 8 + 8 * count : NULL, *list = buf + top;
   const int steps = version >= 4 ? MT_STEPS : 16, head = version >= 4 ? 10 : 2;
   if (one && !pat_valid(one, steps, head, version >= 4, false)) return false;
   for (int j = 0; j < n; ++j) {
      const uint8_t *b = list + j * rec;
      if (b[0] >= UI_PATTERNS || (j && b[0] <= b[-rec]) || !pat_valid(b + 1, MT_STEPS, 10, true, version == 11)) return false;
   }
   const int width = version >= 6 ? (version >= 9 ? buf[top - 4] | buf[top - 3] << 8 : buf[STATE_V6 - 2] | buf[STATE_V6 - 1] << 8) : 0;
   if (!s->gui_opened && context != CLAP_STATE_CONTEXT_FOR_PRESET) {   /* once opened, undo does not move the window */
      s->gui_w = (uint32_t)width;
      s->gui_h = 0;
      if (s->gui_w) gui_fit(s->gui_w, &s->gui_w, &s->gui_h);
      s->keys_off = flags & 1;
   }
   for (int i = 0; i < NPARAM; ++i) set_value(s, i, v[i]);
   atomic_store_explicit(&s->start_note, start_of(s->machine, version >= 8 ? (flags & 2 ? 7 : 6) : version), memory_order_relaxed);
   for (int k = 0, j = 0; k < UI_PATTERNS; ++k) {
      const uint8_t *b = j < n ? list + j * rec : NULL;
      if (b && b[0] == k) { pat_load(&s->ui.pat[k], b + 1, MT_STEPS, 10, true, version == 11); ++j; }
      else if (k == 0 && one) pat_load(&s->ui.pat[0], one, steps, head, version >= 4, false);
      else pat_clear(&s->ui.pat[k]);
   }
   const int k = 16 * (int)lrint(v[P_BANK]) + (int)lrint(v[P_NUMBER]);
   atomic_store_explicit(&s->ui.cur, (uint8_t)k, memory_order_relaxed);
   atomic_store_explicit(&s->ui.next, (uint8_t)k, memory_order_relaxed);
   atomic_store_explicit(&s->pattern_loaded, true, memory_order_relaxed);
   atomic_store_explicit(&s->ui.rec, false, memory_order_relaxed);   /* what it recorded is not in this pattern */
   atomic_store_explicit(&s->rec_edited, false, memory_order_relaxed);
#ifndef MT_CHECK
   if (s->gui) mt_gui_loaded(s->gui);
#endif
   rescan(s, CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
   return true;
}
static bool state_save(const clap_plugin_t *p, const clap_ostream_t *st) { return state_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool state_load(const clap_plugin_t *p, const clap_istream_t *st) { return state_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t state = {state_save, state_load};
static const clap_plugin_state_context_t state_context = {state_save_for, state_load_for};

/* The hardware's seven data pages, then the track's own settings. */
static uint32_t remote_count(const clap_plugin_t *p) { (void)p; return 8; }
static bool remote_get(const clap_plugin_t *p, uint32_t i, clap_remote_controls_page_t *page) {
   const Plugin *s = p->plugin_data;
   if (i >= remote_count(p) || !page) return false;
   static const char *const names[8] = {"SYN", "AMP", "FILT", "EFX", "LFO1", "LFO2", "LFO3", "TRACK"};
   memset(page, 0, sizeof *page);
   snprintf(page->section_name, sizeof page->section_name, "%s", machines[s->machine].name);
   snprintf(page->page_name, sizeof page->page_name, "%s", names[i]);
   page->page_id = i;
   for (int k = 0; k < CLAP_REMOTE_CONTROLS_COUNT; ++k)
      page->param_ids[k] = i == 7 ? (clap_id)(k < 6 ? P_LEVEL + k : k == 6 ? P_BANK : P_NUMBER)
                         : i == 0 && hidden(s->machine, k) ? CLAP_INVALID_ID : (clap_id)(8 * i + k);
   return true;
}
static const clap_plugin_remote_controls_t remote = {remote_count, remote_get};
static uint32_t latency_get(const clap_plugin_t *p) { return ((const Plugin *)p->plugin_data)->latency; }
static const clap_plugin_latency_t latency = {latency_get};
static uint32_t notes_count(const clap_plugin_t *p, bool input) { (void)p; return input ? 1 : 0; }
static bool notes_get(const clap_plugin_t *p, uint32_t i, bool input, clap_note_port_info_t *port) {
   (void)p;
   if (i || !input || !port) return false;
   memset(port, 0, sizeof *port);
   port->supported_dialects = CLAP_NOTE_DIALECT_CLAP | CLAP_NOTE_DIALECT_MIDI;
   port->preferred_dialect = CLAP_NOTE_DIALECT_CLAP;
   snprintf(port->name, sizeof port->name, "Notes");
   return true;
}
static const clap_plugin_note_ports_t notes = {notes_count, notes_get};

#ifndef MT_CHECK
static const clap_plugin_gui_t gui_ext;
#endif
static const void *plug_extension(const clap_plugin_t *p, const char *id) {
   (void)p;
   if (!id) return NULL;
   if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &ports;
   if (!strcmp(id, CLAP_EXT_PARAMS)) return &params;
   if (!strcmp(id, CLAP_EXT_STATE)) return &state;
   if (!strcmp(id, CLAP_EXT_STATE_CONTEXT)) return &state_context;
   if (!strcmp(id, CLAP_EXT_REMOTE_CONTROLS) || !strcmp(id, CLAP_EXT_REMOTE_CONTROLS_COMPAT)) return &remote;
   if (!strcmp(id, CLAP_EXT_LATENCY)) return &latency;
   if (!strcmp(id, CLAP_EXT_NOTE_PORTS)) return &notes;
#ifndef MT_CHECK
   if (!strcmp(id, CLAP_EXT_GUI)) return &gui_ext;
#endif
   return NULL;
}

/* ---- the editor ------------------------------------------------------------- */

#ifndef MT_CHECK
static void ui_request_flush(const Plugin *s) {
   const clap_host_params_t *hp = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_PARAMS) : NULL;
   if (hp && hp->request_flush) hp->request_flush(s->host);
}
void mt_ui_begin(const clap_plugin_t *p, int id) {
   Plugin *s = p->plugin_data;
   atomic_fetch_or_explicit(&s->ui_flag[id], (uint8_t)(UI_WANT | UI_TOUCH), memory_order_acq_rel);
   ui_request_flush(s);
}
void mt_ui_try(const clap_plugin_t *p, int id, double x) {
   Plugin *s = p->plugin_data;
   x = clamp(x, lo_of(id), hi_of(id));
   if (stepped(id)) x = round(x);
   const double was = value(s, id);
   if (id < MT_LOCKS && x != was) atomic_store_explicit(&s->ui.active[id], -1, memory_order_relaxed);
   set_value(s, id, x);
   text_follows(s, id, was, x);
}
void mt_ui_cycle(const clap_plugin_t *p, int spd, int mult, char *out, uint32_t cap) {
   *out = 0;
   if (!mt_ui_precise_hidden()) cycle_text(p->plugin_data, spd, mult, true, out, cap);
}
bool mt_ui_precise(const clap_plugin_t *p, int id) { return precise(((const Plugin *)p->plugin_data)->machine, id); }
int mt_ui_beside(const clap_plugin_t *p, int id) { return beside(((const Plugin *)p->plugin_data)->machine, id); }
void mt_ui_text(const clap_plugin_t *p, int id, double v, double by, char *out, uint32_t cap) { text_of(p->plugin_data, id, v, by, out, cap); }
bool mt_ui_value(const clap_plugin_t *p, int id, const char *text, double by, double *v) { return value_of(p->plugin_data, id, text, by, v); }
void mt_ui_hide_precise(bool hide) {
   if (atomic_exchange_explicit(&precise_hidden, hide, memory_order_relaxed) == hide) return;
   for (const Plugin *s = instances; s; s = s->next) rescan(s, CLAP_PARAM_RESCAN_TEXT);
}
bool mt_ui_cycle_from(const clap_plugin_t *p, const char *text, int mult_now, int *spd, int *mult) {
   double whole;
   return cycle_typed(p->plugin_data, text, &whole) && cycle_pick(whole, mult_now, spd, mult);
}
void mt_ui_tried(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   rescan(s, CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
}
void mt_ui_set(const clap_plugin_t *p, int id, double x) {
   Plugin *s = p->plugin_data;
   mt_ui_try(p, id, x);
   atomic_fetch_or_explicit(&s->ui_flag[id], (uint8_t)UI_DIRTY, memory_order_acq_rel);
   ui_request_flush(s);
}
void mt_ui_end(const clap_plugin_t *p, int id) {
   Plugin *s = p->plugin_data;
   atomic_fetch_and_explicit(&s->ui_flag[id], (uint8_t)~UI_WANT, memory_order_acq_rel);
   ui_request_flush(s);
}
/* The pattern is not parameters, so a host that rebuilds a plug-in from parameter moves
 * (Bitwig's crash recovery and undo) loses it unless each edit is an undo step with a
 * state snapshot (2026-11-27). Hosts without undo are only told the state is dirty. */
static const clap_host_undo_t *host_undo(const Plugin *s) {
   const clap_host_undo_t *u = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_UNDO) : NULL;
   return u && u->begin_change && u->cancel_change && u->change_made ? u : NULL;
}
static void mark_dirty(const Plugin *s) {
   const clap_host_state_t *hs = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_STATE) : NULL;
   if (hs && hs->mark_dirty) hs->mark_dirty(s->host);
}
void mt_ui_pattern_changed(const clap_plugin_t *p, const char *what) {
   Plugin *s = p->plugin_data;
   const clap_host_undo_t *u = host_undo(s);
   atomic_store_explicit(&s->rec_edited, false, memory_order_relaxed);   /* the host's snapshot has what was recorded so far */
   if (u && s->undo_long) snprintf(s->undo_name, sizeof s->undo_name, "%s", what);   /* named when it ends */
   else if (u) u->change_made(s->host, what, NULL, 0, false);
   else mark_dirty(s);
}
/* Bitwig's request_hide closes the window but leaves the device's window button lit (6.1, 2026-11-28). */
bool mt_ui_close_by_window(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   return s->host->name && strstr(s->host->name, "Bitwig");
}
bool mt_ui_close(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   const clap_host_gui_t *hg = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_GUI) : NULL;
   return hg && hg->request_hide && hg->request_hide(s->host);
}
void mt_ui_resized(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   host_undo(s);   /* a host asked for its undo makes no undo step of mark_dirty */
   mark_dirty(s);
}
bool mt_ui_keys_off(const clap_plugin_t *p) { return ((const Plugin *)p->plugin_data)->keys_off; }
void mt_ui_keep_keys(const clap_plugin_t *p, bool on) {
   ((Plugin *)p->plugin_data)->keys_off = !on;
   mt_ui_resized(p);   /* the host saves it as it saves the size */
}
/* A drag or a scroll: its edits are one undo step. */
void mt_ui_change_begin(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
   const clap_host_undo_t *u = host_undo(s);
   if (!u || s->undo_long) return;
   s->undo_long = true;
   s->undo_name[0] = 0;
   u->begin_change(s->host);
}
void mt_ui_change_end(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
   const clap_host_undo_t *u = host_undo(s);
   if (!u || !s->undo_long) return;
   s->undo_long = false;
   if (s->undo_name[0]) u->change_made(s->host, s->undo_name, NULL, 0, false);
   else u->cancel_change(s->host);
}
/* A pass, from what is recorded first until recording ends, is one undo step. No change is open in the host meanwhile. */
static void rec_done(const clap_plugin_t *p) {
   const Plugin *s = p->plugin_data;
   if (atomic_load_explicit(&s->rec_edited, memory_order_relaxed)) mt_ui_pattern_changed(p, "Record");
}
void mt_ui_rec(const clap_plugin_t *p, bool on) {
   Plugin *s = p->plugin_data;
   atomic_store_explicit(&s->ui.rec, on, memory_order_relaxed);
   if (on) return;
   atomic_store_explicit(&s->ui.erase, false, memory_order_relaxed);
   rec_done(p);
}
static int8_t rec_value(int id, double x) { return (int8_t)lrint(clamp(x, lo_of(id), hi_of(id))); }
void mt_ui_rec_turn(const clap_plugin_t *p, int id, double x) {
   Plugin *s = p->plugin_data;
   const int8_t v = rec_value(id, x);
   const int step = atomic_load_explicit(&s->ui.rec_step, memory_order_relaxed);
   rec_mark(pat_shown(s), step);
   atomic_store_explicit(&pat_shown(s)->lock[step][id], v, memory_order_relaxed);
   atomic_store_explicit(&s->rec_edited, true, memory_order_relaxed);
   atomic_store_explicit(&s->ui.live[id], v, memory_order_relaxed);
}
void mt_ui_rec_hold(const clap_plugin_t *p, int id, double x) {
   Plugin *s = p->plugin_data;
   atomic_store_explicit(&s->ui.rec_hold, id < 0 ? -1 : id << 8 | rec_value(id, x), memory_order_relaxed);
}
/* SCALE SETUP's length, moved one step at a time as the unit's arrow keys move it, so
 * each page it reaches is filled as the unit fills it (mt_grow_page). The playhead
 * takes a new length when the pattern next wraps. */
static bool page_empty(const MtPattern *q, int page) {
   for (int m = 0; m < UI_MASKS; ++m) if (m != UI_OFF && pat_mask(q, m) >> (16 * page) & 0xffff) return false;   /* 0x230be8: not NOTE OFF */
   for (int t = 16 * page; t < 16 * page + 16; ++t)
      for (int i = 0; i < MT_LOCKS; ++i)
         if (atomic_load_explicit(&q->lock[t][i], memory_order_relaxed) >= 0) return false;
   return true;
}
/* A page filled from a lower one (0x23cb3a): the trigs are ORed in, the notes (a pitch, then its chord) and locks copied. */
static void pat_fill_page(MtPattern *q, int src, int dst) {
   for (int m = 0; m < UI_MASKS; ++m) atomic_fetch_or_explicit(&q->mask[m], (pat_mask(q, m) >> (16 * src) & 0xffff) << (16 * dst), memory_order_relaxed);
   for (int t = 0; t < 16; ++t) {
      uint8_t notes[1 + UI_CHORD];
      step_notes(q, 16 * src + t, notes);
      set_notes(q, 16 * dst + t, notes);
      for (int i = 0; i < MT_LOCKS; ++i)
         atomic_store_explicit(&q->lock[16 * dst + t][i], atomic_load_explicit(&q->lock[16 * src + t][i], memory_order_relaxed), memory_order_relaxed);
   }
}
static void su_page_filled(void *super, const Plugin *s, int src, int dst);   /* Mono Extra: the track's swing and slide tracks go with it */
void mt_ui_set_length(const clap_plugin_t *p, int length) {
   Plugin *s = p->plugin_data;
   MtPattern *q = pat_shown(s);
   length = length < 2 ? 2 : length > MT_STEPS ? MT_STEPS : length;
   if (pat_length(q) == length) return;
   for (int old = pat_length(q); old != length;) {
      const int to = old + (length > old ? 1 : -1);
      int src;
      const int dst = mt_grow_page(old, to, &src);
      if (dst >= 0 && page_empty(q, dst)) {
         pat_fill_page(q, src, dst);
         if (s->super) su_page_filled(s->super, s, src, dst);
      }
      atomic_store_explicit(&q->length, (int8_t)to, memory_order_relaxed);
      old = to;
   }
   mt_ui_pattern_changed(p, "Length");
}
/* TRACK PAGE COPY and its paste (0x236672, 0x23b892): all sixteen steps of a page, past the length too, with their trigs,
 * notes and every lock, a trigless step's too. The paste clears the page first, so nothing of what was there stays. Only the locks
 * is the plug-in's own. */
bool mt_ui_page_empty(const clap_plugin_t *p, int page) { return page_empty(pat_shown(p->plugin_data), page); }
void mt_ui_copy_page(const clap_plugin_t *p, int page) {
   Plugin *s = p->plugin_data;
   const MtPattern *q = pat_shown(s);
   s->ui.page_full = 1;
   for (int m = 0; m < UI_MASKS; ++m) s->ui.page_mask[m] = (uint16_t)(pat_mask(q, m) >> (16 * page));
   for (int t = 0; t < UI_PAGE; ++t) {
      uint8_t notes[1 + UI_CHORD];
      step_notes(q, 16 * page + t, notes);
      s->ui.page_pitch[t] = notes[0];
      memcpy(s->ui.page_chord[t], notes + 1, UI_CHORD);
   }
   for (int t = 0; t < UI_PAGE; ++t)
      for (int i = 0; i < MT_LOCKS; ++i) s->ui.page_lock[t][i] = atomic_load_explicit(&q->lock[16 * page + t][i], memory_order_relaxed);
}
void mt_ui_paste_page(const clap_plugin_t *p, int page, bool locks_only) {
   Plugin *s = p->plugin_data;
   MtPattern *q = pat_shown(s);
   if (!s->ui.page_full) return;
   for (int t = 0; t < UI_PAGE; ++t)
      for (int i = 0; i < MT_LOCKS; ++i) atomic_store_explicit(&q->lock[16 * page + t][i], s->ui.page_lock[t][i], memory_order_relaxed);
   if (!locks_only) {
      for (int m = 0; m < UI_MASKS; ++m)
         atomic_store_explicit(&q->mask[m], (pat_mask(q, m) & ~(0xffffull << (16 * page))) | (uint64_t)s->ui.page_mask[m] << (16 * page), memory_order_relaxed);
      for (int t = 0; t < UI_PAGE; ++t) {
         uint8_t notes[1 + UI_CHORD] = {s->ui.page_pitch[t]};
         memcpy(notes + 1, s->ui.page_chord[t], UI_CHORD);
         set_notes(q, 16 * page + t, notes);
      }
   }
   mt_ui_pattern_changed(p, locks_only ? "Paste Page Locks" : "Paste Page");
}
/* PATTERN's CPY and PST: a whole pattern, its trigs, pitches, chords, locks, length and speed. The plug-in's own: the unit's
 * pattern copy has its kit too, which here is no pattern's. */
bool mt_ui_pattern_has(const clap_plugin_t *p, int k) { return pat_has(&((const Plugin *)p->plugin_data)->ui.pat[k]); }
static bool su_copy_pattern(void *super, int k);    /* in Mono Super at PATTERNS = ALL TRACKS a pattern is all six tracks' and its settings */
static bool su_paste_pattern(void *super, int k);
void mt_ui_copy_pattern(const clap_plugin_t *p, int k) {
   Plugin *s = p->plugin_data;
   if (s->super && su_copy_pattern(s->super, k)) return;
   pat_save(s, k, s->ui.pat_clip, true);   /* what a pin only hovers over is not copied */
   s->ui.pat_full = 1;
}
void mt_ui_paste_pattern(const clap_plugin_t *p, int k) {
   Plugin *s = p->plugin_data;
   if (!s->ui.pat_full) return;
   if (!s->super || !su_paste_pattern(s->super, k)) pat_load(&s->ui.pat[k], s->ui.pat_clip, MT_STEPS, 10, true, true);
   mt_ui_pattern_changed(p, "Paste Pattern");
}
int mt_ui_bipolar(const clap_plugin_t *p, int id) { return bipolar(((const Plugin *)p->plugin_data)->machine, id); }
int mt_ui_machine(const clap_plugin_t *p) { return ((const Plugin *)p->plugin_data)->machine; }
int mt_ui_unused(const clap_plugin_t *p, int id) { return hidden(((const Plugin *)p->plugin_data)->machine, id); }

static bool gui_supported(const clap_plugin_t *p, const char *api, bool floating) { (void)p; return api && !strcmp(api, CLAP_WINDOW_API_COCOA) && !floating; }
static bool gui_preferred(const clap_plugin_t *p, const char **api, bool *floating) { (void)p; *api = CLAP_WINDOW_API_COCOA; *floating = false; return true; }
static bool gui_create(const clap_plugin_t *p, const char *api, bool floating) {
   Plugin *s = p->plugin_data;
   if (s->gui || !gui_supported(p, api, floating)) return false;
   const uint32_t dflt = mt_gui_default_width();   /* read each time: another process may have changed it */
   if (!s->gui_w) gui_fit(dflt, &s->gui_w, &s->gui_h);
   s->gui_opened = true;
   s->gui = mt_gui_create(p, &s->ui);
   if (s->gui) mt_gui_set_size(s->gui, s->gui_w, s->gui_h);
   return s->gui != NULL;
}
static void gui_destroy(const clap_plugin_t *p) {
   Plugin *s = p->plugin_data;
   if (s->gui) mt_gui_destroy(s->gui);
   s->gui = NULL;
}
static bool gui_set_scale(const clap_plugin_t *p, double scale) { (void)p; (void)scale; return false; }   /* Cocoa works in points */
static bool gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { const Plugin *s = p->plugin_data; *w = s->gui_w; *h = s->gui_h; return s->gui_w > 0; }
static bool gui_can_resize(const clap_plugin_t *p) { (void)p; return true; }
static bool gui_hints(const clap_plugin_t *p, clap_gui_resize_hints_t *r) {
   (void)p;
   *r = (clap_gui_resize_hints_t){true, true, true, MT_GUI_W, MT_GUI_H};
   return true;
}
/* A dragged edge leads and the other side follows. A dragged corner goes to the place on the window's diagonal nearest to the
 * pointer, so no direction jumps or is lost. Any other size (a zoom, say) is fitted into. */
static bool gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) {
   Plugin *s = p->plugin_data;
   uint32_t fw, fh;
   gui_fit(*w, &fw, &fh);
   if (fw == *w && fh == *h) return true;   /* Bitwig asks about each answer again, until one stays as it is */
   const int moved = s->gui ? mt_gui_dragged(s->gui, *w != s->gui_w, *h != s->gui_h) : 0;
   const double by_h = ceil((double)*h * MT_GUI_W / MT_GUI_H);   /* the width whose height is h exactly */
   gui_fit(moved == 1 ? *w : moved == 2 ? by_h :
           moved == 3 ? ((double)*w * MT_GUI_W + (double)*h * MT_GUI_H) * MT_GUI_W / (MT_GUI_W * MT_GUI_W + MT_GUI_H * MT_GUI_H) : fmin(*w, by_h), w, h);
   return true;
}
static bool gui_set_size(const clap_plugin_t *p, uint32_t w, uint32_t h) {
   Plugin *s = p->plugin_data;
   if (!s->gui) return false;
   const bool changed = w != s->gui_w || h != s->gui_h;
   s->gui_w = w;
   s->gui_h = h;
   mt_gui_set_size(s->gui, w, h);
   if (changed) mt_gui_resized(s->gui);
   return true;
}
bool mt_ui_resize(const clap_plugin_t *p, int percent) {
   Plugin *s = p->plugin_data;
   const clap_host_gui_t *hg = s->host->get_extension ? s->host->get_extension(s->host, CLAP_EXT_GUI) : NULL;
   const uint32_t w0 = s->gui_w, h0 = s->gui_h;
   uint32_t w, h;
   gui_fit(MT_GUI_W * percent / 100.0, &w, &h);
   if (!hg || !hg->request_resize || !hg->request_resize(s->host, w, h)) return false;
   if (s->gui_w == w0 && s->gui_h == h0) gui_set_size(p, w, h);   /* a host that accepts need not call set_size */
   return true;
}
static bool gui_set_parent(const clap_plugin_t *p, const clap_window_t *w) {
   Plugin *s = p->plugin_data;
   if (!s->gui || !w || !w->cocoa) return false;
   mt_gui_set_parent(s->gui, w->cocoa);
   return true;
}
static bool gui_set_transient(const clap_plugin_t *p, const clap_window_t *w) { (void)p; (void)w; return false; }
static void gui_suggest_title(const clap_plugin_t *p, const char *t) { (void)p; (void)t; }
static bool gui_show(const clap_plugin_t *p) { Plugin *s = p->plugin_data; if (!s->gui) return false; mt_gui_show(s->gui); return true; }
static bool gui_hide(const clap_plugin_t *p) { Plugin *s = p->plugin_data; if (!s->gui) return false; mt_gui_hide(s->gui); return true; }
static const clap_plugin_gui_t gui_ext = {
   gui_supported, gui_preferred, gui_create, gui_destroy, gui_set_scale, gui_get_size, gui_can_resize, gui_hints,
   gui_adjust, gui_set_size, gui_set_parent, gui_set_transient, gui_suggest_title, gui_show, gui_hide,
};
#endif

#include "mono_track_super.h"

/* ---- factory and entry ----------------------------------------------------- */

#ifdef MT_CHECK
/* The lab's harnesses can put another interpolator table here (the firmware's dump, while the core's was a formula's; a planted one). */
void mt_check_fir(const int32_t t[10][32]) { mt_tables(); memcpy(dp_fir, t, sizeof dp_fir); }
#endif
static uint32_t factory_count(const clap_plugin_factory_t *f) { (void)f; return MT_MACHINES + 1; }
static const clap_plugin_descriptor_t *factory_desc(const clap_plugin_factory_t *f, uint32_t i) {
   (void)f;
   return i < MT_MACHINES ? &descriptors[i] : i == MT_MACHINES ? &su_descriptor : NULL;
}
static const clap_plugin_t *factory_create(const clap_plugin_factory_t *f, const clap_host_t *host, const char *id) {
   (void)f;
   if (!host || !id || !clap_version_is_compatible(host->clap_version)) return NULL;
   if (!strcmp(id, su_descriptor.id)) return su_new(host);
   int m = 0;
   while (m < MT_MACHINES && strcmp(id, descriptors[m].id)) ++m;
   if (m == MT_MACHINES) return NULL;
   Plugin *s = plugin_new(host, m);
   return s ? &s->plugin : NULL;
}
/* One track around machine m: a plug-in of its own, or one of SUPER's six. */
static Plugin *plugin_new(const clap_host_t *host, int m) {
   Plugin *s = calloc(1, sizeof *s);
   if (!s) return NULL;
   s->host = host;
   s->machine = m;
   atomic_init(&s->start_note, start_of(m, 7));
   s->tempo = 120.0;
   s->rate = NATIVE;
   s->seq_clock = SEQ_STOPPED;
   for (int i = 0; i < NPARAM; ++i) atomic_init(&s->value[i], to_bits(def_of(m, i)));
   atomic_init(&s->text_dirty, false);
   atomic_init(&s->text_due, false);
   atomic_init(&s->pattern_loaded, false);
   for (int k = 0; k < UI_PATTERNS; ++k) pat_clear(&s->ui.pat[k]);
   atomic_init(&s->ui.cur, 0);
   atomic_init(&s->ui.next, 0);
   atomic_init(&s->ui.step, -1);
   atomic_init(&s->ui.rec, false);
   atomic_init(&s->ui.erase, false);
   atomic_init(&s->ui.rec_step, 0);
   atomic_init(&s->ui.rec_hold, -1);
   atomic_init(&s->rec_edited, false);
   atomic_init(&s->rec_ended, false);
   s->ui.pin = -1;
   atomic_init(&s->ui.bpm, 120);
   atomic_init(&s->ui.bar, 1);
   for (int l = 0; l < 3; ++l) {
      atomic_init(&s->ui.lfo_pos[l], 0);
      atomic_init(&s->ui.lfo_route[l], 0);
      atomic_init(&s->ui.lfo_motion[l], 0);
      atomic_init(&s->ui.lfo_inc[l], 0);
      atomic_init(&s->ui.lfo_wave[l], 0);
      atomic_init(&s->ui.lfo_depth[l], 0);
      for (int k = 0; k < 8; ++k) atomic_init(&s->ui.lfo_rnd[l][k], 0);
      atomic_init(&s->ui.lfo_mode[l], 0);
      for (int i = 0; i < UI_VOICES; ++i) {
         atomic_init(&s->ui.lfo_intl[l][i], 0);
         atomic_init(&s->ui.lfo_hold_pos[l][i], -1);
         atomic_init(&s->ui.lfo_hold_val[l][i], 0);
      }
   }
   atomic_init(&s->ui.lfo_holds, 1);
   for (int t = 0; t < MT_STEPS; ++t) atomic_init(&s->ui.notes[t], 0);
   memset(s->queue, QUEUE_NONE, sizeof s->queue);
   for (int i = 0; i < NPARAM; ++i) { atomic_init(&s->ui_flag[i], 0); atomic_init(&s->ui.mod[i], 0.f); }
   for (int i = 0; i < MT_LOCKS; ++i) {
      atomic_init(&s->ui.active[i], -1);
      atomic_init(&s->ui.live[i], -1);
   }
   s->plugin = (clap_plugin_t){
      .desc = &descriptors[m], .plugin_data = s, .init = plug_init, .destroy = plug_destroy,
      .activate = plug_activate, .deactivate = plug_deactivate, .start_processing = plug_start,
      .stop_processing = plug_stop, .reset = plug_reset, .process = plug_process,
      .get_extension = plug_extension, .on_main_thread = plug_on_main,
   };
   return s;
}
static const clap_plugin_factory_t factory = {factory_count, factory_desc, factory_create};
#include "mono_extra_unit.h"
/* What a host is given: Mono Super alone. The tracks it is made of are plug-ins only to the tests, which ask for the factory
   above by SINGLES; in Mono Track they are the bundle's own. */
#define SINGLES "works.reconstruction.monoextra.tracks"
static uint32_t listed_count(const clap_plugin_factory_t *f) { (void)f; return 1; }
static const clap_plugin_descriptor_t *listed_desc(const clap_plugin_factory_t *f, uint32_t i) { (void)f; return i ? NULL : &su_descriptor; }
static const clap_plugin_t *listed_create(const clap_plugin_factory_t *f, const clap_host_t *host, const char *id) {
   (void)f;
   return host && id && clap_version_is_compatible(host->clap_version) && !strcmp(id, su_descriptor.id) ? mx_new(host) : NULL;   /* Mono Extra: Super with the unit's front end */
}
static const clap_plugin_factory_t listed = {listed_count, listed_desc, listed_create};

static bool entry_init(const char *path) { (void)path; mt_tables(); return true; }   /* read-only from here on */
static void entry_deinit(void) {}
static const void *entry_factory(const char *id) {
   return !id ? NULL : !strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? &listed : !strcmp(id, SINGLES) ? &factory : NULL;
}
CLAP_EXPORT const clap_plugin_entry_t clap_entry = {CLAP_VERSION_INIT, entry_init, entry_deinit, entry_factory};
