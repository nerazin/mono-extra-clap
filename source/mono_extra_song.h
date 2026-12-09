/* mono_extra_song.h - Mono Extra: SONG MODE. The song memory as the unit keeps it, the player on the audio thread, and
 * the SONG windows. Part of mono_extra_ui.h. Addresses in comments are the main OS's routines, read or run in the lab.
 *
 * A song is a name of 16 bytes and 200 rows of 24. A row: +0 the pattern (0xff END, 0xfe LOOP, JUMP or HALT, 0xfd a row
 * passed over), +2 how often it plays again (a LOOP's count, 0 always), +3 a LOOP's target (itself: HALT; a later row:
 * JUMP), +4 the tracks muted, +5 the MIDI tracks muted, +6 the first step (OF), +7 the step after the last (OF + LN),
 * +8 the pattern's transpose, +9 the six tracks', +0xf the six MIDI tracks', +0x16 the tempo in BPM (0xffff none).
 * SPDX-License-Identifier: GPL-3.0-only */

enum { SG_NAME = 16, SG_ROW = 24, SG_ROWS = 200 };
enum { R_PAT = 0, R_REP = 2, R_TO, R_MUTE, R_MIDI, R_OF, R_END, R_TRN, R_TR, R_BPM = 0x16 };
enum { SG_END = 0xff, SG_LOOP = 0xfe, SG_REM = 0xfd };
_Static_assert(SG_SIZE == SG_NAME + SG_ROWS * SG_ROW, "a song's size");

static int sg_b(const Extra *x, int r, int f) { return r >= 0 && r < SG_ROWS ? atomic_load_explicit(&x->sng[SG_NAME + SG_ROW * r + f], memory_order_relaxed) : f ? 0 : SG_END; }
static int sg_s(const Extra *x, int r, int f) { return (int8_t)sg_b(x, r, f); }
static void sg_w(Extra *x, int r, int f, int v) { if (r >= 0 && r < SG_ROWS) atomic_store_explicit(&x->sng[SG_NAME + SG_ROW * r + f], (uint8_t)v, memory_order_relaxed); }
static int sg_pat(const Extra *x, int r) { return sg_b(x, r, R_PAT); }
static int sg_bpm(const Extra *x, int r) { return sg_b(x, r, R_BPM) << 8 | sg_b(x, r, R_BPM + 1); }
static int sg_length(const Extra *x) {   /* the first END (0x23d9a2) */
   int n = 0;
   while (n < SG_ROWS - 1 && sg_pat(x, n) != SG_END) ++n;
   return n;
}
static int sg_past_rem(const Extra *x, int r) { while (r < SG_ROWS && sg_pat(x, r) == SG_REM) ++r; return r; }
/* A cleared song (0x23d6b4): every row an END of sixteen steps with no tempo. named: the active one, a NEW SONG; else a place of the memory never used. */
static void sg_empty(uint8_t *b, bool named) {
   memset(b, 0, SG_SIZE);
   if (named) strcpy((char *)b, "NEW SONG"); else b[0] = 0xff;
   for (int r = 0; r < SG_ROWS; ++r) { uint8_t *w = b + SG_NAME + SG_ROW * r; w[R_PAT] = SG_END; w[R_END] = 0x10; w[R_BPM] = w[R_BPM + 1] = 0xff; }
}
static void sg_out(const Extra *x, uint8_t *b) { for (int i = 0; i < SG_SIZE; ++i) b[i] = atomic_load_explicit(&x->sng[i], memory_order_relaxed); }
static void sg_in(Extra *x, const uint8_t *b) { for (int i = 0; i < SG_SIZE; ++i) atomic_store_explicit(&x->sng[i], b[i], memory_order_relaxed); }

/* ---- the player, on the audio thread -------------------------------------------------------------------------------- */

static void mx_all_off(Super *u);   /* in mono_extra_unit.h */
static void ss_plain(Extra *x, Super *u);   /* in mono_extra_start.h */

/* Pattern k is asked for: at once while stopped, else at the end of the one playing (0x233cf8). */
static void mx_pick(Super *u, int k) {
   atomic_store_explicit(&u->value[SU_PAT_NUMBER], to_bits(k % 16), memory_order_relaxed);
   su_set(u, SU_PAT_BANK, k / 16);
   atomic_store(&u->stale, true);
   if (u->host->request_callback) u->host->request_callback(u->host);
}
static bool mx_song_muted(const Super *u, int t) { return u->extra && u->extra->sg_mute[t]; }
/* A row's mutes, transposes and tempo. A track newly muted has its sequencer's notes ended. now: the transposes at
 * once (0x22f07e), as when the row is set while stopped; else as a pattern's change takes them (0x22f3ae). */
static void sg_apply(Extra *x, Super *u, int r, bool now) {
   M6Msg m[M6_OUT];
   for (int t = 0; t < SU_TRACKS; ++t) {
      const bool on = sg_b(x, r, R_MUTE) >> t & 1;
      if (on && !x->sg_mute[t] && u->track[t]->seq_nheld) su_deliver(u, m, m6_seq_off(&u->cpu, t, m, 0));
      x->sg_mute[t] = on;
      u->cpu.tr_song_track[t] = sg_s(x, r, R_TR + t);
      x->sg_mtr[t] = sg_s(x, r, R_TR + SU_TRACKS + t);
   }
   atomic_store_explicit(&x->sg_midi, sg_b(x, r, R_MIDI) & 0x3f, memory_order_relaxed);
   u->cpu.tr_song = sg_s(x, r, R_TRN);
   for (int t = 0; t < SU_TRACKS; ++t) { if (now) m6_transpose_now(&u->cpu, t); else m6_transpose(&u->cpu, t); }
   /* The tempo of a row the song comes to while playing is the clock's from the row's second clock on (measured on the
    * unit: the row's first step is one clock at the old tempo and five at the new). */
   if (sg_bpm(x, r) == 0xffff) return;
   x->sg_tempo = mx_tempo_word((int16_t)sg_bpm(x, r), 0);
   x->sg_tempo_in = now ? 0 : 2;
   if (now) atomic_store_explicit(&x->tempo, x->sg_tempo, memory_order_relaxed);
}
/* The row's pattern and its steps are the ones to play (0x233cf8 with OF and the end). */
static void sg_select(Extra *x, Super *u, int r) {
   x->sg_of = sg_b(x, r, R_OF);
   x->sg_last = sg_b(x, r, R_END);
   x->sg_live = true;
   mx_pick(u, sg_pat(x, r));
}
/* What the song left on the tracks goes (0x248f94): its mutes, transposes and steps; a playing song is held. */
static void sg_free(Extra *x, Super *u) {
   x->sg_live = x->sg_kept = false;
   memset(x->sg_mute, 0, sizeof x->sg_mute);
   atomic_store_explicit(&x->sg_midi, 0, memory_order_relaxed);
   u->cpu.tr_song = 0;
   memset(u->cpu.tr_song_track, 0, sizeof u->cpu.tr_song_track);
   memset(x->sg_mtr, 0, sizeof x->sg_mtr);
   for (int t = 0; t < SU_TRACKS; ++t) m6_transpose(&u->cpu, t);
   if (atomic_load(&x->sg_state) == 1) atomic_store(&x->sg_state, 2);
}
/* The song ends, at its END or a HALT: the sequencer stops (0x2389ca from the clock routine). */
static void sg_over(Extra *x, Super *u) {
   u->halt = true;
   if (x->follow) x->apart = true;
   x->run = 0;
   x->pos = 0;
   x->parked = false;
   atomic_store(&x->sg_state, 0);
}
/* A pattern's end while the song plays (0x23e03c): the row again while it has repeats left, else the row asked for or
 * the next, through the LOOPs: a LOOP's count n sends the player back n times, so what it encloses plays n + 1 times. */
static void sg_step(Extra *x, Super *u) {
   int r = atomic_load(&x->sg_row);
   const int reps = atomic_load(&x->sg_reps);
   atomic_store(&x->sg_shown, true);
   if (reps) { atomic_store(&x->sg_reps, reps - 1); sg_apply(x, u, r, false); return; }
   const int jump = atomic_exchange(&x->sg_jump, -1);
   r = sg_past_rem(x, jump >= 0 ? jump : r + 1);
   for (int guard = 0; sg_pat(x, r) == SG_LOOP; ++guard) {
      const int to = sg_b(x, r, R_TO), n = sg_s(x, r, R_REP);
      if (to == r || guard > 1000) { atomic_store(&x->sg_row, r); sg_over(x, u); return; }   /* a HALT (the guard: rows that send to each other for ever hang the unit) */
      bool back = true;
      if (n) {
         if (!x->sg_loop[r]) x->sg_loop[r] = (uint8_t)n;
         else if (--x->sg_loop[r] == 0) back = false;
      }
      if (back) { const int len = sg_length(x); r = len < to ? len : to; }
      else r = sg_past_rem(x, r + 1);
   }
   atomic_store(&x->sg_row, r);
   sg_apply(x, u, r, false);
   if (sg_pat(x, r) >= 0x80) { sg_over(x, u); return; }
   atomic_store(&x->sg_reps, sg_s(x, r, R_REP));
   sg_select(x, u, r);
}
/* The pattern the song goes to at the end of the row playing, or -1 (0x23e688): the clock routine asks two steps before
 * the end, and from then on that pattern is the one waiting; a STOP in those two steps therefore leaves it selected. */
static int sg_peek(const Extra *x) {
   if (atomic_load(&x->sg_state) != 1 || atomic_load(&x->sg_reps)) return -1;
   const int jump = atomic_load(&x->sg_jump);
   int r = sg_past_rem(x, jump >= 0 ? jump : atomic_load(&x->sg_row) + 1);
   for (int guard = 0; sg_pat(x, r) == SG_LOOP; ++guard) {
      const int to = sg_b(x, r, R_TO), len = sg_length(x);
      if (to == r || guard > 1000) return -1;
      if (sg_b(x, r, R_REP) && x->sg_loop[r] == 1) r = sg_past_rem(x, r + 1); else r = len < to ? len : to;   /* a LOOP is left only when its count stands at one */
   }
   return sg_pat(x, r) < 0x80 ? sg_pat(x, r) : -1;
}
/* When each row begins, in sixteenths from the song's start, -1 a row never reached (0x23dd9c): the song played through
 * with counters of its own. */
static void sg_timeline(Extra *x, const Super *u) {
   uint8_t left[SG_ROWS] = {0};
   int *at = x->sg_at, r = 0, t = 0, len = 0;
   for (int i = 0; i < SG_ROWS; ++i) at[i] = -1;
   if (sg_pat(x, 0) == SG_END) return;
   if (sg_pat(x, 0) == SG_LOOP) { at[0] = 0; r = sg_b(x, 0, R_TO) ? sg_b(x, 0, R_TO) - 1 : 0; }
   int reps = sg_s(x, r, R_REP);
   for (;;) {
      const int p = sg_pat(x, r);
      if (p < 0x80) { if (at[r] < 0) at[r] = t; len = sg_b(x, r, R_END) - sg_b(x, r, R_OF); }
      if (reps) len *= reps + 1;
      const int speed = p < 0x80 ? pat_speed(&u->track[0]->ui.pat[p]) : 0;
      if (speed == 2) len = len * 4 / 3; else if (speed == 3) len = len * 2 / 3; else if (speed == 1) len >>= 1;
      t += len;
      if (t > 0x3fff || ++r >= SG_ROWS) return;
      for (; r < SG_ROWS && sg_pat(x, r) == SG_REM; ++r) if (at[r] < 0) at[r] = t;
      int n = 0;
      for (; r < SG_ROWS && sg_pat(x, r) == SG_LOOP && n < 0x100; ++n) {
         const int to = sg_b(x, r, R_TO), end = sg_length(x);
         if (to == r) { ++r; continue; }   /* a HALT is passed */
         if (at[r] < 0) at[r] = t;
         if (!sg_b(x, r, R_REP) && to < r) { r = r + 1 <= end ? r + 1 : end; continue; }   /* a way back for ever is passed too */
         if (sg_b(x, r, R_REP)) {
            if (!left[r]) left[r] = (uint8_t)sg_b(x, r, R_REP);
            else if (--left[r] == 0) { for (++r; r < SG_ROWS && sg_pat(x, r) == SG_REM; ++r) if (at[r] < 0) at[r] = t; continue; }
         }
         r = to <= end ? to : end;
      }
      if (n == 0x100 || r >= SG_ROWS || sg_pat(x, r) == SG_END) return;
      reps = sg_s(x, r, R_REP);
   }
}
/* SONG STOP (0x23f104): the sequencer stops and the row stays; stopped already, the song goes back to its first row. */
static void sg_stop(Extra *x, Super *u) {
   if (atomic_load(&x->sg_state) == 0) {
      sg_timeline(x, u);
      atomic_store(&x->sg_row, 0);
      atomic_store(&x->sg_pos, 0);
      x->spp_out = 0;
   } else { const int r = atomic_load(&x->sg_row); if (r < SG_ROWS && x->sg_at[r] >= 0) x->spp_out = x->sg_at[r]; }   /* the row's place goes out as a song position */
   if (x->run) { x->run = 0; x->pos = 0; } else mx_all_off(u);
   x->parked = false;
   x->sg_clock = -1;
   atomic_store(&x->sg_state, 0);
}
/* A row through the rows passed over and the JUMPs and LOOPs, to one that plays or ends; *halt: it is a HALT. */
static int sg_resolve(const Extra *x, int r, bool *halt) {
   r = sg_past_rem(x, r);
   for (int n = 0; sg_pat(x, r) == SG_LOOP && n < 256; ++n) {
      const int to = sg_b(x, r, R_TO), len = sg_length(x);
      if (to == r) { *halt = true; break; }
      r = sg_past_rem(x, len < to ? len : to);
   }
   return r;
}
/* SONG TRANSPORT (0x23f18a): playing, the row is the next when the one playing ends; else the song stands at it, ready. */
static void sg_goto(Extra *x, Super *u, int row) {
   bool halt = false;
   const int r = sg_resolve(x, row, &halt);
   if (atomic_load(&x->sg_state) == 1) { atomic_store(&x->sg_reps, 0); atomic_store(&x->sg_jump, r); return; }
   atomic_store(&x->sg_row, r);
   if (halt) { sg_stop(x, u); return; }
   atomic_store(&x->sg_reps, sg_s(x, r, R_REP));
   sg_timeline(x, u);
   atomic_store(&x->sg_pos, row < SG_ROWS ? x->sg_at[row] : -1);
   if (row < SG_ROWS && x->sg_at[row] >= 0) x->spp_out = x->sg_at[row];
   sg_apply(x, u, r, true);
   if (sg_pat(x, r) < 0x80) sg_select(x, u, r);
   atomic_store(&x->sg_state, 2);
   x->sg_clock = -1;   /* the clocks may begin anew: the next end of a pattern is a new one */
   if (x->run == 2) { x->parked = true; x->pos = 0; }   /* a paused sequencer begins the row when it goes on */
}
/* SONG PLAY (0x23ee00): from stopped the row is set up first; then the sequencer starts, or goes on from its pause. */
static void sg_play(Extra *x, Super *u) {
   const int r = atomic_load(&x->sg_row);
   if (sg_pat(x, r) >= 0x80) return;
   if (atomic_load(&x->sg_state) == 0) {
      sg_apply(x, u, r, true);
      sg_select(x, u, r);
      atomic_store(&x->sg_reps, sg_s(x, r, R_REP));
      atomic_store(&x->sg_shown, true);
   }
   if (x->run != 2 || x->parked) { x->pos = 0; x->sg_from = 0; x->sg_clock = -1; }
   x->parked = false;
   x->run = 1;
   ss_plain(x, u);
   atomic_store(&x->sg_state, 1);
}
/* A song loaded or cleared (0x23f60a): from its first row that is no HALT, stopped. */
static void sg_loaded(Extra *x, Super *u) {
   memset(x->sg_loop, 0, sizeof x->sg_loop);
   atomic_store(&x->sg_reps, 0);
   int r = 0;
   while (r < SG_ROWS - 1 && sg_pat(x, r) == SG_LOOP && sg_b(x, r, R_TO) == r) ++r;
   atomic_store(&x->sg_state, 0);
   atomic_store(&x->sg_row, r);
   sg_goto(x, u, r);
   atomic_store(&x->sg_state, 0);
   atomic_store(&x->sg_shown, true);
}
/* The host's place is the song's (as a song position pointer to the unit, 0x23e910): the row playing at clock c, how
 * often it has played, and where in it. */
static void sg_locate(Extra *x, Super *u, int64_t c) {
   sg_timeline(x, u);
   const int pos = c < 0 ? 0 : (int)(c / 6);
   int i = 0;
   for (;;) {
      if (pos < x->sg_at[i] && sg_pat(x, i) < 0x80) break;
      if (++i >= SG_ROWS || sg_pat(x, i) == SG_END) break;
   }
   int r = i - 1;
   while (r >= 0 && sg_pat(x, r) >= 0x80) --r;
   if (r < 0) r = 0;
   if (sg_pat(x, r) >= 0x80) { atomic_store(&x->sg_row, r); sg_over(x, u); return; }
   const int ln = sg_b(x, r, R_END) - sg_b(x, r, R_OF), reps = sg_s(x, r, R_REP), in = pos - (x->sg_at[r] < 0 ? 0 : x->sg_at[r]);
   if (r + 1 < SG_ROWS && x->sg_at[r + 1] == -1 && (reps ? reps * ln : ln) < in) { atomic_store(&x->sg_row, sg_length(x)); sg_over(x, u); return; }
   const int64_t from = (int64_t)(x->sg_at[r] < 0 ? 0 : x->sg_at[r]) * 6, round = (int64_t)(ln > 0 ? ln : 1) * mt_clocks[pat_speed(&u->track[0]->ui.pat[sg_pat(x, r)])];
   const int64_t done = c > from ? (c - from) / round : 0;
   atomic_store(&x->sg_row, r);
   atomic_store(&x->sg_reps, reps > done ? reps - (int)done : 0);
   atomic_store(&x->sg_shown, true);
   x->sg_from = from + done * round;
   x->sg_clock = -1;
   sg_apply(x, u, r, true);
   sg_select(x, u, r);
   atomic_store(&x->sg_state, 1);
}

/* ---- pattern chains (pattern mode): with a BANK key and a TRIG key held, each further TRIG key adds its pattern -------- */

/* A pattern joins the chain (0x22ee50), once; the first makes one of the pattern asked for and itself. If no other
 * pattern waits, it is the one to play next. */
static void ch_add(Extra *x, Super *u, int p) {
   const int wanted = 16 * (int)lrint(su_value(u, SU_PAT_BANK)) + (int)lrint(su_value(u, SU_PAT_NUMBER));
   for (int i = 0; i < x->ch_n; ++i) if (x->ch_list[i] == p) return;
   const bool first = !x->ch_n;
   if (!x->ch_n) {
      x->ch_on = true;
      x->ch_list[0] = (uint8_t)wanted;
      x->ch_list[1] = (uint8_t)p;
      x->ch_n = 2;
      x->ch_at = 0;
   } else if (x->ch_n < 16) x->ch_list[x->ch_n++] = (uint8_t)p;
   if (x->run == 1 ? wanted == u->track[0]->seq.pat : first) {   /* stopped, the chain's next waits here, since the tracks take a pattern asked for at once */
      if (x->run == 1) mx_pick(u, p);
      if (++x->ch_at >= x->ch_n) x->ch_at = 0;
   }
}
/* A pattern began on the first of the tracks (the clock routine, 0x23901e): the chain's next is the one to wait. The
 * other tracks reach their end at this same clock, so it is asked for at the next. */
static void mx_pattern_began(void *super, const Plugin *s, int64_t c) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x || !x->ch_on || s != u->track[u->poly ? u->poly_track : 0]) return;
   if (++x->ch_at >= x->ch_n) x->ch_at = 0;
   x->ch_wait = 2;
   x->ch_clock = c;
}
static void ch_clock(Extra *x, Super *u, const Plugin *s, int64_t c) {
   if (!x->ch_wait || s != u->track[u->poly ? u->poly_track : 0]) return;
   if (x->ch_wait == 1) { x->ch_wait = 2; x->ch_clock = c; return; }   /* the clock the tracks were placed at */
   if (c <= x->ch_clock) return;
   x->ch_wait = 0;
   if (x->ch_on) mx_pick(u, x->ch_list[x->ch_at]);
}

/* The sequencer's side (seq_run in mono_track_clap.c). A start or a jump while the host is followed: the song is found
 * by the place, before the first track takes its pattern. */
static void mx_song_place(void *super, const Plugin *s, int64_t c) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x || !x->follow || !x->sg_mode || s != u->track[u->poly ? u->poly_track : 0]) return;
   sg_locate(x, u, c);
}
/* Does track s play its last clock of the pattern's steps at clock c? Once for the six the song then moves on. */
static bool mx_song_end(void *super, const Plugin *s, int64_t c) {
   Super *u = super;
   Extra *x = u->extra;
   if (x) ch_clock(x, u, s, c);
   if (x && s == u->track[u->poly ? u->poly_track : 0] && x->sg_tempo_in && --x->sg_tempo_in == 0) atomic_store_explicit(&x->tempo, x->sg_tempo, memory_order_relaxed);
   if (!x || !x->sg_live) return false;
   const MtSeq *q = &s->seq;
   if (x->sg_mode && q->step == q->end - 2 && !x->sg_peeked) {
      const int p = sg_peek(x);
      x->sg_peeked = true;
      if (p >= 0) mx_pick(u, p);
   }
   if (q->clock + 1 < mt_clocks[q->speed] || q->step + 1 < q->end) return false;
   if (x->sg_clock != c) {
      x->sg_clock = c;
      if (x->sg_mode && atomic_load(&x->sg_state) == 1) sg_step(x, u);
   }
   return true;
}
/* The row's steps on track s: after a pattern's end, from OF; placed, as far into them as the clock is from the row's start. */
static void mx_song_range(void *super, Plugin *s, int64_t c, bool placed) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x || !x->sg_live) return;
   x->sg_peeked = false;
   const int of = x->sg_of < MT_STEPS - 1 ? x->sg_of : MT_STEPS - 2, last = x->sg_last ? x->sg_last : pat_length(pat_now(s));   /* 0: the pattern's whole length */
   const int end = last > of + 1 ? (last < MT_STEPS ? last : MT_STEPS) : of + 2;
   if (placed) {
      mt_seq_at(&s->seq, c - x->sg_from, end - of, pat_speed(pat_now(s)));
      s->seq.step += of;
      s->seq.rec += of;
   } else {
      s->seq.step = of;
      x->sg_from = c + 1;
   }
   s->seq.end = end;
}

/* ---- the song from the main thread ---------------------------------------------------------------------------------- */

static int se_len(const Extra *x, int p) { return pat_length(&mx_tr(x, 0)->ui.pat[p & 127]); }
static void se_dirty(Extra *x) { su_state_changed(mx_su(x), "Song"); }
static bool sg_stopped(const Extra *x) { return atomic_load(&x->sg_state) == 0; }
static void sg_name(const uint8_t *b, char *out) {
   if (b[0] == 0xff) { strcpy(out, "--"); return; }
   memcpy(out, b, 15);
   out[15] = 0;
}
/* LOAD SONG n (0x23f60a), only while the song is stopped. A place never used gives a NEW SONG. */
static bool song_load(Extra *x, int n) {
   if (!sg_stopped(x)) return false;
   uint8_t b[SG_SIZE];
   memcpy(b, x->songs[n], SG_SIZE);
   if (b[0] == 0xff) { memset(b, 0, SG_NAME); strcpy((char *)b, "NEW SONG"); }
   sg_in(x, b);
   x->song_at = n;
   x->se_row = x->se_top = x->sm_row = x->sm_top = 0;
   mx_ask(x, MXQ_SONG, 0, 0, 0);
   se_dirty(x);
   return true;
}
static void song_save(Extra *x, int n, const char *name) {   /* 0x23d892, 0x23d838 */
   for (int i = 0; i < SG_NAME; ++i) atomic_store_explicit(&x->sng[i], (uint8_t)(i < (int)strlen(name) && i < 15 ? name[i] : 0), memory_order_relaxed);
   sg_out(x, x->songs[n]);
   x->song_at = n;
   se_dirty(x);
}
static void song_clear(Extra *x) {   /* the active song (0x249fd6): only while stopped */
   if (!sg_stopped(x)) return;
   uint8_t b[SG_SIZE];
   sg_empty(b, true);
   sg_in(x, b);
   x->se_row = x->se_top = x->sm_row = x->sm_top = 0;
   mx_ask(x, MXQ_SONG, 0, 0, 0);
   se_dirty(x);
}
/* PATTERN/SONG (0x24906c): into SONG MODE or out of it. Out, what the song set stays until a pattern is picked or STOP. */
static void song_mode(Extra *x, bool on) {
   x->song = on;
   mx_win_shut(x);
   mx_ask(x, MXQ_MODE, on, 0, 0);
}
/* The main screen's row, which the arrows point at, goes with the song as it moves on, unless it was moved off the row
 * playing; EDIT SONG's row is another and stays where it was put (both seen on the unit). */
static void song_follow(Extra *x) {
   const int r = atomic_load(&x->sg_row);
   if (r != x->sg_seen) { if (x->sm_row == x->sg_seen) x->sm_row = r; x->sg_seen = r; }
   const int n = sg_length(x);
   if (x->se_row > n) x->se_row = n;
   if (x->sm_row > n) x->sm_row = n;
   if (x->se_row < x->se_top) x->se_top = x->se_row;
   if (x->se_row > x->se_top + 4) x->se_top = x->se_row - 4;
   if (x->sm_row < x->sm_top) x->sm_top = x->sm_row;
   if (x->sm_row > x->sm_top + 3) x->sm_top = x->sm_row - 3;
}
static void se_move(Extra *x, int by) { x->se_row = (int)clamp(x->se_row + by, 0, sg_length(x)); song_follow(x); }
static void sm_move(Extra *x, int by) { song_follow(x); x->sm_row = (int)clamp(x->sm_row + by, 0, sg_length(x)); song_follow(x); }

/* ---- the SONG window: LOAD, SAVE, EDIT, CLR ---------------------------------------------------------------------- */

static void song_draw(Extra *x, uint8_t *l) {
   static const char *const name[4] = {"LOAD", "SAVE", "EDIT", "CLR"};
   static const uint8_t at[4] = {14, 44, 72, 100}, icon[4] = {23, 52, 80, 107};
   char song[16], bar[40];
   uint8_t b[SG_NAME];
   for (int i = 0; i < SG_NAME; ++i) b[i] = atomic_load_explicit(&x->sng[i], memory_order_relaxed);
   sg_name(b, song);
   snprintf(bar, sizeof bar, "SONG\t%02d %s", x->song_at + 1, song);
   xg_text(xd_titled(l, 8, 16, 112, 34, "SONG"), bar);   /* the editor's bar: which song this is about */
   for (int i = 0; i < 4; ++i) {
      xg_text(xg_begin(l, XG_TILE, 11 + 27 * i, 25, 26, 23, (i == 3 ? XJ_CLEAR : i == 2 ? XJ_EDIT : i) | (i == x->sw_at ? XGT_PICKED : 0)), name[i]);
      if (i == 3) {   /* CLR: an empty sheet */
         xg_begin(l, XG_ICON, icon[i] - 8, 23, 16, 14, XJ_CLEAR | (i == x->sw_at) << 8);
         xf_frame(l, icon[i] - 5, 24, 10, 13, 1); xf_fill(l, icon[i] + 2, 24, 3, 3, 0); xf_line(l, icon[i] + 1, 24, icon[i] + 4, 27, 1);
         xg_end();
      }
      else kit_icon(l, icon[i], 23, i == 2 ? 3 : i, i == x->sw_at);
      if (i == x->sw_at) xf_fill(l, at[i] - 2, 40, xd_label_w(name[i]) + 4, 7, 1);
      xd_label(l, at[i], 41, name[i], i != x->sw_at);
      xg_end();
   }
}
static void sure_draw(Extra *x, uint8_t *l) {
   (void)x;
   xd_window(l, 14, 20, 100, 26);
   xd_mid(l, XLCD_W, 26, "CLEAR SONG:", XF_FONT_WIDE, 1);
   xd_mid(l, XLCD_W, 36, "ARE YOU SURE?", XF_FONT_WIDE, 1);
}
static bool sure_button(Extra *x, int b, bool down) {
   if (b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   mx_win_close(x);
   if (b == XB_YES) { song_clear(x); mx_win_shut(x); }
   return true;
}
static bool song_button(Extra *x, int b, bool down) {
   static const int into[4] = {W_SONG_LOAD, W_SONG_SAVE, W_SONG_EDIT, W_SONG_SURE};
   if (b == XB_UP || b == XB_DOWN) { if (down) sm_move(x, b == XB_DOWN ? 1 : -1); return true; }   /* the list behind moves */
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_YES && b != XB_NO && b != XB_KIT) return false;
   if (!down) return true;
   if (b == XB_NO || (b == XB_KIT && !x->down[XB_FUNCTION])) mx_win_close(x);
   else if (b == XB_KIT) return false;
   else if (b == XB_LEFT) { if (x->sw_at) --x->sw_at; }
   else if (b == XB_RIGHT) { if (x->sw_at < 3) ++x->sw_at; }
   else {
      if (x->sw_at < 2) { x->list_at = x->song_at; x->list_top = x->list_at > 4 ? x->list_at - 4 : 0; }
      if (x->sw_at == 2) { x->se_col = 0; memset(x->acc, 0, sizeof x->acc); }
      mx_win_open(x, into[x->sw_at]);
   }
   return true;
}

/* ---- SONG LOAD and SONG SAVE: the memory's twenty-four ---------------------------------------------------------- */

static void songs_draw(Extra *x, uint8_t *l) {
   xd_titled(l, 21, 4, 86, 56, mx_top(x) == W_SONG_LOAD ? "SONG LOAD" : "SONG SAVE");
   for (int row = 0; row < 5; ++row) {
      const int i = x->list_top + row;
      char text[32], name[16];
      if (i >= SG_SLOTS) break;
      sg_name(x->songs[i], name);
      snprintf(text, sizeof text, "%02d - %s", i + 1, name);
      XGOp *o = xd_row(l, 24, 20 + 7 * row, 80, text, (i == x->song_at ? XR_USED : 0) | (i == x->list_at ? XR_CURSOR : 0) | (strcmp(name, "--") ? 0 : XR_EMPTY));
      if (o) o->w -= 3;   /* the editor's bar beside it */
   }
   xd_scroll(l, 103, 19, 35, SG_SLOTS, x->list_top, 5);
}
static bool songs_button(Extra *x, int b, bool down) {
   if (b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_UP || b == XB_DOWN) kits_move(x, b == XB_DOWN ? 1 : -1, SG_SLOTS);
   else if (mx_top(x) == W_SONG_LOAD) { if (song_load(x, x->list_at)) mx_win_shut(x); }
   else {
      uint8_t b0[SG_NAME];
      for (int i = 0; i < SG_NAME; ++i) b0[i] = atomic_load_explicit(&x->sng[i], memory_order_relaxed);
      b0[15] = 0;
      snprintf(x->name, sizeof x->name, "%-15s", (const char *)b0);
      x->name_at = 0;
      mx_win_open(x, W_SONG_NAME);
   }
   return true;
}
static bool songs_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   kits_move(x, clicks, SG_SLOTS);
   return true;
}

/* ---- EDIT SONG --------------------------------------------------------------------------------------------------- */

enum { SE_PAT, SE_REP, SE_TRN, SE_OF, SE_LN, SE_XTRA };
static bool se_any_tr(const Extra *x, int r) { for (int i = 0; i < 12; ++i) if (sg_b(x, r, R_TR + i)) return true; return false; }
/* The columns a row has: a pattern's six; a LOOP's three (the word, the target, the count), a JUMP's or HALT's two, an END's one. */
static int se_cols(const Extra *x, int r) {
   const int p = sg_pat(x, r);
   return p < 0x80 ? 6 : p == SG_LOOP ? (sg_b(x, r, R_TO) < r ? 3 : 2) : 1;
}
static int se_col(const Extra *x) { const int n = se_cols(x, x->se_row); return x->se_col < n ? x->se_col : n - 1; }
static void pat_text(int p, char *out) { snprintf(out, 8, "%c%02d", 'A' + (p >> 4 & 7), (p & 15) + 1); }
static void se_arrow(uint8_t *l, int x0, int y, bool left, bool hollow) {   /* the row playing: filled; the row pointed at: an arrow's outline */
   if (hollow) { xf_hline(l, left ? x0 : x0 - 1, y + 2, 4, 1); xf_vline(l, left ? x0 : x0 + 2, y + 1, 3, 1); return; }
   xg_begin(l, XG_TRI, x0, y, 3, 5, left ? 0 : 1);   /* the left one points right, at the row */
   for (int i = 0; i < 5; ++i) { const int w = i < 3 ? i + 1 : 5 - i; xf_hline(l, left ? x0 : x0 + 3 - w, y + i, w, 1); }
   xg_end();
}
static void se_for_ever(uint8_t *l, int x0, int y) {   /* a LOOP with no count: the sign of infinity, nine by four */
   static const char *const rows[4] = {".##...##.", "#..#.#..#", "#...#...#", ".##...##."};
   xg_begin(l, XG_INFINITY, x0, y, 9, 4, 0);
   for (int r = 0; r < 4; ++r) for (int i = 0; i < 9; ++i) if (rows[r][i] == '#') xf_pixel(l, x0 + i, y + r, 1);
   xf_pixel(l, x0 + 3, y + 2, 1); xf_pixel(l, x0 + 5, y + 2, 1);
   xg_end();
}
static void se_bold(uint8_t *l, int x0, int y, const char *s, int ink) {
   xd_tiny(l, x0, y, s, ink);
   if (xg_on && xg_lcd == l && !xg_quiet && xg_on->n && xg_on->op[xg_on->n - 1].op == XG_TEXT) xg_on->op[xg_on->n - 1].font |= XG_BOLD;   /* the editor: one text, in bold */
   ++xg_quiet;
   xd_tiny(l, x0 + 1, y, s, ink);
   --xg_quiet;
}
static void se_draw_row(Extra *x, uint8_t *l, int r, int y, bool cursor) {
   char t[16];
   const int p = sg_pat(x, r), col = cursor ? se_col(x) : -1;
   snprintf(t, sizeof t, "%03d", r);
   xf_text(l, 7, y, t, XF_FONT_WIDE, 1);
   xf_vline(l, 26, y - 1, 7, 1);
   if (r == atomic_load(&x->sg_row)) { se_arrow(l, 3, y, true, false); se_arrow(l, 123, y, false, false); }
   if (p >= 0x80) {
      const int to = sg_b(x, r, R_TO);
      const char *word = p == SG_END ? "END" : p == SG_REM ? "REM" : to == r ? "HALT:" : to > r ? "JUMP:" : "LOOP:";
      if (p == SG_END || p == SG_REM) { xf_text(l, 29, y, word, XF_FONT_WIDE, 1); if (col == 0) xf_invert(l, 28, y - 1, 19, 7); return; }
      xd_tiny(l, 29, y, word, 1);
      if (col == 0) xf_invert(l, 28, y - 1, 21, 7);
      snprintf(t, sizeof t, "%03d", to);
      xf_text(l, 51, y, t, XF_FONT_WIDE, 1);
      if (col == 1) xf_invert(l, 50, y - 1, 19, 7);
      if (to >= r) return;
      xf_line(l, 69, y + 4, 73, y, 1);
      if (sg_b(x, r, R_REP)) { snprintf(t, sizeof t, "%02d", sg_b(x, r, R_REP)); xf_text(l, 76, y, t, XF_FONT_WIDE, 1); }
      else se_for_ever(l, 77, y + 1);
      if (col == 2) xf_invert(l, 75, y - 1, 13, 7);
      return;
   }
   for (int i = 1; i < 5; ++i) xf_vline(l, i == 1 ? 48 : i == 2 ? 66 : i == 3 ? 82 : 104, y - 1, 7, 1);
   pat_text(p, t);
   xf_text(l, 29, y, t, XF_FONT_WIDE, 1);
   if (col == SE_PAT) xf_invert(l, 28, y - 1, 19, 7);
   if (sg_b(x, r, R_REP)) { snprintf(t, sizeof t, "%02d", sg_b(x, r, R_REP) + 1); xd_tiny(l, 52, y, t, 1); } else xd_tiny(l, 56, y, "-", 1);
   if (col == SE_REP) xf_invert(l, 50, y - 1, 15, 7);
   if (se_any_tr(x, r)) se_bold(l, 73, y, "T", 1);
   else if (sg_s(x, r, R_TRN)) { snprintf(t, sizeof t, "%+03d", sg_s(x, r, R_TRN)); xd_tiny(l, 69, y, t, 1); }
   else xd_tiny(l, 69, y, "---", 1);
   if (col == SE_TRN) xf_invert(l, 68, y - 1, 13, 7);
   snprintf(t, sizeof t, "%02d", sg_b(x, r, R_OF));
   xd_tiny(l, 85, y, t, 1);
   xf_pixel(l, 93, y + 2, 1);
   snprintf(t, sizeof t, "%02d", sg_b(x, r, R_END) - sg_b(x, r, R_OF));
   xd_tiny(l, 95, y, t, 1);
   if (col == SE_OF) xf_frame(l, 84, y - 1, 9, 7, 1);
   if (col == SE_LN) xf_frame(l, 94, y - 1, 9, 7, 1);
   const bool bpm = sg_bpm(x, r) != 0xffff, mute = sg_b(x, r, R_MUTE) || sg_b(x, r, R_MIDI);
   snprintf(t, sizeof t, "%s%s", bpm ? "B" : "", mute ? "M" : "");
   if (*t) se_bold(l, 113 - 2 * (int)strlen(t), y, t, 1); else xd_tiny(l, 112, y, "-", 1);
   if (col == SE_XTRA) xf_invert(l, 106, y - 1, 15, 7);
}
static void se_title(const Extra *x, uint8_t *l, const char *word) {   /* the place in bars and beats (0x23d95a) */
   char t[24];
   const int pos = atomic_load(&x->sg_pos);
   if (pos < 0) snprintf(t, sizeof t, "%s ---:--", word); else snprintf(t, sizeof t, "%s %03d:%02d", word, (pos >> 4) + 1, (pos >> 2 & 3) + 1);
   memset(l, 0, XLCD_W * XLCD_H);
   xf_hline(l, 0, 0, XLCD_W, 1);
   xd_titled(l, 1, 2, 127, 60, t);
}
static void sedit_draw(Extra *x, uint8_t *l) {
   static const struct { uint8_t x; const char *s; } head[7] = {{10, "ROW"}, {32, "PAT"}, {52, "REP"}, {69, "TRN"}, {85, "OF"}, {95, "LN"}, {106, "XTRA"}};
   song_follow(x);
   se_title(x, l, "EDIT SONG");
   for (int i = 0; i < 7; ++i) xd_tiny(l, head[i].x, 12, head[i].s, 1);
   for (int i = 0; i < 5; ++i) xf_vline(l, i == 0 ? 26 : i == 1 ? 48 : i == 2 ? 66 : i == 3 ? 82 : 104, 11, 7, 1);
   xf_hline(l, 5, 18, 118, 1);
   const int n = sg_length(x), k = x->se_row - x->se_top;
   for (int i = 0; i < 5 && x->se_top + i <= n; ++i) {
      if (i == k) { xd_dots_h(l, 28, 120, 21 + 7 * i); xd_dots_h(l, 28, 120, 31 + 7 * i); }
      se_draw_row(x, l, x->se_top + i, i < k ? 22 + 7 * i : i == k ? 24 + 7 * i : 26 + 7 * i, i == k);
   }
}
/* A cell moved by LEVEL (0x2221f2). */
static void se_set_pat(Extra *x, int r, int p) {   /* 0x221304: the pattern's whole length */
   sg_w(x, r, R_PAT, p);
   sg_w(x, r, R_OF, 0);
   if (p < 0x80) sg_w(x, r, R_END, se_len(x, p));
   else if (p == SG_LOOP) sg_w(x, r, R_END, 0x3f);   /* what the OS reads as the length of a pattern before the first (seen on the unit) */
}
static void se_level(Extra *x, int clicks) {
   const int r = x->se_row, p = sg_pat(x, r), col = se_col(x), loop = p == SG_LOOP;
   if (p < 0x80 && col == SE_TRN) {   /* a semitone a click */
      if (!se_any_tr(x, r)) sg_w(x, r, R_TRN, (int)clamp(sg_s(x, r, R_TRN) + clicks, -48, 48));
      se_dirty(x);
      return;
   }
   const int n = fn_steps(x, XN_LEVEL, clicks);
   if (!n) return;
   if (col == 0) {   /* END, LOOP, A01 - H16 */
      const int at = p == SG_END ? 0 : loop ? 1 : p < 0x80 ? p + 2 : 0, to = (int)clamp(at + n, 0, 129);
      if (to != at) se_set_pat(x, r, to == 0 ? SG_END : to == 1 ? SG_LOOP : to - 2);
   }
   else if (loop && col == 1) sg_w(x, r, R_TO, (int)clamp(sg_b(x, r, R_TO) + n, 0, sg_length(x)));
   else if (loop) sg_w(x, r, R_REP, (int)clamp(sg_b(x, r, R_REP) + n, 0, 64));
   else if (col == SE_REP) sg_w(x, r, R_REP, (int)clamp(sg_b(x, r, R_REP) + n, 0, 63));
   else if (col == SE_OF) {   /* the length goes along, to the pattern's sixty-fourth step at most and two steps at least */
      const int of = (int)clamp(sg_b(x, r, R_OF) + n, 0, 62);
      int end = sg_b(x, r, R_END) - sg_b(x, r, R_OF) + of;
      if (end > 64) end = 64;
      if (end < of + 2) end = of + 2;
      sg_w(x, r, R_OF, of);
      sg_w(x, r, R_END, end);
   }
   else if (col == SE_LN) sg_w(x, r, R_END, (int)clamp(sg_b(x, r, R_END) + n, sg_b(x, r, R_OF) + 2, 64));
   se_dirty(x);
}
/* A row put in at r (0x23daae): the rows from r move down and r stays as it is, twice; the LOOPs' targets past r follow. */
static void se_insert(Extra *x, int r) {
   for (int i = 0; i < SG_ROWS; ++i) if (sg_pat(x, i) == SG_LOOP && sg_b(x, i, R_TO) > r && sg_b(x, i, R_TO) < SG_ROWS - 1) sg_w(x, i, R_TO, sg_b(x, i, R_TO) + 1);
   for (int i = SG_ROWS - 1; i > r; --i) for (int f = 0; f < SG_ROW; ++f) sg_w(x, i, f, sg_b(x, i - 1, f));
   se_dirty(x);
}
static void se_delete(Extra *x, int r) {   /* 0x23e884 */
   for (int i = 0; i < SG_ROWS; ++i) if (sg_pat(x, i) == SG_LOOP && sg_b(x, i, R_TO) > r) sg_w(x, i, R_TO, sg_b(x, i, R_TO) - 1);
   for (int i = r; i < SG_ROWS - 1; ++i) for (int f = 0; f < SG_ROW; ++f) sg_w(x, i, f, sg_b(x, i + 1, f));
   for (int f = 0; f < SG_ROW; ++f) sg_w(x, SG_ROWS - 1, f, f == R_PAT || f >= R_BPM ? 0xff : f == R_END ? 0x10 : 0);
   se_dirty(x);
}
static bool sedit_button(Extra *x, int b, bool down) {
   if (b >= XB_TRIG1 && b <= XB_TRIG16) {   /* with a BANK key: the row's pattern (0x21ba9c) */
      int bank = -1;
      for (int k = 3; k >= 0; --k) if (x->down[XB_BANK_A + k]) bank = k;
      if (bank < 0) return false;
      if (down) { se_set_pat(x, x->se_row, 16 * (4 * x->group + bank) + b - XB_TRIG1); se_dirty(x); }
      return true;
   }
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int col = se_col(x);
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_UP || b == XB_DOWN) {
      if (!x->down[XB_FUNCTION]) se_move(x, b == XB_DOWN ? 1 : -1);
      else if (b == XB_DOWN) se_insert(x, x->se_row);
      else se_delete(x, x->se_row);
   }
   else if (b == XB_LEFT) x->se_col = col ? col - 1 : 0;
   else if (b == XB_RIGHT) x->se_col = col + 1 < se_cols(x, x->se_row) ? col + 1 : col;
   else if (sg_pat(x, x->se_row) < 0x80 && col == SE_TRN) { x->tr_at = 0; mx_win_open(x, W_SONG_TRN); }
   else if (sg_pat(x, x->se_row) < 0x80 && col == SE_XTRA) mx_win_open(x, W_SONG_XTRA);
   else mx_ask(x, MXQ_GOTO, x->se_row, 0, 0);
   memset(x->acc, 0, sizeof x->acc);
   return true;
}
static bool sedit_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   se_level(x, clicks);
   return true;
}

/* ---- SONG XTRA: the row's mutes (TRIG 1-6 the tracks, 9-14 the MIDI tracks) and its tempo (LEVEL) ------------------------ */

static void xtra_frame(Extra *x, uint8_t *l, const char *word) {
   char t[24];
   snprintf(t, sizeof t, "%s\tROW %03d", word, x->se_row);
   xg_text(xg_begin(l, XG_WINDOW, 1, 1, 126, 62, 3), t);   /* the editor's: a page, the row in its bar */
   memset(l, 0, XLCD_W * XLCD_H);
   xf_frame(l, 1, 1, 126, 62, 1);
   xf_frame(l, 3, 3, 122, 58, 1);
   snprintf(t, sizeof t, "%s ROW:%03d", word, x->se_row);
   xd_mid(l, XLCD_W, 11, t, XF_FONT_WIDE, 1);
   xg_end();
}
static void xtra_draw(Extra *x, uint8_t *l) {
   static const int help[2] = {XI_LEVEL, XI_TRIGS};
   char t[8];
   const int r = x->se_row;
   xtra_frame(x, l, "SONG XTRA");
   /* the editor's: the twelve tracks as keys, lit where the row lets them sound, and the row's tempo as one */
   xg_put(l, XG_GROUP, 9, 24, 87, 25, 0, "SONG MUTE");
   xg_put(l, XG_GROUP, 100, 24, 23, 25, 0, "BPM");
   xg_put(l, XG_LABEL, 31, 41, 1, 0, 0, "SYNTH");
   xg_put(l, XG_LABEL, 73, 41, 1, 0, 0, "MIDI");
   for (int i = 0; i < 12; ++i) {
      const char one[2] = {(char)('1' + i % 6), 0};
      xg_put(l, XG_CHIP, (i < 6 ? 13 : 55) + 6 * (i % 6), 32, 6, 7, !(sg_b(x, r, i < 6 ? R_MUTE : R_MIDI) >> (i % 6) & 1), one);
   }
   if (sg_bpm(x, r) == 0xffff) strcpy(t, "-"); else snprintf(t, sizeof t, "%d", sg_bpm(x, r));
   xg_put(l, XG_SLOT, 102, 30, 19, 12, sg_bpm(x, r) != 0xffff, t);
   ++xg_quiet;
   xd_dots_h(l, 9, 95, 24); xd_dots_h(l, 9, 95, 48); xd_dots_v(l, 9, 24, 48); xd_dots_v(l, 95, 24, 48);
   xf_fill(l, 12, 21, 56, 7, 0);
   xf_text(l, 13, 22, "SONG MUTE", XF_FONT_WIDE, 1);
   for (int i = 0; i < 12; ++i) {
      const bool muted = sg_b(x, r, i < 6 ? R_MUTE : R_MIDI) >> (i % 6) & 1;
      xf_text(l, (i < 6 ? 15 : 55) + 6 * (i % 6), 31, muted ? "-" : "O", XF_FONT_WIDE, 1);
   }
   xd_tiny(l, 19, 39, "SYNTH", 1);
   xd_tiny(l, 61, 39, "MIDI", 1);
   xd_dots_h(l, 100, 122, 24); xd_dots_h(l, 100, 122, 48); xd_dots_v(l, 100, 24, 48); xd_dots_v(l, 122, 24, 48);
   xf_fill(l, 102, 21, 19, 7, 0);
   xf_text(l, 103, 22, "BPM", XF_FONT_WIDE, 1);
   xd_mid(l, 222, 33, t, XF_FONT_WIDE, 1);
   --xg_quiet;
   xd_helps(l, XLCD_W, 53, help, 2);
}
static bool xtra_button(Extra *x, int b, bool down) {
   const int r = x->se_row;
   if (b >= XB_TRIG1 && b <= XB_TRIG16) {
      const int i = b - XB_TRIG1;
      if (down && i < 6) sg_w(x, r, R_MUTE, sg_b(x, r, R_MUTE) ^ 1 << i);
      else if (down && i >= 8 && i < 14) sg_w(x, r, R_MIDI, sg_b(x, r, R_MIDI) ^ 1 << (i - 8));
      if (down) se_dirty(x);
      return true;
   }
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (down && b == XB_NO) mx_win_close(x);
   return true;
}
static bool xtra_turn(Extra *x, int knob, int clicks) {   /* from none the first click gives the tempo in use; under 30 none again; 500 the most */
   if (knob != XN_LEVEL) return false;
   const int r = x->se_row, now = sg_bpm(x, r);
   int v = now == 0xffff ? (clicks > 0 ? atomic_load(&x->tempo) / 24 + clicks - 1 : -1) : now + clicks;
   v = v < 30 ? 0xffff : v > 500 ? 500 : v;
   sg_w(x, r, R_BPM, v >> 8);
   sg_w(x, r, R_BPM + 1, v);
   se_dirty(x);
   return true;
}

/* ---- SONG TRN: the row's transposes, the pattern's, the six tracks' and the six MIDI tracks' --------------------------- */

static void strn_draw(Extra *x, uint8_t *l) {
   static const int help[2] = {XI_LEVEL, XI_ARROWS};
   static const char *const head[7] = {"TRN", "TR1", "TR2", "TR3", "TR4", "TR5", "TR6"};
   const int r = x->se_row;
   xtra_frame(x, l, "SONG TRN");
   xg_put(l, XG_LABEL, 6, 38, 0, 0, 0, "MIDI");   /* the editor's: a key a transpose, the cursor's ringed */
   ++xg_quiet;
   xd_tiny(l, 6, 37, "MIDI", 1);
   for (int i = 0; i < 13; ++i) {
      const int cx = i < 7 ? 7 + 17 * i : 24 + 17 * (i - 7), y = i < 7 ? 28 : 37, v = sg_s(x, r, R_TRN + i);
      char t[8];
      if (v) snprintf(t, sizeof t, "%+03d", v); else strcpy(t, "---");
      --xg_quiet;
      if (i < 7) xg_put(l, XG_LABEL, cx + 7, 20, 1, 0, 0, head[i]);
      xg_put(l, XG_CHIP, cx, i < 7 ? 28 : 38, 15, 7, 4 | (i == x->tr_at ? 2 : 0), t);
      ++xg_quiet;
      if (i < 7) xd_tiny(l, cx + 1, 18, head[i], 1);
      xd_dots_h(l, cx - 1, cx + 15, y - 3); xd_dots_h(l, cx - 1, cx + 15, y + 6); xd_dots_v(l, cx - 1, y - 3, y + 6); xd_dots_v(l, cx + 15, y - 3, y + 6);
      xd_tiny(l, cx + 1, y, t, 1);
      if (i == x->tr_at) xf_invert(l, cx, y - 1, 13, 7);
   }
   --xg_quiet;
   xd_helps(l, XLCD_W, 53, help, 2);
}
static bool strn_button(Extra *x, int b, bool down) {
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_LEFT) { if (x->tr_at) --x->tr_at; }
   else if (b == XB_RIGHT) { if (x->tr_at < 12) ++x->tr_at; }
   else if (b == XB_UP || b == XB_DOWN) {   /* another row, a pattern's */
      const int to = x->se_row + (b == XB_DOWN ? 1 : -1);
      if (to >= 0 && sg_pat(x, to) < 0x80) se_move(x, to - x->se_row);
   }
   return true;
}
static bool strn_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   sg_w(x, x->se_row, R_TRN + x->tr_at, (int)clamp(sg_s(x, x->se_row, R_TRN + x->tr_at) + clicks, -48, 48));
   se_dirty(x);
   return true;
}

/* ---- the main screen in SONG MODE: the song's panel under two rows of the knobs' values --------------------------------- */

static void song_panel(Extra *x, uint8_t *l) {
   char t[32], name[16];
   uint8_t b[SG_NAME];
   song_follow(x);
   for (int i = 0; i < SG_NAME; ++i) b[i] = atomic_load_explicit(&x->sng[i], memory_order_relaxed);
   sg_name(b, name);
   xf_fill(l, 48, 31, 79, 32, 0);   /* shortcut: the unit slides the panel up when SONG MODE is entered; here it stands open */
   xf_fill(l, 47, 32, 81, 7, 1);
   snprintf(t, sizeof t, "SONG:%02d-%s", x->song_at + 1, name);
   xd_tiny(l, 48, 33, t, 0);
   xd_dots_v(l, 68, 40, 62);
   const int n = sg_length(x), playing = atomic_load(&x->sg_row), jump = atomic_load(&x->sg_jump);
   const bool flash = atomic_load(&x->sg_state) == 1 && fmod(atomic_load(&x->clock_pub), 48.0) >= 24.0;   /* the playing row's arrows flash: a beat on, a beat off (the rate is the play sign's; theirs was not measured) */
   for (int i = 0; i < 4 && x->sm_top + i <= n; ++i) {
      const int r = x->sm_top + i, y = 40 + 6 * i, p = sg_pat(x, r);
      snprintf(t, sizeof t, "%03d", r);
      xd_tiny(l, 54, y, t, 1);
      if (r == playing) { if (!flash) { se_arrow(l, 49, y, true, false); se_arrow(l, 123, y, false, false); } }
      else if (r == x->sm_row || r == jump) { se_arrow(l, 49, y, true, true); se_arrow(l, 124, y, false, true); }
      if (p == SG_END || p == SG_REM) { xf_text(l, 72, y, p == SG_END ? "END" : "REM", XF_FONT_WIDE, 1); continue; }
      if (p >= 0x80) {   /* LOOP: 000/01, JUMP: 006, HALT: 007 */
         const int to = sg_b(x, r, R_TO);
         if (to >= r) snprintf(t, sizeof t, "%s %03d", to == r ? "HALT:" : "JUMP:", to);
         else if (sg_b(x, r, R_REP)) snprintf(t, sizeof t, "LOOP: %03d/%02d", to, sg_b(x, r, R_REP));
         else snprintf(t, sizeof t, "LOOP: %03d/", to);
         xd_tiny(l, 72, y, t, 1);
         if (to < r && !sg_b(x, r, R_REP)) se_for_ever(l, 113, y + 1);
         continue;
      }
      pat_text(p, t);
      xf_text(l, 72, y, t, XF_FONT_WIDE, 1);
      snprintf(t, sizeof t, "%02d", sg_b(x, r, R_REP) + 1);
      xd_tiny(l, 93, y, t, 1);
      snprintf(t, sizeof t, "%02d", sg_b(x, r, R_OF));
      xd_tiny(l, 105, y, t, 1);
      snprintf(t, sizeof t, "%02d", sg_b(x, r, R_END) - sg_b(x, r, R_OF));
      xd_tiny(l, 115, y, t, 1);
   }
}
/* The keys the main screen gives the song: UP and DOWN point at a row, ENTER/YES sends the song there, KIT/SONG opens the SONG window. */
static bool song_main_button(Extra *x, int b, bool down) {
   if (!x->song || x->down[XB_FUNCTION]) return false;
   if (b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_KIT) return false;
   if (!down) return true;
   if (b == XB_KIT) { mx_win_shut(x); mx_win_open(x, W_SONG); }
   else if (b == XB_YES) mx_ask(x, MXQ_GOTO, x->sm_row, 0, 0);
   else sm_move(x, b == XB_DOWN ? 1 : -1);
   return true;
}
