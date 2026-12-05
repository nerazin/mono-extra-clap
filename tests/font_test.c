/* font_test: the LCD fonts and pictures of source/mono_extra_font.h. `font_test strings.txt` checks; `font_test --sheet` prints every glyph. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../source/mono_extra_font.h"

static int checks, failed;
#define CHECK(c, ...) do { checks++; if (!(c)) { failed++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int lit(const uint8_t *rows, int n, int bits)
{
   int i, k, c = 0;
   for (i = 0; i < n; i++) for (k = 0; k < bits; k++) c += (rows[i] >> k) & 1;
   return c;
}
static int lit16(const uint16_t *rows, int n)
{
   int i, k, c = 0;
   for (i = 0; i < n; i++) for (k = 0; k < 16; k++) c += (rows[i] >> k) & 1;
   return c;
}

static void dump(const uint8_t *lcd, int w, int h)
{
   int x, y;
   for (y = 0; y < h; y++) { for (x = 0; x < w; x++) putchar(lcd[y * XLCD_W + x] ? '#' : '.'); putchar('\n'); }
   putchar('\n');
}

static void sheet(void)
{
   static uint8_t lcd[XLCD_W * XLCD_H];
   char s[64];
   int c, n, row, i;
   memset(lcd, 0, sizeof lcd);
   printf("SMALL 0x20..0x7e\n");
   for (c = 0x20, row = 0; c < 0x7f; row++) {
      n = 0;
      for (; n < 20 && c < 0x7f; n++, c++) s[n] = (char)c;
      s[n] = 0; memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, s, XF_FONT_SMALL, 1); dump(lcd, 6 * n, 7);
   }
   printf("SMALL symbols\n"); memset(lcd, 0, sizeof lcd);
   for (c = XF_UP; c < XF_SYM_END; c++) { s[0] = (char)c; s[1] = 0; xf_text(lcd, (c - XF_UP) * 6, 0, s, XF_FONT_SMALL, 1); }
   dump(lcd, 6 * (XF_SYM_END - XF_UP), 7);
   printf("TINY 0x20..0x7e (lowercase = capitals)\n");
   for (c = 0x20; c < 0x7f;) {
      n = 0;
      for (; n < 30 && c < 0x7f; n++, c++) s[n] = (char)c;
      s[n] = 0; memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, s, XF_FONT_TINY, 1); dump(lcd, 4 * n, 5);
   }
   printf("BIG\n");
   for (i = 0; i < 2; i++) {
      memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, i ? "KLMNOPQRSTU" : "0123456789A", XF_FONT_BIG, 1); dump(lcd, 128, 14);
      memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, i ? "VWXYZ .:-+/" : "BCDEFGHIJ", XF_FONT_BIG, 1); dump(lcd, 128, 14);
   }
   printf("WIDE\n");
   for (c = 0x20; c < 0x60;) { n = 0; for (; n < 21 && c < 0x60; n++, c++) s[n] = (char)c; s[n] = 0; memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, s, XF_FONT_WIDE, 1); dump(lcd, 6 * n, 5); }
   printf("BOLD\n");
   for (c = 0; c < XF_BOLD_N;) { n = 0; for (; n < 21 && c < XF_BOLD_N; n++, c++) s[n] = XF_BOLD_SET[c]; s[n] = 0; memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, s, XF_FONT_BOLD, 1); dump(lcd, 6 * n, 7); }
   printf("HUGE\n");
   for (c = 0; c < XF_HUGE_N;) { n = 0; for (; n < 12 && c < XF_HUGE_N; n++, c++) s[n] = XF_HUGE_SET[c]; s[n] = 0; memset(lcd, 0, sizeof lcd);
      xf_text(lcd, 0, 0, s, XF_FONT_HUGE, 1); dump(lcd, 10 * n, 9); }
   printf("ICONS\n");
   for (row = 0; row < 3; row++) {
      memset(lcd, 0, sizeof lcd);
      for (i = 0; i < 6 && row * 6 + i < XF_ICONS; i++) xf_icon(lcd, i * 20, 0, row * 6 + i, 1);
      dump(lcd, 120, 12);
   }
   printf("DIALS r=4..8 at 0, 32, 64, 96, 127; BARS\n"); memset(lcd, 0, sizeof lcd);
   { static const int v[5] = { 0, 32, 64, 96, 127 };
     for (i = 0; i < 5; i++) { xf_dial(lcd, 10 + i * 24, 9, 8, v[i], 1); xf_dial(lcd, 10 + i * 24, 28, 5, v[i], 1); xf_dial(lcd, 10 + i * 24, 40, 4, v[i], 1); }
     xf_bar(lcd, 0, 48, 40, 7, 64, 0); xf_bar(lcd, 50, 48, 40, 7, 127, 0); xf_bar(lcd, 0, 57, 40, 7, 100, 1); xf_bar(lcd, 50, 57, 40, 7, 20, 1);
   }
   dump(lcd, 128, 64);
}

#define GUARD 4096
static uint8_t pool[GUARD + XLCD_W * XLCD_H + GUARD];

static int guards_ok(void)
{
   int i;
   for (i = 0; i < GUARD; i++) if (pool[i] != 0xa5 || pool[GUARD + XLCD_W * XLCD_H + i] != 0xa5) return 0;
   return 1;
}
static void pool_clear(void)
{
   memset(pool, 0xa5, sizeof pool); memset(pool + GUARD, 0, XLCD_W * XLCD_H);
}

static int bytes01(const uint8_t *l) { int i; for (i = 0; i < XLCD_W * XLCD_H; i++) if (l[i] > 1) return 0; return 1; }
static int count(const uint8_t *l) { int i, c = 0; for (i = 0; i < XLCD_W * XLCD_H; i++) c += l[i]; return c; }

int main(int argc, char **argv)
{
   static uint8_t a[XLCD_W * XLCD_H], b[XLCD_W * XLCD_H], c3[XLCD_W * XLCD_H];
   int i, j, c;
   if (argc > 1 && !strcmp(argv[1], "--sheet")) { sheet(); return 0; }

   /* glyph content */
   for (c = 0x21; c <= 0x7e; c++) {
      CHECK(lit(XF_SMALL[c - 0x20], 7, 5) >= 3, "SMALL 0x%02x has fewer than 3 pixels", c);
      CHECK(lit(XF_TINY[c - 0x20], 5, 3) >= 3, "TINY 0x%02x has fewer than 3 pixels", c);
   }
   for (c = XF_UP; c < XF_SYM_END; c++) CHECK(lit(XF_SMALL[c - 0x20], 7, 5) > 0, "symbol 0x%02x empty", c);
   for (i = 0; i < XF_BIG_N; i++) if (i != 36) CHECK(lit16(XF_BIG[i], 14) >= 3, "BIG %d has fewer than 3 pixels", i);
   for (i = 0; i < XF_ICONS; i++) CHECK(lit16(XF_ICON[i], 12) > 0, "icon %d empty", i);
   for (i = 0; i < 95; i++) for (j = 0; j < 5; j++) CHECK(XF_TINY[i][j] < 8, "TINY row out of 3 bits");
   for (i = 0; i < XF_SMALL_N; i++) for (j = 0; j < 7; j++) CHECK(XF_SMALL[i][j] < 32, "SMALL row out of 5 bits");
   for (i = 0; i < XF_BIG_N; i++) for (j = 0; j < 14; j++) CHECK(XF_BIG[i][j] < 1024, "BIG row out of 10 bits");

   /* distinct */
   for (i = 0x20; i < XF_SYM_END; i++) {
      if (i == 0x7f) continue;
      for (j = i + 1; j < XF_SYM_END; j++) {
         if (j == 0x7f) continue;
         CHECK(memcmp(XF_SMALL[i - 0x20], XF_SMALL[j - 0x20], 7), "SMALL 0x%02x = 0x%02x", i, j);
      }
   }
   { const char *set = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"; int n = (int)strlen(set);
     for (i = 0; i < n; i++) for (j = i + 1; j < n; j++)
        CHECK(memcmp(XF_TINY[set[i] - 0x20], XF_TINY[set[j] - 0x20], 5), "TINY %c = %c", set[i], set[j]);
     for (c = 'a'; c <= 'z'; c++) CHECK(!memcmp(XF_TINY[c - 0x20], XF_TINY[c - 32 - 0x20], 5), "TINY %c not the capital", c); }
   for (i = 0; i < XF_BIG_N; i++) for (j = i + 1; j < XF_BIG_N; j++) CHECK(memcmp(XF_BIG[i], XF_BIG[j], 28), "BIG %d = %d", i, j);
   for (i = 0; i < XF_ICONS; i++) for (j = i + 1; j < XF_ICONS; j++) CHECK(memcmp(XF_ICON[i], XF_ICON[j], 24), "icon %d = %d", i, j);

   /* WIDE, BOLD, HUGE */
   for (c = 0x21; c <= 0x5f; c++) CHECK(lit(XF_WIDE[c - 0x20], 5, 5) >= 1, "WIDE 0x%02x empty", c);
   for (i = 0x21; i <= 0x5f; i++) for (j = i + 1; j <= 0x5f; j++) CHECK(memcmp(XF_WIDE[i - 0x20], XF_WIDE[j - 0x20], 5), "WIDE 0x%02x = 0x%02x", i, j);
   for (c = 'a'; c <= 'z'; c++) { memset(a, 0, sizeof a); memset(b, 0, sizeof b);
      xf_text(a, 0, 0, (char[]){ (char)c, 0 }, XF_FONT_WIDE, 1); xf_text(b, 0, 0, (char[]){ (char)(c - 32), 0 }, XF_FONT_WIDE, 1);
      CHECK(!memcmp(a, b, sizeof a) && count(a) > 0, "WIDE lowercase %c", c); }
   for (i = 0; i < XF_BOLD_N; i++) {
      if (XF_BOLD_SET[i] != ' ') CHECK(lit(XF_BOLD[i], 7, 5) >= 3, "BOLD %c empty", XF_BOLD_SET[i]);
      for (j = i + 1; j < XF_BOLD_N; j++) CHECK(memcmp(XF_BOLD[i], XF_BOLD[j], 7), "BOLD %c = %c", XF_BOLD_SET[i], XF_BOLD_SET[j]);
   }
   for (i = 0; i < XF_HUGE_N; i++) {
      if (XF_HUGE_SET[i] != ' ') CHECK(lit(XF_HUGE[i], 9, 8) >= 3, "HUGE %c empty", XF_HUGE_SET[i]);
      for (j = i + 1; j < XF_HUGE_N; j++) CHECK(memcmp(XF_HUGE[i], XF_HUGE[j], 9), "HUGE %c = %c", XF_HUGE_SET[i], XF_HUGE_SET[j]);
   }
   CHECK(xf_cell_w(XF_FONT_WIDE) == 6 && xf_cell_h(XF_FONT_WIDE) == 6 && xf_cell_w(XF_FONT_BOLD) == 6 && xf_cell_h(XF_FONT_BOLD) == 8 &&
         xf_cell_w(XF_FONT_HUGE) == 10 && xf_cell_h(XF_FONT_HUGE) == 10 && xf_cell_h(XF_FONT_SMALL) == 8 && xf_cell_h(XF_FONT_TINY) == 6 &&
         xf_cell_h(XF_FONT_BIG) == 16, "cell sizes");
   CHECK(xf_width("120", XF_FONT_HUGE) == 30 && xf_width("A01", XF_FONT_BOLD) == 18, "new widths");

   /* text: ink, return, clearing, widths, unknown codes */
   memset(a, 0, sizeof a);
   CHECK(xf_text(a, 3, 2, "AB", XF_FONT_SMALL, 1) == 15, "text return");
   CHECK(xf_width("AB", XF_FONT_SMALL) == 12 && xf_width("AB", XF_FONT_TINY) == 8 && xf_width("AB", XF_FONT_BIG) == 24, "widths");
   CHECK(count(a) > 0, "text drew nothing");
   xf_text(a, 3, 2, "AB", XF_FONT_SMALL, 0);
   CHECK(count(a) == 0, "ink 0 did not clear");
   memset(a, 0, sizeof a); memset(b, 0, sizeof b);
   xf_text(a, 0, 0, "\x01", XF_FONT_SMALL, 1); xf_glyph(b, 0, 0, XF_BOX, XF_FONT_SMALL, 1);
   CHECK(!memcmp(a, b, sizeof a) && count(a) > 0, "unknown code is not XF_BOX in SMALL");
   memset(a, 0, sizeof a); xf_text(a, 0, 0, "\x01\x7f", XF_FONT_BIG, 1);
   CHECK(count(a) == 0, "unknown code in BIG draws something");
   memset(a, 0, sizeof a); xf_text(a, 0, 0, "\x01", XF_FONT_TINY, 1);
   CHECK(count(a) == 0, "unknown code in TINY draws something");
   memset(a, 0, sizeof a); memset(b, 0, sizeof b);
   xf_text(a, 0, 0, "a", XF_FONT_BIG, 1); xf_text(b, 0, 0, "A", XF_FONT_BIG, 1);
   CHECK(!memcmp(a, b, sizeof a), "BIG lowercase differs from the capital");
   memset(a, 0, sizeof a); xf_text(a, 0, 0, "\xe9", XF_FONT_SMALL, 1);   /* a byte over 0x7f is a code, not negative */
   CHECK(count(a) > 0, "high byte");

   /* primitives */
   memset(a, 0, sizeof a); xf_fill(a, -5, -5, 10, 10, 1); CHECK(count(a) == 25, "fill clip");
   xf_invert(a, -2, -2, 5, 5); CHECK(count(a) == 25 - 9 + 0 + 0 && a[0] == 0, "invert clip %d", count(a));
   memset(a, 0, sizeof a); xf_frame(a, 10, 10, 5, 4, 1); CHECK(count(a) == 14, "frame %d", count(a));
   xf_hline(a, 120, 0, 20, 1); xf_vline(a, 0, 60, 20, 1); xf_pixel(a, -1, 5, 1); xf_pixel(a, 5, 64, 1);
   CHECK(bytes01(a) && a[127] == 1 && a[63 * XLCD_W] == 1, "lines clip");
   xf_icon(a, -8, -6, XF_ICON_SIN, 1); xf_icon(a, 120, 60, XF_ICON_SAW, 1); CHECK(bytes01(a), "icon clip");

   /* clipping inside a guarded buffer */
   { static const int at[3][2] = { { 0, 0 }, { -3, -3 }, { 125, 60 } };
     const char *t = "Wg~|@# 0Qjy,;";
     int f, k;
     for (f = 0; f < 6; f++) for (k = 0; k < 3; k++) {
        pool_clear();
        xf_text(pool + GUARD, at[k][0], at[k][1], t, f, 1);
        xf_text(pool + GUARD, at[k][0] - 2, at[k][1] - 2, t, f, 0);
        xf_icon(pool + GUARD, at[k][0], at[k][1], XF_ICON_VO6, 1);
        xf_dial(pool + GUARD, at[k][0], at[k][1], 8, 100, 1);
        xf_bar(pool + GUARD, at[k][0], at[k][1], 40, 7, 90, 1);
        xf_fill(pool + GUARD, at[k][0], at[k][1], 30, 30, 1); xf_invert(pool + GUARD, at[k][0], at[k][1], 30, 30);
        xf_frame(pool + GUARD, at[k][0], at[k][1], 30, 30, 1); xf_line(pool + GUARD, at[k][0], at[k][1], 200, 200, 1);
        CHECK(guards_ok() && bytes01(pool + GUARD), "clipping at %d,%d font %d", at[k][0], at[k][1], f);
     } }

   /* dial and bar */
   memset(a, 0, sizeof a); memset(b, 0, sizeof b); memset(c3, 0, sizeof c3);
   xf_dial(a, 20, 20, 8, 0, 1); xf_dial(b, 20, 20, 8, 64, 1); xf_dial(c3, 20, 20, 8, 127, 1);
   CHECK(memcmp(a, b, sizeof a) && memcmp(b, c3, sizeof a) && memcmp(a, c3, sizeof a), "dials equal");
   CHECK(b[12 * XLCD_W + 20] == 1 && b[13 * XLCD_W + 20] == 1, "64 does not point up");
   CHECK(a[26 * XLCD_W + 16] == 1 || a[26 * XLCD_W + 15] == 1, "0 does not point to 7 o'clock");
   CHECK(c3[26 * XLCD_W + 24] == 1 || c3[26 * XLCD_W + 25] == 1, "127 does not point to 5 o'clock");
   for (i = 4; i <= 8; i++) { memset(a, 0, sizeof a); xf_dial(a, 20, 20, i, 64, 1); CHECK(a[(20 - i) * XLCD_W + 20] == 1 && count(a) > 8, "dial r=%d", i); }
   memset(a, 0, sizeof a); xf_bar(a, 4, 4, 30, 6, 0, 0);
   { int in = 0; for (j = 5; j < 9; j++) for (i = 5; i < 33; i++) in += a[j * XLCD_W + i];
     CHECK(in == 0, "bar at 0 lights %d inner pixels", in); }
   xf_bar(a, 4, 4, 30, 6, 127, 0);
   { int in = 0; for (j = 5; j < 9; j++) for (i = 5; i < 33; i++) in += a[j * XLCD_W + i];
     CHECK(in == 28 * 4, "bar at 127 lights %d inner pixels", in); }
   xf_bar(a, 4, 4, 30, 6, 100, 1);
   CHECK(a[6 * XLCD_W + 5] == 0 && a[6 * XLCD_W + 18] == 0 && a[6 * XLCD_W + 20] == 1, "bipolar fills from the middle");

   /* every line of the strings file draws in SMALL without a fallback */
   if (argc > 1) {
      FILE *f = fopen(argv[1], "r");
      char line[1024];
      int n = 0;
      CHECK(f != NULL, "cannot open %s", argv[1]);
      while (f && fgets(line, sizeof line, f)) {
         char *t = strchr(line, ' '), *p;
         int ok = 1, len, at[3][2] = { { 0, 0 }, { -3, -3 }, { 125, 60 } }, k;
         line[strcspn(line, "\r\n")] = 0;
         if (!t) continue;
         t++;
         for (p = t; *p; p++) if ((unsigned char)*p < 0x20 || (unsigned char)*p > 0x7e) ok = 0;
         len = (int)strlen(t);
         if (!ok || !len) continue;
         n++;
         for (p = t; *p; p++) if (!xf_small_known((unsigned char)*p)) { CHECK(0, "unknown code in %s", t); break; }
         for (k = 0; k < 3; k++) {
            int r;
            pool_clear();
            r = xf_text(pool + GUARD, at[k][0], at[k][1], t, XF_FONT_SMALL, 1);
            if (!(r == at[k][0] + 6 * len && xf_width(t, XF_FONT_SMALL) == 6 * len && guards_ok() && bytes01(pool + GUARD))) {
               CHECK(0, "line '%s' at %d,%d", t, at[k][0], at[k][1]);
               break;
            }
            checks++;
         }
      }
      if (f) fclose(f);
      CHECK(n > 100, "only %d printable lines in the strings file", n);
   }

   printf("font_test: %d checks, %d failed\n", checks, failed);
   return failed != 0;
}
