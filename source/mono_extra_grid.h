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

/* A step's notes: its pitch, then its chord's, in the order they were put there. */
static int gr_note(const MtPattern *q, int s, int k) {   /* 0x23090c + 0x230ae6: -1 none */
   const int n = k ? atomic_load_explicit(&q->chord[s][k - 1], memory_order_relaxed) : atomic_load_explicit(&q->pitch[s], memory_order_relaxed);
   return k > UI_CHORD || n == UI_NO_PITCH || atomic_load_explicit(&q->pitch[s], memory_order_relaxed) == UI_NO_PITCH ? -1 : n;
}
static int gr_count(const MtPattern *q, int s) {   /* 0x23087e */
   int n = 0;
   while (n <= UI_CHORD && gr_note(q, s, n) >= 0) ++n;
   return n;
}
static void gr_set(MtPattern *q, int s, int k, int note) {   /* 0x230a62 */
   if (k) atomic_store_explicit(&q->chord[s][k - 1], (uint8_t)note, memory_order_relaxed); else atomic_store_explicit(&q->pitch[s], (uint8_t)note, memory_order_relaxed);
}
static bool gr_append(MtPattern *q, int s, int note) {   /* 0x237a7e: the pitch if there is none, else one more of the chord; false when full */
   const int n = gr_count(q, s);
   if (n > UI_CHORD) return false;
   gr_set(q, s, n, note);
   return true;
}
static void gr_no_notes(MtPattern *q, int s) {   /* 0x21c7a6's loop */
   uint8_t none[1 + UI_CHORD];
   memset(none, UI_NO_PITCH, sizeof none);
   set_notes(q, s, none);
}
static void gr_no_locks(MtPattern *q, int s) { for (int id = 0; id < MT_LOCKS; ++id) atomic_store_explicit(&q->lock[s][id], -1, memory_order_relaxed); }
/* A step left with no trig at all loses its locks and its notes. */
static void gr_emptied(MtPattern *q, int s) {
   if (pat_bits(q, s) & GR_ANY) return;
   gr_no_locks(q, s);
   gr_no_notes(q, s);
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

/* The note a new trig gets, written at the chord list's cursor (0x21ca10). */
static void gr_write(Extra *x, int s) {
   MtPattern *q = gr_pat(x);
   if (x->note_oct < 1) { x->note_oct = 1; x->note_n = 0; }
   else if (x->note_oct > 9) { x->note_oct = 9; x->note_n = 11; }
   const int note = x->note_n + 12 * x->note_oct;
   if (x->chord_at < gr_count(q, s)) gr_set(q, s, x->chord_at, note);
   else if (!gr_append(q, s, note)) mx_message(x, "NOTE MEMORY FULL");
}
/* The step's note moved by so many semitones, its chord with it (0x21cb28): only within C-0 to B-8. */
static void gr_shift(Extra *x, int note, int by, int s) {
   MtPattern *q = gr_pat(x);
   note += by;
   if (note < 12 || note >= 120) return;
   x->note_n = note % 12;
   x->note_oct = note / 12;
   gr_write(x, s);
   for (int k = 1; gr_note(q, s, k) >= 0; ++k) {
      int n = gr_note(q, s, k) + by;
      if (n < 12) n += 108;
      if (n > 119) n -= 108;
      gr_set(q, s, k, n);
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
      for (int k = 0; gr_note(q, s, k) >= 0; ++k) taken |= k != x->chord_at && gr_note(q, s, k) == note;
   }
   x->note_n = note % 12;
   x->note_oct = note / 12;
   gr_write(x, s);
}
/* LEFT and RIGHT with a trig held (0x21cdac): the note to the next key of its colour on the small keyboard, with
 * FUNCTION an octave; in the chord list, the entry under the cursor a semitone, or a new one beside the last. */
static void gr_sideways(Extra *x, int dir) {
   static const int8_t up[12] = {2, 2, 2, 3, 1, 2, 2, 2, 2, 2, 3, 1}, down[12] = {-1, -3, -2, -2, -2, -1, -3, -2, -2, -2, -2, -2};
   const int s = x->held_step, note = gr_note(gr_pat(x), s, x->chord_at);
   if (note < 0) { if (!x->chord_at) gr_write(x, s); else gr_chord_step(x, gr_note(gr_pat(x), s, x->chord_at - 1), dir, s); }
   else if (x->chord_at) gr_chord_step(x, note, dir, s);
   else gr_shift(x, note, x->down[XB_FUNCTION] ? 12 * dir : dir > 0 ? up[note % 12] : down[note % 12], s);
   gr_changed(x, "Note");
}
/* UP and DOWN (0x21cbe6): between the keyboard's white and black rows; DOWN from a white key into the chord list,
 * where they move the cursor. */
static void gr_updown(Extra *x, int dir) {
   static const int8_t black[12] = {0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0}, across[12] = {1, -1, 1, -1, -1, 1, -1, 1, -1, 1, -1, -1};
   const int s = x->held_step, note = gr_note(gr_pat(x), s, x->chord_at);
   if (x->chord_at) {
      const int at = x->chord_at - dir, n = gr_count(gr_pat(x), s);
      x->chord_at = at < 0 ? 0 : at > n ? n : at;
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
      gr_emptied(q, s);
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
      gr_emptied(q, s);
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
   gr_changed(x, "Rotate");
}
/* The other keys while a trig is held; false: not the grid's. */
static bool gr_button(Extra *x, int b, bool down) {
   if (x->held_step < 0) return false;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   MtPattern *q = gr_pat(x);
   const int s = x->held_step;
   const bool shown = x->kb_open;
   x->drop = 0;   /* any of these keeps the trig and shows the small keyboard, as a knob does (0x21a326) */
   x->kb_open = true;
   if (b == XB_LEFT || b == XB_RIGHT) gr_sideways(x, b == XB_RIGHT ? 1 : -1);
   else if (b == XB_UP || b == XB_DOWN) { if (shown) gr_updown(x, b == XB_UP ? 1 : -1); }   /* 0x2027aa, 0x202452: they move the note only once the keyboard is there; LEFT and RIGHT at once */
   else if (b == XB_YES) { if (!x->chord_at) { if (gr_note(q, s, 0) < 0) { gr_write(x, s); gr_changed(x, "Note"); } else x->chord_at = 1; } }   /* 0x21cad8 */
   else { gr_no_notes(q, s); x->chord_at = 0; gr_changed(x, "Note"); }   /* EXIT/NO: a pitchless trig (0x21c7a6) */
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
   x->kb_open = true;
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
static void gr_keyboard(uint8_t *l, int top, int octave, const MtPattern *q, int s) {
   static const int8_t white[12] = {0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6}, black[12] = {-1, 12, -1, 16, -1, -1, 24, -1, 28, -1, 32, -1};
   xf_hline(l, 7, top, 33, 1);
   xf_hline(l, 7, top + 12, 33, 1);
   for (int y = top; y <= top + 12; y += 2) { xf_pixel(l, 5, y, 1); xf_pixel(l, 41, y, 1); }
   for (int i = 0; i < 8; ++i) xf_vline(l, 9 + 4 * i, top + 1, 11, 1);
   for (int n = 0; n < 12; ++n) if (black[n] >= 0) xf_fill(l, black[n], top + 1, 3, 6, 1);
   for (int k = 0; gr_note(q, s, k) >= 0; ++k) {
      const int n = gr_note(q, s, k);
      if (n / 12 != octave) continue;
      if (black[n % 12] >= 0) xf_pixel(l, black[n % 12] + 1, top + 4, 0);
      else if (k) xf_pixel(l, 11 + 4 * white[n % 12], top + 10, 1);
      else xf_vline(l, 11 + 4 * white[n % 12], top + 7, 5, 1);
   }
}
static void gr_draw(const Extra *x, uint8_t *l) {
   const MtPattern *q = gr_pat(x);
   const int s = x->held_step, note = gr_note(q, s, 0), octave = note < 0 ? x->note_oct : note / 12, y0 = x->chord_at ? 21 : 32;
   char text[24], name[8];
   xf_fill(l, 1, y0, 47, 63 - y0, 0);
   xf_hline(l, 0, y0, 48, 1);
   xf_vline(l, 47, y0, 64 - y0, 1);
   gr_note_name(note, name, sizeof name);
   if (!x->chord_at) {
      static const uint8_t at[3] = {5, 22, 38};
      for (int i = 0; i < 3; ++i) { snprintf(text, sizeof text, "%d", octave - 2 + i); xd_tiny(l, at[i], 34, text, 1); }
      gr_keyboard(l, 40, octave, q, s);
      xd_tiny_mid(l, 45, 55, name, 1);
      return;
   }
   gr_keyboard(l, 24, octave, q, s);
   xd_tiny(l, 4, 39, "01:", 1);
   xd_tiny(l, 17, 39, name, 1);
   for (int i = 2; i <= 42; i += 2) xf_pixel(l, i, 46, 1);
   const int n = gr_count(q, s);
   for (int row = 0; row < 2; ++row) {   /* the entry under the cursor on the lower line, the one before it above */
      const int k = x->chord_at - 1 + row, y = 49 + 7 * row;
      if (k < 1) continue;
      if (k >= n) { xf_fill(l, 16, y - 1, 13, 7, 1); xd_tiny(l, 17, y, "---", 0); continue; }
      snprintf(text, sizeof text, "%02d:", k + 1);
      xd_tiny(l, 4, y, text, 1);
      snprintf(text, sizeof text, "%+03d", gr_note(q, s, k) - note);
      if (row) xf_fill(l, 16, y - 1, 13, 7, 1);
      xd_tiny(l, 18, y, text, !row);
      gr_note_name(gr_note(q, s, k), name, sizeof name);
      xd_tiny(l, 33, y, name, 1);
   }
}
