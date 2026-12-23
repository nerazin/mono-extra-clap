/* mono_track_host.h - the Monomachine main CPU's side of one track: knob
 * slew, the three LFOs and the 52-word parameter block.
 *
 * A port of the main OS of OS 1.32B: its frame routine (0x247dba), LFO step
 * (0x267aba), evaluate (0x24010c), waves (0x240496..), apply (0x23fe46) and
 * slew (0x267dee). A frame is three DSP blocks (48 samples); the arithmetic is
 * the CPU's, 32-bit and wrapping.
 *
 * C99. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_TRACK_HOST_H
#define MONO_TRACK_HOST_H

enum { L_PAGE, L_DEST, L_TRIG, L_WAVE, L_MULT, L_SPD, L_INTL, L_DPTH };
enum { MT_FREE, MT_TRIG, MT_HOLD, MT_ONE, MT_HALF };
enum { MT_KNOBS = 32 };   /* SYN, AMP, FILT, EFX */
enum { MT_VOICES = 6, MT_STEPS = 64, MT_LOCKS = 56 };   /* lockable: SYN AMP FILT EFX LFO1-3, eight each */

typedef struct {
   int32_t pos, out, hold, inc, rem, gate, count;
   int32_t rnd_a, rnd_b, acc, delta, start;
   int seg, page, dest;     /* RND's last segment; the target, as of the last evaluation */
   int32_t hold_pos;        /* not the OS's, for the editor: pos when hold was taken, -1 before the first trig */
   int32_t gate_count, gate_open; /* editor only: INTL when applied, before this frame's timer and possible retrig */
   int target;              /* editor only: page * 8 + destination actually applied, zero for pitch, MIDI or gated off */
   int32_t before, after;   /* values immediately around this addition, including the firmware's clipping */
} MtLfo;

/* One KIT ASSIGN row of the KEY VEL or KEY TRK tab: its target and what it adds. */
typedef struct { int page, dest; int32_t value; } MtAssign;

typedef struct {
   int32_t knob[MT_KNOBS];  /* what each knob sends (value << 16): SYN 0-7, AMP 8-15, FILT 16-23, EFX 24-31 */
   int32_t level;           /* LEVEL << 16 */
   int32_t level_mod;       /* the host's modulation of LEVEL (word units), added after the slew as the knobs' is */
   int32_t raw[3][8];       /* the LFO pages' values, 0..127 */
   int32_t bend;            /* what KIT ASSIGN adds to word 30 */
   MtAssign assign[12];     /* KIT ASSIGN's rows in the order applied (0x010003ba): JOY R, L, U, D, VEL, KEY, then the second row of each */
   int32_t shadow[3][8];    /* LFO parameters as the LFOs read them: raw << 16, plus LFO-to-LFO modulation */
   int32_t word[MT_WORDS];  /* the block before modulation */
   int32_t block[MT_WORDS]; /* the block the DSP gets */
   MtLfo lfo[3];
   uint32_t frame;
   int lfo_trig;            /* an LFO trig is pending until the next step */
   int no_port;             /* PORTAMENTO ONLY LEGATO's flag (0x1001868): PORT goes out as 0 until the next slew */
} MtHost;

static const int32_t mt_lfo_range[8] = {2, 4, 14, 24, 48, 96, 192, 384};   /* PTCH page by DEST (0x2590d4) */
static const int32_t mt_lfo_start[16] = {0, 0, -0x800000, 0x800000, 0x800000, -0x800000, 0x800000, -0x800000};   /* 0x259094 */

static inline int32_t mt_i32(int64_t v) { return (int32_t)(uint32_t)(uint64_t)v; }
static inline int32_t mt_hi16(int32_t v) { return (int16_t)(uint16_t)((uint32_t)v >> 16); }
/* a list parameter's index: raw x n / 128 */
static inline int mt_list(int32_t shadow, int n) {
   const int32_t v = mt_hi16(shadow) * n;
   return (v < 0 ? v + 127 : v) >> 7;
}
static inline int mt_dest(int32_t shadow) { return mt_i32((int64_t)(uint32_t)shadow * 8) >> 23; }

static void mt_wave(MtLfo *s, int wave, int restart, int32_t inc) {
   const int32_t p = s->pos;
   const int32_t p2 = mt_i32((int64_t)p * 2), p4 = mt_i32((int64_t)p * 4);
   const int edge = p == 0x800000 || p == 0x400000;
   switch (wave) {
   case 0: s->out = p <= 0x1fffff ? p4 : p > 0x5fffff ? mt_i32((int64_t)p4 - 0x2000000) : mt_i32(0x1000000 - (int64_t)p4); break;
   case 1: s->out = p <= 0x1fffff ? mt_i32(-(int64_t)p4) : p > 0x5fffff ? mt_i32(0x2000000 - (int64_t)p4) : mt_i32((int64_t)p4 - 0x1000000); break;
   case 3: s->out = mt_i32(0x800000 - (int64_t)p2); break;
   case 4: s->out = edge ? 0 : p <= 0x3fffff ? 0x800000 : -0x800000; break;
   case 5: s->out = edge ? 0 : p <= 0x3fffff ? -0x800000 : 0x800000; break;
   case 6: case 7:
      if (restart) s->out = wave == 6 ? 0x800000 : -0x800000;
      else s->out = mt_i32((int64_t)s->out - (mt_i32((int64_t)(s->out >> 10) * (inc >> 5)) >> 6));
      break;
   case 8: s->out = p <= 0x3fffff ? p2 : p == 0x400000 ? 0x800000 : 0; break;
   case 9: s->out = p <= 0x3fffff ? mt_i32(-(int64_t)p2) : p == 0x400000 ? -0x800000 : 0; break;
   case 10: {   /* eight random steps per cycle */
      if (edge) { s->out = 0; break; }
      const int seg = p >> 20;
      if (!restart && seg == s->seg) break;
      s->seg = (int8_t)seg;
      const int32_t sum = mt_i32((int64_t)s->rnd_a + s->rnd_b);
      s->out = (sum & 0x7fffff) - 0x400000;
      s->rnd_b = s->rnd_a;
      s->rnd_a = sum;
      break;
   }
   default: s->out = mt_i32((int64_t)p2 - 0x800000); break;   /* SAW, and the unused list entries */
   }
}

static void mt_lfo_evaluate(MtHost *h, int l, int restart, int32_t inc) {
   MtLfo *s = &h->lfo[l];
   const int32_t *sh = h->shadow[l];
   const int wave = mt_list(sh[L_WAVE], 11), mode = mt_list(sh[L_TRIG], 5);
   mt_wave(s, wave & 15, restart, inc);
   const int32_t src = mode == MT_HOLD ? s->hold : s->out, st = mt_lfo_start[wave & 15];
   const int retrig = mode != MT_FREE && mode != MT_HOLD;
   if (mt_list(sh[L_PAGE], 9) == 0) {
      const int32_t range = mt_lfo_range[mt_dest(sh[L_DEST]) & 7], d = mt_hi16(sh[L_DPTH]);
      s->delta = mt_i32((int64_t)mt_i32((int64_t)(mt_i32((int64_t)d * mt_hi16(src)) >> 2) * range) - s->acc) >> 2;
      if (retrig) s->start = mt_i32((int64_t)(mt_i32((int64_t)mt_hi16(st) * d) >> 2) * range);
   } else {
      const int32_t d = sh[L_DPTH] >> 11;
      s->delta = mt_i32((int64_t)mt_i32((int64_t)(src >> 12) * d) - s->acc) >> 2;
      if (retrig) s->start = mt_i32((int64_t)(st >> 12) * d);
   }
   s->page = mt_list(sh[L_PAGE], 9);
   s->dest = mt_dest(sh[L_DEST]) & 7;
}

/* Once per eight frames. elapsed: DSP blocks since the last step (24). */
static void mt_lfo_step(MtHost *h, int32_t elapsed, int32_t tick) {
   const int trig = h->lfo_trig;
   h->lfo_trig = 0;
   for (int l = 0; l < 3; ++l) {
      MtLfo *s = &h->lfo[l];
      const int32_t *sh = h->shadow[l];
      const int mode = mt_list(sh[L_TRIG], 5);
      int restart = mode == MT_HOLD ? 0 : trig;
      const int32_t d = mt_i32((int64_t)mt_i32((int64_t)(sh[L_SPD] >> 10) * tick) * elapsed);
      const int32_t q = mt_i32((int64_t)s->rem + d + 496125) / 992250;
      s->rem = mt_i32((int64_t)d + s->rem - (int64_t)q * 992250);
      const int32_t inc = mt_i32((int64_t)((uint64_t)(uint32_t)q << (6 + mt_list(sh[L_MULT], 7))));
      s->inc = inc;
      if (restart && mode > MT_FREE) {
         s->pos = 0;
         mt_lfo_evaluate(h, l, 1, inc);
      } else {
         const int32_t p = mt_i32((int64_t)s->pos + inc);
         s->pos = p;
         restart = 0;
         if (mode == MT_HALF && p > 0x400000) s->pos = 0x400000;
         else if (p > 0x7fffff) {
            if (mode == MT_ONE) s->pos = 0x800000;
            else { s->pos = mt_i32((int64_t)p - 0x800000); restart = 1; }
         }
         mt_lfo_evaluate(h, l, restart, inc);
      }
      if (trig) { s->hold = s->out; s->hold_pos = s->pos; s->count = 0x791d0000; s->gate = 1; }
   }
}

/* Each LFO's value onto its target. With an LFO trig pending, TRIG/ONE/HALF
 * LFOs go to their start value; the firmware stops looking at the trig for
 * the rest of the track at the first gated LFO in FREE or HOLD. */
static void mt_lfo_apply(MtHost *h, int trig) {
   for (int l = 0; l < 3; ++l) {
      MtLfo *s = &h->lfo[l];
      s->target = 0;
      s->gate_open = s->gate;
      s->gate_count = s->count;
      if (!s->gate) continue;
      if (trig) {
         const int mode = mt_list(h->shadow[l][L_TRIG], 5);
         if (mode == MT_FREE || mode == MT_HOLD) trig = 0;
         else s->acc = s->start;
      }
      const int32_t v = s->acc;
      int32_t *p;
      if (s->page == 0) p = &h->block[W_PMOD];
      else if (s->page == 1) p = &h->block[W_SYN + s->dest];
      else if (s->page <= 4) p = &h->block[(s->page - 2) * 8 + s->dest];
      else if (s->page <= 7) p = &h->shadow[s->page - 5][s->dest];
      else continue;       /* MIDI: nothing on an audio track */
      if (s->page) {
         s->target = s->page * 8 + s->dest;
         s->before = s->after = *p;
      }
      if (!v) continue;
      *p = mt_i32((int64_t)*p + v);
      if (v > 0) { if (*p > 0x7effff) *p = 0x7effff; }
      else if (*p < 0) *p = 0;
      if (s->target) s->after = *p;
   }
}

/* The LFO parameters as the LFOs read them, before LFO-to-LFO modulation. */
static void mt_host_shadows(MtHost *h, const int32_t *mod) {
   for (int l = 0; l < 3; ++l)
      for (int k = 0; k < 8; ++k) {
         const int64_t v = (int64_t)h->raw[l][k] * 65536 + (mod ? mod[MT_KNOBS + 8 * l + k] : 0);
         h->shadow[l][k] = v < 0 ? 0 : v > 0x7f0000 ? 0x7f0000 : (int32_t)v;
      }
}

/* mod: per-parameter additions from the host (word units; SYN..EFX then the
 * LFO pages), or NULL. */
static void mt_host_rebuild(MtHost *h, const int32_t *mod) {
   memcpy(h->block, h->word, sizeof h->block);
   if (h->level_mod) {
      const int64_t v = (int64_t)h->block[W_LEVEL] + h->level_mod;
      h->block[W_LEVEL] = v < 0 ? 0 : v > 0x7f0000 ? 0x7f0000 : (int32_t)v;
   }
   mt_host_shadows(h, mod);
   if (mod)
      for (int k = 0; k < MT_KNOBS; ++k)
         if (mod[k]) {
            int32_t *p = &h->block[k < 8 ? W_SYN + k : k - 8];
            const int64_t v = (int64_t)*p + mod[k];
            *p = v < 0 ? 0 : v > 0x7effff ? 0x7effff : (int32_t)v;
         }
   /* KIT ASSIGN (0x010003ba): pitch bend, velocity and key; then the LFOs */
   h->block[W_PMOD] = mf_add_mod(h->block[W_PMOD], h->bend);
   for (int i = 0; i < 12; ++i) {
      const MtAssign *a = &h->assign[i];
      int32_t *p = a->page == 0 ? &h->block[W_PMOD] : a->page == 1 ? &h->block[W_SYN + a->dest]
                 : a->page <= 4 ? &h->block[(a->page - 2) * 8 + a->dest] : a->page <= 7 ? &h->shadow[a->page - 5][a->dest] : NULL;
      if (p) *p = mf_add_mod(*p, a->value);   /* MIDI: nothing on an audio track */
   }
   mt_lfo_apply(h, h->lfo_trig);
}

/* KIT ASSIGN's value for a controller at 0..127 (0x23f8ba): ctl x ADD x the page's
 * step, 4 x the DEST range in semitones on PTCH (0x251b30) and $400 elsewhere. */
static int32_t mt_assign_value(int ctl, int page, int dest, int add) {
   return ctl * add * (page == 0 ? 4 * mf_range[dest & 7] : 0x400);
}

/* The joystick's four directions as the main OS keeps them for a track, each 0..127 (0x23fbc4 right, 0x23fb5e left,
 * 0x23faf6 up, 0x23fa8e down). A direction that moves sets the one across to 0 once, if that was off centre. From MIDI:
 * the pitch bend is right and left, controller 1 up, controller 2 down. */
enum { MT_JOY_R, MT_JOY_L, MT_JOY_U, MT_JOY_D, MT_SRC_VEL, MT_SRC_KEY, MT_SOURCES };
typedef struct { uint8_t v[4], off[4]; } MtJoy;
static void mt_joy(MtJoy *j, int dir, int v) {
   j->v[dir] = (uint8_t)v;
   j->off[dir] = v != 0;
   if (j->off[dir ^ 1]) { j->off[dir ^ 1] = 0; j->v[dir ^ 1] = 0; }
}
/* v: the bend's top 8 bits, 128 at the centre (0x24ae2a). */
static void mt_joy_bend(MtJoy *j, int v) {
   if (v >= 128) mt_joy(j, MT_JOY_R, v - 128); else mt_joy(j, MT_JOY_L, 127 - v);
}
/* With MIRR on, setting a row of the first direction of a pair (0: right, 1: up), or turning MIRR on, sets the second
 * direction's rows again and gives it the first one's value (0x24272e passes that one to 0x23f8ba). It keeps it until
 * the stick next crosses to that side: an edit with the stick off centre leaves the two cancelling each other. */
static void mt_joy_mirror(MtJoy *j, int pair) { j->v[2 * pair + 1] = j->v[2 * pair]; }
/* KIT ASSIGN's twelve rows from its settings and the six sources' values. mirror[0]: JOY L takes JOY R's rows with
 * ADD negated (MIRR, 0x24272e); mirror[1]: JOY D takes JOY U's. */
typedef struct { int8_t page, dest, add; } MtRow;
static void mt_assign_rows(MtHost *h, const MtRow row[MT_SOURCES][2], const int ctl[MT_SOURCES], const int mirror[2]) {
   for (int slot = 0; slot < 2; ++slot)
      for (int src = 0; src < MT_SOURCES; ++src) {
         MtRow r = row[src][slot];
         if (src < 4 && (src & 1) && mirror[src >> 1]) { r = row[src - 1][slot]; r.add = (int8_t)-r.add; }
         h->assign[MT_SOURCES * slot + src] = (MtAssign){r.page, r.dest, mt_assign_value(ctl[src], r.page, r.dest, r.add)};
      }
}

/* Words at their targets, LFOs at rest. */
static void mt_host_reset(MtHost *h) {
   memset(h->lfo, 0, sizeof h->lfo);
   memset(h->word, 0, sizeof h->word);
   for (int l = 0; l < 3; ++l) {
      h->lfo[l].rnd_a = 19741974;   /* the OS's power-on seed */
      h->lfo[l].rnd_b = 666;
      h->lfo[l].hold_pos = -1;
   }
   for (int k = 0; k < MT_KNOBS; ++k) h->word[k < 8 ? W_SYN + k : k - 8] = h->knob[k];
   h->word[W_PMOD] = 64 << 16;
   h->word[W_LEVEL] = h->level;
   h->frame = 0;
   h->lfo_trig = 0;
}

/* PORTAMENTO ONLY LEGATO. A note played alone sets a flag (0x1001868). While it is set the frame routine clears the
 * PORT word, here at a track's start before the frame's locks (0x2480a6) and again after the LFOs (0x2481f0). The next
 * slew, one frame in eight, clears it once more and ends the flag (0x10008b0). So that note does not glide, and PORT
 * then comes back from 0, a quarter of the way to the knob at each slew: about 50 ms to nine tenths of it. */
static void mt_host_begin(MtHost *h) {
   if (h->no_port) h->word[W_PORT] = 0;
}
/* An LFO or a KIT ASSIGN row aimed at PORT keeps what the word was when it was added to (0x10003ba, 0x23fe46) and the
 * next undo puts that back (0x1000416, 0x100043a): a lock written this frame, or the slew's step, which a clearing
 * after the adding else takes. */
static int mt_port_kept(const MtHost *h) {
   for (int l = 0; l < 3; ++l) if (h->lfo[l].gate && h->lfo[l].page == 2 && h->lfo[l].dest == W_PORT) return 1;   /* INTL's gate shut: not added to */
   for (int i = 0; i < 12; ++i) if (h->assign[i].page == 2 && h->assign[i].dest == W_PORT) return 1;
   return 0;
}

/* One frame: the block for the next three DSP blocks. The caller has set the
 * one-shot and info words in h->word (W_NOTE, W_FTRIG, W_PITCH, W_TICK, W_RECIP,
 * W_ROUTE, W_MTUNE) and called mt_host_begin before the frame's locks. */
static void mt_host_frame(MtHost *h, const int32_t *mod) {
   const uint32_t f = h->frame++;
   const int32_t tick = h->word[W_TICK];
   mt_host_rebuild(h, mod);
   if (h->no_port) {
      h->block[W_PORT] = 0;
      if (!mt_port_kept(h)) h->word[W_PORT] = 0;
   }
   if (!(f & 1)) {   /* interlace timers, then every LFO moves a quarter of the way */
      for (int l = 0; l < 3; ++l) {
         MtLfo *s = &h->lfo[l];
         const int32_t intl = h->shadow[l][L_INTL];
         if (!intl) s->gate = 1;
         else if (s->count < 0) {
            s->count = mt_i32((int64_t)s->count + 0x78f00000);
            s->gate = !s->gate;
         } else s->count = mt_i32((int64_t)s->count - mt_i32((int64_t)(intl >> 6) * tick));
      }
      for (int l = 0; l < 3; ++l) h->lfo[l].acc = mt_i32((int64_t)h->lfo[l].acc + h->lfo[l].delta);
   }
   if ((f & 7) == 1) {   /* every knob's word moves a quarter of the way to its value */
      for (int k = 0; k < MT_KNOBS; ++k) {
         int32_t *w = &h->word[k < 8 ? W_SYN + k : k - 8];
         *w = mt_i32((int64_t)*w * 3 + h->knob[k]) >> 2;
      }
      h->word[W_PMOD] = mt_i32((int64_t)h->word[W_PMOD] * 3 + (64 << 16)) >> 2;
      h->word[W_LEVEL] = mt_i32((int64_t)h->word[W_LEVEL] * 3 + h->level) >> 2;
      mt_host_rebuild(h, mod);
      if (h->no_port > 0) {
         h->no_port = 0;
         h->block[W_PORT] = 0;
         if (!mt_port_kept(h)) h->word[W_PORT] = 0;
      }
   }
   if ((f & 7) == 0) mt_lfo_step(h, 24, tick);
}

/* ---- the pattern's length and speed (SCALE SETUP) -------------------------------
 * A pattern is 2-64 steps, in pages of 16 (length: pattern byte 0x424). Its speed
 * (0x425) is 1X, 2X, 3/4X or 3/2X: 6, 3, 8 or 4 MIDI clocks a step (0x257e94). */
static const int mt_clocks[4] = {6, 3, 8, 4};

/* The playhead as the sequencer's clock routine 0x23901e moves it, one MIDI clock at
 * a time (24 a beat; swing is not modelled). A step's routines run from a timer the
 * step sets to its own length, while the step counter runs on its own: it reads the
 * speed again at each step, and on the loop's first step at every clock. A speed
 * changed during that step therefore moves the counter at once but not the timer:
 * step 1 can run twice, or step 2 be skipped or run late. A new length waits for
 * the wrap. */
typedef struct {
   int step;    /* 0x2bc284 */
   int clock;   /* clocks into the step, 0x2bc29c */
   int speed;   /* the speed in use, 0x2bc2a8 */
   int end;     /* the length in use, 0x2bda3e */
   int wait;    /* clocks until the step routines run (0x2bc26c, in clocks) */
   int rec;     /* the step live recording writes to, 0x2bc288 */
   int pat;     /* the pattern playing, 0x2bda2e */
   int next;    /* the one to play after it, 0x2bda32: itself unless a change waits */
} MtSeq;

/* The playhead just before clock c, as if length and speed had been the same since clock 0. */
static void mt_seq_at(MtSeq *q, int64_t c, int length, int speed) {
   const int n = mt_clocks[speed];
   int64_t steps = c / n;
   if (steps * n > c) --steps;
   q->clock = (int)(c - steps * n);
   q->step = (int)(((steps % length) + length) % length);
   q->speed = speed;
   q->end = length;
   q->wait = q->clock ? n - q->clock : 0;
   q->rec = q->clock > (speed ? 2 : 3) ? (q->step + 1) % length : q->step;
}
/* One clock. speed: the playing pattern's; next_length, next_speed: q->next's. Returns the step whose routines run, or -1.
 * Live recording turns to the next step in the middle of this one: at 1X after 3 of its 6 clocks, else after 2, of 3, 8
 * or 4. The clock on which the step counter moves on leaves q->clock at 0. When it passes the end, the next pattern
 * plays from that clock (0x23901e): its length is the new end and the loop's first step reads its speed, while the
 * counter has taken the old one's. A new length set meanwhile (0x23d004) would be the next one's on the unit; here
 * each pattern keeps its own. */
static int mt_seq_clock(MtSeq *q, int speed, int next_length, int next_speed) {
   const int run = q->wait < 1 ? q->step : -1;
   if (q->clock == (q->speed ? 2 : 3)) q->rec = q->step == q->end - 1 ? 0 : q->step + 1;
   if (++q->clock >= mt_clocks[q->speed]) {
      q->clock = 0;
      q->speed = speed;
      if (++q->step >= q->end) { q->step = 0; q->end = next_length; q->pat = q->next; speed = next_speed; }
   }
   const int n = mt_clocks[q->speed];
   if (q->step == 0) q->speed = speed;
   if (run >= 0) q->wait = n;
   q->wait--;
   return run;
}

/* Setting the length (0x23d004) to one that reaches a new page fills that page from a
 * lower one when the old length did not reach it and it is empty: page 2 from 1, 3 from
 * 1, 4 from 2 (0-based here). Returns the page to fill and *src the one to copy, or -1. */
static int mt_grow_page(int old, int length, int *src) {
   if (length > 48) { *src = 1; return old <= 48 ? 3 : -1; }
   if (length > 32) { *src = 0; return old <= 32 ? 2 : -1; }
   if (length > 16) { *src = 0; return old <= 16 ? 1 : -1; }
   return -1;
}

/* ---- parameter locks ----------------------------------------------------------
 * A step's locks (0x2313c4): a locked value is sent whenever the playhead reaches
 * its step, trig or no trig. A parameter returns to its kit value only at the
 * next step with an AMP trig that does not lock it. on[page]: the parameters now
 * away from the kit. Writes (id, value) in the firmware's order, value -1 for a
 * return to the kit; returns how many. */
static int mt_step_locks(uint8_t on[7], const int8_t lock[MT_LOCKS], int amp, int *ids, int *values) {
   int n = 0;
   for (int id = 0; id < MT_LOCKS; ++id) {
      const int page = id >> 3, bit = 1 << (id & 7);
      if (lock[id] >= 0) {
         ids[n] = id; values[n++] = lock[id];
         on[page] |= (uint8_t)bit;
      } else if (amp && (on[page] & bit)) {
         ids[n] = id; values[n++] = -1;
         on[page] &= (uint8_t)~bit;
      }
   }
   return n;
}

/* ---- a step's notes and trigs ---------------------------------------------------
 * The step routine 0x234062 turns a step into messages and the clock routine 0x23901e sends them, in this order,
 * to the note and controller handlers that MIDI in takes too (0x24c3fa, 0x24bb50):
 * - a pitch with all three trigs: a note-on at velocity 100, after a note-off for every note the sequencer still
 *   holds on the track, then in POLY the step's chord notes; a pitch that MIDI in holds is not sent in POLY (0x2bc018);
 * - NOTE OFF: note-offs for the notes the sequencer holds, or with none held CC 99 0x7e: the AMP envelope's release;
 * - a pitch with some or no trigs: the pitch alone (CC 99 0x70+t, only on a trigless step when there are no trigs);
 * - some trigs, or trigs with no pitch: those trigs alone (CC 99 0x7f).
 * The NOTE OFF CC shares the trigs' buffer, so a step with both sends only the release: the editor never makes one.
 * held: the notes the sequencer holds, oldest first, updated. midi: the pitches MIDI in holds. Returns how many. */
enum { MT_TRIG_AMP = 1, MT_TRIG_FILT = 2, MT_TRIG_LFO = 4, MT_TRIG_OFF = 8, MT_TRIG_NONE = 0x40 };
enum { MT_MSG_ON, MT_MSG_OFF, MT_MSG_PITCH, MT_MSG_TRIGS, MT_MSG_RELEASE };
enum { MT_CHORD = 5, MT_HELD = 1 + MT_CHORD };
typedef struct { uint8_t kind, a; } MtMsg;
static int mt_step_msgs(unsigned bits, int pitch, const uint8_t chord[MT_CHORD], int poly, const uint8_t midi[128],
                        uint8_t held[MT_HELD], int *nheld, MtMsg out[4 * MT_HELD]) {
   const unsigned trigs = bits & 7;
   int n = 0, trig = -1, tone = -1;
   const int on = pitch != 0xff && trigs == 7;
   if (pitch == 0xff) { if (trigs) trig = (int)trigs; }
   else if (!trigs) { if (bits & MT_TRIG_NONE) tone = pitch; }
   else if (trigs != 7) { trig = (int)trigs; tone = pitch; }
   const int off = (bits & MT_TRIG_OFF) && *nheld;
   if ((bits & MT_TRIG_OFF) && !*nheld) trig = -2;
   if (on) {
      while (*nheld) out[n++] = (MtMsg){MT_MSG_OFF, held[--*nheld]};
      if (!(poly && midi[pitch])) { held[(*nheld)++] = (uint8_t)pitch; out[n++] = (MtMsg){MT_MSG_ON, (uint8_t)pitch}; }
      for (int i = 0; poly && i < MT_CHORD && chord[i] != 0xff; ++i)
         if (!midi[chord[i]]) { held[(*nheld)++] = chord[i]; out[n++] = (MtMsg){MT_MSG_ON, chord[i]}; }
   }
   if (off) while (*nheld) out[n++] = (MtMsg){MT_MSG_OFF, held[--*nheld]};
   if (tone >= 0) out[n++] = (MtMsg){MT_MSG_PITCH, (uint8_t)tone};
   if (trig == -2) out[n++] = (MtMsg){MT_MSG_RELEASE, 0};
   else if (trig >= 0) out[n++] = (MtMsg){MT_MSG_TRIGS, (uint8_t)trig};
   return n;
}

/* ---- slide -------------------------------------------------------------------------
 * A parameter locked on a step of the track's slide track moves to the value it is next locked to, a step each MIDI
 * clock: the lock routine 0x2313c4 sets it up, the clock routine 0x23901e steps it. What moves is the knob's target
 * (value >> 16), which the word then follows by the slew; the next locked step sets the word itself. */
typedef struct { int32_t inc, value, count; } MtSlide;   /* 0x2bc7f6 + 0x300 x track + 12 x parameter */
/* lock: the parameter's lock on each step of the pattern playing, -1 none; step: the step now, in the slide track;
 * clocks: MIDI clocks a step; amount, swing: the pattern's swing amount and the track's swing mask, since a swung step
 * is that much later. Nothing is set up when no other step locks the parameter. */
static void mt_slide_set(MtSlide *q, const int8_t lock[MT_STEPS], int step, int length, int clocks, int amount, uint64_t swing) {
   int next = step + 1 < length ? step + 1 : 0;
   for (int d = 1; d <= MT_STEPS; ++d, next = next + 1 < length ? next + 1 : 0) {
      if (lock[next] < 0) continue;
      if (next == step) return;
      int n = d * clocks;
      const int now = (int)(swing >> step & 1), then = (int)(swing >> next & 1);
      if (now != then) n += (now ? -1 : 1) * (amount * clocks / 50);
      q->inc = (int32_t)(((n < 0 ? n + 1 : n) >> 1) + (lock[next] - lock[step]) * 65536) / n;
      q->value = lock[step] * 65536;
      q->count = n;
      return;
   }
}
/* One MIDI clock of a slide. Returns the knob's new target, or -1 when it is not sliding. */
static int mt_slide_clock(MtSlide *q) {
   if (!q->count) return -1;
   --q->count;
   q->value += q->inc;
   return (int16_t)((uint32_t)q->value >> 16);
}

/* One queued lock, as the frame routine applies it (0x2483e6): straight into the
 * word the DSP gets and the knob's target, with no slew. word: value << 16. */
static void mt_host_lock(MtHost *h, int id, int32_t word) {
   const int page = id >> 3, k = id & 7;
   if (page < 4) {
      h->knob[id] = word;
      h->word[page ? (page - 1) * 8 + k : W_SYN + k] = word;
   } else h->raw[page - 4][k] = word >> 16;
}
/* After a frame's locks: each LFO with a locked parameter is evaluated again (0x248318). */
static void mt_host_locked_lfos(MtHost *h, const int32_t *mod, unsigned lfos) {
   mt_host_shadows(h, mod);
   for (int l = 0; l < 3; ++l)
      if (lfos >> l & 1) mt_lfo_evaluate(h, l, 0, 0);
}

/* ---- POLY's voice allocator (note on 0x2449ba, note off 0x2448e2) ---------------
 * Six (note, voice) slots, newest first: [0, count) sound, the rest are free, the
 * most recently freed first, each keeping the note it last played. */
typedef struct { int note[MT_VOICES], voice[MT_VOICES], count; } MtAlloc;

static void mt_alloc_reset(MtAlloc *a) {
   for (int i = 0; i < MT_VOICES; ++i) { a->note[i] = -1; a->voice[i] = i; }
   a->count = 0;
}
/* The voice for a new note. *stolen: the note it must release first, or -1. */
static int mt_alloc_on(MtAlloc *a, int note, int *stolen) {
   int slot = MT_VOICES - 1;
   *stolen = -1;
   if (a->count == MT_VOICES) *stolen = a->note[slot];
   else {
      for (int i = a->count; i < MT_VOICES; ++i)
         if (a->note[i] == note) { slot = i; break; }
      a->count++;
   }
   const int voice = a->voice[slot];
   memmove(a->note + 1, a->note, (size_t)slot * sizeof *a->note);
   memmove(a->voice + 1, a->voice, (size_t)slot * sizeof *a->voice);
   a->note[0] = note;
   a->voice[0] = voice;
   return voice;
}
/* Frees every slot sounding this note, oldest first; returns how many voices it wrote. */
static int mt_alloc_off(MtAlloc *a, int note, int *voices) {
   int n = 0;
   for (int i = a->count - 1; i >= 0; --i) {
      if (a->note[i] != note) continue;
      const int voice = a->voice[i];
      a->count--;
      memmove(a->note + i, a->note + i + 1, (size_t)(a->count - i) * sizeof *a->note);
      memmove(a->voice + i, a->voice + i + 1, (size_t)(a->count - i) * sizeof *a->voice);
      a->note[a->count] = note;
      a->voice[a->count] = voice;
      voices[n++] = voice;
   }
   return n;
}

#endif
