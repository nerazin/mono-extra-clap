/* mono_dpro.h - the Monomachine's DigiPRO machines, fixed-point ports of their DSP56300 code in OS 1.32B:
 * WAVE (machine 6; init P:$1473a2, trig $1473aa, audio $1473b8) and BBOX (machine 7; init $1474e9, trig $1474ed,
 * audio $14752b).
 *
 * WAVE plays a window of 512 samples of its waveform memory, four times oversampled, and WP slides the window on into
 * the next waveform. BBOX plays one of 24 drum samples, picked by the note, with a retrigger. Both read two 12-bit
 * samples from each word and interpolate between neighbours; BBOX's reading takes the wrong halves of its words, as the
 * unit's does (see dp_pair). The decimating filter is SID's (mono_sid.h).
 * Each machine's state is its own Y memory by its offset from r6, so that it can be compared word for word.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_DPRO_H
#define MONO_DPRO_H
#include "mono_sid.h"
#include "mono_dpro_rom.h"

#define DP_ROM 0x101d7b   /* the sample memory's address: WAVE's records, then BBOX's samples */

static inline int32_t dp_rom_at(uint32_t addr) {   /* Y:addr */
   const uint32_t i = (addr - DP_ROM) & 0xffffff;
   if (i >= DP_ROM_WORDS) return 0;   /* not reached by the machines: a guard */
   const uint8_t *p = dp_rom + 3 * i;
   return dp_sx((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
}
/* Two neighbours and the phase's fraction, interpolated (P:$147463, $1475ad). A word holds two samples; odd says the
 * first one read is its word's low half and the second its own word's high half. The machine's shift tables lie in
 * its code (X:$1473b4, Y:$1473b5: 0, 12, 0). */
static inline int32_t dp_pair(uint32_t first, uint32_t second, int odd, uint32_t frac) {
   const int32_t x0 = ms_hi(dp_lsl(ms_w(dp_rom_at(first)), odd ? 12 : 0));
   const int32_t y0 = ms_hi(dp_lsl(ms_w(dp_rom_at(second)), odd ? 0 : 12));
   const uint32_t y1 = (uint32_t)ms_sat(ms_w(-1) - ms_w(dp_sx(frac)));
   return ms_sat(ms_mpysu(x0, y1) + ms_mpysu(y0, frac));
}
static const int32_t dp_coef[10] = {0x3ce85f, (int32_t)0xfff9f156, (int32_t)0xff939958, 0x4d33e, 0x36f789, 0x11b451, (int32_t)0xff9023ec, (int32_t)0xffee4baf, (int32_t)0xffc652ad, 0xd1e2d};

/* ---- WAVE --------------------------------------------------------------------------------------------------------
 * SYN words: WAVE, WP, WPM, WPRS, SYNC, SFRQ, -, TUNE. Y: $10/$11 the phase (a sample and its fraction), $12/$13 its
 * step, $14 the waveform's address, $17 WPM's sum, $19 the sync's count of blocks, $1f-$21 the window's end,
 * $28-$2c the filter. */
typedef struct { int32_t y[0x30]; } MonoWave;

#define DP_WAVE_LEVEL 0x100000   /* what its init leaves in X:(r6-$1d), the level word of the track's distortion */
static void dw_init(MonoWave *s) { s->y[0x10] = s->y[0x11] = s->y[0x17] = s->y[0x18] = 0; }
static void dw_trig(MonoWave *s, const int32_t *syn) {
   s->y[0x19] = 0;
   if (syn[3] >= 0x400000) s->y[0x17] = s->y[0x18] = 0;   /* WPRS: the position's sweep begins anew */
}
/* freq: the kernel's frequency word; nx, ny: the neighbour's pitch index X:(r6-1) and word 39 Y:(r6-1). */
static void dw_block(MonoWave *s, const int32_t *syn, ms_acc freq, int32_t nx, int32_t ny, int32_t *out) {
   int32_t X[128], Y[64], x0;
   ms_acc a = ms_dmul(0x2f8e, freq), b;
   int sync = syn[4] >= 0x2aaaaa;
   s->y[0x12] = ms_hi(a); s->y[0x13] = dp_sx(ms_lo(a));
   if (syn[4] >= 0x555555) a = ms_w(nx ? nx : ny);   /* SYNC: the neighbour's pitch, or SFRQ, or none */
   else if (sync && syn[5]) a = ms_mpy(0x1a00, syn[5]) + ms_w(0x1000);
   else sync = 0;
   if (sync) {   /* the phase begins anew every so many blocks: a whole number of them, so the sync is coarse */
      a = dp_div(ms_w(0xac44), ms_sat(ms_shl(dp_index_freq(a), 12)), 17);
      const int32_t blocks = (int32_t)(ms_lo(a) >> 4);
      a = ms_w(s->y[0x19]) + ms_w(1);
      if (a >= ms_w(blocks)) { a = 0; s->y[0x10] = s->y[0x11] = 0; }
      s->y[0x19] = ms_sat(a);
   }
   a = dp_ulong(s->y[0x17], 0) + dp_lsr(ms_w(syn[2]), 10);
   s->y[0x17] = ms_hi(a);
   b = dp_ulong(s->y[0x17], 0) + ms_w(syn[1]);
   if (b > ms_w(0x7fffff)) { b = dp_ulong(0xffffff, 0) - b; if (b < 0) b = -b; }   /* WP and its sweep, folded back at the end */
   b = ms_mpy(0x200, ms_sat(b)) + ms_w(0x200);
   s->y[0x1f] = ms_hi(b); s->y[0x20] = dp_sx(ms_lo(b));
   s->y[0x21] = ms_hi(dp_lsr(b, 1));
   a = ms_mpy(0x20, ms_sat(ms_w(syn[0])));
   x0 = ms_sat(a);
   a = (a & ~(ms_acc)0xffffff) | DP_ROM;
   a += ms_mpy(0x80, x0);
   s->y[0x14] = dp_sx(ms_lo(a));
   b = dp_ulong(s->y[0x10], s->y[0x11]);
   a = dp_ulong(s->y[0x12], s->y[0x13]);
   for (int i = 0; i < 64; ++i) {
      X[2 * i] = ms_hi(b); X[2 * i + 1] = ms_lo(b);
      b += a;
      if (b >= ms_w(s->y[0x1f])) b -= ms_w(0x200);
   }
   s->y[0x10] = ms_hi(b); s->y[0x11] = dp_sx(ms_lo(b));
   for (int i = 0; i < 64; ++i) {
      b = ms_w(X[2 * i]);
      const int odd = ms_hi(b) & 1;
      b = dp_lsr(b, 1);
      const uint32_t n0 = (uint32_t)ms_sat(b);
      b += ms_w(odd);
      if (b >= ms_w(s->y[0x21])) b -= ms_w(0x100);
      Y[i] = dp_pair(s->y[0x14] + n0, s->y[0x14] + (uint32_t)ms_sat(b), odd, X[2 * i + 1]);
   }
   dp_decimate(&s->y[0x28], dp_coef, Y, 2, 5, out);
}

/* ---- BBOX --------------------------------------------------------------------------------------------------------
 * SYN words: PTCH, STRT, -, -, RTRG, RTIM, -, -. Y: $10/$11 the phase, $12/$13 its step, $14 the sample's address,
 * $15 its length in words, $16 the gate (0 once the sample has ended), $19 the retriggers left, $1a the time to the
 * next one, $1b the note's two octaves, $1e-$22 the filter. */
typedef struct { int32_t y[0x24]; } MonoBbox;

static const int32_t dp_drum[25] = {   /* Y:$147632: where each sample begins, and the last one's end */
   0x103e7b, 0x104211, 0x104634, 0x10598b, 0x10694c, 0x10750c, 0x107d0d, 0x10810e, 0x1086a9, 0x108aaa, 0x109e33, 0x10b1bc, 0x10d1ab,
   0x10d7eb, 0x10dfed, 0x10efa0, 0x10f7a1, 0x110f13, 0x1112ef, 0x1115ba, 0x111cbb, 0x112442, 0x112c44, 0x11320f, 0x1134c4};

static void db_init(MonoBbox *s) { s->y[0x10] = s->y[0x11] = 0; }
/* note: block word 41, the note's pitch (2048 an octave). */
static void db_trig(MonoBbox *s, const int32_t *syn, int32_t note) {
   int32_t x0 = ms_sat(ms_mpy(0xc000, ms_sat(ms_w(note) + ms_w(0x55))));   /* the note's number */
   const int32_t x1 = ms_sat(ms_mpy(0x55559, x0));                          /* a twenty-fourth of it */
   ms_acc a = ms_w(x0) - ms_w(dp_sx(ms_lo(ms_mpy(0xc, x1)))), b;
   int n = ms_hi(a);
   if (n < 0 || n > 23) n = n < 0 ? 0 : 23;   /* not reached with a note of 0 or more: a guard */
   s->y[0x1b] = x1;
   x0 = dp_drum[n];
   b = ms_w(dp_drum[n + 1]) - ms_w(1) - ms_w(x0);
   a = dp_lsr(ms_mpy(ms_sat(b), syn[1]), 1);   /* STRT: so far into the sample */
   const int32_t y0 = ms_sat(a);
   s->y[0x14] = ms_sat(a + ms_w(x0));
   s->y[0x15] = ms_sat(b - ms_w(y0));
   s->y[0x16] = 0x7fffff;
   s->y[0x10] = s->y[0x11] = 0;
   a = ms_mpy(0x80, ms_sat(ms_w(syn[4]) + ms_w(0x8000)));   /* RTRG: so many retriggers, 127 without end */
   if (a >= ms_w(0x7f)) a = ms_w(0x7fffff);
   s->y[0x19] = ms_sat(a);
   s->y[0x1a] = 0x7fffff;
}
/* w30: block word 30, the pitch's modulation. BBOX makes its own pitch of it, its note and PTCH. */
static void db_block(MonoBbox *s, const int32_t *syn, int32_t w30, int32_t *out) {
   int32_t X[128], Y[64], gate;
   ms_acc a = ms_mpy(0x200, s->y[0x1b]), b;
   a = (a & ~((ms_acc)0xffffff << 24)) | ((ms_acc)ms_lo(a) << 24);
   a += ms_mpy(0xb000, w30) - ms_w(0x5800) + ms_mpy(0x2000, syn[0]) + ms_w(0xd00);
   a = ms_dmul(0x2f8e, ms_mpy(0x1d22a, dp_exp(a)) >> 3);
   s->y[0x12] = ms_hi(a); s->y[0x13] = dp_sx(ms_lo(a));
   b = dp_ulong(s->y[0x10], s->y[0x11]);
   if (s->y[0x19]) {   /* retriggers left: RTIM's time runs down, and at its end the sample begins anew */
      a = ms_w(s->y[0x1a]) - ms_w(ms_hi(ms_mpy(0x060000, syn[5]) + ms_w(0xc00)));
      const int again = a < 0;
      if (again) { a = ms_w(0x7fffff); b = 0; }
      s->y[0x1a] = ms_sat(a);
      if (again) { s->y[0x19] = ms_sat(ms_w(s->y[0x19]) - ms_w(1)); s->y[0x16] = 0x7fffff; }
      s->y[0x10] = dp_sx(ms_lo(b)); s->y[0x11] = ms_hi(b);   /* the two halves the wrong way round, as the code stores them here */
   }
   a = dp_ulong(s->y[0x12], s->y[0x13]);
   for (int i = 0; i < 64; ++i) { X[2 * i] = ms_hi(b); X[2 * i + 1] = ms_lo(b); b += a; }
   if (s->y[0x16]) { s->y[0x10] = ms_hi(b); s->y[0x11] = dp_sx(ms_lo(b)); }
   gate = s->y[0x16];
   for (int i = 0; i < 64; ++i) {
      b = dp_lsr(ms_w(X[2 * i]), 1);
      const int in = b < ms_w(s->y[0x15]);   /* the carry the code takes for the phase's low bit is this comparison's */
      s->y[0x16] = gate = in ? gate : 0;
      const uint32_t n0 = (uint32_t)ms_sat(b);
      Y[i] = gate ? ms_sat(ms_mpy(dp_pair(s->y[0x14] + n0, s->y[0x14] + (uint32_t)ms_sat(b + ms_w(in)), in, X[2 * i + 1]), gate)) : 0;
   }
   dp_decimate(&s->y[0x1e], dp_coef, Y, 2, 7, out);
}
/* ==== DDRW and DENS: the Digibank's machines =========================================================================
 * DDRW (machine 32; init P:$147b38, audio $147b56) and DENS (machine 33; init $147d01, audio $147d1d), with the
 * kernel routines they call: P:$3ec (two waves read and cross-faded, then BR's clipper), $408 (a wave and its brighter
 * copy), $421 (32 samples interpolated from the ones read) and $458 (the half-band filter that brings 32 to 16).
 *
 * A Digibank slot holds one cycle nine times: 1024 samples, then 512, 256 ... 4, each band-limited for an octave
 * higher. A voice picks the level by its phase step, so that it reads between a half and one sample a step, at twice
 * the sample rate. DDRW has two voices, each cross-fading to a newly picked wave over TIME and to the next level near
 * an octave's top. DENS has four voices of one wave at PCH2-4's intervals; near an octave's top it blends in the
 * brighter copy that the low bytes of the level below hold, a sample to each pair of words.
 * X and Y in the routines are the DSP's low memory as these routines use it within one block. */
#include "mono_dpro_bank.h"

#define DP_BANK 0x150000
#ifdef DP_DEBUG
static int32_t dp_snaps[10][0x240];
static int dp_nsnap;
#define DP_SNAP() do { if (dp_nsnap < 10) { memcpy(dp_snaps[dp_nsnap], X, sizeof X); memcpy(dp_snaps[dp_nsnap++] + 0x120, Y, sizeof Y); } } while (0)
#else
#define DP_SNAP()
#endif
/* user: NULL, or 64 places, each NULL (the factory wave) or a user's waveform as the unit loads one into the place:
 * 2048 words of three bytes, the high byte first (a dump's 2044 and four the machines never read). */
static inline int32_t dp_bank_at(const uint8_t *const *user, uint32_t addr) {   /* Y:addr */
   const uint32_t i = (addr - DP_BANK) & 0xffffff;
   if (i >= 64 * 2048) return 0;   /* DENS reads below the slot at its lowest level, at no weight */
   const uint8_t *own = user ? user[i >> 11] : NULL, *p = own ? own + 3 * (i & 2047) : dp_bank + 3 * i;
   return dp_sx((uint32_t)p[0] << 16 | (uint32_t)p[1] << 8 | p[2]);
}
/* The interpolator's kernel (P:$421 reads it at Y:$334..$433 and X:$394, X:$3f4): what one input sample adds to the
 * output d samples away, at d = -2.5 + m / 32 for m = 0..80, x 2^23; it is the same on the other side. A lowpass of
 * five taps and 32 phases, near a sinc of cutoff 0.22 under a Kaiser window (beta 9.6, 2.55 samples a side), which it
 * departs from by up to 650 LSB (1300 at its end taps) in a pattern no rule was found for. So these 81 words are copied
 * from the firmware, with the user's OK (2026-12-09; from 0.2.0 until then that formula stood here and DDRW and DENS
 * were not bit-exact). The DSP's table has each tap twice: its value at a phase and half the step to the next phase,
 * which was rounded from the kernel before its own rounding: dp_step says where that came out a half higher. */
static const int32_t dp_kern[81] = {
         0,   -1922,    -600,    -877,    -822,    -776,    -562,    -192,
       417,    1303,    2552,    4218,    6413,    9198,   12716,   17037,
     22336,   28688,   36308,   45270,   55830,   68058,   82253,   98472,
    117062,  138054,  161851,  188436,  218284,  251309,  288037,  328785,
    372955,  421844,  473365,  531010,  592358,  658846,  729699,  805650,
    886196,  971828, 1062106, 1157380, 1257199, 1361811, 1470718, 1584085,
   1701344, 1822592, 1947174, 2075135, 2205721, 2338945, 2473936, 2610708,
   2748248, 2886620, 3024629, 3162468, 3298664, 3433715, 3565591, 3695137,
   3821349, 3943274, 4061278, 4172460, 4279060, 4378574, 4471887, 4557404,
   4635601, 4705265, 4766738, 4819040, 4862490, 4896288, 4920789, 4935337,
   4940365,
};
static const uint32_t dp_step[5] = {0x11490240, 0x20152028, 0x85040240, 0x02204063, 0x14204804};
static int32_t dp_fir[10][32];   /* rows as the code reads them: Y:$334 + $20 x 0..7, then X:$394 and X:$3f4 */
static int32_t dp_kern_at(int n) { n = n < 0 ? -n : n; return n > 80 ? 0 : dp_kern[80 - n]; }   /* at d = n / 32 */
static void dp_fir_make(void) {
   static const int8_t base[5] = {1, 8, 4, 6, 7}, step[5] = {0, 2, 3, 5, 9};   /* each tap's two rows */
   for (int k = 0; k < 5; ++k)
      for (int j = 0; j < 32; ++j) {   /* the position's fraction j / 32: tap k is k - 1.5 - j / 32 away */
         const int n = 32 * k - 48 - j, p = (j + 16) & 31;
         const int32_t b = -dp_kern_at(n), by = -dp_kern_at(n - 1) - b + (int32_t)(dp_step[k] >> j & 1);
         dp_fir[base[k]][p] = b;
         dp_fir[step[k]][p] = by >= 0 ? by / 2 : -((1 - by) / 2);   /* halved, down */
      }
}
static int32_t dp_ratio[3][129];   /* DENS's intervals X:$101afb; DDRW's detune down X:$101bfb and up X:$101cfb */
static int32_t dp_rate[128];       /* DDRW's TIME X:$144c49 */
static void dp_tables(void) {
   dp_fir_make();
   for (int k = 0; k < 128; ++k) {
      dp_ratio[0][k] = ms_interval[1][k];   /* ENS's own intervals, an octave up */
      dp_ratio[1][k] = (int32_t)(((1LL << 35) / (4096 + k) + 1) >> 1);
      dp_ratio[2][k] = (int32_t)(((1LL << 35) / (4096 - k) + 1) >> 1);
      dp_rate[k] = (int32_t)((2 * 0x7fffffLL + k) / (2 * (k + 1)));   /* 0x7fffff / (k + 1), a half rounded down */
   }
   dp_rate[34] += 1; dp_rate[91] -= 1; dp_rate[93] += 1; dp_rate[96] += 1; dp_rate[104] += 1; dp_rate[116] += 1;   /* the firmware's own rounding */
   dp_ratio[0][128] = 0x400000;   /* WID at its very top reads the word after each table */
   dp_ratio[1][128] = 0x400000;
   dp_ratio[2][128] = dp_rom_at(DP_ROM);
}
#define DP_L(i) ms_long(X[i], (uint32_t)Y[i])                                                   /* move l:(i),acc */
#define DP_LS(i, v) do { const ms_acc v_ = ms_sat48(v); X[i] = ms_hi(v_); Y[i] = dp_sx(ms_lo(v_)); } while (0)   /* move acc,l:(i) */
static inline ms_acc dp_and1(ms_acc a, int32_t m) { return (a & ~((ms_acc)0xffffff << 24)) | ((ms_acc)((uint32_t)ms_hi(a) & (uint32_t)m & 0xffffff) << 24); }   /* AND on the middle word */

/* A phase step's level (the tables at X:$147cc5): how far to shift it, the level's address in a slot, its length - 1. */
static void dp_level(ms_acc step, int32_t *shift, int32_t *base, int32_t *mask) {
   int s = 27 + ms_clb(step) - 4;
   s = s < 0 ? 0 : s > 8 ? 8 : s;   /* the tables end at 4 samples; below 2^19 or above 2^39 the code reads outside them: no pitch reaches that
                                     * (only a WID word above a knob's 127, which the main CPU does not send, did in the lab) */
   *shift = s; *base = DP_BANK + 0x800 - (0x800 >> s); *mask = (0x400 >> s) - 1;
}
/* 32 read positions from b (the address $20 and a fraction), a step apart: X:$0..$1f and their fractions Y:$0..$1f. */
static void dp_positions(int32_t *X, int32_t *Y, ms_acc b, ms_acc step) {
   DP_LS(0, b);
   b += step;
   const ms_acc two = ms_raw(ms_shl(step, 1));
   ms_acc a = DP_L(0);
   for (int i = 0; i < 32; i += 2) { DP_LS(i, a); a += two; DP_LS(i + 1, b); b += two; }
}
/* P:$421: 32 samples at those positions from the ones at X:$20.., five taps each, into X:(out + 1).. */
static void dp_interp(int32_t *X, const int32_t *Y, int out) {
   for (int j = 0; j < 32; ++j) {
      const ms_acc t = ms_sat48(ms_w(0x344) + ms_mpy(0x10, Y[j]));
      const int p = (ms_hi(t) - 0x334) & 31;
      const int32_t *s = X + (X[j] & 0xff);
      ms_acc a = ms_mpy(s[0], dp_fir[0][p]) + ms_mpy(s[1], dp_fir[2][p]) + ms_mpy(s[2], dp_fir[3][p]) + ms_mpy(s[3], dp_fir[5][p]) + ms_mpy(s[4], dp_fir[9][p]);
      ms_acc b = ms_mpy(s[0], dp_fir[1][p]) + ms_mpy(s[1], dp_fir[8][p]) + ms_mpy(s[2], dp_fir[4][p]) + ms_mpy(s[3], dp_fir[6][p]) + ms_mpy(s[4], dp_fir[7][p]);
      b += ms_mpysu(ms_sat(a), ms_lo(t));
      X[out + 1 + j] = ms_sat(b);
   }
}
/* P:$458: Y:$20..$3f through the half-band filter (three all-pass pairs and the sum), every other one to out;
 * sx, sy: its five state words in X and in Y. */
static void dp_half(int32_t *X, int32_t *Y, int32_t *sx, int32_t *sy, int32_t *out) {
   int32_t x0, x1, y0, y1;
   ms_acc a, b;
   int r0, r1, r4, r5;
   for (int pass = 0; pass < 2; ++pass) {   /* the first and the third: Y to X */
      r4 = r0 = 0x1e; r5 = 0x20;
      if (!pass) { Y[0x1e] = sx[0]; Y[0x1f] = sy[0]; x1 = sx[1]; x0 = sy[1]; }
      else { x1 = sx[3]; x0 = sy[3]; }
      b = ms_w(x0); y0 = Y[r5++];
      a = ms_w(Y[r4++]);
      y1 = pass ? 0x54e3ce : 0x5da6b; x0 = pass ? 0x66e24c : 0x1583e8;
      for (int i = 0; i < 16; ++i) {
         a += ms_mpy(y0, x0); X[r0++] = x1; y0 = Y[r5++];
         a -= ms_mpy(x1, x0); x1 = ms_sat(b); b = ms_w(Y[r4++]);
         b += ms_mpy(y1, y0); X[r0++] = x1; y0 = Y[r5++];
         b -= ms_mpy(y1, x1); x1 = ms_sat(a); a = ms_w(Y[r4++]);
      }
      if (!pass) {
         X[r0++] = x1;
         X[r0++] = ms_sat(b); y0 = Y[r4++];
         sx[0] = ms_sat(a); sy[0] = y0;
         sx[1] = x1; sy[1] = ms_sat(b);
         /* the second: X to Y */
         r1 = 0x20; r4 = r0 = 0x1e;
         y1 = sx[2]; y0 = sy[2];
         b = ms_w(y0); x0 = X[r1++];
         a = ms_w(X[r0++]);
         x1 = 0x2a8f65; y0 = 0x4092ff;
         for (int i = 0; i < 16; ++i) {
            int32_t t;
            a += ms_mpy(y0, x0); x0 = X[r1++]; Y[r4++] = y1;
            a -= ms_mpy(y1, y0); t = ms_sat(b); b = ms_w(X[r0++]); y1 = t;
            b += ms_mpy(x1, x0); x0 = X[r1++]; Y[r4++] = y1;
            b -= ms_mpy(y1, x1); t = ms_sat(a); a = ms_w(X[r0++]); y1 = t;
         }
         Y[r4++] = y1;
         Y[r4++] = ms_sat(b);
         sx[2] = y1; sy[2] = ms_sat(b);
      } else {
         sx[3] = x1;
         X[r0++] = x1; sy[3] = ms_sat(b);
         X[r0++] = ms_sat(b);
      }
   }
   r0 = 0x1e; r1 = 0x1f;
   x1 = 0x778898;
   y1 = sx[4]; y0 = sy[4];
   b = ms_w(y0); x0 = X[r1++];
   a = 0;
   for (int i = 0; i < 16; ++i) {
      int32_t t;
      b += ms_mpy(x1, x0); x0 = X[r1++];
      b -= ms_mpy(y1, x1); if (i) out[i - 1] = ms_sat(a); a = ms_w(X[r0++]);
      a += b; x0 = X[r1++];
      a >>= 1; t = ms_sat(b); b = ms_w(X[r0++]); y1 = t;
   }
   sx[4] = y1; sy[4] = ms_sat(b);
   out[15] = ms_sat(a);
}

/* ---- DDRW --------------------------------------------------------------------------------------------------------
 * SYN words: WAV1, MIX, WAV2, TIME, BR1, WID, BR2, TUNE. Memory by its offset from r6, a voice at $10 and at $20:
 * +0 its phase step (X and Y), +1..+3 and +4..+6 its two levels (shift, address, length - 1), +9 the phase,
 * +$a the wave it plays (a slot's offset), +$b the one before, +$c how far the fade between them is, +$f the fade's
 * rate; $30/$31 BR's two gains, $32..$36 the half-band filter, Y:$37 MIX smoothed. */
typedef struct { int32_t x[0x40], y[0x40]; const uint8_t *const *user; } MonoDdrw;   /* user: the user's waveforms (dp_bank_at), set before each block */

static void dd_init(MonoDdrw *s, const int32_t *syn) {
   s->x[0x19] = s->y[0x19] = s->x[0x29] = s->y[0x29] = 0;
   for (int i = 0x32; i < 0x37; ++i) s->x[i] = s->y[i] = 0;
   s->y[0x1a] = s->y[0x1b] = ms_hi(dp_and1(ms_w(syn[0]), 0x7e0000) >> 6);
   s->y[0x2a] = s->y[0x2b] = ms_hi(dp_and1(ms_w(syn[2]), 0x7e0000) >> 6);
   s->y[0x1c] = s->y[0x2c] = 0x7fffff;
   s->y[0x37] = ms_sat(ms_shl(ms_mpy(0x408102, syn[1]), 1));
}
/* P:$3ec: n samples of the wave at cur faded in over the one at prev (fade, a step a sample), to X:$20.., then BR:
 * down by X:$31, clipped, up by X:$30. */
static void dd_read(const uint8_t *const *user, int32_t *X, uint32_t cur, uint32_t prev, int32_t mask, ms_acc fade, int32_t step, int n, int32_t down, int32_t up) {
   const uint32_t top = ~(uint32_t)mask;
   int r0 = 0x1f, r2 = 0x20;
   ms_acc a = ms_w(X[0x1f]), b;
   for (int i = 0; i < n; ++i) {
      const int32_t f = ms_sat(fade), c = dp_bank_at(user, cur), p = dp_bank_at(user, prev);
      fade += ms_w(step);
      cur = (cur & top) | ((cur + 1) & (uint32_t)mask); prev = (prev & top) | ((prev + 1) & (uint32_t)mask);
      X[r0++] = ms_sat(a);
      a = ms_mpy(c, f) + ms_w(p) - ms_mpy(p, f);
   }
   X[r0] = ms_sat(a);
   r0 = 0x20;
   int32_t x0 = X[r0++], y0;
   a = ms_mpy(down, x0); x0 = X[r0++];
   y0 = ms_sat(a); a = ms_mpy(down, x0); x0 = X[r0++];
   b = ms_shl(ms_mpy(up, y0), 22);
   for (int i = 0; i < n; ++i) {
      y0 = ms_sat(a); a = ms_mpy(down, x0); x0 = X[r0++];
      X[r2++] = ms_sat(b); b = ms_shl(ms_mpy(up, y0), 22);
   }
}
/* P:$147c50, a half of it: one of a voice's two levels read, faded, clipped and interpolated into X:(out + 1).. */
static void dd_level(MonoDdrw *s, int32_t *X, int32_t *Y, int o, int lv, int step_at, int out, int n) {
   const int32_t shift = s->y[o + 1 + 3 * lv], base = s->y[o + 2 + 3 * lv], mask = s->y[o + 3 + 3 * lv];
   const int32_t cur = ms_hi(ms_w(s->y[o + 0xa]) + ms_w(base)), prev = ms_hi(ms_w(s->y[o + 0xb]) + ms_w(base));
   ms_acc b = ms_long(s->x[o + 9], (uint32_t)s->y[o + 9]) >> (shift & 0x3f);
   b = dp_and1(b + ms_w(mask) - (lv ? 0x880000 : 0x800000), mask);   /* a sample and a half back, within the level; the second level a little more, as the code has it */
   const int32_t at = ms_hi(b);
   b = (b & 0xffffff) | ms_w(0x20);
   dp_positions(X, Y, b, DP_L(step_at));
   const int32_t q = dp_sx((uint32_t)ms_div(ms_w(0x040000), ms_sat(ms_shl(DP_L(step_at), 23))));
   const int32_t fstep = ms_sat(ms_dmul(q, ms_long(s->x[o + 0xf], (uint32_t)s->y[o + 0xf])));   /* the fade's step a sample read */
   dd_read(s->user, X, (uint32_t)(cur + at), (uint32_t)(prev + at), mask, ms_w(s->y[o + 0xc]), fstep, n, s->x[0x31], s->x[0x30]);
   dp_interp(X, Y, out);
}
/* P:$147c3e: a voice's two levels mixed, the second coming in over the top sixteenth of the first's octave. */
static void dd_mips(const int32_t *X, int32_t *Y, ms_acc step, int r0, int r1, int r4) {
   ms_acc a = ms_normf(step, ms_clb(step)) - ms_w(0x780000);
   if (a < 0) a = 0;
   a = ms_shl(a, 4);
   const int32_t x1 = ms_sat(a), y1 = ms_sat(ms_w(0x7fffff) - a);
   for (int i = 0; i < 32; ++i) Y[r4 + 1 + i] = ms_sat(ms_mpy(X[r0 + i], y1) + ms_mpy(x1, X[r1 + i]));
}
/* BR: the clipper's two gains, 2^(BR x 6 octaves) and its inverse (P:$147be5) */
static void dd_bright(MonoDdrw *s, int32_t br) {
   const ms_acc r = ms_rnd(ms_mpy(0x6000, br));
   const int32_t oct = ms_hi(r >> 11), fr = ms_hi(r) & 0x7ff;
   const ms_acc a = ms_shl(ms_w(ms_exp[fr]) >> 13, oct & 0x3f), b = (ms_w(ms_exp[0x7ff - fr]) >> 8) >> (oct & 0x3f);
   s->x[0x30] = ms_hi(a); s->y[0x30] = dp_sx(ms_lo(a)); s->x[0x31] = ms_hi(b); s->y[0x31] = dp_sx(ms_lo(b));
}
/* freq: the kernel's frequency word; tick: block word 42. */
static void dd_block(MonoDdrw *s, const int32_t *syn, ms_acc freq, int32_t tick, int32_t *out) {
   int32_t X[0x120] = {0}, Y[0x120] = {0};
   ms_acc a, b;
   const int wid = ms_hi(ms_rnd(ms_mpy(0x80, syn[5]))) & 0xff;
   freq = ms_sat48(freq);
   a = ms_shl(ms_w(syn[1]), 1) - ms_w(0x800000);
   if (a < 0) a = -a;
   const int32_t tri = ms_sat(ms_w(0x7fffff) - a);   /* MIX's middle is where the voices are furthest apart */
   const int32_t r1 = ms_sat(ms_mpy(tri, ms_sat(ms_w(dp_ratio[1][wid > 128 ? 128 : wid]) - ms_w(0x400000))) + ms_w(0x400000));
   const int32_t r2 = ms_sat(ms_mpy(ms_sat(ms_w(dp_ratio[2][wid > 128 ? 128 : wid]) - ms_w(0x400000)), tri) + ms_w(0x400000));
   DP_LS(0, ms_shl(ms_dmul(r1, ms_raw(freq)), 1));
   DP_LS(1, ms_shl(ms_dmul(r2, ms_raw(freq)), 1));
   for (int k = 0; k < 2; ++k) {   /* a new WAV1 or WAV2 is taken once the last fade is over */
      const int o = 0x10 + 0x10 * k;
      b = dp_and1(ms_w(syn[2 * k]), 0x7e0000) >> 6;
      if (b != ms_w(s->y[o + 0xa]) && ms_w(s->y[o + 0xc]) >= ms_w(0x7fff00)) { s->y[o + 0xb] = s->y[o + 0xa]; s->y[o + 0xa] = ms_sat(b); s->y[o + 0xc] = 0; }
   }
   {   /* TIME: the fade's rate, by the tempo; at 0 a fixed one */
      const int32_t by = ms_w(syn[3]) > ms_w(0x8000) ? tick : 0x7eb852;
      const int32_t rate = dp_rate[ms_sat(ms_w(syn[3]) >> 16) & 127];
      b = ms_mpy(by, rate);
      b = ms_shl((ms_mpysu(0x21d10, ms_lo(b)) >> 24) + ms_mpy(0x21d10, ms_hi(b)), 11);
      s->x[0x1f] = s->x[0x2f] = ms_sat(b); s->y[0x1f] = s->y[0x2f] = dp_sx(ms_lo(b));
   }
   for (int k = 0; k < 2; ++k) {
      const int o = 0x10 + 0x10 * k;
      const ms_acc f = DP_L(k);
      b = ms_sat48(ms_dmul(0x17c70, f));
      dp_level(b, &s->y[o + 1], &s->y[o + 2], &s->y[o + 3]);
      dp_level(ms_dmul(0x1aa17, f), &s->y[o + 4], &s->y[o + 5], &s->y[o + 6]);   /* the second level is that of a pitch two semitones up */
      s->x[o] = ms_hi(b); s->y[o] = dp_sx(ms_lo(b));
      DP_LS(0xf8 + 2 * k, b >> s->y[o + 1]);
      DP_LS(0xf9 + 2 * k, b >> s->y[o + 4]);
   }
   for (int k = 0; k < 2; ++k) {
      const int o = 0x10 + 0x10 * k, ob = k ? 0x80 : 0x60;
      dd_bright(s, syn[4 + 2 * k]);
      dd_level(s, X, Y, o, 0, 0xf8 + 2 * k, ob, 0x25);
      DP_SNAP();
      dd_level(s, X, Y, o, 1, 0xf9 + 2 * k, ob + 0x21, 0x16);
      DP_SNAP();
      s->y[o + 0xc] = ms_sat(ms_w(s->y[o + 0xc]) + ms_long(s->x[o + 0xf], (uint32_t)s->y[o + 0xf]));
      b = dp_and1(ms_long(s->x[o + 9], (uint32_t)s->y[o + 9]) + ms_shl(ms_long(s->x[o], (uint32_t)s->y[o]), 5), 0x3ff);
      s->x[o + 9] = ms_hi(b); s->y[o + 9] = dp_sx(ms_lo(b));
      dd_mips(X, Y, DP_L(0xf8 + 2 * k), ob + 1, ob + 0x22, k ? 0x1f : 0x80);
      DP_SNAP();
   }
   {   /* MIX, smoothed over the block: the first voice at Y:$81.., the second at Y:$20.. */
      const int32_t was = s->y[0x37];
      a = ms_shl(ms_mpy(0x2a9296, syn[1]), 1);
      s->y[0x37] = ms_sat(a);
      const int32_t by = ms_sat((a - ms_w(was)) >> 5);
      b = ms_w(was);
      for (int i = 0; i < 32; ++i) {
         const int32_t m = ms_sat(b), p = Y[0x20 + i], q = Y[0x81 + i];
         b += ms_w(by);
         Y[0x20 + i] = ms_sat(ms_shl(ms_mpy(m, p) - ms_mpy(m, q) + ms_mpy(q, 0x547ae1), 2));
      }
   }
   DP_SNAP();
   dp_half(X, Y, &s->x[0x32], &s->y[0x32], out);
}

/* ---- DENS --------------------------------------------------------------------------------------------------------
 * SYN words: PCH2, PCH3, PCH4, WAVE, -, CHRL, CHRW, TUNE. Memory by its offset from r6, four voices from $10, eight
 * words each: +0 the phase step, +1..+3 the level, +4 the phase; Y:$15 the wave's slot; Y:$39..$3b voices 2-4's
 * gains; $3c..$40 the half-band filter. The chorus it hangs on the track (P:$145c48) is ENS's: ms_chorus. */
typedef struct { int32_t x[0x44], y[0x44]; const uint8_t *const *user; } MonoDens;

#define DP_DENS_LEVEL 0x280000   /* X:(r6-$1d), which its audio routine writes */
static void de_init(MonoDens *s) {
   for (int k = 0; k < 4; ++k) s->x[0x14 + 8 * k] = s->y[0x14 + 8 * k] = 0;
   for (int i = 0x3c; i < 0x41; ++i) s->x[i] = s->y[i] = 0;
}
/* P:$408: n samples of the level at r4 and of its brighter copy (the low bytes of the pairs at r5), mixed, to X:$20.. */
static void de_read(const uint8_t *const *user, int32_t *X, uint32_t r4, uint32_t r5, int32_t mask, int32_t bright, int32_t plain, int n) {
   const uint32_t top4 = ~(uint32_t)mask, m5 = 2 * (uint32_t)mask + 1, top5 = ~m5;
   int r0 = 0x1f;
   for (int i = 0; i <= n; ++i) {
      const uint32_t hi = (uint32_t)dp_bank_at(user, r5) & 0xff, lo = (uint32_t)dp_bank_at(user, (r5 & top5) | ((r5 + 1) & m5)) & 0xff;
      const int32_t two = dp_sx(hi << 16 | lo << 8);
      r5 = (r5 & top5) | ((r5 + 2) & m5);
      X[++r0] = ms_sat(ms_mpy(two, bright) + ms_mpy(dp_bank_at(user, r4), plain));
      r4 = (r4 & top4) | ((r4 + 1) & (uint32_t)mask);
   }
}
static void de_voice(MonoDens *s, int32_t *X, int32_t *Y, int o, int step_at, int out) {
   const int32_t shift = s->y[o + 1], mask = s->y[o + 3];
   const int32_t wave = ms_sat(ms_w(s->y[0x15]) + ms_w(s->y[o + 2]));
   ms_acc b = ms_long(s->x[o + 4], (uint32_t)s->y[o + 4]) >> (shift & 0x3f), a;
   b = dp_and1(b + ms_w(mask) - 0x800000, mask);
   const int32_t at = ms_hi(b);
   const uint32_t r5 = (uint32_t)ms_hi(ms_shl(ms_w(at) - ms_w(mask) - ms_w(1), 1) + ms_w(wave));
   b = (b & 0xffffff) | ms_w(0x20);
   dp_positions(X, Y, b, DP_L(step_at));
   a = DP_L(step_at);
   a = ms_normf(a, ms_clb(a));
   if (!shift) a = 0;
   a -= ms_w(0x780000);
   if (a < 0) a = 0;
   a = ms_shl(a, 4);
   b = ms_w(0x7fffff) - a;
   if (b < 0) b = 0;
   de_read(s->user, X, (uint32_t)(wave + at), r5, mask, ms_sat(a), ms_sat(b), 0x24);
   dp_interp(X, Y, out);
   b = dp_and1(ms_long(s->x[o + 4], (uint32_t)s->y[o + 4]) + ms_shl(ms_long(s->x[o], (uint32_t)s->y[o]), 5), 0x3ff);
   s->x[o + 4] = ms_hi(b); s->y[o + 4] = dp_sx(ms_lo(b));
}
static void de_block(MonoDens *s, const int32_t *syn, ms_acc freq, int32_t *out) {
   int32_t X[0x120] = {0}, Y[0x120] = {0};
   ms_acc b;
   freq = ms_sat48(freq);
   DP_LS(0, freq);
   for (int k = 0; k < 3; ++k) DP_LS(1 + k, ms_shl(ms_dmul(dp_ratio[0][ms_hi(ms_mpy(0x80, syn[k])) & 127], ms_raw(freq)), 2));
   for (int k = 0; k < 3; ++k)   /* a voice too high, or at the first one's pitch, is silent */
      s->y[0x39 + k] = ms_w(X[1 + k]) >= ms_w(0x4e20) || X[1 + k] == X[0] ? 0 : 0x510625;
   s->y[0x15] = ms_hi(dp_and1(ms_w(syn[3]), 0x7e0000) >> 6);
   for (int k = 0; k < 4; ++k) {
      const int o = 0x10 + 8 * k;
      b = ms_sat48(ms_dmul(0x17c70, DP_L(k)));
      s->x[o] = ms_hi(b); s->y[o] = dp_sx(ms_lo(b));
      dp_level(b, &s->y[o + 1], &s->y[o + 2], &s->y[o + 3]);
      DP_LS(0xf8 + k, b >> s->y[o + 1]);
   }
   for (int k = 0; k < 4; ++k) { de_voice(s, X, Y, 0x10 + 8 * k, 0xf8 + k, 0x60 + 0x21 * k); DP_SNAP(); }
   for (int i = 0; i < 32; ++i)
      Y[0x20 + i] = ms_sat(ms_mpy(0x510625, X[0x61 + i]) + ms_mpy(s->y[0x39], X[0x82 + i]) + ms_mpy(s->y[0x3a], X[0xa3 + i]) + ms_mpy(s->y[0x3b], X[0xc4 + i]));
   DP_SNAP();
   dp_half(X, Y, &s->x[0x3c], &s->y[0x3c], out);
}
#endif
