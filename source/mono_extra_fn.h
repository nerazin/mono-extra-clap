/* mono_extra_fn.h - Mono Extra: the windows of FUNCTION + a BANK key (ARPEGGIATOR, TRANSPOSE, SWING, SLIDE),
 * FUNCTION + BANK GROUP (MUTE), FUNCTION + SCALE (SCALE SETUP) and both DATA PAGE keys (MULTI ENV).
 * Part of mono_extra_ui.h. Layouts and keys as measured on the unit (lab/extra/shots_kit/INDEX.md).
 * SPDX-License-Identifier: GPL-3.0-only */

/* In these windows an encoder moves a value one step for every four of its clicks, as the unit's does. */
static int fn_steps(Extra *x, int knob, int clicks) {
   x->acc[knob] += clicks;
   const int n = x->acc[knob] / 4;
   x->acc[knob] -= 4 * n;
   return n;
}
static void fn_title(uint8_t *l, int x, int y, int w, int h, const char *name, int track) {
   char text[24];
   if (track >= 0) snprintf(text, sizeof text, "%s %c%d", name, track >= 8 ? 'M' : 'T', track % 8 + 1); else snprintf(text, sizeof text, "%s", name);   /* from 8 up: a MIDI track */
   xd_window(l, x, y, w, h);
   xd_mid(l, 2 * x + w, y + 4, text, XF_FONT_WIDE, 1);
}
/* A cell of a dotted grid: its heading and its value, centred on cx. */
static void fn_cell(uint8_t *l, int cx, int y, const char *head, const char *text) {
   xd_tiny_mid(l, 2 * cx, y, head, 1);
   for (int i = -10; i <= 10; i += 2) { xf_pixel(l, cx + i, y - 2, 1); xf_pixel(l, cx + i, y + 7, 1); xf_pixel(l, cx + i, y + 17, 1); }
   for (int j = -2; j <= 17; j += 2) { xf_pixel(l, cx - 10, y + j, 1); xf_pixel(l, cx + 10, y + j, 1); }
   xd_tiny_mid(l, 2 * cx, y + 10, text, 1);
}
static int fn_track(const Extra *x) { return x->midi ? x->track + 8 : x->track; }   /* for a window's title */
static void fn_own(Extra *x, int k, int by) { mx_set(x, k, clamp(mx_own(x, k) + by, 0, su_hi(k))); }

/* ---- ARPEGGIATOR: A SPD, B MODE, C PLAY, D RNGE, H OJMP, LEVEL the rhythm track's length; LEFT and RIGHT to the
 * three trig switches, UP and DOWN switch one; the TRIG keys switch the rhythm track's steps, and a held one's
 * offset is moved by UP and DOWN ------------------------------------------------------------------------------------ */

/* A setting of the arpeggiator in the window: a track's is SUPER's parameter, a MIDI track's the pattern's own byte
 * (mono_extra_mseq.h), which has no trig switches. */
static int ap_get(Extra *x, int f) {
   return x->midi ? atomic_load(&x->mset[mx_pattern_now(x)][x->track][MS_ARP + f]) : mx_own(x, SU_ARP + SU_ARP_PER * x->track + f);
}
static void ap_add(Extra *x, int f, int by) {
   static const int8_t hi[6] = {[A_MODE] = 3, [A_SPD] = 95, [A_PLAY] = 4, [A_OJMP] = 15, [A_RNGE] = 8, [A_LEN] = 15};
   if (!x->midi) { fn_own(x, SU_ARP + SU_ARP_PER * x->track + f, by); return; }
   atomic_store(&x->mset[mx_pattern_now(x)][x->track][MS_ARP + f], (int8_t)clamp(ap_get(x, f) + by, 0, hi[f]));
   su_state_changed(mx_su(x), "Arpeggiator");
}
static int8_t arp_step(Extra *x, int i) {
   return x->midi ? atomic_load(&x->mset[mx_pattern_now(x)][x->track][MS_RHYTHM + i]) : atomic_load(&mx_su(x)->rhythm[mx_pattern_now(x)][x->track][i]);
}
static void arp_step_set(Extra *x, int i, int v) {
   if (x->midi) { atomic_store(&x->mset[mx_pattern_now(x)][x->track][MS_RHYTHM + i], (int8_t)v); su_state_changed(mx_su(x), "Arpeggiator"); return; }
   atomic_store(&mx_su(x)->rhythm[mx_pattern_now(x)][x->track][i], (int8_t)v);
   atomic_store(&mx_su(x)->scene_fresh, true);
   gr_changed(x, "Arpeggiator");
}
static void arp_draw(Extra *x, uint8_t *l) {
   static const char *const mode[4] = {"OFF", "KEY", "SID", "ADD"}, *const play[5] = {"TRUE", "UP", "DOWN", "CYCL", "RND"}, *const trig[3] = {"AMP", "FLT", "LFO"};
   static const int help[4] = {XI_KNOBS, XI_LEVEL, XI_ARROWS, XI_TRIGS};
   const int t = x->track, a = SU_ARP + SU_ARP_PER * t, dx = x->arp_held >= 0 ? 8 : 0;   /* the window moves aside for a held step's offset */
   char text[12];
   su_scene_sync(mx_su(x));
   fn_title(l, 15 + dx, 4, 98, 58, "ARPEGGIATOR", fn_track(x));
   snprintf(text, sizeof text, "X%d", ap_get(x, A_SPD) + 1);
   fn_cell(l, 31 + dx, 19, "SPD", text);
   fn_cell(l, 52 + dx, 19, "MODE", mode[ap_get(x, A_MODE)]);
   fn_cell(l, 74 + dx, 19, "PLAY", play[ap_get(x, A_PLAY)]);
   snprintf(text, sizeof text, "%dOCT", ap_get(x, A_RNGE) + 1);
   fn_cell(l, 96 + dx, 19, "RNGE", text);
   if (xg_on && !mt_ui_precise_hidden()) {
      char unit[32];
      const int clocks = ap_get(x, A_SPD) + 1;
      su_clock_text(mx_tr(x, t), clocks, unit, sizeof unit);
      xg_put(l, XG_UNIT, 31 + dx, 40, 20, 0, 0, unit);
      su_clock_text(mx_tr(x, t), clocks * (ap_get(x, A_LEN) + 1), unit, sizeof unit);
      char loop[40];
      snprintf(loop, sizeof loop, "LEN %s", unit);
      xg_put(l, XG_UNIT, 63 + dx, 40, 38, 0, 0, loop);
   }
   if (!x->midi) {
      xd_tiny(l, 20 + dx, 44, "TRIG:", 1);
      for (int i = 0; i < 3; ++i) xd_value(l, 43 + dx + (29 * i + 1) / 2, 44, mx_own(x, a + A_TRIG + i) ? trig[i] : "---", i == x->col);
   }
   snprintf(text, sizeof text, "%d", ap_get(x, A_OJMP));
   xd_tiny_mid(l, 2 * (97 + dx), 40, "OJMP", 1);
   xd_tiny_mid(l, 2 * (97 + dx), 49, text, 1);
   xd_helps(l, 2 * (55 + dx), 55, help, 4);
   if (x->arp_held >= 0) {   /* a held step's offset, at the lower left */
      const int v = arp_step(x, x->arp_held);
      xd_window(l, 3, 46, 21, 13);
      xd_tiny(l, 5, 48, "OFFS:", 1);
      if (v < 0) snprintf(text, sizeof text, "--"); else snprintf(text, sizeof text, "%+d", v - 64);
      xd_tiny(l, 9, 54, v == 64 ? "0" : text, 1);
   }
}
static bool arp_button(Extra *x, int b, bool down) {
   const int t = x->track, a = SU_ARP + SU_ARP_PER * t;
   if (win_track(x, b, down)) return true;
   if (b >= XB_TRIG1 && b <= XB_TRIG16) {   /* a tap switches the step; held, UP and DOWN move its offset and the step stays as it is */
      const int i = b - XB_TRIG1;
      if (down) { x->arp_held = i; x->arp_moved = false; }
      else if (x->arp_held == i) {
         if (!x->arp_moved) arp_step_set(x, i, arp_step(x, i) < 0 ? 64 : -1);
         x->arp_held = -1;
      }
      return true;
   }
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_LEFT || b == XB_RIGHT) x->col = (int)clamp(x->col + (b == XB_RIGHT ? 1 : -1), 0, 2);
   else if (b == XB_YES) return true;
   else if (x->arp_held >= 0) {
      const int v = arp_step(x, x->arp_held);
      x->arp_moved = true;
      if (v >= 0) arp_step_set(x, x->arp_held, (int)clamp(v + (b == XB_UP ? 1 : -1), 0, 127));
   }
   else if (!x->midi) mx_set(x, a + A_TRIG + x->col, b == XB_UP);   /* UP on, DOWN off */
   return true;
}
static bool arp_turn(Extra *x, int knob, int clicks) {
   static const int8_t field[9] = {A_LEN, A_SPD, A_MODE, A_PLAY, A_RNGE, -1, -1, -1, A_OJMP};   /* LEVEL, then A to H */
   const int n = fn_steps(x, knob, clicks);
   if (field[knob] >= 0 && n) ap_add(x, field[knob], n);
   return true;
}
static void arp_leds(Extra *x, uint8_t *led) {   /* the rhythm track: green a step that plays, red one that rests */
   const int n = ap_get(x, A_LEN) + 1;
   for (int i = 0; i < 16 && i < n; ++i) led[XL_TRIG1 + i] = arp_step(x, i) < 0 ? 2 : 1;
}

/* ---- TRANSPOSE: A the track's, B the pattern's; SCALE and KEY with the arrows ------------------------------------- */

/* The track's three settings (0 its transpose as the parameter has it, 64 none; 1 SCALE; 2 KEY): a track's are SUPER's
 * parameters, a MIDI track's the pattern's own bytes (mono_extra_mseq.h). */
static int tp_get(Extra *x, int f) {
   static const int own[3] = {SU_TR_TRACK, SU_TR_SCALE, SU_TR_KEY};
   if (!x->midi) return mx_own(x, own[f] + x->track);
   return atomic_load(&x->mset[mx_pattern_now(x)][x->track][f]) + (f ? 0 : 64);
}
static void tp_set(Extra *x, int f, int v) {
   static const int own[3] = {SU_TR_TRACK, SU_TR_SCALE, SU_TR_KEY};
   v = (int)clamp(v, f ? 0 : 16, f == 0 ? 112 : f == 1 ? 3 : 11);
   if (!x->midi) { mx_set(x, own[f] + x->track, v); return; }
   atomic_store(&x->mset[mx_pattern_now(x)][x->track][f], (int8_t)(v - (f ? 0 : 64)));
   su_state_changed(mx_su(x), "Transpose");
}

static void transpose_draw(Extra *x, uint8_t *l) {
   static const char *const scale[4] = {"---", "FIX", "MAJ", "MIN"}, *const key[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
   static const int help[2] = {XI_KNOBS, XI_ARROWS};
   const int sc = tp_get(x, 1);
   char text[12];
   su_scene_sync(mx_su(x));
   fn_title(l, 21, 4, 92, 58, "TRANSPOSE", fn_track(x));
   snprintf(text, sizeof text, "%d", tp_get(x, 0) - 64);
   fn_cell(l, 53, 19, "TRACK", text);
   snprintf(text, sizeof text, "%d", mx_own(x, SU_TR) - 64);
   fn_cell(l, 75, 19, "PAT", text);
   xd_tiny(l, 28, 41, "SCALE:", 1);
   xd_value(l, 54, 41, scale[sc], x->col == 0);
   xd_tiny(l, 72, 41, "KEY:", 1);
   if (sc >= 2) xd_value(l, 90, 41, key[tp_get(x, 2)], x->col == 1);
   xd_helps(l, 134, 54, help, 2);
}
static bool transpose_button(Extra *x, int b, bool down) {
   if (win_track(x, b, down)) return true;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int by = b == XB_UP ? 1 : -1;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_LEFT) x->col = 0;
   else if (b == XB_RIGHT) { if (tp_get(x, 1) >= 2) x->col = 1; }   /* a key only for MAJ and MIN */
   else if (b == XB_YES) return true;
   else if (x->col == 0) { tp_set(x, 1, tp_get(x, 1) + by); if (tp_get(x, 1) < 2) x->col = 0; }
   else tp_set(x, 2, (tp_get(x, 2) + by + 12) % 12);   /* round the twelve */
   return true;
}
static bool transpose_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_DATA_A && knob != XN_DATA_A + 1) return false;
   const int n = fn_steps(x, knob, clicks);
   if (n && knob == XN_DATA_A) tp_set(x, 0, tp_get(x, 0) + n); else if (n) fn_own(x, SU_TR, n);
   return true;
}

/* ---- SWING and SLIDE: the TRIG keys switch the track's steps of the page SCALE turns to; SWING's LEVEL and UP/DOWN
 * set the pattern's amount ------------------------------------------------------------------------------------------ */

static void swing_draw(Extra *x, uint8_t *l) {
   static const int help[3] = {XI_LEVEL, XI_ARROWS, XI_TRIGS};
   char text[8];
   su_scene_sync(mx_su(x));
   fn_title(l, 34, 12, 66, 41, "SWING", fn_track(x));
   snprintf(text, sizeof text, "%d%%", 50 + mx_own(x, SU_SWING));
   xd_mid(l, 134, 27, text, XF_FONT_HUGE, 1);
   xd_helps(l, 134, 44, help, 3);
}
static void slide_draw(Extra *x, uint8_t *l) {
   static const int help[1] = {XI_TRIGS};
   fn_title(l, 36, 18, 61, 31, "SLIDE", fn_track(x));
   xd_helps(l, 133, 38, help, 1);
}
static bool mask_button(Extra *x, int b, bool down) {   /* both windows */
   const bool swing = mx_top(x) == W_SWING;
   if (win_track(x, b, down)) return true;
   if (b >= XB_TRIG1 && b <= XB_TRIG16) {
      const int s = 16 * x->spage + b - XB_TRIG1;
      if (down && s < pat_length(gr_pat(x))) {
         if (x->midi) { atomic_fetch_xor(swing ? &x->mswing[mx_pattern_now(x)][x->track] : &x->mslide[mx_pattern_now(x)][x->track], 1ull << s); su_state_changed(mx_su(x), swing ? "Swing" : "Slide"); }
         else mt_ui_track_toggle(&mx_tr(x, x->track)->plugin, swing, s);
      }
      return true;
   }
   if (b == XB_SCALE && !x->down[XB_FUNCTION]) {
      if (!down) x->spage = x->spage + 1 > (pat_length(gr_pat(x)) - 1) / 16 ? 0 : x->spage + 1;
      return true;
   }
   if (b == XB_NO || b == XB_YES) { if (down) mx_win_close(x); return true; }
   if (swing && (b == XB_UP || b == XB_DOWN)) { if (down) fn_own(x, SU_SWING, b == XB_UP ? 1 : -1); return true; }
   return false;
}
static bool swing_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   const int n = fn_steps(x, knob, clicks);
   if (n) fn_own(x, SU_SWING, n);
   return true;
}
static void mask_leds(Extra *x, uint8_t *led) {
   const bool swing = mx_top(x) == W_SWING;
   const uint64_t m = x->midi ? atomic_load(swing ? &x->mswing[mx_pattern_now(x)][x->track] : &x->mslide[mx_pattern_now(x)][x->track]) : mt_ui_track_mask(&mx_tr(x, x->track)->plugin, swing);
   for (int i = 0; i < 16; ++i) if (16 * x->spage + i < pat_length(gr_pat(x))) led[XL_TRIG1 + i] = m >> (16 * x->spage + i) & 1;
}

/* ---- MUTE: TRIG 1-6 the six tracks (9-14 the MIDI tracks'); with FUNCTION held the changes wait for its release ----- */

static void mute_draw(Extra *x, uint8_t *l) {
   static const int help[2] = {XI_TRIGS, XI_FUNCTION};
   if (x->mute_small) { fn_title(l, 46, 24, 37, 14, "MUTE", -1); return; }
   fn_title(l, 21, 12, 86, 40, "MUTE", -1);
   for (int g = 0; g < 2; ++g)
      for (int i = 0; i < 6; ++i) {   /* a square a track, the first and fifth filled as the TRIG keys' beats are marked; a dash when muted */
         const int at = 26 + 42 * g + 6 * i;
         const bool mute = g ? x->midi_mute >> i & 1 : mx_own(x, SU_MUTE + i) != 0, flip = x->mute_wait >> (8 * g + i) & 1;
         if (flip) xd_tiny(l, at + 1, 27, mute ? "+" : "X", 1);          /* will sound again; will be muted */
         else if (mute) xf_hline(l, at, 29, 5, 1);
         else if (i % 4 == 0) xf_fill(l, at, 27, 5, 5, 1);
         else xf_frame(l, at, 27, 5, 5, 1);
      }
   xd_tiny(l, 26, 33, "MONO", 1);
   xd_tiny(l, 68, 33, "MIDI", 1);
   xd_helps(l, 128, 43, help, 2);
}
static void mute_flip(Extra *x, unsigned which) {
   for (int i = 0; i < 6; ++i) if (which >> i & 1) mx_set(x, SU_MUTE + i, !mx_own(x, SU_MUTE + i));
   x->midi_mute ^= (uint8_t)(which >> 8 & 0x3f);
}
static bool mute_button(Extra *x, int b, bool down) {
   if (b >= XB_TRIG1 && b <= XB_TRIG16) {
      const int i = b - XB_TRIG1;
      if (!down || (i & 7) > 5) return true;
      if (x->down[XB_FUNCTION]) x->mute_wait ^= 1u << i; else mute_flip(x, 1u << i);
      return true;
   }
   if (b == XB_FUNCTION && !down) { mute_flip(x, x->mute_wait); x->mute_wait = 0; return false; }
   if (b == XB_YES) { if (down) x->mute_small = false; return true; }
   if (b == XB_NO || (b == XB_BANKGROUP && !x->down[XB_FUNCTION])) { if (down) mx_win_close(x); return true; }
   return false;
}
static bool mute_turn(Extra *x, int knob, int clicks) { (void)clicks; if (knob != XN_LEVEL) x->mute_small = true; return false; }   /* a DATA ENTRY knob: the window shrinks, the knob does as ever */
static void mute_leds(Extra *x, uint8_t *led) {
   for (int i = 0; i < 6; ++i) { led[XL_TRIG1 + i] = mx_own(x, SU_MUTE + i) ? 0 : 2; led[XL_TRIG1 + 8 + i] = x->midi_mute >> i & 1 ? 0 : 2; }
}

/* ---- SCALE SETUP: the pattern's length, its pages, its speed ------------------------------------------------------ */

static void scale_length(Extra *x, int n) {   /* all six tracks' (0x23d004): a page reached for the first time is filled from a lower one */
   n = n < 2 ? 2 : n > 64 ? 64 : n;
#ifndef MT_CHECK   /* (the lab's build has no editor's side of the patterns) */
   const int k = mx_pattern_now(x);
   for (int at = pat_length(pat_shown(mx_tr(x, 0))); at != n;) {   /* the MIDI tracks' pages are filled the same way */
      const int to = at + (n > at ? 1 : -1);
      int src;
      const int dst = mt_grow_page(at, to, &src);
      for (int m = 0; m < SU_TRACKS && dst >= 0; ++m) {
         MtPattern *q = &x->mpat[m][k];
         if (!page_empty(q, dst)) continue;
         pat_fill_page(q, src, dst);
         uint16_t more[MS_MORE];   /* with the notes past a step's sixth */
         int count = mo_pull(x, k, m, more);
         for (int i = 0, was = count; i < was && count < MS_MORE; ++i)
            if ((more[i] & 63) / 16 == src) more[count++] = (uint16_t)((more[i] & ~63) | ((more[i] & 63) % 16 + 16 * dst));
         mo_push(x, k, m, more, count);
         atomic_fetch_or(&x->mswing[k][m], (atomic_load(&x->mswing[k][m]) >> (16 * src) & 0xffff) << (16 * dst));
         atomic_fetch_or(&x->mslide[k][m], (atomic_load(&x->mslide[k][m]) >> (16 * src) & 0xffff) << (16 * dst));
      }
      at = to;
   }
#endif
   for (int t = 0; t < SU_TRACKS; ++t) mt_ui_set_length(&mx_tr(x, t)->plugin, n);
   atomic_store(&mx_su(x)->scale_fresh, true);
   if (x->spage > (n - 1) / 16) x->spage = 0;
}
static void scale_speed(Extra *x, int speed) {
   for (int t = 0; t < SU_TRACKS; ++t) atomic_store_explicit(&pat_shown(mx_tr(x, t))->speed, (int8_t)speed, memory_order_relaxed);
   atomic_store(&mx_su(x)->scale_fresh, true);
   gr_changed(x, "Speed");
}
static const char *const scale_text[4] = {"1X", "2X", "3/4X", "3/2X"};
static void scale_draw(Extra *x, uint8_t *l) {
   static const int help[3] = {XI_LEVEL, XI_ARROWS, XI_TRIGS};
   const MtPattern *q = gr_pat(x);
   const int n = pat_length(q);
   char text[12];
   fn_title(l, 27, 12, 81, 44, "SCALE SETUP", -1);
   snprintf(text, sizeof text, "%2d/%d", n, 16 * ((n + 15) / 16));
   xf_text(l, 35, 26, text, XF_FONT_HUGE, 1);
   xd_tiny(l, 88, 30, scale_text[pat_speed(q)], 1);
   if (x->col == 0) xf_hline(l, 35, 37, 19, 1); else if (x->col == 1) xf_hline(l, 65, 37, 19, 1); else xf_hline(l, 88, 37, xd_tiny_w(scale_text[pat_speed(q)]), 1);
   xd_helps(l, 134, 45, help, 3);
}
static bool scale_button(Extra *x, int b, bool down) {
   static const int8_t order[4] = {3, 2, 0, 1};   /* UP goes 3/2X, 3/4X, 1X, 2X */
   const MtPattern *q = gr_pat(x);
   const int n = pat_length(q);
   if (b >= XB_TRIG1 && b <= XB_TRIG16) { if (down) scale_length(x, 16 * ((n - 1) / 16) + b - XB_TRIG1 + 1); return true; }
   if (b == XB_SCALE && !x->down[XB_FUNCTION]) { if (!down) scale_length(x, n >= 64 ? 16 : 16 * (n / 16 + 1)); return true; }   /* to the next page's end, from 64 to 16 */
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int by = b == XB_UP ? 1 : -1;
   if (b == XB_NO || b == XB_YES) mx_win_close(x);
   else if (b == XB_LEFT || b == XB_RIGHT) x->col = (int)clamp(x->col + (b == XB_RIGHT ? 1 : -1), 0, 2);
   else if (x->col == 0) scale_length(x, n + by);
   else if (x->col == 1) { if (by > 0 ? n < 64 : n > 16) scale_length(x, by > 0 ? 16 * (n / 16 + 1) : 16 * ((n - 1) / 16)); }   /* the next page's end; the one before */
   else {
      int i = 0;
      while (order[i] != pat_speed(q)) ++i;
      if (i + by >= 0 && i + by < 4) scale_speed(x, order[i + by]);
   }
   return true;
}
static bool scale_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   const int n = fn_steps(x, knob, clicks);
   if (n) scale_length(x, pat_length(gr_pat(x)) + n);
   return true;
}

/* ---- MULTI ENV: A ATK, B DEC, C SUS, D REL, H the transpose's PORT ------------------------------------------------- */

static int menv_port(const Extra *x) { return mx_su(x)->kit_now[XK_PAGES + 64 + 4]; }
static void menv_draw(Extra *x, uint8_t *l) {
   static const char *const name[4] = {"ATK", "DEC", "SUS", "REL"};
   char text[8];
   xd_window(l, 26, 8, 82, 51);
   for (int i = 0; i < 5; ++i) {
      const int cx = i < 4 ? 35 + 18 * i : 96, y = i < 4 ? 12 : 34, v = i < 4 ? mx_own(x, SU_MENV + i) : menv_port(x), k = i < 4 ? i : 7;
      xd_tiny_mid(l, 2 * cx, y, i < 4 ? name[i] : "PORT", 1);
      xd_dial(l, cx, y + 12, v);
      if (xg_on && !mt_ui_precise_hidden()) {
         char unit[32] = "";
         if (i < 4) su_detail(mx_su(x), SU_MENV + i, v, unit, sizeof unit);
         else real_text(mx_tr(x, x->track), MU_PORT, mu_value(MU_PORT, v << 16, 0), unit, sizeof unit);
         xg_put(l, XG_UNIT, cx, y + 20, 17, 0, 0, unit);
      }
      if (x->now < x->shown_until[k]) { snprintf(text, sizeof text, "%d", v); xd_window(l, cx, y + 4, 15, 9); xd_tiny_mid(l, 2 * cx + 15, y + 6, text, 1); }
   }
   xf_text(l, 31, 36, "MULTI", XF_FONT_BOLD, 1);
   xf_text(l, 31, 45, "ENV", XF_FONT_BOLD, 1);
   xg_begin(l, XG_ICON, 54, 45, 25, 8, XJ_ENVELOPE);
   xf_line(l, 54, 52, 60, 46, 1); xf_line(l, 60, 46, 66, 50, 1); xf_line(l, 66, 50, 78, 52, 1);   /* an envelope's shape */
   xg_end();
}
static bool menv_button(Extra *x, int b, bool down) {
   if (b != XB_NO) return false;
   if (down) mx_win_close(x);
   return true;
}
static bool menv_turn(Extra *x, int knob, int clicks) {
   const int k = knob - XN_DATA_A;
   if (knob == XN_LEVEL) return false;
   if (k < 4) fn_own(x, SU_MENV + k, clicks);
   else if (k == 7) {   /* every track's page keeps it, as the unit writes it (the kit's bytes 0x55 + 72 x track) */
      Super *u = mx_su(x);
      const int v = (int)clamp(menv_port(x) + clicks, 0, 127);
      for (int t = 0; t < SU_TRACKS; ++t) u->kit_now[XK_PAGES + XK_PER * t + 64 + 4] = (uint8_t)v;
      su_state_changed(u, "Multi Env");
   } else return true;
   x->shown_until[k] = x->now + 3.0;
   return true;
}
