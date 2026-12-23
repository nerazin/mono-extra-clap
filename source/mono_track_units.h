/* mono_track_units.h - what a knob's word does, in Hz, milliseconds, dB and so on:
 * the machines' SYN knobs, the AMP, FILT and EFX pages, LEVEL, and the LFOs' and KIT
 * ASSIGN's amount on PTCH. Worked out from the cores, with their rounding, and
 * measured against them in tests/test_core.c.
 * C99 and libm. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_TRACK_UNITS_H
#define MONO_TRACK_UNITS_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include "mono_track.h"

typedef enum {
   MU_NONE, MU_INP, MU_SPD, MU_SPD16, MU_FAST, MU_SLOW, MU_THRS, MU_RAT, MU_GAIN, MU_DEC, MU_GATE, MU_HP, MU_LP, MU_LP_CH,
   MU_DEL_CH, MU_DEL_FL, MU_DEP_CH, MU_DEP_FL, MU_CNTR, MU_FB_CH, MU_FB_PH, MU_FB_FL, MU_WID, MU_WID_CH,
   MU_ATK, MU_HOLD, MU_ADEC, MU_DIST, MU_VOL, MU_PORT, MU_BASE, MU_BASE_KEY, MU_WDTH, MU_WDTH_KEY, MU_FDEC, MU_OFS,
   MU_EQF, MU_EQG, MU_SRR, MU_DSND, MU_DFB, MU_DWID, MU_DPTH, MU_DPTH_UP, MU_DPTH_DOWN, MU_DPTH_RND, MU_ADD,
   MU_TUNE, MU_LIN, MU_UNIW, MU_UNIW_PULS, MU_PW, MU_PWAD, MU_FINE, MU_OPER, MU_ENV, MU_TONE,
   MU_MIX, MU_RING, MU_WIDE, MU_INTL, MU_DEP_PH,
   MU_DAMP, MU_CHRW, MU_SUBX, MU_RED, MU_RWAVE, MU_EWAVE, MU_FBFM, MU_FEN, MU_VEN,
   MU_VOC1, MU_VOC2, MU_VOIC, MU_CLEN, MU_CVOL, MU_SID_PW, MU_MFRQ, MU_WPM, MU_SFRQ,
   MU_PTCH, MU_STRT, MU_RTRG, MU_RTIM, MU_DMIX, MU_DTIME, MU_BR, MU_WID_DD, MU_PAN, MU_MFALL, MU_MSUS
} MuKind;
/* MU_NOTE: a length in whole notes. MU_TIMES: to 1FRQ's ratio. MU_BLEND: from one sound to the next, 1 a step (white, pink, red).
 * MU_RANGE: the knob's row, whose text is the range of its delay lines' corners. */
typedef enum { MU_HZ, MU_MS, MU_DB, MU_PERCENT, MU_RATIO, MU_DEGREES, MU_NOTE, MU_TIMES, MU_OCT, MU_CENTS, MU_ST, MU_BLEND, MU_RANGE, MU_RAD, MU_BITS, MU_HITS } MuUnit;

/* Knobs not listed have no unit of their own: HPQ and LPQ, and what reads as a word or a ratio on the unit. BASE and WDTH are MU_BASE_KEY and MU_WDTH_KEY while the
 * filter's key tracking is on. DPTH and ADD have one only on PTCH, DPTH by its wave. Ids as the plug-in's parameters have them. */
enum { MU_ID_BASE = 16, MU_ID_DSND = 28, MU_ID_DBAS = 30, MU_ID_LFO = 32, MU_ID_LEVEL = 56, MU_ID_ASSIGN = 66 };
static MuKind mu_kind(int machine, int id) {
   static const uint8_t page[3][8] = {
      {MU_ATK, MU_HOLD, MU_ADEC, MU_ADEC, MU_DIST, MU_VOL, MU_PAN, MU_PORT},                  /* AMP */
      {MU_BASE, MU_WDTH, 0, 0, MU_ATK, MU_FDEC, MU_OFS, MU_OFS},                              /* FILT */
      {MU_EQF, MU_EQG, MU_SRR, 0, MU_DSND, MU_DFB, MU_HP, MU_DWID},                           /* EFX; DTIM's echo is the wrapper's */
   };
   if (id >= MU_ID_ASSIGN) return id < MU_ID_ASSIGN + 12 && (id - MU_ID_ASSIGN) % 3 == 2 ? MU_ADD : MU_NONE;   /* then PATTERN */
   if (id >= MU_ID_LFO) return id == MU_ID_LEVEL ? MU_VOL : id > MU_ID_LEVEL ? MU_NONE : id % 8 == 7 ? MU_DPTH : id % 8 == 6 ? MU_INTL : MU_NONE;
   if (id >= 8) return (MuKind)page[id / 8 - 1][id % 8];
   static const uint8_t kind[MT_MACHINES][8] = {
      {0, 0, 0, 0, 0, 0, 0, MU_TUNE},                                                         /* SIN */
      {MU_WIDE, MU_RED, 0, 0, 0, 0, 0, MU_TUNE},                                             /* NOIS: TUNE moves key tracking and PRCH */
      {MU_LIN, MU_UNIW, MU_LIN, 0, MU_SUBX, MU_LIN, MU_LIN, MU_TUNE},                         /* SAW: UNIX against UNIL */
      {MU_LIN, MU_UNIW_PULS, MU_LIN, MU_LIN, MU_PW, MU_PWAD, 0, MU_TUNE},                     /* PULS: PWRS reads ON and OFF */
      {0, 0, 0, MU_EWAVE, MU_PW, MU_MIX, MU_CHRW, MU_TUNE},                                   /* ENS: CHRL, CHRW */
      {0, MU_FINE, MU_ENV, MU_FBFM, 0, MU_OPER, MU_TONE, MU_TUNE},                            /* STAT */
      {0, MU_ENV, 0, MU_ENV, 0, MU_ENV, MU_TONE, MU_TUNE},                                    /* PAR */
      {0, MU_FEN, MU_OPER, MU_VEN, 0, MU_ENV, MU_FBFM, MU_TUNE},                              /* DYN */
      {0, 0, 0, 0, 0, 0, 0, MU_INP},                                                          /* THRU */
      {MU_DEC, MU_DAMP, MU_GATE, MU_MIX, MU_HP, MU_LP, 0, MU_INP},                            /* REVERB */
      {MU_DEL_CH, MU_DEP_CH, MU_SPD16, MU_MIX, MU_FB_CH, MU_WID_CH, MU_LP_CH, MU_INP},        /* CHORUS */
      {MU_FAST, MU_SLOW, MU_THRS, MU_MIX, MU_RAT, MU_GAIN, MU_FAST, MU_INP},                  /* DYNAMIX */
      {MU_RWAVE, MU_RING, 0, MU_RING, 0, 0, 0, MU_INP},                                       /* RINGMOD: EXT as MIX */
      {MU_CNTR, MU_DEP_PH, MU_SPD, MU_MIX, MU_FB_PH, MU_WID, 0, MU_INP},                      /* PHASER */
      {MU_DEL_FL, MU_DEP_FL, MU_SPD, MU_MIX, MU_FB_FL, MU_WID, 0, MU_INP},                    /* FLANGER */
      {MU_VOC1, MU_VOC2, 0, MU_VOIC, 0, MU_CLEN, MU_CVOL, MU_TUNE},                          /* VO-6 */
      {MU_SID_PW, MU_PWAD, 0, 0, 0, 0, MU_MFRQ, MU_TUNE},                                    /* SID */
      {0, MU_MIX, MU_WPM, 0, 0, MU_SFRQ, 0, MU_TUNE},                                        /* WAVE: WP as a share of the window */
      {MU_PTCH, MU_STRT, 0, 0, MU_RTRG, MU_RTIM},                                             /* BBOX */
      {0, MU_DMIX, 0, MU_DTIME, MU_BR, MU_WID_DD, MU_BR, MU_TUNE},                            /* DDRW */
      {0, 0, 0, 0, 0, MU_MIX, MU_CHRW, MU_TUNE},                                              /* DENS: ENS's chorus */
      {0},                                                                                    /* GND GND: no knobs */
   };
   return (MuKind)kind[machine][id];
}
/* The knob a value also depends on: DEP sweeps by a part of DEL, WDTH counts from BASE, DWID from DBAS, and a level typed for DSND keeps
 * its side. -1: none. (DPTH and ADD depend on their own DEST, the range.) */
static int mu_beside(MuKind kind) {
   if (kind == MU_CLEN || kind == MU_CVOL) return MV_CONS;
   if (kind == MU_SID_PW) return 0;   /* typing a duty cycle keeps the current half of the sweep */
   if (kind == MU_WID_DD) return 1;   /* MIX */
   return kind == MU_DEP_CH || kind == MU_DEP_FL || kind == MU_DEP_PH || kind == MU_FEN ? 0 : kind == MU_VEN ? 2 : kind == MU_WDTH ? MU_ID_BASE : kind == MU_DWID ? MU_ID_DBAS : kind == MU_DSND ? MU_ID_DSND : -1;
}
/* The step the DEC and REL of both envelopes are read at: what is past a whole one is the next one's. */
static int mu_step_up(int32_t w) { const int k = mf_hi(mf_rnd((mf_w(w) + mf_w(0x7fff)) >> 16)); return k < 0 ? 0 : k > 128 ? 128 : k; }
/* The step of a knob that is read in whole ones; 0 for the others. REVERB's DEC goes in steps of two. */
static int mu_step(MuKind kind, int32_t w, int32_t beside) {
   switch (kind) {
   case MU_FAST: case MU_SLOW: case MU_DEC: case MU_DAMP: case MU_HP: case MU_LP: case MU_LP_CH: case MU_ATK: case MU_PORT: case MU_EQG: case MU_TONE: return w >> 16;
   case MU_ADEC: case MU_FDEC: return mu_step_up(w);
   case MU_SRR: case MU_UNIW: case MU_WID_DD: return ms_hi(ms_rnd(ms_mpy(w, 0x80)));
   case MU_RTRG: return (w + 0x8000) >> 16;
   case MU_DTIME: return w <= 0x8000 ? 0 : 1 + (w >> 16);
   case MU_SFRQ: return w != 0;
   case MU_DWID: return md_sat(md_w(w) + md_w(beside)) >> 16;
   default: return 0;
   }
}
static MuUnit mu_unit(MuKind kind) {
   switch (kind) {
   case MU_SPD: case MU_SPD16: case MU_HP: case MU_LP: case MU_LP_CH: case MU_CNTR: return MU_HZ;
   case MU_EQF: case MU_SRR: case MU_DWID: case MU_PWAD: case MU_TONE: return MU_HZ;
   case MU_VOC1: case MU_VOC2: case MU_MFRQ: case MU_WPM: case MU_SFRQ: return MU_HZ;
   case MU_CVOL: case MU_PAN: case MU_MSUS: return MU_DB;
   case MU_VOIC: case MU_SID_PW: case MU_STRT: case MU_DMIX: return MU_PERCENT;
   case MU_PTCH: return MU_ST;
   case MU_RTRG: return MU_HITS;
   case MU_BR: return MU_BITS;
   case MU_WID_DD: return MU_CENTS;
   case MU_EQG: case MU_DSND: case MU_LIN: case MU_OPER: case MU_ENV: return MU_DB;   /* ENV above its centre: a time */
   case MU_DFB: case MU_PW: case MU_MIX: case MU_RING: case MU_WIDE: return MU_PERCENT;   /* and SUBX, below */
   case MU_INTL: case MU_DTIME: return MU_NOTE;
   case MU_RED: case MU_RWAVE: case MU_EWAVE: return MU_BLEND;
   case MU_DAMP: return MU_RANGE;
   case MU_FBFM: return MU_RAD;
   case MU_FEN: return MU_HZ;
   case MU_CHRW: case MU_VEN: return MU_DB;
   case MU_SUBX: return MU_PERCENT;
   case MU_DEP_PH: return MU_OCT;
   case MU_FINE: return MU_TIMES;
   case MU_TUNE: case MU_UNIW: case MU_UNIW_PULS: return MU_CENTS;
   case MU_DPTH: case MU_DPTH_UP: case MU_DPTH_DOWN: case MU_DPTH_RND: case MU_ADD: return MU_ST;
   case MU_FB_CH: case MU_FB_PH: case MU_FB_FL: return MU_PERCENT;
   case MU_INP: case MU_THRS: case MU_GAIN: return MU_DB;
   case MU_WID: case MU_WID_CH: return MU_DEGREES;
   case MU_RAT: return MU_RATIO;
   case MU_BASE: case MU_WDTH: return MU_HZ;
   case MU_DIST: case MU_VOL: return MU_DB;
   case MU_HOLD: case MU_PORT: return MU_NOTE;
   case MU_OFS: case MU_BASE_KEY: case MU_WDTH_KEY: return MU_OCT;
   default: return MU_MS;
   }
}

/* A sine LFO's rate word: SPD^2 x scale, cut off twice. */
static double mu_rate_hz(int32_t w, int32_t scale) {
   const int32_t rate = mp_sat(mp_mpy(mp_sat(mp_mpy(w, w)), scale));
   return rate / 8388608.0 * 44100 / (2 * 3.14159265358979323846);
}
/* Where y += c (x - y), so many times in a row, is 3 dB down; infinite if it nowhere is. */
static double mu_lowpass_hz(int32_t coef, int poles, double rate) {
   const double c = coef / 8388608.0, a = 1 - c, x = (1 + a * a - c * c * exp2(1.0 / poles)) / (2 * a);
   return x < -1 ? INFINITY : acos(x) * rate / (2 * 3.14159265358979323846);
}
/* PHASER's middle notch for the six stages' coefficient g. */
static double mu_notch(double g) { return acos(fmax(-1, fmin(1, -2 * g / (1 + g * g)))) * 22050 / 3.14159265358979323846; }
/* Where the first-order high-pass with the pole 1 - c is 3 dB below its top. */
static double mu_highpass_hz(int32_t coef) {
   const double a = 1 - coef / 8388608.0;
   return acos(2 * a / (1 + a * a)) * 44100 / (2 * 3.14159265358979323846);
}

/* The filter's positions, 128 an octave, without the envelope and the key: the high-pass at BASE, the low-pass WDTH above it.
 * The resonators go from 0 (3.64 Hz) to 0x63f (21 kHz). */
static mc_acc mu_base(int32_t w) {
   const mc_acc a = mc_rnd(mc_mpy(w, 0x800) - mc_w(0x80));
   return a >= mc_w(0x700) ? mc_w(0x700) : a;
}
static double mu_place_hz(int place) { return mc_omega(place < 0 ? 0 : place > 0x63f ? 0x63f : place) * 88200 / (2 * 3.14159265358979323846); }
/* With the key tracking a position is the note's pitch above: octaves above the machine's frequency. */
static double mu_place_oct(int place) { return place / 128.0 - 1; }
/* Blocks for a level multiplied by d and cut to 24 bits each block to reach a fraction of full scale. While it loses many LSBs a
 * block the cut takes another half on average; below that it is summed up over the levels at which it loses 1, 2, 3... of them. */
static double mu_fall_to(int32_t d, double fraction) {
   const double lose = 1 - d / 8388608.0, full = MF_ONE, low = fraction * MF_ONE;
   double blocks = 0, at = fmin(full, 200 / lose);
   if (full > at || at < low) blocks = log((full * lose + 0.5) / (fmax(at, low) * lose + 0.5)) / -log1p(-lose);
   for (int m = 1; m <= 200; ++m)
      if (m / lose > low && (m - 1) / lose < at) blocks += (fmin(at, m / lose) - fmax(low, (m - 1) / lose)) / m;
   return blocks;
}
static double mu_fall_blocks(int32_t d) { return mu_fall_to(d, 0.001); }

/* The samples a second SRR takes the sound down to, off at 0. A block's first one comes earlier than its step says, since the phase
 * carried over loses half its fraction, so they are up to 2.5% more. The phase ends in one cycle of at most 48 blocks, whatever it was. */
static double mu_srr_hz(int k) {
   if (k < 1) return INFINITY;
   const sr_acc step = sr_w(sr_step[k & 127]) >> 16;
   sr_acc p = 0, from = 0;
   int taken = 0, blocks = 0;
   for (int b = 0; b <= 200 && (b <= 100 || p != from); ++b) {
      if (b == 100) { from = p; taken = blocks = 0; }
      const int n = sr_hi(sr_rnd(sr_shl(sr_dmul(sr_gain[k & 127], sr_w(16) - p), 1) + sr_long(0x22, 0x7fffff))) - 0x22;
      p = sr_long(sr_hi(p + n * step), (uint32_t)((sr_lo(p) >> 1) + (uint32_t)n * (sr_lo(step) >> 1)) & 0x7fffff) - sr_w(16);
      taken += n;
      ++blocks;
   }
   return taken * 44100.0 / 16 / blocks;
}
/* What a change of word 30 is in semitones. */
static double mu_semitones(int32_t pmod) { return pmod / 65536.0 * 352 * 12 / 2048; }

/* DDRW waits until the fade reaches 0x7fff00 before accepting another wave.
 * The stored progress loses the low word at every block. TIME 0 ignores tempo. */
static double mu_fade_whole(int32_t w, int32_t tick) {
   const ms_acc a = ms_mpy(w <= 0x8000 ? 0x7eb852 : tick, dp_rate[w >> 16 & 127]);
   const int32_t step = ms_sat(ms_shl((ms_mpysu(0x21d10, ms_lo(a)) >> 24) + ms_mpy(0x21d10, ms_hi(a)), 11));
   return step > 0 ? ceil(0x7fff00 / (double)step) * 16 * tick / (44100.0 * 5760) : 0;
}

/* The two voices detune in opposite directions, most at the centre of MIX. */
static double mu_dd_cents(int32_t w, int32_t mix, int voice) {
   const int i = mu_step(MU_WID_DD, w, 0);
   const int32_t depth = 0x7fffff - abs(2 * mix - 0x800000);
   const int32_t delta = ms_sat(ms_mpy(depth, dp_ratio[voice][i] - 0x400000));
   return 1200 * log2(1 + delta / 4194304.0);
}

/* What word w does, in the unit of mu_unit. beside: the word of the knob mu_beside names; for DPTH and ADD their DEST's.
 * Infinite: GATE off, LP and WDTH open, SRR and DSND off, a decay that holds, a level at 0. 0: an LFO stands still, no HOLD, PORT off. */
static double mu_value(MuKind kind, int32_t w, int32_t beside) {
   const double t = w / 8388608.0;
   const int k = w >> 16, whole = (w + 0x8000) >> 16, range = (beside + 0x8000) >> 16 & 7;
   switch (kind) {
   case MU_VOC1: case MU_VOC2: {   /* vowel targets, before the consonant moves them. VO-6 runs these at 44.1 kHz */
      const int32_t f = kind == MU_VOC1 ? 0x3c0d29 + ms_sat(ms_mpy(0x1300a8, w)) : 0x49f427 + ms_sat(ms_mpy(0x19aa73, w));
      return mu_place_hz(ms_hi(ms_mpy(f, 0x614)) + 139) / 2;
   }
   case MU_VOIC: return 100 * (w >> 9) / 16384.0;   /* noise share of the source crossfade */
   case MU_CLEN: {   /* extra hold, also used to delay the vowel or its cut */
      const MvSetup *c = &mv_setup[mv_index(beside)];
      if (!c->hold_clen && !c->wait_clen && c->count != 2) return NAN;
      const int32_t q = ms_sat(ms_mpy(w, w));
      return ms_sat(ms_mpy(0x562, ms_sat(ms_mpy(q, q)))) * 16 / 44.1;
   }
   case MU_CVOL: {
      const MvSetup *c = &mv_setup[mv_index(beside)];
      if (!c->vol_cvol) return NAN;
      return 20 * log10(ms_sat(ms_w(c->vol) + ms_mpy(c->vol_cvol, w)) / 8388608.0);
   }
   case MU_SID_PW: return 100 * fabs(t - 0.5);   /* positive part of the signed phase above |2 PW|, with PWAD at rest */
   case MU_MFRQ: {
      const ms_acc a = dp_index_freq(ms_mpy(0x2000, w) + ms_w(0x800)) >> 18;
      return ms_sat(dp_lsr(dp_uu(ms_lo(a), 0xfd9fb3), 2)) * (12 * 44100.0 / 16777216);
   }
   case MU_WPM: return (w >> 10) * (44100.0 / 16 / 16777216);
   case MU_SFRQ: {   /* unlike MFRQ, sync resets the window on whole block boundaries */
      if (!w) return 0;
      const ms_acc f = dp_index_freq(ms_mpy(0x1a00, w) + ms_w(0x1000));
      const int blocks = ms_lo(dp_div(ms_w(0xac44), ms_sat(ms_shl(f, 12)), 17)) >> 4;
      return 44100.0 / 16 / (blocks ? blocks : 1);
   }
   case MU_PTCH: return (ms_hi(ms_mpy(0x2000, w)) - 4096) * (12.0 / 2048);   /* BBOX relative to PTCH 64 */
   case MU_STRT: return 50 * t;   /* half the scaled sample length, before the cut to whole words */
   case MU_RTRG: return whole >= 127 ? INFINITY : whole + 1;   /* initial hit included */
   case MU_RTIM: return ceil(8388608.0 / (0xc00 + ms_hi(ms_mpy(0x60000, w)))) * 16 / 44.1;
   case MU_DMIX: return 100 * ms_sat(ms_shl(ms_mpy(0x2a9296, w), 1)) / (double)0x547ae1;
   case MU_DTIME: return mu_fade_whole(w, beside);
   case MU_BR: {   /* the intermediate sample is an integer from -down to down-1 */
      MonoDdrw d;
      dd_bright(&d, w);
      return 1 + log2(d.x[0x31]);
   }
   case MU_WID_DD: return mu_dd_cents(w, beside, 2);
   case MU_PAN: {   /* channel gain difference, positive to the right */
      int32_t p[2];
      ms_pan(w, p);
      return p[0] <= 1 ? -INFINITY : p[1] <= 1 ? INFINITY : 20 * log10(p[0] / (double)p[1]);
   }
   /* MULTI ENV is squared at LEVEL. Its -60 dB point is -30 dB at the envelope,
    * and its sustain is already squared once in mk_env. */
   case MU_MFALL: return k < 127 ? mu_fall_to(-mf_decay[k], sqrt(0.001)) * 16 / 44.1 : INFINITY;
   case MU_MSUS: {
      const int32_t env = mc_sat(mc_mpy(w, w)), gain = mc_sat(mc_mpy(env, env));
      return gain ? 20 * log10(gain / 8388608.0) : -INFINITY;
   }
   case MU_INP: return w ? 40 * log10(2 * t) : -INFINITY;                                      /* x 4 INP^2 */
   case MU_SPD: return mu_rate_hz(w, 0x9566);
   case MU_SPD16: return mu_rate_hz(w, 0x956);
   case MU_FAST: return 0.25 * pow(200, k / 128.0);                                            /* to within -20 dB */
   case MU_SLOW: return 2.5 * pow(60, k / 128.0);
   case MU_THRS: return -(25 - 24 * t) * 10 * log10(2);                                        /* in octaves of power */
   case MU_RAT: return 1 / (1 - 2 * t * 0x3fc000 / 8388608.0);
   case MU_GAIN: return 20 * log10(1 + 255 * t * t);
   case MU_DEC: return 400 * pow(10, (w >> 17) / 63.0);                                        /* to -60 dB */
   case MU_GATE: {                                                                             /* GATE^2 / 4 blocks */
      const mr_acc hold = mr_mpy(w, w) >> 11;
      return hold > mr_w(0xfa0) ? INFINITY : mr_sat(hold) * 16 / 44.1;
   }
   case MU_HP: return mu_highpass_hz(mr_coef[k & 127]);
   case MU_LP: return mu_lowpass_hz(mr_coef[k & 127], 1, 44100);
   case MU_LP_CH: return mu_lowpass_hz(md_coef[k & 127], 1, 44100);
   case MU_DEL_CH: return (16 + 992 * t) / 44.1;
   case MU_DEL_FL: return (-mfl_target(w) - 1) / 44.1;                                         /* in whole samples */
   case MU_DEP_CH: return t * 992 * (beside / 8388608.0) / 44.1;                               /* of DEL beyond its 16 samples */
   case MU_DEP_FL: return t * (-mfl_target(beside) - 2) / 44.1;
   case MU_CNTR: return mu_notch(2 * t - 1);   /* the middle notch */
   case MU_DEP_PH: {   /* how far the middle notch sweeps, CNTR' +- DEP x (1 - |CNTR'|) */
      const double g = 2 * (beside / 8388608.0) - 1, span = t * (1 - fabs(g));
      return log2(mu_notch(g + span) / mu_notch(g - span));
   }
   case MU_MIX: case MU_WIDE: return 100 * t;
   case MU_DAMP: return w >> 17;   /* the row; its text, the corners */
   case MU_CHRW: return 20 * log10(1 - t / 2);   /* each side's chorus on the other */
   case MU_SUBX: {   /* every other impulse raised: % of the way to a saw an octave down (the plain ones gone) */
      const double up = ms_sat(ms_w(0x1d41d) + ms_mpy(w, 0x0ebe67)), base = 0x1d41d;
      return 100 * (up - base) / (up + base);
   }
   case MU_RED: case MU_RWAVE: return 2 * t;   /* white x 1/4 to pink to red; sine to triangle to square */
   case MU_EWAVE: return fmin(1, w / (double)0x7f0000);   /* saw to pulse */
   case MU_FBFM: return 2 * 3.14159265358979323846 * (w >> 11) / 8192;   /* the phase the operator's own sample moves it by */
   case MU_FEN: {   /* where the envelope starts operator 1's frequency, in the first block, x 1FRQ's ratio */
      mf_acc b = mf_w(w) - mf_w(0x400000);
      if (b < 0) b >>= 1;
      const int32_t env = mf_sat(mf_mpy(mf_sat(b < 0 ? -b : b), mf_sat(b)));
      const int32_t r1 = beside > 0x7effff ? MF_ONE : beside;
      return (double)(mf_mpy(-mf_dyn_rate(w), env) >> 12) * 2 * r1 / 8388608.0 * 88200 / (8192.0 * 16777216);
   }
   case MU_VEN: {   /* the level operator 1 starts at, in the first block, as 1VOL's text: 1VOL is beside */
      const mf_acc a = mf_w(w) - mf_w(0x400000);
      const int32_t x = mf_sat(mf_mpy(mf_sat(a), beside)), env = mf_sat(mf_shl(a < 0 ? mf_w(x) : a, 2));
      const mf_acc ve = mf_mpy(-mf_dyn_rate(w), env), above = mf_w(beside) + ve - mf_w(0x400000);
      const int32_t g = mf_sat(mf_shl(mf_mpy(beside, beside) + mf_w(mf_sat(ve)), 2));
      const double level = fabs(g / 8388608.0) * (1 + (above > 0 ? mf_sat(above) : 0) / 524288.0);
      return level > 0 ? 20 * log10(level) : -INFINITY;
   }
   case MU_RING: return w <= 0 ? 0 : 100 * fmin(1, w / (double)0x7f0000);   /* the carrier at MIX, the input itself at 127/128 - MIX */
   case MU_INTL: return w >> 6 ? 2.0 * 96 * ((double)0x78f00000 / (w >> 6) + beside) / (44100.0 * 5760) : 0;   /* on and off once: the main OS's timer,
      every other frame, takes a step more at each turn; beside: the tick, 24 x BPM */
   case MU_FB_CH: return -100 * (t + 0xfd71 / 8388608.0);
   case MU_FB_PH: return 100 * (2 * t - 1);
   case MU_FB_FL: return 99 * fmax(-1, fmin(1, (128 * t - 64) / 63));
   case MU_WID: return (w >> 12) * 180.0 / 2048;                                               /* both sides turn by half of it */
   case MU_WID_CH: return (w >> 12) * 90.0 / 2048;                                             /* only the right one */
   case MU_ATK: return ceil(8388608.0 / mf_attack[k & 127]) * 16 / 44.1;                       /* to full, from nothing */
   case MU_ADEC: { const int s = mu_step_up(w); return s < 127 ? mu_fall_blocks(-mf_decay[s]) * 16 / 44.1 : s > 127 ? 0 : INFINITY; }   /* to -60 dB */
   case MU_FDEC: { const int32_t fall = mt_fdecay[mu_step_up(w)]; return fall ? ceil((double)MF_ONE / fall) * 16 / 44.1 : INFINITY; }    /* to nothing */
   case MU_HOLD: return w < 0x10000 ? 0 : t;                                                   /* HOLD / 32 beats */
   case MU_PORT: return k ? 1073741824.0 * 16 / (mf_port[k & 127] * 24.0 * 44100 * 60) / 4 : 0;   /* any interval takes as long */
   case MU_VOL: return w ? 40 * log10(t) : -INFINITY;                                          /* its square */
   case MU_DIST: {   /* into the filter below the centre, into the clipper above */
      const int32_t twice = mc_sat(mc_w(w) * 2), over = w < 0x400000 ? 0 : mc_sat(mc_w(w) * 2 - mc_w(0x800000));
      const double post = mc_sat(mc_mpy(0x7deccd, mc_sat(mc_mpy(over, over))) + mc_w(0x021333));
      return 20 * log10(mc_drive[twice >> 15] / (double)mc_drive[255] * post / 0x021333);
   }
   case MU_OFS: return mt_depth(w) / 8388608.0 * 14;                                           /* 0x700 positions */
   case MU_BASE: return mu_place_hz(mc_hi(mu_base(w)));
   case MU_BASE_KEY: return mu_place_oct(mc_hi(mu_base(w)));
   case MU_WDTH: case MU_WDTH_KEY: {
      const int place = mc_hi(mu_base(beside) + mc_mpy(w, 0x800)), lowest = kind == MU_WDTH ? 0 : 21;   /* note 0 */
      return place + lowest >= 0x63f ? INFINITY : kind == MU_WDTH ? mu_place_hz(place) : mu_place_oct(place);
   }
   case MU_EQF: return mc_omega(mc_hi(mc_mpy(w, 0x4af)) + 527) * 44100 / (2 * 3.14159265358979323846);
   case MU_EQG: return 20 * log10((mc_eq_dry[k & 127] - mc_eq_ap[k & 127]) / (double)mc_eq_dry[63]);   /* at EQF, where the all-pass inverts */
   case MU_SRR: return mu_srr_hz(mu_step(kind, w, 0));
   case MU_DSND: return w == 0x400000 ? -INFINITY : fmin(0, 40 * log10(fabs(2 * t - 1)));
   case MU_DFB: return 200 * t;
   case MU_DWID: return mu_lowpass_hz(md_coef[mu_step(kind, w, beside) & 127], 1, 44100);
   case MU_DPTH: case MU_DPTH_UP: return mu_semitones(mf_lfo_pitch(whole, range));               /* at the wave's peak */
   case MU_DPTH_DOWN: return -mu_semitones(mf_lfo_pitch(whole, range));
   case MU_DPTH_RND: return mu_semitones(mf_lfo_pitch(whole, range)) / 2;                        /* RND's steps go half as far */
   case MU_ADD: return mu_semitones(mf_add_mod(64 << 16, mt_assign_value(127, 0, range, whole - 64)) - (64 << 16));   /* at velocity or key 127 */
   case MU_TUNE: return 0x2ab * (t - 0.5) * 1200 / 2048;
   case MU_LIN: return w ? 20 * log10(t) : -INFINITY;
   case MU_UNIW: return -1200 * log2(1 - (mu_step(kind, w, 0) & 127) / 4096.0);                  /* the one above; mu_text adds the one below */
   case MU_UNIW_PULS: return -1200 * log2(1 - t / 64);
   case MU_PW: return 100 * (0x147ae + t * 0x7d70a4) / 8388608;
   case MU_PWAD: return (w >> 9) * (44100.0 / 16 / 16777216);                                    /* up and down again */
   case MU_FINE: return 1 + (t - 0.5) / 2;
   case MU_ENV: case MU_OPER: {
      const int32_t e = mf_above(w), e2 = mf_sat(mf_mpy(e, e));
      if (kind == MU_ENV && e) return mu_fall_blocks(mf_sat(mf_w(MF_ONE) - mf_mpy(e2, e2))) * 16 / 44.1;   /* to -60 dB */
      if (kind == MU_OPER && e) return 20 * log10(1 + e / 524288.0);   /* plus 16 x e times the sample before, louder up to +19 dB */
      return w ? fmin(0, 40 * log10(2 * t)) : -INFINITY;                                         /* its square x 4 */
   }
   case MU_TONE: return mu_lowpass_hz(mf_tone[k & 127], 2, 88200);                               /* the operator's and the sum's, at twice the rate */
   default: return 0;
   }
}

/* ---- as texts ---------------------------------------------------------------- */

#define MU_MINUS "\xe2\x88\x92"
#define MU_PLUSMINUS "\xc2\xb1"
#define MU_DEGREE "\xc2\xb0"
#define MU_CROSS "\xc3\x97"

/* Three digits of a number that is not negative. */
static void mu_digits(double x, const char *unit, char *out, size_t cap) {
   snprintf(out, cap, "%.*f%s", x < 0.005 || x >= 99.95 ? 0 : x < 9.995 ? 2 : 1, x, unit);
}
/* Cents, one decimal below ten, without their unit. */
static void mu_cents(double x, char out[16]) { snprintf(out, 16, "%.*f", x >= 0.05 && x < 9.95, x); }
static void mu_text(MuKind kind, double x, char *out, size_t cap) {
   const bool rate = kind == MU_SPD || kind == MU_SPD16 || kind == MU_PWAD || kind == MU_WPM;
   const char *sign = x < 0 ? MU_MINUS : "+";
   char t[32];
   if (isnan(x)) { snprintf(out, cap, "unused"); return; }   /* VO-6: depends on CONS */
   switch (mu_unit(kind)) {
   case MU_HZ:
      if (kind == MU_SFRQ && !x) snprintf(out, cap, "off");
      else if (kind == MU_FEN) {   /* up or down */
         if (fabs(x) >= 999.5) mu_digits(fabs(x) / 1000, " kHz", t, sizeof t); else mu_digits(fabs(x), " Hz", t, sizeof t);
         snprintf(out, cap, "%s%s", fabs(x) < 0.005 ? "" : sign, t);
      } else if (rate && !(x > 0)) snprintf(out, cap, "stopped");
      else if (isinf(x)) snprintf(out, cap, kind == MU_SRR ? "off" : "open");
      else if (rate && x < 0.0995) mu_digits(1 / x, " s", out, cap);   /* slower, its period says more */
      else if (x >= 999.5) mu_digits(x / 1000, " kHz", out, cap);
      else mu_digits(x, " Hz", out, cap);
      break;
   case MU_MS:
      if (isinf(x)) { snprintf(out, cap, kind == MU_GATE ? "off" : "holds"); break; }
      if (x >= 999.5) mu_digits(x / 1000, " s", t, sizeof t);
      else if (kind == MU_SLOW) snprintf(t, sizeof t, "%.*f ms rise", x < 9.95, x);   /* only while the gain's target rises */
      else mu_digits(x, " ms", t, sizeof t);
      snprintf(out, cap, "%s%s", kind == MU_DEP_CH || kind == MU_DEP_FL ? MU_PLUSMINUS : "", t);
      break;
   case MU_DB:
      if (kind == MU_PAN) {
         if (isinf(x)) snprintf(out, cap, "%s", x < 0 ? "left" : "right");
         else if (fabs(x) < 0.05) snprintf(out, cap, "center");
         else snprintf(out, cap, "%c %.1f dB", x < 0 ? 'L' : 'R', fabs(x));
      } else if (kind == MU_ENV && x > 0) mu_digits(x < 999.5 ? x : x / 1000, x < 999.5 ? " ms" : " s", out, cap);
      else if (isinf(x)) snprintf(out, cap, kind == MU_DSND ? "off" : MU_MINUS "\xe2\x88\x9e dB");
      else snprintf(out, cap, "%s%.1f dB", fabs(x) < 0.05 ? "" : sign, fabs(x));
      break;
   case MU_PERCENT:
      if (kind == MU_VOIC) snprintf(out, cap, "%.1f%% noise", x);
      else snprintf(out, cap, "%s%.*f%%", fabs(x) >= 0.05 && (kind == MU_FB_CH || kind == MU_FB_PH || kind == MU_FB_FL) ? sign : "", fabs(x) < 99.95, fabs(x));
      break;
   case MU_BITS: snprintf(out, cap, "%.*f bits", fabs(x - round(x)) >= 0.05, x); break;
   case MU_HITS:
      if (isinf(x)) snprintf(out, cap, "loop");
      else snprintf(out, cap, "%.0f hit%s", x, x == 1 ? "" : "s");
      break;
   case MU_RATIO: mu_digits(x, ":1", out, cap); break;
   case MU_DEGREES: snprintf(out, cap, "%.0f" MU_DEGREE, x); break;
   case MU_TIMES: snprintf(out, cap, MU_CROSS "%.3f", x); break;
   case MU_ST:
      if (kind == MU_DPTH || kind == MU_DPTH_RND) sign = MU_PLUSMINUS;
      if (fabs(x) < 0.995) {
         mu_cents(fabs(100 * x), t);
         snprintf(out, cap, "%s%s ct", fabs(100 * x) < 0.05 ? "" : sign, t);
      } else {
         mu_digits(fabs(x), " st", t, sizeof t);
         snprintf(out, cap, "%s%s", sign, t);
      }
      break;
   case MU_CENTS: {
      char down[16];
      mu_cents(fabs(x), t);
      mu_cents(1200 * log2(2 - exp2(-x / 1200)), down);   /* SAW's other: as much longer a period as this one's is shorter */
      if (kind == MU_UNIW && x >= 9.95) snprintf(out, cap, MU_MINUS "%s/+%s ct", down, t);
      else snprintf(out, cap, "%s%s ct", fabs(x) < 0.05 ? "" : kind == MU_TUNE ? sign : MU_PLUSMINUS, t);
      break;
   }
   case MU_OCT:
      if (isinf(x)) { snprintf(out, cap, "open"); break; }
      mu_digits(fabs(x), " oct", t, sizeof t);
      snprintf(out, cap, "%s%s", fabs(x) < 0.005 || kind == MU_DEP_PH ? "" : sign, t);   /* DEP's is a span */
      break;
   case MU_NOTE: snprintf(out, cap, "%s", ""); break;   /* it takes the host's bar and tempo to say it */
   case MU_BLEND: {
      static const char *const word[3][3] = {{"white", "pink", "red"}, {"sine", "tri", "sqr"}, {"saw", "pulse", ""}};
      const char *const *w = word[kind == MU_RED ? 0 : kind == MU_RWAVE ? 1 : 2];
      const int i = (int)floor(x + 0.005), pct = (int)lrint(100 * (x - i));
      if (pct <= 0) snprintf(out, cap, "%s", w[i]);
      else snprintf(out, cap, "%s %d%%", w[i + 1], pct);
      break;
   }
   case MU_RANGE: {   /* the longest line's corner to the shortest's */
      const int r = (int)x & 63;
      const double lo = mu_lowpass_hz(mr_damp[r][0], 1, 44100), hi = mu_lowpass_hz(mr_damp[r][4], 1, 44100);
      char a[16], b[16];
      if (isinf(lo)) { snprintf(out, cap, "open"); break; }
      snprintf(a, sizeof a, lo < 999.5 ? "%.0f" : hi < 9950 && !isinf(hi) ? "%.1f" : "%.1fk", lo < 999.5 ? lo : lo / 1000);
      if (isinf(hi)) snprintf(b, sizeof b, "open");
      else snprintf(b, sizeof b, hi < 999.5 ? "%.0f Hz" : hi < 9950 ? "%.1fk" : "%.0fk", hi < 999.5 ? hi : hi / 1000);
      snprintf(out, cap, "%s" "\xe2\x80\x93" "%s", a, b);
      break;
   }
   case MU_RAD: snprintf(out, cap, "%.2f rad", x); break;
   }
}
/* DDRW's lower interval depends on MIX as well as the upper interval.
 * The small spacing near zero fits better as a single signed pair. */
static void mu_dd_text(int32_t w, int32_t mix, char *out, size_t cap) {
   const double up = mu_dd_cents(w, mix, 2), down = -mu_dd_cents(w, mix, 1);
   if (up < 9.95) { mu_text(MU_WID_DD, up, out, cap); return; }
   snprintf(out, cap, MU_MINUS "%.0f/+%.0f ct", down, up);
}
/* A text with a unit, as typed: "8 Hz", "1.2k", "250 ms", "-20 dB", "35%", "2:1", "90 deg", "x2", "-12 st", "20 ct", "2 oct". Its value in the knob's unit. */
static bool mu_read(MuKind kind, const char *text, double *x) {
   char t[48];
   size_t n = 0;
   if (mu_unit(kind) == MU_CENTS && strchr(text, '/')) text = strchr(text, '/') + 1;   /* UNIW's two: the one above */
   while (*text == ' ') ++text;
   if (kind == MU_PAN && (*text == 'L' || *text == 'l' || *text == 'R' || *text == 'r')) {
      if (*text == 'L' || *text == 'l') t[n++] = '-';
      for (++text; *text == ' '; ++text) {}
   }
   if (!strncmp(text, MU_PLUSMINUS, 2)) text += 2;
   if (!strncmp(text, MU_MINUS, 3)) { t[n++] = '-'; text += 3; }
   bool times = false;
   const bool ratio = mu_unit(kind) == MU_TIMES || kind == MU_BASE_KEY || kind == MU_WDTH_KEY;   /* BASE and WDTH also as times the note */
   if (ratio) {   /* "x2" as "2x" */
      const size_t cross = !strncmp(text, MU_CROSS, 2) ? 2 : *text == 'x' || *text == 'X';
      text += cross;
      times = cross > 0;
   }
   if (strlen(text) >= sizeof t - n) return false;
   strcpy(t + n, text);
   for (n = strlen(t); n && t[n - 1] == ' '; --n) t[n - 1] = 0;
   char *unit = NULL;
   *x = strtod(t, &unit);
   if (unit == t || !isfinite(*x)) return false;
   while (*unit == ' ') ++unit;
   const bool ms = !strcasecmp(unit, "ms"), s = !strcasecmp(unit, "s");
   switch (mu_unit(kind)) {
   case MU_HZ:
      if ((kind == MU_SPD || kind == MU_SPD16 || kind == MU_PWAD || kind == MU_WPM) && (ms || s) && *x > 0) { *x = (ms ? 1000 : 1) / *x; return true; }   /* its period */
      if (!strcasecmp(unit, "khz") || !strcasecmp(unit, "k")) { *x *= 1000; return true; }
      return !strcasecmp(unit, "hz");
   case MU_MS:
      if (s) *x *= 1000;
      return ms || s || (kind == MU_SLOW && !strcasecmp(unit, "ms rise"));
   case MU_DB:
      if (kind == MU_ENV && (ms || s)) { *x *= s ? 1000 : 1; return *x > 0; }
      return !strcasecmp(unit, "db") && !(kind == MU_ENV && *x > 0);
   case MU_PERCENT: return !strcmp(unit, "%") || (kind == MU_VOIC && !strcasecmp(unit, "% noise"));
   case MU_BITS: return !strcasecmp(unit, "bit") || !strcasecmp(unit, "bits");
   case MU_HITS: return !strcasecmp(unit, "hit") || !strcasecmp(unit, "hits");
   case MU_RATIO: return !strcmp(unit, ":1");
   case MU_DEGREES: return !strcmp(unit, MU_DEGREE) || !strcasecmp(unit, "deg");
   case MU_TIMES:
      if (times) return !*unit;
      if (!strcasecmp(unit, "st")) { *x = exp2(*x / 12); return true; }
      if (!strcasecmp(unit, "oct")) { *x = exp2(*x); return true; }
      return !strcasecmp(unit, "x") || !strcmp(unit, MU_CROSS);
   case MU_OCT:
      if (ratio && (times ? !*unit : !strcasecmp(unit, "x") || !strcmp(unit, MU_CROSS))) { *x = log2(*x); return !isnan(*x) && !isinf(*x); }
      if (times) return false;
      if (!strcasecmp(unit, "st")) { *x /= 12; return true; }
      return !strcasecmp(unit, "oct");
   case MU_CENTS: case MU_ST: {
      const double ct = !strcasecmp(unit, "ct") || !strcasecmp(unit, "cent") || !strcasecmp(unit, "cents") ? 1 : !strcasecmp(unit, "st") ? 100 : !strcasecmp(unit, "oct") ? 1200 : 0;
      *x *= mu_unit(kind) == MU_ST ? ct / 100 : ct;
      if (mu_unit(kind) == MU_ST && kind != MU_ADD && kind != MU_PTCH) *x = kind == MU_DPTH_DOWN ? -fabs(*x) : fabs(*x);   /* DPTH has no sign of its own */
      return ct > 0;
   }
   case MU_NOTE: case MU_BLEND: case MU_RANGE: return false;
   case MU_RAD: return !strcasecmp(unit, "rad");
   }
   return false;
}
static int32_t mu_word(double v) { return (int32_t)lrint(fmax(0, fmin(127, v)) * 65536); }
/* The knob's value that does x, in tenths: the nearest, of equal ones the lowest or whole. False: further than the knob goes. */
static bool mu_find(MuKind kind, double x, int32_t beside, double *v) {
   const MuUnit unit = mu_unit(kind);
   double best = INFINITY, lo = INFINITY, hi = -INFINITY;
   int at = 0;
   for (int k = 0; k <= 1270; ++k) {
      const double y = mu_value(kind, mu_word(k / 10.0), beside), gap = fabs(y - x);
      if (!isfinite(y) || (unit == MU_NOTE && !(y > 0))) continue;
      if (kind == MU_SID_PW && ((k < 640 && beside > 0x400000) || (k > 640 && beside <= 0x400000))) continue;
      if (kind == MU_ENV && (x > 0) != (y > 0)) continue;   /* a time, or a level */
      if (kind == MU_DSND && (k >= 640) != (beside >= 0x400000)) continue;
      lo = fmin(lo, y);
      hi = fmax(hi, y);
      if (gap < best * (1 - 1e-9)) { best = gap; at = k; }
   }
   const double slack = 0.02 * fabs(x) + (unit == MU_NOTE || unit == MU_TIMES ? 0 : unit == MU_DB ? 0.3 : 0.06);   /* what a text's rounding takes, and "0 dB" for the top */
   if (x < lo - slack || x > hi + slack) return false;
   *v = at / 10.0;
   char near[32], whole[32];   /* a whole value beside it that reads the same is the one meant */
   mu_text(kind, mu_value(kind, mu_word(*v), beside), near, sizeof near);
   for (int k = (at + 5) / 10, n = 0; n < 2 && unit != MU_NOTE; ++n, k = at / 10 + (at % 10 < 5)) {   /* the nearer one first */
      mu_text(kind, mu_value(kind, mu_word(k), beside), whole, sizeof whole);
      if (!strcmp(near, whole)) { *v = k; break; }
   }
   return true;
}
/* As typed, with a unit or a word. False: no such text, or out of reach. Not MU_NOTE's. */
static bool mu_typed(MuKind kind, const char *text, int32_t beside, double *v) {
   double x = 0;
   if (kind == MU_PAN && (!strcasecmp(text, "center") || !strcasecmp(text, "centre") || !strcasecmp(text, "0 dB"))) { *v = 64; return true; }
   if (kind == MU_SID_PW) {
      if (!mu_read(kind, text, &x) || x < 0 || x > 50) return false;
      return mu_find(kind, x, x > 49.21875 ? 0 : beside, v);
   }
   const bool every = mu_unit(kind) == MU_BLEND || mu_unit(kind) == MU_RANGE;   /* their texts are words: any step's may be typed */
   for (int k = 0; k <= 127; k += every ? 1 : k ? 63 : 64) {   /* else the ends that are words: "stopped", "off", "open", "holds"; DSND is off in the middle */
      char t[32];
      if (!every && (k == 64) != (kind == MU_DSND)) continue;
      mu_text(kind, mu_value(kind, k << 16, beside), t, sizeof t);
      if (!strcasecmp(text, t) && strcmp(t, "unused")) { *v = k; return true; }
   }
   return mu_read(kind, text, &x) && mu_find(kind, x, beside, v);
}

#endif
