/* Regression test for mono_track.h that needs no firmware.
 *
 * The expected hashes come from Monomachine OS 1.32B itself. For each machine
 * the stimulus in stimulus.h (notes, bends, tempo, moves of every knob on
 * every page and every LFO parameter, and for the FX machines noise into the
 * input) went through the firmware's whole track in an emulator, and the 32 output words of each block were hashed. The
 * main-CPU hashes come from running the main OS's own LFO, apply and slew code
 * in a 68020 emulator, the second with KIT ASSIGN's VEL and
 * KEY rows. */
#include <stdio.h>
#include <stdlib.h>
#include "../source/mono_track_units.h"
#include "stimulus.h"
#include "../source/mono_six.h"
#include "../source/mono_six_host.h"
#include "../source/mono_six_sysex.h"
#define MX_UPGRADE_ONLY   /* of mono_extra_sysex.h, the conversion of older patterns alone */
#include "../source/mono_extra_sysex.h"
#include "old_pattern.h"
#define ENV_HASH 0xb47512e3u
#define NOTE_HASH 0xc3482e9fu
static MfPitch trn0;   /* no transpose glide: it stays at 0 */
#define TRIG_HASH 0x3bdfb740u
#define KIT_HASH 0x3abad25du   /* the unit's own dump of the same kit memory, 198 bytes */
#define PATTERN_HASH 0x08d59ca3u   /* the unit's own dump of a pattern it cleared, 209 bytes */
#define UPGRADE_HASH 0x5ecbad3au   /* the unit's own conversion of old_pattern.h's 256 patterns of versions 2 to 5 */

/* Mono Super's own: MULTI ENV on a kernel, and where a note goes. Both ran against the firmware and the main OS from
 * random words and events with no difference; the hashes are the code's own at that time, kept so it stays as it was. */
static uint32_t six_rng(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }
static uint32_t env_hash(void) {
   static MonoKernel k;
   uint32_t seed = 11, x = 2166136261u;
   int32_t w[MT_WORDS] = {0};
   for (int b = 0; b < 40000; ++b) {
      if (six_rng(&seed) % (b < 20000 ? 30 : 600) == 0) w[W_MATK + six_rng(&seed) % 4] = six_rng(&seed) % 4 == 0 ? (int32_t)(six_rng(&seed) % 2) * 0x7f0000 : (int32_t)(six_rng(&seed) & 0x7fffff);
      w[W_MCMD] = six_rng(&seed) % (b < 20000 ? 25 : 700) == 0 ? (int32_t)(six_rng(&seed) % 8 == 0 ? 3 + six_rng(&seed) % 4 : 1 + six_rng(&seed) % 2) : 0;
      mk_env(&k, w);
      x = st_fnv(st_fnv(x, k.env), k.stage);
   }
   return x;
}
/* KIT > TRIG: a track's held notes with the legato trigs and PORTAMENTO's flag (they ran against the main OS's own note-on,
 * release and setters), then the flag through the frames of a track with locks on PORT and an LFO aimed at it (against the
 * frame routine's own lines and its slew). */
static uint32_t trig_hash(void) {
   static MonoSixHost c;
   static MtHost h;
   uint32_t seed = 9, x = 2166136261u;
   m6_host_reset(&c);
   for (int e = 0; e < 60000; ++e) {
      const uint32_t r = six_rng(&seed) % 100;
      const int t = (int)(six_rng(&seed) % 6), key = six_rng(&seed) % 9 ? 124 + (int)(six_rng(&seed) % 4) : (int)(six_rng(&seed) % 3);
      int back = 99, got = 0;
      if (r < 4) m6_portamento(&c, t, (int)(six_rng(&seed) % 2));
      else if (r < 10) m6_legato(&c, t, (int)(six_rng(&seed) % 3), (int)(six_rng(&seed) % 2));
      else if (r < 58) got = m6_voice_on(&c, t, key);
      else got = m6_voice_off(&c, t, key, &back);
      x = st_fnv(st_fnv(st_fnv(st_fnv(x, got), back), c.count[t]), c.top[t]);
      for (int i = 0; i < M6_TRACKS; ++i) x = st_fnv(st_fnv(st_fnv(x, c.low[i]), c.no_port[i]), c.some_off[i]);
   }
   c.multi_ch = 6;   /* the same lists through the note handler, with mutes (as the OS's setter makes them) and AUTO TRACK's note 127 */
   c.auto_ch = 8;
   for (int e = 0; e < 40000; ++e) {
      const uint32_t r = six_rng(&seed) % 100;
      M6Msg m[M6_OUT];
      int n = 0;
      if (r < 8) n = m6_mute(&c, (int)(six_rng(&seed) % 6), (int)(six_rng(&seed) % 2), m, 0);
      else if (r < 10) c.shown = (int)(six_rng(&seed) % 6);
      else if (r < 14) {   /* TRANSPOSE: a setting of the pattern's, taken as the OS takes it */
         const int t = (int)(six_rng(&seed) % 6), what = (int)(six_rng(&seed) % 4);
         if (what == 0) c.tr_pat = (int8_t)((int)(six_rng(&seed) % 9) - 4);
         else if (what == 1) c.tr_track[t] = (int8_t)(six_rng(&seed) % 4 ? (int)(six_rng(&seed) % 25) - 12 : (int)(six_rng(&seed) % 128) - 64);
         else if (what == 2) c.tr_scale[t] = (int8_t)(six_rng(&seed) % 4);
         else c.tr_key[t] = (int8_t)(six_rng(&seed) % 12);
         for (int i = 0; i < M6_TRACKS; ++i) if (!what || i == t) m6_transpose(&c, i);
      }
      else n = m6_note(&c, (int)(six_rng(&seed) % 10), six_rng(&seed) % 3 ? 124 + (int)(six_rng(&seed) % 4) : 40 + (int)(six_rng(&seed) % 2), six_rng(&seed) % 2 ? 100 : 0, M6_SRC_MIDI, m, 0);
      x = st_fnv(x, n);
      for (int i = 0; i < n && i < M6_OUT; ++i) x = st_fnv(st_fnv(st_fnv(st_fnv(st_fnv(x, m[i].on), m[i].track), m[i].key), m[i].r), m[i].back);
      for (int i = 0; i < M6_TRACKS; ++i) x = st_fnv(st_fnv(st_fnv(st_fnv(x, c.mute[i]), c.count[i]), c.tr[i]), c.scale[i]);
      c.env = 0;
   }
   for (int e = 0; e < 60000; ++e) {   /* the arpeggiators: settings through their setter, keys and the sequencer's notes, the clock */
      const uint32_t r = six_rng(&seed) % 100;
      const int t = (int)(six_rng(&seed) % 6);
      M6Msg m[M6_OUT];
      int n = 0;
      if (r < 4) {
         M6ArpSet v = c.arp_set[c.pattern][t];
         const int what = (int)(six_rng(&seed) % 7);
         if (what == 0) v.play = (int8_t)(six_rng(&seed) % 5 | (six_rng(&seed) % 4) << 3);
         else if (what == 1) v.mode = (int8_t)(six_rng(&seed) % 4);
         else if (what == 2) v.range = (int8_t)(six_rng(&seed) % 4);
         else if (what == 3) v.speed = (int8_t)(six_rng(&seed) % 3);
         else if (what == 4) v.trigs = (int8_t)(six_rng(&seed) % 2 ? 7 : six_rng(&seed) % 8);
         else if (what == 5) v.length = (int8_t)(1 + six_rng(&seed) % 16);
         else v.step[six_rng(&seed) % 16] = (int8_t)(six_rng(&seed) % 4 ? 64 + (int)(six_rng(&seed) % 25) - 12 : -1);
         n = m6_arp_settings(&c, t, &v, m, 0);
      } else if (r < 45) { if (c.arp[t].mode) n = m6_arp_clock(&c, t, m, 0); }
      else if (r < 47) n = m6_arp_changed(&c, t, m, 0);
      else n = m6_note(&c, t, 48 + (int)(six_rng(&seed) % 6) * 5, six_rng(&seed) % 2 ? 90 : 0, six_rng(&seed) % 4 ? M6_SRC_MIDI : M6_SRC_SEQ, m, 0);
      x = st_fnv(x, n);
      for (int i = 0; i < n && i < M6_OUT; ++i) x = st_fnv(st_fnv(st_fnv(st_fnv(st_fnv(x, m[i].on), m[i].track), m[i].key), m[i].r), m[i].back);
      const M6Arp *a = &c.arp[t];
      x = st_fnv(st_fnv(st_fnv(st_fnv(st_fnv(st_fnv(st_fnv(x, a->pos), a->count), a->keys), a->oct), a->at), a->mode), (int32_t)c.rnd_a);
      x = st_fnv(st_fnv(x, c.env), c.env_a);
      c.env = c.env_a = 0;
   }
   mt_host_reset(&h);
   h.word[W_TICK] = 2880;
   for (int f = 0; f < 60000; ++f) {
      if (six_rng(&seed) % 40 == 0) h.no_port = (int)(six_rng(&seed) % 2);
      mt_host_begin(&h);
      if (six_rng(&seed) % 25 == 0) mt_host_lock(&h, 15, (int32_t)(six_rng(&seed) % 128) << 16);
      if (six_rng(&seed) % 300 == 0) { const int l = (int)(six_rng(&seed) % 3); h.raw[l][0] = six_rng(&seed) % 2 ? 32 : 0; h.raw[l][1] = 120; h.raw[l][7] = (int32_t)(six_rng(&seed) % 128); }
      if (six_rng(&seed) % 300 == 0) h.assign[six_rng(&seed) % 4] = (MtAssign){six_rng(&seed) % 2 ? 2 : 8, 7, mt_assign_value((int)(six_rng(&seed) % 128), 2, 7, (int)(six_rng(&seed) % 128) - 64)};
      mt_host_frame(&h, NULL);
      x = st_fnv(st_fnv(st_fnv(x, h.block[W_PORT]), h.word[W_PORT]), h.no_port);
   }
   return x;
}
static uint32_t note_hash(void) {
   static MonoSixHost c;
   static uint8_t held[M6_TRACKS][64];
   static int nheld[M6_TRACKS];
   uint32_t seed = 5, x = 2166136261u;
   m6_host_reset(&c);
   for (int t = 0; t < M6_TRACKS; ++t) { c.seq_held[t] = held[t]; c.seq_n[t] = &nheld[t]; }
   c.multi_ch = 6;
   c.auto_ch = 8;
   for (int e = 0; e < 60000; ++e) {
      const uint32_t r = six_rng(&seed) % 100;
      M6Msg m[M6_OUT];
      int n = 0;
      if (r < 6) m6_trig_pos(&c, (int)(six_rng(&seed) % 6), (int)(six_rng(&seed) % 7) - 1);
      else if (r < 8) c.mode = (int)(six_rng(&seed) % 2);
      else if (r < 10) c.split_key = 55 + (int)(six_rng(&seed) % 10);
      else if (r < 12) c.split_track = (int)(six_rng(&seed) % 7);
      else if (r < 15) c.shown = (int)(six_rng(&seed) % 6);
      else if (r < 18) c.mute[six_rng(&seed) % 6] = (int)(six_rng(&seed) % 2);
      else if (r < 30) {   /* the sequencer: a note-on it then holds, or its notes' ends */
         const int t = (int)(six_rng(&seed) % 6);
         if (nheld[t] && six_rng(&seed) % 2) while (nheld[t]) n = m6_note(&c, t, held[t][--nheld[t]], 0, M6_SRC_SEQ, m, n);
         else if (nheld[t] < 4) { const int key = 56 + (int)(six_rng(&seed) % 8); n = m6_note(&c, t, key, 100, M6_SRC_SEQ, m, 0); held[t][nheld[t]++] = (uint8_t)key; }
      } else {
         const int ch = (int)(six_rng(&seed) % 10), key = 56 + (int)(six_rng(&seed) % 8);
         n = m6_note(&c, ch, key, six_rng(&seed) % 2 ? 1 + (int)(six_rng(&seed) % 127) : 0, M6_SRC_MIDI, m, 0);
      }
      if (c.env && six_rng(&seed) % 3 == 0) { x = st_fnv(x, c.env); c.env = 0; }
      x = st_fnv(x, n);
      for (int i = 0; i < n && i < M6_OUT; ++i) x = st_fnv(st_fnv(st_fnv(st_fnv(x, m[i].on), m[i].track), m[i].key), m[i].vel);
      x = st_fnv(st_fnv(x, c.multi_held), c.keys[e % 6]);
   }
   return x;
}

static const uint32_t expect_track[MT_MACHINES] = {0xa26f567au, 0x8180bae7u, 0xb5c3f419u, 0xcafa0803u, 0x4ce5591du, 0xb9032731u, 0x6fc356dau, 0x99005988u,
   0x7ffe5b3bu, 0xb27d9859u, 0xd5df00b7u, 0x269ef810u, 0x3013359au, 0xe2667fceu, 0x88c4c553u, 0x4278f15eu,
   0xfa80274au, 0xc99a9c14u, 0x4d41862cu, 0x4b75ab11u, 0x4c6452e1u, 0xe7f2adc5u};   /* SID and the DigiPRO machines from the firmware (lab/dpro/golden.cpp). Until 0.9.3 DDRW's and DENS's
   * were the core's own (0xa93000db, 0xb64eafcb): their interpolator's table was a formula's then. */
#define EXPECT_DPRO 0x4746c93bu   /* the copied and generated tables of SID and the DigiPRO machines; lab/dpro/tabs.c compares them with the firmware's
                                   * (all the same) */
#define EXPECT_TABLE 0x00e321fau
#define EXPECT_HOST 0xe67ee683u
#define EXPECT_HOST_ASSIGN 0xa3b94baau

/* assign: KIT ASSIGN's VEL and KEY rows edited and their controllers moved too */
static uint32_t host_hash(int assign) {
   static MtHost h;
   memset(&h, 0, sizeof h);
   static const int d[8] = {0, 64, 0, 0, 0, 64, 0, 0};
   for (int l = 0; l < 3; ++l) for (int k = 0; k < 8; ++k) h.raw[l][k] = d[k];
   h.level = 100 << 16;
   mt_host_reset(&h);
   h.word[W_TICK] = 2880;
   mt_host_rebuild(&h, NULL);
   for (int l = 0; l < 3; ++l) mt_lfo_evaluate(&h, l, 0, 0);
   st_seed = 77;
   int row[4][3] = {{2, 5, 0}, {1, 0, 0}, {0, 0, 0}, {0, 0, 0}}, ctl[2] = {0, 0};   /* VEL 1, KEY 1, VEL 2, KEY 2; VEL, KEY */
   uint32_t x = 2166136261u;
   for (int f = 0; f < 6000; ++f) {
      if (st_rnd(6) == 0) { const int l = (int)st_rnd(3), k = (int)st_rnd(8); h.raw[l][k] = (int32_t)st_rnd(128); }
      if (st_rnd(4) == 0) { const int k = (int)st_rnd(32); h.knob[k] = (int32_t)st_rnd(128) << 16; }
      if (st_rnd(90) == 0) h.word[W_TICK] = 720 + (int32_t)st_rnd(6481);
      if (st_rnd(25) == 0) h.lfo_trig = 1;
      if (assign) {
         if (st_rnd(20) == 0) { const int i = (int)st_rnd(4); row[i][0] = (int)st_rnd(9); row[i][1] = (int)st_rnd(8); row[i][2] = (int)st_rnd(128) - 64; }
         if (st_rnd(12) == 0) { ctl[1] = (int)st_rnd(128); ctl[0] = (int)st_rnd(128); }
         for (int i = 0; i < 4; ++i) h.assign[i] = (MtAssign){row[i][0], row[i][1], mt_assign_value(ctl[i & 1], row[i][0], row[i][1], row[i][2])};
      }
      mt_host_frame(&h, NULL);
      for (int w = 0; w < 24; ++w) x = st_fnv(x, h.block[w]);
      x = st_fnv(x, h.block[W_PMOD]);
      x = st_fnv(x, h.block[W_LEVEL]);
      for (int w = 0; w < 8; ++w) x = st_fnv(x, h.block[W_SYN + w]);
      for (int l = 0; l < 3; ++l) { x = st_fnv(x, h.lfo[l].pos); x = st_fnv(x, h.lfo[l].acc); }
   }
   return x;
}

/* ---- what the knobs' texts say, measured on the machines --------------------- */

static int units_bad;
static void near_to(const char *what, int k, double got, double want, double tol) {
   if (got == want || fabs(got - want) <= tol) return;
   printf("FAIL %s %d: %.6g, not %.6g\n", what, k, got, want);
   units_bad = 1;
}
/* An FX machine alone, as mt_fx runs it: knobs 64 unless set, its start over. in(n) goes into both sides. */
static MonoTrack fx;
static int32_t fx_syn[8];
static void fx_start(int machine) {
   memset(&fx, 0, sizeof fx);
   mt_reset(&fx, machine, 0);
   mt_machine_init(&fx, fx_syn);
   int32_t out[2][MT_FRAMES];
   for (int b = 0; b < 1100; ++b) mt_fx(&fx, fx_syn, 0, out);
}
static void fx_block(const double x[MT_FRAMES], double y[2][MT_FRAMES]) {
   int32_t out[2][MT_FRAMES];
   for (int i = 0; i < MT_FRAMES; ++i) fx.in[0][i] = fx.in[1][i] = (int32_t)lrint(x[i] * 8388607);
   mt_fx(&fx, fx_syn, 0, out);
   for (int i = 0; i < MT_FRAMES; ++i) { y[0][i] = out[0][i] / 8388608.0; y[1][i] = out[1][i] / 8388608.0; }
}
static void fx_knobs(int k0, int k1, int k2, int k3, int k4, int k5, int k6, int k7) {
   const int k[8] = {k0, k1, k2, k3, k4, k5, k6, k7};
   for (int i = 0; i < 8; ++i) fx_syn[i] = k[i] << 16;
}
/* The left output's level for a sine of this frequency, settled. */
static double fx_sine(double hz, double level, int settle) {
   double s = 0, c = 0;
   const int n = 3072;   /* six turns of REVERB's wobble */
   for (int b = 0; b < settle + n; ++b) {
      double x[MT_FRAMES], y[2][MT_FRAMES];
      for (int i = 0; i < MT_FRAMES; ++i) x[i] = level * sin(2 * M_PI * hz / 44100 * (b * MT_FRAMES + i));
      fx_block(x, y);
      if (b < settle) continue;
      for (int i = 0; i < MT_FRAMES; ++i) {
         const double a = 2 * M_PI * hz / 44100 * (b * MT_FRAMES + i);
         s += y[0][i] * sin(a);
         c += y[0][i] * cos(a);
      }
   }
   return 2 * hypot(s, c) / (n * MT_FRAMES) / level;
}
/* The response to one sample of 0.5, left. */
static void fx_impulse(double *y, int n) {
   for (int b = 0; b < n / MT_FRAMES; ++b) {
      double x[MT_FRAMES] = {b ? 0 : 0.5}, o[2][MT_FRAMES];
      fx_block(x, o);
      memcpy(y + b * MT_FRAMES, o[0], sizeof o[0]);
   }
}
static double fx_value(int id, int machine) {
   const MuKind kind = mu_kind(machine, id);
   const int beside = mu_beside(kind);
   return mu_value(kind, fx_syn[id], beside < 0 ? 0 : fx_syn[beside]);
}
/* Blocks an LFO takes for a cycle, from the first time its sine comes up through 0 to the last. */
static double lfo_hz(const int32_t *sine, double seconds) {
   const double zero[MT_FRAMES] = {0};
   double y[2][MT_FRAMES], first = -1, last = -1;
   int n = 0, was = *sine;
   for (int b = 0; b < seconds * 44100 / MT_FRAMES; ++b) {
      fx_block(zero, y);
      if (was < 0 && *sine >= 0) {
         last = b - *sine / (double)(*sine - was);
         if (first < 0) first = last; else ++n;
      }
      was = *sine;
   }
   return n ? n * 44100.0 / MT_FRAMES / (last - first) : 0;
}

static int units(void) {
   static double y[1 << 17];
   /* INP: the dry signal's level, all seven */
   for (int m = MT_THRU; m <= MT_FLANGER; ++m)
      for (int k = 16; k < 128; k += 16 - (k == 112)) {
         fx_knobs(64, 0, 0, 0, 64, 0, 0, k);
         fx_start(m);
         const double dry = m == MT_RINGMOD ? 127 / 128.0 : 1;   /* its MIX takes from 0x7f0000, not from 1 */
         near_to("INP", 1000 * m + k, 20 * log10(fx_sine(1000, 0.1, 200) / dry), fx_value(7, m), 0.02);
      }
   /* SPD */
   static const int spd[] = {3, 4, 8, 16, 32, 64, 96, 127};
   for (int i = 0; i < 8; ++i) {
      fx_knobs(64, 0, spd[i], 64, 64, 0, 64, 64);
      for (int m = 0; m < 3; ++m) {
         const int machine = m == 0 ? MT_PHASER : m == 1 ? MT_FLANGER : MT_CHORUS;
         const int32_t *sine = m == 0 ? &fx.phaser.lfo_sin : m == 1 ? &fx.flanger.lfo_sin : &fx.chorus.lfo_sin;
         fx_start(machine);
         const double want = fx_value(2, machine);
         if (want < 0.03) continue;   /* minutes: the slowest are left out */
         near_to("SPD", 1000 * m + spd[i], lfo_hz(sine, 4.5 / want) / want, 1, 0.005);
      }
   }
   fx_knobs(64, 0, 0, 64, 64, 0, 64, 64);
   if (fx_value(2, MT_PHASER) != 0 || fx_value(2, MT_FLANGER) != 0 || fx_value(2, MT_CHORUS) != 0) near_to("SPD 0", 0, 1, 0, 0);
   /* DYNAMIX's threshold and ratio: a constant input, its power x^2, above the threshold */
   for (int k = 24; k < 128; k += 8) {
      fx_knobs(32, 32, k, 127, 96, 0, 32, 64);
      fx_start(MT_DYNAMIX);
      double thr = fx_value(2, MT_DYNAMIX), level[2], o[2][MT_FRAMES], x[MT_FRAMES];
      const double in[2] = {fmin(thr + 40, -1) - 12, fmin(thr + 40, -1)};
      for (int j = 0; j < 2; ++j) {
         for (int i = 0; i < MT_FRAMES; ++i) x[i] = pow(10, in[j] / 20);
         for (int b = 0; b < 2000; ++b) fx_block(x, o);
         level[j] = 20 * log10((o[0][15] - x[15] / 128) * 128 / 127);   /* MIX 127 leaves 1/128 dry */
      }
      if (in[0] <= thr + 1) continue;
      const double ratio = 12 / (level[1] - level[0]);
      near_to("THRS", k, (level[1] - in[1] / ratio) / (1 - 1 / ratio), thr, 0.1);
      near_to("RAT", 96, ratio, fx_value(4, MT_DYNAMIX), 0.03);
   }
   for (int k = 16; k < 128; k += 16) {
      fx_knobs(0, 0, 64, 127, k, 0, 0, 64);
      fx_start(MT_DYNAMIX);
      double level[2], o[2][MT_FRAMES], x[MT_FRAMES];
      for (int j = 0; j < 2; ++j) {
         for (int i = 0; i < MT_FRAMES; ++i) x[i] = pow(10, (-24 + 18 * j) / 20.0);
         for (int b = 0; b < 2000; ++b) fx_block(x, o);
         level[j] = 20 * log10((o[0][15] - x[15] / 128) * 128 / 127);
      }
      near_to("RAT", k, 18 / (level[1] - level[0]) / fx_value(4, MT_DYNAMIX), 1, 0.01);
   }
   for (int k = 0; k < 128; k += 16) {   /* GAIN, under the threshold */
      fx_knobs(0, 0, 120, 127, 64, k, 0, 64);
      fx_start(MT_DYNAMIX);
      const double g = fx_sine(1000, 0.002, 200);
      near_to("GAIN", k, 20 * log10((g - 1 / 128.0) * 128 / 127), fx_value(5, MT_DYNAMIX), 0.1);
   }
   /* ATK and RMS: both one-poles run on each sample, so their coefficients say how long they take; REL's likewise */
   for (int k = 0; k < 128; ++k) {
      const double fast = -1 / log10(1 - mx_fast[k] / 8388608.0) / 44.1, slow = -1 / log10(1 - mx_slow[k] / 8388608.0) / 44.1;
      near_to("ATK", k, fast / mu_value(MU_FAST, k << 16 | 0xffff, 0), 1, 0.001);
      near_to("REL", k, slow / mu_value(MU_SLOW, k << 16 | 0xffff, 0), 1, 0.001);
   }
   for (int k = 64; k < 128; k += 21) {   /* and ATK as heard: the gain, a jump above the threshold */
      fx_knobs(k, 64, 32, 127, 127, 0, 0, 64);
      fx_start(MT_DYNAMIX);
      double x[MT_FRAMES], o[2][MT_FRAMES], end;
      for (int i = 0; i < MT_FRAMES; ++i) x[i] = 0.5;
      for (int b = 0; b < 20000; ++b) { fx_block(x, o); if (b * MT_FRAMES < (1 << 17)) memcpy(y + b * MT_FRAMES, o[0], sizeof o[0]); }
      end = o[0][15];
      int n = 0;
      while (y[n] - end > 0.1 * (0.5 - end)) ++n;
      near_to("ATK as heard", k, n / 44.1 / fx_value(0, MT_DYNAMIX), 1, 0.06);   /* and RMS's 0.25 ms */
   }
   /* REVERB: each line's gain for the decay, the gate's hold, the two filters on the same tail */
   for (int k = 0; k < 128; ++k)
      for (int j = 0; j < MR_LINES; ++j)
         near_to("DEC", k, -3.0 * mr_delay[j] / log10(mr_dec[k >> 1][j] / 8388608.0 * sqrt(2)) / 44.1 / mu_value(MU_DEC, k << 16 | 0xffff, 0), 1, 0.001);
   for (int k = 8; k < 128; k += 17) {
      fx_knobs(127, 0, k, 127, 0, 127, 0, 64);
      fx_start(MT_REVERB);
      double x[MT_FRAMES], o[2][MT_FRAMES];
      uint32_t seed = 1;
      int since = 0, closed = -1;
      for (int b = 0; b < 8000 && closed < 0; ++b) {
         for (int i = 0; i < MT_FRAMES; ++i) { seed = seed * 1664525u + 1013904223u; x[i] = b < 400 ? (int32_t)seed / 4294967296.0 : 0; }
         const int32_t was = fx.reverb.gain;
         fx_block(x, o);
         since = fx.reverb.hold ? since + 1 : 0;
         if (b >= 400 && fx.reverb.gain < was) closed = since;
      }
      near_to("GATE", k, closed < 0 ? INFINITY : closed * MT_FRAMES / 44.1, fx_value(2, MT_REVERB), 1);
   }
   for (int hp = 0; hp < 2; ++hp)
      for (int k = 24; k < 120; k += 16) {
         double level[2];
         fx_knobs(64, 0, 127, 127, hp ? k : 0, hp ? 127 : k, 0, 64);
         const double hz = fx_value(hp ? 4 : 5, MT_REVERB), a = 1 - mr_coef[k] / 8388608.0;
         for (int j = 0; j < 2; ++j) {   /* with the filter, and without: HP 0 (its own curve) and LP 127 (c y + ..., worked out) */
            if (j) fx_knobs(64, 0, 127, 127, 0, 127, 0, 64);
            fx_syn[3] = 0x7fffff;   /* MIX: nothing dry */
            fx_start(MT_REVERB);
            level[j] = fx_sine(hz, 0.05, 12000);
         }
         const double w = 2 * M_PI * hz / 44100, c = mr_coef[127] / 8388608.0, a0 = 1 - mr_coef[0] / 8388608.0;
         const double open = c / sqrt(1 + (1 - c) * (1 - c) - 2 * (1 - c) * cos(w));
         const double low = a0 / 2 * sqrt((2 - 2 * cos(w)) / (1 + a0 * a0 - 2 * a0 * cos(w)));
         const double top = hp ? a / (1 + a) : 1;   /* a high-pass's top, at 22050 Hz */
         const double part = level[0] / level[1] * (hp ? low : open) / top;
         near_to(hp ? "HP" : "LP", k, 20 * log10(part), -3.01, 0.15);
      }
   /* CHORUS and FLANGER: where the echo of one sample comes, unswept; what the sweep adds; the feedback */
   for (int m = 0; m < 2; ++m) {
      const int machine = m ? MT_FLANGER : MT_CHORUS;
      for (int k = 0; k < 128; k += 9) {
         fx_knobs(k, 0, 0, 127, m ? 64 : 0, 0, 127, 64);
         fx_start(machine);
         fx_impulse(y, 2048);
         int at = 1;
         for (int n = 2; n < 1100; ++n) if (fabs(y[n]) > fabs(y[at])) at = n;
         near_to("DEL", 1000 * m + k, at / 44.1, fx_value(0, machine), 1.05 / 44.1);
      }
      for (int k = 8; k < 128; k += 17) {   /* samples 2205 apart, one echo each: the nearest and the furthest (CHORUS: of three taps) */
         fx_knobs(80, k, 100, 127, m ? 64 : 0, 0, 127, 64);
         fx_start(machine);
         int lo = 1 << 20, hi = 0;
         for (int e = 0; e < 120; ++e) {
            fx_impulse(y, 2208);
            for (int n = 1; n < 2208; ++n) if (fabs(y[n]) > (m ? 0.1 : 0.06)) { lo = n < lo ? n : lo; hi = n > hi ? n : hi; }
         }
         near_to("DEP", 1000 * m + k, (hi - lo) / 2 / 44.1, fx_value(1, machine), 1.6 / 44.1 + 0.01 * fx_value(1, machine));
      }
      for (int k = 0; k < 128; k += 13) {   /* the second echo against the first; CHORUS's low-pass spreads it, its sum stays */
         fx_knobs(100, 0, 0, 127, k, 0, 127, 64);
         fx_start(machine);
         fx_impulse(y, 4096);
         const int d = (int)lrint(fx_value(0, machine) * 44.1);
         double e[2] = {0, 0};
         for (int j = 0; j < 2; ++j) for (int n = -60; n <= 60; ++n) e[j] += y[(j + 1) * d + n];
         if (m && k == 65) continue;
         near_to("FB", 1000 * m + k, 100 * e[1] / e[0], fx_value(4, machine), 0.6);
      }
   }
   for (int k = 24; k < 110; k += 17) {   /* CHORUS LP: the feedback's own level against the taps' */
      fx_knobs(64, 0, 0, 127, 0, 0, k, 64);
      fx_start(MT_CHORUS);
      double lp = 0, wet = 0;
      const double hz = fx_value(6, MT_CHORUS);
      for (int b = 0; b < 40000; ++b) {
         double x[MT_FRAMES], o[2][MT_FRAMES];
         for (int i = 0; i < MT_FRAMES; ++i) x[i] = 0.2 * sin(2 * M_PI * hz / 44100 * (b * MT_FRAMES + i));
         fx_block(x, o);
         if (b < 8000) continue;
         lp += pow(fx.chorus.lp[0] / 8388608.0, 2);
         wet += pow((o[0][15] - x[15] / 128) * 128 / 127, 2);
      }
      near_to("CHORUS LP", k, 10 * log10(lp / wet), -3.01, 0.1);
   }
   /* PHASER: the middle notch, where the six stages turn the sound by three halves; FB; WID's turn */
   for (int k = 8; k < 128; k += 8) {
      fx_knobs(k, 0, 0, 127, 64, 0, 0, 64);
      fx_start(MT_PHASER);
      const double hz = fx_value(0, MT_PHASER), at = fx_sine(hz, 0.1, 400), off = fx_sine(hz * 0.97, 0.1, 400);
      if (!(at < 0.02 && off > 2 * at)) near_to("CNTR", k, at, 0, 0);
   }
   for (int k = 0; k < 128; ++k) {
      fx_knobs(64, 0, 0, 127, k, k, 0, 64);
      for (int m = 0; m < 3; ++m) {
         const int machine = m == 0 ? MT_PHASER : m == 1 ? MT_FLANGER : MT_CHORUS;
         fx_start(machine);
         const int32_t *c = m == 0 ? &fx.phaser.rot_cos : m == 1 ? &fx.flanger.rot_cos : &fx.chorus.rot_cos;
         const int32_t *s = m == 0 ? &fx.phaser.rot_sin : m == 1 ? &fx.flanger.rot_sin : &fx.chorus.rot_sin;
         near_to("WID", 1000 * m + k, atan2(*s, *c) * 180 / M_PI * (m < 2 ? 2 : 1), fx_value(5, machine), 0.1);
         if (!m) near_to("PHASER FB", k, fx.phaser.feedback / 83886.08, fx_value(4, machine), 0.001);
      }
   }
   return units_bad;
}

/* ---- AMP and FILT ------------------------------------------------------------ */

/* A whole THRU track, its AMP held open: the level of a sine, and what goes into the clipper (the AMP reads those words). */
static MonoTrack whole;
static double track_sine(int32_t w[MT_WORDS], double hz, double level, int settle, int n, double *clip) {
   mt_reset(&whole, MT_THRU, w[W_PITCH]);
   whole.amp.stage = 1;
   whole.amp.level = MF_ONE;
   whole.level = 0;
   double s = 0, c = 0, sum = 0;
   for (int b = 0; b < settle + n; ++b) {
      int32_t out[2][MT_FRAMES];
      for (int i = 0; i < MT_FRAMES; ++i) whole.in[0][i] = whole.in[1][i] = (int32_t)lrint(level * 8388607 * sin(2 * M_PI * hz / 44100 * (b * MT_FRAMES + i)));
      whole.amp.stage = 1;
      whole.amp.held = 0;
      whole.amp.level = MF_ONE;
      if (clip) {   /* the filter alone, for the words into its clipper */
         int32_t x[2][MT_FRAMES], low[2][MT_FRAMES], hp, lp;
         mt_fx(&whole, w + W_SYN, 0, x);
         mt_positions(w, 0, 0, &hp, &lp);
         mt_filter(&whole, w, hp, lp, x, low, NULL, NULL);
         if (b >= settle) for (int i = 0; i < 12; ++i) sum += pow(low[0][4 + i] / 8388608.0, 2);
         continue;
      }
      mt_block(&whole, w, out);
      if (b < settle) continue;
      for (int i = 0; i < MT_FRAMES; ++i) {
         const double a = 2 * M_PI * hz / 44100 * (b * MT_FRAMES + i);
         s += out[0][i] / 8388608.0 * sin(a);
         c += out[0][i] / 8388608.0 * cos(a);
      }
   }
   if (clip) *clip = sqrt(sum / (n * 12.0));
   return 2 * hypot(s, c) / (n * MT_FRAMES) / level;
}
static void track_words(int32_t w[MT_WORDS]) {   /* an effect's defaults, tracking off */
   static const int knob[24] = {0, 0, 127, 127, 64, 64, 64, 0, 0, 127, 0, 0, 0, 32, 64, 64, 64, 63, 0, 64, 64, 28, 0, 127};
   memset(w, 0, MT_WORDS * sizeof *w);
   for (int i = 0; i < 24; ++i) w[i] = knob[i] << 16;
   w[W_PMOD] = 64 << 16;
   w[W_LEVEL] = 100 << 16;
   w[W_TICK] = 2880;
   w[W_RECIP] = 0x800000 / 2880;
   w[W_ROUTE] = 1 | MT_INP_AB;
   w[W_SYN + 7] = 64 << 16;
}
/* The frequency around which the filter's peak lies: the level's maximum, between the points tried. */
static double peak_hz(int32_t w[MT_WORDS], double about) {
   double best = 0, at = 0, side[3] = {0, 0, 0}, l[41];
   for (int i = 0; i <= 40; ++i) {
      l[i] = track_sine(w, about * exp2((i - 20) / 120.0), 0.002, 1500, 500, NULL);
      if (l[i] > best) { best = l[i]; at = i; }
   }
   const int k = (int)at;
   if (k < 1 || k > 39) return 0;
   for (int i = 0; i < 3; ++i) side[i] = log(l[k - 1 + i]);
   return about * exp2((k - 20 + 0.5 * (side[0] - side[2]) / (side[0] - 2 * side[1] + side[2])) / 120.0);
}

static void amp_filt(void) {
   static MfAmp e;
   int32_t g[2][MF_FRAMES], w[MT_WORDS];
   /* ATK, DEC, REL and HOLD: blocks of the envelope itself, at fractions of a knob too */
   for (int k = 0; k < 127 * 4 + 1; ++k) {
      const int32_t word = k << 14;
      int32_t amp[8] = {word, 0, word, word, 64 << 16, 127 << 16, 64 << 16, 0};
      memset(&e, 0, sizeof e);
      long n = 1;
      for (mf_amp(&e, 1, amp, 2912, g); e.stage == 0; ++n) mf_amp(&e, 0, amp, 2912, g);
      near_to("AMP ATK", k, n * 16 / 44.1, mu_value(MU_ATK, word, 0), 1e-6);
      for (int rel = 0; rel < 2; ++rel) {
         if (k % 8 > 1) continue;   /* the long ones are minutes */
         e.stage = rel ? 3 : 2;
         e.level = MF_ONE;
         const double want = mu_value(MU_ADEC, word, 0);
         for (n = 0; e.level > MF_ONE / 1000 && n < 400000; ++n) mf_amp(&e, 0, amp, 2912, g);
         if (isinf(want)) near_to("AMP DEC holds", k, e.level, MF_ONE, 0);
         else near_to("AMP DEC", 1000 * rel + k, n * 16 / 44.1, want, 1.1 * 16 / 44.1 + 0.002 * want);
      }
      MonoTrack *t = &whole;
      memset(t, 0, sizeof *t);
      memset(w, 0, sizeof w);
      w[W_FATK] = w[W_FDEC] = word;
      w[W_FTRIG] = 1;
      n = 1;
      for (mt_filter_env(t, w), w[W_FTRIG] = 0; t->fstage == 0; ++n) mt_filter_env(t, w);
      near_to("FILT ATK", k, n * 16 / 44.1, mu_value(MU_ATK, word, 0), 1e-6);
      const double want = mu_value(MU_FDEC, word, 0);
      for (n = 0; t->fenv > 0 && n < 200000; ++n) mt_filter_env(t, w);
      if (isinf(want)) near_to("FILT DEC holds", k, t->fenv, MF_ONE, 0);
      else near_to("FILT DEC", k, n * 16 / 44.1, want, 1e-6);
   }
   for (int bpm = 40; bpm <= 280; bpm += 80)
      for (int k = 0; k <= 127 * 2; ++k) {
         const int32_t amp[8] = {0, k << 15, 127 << 16, 0, 0, 0, 0, 0}, recip = 0x800000 / (24 * bpm);
         memset(&e, 0, sizeof e);
         for (mf_amp(&e, 1, amp, recip, g); e.stage == 0;) mf_amp(&e, 0, amp, recip, g);
         long n = 0;
         for (; e.stage == 1; ++n) mf_amp(&e, 0, amp, recip, g);
         const double want = mu_value(MU_HOLD, k << 15, 0) * 240 / bpm * 44100 / 16;
         near_to("HOLD", 1000 * bpm + k, want ? n + 1 : n - 1, want, 1.9 + 0.002 * want);   /* it counts from 1, and cuts the steps of 1.9 blocks off */
      }
   /* PORT: blocks from one note to another, however far, up or down, at any tempo */
   static const int notes[4][2] = {{60, 72}, {36, 96}, {72, 71}, {100, 40}};
   for (int bpm = 60; bpm <= 240; bpm += 60)
      for (int j = 0; j < 4; ++j)
         for (int k = 0; k < 128; k += 3 - (k == 126)) {
            MfPitch p;
            const int32_t to = (notes[j][1] << 11) / 12;
            mf_pitch_reset(&p, (notes[j][0] << 11) / 12);
            long n = 0;
            do { mf_pitch(&p, &trn0, to, 64 << 16, k << 16 | 0xc000, 24 * bpm, 64 << 16, 0, 0, 0); ++n; } while (p.start != p.target && n < 300000);
            const double want = mu_value(MU_PORT, k << 16 | 0xc000, 0) * 240 / bpm * 44100 / 16;
            if (!k) { near_to("PORT 0", j, n, 2, 0); near_to("PORT 0 has no length", j, want, 0, 0); }
            else near_to("PORT", 1000 * bpm + 10 * k + j, n, want, 1.1 + 0.012 * want);
         }
   /* VOL and LEVEL on the track's output; DIST's levels into the filter and into the clipper */
   track_words(w);
   double full[2];
   for (int j = 0; j < 2; ++j) {
      const int at = j ? W_LEVEL : W_VOL;
      const int32_t was = w[at];
      w[at] = 0x7fffff;
      full[j] = track_sine(w, 1000, 0.02, 60, 60, NULL);
      for (int k = 16; k < 128; k += 16 - (k == 112)) {
         w[at] = k << 16;
         near_to(j ? "LEVEL" : "VOL", k, 20 * log10(track_sine(w, 1000, 0.02, 60, 60, NULL) / full[j]), mu_value(MU_VOL, w[at], 0), 0.02);
      }
      w[at] = was;
   }
   double centre;
   track_sine(w, 1000, 0.002, 60, 100, &centre);
   for (int k = 8; k < 128; k += 8 - (k == 120)) {
      double clip;
      w[W_DIST] = k << 16;
      track_sine(w, 1000, k < 40 ? 0.5 : 0.002, 60, 100, &clip);
      near_to("DIST", k, 20 * log10(clip / centre / (k < 40 ? 250 : 1)), mu_value(MU_DIST, w[W_DIST], 0), 0.06);
   }
   w[W_DIST] = 64 << 16;
   /* BOFS and WOFS: how far the envelope at full moves the two positions */
   for (int k = 0; k < 128; ++k) {
      int32_t a[2], b[2];
      w[W_BASE] = 40 << 16; w[W_WDTH] = 40 << 16;
      for (int which = 0; which < 2; ++which) {
         w[W_BOFS] = w[W_WOFS] = 64 << 16;
         mt_positions(w, 0, 0, &a[0], &a[1]);
         w[which ? W_WOFS : W_BOFS] = k << 16;
         mt_positions(w, MF_ONE, 0, &b[0], &b[1]);
         const double want = mu_value(MU_OFS, k << 16, 0);
         if (a[which] + want * 128 < 0x6f0 && a[which] + want * 128 > 0) near_to(which ? "WOFS" : "BOFS", k, (b[which] - a[which]) / 128.0, want, 0.02);
      }
   }
   /* BASE and WDTH: where each filter's peak is, with its Q up and the other out of the way; with the tracking on, against the
    * note's own frequency, whatever the note */
   track_words(w);
   for (int k = 60; k <= 104; k += 11) {   /* below, the high-pass's peak is broad */
      w[W_BASE] = k << 16; w[W_HPQ] = 120 << 16;
      near_to("BASE", k, peak_hz(w, mu_value(MU_BASE, w[W_BASE], 0)) / mu_value(MU_BASE, w[W_BASE], 0), 1, 0.01);
   }
   track_words(w);
   for (int k = 40; k <= 100; k += 12) {
      w[W_BASE] = (k / 4) << 16; w[W_WDTH] = (k - k / 4) << 16; w[W_LPQ] = 120 << 16;
      const double hz = mu_value(MU_WDTH, w[W_WDTH], w[W_BASE]);
      near_to("WDTH", k, peak_hz(w, hz) / hz, 1, 0.01);
   }
   for (int note = 36; note <= 72; note += 12)
      for (int k = 0; k < 2; ++k) {
         const double hz = 440 * exp2((note - 69) / 12.0);
         track_words(w);
         w[W_PITCH] = (note << 11) / 12;
         w[W_ROUTE] |= k ? MT_HP_KEY : MT_LP_KEY;
         if (k) { w[W_BASE] = 40 << 16; w[W_HPQ] = 120 << 16; }
         else { w[W_WDTH] = 45 << 16; w[W_LPQ] = 120 << 16; }
         const double times = exp2(k ? mu_value(MU_BASE_KEY, w[W_BASE], 0) : mu_value(MU_WDTH_KEY, w[W_WDTH], w[W_BASE]));
         near_to(k ? "BASE to the note" : "WDTH to the note", note, peak_hz(w, hz * times) / (hz * times), 1, 0.012);
      }
   for (int k = 0; k <= 127 * 4; ++k) {   /* the positions themselves, at every quarter of a knob */
      int32_t hp, lp;
      track_words(w);
      w[W_BASE] = k << 14; w[W_WDTH] = (k * 37 % 509) << 14;
      mt_positions(w, 0, 0, &hp, &lp);
      near_to("BASE's position", k, mu_value(MU_BASE_KEY, w[W_BASE], 0), hp / 128.0 - 1, 1e-9);
      near_to("BASE in Hz", k, mu_value(MU_BASE, w[W_BASE], 0), mc_omega(hp < 0 ? 0 : hp > 0x63f ? 0x63f : hp) * 44100 / M_PI, 1e-6);
      if (lp < 0x63f) near_to("WDTH's position", k, mu_value(MU_WDTH, w[W_WDTH], w[W_BASE]), mc_omega(lp) * 44100 / M_PI, 1e-6);
      if (lp > 0 && lp < 0x63f - 21) near_to("WDTH's position to the note", k, mu_value(MU_WDTH_KEY, w[W_WDTH], w[W_BASE]), lp / 128.0 - 1, 1e-9);
   }
   /* open: a low-pass at its top, on the lowest note too */
   near_to("WDTH open", 0, mu_value(MU_WDTH, 127 << 16, 0), INFINITY, 0);
   for (int key = 0; key < 2; ++key) {
      int k = 127;
      while (isinf(mu_value(key ? MU_WDTH_KEY : MU_WDTH, k << 16, 0))) --k;
      int32_t hp, lp, below;
      track_words(w);
      w[W_ROUTE] |= key ? MT_LP_KEY : 0;
      w[W_WDTH] = (k + 1) << 16;
      mt_positions(w, 0, key ? 341 : 0, &hp, &lp);   /* note 0 */
      w[W_WDTH] = k << 16;
      mt_positions(w, 0, key ? 341 : 0, &hp, &below);
      if (!(lp >= 0x63f && below < 0x63f)) near_to("WDTH open from", k + 1, lp, 0x63f, 0);
   }
}

/* ---- EFX, the LFOs' and KIT ASSIGN's PTCH, and the synth machines ---------------- */

/* The level of a frequency in n samples of x, under a Hann window. */
static double line(const double *x, int n, double hz, double rate) {
   double s = 0, c = 0;
   for (int i = 0; i < n; ++i) {
      const double v = x[i] * (0.5 - 0.5 * cos(2 * M_PI * i / n)), a = 2 * M_PI * hz / rate * i;
      s += v * sin(a);
      c += v * cos(a);
   }
   return 4 * hypot(s, c) / n;
}
/* Of the frequencies around one, the strongest: from 12 tries, between the points tried. */
static double strongest(const double *x, int n, double about, double step) {
   double l[25], best = 0;
   int at = 0;
   for (int i = 0; i < 25; ++i) if ((l[i] = line(x, n, about + (i - 12) * step, 44100)) > best) { best = l[i]; at = i; }
   if (at < 1 || at > 23) return 0;
   const double a = log(l[at - 1]), b = log(l[at]), c = log(l[at + 1]);
   return about + (at - 12 + 0.5 * (a - c) / (a - 2 * b + c)) * step;
}
/* n samples of a synth machine on a note, after a while. */
static void machine_run(int m, const int32_t syn[8], int32_t pitch, double *x, int n) {
   static MonoSwave sw;
   ms_init(&sw, m - MT_SAW);
   for (int b = 0; b < 200 + n / 16; ++b) {
      int32_t y[16];
      ms_block(&sw, syn, pitch, b == 0, y);
      if (b >= 200) for (int i = 0; i < 16; ++i) x[(b - 200) * 16 + i] = y[i] / 8388608.0;
   }
}
/* The level of the modulator of an FM+ machine's operator at this frequency, which runs at 88.2 kHz. */
static double mod_level(int m, const int32_t syn[8], double ratio, double hz) {
   static MonoFm fm;
   int32_t mod[MF_N];
   const mf_acc base = (mf_acc)llrint(hz / ratio / 88200 * 8192 * 16777216);
   double s = 0, c = 0;
   mf_init(&fm, m - MT_STAT);
   fm.env[0] = fm.env[1] = fm.env[2] = MF_ONE;
   if (m == MT_DYN) fm.env[1] = fm.env[2] = 0;
   for (int b = 0; b < 1200; ++b) {
      if (m == MT_STAT) mf_stat(&fm, syn, base, mod); else if (m == MT_PAR) mf_par(&fm, syn, base, mod); else mf_dyn(&fm, syn, base, mod);
      if (b < 400) continue;
      for (int i = 0; i < MF_N; ++i) {
         const double a = 2 * M_PI * hz / 88200 * (b * (double)MF_N + i);
         s += mod[i] / 8388608.0 * sin(a);
         c += mod[i] / 8388608.0 * cos(a);
      }
   }
   return 2 * hypot(s, c) / (800 * MF_N);
}
/* The level of a sine that went through the delay, once or fed back; side: 1 the other one's, where ping-pong puts it. */
static double echo_level(const int32_t ctl[MD_CONTROLS], double hz, int side, int echo) {
   static MonoDelay d;
   static double y[1 << 16];
   double s = 0, c = 0;
   md_reset(&d);
   md_settle(&d, ctl[MD_TIME], 2880);
   md_acc time, rate;
   md_target(ctl[MD_TIME], 2880, &time, &rate);
   const int far = (int)(time >> 24), n = 3200;
   for (int b = 0; b < (far * 3 + 6400) / 16 && b < (1 << 12); ++b) {
      int32_t in[2][16] = {{0}}, out[2][16];
      for (int i = 0; i < 16; ++i) { const int k = b * 16 + i; in[0][i] = k < 6000 ? (int32_t)lrint(0.05 * 8388607 * sin(2 * M_PI * hz / 44100 * k)) : 0; }
      md_block(&d, ctl, 2880, (const int32_t (*)[16])in, out);
      for (int i = 0; i < 16; ++i) y[b * 16 + i] = out[side][i] / 8388608.0;
   }
   for (int i = 0; i < n; ++i) {
      const double v = y[far * echo + 2200 + i], a = 2 * M_PI * hz / 44100 * i;
      s += v * sin(a);
      c += v * cos(a);
   }
   return 2 * hypot(s, c) / n / 0.05;
}

static void efx_syn(void) {
   static double x[1 << 17];
   int32_t w[MT_WORDS];
   /* EQF and EQG: the bell's peak, and its level against flat, on the whole track */
   track_words(w);
   const double flat = track_sine(w, mu_value(MU_EQF, w[W_EQF], 0), 0.002, 800, 400, NULL);
   for (int k = 1; k < 128; k += 7) {
      w[W_EQG] = k << 16 | (k & 8 ? 0xffff : 0);   /* cut off */
      near_to("EQG", k, 20 * log10(track_sine(w, mu_value(MU_EQF, w[W_EQF], 0), 0.002, 800, 400, NULL) / flat), mu_value(MU_EQG, w[W_EQG], 0), 0.1);
   }
   for (int k = 24; k < 112; k += 11) {   /* against flat: the filter has a slope of its own */
      double l[3];
      w[W_EQF] = k << 16 | 0x8000;
      for (int i = 0; i < 3; ++i) {
         const double hz = mu_value(MU_EQF, w[W_EQF], 0) * exp2((i - 1) / 12.0);
         for (int j = 0; j < 2; ++j) { w[W_EQG] = j ? 96 << 16 : 63 << 16; const double v = track_sine(w, hz, 0.008, 600, k < 40 ? 2000 : 400, NULL); l[i] = j ? v / l[i] : v; }
      }
      for (int i = 0; i < 3; ++i) l[i] = 1 / (l[i] * l[i]);   /* a bell's: near enough a parabola */
      near_to("EQF", k, 0.5 * (l[0] - l[2]) / (l[0] - 2 * l[1] + l[2]) / 12, 0, 0.004);
   }
   near_to("EQF 0", 0, mu_value(MU_EQF, 0, 0), 31.6, 0.05);
   near_to("EQF 127", 127, mu_value(MU_EQF, 127 << 16, 0), 19769, 1);
   near_to("EQG 63 is flat", 63, mu_value(MU_EQG, 63 << 16, 0), 0, 1e-9);
   /* SRR: the rate its images come from, not the step's own; the phase's way is the core's */
   for (int k = 1; k < 128; k += 6) {
      static MonoSrrChorus sr;
      const double rate = mu_value(MU_SRR, k << 16, 0), hz = 0.17 * rate;
      sr_reset(&sr);
      for (int b = 0; b < 200 + 1024; ++b) {
         int32_t io[2][16];
         for (int i = 0; i < 16; ++i) io[0][i] = io[1][i] = (int32_t)lrint(4e6 * sin(2 * M_PI * hz / 44100 * (b * 16 + i)));
         sr_srr(&sr, (k << 16) + (k & 1 ? 0x7fff : -0x7fff), io);   /* rounded */
         if (b >= 200) for (int i = 0; i < 16; ++i) x[(b - 200) * 16 + i] = io[0][i] / 4e6;
      }
      const double image = line(x, 16384, rate - hz, 44100), above = line(x, 16384, (rate - hz) + 20, 44100), below = line(x, 16384, (rate - hz) - 20, 44100);
      if (!(image > 0.02 && image > 20 * above && image > 20 * below)) near_to("SRR", k, image, 0.036, 0.01);
      near_to("SRR's step", k, 44100 * 65536.0 / sr_step[k] / rate, 0.985, 0.0151);
   }
   if (!isinf(mu_value(MU_SRR, 0x7fff, 0)) || isinf(mu_value(MU_SRR, 0x8001, 0))) near_to("SRR off", 0, 0, 1, 0);
   /* DSND and DFB: one echo against the sound, and against the next; the side */
   {
      int32_t ctl[MD_CONTROLS] = {0};
      ctl[MD_TIME] = 28 << 16; ctl[MD_WIDTH] = 127 << 16; ctl[MD_FEEDBACK] = 0;
      ctl[MD_SEND] = 0;
      const double all = echo_level(ctl, 1000, 0, 1);
      near_to("DSND 0", 0, mu_value(MU_DSND, 0, 0), 0, 1e-9);
      near_to("the send at 0", 0, all, 1, 0.02);
      for (int k = 4; k < 128; k += 8 - (k == 124)) {
         if (k == 64) continue;
         ctl[MD_SEND] = k << 16;
         near_to("DSND", k, 20 * log10(echo_level(ctl, 1000, k > 64, 1) / all), mu_value(MU_DSND, k << 16, 0), 0.05);
         near_to("DSND's other side", k, echo_level(ctl, 1000, k < 64, 1), 0, 1e-6);
      }
      ctl[MD_SEND] = 64 << 16;
      if (!(isinf(mu_value(MU_DSND, 64 << 16, 0)) && echo_level(ctl, 1000, 0, 1) < 1e-6 && echo_level(ctl, 1000, 1, 1) < 1e-6)) near_to("DSND off", 64, 0, 1, 0);
      ctl[MD_SEND] = 0;
      for (int k = 0; k < 128; k += 9) {
         ctl[MD_FEEDBACK] = k << 16 | 0x4000;
         near_to("DFB", k, 100 * echo_level(ctl, 1000, 0, 2) / echo_level(ctl, 1000, 0, 1), mu_value(MU_DFB, ctl[MD_FEEDBACK], 0), 0.5);
      }
      /* DBAS and DWID: the two filters on the echo, against it without them, whose own curves are worked out */
      ctl[MD_FEEDBACK] = 0;
      for (int hp = 0; hp < 2; ++hp)
         for (int k = 24; k < 112; k += 11) {
            const double beside = hp ? 0 : (k & 1 ? 8.5 : 0);
            const int32_t by = (int32_t)(beside * 65536), word = (k << 16) - by + 0x8000 - (k & 2 ? 1 : 0x8000);   /* their sum is cut off to k */
            const double hz = mu_value(hp ? MU_HP : MU_DWID, hp ? k << 16 | 0xffff : word, by);
            if (hz > 15000) continue;
            ctl[MD_BASE] = hp ? k << 16 | 0xffff : by;
            ctl[MD_WIDTH] = hp ? 127 << 16 : word;
            const double with = echo_level(ctl, hz, 0, 1);
            ctl[MD_BASE] = hp ? 0 : by;
            ctl[MD_WIDTH] = 127 << 16;
            const double without = echo_level(ctl, hz, 0, 1), om = 2 * M_PI * hz / 44100, c = md_coef[127] / 8388608.0, a0 = 1 - md_coef[0] / 8388608.0;
            const double open = c / sqrt(1 + (1 - c) * (1 - c) - 2 * (1 - c) * cos(om));
            const double low = (1 + a0) / 2 * sqrt((2 - 2 * cos(om)) / (1 + a0 * a0 - 2 * a0 * cos(om)));
            near_to(hp ? "DBAS" : "DWID", k, 20 * log10(with / without * (hp ? low : open)), -3.01, hz < 150 ? 0.4 : 0.1);
         }
      near_to("DWID over 127", 0, mu_value(MU_DWID, 90 << 16, 60 << 16), INFINITY, 0);
   }
   /* DPTH on PTCH: how far an LFO moves word 30, as the glide reads it, by wave and range; ADD: the same for velocity or key 127 */
   static MtHost h;
   const int32_t rest = 64 << 16;
   for (int wave = 0; wave < 11; ++wave)
      for (int range = 0; range < 8; ++range) {
         const int depth = 127 - 9 * range;
         memset(&h, 0, sizeof h);
         h.raw[0][L_DEST] = range * 16;
         h.raw[0][L_WAVE] = (wave * 128 + 10) / 11;
         h.raw[0][L_SPD] = 40;
         h.raw[0][L_DPTH] = depth;
         mt_host_reset(&h);
         h.word[W_TICK] = 2880;
         int32_t lo = rest, hi = rest;
         for (int b = 0; b < 60000; ++b) {
            mt_host_frame(&h, NULL);
            lo = h.block[W_PMOD] < lo ? h.block[W_PMOD] : lo;
            hi = h.block[W_PMOD] > hi ? h.block[W_PMOD] : hi;
         }
         MfPitch p;
         double st[2];
         for (int j = 0; j < 2; ++j) {
            mf_pitch_reset(&p, 0x3000);
            const int at = mf_pitch(&p, &trn0, 0x3000, 64 << 16, 0, 2880, j ? hi : lo, 0, 0, 0);
            mf_pitch_reset(&p, 0x3000);
            st[j] = (at - mf_pitch(&p, &trn0, 0x3000, 64 << 16, 0, 2880, rest, 0, 0, 0)) * 12 / 2048.0;
         }
         const MuKind kind = wave < 6 ? MU_DPTH : wave == 10 ? MU_DPTH_RND : wave & 1 ? MU_DPTH_DOWN : MU_DPTH_UP;
         const double want = mu_value(kind, depth << 16, range << 16), slack = 0.012 + 0.03 * fabs(want);
         if (kind == MU_DPTH || kind == MU_DPTH_RND) {
            near_to("DPTH up", 10 * wave + range, st[1], want, kind == MU_DPTH_RND ? slack + 0.08 * want : slack);
            near_to("DPTH down", 10 * wave + range, st[0], -want, kind == MU_DPTH_RND ? slack + 0.08 * want : slack);
            if (st[1] > want + 0.012 || st[0] < -want - 0.012) near_to("DPTH's reach", 10 * wave + range, fmax(st[1], -st[0]), want, 0);
         } else {
            near_to("DPTH's side", 10 * wave + range, want > 0 ? st[1] : st[0], want, slack);
            near_to("DPTH's other side", 10 * wave + range, want > 0 ? st[0] : st[1], 0, 0.012);
         }
      }
   for (int range = 0; range < 8; ++range)
      for (int add = -64; add < 64; add += 9 - (add == 62)) {
         memset(&h, 0, sizeof h);
         h.assign[3] = (MtAssign){0, range, mt_assign_value(127, 0, range, add)};
         mt_host_reset(&h);
         mt_host_rebuild(&h, NULL);
         near_to("ADD", 1000 * range + add, (h.block[W_PMOD] - rest) / 65536.0 * 2 * 0xb000 / 256 * 12 / 2048, mu_value(MU_ADD, (add + 64) << 16, range << 16), 1e-6);
      }
   /* TUNE: each machine's own frequency */
   for (int k = 0; k < 128; k += 9 - (k == 126)) {
      static MonoTrack t;
      double hz[2][MT_DYN + 1];
      for (int j = 0; j < 2; ++j)
         for (int m = 0; m <= MT_DYN; ++m) {
            track_words(w);
            w[W_ROUTE] = 1;
            w[W_PITCH] = (57 << 11) / 12;
            w[W_SYN + 7] = j ? k << 16 : 64 << 16;
            mt_reset(&t, m, w[W_PITCH]);
            for (int b = 0; b < 20; ++b) {
               int32_t out[2][16];
               w[W_NOTE] = b ? 0 : 0x81;
               mt_block(&t, w, out);
            }
            hz[j][m] = m == MT_SIN ? t.gnd.step : m == MT_SAW ? t.sw.freq[0] : m == MT_PULS ? t.sw.sub_inc[0] : m == MT_ENS ? t.sw.freq[0] : t.fm.car.inc;
         }
      for (int m = 0; m <= MT_DYN; ++m)
         if (m != MT_NOIS) near_to("TUNE", 1000 * m + k, 1200 * log2(hz[1][m] / hz[0][m]), mu_value(mu_kind(m, 7), k << 16, 0), 0.7);
   }
   /* SAW's and PULS's UNIW: the two detuned ones, in the machine's 5th harmonic; UNIL, SUB1 and SUB2: their levels */
   for (int m = MT_SAW; m <= MT_PULS; ++m) {
      const int32_t pitch = 0x4000;
      int32_t syn[8] = {127 << 16, 0, 0, 0, 0, 0, 0, 0};
      if (m == MT_PULS) syn[4] = 20 << 16;
      const double hz = ms_freq(pitch) / 16777216.0 / 8388608.0 * 0x17c6f9 * 44100 / 8192;   /* as the sub-sines have it */
      for (int k = 23; k < 128; k += 13) {
         syn[1] = (k << 16) + (k & 4 ? 0x7000 : -0x7000);   /* SAW rounds it */
         machine_run(m, syn, pitch, x, 1 << 16);
         const double up = mu_value(mu_kind(m, 1), syn[1], 0), down = 1200 * log2(2 - exp2(-up / 1200));
         const double main5 = strongest(x, 1 << 16, strongest(x, 1 << 16, 5 * hz, 0.5), 0.1);
         near_to("UNIW up", 1000 * m + k, 1200 * log2(strongest(x, 1 << 16, main5 * exp2(up / 1200), 0.1) / main5), up, 0.15);
         near_to("UNIW down", 1000 * m + k, -1200 * log2(strongest(x, 1 << 16, main5 * exp2(-down / 1200), 0.1) / main5), down, 0.15);
      }
      syn[1] = 100 << 16;
      const double up = mu_value(mu_kind(m, 1), syn[1], 0);
      const int sub[2] = {m == MT_SAW ? 5 : 2, m == MT_SAW ? 6 : 3};
      double full[3] = {1, 1, 1};
      for (int k = 127; k > 10; k -= 14) {
         syn[0] = syn[sub[0]] = k << 16;
         syn[sub[1]] = k << 16;
         machine_run(m, syn, pitch, x, 1 << 16);
         const double main5 = strongest(x, 1 << 16, strongest(x, 1 << 16, 5 * hz, 0.5), 0.1);
         const double level[3] = {line(x, 1 << 16, main5 * exp2(up / 1200), 44100), line(x, 1 << 16, hz / 2, 44100), line(x, 1 << 16, hz / 4, 44100)};
         for (int j = 0; j < 3; ++j) {
            if (k == 127) full[j] = level[j] / (127 / 128.0);
            near_to(j ? j == 1 ? "SUB1" : "SUB2" : "UNIL", 1000 * m + k, 20 * log10(level[j] / full[j]), mu_value(mu_kind(m, j ? sub[j - 1] : 0), k << 16, 0), 0.1);
         }
      }
      /* UNIL's 0 dB is the main one's own level */
      syn[0] = 0x7fffff; syn[sub[0]] = syn[sub[1]] = 0;
      machine_run(m, syn, pitch, x, 1 << 16);
      const double main5 = strongest(x, 1 << 16, strongest(x, 1 << 16, 5 * hz, 0.5), 0.1);
      near_to("UNIL's top", m, 20 * log10(line(x, 1 << 16, main5 * exp2(up / 1200), 44100) / line(x, 1 << 16, main5, 44100)), 0, 0.2);
   }
   /* PW on PULS and ENS: how much of the time the wave is up, or down; PWAD: how often it goes up and down */
   for (int m = MT_PULS; m <= MT_ENS; ++m)
      for (int k = 8; k < 128; k += 17) {
         int32_t syn[8] = {0};
         syn[4] = k << 16;
         if (m == MT_ENS) { syn[3] = 0x7fffff; syn[0] = syn[1] = syn[2] = 64 << 16; }   /* a pulse; the others are in unison: off */
         machine_run(m, syn, m == MT_ENS ? 0x2800 : 0x2000, x, 1 << 16);
         double steep = 0;
         int up = 0;
         bool is = false;
         for (int i = 1; i < 1 << 16; ++i) steep = fmax(steep, fabs(x[i] - x[i - 1]));
         for (int i = 1; i < 1 << 16; ++i) {   /* from edge to edge: its tops slope */
            if (fabs(x[i] - x[i - 1]) > 0.5 * steep) is = x[i] > x[i - 1];
            up += is;
         }
         near_to("PW", 1000 * m + k, 100.0 * (m == MT_ENS ? (1 << 16) - up : up) / (1 << 16), mu_value(MU_PW, syn[4], 0), 0.5);   /* ENS's is the time it is down */
      }
   for (int k = 20; k < 128; k += 35) {
      static MonoSwave sw;
      int32_t syn[8] = {0, 0, 0, 0, 64 << 16, k << 16, 0, 0}, y[16];
      double was = 0, first = -1, last = 0;
      int n = 0;
      ms_init(&sw, MT_PULS - MT_SAW);
      const int frames = 2756 * 8 / 64;   /* 64 blocks each, for 8 s */
      for (int f = 0; f < frames; ++f) {
         int up = 0;
         for (int b = 0; b < 64; ++b) {
            ms_block(&sw, syn, 0x4800, 0, y);
            for (int i = 0; i < 16; ++i) up += y[i] > 0;
         }
         const double duty = up / 1024.0 - 0.5;
         if (f > 10 && was < 0 && duty >= 0) {
            last = f - duty / (duty - was);
            if (first < 0) first = last; else ++n;
         }
         was = duty;
      }
      near_to("PWAD", k, n / ((last - first) * 1024 / 44100) / mu_value(MU_PWAD, k << 16, 0), 1, 0.02);
   }
   if (mu_value(MU_PWAD, 0, 0) != 0 || !(mu_value(MU_PWAD, 1 << 16, 0) > 0)) near_to("PWAD 0", 0, 1, 0, 0);
   /* FM+: 1FIN on the operator's own steps; 2VOL, 1VOL and the xENVs below the centre by level, above it by how their envelope falls; TONE */
   for (int k = 0; k < 128; k += 9 - (k == 126)) {
      double step[2];
      for (int j = 0; j < 2; ++j) {
         static MonoFm fm;
         int32_t syn[8] = {60 << 16, j ? k << 16 : 64 << 16, 0, 0, 0, 0, 64 << 16, 0}, out[16];
         mf_init(&fm, MF_STAT);
         for (int b = 0; b < 10; ++b) mf_block(&fm, syn, 0x2000, !b, out);
         const mf_acc from = fm.fbo.phase;
         mf_block(&fm, syn, 0x2000, 0, out);
         step[j] = (double)(((fm.fbo.phase - from) % ((mf_acc)0x2000 << 24) + ((mf_acc)0x2000 << 24)) % ((mf_acc)0x2000 << 24));
      }
      near_to("1FIN", k, step[1] / step[0], mu_value(MU_FINE, k << 16, 0), 1e-4);
   }
   static const struct { int m, id; } oper[] = {{MT_STAT, 5}, {MT_STAT, 2}, {MT_PAR, 1}, {MT_PAR, 3}, {MT_PAR, 5}, {MT_DYN, 2}, {MT_DYN, 5}};
   for (unsigned i = 0; i < sizeof oper / sizeof oper[0]; ++i) {
      int32_t syn[8] = {0};
      const int m = oper[i].m, id = oper[i].id, env = m == MT_PAR ? id / 2 : 0;
      for (int j = 0; j < 8; j += 2) if (m != MT_STAT || j == 0 || j == 4) syn[j] = 80 << 16;   /* ratios */
      if (m == MT_STAT) { syn[1] = 64 << 16; syn[2] = syn[5] = 0; }
      if (m == MT_DYN) { syn[0] = 64 << 16; syn[1] = syn[3] = 64 << 16; syn[2] = syn[5] = syn[6] = 0; syn[4] = 64 << 16; }
      syn[6] = m == MT_DYN ? 0 : 100 << 16;
      syn[id] = 64 << 16;
      const double ratio = m == MT_DYN ? 1 : mf_ratio_of(80 << 16) / 1048576.0, full = mod_level(m, syn, ratio, 700);
      near_to("an operator's top", i, full > 0.01, 1, 0);
      for (int k = 4; k <= 64; k += 12) {
         syn[id] = k << 16;
         near_to(id == 5 && m == MT_STAT ? "2VOL" : "1ENV", 1000 * i + k, 20 * log10(mod_level(m, syn, ratio, 700) / full), mu_value(mu_kind(m, id), k << 16, 0), 0.15);
      }
      if (mu_kind(m, id) == MU_OPER) {   /* above the centre louder, by the sample before added in */
         for (int k = 64; k < 128; k += 7 - (k == 120)) {
            syn[id] = k << 16 | (k & 1) * 0x8000;
            near_to("an operator above its centre", 1000 * i + k, 20 * log10(mod_level(m, syn, ratio, 700) / full), mu_value(MU_OPER, syn[id], 0), 0.02);
         }
         continue;
      }
      for (int k = 70; k < 128; k += 8) {
         static MonoFm fm;
         int32_t mod[MF_N];
         long n = 0;
         mf_init(&fm, m - MT_STAT);
         syn[id] = k << 16 | 0x8000;
         fm.env[env] = MF_ONE;
         const double want = mu_value(MU_ENV, syn[id], 0);
         if (want > 200000) continue;   /* minutes */
         for (; fm.env[env] > MF_ONE / 1000; ++n) { if (m == MT_STAT) mf_stat(&fm, syn, 1 << 20, mod); else if (m == MT_PAR) mf_par(&fm, syn, 1 << 20, mod); else mf_dyn(&fm, syn, 1 << 20, mod); }
         near_to("an envelope's fall", 1000 * i + k, n * 16 / 44.1, want, 1.1 * 16 / 44.1 + 0.002 * want);
      }
   }
   for (int m = MT_STAT; m <= MT_PAR; ++m)
      for (int k = 10; k < 112; k += 10) {   /* two poles at 88.2 kHz, behind an operator that is differentiated */
         int32_t syn[8] = {0};
         syn[m == MT_STAT ? 4 : 0] = 80 << 16;
         syn[m == MT_STAT ? 5 : 1] = 64 << 16;
         syn[6] = k << 16 | 0xffff;
         const double hz = mu_value(MU_TONE, syn[6], 0), level = mod_level(m, syn, mf_ratio_of(80 << 16) / 1048576.0, hz) / (2 * sin(M_PI * hz / 88200));
         near_to("TONE", 1000 * m + k, 20 * log10(level), -3.01, hz < 100 ? 0.2 : 0.05);
      }
}

/* ---- 2.7: MIX, RINGMOD's MIX, NOIS's ST, SAW's UNIX, ENS's CHRL, the LFOs' INTL, PHASER's DEP ------------- */

static uint32_t noise_seed;
static double noise(void) { noise_seed = noise_seed * 1664525u + 1013904223u; return ((int32_t)noise_seed >> 8) / 8388608.0 * 0.4; }
static void more_values(void) {
   enum { N = 4096 };
   static double y[5][N];
   static const int at[5] = {0, 32, 64, 96, 127};
   /* MIX: (1 - MIX) x dry + MIX x wet, so the output moves along a line with MIX, the dry alone at 0; where the wet comes later than the
      first sample (REVERB, CHORUS), an impulse's first sample is the dry's share, 1 - MIX. RINGMOD: the input at 127/128 - MIX, the ring at MIX */
   static const int mixed[6] = {MT_REVERB, MT_CHORUS, MT_DYNAMIX, MT_PHASER, MT_FLANGER, MT_RINGMOD};
   for (int i = 0; i < 6; ++i)
      for (int imp = 0; imp < 2; ++imp) {
         const int m = mixed[i];
         if (imp && m != MT_REVERB && m != MT_CHORUS) continue;
         for (int k = 0; k < 5; ++k) {
            fx_knobs(64, 64, 64, at[k], 64, m == MT_DYNAMIX ? 0 : 64, 64, 64);   /* DYNAMIX's GAIN 64 would clip */
            fx_start(m);
            noise_seed = 7;
            for (int b = 0; b < N / MT_FRAMES; ++b) {
               double x[MT_FRAMES], o[2][MT_FRAMES];
               for (int j = 0; j < MT_FRAMES; ++j) x[j] = imp ? (b || j ? 0 : 0.5) : noise();
               fx_block(x, o);
               memcpy(y[k] + b * MT_FRAMES, o[0], sizeof o[0]);
            }
         }
         const MuKind kind = mu_kind(m, 3);
         if (imp) {
            for (int k = 1; k < 5; ++k) near_to("MIX's dry", 1000 * m + at[k], y[k][0] / y[0][0], 1 - mu_value(kind, at[k] << 16, 0) / 100, 2e-6);
            continue;
         }
         double worst = 0;
         for (int k = 1; k < 4; ++k) {
            const double t = mu_value(kind, at[k] << 16, 0) / 100;
            for (int n = 0; n < N; ++n) {
               const double want = m == MT_RINGMOD ? (1 - t) * y[0][n] + t * y[4][n] : y[0][n] + 2 * t * (y[2][n] - y[0][n]);
               worst = fmax(worst, fabs(y[k][n] - want));
            }
         }
         near_to(m == MT_RINGMOD ? "RINGMOD's MIX" : "MIX", m, worst * 8388608, 0, m == MT_RINGMOD ? 8 : 4);   /* LSBs */
      }
   /* NOIS's ST: the left minus the right is ST times the two noises' difference, none at 0; STON 64 */
   {
      double diff[5];
      for (int k = 0; k < 5; ++k) {
         static MonoGnd g;
         int32_t syn[8] = {at[k] << 16, 64 << 16, 64 << 16}, out[2][MG_FRAMES];
         mg_init(&g, 1);
         double e = 0;
         for (int b = 0; b < 2000; ++b) {
            mg_block(&g, syn, 0, out);
            for (int j = 0; j < MG_FRAMES; ++j) e += pow((out[0][j] - out[1][j]) / 8388608.0, 2);
         }
         diff[k] = sqrt(e);
      }
      for (int k = 0; k < 5; ++k)
         near_to("ST", at[k], diff[k] / diff[4], mu_value(MU_WIDE, at[k] << 16, 0) / mu_value(MU_WIDE, 127 << 16, 0), 2e-4);
   }
   /* SAW's UNIX: the inner pair, detuned half as far, against the outer pair at UNIL */
   {
      static double x[1 << 16];
      const int32_t pitch = 0x4000;
      const double hz = ms_freq(pitch) / 16777216.0 / 8388608.0 * 0x17c6f9 * 44100 / 8192;
      for (int k = 32; k < 128; k += 32 - (k == 96)) {
         const int32_t syn[8] = {127 << 16, 100 << 16, k << 16};
         machine_run(MT_SAW, syn, pitch, x, 1 << 16);
         const double up = mu_value(MU_UNIW, syn[1], 0), main5 = strongest(x, 1 << 16, strongest(x, 1 << 16, 5 * hz, 0.5), 0.1);
         const double outer = line(x, 1 << 16, strongest(x, 1 << 16, main5 * exp2(up / 1200), 0.1), 44100);
         const double inner = line(x, 1 << 16, strongest(x, 1 << 16, main5 * exp2(up / 2400), 0.1), 44100);
         near_to("UNIX", k, 20 * log10(inner / outer), mu_value(mu_kind(MT_SAW, 2), syn[2], 0), 0.15);
      }
   }
   /* ENS's CHRL: the chorus at CHRL and the dry at 1 - CHRL, once its smoothing has settled */
   for (int k = 0; k < 5; ++k) {
      static MonoTrack t;
      int32_t w[MT_WORDS], out[2][MT_FRAMES];
      track_words(w);
      w[W_ROUTE] = 1;
      w[W_SYN + 5] = at[k] << 16;
      mt_reset(&t, MT_ENS, w[W_PITCH]);
      for (int b = 0; b < 400; ++b) mt_block(&t, w, out);
      near_to("CHRL", at[k], 100 * t.sw.level / 8388608.0, mu_value(mu_kind(MT_ENS, 5), w[W_SYN + 5], 0), 0.02);
   }
   /* INTL: the LFO's gate goes on and off, a cycle of both in the whole notes its text says, at any tempo */
   for (int k = 1; k < 128; k += 9 - (k == 118)) {
      static MtHost h;
      memset(&h, 0, sizeof h);
      h.raw[0][L_INTL] = k;
      mt_host_reset(&h);
      const int bpm = 60 + k % 5 * 50;
      h.word[W_TICK] = 24 * bpm;
      int flips = 0, first = -1, last = -1, was = h.lfo[0].gate;
      for (int f = 0; f < 200000; ++f) {
         const int32_t count = h.lfo[0].count;
         mt_host_frame(&h, NULL);
         if (h.lfo[0].gate_open != was || h.lfo[0].gate_count != count) {
            near_to("INTL applied gate", k, h.lfo[0].gate_open, was, 0);
            near_to("INTL applied timer", k, h.lfo[0].gate_count, count, 0);
            break;
         }
         if (h.lfo[0].gate != was) { was = h.lfo[0].gate; last = f; if (first < 0) first = f; else ++flips; }
      }
      const double whole = 2.0 * (last - first) / flips * 48 / 44100 * bpm / 240;
      near_to("INTL", k, whole / mu_value(MU_INTL, k << 16, 24 * bpm), 1, 0.002);
   }
   near_to("INTL 0", 0, mu_value(MU_INTL, 0, 2880), 0, 0);
   /* PHASER's DEP: the middle notch at the sweep's two ends, from the coefficient the phaser settles to */
   for (int c = 8; c < 128; c += 24)
      for (int d = 0; d < 128; d += 21) {
         fx_knobs(c, d, 0, 64, 64, 0, 0, 64);
         fx_start(MT_PHASER);
         const double zero[MT_FRAMES] = {0};
         double o[2][MT_FRAMES];
         for (int b = 0; b < 2000; ++b) fx_block(zero, o);
         const double g = (fx.phaser.center / 16777216.0 / 8388608.0 - 0.5) * 2, span = fx.phaser.span / 8388608.0;
         const double got = span > 0 ? log2(mu_notch(g + span) / mu_notch(g - span)) : 0;
         near_to("DEP", 1000 * c + d, got, mu_value(MU_DEP_PH, d << 16, c << 16), 2e-3);
      }
   /* the blends, each a line between its sounds: NOIS's RED (white x 1/4, pink, red), ENS's WAVE (saw, pulse), RINGMOD's WAVE (sine, triangle,
      square, with DC in and MIX 127) and EXT (the internal carrier and the external one) */
   for (int kind = 0; kind < 4; ++kind) {
      static double z[5][N];
      static const int at3[5] = {0, 32, 64, 96, 127};
      for (int k = 0; k < 5; ++k) {
         if (kind == 0) {
            static MonoGnd g;
            int32_t syn[8] = {64 << 16, at3[k] << 16, 64 << 16}, out[2][MG_FRAMES];
            mg_init(&g, 1);
            for (int b = 0; b < N / MG_FRAMES; ++b) { mg_block(&g, syn, 0, out); for (int j = 0; j < MG_FRAMES; ++j) z[k][b * MG_FRAMES + j] = out[0][j] / 8388608.0; }
         } else if (kind == 1) {
            const int32_t syn[8] = {0, 0, 0, at3[k] << 16, 40 << 16};
            machine_run(MT_ENS, syn, 0x3000, z[k], N);
         } else {
            fx_knobs(kind == 2 ? at3[k] : 0, kind == 3 ? at3[k] : 0, 0, 127, 0, 0, 0, 64);
            fx_start(MT_RINGMOD);
            noise_seed = 3;
            for (int b = 0; b < N / MT_FRAMES; ++b) {
               double x[MT_FRAMES], o[2][MT_FRAMES];
               for (int j = 0; j < MT_FRAMES; ++j) {
                  x[j] = kind == 2 ? 0.25 : noise();
                  fx.ext[0][j] = fx.ext[1][j] = (int32_t)lrint(0.5 * sin(2 * M_PI * 3000.0 * (b * MT_FRAMES + j) / 44100) * 8388607);
               }
               fx_block(x, o);
               memcpy(z[k] + b * MT_FRAMES, o[0], sizeof o[0]);
            }
         }
      }
      const MuKind mk = kind == 0 ? MU_RED : kind == 1 ? MU_EWAVE : kind == 2 ? MU_RWAVE : MU_RING;
      const double top = mu_value(mk, 127 << 16, 0);
      double worst = 0;
      for (int k = 1; k < 4; ++k) {
         const double x = mu_value(mk, at3[k] << 16, 0) / (mk == MU_RING ? 100 : 1);
         for (int n = 0; n < N; ++n) {
            double want;
            if (mk == MU_RED || mk == MU_RWAVE) want = x <= 1 ? (1 - x) * z[0][n] + x * z[2][n] : z[2][n] + (x - 1) / (top - 1) * (z[4][n] - z[2][n]);
            else want = (1 - x) * z[0][n] + x * z[4][n];
            worst = fmax(worst, fabs(z[k][n] - want));
         }
      }
      static const char *const name[4] = {"RED", "ENS's WAVE", "RINGMOD's WAVE", "EXT"};
      near_to(name[kind], 0, worst * 8388608, 0, kind == 2 ? 600 : kind == 1 ? 200 : 12);   /* LSBs: RINGMOD's carrier goes through a DC blocker x 16, ENS's heights are cut off and integrated */
   }
   /* SAW's SUBX: the octave down against the fundamental grows with the share of the raised impulses, (high - low) / (high + low), the oscillator's
      filters taking the same from it on any one note (4.7 dB at 58 Hz to 7 dB at 1.9 kHz) */
   {
      static double x[1 << 16];
      for (int pitch = 0x1800; pitch <= 0x4000; pitch += 0x1400) {
         const double hz = ms_freq(pitch) / 16777216.0 / 8388608.0 * 0x17c6f9 * 44100 / 8192;
         double top = 0;
         for (int k = 127; k > 0; k -= 17) {
            const int32_t syn[8] = {0, 0, 0, 0, k << 16};
            machine_run(MT_SAW, syn, pitch, x, 1 << 16);
            const double f = strongest(x, 1 << 16, hz, 0.1), ratio = line(x, 1 << 16, f / 2, 44100) / line(x, 1 << 16, f, 44100);
            if (k == 127) top = ratio;
            near_to("SUBX", 1000 * (pitch >> 11) + k, ratio / top, mu_value(MU_SUBX, k << 16, 0) / mu_value(MU_SUBX, 127 << 16, 0), 0.01);
         }
      }
      near_to("SUBX 0", 0, mu_value(MU_SUBX, 0, 0), 0, 0);
   }
   /* ENS's CHRW: each side's chorus on the other at 1 - CHRW / 2. The chorus alone, mono in, centred: the left and right together less the
      dry part are (1 + across) / 2 of what they are at CHRW 0 */
   {
      enum { B = 600 };
      static double sum0[B * MS_FRAMES];
      int32_t pan[2];
      ms_pan(0x400000, pan);
      for (int k = 0; k < 128; k += 21) {
         static MonoSwave sw;
         const int32_t syn[8] = {0, 0, 0, 0, 0, 127 << 16, k << 16};
         ms_init(&sw, MS_ENS);
         noise_seed = 11;
         double num = 0, den = 0;
         for (int b = 0; b < 300 + B; ++b) {
            int32_t io[2][MS_FRAMES], in[MS_FRAMES];
            for (int j = 0; j < MS_FRAMES; ++j) in[j] = io[0][j] = io[1][j] = (int32_t)lrint(noise() * 8388607);
            const double dry = 1 - sw.level / 8388608.0;
            ms_chorus(&sw, syn, pan, io);
            if (b < 300) continue;
            for (int j = 0; j < MS_FRAMES; ++j) {
               const int n = (b - 300) * MS_FRAMES + j;
               const double s2 = (io[0][j] + io[1][j] - 2 * dry * in[j]) / 8388608.0;
               if (k == 0) sum0[n] = s2;
               num += s2 * sum0[n];
               den += sum0[n] * sum0[n];
            }
         }
         near_to("CHRW", k, 20 * log10(2 * num / den - 1), mu_value(MU_CHRW, k << 16, 0), 0.02);
      }
   }
   /* the FM+ feedbacks: the phase the operator's own last sample moves it by, at its largest, in a table of 8192 */
   for (int m = MT_STAT; m <= MT_DYN; m += 2)
      for (int k = 16; k < 128; k += 37) {
         static MonoFm fm;
         int32_t syn[8] = {64 << 16, 64 << 16, 64 << 16, 64 << 16, 64 << 16, 64 << 16, 64 << 16, 64 << 16}, out[16];
         syn[m == MT_STAT ? 3 : 6] = k << 16;
         mf_init(&fm, m - MT_STAT);
         double most = 0;
         for (int b = 0; b < 4000; ++b) {
            mf_block(&fm, syn, 0x3000 + b % 7, !b, out);
            most = fmax(most, fabs((double)fm.fbo.fb / 16777216));
         }
         near_to("an FM+ feedback", 1000 * m + k, 2 * M_PI * most / 8192 / mu_value(MU_FBFM, k << 16, 0), 1, 0.01);
      }
   /* DYN's 1FEN: how far its envelope moves operator 1's frequency in the first block, x 1FRQ's ratio; 1VEN: the level operator 1 starts at */
   for (int r = 32; r < 128; r += 32)
      for (int k = 0; k < 128; k += 9 - (k == 126)) {
         static MonoFm fm;
         int32_t syn[8] = {r << 16, k << 16, 64 << 16, 64 << 16, 64 << 16, 0, 0, 64 << 16}, mod[MF_N];
         const mf_acc base = mf_sat48(mf_dmul(0x0be37c, mf_freq(0x3000)));
         double inc[2];
         for (int j = 0; j < 2; ++j) {
            syn[1] = j ? k << 16 : 64 << 16;
            mf_init(&fm, MF_DYN);
            mf_trig(&fm, syn);
            mf_dyn(&fm, syn, base, mod);
            inc[j] = (double)fm.op[0].inc;
         }
         near_to("1FEN", 1000 * r + k, (inc[1] - inc[0]) * 88200 / (8192.0 * 16777216), mu_value(MU_FEN, k << 16, r << 16), 1e-6 + 1e-6 * fabs(mu_value(MU_FEN, k << 16, r << 16)));
      }
   for (int v = 16; v < 128; v += 24)
      for (int k = 0; k < 128; k += 9 - (k == 126)) {
         static MonoFm fm;
         int32_t syn[8] = {16 << 16, 64 << 16, v << 16, 64 << 16, 64 << 16, 0, 0, 64 << 16}, mod[MF_N];
         const mf_acc base = mf_sat48(mf_dmul(0x0be37c, mf_freq(0x1800)));   /* a low operator, where adding the sample before is the gain 1VOL's text has */
         double e[2] = {0, 0};
         for (int j = 0; j < 2; ++j) {
            syn[3] = j ? k << 16 : 64 << 16;
            mf_init(&fm, MF_DYN);
            mf_trig(&fm, syn);
            const int32_t env0 = fm.env[1];
            for (int b = 0; b < 300; ++b) {   /* the envelope held where its first block has it: the operator in that block rises from 0 */
               fm.env[1] = env0;
               mf_dyn(&fm, syn, base, mod);
               if (b >= 200) for (int i = 0; i < MF_N; ++i) e[j] += (double)mod[i] * mod[i];
            }
         }
         const double want = mu_value(MU_VEN, k << 16, v << 16) - mu_value(MU_VEN, 64 << 16, v << 16);
         if (want > -60) near_to("1VEN", 1000 * v + k, 10 * log10(e[1] / e[0]), want, 0.15);
      }
}

/* The editor reads the actual additions. Start from a locked BASE with a
 * host offset. Clipping after each source differs from clipping their sum. */
static void check_motion(void) {
   MtHost h = {0};
   int32_t mod[MT_LOCKS] = {0};
   const int id = 16, one = 65536;
   h.knob[id] = 24 * one;
   mt_host_reset(&h);
   mt_host_lock(&h, id, 58 * one);
   mod[id] = 24 * one;
   for (int l = 0; l < 3; ++l) {
      h.lfo[l].page = 3;
      h.lfo[l].gate = 1;
   }
   h.lfo[0].acc = 60 * one;
   h.lfo[1].acc = -40 * one;
   h.lfo[2].acc = 20 * one;
   mt_host_rebuild(&h, mod);
   near_to("unmodulated lock", 0, h.word[W_BASE], 58 * one, 0);
   near_to("after host", 0, h.lfo[0].before, 82 * one, 0);
   near_to("upper clip", 0, h.lfo[0].after, 0x7effff, 0);
   near_to("post-clip subtraction", 1, h.lfo[1].after, 0x7effff - 40 * one, 0);
   near_to("all three", 2, h.lfo[2].after, 0x7effff - 20 * one, 0);
   near_to("last endpoint reaches DSP", 2, h.lfo[2].after, h.block[W_BASE], 0);
   mod[id] = -54 * one;
   h.lfo[0].gate = 0;
   mt_host_rebuild(&h, mod);
   near_to("gate clears previous target", 0, h.lfo[0].target, 0, 0);
   near_to("first open gate", 1, h.lfo[1].before, 4 * one, 0);
   near_to("lower clip", 1, h.lfo[1].after, 0, 0);
   near_to("addition after lower clip", 2, h.block[W_BASE], 20 * one, 0);
   h.lfo[1].acc = -2 * one;
   h.lfo[2].acc = 2 * one;
   mt_host_rebuild(&h, mod);
   near_to("opposing movements cancel", 2, h.lfo[2].after, h.lfo[1].before, 0);
   h.lfo[2].page = 5;
   h.lfo[2].dest = L_SPD;
   h.raw[0][L_SPD] = 77;
   mt_host_rebuild(&h, mod);
   near_to("retargeted LFO", 2, h.lfo[2].target, 5 * 8 + L_SPD, 0);
   near_to("LFO to LFO", 2, h.lfo[2].after, 79 * one, 0);
   near_to("LFO to LFO readout", 2, h.lfo[2].after, h.shadow[0][L_SPD], 0);
}

/* Check the readouts against the oscillators' phases, the counters and the actual gains. */
static void check_machine_units(void) {
   static const int at[] = {0, 1, 16, 32, 63, 64, 96, 127};
   int32_t out[16];
   for (unsigned j = 0; j < sizeof at / sizeof *at; ++j) {
      const int k = at[j], w = k << 16;
      const double hz = 44100.0 / (16 * 16777216);
      {
         MonoSid s = {0};
         int32_t syn[8] = {w, w, 0, 0x400000, 0, 0, w};
         sid_init(&s);
         sid_block(&s, syn, ms_freq(10000), 0, 0, out);
         near_to("MFRQ", k, (s.y[0x18] & 0xffffff) * hz, mu_value(MU_MFRQ, w, 0), 0.001);
         near_to("SID PWAD", k, s.y[0x19] * hz, mu_value(MU_PWAD, w, 0), 0.00001);
         syn[1] = s.y[0x19] = 0;
         int positive = 0;
         for (int i = 0; i < 256; ++i) {
            s.y[0x17] = dp_sx((i << 16) + 0x8000);
            sid_block(&s, syn, 0, 0, 0, out);
            positive += s.y6d[0] > 0;
         }
         near_to("SID PW", k, 100.0 * positive / 256, mu_value(MU_SID_PW, w, 0), 0);
      }
      {
         MonoWave s = {0};
         int32_t syn[8] = {0, w, w, 0, 0x400000, w};
         dw_init(&s);
         dw_block(&s, syn, ms_freq(10000), 0, 0, out);
         near_to("WP", k, 100.0 * (s.y[0x1f] - 512) / 512, mu_value(MU_MIX, w, 0), 0.01);
         near_to("WPM", k, s.y[0x17] * hz, mu_value(MU_WPM, w, 0), 0.00001);
         int blocks = 1;
         while (s.y[0x19] && blocks < 1000) { dw_block(&s, syn, ms_freq(10000), 0, 0, out); ++blocks; }
         near_to("SFRQ", k, k ? 44100.0 / 16 / blocks : blocks - 1, mu_value(MU_SFRQ, w, 0), 0.001);
      }
      {
         MonoVo6 s = {0};
         int32_t syn[8] = {w, w, 0, 0, 0, w, w};
         mv_init(&s, syn);
         mv_block(&s, syn, ms_freq(10000), 0, 1, out);
         for (int i = 0; i < 2; ++i) {
            const double a = acos(s.ramp[0][i][1] / (double)mv_cosk[i]);
            near_to(i ? "VOC2" : "VOC1", k, a * 44100 / (2 * acos(-1.0)), mu_value(i ? MU_VOC2 : MU_VOC1, w, 0), 0.1);
         }
         syn[4] = 19 << 16;   /* F */
         mv_trig(&s, syn, 0);
         near_to("CLEN", k, s.c_hold * 16 / 44.1, mu_value(MU_CLEN, w, syn[4]), 0.001);
         near_to("CVOL", k, 20 * log10(s.c_vol / 8388608.0), mu_value(MU_CVOL, w, syn[4]), 0.001);
      }
      {
         MonoBbox s = {0};
         int32_t syn[8] = {w, w, 0, 0, w, w};
         db_trig(&s, syn, 0);
         const int length = dp_drum[1] - dp_drum[0] - 1;
         near_to("STRT", k, s.y[0x14] - dp_drum[0], floor(length * mu_value(MU_STRT, w, 0) / 100), 0);
         near_to("RTRG", k, s.y[0x19] == 0x7fffff ? INFINITY : s.y[0x19] + 1, mu_value(MU_RTRG, w, 0), 0);
         s.y[0x19] = 1;
         int blocks = 0;
         while (s.y[0x19] && blocks < 3000) { db_block(&s, syn, 0x400000, out); ++blocks; }
         near_to("RTIM", k, blocks * 16 / 44.1, mu_value(MU_RTIM, w, 0), 0.001);
         const double step = dp_ulong(s.y[0x12], s.y[0x13]);
         syn[0] = 64 << 16;
         db_block(&s, syn, 0x400000, out);
         near_to("PTCH", k, 12 * log2(step / dp_ulong(s.y[0x12], s.y[0x13])), mu_value(MU_PTCH, w, 0), 0.01);
      }
      for (int i = 0; i < 3; ++i) {
         const int tick = (int[]){720, 2880, 7200}[i];
         MonoDdrw s = {0};
         int32_t syn[8] = {0, w, 0, w, w, 0, w};
         dd_init(&s, syn);
         dd_block(&s, syn, ms_freq(10000), tick, out);
         const double step = ms_long(s.x[0x10], (uint32_t)s.y[0x10]);
         syn[2] = 0x20000;
         syn[5] = 96 << 16;
         dd_block(&s, syn, ms_freq(10000), tick, out);
         for (int voice = 1; voice <= 2; ++voice) {
            const double ratio = ms_long(s.x[16 * voice], (uint32_t)s.y[16 * voice]) / step;
            near_to("DDRW WID", k, 1200 * log2(ratio), mu_dd_cents(syn[5], w, voice), 0.001);
         }
         const double blocks = ceil(0x7fff00 / (double)s.y[0x2c]);
         near_to("DDRW TIME", k, blocks * 16 * tick / (44100.0 * 5760), mu_value(MU_DTIME, w, tick), 0.000001);
         near_to("DDRW MIX", k, s.y[0x37] * 100.0 / 0x547ae1, mu_value(MU_DMIX, w, 0), 0.001);
         near_to("DDRW BR", k, mu_value(MU_BR, w, 0), 16 - 12 * k / 128.0, 0.2);
      }
      {
         MonoKernel s = {0};
         int32_t words[MT_WORDS] = {0};
         words[W_MSUS] = w;
         s.stage = 5;
         mk_env(&s, words);
         near_to("MULTI SUS", k, 20 * log10(mc_sat(mc_mpy(s.env, s.env)) / 8388608.0), mu_value(MU_MSUS, w, 0), 0.001);
         words[W_MREL] = w;
         s.stage = 2;
         s.env = MC_ONE;
         int n = 0;
         while (mc_sat(mc_mpy(s.env, s.env)) > 8388 && n < 1000000) { mk_env(&s, words); ++n; }
         near_to("MULTI REL", k, n == 1000000 ? INFINITY : n * 16 / 44.1, mu_value(MU_MFALL, w, 0), 0.4);
      }
   }
}

int main(void) {
   mt_tables();
   check_motion();
   check_machine_units();
   int bad = 0;
   uint32_t t = 2166136261u;
   for (int k = 0; k < 127; ++k) t = st_fnv(t, mt_fdecay[k]);
   if (t != EXPECT_TABLE) { printf("FAIL filter decay table: 0x%08x\n", t); bad = 1; }
   {
      uint32_t d = 2166136261u;
      for (int k = 0; k < 4096; ++k) d = st_fnv(d, sid_mix[k]);
      for (int k = 0; k < DP_ROM_WORDS; ++k) d = st_fnv(d, dp_rom_at(DP_ROM + (uint32_t)k));
      for (int k = 0; k < 64 * 2048; ++k) d = st_fnv(d, dp_bank_at(NULL, DP_BANK + (uint32_t)k));
      for (int r = 0; r < 10; ++r) for (int k = 0; k < 32; ++k) d = st_fnv(d, dp_fir[r][k]);
      for (int r = 0; r < 3; ++r) for (int k = 0; k < 129; ++k) d = st_fnv(d, dp_ratio[r][k]);
      for (int k = 0; k < 128; ++k) d = st_fnv(d, dp_rate[k]);
      if (d != EXPECT_DPRO) { printf("FAIL SID and DigiPRO tables: 0x%08x\n", d); bad = 1; }
   }
   const uint32_t hh = host_hash(0), ha = host_hash(1);
   if (hh != EXPECT_HOST) { printf("FAIL main CPU (LFOs, slew): 0x%08x\n", hh); bad = 1; }
   if (ha != EXPECT_HOST_ASSIGN) { printf("FAIL main CPU with KIT ASSIGN: 0x%08x\n", ha); bad = 1; }
   static MtHost h;
   static MonoTrack track;
   for (int m = 0; m < MT_MACHINES; ++m) {
      st_seed = 1000u + (uint32_t)m;
      st_kit(&h, m);
      mt_reset(&track, m, h.word[W_PITCH]);
      if (m == MT_GND) track.none = 1;   /* the kernel's machine 0: a track has it from power-on, unassigned */
      st_in_seed = 99;
      uint32_t x = 2166136261u;
      for (long b = 0; b < 12000; ++b) {
         if (b % 3 == 0) st_frame(&h, b / 3);
         if (MT_FX(m)) st_input(b, track.in, track.ext);
         int32_t out[2][MT_FRAMES];
         mt_block(&track, h.block, out);
         for (int i = 0; i < MT_FRAMES; ++i) { x = st_fnv(x, out[0][i]); x = st_fnv(x, out[1][i]); }
         h.block[W_NOTE] = h.block[W_FTRIG] = 0;
      }
      if (x != expect_track[m]) { printf("FAIL machine %d: 0x%08x\n", m, x); bad = 1; }
   }
   /* SCALE SETUP (checked against the firmware): with length and speed unchanged,
    * clocking keeps the playhead where mt_seq_at places it after a jump, and each step runs on its first clock */
   for (int len = 2; len <= MT_STEPS; ++len)
      for (int sp = 0; sp < 4; ++sp) {
         MtSeq q = {0}, r = {0};   /* one pattern: 0 playing, and next */
         mt_seq_at(&q, -500, len, sp);
         for (int64_t c = -500; c < 2500 && !bad; ++c) {
            const int n = mt_clocks[sp], into = (int)(((c % n) + n) % n), run = mt_seq_clock(&q, sp, len, sp);
            const int64_t steps = (c - into) / n;
            mt_seq_at(&r, c + 1, len, sp);
            if (memcmp(&q, &r, sizeof q) || run != (into ? -1 : (int)(((steps % len) + len) % len))) {
               printf("FAIL playhead: length %d speed %d clock %lld\n", len, sp, (long long)c);
               bad = 1;
            }
         }
      }
   /* what SPD's note values rest on: a cycle lasts 512 / (SPD x MULT) beats. Over 300 steps of 384 samples the
    * phase is within one unit of the step's own rounding, which the remainder carries. */
   for (int tick = 720; tick <= 7200 && !bad; tick += 1296)
      for (int mult = 0; mult < 7; ++mult)
         for (int spd = 0; spd < 128 && !bad; ++spd) {
            memset(&h, 0, sizeof h);
            h.shadow[0][L_SPD] = spd << 16;
            h.shadow[0][L_MULT] = ((mult * 128 + 6) / 7) << 16;
            int64_t phase = 0;
            for (int n = 0; n < 300; ++n) { mt_lfo_step(&h, 24, tick); phase += h.lfo[0].inc; }
            const double beats = 300 * 384 / 44100.0 * tick / 24 / 60, cycles = beats * (spd << mult) / 512;
            if (fabs(phase / 8388608.0 - cycles) > (64 << mult) / 8388608.0) {
               printf("FAIL cycle: SPD %d MULT %d tick %d: %.9g, not %.9g\n", spd, 1 << mult, tick, phase / 8388608.0, cycles);
               bad = 1;
            }
         }
   /* what DTIM's rest on: the echo of a step comes (DTIM + 1) / 256 of a whole note after it, DTIM rounded, give or
    * take the 2 to 4 samples of the delay's own filters and a thousandth where the line is slowed down */
   static MonoDelay dl;
   for (int bpm = 60; bpm <= 300 && !bad; bpm += bpm < 120 ? 60 : 180)
      for (int k = 0; k < 255 && !bad; ++k) {   /* halves too: 63.5 is 64's */
         const int32_t ctl[MD_CONTROLS] = {k << 15, 0, 0, 127 << 16, 127 << 16}, full = 0x400000;
         const double want = ((k + 1) / 2 + 1) / 256.0 * 240 / bpm * 44100;
         md_reset(&dl);
         md_settle(&dl, ctl[MD_TIME], (uint32_t)(24 * bpm));
         int64_t n = 0;
         int came = 0;
         for (; !came && n < 1.1 * want + 400; n += !came) {
            static int32_t in[2][MD_FRAMES], out[2][MD_FRAMES];
            const int j = (int)(n % MD_FRAMES);
            if (!j) {
               for (int i = 0; i < MD_FRAMES; ++i) in[0][i] = in[1][i] = n ? full : 0;   /* it steps at sample 16 */
               md_block(&dl, ctl, (uint32_t)(24 * bpm), (const int32_t (*)[MD_FRAMES])in, out);
            }
            came = abs(out[0][j]) > full * 0.45;
         }
         const double off = n - MD_FRAMES - want;
         if (!came || off < -0.0012 * want - 1 || off > 0.0012 * want + 5) {
            printf("FAIL echo: DTIM %.1f at %d BPM after %.0f samples, not %.0f\n", k / 2.0, bpm, off + want, want);
            bad = 1;
         }
      }
   {  /* VO-6's tables, built from formulas: the hash is the firmware's own tables' */
      uint32_t x = 2166136261u;
      mv_tables();
      for (int k = 0; k < 4; ++k) for (int i = 0; i < MV_GAINS; ++i) x = st_fnv(x, mv_gain[k][i]);
      for (int i = 0; i < 256; ++i) x = st_fnv(x, mv_log[i]);
      if (x != 0x4131e66du) { printf("FAIL VO-6's tables: 0x%08x\n", x); bad = 1; }
   }
   {  /* a kit's SysEx dump: the hash is the one of the message the unit's own sender makes of the same memory */
      static uint8_t mem[MX_KIT_SIZE], msg[MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE], back[MX_KIT_SIZE];
      uint32_t r = 12345, x = 2166136261u;
      for (int i = 0; i < MX_KIT_SIZE;) {   /* runs of every length, bytes of 0x80 and more */
         r = r * 1664525u + 1013904223u;
         const int run = (int)(r >> 24) % 24 == 0 ? 2 + (int)(r >> 8 & 0xff) : 1;
         for (int j = 0; j < run && i < MX_KIT_SIZE; ++j) mem[i++] = (uint8_t)(r >> 16);
      }
      const int n = mx_dump(MX_KIT, MX_KIT_VERSION, 37, mem, MX_KIT_SIZE, msg, runs);
      int version = 0, number = 0;
      for (int i = 0; i < n; ++i) x = st_fnv(x, msg[i]);
      if (x != KIT_HASH || mx_open(msg, n, &version, &number, back, MX_KIT_SIZE) != MX_KIT_SIZE || memcmp(mem, back, MX_KIT_SIZE) || version != MX_KIT_VERSION || number != 37) {
         printf("FAIL: a kit's dump 0x%08x, %d bytes\n", x, n);
         bad = 1;
      }
      msg[n - 4] ^= 1;
      if (mx_open(msg, n, &version, &number, back, MX_KIT_SIZE) >= 0) { puts("FAIL: a dump with a wrong checksum opened"); bad = 1; }
   }
   {  /* a cleared pattern and its dump: the hash is the one of the unit's own dump of a pattern it cleared */
      static uint8_t mem[MX_PATTERN_SIZE], msg[MX_MESSAGE(MX_PATTERN_SIZE)], runs[2 * MX_PATTERN_SIZE], back[MX_PATTERN_SIZE];
      uint32_t x = 2166136261u;
      int version = 0, number = 0;
      mx_pattern_clear(mem);
      const int n = mx_dump(MX_PATTERN, MX_PATTERN_VERSION, 37, mem, MX_PATTERN_SIZE, msg, runs);
      for (int i = 0; i < n; ++i) x = st_fnv(x, msg[i]);
      if (x != PATTERN_HASH || mx_open(msg, n, &version, &number, back, MX_PATTERN_SIZE) != MX_PATTERN_SIZE || memcmp(mem, back, MX_PATTERN_SIZE)) {
         printf("FAIL: a cleared pattern's dump 0x%08x, %d bytes\n", x, n);
         bad = 1;
      }
   }
   {  /* patterns of versions 2 to 5 made the newest: the hash is the one of what the unit's own converters make of them */
      static uint8_t b[MX_PATTERN_SIZE];
      uint32_t x = 2166136261u;
      for (int n = 0; n < 256; ++n) {
         op_pattern(1000 + (uint32_t)n, 2 + n % 4, b);
         mx_pattern_upgrade(b, 2 + n % 4);
         for (int i = 0; i < MX_PATTERN_SIZE; ++i) x = st_fnv(x, b[i]);
      }
      if (x != UPGRADE_HASH) { printf("FAIL: the older patterns' conversion 0x%08x\n", x); bad = 1; }
   }
   {
      const uint32_t he = env_hash(), hn = note_hash(), ht = trig_hash();
      if (he != ENV_HASH || hn != NOTE_HASH || ht != TRIG_HASH) { printf("FAIL: MULTI ENV %08x, the note handler %08x, KIT > TRIG %08x\n", he, hn, ht); bad = 1; }
   }
   bad |= units();
   amp_filt();
   efx_syn();
   more_values();
   bad |= units_bad;
   puts(bad ? "FAILED" : "PASS: tables, main CPU and twenty-two tracks match the firmware's hashes; the playhead keeps its place; the LFO cycles last 512 / (SPD x MULT) beats; the echoes come (DTIM + 1) / 256 notes later; the knobs do what their texts say");
   return bad;
}
