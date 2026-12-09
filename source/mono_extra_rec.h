/* mono_extra_rec.h - Mono Extra: REC, PLAY and STOP as the unit's keys (0x2251b4, 0x22556a, 0x224e98), LIVE RECORDING
 * of notes (0x2387e2, on the audio thread, where the notes are) and STEP RECORDING (0x247434, 0x24771c, 0x247826,
 * 0x247610). Part of mono_extra_ui.h.
 * SPDX-License-Identifier: GPL-3.0-only */

enum { XR_GRID = 1, XR_LIVE = 2, XR_STEP = 4 };   /* Extra.rec */

/* ---- LIVE RECORDING on the audio thread ------------------------------------------------------------------------- */

/* A note from outside (MIDI in, a TRIG key) on its way to the note handler; called by su_note. It is told to the main
 * thread, which GRID and STEP RECORDING need; and in LIVE RECORDING it is the handler's own business (0x24c3fa): the
 * note goes into the pattern on the step being passed and sounds as the sequencer's. True: nothing more to do with it.
 * The first note on a step replaces the step's notes; more on the same step are its chord. The unit has one "nothing on
 * this step yet" for all six tracks (0x2bc28c), and so has this. No NOTE OFF is recorded. */
static bool ss_note(Super *u, int channel, int key, int vel);   /* in mono_extra_start.h */
static bool ms_note_in(Super *u, int channel, int key, int vel);   /* in mono_extra_mseq.h */
static bool mx_out_note(Super *u, int channel, int key, int vel, int src);   /* in mono_extra_out.h */
static bool mx_note_in(Super *u, int channel, int key, int vel, int src) {
   Extra *x = u->extra;
   const MonoSixHost *c = &u->cpu;
   int t;
   if (!x) return false;
   if (mx_out_note(u, channel, key, vel, src)) return true;   /* CONTROL OUT1: out only */
   if (src & 7) return false;
   if (src == M6_SRC_MIDI && ss_note(u, channel, key, vel)) return true;   /* SEQ START, SEQ TRNSP, MULTI MAP */
   if (src == M6_SRC_MIDI && (channel < c->base || channel >= c->base + atomic_load_explicit(&x->span, memory_order_relaxed)) && channel != c->multi_ch && ms_note_in(u, channel, key, vel)) return true;   /* a MIDI track's channel */
   if (src == M6_SRC_MIDI && channel == c->multi_ch) return false;
   if (src == M6_SRC_MIDI && channel == c->auto_ch) t = c->shown;
   else if (channel >= c->base && channel < c->base + SU_TRACKS) {
      t = channel - c->base;
      if (src == M6_SRC_MIDI && t >= atomic_load_explicit(&x->span, memory_order_relaxed)) return true;   /* past CHANNEL SPAN: no track's channel */
   }
   else if (src == M6_SRC_MIDI && channel == atomic_load_explicit(&x->auto_ch, memory_order_relaxed)) {
      /* the slot's auto track channel: to the track in focus, and the note-off where its note-on went (0x24c3fa) */
      const int to = vel ? c->base + c->shown : x->auto_to[key & 127];
      if (to < 0) return true;
      x->auto_to[key & 127] = (int8_t)(vel ? to : -1);
      su_note(u, to, key, vel, M6_SRC_AUTO);
      return true;
   }
   else return false;
   const uint32_t head = atomic_load_explicit(&x->in_head, memory_order_relaxed);
   if (head - atomic_load_explicit(&x->in_tail, memory_order_acquire) < MX_QUEUE) {
      atomic_store_explicit(&x->in[head % MX_QUEUE], (uint32_t)t << 16 | (uint32_t)key << 8 | (uint32_t)vel, memory_order_relaxed);
      atomic_store_explicit(&x->in_head, head + 1, memory_order_release);
   }
   /* a held trig takes the key in GRID RECORDING: it does not sound (measured on the unit). Its release is let through. */
   if (vel && src == M6_SRC_MIDI && atomic_load_explicit(&x->grid_takes, memory_order_relaxed) == t + 1) return true;
   Plugin *s = u->track[t];
   if (!atomic_load_explicit(&s->ui.rec, memory_order_relaxed) || s->seq_clock == SEQ_STOPPED || u->poly) return false;
   MtPattern *q = pat_now(s);
   const int step = s->seq.rec, sel = atomic_load_explicit(&x->trigsel_pub, memory_order_relaxed);
   if (step != x->live_step) { x->live_step = step; x->live_fresh = true; }
   if (vel) {
      gr_add(q, step, sel == 3 ? GR_ALL : 1u << sel);
      gr_remove(q, step, GR_OFF);
      if (x->live_fresh) {
         x->live_fresh = false;
         gr_no_notes(x, q, step);
         gr_set(x, q, step, 0, key);
         while (s->seq_nheld) su_seq_note(u, s, s->seq_held[--s->seq_nheld], 0);
      } else {
         bool there = false;
         for (int k = 0; gr_note(x, q, step, k) >= 0; ++k) there |= gr_note(x, q, step, k) == key;
         if (!there) gr_append(x, q, step, key);
      }
      if (s->seq_nheld < MT_HELD) s->seq_held[s->seq_nheld++] = (uint8_t)key;
      su_seq_note(u, s, key, vel);
      x->live_key[t] = (int8_t)key;
      atomic_store_explicit(&s->rec_edited, true, memory_order_relaxed);
   } else if (key == x->live_key[t]) {   /* the key let go: the sequencer's notes on the track end (0x233c04) */
      while (s->seq_nheld) su_seq_note(u, s, s->seq_held[--s->seq_nheld], 0);
      x->live_key[t] = -1;
   }
   return true;
}

/* ---- the recording modes, main thread ------------------------------------------------------------------------------ */

static void xr_live(Extra *x, bool on) {   /* 0x2471ac: the six tracks record what is played and turned */
   if (!on == !(x->rec & XR_LIVE)) return;
   x->rec = on ? x->rec | XR_LIVE : x->rec & ~XR_LIVE;
   x->erase_from = -1;
   for (int t = 0; t < SU_TRACKS; ++t) mt_ui_rec(&mx_tr(x, t)->plugin, on);
}
static void xr_grid(Extra *x, bool on) {   /* 0x224e20 */
   x->rec = on ? x->rec | XR_GRID : x->rec & ~XR_GRID;
   if (!on) gr_let_go(x);
   if (x->spage > (pat_length(gr_pat(x)) - 1) / 16) x->spage = 0;
}
static void xr_step(Extra *x, bool on) {   /* 0x247390 */
   if (on && !(x->rec & XR_STEP)) { x->cursor = 0; x->st_keys = x->st_trigs = 0; }
   if (!on) x->st_open = false;
   x->rec = on ? x->rec | XR_STEP : x->rec & ~XR_STEP;
}
/* REC, PLAY and STOP pressed with no trig held, SCALE up and FUNCTION up. */
static void xr_key(Extra *x, int b) {
   if (b == XB_REC) {
      if (!x->down[XB_STOP]) xr_step(x, false);
      else { xr_grid(x, false); xr_step(x, true); }
      if (x->rec & XR_LIVE) { xr_live(x, false); xr_grid(x, true); }
      else xr_grid(x, !(x->rec & XR_GRID));
   } else if (b == XB_PLAY) {
      xr_step(x, false);
      if (x->down[XB_REC]) { xr_live(x, true); xr_grid(x, false); mx_ask(x, MXQ_START, 0, 0, 0); }
      else if (x->rec & XR_LIVE) xr_live(x, false);
      else mx_ask(x, x->down[XB_STOP] ? MXQ_RESTART : MXQ_PLAY, 0, 0, 0);
   } else {
      mx_ask(x, MXQ_STOP, 0, 0, mx_top(x) == W_SONG_TRN || mx_top(x) == W_SONG_XTRA);
      xr_live(x, false);
      if (x->down[XB_REC]) { xr_grid(x, false); xr_step(x, true); } else xr_step(x, false);
   }
}

/* ---- STEP RECORDING ------------------------------------------------------------------------------------------------ */

static void st_move(Extra *x, int by) {   /* 0x247610: the cursor, round the pattern; the track page follows */
   const int n = pat_length(gr_pat(x));
   x->cursor = ((x->cursor + by) % n + n) % n;
   x->spage = x->cursor / 16;
}
/* A note played (0x247434) and let go (0x24799e). The first key makes the cursor's step a trig with that note and no
 * locks, more keys held with it its chord; with a TRIG key held only the note changes. When the last key goes the cursor
 * moves on. */
static void st_note(Extra *x, int t, int key, bool on) {   /* t from 8 up: a MIDI track */
   MtPattern *q = t >= 8 ? &x->mpat[t - 8][mx_pattern_now(x)] : pat_shown(mx_tr(x, t));
   if (t >= 8) atomic_store_explicit(&q->length, (int8_t)pat_length(pat_shown(mx_tr(x, 0))), memory_order_relaxed);
   if (x->cursor >= pat_length(q)) x->cursor = 0;
   const int s = x->cursor;
   if (!on) {
      if (x->st_keys > 0) --x->st_keys;
      if (x->st_keys) return;
      if (x->st_trigs) x->st_trigs = -1; else { x->st_open = false; x->chord_at = 0; st_move(x, 1); }   /* 0x21c848 */
      return;
   }
   if (!x->st_keys) {
      x->st_open = false;   /* the first key: the cursor's step on the small keyboard, anew (0x21c848, 0x21d6a6) */
      const bool pitched = gr_note(x, q, s, 0) >= 0;
      gr_no_notes(x, q, s);
      if (!x->st_trigs) { gr_no_locks(q, s); gr_add(q, s, GR_ALL); gr_remove(q, s, GR_OFF); }
      else if (!pitched && !(pat_bits(q, s) & GR_ANY)) gr_add(q, s, GR_NONE);
   }
   if (!gr_append(x, q, s, key)) mx_message(x, x->midi ? "MIDI-NOTE MEMORY FULL" : "NOTE MEMORY FULL");
   ++x->st_keys;
   gr_show(x);
   if (t >= 8) su_state_changed(mx_su(x), "Step"); else mt_ui_pattern_changed(&mx_tr(x, t)->plugin, "Step");
}
/* ENTER/YES empties the cursor's step, EXIT/NO makes it a NOTE OFF; the cursor moves on (0x24771c, 0x247826). */
static void st_clear(Extra *x, bool off) {
   MtPattern *q = gr_pat(x);
   const int s = x->cursor;
   gr_no_notes(x, q, s);
   gr_no_locks(q, s);
   gr_remove(q, s, GR_ANY);
   if (off) gr_add(q, s, GR_OFF);
   st_move(x, 1);
   gr_changed(x, "Step");
}
/* A TRIG key in STEP RECORDING puts the cursor on its step (0x2436b2); with FUNCTION it plays its note. */
static void st_trig(Extra *x, int key, bool down) {
   if (!down) {
      if (x->st_trigs > 0) --x->st_trigs; else x->st_trigs = 0;
      if (!x->st_trigs && !x->st_keys) { x->st_open = false; x->chord_at = 0; }   /* the last one, with no key down: the small keyboard goes (0x247332; seen on the unit) */
      return;
   }
   const int n = pat_length(gr_pat(x)), s = 16 * x->spage + key;
   x->cursor = s < n ? s : n - 1;
   ++x->st_trigs;
}
static bool st_button(Extra *x, int b, bool down) {
   if (!(x->rec & XR_STEP) || x->held_step >= 0) return false;
   /* With a key down or a TRIG key held (0x243710) the arrows edit the cursor's step as a held trig's: LEFT and RIGHT its
    * note or the chord list's entry (0x21cdac), and with the small keyboard there UP and DOWN the row or the list's
    * cursor (0x21cbe6), ENTER/YES into the list (0x21cad8), EXIT/NO the entry out (0x21d714). */
   const bool edit = x->st_keys || x->st_trigs, list = edit && x->st_open;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_YES && b != XB_NO && !(list && (b == XB_UP || b == XB_DOWN))) return false;
   if (!down) return true;
   if (edit && (b == XB_LEFT || b == XB_RIGHT)) { if (!x->st_open) gr_show(x); gr_sideways(x, b == XB_RIGHT ? 1 : -1); gr_show(x); }
   else if (list && (b == XB_UP || b == XB_DOWN)) gr_updown(x, b == XB_UP ? 1 : -1);
   else if (list && b == XB_YES) gr_yes(x);
   else if (list) gr_no(x, true);
   else if (b == XB_LEFT || b == XB_RIGHT) st_move(x, b == XB_RIGHT ? 1 : -1);
   else st_clear(x, b == XB_NO);
   if (list) gr_show(x);
   return true;
}
static void st_leds(const Extra *x, uint8_t *led) {
   const MtPattern *q = gr_pat(x);
   for (int i = 0; i < 16; ++i) {
      const int s = 16 * x->spage + i;
      if (s >= pat_length(q)) continue;
      const unsigned bits = pat_bits(q, s);
      int v = bits & GR_OFF ? 3 : 0;
      if (x->trigsel == 3 ? (bits & GR_TRIG) == GR_TRIG : bits >> x->trigsel & 1) v = 1;
      if (s == x->cursor && fmod(x->now, 0.3) < 0.15) v = 2;
      led[XL_TRIG1 + i] = (uint8_t)v;
   }
}

/* ---- notes that came in, and the steps passed, on the editor's tick ---------------------------------------------- */

static void xr_tick(Extra *x) {
   for (uint32_t tail = atomic_load_explicit(&x->in_tail, memory_order_relaxed); tail != atomic_load_explicit(&x->in_head, memory_order_acquire); atomic_store_explicit(&x->in_tail, ++tail, memory_order_release)) {
      const uint32_t e = atomic_load_explicit(&x->in[tail % MX_QUEUE], memory_order_relaxed);
      const int at = (int)(e >> 16 & 15), t = at & 7, key = (int)(e >> 8 & 0x7f), vel = (int)(e & 0x7f);   /* from 8 up: a MIDI track's key */
      if (t >= SU_TRACKS) continue;
      const int before = x->in_down[t];
      x->in_down[t] = vel ? before + 1 : before > 0 ? before - 1 : 0;
      if ((at >= 8) != x->midi) { if (at >= 8 && (x->rec & XR_LIVE)) su_state_changed(mx_su(x), "Record"); continue; }   /* the other kind of track than the one the panel edits */
      if (at >= 8 && (x->rec & XR_LIVE)) su_state_changed(mx_su(x), "Record");
      if ((x->rec & XR_GRID) && x->held_step >= 0 && t == x->track && vel) {   /* a held trig takes the note (0x24c3fa) */
         MtPattern *q = gr_pat(x);
         if (!before) gr_no_notes(x, q, x->held_step);
         if (!gr_append(x, q, x->held_step, key)) mx_message(x, x->midi ? "MIDI-NOTE MEMORY FULL" : "NOTE MEMORY FULL");
         x->drop = 0;
         gr_show(x);
         gr_changed(x, "Note");
      } else if (x->rec & XR_STEP) st_note(x, at, key, vel != 0);
   }
   /* LIVE RECORDING with EXIT/NO held (0x2310c0): each step passed loses the trigs TRIG SELECT shows, its NOTE OFF and its locks */
   const Plugin *p = mx_tr(x, x->track);
   const int step = atomic_load_explicit(&p->ui.rec_step, memory_order_relaxed);
   if ((x->rec & XR_LIVE) && x->down[XB_NO] && atomic_load(&x->run_pub) == 1) {
      MtPattern *q = gr_pat(x);
      const int n = pat_length(q);
      bool any = false;
      for (int s = x->erase_from < 0 || x->erase_from >= n ? step : (x->erase_from + 1) % n, k = 0; k < n; s = (s + 1) % n, ++k) {
         any |= (pat_bits(q, s) & GR_ANY) != 0;
         gr_remove(q, s, (x->trigsel == 3 ? GR_ANY : 1u << x->trigsel) | GR_OFF);
         gr_no_locks(q, s);
         if (s == step) break;
      }
      x->erase_from = step;
      if (any) atomic_store_explicit(&mx_tr(x, x->track)->rec_edited, true, memory_order_relaxed);
   } else x->erase_from = -1;
   if ((x->rec & XR_LIVE) && !atomic_load_explicit(&p->ui.rec, memory_order_relaxed)) xr_live(x, false);   /* the sequencer stopped: the pass is over */
}
