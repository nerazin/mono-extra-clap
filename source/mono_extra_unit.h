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

enum { MX_QUEUE = 64, MX_WINDOWS = 4, MX_SLOT = 0x108 };
enum { MXQ_NOTE = 1, MXQ_PLAY, MXQ_STOP, MXQ_RESTART, MXQ_START };   /* what the main thread asks of the audio thread */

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
   double shown_until[8];             /* how long each DATA ENTRY knob's value is written under its dial */
   int8_t trig_key[16], trig_track[16];   /* the note each held TRIG key plays and on which track, -1 none */
   /* GRID RECORDING (mono_extra_grid.h) */
   uint64_t held, drop;               /* the steps TRIG keys hold (0x26b774), and those whose trig goes at the release (0x26b77c) */
   int8_t key_step[16];               /* the step each TRIG key holds (0x26b784), -1 none */
   int held_step;                     /* the step the knobs lock and the arrows move (0x2579f0), -1 none */
   double held_since;                 /* when it was pressed: held 600 ms, its trig stays at the release */
   int note_oct, note_n;              /* the note a new trig gets, the last one set (0x257a38, 0x26b7d8) */
   int chord_at;                      /* the chord list's cursor (0x26b7dc): 0 the step's own note */
   int spage;                         /* the track page the TRIG keys edit (0x26b870) */
   bool scale_alone;                  /* SCALE went down by itself (0x26b87c): its release turns the page */
   /* STEP and LIVE RECORDING (mono_extra_rec.h) */
   int cursor;                        /* STEP RECORDING's step (0x2bff06) */
   int st_keys, st_trigs;             /* keys down while a step is entered (0x2bff0a), TRIG keys held (0x2bff0e) */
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
   uint8_t midi_mute;                 /* the MIDI tracks' mutes */
   int page_was;                      /* the data page before a DATA PAGE key went down */
   int ed_track;                      /* EDIT KIT: the track its cursors were set for */
   char name[12];                     /* the name being written, and its cursor */
   int name_at, grid_at;              /* (grid_at: the character grid's cursor while FUNCTION is held) */
   uint8_t kit_undo[MX_KIT_SIZE];     /* the UNDO KIT (0x7002e2), where it came from, whether there is one */
   uint8_t kit_undo_at;
   bool kit_undo_full;
   /* GLOBAL (mono_extra_global.h) */
   uint8_t glob[8][MX_SLOT];        /* the eight slots as the unit keeps them */
   int slot, g_at, leaf;              /* the slot in use (0x71629c), the GLOBAL window's cursor, the settings page open */
   int gm_row, gm_sub, gm_col;        /* its menu: the row, the row's entry, which of the two has the focus */
   /* COPY, CLEAR, PASTE and UNDO (mono_extra_copy.h) */
   uint8_t *clip[16], *undo[16];      /* each object's copy and what it was before the last clear or paste */
   bool clip_full[16], undo_full[16];
   int cc_last, cc_count, cc_pattern; /* the last of the three done (0x26a300), the OS's count since (0x2574ce), the pattern it was done to (0x257a54) */
   bool cc_armed;                     /* SUPER COPY waits for its key to be let go (0x26ba8c) */
   int cc_key, cc_act, cc_scope;      /* which key, which of the three (0x257a5c), which of its four objects (0x26bacc) */
   double cc_since;
   char msg[24];                      /* a message shown for a moment (0x2014d2) */
   double msg_until;
   int nudge_from;                    /* the tempo before LEFT or RIGHT moved it, 0 none */
   int taps;                          /* tap tempo: taps so far, when the last came, the intervals */
   double tap_at, tap[15];
   /* between the threads */
   _Atomic uint32_t q[MX_QUEUE], q_head, q_tail;   /* main to audio: notes and transport keys */
   _Atomic uint32_t in[MX_QUEUE], in_head, in_tail;   /* audio to main: the notes that came from outside, track << 16 | key << 8 | velocity */
   _Atomic int trigsel_pub;           /* TRIG SELECT for the audio thread's recording */
   _Atomic int timing;                /* MULTI TRIG's TIMING (the kit's byte 0x2b7): 0 DIRECT, else 1/16 << (n - 1) */
   _Atomic int tempo;                 /* the unit's tempo, BPM x 24 (0x2bda82) */
   _Atomic bool sync, accept;         /* GLOBAL > CONTROL IN: TEMPO SYNC from outside (the host's tempo and clock), TRANSPORT accepted (its start and stop) */
   _Atomic int base, span;            /* the tracks' first MIDI channel and how many have one */
   _Atomic int auto_ch, map_ch;       /* the slot's auto track and MULTI MAP channels, -1 off */
   _Atomic int prg_in;                /* the channel whose program changes pick a pattern, -1 none */
   _Atomic int live;                  /* the slot in use, for the audio thread's look at the multi map */
   _Atomic int run_pub;               /* the transport as the audio thread has it: 0 stopped, 1 playing, 2 paused (0x2bc2a0) */
   _Atomic bool ext_pub;              /* it follows the host now */
   _Atomic double clock_pub;          /* MIDI clocks since the start */
   /* audio thread: the transport */
   int run;
   double pos;                        /* MIDI clocks since the start */
   bool follow, apart;                /* following the host; STOP was pressed while it played: stopped until it starts anew or PLAY */
   bool host_was;                     /* the host played at the last block */
   int8_t auto_to[128];               /* where each key of the slot's auto track channel went, for its note-off; -1 */
   int live_step;                     /* LIVE RECORDING: the step last recorded on, */
   bool live_fresh;                   /* nothing on it yet (0x2bc28c), */
   int8_t live_key[SU_TRACKS];        /* and each track's last key (0x29cd5c) */
} Extra;

static Extra *mx_of(const clap_plugin_t *p) { return ((Super *)p->plugin_data)->extra; }

#include "mono_extra_lcd.h"
#include "mono_extra_ui.h"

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
   if (!x || (data[0] & 0xf0) != 0xc0 || (data[0] & 0x0f) != atomic_load_explicit(&x->prg_in, memory_order_relaxed)) return false;
   atomic_store_explicit(&u->value[SU_PAT_NUMBER], to_bits(data[1] & 15), memory_order_relaxed);
   su_set(u, SU_PAT_BANK, (data[1] & 0x7f) >> 4);
   atomic_store(&u->stale, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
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
   for (uint32_t tail = atomic_load_explicit(&x->q_tail, memory_order_relaxed); tail != atomic_load_explicit(&x->q_head, memory_order_acquire); atomic_store_explicit(&x->q_tail, ++tail, memory_order_release)) {
      const uint32_t q = atomic_load_explicit(&x->q[tail % MX_QUEUE], memory_order_relaxed);
      switch (q >> 24) {
      case MXQ_NOTE: su_cpu_sync(u); su_note(u, u->cpu.base + (int)(q >> 16 & 0xff), (int)(q >> 8 & 0x7f), (int)(q & 0x7f), M6_SRC_AUTO); break;
      case MXQ_PLAY:
         if (host) { x->apart = false; break; }
         if (x->run == 0) x->pos = 0;
         x->run = x->run == 1 ? 2 : 1;
         break;
      case MXQ_RESTART:   /* PLAY with STOP held: a playing pattern from its top (0x22556a) */
         if (host) break;
         if (x->run != 2) x->pos = 0;
         x->run = 1;
         break;
      case MXQ_START: if (!host && x->run != 1) { x->pos = 0; x->run = 1; } break;   /* REC + PLAY: playing goes on, else from the top */
      case MXQ_STOP:
         if (host && !x->apart) { x->apart = true; x->run = 0; }
         else if (x->run) { x->run = 0; x->pos = 0; }
         else mx_all_off(u);
         break;
      }
   }
   const bool was = x->follow;
   x->follow = host && !x->apart;
   if (x->follow) {
      x->run = 1;
      x->pos = (double)h->song_pos_beats / (double)CLAP_BEATTIME_FACTOR * 24.0;
      if ((h->flags & CLAP_TRANSPORT_HAS_TEMPO) && isfinite(h->tempo)) atomic_store_explicit(&x->tempo, tick_of(h->tempo), memory_order_relaxed);
      *tr = *h;
   } else {
      if (was && x->run == 1) x->run = 2;   /* the host stopped: the unit waits where it is */
      memset(tr, 0, sizeof *tr);
      if (plays && sync && (h->flags & CLAP_TRANSPORT_HAS_TEMPO) && isfinite(h->tempo)) atomic_store_explicit(&x->tempo, tick_of(h->tempo), memory_order_relaxed);   /* its clock alone: its tempo */
      tr->tempo = atomic_load_explicit(&x->tempo, memory_order_relaxed) / 24.0;
      tr->flags = CLAP_TRANSPORT_HAS_TEMPO | (x->run ? CLAP_TRANSPORT_IS_PLAYING | CLAP_TRANSPORT_HAS_BEATS_TIMELINE : 0);
      tr->song_pos_beats = (clap_beattime)llround(x->pos / 24.0 * CLAP_BEATTIME_FACTOR);
      if (h) { tr->tsig_num = h->tsig_num; tr->tsig_denom = h->tsig_denom; tr->flags |= h->flags & CLAP_TRANSPORT_HAS_TIME_SIGNATURE; }
   }
   atomic_store_explicit(&x->run_pub, x->run, memory_order_relaxed);
   atomic_store_explicit(&x->ext_pub, x->follow, memory_order_relaxed);
   atomic_store_explicit(&x->clock_pub, x->pos, memory_order_relaxed);
}
/* Called by su_process once it has the block's tempo: where the six sequencers are and how fast they move. Paused,
 * they stand where they are, playing nothing new and ending nothing. */
static void mx_clock(Super *u, uint32_t frames, bool *playing, double *beat, double *per_frame) {
   Extra *x = u->extra;
   if (!x || x->follow) return;
   *playing = x->run != 0;
   *beat = x->pos / 24.0;
   if (x->run == 2) *per_frame = 0;
   else if (x->run == 1) x->pos += frames * *per_frame * 24.0;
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

/* ---- state: "MXTR", a version, the size of the front end's part, that part; then Super's state --------------------- */

enum { MX_STATE = 1, MX_HEAD = 16, MX_PART = MX_HEAD + 8 * MX_SLOT };
static bool mx_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   const Extra *x = mx_of(p);
   const bool preset = context == CLAP_STATE_CONTEXT_FOR_PRESET;
   const int tempo = atomic_load(&x->tempo);
   uint8_t *b = calloc(1, 8 + MX_PART);
   if (!b) return false;
   memcpy(b, "MXTR", 4);
   b[4] = MX_STATE;
   b[5] = (uint8_t)(MX_PART >> 16); b[6] = (uint8_t)(MX_PART >> 8); b[7] = (uint8_t)MX_PART;   /* the part's size, big-endian over three bytes */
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
   memcpy(d + MX_HEAD, x->glob, 8 * MX_SLOT);
   const bool ok = put(st, b, 8 + MX_PART) && su_save_for(p, st, context);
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
   if (d[0] > 127 || word < 720 || word > 7200 || d[5] >= SU_TRACKS || d[6] > 6 || d[7] > 1 || d[8] < 1 || d[8] > 9 || d[9] > 3 || d[10] > 1 || d[11] > 7 || d[12] > 0x3f
       || !su_load_for(p, st, context)) { free(d); return false; }
   atomic_store(&x->master, d[0]);
#ifndef MT_CHECK
   const uint32_t w = (uint32_t)d[1] << 8 | d[2];
   if (w && !x->gui && context != CLAP_STATE_CONTEXT_FOR_PRESET) mx_fit(w, &x->gui_w, &x->gui_h);   /* an open editor keeps its size */
#endif
   atomic_store(&x->tempo, word);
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
   mx_win_shut(x);
   gr_let_go(x);
   xr_live(x, false);
   x->rec = 0;
   x->spage = 0;
   free(d);
   return true;
}
static bool mx_save(const clap_plugin_t *p, const clap_ostream_t *st) { return mx_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool mx_load(const clap_plugin_t *p, const clap_istream_t *st) { return mx_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t mx_state = {mx_save, mx_load};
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
      else if (a >= 0x716ae4 && a < 0x716ae4 + UI_PATTERNS * MX_PATTERN_SIZE) {
         const int k = (int)((a - 0x716ae4) / MX_PATTERN_SIZE);
         if (have != k) { su_pat_image(u, k, image); have = k; }
         out[i] = image[(a - 0x716ae4) % MX_PATTERN_SIZE];
      }
   }
}
static const mx_panel_ext_t mx_panel_ext = {mx_ui_button, mx_ui_turn, mx_ui_panel, mx_ui_held, mx_ui_turns, mx_memory};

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
   atomic_init(&x->tempo, 2893);   /* as the unit's EMPTY RESET leaves it: 120.5 */
   memset(x->auto_to, -1, sizeof x->auto_to);
   for (int i = 0; i < 8; ++i) gl_default(x->glob[i]);
   x->octave = 5;
   x->trigsel = 3;
   atomic_init(&x->trigsel_pub, 3);
   x->live_step = x->erase_from = x->cc_last = x->cc_pattern = -1;
   memset(x->live_key, -1, sizeof x->live_key);
   x->note_oct = 4;
   x->held_step = x->arp_held = -1;
   memset(x->trig_key, -1, sizeof x->trig_key);
   memset(x->key_step, -1, sizeof x->key_step);
   /* The unit after its EMPTY RESET: a new kit (six GND SIN tracks at level 90), and in every pattern the swing track
      a cleared pattern has, every second step of the first 32 (0x22d0b8). */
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
