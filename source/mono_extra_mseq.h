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
 * shortcut: the LFOs' MIDI page (an LFO moving PB or a CC) is not built; a step has six notes at most (the unit's list
 * holds 400 for the pattern); LIVE and STEP RECORDING take no MIDI track's notes.
 * SPDX-License-Identifier: GPL-3.0-only */

static int ms_kit(const Super *u, int m, int i) { return u->kit_now[XK_PAGES + XK_PER * m + 56 + i] & 127; }
static const uint8_t *ms_slot(const Extra *x) { return x->glob[atomic_load_explicit(&x->live, memory_order_relaxed) & 7]; }
static int ms_ch(const Extra *x, int m) { return ms_slot(x)[G_MIDI_CH + m] & 15; }

static int mx_ms_lock(const Super *u, int k, int m, int i, int step) { return atomic_load_explicit(&u->extra->mpat[m][k].lock[step][i], memory_order_relaxed); }

/* ---- the playing, on the audio thread -------------------------------------------------------------------------------- */

/* What the arpeggiators' handler says, out of MIDI: a note-on with the track's VEL, a note-off. */
static void ms_deliver(Extra *x, Super *u, const M6Msg *msg, int n) {
   for (int i = 0; i < n && i < M6_OUT; ++i) {
      const int m = msg[i].track % SU_TRACKS;
      if (msg[i].on > 1) continue;
      const MsTrack *t = &x->ms[m];
      mx_out(u, 3, 0x90 | ms_ch(x, m), msg[i].key & 127, msg[i].on ? (t->state[MS_VEL] == -2 ? t->cur[MS_VEL] : ms_kit(u, m, MS_VEL)) | 1 : 0);
   }
}
static void ms_notes_off(Extra *x, Super *u, int m) {
   MsTrack *t = &x->ms[m];
   M6Msg msg[M6_OUT];
   int k = 0;
   uint8_t order[128];
   int held = 0;
   for (int n = 0; n < 128; ++n) {   /* in the order they began */
      if (!t->on[n]) continue;
      int at = held++;
      for (; at > 0 && t->since[order[at - 1]] > t->since[n]; --at) order[at] = order[at - 1];
      order[at] = (uint8_t)n;
   }
   for (int i = 0; i < held; ++i) {
      const int n = order[i];
      if (t->on[n] == 1) mx_out(u, 3, 0x90 | ms_ch(x, m), n, 0);
      else { k = m6_note(x->mcpu, m, n, 0, M6_SRC_SEQ, msg, k); if (k > M6_OUT - 8) { ms_deliver(x, u, msg, k); k = 0; } }
      t->on[n] = 0;
   }
   ms_deliver(x, u, msg, k);
   t->len = 0;
}
/* The pattern's arpeggiator settings of the MIDI tracks into their handler, as the window's setter and a pattern's
 * change put a track's there (0x232f54, 0x232ef6); then a clock of each that is on (0x231c4a).
 * shortcut: the MIDI tracks' arpeggiators run the tracks' own code (0x232386), which the OS's 0x231c4a was read to
 * resemble but was not compared with; compare them on the unit if they are found to differ. */
static void ms_arp_tick(Super *u) {
   Extra *x = u->extra;
   if (!x) return;
   MonoSixHost *c = x->mcpu;
   M6Msg msg[M6_OUT];
   int n = 0;
   const int k = ss_lead(u)->seq.pat;
   c->pattern = k;
   for (int m = 0; m < SU_TRACKS; ++m) {
      M6ArpSet v = {0};
      const _Atomic int8_t *a = x->mset[k][m] + MS_ARP;
      v.mode = atomic_load_explicit(&a[A_MODE], memory_order_relaxed);
      v.speed = atomic_load_explicit(&a[A_SPD], memory_order_relaxed);
      v.play = (int8_t)(atomic_load_explicit(&a[A_PLAY], memory_order_relaxed) | atomic_load_explicit(&a[A_OJMP], memory_order_relaxed) << 3);
      v.range = atomic_load_explicit(&a[A_RNGE], memory_order_relaxed);
      v.length = (int8_t)(atomic_load_explicit(&a[A_LEN], memory_order_relaxed) + 1);
      v.trigs = 7;
      for (int i = 0; i < 16; ++i) v.step[i] = atomic_load_explicit(&x->mset[k][m][MS_RHYTHM + i], memory_order_relaxed);
      if (memcmp(&v, &c->arp_set[k][m], sizeof v)) n = m6_arp_settings(c, m, &v, msg, n);
      if (k != x->ms_pat) n = m6_arp_changed(c, m, msg, n);
      if (c->arp[m].mode) n = m6_arp_clock(c, m, msg, n);
      if (n > M6_OUT - 8) { ms_deliver(x, u, msg, n); n = 0; }
   }
   x->ms_pat = k;
   ms_deliver(x, u, msg, n);
}
/* A parameter that is a message, sent when it is not what was last sent (0x2487d6); and all of them, as a trig sends them. */
static void ms_param(Extra *x, Super *u, int m, int i) {
   MsTrack *t = &x->ms[m];
   const int ch = ms_ch(x, m), v = (t->state[i] == -2 ? t->cur[i] : ms_kit(u, m, i)) + t->lfo[i];   /* the lock or the kit's value, and an LFO's part */
   /* The MIDI layer uses the last source for a slot. Out-of-range values
    * are suppressed by the sender, so never draw a clipped audio sum here. */
   const bool valid = i >= MS_PB && v >= 0 && v <= 127 && (i != MS_PCHG || v);
   atomic_store_explicit(&t->motion[i], valid ? 0x4000 | ((v - t->lfo[i]) << 7) | v : 0, memory_order_relaxed);
   if (i < MS_PB || v < 0 || v > 127 || v == t->sent[i]) return;
   t->sent[i] = (int16_t)v;
   if (i == MS_PB) mx_out(u, 3, 0xe0 | ch, 0, v);
   else if (i == MS_PCHG) { if (v > 0) mx_out(u, 2, 0xc0 | ch, v - 1, 0); }
   else {
      const int cc = ms_slot(x)[G_MIDI_CC + 4 * m + i - MS_CC];
      if (cc == 0xff) mx_out(u, 2, 0xd0 | ch, v, 0); else mx_out(u, 3, 0xb0 | ch, cc & 127, v);
   }
}

/* An LFO whose PAGE is MIDI moves a parameter of the MIDI track with its track's number (the clock routine 0x23901e, each
 * MIDI clock, not in POLY): the LFO's value in a knob's steps (the third byte of its accumulator, 0x1001234) is the DEST
 * parameter's second layer, and while it is not zero the parameter is sent whenever the sum is new. The layer keeps its
 * last value when the LFO's PAGE moves away, as the OS's does. */
static void ms_lfo_tick(Super *u) {
   Extra *x = u->extra;
   if (u->poly) return;
   for (int m = 0; m < SU_TRACKS; ++m) {
      const Plugin *s = u->track[m];
      bool due[MS_PARAMS] = {false};
      for (int k = 0; k < 3; ++k) {
         if ((int)lrint(value(s, P_LFO + 8 * k + L_PAGE)) != 8) continue;
         const int dest = (int)lrint(value(s, P_LFO + 8 * k + L_DEST)) & 7, v = (int8_t)(s->voice[0].cpu.lfo[k].acc >> 16);
         if (v) due[dest] = true;
         x->ms[m].lfo[dest] = (int8_t)v;
      }
      for (int i = 0; i < MS_PARAMS; ++i) if (due[i]) ms_param(x, u, m, i);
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
/* A step's notes in their order, into out[MS_STEP_NOTES]: its six cells, then what the pattern's list has past them. */
enum { MS_STEP_NOTES = 1 + UI_CHORD + MS_MORE };
static int ms_notes(const Extra *x, int k, int m, int s, uint8_t *out) {
   const MtPattern *q = &x->mpat[m][k];
   MsMore *o = (MsMore *)&x->mmore[k];
   int n = 0;
   while (n <= UI_CHORD && gr_cell(q, s, n) != UI_NO_PITCH) { out[n] = (uint8_t)gr_cell(q, s, n); ++n; }
   if (n <= UI_CHORD || !mo_lock(o)) return n;
   for (int j = 0; j < o->n; ++j) if ((o->e[j] & 0x1ff) == (s | m << 6)) out[n++] = (uint8_t)(o->e[j] >> 9);
   mo_unlock(o);
   return n;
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
      if (l >= 0 || (bits & (MT_TRIG_AMP | MT_TRIG_OFF | MT_TRIG_NONE)))
         atomic_store_explicit(&t->active[i], (int8_t)l, memory_order_relaxed);
   }
   if (!(bits & (MT_TRIG_AMP | MT_TRIG_OFF | MT_TRIG_NONE)) && !locked) return;
   bool moved[MS_PARAMS] = {false};   /* a lock came into force, or one that was is over (0x233eae, and the clock routine's part) */
   for (int i = 0; i < MS_PARAMS; ++i) {
      if (t->state[i] >= 0) { t->cur[i] = (uint8_t)t->state[i]; t->state[i] = -2; moved[i] = true; }
      else if (t->state[i] == -2 && (bits & (MT_TRIG_AMP | MT_TRIG_OFF | MT_TRIG_NONE))) { t->state[i] = -1; moved[i] = true; }
   }
   if (bits & MT_TRIG_AMP) {
      const int vel = (t->state[MS_VEL] == -2 ? t->cur[MS_VEL] : ms_kit(u, m, MS_VEL)) | 1, len = t->state[MS_LEN] == -2 ? t->cur[MS_LEN] : ms_kit(u, m, MS_LEN);
      uint8_t notes[MS_STEP_NOTES];
      const int count = ms_notes(x, k, m, step, notes);
      for (int c = 0; c < count; ++c) {
         const int n = ms_moved(x, u, k, m, notes[c]);
         if (n < 0) break;
         if (x->mcpu->arp_set[k][m].mode) {   /* into the arpeggiator's list, which plays it */
            M6Msg msg[M6_OUT];
            const int div = x->mcpu->arp[m].div;   /* a MIDI track's arpeggiator counts on through a first note (seen on the unit: no note at the note's own clock) */
            if (t->on[n] != 2) ms_deliver(x, u, msg, m6_note(x->mcpu, m, n, vel, M6_SRC_SEQ, msg, 0));
            x->mcpu->arp[m].div = div;
            t->on[n] = 2;
            t->since[n] = ++t->stamp;
            continue;
         }
         if (t->on[n]) mx_out(u, 3, 0x90 | ms_ch(x, m), n, 0);   /* a note still sounding is let go first */
         mx_out(u, 3, 0x90 | ms_ch(x, m), n, vel);
         t->on[n] = 1;
         t->since[n] = ++t->stamp;
      }
      t->len = (int8_t)(len + 1);   /* a count of clocks; LEN 127 gives -128, which never ends */
   } else if (bits & MT_TRIG_OFF) ms_notes_off(x, u, m);
   for (int i = MS_PB; i < MS_PARAMS; ++i) if (moved[i] || i == MS_PCHG) ms_param(x, u, m, i);   /* PCHG is looked at each time; the others go out only with a lock */
   if (atomic_load_explicit(&x->mslide[k][m], memory_order_relaxed) >> step & 1)   /* a step of the slide track: its locks move on to their next values, as a track's (mt_slide_set) */
      for (int i = 0; i < MS_PARAMS; ++i) {
         int8_t column[MT_STEPS];
         if (i == MS_PCHG || atomic_load_explicit(&q->lock[step][i], memory_order_relaxed) < 0) continue;   /* a program change does not slide (the manual) */
         for (int s = 0; s < MT_STEPS; ++s) column[s] = atomic_load_explicit(&q->lock[s][i], memory_order_relaxed);
         mt_slide_set(&t->slide[i], column, step, pat_length(&u->track[0]->ui.pat[k]), mt_clocks[ss_lead(u)->seq.speed],
                      atomic_load_explicit(&u->scene[k][SU_SCENE_V10 - 1], memory_order_relaxed), atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed));
      }
}
/* The sequencer stops or pauses: the notes end. A lock in force stays so until the track's next trig (seen on the unit). */
static void ms_stop(Extra *x, Super *u) {
   M6Msg msg[M6_OUT];
   for (int m = 0; m < SU_TRACKS; ++m) {
      ms_notes_off(x, u, m);
      x->ms[m].late = -1;
      memset(x->ms[m].slide, 0, sizeof x->ms[m].slide);
      ms_deliver(x, u, msg, m6_arp_quiet(x->mcpu, m, msg, 0));   /* the arpeggiator as a stop leaves it (0x22fa14) */
      m6_arp_reset(x->mcpu, m);
   }
}
/* A key of a MIDI track: from outside on its channel (0x24c3fa), or a TRIG key in MIDI SEQ mode. It goes out on the
 * channel, or into the track's arpeggiator; the main thread is told (a held trig in GRID RECORDING takes the note, STEP
 * RECORDING writes it); and LIVE RECORDING writes it on the step being recorded, as a track's note (0x2387e2).
 * Not compared with the unit: its routine for a MIDI track's recorded note (0x23ca80) was not read. */
static void ms_key(Extra *x, Super *u, int m, int key, int vel) {
   M6Msg msg[M6_OUT];
   const Plugin *lead = ss_lead(u);
   /* a held trig of this track takes the key in GRID RECORDING: it is not sent on, nor to the arpeggiator (0x24c3fa);
      nor is a key that LIVE RECORDING writes on a step still to come, which then plays it (0x23ca80 says which; seen on the unit) */
   const bool live = vel && atomic_load_explicit(&u->track[0]->ui.rec, memory_order_relaxed) && lead->seq_clock != SEQ_STOPPED && lead->seq.rec != lead->seq.step;
   if (atomic_load_explicit(&x->grid_takes, memory_order_relaxed) == m + 9 || live) {}
   else if (x->mcpu->arp_set[lead->seq.pat][m].mode || x->mcpu->arp[m].mode) ms_deliver(x, u, msg, m6_note(x->mcpu, m, key, vel, M6_SRC_MIDI, msg, 0));
   else mx_out(u, 3, 0x90 | ms_ch(x, m), key, vel);
   const uint32_t head = atomic_load_explicit(&x->in_head, memory_order_relaxed);
   if (head - atomic_load_explicit(&x->in_tail, memory_order_acquire) < MX_QUEUE) {
      atomic_store_explicit(&x->in[head % MX_QUEUE], (uint32_t)(m + 8) << 16 | (uint32_t)key << 8 | (uint32_t)vel, memory_order_relaxed);   /* from 8 up: a MIDI track */
      atomic_store_explicit(&x->in_head, head + 1, memory_order_release);
   }
   if (!atomic_load_explicit(&u->track[0]->ui.rec, memory_order_relaxed) || lead->seq_clock == SEQ_STOPPED) return;
   MtPattern *q = &x->mpat[m][lead->seq.pat];
   const int step = lead->seq.rec;
   if (step != x->live_step) { x->live_step = step; x->live_fresh = true; }
   if (!vel) return;
   gr_add(q, step, GR_ALL);
   gr_remove(q, step, GR_OFF);
   if (x->live_fresh) { x->live_fresh = false; gr_no_notes(x, q, step); gr_set(x, q, step, 0, key); }
   else {
      bool there = false;
      for (int k = 0; gr_note(x, q, step, k) >= 0; ++k) there |= gr_note(x, q, step, k) == key;
      if (!there) gr_append(x, q, step, key);
   }
}
static bool ms_note_in(Super *u, int channel, int key, int vel) {
   Extra *x = u->extra;
   for (int m = 0; m < SU_TRACKS; ++m) if (ms_ch(x, m) == channel) { ms_key(x, u, m, key, vel); return true; }
   return false;
}
/* Each clock of the first of the tracks (seq_run); step: the step that begins, -1 none. A step in the track's swing
 * track waits the pattern's amount, as a track's does. After a track's step its notes' length runs down, a new one
 * too, so a note lasts LEN clocks; the notes that end go out behind the step's notes and ahead of its parameters
 * (measured on the unit: MIDI out with its clock ticks, LEN 0, 2, 6 and 14). */
static void mx_ms_clock(void *super, const Plugin *s, int64_t c, int step) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x || s != ss_lead(u)) return;
   const int k = s->seq.pat, amount = atomic_load_explicit(&u->scene[k][SU_SCENE_V10 - 1], memory_order_relaxed);
   for (int m = 0; m < SU_TRACKS; ++m) {
      MsTrack *t = &x->ms[m];
      for (int i = 0; i < MS_PARAMS; ++i) {   /* the slides move a clock */
         const int v = mt_slide_clock(&t->slide[i]);
         if (v < 0) continue;
         t->cur[i] = (uint8_t)(v & 127);
         t->state[i] = -2;
         atomic_store_explicit(&t->active[i], (int8_t)t->cur[i], memory_order_relaxed);
         ms_param(x, u, m, i);
      }
      int at = x->mo_n;
      if (step >= 0) {
         if (t->late >= 0) { const int was = t->late; t->late = -1; ms_step(x, u, m, k, was); }
         if (amount && (atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed) >> step & 1)) { t->late = step; t->late_at = (double)c + amount / 50.0 * mt_clocks[s->seq.speed]; }
         else ms_step(x, u, m, k, step);
      }
      if (!t->len || --t->len) continue;
      const int end = x->mo_n;
      ms_notes_off(x, u, m);
      const int ends = x->mo_n - end;
      while (at < end && (x->mo[at].b[0] & 0xf0) == 0x90) ++at;   /* past the step's notes */
      if (at < end && ends) {
         MxOut was[MX_OUT];
         memcpy(was, x->mo + at, (size_t)(end - at) * sizeof *was);
         memmove(x->mo + at, x->mo + end, (size_t)ends * sizeof *was);
         memcpy(x->mo + at + ends, was, (size_t)(end - at) * sizeof *was);
      }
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
      if (!x->kb_open) gr_show(x);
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
/* The same knob for the editor (mono_extra_draw.h). */
static void ms_cell(Extra *x, int k, XGCell *c, int v) {
   c->kind = k == MS_LEN || k == MS_PCHG ? XGC_LIST : XGC_DIAL;
   c->picture = XG_FRAME;   /* a box, as the unit draws for these two */
   c->shown = x->now < x->shown_until[k];
   c->bipolar = k == MS_PB;
   c->value = (int16_t)(v * 100);
   snprintf(c->name, sizeof c->name, "%s", ms_name[k]);
   ms_value_text(k, v, c->number, sizeof c->number);
   if (mt_ui_precise_hidden()) return;
   /* The first MIDI clock counts at the note itself. Keep the raw LEN in the
    * box and its duration underneath. INF and PCHG already say what is sent. */
   if (k == MS_LEN && v < 127) {
      snprintf(c->number, sizeof c->number, "%d", v);
      su_clock_text(mx_tr(x, x->track), v, c->precise, sizeof c->precise);
   } else if (k == MS_VEL) snprintf(c->precise, sizeof c->precise, "out %d", v | 1);
   else if (k == MS_PB) snprintf(c->precise, sizeof c->precise, "%s%.1f%%", v > 64 ? "+" : "", (v - 64) * (100.0 / 64));
   else if (k >= MS_CC && !x->song) {   /* SONG has room for only the value */
      const int cc = ms_slot(x)[G_MIDI_CC + 4 * x->track + k - MS_CC];
      if (cc == 0xff) snprintf(c->precise, sizeof c->precise, "pressure");
      else snprintf(c->precise, sizeof c->precise, "CC %d", cc & 127);
   }
}
/* A TRIG key as a key of the keyboard: its note on the track's channel (0x24c3fa passes it on, source 0x20 + the track). */
static void ms_trig_play(Extra *x, int i, bool down) {
   if (down) {
      x->trig_key[i] = (int8_t)clamp(12 * x->octave + i, 0, 127);
      x->trig_track[i] = (int8_t)x->track;
      mx_ask(x, MXQ_MNOTE, x->track, x->trig_key[i], x->down[XB_FUNCTION] ? 127 : 80);
   } else if (x->trig_key[i] >= 0) {
      mx_ask(x, MXQ_MNOTE, x->trig_track[i], x->trig_key[i], 0);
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
   const int note = x->note_n + 12 * x->note_oct;
   x->note_oct = x->note_other / 12;
   x->note_n = x->note_other % 12;
   x->note_other = note;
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
         uint8_t notes[MS_STEP_NOTES];
         if (!(pat_mask(q, 0) >> s & 1)) continue;
         const int count = ms_notes(x, k, m, s, notes);
         for (int c = 0; c < count && n < 400; ++c) {
            const int e = s | m << 6 | notes[c] << 9;
            b[0x14d8 + 2 * n] = (uint8_t)(e >> 8);
            b[0x14d8 + 2 * n++ + 1] = (uint8_t)e;
         }
      }
   for (int m = 0; m < SU_TRACKS; ++m) {   /* the transposes, then the arpeggiators (+0x4d0 PLAY and OJMP, MODE, RNGE, SPD, the rhythm track's length, the track) */
      const _Atomic int8_t *a = x->mset[k][m] + MS_ARP;
      for (int f = 0; f < 3; ++f) b[0x43a + 6 * f + m] = (uint8_t)atomic_load_explicit(&x->mset[k][m][f], memory_order_relaxed);
      b[XP_MIDI_ARP + m] = (uint8_t)(atomic_load_explicit(&a[A_PLAY], memory_order_relaxed) | atomic_load_explicit(&a[A_OJMP], memory_order_relaxed) << 3);
      b[XP_MIDI_ARP + 6 + m] = (uint8_t)atomic_load_explicit(&a[A_MODE], memory_order_relaxed);
      b[XP_MIDI_ARP + 12 + m] = (uint8_t)atomic_load_explicit(&a[A_RNGE], memory_order_relaxed);
      b[XP_MIDI_ARP + 18 + m] = (uint8_t)atomic_load_explicit(&a[A_SPD], memory_order_relaxed);
      b[XP_MIDI_ARP + 24 + m] = (uint8_t)(atomic_load_explicit(&a[A_LEN], memory_order_relaxed) + 1);
      for (int i = 0; i < 16; ++i) b[XP_MIDI_ARP + 30 + 16 * m + i] = (uint8_t)atomic_load_explicit(&x->mset[k][m][MS_RHYTHM + i], memory_order_relaxed);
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
   for (int i = 0; i < MS_SET; ++i) if (atomic_load_explicit(&x->mset[k][m][i], memory_order_relaxed) != ms_def[i]) return true;
   return atomic_load_explicit(&x->mswing[k][m], memory_order_relaxed) != 0xaaaaaaaaull || atomic_load_explicit(&x->mslide[k][m], memory_order_relaxed) != 0;
}
static uint32_t ms_state_size(const Extra *x) {
   uint32_t n = 1;
   for (int k = 0; k < UI_PATTERNS; ++k) for (int m = 0; m < SU_TRACKS; ++m) if (ms_has(x, k, m)) n += MS_RECORD;
   return n;
}
/* A MIDI track of a pattern as MS_RECORD - 2 bytes, and back; with no bytes: as a cleared pattern has it. */
static void ms_track_get(const Extra *x, int k, int m, uint8_t *w) {
   const MtPattern *q = &x->mpat[m][k];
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
static void ms_track_put(Extra *x, int k, int m, const uint8_t *r) {
   MtPattern *q = &x->mpat[m][k];
   mo_push(x, k, m, NULL, 0);   /* its notes past a step's sixth are not part of these bytes: gone, until they are put too */
   if (!r) {
      pat_clear(q);
      atomic_store(&x->mswing[k][m], 0xaaaaaaaaull);
      atomic_store(&x->mslide[k][m], 0);
      for (int i = 0; i < MS_SET; ++i) atomic_store(&x->mset[k][m][i], ms_def[i]);
      return;
   }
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
static uint8_t *ms_state_put(const Extra *x, uint8_t *w) {
   for (int k = 0; k < UI_PATTERNS; ++k)
      for (int m = 0; m < SU_TRACKS; ++m) {
         if (!ms_has(x, k, m)) continue;
         *w++ = (uint8_t)k;
         *w++ = (uint8_t)m;
         ms_track_get(x, k, m, w);
         w += MS_RECORD - 2;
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
   for (int k = 0; k < UI_PATTERNS; ++k) for (int m = 0; m < SU_TRACKS; ++m) ms_track_put(x, k, m, NULL);
   for (; *r != 0xff; r += MS_RECORD) ms_track_put(x, r[0], r[1], r + 2);
}

/* The reverse: a pattern's MIDI tracks out of its image (a pattern pasted or put back). */
static void ms_take(Extra *x, int k, const uint8_t *b) {
   int slot = 0;
   for (int m = 0; m < SU_TRACKS; ++m) mo_push(x, k, m, NULL, 0);
   for (int m = 0; m < SU_TRACKS; ++m) {
      MtPattern *q = &x->mpat[m][k];
      const uint64_t note = mx_mask(b + 0xc0 + 8 * m);
      pat_clear(q);
      for (int i = 0; i < 3; ++i) atomic_store(&q->mask[i], note);
      atomic_store(&q->mask[3], mx_mask(b + 0xf0 + 8 * m));
      atomic_store(&q->mask[4], mx_mask(b + 0x180 + 8 * m));
      atomic_store(&x->mslide[k][m], mx_mask(b + 0x210 + 8 * m));
      atomic_store(&x->mswing[k][m], mx_mask(b + XP_MIDI_SWING + 8 * m));
      /* each setting within its range, as su_pat_take has the tracks': an image may come from a file (mono_extra_sysex.h) */
      const int tr = (int8_t)b[0x43a + m], play = b[XP_MIDI_ARP + m] & 7, len = b[XP_MIDI_ARP + 24 + m] ? b[XP_MIDI_ARP + 24 + m] : 8;
      atomic_store(&x->mset[k][m][MS_TR], (int8_t)(tr < -64 ? -64 : tr > 63 ? 63 : tr));
      atomic_store(&x->mset[k][m][MS_SCALE], (int8_t)(b[0x440 + m] & 3));
      atomic_store(&x->mset[k][m][MS_KEY], (int8_t)(b[0x446 + m] > 11 ? 11 : b[0x446 + m]));
      atomic_store(&x->mset[k][m][MS_ARP + A_PLAY], (int8_t)(play > 4 ? 4 : play));
      atomic_store(&x->mset[k][m][MS_ARP + A_OJMP], (int8_t)(b[XP_MIDI_ARP + m] >> 3 & 15));   /* four bits */
      atomic_store(&x->mset[k][m][MS_ARP + A_MODE], (int8_t)(b[XP_MIDI_ARP + 6 + m] & 3));
      atomic_store(&x->mset[k][m][MS_ARP + A_RNGE], (int8_t)(b[XP_MIDI_ARP + 12 + m] > 8 ? 8 : b[XP_MIDI_ARP + 12 + m]));
      atomic_store(&x->mset[k][m][MS_ARP + A_SPD], (int8_t)(b[XP_MIDI_ARP + 18 + m] > 95 ? 95 : b[XP_MIDI_ARP + 18 + m]));
      atomic_store(&x->mset[k][m][MS_ARP + A_LEN], (int8_t)((len > 16 ? 16 : len) - 1));
      for (int i = 0; i < 16; ++i) { const uint8_t v = b[XP_MIDI_ARP + 30 + 16 * m + i]; atomic_store(&x->mset[k][m][MS_RHYTHM + i], (int8_t)(v > 127 ? -1 : v)); }
      for (int id = 0; id < 64; ++id) {   /* the lock slots in the directory's order; the MIDI page's are bits 56-63 */
         if (!(b[XP_SLOTS + 8 * m + id / 8] >> id % 8 & 1)) continue;
         if (id >= 56 && slot < XP_LOCK_SLOTS)
            for (int s = 0; s < MT_STEPS; ++s) { const uint8_t v = b[XP_LOCKS + 64 * slot + s]; atomic_store(&q->lock[s][id - 56], (int8_t)(v > 127 ? -1 : v)); }
         ++slot;
      }
   }
   const int n = b[0x552] << 8 | b[0x553];
   for (int i = 0; i < n && i < 400; ++i) {
      const int e = b[0x14d8 + 2 * i] << 8 | b[0x14d8 + 2 * i + 1], s = e & 63, m = e >> 6 & 7;
      if (m >= SU_TRACKS) continue;
      MtPattern *q = &x->mpat[m][k];
      int c = 0;
      while (c <= UI_CHORD && gr_cell(q, s, c) != UI_NO_PITCH) ++c;
      if (c <= UI_CHORD) gr_set(x, q, s, c, e >> 9);
      else if (mo_lock(&x->mmore[k])) { mo_insert(&x->mmore[k], m, s, e >> 9); mo_unlock(&x->mmore[k]); }
   }
}
