/* mono_extra_grid.h - Mono Extra: GRID RECORDING. The TRIG keys place and remove trigs on the track in focus, a held
 * trig's note is moved over the small keyboard, its chord built, its parameters locked. Part of mono_extra_ui.h.
 * Ported from the main OS's key handlers: the TRIG key 0x21b9e4, the arrows 0x21cdac and 0x21cbe6, the knob 0x2103be,
 * the LEDs 0x21a8c4 (lab/extra/c_21b9e4.txt, c_grid_*.txt).
 * SPDX-License-Identifier: GPL-3.0-only */

enum { GR_AMP = MT_TRIG_AMP, GR_FILT = MT_TRIG_FILT, GR_LFO = MT_TRIG_LFO, GR_OFF = MT_TRIG_OFF, GR_NONE = MT_TRIG_NONE,
       GR_TRIG = GR_AMP | GR_FILT | GR_LFO, GR_ALL = GR_TRIG | GR_NONE, GR_ANY = GR_ALL | GR_OFF, GR_LOCK_SLOTS = 62 };
_Static_assert(GR_ALL == 0x47 && GR_ANY == 0x4f, "the unit's trig bits");

/* The pattern the keys edit: the one playing (0x22ef82), of the track in focus. */
static MtPattern *gr_pat(const Extra *x) {
   if (!x->midi) return pat_shown(mx_tr(x, x->track));
   MtPattern *q = &x->mpat[x->track][mx_pattern_now(x)], *of = pat_shown(mx_tr(x, 0));   /* MIDI SEQ mode: the MIDI track's, with the pattern's length */
   atomic_store_explicit(&q->length, (int8_t)pat_length(of), memory_order_relaxed);
   atomic_store_explicit(&q->speed, (int8_t)pat_speed(of), memory_order_relaxed);
   return q;
}
static void gr_changed(Extra *x, const char *what) {
   if (x->midi) { su_state_changed(mx_su(x), what); return; }
   const clap_plugin_t *p = &mx_tr(x, x->track)->plugin;
   if (x->touching && !(x->touch_pattern >> x->track & 1)) {   /* a held knob's locks: one undo step, ended by its release */
      x->touch_pattern |= (uint8_t)(1u << x->track);
      mt_ui_change_begin(p);
   }
   mt_ui_pattern_changed(p, what);
}
static void gr_masks(MtPattern *q, int s, unsigned bits, bool on) {
   static const unsigned bit[UI_MASKS] = {GR_AMP, GR_FILT, GR_LFO, GR_OFF, GR_NONE};
   for (int m = 0; m < UI_MASKS; ++m) {
      if (!(bits & bit[m])) continue;
      if (on) atomic_fetch_or_explicit(&q->mask[m], 1ull << s, memory_order_relaxed);
      else atomic_fetch_and_explicit(&q->mask[m], ~(1ull << s), memory_order_relaxed);
   }
}
static void gr_add(MtPattern *q, int s, unsigned bits) { gr_masks(q, s, bits, true); }      /* 0x22e496 */
static void gr_remove(MtPattern *q, int s, unsigned bits) { gr_masks(q, s, bits, false); }  /* 0x22e7f6 */

/* ---- a MIDI track's notes past a step's six (Extra.mmore) ---------------------------------------------------------- */

/* shortcut: a bounded spin, not a wait: the other thread holds the list for a few hundred instructions. If it is never
 * let go in that time the caller reads no notes there or drops its own; a real lock if that is ever seen. */
static bool mo_lock(MsMore *o) {
   for (int i = 0; i < 200000; ++i) if (!atomic_flag_test_and_set_explicit(&o->busy, memory_order_acquire)) return true;
   return false;
}
static void mo_unlock(MsMore *o) { atomic_flag_clear_explicit(&o->busy, memory_order_release); }
/* The list of a MIDI track's pattern, its track and pattern; NULL for a track's own pattern. */
static MsMore *mo_of(const Extra *x, const MtPattern *q, int *m, int *k) {
   const uintptr_t first = (uintptr_t)&x->mpat[0][0], at = (uintptr_t)q;
   if (at < first || at >= first + sizeof(MtPattern) * SU_TRACKS * UI_PATTERNS) return NULL;
   const int i = (int)((at - first) / sizeof(MtPattern));
   *m = i / UI_PATTERNS;
   *k = i % UI_PATTERNS;
   return (MsMore *)&x->mmore[*k];
}
static int mo_find(const MsMore *o, int m, int s, int i) {   /* where the i-th note of a step is; -1 none (0x230602) */
   for (int j = 0; j < o->n; ++j) if ((o->e[j] & 0x1ff) == (s | m << 6) && !i--) return j;
   return -1;
}
static bool mo_insert(MsMore *o, int m, int s, int note) {   /* behind the step's last (0x23b12c) */
   int j = 0;
   if (o->n >= MS_MORE) return false;
   while (j < o->n && ((o->e[j] & 63) < s || ((o->e[j] & 63) == s && (o->e[j] >> 6 & 7) <= m))) ++j;
   memmove(o->e + j + 1, o->e + j, (size_t)(o->n - j) * sizeof *o->e);
   o->e[j] = (uint16_t)(s | m << 6 | note << 9);
   ++o->n;
   return true;
}
static void mo_remove(MsMore *o, int j) { --o->n; memmove(o->e + j, o->e + j + 1, (size_t)(o->n - j) * sizeof *o->e); }   /* 0x23078e */
/* The i-th of them on step s: read (-1 none), written (note >= 0), or taken out (drop). */
static int mo_note(const Extra *x, const MtPattern *q, int s, int i, int note, bool drop) {
   int m, k, was = -1;
   MsMore *o = mo_of(x, q, &m, &k);
   if (!o || !mo_lock(o)) return -1;
   const int j = mo_find(o, m, s, i);
   if (j >= 0) {
      was = o->e[j] >> 9;
      if (drop) mo_remove(o, j); else if (note >= 0) o->e[j] = (uint16_t)((o->e[j] & 0x1ff) | note << 9);
   }
   mo_unlock(o);
   return was;
}
static int mo_count(const Extra *x, const MtPattern *q, int s) {
   int m, k, n = 0;
   MsMore *o = mo_of(x, q, &m, &k);
   if (!o || !mo_lock(o)) return 0;
   for (int j = 0; j < o->n; ++j) n += (o->e[j] & 0x1ff) == (s | m << 6);
   mo_unlock(o);
   return n;
}
/* A MIDI track's part of the list, as step | note << 9 in out[MS_MORE]; and put in its place. */
static int mo_pull(const Extra *x, int k, int m, uint16_t *out) {
   MsMore *o = (MsMore *)&x->mmore[k];
   int n = 0;
   if (!mo_lock(o)) return 0;
   for (int j = 0; j < o->n; ++j) if ((o->e[j] >> 6 & 7) == m) out[n++] = (uint16_t)(o->e[j] & ~0x1c0);
   mo_unlock(o);
   return n;
}
static void mo_push(Extra *x, int k, int m, const uint16_t *in, int n) {
   MsMore *o = &x->mmore[k];
   if (!mo_lock(o)) return;
   for (int j = o->n - 1; j >= 0; --j) if ((o->e[j] >> 6 & 7) == m) mo_remove(o, j);
   for (int i = 0; i < n; ++i) mo_insert(o, m, in[i] & 63, in[i] >> 9);
   mo_unlock(o);
}

/* ---- a step's notes: its pitch, then its chord's, in the order they were put there --------------------------------- */

static int gr_cell(const MtPattern *q, int s, int k) {   /* one of the six a step holds itself, UI_NO_PITCH for none */
   return k ? atomic_load_explicit(&q->chord[s][k - 1], memory_order_relaxed) : atomic_load_explicit(&q->pitch[s], memory_order_relaxed);
}
static int gr_note(const Extra *x, const MtPattern *q, int s, int k) {   /* 0x23090c + 0x230ae6: -1 none */
   if (atomic_load_explicit(&q->pitch[s], memory_order_relaxed) == UI_NO_PITCH) return -1;
   if (k > UI_CHORD) return gr_cell(q, s, UI_CHORD) == UI_NO_PITCH ? -1 : mo_note(x, q, s, k - UI_CHORD - 1, -1, false);
   return gr_cell(q, s, k) == UI_NO_PITCH ? -1 : gr_cell(q, s, k);
}
static int gr_count(const Extra *x, const MtPattern *q, int s) {   /* 0x23087e */
   int n = 0;
   while (n <= UI_CHORD && gr_note(x, q, s, n) >= 0) ++n;
   return n > UI_CHORD ? n + mo_count(x, q, s) : n;
}
static void gr_set(const Extra *x, MtPattern *q, int s, int k, int note) {   /* 0x230a62 */
   if (k > UI_CHORD) mo_note(x, q, s, k - UI_CHORD - 1, note, false);
   else if (k) atomic_store_explicit(&q->chord[s][k - 1], (uint8_t)note, memory_order_relaxed);
   else atomic_store_explicit(&q->pitch[s], (uint8_t)note, memory_order_relaxed);
}
/* One more note on a step (0x237a7e): the pitch if there is none, else one more of the chord; false when full. A track's
 * step holds six. A MIDI track's holds what the pattern's list has room for, 400 for its six tracks, and a note the
 * step has already is passed over (0x23b12c). */
static bool gr_append(Extra *x, MtPattern *q, int s, int note) {
   int m, k;
   MsMore *o = mo_of(x, q, &m, &k);
   const int n = gr_count(x, q, s);
   if (o) {
      int all = 0;
      for (int i = 0; i < n; ++i) if (gr_note(x, q, s, i) == note) return true;
      for (int t = 0; t < SU_TRACKS; ++t) for (int i = 0; i < MT_STEPS; ++i) all += gr_count(x, &x->mpat[t][k], i);
      if (all >= MS_MORE) return false;
   }
   if (n <= UI_CHORD) { gr_set(x, q, s, n, note); return true; }
   if (!o || !mo_lock(o)) return false;
   const bool put = mo_insert(o, m, s, note);
   mo_unlock(o);
   return put;
}
/* The k-th note of a step taken out, the later ones each a place up (0x235338, 0x23078e). */
static void gr_drop(Extra *x, MtPattern *q, int s, int k) {
   if (k >= gr_count(x, q, s)) return;
   if (k > UI_CHORD) { mo_note(x, q, s, k - UI_CHORD - 1, -1, true); return; }
   for (int i = k; i < UI_CHORD; ++i) gr_set(x, q, s, i, gr_cell(q, s, i + 1));
   const int up = mo_note(x, q, s, 0, -1, true);
   gr_set(x, q, s, UI_CHORD, up < 0 ? UI_NO_PITCH : up);
}
static void gr_no_notes(Extra *x, MtPattern *q, int s) {   /* 0x21c7a6's loop */
   uint8_t none[1 + UI_CHORD];
   memset(none, UI_NO_PITCH, sizeof none);
   set_notes(q, s, none);
   while (mo_note(x, q, s, 0, -1, true) >= 0) {}
}
static void gr_no_locks(MtPattern *q, int s) { for (int id = 0; id < MT_LOCKS; ++id) atomic_store_explicit(&q->lock[s][id], -1, memory_order_relaxed); }
/* A step left with no trig at all loses its locks and its notes. */
static void gr_emptied(Extra *x, MtPattern *q, int s) {
   if (pat_bits(q, s) & GR_ANY) return;
   gr_no_locks(q, s);
   gr_no_notes(x, q, s);
}
/* A lock on a step (0x231180). The unit's pattern has room for 62 locked parameters over its six tracks: one more is refused. */
static bool gr_lock(Extra *x, int id, int s, int v) {
   MtPattern *q = gr_pat(x);
   bool has = false;
   for (int i = 0; i < MT_STEPS && !has; ++i) has = atomic_load_explicit(&q->lock[i][id], memory_order_relaxed) >= 0;
   if (!has) {
      int used = 0;
      const int k = mx_pattern_now(x);
      for (int t = 0; t < SU_TRACKS; ++t)
         for (int j = 0; j < MT_LOCKS; ++j)
            for (int i = 0; i < MT_STEPS; ++i)
               if (atomic_load_explicit(&mx_tr(x, t)->ui.pat[k].lock[i][j], memory_order_relaxed) >= 0) { ++used; break; }
      if (used >= GR_LOCK_SLOTS) return false;
   }
   atomic_store_explicit(&q->lock[s][id], (int8_t)v, memory_order_relaxed);
   return true;
}

/* The step the small keyboard shows and the arrows edit: the held trig's, or in STEP RECORDING the cursor's. */
static int gr_at(const Extra *x) { return x->held_step >= 0 ? x->held_step : x->cursor; }
/* The small keyboard comes, or is drawn anew after a key that edits its step (0x21d6a6, 0x21cf92). It has a line of the
 * chord list for each note past the first, and one for a cursor past the last, three at most; it grows at once and gets
 * smaller a line at each drawing, as the unit's. The lines follow the cursor. */
static void gr_show(Extra *x) {
   bool *open = x->held_step >= 0 ? &x->kb_open : &x->st_open;
   if (!*open) x->chord_at = x->kb_rows = x->kb_top = 0;
   *open = true;
   const int under = gr_note(x, gr_pat(x), gr_at(x), x->chord_at);
   if (under >= 0) { x->note_n = under % 12; x->note_oct = under / 12; }   /* the note a new one starts from is the one shown (0x21c86e) */
   int need = gr_count(x, gr_pat(x), gr_at(x));
   if (need == x->chord_at) ++need;
   if (need < x->kb_rows) need = x->kb_rows;
   x->kb_rows = need >= 4 ? 3 : need <= 1 ? 0 : need - 1;
   if (!x->kb_rows) return;
   if (x->chord_at < x->kb_top) x->kb_top = x->chord_at;
   if (x->kb_top - 1 + x->kb_rows < x->chord_at) x->kb_top = x->chord_at - x->kb_rows + 1;
   if (!x->kb_top) x->kb_top = 1;
}
/* The note a new trig gets, written at the chord list's cursor (0x21ca10). */
static void gr_write(Extra *x, int s) {
   MtPattern *q = gr_pat(x);
   if (x->note_oct < 1) { x->note_oct = 1; x->note_n = 0; }
   else if (x->note_oct > 9) { x->note_oct = 9; x->note_n = 11; }
   const int note = x->note_n + 12 * x->note_oct;
   if (x->chord_at < gr_count(x, q, s)) gr_set(x, q, s, x->chord_at, note);
   else if (!gr_append(x, q, s, note)) mx_message(x, x->midi ? "MIDI-NOTE MEMORY FULL" : "NOTE MEMORY FULL");
}
/* The step's note moved by so many semitones, its chord with it (0x21cb28): only within C-0 to B-8. */
static void gr_shift(Extra *x, int note, int by, int s) {
   MtPattern *q = gr_pat(x);
   note += by;
   if (note < 12 || note >= 120) return;
   x->note_n = note % 12;
   x->note_oct = note / 12;
   gr_write(x, s);
   for (int k = 1; gr_note(x, q, s, k) >= 0; ++k) {
      int n = gr_note(x, q, s, k) + by;
      if (n < 12) n += 108;
      if (n > 119) n -= 108;
      gr_set(x, q, s, k, n);
   }
}
/* A chord note a semitone up or down, past the notes the step has already (0x21cd0a). */
static void gr_chord_step(Extra *x, int note, int dir, int s) {
   const MtPattern *q = gr_pat(x);
   for (bool taken = true; taken;) {
      note += dir;
      if (note < 12) note += 108;
      if (note > 119) note -= 108;
      taken = false;
      for (int k = 0; gr_note(x, q, s, k) >= 0; ++k) taken |= k != x->chord_at && gr_note(x, q, s, k) == note;
   }
   x->note_n = note % 12;
   x->note_oct = note / 12;
   gr_write(x, s);
}
/* LEFT and RIGHT with a trig held (0x21cdac): the note to the next key of its colour on the small keyboard, with
 * FUNCTION an octave; in the chord list, the entry under the cursor a semitone, or a new one beside the last. */
static void gr_sideways(Extra *x, int dir) {
   static const int8_t up[12] = {2, 2, 2, 3, 1, 2, 2, 2, 2, 2, 3, 1}, down[12] = {-1, -3, -2, -2, -2, -1, -3, -2, -2, -2, -2, -2};
   const int s = gr_at(x), note = gr_note(x, gr_pat(x), s, x->chord_at);
   if (note < 0) { if (!x->chord_at) gr_write(x, s); else gr_chord_step(x, gr_note(x, gr_pat(x), s, x->chord_at - 1), dir, s); }
   else if (x->chord_at) gr_chord_step(x, note, dir, s);
   else gr_shift(x, note, x->down[XB_FUNCTION] ? 12 * dir : dir > 0 ? up[note % 12] : down[note % 12], s);
   gr_changed(x, "Note");
}
/* UP and DOWN (0x21cbe6): between the keyboard's white and black rows; DOWN from a white key into the chord list,
 * where they move the cursor. */
static void gr_updown(Extra *x, int dir) {
   static const int8_t black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0}, across[12] = {1, -1, 1, -1, -1, 1, -1, 1, -1, 1, -1, -1};
   const int s = gr_at(x), note = gr_note(x, gr_pat(x), s, x->chord_at);
   if (x->chord_at) {
      const int at = x->chord_at - dir, n = gr_count(x, gr_pat(x), s);
      x->chord_at = at < 0 ? 0 : at > n ? n : at > 98 ? 98 : at;   /* the list's cursor goes no further than its 99th line */
      return;
   }
   if (note < 0) return;
   if (!black[note % 12] && dir < 1) { x->chord_at = 1; return; }
   if (black[note % 12] && dir > -1) return;
   gr_shift(x, note, across[note % 12], s);
   gr_changed(x, "Note");
}

/* A TRIG key in GRID RECORDING (0x21b9e4). A press on an empty step places a trig at once; on a step that has one
 * it marks the trig to go at the release, unless the key is held long or a knob is turned meanwhile. With FUNCTION
 * a step goes round: NOTE OFF, a trigless trig, nothing. */
static void gr_trig(Extra *x, int key, bool down) {
   MtPattern *q = gr_pat(x);
   const unsigned sel = x->trigsel == 3 ? GR_ALL : 1u << x->trigsel;
   if (down) {
      const int s = 16 * x->spage + key;
      const unsigned bits = pat_bits(q, s);
      x->held |= 1ull << s;
      x->drop &= ~(1ull << s);
      x->key_step[key] = (int8_t)s;
      x->held_step = s;
      x->kb_open = false;
      if (!x->down[XB_FUNCTION]) {
         if (s >= pat_length(q)) { x->held_step = -1; return; }
         x->held_since = x->now;
         if (x->trigsel == 3 ? !(bits & GR_TRIG) && !(bits & (GR_NONE | GR_OFF)) : !(bits & sel)) {
            gr_add(q, s, sel);
            gr_remove(q, s, GR_OFF);
            if (x->trigsel == 3) gr_write(x, s);
         } else x->drop |= 1ull << s;
      } else if (bits & GR_ALL) {
         if ((bits & GR_TRIG) != GR_TRIG) gr_remove(q, s, GR_NONE);
         else { gr_remove(q, s, GR_ALL); gr_add(q, s, GR_OFF); }
      } else if (!(bits & GR_OFF)) { gr_add(q, s, GR_OFF); gr_remove(q, s, GR_ALL); }
      else { gr_remove(q, s, GR_OFF); gr_add(q, s, GR_NONE); }
      gr_emptied(x, q, s);
      gr_changed(x, "Trig");
      return;
   }
   const int s = x->key_step[key];
   if (s < 0) return;
   x->key_step[key] = -1;
   if (x->drop >> s & 1) {
      const unsigned bits = pat_bits(q, s);
      if (x->trigsel == 3) { if ((bits & GR_ALL) == GR_ALL) gr_remove(q, s, GR_ANY); else gr_add(q, s, GR_ALL); }
      else if (!(bits & sel)) { gr_add(q, s, sel); gr_remove(q, s, GR_OFF); }
      else gr_remove(q, s, sel);
      gr_emptied(x, q, s);
      x->drop &= ~(1ull << s);
      gr_changed(x, "Trig");
   }
   x->held &= ~(1ull << s);
   x->held_step = -1;
   for (int i = 0; i < MT_STEPS && x->held_step < 0; ++i) if (x->held >> i & 1) x->held_step = i;
   if (!x->held) { x->chord_at = 0; x->kb_open = false; }
}
/* Every held trig is let go of without its release's doing (the editor closed, recording ended). */
static void gr_let_go(Extra *x) {
   atomic_store(&x->grid_takes, 0);
   x->held = x->drop = 0;
   x->kb_open = false;
   x->held_step = -1;
   x->chord_at = 0;
   memset(x->key_step, -1, sizeof x->key_step);
}
/* FUNCTION + LEFT or RIGHT with no trig held: the track's trigs, notes and locks a step earlier or later, round the
 * pattern's length (the manual's "rotate"; not read in the OS, not compared with the unit). */
static void gr_rotate(Extra *x, int dir) {
   MtPattern *q = gr_pat(x);
   const int n = pat_length(q);
   uint8_t pitch[MT_STEPS], chord[MT_STEPS][UI_CHORD];
   int8_t lock[MT_STEPS][MT_LOCKS];
   for (int m = 0; m < UI_MASKS; ++m) {
      const uint64_t all = n < 64 ? (1ull << n) - 1 : ~0ull, v = pat_mask(q, m) & all;
      atomic_store(&q->mask[m], (pat_mask(q, m) & ~all) | ((dir > 0 ? v << 1 | v >> (n - 1) : v >> 1 | (v & 1) << (n - 1)) & all));
   }
   for (int s = 0; s < n; ++s) {
      pitch[s] = atomic_load(&q->pitch[s]);
      for (int c = 0; c < UI_CHORD; ++c) chord[s][c] = atomic_load(&q->chord[s][c]);
      for (int i = 0; i < MT_LOCKS; ++i) lock[s][i] = atomic_load(&q->lock[s][i]);
   }
   for (int s = 0; s < n; ++s) {
      const int to = ((s + dir) % n + n) % n;
      atomic_store(&q->pitch[to], pitch[s]);
      for (int c = 0; c < UI_CHORD; ++c) atomic_store(&q->chord[to][c], chord[s][c]);
      for (int i = 0; i < MT_LOCKS; ++i) atomic_store(&q->lock[to][i], lock[s][i]);
   }
   if (x->midi) {   /* a MIDI track's notes past a step's sixth go with their steps */
      uint16_t more[MS_MORE];
      const int k = mx_pattern_now(x), count = mo_pull(x, k, x->track, more);
      for (int i = 0; i < count; ++i) if ((more[i] & 63) < n) more[i] = (uint16_t)((more[i] & ~63) | (((more[i] & 63) + dir) % n + n) % n);
      mo_push(x, k, x->track, more, count);
   }
   gr_changed(x, "Rotate");
}
/* ENTER/YES (0x21cad8): a step with no note gets one, else the cursor goes into the chord list. */
static void gr_yes(Extra *x) {
   if (x->chord_at) return;
   if (gr_note(x, gr_pat(x), gr_at(x), 0) < 0) { gr_write(x, gr_at(x)); gr_changed(x, "Note"); } else x->chord_at = 1;
}
/* EXIT/NO: with the small keyboard there, the note under the cursor goes while the step has more than one (0x21d714,
 * a MIDI track's 0x21ddf2); before it shows, all of them: a pitchless trig (0x21c7a6). */
static void gr_no(Extra *x, bool shown) {
   MtPattern *q = gr_pat(x);
   const int s = gr_at(x);
   if (!shown) { gr_no_notes(x, q, s); x->chord_at = 0; }
   else if (gr_count(x, q, s) > 1 && x->chord_at < gr_count(x, q, s)) gr_drop(x, q, s, x->chord_at);
   else return;
   gr_changed(x, "Note");
}
/* The other keys while a trig is held; false: not the grid's. */
static bool gr_button(Extra *x, int b, bool down) {
   if (x->held_step < 0) return false;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const bool shown = x->kb_open;
   x->drop = 0;   /* any of these keeps the trig and shows the small keyboard, as a knob does (0x21a326) */
   if (!shown) gr_show(x);
   if (b == XB_LEFT || b == XB_RIGHT) gr_sideways(x, b == XB_RIGHT ? 1 : -1);
   else if (b == XB_UP || b == XB_DOWN) { if (shown) gr_updown(x, b == XB_UP ? 1 : -1); }   /* 0x2027aa, 0x202452: they move the note only once the keyboard is there; LEFT and RIGHT at once */
   else if (b == XB_YES) gr_yes(x);
   else gr_no(x, shown);
   gr_show(x);
   return true;
}
/* A DATA ENTRY knob with a trig held (0x2103be): the held step's lock; a step with no trig becomes a trigless one. */
/* How many entries each machine's SYN knobs have where the unit shows a list (0: a number), from the OS's machine records
 * (0x257fce + 0xb0 x place, +0x42), in mono_track.h's order. */
static const uint8_t mx_list_n[MT_MACHINES][8] = {
   {0}, {0, 0, 2}, {0}, {0, 0, 0, 0, 0, 0, 2}, {33, 33, 33}, {24, 0, 0, 0, 24}, {24, 0, 24, 0, 24}, {0},   /* SIN, NOIS, SAW, PULS, ENS, STAT, PAR, DYN */
   {0}, {0}, {0}, {0}, {0}, {0}, {0},                                                                     /* the FX machines */
   {0, 0, 2, 0, 21}, {0, 0, 2, 5, 4, 2}, {32, 0, 0, 2, 3}, {0}, {64, 0, 64}, {33, 33, 33, 64}, {0}};      /* VO-6, SID, WAVE, BBOX, DDRW, DENS, GND */
/* An LFO's knob that is a list (PAGE, DEST, TRIG, WAVE, MULT): its length; 0 for the others. Its parameter is the entry,
 * where the kit keeps the knob's place, 0-127, as for SYN's lists. */
static int mx_lfo_list(int id) {
   const int f = id >= P_LFO && id < P_LEVEL ? (id - P_LFO) % 8 : -1;
   return f >= L_PAGE && f <= L_MULT ? lfo_size[f] : 0;
}
static int mx_list_mid(int e, int n) { return 128 * e / n + 64 / n; }   /* where a list knob is left in its entry */
/* A knob turned by clicks from `was`: its new value. A number goes a click at a time. A list goes an entry every four
 * clicks and is left on the middle of its entry, floor(128 k / n) + floor(64 / n): measured on the unit for lists of 2, 4,
 * 5, 33 and 64, and for the LFOs' (5, 7, 8, 9, 11; lab/extra/lfo_clicks), whose value here is the entry itself. The clicks
 * short of an entry are the knob's (k, DATA ENTRY A-H), kept while it turns the same thing (a lock is another) with less
 * than about half a second (0.48 s) between clicks; a page, a TRACK key, TEMPO or a trig held for locks clears them (mx_knobs_fresh). */
static void mx_knobs_fresh(Extra *x) { memset(x->knob_acc, 0, sizeof x->knob_acc); }
static int mx_turned(Extra *x, int k, int t, int id, int was, int clicks, bool lock) {
   const int lfo = mx_lfo_list(id), n = id < P_AMP ? mx_list_n[mx_tr(x, t)->machine][id] : lfo;
   if (!n) return (int)clamp(was + clicks, lo_of(id), hi_of(id));
   int8_t *acc = &x->knob_acc[k];
   const int16_t what = (int16_t)(256 * t + id + (lock ? 0x4000 : 0));
   if (x->knob_for[k] != what || x->now - x->knob_at[k] >= 0.48) *acc = 0;   /* measured: gone after 0.464 to 0.494 s by the unit's tick (lab/extra/lfo_clicks/ph) */
   x->knob_for[k] = what;
   x->knob_at[k] = x->now;
   const int all = *acc + clicks, steps = all / 4;
   *acc = (int8_t)(all - 4 * steps);
   if (lfo) return (int)clamp(was + steps, 0, n - 1);
   const int e = (int)clamp(((was * n) >> 7) + steps, 0, n - 1);
   return mx_list_mid(e, n);
}
static void gr_turn(Extra *x, int k, int clicks, int s) {
   MtPattern *q = gr_pat(x);
   const Plugin *p = mx_tr(x, x->track);
   const int id = mx_param(x->page, k);   /* a knob the machine does not use is locked all the same, as on the unit */
   const int was = atomic_load_explicit(&q->lock[s][id], memory_order_relaxed);
   const int v = mx_turned(x, k, x->track, id, was >= 0 ? was : (int)lrint(value(p, id)), clicks, true);   /* a list's lock is taken to turn as the list does */
   const bool same = v == was && (pat_bits(q, s) & GR_ANY);   /* a click short of a list's next entry */
   x->drop = 0;   /* the held trigs stay (0x21a326) */
   if (!x->kb_open) gr_show(x);
   if (!gr_lock(x, id, s, v)) { mx_message(x, "OUT OF LOCK MEMORY"); return; }
   if (!(pat_bits(q, s) & GR_ANY)) gr_add(q, s, GR_NONE);
   x->shown_until[k] = x->now + 3.0;
   if (!same) gr_changed(x, "Lock");
}
/* The TRIG LEDs in GRID RECORDING (0x21a8c4): green for any trig, yellow for a NOTE OFF, red where the trigs TRIG
 * SELECT shows are all there. A step with locks blinks. */
static void gr_leds(const Extra *x, uint8_t *led) {
   const MtPattern *q = gr_pat(x);
   for (int i = 0; i < 16; ++i) {
      const int s = 16 * x->spage + i;
      if (s >= pat_length(q)) continue;
      const unsigned bits = pat_bits(q, s);
      int v = bits & GR_ALL ? 1 : 0;
      if (bits & GR_OFF) v = 3;
      if (x->trigsel == 3 ? (bits & GR_TRIG) == GR_TRIG : bits >> x->trigsel & 1) v = 2;
      bool locked = false;
      for (int id = 0; id < MT_LOCKS && !locked; ++id) locked = atomic_load_explicit(&q->lock[s][id], memory_order_relaxed) >= 0;
      /* a step with locks blinks: its green light is turned the other way for 1024 samples of every 32768 (measured on the
         unit: red shows yellow, green goes out, a NOTE OFF's yellow shows red) */
      led[XL_TRIG1 + i] = (uint8_t)(locked && fmod(x->now, 32768 / 44100.0) < 1024 / 44100.0 ? v ^ 1 : v);
   }
}

/* The small keyboard a held trig shows where the kit and pattern are: two octaves around the note with its key marked
 * and its name; or, in the chord list, the notes of the step. */
static void gr_note_name(int note, char *out, size_t cap) {
   static const char *const name[12] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
   if (note < 0) snprintf(out, cap, "---"); else snprintf(out, cap, "%s%d", name[note % 12], note / 12 - 1);
}
/* One octave of keys, thirteen rows from `top`: the step's own note marked with a line on a white key, the chord's
 * notes with a dot, either with a hole on a black one. */
static void gr_keyboard(const Extra *x, uint8_t *l, int top, int octave, const MtPattern *q, int s) {
   static const int8_t white[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}, black[12] = {-1, 12, -1, 16, -1, -1, 24, -1, 28, -1, 32, -1};
   xf_hline(l, 7, top, 33, 1);
   xf_hline(l, 7, top + 12, 33, 1);
   for (int y = top; y <= top + 12; y += 2) { xf_pixel(l, 5, y, 1); xf_pixel(l, 41, y, 1); }
   for (int i = 0; i < 8; ++i) xf_vline(l, 9 + 4 * i, top + 1, 11, 1);
   for (int n = 0; n < 12; ++n) if (black[n] >= 0) xf_fill(l, black[n], top + 1, 3, 6, 1);
   for (int k = 0; gr_note(x, q, s, k) >= 0; ++k) {
      const int n = gr_note(x, q, s, k);
      if (n / 12 != octave) continue;
      if (black[n % 12] >= 0) xf_pixel(l, black[n % 12] + 1, top + 4, 0);
      else if (k) xf_pixel(l, 11 + 4 * white[n % 12], top + 10, 1);
      else xf_vline(l, 11 + 4 * white[n % 12], top + 7, 5, 1);
   }
}
static void gr_draw(const Extra *x, uint8_t *l) {
   const MtPattern *q = gr_pat(x);
   const int s = gr_at(x), note = gr_note(x, q, s, 0), under = gr_note(x, q, s, x->chord_at), octave = under < 0 ? x->note_oct : under / 12;
   const int rows = x->kb_rows, y0 = rows ? 35 - 7 * rows : 32, n = gr_count(x, q, s);   /* 0x21cf92: 32, 36, 43 or 50 rows high */
   char text[24], name[8];
   xf_fill(l, 1, y0, 47, 63 - y0, 0);
   xf_hline(l, 0, y0, 48, 1);
   xf_vline(l, 47, y0, 64 - y0, 1);
   gr_note_name(note, name, sizeof name);
   if (!rows) {
      static const uint8_t at[3] = {5, 22, 38};
      for (int i = 0; i < 3; ++i) { snprintf(text, sizeof text, "%d", octave - 2 + i); xd_tiny(l, at[i], 34, text, 1); }
      gr_keyboard(x, l, 40, octave, q, s);
      xd_tiny_mid(l, 45, 55, name, 1);
      return;
   }
   gr_keyboard(x, l, y0 + 3, octave, q, s);
   xd_tiny(l, 4, y0 + 18, "01:", 1);
   if (!x->chord_at) xf_fill(l, 16, y0 + 17, 13, 7, 1);
   xd_tiny(l, 17, y0 + 18, name, x->chord_at != 0);
   for (int i = 2; i <= 42; i += 2) xf_pixel(l, i, y0 + 25, 1);
   for (int row = 0; row < rows; ++row) {   /* the list's lines from kb_top on; past the last entry a line to make one on */
      const int k = x->kb_top + row, y = y0 + 28 + 7 * row;
      const bool at = k == x->chord_at;
      if (k > n) break;
      if (at) xf_fill(l, 16, y - 1, 13, 7, 1);
      if (k == n) { xd_tiny(l, 17, y, "---", !at); break; }
      snprintf(text, sizeof text, "%02d:", k + 1);
      xd_tiny(l, 4, y, text, 1);
      snprintf(text, sizeof text, "%+03d", gr_note(x, q, s, k) - note);
      xd_tiny(l, 18, y, text, !at);
      gr_note_name(gr_note(x, q, s, k), name, sizeof name);
      xd_tiny(l, 33, y, name, 1);
   }
}
