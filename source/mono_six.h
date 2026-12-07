/* mono_six.h - what lies between a Monomachine's tracks.
 *
 * The unit has two DSPs of three tracks each. Kernel B runs tracks 1-3 into
 * its three bus buffers (AB, CD, EF), cleared at each block, and sends them
 * to kernel A with its aux buffer (track 3's output) and each track's mono
 * sum. Kernel A's tracks 4-6 add to what B sent; A then applies AB=MIX or
 * 6xMONO and plays the buses.
 *
 * Per track (P:$113-$131, $2ed-$31f, $143-$218, $b3e-$b49 in kernel A):
 *   - the input: the aux buffer (word 37 bit 4), which holds the track before's
 *     output (NEIBOR) or, with bits 6/7, a copy of the ADC; else a bus buffer
 *     (bits 12/13, else EF) as it stands when the track runs;
 *   - the output is written to the aux buffer and added to the buses of bits
 *     0-2, each sum through the 24-bit limiter; with bit 3 and that bus's
 *     bit 12-14 it replaces the bus instead (an insert).
 *
 * mk_block is one kernel's block; m6_block joins the two as the DMA link does.
 * The tracks are the caller's: a kernel holds only what lies between them.
 * C99. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_SIX_H
#define MONO_SIX_H

#include "mono_track.h"

#define MK_TRACKS 3
#define MK_BUS (2 * MT_FRAMES)   /* a bus buffer: 16 frames, L/R interleaved */

enum { MK_OUT_AB = 1, MK_OUT_CD = 2, MK_OUT_EF = 4, MK_BUS_IN = 8, MK_AUX_IN = 0x10, MK_ADC_L = 0x40, MK_ADC_R = 0x80,
       MK_AB_MIX = 0x100, MK_6_MONO = 0x400, MK_BUS_AB = 0x1000, MK_BUS_CD = 0x2000, MK_BUS_EF = 0x4000 };

typedef struct {
   MonoTrack *track[MK_TRACKS];
   int rings, at;                 /* the aux buffers: three in kernel A, two in B, the next one each block */
   int32_t aux[3][MK_BUS];
   int32_t y62[32];               /* Y:$62.., the kernel's scratch the last delay pass left: the next track's AMP reads it */
   int32_t yad[3];                /* Y:$ad..$af, which only RINGMOD and FLANGER write: a stereo track's AMP reads them */
   int32_t env, stage;            /* MULTI ENV: its level Y:$4ff and stage X:$500 */
   int32_t peak[MK_TRACKS][2];    /* Mono Extra: each track's output in the last block, for its meter: the largest sample, */
   uint64_t sq[MK_TRACKS][2];     /* and the sum of the squares of the samples >> 8 */
} MonoKernel;

static void mk_reset(MonoKernel *k, int rings, MonoTrack *const track[MK_TRACKS]) {
   memset(k, 0, sizeof *k);
   k->rings = rings;
   memcpy(k->track, track, sizeof k->track);
}

/* MULTI ENV (P:$4a8), one more envelope over a kernel's three tracks: LEVEL
 * multiplies by its square. Only the first track runs it, from its own words:
 * 33 is a command (1 attack, 2 release) that becomes the stage, 24-27 are ATK,
 * DEC, SUS and REL, read through the AMP envelope's tables. Any other stage,
 * the one at power-on too, holds it at full. */
static void mk_env(MonoKernel *k, const int32_t *w) {
   if (w[W_MCMD]) k->stage = w[W_MCMD];
   if (k->stage == 1) {
      const mc_acc a = mc_w(k->env) + mc_w(mf_attack[(w[W_MATK] >> 16) & 127]);
      k->env = mc_sat(a);
      if (a >> 47 != 0 && a >> 47 != -1) k->stage = 4;   /* past full: decay */
   } else if (k->stage == 4) {
      const mc_acc a = -mc_mpy(k->env, mf_decay[(w[W_MDEC] >> 16) & 127]);
      if (a > mc_mpy(w[W_MSUS], w[W_MSUS])) k->env = mc_sat(a);
      else k->stage = 5;                                  /* sustain, from the next block */
   } else if (k->stage == 5) k->env = mc_sat(mc_mpy(w[W_MSUS], w[W_MSUS]));
   else if (k->stage == 2) k->env = mc_sat(-mc_mpy(k->env, mf_decay[(w[W_MREL] >> 16) & 127]));
   else k->env = MC_ONE;
}

/* One block of three tracks. w: their block words. adc: 16 ADC frames, L/R.
 * bus: AB, CD, EF as they stand (B: zeros; A: what B sent), then with these
 * tracks. mono: 16 words a track, its (L + R) / 2. */
static void mk_block(MonoKernel *k, const int32_t w[MK_TRACKS][MT_WORDS], const int32_t *adc,
                     int32_t bus[3][MK_BUS], int32_t mono[MK_TRACKS * MT_FRAMES]) {
   int32_t *aux = k->aux[k->at];
   mk_env(k, w[0]);
   for (int n = 0; n < MK_TRACKS; ++n) {
      MonoTrack *t = k->track[n];
      const uint32_t r = (uint32_t)w[n][W_ROUTE];
      if (r & (MK_ADC_L | MK_ADC_R))   /* P:$2ed: one side to both, or both */
         for (int i = 0; i < MK_BUS; ++i)
            aux[i] = adc[(r & MK_ADC_L) && (r & MK_ADC_R) ? i : (i & ~1) | (r & MK_ADC_R ? 1 : 0)];
      const int32_t *src = r & MK_AUX_IN ? aux : bus[r & MK_BUS_AB ? 0 : r & MK_BUS_CD ? 1 : 2];
      for (int i = 0; i < MT_FRAMES; ++i) { t->in[0][i] = src[2 * i]; t->in[1][i] = src[2 * i + 1]; }

      int32_t out[2][MT_FRAMES];
      memcpy(t->delay.y62, k->y62, sizeof k->y62);
      memcpy(t->yad, k->yad, sizeof k->yad);
      t->fade = k->env;
      t->neighbour = n ? k->track[n - 1]->pitch : 0;   /* X:(r6-1): the track before wrote its pitch there in this block */
      mt_block(t, w[n], out);
      for (int c = 0; c < 2; ++c) {   /* Mono Extra: the track's level, for its meter */
         int32_t pk = 0;
         uint64_t sq = 0;
         for (int i = 0; i < MT_FRAMES; ++i) {
            const int32_t a = out[c][i] < 0 ? -out[c][i] : out[c][i];
            if (a > pk) pk = a;
            sq += (uint64_t)((int64_t)(a >> 8) * (a >> 8));
         }
         k->peak[n][c] = pk;
         k->sq[n][c] = sq;
      }
      memcpy(k->y62, t->delay.y62, sizeof k->y62);
      if (t->none) {}   /* no machine yet: nothing writes them */
      else if (t->machine == MT_RINGMOD) memcpy(k->yad, t->ringmod.yad, sizeof k->yad);
      else if (t->machine == MT_FLANGER) memcpy(k->yad, t->flanger.yad, sizeof k->yad);
      else if (t->machine == MT_SID) memcpy(k->yad, t->sid.yad, sizeof k->yad);   /* Mono Extra: SID's samples lie over them too */
      memcpy(mono + n * MT_FRAMES, t->mono, sizeof t->mono);
      for (int i = 0; i < MT_FRAMES; ++i) { aux[2 * i] = out[0][i]; aux[2 * i + 1] = out[1][i]; }

      for (int b = 0; b < 3; ++b) {   /* P:$143 */
         if (!(r & (1u << b))) continue;
         if ((r & MK_BUS_IN) && (r & (MK_BUS_AB << b))) memcpy(bus[b], aux, sizeof bus[b]);
         else for (int i = 0; i < MK_BUS; ++i) bus[b][i] = mc_sat(mc_w(bus[b][i]) + mc_w(aux[i]));
      }
   }
   k->at = (k->at + 1) % k->rings;
}

/* Kernel A's end of block (P:$1a3), by its last track's word 37. bmono: B's
 * three mono sums, mono: A's. */
static void mk_modes(uint32_t route, int32_t bus[3][MK_BUS], const int32_t *bmono, const int32_t *mono) {
   if (route & MK_AB_MIX) {   /* AB + CD + EF, each x (1 - 2^-23) */
      for (int i = 0; i < MK_BUS; ++i)
         bus[0][i] = mc_sat(mc_mpy(0x7fffff, bus[0][i]) + mc_mpy(0x7fffff, bus[1][i]) + mc_mpy(0x7fffff, bus[2][i]));
   } else if (route & MK_6_MONO) {   /* a track an output: A-C are B's tracks, D-F are A's */
      for (int i = 0; i < MT_FRAMES; ++i) {
         bus[0][2 * i] = bmono[i];
         bus[0][2 * i + 1] = bmono[MT_FRAMES + i];
         bus[1][2 * i] = bmono[2 * MT_FRAMES + i];
         bus[1][2 * i + 1] = mono[i];
         bus[2][2 * i] = mono[MT_FRAMES + i];
         bus[2][2 * i + 1] = mono[2 * MT_FRAMES + i];
      }
   }
}

/* ---- the two kernels joined ---------------------------------------------------
 * Read from the kernels' DMA set-up (the lab's kernel harness has no second
 * DSP; the whole emulated unit has): A, after its first track, toggles a port
 * C pin and arms a DMA from its serial receiver into the bus buffers and the
 * aux buffer of its NEXT block (four rows of 32 words), then into the mono
 * buffer its 6xMONO reads at the end of THIS block (P:$189, $259). B waits
 * for that pin, sends the block it has just finished (buses, aux buffer, then
 * mono sums; P:$193, $211) and starts its next one. So B's buses reach the
 * outputs two blocks after A's of the same block words, track 3 reaches track
 * 4 as late, and B's mono sums come one block after.
 * How the main CPU times the two DSPs' block words is not known. */
typedef struct {
   MonoKernel b, a;                         /* tracks 1-3, tracks 4-6 */
   int32_t sent[2][3][MK_BUS];              /* B's buses of the last block and of the one before */
   int32_t aux[2][MK_BUS];                  /* and its aux buffer, track 3's output: the DMA's fourth row (B P:$19b, A P:$197) */
   int32_t bmono[MK_TRACKS * MT_FRAMES];    /* B's mono sums of the last block */
} MonoSix;

static void m6_reset(MonoSix *s, MonoTrack *const track[2 * MK_TRACKS]) {
   memset(s, 0, sizeof *s);
   mk_reset(&s->b, 2, track);
   mk_reset(&s->a, 3, track + MK_TRACKS);
}

/* One block of all six tracks. bus: the outputs A/B, C/D, E/F. */
static void m6_block(MonoSix *s, const int32_t w[2 * MK_TRACKS][MT_WORDS], const int32_t *adc, int32_t bus[3][MK_BUS]) {
   int32_t mono[MK_TRACKS * MT_FRAMES];
   memcpy(bus, s->sent[1], sizeof s->sent[1]);
   memcpy(s->a.aux[s->a.at], s->aux[1], sizeof s->aux[1]);   /* so track 4's NEIBOR is track 3, as late as B's buses */
   mk_block(&s->a, w + MK_TRACKS, adc, bus, mono);
   mk_modes((uint32_t)w[2 * MK_TRACKS - 1][W_ROUTE], bus, s->bmono, mono);
   memcpy(s->sent[1], s->sent[0], sizeof s->sent[0]);
   memset(s->sent[0], 0, sizeof s->sent[0]);
   memcpy(s->aux[1], s->aux[0], sizeof s->aux[0]);
   const int32_t *aux = s->b.aux[s->b.at];
   mk_block(&s->b, w, adc, s->sent[0], s->bmono);
   memcpy(s->aux[0], aux, sizeof s->aux[0]);
}

#endif
