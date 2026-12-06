/* A pattern as an older OS dumped it (versions 2 to 5), for the test of their conversion: shared with the lab's check,
 * which runs the unit's own converters on the same bytes. Chord masks, notes and the two chord lists such as the unit
 * made them, with faults (a run of notes with no chord bit, a bit with no run, notes out of order or out of place, a
 * count that is off); every eighth pattern is any bytes at all. The counts stay within their lists.
 * Needs mono_six_sysex.h. SPDX-License-Identifier: GPL-3.0-only */
#ifndef OLD_PATTERN_H
#define OLD_PATTERN_H

static uint32_t op_seed;
static uint32_t op_rnd(uint32_t n) { op_seed = op_seed * 1664525u + 1013904223u; return (op_seed >> 8) % n; }
static void op_word(uint8_t *b, int at, uint32_t v) { b[at] = (uint8_t)(v >> 8); b[at + 1] = (uint8_t)v; }
/* The notes of a step of a track into a list of `most` entries, if its chord bit and a fault say so. */
static void op_run(uint8_t *b, int mask, int list, int most, int s, int t, int *n) {
   const int bit = b[mask + 8 * t + 7 - s / 8] >> s % 8 & 1, fault = op_rnd(16) == 0;
   if (bit == fault) return;
   uint32_t note = op_rnd(60);
   for (int k = 1 + (int)op_rnd(3); k > 0 && *n < most; --k) {
      op_word(b, list + 2 * (*n)++, note << 9 | (uint32_t)t << 6 | (uint32_t)s);
      note = op_rnd(12) ? (note + 1 + op_rnd(12)) & 127 : op_rnd(128);
   }
}
static void op_pattern(uint32_t seed, int version, uint8_t *b) {
   const int wild = (op_seed = seed, op_rnd(8) == 0), most = version == 2 ? 127 : 400;
   int n = 0, w = 0;
   for (int i = 0; i < MX_PATTERN_SIZE; ++i) b[i] = (uint8_t)(wild || !op_rnd(4) ? op_rnd(256) : 0);
   if (!wild) {
      b[XP_LENGTH] = (uint8_t)(op_rnd(16) ? 1 + op_rnd(64) : 65 + op_rnd(63));   /* now and then a length no pattern has */
      for (int t = 0; t < 6; ++t) {
         b[XP_TR_SCALE + t] = (uint8_t)op_rnd(4); b[XP_TR_KEY + t] = (uint8_t)op_rnd(13);
         b[0x440 + t] = (uint8_t)op_rnd(4); b[0x446 + t] = (uint8_t)op_rnd(13);
         b[XP_ARP_PLAY + t] = (uint8_t)op_rnd(16); b[XP_MIDI_ARP + t] = (uint8_t)op_rnd(16);
         for (int i = 0; i < 8; ++i) {
            b[XP_CHORD + 8 * t + i] = (uint8_t)(op_rnd(256) & op_rnd(256) & op_rnd(256));
            b[0xc0 + 8 * t + i] = (uint8_t)(op_rnd(256) & op_rnd(256) & op_rnd(256));
            b[XP_AMP + 8 * t + i] = (uint8_t)(op_rnd(256) | op_rnd(256));
         }
      }
      for (int s = 0; s < 64; ++s)
         for (int t = 0; t < 6; ++t) { op_run(b, XP_CHORD, XP_CHORD_LIST, XP_CHORD_MAX, s, t, &n); op_run(b, 0xc0, 0x14d8, most, s, t, &w); }
      for (int list = 0; list < 2; ++list) {   /* two notes out of place */
         const int have = list ? w : n, at = list ? 0x14d8 : XP_CHORD_LIST;
         if (have < 2 || op_rnd(4)) continue;
         const int i = at + 2 * (int)op_rnd((uint32_t)have), j = at + 2 * (int)op_rnd((uint32_t)have);
         const uint8_t hi = b[i], lo = b[i + 1];
         b[i] = b[j]; b[i + 1] = b[j + 1]; b[j] = hi; b[j + 1] = lo;
      }
      if (!op_rnd(8)) n += (int)op_rnd(5) - 2;
      if (!op_rnd(8)) w += (int)op_rnd(5) - 2;
      n = n < 0 ? 0 : n > XP_CHORD_MAX ? XP_CHORD_MAX : n;
      w = w < 0 ? 0 : w > most ? most : w;
   } else { n = (int)op_rnd(XP_CHORD_MAX + 1); w = (int)op_rnd((uint32_t)most + 1); }
   if (version == 2) { b[XP_CHORDS] = (uint8_t)w; b[XP_CHORDS + 1] = (uint8_t)n; }   /* its counts stood a byte further on */
   else { op_word(b, 0x552, (uint32_t)w); b[XP_CHORDS] = (uint8_t)n; }
}

#endif
