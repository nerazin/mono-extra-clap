/* mono_extra_mseq.h - Mono Extra: MIDI SEQ mode, the six MIDI tracks. Their steps are kept as a track's are (a
 * pattern of masks, a note with its chord, locks), so that GRID RECORDING edits them with the same keys; a step's AMP
 * trig is the MIDI track's NOTE trig, its trigless trig a step that only locks, and the first eight locks are the
 * MIDI page's parameters. Those parameters are the kit's page 7 of the track (LEN, VEL, PB, PCHG, CC 1-4), the
 * channel and the four controllers' numbers the GLOBAL slot's (MIDISEQ SET). Part of mono_extra_unit.h.
 *
 * The playing is the OS's (the step routine's branch for tracks 6-11, 0x234062, and the MIDI part of the clock routine
 * 0x23901e, read in lab/extra/leads_midi_global.md and checked against the unit's MIDI out): a NOTE step sends its notes
 * with VEL (its lowest bit set) and ends them LEN + 1 clocks later (127: never), a NOTE OFF step ends them at once; the
 * other parameters go out when they change: PB as a bend, PCHG - 1 as a program change, each CC as its controller or as
 * channel pressure. A lock holds from its step to the next step with a trig that does not lock the parameter.
 * shortcut: the MIDI tracks' arpeggiators, their slides and the LFOs' MIDI page are not built; a step has six notes
 * at most (the unit's list holds 400 for the pattern).
 * SPDX-License-Identifier: GPL-3.0-only */

static int ms_kit(const Super *u, int m, int i) { return u->kit_now[XK_PAGES + XK_PER * m + 56 + i] & 127; }
static const uint8_t *ms_slot(const Extra *x) { return x->glob[atomic_load_explicit(&x->live, memory_order_relaxed) & 7]; }
static int ms_ch(const Extra *x, int m) { return ms_slot(x)[G_MIDI_CH + m] & 15; }

static int mx_ms_lock(const Super *u, int k, int m, int i, int step) { return atomic_load_explicit(&u->extra->mpat[m][k].lock[step][i], memory_order_relaxed); }

/* ---- the playing, on the audio thread -------------------------------------------------------------------------------- */

static void ms_notes_off(Extra *x, Super *u, int m) {
   MsTrack *t = &x->ms[m];
   for (int n = 0; n < 128; ++n) if (t->on[n]) { t->on[n] = 0; mx_out(u, 3, 0x90 | ms_ch(x, m), n, 0); }
   t->len = 0;
}
/* A parameter that is a message, sent when it is not what was last sent (0x2487d6); and all of them, as a trig sends them. */
static void ms_param(Extra *x, Super *u, int m, int i) {
   MsTrack *t = &x->ms[m];
   const int ch = ms_ch(x, m), v = t->state[i] == -2 ? t->cur[i] : ms_kit(u, m, i);
   if (i < MS_PB || v == t->sent[i]) return;
   t->sent[i] = (int16_t)v;
   if (i == MS_PB) mx_out(u, 3, 0xe0 | ch, 0, v);
   else if (i == MS_PCHG) { if (v > 0) mx_out(u, 2, 0xc0 | ch, v - 1, 0); }
   else {
      const int cc = ms_slot(x)[G_MIDI_CC + 4 * m + i - MS_CC];
      if (cc == 0xff) mx_out(u, 2, 0xd0 | ch, v, 0); else mx_out(u, 3, 0xb0 | ch, cc & 127, v);
   }
}

/* A note as the track sends it (0x23901e): moved by the track's and the pattern's transposes and a song row's, to its
 * scale, and by a played sequence's transpose unless the track is FIX. -1: out of the keyboard. */
static int ms_moved(const Extra *x, const Super *u, int k, int m, int note) {
   const int scale = atomic_load_explicit(&x->mset[k][m][MS_SCALE], memory_order_relaxed), key = atomic_load_explicit(&x->mset[k][m][MS_KEY], memory_order_relaxed);
   int n = note + atomic_load_explicit(&x->mset[k][m][MS_TR], memory_order_relaxed) + x->sg_mtr[m];
   if (scale != M6_SCALE_FIX) n += u->cpu.tr_pat + u->cpu.tr_song + x->ss_mtr;
   if (scale == M6_SCALE_MAJ || scale == M6_SCALE_MIN) {
      const int at = n + (scale == M6_SCALE_MAJ ? 12 : 21) - key;
      if (at < 0) return -1;
      n -= 0x54a >> at % 12 & 1;
   }
   return n < 0 || n > 127 ? -1 : n;
}
/* A step of MIDI track m in pattern k. */
static void ms_step(Extra *x, Super *u, int m, int k, int step) {
   MsTrack *t = &x->ms[m];
   if ((atomic_load_explicit(&x->midi_mute, memory_order_relaxed) | atomic_load_explicit(&x->sg_midi, memory_order_relaxed)) >> m & 1) return;
   const MtPattern *q = &x->mpat[m][k];
   const unsigned bits = pat_bits(q, step);
   bool locked = false;
   for (int i = 0; i < MS_PARAMS; ++i) {
      const int l = atomic_load_explicit(&q->lock[step][i], memory_order_relaxed);
      if (l >= 0) { t->state[i] = (int8_t)l; locked = true; }
   }
   if (!(bits & (MT_TRIG_AMP | MT_TRIG_OFF | MT_TRIG_NONE)) && !locked) return;
   bool moved[MS_PARAMS] = {false};   /* a lock came into force, or one that was is over (0x233eae, and the clock routine's part) */
   for (int i = 0; i < MS_PARAMS; ++i) {
      if (t->state[i] >= 0) { t->cur[i] = (uint8_t)t->state[i]; t->state[i] = -2; moved[i] = true; }
      else if (t->state[i] == -2 && (bits & (MT_TRIG_AMP | MT_TRIG_OFF | MT_TRIG_NONE))) { t->state[i] = -1; moved[i] = true; }
   }
   if (bits & MT_TRIG_AMP) {
      const int vel = (t->state[MS_VEL] == -2 ? t->cur[MS_VEL] : ms_kit(u, m, MS_VEL)) | 1, len = t->state[MS_LEN] == -2 ? t->cur[MS_LEN] : ms_kit(u, m, MS_LEN);
      for (int c = 0; c <= UI_CHORD; ++c) {
         const int raw = c ? atomic_load_explicit(&q->chord[step][c - 1], memory_order_relaxed) : atomic_load_explicit(&q->pitch[step], memory_order_relaxed);
         if (raw == UI_NO_PITCH) break;
         const int n = ms_moved(x, u, k, m, raw);
         if (n < 0) break;
         if (t->on[n]) mx_out(u, 3, 0x90 | ms_ch(x, m), n, 0);   /* a note still sounding is let go first */
         mx_out(u, 3, 0x90 | ms_ch(x, m), n, vel);
         t->on[n] = 1;
      }
      t->len = (int8_t)(len + 1);   /* a count of clocks; LEN 127 gives -128, which never ends */
   } else if (bits & MT_TRIG_OFF) ms_notes_off(x, u, m);
   for (int i = MS_PB; i < MS_PARAMS; ++i) if (moved[i] || i == MS_PCHG) ms_param(x, u, m, i);   /* PCHG is looked at each time; the others go out only with a lock */
}
/* The sequencer stops or pauses: the notes end. A lock in force stays so until the track's next trig (seen on the unit). */
static void ms_stop(Extra *x, Super *u) {
   for (int m = 0; m < SU_TRACKS; ++m) { ms_notes_off(x, u, m); x->ms[m].late = -1; }
}
/* Each clock of the first of the tracks (seq_run): the notes' lengths run down; step: the step that begins, -1 none.
 * A step in the track's swing track waits the pattern's amount, as a track's does. */
static void mx_ms_clock(void *super, const Plugin *s, int64_t c, int step) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x || s != ss_lead(u)) return;
   const int k = s->seq.pat, amount = atomic_load_explicit(&u->scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   for (int m = 0; m < SU_TRACKS; ++m) {
      MsTrack *t = &x->ms[m];
      if (t->len && --t->len == 0) ms_notes_off(x, u, m);
      if (step < 0) continue;
      if (t->late >= 0) { const int was = t->late; t->late = -1; ms_step(x, u, m, k, was); }
      if (amount && (atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed) >> step & 1)) { t->late = step; t->late_at = (double)c + amount / 50.0 * mt_clocks[s->seq.speed]; }
      else ms_step(x, u, m, k, step);
   }
}
static void mx_ms_late(void *super, const Plugin *s, double pos) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x || s != ss_lead(u)) return;
   for (int m = 0; m < SU_TRACKS; ++m) {
      MsTrack *t = &x->ms[m];
      if (t->late >= 0 && pos >= t->late_at) { const int step = t->late; t->late = -1; ms_step(x, u, m, s->seq.pat, step); }
   }
}

/* ---- MIDI SEQ mode on the panel (main thread) ------------------------------------------------------------------- */

static const char *const ms_name[MS_PARAMS] = {"LEN", "VEL", "PB", "PCHG", "CC 1", "CC 2", "CC 3", "CC 4"};
static uint8_t *ms_byte(Extra *x, int m, int i) { return &mx_su(x)->kit_now[XK_PAGES + XK_PER * m + 56 + i]; }
static void ms_value_text(int i, int v, char *out, size_t cap) {
   if (i == MS_LEN && v == 6) snprintf(out, cap, "1/16");
   else if (i == MS_LEN && v == 127) snprintf(out, cap, "INF");
   else if (i == MS_PCHG && v == 0) snprintf(out, cap, "OFF");
   else snprintf(out, cap, "%d", i == MS_PB ? v - 64 : i == MS_PCHG ? v - 1 : v);   /* the bend from its middle, the program as it is sent */
}
/* A knob of the MIDI page: with a trig held its lock on that step, else the kit's value, which goes out at once. */
static void ms_turn(Extra *x, int k, int clicks) {
   const int m = x->track;
   if (x->held_step >= 0) {
      MtPattern *q = gr_pat(x);
      const int now = atomic_load_explicit(&q->lock[x->held_step][k], memory_order_relaxed);
      atomic_store_explicit(&q->lock[x->held_step][k], (int8_t)clamp((now >= 0 ? now : *ms_byte(x, m, k)) + clicks, 0, 127), memory_order_relaxed);
      x->drop = 0;
      gr_changed(x, "Lock");
      return;
   }
   *ms_byte(x, m, k) = (uint8_t)clamp(*ms_byte(x, m, k) + clicks, 0, 127);
   mx_ask(x, MXQ_MPARAM, m, k, 0);
   x->shown_until[k] = x->now + 3.0;
   su_state_changed(mx_su(x), "MIDI Track");
}
static void ms_draw_cell(Extra *x, uint8_t *l, int k) {
   const int m = x->track, x0 = 47 + 20 * (k & 3), cx = x0 + 10, top = k < 4 ? 2 : 34, cy = k < 4 ? 22 : 53;
   const int lock = x->held_step >= 0 ? atomic_load_explicit(&gr_pat(x)->lock[x->held_step][k], memory_order_relaxed) : -1;
   const int v = lock >= 0 ? lock : *ms_byte(x, m, k) & 127;
   char text[12];
   xd_tiny_mid(l, 2 * cx, top, ms_name[k], 1);
   ms_value_text(k, v, text, sizeof text);
   if (k == MS_LEN || k == MS_PCHG) {   /* a box in place of a dial, the value always written */
      xf_frame(l, cx - 7, cy - 8, 15, 9, 1);
      for (int i = 0; i < 5; ++i) xf_pixel(l, cx - 4 + 2 * i, cy - 6, 1);
      xf_pixel(l, cx - 5, cy - 5, 1); xf_pixel(l, cx + 5, cy - 5, 1);
      xd_tiny_mid(l, 2 * cx, cy + (k < 4 ? 4 : 5), text, 1);
   } else {
      xf_pixel(l, cx, cy - 7, 1);
      xd_dial(l, cx, cy, v);
      if (x->now < x->shown_until[k] || lock >= 0) { xf_fill(l, cx - 8, cy + 6, 17, 6, 0); xd_tiny_mid(l, 2 * cx, cy + 7, text, 1); }
   }
   if (lock >= 0) xf_invert(l, cx - 8, cy - 6, 17, k < 4 ? 19 : 16);
}
/* A TRIG key as a key of the keyboard: its note on the track's channel (0x24c3fa passes it on, source 0x20 + the track). */
static void ms_trig_play(Extra *x, int i, bool down) {
   if (down) {
      x->trig_key[i] = (int8_t)clamp(12 * x->octave + i, 0, 127);
      x->trig_track[i] = (int8_t)x->track;
      mx_ask(x, MXQ_MIDI, 0x90 | ms_ch(x, x->track), x->trig_key[i], x->down[XB_FUNCTION] ? 127 : 80);
   } else if (x->trig_key[i] >= 0) {
      mx_ask(x, MXQ_MIDI, 0x90 | ms_ch(x, x->trig_track[i]), x->trig_key[i], 0);
      x->trig_key[i] = -1;
   }
}
/* FUNCTION + TRIG SELECT (0x2165e2): into the mode, on its MIDI page unless an LFO's is shown, and out again. */
static void ms_mode(Extra *x, bool on) {
   if (on == x->midi) return;
   gr_let_go(x);
   mx_win_shut(x);
   x->midi = on;
   const int t = x->track;   /* the mode has a track in focus of its own (seen on the unit) */
   x->track = x->track_other;
   x->track_other = t;
   if (on) { x->page_norm = x->page; if (x->page < 4) x->page = MS_PAGE; }
   else if (x->page == MS_PAGE) x->page = x->page_norm < 4 ? x->page_norm : 0;
}
/* A pattern's MIDI tracks into its image as the unit keeps them, for the lab's comparison: the NOTE, NOTE OFF and
 * lock-only masks, the swing tracks, the notes' list in the order of steps then tracks, and its count. */
static void ms_image(const Extra *x, int k, uint8_t *b) {
   int n = 0;
   for (int m = 0; m < SU_TRACKS; ++m) {
      const MtPattern *q = &x->mpat[m][k];
      const uint64_t note = pat_mask(q, 0), off = pat_mask(q, 3), none = pat_mask(q, 4);   /* a NOTE step has the lock-only bit too (seen on the unit) */
      mx_put_mask(b + 0xc0 + 8 * m, note);
      mx_put_mask(b + 0xf0 + 8 * m, off);
      mx_put_mask(b + 0x180 + 8 * m, none);
      mx_put_mask(b + 0x210 + 8 * m, atomic_load_explicit(&x->mslide[k][m], memory_order_relaxed));
      mx_put_mask(b + XP_MIDI_SWING + 8 * m, atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed));
   }
   for (int s = 0; s < MT_STEPS; ++s)
      for (int m = 0; m < SU_TRACKS; ++m) {
         const MtPattern *q = &x->mpat[m][k];
         if (!(pat_mask(q, 0) >> s & 1)) continue;
         for (int c = 0; c <= UI_CHORD && n < 400; ++c) {
            const int raw = c ? atomic_load_explicit(&q->chord[s][c - 1], memory_order_relaxed) : atomic_load_explicit(&q->pitch[s], memory_order_relaxed);
            if (raw == UI_NO_PITCH) break;
            const int e = s | m << 6 | raw << 9;
            b[0x14d8 + 2 * n] = (uint8_t)(e >> 8);
            b[0x14d8 + 2 * n++ + 1] = (uint8_t)e;
         }
      }
   memset(b + 0x14d8 + 2 * n, 0xff, (size_t)(2 * (400 - n)));   /* the rest of the list, as the unit has it */
   b[0x552] = (uint8_t)(n >> 8);
   b[0x553] = (uint8_t)n;
}

/* ---- the MIDI tracks in the state: a record for each track of a pattern that has anything, then 0xff ------------------- */

enum { MS_RECORD = 2 + 8 * (UI_MASKS + 2) + MS_SET + MT_STEPS * (1 + UI_CHORD + MS_PARAMS) };
static bool ms_has(const Extra *x, int k, int m) {
   const MtPattern *q = &x->mpat[m][k];
   for (int i = 0; i < UI_MASKS; ++i) if (pat_mask(q, i)) return true;
   for (int i = 0; i < MS_SET; ++i) if (atomic_load_explicit(&x->mset[k][m][i], memory_order_relaxed)) return true;
   return atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed) != 0xaaaaaaaaull || atomic_load_explicit(&x->mslide[k][m], memory_order_relaxed) != 0;
}
static uint32_t ms_state_size(const Extra *x) {
   uint32_t n = 1;
   for (int k = 0; k < UI_PATTERNS; ++k) for (int m = 0; m < SU_TRACKS; ++m) if (ms_has(x, k, m)) n += MS_RECORD;
   return n;
}
static uint8_t *ms_state_put(const Extra *x, uint8_t *w) {
   for (int k = 0; k < UI_PATTERNS; ++k)
      for (int m = 0; m < SU_TRACKS; ++m) {
         const MtPattern *q = &x->mpat[m][k];
         if (!ms_has(x, k, m)) continue;
         *w++ = (uint8_t)k;
         *w++ = (uint8_t)m;
         for (int i = 0; i < UI_MASKS; ++i, w += 8) mx_put_mask(w, pat_mask(q, i));
         mx_put_mask(w, atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed));
         mx_put_mask(w + 8, atomic_load_explicit(&x->mslide[k][m], memory_order_relaxed));
         w += 16;
         for (int i = 0; i < MS_SET; ++i) *w++ = (uint8_t)atomic_load_explicit(&x->mset[k][m][i], memory_order_relaxed);
         for (int s = 0; s < MT_STEPS; ++s) {
            *w++ = atomic_load_explicit(&q->pitch[s], memory_order_relaxed);
            for (int c = 0; c < UI_CHORD; ++c) *w++ = atomic_load_explicit(&q->chord[s][c], memory_order_relaxed);
            for (int i = 0; i < MS_PARAMS; ++i) *w++ = (uint8_t)atomic_load_explicit(&q->lock[s][i], memory_order_relaxed);
         }
      }
   *w++ = 0xff;
   return w;
}
/* Do the n bytes at r hold whole records and their end? */
static bool ms_state_whole(const uint8_t *r, uint32_t n) {
   uint32_t at = 0;
   while (at < n && r[at] != 0xff) {
      if (r[at] >= UI_PATTERNS || at + MS_RECORD > n || r[at + 1] >= SU_TRACKS) return false;
      at += MS_RECORD;
   }
   return at < n;
}
static void ms_state_take(Extra *x, const uint8_t *r) {
   for (int k = 0; k < UI_PATTERNS; ++k)
      for (int m = 0; m < SU_TRACKS; ++m) {
         pat_clear(&x->mpat[m][k]);
         atomic_store(&x->mswing[k][m], 0xaaaaaaaaull);
         atomic_store(&x->mslide[k][m], 0);
         for (int i = 0; i < MS_SET; ++i) atomic_store(&x->mset[k][m][i], 0);
      }
   for (; *r != 0xff; ) {
      const int k = r[0], m = r[1];
      MtPattern *q = &x->mpat[m][k];
      r += 2;
      for (int i = 0; i < UI_MASKS; ++i, r += 8) atomic_store(&q->mask[i], mx_mask(r));
      atomic_store(&x->mswing[k][m], mx_mask(r));
      atomic_store(&x->mslide[k][m], mx_mask(r + 8));
      r += 16;
      for (int i = 0; i < MS_SET; ++i) atomic_store(&x->mset[k][m][i], (int8_t)*r++);
      for (int s = 0; s < MT_STEPS; ++s) {
         atomic_store(&q->pitch[s], *r++);
         for (int c = 0; c < UI_CHORD; ++c) atomic_store(&q->chord[s][c], *r++);
         for (int i = 0; i < MS_PARAMS; ++i) { const int8_t v = (int8_t)*r++; atomic_store(&q->lock[s][i], (int8_t)(v < 0 ? -1 : v)); }
      }
   }
}
