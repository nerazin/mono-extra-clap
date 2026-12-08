/* Mono Extra: the computer keyboard as the panel's buttons. Plain C99; the editor feeds it macOS virtual key codes (hardware
 * positions) and draws what it reports. There are no modifier bindings: FUNCTION is a button and Shift is it. A button has
 * several owners (each key bound to it, the mouse); it is down while any holds it. */
#ifndef MONO_EXTRA_KEYS_H
#define MONO_EXTRA_KEYS_H
#include <stdint.h>
#include "mono_extra_buttons.h"

enum {   /* kVK_ values of <Carbon/HIToolbox/Events.h> */
   XK_A = 0x00, XK_S = 0x01, XK_D = 0x02, XK_F = 0x03, XK_H = 0x04, XK_G = 0x05, XK_Z = 0x06, XK_X = 0x07, XK_C = 0x08,
   XK_V = 0x09, XK_B = 0x0B, XK_Q = 0x0C, XK_W = 0x0D, XK_E = 0x0E, XK_R = 0x0F, XK_Y = 0x10, XK_T = 0x11,
   XK_1 = 0x12, XK_2 = 0x13, XK_3 = 0x14, XK_4 = 0x15, XK_6 = 0x16, XK_5 = 0x17, XK_9 = 0x19, XK_7 = 0x1A, XK_8 = 0x1C,
   XK_RBRACKET = 0x1E, XK_O = 0x1F, XK_U = 0x20, XK_LBRACKET = 0x21, XK_I = 0x22, XK_P = 0x23, XK_RETURN = 0x24, XK_L = 0x25,
   XK_J = 0x26, XK_K = 0x28, XK_SEMICOLON = 0x29, XK_BACKSLASH = 0x2A, XK_N = 0x2D, XK_M = 0x2E, XK_SPACE = 0x31,
   XK_DELETE = 0x33, XK_ESCAPE = 0x35, XK_SHIFT = 0x38, XK_RSHIFT = 0x3C, XK_ENTER = 0x4C,
   XK_F1 = 0x7A, XK_F2 = 0x78, XK_F3 = 0x63, XK_F4 = 0x76, XK_F5 = 0x60, XK_F6 = 0x61,
   XK_LEFT = 0x7B, XK_RIGHT = 0x7C, XK_DOWN = 0x7D, XK_UP = 0x7E
};

typedef struct { uint8_t key[128]; uint8_t mouse[XB_COUNT]; uint8_t held[XB_COUNT]; } XKeys;
typedef struct { int n; struct { uint8_t button, down; } e[XB_COUNT]; } XkOut;

typedef struct { uint8_t code, button; const char *label; } XkBind;
#define XKB_(c, b, l) { (uint8_t)(c), (uint8_t)(b), l }
/* The first key listed for a button is the one printed on the panel. */
static const XkBind xk_binds[] = {
   XKB_(XK_LEFT, XB_LEFT, "Left"), XKB_(XK_RIGHT, XB_RIGHT, "Right"), XKB_(XK_DOWN, XB_DOWN, "Down"), XKB_(XK_UP, XB_UP, "Up"),
   XKB_(XK_RETURN, XB_YES, "Return"), XKB_(XK_ENTER, XB_YES, "Enter"), XKB_(XK_DELETE, XB_NO, "Del"),
   XKB_(XK_SHIFT, XB_FUNCTION, "Shift"), XKB_(XK_RSHIFT, XB_FUNCTION, "Shift"),
   XKB_(XK_1, XB_TRIG1 + 0, "1"), XKB_(XK_2, XB_TRIG1 + 1, "2"), XKB_(XK_3, XB_TRIG1 + 2, "3"), XKB_(XK_4, XB_TRIG1 + 3, "4"),
   XKB_(XK_5, XB_TRIG1 + 4, "5"), XKB_(XK_6, XB_TRIG1 + 5, "6"), XKB_(XK_7, XB_TRIG1 + 6, "7"), XKB_(XK_8, XB_TRIG1 + 7, "8"),
   XKB_(XK_Q, XB_TRIG1 + 8, "Q"), XKB_(XK_W, XB_TRIG1 + 9, "W"), XKB_(XK_E, XB_TRIG1 + 10, "E"), XKB_(XK_R, XB_TRIG1 + 11, "R"),
   XKB_(XK_T, XB_TRIG1 + 12, "T"), XKB_(XK_Y, XB_TRIG1 + 13, "Y"), XKB_(XK_U, XB_TRIG1 + 14, "U"), XKB_(XK_I, XB_TRIG1 + 15, "I"),
   XKB_(XK_F1, XB_TRACK1 + 0, "F1"), XKB_(XK_F2, XB_TRACK1 + 1, "F2"), XKB_(XK_F3, XB_TRACK1 + 2, "F3"),
   XKB_(XK_F4, XB_TRACK1 + 3, "F4"), XKB_(XK_F5, XB_TRACK1 + 4, "F5"), XKB_(XK_F6, XB_TRACK1 + 5, "F6"),
   XKB_(XK_J, XB_REC, "J"), XKB_(XK_K, XB_PLAY, "K"), XKB_(XK_L, XB_STOP, "L"),   /* not Space: the host's (its transport) */
   XKB_(XK_O, XB_KIT, "O"), XKB_(XK_P, XB_PATTERN, "P"), XKB_(XK_N, XB_SCALE, "N"), XKB_(XK_BACKSLASH, XB_TEMPO, "\\"),
   XKB_(XK_B, XB_BANKGROUP, "B"), XKB_(XK_Z, XB_BANK_A + 0, "Z"), XKB_(XK_X, XB_BANK_A + 1, "X"),
   XKB_(XK_C, XB_BANK_A + 2, "C"), XKB_(XK_V, XB_BANK_A + 3, "V"),
   XKB_(XK_A, XB_PAGE_SYN + 0, "A"), XKB_(XK_S, XB_PAGE_SYN + 1, "S"), XKB_(XK_D, XB_PAGE_SYN + 2, "D"),
   XKB_(XK_F, XB_PAGE_SYN + 3, "F"), XKB_(XK_G, XB_PAGE_SYN + 4, "G"), XKB_(XK_H, XB_PAGE_SYN + 5, "H"),
   XKB_(XK_SEMICOLON, XB_PAGE_SYN + 6, ";"),
   XKB_(XK_RBRACKET, XB_PAGE_NEXT, "]"), XKB_(XK_LBRACKET, XB_PAGE_PREV, "["), XKB_(XK_M, XB_TRIGSEL, "M")
};
#undef XKB_

static int xk_button_of(int code)
{
   for (unsigned i = 0; i < sizeof xk_binds / sizeof *xk_binds; i++) if (xk_binds[i].code == code) return xk_binds[i].button;
   return -1;
}

static const char *xk_label(int button)
{
   for (unsigned i = 0; i < sizeof xk_binds / sizeof *xk_binds; i++) if (xk_binds[i].button == button) return xk_binds[i].label;
   return "";
}

static int xk_down(const XKeys *k, int button) { return button >= 0 && button < XB_COUNT && (k->held[button] || k->mouse[button]); }

static void xk_event(XkOut *out, int button, int down) { out->e[out->n].button = (uint8_t)button; out->e[out->n++].down = (uint8_t)down; }

static void xk_release_all(XKeys *k, XkOut *out)
{
   out->n = 0;
   for (int b = 0; b < XB_COUNT; b++) if (xk_down(k, b)) xk_event(out, b, 0);
   for (int i = 0; i < 128; i++) k->key[i] = 0;
   for (int b = 0; b < XB_COUNT; b++) k->mouse[b] = k->held[b] = 0;
}

static void xk_mouse(XKeys *k, int button, int down, XkOut *out)
{
   out->n = 0;
   if (button < 0 || button >= XB_COUNT || k->mouse[button] == (down != 0)) return;
   int was = xk_down(k, button);
   k->mouse[button] = (uint8_t)(down != 0);
   if (was != xk_down(k, button)) xk_event(out, button, down != 0);
}

static int xk_key(XKeys *k, int code, int down, int repeat, int cmd_or_ctrl, XkOut *out)
{
   out->n = 0;
   if (code < 0 || code >= 128) return 0;
   if (code == XK_ESCAPE) { if (down && !cmd_or_ctrl) xk_release_all(k, out); return !cmd_or_ctrl || !down; }
   int b = xk_button_of(code);
   if (b < 0) return 0;
   if (down) {
      if (cmd_or_ctrl) return 0;
      if (repeat || k->key[code]) return 1;
      k->key[code] = 1;
      if (!xk_down(k, b)) xk_event(out, b, 1);
      k->held[b]++;
   } else if (k->key[code]) {   /* a release is always honoured, whatever the modifiers */
      k->key[code] = 0;
      k->held[b]--;
      if (!xk_down(k, b)) xk_event(out, b, 0);
   }
   return 1;
}

#endif
