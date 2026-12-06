/* mono_extra_kitwin.h - Mono Extra: the KIT menu's MULTI, EDIT, ASSIGN and TRIG windows. Part of mono_extra_ui.h.
 * Layouts and keys as measured on the unit (lab/extra/shots_kit/INDEX.md).
 * SPDX-License-Identifier: GPL-3.0-only */

/* A box with its heading on the top line; the heading in ink when the box has the focus. */
static void xd_group(uint8_t *l, int x, int y, int w, int h, const char *heading, bool focus) {
   const int tw = xd_tiny_w(heading);
   xf_frame(l, x, y, w, h, 1);
   xf_fill(l, x + 2, y - 3, tw + 3, 7, focus);
   xd_tiny(l, x + 3, y - 2, heading, !focus);
}
/* A value: in ink when it has the focus. */
static void xd_value(uint8_t *l, int x, int y, const char *text, bool focus) {
   if (focus) xf_fill(l, x - 1, y - 1, xd_tiny_w(text) + 2, 7, 1);
   xd_tiny(l, x, y, text, !focus);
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
      if (i == mode) xf_fill(l, 26, 25 + 7 * i, 43, 7, 1);
      xd_tiny(l, 28, 26 + 7 * i, multi_mode[i], i != mode);
      if (i == x->row[0] && i != mode) xf_frame(l, 26, 25 + 7 * i, 43, 7, 1);
   }
   if (x->row[0] == 1) {   /* SPLIT KEY: where the keyboard is split, and which track the upper part begins with */
      xd_value(l, 77, 16, "ZONES", x->col > 0);
      xd_tiny(l, 77, 26, "KEY:", 1);
      xd_marker(l, 77, 33);
      gr_note_name(mx_own(x, SU_SPLIT_KEY), text, sizeof text);
      xd_value(l, 82, 33, text, x->col == 1);
      xd_tiny(l, 77, 40, "TRACK:", 1);
      xd_marker(l, 77, 47);
      snprintf(text, sizeof text, "%d", mx_own(x, SU_SPLIT_TRACK) + 1);
      xd_value(l, 82, 47, text, x->col == 2);
   } else if (x->row[0] >= 2) {   /* the two that start the sequencer: when */
      const int top = x->row[1] > 3 ? x->row[1] - 3 : 0;
      xd_value(l, 77, 16, "TIMING", x->col > 0);
      for (int y = 20; y < 55; y += 2) { xf_pixel(l, 74, y, 1); xf_pixel(l, 105, y, 1); }
      for (int i = 0; i < 4; ++i) {
         if (top + i == timing) xf_fill(l, 76, 25 + 7 * i, 28, 7, 1);
         xd_tiny(l, 77, 26 + 7 * i, multi_timing[top + i], top + i != timing);
         if (top + i == x->row[1] && x->col == 1 && top + i != timing) xf_frame(l, 76, 25 + 7 * i, 28, 7, 1);
      }
   }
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
/* The families and their machines, in the unit's order (GND's own GND is left out). */
static const XFamily ed_family[] = {
   {"GND", 2, {MT_SIN, MT_NOIS}, {"SIN", "NOIS"}},
   {"SWAVE", 3, {MT_SAW, MT_PULS, MT_ENS}, {"SAW", "PULS", "ENS"}},
   {"SID", 1, {MT_SID}, {"6581"}},
   {"DPRO", 4, {MT_WAVE, MT_BBOX, MT_DDRW, MT_DENS}, {"WAVE", "BBOX", "DDRW", "DENS"}},
   {"FM+", 3, {MT_STAT, MT_PAR, MT_DYN}, {"STAT", "PAR", "DYN"}},
   {"VO", 1, {MT_VO6}, {"VO-6"}},
   {"FX", 7, {MT_THRU, MT_REVERB, MT_CHORUS, MT_DYNAMIX, MT_RINGMOD, MT_PHASER, MT_FLANGER}, {"THRU", "REVERB", "CHORUS", "DYNAMIX", "RINGMOD", "PHASER", "FLANGER"}},
};
enum { ED_FAMILIES = sizeof ed_family / sizeof *ed_family };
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
   for (int i = 0; i < 5 && ftop + i < ED_FAMILIES; ++i) {
      const int f = ftop + i, y = 25 + 7 * i;
      if (f == fam) xf_fill(l, 12, y - 1, 21, 7, 1);
      xd_tiny_mid(l, 45, y, ed_family[f].name, f != fam);
      if (f == x->row[0] && f != fam) xf_frame(l, 12, y - 1, 21, 7, 1);
   }
   const XFamily *f = &ed_family[x->row[0]];
   for (int i = 0; i < 5 && mtop + i < f->n; ++i) {
      const int k = mtop + i, y = 25 + 7 * i;
      const bool current = x->row[0] == fam && k == idx;
      if (current) xf_fill(l, 42, y - 1, 33, 7, 1);
      xd_tiny_mid(l, 117, y, f->label[k], !current);
      if (k == x->row[1] && !current) xf_frame(l, 42, y - 1, 33, 7, 1);
   }
   xd_tiny(l, 83, 25, "OUT BUS", 1);
   xd_marker(l, 83, 32);
   for (int i = 0; i < 3; ++i) xd_value(l, 88 + 10 * i, 32, mx_own(x, SU_PER * t + SU_OUT_AB + i) ? bus[i] : "--", x->col == 2 + i);
   if (MT_FX(machine)) {
      xd_tiny(l, 83, 39, "INPUT", 1);
      xd_marker(l, 83, 46);
      xd_value(l, 88, 46, su_input[mx_own(x, SU_PER * t + SU_INPUT)], x->col == 5);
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
         mx_set(x, SU_PER * t + SU_MACHINE, m);
         if (MT_FX(m)) { mx_put(x, t, P_AMP + 2, 64); mx_put(x, t, P_AMP + 3, 64); }   /* the unit's DEC and REL (0x24144e): an effect is opened by a trig as any machine */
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
      xd_tiny(l, 18, 19 + 7 * i, label[i], 1);
      if (i == 0) { if (pos) snprintf(text, sizeof text, "TRACK %d", pos); else strcpy(text, "---"); }
      else if (i == 1) strcpy(text, mx_own(x, SU_PORTA + t) ? "ALWAYS" : "ONLY LEGATO");
      else strcpy(text, mx_own(x, SU_LEGATO + SU_TRACKS * (i - 2) + t) ? "ON" : "OFF");
      xd_value(l, 64, 19 + 7 * i, text, i == x->row[0]);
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

/* ---- ASSIGN: what velocity and the key move, two rows each: PAGE, DEST, ADD. The tabs are a list: the joystick's
 * (JOY RL, JOY U, JOY D) would be more entries of it; its rows stay in the kit and are moved by MIDI as ever. -------- */

typedef struct { const char *tab, *name, *source; int first; bool keys; } XAssign;   /* first: the tab's first parameter of the track's own */
static const XAssign as_tab[] = {
   {"VEL", "KEY VEL", "(VELOCITY)", P_ASSIGN, false},
   {"KEY", "KEY TRK", "(NOTE)", P_ASSIGN + 6, true},
};
enum { AS_TABS = sizeof as_tab / sizeof *as_tab };
static void assign_draw(Extra *x, uint8_t *l) {
   const int t = x->track;
   const Plugin *p = mx_tr(x, t);
   const XAssign *a = &as_tab[x->col];
   char text[24];
   snprintf(text, sizeof text, "ASSIGN TRACK:%d", t + 1);
   xd_titled(l, 4, 2, 121, 60, text);
   xg_begin(l, XG_TABS, 5, 9, 119, 9, 0);
   xf_fill(l, 5, 9, 119, 9, 1);
   xg_end();
   for (int i = 0, at = 7; i < AS_TABS; at += xd_tiny_w(as_tab[i].tab) + 7, ++i) {   /* the tabs: the one open is clear */
      const int w = xd_tiny_w(as_tab[i].tab) + 5;
      xg_text(xg_begin(l, XG_TAB, at, 10, w, 8, i == x->col), as_tab[i].tab);
      if (i == x->col) xf_fill(l, at, 10, w, 8, 0); else xf_frame(l, at, 10, w, 7, 0);
      xd_tiny(l, at + 3, 12, as_tab[i].tab, i == x->col);
      xg_end();
   }
   for (int row = 0; row < 2; ++row) {
      const int id = a->first + 3 * row, y = 20 + 19 * row;
      xd_tiny(l, 9, y, "PAGE", 1);
      xd_tiny(l, 30, y, "DEST", 1);
      xd_tiny(l, 51, y, "ADD", 1);
      text_for(p, P_LFO, value(p, id), 0, text, sizeof text, true);   /* a page's name, as an LFO's PAGE writes it */
      xd_tiny(l, 9, y + 9, text, 1);
      const char *dest = dest_name(p->machine, (int)lrint(value(p, id)), (int)lrint(value(p, id + 1)));
      xd_tiny(l, 30, y + 9, strcmp(dest, "-") ? dest : "---", 1);
      xd_dial(l, 57, y + 11, value(p, id + 2));
      xd_dots_h(l, 9, 46, y + 15);
   }
   if (a->keys) {   /* the filter's key tracking */
      xd_tiny(l, 69, 20, "HPF", 1);
      xd_tiny(l, 69, 29, value(p, P_HPKEY) >= 0.5 ? "ON" : "OFF", 1);
      xd_tiny(l, 69, 39, "LPF", 1);
      xd_tiny(l, 69, 48, value(p, P_LPKEY) >= 0.5 ? "ON" : "OFF", 1);
   }
   xg_begin(l, XG_DOTS, 88, 19, 88, 57, 0);
   for (int y = 19; y < 59; y += 2) xf_pixel(l, 88, y, 1);
   xg_end();
   xd_tiny_mid(l, 2 * 107, 20, a->name, 1);
   if (a->keys) {   /* a few keys; an arrow for velocity */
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
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_LEFT || b == XB_RIGHT) x->col = (int)clamp(x->col + (b == XB_RIGHT ? 1 : -1), 0, AS_TABS - 1);
   return true;
}
/* The DATA ENTRY knobs: A B C the first row's PAGE DEST ADD, E F G the second's; on KEY, D and H the two switches. */
static bool assign_turn(Extra *x, int knob, int clicks) {
   const int t = x->track, k = knob - XN_DATA_A;
   const XAssign *a = &as_tab[x->col];
   if (knob == XN_LEVEL) return false;
   if (k % 4 == 3) { if (a->keys) mx_put(x, t, k == 3 ? P_HPKEY : P_LPKEY, clicks > 0); return true; }
   const int id = a->first + 3 * (k / 4) + k % 4;
   mx_put(x, t, id, clamp(lrint(mx_get(x, t, id)) + clicks, lo_of(id), hi_of(id)));
   return true;
}
