/* mono_extra_ui.h - Mono Extra: the unit's interface. What its keys and knobs do and what its LCD and LEDs show, on
 * the main thread. Part of mono_extra_unit.h. Addresses in comments are the main OS's (lab notes), where a routine
 * was read or run there.
 * SPDX-License-Identifier: GPL-3.0-only */

/* ---- the engine, from the main thread --------------------------------------------------------------------------- */

static Super *mx_su(const Extra *x) { return x->p->plugin_data; }
static Plugin *mx_tr(const Extra *x, int t) { return mx_su(x)->track[t]; }
static double mx_get(const Extra *x, int t, int id) { return value(mx_tr(x, t), id); }
static void mx_put(Extra *x, int t, int id, double v) {
   const clap_plugin_t *p = &mx_tr(x, t)->plugin;
   if (x->touching) {   /* a held knob's first move of a parameter opens its gesture; the release closes it (mx_ui_touch) */
      const uint16_t what = (uint16_t)(256 * t + id);
      int i = 0;
      while (i < x->touch_n && x->touch_id[i] != what) ++i;
      if (i == x->touch_n && i < (int)(sizeof x->touch_id / sizeof *x->touch_id)) { x->touch_id[x->touch_n++] = what; mt_ui_begin(p, id); }
   }
   mt_ui_set(p, id, v);
}
static int mx_own(const Extra *x, int k) { return (int)lrint(su_value(mx_su(x), k)); }
static void mx_told(Super *u) {   /* a parameter of SUPER's own moved here: the host reads the values again */
   atomic_store(&u->stale, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
}
static void mx_set(Extra *x, int k, double v) { Super *u = mx_su(x); su_set(u, k, v); mx_told(u); }
/* Something for the audio thread to do: a note of the TRIG keys, the transport's keys. Lost if sixty-four wait. */
static void mx_ask(Extra *x, int what, int a, int b, int c) {
   const uint32_t head = atomic_load_explicit(&x->q_head, memory_order_relaxed);
   if (head - atomic_load_explicit(&x->q_tail, memory_order_acquire) >= MX_QUEUE) return;
   atomic_store_explicit(&x->q[head % MX_QUEUE], (uint32_t)what << 24 | (uint32_t)a << 16 | (uint32_t)b << 8 | (uint32_t)c, memory_order_relaxed);
   atomic_store_explicit(&x->q_head, head + 1, memory_order_release);
}

/* A parameter's MIDI controller (the manual's appendix B): the level 7; SYN and AMP 48-63, FILT and EFX 72-87, LFO1
 * 88-95, LFO2 and LFO3 104-119. And back: -1 none (10 is AMP's PAN too). */
static int mx_cc_of(int id) { return id == P_LEVEL ? 7 : id < 16 ? 48 + id : id < 32 ? 56 + id : id < 40 ? 56 + id : 64 + id; }
static int mx_cc_id(int cc) {
   return cc == 7 ? P_LEVEL : cc == 10 ? P_AMP + 6 : cc >= 48 && cc < 64 ? cc - 48 : cc >= 72 && cc < 96 ? cc - 56 : cc >= 104 && cc < 120 ? cc - 64 : -1;
}
/* A knob turned on the panel goes out as its controller on the track's channel, with the value as the unit has it. */
static void mx_cc_out(Extra *x, int t, int id) {
   const int v = (int)lrint(mx_get(x, t, id)), n = id >= P_LFO && id < P_LEVEL ? lfo_size[(id - P_LFO) % 8] : 0;
   /* an LFO's list goes out as the knob's place, the middle of its entry, which is what the unit's kit holds and sends */
   if (t < atomic_load(&x->span)) mx_ask(x, MXQ_MIDI, 0xb0 | ((atomic_load(&x->base) + t) & 15), mx_cc_of(id), n ? 128 * v / n + 64 / n : v);
}
static int mx_param(int page, int k) { return page < 4 ? 8 * page + k : P_LFO + 8 * (page - 4) + k; }   /* a data page's knob */
static int mx_pattern_now(const Extra *x) { return atomic_load_explicit(&mx_tr(x, 0)->ui.cur, memory_order_relaxed); }
static int mx_pattern_next(const Extra *x) { return atomic_load_explicit(&mx_tr(x, 0)->ui.next, memory_order_relaxed); }
/* Pattern k is asked for: at once while stopped, at the playing one's end else (0x233cf8). Both dials in one move. */
static void mx_pattern(Extra *x, int k) {
   Super *u = mx_su(x);
   if (mx_own(x, SU_PAT_BANK) != k / 16 && mx_own(x, SU_PAT_NUMBER) != k % 16) atomic_store_explicit(&u->value[SU_PAT_NUMBER], to_bits(k % 16), memory_order_relaxed);
   mx_set(x, mx_own(x, SU_PAT_BANK) != k / 16 ? SU_PAT_BANK : SU_PAT_NUMBER, mx_own(x, SU_PAT_BANK) != k / 16 ? k / 16 : k % 16);
   if (!x->song) mx_ask(x, MXQ_FREE, 0, 0, 0);   /* what a song left on the tracks goes (0x23468c) */
}
static void mx_focus(Extra *x, int t) {   /* the track in focus is the one the auto channel plays (0x224800) */
   Super *u = mx_su(x);
   x->track = t;
   atomic_store_explicit(&u->value[SU_EDIT], to_bits(t), memory_order_relaxed);
   u->shown = t;
   mx_told(u);
}

/* ---- the tempo: a word of BPM x 24, shown with one decimal (0x22dff6, 0x22e076) ------------------------------------- */

static int mx_tempo_word(int bpm, int tenth) {
   if (bpm * 10 + tenth < 300) return 720;
   if (bpm + (tenth + 9) / 10 >= 301) return 7200;
   return (tenth * 23 + 4) / 9 + bpm * 24;
}
static void mx_tempo_shown(int word, int *bpm, int *tenth) { *bpm = word / 24; *tenth = ((word - 24 * *bpm) * 9 + 11) / 23; }
static void mx_tempo(Extra *x, int word) { atomic_store(&x->tempo, word < 720 ? 720 : word > 7200 ? 7200 : word); }

/* ---- windows ------------------------------------------------------------------------------------------------------- */

enum { W_NONE, W_OCTAVE, W_TEMPO, W_MSG, W_SUPER, W_ARP, W_TRANSPOSE, W_SWING, W_SLIDE, W_EDIT,
       W_KIT, W_KIT_LOAD, W_KIT_SAVE, W_KIT_NAME, W_MULTI, W_ASSIGN, W_TRIG, W_MUTE, W_SCALE, W_MENV, W_GLOBAL, W_GMENU, W_GLEAF,
       W_SONG, W_SONG_LOAD, W_SONG_SAVE, W_SONG_NAME, W_SONG_EDIT, W_SONG_XTRA, W_SONG_TRN, W_SONG_SURE, W_COUNT };
typedef struct {
   void (*draw)(Extra *x, uint8_t *lcd);
   bool (*button)(Extra *x, int b, bool down);   /* true: the key was the window's */
   bool (*turn)(Extra *x, int knob, int clicks);
} XWin;
static const XWin mx_win[W_COUNT];
static int mx_top(const Extra *x) { return x->nwin ? x->win[x->nwin - 1] : W_NONE; }
static void mx_win_open(Extra *x, int w) { if (x->nwin < MX_WINDOWS && mx_top(x) != w && mx_win[w].draw) x->win[x->nwin++] = w; }
static void mx_win_close(Extra *x) { if (x->nwin) --x->nwin; }
static void mx_win_shut(Extra *x) { x->nwin = 0; }
static void mx_win_shut_one(Extra *x, int w) {
   for (int i = 0; i < x->nwin; ++i) if (x->win[i] == w) { memmove(x->win + i, x->win + i + 1, (size_t)(x->nwin - i - 1) * sizeof *x->win); --x->nwin; return; }
}

/* TRIG OCTAVE: shown for a moment when UP or DOWN moved it. */
static void octave_draw(Extra *x, uint8_t *l) {
   char s[4];
   static const int help[1] = {XI_ARROWS};
   xd_window(l, 30, 10, 66, 40);
   xd_mid(l, 126, 16, "TRIG OCTAVE", XF_FONT_WIDE, 1);
   snprintf(s, sizeof s, "%d", x->octave);
   xd_mid(l, 126, 26, s, XF_FONT_HUGE, 1);
   xd_helps(l, 126, 41, help, 1);
}
static void octave_move(Extra *x, int by) {
   x->octave = (int)clamp(x->octave + by, 1, 9);
   if (mx_top(x) != W_OCTAVE) mx_win_open(x, W_OCTAVE);
   x->popup_until = x->now + 1.0;
}
static bool octave_button(Extra *x, int b, bool down) {
   if (b == XB_NO && down) { mx_win_close(x); return true; }
   return false;   /* every other key is the screen's below, UP and DOWN among them */
}

/* TEMPO: LEVEL turns whole BPM, UP and DOWN tenths (0x22452c, 0x224416). */
static void tempo_draw(Extra *x, uint8_t *l) {
   char s[8];
   int bpm, tenth;
   static const int help[3] = {XI_LEVEL, XI_ARROWS, XI_FUNCTION};
   mx_tempo_shown(x->tempo_wait ? x->tempo_wait : atomic_load(&x->tempo), &bpm, &tenth);
   xd_window(l, 30, 10, 66, 40);
   xd_mid(l, 126, 16, "TEMPO", XF_FONT_WIDE, 1);
   snprintf(s, sizeof s, "%d.%d", bpm, tenth);
   xd_mid(l, 126, 26, s, XF_FONT_HUGE, 1);
   xd_helps(l, 126, 41, help, 3);
}
/* With FUNCTION held the change waits for the key to be let go (the manual; the OS's rule was not read). */
static void tempo_step(Extra *x, int dbpm, int dtenth) {
   int bpm, tenth;
   mx_tempo_shown(x->tempo_wait ? x->tempo_wait : atomic_load(&x->tempo), &bpm, &tenth);
   tenth += dtenth;
   bpm += dbpm + (tenth >= 10) - (tenth < 0);
   tenth = (tenth + 10) % 10;
   const int word = mx_tempo_word(bpm, tenth);
   if (x->down[XB_FUNCTION]) x->tempo_wait = word < 720 ? 720 : word > 7200 ? 7200 : word; else mx_tempo(x, word);
}
static bool tempo_button(Extra *x, int b, bool down) {
   if (!down) return b == XB_UP || b == XB_DOWN;
   if (b == XB_UP) { tempo_step(x, 0, 1); return true; }
   if (b == XB_DOWN) { tempo_step(x, 0, -1); return true; }
   if (b == XB_NO || (b == XB_TEMPO && !x->down[XB_FUNCTION])) { mx_win_close(x); return true; }
   return false;
}
static bool tempo_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   tempo_step(x, clicks, 0);
   return true;
}
/* Tap tempo (0x231b36): from the third tap on, the tempo is the mean of the intervals tapped, up to fifteen of them. */
static void tempo_tap(Extra *x) {
   if (x->taps && x->now - x->tap_at > 2.0) x->taps = 0;   /* a tap long after the last begins anew */
   if (x->taps) {
      x->tap[(x->taps - 1) % 15] = x->now - x->tap_at;
      const int n = x->taps < 15 ? x->taps : 15;
      double sum = 0;
      for (int i = 0; i < n; ++i) sum += x->tap[i];
      if (x->taps >= 2 && sum > 0) mx_tempo(x, (int)lround(n * 24.0 * 60.0 / sum));
   }
   x->tap_at = x->now;
   ++x->taps;
}

/* A message for a moment (0x2014d2), over whatever is open. */
static void msg_draw(Extra *x, uint8_t *l) {   /* the text's width and twenty, eighty at least; eighteen high */
   const int t = xf_width(x->msg, XF_FONT_WIDE), w = (t < 80 ? 80 : t) + 20;
   xd_window(l, (XLCD_W - w) / 2, 23, w, 16);
   xd_mid(l, XLCD_W, 29, x->msg, XF_FONT_WIDE, 1);
}
static void mx_message(Extra *x, const char *text) {
   snprintf(x->msg, sizeof x->msg, "%s", text);
   x->msg_until = x->now + 0.93;   /* forty of the OS's ticks of 1024 samples (measured on the unit) */
}

#include "mono_extra_grid.h"
#include "mono_extra_rec.h"
#include "mono_extra_kitwin.h"
#include "mono_extra_kit.h"
#include "mono_extra_fn.h"
#include "mono_extra_global.h"
#include "mono_extra_song.h"
#include "mono_extra_copy.h"

static const XWin mx_win[W_COUNT] = {
   [W_OCTAVE] = {octave_draw, octave_button, NULL},
   [W_TEMPO] = {tempo_draw, tempo_button, tempo_turn},
   [W_MSG] = {msg_draw, NULL, NULL},
   [W_SUPER] = {super_draw, super_button, NULL},
   [W_KIT] = {kit_draw, kit_button, NULL},
   [W_KIT_LOAD] = {kits_draw, kits_button, kits_turn},
   [W_KIT_SAVE] = {kits_draw, kits_button, kits_turn},
   [W_KIT_NAME] = {name_draw, name_button, name_turn},
   [W_MULTI] = {multi_draw, multi_button, NULL},
   [W_EDIT] = {edit_draw, edit_button, NULL},
   [W_ASSIGN] = {assign_draw, assign_button, assign_turn},
   [W_TRIG] = {trig_draw, trig_button, NULL},
   [W_ARP] = {arp_draw, arp_button, arp_turn},
   [W_TRANSPOSE] = {transpose_draw, transpose_button, transpose_turn},
   [W_SWING] = {swing_draw, mask_button, swing_turn},
   [W_SLIDE] = {slide_draw, mask_button, NULL},
   [W_MUTE] = {mute_draw, mute_button, mute_turn},
   [W_SCALE] = {scale_draw, scale_button, scale_turn},
   [W_MENV] = {menv_draw, menv_button, menv_turn},
   [W_GLOBAL] = {global_draw, global_button, NULL},
   [W_GMENU] = {gmenu_draw, gmenu_button, NULL},
   [W_GLEAF] = {gleaf_draw, gleaf_button, gleaf_turn},
   [W_SONG] = {song_draw, song_button, NULL},
   [W_SONG_LOAD] = {songs_draw, songs_button, songs_turn},
   [W_SONG_SAVE] = {songs_draw, songs_button, songs_turn},
   [W_SONG_NAME] = {name_draw, name_button, name_turn},
   [W_SONG_EDIT] = {sedit_draw, sedit_button, sedit_turn},
   [W_SONG_XTRA] = {xtra_draw, xtra_button, xtra_turn},
   [W_SONG_TRN] = {strn_draw, strn_button, strn_turn},
   [W_SONG_SURE] = {sure_draw, sure_button, NULL},
};
/* One of the FUNCTION windows in place of whatever is open. */
static void fn_open(Extra *x, int w) {
   mx_win_shut(x);
   memset(x->acc, 0, sizeof x->acc);
   x->col = 0;
   x->arp_held = -1;
   x->mute_small = false;
   mx_win_open(x, w);
}

/* ---- the keys on the main screen ------------------------------------------------------------------------------------ */

/* MIDI SEQ mode's part of it (mono_extra_mseq.h) */
static void ms_turn(Extra *x, int k, int clicks);
static void ms_draw_cell(Extra *x, uint8_t *l, int k);
static void ms_cell(Extra *x, int k, XGCell *c, int v);
static void ms_trig_play(Extra *x, int i, bool down);
static void ms_mode(Extra *x, bool on);
static int ms_ch(const Extra *x, int m);
static uint8_t *ms_byte(Extra *x, int m, int i);

/* A TRIG key as a key of the keyboard: sixteen semitones up from the TRIG OCTAVE's C, velocity 80, with FUNCTION 127,
 * on the track in focus (0x21c448). */
static void mx_trig_play(Extra *x, int i, bool down) {
   if (down) {
      x->trig_key[i] = (int8_t)clamp(12 * x->octave + i, 0, 127);
      x->trig_track[i] = (int8_t)x->track;
      mx_ask(x, MXQ_NOTE, x->track, x->trig_key[i], x->down[XB_FUNCTION] ? 127 : 80);
   } else if (x->trig_key[i] >= 0) {
      mx_ask(x, MXQ_NOTE, x->trig_track[i], x->trig_key[i], 0);
      x->trig_key[i] = -1;
   }
}
static void mx_main_button(Extra *x, int b, bool down) {
   const bool fn = x->down[XB_FUNCTION];
   if (b >= XB_TRIG1 && b <= XB_TRIG16) {
      const int i = b - XB_TRIG1;
      int bank = -1;
      for (int k = 3; k >= 0; --k) if (x->down[XB_BANK_A + k]) bank = k;
      if (down && bank >= 0) {   /* a BANK key held: the pattern; with that TRIG key still down, more of them make a chain (0x21b93a) */
         const int k = 16 * (4 * x->group + bank) + i;
         if (x->first_trig >= 0 && !x->song) mx_ask(x, MXQ_CHAIN, k, 0, 0);
         else { mx_pattern(x, k); mx_ask(x, MXQ_UNCHAIN, 0, 0, 0); x->first_trig = i; }
      }
      else if ((x->rec & XR_GRID) || (!down && x->key_step[i] >= 0)) gr_trig(x, i, down);
      else if ((x->rec & XR_STEP) && !(down && fn) && !(!down && x->trig_key[i] >= 0)) st_trig(x, i, down);
      else if (x->midi) ms_trig_play(x, i, down);
      else mx_trig_play(x, i, down);
      return;
   }
   if ((b == XB_REC || b == XB_PLAY || b == XB_STOP) && cc_key(x, b, down)) return;   /* COPY, CLEAR, PASTE */
   if (gr_button(x, b, down) || st_button(x, b, down) || song_main_button(x, b, down)) return;
   if (b == XB_SCALE) {   /* alone, its release turns the track page the TRIG keys edit (0x21f31c) */
      if (down && fn) { fn_open(x, W_SCALE); return; }
      if (down) x->scale_alone = !fn;
      else if (x->scale_alone && (x->rec & (XR_GRID | XR_STEP))) x->spage = x->spage + 1 > (pat_length(gr_pat(x)) - 1) / 16 ? 0 : x->spage + 1;
      return;
   }
   if ((b == XB_LEFT || b == XB_RIGHT) && fn && (x->rec & XR_GRID)) { if (down) gr_rotate(x, b == XB_RIGHT ? 1 : -1); return; }
   if (b == XB_LEFT || b == XB_RIGHT) {   /* the tempo a hundredth slower or faster while held */
      /* 1% at once, and held on 2% more each half second to 10%, the first after 0.36 s (0x2016f0: its count from 6 and
         then from 0 to 22, a tick 1/44 s: measured on the unit) */
      if (down && !x->nudge_from) { x->nudge_from = atomic_load(&x->tempo); x->nudge_at = x->now + 16 / 44.0; x->nudge_by = b == XB_LEFT ? -10 : 10; mx_tempo(x, x->nudge_from * (1000 + x->nudge_by) / 1000); }
      else if (!down && x->nudge_from && !x->down[XB_LEFT] && !x->down[XB_RIGHT]) { mx_tempo(x, x->nudge_from); x->nudge_from = 0; }
      return;
   }
   if (!down) return;
   if (b >= XB_TRACK1 && b <= XB_TRACK6) {
      const int t = b - XB_TRACK1;
      if (x->midi) { if (fn) x->midi_mute ^= (uint8_t)(1u << t); else x->track = t; }
      else if (fn) mx_set(x, SU_MUTE + t, !mx_own(x, SU_MUTE + t)); else mx_focus(x, t);
   }
   else if (b >= XB_PAGE_SYN && b <= XB_PAGE_LFO3) x->page = x->midi && b < XB_PAGE_SYN + 4 ? MS_PAGE : b - XB_PAGE_SYN;   /* MIDI SEQ mode: the four upper pages are the MIDI page */
   else if (b == XB_PAGE_NEXT || b == XB_PAGE_PREV) {
      if (x->down[XB_PAGE_NEXT] && x->down[XB_PAGE_PREV]) { x->page = x->page_was; fn_open(x, W_MENV); }   /* both: MULTI ENV, the page as it was */
      else if (x->midi) { x->page_was = x->page; x->page = 4 + (x->page - 4 + (b == XB_PAGE_NEXT ? 1 : 3)) % 4; }   /* MIDI, LFO1, LFO2, LFO3 */
      else { x->page_was = x->page; x->page = b == XB_PAGE_NEXT ? (fn ? 6 : (x->page + 1) % 7) : fn ? 0 : (x->page + 6) % 7; }
   }
   else if (b == XB_BANKGROUP) { if (fn) fn_open(x, W_MUTE); else x->group ^= 1; }
   else if (b >= XB_BANK_A && b <= XB_BANK_D && fn) fn_open(x, W_ARP + b - XB_BANK_A);
   else if (b == XB_UP) octave_move(x, 1);
   else if (b == XB_DOWN) octave_move(x, -1);
   else if (b == XB_TEMPO) { if (fn) tempo_tap(x); else mx_win_open(x, W_TEMPO); }
   else if (b == XB_KIT) { mx_win_shut(x); if (fn) { x->g_at = x->slot; mx_win_open(x, W_GLOBAL); } else mx_win_open(x, W_KIT); }   /* the menu opens where it was left (seen on the unit) */
   else if ((b == XB_PLAY || b == XB_STOP || b == XB_REC) && !fn && !x->down[XB_SCALE]) xr_key(x, b);
   else if (b == XB_TRIGSEL) { if (fn) ms_mode(x, !x->midi); else { x->trigsel = (x->trigsel + 1) & 3; atomic_store(&x->trigsel_pub, x->trigsel); } }
   else if (b == XB_PATTERN) { if (fn) mx_set(x, SU_POLY, !mx_own(x, SU_POLY)); else song_mode(x, !x->song); }
}
static void main_took(Extra *x, int k, int t, int id, int was);
static void mx_main_turn(Extra *x, int knob, int clicks) {
   const int t = x->track;
   if (knob == XN_LEVEL) {
      const int was = (int)lrint(mx_get(x, t, P_LEVEL));
      mx_put(x, t, P_LEVEL, clamp(was + clicks, 0, 127));
      mx_cc_out(x, t, P_LEVEL);   /* at every click, at the end too */
      return;
   }
   const int k = knob - XN_DATA_A;
   if (x->page == MS_PAGE) { ms_turn(x, k, clicks); return; }
   const int id = mx_param(x->page, k);
   const int at = x->held_step >= 0 ? x->held_step : (x->rec & XR_STEP) && (x->st_keys || x->st_trigs) ? x->cursor : -1;
   if (at >= 0) { gr_turn(x, k, clicks, at); return; }   /* a held trig, or the step being entered: its lock */
   if (hidden(mx_tr(x, t)->machine, id)) return;
   const int was = (int)lrint(mx_get(x, t, id)), to = mx_turned(x, k, t, id, was, clicks, false);
   if (to != mx_get(x, t, id)) mx_put(x, t, id, to);   /* a click short of a list's next entry tells the host nothing */
   else mx_cc_out(x, t, id);   /* but the unit sends the knob's controller at every click, moved or not (a list's clicks, a knob at its end) */
   main_took(x, k, t, id, was);
}
/* A double click on a knob in the editor, the plug-in's own: the default of what it turns on the main screen (MASTER VOLUME,
   LEVEL, a DATA ENTRY knob's parameter). Nothing in a window, on the MIDI page, or while a trig is held or a step entered
   (the first click took the lock off there). */
void mx_ui_knob_reset(const clap_plugin_t *p, int knob) {
   Extra *x = mx_of(p);
   if (knob == XN_MASTER) { atomic_store(&x->master, 127); return; }
   if (mx_top(x)) return;
   const int t = x->track, m = mx_tr(x, t)->machine, k = knob - XN_DATA_A;
   if (knob == XN_LEVEL) {
      const int was = (int)lrint(mx_get(x, t, P_LEVEL));
      mx_put(x, t, P_LEVEL, def_of(m, P_LEVEL));
      if ((int)lrint(mx_get(x, t, P_LEVEL)) != was) mx_cc_out(x, t, P_LEVEL);
      return;
   }
   if (k < 0 || k > 7 || x->page == MS_PAGE) return;
   const int id = mx_param(x->page, k), at = x->held_step >= 0 ? x->held_step : (x->rec & XR_STEP) && (x->st_keys || x->st_trigs) ? x->cursor : -1;
   if (at >= 0 || hidden(m, id)) return;
   const int was = (int)lrint(mx_get(x, t, id));
   if (def_of(m, id) != mx_get(x, t, id)) mx_put(x, t, id, def_of(m, id));
   x->knob_acc[k] = 0;
   main_took(x, k, t, id, was);
}
/* What follows a DATA ENTRY knob's change of a parameter on the main screen. */
static void main_took(Extra *x, int k, int t, int id, int was) {
   if (mx_lfo_list(id))   /* the kit has the knob's place, as the unit writes it: its entry's middle, from the first click */
      mx_su(x)->kit_now[XK_PAGES + XK_PER * t + id] = (uint8_t)mx_list_mid((int)lrint(mx_get(x, t, id)), mx_lfo_list(id));
   if ((int)lrint(mx_get(x, t, id)) != was) mx_cc_out(x, t, id);
   if ((x->rec & XR_LIVE) && atomic_load(&x->run_pub) == 1 && id < MT_LOCKS) mt_ui_rec_turn(&mx_tr(x, t)->plugin, id, mx_get(x, t, id));   /* and a lock on the step passed (0x23136e) */
   x->shown_until[k] = x->now + 3.0;
}

void mx_ui_button(const clap_plugin_t *p, int b, bool down) {
   Extra *x = mx_of(p);
   if (b < 0 || b >= XB_COUNT || x->down[b] == down) return;
   x->down[b] = down;
   /* the keys that end an UNDO's chance (the OS's table 0x250517): TRIG, SCALE, TRIG SELECT, TRACK, PATTERN/SONG, YES, NO, the arrows, REC */
   if (down && (b <= XB_TRIG16 || b == XB_SCALE || b == XB_TRIGSEL || b == XB_PATTERN || (b >= XB_YES && b <= XB_DOWN) || b == XB_REC)) ++x->cc_count;
   if (!down && b - XB_TRIG1 == x->first_trig) x->first_trig = -1;
   /* what clears the DATA ENTRY knobs' clicks toward a list's next entry (seen on the unit; a trig, FUNCTION, REC, STOP,
      YES, NO, the arrows, BANK GROUP and the KIT menu keep them) */
   if (down && ((b >= XB_TRACK1 && b <= XB_TRACK6) || b == XB_PAGE_PREV || b == XB_PAGE_NEXT || (b >= XB_PAGE_SYN && b <= XB_PAGE_LFO3) || b == XB_TEMPO
                || (b >= XB_TRIG1 && b <= XB_TRIG16 && (x->rec & (XR_GRID | XR_STEP))))) mx_knobs_fresh(x);
   if (!down && b == XB_FUNCTION && x->tempo_wait) { mx_tempo(x, x->tempo_wait); x->tempo_wait = 0; }   /* a tempo that waited for FUNCTION to go */
   const int w = mx_top(x);
   if (!(w && mx_win[w].button && mx_win[w].button(x, b, down))) mx_main_button(x, b, down);
   atomic_store(&x->grid_takes, (x->rec & XR_GRID) && x->held_step >= 0 ? (x->midi ? 8 : 0) + x->track + 1 : 0);
}
/* How many values a knob has where it is turned now, and how many of its clicks one of them takes. The editor's (0.20.1, the
   user's): the unit's encoder goes a list's entry every four clicks, or one click in ASSIGN, which under a mouse is over in
   a few points, so the editor turns a short range slower. 0: not known, or nothing there to turn. */
int mx_ui_knob_values(const clap_plugin_t *p, int knob, int *clicks) {
   Extra *x = mx_of(p);
   const int k = knob - XN_DATA_A, t = x->track;
   const bool level = knob == XN_LEVEL;
   *clicks = 1;
   if (knob == XN_MASTER) return 128;
   if (knob < 0 || knob > XN_DATA_H) return 0;
   switch (mx_top(x)) {   /* a window that takes the knob; one that does not leaves it to the main screen (break) */
   case W_TEMPO: case W_SONG_EDIT: case W_SONG_XTRA: case W_SONG_TRN: if (level) return 0; break;
   case W_KIT_LOAD: case W_KIT_SAVE: if (level) return SU_KITS; break;
   case W_SONG_LOAD: case W_SONG_SAVE: if (level) return SG_SLOTS; break;
   case W_KIT_NAME: case W_SONG_NAME: if (level) return (int)strlen(name_set); break;
   case W_ASSIGN: {   /* PAGE, DEST and ADD a click a value; the switches as a list of two (assign_turn) */
      if (level) break;
      const XAssign *a = as_tab_now(x, NULL);
      if (k % 4 == 3) { *clicks = 4; return a->src == 5 || (k == 3 && (a->src == 0 || a->src == 2)) ? 2 : 0; }
      const int i = 3 * (k / 4) + k % 4;
      if (a->src < 4) return (int)su_hi(SU_JOY + SU_JOY_PER * t + 6 * a->src + i) + 1;
      return (int)(hi_of(P_ASSIGN + 6 * (a->src - 4) + i) - lo_of(P_ASSIGN + 6 * (a->src - 4) + i)) + 1;
   }
   case W_ARP: {   /* four clicks a step in FUNCTION's windows (fn_steps) */
      static const int8_t field[9] = {A_LEN, A_SPD, A_MODE, A_PLAY, A_RNGE, -1, -1, -1, A_OJMP};   /* arp_turn's */
      *clicks = 4;
      return field[knob] >= 0 ? (int)su_hi(SU_ARP + SU_ARP_PER * t + field[knob]) + 1 : 0;
   }
   case W_TRANSPOSE: if (k == 0 || k == 1) { *clicks = 4; return k ? (int)su_hi(SU_TR) + 1 : 97; } break;
   case W_SWING: if (level) { *clicks = 4; return (int)su_hi(SU_SWING) + 1; } break;
   case W_SCALE: if (level) { *clicks = 4; return 63; } break;
   case W_MENV: if (!level) return k < 4 || k == 7 ? 128 : 0; break;
   case W_GLEAF:
      if (!level || (x->leaf != GL_MAP && x->leaf != GL_MIDI && x->leaf != GL_MECH)) break;
      if (x->leaf == GL_MECH) return 127;
      *clicks = 4;
      return x->leaf == GL_MIDI ? (x->col == 0 ? 16 : 129) : 0;
   default: break;
   }
   if (level || x->page == MS_PAGE) return 128;
   const int id = mx_param(x->page, k), list = id < P_AMP ? mx_list_n[mx_tr(x, t)->machine][id] : mx_lfo_list(id);
   if (list) { *clicks = 4; return list; }
   return (int)(hi_of(id) - lo_of(id)) + 1;
}
void mx_ui_turn(const clap_plugin_t *p, int knob, int clicks) {
   Extra *x = mx_of(p);
   if (knob < 0 || knob > XN_MASTER || !clicks) return;
   x->turns[knob] += clicks;
   if (knob == XN_MASTER) { atomic_store(&x->master, (int)clamp(atomic_load(&x->master) + clicks, 0, 127)); return; }
   const int w = mx_top(x);
   if (w && mx_win[w].turn && mx_win[w].turn(x, knob, clicks)) return;
   mx_main_turn(x, knob, clicks);
}
/* A click on a DATA ENTRY knob in the editor: the unit's knob pressed and let go with no turn between (0x21058a, 0x21074a),
   with a trig held or a step being entered. A knob with no lock on that step is locked at the kit's value; one with a lock
   loses it, and a step entered that was only there for its locks (a trigless trig) goes with its last one. A held trig
   stays, as after a turn. */
void mx_ui_knob_click(const clap_plugin_t *p, int knob) {
   Extra *x = mx_of(p);
   const int k = knob - XN_DATA_A, midi = x->page == MS_PAGE;
   if (k < 0 || k > 7 || mx_top(x)) return;
   const bool entered = x->held_step < 0;
   const int at = !entered ? x->held_step : !midi && (x->rec & XR_STEP) && (x->st_keys || x->st_trigs) ? x->cursor : -1;
   const int id = midi ? k : mx_param(x->page, k);
   if (at < 0) return;
   MtPattern *q = gr_pat(x);
   const bool locked = atomic_load_explicit(&q->lock[at][id], memory_order_relaxed) >= 0;
   if (locked) {
      atomic_store_explicit(&q->lock[at][id], -1, memory_order_relaxed);
      if (entered && (pat_bits(q, at) & GR_ANY) == GR_NONE) {
         bool left = false;
         for (int i = 0; i < 56 && !left; ++i) left = atomic_load_explicit(&q->lock[at][i], memory_order_relaxed) >= 0;   /* the seven pages */
         if (!left) gr_remove(q, at, GR_NONE);
      }
   }
   else if (midi) atomic_store_explicit(&q->lock[at][id], (int8_t)(*ms_byte(x, x->track, k) & 127), memory_order_relaxed);
   else {
      if (!gr_lock(x, id, at, (int)lrint(value(mx_tr(x, x->track), id)))) { mx_message(x, "OUT OF LOCK MEMORY"); return; }
      if (!(pat_bits(q, at) & GR_ANY)) gr_add(q, at, GR_NONE);
   }
   x->knob_acc[k] = 0;
   x->drop = 0;
   if (!x->kb_open) gr_show(x);
   x->shown_until[k] = x->now + 3.0;
   gr_changed(x, locked ? "Clear Lock" : "Lock");
}
/* ---- the pin: an LFO's PAGE and DEST by hand (mono_extra_panel.h) ---------------------------------------------------------- */

static int mx_pin_step(const Extra *x) {   /* the step a knob's turn would lock now, as mx_main_turn has it; -1 none */
   return x->held_step >= 0 ? x->held_step : (x->rec & XR_STEP) && (x->st_keys || x->st_trigs) ? x->cursor : -1;
}
/* What the pin's LFO sounds as for now: PAGE and DEST there, or (page -1) as they were. The host is not told. What somebody
   else set meanwhile (a kit loaded, the host) is left alone. */
static void mx_pin_sound(Extra *x, int page, int dest) {
   Plugin *s = mx_tr(x, x->pin_track);
   const int id = P_LFO + 8 * x->pin;
   for (int k = 0; k < 2; ++k) {
      const int v = page < 0 ? x->pin_was[k] : k ? dest : page;
      if (x->pin_sounds && (int)lrint(value(s, id + k)) != x->pin_tried[k]) continue;
      if ((int)lrint(value(s, id + k)) != v) mt_ui_try(&s->plugin, id + k, v);
      x->pin_tried[k] = v;
   }
   x->pin_sounds = page >= 0;
}
static void mx_pin_gone(Extra *x) {   /* out of the hand with nothing put back */
   if (x->pin >= 0) mx_tr(x, x->pin_track)->ui.pin = -1;
   x->pin = -1;
   x->pin_sounds = false;
}
int mx_ui_pin(const clap_plugin_t *p) { return mx_of(p)->pin; }
int mx_ui_lock_step(const clap_plugin_t *p) { const Extra *x = mx_of(p); return mx_top(x) ? -1 : mx_pin_step(x); }
bool mx_ui_pin_take(const clap_plugin_t *p, int lfo) {
   Extra *x = mx_of(p);
   if (lfo < 0 || lfo > 2 || x->pin >= 0 || mx_top(x) || x->midi) return false;
   Plugin *s = mx_tr(x, x->track);
   x->pin = (int8_t)lfo;
   x->pin_track = (int8_t)x->track;
   x->pin_page = -1;
   x->pin_sounds = false;
   for (int k = 0; k < 2; ++k) x->pin_was[k] = s->ui.pin_kit[k] = (int)lrint(value(s, P_LFO + 8 * lfo + k));
   s->ui.pin_steps = 0;
   s->ui.pin = lfo;   /* a state saved meanwhile has PAGE and DEST as they were (state_save_for) */
   return true;
}
bool mx_ui_pin_over(const clap_plugin_t *p, int over) {
   Extra *x = mx_of(p);
   if (x->pin < 0) return false;
   int page = -1, dest = 0;
   if (x->track == x->pin_track && !mx_top(x) && !x->midi && x->page < 7) {
      const int m = mx_tr(x, x->track)->machine;
      if (over == XPIN_PTCH) { page = 0; dest = x->pin_was[0] ? (int)def_of(m, P_LFO + L_DEST) : x->pin_was[1]; }   /* the pitch: DEST is the range, kept if it was one */
      else if (over >= 0 && over < 8 && !hidden(m, mx_param(x->page, over))) { page = x->page + 1; dest = over; }   /* PAGE's list is PTCH, then the pages in the keys' order */
   }
   x->pin_page = (int8_t)page;
   x->pin_dest = (int8_t)dest;
   mx_pin_sound(x, mx_pin_step(x) >= 0 ? -1 : page, dest);   /* a step's locks are made when it is let go */
   return page >= 0;
}
void mx_ui_pin_end(const clap_plugin_t *p, bool keep, bool back) {
   Extra *x = mx_of(p);
   if (x->pin < 0) return;
   const int l = x->pin, t = x->pin_track, id = P_LFO + 8 * l, to[2] = {x->pin_page, x->pin_dest}, at = mx_pin_step(x);
   mx_pin_sound(x, -1, 0);   /* as it was: what is kept goes to the host as a knob's turn does */
   mx_pin_gone(x);
   if (!keep || to[0] < 0 || x->track != t || mx_top(x) || x->midi) return;
   if (at >= 0) {   /* a held trig, or the step being entered: its locks, as a knob's turn there (gr_turn) */
      MtPattern *q = gr_pat(x);
      if (!gr_lock(x, id + L_PAGE, at, to[0]) || !gr_lock(x, id + L_DEST, at, to[1])) { mx_message(x, "OUT OF LOCK MEMORY"); return; }
      if (!(pat_bits(q, at) & GR_ANY)) gr_add(q, at, GR_NONE);
      x->drop = 0;
      gr_changed(x, "Lock");
   } else
      for (int k = 0; k < 2; ++k) {
         const clap_plugin_t *tp = &mx_tr(x, t)->plugin;
         if ((int)lrint(mx_get(x, t, id + k)) == to[k]) continue;
         mt_ui_begin(tp, id + k);
         mt_ui_set(tp, id + k, to[k]);
         mt_ui_end(tp, id + k);
         mx_su(x)->kit_now[XK_PAGES + XK_PER * t + id + k] = (uint8_t)mx_list_mid(to[k], mx_lfo_list(id + k));   /* the knob's place, as main_took leaves it */
         mx_cc_out(x, t, id + k);
      }
   if (back) { x->page = 4 + l; mx_knobs_fresh(x); }
}
/* Use the very same step as a turn or a pin drop. Outside an edit the audio
 * thread supplies the destination, including an LFO moving another's DEST. */
bool mx_ui_lfo_routes(const clap_plugin_t *p, MtLfoRoute out[3], MxMotion *motion) {
   Extra *x = mx_of(p);
   if (mx_top(x)) return false;
   const Plugin *s = mx_tr(x, x->track);
   const int at = mx_pin_step(x);
   const MtPattern *q = at >= 0 ? gr_pat(x) : NULL;
   for (int l = 0; l < 3; ++l) {
      const int id = P_LFO + 8 * l;
      const bool preview = x->pin == l && x->track == x->pin_track && x->pin_page >= 0;
      int edit[3] = {-1, -1, -1};
      if (q) for (int i = 0; i < 3; ++i)
         edit[i] = atomic_load_explicit(&q->lock[at][id + (i == 2 ? L_DPTH : i)], memory_order_relaxed);
      if (preview) { edit[0] = x->pin_page; edit[1] = x->pin_dest; }
      out[l] = mt_ui_lfo_route(&s->plugin, l, q || preview ? edit : NULL);
      /* ms_lfo_tick addresses the kit's MIDI parameter directly, outside POLY. */
      if (out[l].page == 8) {
         out[l].available = !mx_own(x, SU_POLY) && (q || ((int)lrint(value(s, id)) == 8 &&
                             (int)lrint(value(s, id + L_DEST)) == out[l].dest));
      }
   }
   MtLfoSpan spans[UI_LOCKS];
   if (x->page != MS_PAGE) mt_ui_lfo_spans(&s->plugin, out, spans);
   for (int k = 0; k < 8; ++k) {
      motion->host[k] = -1;
      if (x->page == MS_PAGE) {
         const unsigned mask = mt_lfo_sources(out, 8, k);
         const uint16_t v = atomic_load_explicit(&x->ms[x->track].motion[k], memory_order_relaxed);
         if (mask && (v & 0x4000) && !q)
            motion->lfo[k] = (MtLfoSpan){100 * ((v >> 7) & 127), 100 * (v & 127), mask};
         continue;
      }
      const int id = mx_param(x->page, k);
      const int active = atomic_load_explicit(&s->ui.active[id], memory_order_relaxed);
      const int lock = q ? atomic_load_explicit(&q->lock[at][id], memory_order_relaxed) : active;
      if (lock == active) motion->lfo[k] = spans[id];
      const double mod = atomic_load_explicit(&s->ui.mod[id], memory_order_relaxed);
      if (mod) {
         const double base = lock >= 0 ? lock : value(s, id);
         const double v = mt_ui_mod_value(id, base, mod);
         motion->host[k] = (int16_t)lrint(v * 12700 / hi_of(id));
      }
   }
   return true;
}
void mx_ui_route_jump(const clap_plugin_t *p, int l, int page) {
   Extra *x = mx_of(p);
   if (mx_top(x) || x->pin >= 0 || l < 0 || l > 2 || page < 0 || page > 8) return;
   /* Changing sequencer would release a held trig. Stay on the source in
    * that case, as for PTCH, whose range is on the LFO page itself. */
   const bool cross = page == 8 ? !x->midi : page >= 1 && page <= 4 && x->midi;
   if (mx_pin_step(x) >= 0) x->drop = 0;
   if (cross && (mx_pin_step(x) >= 0 || x->rec & XR_STEP)) page = 0;
   else if (cross) {
      const int t = x->track;
      ms_mode(x, page == 8);
      if (x->midi) x->track = t; else mx_focus(x, t);
   }
   x->page = page ? page - 1 : 4 + l;
   mx_knobs_fresh(x);
}
void mx_ui_touch(const clap_plugin_t *p, bool held) {
   Extra *x = mx_of(p);
   x->touching = held;
   if (held) return;
   for (int i = 0; i < x->touch_n; ++i) mt_ui_end(&mx_tr(x, x->touch_id[i] >> 8)->plugin, x->touch_id[i] & 255);
   for (int t = 0; t < SU_TRACKS; ++t) if (x->touch_pattern >> t & 1) mt_ui_change_end(&mx_tr(x, t)->plugin);
   x->touch_n = 0;
   x->touch_pattern = 0;
}
bool mx_ui_held(const clap_plugin_t *p, int b) { return b >= 0 && b < XB_COUNT && mx_of(p)->down[b]; }
int mx_ui_turns(const clap_plugin_t *p, int knob) { return knob >= 0 && knob <= XN_MASTER ? mx_of(p)->turns[knob] : 0; }

/* ---- the main screen ------------------------------------------------------------------------------------------------ */

/* A machine's name as the unit writes it: its family, an arrow, the machine. */
static void mx_machine_text(int m, char *out, size_t cap) {
   snprintf(out, cap, "%s", mt_ui_machine_name(m));
   char *gap = strchr(out, ' ');
   if (gap) *gap = (char)XD_ARROW;
   if (!strncmp(out, "FM+", 3)) memmove(out + 2, out + 3, strlen(out + 3) + 1);   /* shortcut: FM+ as FM, there being no + in so narrow a box */
}
/* The unit's own text for a value: a list's entry, or the number its display gives. */
static void mx_value_text(const Plugin *s, int id, double v, char *out, uint32_t cap) {
   if (list_field(id) >= 0 && list_field(id) != L_SPD) { text_for(s, id, v, 0, out, cap, true); return; }
   if (id < P_AMP && s->machine >= MT_SID && (syn_list(s->machine, id, &(const char *const *){NULL}) || is_onoff(s->machine, id))) { text_for(s, id, v, 0, out, cap, true); return; }   /* SID's and the DigiPRO machines' lists */
   const int n = (int)lrint(v);
   if (bipolar(s->machine, id)) snprintf(out, cap, "%+d", n - 64); else snprintf(out, cap, "%d", n);
   if (bipolar(s->machine, id) && n == 64) snprintf(out, cap, "0");
}

/* Read the eight values once for the colour display. Related settings such as PAGE and DEST
 * must agree. A held step takes precedence over playback even where it has no lock. */
typedef struct {
   double shown[8];
   uint8_t lock[8];
} MxDataPage;
static MxDataPage mx_display_page(Extra *x) {
   const Plugin *s = mx_tr(x, x->track);
   const bool midi = x->page == MS_PAGE;
   const int at = midi ? x->held_step : mx_pin_step(x);
   const MtPattern *q = at >= 0 ? gr_pat(x) : NULL;
   /* MIDI tracks keep a lock through STOP until the next trig. Hide it while stopped. */
   const bool playing = !mx_top(x) && (!midi || atomic_load_explicit(&x->run_pub, memory_order_relaxed) == 1);
   MxDataPage page = {0};
   for (int k = 0; k < 8; ++k) {
      const int id = midi ? k : mx_param(x->page, k);
      int lock = -1;
      if (q) lock = atomic_load_explicit(&q->lock[at][id], memory_order_relaxed);
      else if (playing) lock = atomic_load_explicit(midi ? &x->ms[x->track].active[k] : &s->ui.active[id], memory_order_relaxed);
      if (lock >= 0) {
         page.lock[k] = q ? XGL_HELD : XGL_PLAYING;
         page.shown[k] = midi ? lock : clamp(lock, 0, hi_of(id));
      } else page.shown[k] = midi ? *ms_byte(x, x->track, k) & 127 : value(s, id);
   }
   return page;
}
/* What a knob's value does, in real units, as Mono Track's editor writes it in brackets ("1.2 kHz", "1/16"), or the text
 * it reads as there when that is no number ("+7.02 st (3/2)"); empty if neither, or while precise values are hidden. */
static bool mx_plain_number(const char *t) {
   for (; *t; ++t) if (!strchr("0123456789+-. ", *t)) return false;
   return true;
}
static void mx_precise_text(const Plugin *s, const MxDataPage *page, int id, char *out, size_t cap) {
   const double v = page->shown[id & 7];
   char unit[64], own[32];
   *out = 0;
   if (atomic_load_explicit(&precise_hidden, memory_order_relaxed)) return;   /* the editor's setting (mt_ui_hide_precise) */
   const int by = beside(s->machine, id);
   const double side = by < 0 ? 0 : (by >> 3) == (id >> 3) ? page->shown[by & 7] : value(s, by);
   if (list_field(id) == L_DPTH) {
      if (lrint(page->shown[L_PAGE]) != 0) return;
      const int wave = (int)lrint(page->shown[L_WAVE]);
      unit_text(s, depth_kind(wave), id, v, side, unit, sizeof unit);
   } else text_for(s, id, v, side, unit, sizeof unit, false);
   mx_value_text(s, id, v, own, sizeof own);
   if (!strcmp(unit, own) || mx_plain_number(unit)) return;
   const char *open = strstr(unit, " (");
   const size_t n = strlen(unit);
   if (precise(s->machine, id) && open && unit[n - 1] == ')') {   /* "64 (2 bars)": what is in the brackets */
      char head[32];
      snprintf(head, sizeof head, "%.*s", (int)(open - unit), unit);
      if (mx_plain_number(head)) { snprintf(out, cap, "%.*s", (int)(unit + n - 1 - open - 2), open + 2); return; }
   }
   snprintf(out, cap, "%s", unit);
}
/* A SID or DigiPRO list knob, or a switch: its entry and how many there are (0 if neither). */
static int mx_syn_switch(const Plugin *s, int id, double v, int *entry) {
   if (id >= P_AMP || s->machine < MT_SID) return 0;
   const int n = syn_list(s->machine, id, &(const char *const *){NULL});
   if (n) { *entry = (int)(((int64_t)knob_word(v) * n) >> 23); return n; }
   if (is_onoff(s->machine, id)) { *entry = knob_word(v) >= 0x400000; return 2; }
   return 0;
}
static void mx_draw_cell(Extra *x, uint8_t *l, int k, const MxDataPage *page) {
   const Plugin *s = mx_tr(x, x->track);
   XGCell *c = xg_on && xg_lcd == l ? &xg_on->cell[k] : NULL;   /* the editor's copy */
   if (x->page == MS_PAGE) {
      ms_draw_cell(x, l, k);
      if (c) {
         ms_cell(x, k, c, (int)page->shown[k]);
         c->locked = page->lock[k];
      }
      return;
   }
   const int id = mx_param(x->page, k), x0 = 47 + 20 * (k & 3), cx = x0 + 10, top = x->song ? (k < 4 ? 2 : 18) : k < 4 ? 2 : 34, cy = k < 4 ? 22 : 53;
   if (hidden(s->machine, id)) return;
   char name[24], text[24];
   param_name(s->machine, id, name, sizeof name);
   const char *last = strrchr(name, ' ');
   xd_tiny_mid(l, 2 * cx, top, last ? last + 1 : name, 1);
   const int lock = x->held_step >= 0 ? atomic_load_explicit(&gr_pat(x)->lock[x->held_step][id], memory_order_relaxed) : -1;
   const double v = lock >= 0 ? lock : value(s, id);
   const int field = list_field(id);
   mx_value_text(s, id, v, text, sizeof text);
   if (c) {   /* The 1-bit LCD below keeps the unit's held-trig rule. */
      const double cv = page->shown[k];
      c->kind = XGC_DIAL;
      c->shown = x->now < x->shown_until[k];
      c->locked = page->lock[k];
      c->bipolar = bipolar(s->machine, id);
      c->value = (int16_t)lround(clamp(cv * 127.0 / hi_of(id), 0, 127) * 100);
      snprintf(c->name, sizeof c->name, "%s", last ? last + 1 : name);
      if (field == L_DEST) snprintf(c->number, sizeof c->number, "%s", dest_name(s->machine, (int)lrint(page->shown[L_PAGE]), (int)lrint(cv)));
      else if (cv != v) mx_value_text(s, id, cv, c->number, sizeof c->number);
      else snprintf(c->number, sizeof c->number, "%s", text);
      mx_precise_text(s, page, id, c->precise, sizeof c->precise);
      int entry = 0, n;
      if (field >= 0 && field != L_SPD && field != L_INTL && field != L_DPTH) {
         c->kind = XGC_LIST;
         c->picture = field == L_PAGE || field == L_DEST ? XG_SHEET : field == L_WAVE ? XG_WAVE : XG_BALL;
         c->pic_arg = (uint8_t)(field == L_DEST ? 1 : field == L_PAGE ? 0 : field == L_WAVE ? (int)lrint(cv) : xd_switch_at((int)lrint(cv), lfo_size[field]));
      } else if ((n = mx_syn_switch(s, id, cv, &entry))) {
         c->kind = XGC_LIST;
         c->picture = n > 7 ? XG_SHEET : XG_BALL;
         c->pic_arg = (uint8_t)(n > 7 ? 1 : xd_switch_at(entry, n) | (n == 2 ? XG_BALL_01 : 0) | (n == 3 ? XG_BALL_TICK : 0));
      }
   }
   if (x->song) {   /* SONG MODE: the value as a number, the song's panel taking the dials' room */
      xd_fat_mid(l, 2 * cx, k < 4 ? 9 : 25, text);
      if (lock >= 0) xf_invert(l, cx - 8, (k < 4 ? 9 : 25) - 1, 17, 7);
      return;
   }
   if (field >= 0 && field != L_SPD && field != L_INTL && field != L_DPTH) {   /* a list: its picture, and the entry under it */
      const int n = (int)lrint(v);
      if (field == L_PAGE || field == L_DEST) xd_sheet(l, cx - 5, cy - 8, field == L_DEST);
      else if (field == L_WAVE) xd_wave(l, cx - 6, cy - 7, n);
      else xd_switch(l, cx, cy - (k < 4 ? 3 : 2), n, lfo_size[field]);   /* TRIG's modes, MULT */
      xd_tiny_mid(l, 2 * cx, cy + (k < 4 ? 4 : 5), text, 1);
      return;
   }
   int entry, n;
   if ((n = mx_syn_switch(s, id, v, &entry))) {
      /* SID's and the DigiPRO machines' lists: the switch, or for the banks of waves a list's sheet, and the entry's name */
      if (n > 7) xd_sheet(l, cx - 5, cy - (k < 4 ? 9 : 8), 1);
      else xd_switch(l, cx, cy - (k < 4 ? 3 : 2), entry, n);
      xd_tiny_mid(l, 2 * cx, cy + (k < 4 ? 4 : 5), text, 1);
      if (lock >= 0) xf_invert(l, cx - 8, cy - 6, 17, k < 4 ? 19 : 16);
      return;
   }
   xf_pixel(l, cx, cy - 7, 1);
   xd_dial(l, cx, cy, v * 127.0 / hi_of(id));
   if (x->now < x->shown_until[k] || lock >= 0) {
      xf_fill(l, cx - 8, cy + 6, 17, 6, 0);
      xd_tiny_mid(l, 2 * cx, cy + 7, text, 1);
   }
   if (lock >= 0) xf_invert(l, cx - 8, cy - 6, 17, k < 4 ? 19 : 16);   /* a locked parameter is shown in ink */
}
/* The main screen's values, for the editor (mono_extra_draw.h). */
static void mx_main_values(Extra *x, XGMain *m) {
   const Super *u = mx_su(x);
   const Plugin *s = mx_tr(x, x->track);
   int bpm, tenth;
   mx_tempo_shown(atomic_load(&x->tempo), &bpm, &tenth);
   m->bpm = (int16_t)bpm;
   m->tenth = (int16_t)tenth;
   m->ext = (uint8_t)(atomic_load(&x->ext_pub) != 0);
   const int run = atomic_load(&x->run_pub);
   m->run = (uint8_t)run;
   m->beat = (int8_t)(run ? (long)(atomic_load(&x->clock_pub) / 24) % 4 : -1);   /* 24 clocks a beat */
   m->rec = x->rec & XR_STEP ? 2 : x->rec != 0;
   m->lit = fmod(atomic_load(&x->clock_pub), 48.0) < 24.0;
   m->level = (uint8_t)lrint(value(s, P_LEVEL));
   m->midi = x->midi;
   m->song = x->song;
   m->page = (uint8_t)x->page;
   m->track = (uint8_t)x->track;
   m->poly = su_value(u, SU_POLY) >= 0.5;
   m->kit = (uint8_t)u->kit_at;
   memcpy(m->kit_name, u->kit_now + XK_NAME, 11);
   m->kit_name[11] = 0;
   if ((uint8_t)m->kit_name[0] == 0xff) snprintf(m->kit_name, sizeof m->kit_name, "NEW KIT");
   for (int i = (int)strlen(m->kit_name) - 1; i >= 0 && m->kit_name[i] == ' '; --i) m->kit_name[i] = 0;
   m->now = (int16_t)mx_pattern_now(x);
   m->next = (int16_t)mx_pattern_next(x);
   m->chain = -1;
   if (x->song && atomic_load(&x->sg_shown)) {
      m->song_row = 1;
      m->next = m->now;
      if (atomic_load(&x->sg_state) == 1) snprintf(m->reps, sizeof m->reps, "%02d'", atomic_load(&x->sg_reps));
   } else if (atomic_load(&x->ch_pub) >= 0 && !x->song) m->chain = (int16_t)atomic_load(&x->ch_pub);
   if (x->song) m->next = m->now;
   if (x->midi) snprintf(m->machine, sizeof m->machine, "MIDI CH:%d", ms_ch(x, x->track) + 1); else mx_machine_text(s->machine, m->machine, sizeof m->machine);
   m->machine_id = (uint8_t)s->machine;
}
static void mx_draw_main(Extra *x, uint8_t *l) {
   const Super *u = mx_su(x);
   const Plugin *s = mx_tr(x, x->track);
   char text[32];
   int bpm, tenth;
   if (xg_on && xg_lcd == l) { xg_on->has_main = 1; mx_main_values(x, &xg_on->main); }
   xg_begin(l, XG_MAIN, 0, 0, XLCD_W, XLCD_H, 0);   /* the editor paints the main screen its own way, from those values */
   xf_frame(l, 0, 0, XLCD_W, XLCD_H, 1);
   /* the tempo, the pattern's pages, the transport */
   xf_vline(l, 30, 1, 30, 1);
   if (atomic_load(&x->ext_pub)) xf_text(l, 5, 4, "EXT", XF_FONT_BOLD, 1);
   else {
      mx_tempo_shown(atomic_load(&x->tempo), &bpm, &tenth);
      snprintf(text, sizeof text, "%3d", bpm);
      xf_text(l, 5, 4, text, XF_FONT_BOLD, 1);
      xf_pixel(l, 22, 11, 1);
      snprintf(text, sizeof text, "%d", tenth);
      xd_tiny(l, 24, 7, text, 1);
   }
   const int run = atomic_load(&x->run_pub), step = atomic_load_explicit(&s->ui.step, memory_order_relaxed);
   for (int i = 0; i < 4; ++i) {
      xf_frame(l, 4 + 6 * i, 14, 5, 3, 1);
      if (run && step >= 0 && step / 16 == i) xf_hline(l, 5 + 6 * i, 15, 3, 1);
   }
   const bool lit = fmod(atomic_load(&x->clock_pub), 48.0) < 24.0;   /* what flashes while playing: a beat on, a beat off (seen on the unit) */
   if (x->rec & XR_STEP) {   /* STEP RECORDING: the word in place of the signs (seen on the unit; its short blinks are left out) */
      static const uint8_t glyph[4][5] = {{0x1f, 0x10, 0x1f, 0x01, 0x1f}, {0x1f, 0x04, 0x04, 0x04, 0x04}, {0x1f, 0x10, 0x1f, 0x10, 0x1f}, {0x1f, 0x11, 0x1f, 0x10, 0x10}};
      XGOp *o = xg_add(l, XG_TEXT, 4, 21, 6, 6, 1);
      if (o) { o->font = XG_FONT_LABEL; xg_text(o, "STEP"); }
      ++xg_quiet;
      for (int g = 0; g < 4; ++g) for (int r = 0; r < 5; ++r) for (int c = 0; c < 5; ++c) if (glyph[g][r] >> (4 - c) & 1) xf_pixel(l, 4 + 6 * g + c, 21 + r, 1);
      --xg_quiet;
   } else {
      if (x->rec) xd_sign(l, 5, 21, XS_REC);
      if (run != 1) xd_sign(l, 21, 21, run == 2 ? XS_PAUSE : XS_STOP);
      else if (lit) for (int i = 0; i < 7; ++i) xf_hline(l, 14, 20 + i, i < 4 ? i + 2 : 8 - i, 1);
   }
   /* the level of the track in focus */
   xd_tiny(l, 33, 2, "LEV", 1);
   xd_dots_h(l, 31, 46, 8);
   for (int y = 11; y <= 29; y += 3) { xf_hline(l, 33, y, 2, 1); xf_hline(l, 43, y, 2, 1); }
   const int bar = (int)lround(value(s, P_LEVEL) * 18.0 / 127.0);
   if (x->midi) { for (int y = 9; y <= 30; ++y) for (int px = 34; px <= 44; ++px) xf_pixel(l, px, y, (px + y) & 1); }   /* MIDI SEQ mode: the meter hatched over */
   else xf_fill(l, 37, 29 - bar, 4, bar, 1);
   xd_dots_v(l, 47, 2, 30);
   xf_vline(l, 47, 32, 24, 1);
   /* the kit, the pattern, the machine */
   xf_fill(l, 2, 32, 44, 14, 1);
   snprintf(text, sizeof text, "KIT:%02d", u->kit_at + 1);
   xd_tiny_mid(l, 47, 34, text, 0);
   memcpy(text, u->kit_now + XK_NAME, 11);
   text[11] = 0;
   if ((uint8_t)text[0] == 0xff) snprintf(text, sizeof text, "NEW KIT");
   for (int i = (int)strlen(text) - 1; i >= 0 && text[i] == ' '; --i) text[i] = 0;
   xd_tiny_mid(l, 47, 40, text, 0);
   const int now = mx_pattern_now(x), next = mx_pattern_next(x);
   if (x->song && atomic_load(&x->sg_shown)) {   /* a song's row: no arrow, and while it plays how often the row plays again */
      snprintf(text, sizeof text, "%c%02d", 'A' + now / 16, now % 16 + 1);
      xf_text(l, 3, 48, text, XF_FONT_WIDE, 1);
      snprintf(text, sizeof text, "%02d'", atomic_load(&x->sg_reps));
      if (atomic_load(&x->sg_state) == 1) xd_tiny(l, 29, 48, text, 1);
   } else if (atomic_load(&x->ch_pub) >= 0 && !x->song) {   /* a chain: the pattern playing, two arrows, the next */
      const int to = atomic_load(&x->ch_pub);
      snprintf(text, sizeof text, "%c%02d", 'A' + now / 16, now % 16 + 1);
      xf_text(l, 3, 48, text, XF_FONT_WIDE, 1);
      if (run != 1 || lit) {
         for (int a = 0; a < 2; ++a) for (int i = 0; i < 5; ++i) { const int w = i < 3 ? i + 1 : 5 - i; xf_hline(l, 21 + 4 * a - w, 48 + i, w, 1); }
         snprintf(text, sizeof text, "%c%02d", 'A' + to / 16, to % 16 + 1);
         xf_text(l, 26, 48, text, XF_FONT_WIDE, 1);
      }
   } else if (next != now && !x->song) {
      snprintf(text, sizeof text, "%c%02d", 'A' + now / 16, now % 16 + 1);
      xf_text(l, 2, 48, text, XF_FONT_WIDE, 1);
      for (int i = 0; i < 5; ++i) xf_hline(l, 23 - (i < 3 ? i : 4 - i), 48 + i, (i < 3 ? i : 4 - i) + 1, 1);
      snprintf(text, sizeof text, "%c%02d", 'A' + next / 16, next % 16 + 1);
      xf_text(l, 26, 48, text, XF_FONT_WIDE, 1);
   } else {
      for (int i = 0; i < 5; ++i) xf_hline(l, 3, 48 + i, i < 3 ? i + 1 : 5 - i, 1);
      snprintf(text, sizeof text, "%c%02d", 'A' + now / 16, now % 16 + 1);
      xf_text(l, 7, 48, text, XF_FONT_WIDE, 1);
   }
   xf_fill(l, 0, 55, 48, 8, 1);
   if (x->midi) snprintf(text, sizeof text, "MIDI CH:%d", ms_ch(x, x->track) + 1); else mx_machine_text(s->machine, text, sizeof text);
   xd_tiny(l, 2, 57, text, 0);
   /* the data page: eight knobs */
   if (x->song) xd_dots_h(l, 47, 127, 16); else { xd_dots_h(l, 47, 127, 10); xd_dots_h(l, 47, 127, 32); xd_dots_h(l, 47, 127, 41); }
   for (int i = 1; i < 4; ++i) xd_dots_v(l, 47 + 20 * i, 2, x->song ? 30 : 62);
   const MxDataPage page = mx_display_page(x);
   for (int k = 0; k < 8; ++k) mx_draw_cell(x, l, k, &page);
   xg_end();
   if (xg_on && !x->midi && !mt_ui_precise_hidden()) {
      char gain[24];
      mu_text(MU_VOL, mu_value(MU_VOL, knob_word(value(s, P_LEVEL)), 0), gain, sizeof gain);
      xg_put(l, XG_UNIT, 39, 29, 14, 0, 0, gain);
   }
   xg_role = XC_SONG;
   if (x->song) song_panel(x, l);
   xg_role = XC_NOTE;
   if (x->held_step >= 0 ? x->kb_open : (x->rec & XR_STEP) && x->st_open) gr_draw(x, l);
   xg_role = XC_SCREEN;
}

static bool mx_pat_used(const Extra *x, int pat) {   /* a pattern with any trig on a track or a MIDI track */
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int m = 0; m < UI_MASKS; ++m) if (pat_mask(&mx_tr(x, t)->ui.pat[pat], m) || pat_mask(&x->mpat[t][pat], m)) return true;
   return false;
}
/* What each TRIG key stands for, for the editor to write on it (the plug-in's own), as its LED does: with a BANK key
   held a pattern; in MUTE and SONG XTRA a track; in ARPEGGIATOR the rhythm track's step; in SCALE SETUP a length; else
   the step of the page the keys edit, or of the one playing. */
static void mx_pads(Extra *x, XPad *pd, int run, int step) {
   const int top = mx_top(x);
   int bank = -1;
   for (int k = 3; k >= 0; --k) if (x->down[XB_BANK_A + k]) bank = k;
   if (bank >= 0 && (!top || top == W_SONG_EDIT)) {
      const int now = mx_pattern_now(x), next = mx_pattern_next(x);
      for (int i = 0; i < 16; ++i) {
         const int pat = 16 * (4 * x->group + bank) + i;
         pd[i].kind = XT_PATTERN;
         pd[i].flags = (uint8_t)((mx_pat_used(x, pat) ? 0 : XTF_DIM) | (pat == now ? XTF_LIT : 0) | (pat == next && next != now ? XTF_WAIT : 0));
         snprintf(pd[i].label, sizeof pd[i].label, "%c%02d", 'A' + pat / 16, pat % 16 + 1);
      }
      return;
   }
   if (top == W_MUTE || top == W_SONG_XTRA) {
      for (int i = 0; i < 16; ++i) {
         const int t = i & 7, midi = i >= 8;
         if (t > 5) continue;
         const bool off = top == W_MUTE ? (midi ? x->midi_mute >> t & 1 : mx_own(x, SU_MUTE + t) != 0) : sg_b(x, x->se_row, midi ? R_MIDI : R_MUTE) >> t & 1;
         pd[i].kind = XT_TRACK;
         pd[i].flags = (uint8_t)((off ? XTF_DIM : 0) | (top == W_MUTE && x->mute_wait >> i & 1 ? XTF_WAIT : 0));
         snprintf(pd[i].label, sizeof pd[i].label, "%s%d", midi ? "M" : "T", t + 1);
         const char *name = midi ? "MIDI" : mt_ui_machine_name(mx_tr(x, t)->machine), *gap = strchr(name, ' ');
         snprintf(pd[i].text, sizeof pd[i].text, "%s", gap ? gap + 1 : name);   /* SWAVE SAW: SAW */
      }
      return;
   }
   if (top == W_ARP) {
      const int n = ap_get(x, A_LEN) + 1;
      for (int i = 0; i < 16; ++i) {
         const int v = arp_step(x, i);
         pd[i].kind = XT_ARP;
         pd[i].flags = i >= n ? XTF_DIM : 0;
         snprintf(pd[i].label, sizeof pd[i].label, "%d", i + 1);
         if (v < 0) snprintf(pd[i].text, sizeof pd[i].text, "REST");
         else if (v == 64) snprintf(pd[i].text, sizeof pd[i].text, "0");
         else snprintf(pd[i].text, sizeof pd[i].text, "%+d", v - 64);
      }
      return;
   }
   const MtPattern *q = gr_pat(x);
   const int n = pat_length(q);
   if (top == W_SCALE) {
      const int base = 16 * ((n - 1) / 16);
      for (int i = 0; i < 16; ++i) {
         pd[i].kind = XT_LENGTH;
         pd[i].flags = (uint8_t)((base + i + 1 > n ? XTF_DIM : 0) | (base + i + 1 == n ? XTF_LIT : 0));
         snprintf(pd[i].label, sizeof pd[i].label, "%d", base + i + 1);
      }
      return;
   }
   const bool editing = (x->rec & (XR_GRID | XR_STEP)) || top == W_SWING || top == W_SLIDE;
   const int page = editing || run != 1 || step < 0 ? x->spage : step / 16, k = mx_pattern_now(x);
   const uint64_t slide = x->midi ? atomic_load(&x->mslide[k][x->track]) : mt_ui_track_mask(&mx_tr(x, x->track)->plugin, 0),
                  swing = !mx_own(x, SU_SWING) && top != W_SWING ? 0   /* at 50% the swing track does nothing: marked only in its window */
                        : x->midi ? atomic_load(&x->mswing[k][x->track]) : mt_ui_track_mask(&mx_tr(x, x->track)->plugin, 1);
   for (int i = 0; i < 16; ++i) {
      const int s = 16 * page + i;
      XPad *d = &pd[i];
      d->kind = XT_STEP;
      d->trigs = (uint8_t)pat_bits(q, s);
      for (int id = 0; id < UI_LOCKS; ++id) if (atomic_load_explicit(&q->lock[s][id], memory_order_relaxed) >= 0) d->locks |= (uint8_t)(1u << (id / 8));
      d->flags = (uint8_t)((s >= n ? XTF_DIM : 0) | (run == 1 && step == s ? XTF_PLAY : 0) | ((x->rec & XR_STEP) && s == x->cursor ? XTF_LIT : 0)
                           | (slide >> s & 1 ? XTF_SLIDE : 0) | (swing >> s & 1 ? XTF_SWING : 0));
      snprintf(d->label, sizeof d->label, "%d", s + 1);
      const int notes = gr_count(x, q, s);
      if (notes && (d->trigs & GR_ALL)) {   /* the note, and how many more the chord has */
         char name[8];
         gr_note_name(gr_note(x, q, s, 0), name, sizeof name);
         if (notes > 1) snprintf(d->text, sizeof d->text, "%s+%d", name, notes - 1); else snprintf(d->text, sizeof d->text, "%s", name);
      }
   }
}
/* Each track's routing as EDIT KIT and GLOBAL's ROUTING set it, for the editor's rows by the TRACK keys. */
static void mx_routes(const Extra *x, XRoute r[SU_TRACKS]) {
   const bool mono = mx_own(x, SU_ROUTING) == 2;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int m = mx_tr(x, t)->machine, in = mx_own(x, SU_PER * t + SU_INPUT);
      r[t] = (XRoute){.from = -1, .mono = -1, .channel = -1};
      if (x->midi) { r[t].channel = (int8_t)ms_ch(x, t); continue; }   /* the keys are the MIDI tracks', which have no sound */
      if (MT_FX(m)) {   /* only an effect reads its input (su_route) */
         snprintf(r[t].in, sizeof r[t].in, "%s", su_input[in]);
         if (in == 0) r[t].from = (int8_t)(t ? t - 1 : 2);   /* the aux buffers (m6_block): 1 hears 3 two blocks late, 4 hears 3 as B sent it; all six as heard on the unit */
      }
      for (int b = 0; b < 3; ++b) r[t].out |= (uint8_t)(mx_own(x, SU_PER * t + SU_OUT_AB + b) << b);
      if (mono) r[t].mono = (int8_t)t;   /* mk_modes: A/B tracks 1-2, C/D 3-4, E/F 5-6, each its (L + R) / 2 */
      r[t].silent = m == MT_GND;
   }
}

/* The LFOs of the track in focus as its audio thread last published them (publish_lfos), for the graphs on the LFO keys.
 * In POLY only the poly track's are published: its LFOs are the ones heard. */
static void mx_lfos(const Extra *x, XLfo o[3], uint64_t intl[3]) {
   const Super *u = mx_su(x);
   const MtUi *ui = &mx_tr(x, u->poly ? u->poly_track : x->track)->ui;
   for (int l = 0; l < 3; ++l) {
      o[l].pos = atomic_load_explicit(&ui->lfo_pos[l], memory_order_relaxed);
      o[l].inc = atomic_load_explicit(&ui->lfo_inc[l], memory_order_relaxed);
      if (intl) intl[l] = atomic_load_explicit(&ui->lfo_intl[l][0], memory_order_relaxed);
      o[l].hold_pos = atomic_load_explicit(&ui->lfo_hold_pos[l][0], memory_order_relaxed);
      o[l].hold = atomic_load_explicit(&ui->lfo_hold_val[l][0], memory_order_relaxed);
      o[l].wave = atomic_load_explicit(&ui->lfo_wave[l], memory_order_relaxed);
      o[l].depth = atomic_load_explicit(&ui->lfo_depth[l], memory_order_relaxed);
      o[l].mode = atomic_load_explicit(&ui->lfo_mode[l], memory_order_relaxed);
      for (int k = 0; k < 8; ++k) o[l].rnd[k] = atomic_load_explicit(&ui->lfo_rnd[l][k], memory_order_relaxed);
   }
}

/* Keep the panel/1 test extension's XPanel size and layout. */
void mx_ui_panel(const clap_plugin_t *p, double now, XPanel *out) {
   mx_ui_panel_graphs(p, now, out, NULL);
}

void mx_ui_panel_graphs(const clap_plugin_t *p, double now, XPanel *out, uint64_t intl[3]) {
   Extra *x = mx_of(p);
   const Super *u = mx_su(x);
   const Plugin *s = mx_tr(x, x->track);
   x->now = now;
   if (mx_top(x) == W_OCTAVE && now >= x->popup_until) mx_win_close(x);
   if (x->held && now - x->held_since >= 0.6) { x->drop = 0; if (!x->kb_open) gr_show(x); }   /* held long: the trigs stay, the small keyboard comes */
   xr_tick(x);
   if (x->song) song_follow(x);
   if (x->nudge_from && (x->down[XB_LEFT] || x->down[XB_RIGHT]) && abs(x->nudge_by) < 100 && now >= x->nudge_at) {   /* a held nudge goes on */
      x->nudge_at += 0.5;
      x->nudge_by += x->nudge_by < 0 ? -20 : 20;
      if (abs(x->nudge_by) > 100) x->nudge_by = x->nudge_by < 0 ? -100 : 100;
      mx_tempo(x, x->nudge_from * (1000 + x->nudge_by) / 1000);
   }
   cc_tick(x);
   memset(out, 0, sizeof *out);
   xg_on = &out->g;   /* and what is drawn, for the editor */
   xg_lcd = out->lcd;
   xg_quiet = 0;
   xg_role = XC_SCREEN;
   mx_draw_main(x, out->lcd);
   xg_role = XC_WINDOW;
   if (x->nwin) mx_win[mx_top(x)].draw(x, out->lcd);   /* the one on top: the unit shows no window under another */
   xg_role = XC_MESSAGE;
   if (now < x->msg_until) msg_draw(x, out->lcd);
   xg_on = NULL;
   xg_role = XC_SCREEN;
   /* the LEDs */
   const int run = atomic_load(&x->run_pub), step = atomic_load_explicit(&s->ui.step, memory_order_relaxed);
   const double clock = atomic_load(&x->clock_pub);
   const int length = pat_length(&s->ui.pat[mx_pattern_now(x)]);
   for (int t = 0; t < SU_TRACKS; ++t) {
      const bool mute = su_value(u, SU_MUTE + t) >= 0.5;
      const bool off = x->midi ? x->midi_mute >> t & 1 : mute;
      out->led[XL_TRACK1 + t] = (uint8_t)(t == x->track ? (off ? 3 : 2) : off ? 0 : 1);
   }
   if (x->midi) for (int i = 0; i < 4; ++i) out->led[XL_PAGE_SYN + i] = 1;   /* MIDI SEQ mode: the four upper ones, and an LFO's when its page shows */
   if (x->page != MS_PAGE) out->led[XL_PAGE_SYN + x->page] = 1;
   out->led[x->group ? XL_BANK_EH : XL_BANK_AD] = 1;
   const bool poly = su_value(u, SU_POLY) >= 0.5;
   out->led[x->song ? XL_SONG : XL_PATTERN] = 1;
   if (poly) { out->led[XL_SONG] = out->led[XL_PATTERN] = 1; for (int t = 0; t < SU_TRACKS; ++t) if (t != x->track) out->led[XL_TRACK1 + t] = 0; }   /* POLY: both lit, and only the poly track's LED */
   for (int i = 0; i < 3; ++i) out->led[XL_TRIGSEL_AMP + i] = !x->midi && (x->trigsel == 3 || x->trigsel == i);
   const bool beat = fmod(run ? clock : now * atomic_load(&x->tempo) / 60.0, 24.0) < 12.0;
   /* the track pages (0x21eaac): the ones the pattern has, or in recording the one the TRIG keys edit; the one playing flashes */
   for (int i = 0; i < 4; ++i) out->led[XL_SCALE1 + i] = x->rec & (XR_GRID | XR_STEP) ? i == x->spage : i < (length + 15) / 16;
   if (run == 1 && step >= 0) out->led[XL_SCALE1 + step / 16] = beat;
   const int top = mx_top(x);
   if (top == W_ARP) { arp_leds(x, out->led); memset(out->led + XL_SCALE1, 0, 4); }   /* no track pages in this window */
   else if (top == W_SWING || top == W_SLIDE) mask_leds(x, out->led);
   else if (top == W_MUTE) mute_leds(x, out->led);
   else if (x->rec & XR_STEP) st_leds(x, out->led);   /* STEP RECORDING's first, as 0x21a8c4 asks */
   else if (x->rec & XR_GRID) gr_leds(x, out->led);
   out->play = out->play_far = -1;   /* the playhead over the trigs a recording shows, which the unit does not show (the user's, 2026-12-07) */
   const bool trigs = top != W_ARP && top != W_SWING && top != W_SLIDE && top != W_MUTE && (x->rec & (XR_STEP | XR_GRID));
   if (trigs && run == 1 && step >= 0 && step / 16 == x->spage) out->play = (int8_t)(step & 15);
   else if (run == 1 && step >= 0) {
      out->led[XL_TRIG1 + (step & 15)] = 2;
      if (trigs) out->play_far = (int8_t)(step & 15);   /* in another bar than the keys show: for the editor, not to be taken for a trig (the user's, 2026-12-09) */
   }
   if (!top) for (int k = 0; k < 4; ++k) {   /* a BANK key held: the TRIG LEDs are its patterns, red the ones that have anything, yellow the one playing (seen on the unit) */
      if (!x->down[XB_BANK_A + k]) continue;
      for (int i = 0; i < 16; ++i) { const int at = 16 * (4 * x->group + k) + i; out->led[XL_TRIG1 + i] = at == mx_pattern_now(x) ? 3 : mx_pat_used(x, at) ? 2 : 0; }
      out->play = out->play_far = -1;
      break;
   }
   out->led[XL_TEMPO] = fmod(run ? clock : now * atomic_load(&x->tempo) / 60.0, 24.0) < 6.0;
   /* REC (0x224e62): steady in GRID RECORDING, a flash a beat in LIVE, a double flash in STEP */
   out->led[XL_REC] = x->rec & XR_STEP ? fmod(now, 1.0) < 0.1 || (fmod(now, 1.0) >= 0.2 && fmod(now, 1.0) < 0.3) : x->rec & XR_LIVE ? beat : x->rec & XR_GRID ? 1 : 0;
   /* where the knobs stand */
   out->knob[XN_LEVEL] = (int8_t)lrint(value(s, P_LEVEL));
   for (int k = 0; k < 8; ++k) {
      const int id = mx_param(x->page < MS_PAGE ? x->page : 0, k);
      out->knob[XN_DATA_A + k] = (int8_t)(x->page == MS_PAGE ? *ms_byte(x, x->track, k) & 127 : hidden(s->machine, id) ? -1 : lrint(value(s, id) * 127.0 / hi_of(id)));
   }
   out->knob[XN_MASTER] = (int8_t)atomic_load(&x->master);
   mx_pads(x, out->pad, run, step);
   mx_routes(x, out->route);
   mx_lfos(x, out->lfo, intl);
   /* each track's level since the last call (mono_track_super.h's su_block) */
   Super *su = mx_su(x);
   const uint64_t heard = atomic_exchange_explicit(&su->meter_n, 0, memory_order_relaxed);
   const bool fresh = heard && heard <= 22050;   /* else gathered while no editor looked */
   for (int t = 0; t < SU_TRACKS; ++t)
      for (int c = 0; c < 2; ++c) {
         const uint32_t pk = atomic_exchange_explicit(&su->meter_peak[t][c], 0, memory_order_relaxed);
         const uint64_t sq = atomic_exchange_explicit(&su->meter_sq[t][c], 0, memory_order_relaxed);
         if (!fresh) continue;
         out->peak[t][c] = (float)(pk / 8388608.0);
         out->rms[t][c] = (float)(sqrt((double)sq / (double)heard) / 32768.0);   /* the squares were of the samples >> 8 */
      }
   out->heard = fresh ? (uint32_t)heard : 0;
}
