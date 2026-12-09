/* mono_extra_kit.h - Mono Extra: the KIT menu and its LOAD, SAVE and naming windows; the unit's kit memory with its
 * UNDO KIT. Part of mono_extra_ui.h. Layouts measured on the unit's screens.
 * SPDX-License-Identifier: GPL-3.0-only */

/* ---- the kit memory ------------------------------------------------------------------------------------------------ */

static void kit_name(const uint8_t *image, char *out) {   /* eleven bytes: text and a zero; 0xff first: never named */
   if (image[XK_NAME] == 0xff) { strcpy(out, "NEW KIT"); return; }
   memcpy(out, image + XK_NAME, 10);
   out[10] = 0;
}
/* A kit's bytes went into the parameters (su_kit_walk). MULTI TRIG's TIMING has none: the sequencer started by notes
 * takes it from here. */
static void mx_kit_taken(Super *u, const uint8_t *b) { if (u->extra) atomic_store(&u->extra->timing, b[XK_TIMING] & 7); }
/* A kit of the memory, or with n = -1 the UNDO KIT, becomes the kit being played (0x2495ac); the one played until now
 * becomes the UNDO KIT. An empty place gives a new kit. The playing pattern is tied to the kit (0x22ee04). */
static void kit_load(Extra *x, int n) {
   Super *u = mx_su(x);
   uint8_t was[MX_KIT_SIZE];
   su_kit_walk(u, u->kit_now, false);
   memcpy(was, u->kit_now, MX_KIT_SIZE);
   const int at = u->kit_at;
   if (n < 0) { if (!x->kit_undo_full) return; memcpy(u->kit_now, x->kit_undo, MX_KIT_SIZE); u->kit_at = x->kit_undo_at; }
   else {
      if (u->kit_has[n]) memcpy(u->kit_now, u->kit[n], MX_KIT_SIZE); else su_kit_new(u->kit_now, u->new_level);
      u->kit_at = (uint8_t)n;
   }
   memcpy(x->kit_undo, was, MX_KIT_SIZE);
   x->kit_undo_at = (uint8_t)at;
   x->kit_undo_full = true;
   su_kit_walk(u, u->kit_now, true);
   atomic_store(&u->joy_fresh, true);
   atomic_store(&u->changed, true);   /* the host reads the parameters' names and values again */
   atomic_store_explicit(&u->pat_kit[mx_pattern_now(x)], u->kit_at, memory_order_relaxed);
   if (u->host->request_callback) u->host->request_callback(u->host);
   su_state_changed(u, "Load Kit");
}
/* The kit being played is saved in place n under a name (none: the one it has); what was there becomes the UNDO KIT. */
static void kit_save(Extra *x, int n, const char *name) {
   Super *u = mx_su(x);
   if (u->kit_has[n]) { memcpy(x->kit_undo, u->kit[n], MX_KIT_SIZE); x->kit_undo_at = (uint8_t)n; x->kit_undo_full = true; }
   if (name) {
      memset(u->kit_now + XK_NAME, 0, 11);
      memcpy(u->kit_now + XK_NAME, name, strlen(name) > 10 ? 10 : strlen(name));
   }
   su_kit_save(u, n);
   atomic_store_explicit(&u->pat_kit[mx_pattern_now(x)], (uint8_t)n, memory_order_relaxed);
   su_state_changed(u, "Save Kit");
}

/* ---- KIT: six pictures ------------------------------------------------------------------------------------------- */

static void kit_icon(uint8_t *l, int cx, int y, int which, bool picked) {
   static const uint8_t as[6] = {XJ_LOAD, XJ_SAVE, XJ_MULTI, XJ_EDIT, XJ_ASSIGN, XJ_TRIG};
   xg_begin(l, XG_ICON, cx - 8, y, 16, 14, as[which] | picked << 8);   /* the editor draws its own */
   switch (which) {
   case 0: case 1:   /* LOAD, SAVE: an arrow into or out of a tray */
      xf_vline(l, cx - 6, y + 9, 5, 1); xf_vline(l, cx + 6, y + 9, 5, 1); xf_hline(l, cx - 6, y + 13, 13, 1);
      xf_fill(l, cx - 1, y + (which ? 3 : 0), 3, 8, 1);
      for (int i = 0; i < 4; ++i) { if (which) xf_hline(l, cx - i, y + i, 2 * i + 1, 1); else xf_hline(l, cx - 3 + i, y + 7 + i, 7 - 2 * i, 1); }
      break;
   case 2: for (int i = 0; i < 3; ++i) { xf_fill(l, cx - 7 + 3 * i, y + 6 - 3 * i, 10, 8, 0); xf_frame(l, cx - 7 + 3 * i, y + 6 - 3 * i, 10, 8, 1); } break;   /* MULTI: a stack */
   case 3: xf_frame(l, cx - 7, y + 1, 14, 12, 1); xf_vline(l, cx - 3, y + 1, 12, 1); for (int i = 0; i < 3; ++i) xf_hline(l, cx - 7, y + 4 + 3 * i, 14, 1); break;   /* EDIT: a table */
   case 4: xd_ring(l, cx - 2, y + 7); xf_fill(l, cx - 3, y + 3, 2, 4, 1); for (int i = 0; i < 3; ++i) { xf_hline(l, cx + 5, y + 2 + i, 3 - i, 1); xf_hline(l, cx + 5, y + 12 - i, 3 - i, 1); } break;   /* ASSIGN: a knob */
   default: xf_hline(l, cx - 7, y + 11, 4, 1); xf_vline(l, cx - 3, y + 3, 9, 1); xf_hline(l, cx - 3, y + 3, 6, 1); xf_vline(l, cx + 3, y + 3, 9, 1); xf_hline(l, cx + 3, y + 11, 5, 1); break;   /* TRIG: a pulse */
   }
   xg_end();
}
static void kit_draw(Extra *x, uint8_t *l) {
   static const char *const name[6] = {"LOAD", "SAVE", "MULTI", "EDIT", "ASSIGN", "TRIG"};
   static const uint8_t at[6] = {26, 55, 82, 27, 51, 85}, icon[3] = {35, 63, 93};
   char kit[12], bar[32];
   kit_name(mx_su(x)->kit_now, kit);
   snprintf(bar, sizeof bar, "KIT\t%02d %s", mx_su(x)->kit_at + 1, kit);
   xg_text(xd_titled(l, 19, 5, 89, 58, "KIT"), bar);   /* the editor's bar: which kit this is about */
   for (int i = 0; i < 6; ++i) {
      const int y = i < 3 ? 14 : 38;
      xg_text(xg_begin(l, XG_TILE, 22 + 28 * (i % 3), y, 27, 23, i | (i == x->kit_at ? XGT_PICKED : 0)), name[i]);   /* i: XJ_LOAD to XJ_TRIG */
      kit_icon(l, icon[i % 3], y, i, i == x->kit_at);
      if (i == x->kit_at) xf_fill(l, at[i] - 2, y + 15, xd_label_w(name[i]) + 4, 7, 1);
      xd_label(l, at[i], y + 16, name[i], i != x->kit_at);
      xg_end();
   }
}
static bool kit_button(Extra *x, int b, bool down) {
   static const int into[6] = {W_KIT_LOAD, W_KIT_SAVE, W_MULTI, W_EDIT, W_ASSIGN, W_TRIG};
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO && b != XB_KIT) return false;
   if (!down) return true;
   if (b == XB_NO || (b == XB_KIT && !x->down[XB_FUNCTION])) mx_win_close(x);
   else if (b == XB_KIT) return false;
   else if (b == XB_YES) {
      if (into[x->kit_at] == W_KIT_LOAD || into[x->kit_at] == W_KIT_SAVE) { x->list_at = mx_su(x)->kit_at + (into[x->kit_at] == W_KIT_LOAD); x->list_top = x->list_at > 4 ? x->list_at - 4 : 0; }
      if (into[x->kit_at] == W_MULTI) multi_open(x);
      else if (into[x->kit_at] == W_EDIT) edit_open(x);
      else x->col = x->row[0] = x->row[1] = 0;
      mx_win_open(x, into[x->kit_at]);
   }
   else if (b == XB_LEFT) { if (x->kit_at % 3) --x->kit_at; }   /* no further than the row's ends */
   else if (b == XB_RIGHT) { if (x->kit_at % 3 < 2) ++x->kit_at; }
   else if (b == XB_UP) { if (x->kit_at >= 3) x->kit_at -= 3; }
   else if (x->kit_at < 3) x->kit_at += 3;
   return true;
}

/* ---- KIT LOAD and KIT SAVE: the memory's list. LOAD's begins with the UNDO KIT ----------------------------------- */

static void kits_draw(Extra *x, uint8_t *l) {
   const Super *u = mx_su(x);
   const bool load = mx_top(x) == W_KIT_LOAD;
   xd_titled(l, 26, 6, 76, 53, load ? "KIT LOAD" : "KIT SAVE");
   for (int row = 0; row < 5; ++row) {
      const int i = x->list_top + row, k = i - load;   /* k: the kit, -1 the UNDO KIT */
      char text[32], name[12];
      int flags = 0;
      if (k >= SU_KITS) break;
      if (k < 0) snprintf(text, sizeof text, "00 -     UNDO KIT");
      else {
         bool used = false;   /* a kit no pattern asks for has a star */
         for (int p = 0; p < UI_PATTERNS && !used; ++p) used = atomic_load_explicit(&u->pat_kit[p], memory_order_relaxed) == k;
         if (u->kit_has[k]) kit_name(u->kit[k], name); else strcpy(name, "--");
         snprintf(text, sizeof text, "%02d - %s", k + 1, name);
         if (u->kit_has[k] && !used && k != u->kit_at) {
            flags |= XR_STAR;
            ++xg_quiet;
            xf_pixel(l, 97, 20 + 7 * row, 1); xf_pixel(l, 96, 21 + 7 * row, 1); xf_pixel(l, 98, 21 + 7 * row, 1); xf_pixel(l, 97, 22 + 7 * row, 1);
            --xg_quiet;
         }
         if (!u->kit_has[k]) flags |= XR_EMPTY;
      }
      XGOp *o = xd_row(l, 28, 19 + 7 * row, 73, text, flags | (k == u->kit_at ? XR_USED : 0) | (i == x->list_at ? XR_CURSOR : 0));
      if (o) o->w -= 3;   /* the editor's bar beside it */
   }
   xd_scroll(l, 100, 18, 35, SU_KITS + load, x->list_top, 5);
}
static void kits_move(Extra *x, int by, int n) {   /* the cursor moves in the window and the list under it at the window's ends */
   x->list_at = (int)clamp(x->list_at + by, 0, n - 1);
   if (x->list_at < x->list_top) x->list_top = x->list_at;
   if (x->list_at > x->list_top + 4) x->list_top = x->list_at - 4;
}
static bool kits_button(Extra *x, int b, bool down) {
   const bool load = mx_top(x) == W_KIT_LOAD;
   if (b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_UP || b == XB_DOWN) kits_move(x, b == XB_DOWN ? 1 : -1, SU_KITS + load);
   else if (load) { kit_load(x, x->list_at - 1); mx_win_shut(x); }
   else {
      kit_name(mx_su(x)->kit_now, x->name);
      for (int i = (int)strlen(x->name); i < 10; ++i) x->name[i] = ' ';
      x->name[10] = 0;
      x->name_at = 0;
      mx_win_open(x, W_KIT_NAME);
   }
   return true;
}
static bool kits_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   kits_move(x, clicks, SU_KITS + (mx_top(x) == W_KIT_LOAD));
   return true;
}

/* ---- naming (0x219e9a): LEVEL or UP and DOWN turn the letter under the cursor, LEFT and RIGHT move it; with
 * FUNCTION held every character is shown and the arrows pick one ----------------------------------------------------- */

/* The unit's characters (0x25100b), in its grid of ten a row; the three after Z are its own letters (xf_glyph). */
static const char name_set[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\] 0123456789+-=&/().!?";
static int name_index(char c) { const char *p = strchr(name_set, c); return p && c ? (int)(p - name_set) : 29; }
static void song_save(Extra *x, int n, const char *name);   /* in mono_extra_song.h */
static int name_len(const Extra *x) { return mx_top(x) == W_SONG_NAME ? 15 : 10; }   /* a kit's name is ten letters, a song's fifteen */
static void name_draw(Extra *x, uint8_t *l) {
   static const int help[3] = {XI_LEVEL, XI_ARROWS, XI_FUNCTION};
   char text[24];
   xd_titled(l, 4, 10, 121, 45, mx_top(x) == W_SONG_NAME ? "SONG NAME" : "KIT NAME");
   if (x->down[XB_FUNCTION]) {   /* every character, ten a line */
      xd_window(l, 26, 16, 81, 46);
      for (int i = 0; i < 50; ++i) {
         const char one[2] = {name_set[i], 0};
         const int cx = 33 + 7 * (i % 10), cy = 20 + 8 * (i / 10);
         if (i == x->grid_at) xf_fill(l, cx - 2, cy - 1, 7, 7, 1);
         xd_tiny(l, cx, cy, one, i != x->grid_at);
      }
      return;
   }
   const int n = snprintf(text, sizeof text, "%d-", x->list_at + 1);
   char whole[40];
   snprintf(whole, sizeof whole, "%s%s", text, x->name);
   xg_text(xg_begin(l, XG_NAME, (XLCD_W - 6 * (n + name_len(x))) / 2 + 1, 31, n, 0, x->name_at), whole);   /* the editor has it in the middle */
   xf_text(l, 8, 31, text, XF_FONT_BOLD, 1);
   xf_text(l, 8 + 6 * n, 31, x->name, XF_FONT_BOLD, 1);
   xf_frame(l, 8 + 6 * (n + x->name_at) - 2, 29, 9, 11, 1);
   xg_end();
   xd_helps(l, XLCD_W, 45, help, 3);
}
static void name_turn_by(Extra *x, int by) {   /* the next or the last character that is one */
   int i = name_index(x->name[x->name_at]);
   i = ((i + by) % 50 + 50) % 50;
   x->name[x->name_at] = name_set[i];
}
/* FUNCTION went down or up while naming: the grid opens on the letter under the cursor; let go, its letter is written and the cursor moves on. */
static void name_function(Extra *x, bool down) {
   if (down) { x->grid_at = name_index(x->name[x->name_at]); return; }
   x->name[x->name_at] = name_set[x->grid_at];
   if (x->name_at < name_len(x) - 1) ++x->name_at;
}
static bool name_button(Extra *x, int b, bool down) {
   if (b == XB_FUNCTION) { name_function(x, down); return true; }
   if (b != XB_LEFT && b != XB_RIGHT && b != XB_UP && b != XB_DOWN && b != XB_YES && b != XB_NO) return false;
   if (!down) return true;
   if (b == XB_NO) mx_win_close(x);
   else if (b == XB_YES) {
      char name[17];
      const bool song = mx_top(x) == W_SONG_NAME;
      memcpy(name, x->name, sizeof name);
      name[name_len(x)] = 0;
      for (int i = name_len(x) - 1; i >= 0 && name[i] == ' '; --i) name[i] = 0;
      if (song) song_save(x, x->list_at, name); else kit_save(x, x->list_at, name);
      mx_win_shut(x);
   }
   else if (x->down[XB_FUNCTION]) {   /* round the row, round the column */
      const int r = x->grid_at / 10, c = x->grid_at % 10;
      x->grid_at = b == XB_LEFT ? 10 * r + (c + 9) % 10 : b == XB_RIGHT ? 10 * r + (c + 1) % 10 : b == XB_UP ? 10 * ((r + 4) % 5) + c : 10 * ((r + 1) % 5) + c;
   }
   else if (b == XB_LEFT || b == XB_RIGHT) x->name_at = (int)clamp(x->name_at + (b == XB_RIGHT ? 1 : -1), 0, name_len(x) - 1);
   else name_turn_by(x, b == XB_UP ? 1 : -1);
   return true;
}
static bool name_turn(Extra *x, int knob, int clicks) {
   if (knob != XN_LEVEL) return false;
   name_turn_by(x, clicks);
   return true;
}
