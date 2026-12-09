/* mono_extra_sysex.h - Mono Extra: the unit's SysEx dumps beyond what Mono Super's receiver (su_sysex) takes, and a
 * file of them read from the editor's menu. Part of mono_extra_unit.h.
 *
 * su_sysex takes a kit's dump and a pattern's of version 6. Here: a pattern's of versions 2 to 5, made a version 6 as
 * the unit makes them when its SYSEX RECEIVE window closes (0x20795c); the MIDI tracks' part of any pattern; a song's
 * dump into the song memory (0x24587a); a GLOBAL slot's (0x245d78). Not read: DigiPRO waveforms (ID 5d).
 * SPDX-License-Identifier: GPL-3.0-only */

/* ---- a pattern of an older version, in its 0x1978 bytes ----------------------------------------------------------
 * Besides XP_'s: +0xc0 the MIDI tracks' chord masks, +0x552 how many chord notes they have (a word), +0x14d8 those
 * notes, 400 at most, laid out as the tracks' own at +0x17f8. */
enum { XU_MIDI_CHORD = 0xc0, XU_MIDI_COUNT = 0x552, XU_MIDI_LIST = 0x14d8, XU_MIDI_MAX = 400 };

static int xu_w(const uint8_t *b, int at) { return at + 1 < MX_PATTERN_SIZE ? b[at] << 8 | b[at + 1] : 0xffff; }   /* past the pattern: no note */
static void xu_put(uint8_t *b, int at, int v) { b[at] = (uint8_t)(v >> 8); b[at + 1] = (uint8_t)v; }
static bool xu_bit(const uint8_t *b, int mask, int t, int step) { return mx_mask(b + mask + 8 * t) >> step & 1; }
static void xu_swap(uint8_t *b, int list, int i, int j) {
   const int was = xu_w(b, list + 2 * i);
   xu_put(b, list + 2 * i, xu_w(b, list + 2 * j));
   xu_put(b, list + 2 * j, was);
}
/* The run of a list's entries for a step of a track, from entry *i on: false when the list ends before one is found.
 * *i is its first, the result's *end the one after its last. */
static bool xu_run(const uint8_t *b, int list, int n, int me, int *i, int *end) {
   while ((xu_w(b, list + 2 * *i) & 0x1ff) != me) { if (n <= *i) return false; ++*i; }
   if (n <= *i) return false;
   int j = *i + 1;
   while ((xu_w(b, list + 2 * j) & 0x1ff) == me && j < n) ++j;
   *end = j;
   return true;
}
/* Version 3 (0x22d04e): the MIDI tracks' count is cut to the entries that are in order (0x22c884), and the tracks'
 * chord notes are written anew (0x22cdfa): a step of a track keeps its notes only if it has a trig and the list has
 * them where its step comes; else the step's chord bit goes. The unit copies its scratch list back whole, so what
 * lies behind the count there is whatever the scratch held; here it is 0xffff, no note. */
static void xu_three(uint8_t *b) {
   int n = 0, at = 0, trk = 0, note = -1;
   for (; n < XU_MIDI_MAX; ++n) {
      const int e = xu_w(b, XU_MIDI_LIST + 2 * n), t = e >> 6 & 7, s = e & 0x3f;
      int under = note;
      if (t > 5 || s < at || (s == at && t < trk)) break;
      if (s > at || t > trk) { under = -1; trk = t; at = s; }
      note = e >> 9;
      if (note <= under) break;
   }
   int w = xu_w(b, XU_MIDI_COUNT);
   if (n < w) w = n;
   xu_put(b, XU_MIDI_COUNT, w > XU_MIDI_MAX ? 0 : w);

   uint16_t l[XP_CHORD_MAX + 72], s[XP_CHORD_MAX];   /* the count is a byte: entries up to 255 are looked at */
   const int length = (int8_t)b[XP_LENGTH], count = b[XP_CHORDS];
   int pos = 0, out = 0;
   for (int i = 0; i < XP_CHORD_MAX + 72; ++i) l[i] = (uint16_t)xu_w(b, XP_CHORD_LIST + 2 * i);
   memset(s, 0xff, sizeof s);
   for (int step = 0; step < length && step < 64; ++step) {
      while (step > (l[pos] & 63)) {
         if (count <= ++pos) break;
         if ((l[pos] >> 6 & 7) > 5 || length <= (l[pos] & 63)) { pos = XP_CHORD_MAX; break; }
      }
      for (int t = 0; t < 6; ++t) {
         if (!xu_bit(b, XP_CHORD, t, step)) continue;
         int q = 0;
         bool keep = count > pos && step >= (l[pos] & 63);
         if (keep) {
            int e = l[pos], st = e & 63;
            while (keep && (e >> 6 & 7) != t) {   /* on to the track's first entry at this step */
               e = l[pos + ++q];
               st = e & 63;
               if (count <= pos + q) break;
               if (st != step) keep = false;
            }
            keep = keep && st == step && count > pos + q && (xu_bit(b, XP_AMP, t, step) || xu_bit(b, XP_FILT, t, step) || xu_bit(b, XP_LFO, t, step));
         }
         if (!keep) { b[XP_CHORD + 8 * t + 7 - step / 8] &= (uint8_t)~(1u << step % 8); continue; }
         for (int i = pos + q; (l[i] & 63) == step;) {
            if ((l[i] >> 6 & 7) == t && out < XP_CHORD_MAX) s[out++] = l[i];
            if (count <= ++i) break;
         }
      }
   }
   for (int step = 96; step < length; ++step)   /* a length no pattern has: the unit's masks take such a step for the one 64 before it */
      for (int t = 0; t < 6; ++t) b[XP_CHORD + 8 * t + 7 - (step - 64) / 8] &= (uint8_t)~(1u << (step - 64) % 8);
   for (int i = 0; i < XP_CHORD_MAX; ++i) xu_put(b, XP_CHORD_LIST + 2 * i, s[i]);
   if (count > out) b[XP_CHORDS] = (uint8_t)out;
}
/* Versions 2 to 4 (0x22c3c8): a step's chord notes stood the other way round. A track's: the step's own note changes
 * place with the last of its notes, the others are turned round. A MIDI track's are all turned round. An arpeggiator
 * at PLAY TRUE or UP gets its bit 3. A count past its list is taken as the list's size. */
static void xu_lists(uint8_t *b) {
   int n = b[XP_CHORDS], w = xu_w(b, XU_MIDI_COUNT), i = 0, end;
   bool more = true;
   if (n > XP_CHORD_MAX) n = XP_CHORD_MAX;
   if (w > XU_MIDI_MAX) w = XU_MIDI_MAX;
   for (int step = 0; step < 64 && more; ++step)
      for (int t = 0; t < 6 && more; ++t) {
         if (!xu_bit(b, XP_CHORD, t, step)) continue;
         if (!(more = xu_run(b, XP_CHORD_LIST, n, t << 6 | step, &i, &end))) break;
         uint8_t *own = &b[XP_PITCH + 64 * t + step];
         const int was = *own, last = end - 1;
         *own = (uint8_t)(xu_w(b, XP_CHORD_LIST + 2 * last) >> 9);
         xu_put(b, XP_CHORD_LIST + 2 * last, (was << 9 | t << 6 | step) & 0xffff);
         for (int lo = i, hi = last - 1; lo < hi; ++lo, --hi) xu_swap(b, XP_CHORD_LIST, lo, hi);
         if ((b[XP_ARP_PLAY + t] & 7) < 2) b[XP_ARP_PLAY + t] |= 8;
      }
   i = 0;
   for (int step = 0; step < 64; ++step)
      for (int t = 0; t < 6; ++t) {
         if (!xu_bit(b, XU_MIDI_CHORD, t, step)) continue;
         if (!xu_run(b, XU_MIDI_LIST, w, t << 6 | step, &i, &end)) return;
         const int last = end - 1, play = b[XP_MIDI_ARP + t] & 7;
         for (int lo = i, hi = last; lo < hi; ++lo, --hi) xu_swap(b, XU_MIDI_LIST, lo, hi);
         if (play == 1) {   /* and its first note goes behind the others */
            for (int k = i; k < last; ++k) xu_swap(b, XU_MIDI_LIST, k, k + 1);
            b[XP_MIDI_ARP + t] = 8;
         } else if (play == 0) b[XP_MIDI_ARP + t] |= 8;
      }
}
/* A pattern received as an older version (2 to 5) made the newest, in place. */
static void mx_pattern_upgrade(uint8_t *b, int version) {
   if (version == 2) {   /* 0x22c384: the two counts stood a byte further on, each a byte */
      xu_put(b, XU_MIDI_COUNT, (int8_t)b[XP_CHORDS] & 0xffff);
      b[XP_CHORDS] = b[XP_CHORDS + 1];
   }
   if (version == 3) xu_three(b);
   if (version <= 4) xu_lists(b);
   if (version <= 5)   /* 0x22c80c: a KEY of the third SCALE counted the other way, the tracks' and the MIDI tracks' */
      for (int t = 0; t < 6; ++t) {
         if (b[XP_TR_SCALE + t] == 2) b[XP_TR_KEY + t] = (uint8_t)(12 - b[XP_TR_KEY + t]);
         if (b[0x440 + t] == 2) b[0x446 + t] = (uint8_t)(12 - b[0x446 + t]);
      }
}

#ifndef MX_UPGRADE_ONLY   /* a test of the conversion alone stops here */
/* ---- what su_sysex hands on (main thread) ------------------------------------------------------------------------- */

static void mx_sysex_pattern(Super *u, int k) { if (u->extra) ms_take(u->extra, k, u->pat_raw[k]); }
static void mx_sysex_image(Super *u, int k, uint8_t *b) { if (u->extra) ms_image(u->extra, k, b); }
/* A dump may hold anything. A setting outside what the unit's own windows can set is brought to the nearest they can;
 * the unit's own dumps come through as they are. A slot's: */
static void xs_in(uint8_t *v, int lo, int hi) { if (*v < lo) *v = (uint8_t)lo; else if (*v > hi) *v = (uint8_t)hi; }
static void xs_or_none(uint8_t *v, int hi) { if (*v != 0xff && *v > hi) *v = (uint8_t)hi; }   /* 0xff: none */
static void xs_signed(uint8_t *v, int lo, int hi) { const int s = (int8_t)*v; if (s < lo) *v = (uint8_t)lo; else if (s > hi) *v = (uint8_t)hi; }
static void gl_tidy(uint8_t *g) {
   xs_in(g + G_BASE, 0, 15);
   xs_in(g + G_SPAN, 0, 6);
   for (int i = 0; i < 3; ++i) xs_or_none(g + (const int[3]){G_AUTO, G_TRIG, G_MAP}[i], 15 + 6 + 3);   /* the next channels free, past sixteen too */
   for (int i = G_SYNC; i <= G_TRANSPORT; ++i) xs_in(g + i, 0, 1);
   for (int i = G_OUT_SEQ; i <= G_OUT_KEY; ++i) xs_in(g + i, 0, 2);
   for (int i = G_OUT_TRANSPORT; i <= G_OUT_CLOCK; ++i) xs_in(g + i, 0, 1);
   xs_in(g + G_OUT_PRG, 0, 17);
   xs_in(g + G_PRG_IN, 0, 17);
   for (int m = 0; m < 6; ++m) xs_in(g + G_MIDI_CH + m, 0, 15);
   for (int i = 0; i < 24; ++i) xs_or_none(g + G_MIDI_CC + i, 127);
   for (int r = 0; r < G_MAP_ROWS; ++r) {   /* MULTI MAP: keys rising, a pattern or the current one, a range of its steps */
      xs_in(g + G_MAP_KEY + r, r ? g[G_MAP_KEY + r - 1] : 0, 0x77);
      xs_or_none(g + G_MAP_PAT + r, 127);
      xs_or_none(g + G_MAP_OFS + r, 62);
      xs_in(g + G_MAP_LEN + r, 2, g[G_MAP_OFS + r] == 0xff ? 64 : 64 - g[G_MAP_OFS + r]);
      xs_signed(g + G_MAP_TRN + r, -48, 48);
      xs_in(g + G_MAP_TIM + r, 0, 7);
   }
   xs_in(g + G_ROUTING, 0, 2);
   xs_in(g + G_JOY, 0, 1);
   xs_in(g + G_VEL_CURVE, 0, 2);
   xs_in(g + G_VEL_FIXED, 1, 127);
   xs_in(g + G_KNOB_RES, 0, 1);
}
/* A song's rows: a pattern, END, LOOP or a row passed over; how often and where to; a range of steps; transposes; a tempo. */
static void sg_tidy(uint8_t *b) {
   for (int r = 0; r < SG_ROWS; ++r) {
      uint8_t *w = b + SG_NAME + SG_ROW * r;
      const int bpm = w[R_BPM] << 8 | w[R_BPM + 1];
      if (w[R_PAT] >= 0x80 && w[R_PAT] < SG_REM) w[R_PAT] = SG_END;
      xs_in(w + R_REP, 0, w[R_PAT] == SG_LOOP ? 64 : 63);
      xs_in(w + R_TO, 0, SG_ROWS - 1);
      xs_in(w + R_OF, 0, 62);
      xs_in(w + R_END, w[R_OF] + 2, 64);
      for (int i = 0; i < 13; ++i) xs_signed(w + R_TRN + i, -48, 48);
      if (bpm != 0xffff && (bpm < 30 || bpm > 300)) { w[R_BPM] = (uint8_t)((bpm < 30 ? 30 : 300) >> 8); w[R_BPM + 1] = (uint8_t)(bpm < 30 ? 30 : 300); }
   }
}
/* One place of the memory as the unit's dump of it (its senders 0x246e0a, 0x246cf4, 0x246bde, 0x246f20): kind 0 kit k,
 * 1 pattern k, 2 song k of the song memory (version 2), 3 GLOBAL slot k (version 3). A place never used goes out as the
 * unit has it after its EMPTY RESET. Its length; out: MX_MESSAGE(MX_PATTERN_SIZE) bytes at most. Main thread. */
enum { MX_LOAD_SONG = 0x6c, MX_SAVE_SONG = 0x6d, MX_SONG_VERSION = 2, MX_GLOBAL_VERSION = 3 };
/* A DigiPRO waveform's dump (the receiver 0x245366, the sender 0x246abe): the head, 0x5d, version 1, revision 1, the place
 * 0-63, a name of four, 2044 words of three bytes packed seven to eight (a byte of high bits, the first's the highest,
 * then the seven low parts), a checksum of the name and the packed bytes over fourteen bits, the length 0x1b69, 0xf7.
 * The words are what the DSPs get: the wave's 1024 samples and its nine band-limited copies, which the sender made. */
enum { MX_WAVE = 0x5d, MX_WAVE_ASK = 0x5e, MX_WAVE_BYTES = 2044 * 3, MX_WAVE_PACKED = MX_WAVE_BYTES / 7 * 8, MX_WAVE_MESSAGE = 14 + MX_WAVE_PACKED + 5 };
static bool mx_wave_ok(const uint8_t *msg, int n) {
   unsigned sum = 0;
   if (n != MX_WAVE_MESSAGE || msg[7] != 1 || msg[8] != 1 || msg[9] >= 64) return false;
   for (int i = 10; i < 14 + MX_WAVE_PACKED; ++i) sum += msg[i];
   const uint8_t *end = msg + 14 + MX_WAVE_PACKED;
   return (sum & 0x3fff) == (unsigned)(end[0] << 7 | end[1]) && (end[2] << 7 | end[3]) == 0x1b69;
}
static bool mx_wave_take(Extra *x, const uint8_t *msg, int n) {
   if (!mx_wave_ok(msg, n)) return false;
   const uint8_t *end = msg + 14 + MX_WAVE_PACKED;
   const int k = msg[9];
   if (!x->wave_mem[k] && !(x->wave_mem[k] = calloc(2048, 3))) return false;   /* the last four words stay zero: no machine reads them */
   uint8_t *w = x->wave_mem[k];
   for (const uint8_t *r = msg + 14; r < end; r += 8) for (int j = 0; j < 7; ++j) *w++ = (uint8_t)(r[1 + j] | (r[0] << (1 + j) & 0x80));
   memcpy(x->wave_name[k], msg + 10, 4);
   x->wave[k] = x->wave_mem[k];
   return true;
}
static int mx_wave_dump(const Extra *x, int k, uint8_t *out) {
   static const uint8_t head[7] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, MX_WAVE};
   unsigned sum = 0;
   uint8_t *w = out + 14;
   memcpy(out, head, 7);
   out[7] = out[8] = 1;
   out[9] = (uint8_t)k;
   for (int i = 0; i < 4; ++i) out[10 + i] = (uint8_t)x->wave_name[k][i] & 0x7f;
   for (const uint8_t *r = x->wave[k]; r < x->wave[k] + MX_WAVE_BYTES; r += 7, w += 8) {
      w[0] = 0;
      for (int j = 0; j < 7; ++j) { w[0] |= (uint8_t)((r[j] >> 7) << (6 - j)); w[1 + j] = r[j] & 0x7f; }
   }
   for (int i = 10; i < 14 + MX_WAVE_PACKED; ++i) sum += out[i];
   w[0] = (uint8_t)(sum >> 7 & 0x7f); w[1] = (uint8_t)(sum & 0x7f);
   w[2] = 0x1b69 >> 7; w[3] = 0x1b69 & 0x7f;
   w[4] = 0xf7;
   return MX_WAVE_MESSAGE;
}
static int mx_dump_of(Super *u, int kind, int k, uint8_t *out) {
   static uint8_t mem[MX_PATTERN_SIZE], runs[2 * MX_PATTERN_SIZE];
   const Extra *x = u->extra;
   _Static_assert(SG_SIZE <= MX_PATTERN_SIZE && MX_SLOT <= MX_PATTERN_SIZE, "the scratch holds any of the four");
   switch (kind) {
   case 0:
      if (u->kit_has[k]) memcpy(mem, u->kit[k], MX_KIT_SIZE); else su_kit_new(mem, u->new_level);
      return mx_dump(MX_KIT, MX_KIT_VERSION, k, mem, MX_KIT_SIZE, out, runs);
   case 1:
      su_pat_image(u, k, mem);
      ms_image(x, k, mem);
      return mx_dump(MX_PATTERN, MX_PATTERN_VERSION, k, mem, MX_PATTERN_SIZE, out, runs);
   case 2:
      memcpy(mem, x->songs[k], SG_SIZE);
      if (mem[0] == 0xff) sg_empty(mem, false);
      return mx_dump(MX_SONG, MX_SONG_VERSION, k, mem, SG_SIZE, out, runs);
   default: return mx_dump(MX_GLOBAL, MX_GLOBAL_VERSION, k, x->glob[k], MX_SLOT, out, runs);
   }
}
/* A song's dump goes into the song memory at its number, a GLOBAL slot's into that slot; each as far as it reaches,
 * as the unit unpacks them over what is there. The slot in use is taken up at once. A request for a song or a slot is
 * answered with its dump (0x246ce0, 0x247018); LOAD SONG and SAVE SONG by number (0x24a972, 0x24a942) do what the SONG
 * menu's do. */
/* The unit's commands over SysEx (the handlers' table 0x259164): the kit's name (0x55, 0x246530), the GLOBAL slot in
 * use (0x56, 0x24958e), a machine assigned (0x5b, 0x2464a8), a track's outputs and input (0x5c, 0x24636a), the tempo
 * (0x61, 0x24aabc), a status asked for (0x70, 0x24a848: the answer is 0x72) and set (0x71, 0x24a9a2). */
enum { MX_KIT_NAME = 0x55, MX_SLOT_SET = 0x56, MX_ASSIGN = 0x5b, MX_ROUTE = 0x5c, MX_TEMPO = 0x61, MX_STATUS_ASK = 0x70, MX_STATUS_SET = 0x71, MX_STATUS = 0x72 };
static bool su_sysex(Super *u, const uint8_t *msg, int n);
static bool mx_command(Super *u, const uint8_t *msg, int n) {
   Extra *x = u->extra;
   const int a = n > 8 ? msg[7] : -1, b = n > 9 ? msg[8] : -1, c = n > 10 ? msg[9] : -1;
   switch (mx_id(msg, n)) {
   case MX_KIT_NAME:   /* eleven bytes: ten letters and an end */
      if (n < 19) return false;
      su_kit_walk(u, u->kit_now, false);
      for (int i = 0; i < 10; ++i) u->kit_now[i] = msg[7 + i] & 0x7f;
      u->kit_now[10] = 0;
      su_state_changed(u, "Kit Name");
      return true;
   case MX_SLOT_SET:
      if (a < 0 || a > 7) return false;
      if (a != x->slot) { x->slot = a; gl_changed(x); }
      return true;
   case MX_ASSIGN: {   /* the unit's number of a machine; a third byte of 0 starts only the SYN page anew, else every page */
      int m = -1;
      double keep[P_LEVEL];
      if (a < 0 || a >= SU_TRACKS || b < 0 || b >= 0x22) return false;
      for (int i = 0; i < MT_MACHINES; ++i) if (su_unit_machine[i] == b) m = i;
      if (m < 0) return false;
      for (int id = 0; id < P_LEVEL; ++id) keep[id] = mx_get(x, a, id);
      if (mx_tr(x, a)->machine == m) for (int id = 0; id < P_LEVEL; ++id) mx_put(x, a, id, def_of(m, id));   /* the same machine again: its pages anew all the same */
      ed_assign(x, a, m);
      if (c == 0) for (int id = 8; id < P_LEVEL; ++id) mx_put(x, a, id, keep[id]);
      su_state_changed(u, "Assign Machine");
      return true;
   }
   case MX_ROUTE:   /* the outputs' bits AB, CD, EF; an effect's input too, NEIBOR with none named */
      if (a < 0 || a >= SU_TRACKS || b < 0) return false;
      mx_set(x, SU_PER * a + SU_OUT_AB, b & 1);
      mx_set(x, SU_PER * a + SU_OUT_CD, b >> 1 & 1);
      mx_set(x, SU_PER * a + SU_OUT_EF, b >> 2 & 1);
      if (MT_FX(mx_tr(x, a)->machine) && (c < 0 || (c & 7) < 7)) mx_set(x, SU_PER * a + SU_INPUT, c < 0 ? 0 : c & 7);
      su_state_changed(u, "Routing");
      return true;
   case MX_TEMPO:   /* 24 a BPM, 30 to 300 */
      if (b < 0) return false;
      mx_tempo(x, a << 7 | b);
      return true;
   case MX_STATUS_ASK: {
      static const uint8_t head[7] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, MX_STATUS};
      if (a < 0 || atomic_load(&u->sx_out_size)) return false;   /* one answer at a time */
      const int v = a == 1 ? x->slot : a == 2 ? u->kit_at : a == 4 ? mx_pattern_now(x) : a == 8 ? x->song_at : a == 0x10 ? x->song : a == 0x20 ? mx_own(x, SU_POLY)
                    : a == 0x21 ? x->midi : a == 0x22 ? (x->midi ? x->track_other : x->track) : a == 0x23 ? (x->midi ? x->track : x->track_other) : 0;
      memcpy(u->sx_out, head, 7);
      u->sx_out[7] = (uint8_t)a;
      u->sx_out[8] = (uint8_t)(v & 0x7f);
      u->sx_out[9] = 0xf7;
      atomic_store(&u->sx_out_size, 10);
      return true;
   }
   case MX_STATUS_SET: {
      uint8_t to[9] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00, 0, (uint8_t)(b & 0x7f), 0xf7};
      if (b < 0) return false;
      if (a == 1 || a == 2 || a == 4 || a == 8) {   /* as the messages that set the slot, load a kit, a pattern and a song */
         to[6] = a == 1 ? MX_SLOT_SET : a == 2 ? MX_LOAD_KIT : a == 4 ? MX_LOAD_PATTERN : MX_LOAD_SONG;
         return su_sysex(u, to, 9);
      }
      if (a == 0x10) song_mode(x, b > 0);
      else if (a == 0x20) { if (b > 0) { ms_mode(x, false); song_mode(x, false); } mx_set(x, SU_POLY, b > 0); }   /* POLY on puts MIDI SEQ mode and SONG MODE off */
      else if (a == 0x21) ms_mode(x, b > 0);
      else return false;
      return true;
   }
   default: return false;
   }
}
static bool mx_sysex(Super *u, const uint8_t *msg, int n) {
   static uint8_t mem[SG_SIZE];   /* main thread only */
   Extra *x = u->extra;
   int version, number;
   if (!x) return false;
   switch (mx_id(msg, n)) {
   case MX_SONG_ASK: case MX_GLOBAL_ASK: {
      const bool song = mx_id(msg, n) == MX_SONG_ASK;
      if (n != 9 || msg[7] >= (song ? SG_SLOTS : 8) || atomic_load(&u->sx_out_size)) return false;   /* one answer at a time */
      atomic_store(&u->sx_out_size, (uint32_t)mx_dump_of(u, song ? 2 : 3, msg[7], u->sx_out));
      return true;
   }
   case MX_WAVE: return mx_wave_take(x, msg, n);
   case MX_WAVE_ASK:   /* only a user's waveform is sent, as on the unit */
      if (n != 9 || msg[7] >= 64 || !x->wave[msg[7]] || atomic_load(&u->sx_out_size)) return false;
      atomic_store(&u->sx_out_size, (uint32_t)mx_wave_dump(x, msg[7], u->sx_out));
      return true;
   case MX_LOAD_SONG: return n == 9 && msg[7] < SG_SLOTS && song_load(x, msg[7]);
   case MX_SAVE_SONG: {
      char name[SG_NAME + 1] = {0};
      if (n != 9 || msg[7] >= SG_SLOTS) return false;
      for (int i = 0; i < SG_NAME; ++i) name[i] = (char)atomic_load_explicit(&x->sng[i], memory_order_relaxed);
      song_save(x, msg[7], name);
      return true;
   }
   case MX_SONG: {
      const int size = mx_open(msg, n, &version, &number, mem, SG_SIZE);
      if (size < 0 || version != 2 || number >= SG_SLOTS) return false;
      memcpy(x->songs[number], mem, (size_t)size);
      sg_tidy(x->songs[number]);
      return true;
   }
   case MX_GLOBAL: {
      const int size = mx_open(msg, n, &version, &number, mem, MX_SLOT);
      if (size < 0 || (version != 2 && version != 3) || number >= 8) return false;
      uint8_t g[MX_SLOT];   /* made whole before it is put there: the audio thread reads the slot in use */
      memcpy(g, x->glob[number], MX_SLOT);
      memcpy(g, mem, (size_t)size);
      if (version == 2) { g[0xfe] = g[0xff] = g[0x101] = 0; g[0x100] = 0x7f; }   /* four settings version 2 did not have */
      gl_tidy(g);
      memcpy(x->glob[number], g, MX_SLOT);
      if (number == x->slot) gl_apply(x);
      return true;
   }
   default: return mx_command(u, msg, n);
   }
}

/* ---- a file of dumps, from the editor's menu (main thread) -------------------------------------------------------
 * Every kit, pattern, song and GLOBAL slot dump in the bytes goes to its own place in the memory. taken: how many of
 * each, then how many such dumps were refused (damaged, or a version the unit does not take either), then how many
 * other messages of the unit's were passed over. The kit to play is loaded when the import changed it: the playing
 * pattern's kit if that pattern came, else the kit being played if it came, else a file's only kit. The kit played
 * until then is the UNDO KIT. */
/* Would a dump of a kit, pattern, song or GLOBAL slot be taken? As the receivers judge it, storing nothing (VERF). */
static bool mx_dump_ok(int kind, const uint8_t *msg, int n) {
   static uint8_t mem[MX_PATTERN_SIZE];   /* main thread only */
   static const int room[4] = {MX_KIT_SIZE, MX_PATTERN_SIZE, SG_SIZE, MX_SLOT}, places[4] = {SU_KITS, UI_PATTERNS, SG_SLOTS, 8};
   int version, number;
   if (mx_open(msg, n, &version, &number, mem, room[kind]) < 0 || number >= places[kind]) return false;
   return kind == 0 ? version == MX_KIT_VERSION : kind == 1 ? version >= 2 && version <= MX_PATTERN_VERSION : kind == 2 ? version == 2 : version == 2 || version == 3;
}
/* from: the unit's SYSEX RECEIVE at SPEC: the first kit, pattern, song and GLOBAL slot of the file go to these places
 * and the next ones to the places after, whatever their own (-1: that kind to its own places; NULL: all of them, ORIG).
 * A dump past the last place is refused. verify: VERF, the dumps are judged and nothing is stored. */
void mx_ui_sysex_import_to(const clap_plugin_t *p, const uint8_t *bytes, size_t n, const int from[4], bool verify, int taken[7]) {
   static const int places[4] = {SU_KITS, UI_PATTERNS, SG_SLOTS, 8};
   int seen[4] = {0, 0, 0, 0};
   Super *u = p->plugin_data;
   Extra *x = u->extra;
   uint8_t was[MX_KIT_SIZE], got[SU_KITS] = {0};
   int last = -1;
   bool mine = false;
   const int playing = u->track[0]->seq.pat, at = u->kit_at;
   su_kit_walk(u, u->kit_now, false);
   memcpy(was, u->kit_now, MX_KIT_SIZE);
   memset(taken, 0, 7 * sizeof *taken);
   for (size_t i = 0; i < n; ++i) {
      if (bytes[i] != 0xf0) continue;
      size_t end = i + 1;
      while (end < n && bytes[end] != 0xf7 && bytes[end] != 0xf0) ++end;
      if (end >= n || bytes[end] != 0xf7) { i = end - 1; continue; }
      const size_t size = end - i + 1;
      const int id = size <= SU_SYSEX_OUT ? mx_id(bytes + i, (int)size) : -1;
      const int kind = id == MX_KIT ? 0 : id == MX_PATTERN ? 1 : id == MX_SONG ? 2 : id == MX_GLOBAL ? 3 : id == MX_WAVE ? 6 : -1;
      const int to = kind >= 0 && kind < 4 && from && from[kind] >= 0 ? from[kind] + seen[kind] : -1;   /* SPEC: the place it goes to */
      if (kind < 0) taken[5] += size > 6 && !memcmp(bytes + i, mx_head, 6);
      else if (verify) ++taken[(kind == 6 ? mx_wave_ok(bytes + i, (int)size) : mx_dump_ok(kind, bytes + i, (int)size)) ? kind : 4];
      else if (to >= places[kind < 4 ? kind : 0]) ++taken[4];
      else {
         mx_place = to;
         const bool ok = su_sysex(u, bytes + i, (int)size);
         mx_place = -1;
         if (!ok) ++taken[4];
         else {
            const int at = to >= 0 ? to : bytes[i + 9];
            ++taken[kind];
            if (kind < 4) ++seen[kind];
            if (kind == 0) got[last = at] = 1;
            if (kind == 1 && at == playing) mine = true;
         }
      }
      i = end;
   }
   if (verify) return;
   const int kit = atomic_load_explicit(&u->pat_kit[playing], memory_order_relaxed);
   const int want = mine && kit != SU_NO_KIT && u->kit_has[kit] && kit != u->kit_at ? kit : got[u->kit_at] ? u->kit_at : taken[0] == 1 ? last : -1;
   if (want >= 0) su_kit_load(u, want);
   if (want >= 0 || u->kit_at != at) { memcpy(x->kit_undo, was, MX_KIT_SIZE); x->kit_undo_at = (uint8_t)at; x->kit_undo_full = true; }
   if (taken[0] + taken[1] + taken[2] + taken[3] + taken[6]) su_state_changed(u, "Import SysEx");
}
void mx_ui_sysex_import(const clap_plugin_t *p, const uint8_t *bytes, size_t n, int taken[7]) { mx_ui_sysex_import_to(p, bytes, n, NULL, false, taken); }
/* The unit's SYSEX SEND as a file's bytes (the caller frees them): what is chosen goes in the order the unit sends it
 * (0x207bd8): kits rising, then patterns, songs, GLOBAL slots. XE_ALL: every place of the four memories. XE_KIT: the kit
 * being played. XE_PAT_KIT: the pattern playing and its kit. XE_SONGS: every song of the song memory that is in use, the
 * patterns its rows name and their kits. A pattern that names no kit goes with the kit being played. If that kit goes
 * out it is saved at its place first, since the dump is of the memory, as on the unit. count: how many of each.
 * lo, hi: SYSEX SEND's RANGE, for XE_KIT the kits, XE_PAT_KIT the patterns, XE_SONGS the songs from lo to hi (lo < 0: as
 * above). */
uint8_t *mx_ui_sysex_export_range(const clap_plugin_t *p, int what, int lo, int hi, size_t *size, int count[5]) {
   static const int places[4] = {SU_KITS, UI_PATTERNS, SG_SLOTS, 8}, room[4] = {MX_MESSAGE(MX_KIT_SIZE), MX_MESSAGE(MX_PATTERN_SIZE), MX_MESSAGE(SG_SIZE), MX_MESSAGE(MX_SLOT)};
   Super *u = p->plugin_data;
   Extra *x = u->extra;
   uint8_t pick[4][128] = {{0}};
   size_t cap = 0, n = 0;
   if (what == XE_ALL) for (int kind = 0; kind < 4; ++kind) memset(pick[kind], 1, (size_t)places[kind]);
   else if (what == XE_KIT) { if (lo < 0) pick[0][u->kit_at] = 1; else for (int k = lo; k <= hi && k < SU_KITS; ++k) pick[0][k] = 1; }
   else if (what == XE_PAT_KIT) { if (lo < 0) pick[1][u->track[0]->seq.pat] = 1; else for (int k = lo; k <= hi && k < UI_PATTERNS; ++k) pick[1][k] = 1; }
   else if (what == XE_SONGS)
      for (int s = lo < 0 ? 0 : lo; s < SG_SLOTS && (lo < 0 || s <= hi); ++s) {
         if (x->songs[s][0] == 0xff) continue;
         pick[2][s] = 1;
         for (int r = 0; r < SG_ROWS; ++r) { const int k = x->songs[s][SG_NAME + SG_ROW * r + R_PAT]; if (k < UI_PATTERNS) pick[1][k] = 1; }
      }
   for (int k = 0; k < UI_PATTERNS; ++k)
      if (pick[1][k]) { const int kit = atomic_load_explicit(&u->pat_kit[k], memory_order_relaxed); pick[0][kit == SU_NO_KIT || kit >= SU_KITS ? u->kit_at : kit] = 1; }
   if (pick[0][u->kit_at]) kit_save(x, u->kit_at, NULL);
   su_scene_sync(u);   /* what the parameters say of the playing pattern first */
   memset(count, 0, 5 * sizeof *count);
   for (int kind = 0; kind < 4; ++kind) for (int k = 0; k < places[kind]; ++k) if (pick[kind][k]) { cap += (size_t)room[kind]; ++count[kind]; }
   for (int k = 0; what == XE_WAVES && k < 64; ++k) if (x->wave[k]) { cap += MX_WAVE_MESSAGE; ++count[4]; }
   uint8_t *out = malloc(cap ? cap : 1);
   for (int kind = 0; out && kind < 4; ++kind) for (int k = 0; k < places[kind]; ++k) if (pick[kind][k]) n += (size_t)mx_dump_of(u, kind, k, out + n);
   for (int k = 0; out && what == XE_WAVES && k < 64; ++k) if (x->wave[k]) n += (size_t)mx_wave_dump(x, k, out + n);
   *size = out ? n : 0;
   return out;
}
uint8_t *mx_ui_sysex_export(const clap_plugin_t *p, int what, size_t *size, int count[5]) { return mx_ui_sysex_export_range(p, what, -1, -1, size, count); }
/* The user's waveforms: how many places hold one; all of them given up for the factory's (the unit's ERASE ALL). */
int mx_ui_waves(const clap_plugin_t *p) { const Extra *x = mx_of(p); int n = 0; for (int k = 0; k < 64; ++k) n += x->wave[k] != NULL; return n; }
void mx_ui_waves_erase(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
   if (!mx_ui_waves(p)) return;
   for (int k = 0; k < 64; ++k) x->wave[k] = NULL;
   su_state_changed(p->plugin_data, "Erase Waveforms");
}
int mx_ui_kit(const clap_plugin_t *p) { return ((const Super *)p->plugin_data)->kit_at; }
bool mx_ui_kit_load(const clap_plugin_t *p, int n) {
   if (n < 0 || n >= SU_KITS) return false;
   kit_load(mx_of(p), n);
   return true;
}
bool mx_ui_kit_save(const clap_plugin_t *p, int n) {
   if (n < 0 || n >= SU_KITS) return false;
   kit_save(mx_of(p), n, NULL);
   return true;
}
#endif
