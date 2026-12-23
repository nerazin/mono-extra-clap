/* mono_extra_lcd.h - Mono Extra: what the LCD's screens are drawn with. Part of mono_extra_unit.h.
 * The layout is the unit's (measured on its screens); the font and pictures are the plug-in's own (mono_extra_font.h).
 * SPDX-License-Identifier: GPL-3.0-only */

enum { XD_ARROW = 0x7f };   /* in a tiny text: the small arrow between a machine's family and its name */

static int xd_tiny_w(const char *s) { return (int)strlen(s) * 4 - 1; }
/* Tiny text, 3x5 in a 4 pixel cell; XD_ARROW is a triangle. */
static int xd_tiny(uint8_t *l, int x, int y, const char *s, int ink) {
   XGOp *o = xg_add(l, XG_TEXT, x, y, 4, 6, ink);
   if (o) { o->font = XF_FONT_TINY; xg_text(o, s); }
   ++xg_quiet;
   for (; *s; ++s, x += 4) {
      if ((unsigned char)*s == XD_ARROW) { for (int i = 0; i < 5; ++i) xf_hline(l, x, y + i, i < 3 ? i + 1 : 5 - i, ink); continue; }
      const char one[2] = {*s, 0};
      xf_text(l, x, y, one, XF_FONT_TINY, ink);
   }
   --xg_quiet;
   return x;
}
/* Tiny letters a pixel further apart: the unit's menu labels are of a font four wide. */
static int xd_label_w(const char *s) { return (int)strlen(s) * 5 - 2; }
static void xd_label(uint8_t *l, int x, int y, const char *s, int ink) {
   XGOp *o = xg_add(l, XG_TEXT, x, y, 5, 6, ink);
   if (o) { o->font = XG_FONT_LABEL; xg_text(o, s); }
   ++xg_quiet;
   for (; *s; ++s, x += 5) { const char one[2] = {*s, 0}; xf_text(l, x, y, one, XF_FONT_TINY, ink); }
   --xg_quiet;
}
static void xd_tiny_mid(uint8_t *l, int mid2, int y, const char *s, int ink) { xd_tiny(l, (mid2 - xd_tiny_w(s) + 1) / 2, y, s, ink); xg_centred(l); }   /* mid2: twice the middle's x */
static void xd_mid(uint8_t *l, int mid2, int y, const char *s, int font, int ink) { xf_text(l, (mid2 - xf_width(s, font) + 2) / 2, y, s, font, ink); xg_centred(l); }
/* Tiny text a pixel wider, its middle column twice: the numbers of the main screen in SONG MODE. mid2: twice the middle's x. */
static void xd_fat_mid(uint8_t *l, int mid2, int y, const char *s) {
   uint8_t one[XLCD_W * XLCD_H];
   int x = (mid2 - ((int)strlen(s) * 5 - 1) + 1) / 2;
   XGOp *o = xg_add(l, XG_TEXT, x, y, 5, 6, 1);
   if (o) { o->font = XG_FONT_FAT; xg_text(o, s); }
   ++xg_quiet;
   for (; *s; ++s, x += 5) {
      const char c[2] = {*s, 0};
      memset(one, 0, 8 * XLCD_W);
      xf_text(one, 0, 0, c, XF_FONT_TINY, 1);
      for (int r = 0; r < 5; ++r) for (int i = 0; i < 4; ++i) if (one[r * XLCD_W + (i < 2 ? i : i - 1)]) xf_pixel(l, x + i, y + r, 1);
   }
   --xg_quiet;
}
static void xd_dots_h(uint8_t *l, int x0, int x1, int y) { xg_begin(l, XG_DOTS, x0, y, x1, y, 0); for (int x = x0 | 1; x <= x1; x += 2) xf_pixel(l, x, y, 1); xg_end(); }
static void xd_dots_v(uint8_t *l, int x, int y0, int y1) { xg_begin(l, XG_DOTS, x, y0, x, y1, 0); for (int y = (y0 + 1) & ~1; y <= y1; y += 2) xf_pixel(l, x, y, 1); xg_end(); }

/* A knob's dial as the unit draws one: a circle eleven pixels across with a dot where the value stands, from seven
 * o'clock at 0 by twelve at 64 to five at 127. */
static void xd_ring(uint8_t *l, int cx, int cy) {
   static const uint8_t half[6] = {1, 3, 4, 4, 5, 5};   /* how far the outline is from the middle column, by row from the top */
   xg_begin(l, XG_RING, cx, cy, 11, 11, 0);
   for (int r = 0; r < 11; ++r) {
      const int h = half[r < 6 ? r : 10 - r], up = r == 0 || r == 10 ? -1 : half[(r < 6 ? r : 10 - r) - 1], in = up < h ? up : h - 1;   /* a row as wide as the one before still has its own ends */
      for (int dx = in + 1; dx <= h; ++dx) { xf_pixel(l, cx - dx, cy - 5 + r, 1); xf_pixel(l, cx + dx, cy - 5 + r, 1); }
      if (r == 0 || r == 10) xf_pixel(l, cx, cy - 5 + r, 1);
   }
   xg_end();
}
static XGOp *xd_dial_as(uint8_t *l, int cx, int cy, double value, int number) {   /* number: the editor writes it in the dial, 1 as it is, 2 from -64 */
   const double a = (-150.0 + 300.0 * clamp(value, 0, 127) / 127.0) * 3.14159265358979 / 180.0;
   XGOp *o = xg_begin(l, XG_DIAL, cx, cy, 11, 11, (int)lround(clamp(value, 0, 127) * 100));
   if (o) o->font = (uint8_t)number;
   xd_ring(l, cx, cy);
   xf_pixel(l, cx - 5, cy + 5, 1); xf_pixel(l, cx + 5, cy + 5, 1);   /* where it ends either way */
   xf_fill(l, cx + (int)lround(sin(a) * 2.5 - 0.5), cy + (int)lround(-cos(a) * 2.5 - 0.5), 2, 2, 1);
   xg_end();
   return o;
}

static void xd_dial(uint8_t *l, int cx, int cy, double value) { xd_dial_as(l, cx, cy, value, 0); }

/* A window over the screen: a frame, a clear inside, and a shadow a pixel wide to the right and below. */
static void xd_window(uint8_t *l, int x, int y, int w, int h) {
   xg_begin(l, XG_WINDOW, x, y, w, h, 0);
   xf_fill(l, x + 1, y + 1, w, h, 1);
   xf_fill(l, x, y, w, h, 0);
   xf_frame(l, x, y, w, h, 1);
   xg_end();
}
/* The same with a title bar in ink, as the menus have. */
static void xd_menu(uint8_t *l, int x, int y, int w, int h, const char *title) {
   xg_text(xg_begin(l, XG_WINDOW, x, y, w, h, 1), title);
   xd_window(l, x, y, w, h);
   xf_fill(l, x, y, w, 9, 1);
   xd_tiny_mid(l, 2 * x + w, y + 2, title, 0);
   xg_end();
}

/* The small pictures at a window's foot that say which controls it uses. */
static int xd_help(uint8_t *l, int x, int y, int which) {
   int to;
   xg_begin(l, XG_HELP, x, y, 7, 5, which);
   switch (which) {
   case XI_LEVEL: xf_fill(l, x + 1, y, 3, 5, 1); xf_fill(l, x, y + 1, 5, 3, 1); xf_pixel(l, x + 3, y + 1, 0); to = x + 8; break;
   case XI_ARROWS: xf_fill(l, x + 2, y, 2, 2, 1); xf_fill(l, x, y + 3, 2, 2, 1); xf_fill(l, x + 2, y + 3, 2, 2, 1); xf_fill(l, x + 4, y + 3, 2, 2, 1); to = x + 9; break;
   case XI_FUNCTION: xf_fill(l, x, y, 5, 5, 1); xf_hline(l, x + 1, y + 1, 3, 0); xf_vline(l, x + 1, y + 1, 3, 0); xf_pixel(l, x + 2, y + 3, 0); to = x + 8; break;
   case XI_TRIGS: for (int i = 0; i < 3; ++i) xf_fill(l, x + 3 * i, y + 2, 2, 3, 1); to = x + 11; break;
   default: for (int i = 0; i < 4; ++i) { xf_pixel(l, x + 2 * i, y + 1, 1); xf_pixel(l, x + 2 * i, y + 3, 1); } to = x + 10; break;
   }
   xg_end();
   return to;
}
static void xd_helps(uint8_t *l, int mid2, int y, const int *which, int n) {
   static const uint8_t wide[5] = {8, 9, 8, 11, 10};
   int w = -3;
   for (int i = 0; i < n; ++i) w += wide[which[i]];
   int x = (mid2 - w) / 2;
   for (int i = 0; i < n; ++i) x = xd_help(l, x, y, which[i]);
}

/* The transport's sign, five pixels square: stop, play, pause, record. */
static void xd_sign(uint8_t *l, int x, int y, int which) {
   xg_begin(l, XG_SIGN, x, y, 5, 5, which);
   switch (which) {
   case XS_STOP: xf_fill(l, x, y, 5, 5, 1); break;
   case XS_PLAY: for (int i = 0; i < 5; ++i) xf_hline(l, x + 1, y + i, i < 3 ? i + 1 : 5 - i, 1); break;
   case XS_PAUSE: xf_fill(l, x, y, 2, 5, 1); xf_fill(l, x + 3, y, 2, 5, 1); break;
   default: xf_fill(l, x + 1, y, 3, 5, 1); xf_fill(l, x, y + 1, 5, 3, 1); break;
   }
   xg_end();
}

/* An LFO's wave as a small picture, 13 by 9: its shape over one cycle. */
static void xd_wave(uint8_t *l, int x, int y, int wave) {
   int last = -1;
   xg_begin(l, XG_WAVE, x, y, 13, 9, wave);
   for (int i = 0; i < 13; ++i) {
      const double ph = i / 12.0;
      double v;   /* 0 the bottom, 1 the top */
      switch (wave >> 1) {
      case 0: v = ph < 0.5 ? 2 * ph : 2 - 2 * ph; break;                 /* TRI */
      case 1: v = 1 - ph; break;                                        /* SAW */
      case 2: v = ph < 0.5 ? 1 : 0; break;                              /* SQR */
      case 3: v = exp(-4 * ph); break;                                  /* EXP */
      case 4: v = ph < 0.5 ? 2 * ph : 1; break;                         /* RMP */
      default: v = ((i * 37 + 11) % 9) / 8.0; break;                    /* RND */
      }
      if (wave & 1 && wave < 10) v = 1 - v;
      const int py = y + 8 - (int)lround(v * 8);
      if (last >= 0 && py != last) xf_vline(l, x + i, py < last ? py : last, abs(py - last) + 1, 1);
      xf_pixel(l, x + i, py, 1);
      last = py;
   }
   xg_end();
}
/* A list's picture: a sheet with lines; marked: one line picked out. */
static void xd_sheet(uint8_t *l, int x, int y, int marked) {
   xg_begin(l, XG_SHEET, x, y, 11, 11, marked);
   xf_frame(l, x, y, 11, 11, 1);
   for (int i = 0; i < 3; ++i) xf_hline(l, x + 4, y + 3 + 2 * i, 5, 1);
   xf_fill(l, x + 2, y + 2, 1, 1, 1);
   if (marked) xf_fill(l, x + 1, y + 4, 2, 3, 1);
   xg_end();
}
/* A list knob as the unit pictures it (seen on the emulated unit, lab/extra/mult_unit): a disc with a slot across it and a
 * dot at one end, turned to one of seven places 45 degrees apart, clockwise from south-west. Which places a list's
 * entries take goes by its length: two point at a 0 and a 1 written beside the disc (north-west, north-east), three are
 * south-west, north and south-east under a tick, four the first four of five's, seven all of them. */
static int xd_switch_at(int k, int n) {
   static const uint8_t p2[2] = {2, 4}, p3[3] = {0, 3, 6}, p4[4] = {0, 1, 3, 5}, p5[5] = {0, 1, 3, 5, 6};
   k = k < 0 ? 0 : k >= n ? n - 1 : k;
   switch (n) {
   case 2: return p2[k];
   case 3: return p3[k];
   case 4: return p4[k];
   case 5: return p5[k];
   default: return n > 1 ? (k * 6 + (n - 1) / 2) / (n - 1) : 0;   /* seven: each its own; others were not seen */
   }
}
static void xd_switch(uint8_t *l, int cx, int cy, int k, int n) {
   static const int8_t dot[7][2] = {{-2, 2}, {-3, 0}, {-2, -2}, {0, -3}, {2, -2}, {3, 0}, {2, 2}};
   const int p = xd_switch_at(k, n);
   xg_begin(l, XG_BALL, cx, cy, 11, 11, p | (n == 2 ? XG_BALL_01 : 0) | (n == 3 ? XG_BALL_TICK : 0));
   xd_ring(l, cx, cy);
   if (p == 1 || p == 5) { xf_hline(l, cx - 4, cy - 2, 9, 1); xf_hline(l, cx - 4, cy + 2, 9, 1); }   /* the slot: two lines the way it points */
   else if (p == 3) { xf_vline(l, cx - 2, cy - 3, 7, 1); xf_vline(l, cx + 2, cy - 3, 7, 1); }
   else {
      const int s = p == 0 || p == 4 ? -1 : 1;   /* "/" or "\" */
      for (int i = 0; i < 5; ++i) { xf_pixel(l, cx - s * (1 - i), cy - 3 + i, 1); xf_pixel(l, cx - s * (3 - i), cy - 1 + i, 1); }
   }
   xf_pixel(l, cx + dot[p][0], cy + dot[p][1], 1);
   if (n == 2) {   /* the 0 and the 1 */
      xf_pixel(l, cx - 7, cy - 7, 1); xf_pixel(l, cx - 8, cy - 6, 1); xf_pixel(l, cx - 6, cy - 6, 1);
      xf_pixel(l, cx - 8, cy - 5, 1); xf_pixel(l, cx - 6, cy - 5, 1); xf_pixel(l, cx - 7, cy - 4, 1);
      xf_vline(l, cx + 7, cy - 7, 4, 1);
      xf_pixel(l, cx - 6, cy + 5, 1); xf_pixel(l, cx + 6, cy + 5, 1);
   }
   if (n == 3) { xf_pixel(l, cx, cy - 7, 1); xf_pixel(l, cx - 5, cy + 5, 1); xf_pixel(l, cx + 5, cy + 5, 1); }
   xg_end();
}

/* A menu's window: a bar in ink with its title, a tab over the bar, the body under it. y: the bar's top. */
static XGOp *xd_titled(uint8_t *l, int x, int y, int w, int h, const char *title) {
   const int tab = xd_tiny_w(title) + 12;
   XGOp *o = xg_begin(l, XG_WINDOW, x, y, w, h, 2);
   xg_text(o, title);
   xd_window(l, x, y, w, h);
   xf_fill(l, x, y, w, 7, 1);
   xf_fill(l, x + (w - tab) / 2, y - 2, tab, 2, 1);
   xd_tiny_mid(l, 2 * x + w, y, title, 0);
   xg_end();
   return o;   /* the editor's bar may say more: xg_text(o, "TITLE\tWHAT") */
}
/* A list's row: text, with the bar in ink where the cursor is on the entry in use, a hollow box where it is elsewhere, and
 * the entry in use the other way round. flags: XR_. */
static XGOp *xd_row(uint8_t *l, int x, int y, int w, const char *text, int flags) {
   const bool used = (flags & XR_USED) != 0, cursor = (flags & XR_CURSOR) != 0;
   XGOp *o = xg_begin(l, XG_ROW, x, y, w, 7, flags);
   xg_text(o, text);
   if (used && cursor) xf_fill(l, x, y - 1, w, 7, 1);
   xd_tiny(l, x + 2, y, text, !(used && cursor));
   if (cursor && !used) xf_frame(l, x, y - 1, w, 7, 1);
   if (used && !cursor) xf_invert(l, x, y - 1, w, 7);
   xg_end();
   return o;
}
/* Where a list of n entries is, shown of them from top on, for the editor: a bar at x from y, h high. */
static void xd_scroll(uint8_t *l, int x, int y, int h, int n, int top, int shown) { if (n > shown) xg_put(l, XG_SCROLL, x, y, n, h, top | shown << 8, NULL); }
/* A setting for the editor, whose LCD pixels the caller draws: its name at x, y and its value at vx, vy. flags: XGF_. */
static void xd_field(uint8_t *l, int x, int y, int vx, int vy, const char *name, const char *value, int flags) {
   char text[64];
   snprintf(text, sizeof text, "%s\t%s", name, value);
   xg_put(l, XG_FIELD, x, y, vx, vy, flags, text);
}

