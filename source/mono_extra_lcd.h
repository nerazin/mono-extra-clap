/* mono_extra_lcd.h - Mono Extra: what the LCD's screens are drawn with. Part of mono_extra_unit.h.
 * The layout is the unit's (measured on its screens); the font and pictures are the plug-in's own (mono_extra_font.h).
 * SPDX-License-Identifier: GPL-3.0-only */

enum { XD_ARROW = 0x7f };   /* in a tiny text: the small arrow between a machine's family and its name */

static int xd_tiny_w(const char *s) { return (int)strlen(s) * 4 - 1; }
/* Tiny text, 3x5 in a 4 pixel cell; XD_ARROW is a triangle. */
static int xd_tiny(uint8_t *l, int x, int y, const char *s, int ink) {
   for (; *s; ++s, x += 4) {
      if ((unsigned char)*s == XD_ARROW) { for (int i = 0; i < 5; ++i) xf_hline(l, x, y + i, i < 3 ? i + 1 : 5 - i, ink); continue; }
      const char one[2] = {*s, 0};
      xf_text(l, x, y, one, XF_FONT_TINY, ink);
   }
   return x;
}
/* Tiny letters a pixel further apart: the unit's menu labels are of a font four wide. */
static int xd_label_w(const char *s) { return (int)strlen(s) * 5 - 2; }
static void xd_label(uint8_t *l, int x, int y, const char *s, int ink) {
   for (; *s; ++s, x += 5) { const char one[2] = {*s, 0}; xf_text(l, x, y, one, XF_FONT_TINY, ink); }
}
static void xd_tiny_mid(uint8_t *l, int mid2, int y, const char *s, int ink) { xd_tiny(l, (mid2 - xd_tiny_w(s) + 1) / 2, y, s, ink); }   /* mid2: twice the middle's x */
static void xd_mid(uint8_t *l, int mid2, int y, const char *s, int font, int ink) { xf_text(l, (mid2 - xf_width(s, font) + 2) / 2, y, s, font, ink); }
/* Tiny text a pixel wider, its middle column twice: the numbers of the main screen in SONG MODE. mid2: twice the middle's x. */
static void xd_fat_mid(uint8_t *l, int mid2, int y, const char *s) {
   uint8_t one[XLCD_W * XLCD_H];
   int x = (mid2 - ((int)strlen(s) * 5 - 1) + 1) / 2;
   for (; *s; ++s, x += 5) {
      const char c[2] = {*s, 0};
      memset(one, 0, 8 * XLCD_W);
      xf_text(one, 0, 0, c, XF_FONT_TINY, 1);
      for (int r = 0; r < 5; ++r) for (int i = 0; i < 4; ++i) if (one[r * XLCD_W + (i < 2 ? i : i - 1)]) xf_pixel(l, x + i, y + r, 1);
   }
}
static void xd_dots_h(uint8_t *l, int x0, int x1, int y) { for (int x = x0 | 1; x <= x1; x += 2) xf_pixel(l, x, y, 1); }
static void xd_dots_v(uint8_t *l, int x, int y0, int y1) { for (int y = (y0 + 1) & ~1; y <= y1; y += 2) xf_pixel(l, x, y, 1); }

/* A knob's dial as the unit draws one: a circle eleven pixels across with a dot where the value stands, from seven
 * o'clock at 0 by twelve at 64 to five at 127. */
static void xd_ring(uint8_t *l, int cx, int cy) {
   static const uint8_t half[6] = {1, 3, 4, 4, 5, 5};   /* how far the outline is from the middle column, by row from the top */
   for (int r = 0; r < 11; ++r) {
      const int h = half[r < 6 ? r : 10 - r], in = r == 0 || r == 10 ? -1 : half[(r < 6 ? r : 10 - r) - 1];
      for (int dx = in + 1; dx <= h; ++dx) { xf_pixel(l, cx - dx, cy - 5 + r, 1); xf_pixel(l, cx + dx, cy - 5 + r, 1); }
      if (r == 0 || r == 10) xf_pixel(l, cx, cy - 5 + r, 1);
   }
}
static void xd_dial(uint8_t *l, int cx, int cy, double value) {
   const double a = (-150.0 + 300.0 * clamp(value, 0, 127) / 127.0) * 3.14159265358979 / 180.0;
   xd_ring(l, cx, cy);
   xf_fill(l, cx + (int)lround(sin(a) * 2.5 - 0.5), cy + (int)lround(-cos(a) * 2.5 - 0.5), 2, 2, 1);
}

/* A window over the screen: a frame, a clear inside, and a shadow a pixel wide to the right and below. */
static void xd_window(uint8_t *l, int x, int y, int w, int h) {
   xf_fill(l, x + 1, y + 1, w, h, 1);
   xf_fill(l, x, y, w, h, 0);
   xf_frame(l, x, y, w, h, 1);
}
/* The same with a title bar in ink, as the menus have. */
static void xd_menu(uint8_t *l, int x, int y, int w, int h, const char *title) {
   xd_window(l, x, y, w, h);
   xf_fill(l, x, y, w, 9, 1);
   xd_tiny_mid(l, 2 * x + w, y + 2, title, 0);
}

/* The small pictures at a window's foot that say which controls it uses. */
enum { XI_LEVEL, XI_ARROWS, XI_FUNCTION, XI_TRIGS, XI_KNOBS };
static int xd_help(uint8_t *l, int x, int y, int which) {
   switch (which) {
   case XI_LEVEL: xf_fill(l, x + 1, y, 3, 5, 1); xf_fill(l, x, y + 1, 5, 3, 1); xf_pixel(l, x + 3, y + 1, 0); return x + 8;
   case XI_ARROWS: xf_fill(l, x + 2, y, 2, 2, 1); xf_fill(l, x, y + 3, 2, 2, 1); xf_fill(l, x + 2, y + 3, 2, 2, 1); xf_fill(l, x + 4, y + 3, 2, 2, 1); return x + 9;
   case XI_FUNCTION: xf_fill(l, x, y, 5, 5, 1); xf_hline(l, x + 1, y + 1, 3, 0); xf_vline(l, x + 1, y + 1, 3, 0); xf_pixel(l, x + 2, y + 3, 0); return x + 8;
   case XI_TRIGS: for (int i = 0; i < 3; ++i) xf_fill(l, x + 3 * i, y + 2, 2, 3, 1); return x + 11;
   default: for (int i = 0; i < 4; ++i) { xf_pixel(l, x + 2 * i, y + 1, 1); xf_pixel(l, x + 2 * i, y + 3, 1); } return x + 10;
   }
}
static void xd_helps(uint8_t *l, int mid2, int y, const int *which, int n) {
   static const uint8_t wide[5] = {8, 9, 8, 11, 10};
   int w = -3;
   for (int i = 0; i < n; ++i) w += wide[which[i]];
   int x = (mid2 - w) / 2;
   for (int i = 0; i < n; ++i) x = xd_help(l, x, y, which[i]);
}

/* The transport's sign, five pixels square: stop, play, pause, record. */
enum { XS_STOP, XS_PLAY, XS_PAUSE, XS_REC };
static void xd_sign(uint8_t *l, int x, int y, int which) {
   switch (which) {
   case XS_STOP: xf_fill(l, x, y, 5, 5, 1); break;
   case XS_PLAY: for (int i = 0; i < 5; ++i) xf_hline(l, x + 1, y + i, i < 3 ? i + 1 : 5 - i, 1); break;
   case XS_PAUSE: xf_fill(l, x, y, 2, 5, 1); xf_fill(l, x + 3, y, 2, 5, 1); break;
   default: xf_fill(l, x + 1, y, 3, 5, 1); xf_fill(l, x, y + 1, 5, 3, 1); break;
   }
}

/* An LFO's wave as a small picture, 13 by 9: its shape over one cycle. */
static void xd_wave(uint8_t *l, int x, int y, int wave) {
   int last = -1;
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
}
/* A list's picture: a sheet with lines; marked: one line picked out. */
static void xd_sheet(uint8_t *l, int x, int y, int marked) {
   xf_frame(l, x, y, 11, 11, 1);
   for (int i = 0; i < 3; ++i) xf_hline(l, x + 4, y + 3 + 2 * i, 5, 1);
   xf_fill(l, x + 2, y + 2, 1, 1, 1);
   if (marked) xf_fill(l, x + 1, y + 4, 2, 3, 1);
}
/* A circle with a pattern inside, for TRIG's modes and MULT. */
static void xd_ball(uint8_t *l, int cx, int cy, int pattern) {
   xd_ring(l, cx, cy);
   for (int dy = -3; dy <= 3; ++dy)
      for (int dx = -3; dx <= 3; ++dx) {
         if (dx * dx + dy * dy > 11) continue;
         const int on = pattern == 0 ? ((dx + dy) & 3) == 0 : pattern == 1 ? dx == 0 : pattern == 2 ? dy == 0 : pattern == 3 ? (dy & 1) == 0 : dx <= 0 && (dy & 1) == 0;
         if (on) xf_pixel(l, cx + dx, cy + dy, 1);
      }
}

/* A menu's window: a bar in ink with its title, a tab over the bar, the body under it. y: the bar's top. */
static void xd_titled(uint8_t *l, int x, int y, int w, int h, const char *title) {
   const int tab = xd_tiny_w(title) + 12;
   xd_window(l, x, y, w, h);
   xf_fill(l, x, y, w, 7, 1);
   xf_fill(l, x + (w - tab) / 2, y - 2, tab, 2, 1);
   xd_tiny_mid(l, 2 * x + w, y, title, 0);
}
/* A list's row: text, with the bar in ink where the cursor is on the entry in use, a hollow box where it is elsewhere. */
static void xd_row(uint8_t *l, int x, int y, int w, const char *text, bool current, bool cursor) {
   if (current) xf_fill(l, x, y - 1, w, 7, 1);
   xd_tiny(l, x + 2, y, text, !current);
   if (cursor && !current) xf_frame(l, x, y - 1, w, 7, 1);
}

