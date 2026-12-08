#include <stdio.h>
#include <string.h>
#include "../source/mono_extra_keys.h"

static int checks, fails;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static int tap(XKeys *k, int code, int down, XkOut *o) { return xk_key(k, code, down, 0, 0, o); }

int main(void)
{
   static const struct { int code, button; } t[] = {
      {XK_LEFT, XB_LEFT}, {XK_RIGHT, XB_RIGHT}, {XK_DOWN, XB_DOWN}, {XK_UP, XB_UP}, {XK_RETURN, XB_YES}, {XK_ENTER, XB_YES},
      {XK_DELETE, XB_NO}, {XK_SHIFT, XB_FUNCTION}, {XK_RSHIFT, XB_FUNCTION},
      {XK_1, XB_TRIG1}, {XK_2, XB_TRIG1 + 1}, {XK_3, XB_TRIG1 + 2}, {XK_4, XB_TRIG1 + 3}, {XK_5, XB_TRIG1 + 4}, {XK_6, XB_TRIG1 + 5},
      {XK_7, XB_TRIG1 + 6}, {XK_8, XB_TRIG1 + 7}, {XK_Q, XB_TRIG1 + 8}, {XK_W, XB_TRIG1 + 9}, {XK_E, XB_TRIG1 + 10},
      {XK_R, XB_TRIG1 + 11}, {XK_T, XB_TRIG1 + 12}, {XK_Y, XB_TRIG1 + 13}, {XK_U, XB_TRIG1 + 14}, {XK_I, XB_TRIG1 + 15},
      {XK_F1, XB_TRACK1}, {XK_F2, XB_TRACK1 + 1}, {XK_F3, XB_TRACK1 + 2}, {XK_F4, XB_TRACK1 + 3}, {XK_F5, XB_TRACK1 + 4}, {XK_F6, XB_TRACK1 + 5},
      {XK_J, XB_REC}, {XK_K, XB_PLAY}, {XK_L, XB_STOP}, {XK_O, XB_KIT}, {XK_P, XB_PATTERN}, {XK_N, XB_SCALE},
      {XK_BACKSLASH, XB_TEMPO}, {XK_B, XB_BANKGROUP}, {XK_Z, XB_BANK_A}, {XK_X, XB_BANK_A + 1}, {XK_C, XB_BANK_A + 2}, {XK_V, XB_BANK_A + 3},
      {XK_A, XB_PAGE_SYN}, {XK_S, XB_PAGE_SYN + 1}, {XK_D, XB_PAGE_SYN + 2}, {XK_F, XB_PAGE_SYN + 3}, {XK_G, XB_PAGE_SYN + 4},
      {XK_H, XB_PAGE_SYN + 5}, {XK_SEMICOLON, XB_PAGE_SYN + 6}, {XK_RBRACKET, XB_PAGE_NEXT}, {XK_LBRACKET, XB_PAGE_PREV}, {XK_M, XB_TRIGSEL}
   };
   XKeys k; XkOut o;
   memset(&k, 0, sizeof k);
   int covered[XB_COUNT] = {0};
   for (unsigned i = 0; i < sizeof t / sizeof *t; i++) {
      CHECK(xk_button_of(t[i].code) == t[i].button);
      CHECK(tap(&k, t[i].code, 1, &o) == 1 && o.n == 1 && o.e[0].button == t[i].button && o.e[0].down == 1);
      CHECK(xk_down(&k, t[i].button));
      CHECK(tap(&k, t[i].code, 0, &o) == 1 && o.n == 1 && o.e[0].button == t[i].button && o.e[0].down == 0);
      CHECK(!xk_down(&k, t[i].button));
      covered[t[i].button] = 1;
   }
   for (int b = 0; b < XB_COUNT; b++) { CHECK(covered[b]); CHECK(xk_label(b)[0] != 0); }
   CHECK(strcmp(xk_label(XB_PLAY), "K") == 0 && strcmp(xk_label(XB_FUNCTION), "Shift") == 0 && strcmp(xk_label(XB_TEMPO), "\\") == 0);
   CHECK(strcmp(xk_label(XB_COUNT), "") == 0);

   /* aliases */
   tap(&k, XK_RETURN, 1, &o); CHECK(o.n == 1);
   tap(&k, XK_ENTER, 1, &o); CHECK(o.n == 0);
   tap(&k, XK_RETURN, 0, &o); CHECK(o.n == 0 && xk_down(&k, XB_YES));
   tap(&k, XK_ENTER, 0, &o); CHECK(o.n == 1 && !o.e[0].down && !xk_down(&k, XB_YES));

   /* Space is the host's (0.9.2): no button, not taken */
   CHECK(xk_button_of(XK_SPACE) == -1);
   CHECK(tap(&k, XK_SPACE, 1, &o) == 0 && o.n == 0 && !xk_down(&k, XB_PLAY));
   CHECK(tap(&k, XK_SPACE, 0, &o) == 0 && o.n == 0);

   /* Shift then J */
   tap(&k, XK_SHIFT, 1, &o); CHECK(o.n == 1 && o.e[0].button == XB_FUNCTION);
   tap(&k, XK_J, 1, &o); CHECK(o.n == 1 && o.e[0].button == XB_REC && o.e[0].down);
   tap(&k, XK_SHIFT, 0, &o); CHECK(o.n == 1 && o.e[0].button == XB_FUNCTION && !o.e[0].down);
   CHECK(xk_down(&k, XB_REC));
   tap(&k, XK_J, 0, &o); CHECK(o.n == 1 && !xk_down(&k, XB_REC));

   /* repeats, stray key-up */
   tap(&k, XK_J, 1, &o);
   CHECK(xk_key(&k, XK_J, 1, 1, 0, &o) == 1 && o.n == 0);
   CHECK(tap(&k, XK_J, 1, &o) == 1 && o.n == 0);
   tap(&k, XK_J, 0, &o); CHECK(o.n == 1);
   CHECK(tap(&k, XK_J, 0, &o) == 1 && o.n == 0);
   CHECK(xk_key(&k, XK_J, 1, 1, 0, &o) == 1 && o.n == 0 && !xk_down(&k, XB_REC));   /* repeat flag with no key down */

   /* Escape with several held, stale key-ups, and Return+Enter */
   tap(&k, XK_SHIFT, 1, &o); tap(&k, XK_RETURN, 1, &o); tap(&k, XK_ENTER, 1, &o); tap(&k, XK_1, 1, &o);
   xk_mouse(&k, XB_STOP, 1, &o);
   CHECK(tap(&k, XK_ESCAPE, 1, &o) == 1);
   CHECK(o.n == 4 && o.e[0].button == XB_TRIG1 && o.e[1].button == XB_FUNCTION && o.e[2].button == XB_YES && o.e[3].button == XB_STOP);
   for (int i = 0; i < o.n; i++) CHECK(!o.e[i].down);
   tap(&k, XK_ESCAPE, 0, &o); CHECK(o.n == 0);
   tap(&k, XK_1, 0, &o); CHECK(o.n == 0);
   tap(&k, XK_RETURN, 0, &o); CHECK(o.n == 0);
   tap(&k, XK_ENTER, 0, &o); CHECK(o.n == 0);
   for (int b = 0; b < XB_COUNT; b++) CHECK(!xk_down(&k, b));
   tap(&k, XK_1, 1, &o); CHECK(o.n == 1);   /* pressed again works */
   xk_release_all(&k, &o); CHECK(o.n == 1);
   xk_release_all(&k, &o); CHECK(o.n == 0);

   /* mouse and key on one button */
   xk_mouse(&k, XB_PLAY, 1, &o); CHECK(o.n == 1 && o.e[0].down);
   tap(&k, XK_K, 1, &o); CHECK(o.n == 0);
   xk_mouse(&k, XB_PLAY, 0, &o); CHECK(o.n == 0 && xk_down(&k, XB_PLAY));
   tap(&k, XK_K, 0, &o); CHECK(o.n == 1 && !xk_down(&k, XB_PLAY));
   tap(&k, XK_K, 1, &o); xk_mouse(&k, XB_PLAY, 1, &o); CHECK(o.n == 0);
   tap(&k, XK_K, 0, &o); CHECK(o.n == 0 && xk_down(&k, XB_PLAY));
   xk_mouse(&k, XB_PLAY, 0, &o); CHECK(o.n == 1 && !o.e[0].down);
   xk_mouse(&k, XB_PLAY, 0, &o); CHECK(o.n == 0);

   /* Cmd / Ctrl */
   CHECK(xk_key(&k, XK_J, 1, 0, 1, &o) == 0 && o.n == 0 && !xk_down(&k, XB_REC));
   CHECK(xk_key(&k, XK_ESCAPE, 1, 0, 1, &o) == 0);
   tap(&k, XK_J, 1, &o);
   CHECK(xk_key(&k, XK_J, 0, 0, 1, &o) == 1 && o.n == 1 && !o.e[0].down);   /* up with Cmd still lets go */
   tap(&k, XK_J, 1, &o); xk_key(&k, XK_ESCAPE, 1, 0, 0, &o); CHECK(o.n == 1);

   /* unknown keys */
   CHECK(tap(&k, 0x27, 1, &o) == 0 && o.n == 0);
   CHECK(tap(&k, 0x27, 0, &o) == 0 && o.n == 0);
   CHECK(tap(&k, 200, 1, &o) == 0 && tap(&k, -1, 1, &o) == 0);

   /* every button at once */
   for (int b = 0; b < XB_COUNT; b++) xk_mouse(&k, b, 1, &o);
   for (int b = 0; b < XB_COUNT; b++) CHECK(xk_down(&k, b));
   xk_release_all(&k, &o); CHECK(o.n == XB_COUNT);
   for (int b = 0; b < XB_COUNT; b++) CHECK(o.e[b].button == b && !o.e[b].down && !xk_down(&k, b));
   int n = 0;
   for (unsigned i = 0; i < sizeof t / sizeof *t; i++) if (xk_button_of(t[i].code) != XB_PLAY || t[i].code == XK_K) { tap(&k, t[i].code, 1, &o); n += o.n; }
   CHECK(n == XB_COUNT);
   for (int b = 0; b < XB_COUNT; b++) CHECK(xk_down(&k, b));
   xk_release_all(&k, &o); CHECK(o.n == XB_COUNT);

   printf("keys_test: %d checks, %d failed\n", checks, fails);
   return fails != 0;
}
