/* mono_extra_unit.h - Mono Extra: the unit around Mono Super's engine.
 *
 * Part of mono_track_clap.c (included at its end). Mono Extra is Mono Super's plug-in (a Super: six tracks on the two
 * kernels, the note handler, the kit and pattern memory) with some of its entries replaced here: the editor is the
 * unit's panel (mono_extra_gui.m) with the unit's interface behind it (mono_extra_ui.h), the transport is the unit's
 * own unless the host's is followed, the state has the front end's part before Super's, and the audio goes out hard
 * clipped at 0 dBFS with MASTER VOLUME on the A/B pair after the clip.
 * SPDX-License-Identifier: GPL-3.0-only */

#include "mono_extra_panel.h"
#include "mono_extra_font.h"

#ifdef MT_CHECK   /* the lab's build has no editor's side: what the front end asks of it is a value set, or nothing */
void mt_ui_set(const clap_plugin_t *p, int id, double value) { set_value(p->plugin_data, id, value); }
void mt_ui_try(const clap_plugin_t *p, int id, double value) { set_value(p->plugin_data, id, value); }
void mt_ui_pattern_changed(const clap_plugin_t *p, const char *what) { (void)p; (void)what; }
void mt_ui_begin(const clap_plugin_t *p, int id) { (void)p; (void)id; }
void mt_ui_end(const clap_plugin_t *p, int id) { (void)p; (void)id; }
void mt_ui_change_begin(const clap_plugin_t *p) { (void)p; }
void mt_ui_change_end(const clap_plugin_t *p) { (void)p; }
void mt_ui_rec(const clap_plugin_t *p, bool on) { (void)p; (void)on; }
void mt_ui_rec_turn(const clap_plugin_t *p, int id, double value) { (void)p; (void)id; (void)value; }
void mt_ui_set_length(const clap_plugin_t *p, int length) { (void)p; (void)length; }
const char *mt_ui_machine_name(int machine) { (void)machine; return ""; }
uint64_t mt_ui_track_mask(const clap_plugin_t *p, int which) { (void)p; (void)which; return 0; }
void mt_ui_track_toggle(const clap_plugin_t *p, int which, int step) { (void)p; (void)which; (void)step; }
#endif

enum { MX_QUEUE = 64, MX_WINDOWS = 4, MX_SLOT = 0x108, SG_SIZE = 0x12d0, SG_SLOTS = 24, MX_OUT = 512 };
typedef struct { uint32_t time; uint8_t b[3], n; } MxOut;   /* a MIDI message out: its sample in the block, its bytes */
/* A MIDI track (mono_extra_mseq.h): its page's parameters, a pattern's settings for it, and how it stands while playing. */
enum { MS_LEN, MS_VEL, MS_PB, MS_PCHG, MS_CC, MS_PARAMS = 8, MS_PAGE = 7 };
enum { MS_TR, MS_SCALE, MS_KEY, MS_ARP, MS_RHYTHM = MS_ARP + 6, MS_SET = MS_RHYTHM + 16 };   /* MS_ARP + A_MODE .. A_LEN: its arpeggiator, as a track's is kept */
typedef struct {
   int8_t state[MS_PARAMS];   /* a lock that waits (its value), -2 a lock in force, -1 the kit's value (0x257d88) */
   uint8_t cur[MS_PARAMS];    /* the locks in force */
   _Atomic int8_t active[MS_PARAMS];   /* pattern locks for the panel, excluding the initial CC 3 and 4 sends */
   _Atomic uint16_t motion[MS_PARAMS]; /* MIDI base + result at the last controller update, valid bit 14 */
   int16_t sent[MS_PARAMS];   /* what was last sent, -1 nothing yet (0x259236) */
   int8_t lfo[MS_PARAMS];     /* what an LFO of the same-numbered track adds, PAGE at MIDI (0x29b9d0, the second layer) */
   uint8_t on[128];           /* the notes sounding: 1 on MIDI out, 2 in the arpeggiator's list */
   uint32_t since[128], stamp; /* when each began: they end in that order (seen on the unit) */
   int len;                   /* clocks until they end, 0 none (0x26d058) */
   MtSlide slide[MS_PARAMS];  /* locks sliding to their next value (0x2bca96) */
   int late;                  /* a step that waits for its swing, -1 none */
   double late_at;
} MsTrack;
enum { MXQ_NOTE = 1, MXQ_PLAY, MXQ_STOP, MXQ_RESTART, MXQ_START, MXQ_GOTO, MXQ_SONG, MXQ_MODE, MXQ_FREE, MXQ_CHAIN, MXQ_UNCHAIN, MXQ_MIDI, MXQ_MPARAM, MXQ_MNOTE };   /* what the main thread asks of the audio thread */

/* The MIDI tracks' notes past the six a step's cells hold: one list for a pattern, as the unit's own (+0x14d8, 400 for
 * the six tracks): an entry is step | track << 6 | note << 9, by step, then track, in the order the notes were put.
 * `busy` guards it, for the editor and the audio thread (the player, LIVE RECORDING) both come here. */
enum { MS_MORE = 400 };
typedef struct { atomic_flag busy; uint16_t n, e[MS_MORE]; } MsMore;

typedef struct Extra {
   const clap_plugin_t *p;
   /* main thread: the panel */
   uint8_t down[XB_COUNT];            /* the buttons held */
   int turns[XN_COUNT + 1];           /* each knob's clicks in all (a test reads them) */
   void *gui, *parent;
   uint32_t gui_w, gui_h;
   bool hidden;
   _Atomic int master;                /* MASTER VOLUME, 0-127 */
   /* main thread: the unit's interface */
   double now;                        /* the editor's clock at its last tick */
   int track, page, group;            /* the track in focus, the data page 0-6, the bank group (0 A-D, 1 E-H) */
   int octave;                        /* TRIG OCTAVE (0x70001b), 1-9 */
   int trigsel;                       /* TRIG SELECT: 0 AMP, 1 FILT, 2 LFO, 3 all (0x2579e8) */
   int rec;                           /* XR_GRID | XR_LIVE | XR_STEP: the recording modes on (0x26bbb0, 0x2bfefe, 0x2bff02) */
   bool song;                         /* song mode */
   int win[MX_WINDOWS], nwin;         /* the windows open over the main screen, the last on top */
   double popup_until;                /* when a window that only shows something goes */
   int8_t knob_acc[8];                /* a DATA ENTRY knob's clicks toward a list's next entry: the unit keeps them by knob, */
   double knob_at[8];                 /* for half a second after its last click, */
   int16_t knob_for[8];               /* for one thing turned (track x 256 + parameter, + 0x4000 a lock), until mx_knobs_fresh */
   bool touching;                     /* a knob held in the editor (mx_ui_touch): what it moves is one undo step */
   int touch_n;                       /* the parameters whose gesture it holds open, track x 256 + parameter */
   uint16_t touch_id[32];
   uint8_t touch_pattern;             /* the tracks whose pattern edit it holds open (mt_ui_change_begin) */
   double shown_until[8];             /* how long each DATA ENTRY knob's value is written under its dial */
   int8_t trig_key[16], trig_track[16];   /* the note each held TRIG key plays and on which track, -1 none */
   /* GRID RECORDING (mono_extra_grid.h) */
   uint64_t held, drop;               /* the steps TRIG keys hold (0x26b774), and those whose trig goes at the release (0x26b77c) */
   int8_t key_step[16];               /* the step each TRIG key holds (0x26b784), -1 none */
   int held_step;                     /* the step the knobs lock and the arrows move (0x2579f0), -1 none */
   double held_since;                 /* when it was pressed: held 600 ms, its trig stays at the release */
   /* the user's DigiPRO waveforms (the unit's flash 0x10200000): a place's 2048 words as the DSPs get them, or NULL for the
      factory's; wave_mem is what was ever made room for (a place erased keeps its room, the audio thread may still read it) */
   uint8_t *wave[64], *wave_mem[64];
   char wave_name[64][4];
   bool stop_offs;                    /* this block's stop has sent the sequencers' note-offs to MIDI out already */
   bool kb_open;                      /* the held trig's small keyboard is shown (0x26b79c): held 600 ms, or a knob, LEFT, RIGHT, or a first UP or DOWN (0x21a326) */
   int note_oct, note_n;              /* the note a new trig gets, the last one set (0x257a38, 0x26b7d8) */
   int chord_at;                      /* the chord list's cursor (0x26b7dc): 0 the step's own note */
   int kb_rows, kb_top;               /* the list's lines under the small keyboard, 0 to 3 (0x2b28a6), and the first one's entry (0x26b7dd) */
   int spage;                         /* the track page the TRIG keys edit (0x26b870) */
   bool scale_alone;                  /* SCALE went down by itself (0x26b87c): its release turns the page */
   /* STEP and LIVE RECORDING (mono_extra_rec.h) */
   int cursor;                        /* STEP RECORDING's step (0x2bff06) */
   int st_keys, st_trigs;             /* keys down while a step is entered (0x2bff0a), TRIG keys held (0x2bff0e) */
   bool st_open;                      /* STEP RECORDING shows the small keyboard of the cursor's step: a key is down, or a TRIG key still is (0x21d6a6, 0x21c848) */
   int in_down[SU_TRACKS];            /* keys down from outside, a track */
   int erase_from;                    /* LIVE RECORDING with EXIT/NO held: the last step emptied, -1 none */
   /* the KIT menu (mono_extra_kit.h) */
   int kit_at;                        /* the KIT menu's picture in focus, 0-5 */
   int list_at, list_top;             /* a list's cursor and its first line shown */
   int col, row[2];                   /* a window's column in focus and its cursors */
   int acc[XN_COUNT];                 /* an encoder's clicks not yet a step (the FUNCTION windows count four a step) */
   int arp_held;                      /* ARPEGGIATOR: the rhythm track's step a TRIG key holds, -1 none; whether its offset was moved */
   bool arp_moved;
   bool mute_small;                   /* MUTE: the window shrunk after a knob was turned */
   unsigned mute_wait;                /* mutes to switch when FUNCTION is let go: bits 0-5 the tracks, 8-13 the MIDI tracks */
   _Atomic uint8_t midi_mute;         /* the MIDI tracks' mutes (0x2bfeda) */
   bool midi;                         /* MIDI SEQ mode (0x26b570): the keys and knobs are the six MIDI tracks' */
   int track_other;                   /* the track in focus of the mode that is not on */
   int note_other;                    /* and its new trigs' note, 12 x octave + key: each mode has its own (seen on the unit) */
   int page_norm;                     /* the data page before the mode was entered */
   int page_was;                      /* the data page before a DATA PAGE key went down */
   int ed_track;                      /* EDIT KIT: the track its cursors were set for */
   char name[17];                     /* the name being written, and its cursor */
   int name_at, grid_at;              /* (grid_at: the character grid's cursor while FUNCTION is held) */
   uint8_t kit_undo[MX_KIT_SIZE];     /* the UNDO KIT (0x7002e2), where it came from, whether there is one */
   uint8_t kit_undo_at;
   bool kit_undo_full;
   /* the MIDI tracks (mono_extra_mseq.h) */
   MtPattern (*mpat)[UI_PATTERNS];    /* their steps, [track][pattern] */
   MsMore mmore[UI_PATTERNS];         /* and a step's notes past its sixth */
   _Atomic uint64_t mswing[UI_PATTERNS][SU_TRACKS], mslide[UI_PATTERNS][SU_TRACKS];   /* a pattern's swing and slide tracks of them (+0x240, +0x210) */
   _Atomic int8_t mset[UI_PATTERNS][SU_TRACKS][MS_SET];   /* a pattern's transpose, scale and key of each (+0x43a, +0x440, +0x446) */
   /* GLOBAL (mono_extra_global.h) */
   uint8_t glob[8][MX_SLOT];        /* the eight slots as the unit keeps them */
   int slot, g_at, leaf;              /* the slot in use (0x71629c), the GLOBAL window's cursor, the settings page open */
   int gm_row, gm_sub, gm_col;        /* its menu: the row, the row's entry, which of the two has the focus */
   /* SONG MODE (mono_extra_song.h) */
   _Atomic uint8_t sng[SG_SIZE];      /* the song being edited and played (0x7e26e8) */
   uint8_t songs[SG_SLOTS][SG_SIZE];  /* the memory's twenty-four (0x7e39b8) */
   int song_at;                       /* the place it was last loaded from or saved to (0x7e26e4) */
   int sw_at;                         /* the SONG window's picture in focus */
   int se_row, se_top, se_col;        /* EDIT SONG: the row pointed at (0x26b954), the first row shown, the column */
   int sm_row, sm_top, sg_seen, tr_at;   /* the main screen's row and its first row shown; the row last seen playing; SONG TRN's cell */
   /* COPY, CLEAR, PASTE and UNDO (mono_extra_copy.h) */
   uint8_t *clip[16], *undo[16];      /* each object's copy and what it was before the last clear or paste */
   bool clip_full[16], undo_full[16];
   bool clip_midi;                    /* the copied page is a MIDI track's */
   int cc_last, cc_count, cc_pattern; /* the last of the three done (0x26a300), the OS's count since (0x2574ce), the pattern it was done to (0x257a54) */
   bool cc_armed;                     /* SUPER COPY waits for its key to be let go (0x26ba8c) */
   int cc_where;                      /* the place the last of them was done to */
   int cc_key, cc_act, cc_scope;      /* which key, which of the three (0x257a5c), which of its four objects (0x26bacc) */
   double cc_since;
   char msg[24];                      /* a message shown for a moment (0x2014d2) */
   double msg_until;
   int tempo_wait;                    /* a tempo edited with FUNCTION held, taken when the key goes; 0 none */
   int first_trig;                    /* the TRIG key that picked a pattern and is still down: more of them chain (0x2579ec), -1 none */
   double nudge_at;                   /* when a held LEFT or RIGHT moves the tempo next, and by how many thousandths it has so far */
   int nudge_by;
   int nudge_from;                    /* the tempo before LEFT or RIGHT moved it, 0 none */
   int taps;                          /* tap tempo: taps so far, when the last came, the intervals */
   double tap_at, tap[15];
   /* between the threads */
   _Atomic uint32_t q[MX_QUEUE], q_head, q_tail;   /* main to audio: notes and transport keys */
   _Atomic int grid_takes;            /* main to audio: the track + 1 (a MIDI track + 9) whose keys a held trig takes in GRID RECORDING, 0 none: they do not sound, nor go out */
   _Atomic uint32_t in[MX_QUEUE], in_head, in_tail;   /* audio to main: the notes that came from outside, track << 16 | key << 8 | velocity */
   _Atomic int trigsel_pub;           /* TRIG SELECT for the audio thread's recording */
   _Atomic int timing;                /* MULTI TRIG's TIMING (the kit's byte 0x2b7): 0 DIRECT, else 1/16 << (n - 1) */
   _Atomic int tempo;                 /* the unit's tempo, BPM x 24 (0x2bda82) */
   _Atomic bool sync, accept;         /* GLOBAL > CONTROL IN: TEMPO SYNC from outside (the host's tempo and clock), TRANSPORT accepted (its start and stop) */
   _Atomic int base, span;            /* the tracks' first MIDI channel and how many have one */
   _Atomic int auto_ch, map_ch;       /* the slot's auto track and MULTI MAP channels, -1 off */
   _Atomic int out_seq, out_arp, out_key;   /* CONTROL OUT1: 0 INT, 1 OUT, 2 INT + OUT */
   _Atomic bool out_transport, out_clock;   /* CONTROL OUT2 */
   _Atomic int out_prg;               /* a pattern's program change out: 0 off, 1 the base channel, else the channel + 2 */
   _Atomic int prg_in;                /* the channel whose program changes pick a pattern, -1 none */
   _Atomic int live;                  /* the slot in use, for the audio thread's look at the multi map */
   _Atomic int run_pub;               /* the transport as the audio thread has it: 0 stopped, 1 playing, 2 paused (0x2bc2a0) */
   _Atomic bool ext_pub;              /* it follows the host now */
   _Atomic double clock_pub;          /* MIDI clocks since the start */
   _Atomic int sg_state;              /* the song: 0 stopped, 1 playing, 2 held (0x2bdbaa) */
   _Atomic int sg_row, sg_jump;       /* the row playing (0x2bdb9e), the row asked for next, -1 none (0x2bdba2) */
   _Atomic int sg_reps;               /* how often the row plays again (0x2bdbae) */
   _Atomic int sg_pos;                /* the song's place in sixteenths, -1 unknown (0x2bdf3a) */
   _Atomic bool sg_shown;             /* the pattern is a row's: the main screen writes it without the arrow (0x2bdba6) */
   _Atomic int sg_midi;               /* the row's mutes of the MIDI tracks (0x2bdeee) */
   _Atomic int ch_pub;                /* a chain's next pattern, -1 no chain */
   /* audio thread: the pattern chain (0x2bc2c4): on, how many, which is next, the patterns */
   bool ch_on;
   int ch_n, ch_at;
   uint8_t ch_list[16];
   int ch_wait;                       /* the next is to be asked for: 1 once the tracks stand, 2 at the first clock after ch_clock */
   int64_t ch_clock;
   int run_was;                       /* the transport at the last block's end */
   /* audio thread: the song's player */
   bool sg_mode;                      /* SONG MODE (0x2bfef6) */
   bool sg_live, sg_kept;             /* a row's steps, mutes and transposes are on the tracks; they stay after SONG MODE was left (0x2bfefa) */
   bool sg_mute[SU_TRACKS];           /* the row's mutes (0x2bded6) */
   uint8_t sg_loop[200];              /* each LOOP's count left (0x2bdbb2) */
   int sg_of, sg_last;                /* the row's first step and the one after its last (0x2bda42, 0x2bda46) */
   int64_t sg_clock, sg_from;         /* the clock the song last moved on at; the clock the row's steps began at */
   int sg_at[200];                    /* when each row begins, in sixteenths (0x2bdf3e) */
   int sg_tempo, sg_tempo_in;         /* a row's tempo that waits, and for how many clocks (audio thread) */
   bool sg_peeked;                    /* the row's next pattern was asked for (two steps before its end) */
   /* audio thread: the sequencer played by notes (mono_extra_start.h) */
   uint8_t ss_held[64], mm_held[64];  /* the keys held on MULTI TRIG's channel in its SEQ modes (0x2c0126), on MULTI MAP's (0x2c016a) */
   int ss_n, mm_n;
   bool ss_wait, ss_start;            /* a countdown runs (0x2bd9f6); the sequencer is to start at the next clock (0x2bc2a0 = -1) */
   int64_t ss_fire, ss_origin, ss_again;   /* the clock the countdown ends at; the clock of the last start (0x2bc298 counts from it); the clock a sequence began anew at */
   int ss_all;                        /* the transpose that waits, for the MIDI tracks */
   int ss_tr[SU_TRACKS];              /* the transposes that wait (0x2bda12) */
   int ss_pat, ss_of, ss_end, ss_at;  /* the pattern that waits (0x2bda2a, -1 none), its steps (end 0: the whole), where to begin anew (0x2bda4a, -1 play on) */
   bool parked;                       /* paused, and the tracks begin anew when it goes on */
   /* audio thread: the MIDI tracks */
   MsTrack ms[SU_TRACKS];
   MonoSixHost *mcpu;                 /* their arpeggiators: the note handler's own, whose notes go out of MIDI */
   int ms_pat;                        /* the pattern its settings were last taken for */
   int sg_mtr[SU_TRACKS];             /* a song row's transposes of them (0x2bdf22) */
   int ss_mtr;                        /* a played sequence's transpose (0x2bda4e) */
   /* audio thread: MIDI out (mono_extra_out.h) */
   MxOut mo[MX_OUT];
   int mo_n;
   int nrpn_hi, nrpn_lo;              /* the NRPN being addressed on the base channel (controllers 99 and 98) */
   int spp_out;                       /* a song position to send after the transport's own message, -1 none */
   int prg_sent;                      /* the pattern last sent as a program change */
   bool panel_note;                   /* the note being handed in is the panel's own */
   /* audio thread: the transport */
   int run;
   double pos;                        /* MIDI clocks since the start */
   bool follow, apart;                /* following the host; STOP was pressed while it played: stopped until it starts anew or PLAY */
   bool host_was;                     /* the host played at the last block */
   int8_t auto_to[128];               /* where each key of the slot's auto track channel went, for its note-off; -1 */
   int live_step;                     /* LIVE RECORDING: the step last recorded on, */
   bool live_fresh;                   /* nothing on it yet (0x2bc28c), */
   int8_t live_key[SU_TRACKS];        /* and each track's last key (0x29cd5c) */
   /* the pin (mx_ui_pin_take): an LFO of a track in the editor's hand, -1 none; where it points (PAGE's entry, -1 nowhere,
      and DEST); PAGE and DEST as they were; and what of that sounds for now, the host not told */
   int8_t pin, pin_track, pin_page, pin_dest;
   int pin_was[2], pin_tried[2];
   bool pin_sounds;
} Extra;

static Extra *mx_of(const clap_plugin_t *p) { return ((Super *)p->plugin_data)->extra; }
/* A MIDI track's settings in a cleared pattern: no transpose; the arpeggiator off, at 16ths, over eight steps with no offset (0x22d0b8). */
static const int8_t ms_def[MS_SET] = {[MS_ARP + A_SPD] = 5, [MS_ARP + A_LEN] = 7, [MS_RHYTHM] = 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};

#include "mono_extra_lcd.h"
#include "mono_extra_ui.h"
#include "mono_extra_start.h"
#include "mono_extra_out.h"
#include "mono_extra_mseq.h"
#include "mono_extra_sysex.h"

/* ---- the editor ------------------------------------------------------------------------------------------------ */

#ifndef MT_CHECK
static void mx_fit(double width, uint32_t *w, uint32_t *h) {
   *w = (uint32_t)lround(clamp(width, MX_GUI_W * 0.5, MX_GUI_W * 2.0));
   *h = *w * MX_GUI_H / MX_GUI_W;
}
static bool mx_gui_create_(const clap_plugin_t *p, const char *api, bool floating) {
   Extra *x = mx_of(p);
   if (x->gui || !gui_supported(p, api, floating)) return false;
   if (!x->gui_w) mx_fit(mx_gui_default_width(), &x->gui_w, &x->gui_h);
   x->gui = mx_gui_create(p);
   if (x->gui) mx_gui_set_size(x->gui, x->gui_w, x->gui_h);
   return x->gui != NULL;
}
static void mx_gui_destroy_(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
   if (x->gui) mx_gui_destroy(x->gui);
   x->gui = x->parent = NULL;
   x->hidden = false;
   gr_let_go(x);
   for (int b = 0; b < XB_COUNT; ++b) mx_ui_button(p, b, false);   /* nobody is left to let go of them */
   mx_ui_touch(p, false);
}
static bool mx_gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { const Extra *x = mx_of(p); *w = x->gui_w; *h = x->gui_h; return x->gui_w > 0; }
static bool mx_gui_hints(const clap_plugin_t *p, clap_gui_resize_hints_t *r) {
   (void)p;
   *r = (clap_gui_resize_hints_t){true, true, true, MX_GUI_W, MX_GUI_H};
   return true;
}
static bool mx_gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) {   /* as gui_adjust, which says why */
   Extra *x = mx_of(p);
   uint32_t fw, fh;
   mx_fit(*w, &fw, &fh);
   if (fw == *w && fh == *h) return true;
   const int moved = x->gui ? mx_gui_dragged(x->gui, *w != x->gui_w, *h != x->gui_h) : 0;
   const double by_h = ceil((double)*h * MX_GUI_W / MX_GUI_H);
   mx_fit(moved == 1 ? *w : moved == 2 ? by_h :
          moved == 3 ? ((double)*w * MX_GUI_W + (double)*h * MX_GUI_H) * MX_GUI_W / (MX_GUI_W * MX_GUI_W + MX_GUI_H * MX_GUI_H) : fmin(*w, by_h), w, h);
   return true;
}
static bool mx_gui_set_size_(const clap_plugin_t *p, uint32_t w, uint32_t h) {
   Extra *x = mx_of(p);
   if (!x->gui) return false;
   const bool changed = w != x->gui_w || h != x->gui_h;
   x->gui_w = w;
   x->gui_h = h;
   mx_gui_set_size(x->gui, w, h);
   if (changed) mx_gui_resized(x->gui);
   return true;
}
bool mx_ui_resize(const clap_plugin_t *p, int percent) {
   Extra *x = mx_of(p);
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   const clap_host_gui_t *hg = host->get_extension ? host->get_extension(host, CLAP_EXT_GUI) : NULL;
   const uint32_t w0 = x->gui_w, h0 = x->gui_h;
   uint32_t w, h;
   mx_fit(MX_GUI_W * percent / 100.0, &w, &h);
   if (!hg || !hg->request_resize || !hg->request_resize(host, w, h)) return false;
   if (x->gui_w == w0 && x->gui_h == h0) mx_gui_set_size_(p, w, h);   /* a host that accepts need not call set_size */
   return true;
}
void mx_ui_resized(const clap_plugin_t *p) {
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   const clap_host_state_t *hs = host->get_extension ? host->get_extension(host, CLAP_EXT_STATE) : NULL;
   if (hs && hs->mark_dirty) hs->mark_dirty(host);
}
bool mx_ui_close_by_window(const clap_plugin_t *p) {   /* as Mono Track's mt_ui_close_by_window (Bitwig 6.1, 2026-11-28) */
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   return host->name && strstr(host->name, "Bitwig");
}
bool mx_ui_close(const clap_plugin_t *p) {
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   const clap_host_gui_t *hg = host->get_extension ? host->get_extension(host, CLAP_EXT_GUI) : NULL;
   return hg && hg->request_hide && hg->request_hide(host);
}
static bool mx_gui_set_parent_(const clap_plugin_t *p, const clap_window_t *w) {
   Extra *x = mx_of(p);
   if (!x->gui || !w || !w->cocoa) return false;
   mx_gui_set_parent(x->gui, x->parent = w->cocoa);
   return true;
}
static bool mx_gui_show_(const clap_plugin_t *p) { Extra *x = mx_of(p); if (!x->gui) return false; x->hidden = false; mx_gui_show(x->gui); return true; }
static bool mx_gui_hide_(const clap_plugin_t *p) { Extra *x = mx_of(p); if (!x->gui) return false; x->hidden = true; mx_gui_hide(x->gui); return true; }
static const clap_plugin_gui_t mx_gui_ext = {
   gui_supported, gui_preferred, mx_gui_create_, mx_gui_destroy_, gui_set_scale, mx_gui_get_size, gui_can_resize, mx_gui_hints,
   mx_gui_adjust, mx_gui_set_size_, mx_gui_set_parent_, gui_set_transient, gui_suggest_title, mx_gui_show_, mx_gui_hide_,
};
#endif

/* The tracks' first channel, for the note handler (su_cpu_sync). */
static int mx_base(const Super *u) { return u->extra ? atomic_load_explicit(&u->extra->base, memory_order_relaxed) : 0; }
/* A MIDI message that is not a note, before SUPER looks at it: a program change on the channel CONTROL IN names picks
 * the pattern (0x24b1a0). True: it was taken. */
static bool mx_midi(Super *u, const uint8_t *data) {
   Extra *x = u->extra;
   if (x && (data[0] & 0xf0) == 0xb0 && (data[0] & 15) == atomic_load_explicit(&x->base, memory_order_relaxed) && (data[1] == 99 || data[1] == 98 || data[1] == 6)) {
      /* An NRPN on the base channel (the manual's appendix B; written from its table, the OS's handler 0x24bb50 not read
         for it): 99 the track or the command, 98 the parameter, 6 the value, which does it. */
      const int v = data[2] & 127;
      M6Msg m[M6_OUT];
      if (data[1] == 99) { x->nrpn_hi = v; return true; }
      if (data[1] == 98) { x->nrpn_lo = v; return true; }
      su_cpu_sync(u);
      if (x->nrpn_hi < SU_TRACKS) {
         const int t = x->nrpn_hi, y = x->nrpn_lo;
         Plugin *s = u->track[t];
         const int id = y < 0x38 ? y : y == 127 ? P_LEVEL : -1, to = id < 0 ? -1 : id < P_LEVEL ? su_lock_of(id, v) : v;
         if (id >= 0 && to >= 0 && to <= hi_of(id)) { set_value(s, id, to); atomic_fetch_or_explicit(&s->ui_flag[id], (uint8_t)UI_DIRTY, memory_order_acq_rel); }
         else if (y >= 0x38 && y < 0x40) { u->kit_now[XK_PAGES + XK_PER * t + 56 + y - 0x38] = (uint8_t)v; u->frame = 0; ms_param(x, u, t, y - 0x38); }   /* the MIDI page */
         else if (y >= 0x40 && y < 0x44) { atomic_store_explicit(&u->value[SU_MENV + y - 0x40], to_bits(v), memory_order_relaxed); atomic_store(&u->stale, true); if (u->host->request_callback) u->host->request_callback(u->host); }
         else if (y == 0x44) u->kit_now[XK_PAGES + 64 + 4] = (uint8_t)v;   /* MULTI ENV's PORT */
      }
      else if (x->nrpn_hi >= 0x70 && x->nrpn_hi < 0x70 + SU_TRACKS) {   /* a track's pitch alone */
         const int t = x->nrpn_hi - 0x70, note = m6_moved(&u->cpu, t, v);
         if (note >= 0) su_deliver(u, m, m6_put(&u->cpu, m, 0, M6_PITCH, t, note, 0, M6_SRC_MIDI, v));
      }
      else if (x->nrpn_hi == 0x7e && v < SU_TRACKS) su_deliver(u, m, m6_put(&u->cpu, m, 0, M6_CUT, v, 0, 0, M6_SRC_MIDI, 0));   /* its AMP envelope released */
      else if (x->nrpn_hi == 0x7f && (v >> 3) < SU_TRACKS)   /* its trigs */
         su_deliver(u, m, m6_put(&u->cpu, m, 0, M6_TRIGS, v >> 3, v & 7, 0, M6_SRC_MIDI, 0));   /* AMP 1, FILT 2, LFO 4, as the OS's handler reads them (0x24bb50) and its sequencer sends them */
      return true;
   }
   if (x && (data[0] & 0xf0) == 0xb0 && data[1] == 120) {   /* all notes off on a track's channel */
      const int t = (data[0] & 15) - atomic_load_explicit(&x->base, memory_order_relaxed);
      M6Msg m[M6_OUT];
      if (t < 0 || t >= SU_TRACKS) return false;
      su_cpu_sync(u);
      Plugin *s = u->track[t];
      for (int i = 0; i < MT_VOICES; ++i) { s->voice[i].pending = (s->voice[i].pending & ~(unsigned)PEND_ON) | PEND_OFF; s->voice[i].gate = false; }
      u->cpu.count[t] = u->cpu.keys[t] = 0;
      u->cpu.top[t] = -1;
      memset(u->cpu.in[t], 0, sizeof u->cpu.in[t]);
      memset(u->cpu.held[t], 0, sizeof u->cpu.held[t]);
      if (u->cpu.arp[t].mode) su_deliver(u, m, m6_arp_quiet(&u->cpu, t, m, 0));
      return true;
   }
   if (x && (data[0] & 0xf0) == 0xb0) {   /* a parameter's controller on a track's channel (the manual's appendix B; 1-3 are SUPER's) */
      const int t = (data[0] & 15) - atomic_load_explicit(&x->base, memory_order_relaxed), id = mx_cc_id(data[1]);
      if (t < 0 || t >= SU_TRACKS || t >= atomic_load_explicit(&x->span, memory_order_relaxed) || id < 0) return false;
      const int v = id < P_LEVEL ? su_lock_of(id, data[2] & 127) : data[2] & 127;
      Plugin *s = u->track[t];
      if (v < 0 || v > hi_of(id)) return true;
      set_value(s, id, v);
      atomic_fetch_or_explicit(&s->ui_flag[id], (uint8_t)UI_DIRTY, memory_order_acq_rel);   /* the host is told at the block's end */
      return true;
   }
   if (!x || (data[0] & 0xf0) != 0xc0 || (data[0] & 0x0f) != atomic_load_explicit(&x->prg_in, memory_order_relaxed)) return false;
   if (x->ch_on && x->run == 1) return true;   /* a playing chain keeps its order (0x233cf8) */
   if (x->sg_kept) sg_free(x, u);
   mx_pick(u, data[1] & 0x7f);
   return true;
}

/* ---- the transport, on the audio thread ------------------------------------------------------------------------- */

/* Every sound off (STOP pressed while stopped, 0x2389ca): the keys forgotten, every envelope released. */
static void mx_all_off(Super *u) {
   M6Msg m[M6_OUT];
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      for (int i = 0; i < MT_VOICES; ++i) { s->voice[i].pending = (s->voice[i].pending & ~(unsigned)PEND_ON) | PEND_OFF; s->voice[i].gate = false; }
      u->cpu.count[t] = u->cpu.keys[t] = 0;
      u->cpu.top[t] = -1;
      memset(u->cpu.in[t], 0, sizeof u->cpu.in[t]);
      memset(u->cpu.held[t], 0, sizeof u->cpu.held[t]);
      if (u->cpu.arp[t].mode) su_deliver(u, m, m6_arp_quiet(&u->cpu, t, m, 0));
   }
}
/* The unit's transport for this block. While the host plays and the clock is taken from outside, the host's is the
 * unit's: its start a start, its place the place, its stop a pause (as MIDI's FC to a playing unit, 0x24abb4).
 * Else the keys: PLAY starts, pauses and goes on, STOP stops and rewinds, STOP again silences (0x22556a, 0x224e98). */
static void mx_transport(Extra *x, Super *u, const clap_process_t *pr, clap_event_transport_t *tr) {
   const clap_event_transport_t *h = pr->transport;
   const bool plays = h && (h->flags & CLAP_TRANSPORT_IS_PLAYING) && (h->flags & CLAP_TRANSPORT_HAS_BEATS_TIMELINE);
   const bool sync = atomic_load_explicit(&x->sync, memory_order_relaxed), accept = atomic_load_explicit(&x->accept, memory_order_relaxed);
   const bool host = plays && sync && accept;   /* its clock and its transport both: its place is the unit's */
   if (!host) x->apart = false;
   if (accept && !sync && plays != x->host_was) {   /* its start and stop alone, at the unit's own tempo (0x24acb0, 0x24abb4) */
      if (plays) { x->pos = 0; x->run = 1; } else if (x->run == 1) x->run = 2;
   }
   x->host_was = plays;
   bool stop_again = false;   /* STOP pressed while stopped: its message goes out again */
   for (uint32_t tail = atomic_load_explicit(&x->q_tail, memory_order_relaxed); tail != atomic_load_explicit(&x->q_head, memory_order_acquire); atomic_store_explicit(&x->q_tail, ++tail, memory_order_release)) {
      const uint32_t q = atomic_load_explicit(&x->q[tail % MX_QUEUE], memory_order_relaxed);
      switch (q >> 24) {
      case MXQ_NOTE:
         su_cpu_sync(u);
         x->panel_note = true;
         su_note(u, u->cpu.base + (int)(q >> 16 & 0xff), (int)(q >> 8 & 0x7f), (int)(q & 0x7f), M6_SRC_AUTO);
         x->panel_note = false;
         break;
      case MXQ_MPARAM: u->frame = 0; ms_param(x, u, (int)(q >> 16 & 7) % SU_TRACKS, (int)(q >> 8 & 7)); break;   /* a knob of the MIDI page was turned */
      case MXQ_MNOTE: u->frame = 0; ms_key(x, u, (int)(q >> 16 & 7) % SU_TRACKS, (int)(q >> 8 & 0x7f), (int)(q & 0x7f)); break;   /* a TRIG key in MIDI SEQ mode */
      case MXQ_MIDI: u->frame = 0; mx_out(u, (q >> 16 & 0xf0) == 0xc0 || (q >> 16 & 0xf0) == 0xd0 ? 2 : 3, (int)(q >> 16 & 0xff), (int)(q >> 8 & 0x7f), (int)(q & 0x7f)); break;
      case MXQ_PLAY:
         if (host) { x->apart = false; break; }
         if (x->sg_mode) {   /* a playing song pauses (0x23f0f4), else SONG PLAY */
            if (x->run == 1) { atomic_store(&x->sg_state, 2); x->run = 2; } else sg_play(x, u);
            break;
         }
         if (x->run == 0 || x->parked) x->pos = 0;
         x->parked = false;
         x->run = x->run == 1 ? 2 : 1;
         if (x->run == 1) ss_plain(x, u);
         break;
      case MXQ_RESTART:   /* PLAY with STOP held: a playing pattern from its top, a playing song stops (0x22556a) */
         if (host) break;
         if (x->sg_mode) { if (x->run == 1) sg_stop(x, u); else sg_play(x, u); break; }
         if (x->run != 2 || x->parked) x->pos = 0;
         x->parked = false;
         x->run = 1;
         ss_plain(x, u);
         break;
      case MXQ_START:   /* REC + PLAY: playing goes on, else from the top */
         if (host || x->run == 1) break;
         if (x->sg_mode) sg_play(x, u); else { x->pos = 0; x->parked = false; x->run = 1; ss_plain(x, u); }
         break;
      case MXQ_STOP:   /* q's low bits: SONG TRN or SONG XTRA is open, where STOP does not send a stopped song back to its first row (0x224e98) */
         if (host && !x->apart) { x->apart = true; x->run = 0; x->parked = false; if (x->sg_mode) atomic_store(&x->sg_state, 0); }
         else if (x->sg_mode) { if (!x->run) stop_again = true; if (x->run || !(q & 1)) sg_stop(x, u); }
         else {   /* a chain goes back to its first pattern; stopped already, it ends (0x2389ca) */
            if (x->sg_kept) { sg_free(x, u); mx_pick(u, u->track[0]->seq.pat); }   /* and a pattern that waited no longer does (0x248f94) */
            if (!x->run) stop_again = true;
            if (x->run) {
               x->run = 0; x->pos = 0; x->parked = false;
               if (x->ch_on) { mx_pick(u, x->ch_list[0]); x->ch_at = 1 % x->ch_n; }
            } else { mx_all_off(u); x->ch_on = false; x->ch_wait = 0; }
         }
         break;
      case MXQ_GOTO: if (x->sg_mode) sg_goto(x, u, (int)(q >> 16 & 0xff)); break;
      case MXQ_SONG: sg_loaded(x, u); break;
      case MXQ_MODE:   /* 0x24906c */
         x->sg_mode = q >> 16 & 1;
         x->sg_kept = !x->sg_mode;
         if (x->sg_mode) { x->ch_on = false; x->ch_wait = 0; }
         if (x->sg_mode) for (int t = 0; t < SU_TRACKS; ++t) m6_transpose(&u->cpu, t);
         break;
      case MXQ_FREE:   /* a pattern picked in pattern mode (0x23468c): the whole of it */
         if (x->sg_kept) sg_free(x, u);
         if (!x->sg_mode) x->sg_live = false;
         break;
      case MXQ_UNCHAIN: x->ch_on = false; x->ch_n = x->ch_at = x->ch_wait = 0; break;   /* 0x22ef42 */
      case MXQ_CHAIN: ch_add(x, u, (int)(q >> 16 & 0x7f)); break;
      }
   }
   const bool was = x->follow;
   x->follow = host && !x->apart;
   if (x->follow) {
      x->run = 1;
      x->parked = false;
      x->pos = (double)h->song_pos_beats / (double)CLAP_BEATTIME_FACTOR * 24.0;
      if (x->sg_mode) atomic_store_explicit(&x->sg_pos, x->pos < 0 ? 0 : (int)(x->pos / 6), memory_order_relaxed);
      if ((h->flags & CLAP_TRANSPORT_HAS_TEMPO) && isfinite(h->tempo)) atomic_store_explicit(&x->tempo, tick_of(h->tempo), memory_order_relaxed);
      *tr = *h;
   } else {
      if (was && x->run == 1) { x->run = 2; if (atomic_load(&x->sg_state) == 1) atomic_store(&x->sg_state, 2); }   /* the host stopped: the unit waits where it is */
      memset(tr, 0, sizeof *tr);
      if (plays && sync && (h->flags & CLAP_TRANSPORT_HAS_TEMPO) && isfinite(h->tempo)) atomic_store_explicit(&x->tempo, tick_of(h->tempo), memory_order_relaxed);   /* its clock alone: its tempo */
      tr->tempo = atomic_load_explicit(&x->tempo, memory_order_relaxed) / 24.0;
      tr->flags = CLAP_TRANSPORT_HAS_TEMPO | (x->run == 1 || (x->run == 2 && !x->parked) ? CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE : 0);
      tr->song_pos_beats = (clap_beattime)llround(x->pos / 24.0 * CLAP_BEATTIME_FACTOR);
      if (h) { tr->tsig_num = h->tsig_num; tr->tsig_denom = h->tsig_denom; tr->flags |= h->flags & CLAP_TRANSPORT_HAS_TIME_SIGNATURE; }
   }
   if (x->run == 1 && !x->run_was && x->ch_on) x->ch_wait = 1;   /* a chain started: its next pattern waits once the first plays */
   mx_out_transport(x, u, stop_again);
   if (x->run != 1 && x->run_was == 1) ms_stop(x, u);   /* the MIDI tracks' notes end with the playing */
   x->run_was = x->run;
   atomic_store_explicit(&x->ch_pub, x->ch_on ? x->ch_list[x->ch_at] : -1, memory_order_relaxed);
   atomic_store_explicit(&x->run_pub, x->run, memory_order_relaxed);
   atomic_store_explicit(&x->ext_pub, x->follow, memory_order_relaxed);
   atomic_store_explicit(&x->clock_pub, x->pos, memory_order_relaxed);
}
/* Called by su_process once it has the block's tempo: where the six sequencers are and how fast they move. Paused,
 * they stand where they are, playing nothing new and ending nothing. */
static void mx_clock(Super *u, uint32_t frames, bool *playing, double *beat, double *per_frame) {
   Extra *x = u->extra;
   if (!x || x->follow) return;
   *playing = x->run == 1 || (x->run == 2 && !x->parked);
   *beat = x->pos / 24.0;
   if (x->run == 2) *per_frame = 0;
   else if (x->run == 1) {
      const double was = x->pos;
      x->pos += frames * *per_frame * 24.0;
      const int passed = (int)(floor(x->pos / 6.0) - floor(was / 6.0));   /* the song's place goes on a sixteenth every six clocks (0x23901e) */
      if (passed > 0 && atomic_load_explicit(&x->sg_pos, memory_order_relaxed) >= 0) atomic_fetch_add_explicit(&x->sg_pos, passed, memory_order_relaxed);
   }
}

/* Audio: the transport, the six tracks, then the outputs hard clipped at 0 dBFS and MASTER VOLUME after the clip on A/B. */
static clap_process_status mx_process(const clap_plugin_t *p, const clap_process_t *pr) {
   Extra *x = mx_of(p);
   Super *u = p->plugin_data;
   if (!u->active || !pr) return CLAP_PROCESS_ERROR;
   clap_event_transport_t tr;
   clap_process_t own = *pr;
   mx_transport(x, u, pr, &tr);
   own.transport = &tr;
   const clap_process_status st = su_process(p, &own);
   if (st == CLAP_PROCESS_ERROR) return st;
   const int m = atomic_load_explicit(&x->master, memory_order_relaxed);
   const double gain = m >= 127 ? 1.0 : m / 127.0 * (m / 127.0);   /* shortcut: a square law, not the unit's analog pot; measure a unit to do better */
   for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
      clap_audio_buffer_t *o = &pr->audio_outputs[b];
      for (int c = 0; c < 2; ++c)
         for (uint32_t n = 0; n < pr->frames_count; ++n) {
            if (o->data32) { const float v = o->data32[c][n]; o->data32[c][n] = (float)((v > 1 ? 1 : v < -1 ? -1 : v) * (b ? 1.0 : gain)); }
            else { const double v = o->data64[c][n]; o->data64[c][n] = (v > 1 ? 1 : v < -1 ? -1 : v) * (b ? 1.0 : gain); }
         }
   }
   return st;
}

/* ---- state: "MXTR", a version, the size of the front end's part, that part; then Super's state. The part: a head, the
 * eight GLOBAL slots, the active song, for each place of the song memory a byte, 1 with the song after it, then the
 * MIDI tracks' records (mono_extra_mseq.h) ------------------------------------------------------------------------------ */

enum { MX_STATE = 1, MX_HEAD = 16, MX_PART = MX_HEAD + 8 * MX_SLOT + SG_SIZE + SG_SLOTS };
static bool mx_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   const Extra *x = mx_of(p);
   const bool preset = context == CLAP_STATE_CONTEXT_FOR_PRESET;
   const int tempo = atomic_load(&x->tempo);
   uint32_t size = MX_PART;
   for (int i = 0; i < SG_SLOTS; ++i) if (x->songs[i][0] != 0xff) size += SG_SIZE;
   size += ms_state_size(x);
   for (int k = 0; k < 64; ++k) if (x->wave[k]) size += 5 + MX_WAVE_BYTES;   /* the user's waveforms: the place, the name, the words; then 0xff */
   size += 1;
   uint16_t (*more)[1 + MS_MORE] = calloc(UI_PATTERNS, sizeof *more);   /* the MIDI tracks' notes past a step's sixth: the pattern, how many, the entries; then 0xff */
   if (!more) return false;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      MsMore *o = (MsMore *)&x->mmore[k];
      if (!mo_lock(o)) continue;
      more[k][0] = o->n;
      memcpy(more[k] + 1, o->e, o->n * sizeof *o->e);
      mo_unlock(o);
      if (more[k][0]) size += 3 + 2 * more[k][0];
   }
   size += 1;
   uint8_t *b = calloc(1, 8 + size);
   if (!b) { free(more); return false; }
   memcpy(b, "MXTR", 4);
   b[4] = MX_STATE;
   b[5] = (uint8_t)(size >> 16); b[6] = (uint8_t)(size >> 8); b[7] = (uint8_t)size;   /* the part's size, big-endian over three bytes */
   uint8_t *d = b + 8;
   d[0] = (uint8_t)atomic_load(&x->master);
   d[1] = (uint8_t)(preset ? 0 : x->gui_w >> 8);   /* the editor's width is the project's */
   d[2] = (uint8_t)(preset ? 0 : x->gui_w);
   d[3] = (uint8_t)(tempo >> 8);
   d[4] = (uint8_t)tempo;
   d[5] = (uint8_t)x->track;
   d[6] = (uint8_t)x->page;
   d[7] = (uint8_t)x->group;
   d[8] = (uint8_t)x->octave;
   d[9] = (uint8_t)x->trigsel;
   d[10] = (uint8_t)x->song;
   d[11] = (uint8_t)x->slot;
   d[12] = x->midi_mute;
   d[13] = (uint8_t)x->song_at;
   d[14] = (uint8_t)x->midi;
   memcpy(d + MX_HEAD, x->glob, 8 * MX_SLOT);
   uint8_t *w = d + MX_HEAD + 8 * MX_SLOT;
   sg_out(x, w);
   w += SG_SIZE;
   for (int i = 0; i < SG_SLOTS; ++i) {
      *w++ = x->songs[i][0] != 0xff;
      if (w[-1]) { memcpy(w, x->songs[i], SG_SIZE); w += SG_SIZE; }
   }
   w = ms_state_put(x, w);
   for (int k = 0; k < 64; ++k) {
      if (!x->wave[k]) continue;
      *w++ = (uint8_t)k;
      memcpy(w, x->wave_name[k], 4);
      memcpy(w + 4, x->wave[k], MX_WAVE_BYTES);
      w += 4 + MX_WAVE_BYTES;
   }
   *w++ = 0xff;
   for (int k = 0; k < UI_PATTERNS; ++k) {
      if (!more[k][0]) continue;
      *w++ = (uint8_t)k;
      *w++ = (uint8_t)(more[k][0] >> 8);
      *w++ = (uint8_t)more[k][0];
      for (int i = 1; i <= more[k][0]; ++i) { *w++ = (uint8_t)(more[k][i] >> 8); *w++ = (uint8_t)more[k][i]; }
   }
   *w = 0xff;
   free(more);
   const bool ok = put(st, b, 8 + size) && su_save_for(p, st, context);
   free(b);
   return ok;
}
static bool mx_take(const clap_istream_t *st, uint8_t *b, uint64_t n) {
   for (uint64_t got = 0; got < n;) {
      const int64_t r = st && st->read ? st->read(st, b + got, n - got) : -1;
      if (r <= 0) return false;
      got += (uint64_t)r;
   }
   return true;
}
static bool mx_load_for(const clap_plugin_t *p, const clap_istream_t *st, uint32_t context) {
   Extra *x = mx_of(p);
   uint8_t h[8];
   if (!mx_take(st, h, 8) || memcmp(h, "MXTR", 4) || h[4] < 1 || h[4] > MX_STATE) return false;
   const uint32_t size = (uint32_t)h[5] << 16 | (uint32_t)h[6] << 8 | h[7];
   uint8_t *d = malloc(size + 1);
   if (!d || size < MX_PART || !mx_take(st, d, size)) { free(d); return false; }
   const int word = d[3] << 8 | d[4];
   uint32_t at = MX_HEAD + 8 * MX_SLOT + SG_SIZE;   /* the song memory's part must be whole */
   bool whole = true;
   for (int i = 0; i < SG_SLOTS && whole; ++i) {
      const uint8_t has = at < size ? d[at++] : 2;
      if (has > 1 || (has && at + SG_SIZE > size)) whole = false; else if (has) at += SG_SIZE;
   }
   if (whole) whole = ms_state_whole(d + at, size - at);
   if (d[0] > 127 || word < 720 || word > 7200 || d[5] >= SU_TRACKS || d[6] > 7 || d[7] > 1 || d[8] < 1 || d[8] > 9 || d[9] > 3 || d[10] > 1 || d[11] > 7 || d[12] > 0x3f
       || d[13] >= SG_SLOTS || !whole || !su_load_for(p, st, context)) { free(d); return false; }
   atomic_store(&x->master, d[0]);
#ifndef MT_CHECK
   const uint32_t w = (uint32_t)d[1] << 8 | d[2];
   if (w && !x->gui && context != CLAP_STATE_CONTEXT_FOR_PRESET) mx_fit(w, &x->gui_w, &x->gui_h);   /* an open editor keeps its size */
#endif
   atomic_store(&x->tempo, word);
   atomic_store(&x->timing, ((Super *)p->plugin_data)->kit_now[XK_TIMING] & 7);   /* the kit being played's, whichever way the state brought it */
   mx_focus(x, d[5]);
   x->page = d[6];
   x->group = d[7];
   x->octave = d[8];
   x->trigsel = d[9];
   atomic_store(&x->trigsel_pub, d[9]);
   x->song = d[10];
   x->slot = d[11];
   x->midi_mute = d[12];
   memcpy(x->glob, d + MX_HEAD, 8 * MX_SLOT);
   gl_apply(x);
   {
      const uint8_t *r = d + MX_HEAD + 8 * MX_SLOT;
      uint8_t empty[SG_SIZE];
      sg_empty(empty, false);
      sg_in(x, r);
      r += SG_SIZE;
      for (int i = 0; i < SG_SLOTS; ++i) {
         const bool has = *r++;
         memcpy(x->songs[i], has ? r : empty, SG_SIZE);
         if (has) r += SG_SIZE;
      }
      ms_state_take(x, r);
      /* the user's waveforms follow the MIDI tracks' end, since 0.12.0; a state without them has the factory's */
      while (*r != 0xff) r += MS_RECORD;
      ++r;
      for (int k = 0; k < 64; ++k) x->wave[k] = NULL;
      while (r < d + size && *r < 64 && r + 5 + MX_WAVE_BYTES <= d + size) {
         const int k = *r;
         if (!x->wave_mem[k] && !(x->wave_mem[k] = calloc(2048, 3))) break;
         memcpy(x->wave_name[k], r + 1, 4);
         memcpy(x->wave_mem[k], r + 5, MX_WAVE_BYTES);
         x->wave[k] = x->wave_mem[k];
         r += 5 + MX_WAVE_BYTES;
      }
      /* then, since 0.14.0, the MIDI tracks' notes past a step's sixth (ms_state_take has emptied the lists) */
      if (r < d + size && *r == 0xff) ++r;
      while (r + 3 <= d + size && *r < UI_PATTERNS) {
         const int k = r[0], n = r[1] << 8 | r[2];
         MsMore *o = &x->mmore[k];
         if (n > MS_MORE || r + 3 + 2 * n > d + size) break;
         if (mo_lock(o)) {
            for (int i = 0; i < n; ++i) {
               const int e = r[3 + 2 * i] << 8 | r[4 + 2 * i];
               if ((e >> 6 & 7) < SU_TRACKS) mo_insert(o, e >> 6 & 7, e & 63, e >> 9);
            }
            mo_unlock(o);
         }
         r += 3 + 2 * n;
      }
   }
   x->song_at = d[13];
   x->midi = d[14] & 1;
   if (!x->midi && x->page > 6) x->page = 0;
   x->se_row = x->se_top = x->sm_row = x->sm_top = 0;
   mx_ask(x, MXQ_MODE, x->song, 0, 0);
   mx_ask(x, MXQ_SONG, 0, 0, 0);
   mx_win_shut(x);
   gr_let_go(x);
   xr_live(x, false);
   x->rec = 0;
   x->spage = 0;
   mx_pin_gone(x);   /* a pin in the editor's hand was the old state's */
   free(d);
   return true;
}
static bool mx_save(const clap_plugin_t *p, const clap_ostream_t *st) { return mx_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool mx_load(const clap_plugin_t *p, const clap_istream_t *st) { return mx_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t mx_state = {mx_save, mx_load};

/* EMPTY RESET, from the editor's menu (the unit's is in its start-up menu): the kits, patterns, songs, GLOBAL slots and
 * every setting as a new instance has them, by loading a new instance's state. The user's DigiPRO waveforms stay (the
 * unit keeps them in its flash, apart from what EMPTY RESET clears: not looked at). One undo step. */
typedef struct { uint8_t *d; uint64_t n, at; } MxMem;
static int64_t mxm_write(const clap_ostream_t *st, const void *b, uint64_t size) {
   MxMem *m = st->ctx;
   uint8_t *d = realloc(m->d, m->n + size + 1);
   if (!d) return -1;
   m->d = d;
   memcpy(d + m->n, b, size);
   m->n += size;
   return (int64_t)size;
}
static int64_t mxm_read(const clap_istream_t *st, void *b, uint64_t size) {
   MxMem *m = st->ctx;
   if (size > m->n - m->at) size = m->n - m->at;
   memcpy(b, m->d + m->at, size);
   m->at += size;
   return (int64_t)size;
}
static const clap_plugin_t *mx_new(const clap_host_t *host);
void mx_ui_empty_reset(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
   Super *u = mx_su(x);
   const clap_plugin_t *q = mx_new(u->host);
   MxMem m = {0};
   const clap_ostream_t os = {&m, mxm_write};
   const clap_istream_t is = {&m, mxm_read};
   uint8_t *wave[64];
   char name[64][4];
   if (!q) return;
   memcpy(wave, x->wave, sizeof wave);
   memcpy(name, x->wave_name, sizeof name);
   const bool ok = q->init(q) && mx_save(q, &os) && mx_load(p, &is);
   q->destroy(q);
   free(m.d);
   memcpy(x->wave, wave, sizeof wave);
   memcpy(x->wave_name, name, sizeof name);
   if (!ok) return;
   atomic_store(&u->stale, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
   su_state_changed(u, "Empty Reset");
}
static const clap_plugin_state_context_t mx_state_context = {mx_save_for, mx_load_for};

/* ---- the unit's memory, for the lab's comparison (main thread) ---------------------------------------------------- */

static void mx_memory(const clap_plugin_t *p, uint32_t address, uint32_t n, int16_t *out) {
   Extra *x = mx_of(p);
   Super *u = p->plugin_data;
   static uint8_t image[MX_PATTERN_SIZE];
   int have = -2;   /* the pattern in image, -1 the kit being played */
   for (uint32_t i = 0; i < n; ++i) {
      const uint32_t a = address + i;
      out[i] = -1;
      if (a >= 0x700000 && a < 0x700004) out[i] = (int16_t)((uint32_t)atomic_load(&x->tempo) >> (8 * (3 - (a - 0x700000))) & 0xff);
      else if (a >= 0x700008 && a < 0x70000c) out[i] = (int16_t)(a == 0x70000b ? x->group : 0);
      else if (a >= 0x700018 && a < 0x70001c) out[i] = (int16_t)(a == 0x70001b ? x->octave : 0);
      else if (a >= 0x700028 && a < 0x700028 + MX_KIT_SIZE) {
         if (have != -1) { su_kit_walk(u, u->kit_now, false); have = -1; }
         out[i] = u->kit_now[a - 0x700028];
      }
      else if (a >= 0x70059c && a < 0x70059c + SU_KITS * MX_KIT_SIZE) { const uint32_t k = (a - 0x70059c) / MX_KIT_SIZE; if (u->kit_has[k]) out[i] = u->kit[k][(a - 0x70059c) % MX_KIT_SIZE]; }
      else if (a >= 0x71629c && a < 0x7162a0) out[i] = (int16_t)(a == 0x71629f ? x->slot : 0);
      else if (a >= 0x7162a0 && a < 0x7162a0 + 8 * MX_SLOT) out[i] = x->glob[(a - 0x7162a0) / MX_SLOT][(a - 0x7162a0) % MX_SLOT];
#define MX_LONG(base, v) else if (a >= (base) && a < (base) + 4) out[i] = (int16_t)((uint32_t)(v) >> (8 * (3 - (a - (base)))) & 0xff)
      MX_LONG(0x2bdb9e, atomic_load(&x->sg_row));   /* the transport's and the song player's state, which is not the unit's memory but is compared too */
      MX_LONG(0x2bdba2, atomic_load(&x->sg_jump));
      MX_LONG(0x2bdbaa, atomic_load(&x->sg_state));
      MX_LONG(0x2bdbae, atomic_load(&x->sg_reps));
      MX_LONG(0x2bfef6, x->song);
      MX_LONG(0x2bc2a0, atomic_load(&x->run_pub));
      MX_LONG(0x2bda82, atomic_load(&x->tempo));   /* the tempo, 24 a BPM */
      MX_LONG(0x2bda2e, mx_pattern_now(x));
      MX_LONG(0x7e26e4, x->song_at);
      MX_LONG(0x2bc284, atomic_load(&mx_tr(x, 0)->ui.step));
      MX_LONG(0x2bd9fa, u->cpu.seq_tr[0]);   /* a played sequence's transpose of track 1, and the one that waits */
      MX_LONG(0x2bda12, x->ss_tr[0]);
      MX_LONG(0x2c0166, x->ss_n);
      MX_LONG(0x2c01aa, x->mm_n);
      MX_LONG(0x2bc2c4, atomic_load(&x->ch_pub) >= 0);
      MX_LONG(0x2bda32, atomic_load(&x->ch_pub) >= 0 ? atomic_load(&x->ch_pub) : mx_pattern_next(x));
#undef MX_LONG
      else if (a >= 0x7e26e8 && a < 0x7e26e8 + SG_SIZE) out[i] = atomic_load(&x->sng[a - 0x7e26e8]);
      else if (a >= 0x7e39b8 && a < 0x7e39b8 + SG_SLOTS * SG_SIZE) out[i] = x->songs[(a - 0x7e39b8) / SG_SIZE][(a - 0x7e39b8) % SG_SIZE];
      else if (a >= 0x716ae4 && a < 0x716ae4 + UI_PATTERNS * MX_PATTERN_SIZE) {
         const int k = (int)((a - 0x716ae4) / MX_PATTERN_SIZE);
         if (have != k) { su_pat_image(u, k, image); ms_image(x, k, image); have = k; }
         out[i] = image[(a - 0x716ae4) % MX_PATTERN_SIZE];
      }
   }
}
/* The key scripts compare the front end with the unit: they start where the unit's EMPTY RESET leaves it, at 120.5 BPM
   and with a new kit's tracks at LEVEL 90, where the plug-in's own start has 120.0 and 127. */
static void mx_ui_as_unit(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
   Super *u = mx_su(x);
   u->new_level = 90;
   for (int t = 0; t < SU_TRACKS; ++t) u->kit_now[XK_LEVEL + t] = u->new_level;
   su_kit_walk(u, u->kit_now, true);
   atomic_store(&u->changed, false);
   atomic_store(&x->tempo, 2893);
}
static const mx_panel_ext_t mx_panel_ext = {mx_ui_button, mx_ui_turn, mx_ui_panel, mx_ui_held, mx_ui_turns, mx_memory, mx_ui_sysex_import, mx_ui_touch, mx_ui_knob_click, mx_ui_as_unit, mx_ui_sysex_export, mx_ui_waves, mx_ui_waves_erase, mx_ui_empty_reset, mx_ui_sysex_import_to, mx_ui_sysex_export_range, mx_ui_pin_take, mx_ui_pin_over, mx_ui_pin_end, mx_ui_pin, mx_ui_knob_values, mx_ui_lock_step};

/* ---- the plug-in ----------------------------------------------------------------------------------------------- */

static const void *mx_extension(const clap_plugin_t *p, const char *id) {
   if (!id) return NULL;
   if (!strcmp(id, CLAP_EXT_STATE)) return &mx_state;
   if (!strcmp(id, CLAP_EXT_STATE_CONTEXT)) return &mx_state_context;
   if (!strcmp(id, MX_PANEL_EXT)) return &mx_panel_ext;
#ifndef MT_CHECK
   if (!strcmp(id, CLAP_EXT_GUI)) return &mx_gui_ext;
#endif
   return su_extension(p, id);
}
static void mx_destroy(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
#ifndef MT_CHECK
   if (x->gui) mx_gui_destroy(x->gui);
#endif
   su_destroy(p);
   cc_free(x);
   for (int i = 0; i < 64; ++i) free(x->wave_mem[i]);
   free(x->mpat);
   free(x->mcpu);
   free(x);
}
static const clap_plugin_t *mx_new(const clap_host_t *host) {
   Extra *x = calloc(1, sizeof *x);
   const clap_plugin_t *p = x ? su_new(host) : NULL;
   if (!p) { free(x); return NULL; }
   Super *u = p->plugin_data;
   u->extra = x;
   x->p = p;
   atomic_init(&x->master, 127);
   atomic_init(&x->tempo, 2880);   /* 120.0, the plug-in's own: the unit's EMPTY RESET leaves 120.5 (mx_ui_as_unit) */
   memset(x->auto_to, -1, sizeof x->auto_to);
   for (int i = 0; i < 8; ++i) gl_default(x->glob[i]);
   {   /* the song memory after the unit's EMPTY RESET (0x23d80c): every place unused, the active one a NEW SONG */
      uint8_t b[SG_SIZE];
      sg_empty(b, false);
      for (int i = 0; i < SG_SLOTS; ++i) memcpy(x->songs[i], b, SG_SIZE);
      sg_empty(b, true);
      sg_in(x, b);
   }
   atomic_init(&x->sg_jump, -1);
   atomic_init(&x->ch_pub, -1);
   x->ss_again = SS_NONE;
   x->spp_out = -1;
   x->mpat = calloc(SU_TRACKS, sizeof *x->mpat);
   x->mcpu = malloc(sizeof *x->mcpu);
   if (!x->mpat || !x->mcpu) { free(x->mpat); free(x->mcpu); su_destroy(p); free(x); return NULL; }
   m6_host_reset(x->mcpu);
   x->ms_pat = -1;
   for (int t = 0; t < SU_TRACKS; ++t) { u->track[t]->waves = (const uint8_t *const *)x->wave; u->track[t]->wave_names = (const char (*)[4])x->wave_name; u->track[t]->from_zero = true; }
   for (int m = 0; m < SU_TRACKS; ++m) {
      for (int k = 0; k < UI_PATTERNS; ++k) {
         pat_clear(&x->mpat[m][k]);
         atomic_init(&x->mswing[k][m], 0xaaaaaaaaull);
         for (int i = 0; i < MS_SET; ++i) atomic_init(&x->mset[k][m][i], ms_def[i]);
      }
      memset(x->ms[m].state, -1, sizeof x->ms[m].state);
      x->ms[m].state[6] = x->ms[m].state[7] = 0;   /* as the unit starts: CC 3 and CC 4 go out as 0 at a track's first trig, as if locked there (seen on it) */
      for (int i = 0; i < MS_PARAMS; ++i) {
         x->ms[m].sent[i] = -1;
         atomic_init(&x->ms[m].active[i], -1);
         atomic_init(&x->ms[m].motion[i], 0);
      }
      x->ms[m].late = -1;
   }
   x->ss_pat = x->ss_at = -1;
   x->first_trig = -1;
   x->pin = -1;
   atomic_init(&x->sg_pos, 0);
   x->sg_clock = -1;
   for (int i = 0; i < 200; ++i) x->sg_at[i] = -1;
   x->octave = 5;
   x->trigsel = 3;
   atomic_init(&x->trigsel_pub, 3);
   x->live_step = x->erase_from = x->cc_last = x->cc_pattern = -1;
   memset(x->live_key, -1, sizeof x->live_key);
   x->note_oct = 4;
   x->note_other = 48;
   x->held_step = x->arp_held = -1;
   memset(x->trig_key, -1, sizeof x->trig_key);
   memset(x->key_step, -1, sizeof x->key_step);
   /* The unit after its EMPTY RESET: a new kit (six GND SIN tracks, at LEVEL 127 here where the unit has 90: the user's,
      2026-12-07; mx_ui_as_unit), and in every pattern the swing track a cleared pattern has, every second step of the first
      32 (0x22d0b8). */
   u->new_level = 127;
   for (int t = 0; t < SU_TRACKS; ++t) u->kit_now[XK_LEVEL + t] = u->new_level;
   u->kit_now[0x1cd] = 1;                                 /* two details of the unit's own empty kit that no parameter reads */
   memset(u->kit_now + XK_LEGATO, 0xff, 3);
   su_kit_walk(u, u->kit_now, true);
   atomic_store(&u->changed, false);
   for (int k = 0; k < UI_PATTERNS; ++k) for (int t = 0; t < SU_TRACKS; ++t) atomic_store(&u->swing[k][t], 0xaaaaaaaaull);
   gl_apply(x);
   atomic_store(&u->changed, false);
   atomic_store(&u->stale, false);
   u->plugin.get_extension = mx_extension;
   u->plugin.destroy = mx_destroy;
   u->plugin.process = mx_process;
   return p;
}
