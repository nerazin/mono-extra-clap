/* mono_sid.h - the Monomachine's SID 6581 machine (machine 3), a fixed-point port of its DSP56300 code in OS 1.32B:
 * init P:$14636f, trig $14637a, audio $146382-$1464fb.
 *
 * It runs twelve times oversampled. Two 24-bit phase counters, the oscillator's and the modulator's, give 192 phases a
 * block; the modulator can reset the oscillator (sync) or multiply it (ring). The wave is made from the phase: a
 * triangle, a saw, a pulse of a width that PWAD moves, the chip's combined waveform from a table (sid_mix), or noise
 * from two shift registers sampled at the oscillator's turn. A decimating filter of five poles brings the 192 to 16.
 * SYN words: PW, PWAD, PWRS, WAVE, MOD, MSRC, MFRQ, TUNE.
 * The state is kept as the machine's own Y memory, by its offset from r6, so that it can be compared word for word.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_SID_H
#define MONO_SID_H
#include "mono_sid_mix.h"

typedef struct {
   int32_t y[0x28];
   int32_t y6d[3], yad[3];   /* Y:$6d..$6f and Y:$ad..$af of its 192 samples: the track's AMP reads them as the low words of what it takes */
} MonoSid;   /* Y:(r6+$16..$24): $16 the step, $17/$18 the phases, $19 PWAD's sum, $1a/$24 the noise, $1b-$1f the filter, $22/$23 the noise's sampler */

/* LSR and AND work on the accumulator's middle word alone. */
static inline ms_acc dp_lsr(ms_acc a, int n) {
   const uint32_t a1 = (uint32_t)(a >> 24) & 0xffffff;
   return (a & ~((ms_acc)0xffffff << 24)) | ((ms_acc)(a1 >> n) << 24);
}
static inline ms_acc dp_uu(uint32_t x, uint32_t y) { return (ms_acc)((uint64_t)(x & 0xffffff) * (y & 0xffffff) * 2); }   /* mpyuu */

/* The decimating filter the oversampled machines share (SID P:$1463fb, WAVE P:$147476): per output, 2 + per inputs
 * through five poles, c the ten coefficients it writes at Y:$f0, S the five state words, shift the output's gain. */
static void dp_decimate(int32_t *S, const int32_t *c, const int32_t *in, int per, int shift, int32_t *out) {
   const int32_t x1 = 0x6186;
   for (int n = 0; n < 16; ++n) {
      int32_t x0, y1;
      ms_acc a, b;
      a = -ms_mpy(c[0], S[0]); x0 = S[1];
      a -= ms_mpy(c[2], x0); S[0] = x0; y1 = *in++;
      a = ms_shl(a, 1);
      a = ms_rnd(a + ms_mpy(y1, x1)); x0 = S[2];
      for (int k = 0; k < per; ++k) {
         b = -ms_mpy(c[4], x0); x0 = S[3];
         b -= ms_mpy(c[6], x0); S[2] = x0;
         S[1] = ms_sat(a); b = ms_shl(b, 1);
         b = ms_rnd(b + ms_mpy(y1, x1)); x0 = S[4];
         S[3] = ms_sat(b); b = -ms_mpy(c[8], x0);
         b = ms_shl(b, 1);
         b = ms_rnd(b + ms_mpy(y1, x1)); x0 = S[0];
         a = -ms_mpy(c[0], x0); x0 = S[1];
         a -= ms_mpy(c[2], x0); S[0] = x0; y1 = *in++;
         S[4] = ms_sat(b); a = ms_shl(a, 1);
         a = ms_rnd(a + ms_mpy(y1, x1)); x0 = S[2];
      }
      b = -ms_mpy(c[4], x0); x0 = S[3];
      b -= ms_mpy(c[6], x0); S[2] = x0;
      S[1] = ms_sat(a); b = ms_shl(b, 1);
      b = ms_rnd(b + ms_mpy(y1, x1)); x0 = S[4];
      S[3] = ms_sat(b); b = -ms_mpy(c[8], x0);
      b = ms_shl(b, 1);
      b = ms_rnd(b + ms_mpy(y1, x1)); x0 = S[0];
      S[4] = ms_sat(b); a = -ms_mpy(c[0], x0);
      b = ms_mpy(c[1], x0); x0 = S[1];
      a -= ms_mpy(c[2], x0); S[0] = x0;
      y1 = *in++; a = ms_shl(a, 1);
      a = ms_rnd(a + ms_mpy(y1, x1));
      b += ms_mpy(c[3], x0); x0 = S[2];
      S[1] = ms_sat(a); a = -ms_mpy(c[4], x0);
      b += ms_mpy(c[5], x0); x0 = S[3];
      a -= ms_mpy(c[6], x0); S[2] = x0;
      a = ms_shl(a, 1);
      a = ms_rnd(a + ms_mpy(y1, x1));
      b += ms_mpy(c[7], x0); x0 = S[4];
      S[3] = ms_sat(a); a = -ms_mpy(c[8], x0);
      a = ms_shl(a, 1);
      a = ms_rnd(a + ms_mpy(y1, x1));
      b += ms_mpy(c[9], x0);
      b = ms_shl(b, shift);
      S[4] = ms_sat(a);
      out[n] = ms_sat(b);
   }
}
/* The kernel's exp table at a pitch index (P:$1463af and the same in WAVE and BBOX): 2^(index / 2048) as a 24-bit word. */
static inline int32_t dp_exp(ms_acc index) {
   const int32_t e = ms_sat(index >> 11);
   ms_acc a = index < 0 ? 0 : ms_w(ms_exp[ms_hi(index) & 0x7ff]) >> 10;   /* below 0 the address register saturates and reads outside the table */
   return ms_sat(ms_shl(a, e & 0x3f));
}
static inline ms_acc dp_index_freq(ms_acc index) { return ms_mpy(0x20b40, dp_exp(index)); }
/* n DIV steps from a clear carry: the accumulator they leave, the quotient's bits in its low word */
static ms_acc dp_div(ms_acc a, int32_t s, int n) {
   uint64_t d = (uint64_t)a & 0xffffffffffffffULL;
   const uint64_t sv = (uint64_t)ms_w(s);
   unsigned carry = 0;
   for (int i = 0; i < n; ++i) {
      const int add = (int)((d >> 55) & 1) != ((s >> 23) & 1);
      d = ((d << 1) | carry) & 0xffffffffffffffULL;
      d = ((add ? d + sv : d - sv) & 0xffffffff000000ULL) | (d & 0xffffff);
      carry = !((d >> 55) & 1);
   }
   return ms_s56((ms_acc)d);
}
static inline ms_acc dp_lsl(ms_acc a, int n) {   /* LSL by a count: the middle word alone */
   const uint32_t a1 = (uint32_t)(a >> 24) & 0xffffff;
   return (a & ~((ms_acc)0xffffff << 24)) | ((ms_acc)((a1 << n) & 0xffffff) << 24);
}
static inline ms_acc dp_ulong(int32_t hi, int32_t lo) { return (ms_acc)((uint64_t)((uint32_t)hi & 0xffffff) << 24 | ((uint32_t)lo & 0xffffff)); }   /* a1:a0 loaded after CLR */
static inline int32_t dp_sx(uint32_t v) { return (int32_t)(v << 8) >> 8; }

static void sid_init(MonoSid *s) {
   s->y[0x19] = s->y[0x1b] = s->y[0x1c] = s->y[0x1d] = s->y[0x1e] = s->y[0x1f] = 0;
   s->y[0x1a] = 0x19b5;
}
static void sid_trig(MonoSid *s, const int32_t *syn) { if (syn[2] >= 0x400000) s->y[0x19] = 0; }   /* PWRS: the pulse width's sweep begins anew */

/* freq: the kernel's frequency word (register a); nx, ny: the neighbour's pitch index X:(r6-1) and word 39 Y:(r6-1). */
static void sid_block(MonoSid *s, const int32_t *syn, ms_acc freq, int32_t nx, int32_t ny, int32_t *out) {
   static const int32_t coef[10] = {0x3ef3c2, (int32_t)0xfffe01eb, (int32_t)0xff82f338, 0x1d9bc, 0x3cd5c5, 0x650d5, (int32_t)0xff8400a4, (int32_t)0xfff9af2b, (int32_t)0xffc22e5f, 0x4866c};
   int32_t X[192], Y[192];
   ms_acc a = freq >> 15, b;
   a += dp_uu(ms_lo(a), 0xfd9fb3);
   a = dp_lsr(a, 5);
   int32_t x0 = ms_sat(a), y0;
   a = ms_shl(a, 4);
   if (syn[3] < 0x666666) a = ms_w(x0);   /* NOIS alone runs sixteen times as fast */
   s->y[0x16] = x0 = ms_sat(a);
   if (syn[5] >= 0x400000) a = ms_w(nx ? nx : ny);   /* MSRC: the neighbour's pitch, or MFRQ */
   else a = ms_mpy(0x2000, syn[6]) + ms_w(0x800);
   a = dp_index_freq(a) >> 18;
   a = dp_lsr(dp_uu(ms_lo(a), 0xfd9fb3), 2);
   y0 = ms_sat(a);
   a = (ms_acc)(uint32_t)(s->y[0x17] & 0xffffff) << 24;
   b = (ms_acc)(uint32_t)(s->y[0x18] & 0xffffff) << 24;
   if (syn[4] >= 0x400000) {   /* sync: the counter that takes the oscillator's step resets the other when it turns */
      b += ms_w(x0); a += ms_w(y0);
      if (b >> 48 & 1) { b &= ~((ms_acc)1 << 48); a = 0; }
      for (int i = 0; i < 191; ++i) {
         Y[i] = ms_hi(b); b += ms_w(x0);
         X[i] = ms_hi(a); a += ms_w(y0);
         if (b >> 48 & 1) { b &= ~((ms_acc)1 << 48); a = 0; }
      }
      Y[191] = ms_hi(b); X[191] = ms_hi(a);
   } else for (int i = 0; i < 192; ++i) { Y[i] = ms_hi(b); b += ms_w(y0); X[i] = ms_hi(a); a += ms_w(x0); }
   s->y[0x18] = ms_hi(b);
   s->y[0x17] = ms_hi(a);
   if (syn[4] >> 21 & 1) {   /* ring: the two phases multiplied, a sample apart as the code's moves leave them */
      int32_t mx = X[0], my = Y[0];
      int r0 = 1, r4 = 0;
      b = ms_rnd(ms_mpy(my, mx)); mx = X[r0++]; my = Y[r4];
      if (b < 0) b = -b;
      for (int i = 0; i < 0x5f; ++i) {
         a = ms_rnd(ms_mpy(my, mx)); mx = X[r0++]; my = Y[r4];
         if (a < 0) a = -a;
         Y[r4++] = ms_sat(b);
         b = ms_rnd(ms_mpy(my, mx)); mx = X[r0++]; my = Y[r4];
         if (b < 0) b = -b;
         Y[r4++] = ms_sat(a);
      }
      a = ms_rnd(ms_mpy(my, mx));
      if (a < 0) a = -a;
      Y[r4++] = ms_sat(b);
      Y[r4] = ms_sat(a);
   } else if (syn[3] < 0x199999) {   /* TRI */
      for (int i = 0; i < 192; ++i) { a = ms_w(X[i]); if (a < 0) a = -a; Y[i] = ms_sat(ms_shl(a - ms_w(0x400000), 1)); }
   } else if (syn[3] < 0x333333) memcpy(Y, X, sizeof Y);   /* SAW */
   else if (syn[3] < 0x4ccccc) {   /* PULS */
      a = (ms_w(syn[1]) >> 9) + ms_w(s->y[0x19]);
      s->y[0x19] = ms_hi(a);
      a += ms_w(syn[0]); a += ms_w(syn[0]);
      b = ms_w(ms_hi(a));
      if (b < 0) b = -b;
      const int32_t x1 = ms_sat(b);
      for (int i = 0; i < 192; ++i) Y[i] = ms_sat(ms_shl(ms_w(X[i]) - ms_w(x1), 7));
   } else if (syn[3] < 0x666666) {   /* MIX: the table, with the first pair twice as the code's moves leave it */
      int n1 = (X[0] & 0xffffff) >> 12, n5 = (X[2] & 0xffffff) >> 12, r0 = 4, r4 = 0;
      int32_t tx = (int8_t)sid_mix[n1] * 65536, ty = (int8_t)sid_mix[n5] * 65536;
      Y[r4++] = tx; Y[r4++] = tx;
      for (int i = 0; i < 0x2f; ++i) {
         const int na = (X[r0] & 0xffffff) >> 12, nb = (X[r0 + 2] & 0xffffff) >> 12;
         r0 += 4;
         Y[r4++] = ty; Y[r4++] = ty;
         tx = (int8_t)sid_mix[n1] * 65536; n1 = na;
         ty = (int8_t)sid_mix[n5] * 65536; n5 = nb;
         Y[r4++] = tx; Y[r4++] = tx;
      }
      Y[r4++] = ty; Y[r4] = ty;
   } else {   /* NOIS: two shift registers that feed each other, sampled when the oscillator's phase turns */
      uint32_t na = (uint32_t)s->y[0x1a] & 0xffffff, nb = (uint32_t)s->y[0x24] & 0xffffff, carry = 0;
      for (int i = 0; i < 0x30; ++i) {
         uint32_t c;
         Y[(8 * i) % 192] = (int32_t)(na << 8) >> 8;
         c = na >> 23; na = (na << 1 | carry) & 0xffffff; carry = c;
         if (carry) na ^= 0x658100;
         Y[(8 * i + 4) % 192] = (int32_t)(nb << 8) >> 8;
         c = nb >> 23; nb = (nb << 1 | carry) & 0xffffff; carry = c;
         if (carry) nb ^= 0x658100;
      }
      s->y[0x1a] = (int32_t)(na << 8) >> 8;
      s->y[0x24] = (int32_t)(nb << 8) >> 8;
      x0 = s->y[0x22];
      b = ms_w(s->y[0x23]);
      for (int i = 0; i < 0x30; ++i) {
         const int32_t noise = Y[4 * i];
         a = ms_w(X[4 * i]) - ms_w(x0);
         x0 = X[4 * i];
         if (a < 0) b = ms_w(noise);
         Y[4 * i] = Y[4 * i + 1] = Y[4 * i + 2] = Y[4 * i + 3] = ms_sat(b);
      }
      s->y[0x22] = x0;
      s->y[0x23] = ms_sat(b);
   }
   memcpy(s->y6d, Y + 0x6d, sizeof s->y6d); memcpy(s->yad, Y + 0xad, sizeof s->yad);
   dp_decimate(&s->y[0x1b], coef, Y, 10, 6, out);
}
#endif
