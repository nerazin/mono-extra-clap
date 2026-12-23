/* mono_extra_kitwin.h - Mono Extra: the KIT menu's MULTI, EDIT, ASSIGN and TRIG windows. Part of mono_extra_ui.h.
 * Layouts and keys as measured on the unit (lab/extra/shots_kit/INDEX.md).
 * SPDX-License-Identifier: GPL-3.0-only */

/* A box with its heading on the top line; the heading in ink when the box has the focus. */
static void xd_group(uint8_t *l, int x, int y, int w, int h, const char *heading, bool focus) {
   const int tw = xd_tiny_w(heading);
   xg_text(xg_begin(l, XG_GROUP, x, y, w, h, focus), heading);
   xf_frame(l, x, y, w, h, 1);
   xf_fill(l, x + 2, y - 3, tw + 3, 7, focus);
   xd_tiny(l, x + 3, y - 2, heading, !focus);
   xg_end();
}
/* A list's entry in a box, as these windows draw one: the one in use in ink, the cursor a hollow box. The pixels are the
 * caller's, between this and xg_end(). */
static void xd_pick(uint8_t *l, int x, int y, int w, const char *text, int flags) { xg_text(xg_begin(l, XG_ROW, x, y, w, 7, flags), text); }
/* A value: in ink when it has the focus. */
static void xd_value(uint8_t *l, int x, int y, const char *text, bool focus) {
   xd_field(l, x, y, x, y, "", text, focus);
   ++xg_quiet;
   if (focus) xf_fill(l, x - 1, y - 1, xd_tiny_w(text) + 2, 7, 1);
   xd_tiny(l, x, y, text, !focus);
   --xg_quiet;
}
static void xd_marker(uint8_t *l, int x, int y) { const char m[2] = {(char)XD_ARROW, 0}; xd_tiny(l, x, y, m, 1); }
/* The track a window is for follows the TRACK keys. */
static bool win_track(Extra *x, int b, bool down) {
   if (b < XB_TRACK1 || b > XB_TRACK6 || x->down[XB_FUNCTION]) return false;
   if (down) mx_focus(x, b - XB_TRACK1);
   return true;
}

/* ---- MULTI TRIG: the mode, with TIMING or the split's ZONES beside it ------------------------------------------- */

static const char *const multi_mode[4] = {"ALL TRK", "SPLIT KEY", "SEQ STRT", "SEQ TRANSP"};
static const char *const multi_timing[8] = {"DIRECT", "1/16", "2/16", "4/16", "8/16", "16/16", "32/16", "64/16"};
static void multi_draw(Extra *x, uint8_t *l) {
   const Super *u = mx_su(x);
   const int mode = mx_own(x, SU_MULTI_MODE), timing = u->kit_now[XK_TIMING] & 7;
   char text[16];
   xd_titled(l, 21, 6, 87, 53, "MULTI TRIG");
   xd_group(l, 24, 19, 47, 36, "MULTI MODE", x->col == 0);
   for (int i = 0; i < 4; ++i) {
      xd_pick(l, 26, 26 + 7 * i, 43, multi_mode[i], (i == mode ? XR_USED : 0) | (i == x->row[0] ? XR_CURSOR : 0));
      if (i == mode) xf_fill(l, 26, 25 + 7 * i, 43, 7, 1);
      xd_tiny(l, 28, 26 + 7 * i, multi_mode[i], i != mode);
      if (i == x->row[0] && i != mode) xf_frame(l, 26, 25 + 7 * i, 43, 7, 1);
      xg_end();
   }
   if (x->row[0] == 1) {   /* SPLIT KEY: where the keyboard is split, and which track the upper part begins with */
      xg_put(l, XG_GROUP, 74, 19, 32, 36, x->col > 0, "ZONES");
      gr_note_name(mx_own(x, SU_SPLIT_KEY), text, sizeof text);
      xd_field(l, 77, 26, 77, 33, "KEY", text, x->col == 1);
      ++xg_quiet;
      xd_value(l, 77, 16, "ZONES", x->col > 0);
      xd_tiny(l, 77, 26, "KEY:", 1);
      xd_marker(l, 77, 33);
      xd_value(l, 82, 33, text, x->col == 1);
      xd_tiny(l, 77, 40, "TRACK:", 1);
      xd_marker(l, 77, 47);
      snprintf(text, sizeof text, "%d", mx_own(x, SU_SPLIT_TRACK) + 1);
      xd_value(l, 82, 47, text, x->col == 2);
      --xg_quiet;
      xd_field(l, 77, 40, 77, 47, "TRACK", text, x->col == 2);
   } else if (x->row[0] >= 2) {   /* the two that start the sequencer: when */
      const int top = x->row[1] > 3 ? x->row[1] - 3 : 0;
      xg_put(l, XG_GROUP, 74, 19, 32, 36, x->col > 0, "TIMING");
      ++xg_quiet;
      xd_value(l, 77, 16, "TIMING", x->col > 0);
      for (int y = 20; y < 55; y += 2) { xf_pixel(l, 74, y, 1); xf_pixel(l, 105, y, 1); }
      --xg_quiet;
      for (int i = 0; i < 4; ++i) {
         xd_pick(l, 76, 26 + 7 * i, 26, multi_timing[top + i], (top + i == timing ? XR_USED : 0) | (top + i == x->row[1] && x->col == 1 ? XR_CURSOR : 0));
         if (top + i == timing) xf_fill(l, 76, 25 + 7 * i, 28, 7, 1);
         xd_tiny(l, 77, 26 + 7 * i, multi_timing[top + i], top + i != timing);
         if (top + i == x->row[1] && x->col == 1 && top + i != timing) xf_frame(l, 76, 25 + 7 * i, 28, 7, 1);
         xg_end();
      }
      xd_scroll(l, 103, 25, 28, 8, top, 4);
   } else xg_put(l, XG_ICON, 80, 27, 21, 18, XJ_MULTI | 0x200, NULL);   /* ALL TRK has nothing to set: the editor's picture of it, faint */
}
static bool multi_button(Extra *x, int b, bool down) {
   Super *u = mx_su(x);
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int by = b == XB_DOWN ? 1 : -1, mode = x->row[0];
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_YES) {   /* the entry under the cursor is taken */
      if (x->col == 0) mx_set(x, SU_MULTI_MODE, mode);
      else if (mode >= 2) { u->kit_now[XK_TIMING] = (uint8_t)x->row[1]; atomic_store(&x->timing, x->row[1]); su_state_changed(u, "Timing"); }
   }
   else if (b == XB_LEFT) x->col = x->col > 0 ? x->col - 1 : 0;
   else if (b == XB_RIGHT) x->col = (int)clamp(x->col + 1, 0, mode == 0 ? 0 : mode == 1 ? 2 : 1);
   else if (x->col == 0) x->row[0] = (int)clamp(mode + by, 0, 3);
   else if (mode == 1) {   /* a key higher with UP */
      if (x->col == 1) mx_set(x, SU_SPLIT_KEY, clamp(mx_own(x, SU_SPLIT_KEY) - by, 0, 127));
      else mx_set(x, SU_SPLIT_TRACK, clamp(mx_own(x, SU_SPLIT_TRACK) - by, 0, SU_TRACKS - 1));
   } else x->row[1] = (int)clamp(x->row[1] + by, 0, 7);
   return true;
}
static void multi_open(Extra *x) {
   x->col = 0;
   x->row[0] = mx_own(x, SU_MULTI_MODE);
   x->row[1] = mx_su(x)->kit_now[XK_TIMING] & 7;
}

/* ---- EDIT KIT: a track's machine, by its family, and where its sound goes and comes from -------------------------- */

typedef struct { const char *name; int n; int8_t machine[7]; const char *label[7]; } XFamily;
/* The families and their machines, in the unit's order. */
static const XFamily ed_family[] = {
   {"GND", 3, {MT_GND, MT_SIN, MT_NOIS}, {"GND", "SIN", "NOIS"}},
   {"SWAVE", 3, {MT_SAW, MT_PULS, MT_ENS}, {"SAW", "PULS", "ENS"}},
   {"SID", 1, {MT_SID}, {"6581"}},
   {"DPRO", 4, {MT_WAVE, MT_BBOX, MT_DDRW, MT_DENS}, {"WAVE", "BBOX", "DDRW", "DENS"}},
   {"FM+", 3, {MT_STAT, MT_PAR, MT_DYN}, {"STAT", "PAR", "DYN"}},
   {"VO", 1, {MT_VO6}, {"VO-6"}},
   {"FX", 7, {MT_THRU, MT_REVERB, MT_CHORUS, MT_DYNAMIX, MT_RINGMOD, MT_PHASER, MT_FLANGER}, {"THRU", "REVERB", "CHORUS", "DYNAMIX", "RINGMOD", "PHASER", "FLANGER"}},
};
enum { ED_FAMILIES = sizeof ed_family / sizeof *ed_family };
/* EDIT KIT (0x21499e): FUNCTION selects mode 2 of 0x24144e (SYN only), otherwise mode 1. */
static void ed_assign(Extra *x, int t, int m, bool syn_only) {
   Super *u = mx_su(x);
   su_machine(u, t, m, syn_only ? MACHINE_SYN : MACHINE_ALL);
   /* Several raw kit bytes can select the same LFO list entry. A full reset restores the exact bytes. */
   if (!syn_only) memcpy(u->kit_now + XK_PAGES + XK_PER * t + P_LFO, (const uint8_t *)&su_kit_pages + P_LFO, P_LEVEL - P_LFO);
   mx_told(u);
}
static void ed_find(int machine, int *family, int *index) {
   for (int f = 0; f < ED_FAMILIES; ++f) for (int i = 0; i < ed_family[f].n; ++i) if (ed_family[f].machine[i] == machine) { *family = f; *index = i; return; }
   *family = *index = 0;
}
static void edit_open(Extra *x) {
   x->col = 0;
   ed_find(mx_tr(x, x->track)->machine, &x->row[0], &x->row[1]);
   x->ed_track = x->track;
}
static void edit_draw(Extra *x, uint8_t *l) {
   static const char *const bus[3] = {"AB", "CD", "EF"};
   const int t = x->track, machine = mx_tr(x, t)->machine;
   int fam, idx;
   char text[24];
   /* another track: the cursors stay where they were, as on the unit (its machine is the one in ink) */
   ed_find(machine, &fam, &idx);
   snprintf(text, sizeof text, "EDIT KIT TRACK:%d", t + 1);
   xd_titled(l, 8, 3, 113, 59, text);
   xd_group(l, 10, 19, 25, 39, "SYNTH", x->col == 0);
   xd_group(l, 40, 19, 37, 39, "MACHINE", x->col == 1);
   xd_group(l, 80, 19, 39, 39, "MIX", x->col >= 2);
   const int ftop = x->row[0] > 4 ? x->row[0] - 4 : 0, mtop = x->row[1] > 4 ? x->row[1] - 4 : 0;
   for (int i = 0; i < 5 && ftop + i < ED_FAMILIES; ++i) {   /* a family in its colour: the tint is 1 + its first machine */
      const int f = ftop + i, y = 25 + 7 * i;
      xd_pick(l, 12, y, ED_FAMILIES > 5 ? 20 : 21, ed_family[f].name, XR_CENTRED | (f == fam ? XR_USED : 0) | (f == x->row[0] ? XR_CURSOR : 0) | (ed_family[f].machine[0] + 1) << 8);
      if (f == fam) xf_fill(l, 12, y - 1, 21, 7, 1);
      xd_tiny_mid(l, 45, y, ed_family[f].name, f != fam);
      if (f == x->row[0] && f != fam) xf_frame(l, 12, y - 1, 21, 7, 1);
      xg_end();
   }
   xd_scroll(l, 33, 24, 35, ED_FAMILIES, ftop, 5);
   const XFamily *f = &ed_family[x->row[0]];
   for (int i = 0; i < 5 && mtop + i < f->n; ++i) {
      const int k = mtop + i, y = 25 + 7 * i;
      const bool current = x->row[0] == fam && k == idx;
      xd_pick(l, 42, y, f->n > 5 ? 32 : 33, f->label[k], XR_CENTRED | (current ? XR_USED : 0) | (k == x->row[1] ? XR_CURSOR : 0) | (f->machine[0] + 1) << 8);
      if (current) xf_fill(l, 42, y - 1, 33, 7, 1);
      xd_tiny_mid(l, 117, y, f->label[k], !current);
      if (k == x->row[1] && !current) xf_frame(l, 42, y - 1, 33, 7, 1);
      xg_end();
   }
   xd_scroll(l, 75, 24, 35, f->n, mtop, 5);
   xg_put(l, XG_LABEL, 83, 25, 0, 0, 0, "OUT BUS");   /* the editor's MIX: the three buses as keys, lit where the track goes */
   for (int i = 0; i < 3; ++i) xg_put(l, XG_CHIP, 83 + 11 * i, 32, 10, 7, (mx_own(x, SU_PER * t + SU_OUT_AB + i) ? 1 : 0) | (x->col == 2 + i ? 2 : 0), bus[i]);
   ++xg_quiet;
   xd_tiny(l, 83, 25, "OUT BUS", 1);
   xd_marker(l, 83, 32);
   for (int i = 0; i < 3; ++i) xd_value(l, 88 + 10 * i, 32, mx_own(x, SU_PER * t + SU_OUT_AB + i) ? bus[i] : "--", x->col == 2 + i);
   --xg_quiet;
   if (MT_FX(machine)) {
      xg_put(l, XG_LABEL, 83, 40, 0, 0, 0, "INPUT");
      xg_put(l, XG_CHIP, 83, 47, 32, 7, 4 | (x->col == 5 ? 2 : 0), su_input[mx_own(x, SU_PER * t + SU_INPUT)]);
      ++xg_quiet;
      xd_tiny(l, 83, 39, "INPUT", 1);
      xd_marker(l, 83, 46);
      xd_value(l, 88, 46, su_input[mx_own(x, SU_PER * t + SU_INPUT)], x->col == 5);
      --xg_quiet;
   }
}
static bool edit_button(Extra *x, int b, bool down) {
   const int t = x->track;
   if (win_track(x, b, down)) return true;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int by = b == XB_DOWN ? 1 : -1, last = MT_FX(mx_tr(x, t)->machine) ? 5 : 4;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_YES) {
      if (x->col < 2) {
         const int m = ed_family[x->row[0]].machine[x->row[1]];
         ed_assign(x, t, m, x->down[XB_FUNCTION]);
         if (MT_FX(m) && !(mx_su(x)->kit_now[XK_ROUTE + t] & (MK_AUX_IN | MK_BUS_IN))) {
            mx_su(x)->kit_now[XK_ROUTE + t] |= MK_AUX_IN;   /* and the kit's byte says NEIBOR in so many bits, as the unit writes it */
            mx_su(x)->kit_now[XK_BUS_SEL + (t < 4)] &= (uint8_t)~(3u << (2 * t & 7));   /* with no bus picked: a cleared kit has AB there for track 1 */
         }
         if (!MT_FX(m) && (mx_su(x)->kit_now[XK_ROUTE + t] & ~7)) {   /* any other machine has no input: the next effect here starts at NEIBOR again */
            mx_set(x, SU_PER * t + SU_INPUT, 0);
            mx_su(x)->kit_now[XK_ROUTE + t] &= 7;
         }
      }
      x->col = 1;   /* and the cursor is in MACHINE, from MIX too, where YES does nothing else (seen on the unit) */
   }
   else if (b == XB_LEFT) x->col = x->col > 0 ? x->col - 1 : 0;
   else if (b == XB_RIGHT) x->col = x->col < last ? x->col + 1 : last;
   else if (x->col == 0) {
      const int was = x->row[0];
      int fam, idx;
      x->row[0] = (int)clamp(was + by, 0, ED_FAMILIES - 1);
      ed_find(mx_tr(x, t)->machine, &fam, &idx);
      if (x->row[0] != was) x->row[1] = x->row[0] == fam ? idx : 0;   /* the family's machines, the one in use first if it is this family's */
   }
   else if (x->col == 1) x->row[1] = (int)clamp(x->row[1] + by, 0, ed_family[x->row[0]].n - 1);
   else if (x->col <= 4) mx_set(x, SU_PER * t + SU_OUT_AB + x->col - 2, !mx_own(x, SU_PER * t + SU_OUT_AB + x->col - 2));   /* UP and DOWN both switch it */
   else mx_set(x, SU_PER * t + SU_INPUT, clamp(mx_own(x, SU_PER * t + SU_INPUT) - by, 0, 6));   /* UP goes on through the inputs */
   return true;
}

/* ---- TRIG TRACK: TRIG POS, PORTAMENTO and the three LEGATO trigs of the track in focus ---------------------------- */

static void trig_draw(Extra *x, uint8_t *l) {
   static const char *const label[5] = {"TRIG POS:", "PORTAMENTO:", "LEGATO AMP:", "LEGATO FLT:", "LEGATO LFO:"};
   const int t = x->track, pos = mx_own(x, SU_TRIG_POS + t);
   char text[24];
   snprintf(text, sizeof text, "TRIG TRACK:%d", t + 1);
   xd_titled(l, 14, 8, 100, 50, text);
   for (int i = 0; i < 5; ++i) {
      if (i == 0) { if (pos) snprintf(text, sizeof text, "TRACK %d", pos); else strcpy(text, "---"); }
      else if (i == 1) strcpy(text, mx_own(x, SU_PORTA + t) ? "ALWAYS" : "ONLY LEGATO");
      else strcpy(text, mx_own(x, SU_LEGATO + SU_TRACKS * (i - 2) + t) ? "ON" : "OFF");
      xd_field(l, 19, 19 + 7 * i, 66, 19 + 7 * i, label[i], text, (i == x->row[0] ? XGF_CURSOR : 0) | (i >= 2 ? XGF_SWITCH : 0));
      ++xg_quiet;
      xd_tiny(l, 18, 19 + 7 * i, label[i], 1);
      xd_value(l, 64, 19 + 7 * i, text, i == x->row[0]);
      --xg_quiet;
   }
}
static bool trig_button(Extra *x, int b, bool down) {
   const int t = x->track;
   if (win_track(x, b, down)) return true;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int by = b == XB_RIGHT ? 1 : -1;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_UP || b == XB_DOWN) x->row[0] = (int)clamp(x->row[0] + (b == XB_DOWN ? 1 : -1), 0, 4);
   else if (b == XB_YES) return true;
   else if (x->row[0] == 0) {   /* --- and the other five tracks: its own is passed over */
      int v = mx_own(x, SU_TRIG_POS + t) + by;
      if (v == t + 1) v += by;
      if (v >= 0 && v <= SU_TRACKS) mx_set(x, SU_TRIG_POS + t, v);
   }
   else {   /* LEFT: ONLY LEGATO, OFF; RIGHT: ALWAYS, ON */
      const int k = x->row[0] == 1 ? SU_PORTA + t : SU_LEGATO + SU_TRACKS * (x->row[0] - 2) + t;
      mx_set(x, k, by > 0);
   }
   return true;
}

/* ---- ASSIGN: what the joystick, velocity and the key move, two rows each: PAGE, DEST, ADD. The tabs as the unit has
 * them: the stick's right and left are one tab, JOY RL, while their MIRR is on (the left goes as the right, by the engine)
 * and two when it is off; up and down the same; then VEL and KEY. MIRR is on the first tab of its pair. Mono Extra has
 * no stick: MIDI pitch bend moves it right and left, controller 1 up and controller 2 down. ------------------------------ */

typedef struct { const char *tab, *name, *source; int src, arrows; } XAssign;   /* src: JOY R, L, U, D, VEL, KEY; arrows: the stick's ways drawn full, bits R L U D */
static const XAssign as_all[8] = {
   {"JOY RL", "JOY R/L", "(PBEND)", 0, 3}, {"JOY R", "JOY R", "(PBEND)", 0, 1}, {"JOY L", "JOY L", "(PBEND)", 1, 2},
   {"JOY UD", "JOY U/D", "(MODW)", 2, 12}, {"JOY U", "JOY U", "(MODW)", 2, 4}, {"JOY D", "JOY D", "(CC#02)", 3, 8},
   {"VEL", "KEY VEL", "(VELOCITY)", 4, 0}, {"KEY", "KEY TRK", "(NOTE)", 5, 0},
};
static int as_tabs(const Extra *x, const XAssign *tab[6]) {
   const int j = SU_JOY + SU_JOY_PER * x->track + SU_JOY_MIRR;
   int n = 0;
   for (int pair = 0; pair < 2; ++pair) {
      if (mx_own(x, j + pair)) tab[n++] = &as_all[3 * pair];
      else { tab[n++] = &as_all[3 * pair + 1]; tab[n++] = &as_all[3 * pair + 2]; }
   }
   tab[n++] = &as_all[6];
   tab[n++] = &as_all[7];
   return n;
}
/* The tab open and its place among the tabs. The window keeps the source it shows (x->col: JOY R, L, U, D, VEL, KEY), so it
 * stays on it when another track has other tabs (seen on the unit); a mirrored pair's second is its first. */
static const XAssign *as_tab_now(Extra *x, int *at) {
   const XAssign *tab[6];
   const int n = as_tabs(x, tab);
   x->col = (int)clamp(x->col, 0, 5);
   for (int i = 0; i < n; ++i) if (tab[i]->src == x->col || (tab[i]->arrows == 3 << (tab[i]->src) && tab[i]->src + 1 == x->col)) { x->col = tab[i]->src; if (at) *at = i; return tab[i]; }
   return tab[0];   /* (not reached) */
}
/* A row's value, i = 3 x row + PAGE, DEST or ADD: the joystick's are the six tracks' own parameters, VEL's and KEY's the track's. */
static int as_get(const Extra *x, int t, int src, int i) {
   return src < 4 ? mx_own(x, SU_JOY + SU_JOY_PER * t + 6 * src + i) : (int)lrint(value(mx_tr(x, t), P_ASSIGN + 6 * (src - 4) + i));
}
static void as_arrow(uint8_t *l, int cx, int cy, int dx, int dy, bool full) {   /* a head 1, 3, 5 wide from nine away, and a shaft */
   for (int i = 0; i < 3; ++i)
      for (int j = -i; j <= i; ++j)
         if (full || j == -i || j == i || i == 2) xf_pixel(l, cx + dx * (9 - i) + (dx ? 0 : j), cy + dy * (9 - i) + (dy ? 0 : j), 1);
   for (int d = 5; d <= 6; ++d) xf_pixel(l, cx + dx * d, cy + dy * d, 1);
}
static void assign_draw(Extra *x, uint8_t *l) {
   const int t = x->track;
   const Plugin *p = mx_tr(x, t);
   int open = 0;
   const XAssign *tab[6], *a = as_tab_now(x, &open);
   const int tabs = as_tabs(x, tab);
   char text[24];
   snprintf(text, sizeof text, "ASSIGN TRACK:%d", t + 1);
   xd_titled(l, 4, 2, 121, 60, text);
   xg_begin(l, XG_TABS, 5, 9, 119, 9, 0);
   xf_fill(l, 5, 9, 119, 9, 1);
   xg_end();
   int wide = 0, pad = 5, gap = 2;   /* a tab is its name and pad; five stand closer together, six side by side with one line between two */
   for (int i = 0; i < tabs; ++i) wide += xd_tiny_w(tab[i]->tab);
   if (wide + 7 * tabs > 117) { pad = 4; gap = 1; }
   if (wide + 5 * tabs > 117) gap = -1;
   for (int i = 0, at = gap < 0 ? 6 : 7; i < tabs; ++i) {   /* the tabs: the one open is clear */
      const char *name = tab[i]->tab;
      const int w = xd_tiny_w(name) + pad;
      xg_text(xg_begin(l, XG_TAB, at, 10, w, 8, (i == open) | (gap < 0) << 1), name);   /* 2: tabs side by side, a line shared */
      if (i == open) xf_fill(l, at, 10, w, 8, 0); else xf_frame(l, at, 10, w, 7, 0);
      xd_tiny(l, at + pad - 2, 12, name, i == open);
      xg_end();
      at += w + gap;
   }
   for (int row = 0; row < 2; ++row) {
      const int y = 20 + 19 * row, page = as_get(x, t, a->src, 3 * row), dest = as_get(x, t, a->src, 3 * row + 1);
      /* the editor's captions name the DATA ENTRY knob that sets each: A B C the first row's, E F G the second's, D and H the switches */
      xg_put(l, XG_LABEL, 9, y, 0, 0, 'A' + 4 * row, "PAGE");
      xg_put(l, XG_LABEL, 30, y, 0, 0, 'B' + 4 * row, "DEST");
      xg_put(l, XG_LABEL, 51, y, 0, 0, 'C' + 4 * row, "ADD");
      ++xg_quiet;
      xd_tiny(l, 9, y, "PAGE", 1);
      xd_tiny(l, 30, y, "DEST", 1);
      xd_tiny(l, 51, y, "ADD", 1);
      --xg_quiet;
      text_for(p, P_LFO, page, 0, text, sizeof text, true);   /* a page's name, as an LFO's PAGE writes it */
      xd_tiny(l, 9, y + 9, text, 1);
      xg_tint(l, page);   /* in the page's colour; PTCH has none */
      const char *name = dest_name(p->machine, page, dest);
      xd_tiny(l, 30, y + 9, strcmp(name, "-") ? name : "---", 1);
      const int add = as_get(x, t, a->src, 3 * row + 2);
      XGOp *dial = xd_dial_as(l, 57, y + 11, add, 2);
      if (dial && !page && !mt_ui_precise_hidden()) {
         --dial->y;   /* leave room for the interval on the colour display */
         char amount[32];
         mu_text(MU_ADD, mu_value(MU_ADD, add << 16, dest << 16), amount, sizeof amount);
         xg_put(l, XG_UNIT, 57, y + 17, 18, 0, 0, amount);
      }
      xd_dots_h(l, 9, 46, y + 15);
   }
   if (a->src == 5 || a->src == 0 || a->src == 2) {   /* the filter's key tracking; a pair's mirror */
      const bool key = a->src == 5, first = key ? value(p, P_HPKEY) >= 0.5 : mx_own(x, SU_JOY + SU_JOY_PER * t + SU_JOY_MIRR + a->src / 2) != 0, second = value(p, P_LPKEY) >= 0.5;
      xg_put(l, XG_LABEL, 68, 20, 0, 0, 'D', key ? "HPF" : "MIRR");
      xg_put(l, XG_CHIP, 68, 29, 16, 7, first, first ? "ON" : "OFF");
      if (key) { xg_put(l, XG_LABEL, 68, 39, 0, 0, 'H', "LPF"); xg_put(l, XG_CHIP, 68, 48, 16, 7, second, second ? "ON" : "OFF"); }
      ++xg_quiet;
      xd_tiny(l, key ? 69 : 68, 20, key ? "HPF" : "MIRR", 1);
      xd_tiny(l, 69, 29, first ? "ON" : "OFF", 1);
      if (key) { xd_tiny(l, 69, 39, "LPF", 1); xd_tiny(l, 69, 48, second ? "ON" : "OFF", 1); }
      --xg_quiet;
   }
   xg_begin(l, XG_DOTS, 88, 19, 88, 57, 0);
   for (int y = 19; y < 59; y += 2) xf_pixel(l, 88, y, 1);
   xg_end();
   xd_tiny_mid(l, 2 * 107, 20, a->name, 1);
   if (a->src < 4) {   /* the stick from above, the tab's ways full */
      xg_begin(l, XG_ICON, 96, 27, 23, 19, XJ_STICK | a->arrows);
      xf_hline(l, 106, 33, 3, 1); xf_hline(l, 106, 39, 3, 1); xf_vline(l, 104, 35, 3, 1); xf_vline(l, 110, 35, 3, 1);
      xf_pixel(l, 105, 34, 1); xf_pixel(l, 109, 34, 1); xf_pixel(l, 105, 38, 1); xf_pixel(l, 109, 38, 1); xf_pixel(l, 107, 36, 1);
      as_arrow(l, 107, 36, 1, 0, a->arrows & 1); as_arrow(l, 107, 36, -1, 0, a->arrows & 2);
      as_arrow(l, 107, 36, 0, -1, a->arrows & 4); as_arrow(l, 107, 36, 0, 1, a->arrows & 8);
   } else if (a->src == 5) {   /* a few keys; an arrow for velocity */
      xg_begin(l, XG_ICON, 96, 29, 23, 13, XJ_KEYS);
      xf_frame(l, 96, 31, 23, 10, 1); for (int i = 1; i < 6; ++i) xf_vline(l, 96 + 4 * i - 1, 31, 10, 1);
   } else {
      xg_begin(l, XG_ICON, 96, 29, 23, 13, XJ_VELOCITY);
      xf_vline(l, 107, 29, 13, 1); for (int i = 0; i < 4; ++i) xf_hline(l, 107 - i, 38 + 3 - i, 2 * i + 1, 1);
   }
   xg_end();
   xd_tiny_mid(l, 2 * 107, 50, a->source, 1);
}
static bool assign_button(Extra *x, int b, bool down) {
   if (win_track(x, b, down)) return true;
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const XAssign *tab[6];
   int at = 0;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_LEFT || b == XB_RIGHT) {
      as_tab_now(x, &at);
      x->col = tab[(int)clamp(at + (b == XB_RIGHT ? 1 : -1), 0, as_tabs(x, tab) - 1)]->src;
   }
   return true;
}
/* A switch of the window (MIRR, HPF, LPF) turned as the unit turns it, like a list of two: four clicks to the other side,
 * the clicks short of it kept as a list knob's are (mx_turned; measured on the unit). */
static bool as_switch(Extra *x, int k, int what, bool was, int clicks) {
   int8_t *acc = &x->knob_acc[k];
   if (x->knob_for[k] != (int16_t)what || x->now - x->knob_at[k] >= 0.48) *acc = 0;
   x->knob_for[k] = (int16_t)what;
   x->knob_at[k] = x->now;
   const int all = *acc + clicks, steps = all / 4;
   *acc = (int8_t)(all - 4 * steps);
   return steps > 0 ? true : steps < 0 ? false : was;
}
/* The DATA ENTRY knobs: A B C the first row's PAGE DEST ADD, E F G the second's; D the pair's MIRR on a joystick tab that
 * has it; on KEY, D and H the filter's two switches. */
static bool assign_turn(Extra *x, int knob, int clicks) {
   const int t = x->track, k = knob - XN_DATA_A;
   const XAssign *a = as_tab_now(x, NULL);
   if (knob == XN_LEVEL) return false;
   if (k % 4 == 3) {
      const int what = 0x2000 + 256 * t + 8 * a->src + k;
      if (a->src == 5) {
         const int id = k == 3 ? P_HPKEY : P_LPKEY;
         const bool was = value(mx_tr(x, t), id) >= 0.5, on = as_switch(x, k, what, was, clicks);
         if (on != was) mx_put(x, t, id, on);
      } else if (k == 3 && (a->src == 0 || a->src == 2)) {
         const int id = SU_JOY + SU_JOY_PER * t + SU_JOY_MIRR + a->src / 2;
         const bool was = mx_own(x, id) != 0, on = as_switch(x, k, what, was, clicks);
         if (on != was) mx_set(x, id, on);
      }
      return true;
   }
   const int i = 3 * (k / 4) + k % 4;
   if (a->src < 4) {
      const int id = SU_JOY + SU_JOY_PER * t + 6 * a->src + i;
      mx_set(x, id, clamp(mx_own(x, id) + clicks, 0, su_hi(id)));
   } else {
      const int id = P_ASSIGN + 6 * (a->src - 4) + i;
      mx_put(x, t, id, clamp(lrint(mx_get(x, t, id)) + clicks, lo_of(id), hi_of(id)));
   }
   return true;
}
