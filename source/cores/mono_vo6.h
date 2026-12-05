/* mono_vo6.h - the Monomachine's VO-6 machine, fixed-point port of OS 1.32B.
 *
 * A voiced source (a band-limited pulse and noise, mixed by VOIC) through four
 * formant resonators in series, and beside it one of twenty consonants: a
 * filtered noise through the same four formants in parallel, with three small
 * envelopes that move the formants and the levels. A trig starts the
 * consonant, then the vowel.
 *
 * Ported from the machine's routines (init P:$1464fc, trig $14653c, audio
 * $1469bf). The oscillator is the kernel's (mono_swave.h). Tables are built
 * from formulas: the resonators' cosines are the track filter's (mono_core.h);
 * their input gains are those of a two-pole resonator of 50, 75, 100 and 150
 * Hz bandwidth whose peak sits at the asked frequency, scaled to a noise gain
 * of 1 (one entry of 6272 is one LSB off); the level follower's logarithm is
 * floor(2^24 log2(512 / (257 + i))).
 *
 * The machine reads the track's AMP envelope level (as the last block left
 * it), so the caller passes it.
 * C99. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_VO6_H
#define MONO_VO6_H

#include "mono_core.h"
#include "mono_swave.h"

#define MV_FRAMES 16
#define MV_GAINS 1568
enum { MV_VOC1, MV_VOC2, MV_VSW, MV_VOIC, MV_CONS, MV_CLEN, MV_CVOL, MV_TUNE };

static int32_t mv_gain[4][MV_GAINS];   /* Y:$1001d1, $1007f1, $100e11, $101431 */
static int32_t mv_log[256];            /* X:$1445c6 */
static const int32_t mv_rad[4] = {0x7f1766, 0x7ea3b7, 0x7e3072, 0x7d4b22};       /* r^2 = exp(-2 pi B / 44100) */
static const int32_t mv_cosk[4] = {-0x7f8b49, -0x7f50ed, -0x7f1692, -0x7ea1dd};  /* -2 r^2 / (1 + r^2) */
static int mv_tables_ready;

static void mv_tables(void) {
   if (mv_tables_ready) return;
   mc_tables();
   ms_tables();
   static const double band[4] = {50, 75, 100, 150};
   const double pi = 3.14159265358979323846;
   for (int k = 0; k < 4; ++k) {
      const double r2 = exp(-2.0 * pi * band[k] / 44100.0), pole = 2.0 * r2 / (1.0 + r2);
      for (int i = 0; i < MV_GAINS; ++i) {
         const double w = 2.0 * pi * 440.0 * pow(2.0, 13.0 / 12.0 + (i + 128.0 * 13.0 / 12.0 - 1024.0) / 128.0) / 88200.0;
         const double c = 2.0 * pole * cos(w);
         mv_gain[k][i] = (int32_t)floor(sqrt((1.0 - r2) * ((1.0 + r2) * (1.0 + r2) - c * c) / (1.0 + r2)) * 8388608.0 + 0.5);
      }
   }
   mv_gain[2][1487] -= 1;   /* the firmware's table is one lower here */
   for (int i = 0; i < 256; ++i) mv_log[i] = (int32_t)floor(log2(512.0 / (257 + i)) * 16777216.0);
   mv_tables_ready = 1;
}

typedef struct {
   MonoSwave osc;                 /* the kernel oscillator's ring and slot */
   ms_acc phase;                  /* the time to the pulse's next edge */
   uint32_t noise[2];             /* the noise generator's two words */
   int32_t res[2][4][2];          /* resonators: [series, parallel][formant][y[-1], y[-2]] */
   int32_t ramp[2][4][2];         /* their gain and coefficient at the end of the last block */
   int32_t nf_x[2], nf_y[2];      /* the consonant's noise filter */
   int32_t of_x[2], of_y[2];      /* the output filter */
   int32_t c_state, c_level;      /* consonant envelope: 1 attack, 2 hold, 3 decay, 4 release, 5 over */
   int32_t c_atk, c_hold, c_dec_n, c_dec, c_rel;
   int32_t v_state, v_level;      /* vowel: 0/1 the last vowel fading, 2 waiting, 3 rising, 4 on */
   int32_t v_wait, v_atk, v_count;
   int32_t c_vol;                 /* the consonant's volume */
   int32_t g_last, e_last;        /* the vowel gain and consonant envelope at the end of the last block */
   int32_t t_state, t_level, t_count, flag;   /* the vowel's cut (V-SW), and the consonant's routine over */
   int32_t f[4], f_freq;          /* the formants and frequency held while the consonant sounds */
   int32_t cons;                  /* CONS as the trig took it */
   int32_t rr_state, rr_level, rr_count;   /* RR's tremolo */
   ms_acc lev_b, lev_a;           /* the level follower */
} MonoVo6;

/* The machine's init routine, from cleared memory. syn: the SYN words of the moment. */
static void mv_init(MonoVo6 *v, const int32_t syn[8]) {
   mv_tables();
   memset(v, 0, sizeof *v);
   v->osc.slot = 0x88 - 0x58;
   v->noise[0] = 0xa;
   v->noise[1] = 1;
   v->f_freq = 0x64;
   v->f[0] = ms_sat(ms_mpy(0x1300a8, syn[MV_VOC1]) + ms_w(0x3c0d29));
   v->f[1] = ms_sat(ms_w(0x49f427) + ms_mpy(0x19aa73, syn[MV_VOC2]));
   v->f[2] = 0x6277c6;
   v->f[3] = 0x679171;
}

/* A consonant's set-up at a trig (P:$146577-$1469bd): the three envelopes' steps and counts. */
typedef struct {
   int32_t atk;          /* the consonant envelope's rise a block */
   uint8_t hold_clen;    /* its hold: CLEN's count, else none */
   int32_t dec_n, dec, rel;
   int32_t wait;         /* blocks before the vowel rises */
   uint8_t wait_clen;    /* ... plus CLEN's count */
   int32_t v_atk;        /* the vowel's rise a block */
   uint8_t first;        /* the last vowel fades out first (vowel state 1) */
   uint8_t fade;         /* 1: its count from the AMP level, 2: none */
   uint8_t vsw;          /* 1: V-SW picks the third machine's state, 2: and its level */
   uint8_t count;        /* the third machine's count: 1 a constant, 2 CLEN's count + it */
   int32_t count_n;
   int32_t vol, vol_cvol;   /* the consonant's volume: vol + vol_cvol x CVOL */
} MvSetup;
static const MvSetup mv_setup[21] = {
   /* -  */ {0x76e3, 0, 0xdc, 0x4a4e, 0xbe3, 0, 0, 0xedc6, 0, 0, 0, 0, 0, 0, 0},
   /* B  */ {0x2e709e, 0, 0, 0x17384f, 0x76e3, 0, 0, 0x2526e, 1, 1, 2, 1, 0x7c, 0, 0},
   /* D  */ {0x2e709e, 0, 0x18, 0x420c4, 0xedc6, 2, 0, 0x2526e, 1, 1, 1, 1, 0, 0x147ae, 0x8f5c3},
   /* F  */ {0xedc6, 1, 0x37, 0x12937, 0x76e3, 0xc0, 1, 0xedc6, 1, 1, 1, 1, 0, 0xccccd, 0x733333},
   /* G  */ {0x2e709e, 0, 0x18, 0x420c4, 0xedc6, 0x1b, 0, 0x2526e, 1, 1, 1, 1, 0, 0x66666, 0x266666},
   /* H  */ {0xedc6, 1, 0x37, 0, 0x2e709e, 0x8f, 1, 0x18c4a, 1, 0, 1, 1, 0, 0x147ae, 0xa3d71},
   /* J  */ {0xedc6, 1, 0xd, 0, 0x76e3, 0x89, 0, 0x2526e, 0, 0, 1, 2, 0x113, 0, 0},
   /* K  */ {0x2e709e, 0, 0x37, 0, 0xedc6, 0x39, 0, 0xedc6, 1, 1, 1, 1, 0, 0x147ae, 0x400000},
   /* L  */ {0xedc6, 1, 0x89, 0, 0x153ad, 0x89, 0, 0x2526e, 0, 0, 1, 2, 0xea, 0, 0},
   /* M  */ {0xedc6, 1, 0x89, 0, 0x153ad, 0x89, 0, 0x2526e, 0, 0, 1, 2, 0xea, 0, 0},
   /* N  */ {0xedc6, 1, 0x89, 0, 0x153ad, 0x89, 0, 0x2526e, 0, 0, 1, 2, 0xea, 0, 0},
   /* P  */ {0x949b9, 0, 0xd, 0x3b717, 0x4755, 0x1b, 0, 0x2526e, 1, 1, 1, 1, 0, 0x66666, 0x266666},
   /* R  */ {0xedc6, 1, 0xd, 0, 0x76e3, 0x52, 0, 0x18c4a, 0, 0, 1, 2, 0xc0, 0, 0},
   /* RR */ {0x2526e, 1, 0x89, 0, 0x153ad, 0x37, 0, 0x2526e, 0, 0, 1, 2, 0xb3, 0, 0},
   /* S  */ {0xedc6, 1, 0x37, 0x12937, 0x76e3, 0xc0, 1, 0xedc6, 1, 1, 1, 1, 0, 0xa3d7, 0x66666},
   /* SJ */ {0x18c4a, 1, 0x6e, 0, 0xedc6, 0xc0, 1, 0x2526e, 1, 2, 1, 1, 0, 0x147ae, 0xae148},
   /* T  */ {0x2e709e, 0, 0x52, 0x13d08, 0x2f8e, 0x55, 0, 0xa9d6, 1, 1, 1, 1, 0, 0x147ae, 0x333333},
   /* TJ */ {0xedc6, 1, 0x37, 0x12937, 0x76e3, 0xc0, 1, 0xedc6, 1, 1, 1, 1, 0, 0xccccd, 0x666666},
   /* TH */ {0x2e709e, 1, 0x18, 0x10831, 0x5f1c, 0x39, 1, 0x17f81, 1, 1, 1, 1, 0, 0x147ae, 0xae148},
   /* V  */ {0xedc6, 1, 0x37, 0, 0xedc6, 0x37, 0, 0x18c4a, 0, 0, 1, 2, 0x7c, 0x19999a, 0},
   /* Z  */ {0xedc6, 1, 0x37, 0x12937, 0x76e3, 0xc0, 1, 0xedc6, 1, 1, 1, 1, 0, 0xa3d7, 0x66666},
};
static int mv_index(int32_t cons) { return ms_hi(ms_mpy(0x15, cons)); }

/* The trig routine (P:$14653c). amp: the track's AMP envelope level. */
static void mv_trig(MonoVo6 *v, const int32_t syn[8], int32_t amp) {
   const ms_acc d = ms_shl(v->lev_b, 1);
   v->lev_b = ms_long(ms_sat(d), ms_lo(d));
   v->c_state = 1; v->c_level = 0;
   v->v_state = 2; v->v_count = 0;
   v->t_state = 3; v->t_level = 0x7ffff8;
   v->flag = 1;
   v->rr_state = 1; v->rr_level = 0; v->rr_count = 0xf;
   v->cons = syn[MV_CONS];
   int32_t q = ms_sat(ms_mpy(syn[MV_CLEN], syn[MV_CLEN]));
   q = ms_sat(ms_mpy(q, q));
   const ms_acc len = ms_mpy(0x562, q);       /* CLEN^4, in blocks */
   const int32_t clen = ms_sat(len);
   const MvSetup *s = &mv_setup[mv_index(v->cons)];
   v->c_atk = s->atk;
   v->c_hold = s->hold_clen ? clen : 0;
   v->c_dec_n = s->dec_n; v->c_dec = s->dec; v->c_rel = s->rel;
   v->v_wait = s->wait_clen ? ms_sat(len + ms_w(s->wait)) : s->wait;
   v->v_atk = s->v_atk;
   if (s->first) v->v_state = 1;
   if (s->fade == 1) v->v_count = ms_sat(ms_mpy(amp, 0x89));
   if (s->vsw) {
      const int on = ((syn[MV_VSW] + 0x8000) >> 16 & 0xff) >= 0x40;   /* lsr on the high word alone */
      v->t_state = on ? 3 : 1;
      if (s->vsw == 2) v->t_level = on ? 0x7ffff8 : 0x770a3d;
   }
   if (s->count == 1) v->t_count = s->count_n;
   else if (s->count == 2) v->t_count = ms_sat(ms_w(clen) + ms_w(s->count_n));
   v->c_vol = ms_sat(ms_w(s->vol) + ms_mpy(s->vol_cvol, syn[MV_CVOL]));
}

/* A biquad over 16 samples (P:$1471ac): y = 2 (c0 x + c1 x[-1] + c2 x[-2] - c3 y[-1] - c4 y[-2]). */
static void mv_biquad(const int32_t c[5], int32_t xs[2], int32_t ys[2], const int32_t *in, int32_t *out) {
   int32_t x1 = xs[0], x2 = xs[1], y1 = ys[0], y2 = ys[1];
   for (int n = 0; n < MV_FRAMES; ++n) {
      const int32_t x = in[n];
      const ms_acc a = ms_shl(ms_mpy(x, c[0]) + ms_mpy(x1, c[1]) + ms_mpy(x2, c[2]) - ms_mpy(c[3], y1) - ms_mpy(c[4], y2), 1);
      x2 = x1; x1 = x;
      y2 = y1; y1 = ms_sat(a);
      out[n] = y1;
   }
   xs[0] = x1; xs[1] = x2; ys[0] = y1; ys[1] = y2;
}

/* One formant resonator over 16 samples (P:$1471f5, $147204): its coefficient and gain ramp from the last block's. sum: the
 * output is added to what out holds (the consonant's four in parallel). */
static void mv_formant(MonoVo6 *v, int chain, int k, int32_t freq, const int32_t *in, int32_t *out, int sum) {
   const int32_t f = freq < 0 ? 0 : freq;   /* the routines keep it at or above 0; below, the unit reads in front of its tables */
   const ms_acc coef = ms_mpy(mc_cos[ms_hi(ms_mpy(f, 0x614)) + 139], mv_cosk[k]);
   const int32_t gain = mv_gain[k][ms_hi(ms_mpy(f, 0x620))];
   int32_t *last = v->ramp[chain][k];
   const int32_t dg = ms_sat(ms_w(gain) - ms_w(last[0])), dc = ms_sat(coef - ms_w(last[1]));
   ms_acc ga = ms_w(last[0]), ca = ms_w(last[1]);
   last[0] = gain;
   last[1] = ms_sat(coef);
   int32_t y1 = v->res[chain][k][0], y2 = v->res[chain][k][1];
   for (int n = 0; n < MV_FRAMES; ++n) {
      const int32_t g = ms_sat(ga), c = ms_sat(ca);
      ga += ms_mpy(dg, 0x080000);
      ca += ms_mpy(0x080000, dc);
      const ms_acc a = ms_mpy(g, in[n]) - 2 * ms_mpy(c, y1) - ms_mpy(y2, mv_rad[k]);
      y2 = y1;
      y1 = ms_sat(a);
      out[n] = sum ? ms_sat(ms_w(out[n]) + a) : y1;
   }
   v->res[chain][k][0] = y1;
   v->res[chain][k][1] = y2;
}

/* One block. syn: the SYN words; freq: the kernel's frequency word; amp: the
 * track's AMP envelope level; trig: bit 7 of the trig word. out: mono. */
static void mv_block(MonoVo6 *v, const int32_t syn[8], ms_acc freq, int32_t amp, int trig, int32_t out[MV_FRAMES]) {
   if (trig) mv_trig(v, syn, amp);
   const int32_t fq = ms_sat(freq);
   int32_t o[8] = {0}, F[4];
   F[0] = ms_sat(ms_mpy(0x1300a8, syn[MV_VOC1]) + ms_w(0x3c0d29));
   F[1] = ms_sat(ms_w(0x49f427) + ms_mpy(0x19aa73, syn[MV_VOC2]));
   F[2] = 0x6277c6;
   F[3] = 0x679171;
   if (ms_w(F[2]) - ms_w(F[1]) < ms_w(0x1a52f)) F[2] = ms_sat(ms_w(F[1]) + ms_w(0x1a52f));
   int32_t pitch = fq;
   if (v->v_state <= 1) { memcpy(F, v->f, sizeof F); pitch = v->f_freq; }   /* held while the consonant sounds */
   else { memcpy(v->f, F, sizeof F); v->f_freq = fq; }

   /* the pulse: the kernel's oscillator, one impulse a period */
   {
      const ms_acc a = ms_w(pitch);
      const int t = ms_clb(a);
      const int32_t quot = ms_div(ms_w(0x2b1100), ms_sat(ms_normf(a, t)));
      const ms_acc period = ms_raw(ms_normf(ms_w(quot), t + 0x1d)), step[2] = {period, period};
      static const int32_t height[2] = {0x0ccccd, 0x0ccccd};
      int pos = 0;
      MsEdges e;
      v->phase = ms_edges(v->phase, step, &pos, &e);
      ms_next_slot(&v->osc);
      pos = 0;
      ms_impulses(&v->osc, &e, height, &pos);
   }
   /* the noise: each word the sum of the two before, the pair taken the other way round at each block */
   int32_t src[MV_FRAMES], nz[MV_FRAMES], con[MV_FRAMES];
   {
      uint32_t b = v->noise[0], x1 = v->noise[1];
      for (int i = 0; i < 8; ++i) {
         b = (b + x1) & 0xffffff;
         const uint32_t a = (x1 + b) & 0xffffff;
         nz[2 * i] = (int32_t)(b << 8) >> 8;
         nz[2 * i + 1] = (int32_t)(a << 8) >> 8;
         x1 = a;
      }
      v->noise[0] = x1;
      v->noise[1] = b;
   }
   {
      const int32_t wn = syn[MV_VOIC] >> 9, wp = (syn[MV_VOIC] - 0x800000) >> 1;
      for (int n = 0; n < MV_FRAMES; ++n) {
         src[n] = ms_sat(ms_mpy(nz[n], wn) + ms_mpy(wp, v->osc.ring[v->osc.slot + n]));
         nz[n] = ms_sat(ms_mpy(0x100000, nz[n]));
      }
   }

   /* the envelopes (P:$146a79): a state that ends runs the next one in the same block */
   int skip = 0;   /* the last vowel still fading: the other two wait */
   if (v->v_state < 2) {
      const ms_acc a = ms_mpy(amp, v->v_level);
      if (a > ms_w(0x147ae)) { v->v_level = ms_sat(a - ms_w(0xedc6)); skip = 1; }
      else {
         v->v_level = 0;
         if (v->v_count > 0) { --v->v_count; skip = 1; }
         else v->v_state = 2;
      }
   }
   if (!skip) {
      if (v->v_state == 2) {
         if (v->v_wait > 0) --v->v_wait;
         else v->v_state = 3;
      }
      if (v->v_state > 2) {
         if (v->v_level > 0x7eb852) { v->v_level = 0x7fffac; v->v_state = 4; }
         else v->v_level = ms_sat(ms_w(v->v_level) + ms_w(v->v_atk));
      }
      /* the consonant's envelope */
      int go = 1;
      if (v->c_state < 2) {
         if (v->c_level > 0x7eb852) v->c_state = 2;
         else { v->c_level = ms_sat(ms_w(v->c_level) + ms_w(v->c_atk)); go = 0; }
      }
      if (go && v->c_state == 2) {
         if (v->c_hold > 0) { --v->c_hold; go = 0; }
         else v->c_state = 3;
      }
      if (go && v->c_state == 3) {
         if (v->c_dec_n > 0) { --v->c_dec_n; v->c_level = ms_sat(ms_w(v->c_level) - ms_w(v->c_dec)); go = 0; }
         else v->c_state = 4;
      }
      if (go && v->c_state > 3) {
         if (v->c_level >= 0x147ae) v->c_level = ms_sat(ms_w(v->c_level) - ms_w(v->c_rel));
         else { v->c_level = 0; v->c_state = 5; }
      }
      /* the third: after its count the vowel's cut falls */
      go = v->t_state == 2;
      if (v->t_state < 2) {
         if (v->t_count > 0) --v->t_count;
         else { ++v->t_state; go = 1; }
      }
      if (go) {
         if (v->t_level >= 0x147ae) v->t_level = ms_sat(ms_w(v->t_level) - ms_w(0x2526e));
         else { ++v->t_state; v->t_level = 0; }
      }
   }

   /* the consonant's routine (P:$146b3d-$146f8f): the formants' offsets, and its noise into con */
   const int32_t E = v->c_level, V = v->v_level;
   const int idx = v->v_state == 1 || v->flag > 1 ? 0 : mv_index(v->cons);
   int32_t c[5] = {0}, mix = 0;
   int filter = 0;   /* 1: the noise through c into con; 2: the source through c, then mixed back by E */
#define MV_TO(target, k) ms_sat(ms_mpy(ms_sat(ms_w(target) - ms_w(F[k])), E))
#define MV_BQ(c0, c1, c2, c3, c4) (c[0] = (c0), c[1] = (c1), c[2] = (c2), c[3] = (c3), c[4] = (c4), filter = 1)
#define MV_NEG(x) ((int32_t)(x) - 0x1000000)   /* a coefficient with its top bit set */
#define MV_FLAG() do { if (v->v_state > 3) v->flag = 2; } while (0)
   switch (idx) {
   case 1: {   /* B */
      const int32_t w = ms_sat(ms_w(0x7ffff8) - ms_w(V));
      o[0] = ms_sat(-ms_mpy(ms_sat(ms_mpy(0xccccd, F[0])), w));
      o[1] = ms_sat(-ms_mpy(ms_sat(ms_mpy(0xccccd, F[1])), w));
      MV_FLAG();
      break;
   }
   case 2: case 14: case 17: {   /* D, S, TJ */
      const ms_acc a = ms_mpy(ms_sat(ms_w(idx == 2 ? 0x6af0dd : idx == 14 ? 0x6d68a3 : 0x66d3e8) - ms_w(F[1])), E);
      o[5] = ms_sat(a);
      o[1] = ms_sat(ms_mpy(ms_sat(a), idx == 17 ? 0x7eb852 : 0x400000));
      if (idx == 2) MV_BQ(0xb57fc, 0x16aff7, 0xb57fc, MV_NEG(0xdf712c), 0xdeec2);
      else if (idx == 14) MV_BQ(0x26729d, MV_NEG(0xb31ac6), 0x26729d, MV_NEG(0xbdbfc1), 0x178a36);
      else MV_BQ(0x56916, MV_NEG(0xf52dd4), 0x56916, 0x41abc5, 0x17501d);
      break;
   }
   case 3:   /* F */
      o[0] = o[4] = MV_TO(0x423899, 0);
      o[1] = o[5] = MV_TO(0x5747bc, 1);
      MV_BQ(0x44345, 0, MV_NEG(0xfbbcbb), 0x108b19, 0x377976);
      break;
   case 4:   /* G */
      o[2] = ms_sat(ms_mpy(ms_sat(ms_w(0x7ffff8) - ms_w(V)), 0x511c4c));
      MV_FLAG();
      MV_BQ(0xf879, 0x1f0f3, 0xf879, MV_NEG(0x98261c), 0x2bbbca);
      break;
   case 5:   /* H */
      o[0] = o[1] = o[2] = o[3] = ms_sat(ms_mpy(0x41cf5, ms_sat(ms_w(0x7ffff8) - ms_w(V))));
      o[4] = o[5] = o[6] = o[7] = ms_sat(ms_mpy(0x41cf5, E));
      MV_FLAG();
      MV_BQ(0x30e9a, 0x61d34, 0x30e9a, MV_NEG(0xad3392), 0x1f06d6);
      break;
   case 6:   /* J */
      o[0] = MV_TO(0x40543d, 0); o[1] = MV_TO(0x607e5b, 1); o[2] = MV_TO(0x652eba, 2);
      break;
   case 7:   /* K */
      o[2] = ms_sat(ms_mpy(ms_sat(ms_w(0x7ffff8) - ms_w(V)), 0x41cf5));
      o[6] = ms_sat(ms_mpy(ms_sat(ms_w(0x7ffff8) - ms_w(E)), 0x41cf5));
      MV_BQ(0x6a9d, 0xd53a, 0x6a9d, MV_NEG(0x8f6951), 0x324122);
      MV_FLAG();
      break;
   case 8: case 10:   /* L, N */
      o[0] = MV_TO(0x3c0d29, 0); o[1] = MV_TO(0x5c2239, 1);
      if (idx == 8) { MV_BQ(0x3dcc43, MV_NEG(0x896360), 0x3dcc43, MV_NEG(0x896360), 0x3b9885); mix = ms_sat(ms_w(E) - ms_w(0x800000)); }
      else { MV_BQ(0x37f898, MV_NEG(0x91f8f7), 0x37f898, MV_NEG(0x91f8f7), 0x2ff130); mix = ms_sat(ms_w(E) - ms_w(0x7ffff8)); }
      filter = 2;
      break;
   case 9:   /* M */
      o[0] = ms_sat(-ms_mpy(0x1b2583, E));
      MV_BQ(0x3bbcbb, MV_NEG(0x89bc72), 0x3bbcbb, MV_NEG(0x89bc72), 0x377976);
      mix = ms_sat(ms_w(E) - ms_w(0x7ffff8));
      filter = 2;
      break;
   case 11: {   /* P */
      const int32_t w = ms_sat(ms_w(0x7ffff8) - ms_w(V));
      o[4] = ms_sat(-ms_mpy(ms_sat(ms_mpy(0x266666, F[0])), w));
      o[0] = ms_sat(ms_mpy(o[4], 0x400000));
      o[5] = ms_sat(-ms_mpy(ms_sat(ms_mpy(0x266666, F[1])), w));
      o[1] = ms_sat(ms_mpy(o[5], 0x400000));
      if (v->c_state > 4) v->flag = 2;
      MV_BQ(0x4b6f, 0x96dd, 0x4b6f, MV_NEG(0x8cdb9b), 0x345220);
      break;
   }
   case 12:   /* R */
      o[0] = ms_sat(-ms_mpy(0x3c0d29, E));
      o[2] = MV_TO(0x5aa728, 2);
      break;
   case 13: {   /* RR: a tremolo on the first formant and the source */
      int go = 1;
      if (v->rr_state < 2) {
         if (v->rr_level >= 0x7eb852) { v->rr_level = 0x7fffac; v->rr_state = 2; }
         else { v->rr_level = ms_sat(ms_w(v->rr_level) + ms_w(0x28f5c)); go = 0; }
      }
      if (go && v->rr_state == 2) {
         if (v->rr_count > 0) { --v->rr_count; go = 0; }
         else { v->rr_count = 0xf; v->rr_state = 3; }
      }
      if (go && v->rr_state == 3) {
         if (v->rr_level > 0x28f5c) { v->rr_level = ms_sat(ms_w(v->rr_level) - ms_w(0x28f5c)); go = 0; }
         else { v->rr_level = 0; v->rr_state = 4; }
      }
      if (go && v->rr_state > 3) {
         if (v->rr_count > 0) --v->rr_count;
         else { v->rr_count = 0xf; v->rr_state = 1; }
      }
      o[0] = ms_sat(-ms_mpy(0x3c0d29, ms_sat(ms_mpy(v->rr_level, E))));
      o[2] = MV_TO(0x5aa728, 2);
      const int32_t w = ms_sat(ms_w(0x7fffac) - ms_mpy(0x59999a, E));
      for (int n = 0; n < MV_FRAMES; ++n) src[n] = ms_sat(ms_mpy(src[n], w));
      if (v->c_state == 5) v->flag = 2;
      break;
   }
   case 15: case 18:   /* SJ, TH */
      o[0] = o[4] = MV_TO(0x40543d, 0);
      o[1] = o[5] = MV_TO(0x607e5b, 1);
      o[6] = MV_TO(0x652eba, 2);
      MV_BQ(0x1da8c4, 0, MV_NEG(0xe2573c), MV_NEG(0xdabcb2), 0x4ae79);
      break;
   case 16:   /* T */
      o[1] = o[5] = MV_TO(0x6262b7, 1);
      MV_BQ(0x4774a, 0x8ee95, 0x4774a, MV_NEG(0xb7e897), 0x19f492);
      break;
   case 19:   /* V */
      o[0] = MV_TO(0x423899, 0); o[1] = MV_TO(0x5747bc, 1);
      MV_BQ(0x24ab6, MV_NEG(0xfb6a94), 0x24ab6, 0x597817, 0x22a2f0);
      break;
   case 20:   /* Z: the source with half the noise through the filter, mixed back */
      o[0] = MV_TO(0x40543d, 0); o[1] = MV_TO(0x607e5b, 1);
      for (int n = 0; n < MV_FRAMES; ++n) nz[n] = ms_sat(ms_w(src[n]) + (ms_w(nz[n]) >> 1));
      MV_BQ(0x3cdb1f, MV_NEG(0x8649c2), 0x3cdb1f, MV_NEG(0x867152), 0x39ddcf);
      mix = ms_sat(ms_w(E) - ms_w(0x7ffff8));
      filter = 3;
      break;
   default: break;
   }
#undef MV_TO
#undef MV_BQ
#undef MV_NEG
#undef MV_FLAG
   if (filter == 0) memcpy(con, nz, sizeof con);
   else mv_biquad(c, v->nf_x, v->nf_y, filter == 2 ? src : nz, con);
   if (filter >= 2)
      for (int n = 0; n < MV_FRAMES; ++n) src[n] = ms_sat(ms_mpy(con[n], E) + ms_mpy(src[n], mix));

   /* the formants: four in series for the voice, the same four in parallel for the consonant */
   int32_t a[MV_FRAMES], b[MV_FRAMES] = {0};
   mv_formant(v, 0, 0, ms_sat(ms_w(o[0]) + ms_w(F[0])), src, a, 0);
   mv_formant(v, 0, 1, ms_sat(ms_w(o[1]) + ms_w(F[1])), a, src, 0);
   mv_formant(v, 0, 2, ms_sat(ms_w(o[2]) + ms_w(F[2])), src, a, 0);
   mv_formant(v, 0, 3, ms_sat(ms_w(o[3]) + ms_w(F[3])), a, src, 0);
   for (int k = 0; k < 4; ++k) mv_formant(v, 1, k, ms_sat(ms_w(o[4 + k]) + ms_w(F[k])), con, b, 1);

   /* the voice's level, followed through two poles at a rate by the pitch, and the gain that evens it out */
   ms_acc level;
   {
      const int32_t rate = ms_sat(ms_w(fq) + ms_w(0x20c5));
      ms_acc lb = v->lev_b, la = v->lev_a;
      for (int n = 0; n < MV_FRAMES; ++n) {
         const int32_t bl = ms_sat(lb), al = ms_sat(la);
         lb += ms_mpy(src[n], src[n]) - ms_mpy(bl, rate);
         la += ms_mpy(bl, rate) - ms_mpy(al, rate);
      }
      v->lev_b = ms_long(ms_sat(lb), ms_lo(lb));
      v->lev_a = ms_long(ms_sat(la), ms_lo(la));
      level = la;
   }
   int32_t even;
   {
      ms_acc l = level | ((ms_acc)1 << 24);
      const int n = ms_clb(l);
      l = ms_normf(l, n);
      const int r1 = ms_hi(ms_mpy(0x200, ms_hi(l)));
      ms_acc lg = ms_shl(ms_long(-n, (uint32_t)mv_log[(r1 - 0x100) & 0xff]), 17);
      ms_acc x = ms_w(0x600000) - lg;
      if (x < 0) x = 0;
      x = ms_rnd(x >> 7);
      const int shift = ms_hi(x >> 11) & 0x3f, frac = ms_hi(x) & 0x7ff;
      even = ms_sat(ms_shl(ms_w(ms_exp[0x7ff - frac]) >> shift, 12));
   }
   const int32_t held = v->v_state == 1 ? 0x7ffff8 : ms_sat(ms_shl(ms_w(amp), 8));
   v->v_level = ms_sat(ms_mpy(v->t_level, ms_sat(ms_mpy(v->v_level, held))));
   {
      const ms_acc gain = ms_mpy(even, v->v_level);
      const int32_t g1 = ms_sat(gain), dg = ms_sat(gain - ms_w(v->g_last)), de = ms_sat(ms_w(v->c_level) - ms_w(v->e_last));
      ms_acc ga = ms_w(v->g_last), ea = ms_w(v->e_last);
      v->g_last = g1;
      v->e_last = v->c_level;
      for (int n = 0; n < MV_FRAMES; ++n) {
         const int32_t g = ms_sat(ga), e = ms_sat(ea);
         ga += ms_mpy(dg, 0x080000);
         ea += ms_mpy(0x080000, de);
         a[n] = ms_sat(ms_shl(ms_mpy(g, src[n]), 12) + ms_mpy(e, ms_sat(ms_mpy(b[n], v->c_vol))));
      }
   }
   static const int32_t shape[5] = {0x3fffd6, 0x941206 - 0x1000000, 0x2e6f69, 0x8b8d50 - 0x1000000, 0x372839};
   mv_biquad(shape, v->of_x, v->of_y, a, out);
}

#endif
