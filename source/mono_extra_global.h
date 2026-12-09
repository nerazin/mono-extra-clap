/* mono_extra_global.h - Mono Extra: the eight GLOBAL slots, kept as the unit keeps them (0x108 bytes each, at
 * 0x7162a0 + 0x108 x slot), the GLOBAL window that picks one and the menu that edits it. Part of mono_extra_ui.h.
 * Layout of a slot and of the screens as measured on the unit (lab/extra/shots_global/INDEX.md). Left out, with their
 * menu entries: TURBO and the FILE row (SysEx and the DigiPRO manager).
 * SPDX-License-Identifier: GPL-3.0-only */

enum { G_AUTO = 0, G_BASE, G_SPAN, G_TRIG, G_MAP, G_SYNC, G_TRANSPORT, G_OUT_SEQ, G_OUT_ARP, G_OUT_KEY, G_OUT_TRANSPORT, G_OUT_CLOCK, G_OUT_PRG,
       G_MIDI_CH = 0x12, G_MIDI_CC = 0x18, G_MAP_KEY = 0x3c, G_MAP_PAT = 0x5c, G_MAP_OFS = 0x7c, G_MAP_LEN = 0x9c, G_MAP_TRN = 0xbc, G_MAP_TIM = 0xdc,
       G_ROUTING = 0xfc, G_PRG_IN, G_JOY, G_VEL_CURVE, G_VEL_FIXED, G_KNOB_RES, G_TUNE = 0x104, G_MAP_ROWS = 32 };

static uint8_t *gl(Extra *x) { return x->glob[x->slot]; }
/* A slot as the unit's CLEAR GLOBAL and its EMPTY RESET make it (0x240b32), but for two settings of CONTROL IN: the
 * plug-in's slots take the tempo and the transport from outside, that is from the host, where the unit's own default
 * is INTERNAL and IGNORE (the user's word, 2026-12-05). */
static void gl_default(uint8_t *g) {
   static const uint8_t head[13] = {8, 0, 6, 6, 7, 1, 1, 0, 0, 2, 1, 1, 0};
   memset(g, 0, MX_SLOT);
   memcpy(g, head, sizeof head);
   for (int m = 0; m < 6; ++m) { g[G_MIDI_CH + m] = (uint8_t)(9 + m); g[G_MIDI_CC + 4 * m] = 1; g[G_MIDI_CC + 4 * m + 1] = 2; g[G_MIDI_CC + 4 * m + 2] = 7; g[G_MIDI_CC + 4 * m + 3] = 10; g[0x30 + m] = 1; }
   for (int r = 0; r < G_MAP_ROWS; ++r) { g[G_MAP_KEY + r] = (uint8_t)(r < 9 ? 11 + 12 * r : 0x77); g[G_MAP_PAT + r] = g[G_MAP_OFS + r] = 0xff; g[G_MAP_LEN + r] = 16; }
   g[G_ROUTING] = g[G_PRG_IN] = 1;
   g[G_VEL_FIXED] = 127;
   g[G_TUNE + 2] = 0x11;   /* 440.0 Hz in tenths, a long */
   g[G_TUNE + 3] = 0x30;
}
static int gl_tune(const uint8_t *g) { return g[G_TUNE + 2] << 8 | g[G_TUNE + 3]; }
/* MULTI TRIG's, MULTI MAP's and the auto track's channels follow the base channel and the span, each the next one
 * free if it is on (0x2493de, 0x24935a, 0x2492bc, 0x2491e4, 0x2490fc); one past sixteen is kept and shown as off. */
static void gl_channels(uint8_t *g, bool trig, bool map, bool autoch) {
   int next = g[G_BASE] + g[G_SPAN];
   g[G_TRIG] = trig ? (uint8_t)next++ : 0xff;
   g[G_MAP] = map ? (uint8_t)next++ : 0xff;
   g[G_AUTO] = autoch ? (uint8_t)next : 0xff;
}
/* The slot in use, into what plays by it. */
static void gl_apply(Extra *x) {
   const uint8_t *g = gl(x);
   static const uint8_t routing[3] = {1, 0, 2};   /* the slot's 3xSTEREO + AB=MIX, 3xSTEREO, 6xMONO as SUPER's ROUTING */
   if (mx_own(x, SU_ROUTING) != routing[g[G_ROUTING] % 3]) mx_set(x, SU_ROUTING, routing[g[G_ROUTING] % 3]);
   for (int t = 0; t < SU_TRACKS; ++t) if (lrint(mx_get(x, t, P_MTUNE) * 10) != gl_tune(g)) mx_put(x, t, P_MTUNE, gl_tune(g) / 10.0);
   const int trig = g[G_TRIG] < 16 ? g[G_TRIG] + 1 : 0;
   if (mx_own(x, SU_MULTI_CH) != trig) mx_set(x, SU_MULTI_CH, trig);
   atomic_store(&x->base, g[G_BASE]);
   atomic_store(&x->span, g[G_SPAN]);
   atomic_store(&x->auto_ch, g[G_AUTO] < 16 ? g[G_AUTO] : -1);
   atomic_store(&x->map_ch, g[G_MAP] < 16 ? g[G_MAP] : -1);
   atomic_store(&x->sync, g[G_SYNC] != 0);
   atomic_store(&x->accept, g[G_TRANSPORT] != 0);
   atomic_store(&x->prg_in, g[G_PRG_IN] == 0 ? -1 : g[G_PRG_IN] == 1 ? g[G_BASE] : g[G_PRG_IN] - 2);
   atomic_store(&x->out_seq, g[G_OUT_SEQ] % 3);
   atomic_store(&x->out_arp, g[G_OUT_ARP] % 3);
   atomic_store(&x->out_key, g[G_OUT_KEY] % 3);
   atomic_store(&x->out_transport, g[G_OUT_TRANSPORT] != 0);
   atomic_store(&x->out_clock, g[G_OUT_CLOCK] != 0);
   atomic_store(&x->out_prg, g[G_OUT_PRG]);
   atomic_store(&x->live, x->slot);
}
static void gl_changed(Extra *x) { gl_apply(x); su_state_changed(mx_su(x), "Global"); }

/* ---- the GLOBAL window: the eight slots ---------------------------------------------------------------------------- */

static void global_draw(Extra *x, uint8_t *l) {
   xd_titled(l, 19, 7, 90, 51, "GLOBAL");
   xg_begin(l, XG_ICON, 21, 16, 33, 25, XJ_CHIP);
   for (int j = 0; j < 6; ++j) for (int i = 0; i < 8; ++i) xf_pixel(l, 23 + 4 * i, 18 + 4 * j, 1);   /* a chip, in dots */
   xg_end();
   xg_put(l, XG_LABEL, 38, 42, 1, 0, 0, "MONO EXTRA");   /* the editor's: under the chip's middle, and the slots as eight keys on one grid */
   xg_put(l, XG_LABEL, 38, 49, 1, 0, 0, MT_VERSION);
   xg_put(l, XG_LABEL, 64, 17, 0, 0, 0, "SLOT");
   ++xg_quiet;
   xd_tiny(l, 22, 42, "MONO EXTRA", 1);
   xd_tiny(l, 26, 49, MT_VERSION, 1);
   xd_tiny(l, 66, 17, "SLOT", 1);
   --xg_quiet;
   for (int i = 0; i < 8; ++i) {
      const int cx = 66 + 10 * (i % 4) + (i % 4 == 3 ? 2 : 0), cy = 25 + 12 * (i / 4);
      const char one[2] = {(char)('1' + i), 0};
      xg_text(xg_begin(l, XG_SLOT, 64 + 11 * (i % 4), 23 + 12 * (i / 4), 10, 11, (i == x->slot ? 1 : 0) | (i == x->g_at ? 2 : 0)), one);
      if (i == x->slot) xf_fill(l, cx - 2, cy - 2, 9, 11, 1);
      xf_text(l, cx, cy, one, XF_FONT_BOLD, i != x->slot);
      if (i == x->g_at && i != x->slot) xf_frame(l, cx - 2, cy - 2, 9, 11, 1);
      xg_end();
   }
}
static bool global_button(Extra *x, int b, bool down) {
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_LEFT) { if (x->g_at > 0) --x->g_at; }
   else if (b == XB_RIGHT) { if (x->g_at < 7) ++x->g_at; }
   else if (b == XB_UP) { if (x->g_at >= 4) x->g_at -= 4; }
   else if (b == XB_DOWN) { if (x->g_at < 4) x->g_at += 4; }
   else if (x->g_at != x->slot) { x->slot = x->g_at; gl_changed(x); }   /* YES: the slot is taken; on the one in use, its menu */
   else { x->gm_row = x->gm_sub = x->gm_col = 0; mx_win_open(x, W_GMENU); }
   return true;
}

/* ---- GLOBAL n EDIT: three rows, each with its list ------------------------------------------------------------------ */

enum { GL_TUNE, GL_ROUTING, GL_CHANNELS, GL_OUT1, GL_OUT2, GL_IN, GL_MAP, GL_MECH, GL_MIDI };
static const struct { const char *name; int n; int8_t leaf[6]; const char *item[6]; } gm_row[3] = {
   {"AUDIO", 2, {GL_TUNE, GL_ROUTING}, {"MASTER TUNE", "ROUTING"}},
   {"CONTROL", 6, {GL_CHANNELS, GL_OUT1, GL_OUT2, GL_IN, GL_MAP, GL_MECH}, {"MIDI CHANLS", "CONTROL OUT1", "CONTROL OUT2", "CONTROL IN", "MULTIMAP EDIT", "MECH SETTINGS"}},
   {"MIDI SEQ", 1, {GL_MIDI}, {"MIDISEQ SET"}},
};
static void gl_frame(Extra *x, uint8_t *l, const char *leaf) {
   char text[20], whole[48];
   snprintf(text, sizeof text, "GLOBAL %d EDIT", x->slot + 1);
   snprintf(whole, sizeof whole, leaf ? "GLOBAL %d\t%s" : "GLOBAL %d", x->slot + 1, leaf);
   xg_text(xg_begin(l, XG_WINDOW, 1, 1, 126, 62, 3), whole);   /* the editor's page: where one is, in its bar */
   xf_fill(l, 1, 1, 126, 62, 0);
   xf_fill(l, 1, 1, 126, 8, 1);
   xd_tiny_mid(l, XLCD_W, 2, text, 0);
   if (leaf) { xd_tiny(l, 121 - xd_tiny_w(leaf), 12, leaf, 1); xf_hline(l, 7, 20, 115, 1); }
   xg_end();
}
static void gmenu_draw(Extra *x, uint8_t *l) {
   gl_frame(x, l, NULL);
   for (int i = 0; i < 3; ++i) {
      const int y = 16 + 12 * i;
      xg_text(xg_begin(l, XG_TILE, 6, y - 3, 61, 11, (XJ_AUDIO + i) | (i != x->gm_row ? 0 : x->gm_col ? XGT_FAINT : XGT_PICKED)), gm_row[i].name);
      xf_frame(l, 10, y - 2, 14, 9, 1);   /* a plain box where the unit has a picture */
      xf_fill(l, 12 + 3 * i, y, 4, 5, 1);
      if (i == x->gm_row) { if (x->gm_col) xf_frame(l, 35, y - 1, xd_label_w(gm_row[i].name) + 4, 7, 1); else xf_fill(l, 35, y - 1, xd_label_w(gm_row[i].name) + 4, 7, 1); }
      xd_label(l, 37, y, gm_row[i].name, !(i == x->gm_row && !x->gm_col));
      xg_end();
   }
   xd_dots_v(l, 70, 14, 60);
   for (int i = 0; i < gm_row[x->gm_row].n; ++i) {
      const bool at = x->gm_col && i == x->gm_sub;
      xd_pick(l, 73, 16 + 7 * i, 50, gm_row[x->gm_row].item[i], at ? XR_USED : 0);
      if (at) xf_fill(l, 73, 15 + 7 * i, xd_tiny_w(gm_row[x->gm_row].item[i]) + 2, 7, 1);
      xd_tiny(l, 74, 16 + 7 * i, gm_row[x->gm_row].item[i], !at);
      xg_end();
   }
}
static void gleaf_open(Extra *x, int leaf);
static bool gmenu_button(Extra *x, int b, bool down) {
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int by = b == XB_DOWN ? 1 : -1;
   if (b == XB_NO || b == XB_LEFT) { if (x->gm_col) x->gm_col = 0; else if (b == XB_NO) mx_win_close(x); }
   else if (b == XB_RIGHT) { if (!x->gm_col) { x->gm_col = 1; x->gm_sub = 0; } }
   else if (b == XB_YES) { if (x->gm_col) gleaf_open(x, gm_row[x->gm_row].leaf[x->gm_sub]); }
   else if (x->gm_col) x->gm_sub = (int)clamp(x->gm_sub + by, 0, gm_row[x->gm_row].n - 1);
   else x->gm_row = (int)clamp(x->gm_row + by, 0, 2);
   return true;
}

/* ---- the settings: rows of a name and a value ------------------------------------------------------------------------ */

typedef struct { const char *label; int at, n; const char *text[3]; } GItem;   /* n values; texts for the first three, the rest numbered */
static const GItem gl_out1[3] = {{"SEQUENCER", G_OUT_SEQ, 3, {"INT", "OUT", "INT+OUT"}}, {"ARP", G_OUT_ARP, 3, {"INT", "OUT", "INT+OUT"}}, {"KEYBOARD", G_OUT_KEY, 3, {"INT", "OUT", "INT+OUT"}}};
static const GItem gl_out2[3] = {{"TRANSPORT", G_OUT_TRANSPORT, 2, {"OFF", "OUT"}}, {"MIDI CLOCK", G_OUT_CLOCK, 2, {"OFF", "OUT"}}, {"PRG CHANGE", G_OUT_PRG, 18, {"OFF", "BASE", "CH"}}};
static const GItem gl_in[3] = {{"TEMPO SYNC", G_SYNC, 2, {"INTERNAL", "EXT MIDI CLK"}}, {"TRANSPORT", G_TRANSPORT, 2, {"IGNORE", "ACCEPT"}}, {"PRG CHANGE", G_PRG_IN, 18, {"IGNORE", "BASE", "CHAN"}}};
static const GItem gl_mech[4] = {{"KNOB RESOLUTION", G_KNOB_RES, 2, {"24", "32"}}, {"VELOCITY CURVE", G_VEL_CURVE, 3, {"LINEAR", "SOFT", "FIXED"}},
                                 {"FIXED VELOCITY", G_VEL_FIXED, 128, {NULL}}, {"JOYSTICK MAPPING", G_JOY, 2, {"TIGHT", "FULL"}}};
static const GItem *gl_items(int leaf, int *n) {
   *n = leaf == GL_MECH ? 4 : 3;
   return leaf == GL_OUT1 ? gl_out1 : leaf == GL_OUT2 ? gl_out2 : leaf == GL_IN ? gl_in : gl_mech;
}
static void gl_item_text(const GItem *it, int v, char *out, size_t cap) {
   if (!it->text[0]) snprintf(out, cap, "%03d", v);
   else if (v < 2 || it->n <= 3) snprintf(out, cap, "%s", it->text[v]);
   else snprintf(out, cap, "%s%02d", it->text[2], v - 1);
}
static void gl_note(int key, char *out, size_t cap) { gr_note_name(key + 12, out, cap); }   /* the map's keys read from C-0 at 0 */
static void gleaf_draw(Extra *x, uint8_t *l) {
   static const char *const title[9] = {"MASTER TUNE", "EDIT ROUTING", "MIDI CHANNELS", "CONTROL OUT1", "CONTROL OUT2", "CONTROL IN", "MULTIMAP EDIT", "MECHANICAL SETTINGS", "MIDI SEQ SETTINGS"};
   const uint8_t *g = gl(x);
   char text[24];
   gl_frame(x, l, title[x->leaf]);
   switch (x->leaf) {
   case GL_TUNE:
      snprintf(text, sizeof text, "%d.%d HZ", gl_tune(g) / 10, gl_tune(g) % 10);
      xg_put(l, XG_GROUP, 14, 28, 100, 13, 0, "");
      xd_field(l, 20, 32, 76, 32, "MASTER FREQ", text, XGF_CURSOR);
      ++xg_quiet;
      xd_tiny(l, 17, 35, "MASTER FREQ:", 1);
      snprintf(text, sizeof text, "%d.%d", gl_tune(g) / 10, gl_tune(g) % 10);
      xd_value(l, 68, 35, text, true);
      xd_tiny(l, 92, 35, "HZ", 1);
      --xg_quiet;
      break;
   case GL_ROUTING: {
      static const char *const mode[3] = {"3XSTEREO + AB=MIX", "3XSTEREO", "6XMONO"};
      xd_group(l, 24, 24, 77, 27, "MODE", false);
      for (int i = 0; i < 3; ++i) {
         xd_pick(l, 26, 30 + 7 * i, 73, mode[i], (i == g[G_ROUTING] ? XR_USED : 0) | (i == x->row[0] ? XR_CURSOR : 0));
         if (i == g[G_ROUTING]) xf_fill(l, 26, 29 + 7 * i, 73, 7, 1);
         xd_tiny(l, 28, 30 + 7 * i, mode[i], i != g[G_ROUTING]);
         if (i == x->row[0] && i != g[G_ROUTING]) xf_frame(l, 26, 29 + 7 * i, 73, 7, 1);
         xg_end();
      }
   } break;
   case GL_CHANNELS: {
      static const char *const label[5] = {"BASE CHANNEL:", "CHANNEL SPAN:", "MULTI TRIG CH:", "MULTI MAP CH:", "AUTO TRACK CH:"};
      static const uint8_t at[5] = {G_BASE, G_SPAN, G_TRIG, G_MAP, G_AUTO}, y[5] = {24, 32, 39, 46, 53};
      for (int i = 0; i < 5; ++i) {
         const int v = g[at[i]];
         if (i == 1) snprintf(text, sizeof text, "%02d", v); else if (v > 15) strcpy(text, "--"); else snprintf(text, sizeof text, "%02d", v + 1);
         if (!i) xg_put(l, XG_GROUP, 14, 18, 100, 42, 0, "");   /* the editor's rows stand evenly, in a well */
         xd_field(l, 20, 22 + 7 * i, 90, 22 + 7 * i, label[i], text, i == x->row[0]);
         ++xg_quiet;
         xd_tiny(l, 78 - xd_tiny_w(label[i]), y[i], label[i], 1);
         xd_value(l, 89, y[i], text, i == x->row[0]);
         --xg_quiet;
      }
   } break;
   case GL_MAP: {
      static const char *const head[6] = {"RANGE", "PAT", "OFS", "LEN", "TRN", "TIM"};
      static const uint8_t hx[6] = {12, 46, 62, 78, 94, 108};
      xg_put(l, XG_GROUP, 5, 19, 118, 42, 0, "");   /* the editor's table: a well, the column's name lit where the cursor is */
      xg_put(l, XG_DOTS, 8, 29, 119, 29, 0, NULL);
      for (int c = 0; c < 6; ++c) xg_put(l, XG_LABEL, hx[c] + (c ? 0 : 6), 23, 0, c == x->col, 0, head[c]);
      ++xg_quiet;
      xf_frame(l, 7, 25, 115, 35, 1);
      for (int c = 0; c < 6; ++c) { xf_fill(l, hx[c] - 1, 22, xd_tiny_w(head[c]) + 2, 7, c == x->col); xd_tiny(l, hx[c], 23, head[c], c != x->col); }
      --xg_quiet;
      const int top = x->row[0] > 3 ? x->row[0] - 3 : 0;
      for (int i = 0; i < 4; ++i) {
         const int r = top + i, y = 31 + 7 * i, lo = r ? g[G_MAP_KEY + r - 1] + 1 : 0;
         char a[8], b[8];
         gl_note(lo, a, sizeof a); gl_note(g[G_MAP_KEY + r], b, sizeof b);
         xd_tiny(l, 10, y, a, 1);
         ++xg_quiet; xf_pixel(l, 23, y + 2, 1); --xg_quiet;
         xg_put(l, XG_LABEL, 22, y, 1, 0, 0, "-");
         xd_value(l, 26, y, b, r == x->row[0] && x->col == 0);
         const int pat = g[G_MAP_PAT + r], ofs = g[G_MAP_OFS + r], trn = (int8_t)g[G_MAP_TRN + r], tim = g[G_MAP_TIM + r];
         if (pat == 0xff) strcpy(text, "CUR"); else snprintf(text, sizeof text, "%c%02d", 'A' + pat / 16, pat % 16 + 1);
         xd_value(l, 46, y, text, r == x->row[0] && x->col == 1);
         if (ofs == 0xff) strcpy(text, "--"); else snprintf(text, sizeof text, "%02d", ofs);
         xd_value(l, 64, y, text, r == x->row[0] && x->col == 2);
         if (ofs == 0xff) strcpy(text, "--"); else snprintf(text, sizeof text, "%02d", g[G_MAP_LEN + r]);
         xd_value(l, 80, y, text, r == x->row[0] && x->col == 3);
         if (!trn) strcpy(text, "---"); else snprintf(text, sizeof text, "%+03d", trn);
         xd_value(l, 94, y, text, r == x->row[0] && x->col == 4);
         if (!tim) strcpy(text, "DIR"); else snprintf(text, sizeof text, "%d", 1 << (tim - 1));
         xd_value(l, 108, y, text, r == x->row[0] && x->col == 5);
      }
   } break;
   case GL_MIDI: {
      static const char *const head[6] = {"TRK", "CH", "CL1", "CL2", "CL3", "CL4"};
      xg_put(l, XG_GROUP, 9, 19, 110, 42, 0, "");
      xg_put(l, XG_DOTS, 12, 29, 115, 29, 0, NULL);
      for (int c = 0; c < 6; ++c) xg_put(l, XG_LABEL, (c ? 16 : 15) + 17 * c, 23, 0, c && c - 1 == x->col, 0, head[c]);
      ++xg_quiet;
      xf_frame(l, 11, 26, 107, 34, 1);
      for (int c = 0; c < 6; ++c) { xf_fill(l, 15 + 17 * c, 23, xd_tiny_w(head[c]) + 2, 7, 0); xd_tiny(l, 16 + 17 * c, 24, head[c], 1); }
      --xg_quiet;
      const int top = x->row[0] > 3 ? x->row[0] - 3 : 0;
      for (int i = 0; i < 4; ++i) {
         const int m = top + i, y = 31 + 7 * i;
         snprintf(text, sizeof text, "#%d", m + 1);
         xd_value(l, 16, y, text, m == x->row[0]);
         for (int c = 0; c < 5; ++c) {
            const int v = c ? g[G_MIDI_CC + 4 * m + c - 1] : g[G_MIDI_CH + m];
            if (!c) snprintf(text, sizeof text, "%02d", v + 1); else if (v == 0xff) strcpy(text, "AFT"); else snprintf(text, sizeof text, "%03d", v);
            xd_field(l, 33 + 17 * c, y, 33 + 17 * c, y, "", text, m == x->row[0] && c == x->col);
            ++xg_quiet;
            xd_tiny(l, 33 + 17 * c, y, text, 1);
            if (m == x->row[0] && c == x->col) xf_frame(l, 31 + 17 * c, y - 1, xd_tiny_w(text) + 4, 7, 1);
            --xg_quiet;
         }
      }
   } break;
   default: {
      int n;
      const GItem *it = gl_items(x->leaf, &n);
      for (int i = 0; i < n; ++i) {
         const int y = (x->leaf == GL_MECH ? 25 : 28) + (x->leaf == GL_MECH ? 9 : 8) * i;
         gl_item_text(&it[i], g[it[i].at], text, sizeof text);
         if (!i) xg_put(l, XG_GROUP, 14, y - 5, 100, (x->leaf == GL_MECH ? 9 : 8) * (n - 1) + 15, 0, "");
         xd_field(l, 20, y, x->leaf == GL_MECH ? 88 : 76, y, it[i].label, text, i == x->row[0]);
         ++xg_quiet;
         snprintf(text, sizeof text, "%s:", it[i].label);
         xd_tiny(l, x->leaf == GL_MECH ? 26 : 24, y, text, 1);
         gl_item_text(&it[i], g[it[i].at], text, sizeof text);
         xd_value(l, x->leaf == GL_MECH ? 98 : 70, y, text, i == x->row[0]);
         --xg_quiet;
      }
   } }
}
static void gleaf_open(Extra *x, int leaf) {
   x->leaf = leaf;
   x->row[0] = leaf == GL_ROUTING ? gl(x)[G_ROUTING] : 0;
   x->col = 0;
   memset(x->acc, 0, sizeof x->acc);
   mx_win_open(x, W_GLEAF);
}
/* A multi map range's value moved a step. */
static void gmap_edit(Extra *x, int by) {
   uint8_t *g = gl(x);
   const int r = x->row[0];
   switch (x->col) {
   case 0: {   /* its upper key, between its neighbours' */
      const int lo = r ? g[G_MAP_KEY + r - 1] + 1 : 0, hi = r < G_MAP_ROWS - 1 && g[G_MAP_KEY + r + 1] < 0x77 ? g[G_MAP_KEY + r + 1] - 1 : 0x77;
      g[G_MAP_KEY + r] = (uint8_t)clamp(g[G_MAP_KEY + r] + by, lo, hi);
   } break;
   case 1: { const int v = (g[G_MAP_PAT + r] == 0xff ? -1 : g[G_MAP_PAT + r]) + by; g[G_MAP_PAT + r] = (uint8_t)(v < 0 ? 0xff : v > 127 ? 127 : v); } break;   /* CUR, A01.. */
   case 2: {
      const int v = (g[G_MAP_OFS + r] == 0xff ? -1 : g[G_MAP_OFS + r]) + by;
      if (g[G_MAP_OFS + r] == 0xff && v >= 0) g[G_MAP_LEN + r] = (uint8_t)(g[G_MAP_PAT + r] == 0xff ? 64 : pat_length(&mx_tr(x, 0)->ui.pat[g[G_MAP_PAT + r] & 127]));   /* a start set for the first time: the length is the pattern's (64 for CUR), as seen on the unit */
      g[G_MAP_OFS + r] = (uint8_t)(v < 0 ? 0xff : v > 62 ? 62 : v);
      if (v >= 0 && g[G_MAP_LEN + r] > 64 - v) g[G_MAP_LEN + r] = (uint8_t)(64 - (v > 62 ? 62 : v));
   } break;
   case 3: if (g[G_MAP_OFS + r] != 0xff) g[G_MAP_LEN + r] = (uint8_t)clamp(g[G_MAP_LEN + r] + by, 2, 64 - g[G_MAP_OFS + r]); break;
   case 4: g[G_MAP_TRN + r] = (uint8_t)(int8_t)clamp((int8_t)g[G_MAP_TRN + r] + by, -48, 48); break;
   default: g[G_MAP_TIM + r] = (uint8_t)clamp(g[G_MAP_TIM + r] + by, 0, 7);
   }
}
static bool gleaf_button(Extra *x, int b, bool down) {
   uint8_t *g = gl(x);
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   const int side = b == XB_RIGHT ? 1 : -1, way = b == XB_DOWN ? 1 : -1;
   const bool turn = b == XB_LEFT || b == XB_RIGHT, move = b == XB_UP || b == XB_DOWN;
   if (b == XB_NO) { mx_win_close(x); return true; }
   switch (x->leaf) {
   case GL_TUNE: {   /* UP and DOWN whole Hz, LEFT and RIGHT tenths */
      const int v = (int)clamp(gl_tune(g) + (move ? -10 * way : turn ? side : 0), 4000, 4999);
      g[G_TUNE + 2] = (uint8_t)(v >> 8);
      g[G_TUNE + 3] = (uint8_t)v;
   } break;
   case GL_ROUTING:
      if (move) x->row[0] = (int)clamp(x->row[0] + way, 0, 2);
      else if (b == XB_YES) g[G_ROUTING] = (uint8_t)x->row[0];
      break;
   case GL_CHANNELS:
      if (move) x->row[0] = (int)clamp(x->row[0] + way, 0, 4);
      else if (turn) {
         bool on[3] = {g[G_TRIG] != 0xff, g[G_MAP] != 0xff, g[G_AUTO] != 0xff};
         if (x->row[0] == 0) g[G_BASE] = (uint8_t)clamp(g[G_BASE] + side, 0, 15);
         else if (x->row[0] == 1) g[G_SPAN] = (uint8_t)clamp(g[G_SPAN] + side, 0, 6);
         else on[x->row[0] - 2] = side > 0;
         gl_channels(g, on[0], on[1], on[2]);
      }
      break;
   case GL_MAP:
      if (x->down[XB_FUNCTION] && move) {   /* FUNCTION + DOWN: a range more, the one under the cursor split; FUNCTION + UP: this one less */
         static const int col[6] = {G_MAP_KEY, G_MAP_PAT, G_MAP_OFS, G_MAP_LEN, G_MAP_TRN, G_MAP_TIM};
         const int r = x->row[0];
         for (int c = 0; c < 6; ++c) {
            uint8_t *p = g + col[c];
            if (way > 0) memmove(p + r + 1, p + r, (size_t)(G_MAP_ROWS - 1 - r)); else { memmove(p + r, p + r + 1, (size_t)(G_MAP_ROWS - 1 - r)); p[G_MAP_ROWS - 1] = c == 0 ? 0x77 : c == 1 || c == 2 ? 0xff : c == 3 ? 16 : 0; }
         }
         if (way > 0) { const int lo = r ? g[G_MAP_KEY + r - 1] + 1 : 0; g[G_MAP_KEY + r] = (uint8_t)((lo + g[G_MAP_KEY + r + 1]) / 2); }
      }
      else if (move) x->row[0] = (int)clamp(x->row[0] + way, 0, G_MAP_ROWS - 1);
      else if (turn) x->col = (int)clamp(x->col + side, 0, 5);
      break;
   case GL_MIDI:
      if (move) x->row[0] = (int)clamp(x->row[0] + way, 0, 5); else if (turn) x->col = (int)clamp(x->col + side, 0, 4);
      break;
   default: {
      int n;
      const GItem *it = gl_items(x->leaf, &n);
      if (move) x->row[0] = (int)clamp(x->row[0] + way, 0, n - 1);
      else if (turn) g[it[x->row[0]].at] = (uint8_t)clamp(g[it[x->row[0]].at] + side, it[x->row[0]].text[0] ? 0 : 1, it[x->row[0]].n - 1);
   } }
   if (b != XB_NO && !(move && x->leaf != GL_TUNE && !(x->leaf == GL_MAP && x->down[XB_FUNCTION]))) gl_changed(x);
   return true;
}
/* LEVEL edits the multi map's and the MIDI tracks' cells, four clicks a step, and FIXED VELOCITY. */
static bool gleaf_turn(Extra *x, int knob, int clicks) {
   uint8_t *g = gl(x);
   if (knob != XN_LEVEL || (x->leaf != GL_MAP && x->leaf != GL_MIDI && x->leaf != GL_MECH)) return false;
   const int n = x->leaf == GL_MECH ? clicks : fn_steps(x, knob, clicks);   /* FIXED VELOCITY a click a step */
   if (!n) return true;
   if (x->leaf == GL_MAP) gmap_edit(x, n);
   else if (x->leaf == GL_MECH) g[G_VEL_FIXED] = (uint8_t)clamp(g[G_VEL_FIXED] + n, 1, 127);
   else if (x->col == 0) g[G_MIDI_CH + x->row[0]] = (uint8_t)clamp(g[G_MIDI_CH + x->row[0]] + n, 0, 15);
   else { uint8_t *c = &g[G_MIDI_CC + 4 * x->row[0] + x->col - 1]; const int v = (*c == 0xff ? -1 : *c) + n; *c = (uint8_t)(v < 0 ? 0xff : v > 127 ? 127 : v); }   /* AFT below 000 */
   gl_changed(x);
   return true;
}
