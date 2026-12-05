/* mono_extra_start.h - Mono Extra: the sequencer played by notes. MULTI TRIG's modes SEQ START and SEQ TRNSP (notes on
 * its channel start the sequencer and move its tracks by the note's distance from C5, note 60) and MULTI MAP (each
 * range of keys on its channel a pattern, a part of it, a transpose and a TIMING). Audio thread; part of
 * mono_extra_unit.h. From the OS's note handler 0x24c3fa and the head of its clock routine 0x23901e.
 *
 * With a TIMING and the sequencer playing, what a note asks for waits for the next multiple of the timing's length,
 * counted in clocks from the start; else it is done at once. The transposes are the DSP's second glide (word 34, at
 * MULTI ENV's PORT); tracks whose TRANSPOSE scale is FIX stay. A note also starts MULTI ENV's attack and the last one
 * let go its release, so that the sequence sounds while a key is held. The sequencer is not stopped by a key let go.
 * SPDX-License-Identifier: GPL-3.0-only */

#define SS_NEXT INT64_MIN   /* a countdown of one: the next clock */
#define SS_NONE INT64_MAX

static Plugin *ss_lead(Super *u) { return u->track[u->poly ? u->poly_track : 0]; }
static int ss_wanted(const Super *u) { return 16 * (int)lrint(su_value(u, SU_PAT_BANK)) + (int)lrint(su_value(u, SU_PAT_NUMBER)); }
static int ss_len(const Super *u, int p) { return pat_length(&u->track[0]->ui.pat[p & 127]); }
static bool ss_fix(const Super *u, int p, int t) { return atomic_load_explicit(&u->scene[p & 127][SU_TR_SCALE - SU_TR + t], memory_order_relaxed) == M6_SCALE_FIX; }
static void ss_env(Super *u, int command) { u->cpu.env = u->cpu.env_a = command; }
/* The transposes that wait for the countdown's end (0x2bda12), and the ones set at once: word 34, and what the sequencer's
 * notes carry from then on (0x2bd9fa). p: the pattern whose FIX tracks stay. */
static void ss_wait_tr(Extra *x, const Super *u, int p, int tr) { x->ss_all = tr; for (int t = 0; t < SU_TRACKS; ++t) x->ss_tr[t] = ss_fix(u, p, t) ? 0 : tr; }
static void ss_set_tr(Super *u, int p, int tr) {
   u->extra->ss_mtr = tr;
   for (int t = 0; t < SU_TRACKS; ++t) {
      const int v = ss_fix(u, p, t) ? 0 : tr;
      u->cpu.trn[t] = v * 2048 / 12;
      u->cpu.seq_tr[t] = v;
   }
}
/* The sequencer halted without the transport's stop (0x2358e6): its notes end and every lock returns to the kit. What
 * is started after it begins as from stopped: a pattern asked for is taken at once. */
static void ss_halt(Super *u) {
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      while (s->seq_nheld) su_seq_note(u, s, s->seq_held[--s->seq_nheld], 0);
      seq_unlock(s);
   }
}
/* The countdown (0x2bd9f6): to the first multiple of a step << (timing - 1) clocks past the clocks run since the start. */
static void ss_count(Extra *x, Super *u, int timing) {
   const Plugin *s = ss_lead(u);
   const int64_t n = (int64_t)mt_clocks[s->seq.speed] << (timing - 1), since = s->seq_clock - x->ss_origin + 1;
   x->ss_fire = x->ss_origin + ((since < 0 ? 0 : since) / n + 1) * n;
   x->ss_wait = true;
}
/* The sequencer starts (0x231a78): stopped or paused, from the top; playing, it begins anew at the next clock if a
 * place to begin at waits (0x2bda4a). */
static void ss_begin(Extra *x, Super *u) {
   if (x->run == 1) { x->ss_start = true; return; }
   if (x->run == 2 && !x->parked) for (int t = 0; t < SU_TRACKS; ++t) seq_stop(u->track[t]);
   x->run = 1;
   x->pos = 0;
   x->parked = false;
   x->sg_from = x->ss_origin = 0;
   x->ss_at = -1;
}
/* The countdown's end (the clock routine's head): MULTI ENV's attack, the transposes, the pattern and its steps. */
static void ss_apply(Extra *x, Super *u) {
   ss_env(u, 1);
   for (int t = 0; t < SU_TRACKS; ++t) { u->cpu.trn[t] = x->ss_tr[t] * 2048 / 12; u->cpu.seq_tr[t] = x->ss_tr[t]; }
   x->ss_mtr = x->ss_all;
   if (x->ss_pat >= 0 && x->ss_pat != ss_lead(u)->seq.pat) {
      mx_pick(u, x->ss_pat);
      for (int t = 0; t < SU_TRACKS; ++t) { Plugin *s = u->track[t]; s->seq.pat = s->seq.next = x->ss_pat; pat_publish(s); }
   }
   x->sg_of = x->ss_of;
   x->sg_last = x->ss_end;
   x->sg_live = true;
   for (int t = 0; t < SU_TRACKS; ++t) {   /* the steps count at once, though the playhead goes on from where it is */
      Plugin *s = u->track[t];
      if (s->seq_clock != SEQ_STOPPED) s->seq.end = x->ss_end ? x->ss_end : pat_length(pat_now(s));
   }
}
/* Each clock, before the first of the tracks runs it: a countdown ends, a start waits. True for every track at a clock
 * the sequence begins anew at: the track is placed there. */
static bool mx_restart(void *super, const Plugin *s, int64_t c) {
   Super *u = super;
   Extra *x = u->extra;
   if (!x) return false;
   if (s == ss_lead(u)) {
      if (x->ss_wait && (x->ss_fire == SS_NEXT || c >= x->ss_fire)) { x->ss_wait = false; ss_apply(x, u); x->ss_start = true; }
      if (x->ss_start) {
         x->ss_start = false;
         if (x->ss_at >= 0) {
            x->sg_live = true;
            x->sg_from = c - (int64_t)(x->ss_at - x->sg_of) * mt_clocks[s->seq.speed];
            x->ss_origin = x->ss_again = c;
            x->ss_at = -1;
         }
      }
   }
   return x->ss_again == c;
}
/* PLAY's start (0x23487a): MULTI ENV open and every transpose of a played sequence gone. */
static void ss_plain(Extra *x, Super *u) {
   ss_env(u, 3);
   memset(u->cpu.trn, 0, sizeof u->cpu.trn);
   x->ss_mtr = 0;
   x->ss_origin = 0;
}

/* ---- SEQ START and SEQ TRNSP: MULTI TRIG's channel ------------------------------------------------------------------ */

static void ss_on(Extra *x, Super *u, int key) {
   const int mode = u->cpu.mode, timing = atomic_load_explicit(&x->timing, memory_order_relaxed);
   if (x->ss_n >= 64) return;
   x->ss_held[x->ss_n++] = (uint8_t)key;
   const int p = mode == 2 ? ss_wanted(u) : ss_lead(u)->seq.pat;   /* SEQ START looks at the pattern that waits */
   if (timing && x->run) {
      if (x->run == 2) {   /* paused: stopped and started as PLAY starts it */
         for (int t = 0; t < SU_TRACKS; ++t) if (!x->parked) seq_stop(u->track[t]);
         x->run = 1; x->pos = 0; x->parked = false; x->sg_from = 0;
         ss_plain(x, u);
         return;
      }
      ss_count(x, u, timing);
      ss_wait_tr(x, u, p, key - 60);
      x->ss_pat = -1;
      x->ss_of = x->ss_end = 0;
      x->ss_at = mode == 2 ? 0 : -1;   /* SEQ START begins the pattern anew, SEQ TRNSP plays on */
      return;
   }
   x->sg_of = x->sg_last = 0;   /* the whole pattern */
   x->ss_at = 0;
   ss_set_tr(u, p, key - 60);
   if (x->ss_n == 1) {
      if (mode == 2) { ss_halt(u); ss_begin(x, u); }
      else if (x->run != 1) ss_begin(x, u);
   }
   ss_env(u, 1);
}
static void ss_off(Extra *x, Super *u, int key) {
   const int mode = u->cpu.mode, timing = x->run == 1 ? atomic_load_explicit(&x->timing, memory_order_relaxed) : 0;
   if (x->ss_n == 1 && x->ss_held[0] == key) {   /* the last key: MULTI ENV's release, unless something still waits */
      x->ss_n = 0;
      if (!x->ss_wait) ss_env(u, 2);
      return;
   }
   for (int i = 0; i < x->ss_n; ++i) {
      if (x->ss_held[i] != key) continue;
      if (i == x->ss_n - 1 && i > 0) {   /* the newest: back to the key held before it */
         const int back = x->ss_held[i - 1] - 60;
         if (!timing) ss_set_tr(u, ss_lead(u)->seq.pat, back);
         else {
            ss_count(x, u, timing);
            ss_wait_tr(x, u, mode == 2 ? ss_wanted(u) : ss_lead(u)->seq.pat, back);
            x->ss_pat = -1;
            x->ss_of = x->ss_end = 0;
            x->ss_at = mode == 2 ? 0 : -1;
         }
      } else memmove(x->ss_held + i, x->ss_held + i + 1, (size_t)(x->ss_n - 1 - i));
      --x->ss_n;
   }
}

/* ---- MULTI MAP: its channel's keys ------------------------------------------------------------------------------- */

/* The map's row of a key (0x241b1a): the first whose upper key is not below it, of thirty-one. -1: past the last. */
static int mm_row(const uint8_t *g, int key) {
   int r = 0;
   while (r < 30 && (int8_t)g[G_MAP_KEY + r] < key) ++r;
   return (int8_t)g[G_MAP_KEY + r] < key ? -1 : r;
}
/* What a key's row asks for. False: no row, or the row's first step is past the pattern's end. */
static bool mm_look(Extra *x, Super *u, int key, int *p, int *of, int *end, int *tr, int *tim) {
   const uint8_t *g = x->glob[atomic_load_explicit(&x->live, memory_order_relaxed) & 7];
   const int r = mm_row(g, key);
   if (r < 0) return false;
   *p = g[G_MAP_PAT + r] == 0xff ? (x->run == 1 ? ss_lead(u)->seq.pat : ss_wanted(u)) : g[G_MAP_PAT + r] & 127;
   const int len = ss_len(u, *p), whole = g[G_MAP_OFS + r] == 0xff;
   *of = whole ? 0 : g[G_MAP_OFS + r];
   int ln = whole ? len : g[G_MAP_LEN + r];
   if (len < *of) return false;
   if (len < ln + *of) ln = len - *of;
   *end = *of + ln;
   *tr = (int8_t)g[G_MAP_TRN + r] + key - 60;
   *tim = g[G_MAP_TIM + r];
   return true;
}
/* A row done at once (the handler's untimed branch): the sequencer is halted, the row's pattern and steps are taken as
 * a stopped sequencer takes them (0x233cf8), and it starts at the row's first step at the next clock, when the
 * transposes and MULTI ENV's attack come too. */
static void mm_now(Extra *x, Super *u, int p, int of, int end) {
   ss_halt(u);
   mx_pick(u, p);
   x->sg_of = x->ss_of = x->ss_at = of;
   x->sg_last = x->ss_end = end;
   x->sg_live = true;
   x->ss_pat = p;
   x->ss_wait = true;
   x->ss_fire = SS_NEXT;
   ss_begin(x, u);
   ss_env(u, 1);
}
static void mm_on(Extra *x, Super *u, int key) {
   int p, of, end, tr, tim;
   if (x->mm_n >= 64) return;
   x->mm_held[x->mm_n] = (uint8_t)key;
   const uint8_t *g = x->glob[atomic_load_explicit(&x->live, memory_order_relaxed) & 7];
   if (mm_row(g, key) < 0) { ++x->mm_n; return; }
   if (!mm_look(x, u, key, &p, &of, &end, &tr, &tim)) return;
   ++x->mm_n;
   ss_wait_tr(x, u, p, tr);
   if (tim && x->run == 1) {
      ss_count(x, u, tim);
      x->ss_pat = p;
      x->ss_of = x->ss_at = of;
      x->ss_end = end;
      return;
   }
   mm_now(x, u, p, of, end);
}
static void mm_off(Extra *x, Super *u, int key) {
   if (x->mm_n == 1 && x->mm_held[0] == key) {
      x->mm_n = 0;
      if (!x->ss_wait) ss_env(u, 2);
      return;
   }
   for (int i = 0; i < x->mm_n; ++i) {
      if (x->mm_held[i] != key) continue;
      if (i == x->mm_n - 1 && i > 0) {   /* the newest: back to the row of the key held before it */
         int p, of, end, tr, tim;
         if (mm_look(x, u, x->mm_held[i - 1], &p, &of, &end, &tr, &tim)) {
            ss_wait_tr(x, u, p, tr);
            if (!tim) mm_now(x, u, p, of, end);
            else { ss_count(x, u, tim); x->ss_pat = p; x->ss_of = x->ss_at = of; x->ss_end = end; }
         }
      } else memmove(x->mm_held + i, x->mm_held + i + 1, (size_t)(x->mm_n - 1 - i));
      --x->mm_n;
   }
}
/* A note from outside on one of the two channels. True: it was taken. */
static bool ss_note(Super *u, int channel, int key, int vel) {
   Extra *x = u->extra;
   if (channel == u->cpu.multi_ch) {
      if (u->cpu.mode < 2) return false;   /* ALL TRK and SPLIT KEY are the note handler's (m6_multi) */
      if (vel) ss_on(x, u, key); else ss_off(x, u, key);
      return true;
   }
   if (channel != atomic_load_explicit(&x->map_ch, memory_order_relaxed)) return false;
   if (vel) mm_on(x, u, key); else mm_off(x, u, key);
   return true;
}
