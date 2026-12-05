/* mono_extra_unit.h - Mono Extra: the unit around Mono Super's engine.
 *
 * Part of mono_track_clap.c (included at its end). Mono Extra is Mono Super's plug-in (a Super: six tracks on the two
 * kernels, the note handler, the kit and pattern memory) with some of its entries replaced here: the editor is the
 * unit's panel (mono_extra_gui.m), the state has the front end's part before Super's, and the audio goes out hard
 * clipped at 0 dBFS with MASTER VOLUME on the A/B pair after the clip.
 * SPDX-License-Identifier: GPL-3.0-only */

#include "mono_extra_panel.h"
#include "mono_extra_font.h"

typedef struct Extra {
   const clap_plugin_t *p;
   /* main thread: the panel */
   uint8_t down[XB_COUNT];            /* the buttons held */
   int turns[XN_COUNT + 1];           /* each knob's clicks in all (a test reads them) */
   void *gui, *parent;
   uint32_t gui_w, gui_h;
   bool hidden;
   _Atomic int master;                /* MASTER VOLUME, 0-127 */
} Extra;

static Extra *mx_of(const clap_plugin_t *p) { return ((Super *)p->plugin_data)->extra; }

/* ---- the panel ------------------------------------------------------------------------------------------------- */

void mx_ui_button(const clap_plugin_t *p, int b, bool down) {
   Extra *x = mx_of(p);
   if (b < 0 || b >= XB_COUNT || x->down[b] == down) return;
   x->down[b] = down;
}
void mx_ui_turn(const clap_plugin_t *p, int knob, int clicks) {
   Extra *x = mx_of(p);
   if (knob < 0 || knob > XN_MASTER) return;
   x->turns[knob] += clicks;
   if (knob == XN_MASTER) atomic_store(&x->master, (int)clamp(atomic_load(&x->master) + clicks, 0, 127));
}
bool mx_ui_held(const clap_plugin_t *p, int b) { return b >= 0 && b < XB_COUNT && mx_of(p)->down[b]; }
void mx_ui_panel(const clap_plugin_t *p, double now, XPanel *out) {
   Extra *x = mx_of(p);
   (void)now;
   memset(out, 0, sizeof *out);
   memset(out->knob, -1, sizeof out->knob);
   out->knob[XN_MASTER] = (int8_t)atomic_load(&x->master);
   xf_text(out->lcd, 2, 2, "MONO EXTRA", XF_FONT_SMALL, 1);
   for (int t = 0; t < 6; ++t) out->led[XL_TRACK1 + t] = x->down[XB_TRACK1 + t] ? 2 : 1;
   for (int t = 0; t < 16; ++t) out->led[XL_TRIG1 + t] = x->down[XB_TRIG1 + t];
}
int mx_ui_turns(const clap_plugin_t *p, int knob) { return knob >= 0 && knob <= XN_MASTER ? mx_of(p)->turns[knob] : 0; }
static const mx_panel_ext_t mx_panel_ext = {mx_ui_button, mx_ui_turn, mx_ui_panel, mx_ui_held, mx_ui_turns};

/* ---- the editor ------------------------------------------------------------------------------------------------ */

#ifndef MT_CHECK
static void mx_fit(double width, uint32_t *w, uint32_t *h) {
   *w = (uint32_t)lround(clamp(width, MX_GUI_W * 0.5, MX_GUI_W * 2.0));
   *h = *w * MX_GUI_H / MX_GUI_W;
}
static bool mx_gui_create_(const clap_plugin_t *p, const char *api, bool floating) {
   Extra *x = mx_of(p);
   if (x->gui || !gui_supported(p, api, floating)) return false;
   if (!x->gui_w) mx_fit(mx_gui_default_width(), &x->gui_w, &x->gui_h);
   x->gui = mx_gui_create(p);
   if (x->gui) mx_gui_set_size(x->gui, x->gui_w, x->gui_h);
   return x->gui != NULL;
}
static void mx_gui_destroy_(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
   if (x->gui) mx_gui_destroy(x->gui);
   x->gui = x->parent = NULL;
   x->hidden = false;
   memset(x->down, 0, sizeof x->down);   /* nobody is left to let go of them */
}
static bool mx_gui_get_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { const Extra *x = mx_of(p); *w = x->gui_w; *h = x->gui_h; return x->gui_w > 0; }
static bool mx_gui_hints(const clap_plugin_t *p, clap_gui_resize_hints_t *r) {
   (void)p;
   *r = (clap_gui_resize_hints_t){true, true, true, MX_GUI_W, MX_GUI_H};
   return true;
}
static bool mx_gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) {   /* as gui_adjust, which says why */
   Extra *x = mx_of(p);
   uint32_t fw, fh;
   mx_fit(*w, &fw, &fh);
   if (fw == *w && fh == *h) return true;
   const int moved = x->gui ? mx_gui_dragged(x->gui, *w != x->gui_w, *h != x->gui_h) : 0;
   const double by_h = ceil((double)*h * MX_GUI_W / MX_GUI_H);
   mx_fit(moved == 1 ? *w : moved == 2 ? by_h :
          moved == 3 ? ((double)*w * MX_GUI_W + (double)*h * MX_GUI_H) * MX_GUI_W / (MX_GUI_W * MX_GUI_W + MX_GUI_H * MX_GUI_H) : fmin(*w, by_h), w, h);
   return true;
}
static bool mx_gui_set_size_(const clap_plugin_t *p, uint32_t w, uint32_t h) {
   Extra *x = mx_of(p);
   if (!x->gui) return false;
   const bool changed = w != x->gui_w || h != x->gui_h;
   x->gui_w = w;
   x->gui_h = h;
   mx_gui_set_size(x->gui, w, h);
   if (changed) mx_gui_resized(x->gui);
   return true;
}
bool mx_ui_resize(const clap_plugin_t *p, int percent) {
   Extra *x = mx_of(p);
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   const clap_host_gui_t *hg = host->get_extension ? host->get_extension(host, CLAP_EXT_GUI) : NULL;
   const uint32_t w0 = x->gui_w, h0 = x->gui_h;
   uint32_t w, h;
   mx_fit(MX_GUI_W * percent / 100.0, &w, &h);
   if (!hg || !hg->request_resize || !hg->request_resize(host, w, h)) return false;
   if (x->gui_w == w0 && x->gui_h == h0) mx_gui_set_size_(p, w, h);   /* a host that accepts need not call set_size */
   return true;
}
void mx_ui_resized(const clap_plugin_t *p) {
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   const clap_host_state_t *hs = host->get_extension ? host->get_extension(host, CLAP_EXT_STATE) : NULL;
   if (hs && hs->mark_dirty) hs->mark_dirty(host);
}
bool mx_ui_close(const clap_plugin_t *p) {
   const clap_host_t *host = ((Super *)p->plugin_data)->host;
   const clap_host_gui_t *hg = host->get_extension ? host->get_extension(host, CLAP_EXT_GUI) : NULL;
   return hg && hg->request_hide && hg->request_hide(host);
}
static bool mx_gui_set_parent_(const clap_plugin_t *p, const clap_window_t *w) {
   Extra *x = mx_of(p);
   if (!x->gui || !w || !w->cocoa) return false;
   mx_gui_set_parent(x->gui, x->parent = w->cocoa);
   return true;
}
static bool mx_gui_show_(const clap_plugin_t *p) { Extra *x = mx_of(p); if (!x->gui) return false; x->hidden = false; mx_gui_show(x->gui); return true; }
static bool mx_gui_hide_(const clap_plugin_t *p) { Extra *x = mx_of(p); if (!x->gui) return false; x->hidden = true; mx_gui_hide(x->gui); return true; }
static const clap_plugin_gui_t mx_gui_ext = {
   gui_supported, gui_preferred, mx_gui_create_, mx_gui_destroy_, gui_set_scale, mx_gui_get_size, gui_can_resize, mx_gui_hints,
   mx_gui_adjust, mx_gui_set_size_, mx_gui_set_parent_, gui_set_transient, gui_suggest_title, mx_gui_show_, mx_gui_hide_,
};
#endif

/* ---- audio: hard clipped at 0 dBFS, MASTER VOLUME after the clip on A/B ------------------------------------------ */

static clap_process_status mx_process(const clap_plugin_t *p, const clap_process_t *pr) {
   Extra *x = mx_of(p);
   const clap_process_status st = su_process(p, pr);
   if (st == CLAP_PROCESS_ERROR) return st;
   const int m = atomic_load_explicit(&x->master, memory_order_relaxed);
   const double gain = m >= 127 ? 1.0 : m / 127.0 * (m / 127.0);   /* shortcut: a square law, not the unit's analog pot; measure a unit to do better */
   for (uint32_t b = 0; b < 3 && b < pr->audio_outputs_count; ++b) {
      clap_audio_buffer_t *o = &pr->audio_outputs[b];
      for (int c = 0; c < 2; ++c)
         for (uint32_t n = 0; n < pr->frames_count; ++n) {
            if (o->data32) { const float v = o->data32[c][n]; o->data32[c][n] = (float)((v > 1 ? 1 : v < -1 ? -1 : v) * (b ? 1.0 : gain)); }
            else { const double v = o->data64[c][n]; o->data64[c][n] = (v > 1 ? 1 : v < -1 ? -1 : v) * (b ? 1.0 : gain); }
         }
   }
   return st;
}

/* ---- state: "MXTR", a version, the size of the front end's part, that part; then Super's state --------------------- */

enum { MX_STATE = 1 };
static bool mx_save_for(const clap_plugin_t *p, const clap_ostream_t *st, uint32_t context) {
   const Extra *x = mx_of(p);
   uint8_t b[16] = "MXTR";
   b[4] = MX_STATE;
   b[5] = 0; b[6] = 0; b[7] = 3;   /* the part's size, big-endian over three bytes */
   b[8] = (uint8_t)atomic_load(&x->master);
   b[9] = (uint8_t)(context == CLAP_STATE_CONTEXT_FOR_PRESET ? 0 : x->gui_w >> 8);   /* the editor's width is the project's */
   b[10] = (uint8_t)(context == CLAP_STATE_CONTEXT_FOR_PRESET ? 0 : x->gui_w);
   return put(st, b, 11) && su_save_for(p, st, context);
}
static bool mx_take(const clap_istream_t *st, uint8_t *b, uint64_t n) {
   for (uint64_t got = 0; got < n;) {
      const int64_t r = st && st->read ? st->read(st, b + got, n - got) : -1;
      if (r <= 0) return false;
      got += (uint64_t)r;
   }
   return true;
}
static bool mx_load_for(const clap_plugin_t *p, const clap_istream_t *st, uint32_t context) {
   Extra *x = mx_of(p);
   uint8_t h[8];
   if (!mx_take(st, h, 8) || memcmp(h, "MXTR", 4) || h[4] < 1 || h[4] > MX_STATE) return false;
   const uint32_t size = (uint32_t)h[5] << 16 | (uint32_t)h[6] << 8 | h[7];
   uint8_t *b = malloc(size + 1);
   if (!b || !mx_take(st, b, size) || size < 3 || b[0] > 127) { free(b); return false; }
   if (!su_load_for(p, st, context)) { free(b); return false; }
   atomic_store(&x->master, b[0]);
   const uint32_t w = (uint32_t)b[1] << 8 | b[2];
   if (w && !x->gui && context != CLAP_STATE_CONTEXT_FOR_PRESET) mx_fit(w, &x->gui_w, &x->gui_h);   /* an open editor keeps its size */
   free(b);
   return true;
}
static bool mx_save(const clap_plugin_t *p, const clap_ostream_t *st) { return mx_save_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static bool mx_load(const clap_plugin_t *p, const clap_istream_t *st) { return mx_load_for(p, st, CLAP_STATE_CONTEXT_FOR_PROJECT); }
static const clap_plugin_state_t mx_state = {mx_save, mx_load};
static const clap_plugin_state_context_t mx_state_context = {mx_save_for, mx_load_for};

/* ---- the plug-in ----------------------------------------------------------------------------------------------- */

static const void *mx_extension(const clap_plugin_t *p, const char *id) {
   if (!id) return NULL;
   if (!strcmp(id, CLAP_EXT_STATE)) return &mx_state;
   if (!strcmp(id, CLAP_EXT_STATE_CONTEXT)) return &mx_state_context;
   if (!strcmp(id, MX_PANEL_EXT)) return &mx_panel_ext;
#ifndef MT_CHECK
   if (!strcmp(id, CLAP_EXT_GUI)) return &mx_gui_ext;
#endif
   return su_extension(p, id);
}
static void mx_destroy(const clap_plugin_t *p) {
   Extra *x = mx_of(p);
#ifndef MT_CHECK
   if (x->gui) mx_gui_destroy(x->gui);
#endif
   su_destroy(p);
   free(x);
}
static const clap_plugin_t *mx_new(const clap_host_t *host) {
   Extra *x = calloc(1, sizeof *x);
   const clap_plugin_t *p = x ? su_new(host) : NULL;
   if (!p) { free(x); return NULL; }
   Super *u = p->plugin_data;
   u->extra = x;
   x->p = p;
   atomic_init(&x->master, 127);
   u->plugin.get_extension = mx_extension;
   u->plugin.destroy = mx_destroy;
   u->plugin.process = mx_process;
   return p;
}
