/* panel_test.m - Mono Extra's panel editor, headless, with real AppKit events sent to its view.
 *   xcrun clang -O1 -std=c11 -fobjc-arc -w -I vendor/clap/include tests/panel_test.m -framework Cocoa -o "$TMPDIR/panel_test"
 *   "$TMPDIR/panel_test" "build/Mono Extra.clap" [snapshot directory]
 * Needs the window server (not the command sandbox). SPDX-License-Identifier: GPL-3.0-only */
#import <Cocoa/Cocoa.h>
#import <objc/message.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "../source/mono_extra_panel.h"
#include <clap/ext/draft/undo.h>
#include "../source/mono_extra_keys.h"
#include "../source/mono_six_sysex.h"   /* to make a dump */
#include <objc/message.h>

static int fails;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void host_cb(const clap_host_t *h) { (void)h; }
static uint32_t askedW, askedH;   /* the size the editor last asked the host for */
static bool host_resize(const clap_host_t *h, uint32_t w, uint32_t hh) { (void)h; askedW = w; askedH = hh; return true; }
static int hides;   /* the editor asked the host to close it */
static bool host_hide(const clap_host_t *h) { (void)h; ++hides; return true; }
static const clap_host_gui_t host_gui = {NULL, host_resize, NULL, host_hide, NULL};
/* what the plug-in tells the host: text rescans, gestures and values (from params flush), undo steps */
static int rescans, begins, ends, values, undoBegins, undoMade, undoCancels;
static void h_rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; rescans += (f & CLAP_PARAM_RESCAN_TEXT) != 0; }
static void h_clear(const clap_host_t *h, clap_id id, clap_param_clear_flags f) { (void)h; (void)id; (void)f; }
static const clap_host_params_t host_params = {h_rescan, h_clear, host_cb};
static void u_begin(const clap_host_t *h) { (void)h; ++undoBegins; }
static void u_cancel(const clap_host_t *h) { (void)h; ++undoCancels; }
static void u_made(const clap_host_t *h, const char *name, const void *d, size_t n, bool redo) { (void)h; (void)name; (void)d; (void)n; (void)redo; ++undoMade; }
static const clap_host_undo_t host_undo = {.begin_change = u_begin, .cancel_change = u_cancel, .change_made = u_made};
static const void *host_ext(const clap_host_t *h, const char *id) {
   (void)h;
   return !strcmp(id, CLAP_EXT_GUI) ? (const void *)&host_gui : !strcmp(id, CLAP_EXT_PARAMS) ? (const void *)&host_params : !strcmp(id, CLAP_EXT_UNDO) ? (const void *)&host_undo : NULL;
}
static int lastBend;
static bool ev_push(const clap_output_events_t *o, const clap_event_header_t *e) {
   (void)o;
   if (e->space_id == CLAP_CORE_EVENT_SPACE_ID && e->type == CLAP_EVENT_MIDI) {
      const uint8_t *b = ((const clap_event_midi_t *)e)->data;
      if ((b[0] & 0xf0) == 0xe0) lastBend = b[2];
   }
   begins += e->type == CLAP_EVENT_PARAM_GESTURE_BEGIN;
   ends += e->type == CLAP_EVENT_PARAM_GESTURE_END;
   values += e->type == CLAP_EVENT_PARAM_VALUE;
   return true;
}
static uint32_t in_size(const clap_input_events_t *l) { (void)l; return 0; }
static const clap_event_header_t *in_get(const clap_input_events_t *l, uint32_t i) { (void)l; (void)i; return NULL; }
static const clap_event_header_t *one;   /* an input list of this one event */
static uint32_t one_size(const clap_input_events_t *l) { (void)l; return one != NULL; }
static const clap_event_header_t *one_get(const clap_input_events_t *l, uint32_t i) { (void)l; (void)i; return one; }
static const clap_host_t host = {CLAP_VERSION_INIT, NULL, "panel_test", "", "", "1", host_ext, host_cb, host_cb, host_cb};

static BOOL keyed = YES;
@interface KeyWin : NSWindow
@property int downs, ups;
@end
@implementation KeyWin
- (BOOL)isKeyWindow { return keyed; }
- (void)keyDown:(NSEvent *)e { (void)e; ++_downs; }
- (void)keyUp:(NSEvent *)e { (void)e; ++_ups; }
@end

static const clap_plugin_t *P;
static const mx_panel_ext_t *X;
static KeyWin *W;
static NSView *V;
static size_t *st_len, *st_at;   /* a state written to a buffer and read back (the 0.20.0 block) */
static int64_t st_write(const clap_ostream_t *o, const void *d, uint64_t n) { memcpy((uint8_t *)o->ctx + *st_len, d, n); *st_len += n; return (int64_t)n; }
static int64_t st_read(const clap_istream_t *i, void *d, uint64_t n) { if (n > *st_len - *st_at) n = *st_len - *st_at; memcpy(d, (const uint8_t *)i->ctx + *st_at, n); *st_at += n; return (int64_t)n; }
static NSMutableArray *asked;   /* the rectangles the editor asks to have drawn again, while this is set (from the 0.18.0 block on) */
static IMP setNeeds;
/* the plug-in run for so many frames, as a host would */
static void play(uint32_t frames) {
   static float o[6][64], i[2][64];
   while (frames) {
      const uint32_t n = frames < 64 ? frames : 64;
      float *ob[3][2] = {{o[0], o[1]}, {o[2], o[3]}, {o[4], o[5]}}, *ib[2] = {i[0], i[1]};
      clap_audio_buffer_t out[3], in;
      memset(out, 0, sizeof out);
      memset(&in, 0, sizeof in);
      for (int b = 0; b < 3; ++b) { out[b].data32 = ob[b]; out[b].channel_count = 2; }
      in.data32 = ib;
      in.channel_count = 2;
      clap_event_transport_t tr;
      memset(&tr, 0, sizeof tr);
      tr.tempo = 120;
      tr.flags = CLAP_TRANSPORT_HAS_TEMPO;
      clap_process_t pr;
      memset(&pr, 0, sizeof pr);
      pr.frames_count = n;
      pr.steady_time = -1;
      pr.transport = &tr;
      pr.audio_outputs = out;
      pr.audio_outputs_count = 3;
      pr.audio_inputs = &in;
      pr.audio_inputs_count = 1;
      pr.in_events = &(clap_input_events_t){NULL, one ? one_size : in_size, one ? one_get : in_get};   /* `one` with the first frames */
      pr.out_events = &(clap_output_events_t){NULL, ev_push};
      P->process(P, &pr);
      one = NULL;
      frames -= n;
   }
}

static void pump(void) {
   CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, false);
   [V performSelector:NSSelectorFromString(@"tick:") withObject:nil];
}
static NSPoint at(CGFloat x, CGFloat y) { return [V convertPoint:NSMakePoint(x, y) toView:nil]; }
static NSEventModifierFlags mflags;   /* the modifiers of the mouse's and the scrolls' events */
static NSInteger mclicks = 1;          /* and the mouse's click count */
static void mouse(NSEventType t, CGFloat x, CGFloat y) {
   NSEvent *e = [NSEvent mouseEventWithType:t location:at(x, y) modifierFlags:mflags timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:mclicks pressure:1];
   if (t == NSEventTypeLeftMouseDown) [V mouseDown:e];
   else if (t == NSEventTypeLeftMouseDragged) [V mouseDragged:e];
   else [V mouseUp:e];
}
static void click(CGFloat x, CGFloat y) { mouse(NSEventTypeLeftMouseDown, x, y); mouse(NSEventTypeLeftMouseUp, x, y); pump(); }
static void drag(CGFloat x, CGFloat y, CGFloat dy) {
   mouse(NSEventTypeLeftMouseDown, x, y);
   for (int i = 1; i <= 6; ++i) mouse(NSEventTypeLeftMouseDragged, x, y + dy * i / 6);
   mouse(NSEventTypeLeftMouseUp, x, y + dy);
   pump();
}
/* a key as AppKit would send it: only the first responder sees it */
static void key(unsigned short code, BOOL down, NSEventModifierFlags m, BOOL again) {
   if (W.firstResponder != V) return;
   if (code == XK_SHIFT || code == XK_RSHIFT) {
      NSEvent *e = [NSEvent keyEventWithType:NSEventTypeFlagsChanged location:NSZeroPoint modifierFlags:m | (down ? NSEventModifierFlagShift : 0) timestamp:0
                                windowNumber:W.windowNumber context:nil characters:@"" charactersIgnoringModifiers:@"" isARepeat:NO keyCode:code];
      [V flagsChanged:e];
      return;
   }
   NSEvent *e = [NSEvent keyEventWithType:down ? NSEventTypeKeyDown : NSEventTypeKeyUp location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:W.windowNumber
                                  context:nil characters:@"x" charactersIgnoringModifiers:@"x" isARepeat:again keyCode:code];
   if (down) [V keyDown:e]; else [V keyUp:e];
}
static void kd(unsigned short c) { key(c, YES, 0, NO); pump(); }
static void ku(unsigned short c) { key(c, NO, 0, NO); pump(); }

static BOOL natural;
/* a trackpad's or wheel's scroll, dy what the fingers do, up positive */
static void sendScroll(CGFloat x, CGFloat y, int dy, BOOL trackpad) {
   CGEventRef ev = CGEventCreateScrollWheelEvent(NULL, trackpad ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine, 1, natural ? -dy : dy);
   CGEventSetIntegerValueField(ev, 137, natural);   /* isDirectionInvertedFromDevice; it has no public name */
   CGEventSetIntegerValueField(ev, kCGScrollWheelEventIsContinuous, trackpad);
   CGEventSetFlags(ev, (mflags & NSEventModifierFlagOption ? kCGEventFlagMaskAlternate : 0) | (mflags & NSEventModifierFlagControl ? kCGEventFlagMaskControl : 0));
   const NSPoint w = at(x, y);
   CGEventSetLocation(ev, CGPointMake(w.x, NSScreen.screens[0].frame.size.height - w.y));
   [V scrollWheel:[NSEvent eventWithCGEvent:ev]];
   CFRelease(ev);
}
static void scroll(CGFloat x, CGFloat y, int dy, BOOL trackpad) {
   sendScroll(x, y, dy, trackpad);
   pump();
}

static NSArray *kv(NSString *k) { return [V valueForKey:k]; }
static NSRect capOf(int b) { return [kv(@"caps")[b] rectValue]; }
static NSRect dialOf(int n) { return [kv(@"dials")[n] rectValue]; }
static NSRect ledOf(int l) { return [kv(@"ledRects")[l] rectValue]; }
static NSRect lcdRect(void) { return [[V valueForKey:@"lcdRect"] rectValue]; }
static NSPoint mid(NSRect r) { return NSMakePoint(NSMidX(r), NSMidY(r)); }

static NSBitmapImageRep *render(NSRect r) {
   [V setNeedsDisplay:YES];
   NSBitmapImageRep *rep = [V bitmapImageRepForCachingDisplayInRect:r];
   [V cacheDisplayInRect:r toBitmapImageRep:rep];
   return rep;
}
static uint64_t hashRect(NSRect r) {
   NSBitmapImageRep *rep = render(r);
   uint64_t h = 0xcbf29ce484222325ULL;
   for (NSInteger y = 0; y < rep.pixelsHigh; ++y)
      for (NSInteger x = 0; x < rep.pixelsWide * rep.bitsPerPixel / 8; ++x) h = (h ^ rep.bitmapData[y * rep.bytesPerRow + x]) * 0x100000001b3ULL;
   return h;
}
/* the colour sum at a natural point, from a render of the whole view */
static int lumAt(NSBitmapImageRep *rep, CGFloat x, CGFloat y) {
   const double sx = rep.pixelsWide / V.bounds.size.width, sy = rep.pixelsHigh / V.bounds.size.height;
   const unsigned char *q = rep.bitmapData + (NSInteger)(y * sy) * rep.bytesPerRow + (NSInteger)(x * sx) * rep.bitsPerPixel / 8;
   return q[0] + q[1] + q[2];
}
static void rgbAt(NSBitmapImageRep *rep, CGFloat x, CGFloat y, int c[3]) {
   const double sx = rep.pixelsWide / V.bounds.size.width, sy = rep.pixelsHigh / V.bounds.size.height;
   const unsigned char *q = rep.bitmapData + (NSInteger)(y * sy) * rep.bytesPerRow + (NSInteger)(x * sx) * rep.bitsPerPixel / 8;
   c[0] = q[0]; c[1] = q[1]; c[2] = q[2];
}
static BOOL amberAt(NSBitmapImageRep *rep, CGFloat x, CGFloat y) {
   int c[3];
   rgbAt(rep, x, y, c);
   return c[0] > 190 && c[1] > 100 && c[1] < 210 && c[2] < 100;
}
static int heldCount(void) { int n = 0; for (int b = 0; b < XB_COUNT; ++b) n += X->held(P, b); return n; }
static void noneHeld(const char *what) { for (int b = 0; b < XB_COUNT; ++b) CHECK(!X->held(P, b), "%s: button %d is held", what, b); }
static NSString *logText(void) {
   return [NSString stringWithContentsOfFile:[NSString stringWithFormat:@"%s/Library/Logs/Mono Extra.log", getenv("HOME")] encoding:NSUTF8StringEncoding error:nil];
}

int main(int argc, char **argv) {
   if (argc < 2) { printf("usage: panel_test bundle [snapshot dir]\n"); return 2; }
   const char *dir = argc > 2 ? argv[2] : NULL;
   char home[1024], cmd[2300];
   snprintf(home, sizeof home, "%s/mx_panel_test.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
   if (!mkdtemp(home)) { printf("FAIL mkdtemp\n"); return 1; }
   snprintf(cmd, sizeof cmd, "mkdir -p '%s/Library/Logs' '%s/Library/Application Support'", home, home);
   if (system(cmd) || setenv("HOME", home, 1)) { printf("FAIL the test's HOME\n"); return 1; }
   if (dir) { snprintf(cmd, sizeof cmd, "mkdir -p '%s'", dir); system(cmd); }
   [NSApplication sharedApplication];
   [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
   char path[1024];
   snprintf(path, sizeof path, "%s/Contents/MacOS/Mono Extra", argv[1]);
   void *lib = dlopen(path, RTLD_NOW);
   if (!lib) { printf("FAIL dlopen %s\n", dlerror()); return 1; }
   const clap_plugin_entry_t *entry = dlsym(lib, "clap_entry");
   if (!entry || !entry->init(path)) { printf("FAIL entry\n"); return 1; }
   const clap_plugin_factory_t *f = entry->get_factory(CLAP_PLUGIN_FACTORY_ID);
   P = f->create_plugin(f, &host, "works.reconstruction.monoextra");
   if (!P || !P->init(P)) { printf("FAIL create\n"); return 1; }
   X = P->get_extension(P, MX_PANEL_EXT);
   {   /* the plug-in's own start (0.6.0): 120.0 BPM, every track at LEVEL 127, where the unit's EMPTY RESET has 120.5 and 90 */
      static XPanel pn;
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.bpm == 120 && pn.g.main.tenth == 0, "the start's tempo: %d.%d", pn.g.main.bpm, pn.g.main.tenth);
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      int found = 0;
      for (uint32_t i = 0; i < pp->count(P); ++i) {
         clap_param_info_t info;
         double v = -1;
         if (!pp->get_info(P, i, &info) || strlen(info.name) != 7 || strcmp(info.name + 1, " LEVEL")) continue;
         ++found;
         CHECK(pp->get_value(P, info.id, &v) && v == 127 && info.default_value == 127, "%s: %g, default %g", info.name, v, info.default_value);
      }
      CHECK(found == 6, "%d track LEVELs", found);
   }
   const clap_plugin_gui_t *gui = P->get_extension(P, CLAP_EXT_GUI);
   if (!X || !gui) { printf("FAIL extensions\n"); return 1; }
   CHECK(gui->create(P, CLAP_WINDOW_API_COCOA, false), "gui create");
   uint32_t gw, gh;
   CHECK(gui->get_size(P, &gw, &gh) && gw == MX_GUI_W && gh == MX_GUI_H, "size %u x %u", gw, gh);
   W = [[KeyWin alloc] initWithContentRect:NSMakeRect(-6000, -6000, gw, gh) styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
   W.releasedWhenClosed = NO;
   clap_window_t cw = {CLAP_WINDOW_API_COCOA, {(__bridge void *)W.contentView}};
   CHECK(gui->set_parent(P, &cw) && gui->show(P), "parent/show");
   V = W.contentView.subviews.firstObject;
   if (!V) { printf("FAIL no view\n"); return 1; }
   CHECK(W.firstResponder == V, "the editor opens with the keys");
   CHECK([NSStringFromClass(V.class) hasPrefix:@"MonoExtraPanelView_0_25_0"], "class %s", NSStringFromClass(V.class).UTF8String);
   pump();

   /* ---- the layout: every button has a cap and a key, every cap is placed, nothing printed lies on a cap or a dial ---- */
   const NSRect all = NSMakeRect(0, 0, MX_GUI_W, MX_GUI_H);
   NSArray *caps = kv(@"caps"), *dials = kv(@"dials"), *leds = kv(@"ledRects"), *legs = kv(@"legends");
   CHECK((int)caps.count == XB_COUNT && (int)dials.count == XN_COUNT + 1 && (int)leds.count == XL_COUNT, "the rect lists: %d %d %d", (int)caps.count, (int)dials.count, (int)leds.count);
   for (int b = 0; b < XB_COUNT; ++b) {
      const NSRect r = capOf(b);
      CHECK(r.size.width > 10 && r.size.height > 10 && NSContainsRect(all, r), "button %d has no cap placed: %g %g %g %g", b, r.origin.x, r.origin.y, r.size.width, r.size.height);
      CHECK(*xk_label(b), "button %d has no computer key", b);
      for (int c = b + 1; c < XB_COUNT; ++c) CHECK(!NSIntersectsRect(r, capOf(c)), "caps %d and %d overlap", b, c);
   }
   for (int n = 0; n <= XN_COUNT; ++n) {
      const NSRect r = dialOf(n);
      CHECK(r.size.width > 10 && NSContainsRect(all, r), "knob %d not placed", n);
      for (int b = 0; b < XB_COUNT; ++b) CHECK(!NSIntersectsRect(r, capOf(b)), "knob %d lies on cap %d", n, b);
      for (int m = n + 1; m <= XN_COUNT; ++m) CHECK(!NSIntersectsRect(r, dialOf(m)), "knobs %d and %d overlap", n, m);
   }
   for (int l = 0; l < XL_COUNT; ++l) {
      const NSRect r = ledOf(l);
      CHECK(r.size.width > 4 && NSContainsRect(all, r), "LED %d not placed", l);
      for (int b = 0; b < XB_COUNT; ++b) CHECK(!NSIntersectsRect(r, capOf(b)), "LED %d lies on cap %d", l, b);
   }
   CHECK(NSContainsRect(all, lcdRect()) && lcdRect().size.width == 2 * lcdRect().size.height, "the LCD: %g x %g", lcdRect().size.width, lcdRect().size.height);
   CHECK(legs.count > 50, "%d legends", (int)legs.count);
   {  /* 0.18.2: the left column and the two keys under it start on one line: the keys, the version, and MASTER VOLUME's
         name with the knob over its middle (a legend's rectangle is a point wider than its text each side) */
      const CGFloat left = NSMinX(capOf(XB_TEMPO));
      CHECK(NSMinX(capOf(XB_FUNCTION)) == left && NSMinX(capOf(XB_KIT)) == left && NSMinX(capOf(XB_PATTERN)) == left && NSMinX([(NSValue *)[V valueForKey:@"aboutRect"] rectValue]) == left,
            "left edges: TEMPO %g, FUNCTION %g, KIT %g, PATTERN %g, the version %g", left, NSMinX(capOf(XB_FUNCTION)), NSMinX(capOf(XB_KIT)), NSMinX(capOf(XB_PATTERN)), NSMinX([(NSValue *)[V valueForKey:@"aboutRect"] rectValue]));
      int names = 0;
      for (NSUInteger i = 0; i < legs.count; ++i) {
         const NSRect r = [legs[i] rectValue];
         if (r.origin.x > 100 || r.origin.y < 100 || r.origin.y > 120) continue;   /* MASTER VOLUME, under its knob */
         ++names;
         CHECK(NSMinX(r) + 1 == left && fabs(NSMidX(r) - NSMidX(dialOf(XN_MASTER))) < 0.01, "MASTER VOLUME from %g (the keys from %g), its middle %g, the knob's %g", NSMinX(r) + 1, left, NSMidX(r), NSMidX(dialOf(XN_MASTER)));
         CHECK(fabs(NSMinY(r) - NSMaxY(dialOf(XN_MASTER)) - 4) < 0.01, "MASTER VOLUME's name %g under its dial (0.18.3: 4, as a DATA ENTRY knob's letter)", NSMinY(r) - NSMaxY(dialOf(XN_MASTER)));
      }
      CHECK(names == 1, "%d legends under the MASTER knob", names);
   }
   for (NSUInteger i = 0; i < legs.count; ++i) {
      const NSRect r = [legs[i] rectValue];
      CHECK(NSContainsRect(all, r), "legend %d outside the panel", (int)i);
      for (int b = 0; b < XB_COUNT; ++b) CHECK(!NSIntersectsRect(r, capOf(b)), "legend %d (%g,%g) lies on cap %d", (int)i, r.origin.x, r.origin.y, b);
      for (int n = 0; n <= XN_COUNT; ++n) CHECK(!NSIntersectsRect(r, dialOf(n)), "legend %d (%g,%g) lies on knob %d", (int)i, r.origin.x, r.origin.y, n);
      for (int l = 0; l < XL_COUNT; ++l) CHECK(!NSIntersectsRect(r, ledOf(l)), "legend %d (%g,%g) lies on LED %d", (int)i, r.origin.x, r.origin.y, l);
      CHECK(!NSIntersectsRect(r, lcdRect()), "legend %d lies on the LCD", (int)i);
      for (NSUInteger j = i + 1; j < legs.count; ++j) CHECK(!NSIntersectsRect(r, [legs[j] rectValue]), "legends %d and %d overlap", (int)i, (int)j);
   }

   /* ---- keys ---- */
   noneHeld("at the start");
   for (unsigned i = 0; i < sizeof xk_binds / sizeof *xk_binds; ++i) {
      const int b = xk_binds[i].button, code = xk_binds[i].code;
      kd((unsigned short)code);
      CHECK(X->held(P, b) && heldCount() == 1, "key %#x: button %d not held alone (%d held)", code, b, heldCount());
      ku((unsigned short)code);
      CHECK(!heldCount(), "key %#x: still held after the key-up", code);
   }
   {   /* a key that is not the panel's goes on, one that is does not */
      const int d0 = W.downs;
      kd(0x2B);   /* comma */
      CHECK(W.downs == d0 + 1, "an unbound key is not passed on");
      ku(0x2B);
      kd(XK_SPACE);   /* the host's transport (0.9.2) */
      CHECK(W.downs == d0 + 2 && !heldCount(), "Space is kept or presses something (%d held)", heldCount());
      ku(XK_SPACE);
      kd(XK_J);
      CHECK(W.downs == d0 + 2, "a bound key is passed on");
      ku(XK_J);
      key(XK_J, YES, NSEventModifierFlagCommand, NO);   /* Cmd + J */
      pump();
      CHECK(!heldCount() && W.downs == d0 + 3, "Cmd+J pressed something or was kept (%d held)", heldCount());
      key(XK_J, NO, NSEventModifierFlagCommand, NO);
      pump();
   }
   /* Shift is FUNCTION, and Shift + J holds both; Shift let go first, REC stays */
   key(XK_SHIFT, YES, 0, NO); pump();
   CHECK(X->held(P, XB_FUNCTION) && heldCount() == 1, "Shift does not hold FUNCTION");
   key(XK_J, YES, NSEventModifierFlagShift, NO); pump();
   CHECK(X->held(P, XB_FUNCTION) && X->held(P, XB_REC) && heldCount() == 2, "Shift+J");
   key(XK_SHIFT, NO, 0, NO); pump();
   CHECK(!X->held(P, XB_FUNCTION) && X->held(P, XB_REC), "Shift let go first: REC should stay");
   ku(XK_J);
   CHECK(!heldCount(), "REC after J up");
   /* two Shift keys: the flag stays while one is held */
   key(XK_SHIFT, YES, 0, NO); key(XK_RSHIFT, YES, NSEventModifierFlagShift, NO); pump();
   key(XK_SHIFT, NO, NSEventModifierFlagShift, NO); pump();
   CHECK(X->held(P, XB_FUNCTION), "FUNCTION let go with the other Shift still down");
   key(XK_RSHIFT, NO, 0, NO); pump();
   CHECK(!heldCount(), "both Shifts up");
   /* a repeat does nothing new */
   kd(XK_J); key(XK_J, YES, 0, YES); key(XK_J, YES, 0, YES); key(XK_J, YES, 0, NO); pump();
   ku(XK_J);
   CHECK(!heldCount(), "a repeated key-down held it twice");
   /* Escape lets go of everything, and the stale key-ups do nothing */
   kd(XK_J); kd(XK_K); kd(XK_1);
   CHECK(heldCount() == 3, "three held: %d", heldCount());
   kd(XK_ESCAPE);
   CHECK(!heldCount(), "Escape left %d held", heldCount());
   ku(XK_J); ku(XK_K); ku(XK_1); ku(XK_ESCAPE);
   CHECK(!heldCount(), "stale key-ups held something");
   kd(XK_J);
   CHECK(X->held(P, XB_REC), "a key after Escape");
   ku(XK_J);
   /* eight keys, then the window resigns key */
   { const unsigned short ks[8] = {XK_1, XK_2, XK_3, XK_4, XK_5, XK_6, XK_7, XK_8}; for (int i = 0; i < 8; ++i) kd(ks[i]); }
   CHECK(heldCount() == 8, "eight held: %d", heldCount());
   [NSNotificationCenter.defaultCenter postNotificationName:NSWindowDidResignKeyNotification object:W];
   pump();
   CHECK(!heldCount(), "resigning key left %d held", heldCount());
   { const unsigned short ks[8] = {XK_1, XK_2, XK_3, XK_4, XK_5, XK_6, XK_7, XK_8}; for (int i = 0; i < 8; ++i) ku(ks[i]); }
   /* the app deactivating, and losing first responder */
   kd(XK_K); kd(XK_L);
   [NSNotificationCenter.defaultCenter postNotificationName:NSApplicationDidResignActiveNotification object:NSApp];
   CHECK(!heldCount(), "the app deactivating left %d held", heldCount());
   kd(XK_K);
   [W makeFirstResponder:nil];
   CHECK(!heldCount(), "losing the keys left %d held", heldCount());
   CHECK([W makeFirstResponder:V] && W.firstResponder == V, "first responder back");
   /* a click takes the keys back */
   [W makeFirstResponder:nil];
   click(mid(dialOf(XN_LEVEL)).x, 20);
   CHECK(W.firstResponder == V, "a click takes the keys");

   /* ---- the mouse ---- */
   for (int b = 0; b < XB_COUNT; ++b) {
      const NSPoint c = mid(capOf(b));
      mouse(NSEventTypeLeftMouseDown, c.x, c.y);
      pump();
      CHECK(X->held(P, b) && heldCount() == 1, "mouse down on %d: %d held", b, heldCount());
      mouse(NSEventTypeLeftMouseUp, 5, 5);   /* the pointer is elsewhere by then */
      pump();
      CHECK(!heldCount(), "mouse up away from %d left it held", b);
   }
   {   /* the mouse and a key on one button: down while either holds it */
      const NSPoint c = mid(capOf(XB_PLAY));
      mouse(NSEventTypeLeftMouseDown, c.x, c.y); kd(XK_K); ku(XK_K);
      CHECK(X->held(P, XB_PLAY), "PLAY let go with the mouse still down");
      mouse(NSEventTypeLeftMouseUp, c.x, c.y); pump();
      CHECK(!heldCount(), "PLAY after the mouse is up");
   }
   {   /* a click on a legend or on nothing presses nothing and turns nothing */
      int turns0[XN_COUNT + 1];
      for (int n = 0; n <= XN_COUNT; ++n) turns0[n] = X->turns(P, n);
      for (NSUInteger i = 0; i < legs.count; ++i) {
         const NSPoint c = mid([legs[i] rectValue]);
         mouse(NSEventTypeLeftMouseDown, c.x, c.y);
         CHECK(!heldCount(), "a click on legend %d pressed a button", (int)i);
         mouse(NSEventTypeLeftMouseDragged, c.x, c.y - 30);
         mouse(NSEventTypeLeftMouseUp, c.x, c.y - 30);
      }
      click(8, 8);
      for (int n = 0; n <= XN_COUNT; ++n) CHECK(X->turns(P, n) == turns0[n], "legends turned knob %d", n);
   }

   /* ---- knobs ---- */
   static XPanel shownAt;   /* on AMP's page, where every DATA ENTRY knob is a number of 128 values: a short range turns slower (0.20.1) */
   X->panel(P, 0, &shownAt);
   X->button(P, XB_PAGE_SYN + 1, true); X->button(P, XB_PAGE_SYN + 1, false);
   for (int n = 0; n <= XN_COUNT; ++n) {
      const NSRect d = dialOf(n);
      const NSPoint c = mid(d);
      int t = X->turns(P, n);
      drag(c.x, c.y, -30);
      CHECK(X->turns(P, n) - t == 10, "knob %d dragged up 30: %+d", n, X->turns(P, n) - t);
      t = X->turns(P, n);
      drag(c.x, c.y, 30);
      CHECK(X->turns(P, n) - t == -10, "knob %d dragged down 30: %+d", n, X->turns(P, n) - t);
      t = X->turns(P, n);
      drag(c.x - 15, c.y + 10, -4);   /* a short one keeps its remainder: 4 points are a click and one more */
      CHECK(X->turns(P, n) - t == 1, "knob %d dragged 4: %+d", n, X->turns(P, n) - t);
      /* the knob's name: the nearest legend */
      NSRect name = NSZeroRect;
      double best = 1e9;
      for (NSUInteger i = 0; i < legs.count; ++i) {
         const NSRect r = [legs[i] rectValue];
         const double dist = hypot(NSMidX(r) - c.x, NSMidY(r) - c.y);
         if (fabs(NSMidX(r) - c.x) < 40 && dist < best) { best = dist; name = r; }
      }
      CHECK(best < 60, "knob %d has no name near it", n);
      int others[XN_COUNT + 1];
      for (int m = 0; m <= XN_COUNT; ++m) others[m] = X->turns(P, m);
      drag(NSMidX(name), NSMidY(name), -30);
      for (int m = 0; m <= XN_COUNT; ++m) CHECK(X->turns(P, m) == others[m], "a drag from knob %d's name turned knob %d", n, m);
      /* scrolling */
      t = X->turns(P, n);
      natural = NO; scroll(c.x, c.y, 16, YES);
      CHECK(X->turns(P, n) - t == 2, "knob %d scrolled up 16: %+d", n, X->turns(P, n) - t);
      natural = YES; scroll(c.x, c.y, 16, YES);
      CHECK(X->turns(P, n) - t == 4, "knob %d scrolled up 16 with natural scrolling: %+d", n, X->turns(P, n) - t);
      scroll(c.x, c.y, -8, YES);
      CHECK(X->turns(P, n) - t == 3, "knob %d scrolled down 8: %+d", n, X->turns(P, n) - t);
      natural = NO;
      scroll(NSMidX(name), NSMidY(name), 80, YES);
      CHECK(X->turns(P, n) - t == 3, "scrolling over knob %d's name turned it", n);
   }
   X->button(P, XB_PAGE_SYN + shownAt.g.main.page, true); X->button(P, XB_PAGE_SYN + shownAt.g.main.page, false);
   noneHeld("after the knobs");
   {   /* a knob held in the editor is one step of the host's undo, and a click that changes nothing tells it nothing (0.4.3) */
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_input_events_t in = {NULL, in_size, in_get};
      const clap_output_events_t out = {NULL, ev_push};
      static XPanel pn;
      const NSPoint c = mid(dialOf(XN_DATA_A));
      X->button(P, XB_PAGE_SYN + 1, true); X->button(P, XB_PAGE_SYN + 1, false);   /* AMP: A is ATK */
      X->panel(P, 0, &pn);
      CHECK(pn.g.has_main && pn.g.main.page == 1 && pn.g.cell[0].value < 9000, "AMP's ATK: page %d, %d", pn.g.main.page, pn.g.cell[0].value);
      pp->flush(P, &in, &out);
      begins = ends = values = 0;
      mouse(NSEventTypeLeftMouseDown, c.x, c.y);
      for (int i = 1; i <= 6; ++i) { mouse(NSEventTypeLeftMouseDragged, c.x, c.y - 5 * i); pp->flush(P, &in, &out); }
      CHECK(begins == 1 && !ends && values == 6, "a drag held: %d begins, %d ends, %d values", begins, ends, values);
      mouse(NSEventTypeLeftMouseUp, c.x, c.y - 30);
      pp->flush(P, &in, &out);
      CHECK(begins == 1 && ends == 1, "a drag let go: %d begins, %d ends", begins, ends);
      begins = ends = 0;
      natural = NO;
      /* Drive both events and the 0.3 s idle interval on the editor's test clock. Under Rosetta
         a real run-loop pass can itself take longer than the interval. */
      const double start = [[V valueForKey:@"tickNow"] doubleValue];
      void (^scrollTick)(double) = ^(double elapsed) {
         ((void (*)(id, SEL, double))objc_msgSend)(V, NSSelectorFromString(@"tickAt:"), start + elapsed);
      };
      sendScroll(c.x, c.y, 16, YES); pp->flush(P, &in, &out);
      scrollTick(0.20);
      sendScroll(c.x, c.y, 16, YES); pp->flush(P, &in, &out);
      scrollTick(0.49);   /* 0.29 s after the second event */
      pp->flush(P, &in, &out);
      CHECK(begins == 1 && !ends, "a scroll: %d begins, %d ends", begins, ends);
      scrollTick(0.51);
      pp->flush(P, &in, &out);
      CHECK(begins == 1 && ends == 1, "a scroll at rest: %d begins, %d ends", begins, ends);
      /* a lock dragged: one change */
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);   /* GRID RECORDING */
      X->button(P, XB_TRIG1, true);
      undoBegins = undoMade = undoCancels = 0;
      drag(c.x, c.y, -30);
      X->button(P, XB_TRIG1, false);
      CHECK(undoBegins == 1 && undoMade == 1 && !undoCancels, "a lock dragged: %d begins, %d made, %d cancelled", undoBegins, undoMade, undoCancels);
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);
      /* LFO1's PAGE: DEST's texts are read again only when PAGE moves, an entry every four clicks */
      X->button(P, XB_PAGE_SYN + 4, true); X->button(P, XB_PAGE_SYN + 4, false);
      P->on_main_thread(P);
      rescans = begins = ends = 0;
      for (int i = 0; i < 3; ++i) { const int t = X->turns(P, XN_DATA_A); drag(c.x, c.y, -8);   /* a list of nine: 7.8 points a click since 0.20.1 */ P->on_main_thread(P); pp->flush(P, &in, &out); CHECK(X->turns(P, XN_DATA_A) == t + 1, "PAGE's click %d: %+d", i, X->turns(P, XN_DATA_A) - t); }
      CHECK(!rescans && !begins, "three clicks of PAGE: %d text rescans, %d gestures", rescans, begins);
      drag(c.x, c.y, -8); P->on_main_thread(P);
      drag(c.x, c.y, -32); P->on_main_thread(P);
      CHECK(rescans >= 1 && rescans <= 2, "PAGE an entry up, then down: %d text rescans", rescans);
      /* and from the host: PAGE set to what it is makes no rescan, set anew one */
      clap_id page = CLAP_INVALID_ID;
      for (uint32_t i = 0; i < pp->count(P); ++i) { clap_param_info_t info; if (pp->get_info(P, i, &info) && !strcmp(info.name, "1 LFO1 PAGE")) page = info.id; }
      double v = -1;
      CHECK(page != CLAP_INVALID_ID && pp->get_value(P, page, &v), "no 1 LFO1 PAGE");
      for (int k = 0; k < 2; ++k) {
         const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, page, NULL, -1, -1, -1, -1, k ? (v < 8 ? v + 1 : v - 1) : v};
         const clap_input_events_t list = {NULL, one_size, one_get};
         one = &e.header;
         rescans = 0;
         pp->flush(P, &list, &out);
         P->on_main_thread(P);
         CHECK(rescans == k, "the host set PAGE %s: %d text rescans", k ? "anew" : "to what it was", rescans);
      }
      one = NULL;
      noneHeld("after the undo steps");
   }
   {   /* a click on a knob's dial, with a trig held, takes that parameter's lock off the step, or locks it at the kit's value; the trig stays (0.5.0, 0.10.0) */
      static XPanel pn;
      const NSPoint a = mid(dialOf(XN_DATA_A)), b = mid(dialOf(XN_DATA_A + 1));
      X->button(P, XB_PAGE_SYN + 1, true); X->button(P, XB_PAGE_SYN + 1, false);   /* AMP: ATK, HOLD */
      X->panel(P, 0, &pn);
      const int atk = pn.g.cell[0].value;
      click(a.x, a.y);
      X->panel(P, 0, &pn);
      CHECK(pn.g.cell[0].value == atk && !pn.g.cell[0].locked, "a click with no trig held: %d, was %d", pn.g.cell[0].value, atk);
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);   /* GRID RECORDING */
      X->button(P, XB_TRIG1 + 2, true);
      drag(a.x, a.y, -30); drag(b.x, b.y, -30);
      X->panel(P, 0, &pn);
      CHECK(pn.g.cell[0].locked && pn.g.cell[1].locked, "ATK and HOLD locked on step 3: %d %d", pn.g.cell[0].locked, pn.g.cell[1].locked);
      undoBegins = undoMade = undoCancels = 0;
      click(a.x, a.y);
      X->panel(P, 0, &pn);
      CHECK(!pn.g.cell[0].locked && pn.g.cell[0].value == atk && pn.g.cell[1].locked, "ATK's lock clicked off: %d (%d, was %d), HOLD %d", pn.g.cell[0].locked, pn.g.cell[0].value, atk, pn.g.cell[1].locked);
      CHECK(undoBegins == 1 && undoMade == 1 && !undoCancels, "the click: %d begins, %d undo steps, %d cancelled", undoBegins, undoMade, undoCancels);
      click(a.x, a.y);   /* 0.10.0, as the unit's knob pressed: one with no lock is locked at the kit's value */
      X->panel(P, 0, &pn);
      CHECK(pn.g.cell[0].locked && pn.g.cell[0].value == atk && undoMade == 2, "a click on a knob with no lock: locked %d at %d (kit %d), %d undo steps", pn.g.cell[0].locked, pn.g.cell[0].value, atk, undoMade);
      mouse(NSEventTypeLeftMouseDown, a.x, a.y); mouse(NSEventTypeLeftMouseDragged, a.x, a.y - 6); mouse(NSEventTypeLeftMouseDragged, a.x, a.y); mouse(NSEventTypeLeftMouseUp, a.x, a.y); pump();
      X->panel(P, 0, &pn);
      CHECK(pn.g.cell[0].locked, "a drag back to where it began is a turn: its lock stays");
      click(a.x, a.y);
      const NSPoint d = mid(dialOf(XN_DATA_A + 2));
      drag(d.x, d.y, -30);   /* DEC too */
      X->button(P, XB_TRIG1 + 2, false);
      X->button(P, XB_TRIG1 + 2, true);   /* a trig that is there goes at its release, unless a knob is turned or clicked */
      click(b.x, b.y);
      X->button(P, XB_TRIG1 + 2, false);
      X->button(P, XB_TRIG1 + 2, true);   /* the trig stayed, or its last lock would be gone with it */
      X->panel(P, 0, &pn);
      CHECK(!pn.g.cell[0].locked && !pn.g.cell[1].locked && pn.g.cell[2].locked, "step 3 again: ATK %d, HOLD %d, DEC %d", pn.g.cell[0].locked, pn.g.cell[1].locked, pn.g.cell[2].locked);
      X->button(P, XB_TRIG1 + 2, false);
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);
      noneHeld("after the lock clicks");
   }
   {   /* 0.6.0: the plug-in's own start, 120.0 BPM and every track at LEVEL 127; the beats of the bar under the tempo; the
          playhead over the trigs while recording; Esc lets go, else closes the editor */
      static XPanel pn;
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.beat == -1 && pn.play == -1, "stopped at %d.%d: beat %d, playhead %d", pn.g.main.bpm, pn.g.main.tenth, pn.g.main.beat, pn.play);
      CHECK(P->activate(P, 44100, 1, 4096), "activate");
      X->button(P, XB_PLAY, true); X->button(P, XB_PLAY, false);
      play(4096 + 22050 + 11025);   /* past the first beat, half the second: step 7 of 16ths */
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.beat == 1 && pn.play == -1, "playing: beat %d, playhead %d (not recording)", pn.g.main.beat, pn.play);
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);   /* GRID RECORDING while it plays */
      X->panel(P, 0, &pn);
      const int at = pn.play;
      CHECK(at >= 5 && at <= 7 && pn.g.main.rec, "GRID RECORDING: playhead on TRIG %d", at + 1);
      pump();
      if (at >= 0) {
         NSBitmapImageRep *rep = render(all);
         int c[3];
         const NSRect led = [kv(@"ledRects")[XL_TRIG1 + at] rectValue];
         rgbAt(rep, NSMidX(led), NSMidY(led), c);
         CHECK(c[0] > 200 && c[1] > 200 && c[2] > 200, "the playhead's LED is not white: %d %d %d", c[0], c[1], c[2]);
      }
      play(22050);
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.beat == 2 && pn.play >= 0 && pn.play != at, "a beat on: beat %d, playhead %d", pn.g.main.beat, pn.play);
      {  /* 0.17.2: the pattern two bars long and the keys showing the second while the first plays: the unit's running light
            there is red as a trig's; the editor has it blue */
         const int on = pn.play;
         X->button(P, XB_FUNCTION, true); X->button(P, XB_SCALE, true); X->button(P, XB_SCALE, false); X->button(P, XB_FUNCTION, false);   /* SCALE SETUP */
         X->button(P, XB_SCALE, true); X->button(P, XB_SCALE, false);   /* 32 steps */
         X->button(P, XB_NO, true); X->button(P, XB_NO, false);
         X->panel(P, 0, &pn);
         CHECK(pn.play == on && pn.play_far == -1, "two bars, the first shown: playhead %d, far %d", pn.play, pn.play_far);
         X->button(P, XB_SCALE, true); X->button(P, XB_SCALE, false);   /* the keys show the second bar */
         X->panel(P, 0, &pn);
         CHECK(pn.play == -1 && pn.play_far == on && pn.led[XL_TRIG1 + on] == 2 && pn.led[XL_SCALE1 + 1], "the second bar shown: playhead %d, far %d (the first bar's was %d), its LED %d", pn.play, pn.play_far, on, on >= 0 ? pn.led[XL_TRIG1 + on] : -1);
         pump();
         if (pn.play_far >= 0) {
            NSBitmapImageRep *rep = render(all);
            int c[3];
            const NSRect led = [kv(@"ledRects")[XL_TRIG1 + pn.play_far] rectValue];
            rgbAt(rep, NSMidX(led), NSMidY(led), c);
            CHECK(c[2] > 180 && c[2] > c[0] + 80 && c[1] < 200, "the far playhead's LED is not blue: %d %d %d", c[0], c[1], c[2]);
         }
         X->button(P, XB_SCALE, true); X->button(P, XB_SCALE, false);   /* the first bar again */
         X->button(P, XB_FUNCTION, true); X->button(P, XB_SCALE, true); X->button(P, XB_SCALE, false); X->button(P, XB_FUNCTION, false);
         X->button(P, XB_RIGHT, true); X->button(P, XB_RIGHT, false);
         X->button(P, XB_DOWN, true); X->button(P, XB_DOWN, false);   /* sixteen steps again */
         X->button(P, XB_NO, true); X->button(P, XB_NO, false);
         X->button(P, XB_SCALE, true); X->button(P, XB_SCALE, false);   /* one bar: there is no other to show */
         X->panel(P, 0, &pn);
         CHECK(pn.play == on && pn.play_far == -1, "one bar again: playhead %d, far %d", pn.play, pn.play_far);   /* with two, SCALE would have shown the second */
      }
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);
      X->button(P, XB_STOP, true); X->button(P, XB_STOP, false);
      play(4096);
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.beat == -1 && pn.play == -1, "stopped: beat %d, playhead %d", pn.g.main.beat, pn.play);
      P->deactivate(P);
      /* Esc goes through the editor's monitor, which sees it whatever has the keys */
      void (^esc)(NSEventModifierFlags) = ^(NSEventModifierFlags m) {
         [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:m timestamp:0 windowNumber:W.windowNumber context:nil characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:XK_ESCAPE]];
         pump();
      };
      hides = 0;
      kd(XK_J);
      CHECK(X->held(P, XB_REC), "J holds REC");
      esc(0);
      CHECK(!heldCount() && !hides, "Esc with REC held: %d held, %d closes", heldCount(), hides);
      ku(XK_J);
      esc(0);
      CHECK(hides == 1, "Esc with nothing held: %d closes", hides);
      esc(NSEventModifierFlagCommand);
      CHECK(hides == 1, "Cmd+Esc closed the editor");
      noneHeld("after Esc");
   }
   {   /* 0.7.0: each track's meter, right of its key and as tall, where the unit has MUTE; the tracks named T1..T6; a note on
          track 1 lights its meter alone, which falls when the track is silent; a click puts its clip lamps out */
      NSArray *meters = kv(@"meterRects");
      CHECK(meters.count == 6, "%d meters", (int)meters.count);
      for (int t = 0; t < (int)meters.count; ++t) {
         const NSRect m = [meters[t] rectValue], k = capOf(XB_TRACK1 + t);
         CHECK(m.origin.y == k.origin.y && m.size.height == k.size.height && m.origin.x > NSMaxX(k) && m.origin.x < NSMaxX(k) + 12 && m.size.width >= 12 && NSContainsRect(all, m),
               "meter %d at %g,%g %gx%g, its key at %g,%g %gx%g", t + 1, m.origin.x, m.origin.y, m.size.width, m.size.height, k.origin.x, k.origin.y, k.size.width, k.size.height);
         for (int b = 0; b < XB_COUNT; ++b) CHECK(!NSIntersectsRect(m, capOf(b)), "meter %d lies on cap %d", t + 1, b);
         for (int l = 0; l < XL_COUNT; ++l) CHECK(!NSIntersectsRect(m, ledOf(l)), "meter %d lies on LED %d", t + 1, l);
         for (NSUInteger i = 0; i < legs.count; ++i) CHECK(!NSIntersectsRect(m, [legs[i] rectValue]), "meter %d lies on legend %d", t + 1, (int)i);
      }
      int names = 0;
      for (NSUInteger i = 0; i < legs.count; ++i) {   /* by the track keys only their short names: no TRACK n, no MUTE */
         const NSRect r = [legs[i] rectValue];
         if (r.origin.x < 990 || r.origin.y > 290) continue;   /* 1040 until 0.18.0 and 0.18.1 moved the names left for the routing beside them */
         ++names;
         CHECK(r.origin.x < 1100 && r.size.width < 20, "legend %d at %g,%g, %g wide, by the track keys", (int)i, r.origin.x, r.origin.y, r.size.width);
      }
      CHECK(names == 6, "%d legends by the track keys", names);
      SEL tickSel = NSSelectorFromString(@"tickAt:");
      __block double clock = [[V valueForKey:@"tickNow"] doubleValue];
      void (^tick)(double) = ^(double dt) { clock += dt; ((void (*)(id, SEL, double))objc_msgSend)(V, tickSel, clock); };
      double (^lv)(int, int, int) = ^(int t, int c, int k) { return [kv(@"meterLevels")[2 * t + c][k] doubleValue]; };
      X->button(P, XB_TRACK1, true); X->button(P, XB_TRACK1, false);   /* track 1 has the keys */
      CHECK(P->activate(P, 44100, 1, 4096), "activate");
      tick(0.05);   /* what gathered before goes */
      const clap_event_note_t on = {{sizeof on, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 48, 1.0};
      one = &on.header;
      play(4096);
      tick(0.05);
      CHECK(lv(0, 0, 0) > 0.05 && lv(0, 1, 0) > 0.05 && lv(0, 0, 1) > 0.01 && lv(0, 0, 1) <= lv(0, 0, 0) && !lv(0, 0, 2), "track 1's meter: peak %g %g, RMS %g, clip %g", lv(0, 0, 0), lv(0, 1, 0), lv(0, 0, 1), lv(0, 0, 2));
      for (int t = 1; t < 6; ++t) for (int c = 0; c < 2; ++c) CHECK(lv(t, c, 0) < 1e-5 && lv(t, c, 1) < 1e-5, "track %d's meter: %g %g", t + 1, lv(t, c, 0), lv(t, c, 1));
      int (^colour)(int, int) = ^(int t, int red) {   /* the meter's green (or its clip lamps' red) pixels */
         NSBitmapImageRep *rep = render(all);
         const NSRect m = [meters[t] rectValue];
         int n = 0;
         for (CGFloat y = m.origin.y + (red ? 2 : 8); y < (red ? m.origin.y + 6 : NSMaxY(m) - 2); y += 1)
            for (CGFloat x = m.origin.x + 2; x < NSMaxX(m) - 2; x += 1) {
               int c[3];
               rgbAt(rep, x + 0.5, y + 0.5, c);
               n += red ? c[0] > 180 && c[1] < 120 : c[1] > 120 && c[1] > c[2] + 40;
            }
         return n;
      };
      void (^shot)(const char *) = ^(const char *name) {
         if (dir) [[render(all) representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%s/%s.png", dir, name] atomically:YES];
      };
      shot("meters_note");
      CHECK(colour(0, 0) > 20 && !colour(1, 0) && !colour(0, 1), "the meters drawn: track 1 %d green, track 2 %d, track 1's lamps %d red", colour(0, 0), colour(1, 0), colour(0, 1));
      const clap_event_note_t off = {{sizeof off, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_OFF, 0}, -1, 0, 0, 48, 0};
      one = &off.header;
      for (int i = 0; i < 80; ++i) { play(2205); tick(0.05); }   /* four seconds */
      CHECK(lv(0, 0, 0) < 0.001 && lv(0, 0, 1) < 0.001, "track 1's meter after the note: peak %g, RMS %g", lv(0, 0, 0), lv(0, 0, 1));
      /* DIST and VOL up, and echoes on top: the track's limiter at full scale lights the clip lamps, a click puts them out */
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_output_events_t out = {NULL, ev_push};
      void (^set)(BOOL) = ^(BOOL loud) {
         for (uint32_t i = 0; i < pp->count(P); ++i) {
            clap_param_info_t info;
            if (!pp->get_info(P, i, &info) || (strcmp(info.name, "1 AMP DIST") && strcmp(info.name, "1 AMP VOL") && strcmp(info.name, "1 EFX DSND") && strcmp(info.name, "1 EFX DFB"))) continue;
            const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, info.id, NULL, -1, -1, -1, -1, loud ? info.max_value : info.default_value};
            const clap_input_events_t list = {NULL, one_size, one_get};
            one = &e.header;
            pp->flush(P, &list, &out);
         }
         one = NULL;
      };
      set(YES);
      one = &on.header;
      for (int i = 0; i < 40; ++i) { play(2205); tick(0.05); }
      one = &off.header;
      play(64);
      set(NO);
      CHECK(lv(0, 0, 2) && lv(0, 1, 2) && colour(0, 1) >= 4 && !colour(1, 1), "full scale: clip %g %g, red %d, track 2's %d", lv(0, 0, 2), lv(0, 1, 2), colour(0, 1), colour(1, 1));
      shot("meters_clip");
      click(mid([meters[0] rectValue]).x, mid([meters[0] rectValue]).y);
      CHECK(!lv(0, 0, 2) && !lv(0, 1, 2) && !colour(0, 1), "clicked: clip %g %g, red %d", lv(0, 0, 2), lv(0, 1, 2), colour(0, 1));
      noneHeld("after the meters");
      P->deactivate(P);
   }

   {   /* 0.18.0: each track's row says where its sound comes from and where it goes (the user's): what the panel reports as
          the host's parameters move, and that the editor redraws the row at its next tick and paints what changed */
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_output_events_t out = {NULL, ev_push};
      static XPanel pn;
      double (^set)(const char *, const char *) = ^double(const char *name, const char *text) {   /* by the host; the value it had */
         for (uint32_t i = 0; i < pp->count(P); ++i) {
            clap_param_info_t info;
            double v = -1, was = -1;
            if (!pp->get_info(P, i, &info) || strcmp(info.name, name)) continue;
            pp->get_value(P, info.id, &was);
            if (!(text[0] == '=' ? (v = atof(text + 1), 1) : pp->text_to_value(P, info.id, text, &v))) { CHECK(0, "%s: no value %s", name, text); return was; }
            const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, info.id, NULL, -1, -1, -1, -1, v};
            const clap_input_events_t list = {NULL, one_size, one_get};
            one = &e.header;
            pp->flush(P, &list, &out);
            one = NULL;
            return was;
         }
         CHECK(0, "no parameter %s", name);
         return -1;
      };
      char nm[6][2][16];
      for (int t = 0; t < 6; ++t) { snprintf(nm[t][0], 16, "%d MACHINE", t + 1); snprintf(nm[t][1], 16, "%d INPUT", t + 1); }
      X->panel(P, 0, &pn);
      for (int t = 0; t < 6; ++t)   /* synth machines on AB, as a new instance has them */
         CHECK(!pn.route[t].in[0] && pn.route[t].from == -1 && pn.route[t].out == 1 && pn.route[t].mono == -1 && pn.route[t].channel == -1 && !pn.route[t].silent,
               "track %d at the start: in \"%s\" from %d, out %d, mono %d, channel %d, silent %d", t + 1, pn.route[t].in, pn.route[t].from, pn.route[t].out, pn.route[t].mono, pn.route[t].channel, pn.route[t].silent);
      double machine[6], input[6];
      for (int t = 0; t < 6; ++t) machine[t] = set(nm[t][0], "FX THRU");
      for (int t = 0; t < 6; ++t) input[t] = set(nm[t][1], "INP A+B");
      X->panel(P, 0, &pn);
      for (int t = 0; t < 6; ++t) CHECK(!strcmp(pn.route[t].in, "INP A+B") && pn.route[t].from == -1, "track %d: \"%s\" from %d", t + 1, pn.route[t].in, pn.route[t].from);
      for (int t = 0; t < 6; ++t) set(nm[t][1], "NEIBOR");
      X->panel(P, 0, &pn);
      static const int8_t hears[6] = {2, 0, 1, 2, 3, 4};   /* track 1 hears track 3, as on the unit; the others the one before */
      for (int t = 0; t < 6; ++t) CHECK(!strcmp(pn.route[t].in, "NEIBOR") && pn.route[t].from == hears[t], "track %d: \"%s\" from %d", t + 1, pn.route[t].in, pn.route[t].from);
      set("2 INPUT", "BUS CD");
      X->panel(P, 0, &pn);
      CHECK(!strcmp(pn.route[1].in, "BUS CD") && pn.route[1].from == -1, "track 2 on BUS CD: \"%s\" from %d", pn.route[1].in, pn.route[1].from);
      /* the row of the track changed asks to be drawn again at the tick, and shows EF bright where it was faint */
      setNeeds = class_getMethodImplementation([NSView class], @selector(setNeedsDisplayInRect:));
      class_addMethod(V.class, @selector(setNeedsDisplayInRect:), imp_implementationWithBlock(^(id v, NSRect r) {
         [asked addObject:[NSValue valueWithRect:r]];
         ((void (*)(id, SEL, NSRect))setNeeds)(v, @selector(setNeedsDisplayInRect:), r);
      }), method_getTypeEncoding(class_getInstanceMethod([NSView class], @selector(setNeedsDisplayInRect:))));
      SEL tickSel = NSSelectorFromString(@"tickAt:");
      void (^tick)(void) = ^{ ((void (*)(id, SEL, double))objc_msgSend)(V, tickSel, [[V valueForKey:@"tickNow"] doubleValue] + 0.02); };
      const NSRect row = [kv(@"routeRects")[1] rectValue];
      int (^bright)(void) = ^{   /* text-coloured pixels where the row's third bus is written */
         NSBitmapImageRep *rep = render(all);
         int n = 0;
         for (CGFloat y = NSMidY(row) + 2; y < NSMaxY(row) - 2; y += 0.5)
            for (CGFloat x = NSMinX(row) + 57; x < NSMinX(row) + 68; x += 0.5) n += lumAt(rep, x, y) > 520;   /* past the first two: a faint name is under 300 */
         return n;
      };
      tick();
      const int before = bright();
      asked = [NSMutableArray new];
      set("2 OUT EF", "ON");
      tick();
      BOOL redrawn = NO;
      for (NSValue *r in asked) redrawn |= NSContainsRect([r rectValue], row);
      asked = nil;
      X->panel(P, 0, &pn);
      const int after = bright();
      CHECK(pn.route[1].out == 5 && redrawn && !before && after > 6, "OUT EF on: out %d, the row asked to be redrawn %d, its EF %d pixels bright, before %d", pn.route[1].out, redrawn, after, before);
      set("2 OUT EF", "OFF");
      set("ROUTING", "6xMONO");
      X->panel(P, 0, &pn);
      for (int t = 0; t < 6; ++t) CHECK(pn.route[t].mono == t && pn.route[t].out == 1, "6xMONO, track %d: output %d, buses %d", t + 1, pn.route[t].mono, pn.route[t].out);
      set("ROUTING", "NORMAL");
      set("5 MACHINE", "GND GND");
      X->panel(P, 0, &pn);
      CHECK(pn.route[4].silent && !pn.route[4].in[0] && pn.route[4].from == -1 && pn.route[3].in[0] && !pn.route[3].silent, "GND GND: silent %d, in \"%s\"; track 4 silent %d", pn.route[4].silent, pn.route[4].in, pn.route[3].silent);
      X->button(P, XB_FUNCTION, true); X->button(P, XB_TRIGSEL, true); X->button(P, XB_TRIGSEL, false); X->button(P, XB_FUNCTION, false);   /* MIDI SEQ mode */
      X->panel(P, 0, &pn);
      for (int t = 0; t < 6; ++t)   /* the GLOBAL slot's channels 10-15 */
         CHECK(pn.route[t].channel == 9 + t && !pn.route[t].in[0] && !pn.route[t].out && pn.route[t].mono == -1, "MIDI SEQ mode, track %d: channel %d, in \"%s\", out %d", t + 1, pn.route[t].channel, pn.route[t].in, pn.route[t].out);
      X->button(P, XB_FUNCTION, true); X->button(P, XB_TRIGSEL, true); X->button(P, XB_TRIGSEL, false); X->button(P, XB_FUNCTION, false);
      X->panel(P, 0, &pn);
      CHECK(pn.route[0].channel == -1 && pn.route[0].out == 1, "MIDI SEQ mode left: channel %d, out %d", pn.route[0].channel, pn.route[0].out);
      char v[16];
      for (int t = 0; t < 6; ++t) { snprintf(v, sizeof v, "=%g", input[t]); set(nm[t][1], v); snprintf(v, sizeof v, "=%g", machine[t]); set(nm[t][0], v); }
      X->panel(P, 0, &pn);
      for (int t = 0; t < 6; ++t) CHECK(!pn.route[t].in[0] && pn.route[t].out == 1 && !pn.route[t].silent, "track %d put back: in \"%s\", out %d", t + 1, pn.route[t].in, pn.route[t].out);
      noneHeld("after the routes");
   }

   {   /* 0.19.0: the three LFOs' keys are taller than the other pages' and carry each LFO's graph, as Mono Track's tabs
          (the user's): the panel reports the LFOs of the track in focus as they run, and the key shows its LFO's wave */
      static XPanel pn;
      NSArray *graphs = kv(@"lfoRects");
      const NSRect syn = capOf(XB_PAGE_SYN);
      CHECK(graphs.count == 3, "%d graphs", (int)graphs.count);
      for (int l = 0; l < 3 && l < (int)graphs.count; ++l) {
         const NSRect k = capOf(XB_PAGE_SYN + 4 + l), g = [graphs[l] rectValue];
         CHECK(k.size.height >= 30 && k.size.height >= syn.size.height + 10 && k.size.width == syn.size.width && NSContainsRect(k, g) && g.size.width >= 40 && g.size.height >= 16,
               "LFO %d's key %gx%g (SYNTHESIS %gx%g), its graph %gx%g", l + 1, k.size.width, k.size.height, syn.size.width, syn.size.height, g.size.width, g.size.height);
      }
      CHECK(P->activate(P, 44100, 1, 4096), "activate");
      play(4096);
      X->panel(P, 0, &pn);
      const int32_t pos = pn.lfo[0].pos;
      const int wave = pn.lfo[0].wave;
      CHECK(pos >= 0 && pos <= 0x800000 && wave >= 0 && wave < 10 && pn.lfo[0].inc > 0 && pn.lfo[0].mode == 0, "LFO 1 at the start: place %d, step %d, wave %d, TRIG %d", pos, pn.lfo[0].inc, wave, pn.lfo[0].mode);
      play(8192);
      X->panel(P, 0, &pn);
      CHECK(pn.lfo[0].pos != pos, "LFO 1 does not run: still at %d", pn.lfo[0].pos);
      const NSRect g = [graphs[0] rectValue];
      int (^bright)(void) = ^{   /* pixels as bright as a wave drawn full */
         pump();
         NSBitmapImageRep *rep = render(all);
         int n = 0;
         for (CGFloat y = NSMinY(g); y < NSMaxY(g); y += 0.5) for (CGFloat x = NSMinX(g); x < NSMaxX(g); x += 0.5) n += lumAt(rep, x, y) > 560;
         return n;
      };
      const int faint = bright();   /* DPTH 0 and another page shown: the graph is faint */
      X->button(P, XB_PAGE_SYN + 4, true); X->button(P, XB_PAGE_SYN + 4, false);   /* LFO 1's page */
      X->turn(P, XN_DATA_A + 3, 4);    /* WAVE: a list, four clicks an entry */
      X->turn(P, XN_DATA_A + 7, 30);   /* DPTH */
      play(4096);
      X->panel(P, 0, &pn);
      const int full = bright();
      CHECK(pn.lfo[0].wave == wave + 1 && pn.lfo[0].depth == 30 && pn.lfo[1].wave == wave && pn.lfo[1].depth == 0, "WAVE and DPTH turned: LFO 1 wave %d depth %d, LFO 2 wave %d depth %d", pn.lfo[0].wave, pn.lfo[0].depth, pn.lfo[1].wave, pn.lfo[1].depth);
      CHECK(faint < 8 && full > 40, "LFO 1's graph on its key: %d bright pixels with DPTH 0, %d with its page shown and DPTH 30", faint, full);
      X->turn(P, XN_DATA_A + 7, -30);
      X->turn(P, XN_DATA_A + 3, -4);
      X->button(P, XB_PAGE_SYN, true); X->button(P, XB_PAGE_SYN, false);
      play(4096);
      X->panel(P, 0, &pn);
      CHECK(pn.lfo[0].wave == wave && pn.lfo[0].depth == 0, "put back: wave %d depth %d", pn.lfo[0].wave, pn.lfo[0].depth);
      P->deactivate(P);
      noneHeld("after the LFOs' keys");
   }

   {   /* 0.19.1: a TRIG key and its LED are asked for as one rectangle. Asked for apart in one frame, macOS 27 drew old pieces
          of the key's lock ring over the new picture (the user's video of step 21) */
      static XPanel pn;
      SEL tickSel = NSSelectorFromString(@"tickAt:");
      CHECK(P->activate(P, 44100, 1, 4096), "activate");
      X->button(P, XB_PLAY, true); X->button(P, XB_PLAY, false);
      play(4096);
      ((void (*)(id, SEL, double))objc_msgSend)(V, tickSel, [[V valueForKey:@"tickNow"] doubleValue] + 0.02);
      asked = [NSMutableArray new];
      for (int k = 0; k < 40; ++k) {   /* some steps on */
         play(1024);
         ((void (*)(id, SEL, double))objc_msgSend)(V, tickSel, [[V valueForKey:@"tickNow"] doubleValue] + 0.02);
      }
      kd(XK_Q); ku(XK_Q);   /* and a key pressed */
      ((void (*)(id, SEL, double))objc_msgSend)(V, tickSel, [[V valueForKey:@"tickNow"] doubleValue] + 0.02);
      NSArray *got = asked;
      asked = nil;
      int whole = 0, apart = 0;
      NSRect bad = NSZeroRect;
      for (NSValue *v in got)
         for (int i = 0; i < 16; ++i) {
            const NSRect r = [v rectValue], led = ledOf(XL_TRIG1 + i), ring = NSInsetRect(capOf(XB_TRIG1 + i), -7, -7);
            if (!NSIntersectsRect(r, led) && !NSIntersectsRect(r, ring)) continue;
            if (NSContainsRect(r, led) && NSContainsRect(r, ring)) ++whole; else { ++apart; bad = r; }
         }
      CHECK(whole >= 6 && !apart, "TRIG keys asked for whole %d times, in part %d (%g,%g %gx%g)", whole, apart, bad.origin.x, bad.origin.y, bad.size.width, bad.size.height);
      X->button(P, XB_STOP, true); X->button(P, XB_STOP, false);
      play(4096);
      X->panel(P, 0, &pn);
      CHECK(pn.play == -1 && pn.g.main.beat == -1, "stopped: beat %d", pn.g.main.beat);
      P->deactivate(P);
      noneHeld("after the TRIG keys' rectangles");
   }

   {   /* 0.20.0: the pin (the user's, as Mono Track's). An LFO's PAGE and DEST dragged from its LED onto a DATA ENTRY knob or
          its tile on the screen, for what the knob turns on the page shown; [ and ] turn the pages meanwhile; let go with no
          modifier the page stays, with Option the LFO's page is shown; a right-click takes it with no button held */
      static XPanel pn;
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_input_events_t in = {NULL, in_size, in_get};
      const clap_output_events_t out = {NULL, ev_push};
      clap_id ids[3][2] = {{CLAP_INVALID_ID, CLAP_INVALID_ID}, {CLAP_INVALID_ID, CLAP_INVALID_ID}, {CLAP_INVALID_ID, CLAP_INVALID_ID}};
      for (uint32_t i = 0; i < pp->count(P); ++i) {
         clap_param_info_t info;
         if (!pp->get_info(P, i, &info)) continue;
         for (int l = 0; l < 3; ++l)
            for (int k = 0; k < 2; ++k) {
               char name[32];
               snprintf(name, sizeof name, "1 LFO%d %s", l + 1, k ? "DEST" : "PAGE");
               if (!strcmp(info.name, name)) ids[l][k] = info.id;
            }
      }
      double (^val)(clap_id) = ^(clap_id id) { double v = -1; pp->get_value(P, id, &v); return v; };
      int (^pin)(void) = ^{ return ((int (*)(id, SEL))objc_msgSend)(V, NSSelectorFromString(@"pinNow")); };
      int (^over)(void) = ^{ return ((int (*)(id, SEL))objc_msgSend)(V, NSSelectorFromString(@"pinOver")); };
      void (^page)(int) = ^(int b) { X->button(P, XB_PAGE_SYN + b, true); X->button(P, XB_PAGE_SYN + b, false); pump(); };
      void (^other)(NSEventType, NSPoint) = ^(NSEventType t, NSPoint c) {   /* a right press, or the pointer moved with no button down */
         NSEvent *e = [NSEvent mouseEventWithType:t location:at(c.x, c.y) modifierFlags:mflags timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
         if (t == NSEventTypeRightMouseDown) [V rightMouseDown:e]; else [V mouseMoved:e];
         pump();
      };
      void (^esc)(void) = ^{
         [NSApp sendEvent:[NSEvent keyEventWithType:NSEventTypeKeyDown location:NSZeroPoint modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil characters:@"\x1b" charactersIgnoringModifiers:@"\x1b" isARepeat:NO keyCode:XK_ESCAPE]];
         pump();
      };
      NSArray *pins = kv(@"pinRects"), *tiles = kv(@"tileRects");
      CHECK(pins.count == 4 && tiles.count == 8 && ids[0][0] != CLAP_INVALID_ID && ids[2][1] != CLAP_INVALID_ID, "%d pin rectangles, %d tiles", (int)pins.count, (int)tiles.count);
      for (int l = 0; l < 3; ++l) CHECK(NSContainsRect([pins[l] rectValue], ledOf(XL_PAGE_SYN + 4 + l)), "LFO %d's pin is not at its LED", l + 1);
      for (int k = 0; k < 8; ++k) CHECK(!NSIntersectsRect([pins[3] rectValue], dialOf(XN_DATA_A + k)), "PTCH is on knob %c", 'A' + k);
      const NSPoint p0 = mid([pins[0] rectValue]), p1 = mid([pins[1] rectValue]), p2 = mid([pins[2] rectValue]), ptch = mid([pins[3] rectValue]), nowhere = {600, 20};
      const NSPoint dc = mid(dialOf(XN_DATA_A + 2)), da = mid(dialOf(XN_DATA_A)), db = mid(dialOf(XN_DATA_A + 1)), tf = mid([tiles[5] rectValue]);
      page(4);   /* LFO 1's page */
      const double was[2] = {val(ids[0][0]), val(ids[0][1])};
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.page == 4 && pin() == -1, "LFO 1's page: %d, pin %d", pn.g.main.page, pin());
      /* dragged from the LED: over a knob it is heard at once, and the host is told nothing yet */
      begins = ends = values = 0;
      mouse(NSEventTypeLeftMouseDown, p0.x, p0.y);
      CHECK(pin() == 0 && X->pin(P) == 0, "a press on LFO 1's LED: pin %d, the front end's %d", pin(), X->pin(P));
      mouse(NSEventTypeLeftMouseDragged, dc.x, dc.y);
      pp->flush(P, &in, &out);
      CHECK(over() == 2 && val(ids[0][0]) == 5 && val(ids[0][1]) == 2 && !begins && !values, "over knob C of LFO 1's page: over %d, PAGE %g DEST %g, %d gestures, %d values", over(), val(ids[0][0]), val(ids[0][1]), begins, values);
      /* [ while it is dragged: the page before, and the knob under it is that page's */
      kd(XK_LBRACKET); ku(XK_LBRACKET);
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.page == 3 && pin() == 0 && over() == 2 && val(ids[0][0]) == 4 && val(ids[0][1]) == 2, "[ pressed: page %d, pin %d over %d, PAGE %g DEST %g", pn.g.main.page, pin(), over(), val(ids[0][0]), val(ids[0][1]));
      kd(XK_RBRACKET); ku(XK_RBRACKET);
      kd(XK_LBRACKET); ku(XK_LBRACKET);
      X->panel(P, 0, &pn);
      CHECK(pn.g.main.page == 3 && val(ids[0][0]) == 4, "] and [: page %d, PAGE %g", pn.g.main.page, val(ids[0][0]));
      /* over nothing it is as it was; over a tile of the screen it is that tile's knob */
      mouse(NSEventTypeLeftMouseDragged, nowhere.x, nowhere.y);
      CHECK(over() == -1 && val(ids[0][0]) == was[0] && val(ids[0][1]) == was[1], "over nothing: over %d, PAGE %g DEST %g (were %g %g)", over(), val(ids[0][0]), val(ids[0][1]), was[0], was[1]);
      mouse(NSEventTypeLeftMouseDragged, ptch.x, ptch.y);
      CHECK(over() == 8 && val(ids[0][0]) == 0, "over PTCH: over %d, PAGE %g", over(), val(ids[0][0]));
      mouse(NSEventTypeLeftMouseDragged, tf.x, tf.y);
      CHECK(over() == 5 && val(ids[0][0]) == 4 && val(ids[0][1]) == 5, "over the screen's sixth tile: over %d, PAGE %g DEST %g", over(), val(ids[0][0]), val(ids[0][1]));
      {   /* the picture: a line from the LED and a frame on the knob, in the LFOs' colour */
         pump();
         NSBitmapImageRep *rep = render(all);
         const NSRect d = dialOf(XN_DATA_A + 5);
         int c[3], framed = 0;
         for (CGFloat x = NSMinX(d); x < NSMaxX(d); x += 0.5) { rgbAt(rep, x, NSMinY(d) - 3, c); framed += c[0] > 200 && c[1] < 190 && c[2] > 150; }
         CHECK(framed > 30, "the knob the pin points at has no frame: %d pixels", framed);
      }
      /* let go with no modifier: it stays there, the page stays, and the host hears of both as a knob's turn */
      mouse(NSEventTypeLeftMouseUp, tf.x, tf.y);
      pump();
      pp->flush(P, &in, &out);
      X->panel(P, 0, &pn);
      CHECK(pin() == -1 && X->pin(P) == -1 && val(ids[0][0]) == 4 && val(ids[0][1]) == 5 && pn.g.main.page == 3 && begins == 2 && ends == 2 && values >= 2,
            "let go on the tile: pin %d, PAGE %g DEST %g, page %d, %d begins %d ends %d values", pin(), val(ids[0][0]), val(ids[0][1]), pn.g.main.page, begins, ends, values);
      /* with Option: LFO 2's page is shown after */
      mouse(NSEventTypeLeftMouseDown, p1.x, p1.y);
      mouse(NSEventTypeLeftMouseDragged, da.x, da.y);
      mflags = NSEventModifierFlagOption;
      mouse(NSEventTypeLeftMouseUp, da.x, da.y);
      mflags = 0;
      pump();
      X->panel(P, 0, &pn);
      CHECK(pin() == -1 && val(ids[1][0]) == 4 && val(ids[1][1]) == 0 && pn.g.main.page == 5, "let go on knob A with Option: PAGE %g DEST %g, page %d", val(ids[1][0]), val(ids[1][1]), pn.g.main.page);
      /* let go on nothing, or Esc: as it was, and the host hears nothing */
      const double was3[2] = {val(ids[2][0]), val(ids[2][1])};
      pp->flush(P, &in, &out);
      begins = ends = values = 0;
      mouse(NSEventTypeLeftMouseDown, p2.x, p2.y);
      mouse(NSEventTypeLeftMouseDragged, db.x, db.y);
      CHECK(val(ids[2][0]) == 6 && val(ids[2][1]) == 1, "LFO 3 over knob B of LFO 2's page: PAGE %g DEST %g", val(ids[2][0]), val(ids[2][1]));
      mouse(NSEventTypeLeftMouseUp, nowhere.x, nowhere.y);
      pump();
      CHECK(pin() == -1 && val(ids[2][0]) == was3[0] && val(ids[2][1]) == was3[1], "let go on nothing: pin %d, PAGE %g DEST %g", pin(), val(ids[2][0]), val(ids[2][1]));
      mouse(NSEventTypeLeftMouseDown, p2.x, p2.y);
      mouse(NSEventTypeLeftMouseDragged, db.x, db.y);
      hides = 0;
      esc();
      mouse(NSEventTypeLeftMouseUp, db.x, db.y);
      pump();
      pp->flush(P, &in, &out);
      CHECK(pin() == -1 && !hides && val(ids[2][0]) == was3[0] && val(ids[2][1]) == was3[1] && !begins && !values, "Esc: pin %d, %d closes, PAGE %g DEST %g, %d gestures", pin(), hides, val(ids[2][0]), val(ids[2][1]), begins);
      /* a right-click takes it with no button held: it follows the pointer, a press on nothing does nothing, one on a knob
         drops it there; the next right-click puts one back */
      page(1);   /* AMP */
      other(NSEventTypeRightMouseDown, p2);
      CHECK(pin() == 2, "a right-click on LFO 3's LED: pin %d", pin());
      other(NSEventTypeMouseMoved, dc);
      CHECK(over() == 2 && val(ids[2][0]) == 2 && val(ids[2][1]) == 2, "the pointer on knob C of AMP: over %d, PAGE %g DEST %g", over(), val(ids[2][0]), val(ids[2][1]));
      click(nowhere.x, nowhere.y);
      CHECK(pin() == 2, "a press on nothing dropped it: pin %d", pin());
      other(NSEventTypeMouseMoved, dc);
      const int turned = X->turns(P, XN_DATA_A + 2);
      click(dc.x, dc.y);
      X->panel(P, 0, &pn);
      CHECK(pin() == -1 && val(ids[2][0]) == 2 && val(ids[2][1]) == 2 && pn.g.main.page == 1 && X->turns(P, XN_DATA_A + 2) == turned, "a press on knob C: pin %d, PAGE %g DEST %g, page %d", pin(), val(ids[2][0]), val(ids[2][1]), pn.g.main.page);
      other(NSEventTypeRightMouseDown, p0);
      other(NSEventTypeMouseMoved, da);
      CHECK(pin() == 0 && val(ids[0][0]) == 2 && val(ids[0][1]) == 0, "LFO 1 by a right-click, over knob A: pin %d, PAGE %g DEST %g", pin(), val(ids[0][0]), val(ids[0][1]));
      other(NSEventTypeRightMouseDown, nowhere);
      CHECK(pin() == -1 && val(ids[0][0]) == 4 && val(ids[0][1]) == 5, "a second right-click: pin %d, PAGE %g DEST %g", pin(), val(ids[0][0]), val(ids[0][1]));
      /* a knob the machine does not use takes no pin */
      page(0);
      X->panel(P, 0, &pn);
      if (pn.g.cell[0].kind == XGC_NONE) {
         mouse(NSEventTypeLeftMouseDown, p0.x, p0.y);
         mouse(NSEventTypeLeftMouseDragged, da.x, da.y);
         CHECK(pin() == 0 && over() == -1 && val(ids[0][0]) == 4, "over a knob not used: over %d, PAGE %g", over(), val(ids[0][0]));
         mouse(NSEventTypeLeftMouseUp, da.x, da.y);
         pump();
         CHECK(pin() == -1 && val(ids[0][0]) == 4 && val(ids[0][1]) == 5, "let go there: PAGE %g DEST %g", val(ids[0][0]), val(ids[0][1]));
      }
      /* with a trig held: the step's locks, and the kit's values stay */
      page(1);
      X->panel(P, 0, &pn);
      const BOOL recording = pn.g.main.rec != 0;   /* GRID RECORDING, as a block before may have left it */
      if (!recording) { X->button(P, XB_REC, true); X->button(P, XB_REC, false); }
      X->button(P, XB_TRIG1 + 6, true);
      mouse(NSEventTypeLeftMouseDown, p0.x, p0.y);
      mouse(NSEventTypeLeftMouseDragged, dc.x, dc.y);
      CHECK(over() == 2 && val(ids[0][0]) == 4, "a trig held, over knob C: over %d, PAGE %g", over(), val(ids[0][0]));
      mouse(NSEventTypeLeftMouseUp, dc.x, dc.y);
      pump();
      X->panel(P, 0, &pn);
      CHECK(val(ids[0][0]) == 4 && val(ids[0][1]) == 5 && (pn.pad[6].locks & 1 << 4), "let go with a trig held: PAGE %g DEST %g, step 7's locks %02x", val(ids[0][0]), val(ids[0][1]), pn.pad[6].locks);
      page(4);
      X->panel(P, 0, &pn);
      CHECK(pn.g.cell[0].locked && pn.g.cell[1].locked && !pn.g.cell[2].locked, "LFO 1's page with the trig held: PAGE locked %d, DEST %d, TRIG %d", pn.g.cell[0].locked, pn.g.cell[1].locked, pn.g.cell[2].locked);
      click(da.x, da.y);   /* a knob's click takes its lock off again */
      click(db.x, db.y);
      X->button(P, XB_TRIG1 + 6, false);
      X->button(P, XB_TRIG1 + 6, true); X->button(P, XB_TRIG1 + 6, false);   /* and the trig the press placed goes */
      X->panel(P, 0, &pn);
      CHECK(!pn.pad[6].trigs && !pn.pad[6].locks, "step 7 after: trigs %02x locks %02x", pn.pad[6].trigs, pn.pad[6].locks);
      if (!recording) { X->button(P, XB_REC, true); X->button(P, XB_REC, false); }
      /* a window open: no pin */
      X->button(P, XB_KIT, true); X->button(P, XB_KIT, false);
      mouse(NSEventTypeLeftMouseDown, p0.x, p0.y);
      CHECK(pin() == -1, "a pin with the KIT menu open: %d", pin());
      mouse(NSEventTypeLeftMouseUp, p0.x, p0.y);
      X->button(P, XB_NO, true); X->button(P, XB_NO, false);
      /* a state saved while it hovers has PAGE and DEST as they were; one loaded under it takes it away */
      {
         static uint8_t buf[1 << 22];
         static size_t len, at_;
         const clap_plugin_state_t *st = P->get_extension(P, CLAP_EXT_STATE);
         page(1);
         mouse(NSEventTypeLeftMouseDown, p0.x, p0.y);
         mouse(NSEventTypeLeftMouseDragged, da.x, da.y);
         CHECK(val(ids[0][0]) == 2 && val(ids[0][1]) == 0, "hovering before the save: PAGE %g DEST %g", val(ids[0][0]), val(ids[0][1]));
         len = at_ = 0;
         const clap_ostream_t os = {buf, st_write};
         const clap_istream_t is = {buf, st_read};
         st_len = &len; st_at = &at_;
         CHECK(st && st->save(P, &os), "save");
         mouse(NSEventTypeLeftMouseDragged, db.x, db.y);
         CHECK(st && st->load(P, &is), "load");
         P->on_main_thread(P);
         pump();
         CHECK(pin() == -1 && X->pin(P) == -1 && val(ids[0][0]) == 4 && val(ids[0][1]) == 5, "a state saved while it hovered, loaded under it: pin %d, PAGE %g DEST %g", pin(), val(ids[0][0]), val(ids[0][1]));
         mouse(NSEventTypeLeftMouseUp, db.x, db.y);
         pump();
         CHECK(val(ids[0][0]) == 4 && val(ids[0][1]) == 5, "after the button went: PAGE %g DEST %g", val(ids[0][0]), val(ids[0][1]));
      }
      /* as it began, for the blocks after */
      for (int l = 0; l < 3; ++l)
         for (int k = 0; k < 2; ++k) {
            clap_param_info_t info = {0};
            for (uint32_t i = 0; i < pp->count(P); ++i) if (pp->get_info(P, i, &info) && info.id == ids[l][k]) break;
            const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, ids[l][k], NULL, -1, -1, -1, -1, info.default_value};
            const clap_input_events_t list = {NULL, one_size, one_get};
            one = &e.header;
            pp->flush(P, &list, &out);
         }
      one = NULL;
      P->on_main_thread(P);
      page(0);
      noneHeld("after the pin");
   }

   {   /* 0.20.1: a knob of few values turns slower under the hand than the unit's encoder (the user's): its whole range takes
          at least 280 points of a drag, a value at most 36. A list of the main screen is four clicks an entry, ASSIGN's
          PAGE and DEST one. And a list's disc on the screen is at its new place in seven ticks */
      static XPanel pn;
      const NSPoint a = mid(dialOf(XN_DATA_A)), c = mid(dialOf(XN_DATA_A + 2)), d = mid(dialOf(XN_DATA_A + 3)), e = mid(dialOf(XN_DATA_A + 4)), h = mid(dialOf(XN_DATA_A + 7));
      int cl = 0;
      X->button(P, XB_PAGE_SYN + 4, true); X->button(P, XB_PAGE_SYN + 4, false);   /* LFO 1: PAGE DEST TRIG WAVE MULT SPD INTL DPTH */
      CHECK(X->knob_values(P, XN_DATA_A, &cl) == 9 && cl == 4, "PAGE: %d values, %d clicks", X->knob_values(P, XN_DATA_A, &cl), cl);
      CHECK(X->knob_values(P, XN_DATA_A + 2, &cl) == 5 && cl == 4, "TRIG: %d values, %d clicks", X->knob_values(P, XN_DATA_A + 2, &cl), cl);
      CHECK(X->knob_values(P, XN_DATA_A + 7, &cl) == 128 && cl == 1, "DPTH: %d values, %d clicks", X->knob_values(P, XN_DATA_A + 7, &cl), cl);
      CHECK(X->knob_values(P, XN_LEVEL, &cl) == 128 && X->knob_values(P, XN_MASTER, &cl) == 128, "LEVEL %d, MASTER %d", X->knob_values(P, XN_LEVEL, &cl), X->knob_values(P, XN_MASTER, &cl));
      int t0 = X->turns(P, XN_DATA_A + 2);
      drag(c.x, c.y, -12);   /* an entry's worth before: one click of four now */
      const int short_ = X->turns(P, XN_DATA_A + 2) - t0;
      X->turn(P, XN_DATA_A + 2, -short_);
      t0 = X->turns(P, XN_DATA_A + 2);
      drag(c.x, c.y, -36);   /* TRIG, five entries: 36 points an entry */
      X->panel(P, 0, &pn);
      const int entry = X->turns(P, XN_DATA_A + 2) - t0;
      drag(c.x, c.y, 36);
      CHECK(short_ == 1 && entry == 4 && X->turns(P, XN_DATA_A + 2) == t0, "TRIG dragged 12 points: %d clicks; 36: %d; back: %d", short_, entry, X->turns(P, XN_DATA_A + 2) - t0);
      t0 = X->turns(P, XN_DATA_A + 3);
      drag(d.x, d.y, -102);   /* WAVE, eleven: 280 / 11 points an entry */
      CHECK(X->turns(P, XN_DATA_A + 3) - t0 == 16, "WAVE dragged 102 points: %d clicks", X->turns(P, XN_DATA_A + 3) - t0);
      drag(d.x, d.y, 102);
      t0 = X->turns(P, XN_DATA_A + 2);
      natural = NO;
      scroll(c.x, c.y, 96, YES);   /* and a scroll the same: 24 points a click */
      CHECK(X->turns(P, XN_DATA_A + 2) - t0 == 4, "TRIG scrolled 96 points: %d clicks", X->turns(P, XN_DATA_A + 2) - t0);
      scroll(c.x, c.y, -96, YES);
      ((void (*)(id, SEL, double))objc_msgSend)(V, NSSelectorFromString(@"tickAt:"), [[V valueForKey:@"tickNow"] doubleValue] + 1);   /* the scroll rests */
      t0 = X->turns(P, XN_DATA_A + 7);
      drag(h.x, h.y, -30);   /* DPTH is as it was: three points a click */
      CHECK(X->turns(P, XN_DATA_A + 7) - t0 == 10, "DPTH dragged 30 points: %d clicks", X->turns(P, XN_DATA_A + 7) - t0);
      drag(h.x, h.y, 30);
      {   /* MULT's disc: a step of the list, and the picture is there in seven ticks (twelve before) */
         const double *turn = (const double *)((const char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_turn")));
         pump();
         const double from = turn[4];
         X->turn(P, XN_DATA_A + 4, 4);
         int ticks = 0;
         pump();
         X->panel(P, 0, &pn);
         const double to = pn.g.cell[4].pic_arg & 7;
         while (turn[4] != to && ticks < 40) { ((void (*)(id, SEL, double))objc_msgSend)(V, NSSelectorFromString(@"tickAt:"), [[V valueForKey:@"tickNow"] doubleValue] + 1 / 60.0); ++ticks; }
         CHECK(from != to && ticks >= 3 && ticks <= 8, "MULT's disc from %g to %g in %d ticks", from, to, ticks + 1);
         X->turn(P, XN_DATA_A + 4, -4);
         (void)e;
      }
      /* ASSIGN: PAGE and DEST go an entry a click on the unit, which was three points of a drag */
      X->button(P, XB_KIT, true); X->button(P, XB_KIT, false);
      X->button(P, XB_DOWN, true); X->button(P, XB_DOWN, false);
      X->button(P, XB_RIGHT, true); X->button(P, XB_RIGHT, false);
      X->button(P, XB_YES, true); X->button(P, XB_YES, false);
      const int np = X->knob_values(P, XN_DATA_A, &cl), cp = cl, nd = X->knob_values(P, XN_DATA_A + 1, &cl), cd = cl, na = X->knob_values(P, XN_DATA_A + 2, &cl), ca = cl;
      CHECK(np == 9 && cp == 1 && nd == 8 && cd == 1 && na == 128 && ca == 1, "ASSIGN: PAGE %d values %d clicks, DEST %d and %d, ADD %d and %d", np, cp, nd, cd, na, ca);
      t0 = X->turns(P, XN_DATA_A);
      drag(a.x, a.y, -30);
      const int under = X->turns(P, XN_DATA_A) - t0;
      drag(a.x, a.y, -64);   /* 280 / 9 points an entry */
      CHECK(!under && X->turns(P, XN_DATA_A) - t0 == 2, "ASSIGN's PAGE dragged 30 points: %d clicks; 64: %d", under, X->turns(P, XN_DATA_A) - t0);
      X->turn(P, XN_DATA_A, -2);
      for (int i = 0; i < 6; ++i) { X->button(P, XB_RIGHT, true); X->button(P, XB_RIGHT, false); }   /* the KEY tab: D and H are the filter's switches */
      const int ns = X->knob_values(P, XN_DATA_A + 3, &cl);
      t0 = X->turns(P, XN_DATA_A + 3);
      drag(d.x, d.y, -36);   /* a switch: 36 points to the other side, four clicks */
      CHECK(ns == 2 && cl == 4 && X->turns(P, XN_DATA_A + 3) - t0 == 4, "ASSIGN's HPF: %d values %d clicks, dragged 36 points: %d clicks", ns, cl, X->turns(P, XN_DATA_A + 3) - t0);
      drag(d.x, d.y, 36);
      bool closed = false;
      for (int i = 0; i < 3 && !closed; ++i) {   /* EXIT/NO until no window is left, and not once more: on the main screen it is a key of its own */
         X->button(P, XB_NO, true); X->button(P, XB_NO, false);
         closed = X->pin_take(P, 0);   /* no pin while a window is open */
         X->pin_end(P, false, false);
      }
      CHECK(closed, "the windows are not closed");
      X->button(P, XB_PAGE_SYN, true); X->button(P, XB_PAGE_SYN, false);
      CHECK(P->activate(P, 44100, 1, 4096), "activate");   /* what the turns asked of the audio thread is taken: sixty-four such can wait, and PLAY is one */
      play(4096);
      P->deactivate(P);
      noneHeld("after the short ranges");
   }

   {   /* 0.20.2: a twist belongs to the step it made locks on when it began (the user's, as Mono Track's editor): the trig let
          go under a drag or a scroll, the rest of it does nothing, and so the other way round */
      static XPanel pn;
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      clap_id atk = CLAP_INVALID_ID;
      for (uint32_t i = 0; i < pp->count(P); ++i) { clap_param_info_t info; if (pp->get_info(P, i, &info) && !strcmp(info.name, "1 AMP ATK")) atk = info.id; }
      double (^val)(void) = ^{ double v = -1; pp->get_value(P, atk, &v); return v; };
      void (^fingers)(int, int, int) = ^(int dy, int phase, int glide) {   /* a trackpad's scroll event over knob A: its phase (1 began, 2 changed, 4 ended) or its glide's (1 begin, 2 continue, 3 end) */
         CGEventRef ev = CGEventCreateScrollWheelEvent(NULL, kCGScrollEventUnitPixel, 1, dy);
         CGEventSetIntegerValueField(ev, kCGScrollWheelEventIsContinuous, 1);
         CGEventSetIntegerValueField(ev, kCGScrollWheelEventScrollPhase, phase);
         CGEventSetIntegerValueField(ev, kCGScrollWheelEventMomentumPhase, glide);
         CGEventSetFlags(ev, 0);
         const NSPoint w = at(mid(dialOf(XN_DATA_A)).x, mid(dialOf(XN_DATA_A)).y);
         CGEventSetLocation(ev, CGPointMake(w.x, NSScreen.screens[0].frame.size.height - w.y));
         [V scrollWheel:[NSEvent eventWithCGEvent:ev]];
         CFRelease(ev);
         pump();
      };
      const NSPoint a = mid(dialOf(XN_DATA_A));
      X->button(P, XB_PAGE_SYN + 1, true); X->button(P, XB_PAGE_SYN + 1, false);   /* AMP: knob A is ATK */
      X->panel(P, 0, &pn);
      const BOOL recording = pn.g.main.rec != 0;
      if (!recording) { X->button(P, XB_REC, true); X->button(P, XB_REC, false); }   /* GRID RECORDING */
      natural = NO;
      const double kit = val();
      CHECK(atk != CLAP_INVALID_ID && X->lock_step(P) == -1, "no 1 AMP ATK, or a step held: %d", X->lock_step(P));
      /* a drag begun with the trig held: the key let go, it turns nothing more, and its release is no click */
      X->button(P, XB_TRIG1 + 5, true);
      CHECK(X->lock_step(P) == 5, "TRIG 6 held: step %d", X->lock_step(P));
      mouse(NSEventTypeLeftMouseDown, a.x, a.y);
      mouse(NSEventTypeLeftMouseDragged, a.x, a.y - 15);
      X->panel(P, 0, &pn);
      const int locked = pn.g.cell[0].locked, value = pn.g.cell[0].value;
      X->button(P, XB_TRIG1 + 5, false);
      int t0 = X->turns(P, XN_DATA_A);
      mouse(NSEventTypeLeftMouseDragged, a.x, a.y - 45);
      mouse(NSEventTypeLeftMouseDragged, a.x, a.y - 75);
      mouse(NSEventTypeLeftMouseUp, a.x, a.y - 75);
      pump();
      CHECK(locked && value != (int)(kit * 100) && X->turns(P, XN_DATA_A) == t0 && val() == kit, "a drag with the trig let go under it: locked %d at %d, then %d clicks, ATK %g (the kit's %g)", locked, value, X->turns(P, XN_DATA_A) - t0, val(), kit);
      /* a drag begun on the kit's value: a trig held under it, no lock is made */
      mouse(NSEventTypeLeftMouseDown, a.x, a.y);
      mouse(NSEventTypeLeftMouseDragged, a.x, a.y - 9);
      const double moved = val();
      X->button(P, XB_TRIG1 + 7, true);
      t0 = X->turns(P, XN_DATA_A);
      mouse(NSEventTypeLeftMouseDragged, a.x, a.y - 60);
      mouse(NSEventTypeLeftMouseUp, a.x, a.y - 60);
      pump();
      X->panel(P, 0, &pn);
      CHECK(moved == kit + 3 && X->turns(P, XN_DATA_A) == t0 && !pn.g.cell[0].locked && val() == moved, "a drag with a trig held under it: ATK %g then %g, %d clicks, step 8 locked %d", moved, val(), X->turns(P, XN_DATA_A) - t0, pn.g.cell[0].locked);
      X->button(P, XB_TRIG1 + 7, false);
      X->button(P, XB_TRIG1 + 7, true); X->button(P, XB_TRIG1 + 7, false);   /* the trig the press placed goes */
      /* a trackpad's scroll the same: the fingers lifted, the trig let go, its glide turns nothing; the next scroll is the kit's */
      X->button(P, XB_TRIG1 + 5, true);
      fingers(0, 1, 0);    /* began */
      fingers(16, 2, 0);   /* changed */
      X->panel(P, 0, &pn);
      const int scrolled = pn.g.cell[0].value;
      fingers(0, 4, 0);    /* ended: the glide follows */
      X->button(P, XB_TRIG1 + 5, false);
      t0 = X->turns(P, XN_DATA_A);
      fingers(40, 0, 1);
      fingers(40, 0, 2);
      fingers(0, 0, 3);
      CHECK(scrolled == value + 200 && X->turns(P, XN_DATA_A) == t0 && val() == moved, "a scroll's glide with the trig let go under it: the lock %d (was %d), then %d clicks, ATK %g", scrolled, value, X->turns(P, XN_DATA_A) - t0, val());
      fingers(0, 1, 0);
      fingers(16, 2, 0);
      CHECK(X->turns(P, XN_DATA_A) == t0 + 2 && val() == moved + 2, "the next scroll: %d clicks, ATK %g", X->turns(P, XN_DATA_A) - t0, val());
      X->button(P, XB_TRIG1 + 7, true);
      t0 = X->turns(P, XN_DATA_A);
      fingers(40, 2, 0);
      fingers(0, 4, 0);
      fingers(40, 0, 1);
      X->panel(P, 0, &pn);
      CHECK(X->turns(P, XN_DATA_A) == t0 && !pn.g.cell[0].locked, "that scroll with a trig held under it: %d clicks, step 8 locked %d", X->turns(P, XN_DATA_A) - t0, pn.g.cell[0].locked);
      X->button(P, XB_TRIG1 + 7, false);
      X->button(P, XB_TRIG1 + 7, true); X->button(P, XB_TRIG1 + 7, false);
      /* as it began: the lock off by a click (the trig stays), then the trig by a press */
      X->button(P, XB_TRIG1 + 5, true);
      click(a.x, a.y);
      X->button(P, XB_TRIG1 + 5, false);
      X->button(P, XB_TRIG1 + 5, true); X->button(P, XB_TRIG1 + 5, false);
      X->turn(P, XN_DATA_A, (int)(kit - val()));
      X->panel(P, 0, &pn);
      CHECK(val() == kit && !pn.pad[5].trigs && !pn.pad[5].locks && !pn.pad[7].trigs && !pn.pad[7].locks, "after: ATK %g, step 6 %02x %02x, step 8 %02x %02x", val(), pn.pad[5].trigs, pn.pad[5].locks, pn.pad[7].trigs, pn.pad[7].locks);
      if (!recording) { X->button(P, XB_REC, true); X->button(P, XB_REC, false); }
      X->button(P, XB_PAGE_SYN, true); X->button(P, XB_PAGE_SYN, false);
      CHECK(P->activate(P, 44100, 1, 4096), "activate");   /* what the turns asked of the audio thread is taken */
      play(4096);
      P->deactivate(P);
      fingers(0, 1, 0);    /* another scroll begins with nothing held: the blocks after scroll as before */
      fingers(0, 4, 0);
      ((void (*)(id, SEL, double))objc_msgSend)(V, NSSelectorFromString(@"tickAt:"), [[V valueForKey:@"tickNow"] doubleValue] + 1);   /* and rests */
      noneHeld("after the twists");
   }

   {   /* 0.8.0: Option turns a knob five times finer, by a drag or a scroll; a double click puts what it turns back to its
          default, as one gesture, but not while a trig is held (its first click took the lock off) */
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      const clap_input_events_t in = {NULL, in_size, in_get};
      const clap_output_events_t out = {NULL, ev_push};
      static XPanel pn;
      clap_param_info_t atk, lvl;
      memset(&atk, 0, sizeof atk);
      memset(&lvl, 0, sizeof lvl);
      for (uint32_t i = 0; i < pp->count(P); ++i) {
         clap_param_info_t info;
         if (!pp->get_info(P, i, &info)) continue;
         if (!strcmp(info.name, "1 AMP ATK")) atk = info;
         if (!strcmp(info.name, "1 LEVEL")) lvl = info;
      }
      CHECK(atk.name[0] && lvl.name[0], "no 1 AMP ATK or 1 LEVEL");
      double (^val)(clap_id) = ^(clap_id id) { double v = -1; pp->get_value(P, id, &v); return v; };
      void (^rest)(void) = ^{   /* a scroll's hold ends a second later on the editor's clock */
         ((void (*)(id, SEL, double))objc_msgSend)(V, NSSelectorFromString(@"tickAt:"), [[V valueForKey:@"tickNow"] doubleValue] + 1);
         pp->flush(P, &in, &out);
      };
      void (^twice)(NSPoint) = ^(NSPoint c) {
         mouse(NSEventTypeLeftMouseDown, c.x, c.y); mouse(NSEventTypeLeftMouseUp, c.x, c.y);
         mclicks = 2;
         mouse(NSEventTypeLeftMouseDown, c.x, c.y); mouse(NSEventTypeLeftMouseUp, c.x, c.y);
         mclicks = 1;
         pump();
      };
      X->panel(P, 0, &pn);
      if (pn.g.main.rec) { X->button(P, XB_REC, true); X->button(P, XB_REC, false); }   /* GRID RECORDING off (Esc's test let REC go) */
      const int master = pn.knob[XN_MASTER];
      X->button(P, XB_TRACK1, true); X->button(P, XB_TRACK1, false);
      X->button(P, XB_PAGE_SYN + 1, true); X->button(P, XB_PAGE_SYN + 1, false);   /* AMP: A is ATK */
      const NSPoint a = mid(dialOf(XN_DATA_A)), l = mid(dialOf(XN_LEVEL)), m = mid(dialOf(XN_MASTER));
      int turned[4], t0 = X->turns(P, XN_DATA_A);
      drag(a.x, a.y, -30);
      turned[0] = X->turns(P, XN_DATA_A) - t0;
      mflags = NSEventModifierFlagOption;
      drag(a.x, a.y, -30);
      turned[1] = X->turns(P, XN_DATA_A) - t0 - turned[0];
      natural = NO;
      t0 = X->turns(P, XN_DATA_A);
      scroll(a.x, a.y, 40, YES);
      turned[2] = X->turns(P, XN_DATA_A) - t0;
      mflags = 0;
      scroll(a.x, a.y, 40, YES);
      turned[3] = X->turns(P, XN_DATA_A) - t0 - turned[2];
      CHECK(turned[0] == 10 && turned[1] == 2 && turned[2] == 1 && turned[3] == 5, "30 points dragged: %d clicks, with Option %d; 40 scrolled with Option %d, without %d", turned[0], turned[1], turned[2], turned[3]);
      rest();
      {  /* 0.15.0: Control is the unit's knob pressed while it turns: seven clicks a click */
         mflags = NSEventModifierFlagControl;
         t0 = X->turns(P, XN_DATA_A);
         drag(a.x, a.y, -30);
         const int dragged = X->turns(P, XN_DATA_A) - t0;
         scroll(a.x, a.y, 40, YES);
         const int scrolled = X->turns(P, XN_DATA_A) - t0 - dragged;
         mflags = 0;
         CHECK(dragged == 70 && scrolled == 35, "with Control 30 points dragged: %d clicks, 40 scrolled %d", dragged, scrolled);
         rest();
      }
      CHECK(val(atk.id) != atk.default_value, "ATK %g is at its default before the double click", val(atk.id));
      begins = ends = 0;
      twice(a);
      pp->flush(P, &in, &out);
      CHECK(val(atk.id) == atk.default_value && begins == 1 && ends == 1, "a double click on ATK: %g (default %g), %d begins, %d ends", val(atk.id), atk.default_value, begins, ends);
      drag(l.x, l.y, 30);   /* LEVEL down */
      drag(m.x, m.y, 30);   /* MASTER VOLUME down */
      X->panel(P, 0, &pn);
      CHECK(val(lvl.id) < 127 && pn.knob[XN_MASTER] < 127, "LEVEL %g, MASTER %d turned down", val(lvl.id), pn.knob[XN_MASTER]);
      twice(l);
      twice(m);
      X->panel(P, 0, &pn);
      CHECK(val(lvl.id) == lvl.default_value && lvl.default_value == 127 && pn.knob[XN_MASTER] == 127, "a double click: LEVEL %g, MASTER %d", val(lvl.id), pn.knob[XN_MASTER]);
      /* a trig held: its lock goes, the kit's value stays */
      drag(a.x, a.y, -30);
      const double kit = val(atk.id);
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);   /* GRID RECORDING */
      X->button(P, XB_TRIG1 + 4, true);
      drag(a.x, a.y, -15);
      X->panel(P, 0, &pn);
      CHECK(pn.g.cell[0].locked, "no lock on step 5");
      twice(a);
      X->panel(P, 0, &pn);
      CHECK(!pn.g.cell[0].locked && val(atk.id) == kit, "a double click with a trig held: locked %d, ATK %g (was %g)", pn.g.cell[0].locked, val(atk.id), kit);
      X->button(P, XB_TRIG1 + 4, false);
      X->button(P, XB_REC, true); X->button(P, XB_REC, false);
      twice(a);
      X->turn(P, XN_MASTER, master - 127);
      noneHeld("after the double clicks");
   }

   {   /* 0.9.0: what each TRIG key stands for, written on it and under it: the steps of the page (trigs, locks, notes, the
          step playing), in ARPEGGIATOR the rhythm's steps, in MUTE the tracks, with a BANK key held the patterns, in SCALE
          SETUP the lengths */
      static XPanel pn;
      void (^press)(int) = ^(int b) { X->button(P, b, true); X->button(P, b, false); };
      void (^withFn)(int) = ^(int b) { X->button(P, XB_FUNCTION, true); press(b); X->button(P, XB_FUNCTION, false); };
      void (^shot)(const char *) = ^(const char *name) {
         pump();
         if (dir) [[render(all) representationUsingType:NSBitmapImageFileTypePNG properties:@{}] writeToFile:[NSString stringWithFormat:@"%s/%s.png", dir, name] atomically:YES];
      };
      X->panel(P, 0, &pn);
      if (pn.g.main.rec) press(XB_REC);
      press(XB_TRACK1);
      press(XB_PAGE_SYN + 1);   /* AMP */
      X->panel(P, 0, &pn);
      for (int i = 0; i < 16; ++i) {
         char want[4];
         snprintf(want, sizeof want, "%d", i + 1);
         CHECK(pn.pad[i].kind == XT_STEP && !strcmp(pn.pad[i].label, want) && !(pn.pad[i].flags & XTF_DIM), "TRIG %d: kind %d, label %s, flags %d", i + 1, pn.pad[i].kind, pn.pad[i].label, pn.pad[i].flags);
      }
      CHECK(!pn.pad[9].trigs && !pn.pad[9].locks && !pn.pad[9].text[0], "step 10 before: trigs %d, locks %d, %s", pn.pad[9].trigs, pn.pad[9].locks, pn.pad[9].text);
      press(XB_REC);   /* GRID RECORDING: step 10 a trig with a lock of AMP's, step 12 a NOTE OFF */
      X->button(P, XB_TRIG1 + 9, true); X->turn(P, XN_DATA_A, 5); X->button(P, XB_TRIG1 + 9, false);
      withFn(XB_TRIG1 + 11);
      X->panel(P, 0, &pn);
      CHECK((pn.pad[9].trigs & 7) && pn.pad[9].locks == 2 && (pn.pad[11].trigs & 8) && !pn.pad[13].trigs, "step 10: trigs %#x locks %#x; step 12: %#x; step 14: %#x", pn.pad[9].trigs, pn.pad[9].locks, pn.pad[11].trigs, pn.pad[13].trigs);
      pump();
      {
         NSBitmapImageRep *rep = render(all);
         const NSRect k = capOf(XB_TRIG1 + 9), o = capOf(XB_TRIG1 + 11);
         int red[3], amber[3], yellow[3];
         int bit = 0;
         while (bit < 2 && !(pn.pad[9].trigs >> bit & 1)) ++bit;   /* the trig TRIG SELECT put there */
         /* the ring round a key, 23.5 from its middle: the trigs at the bottom (AMP at 208 degrees from twelve o'clock, FILT 180,
            LFO 152), the locks at the top (AMP's page at -64) */
         NSPoint (^on)(NSRect, double) = ^NSPoint(NSRect c, double deg) { return NSMakePoint(NSMidX(c) + 23.5 * sin(deg * M_PI / 180), NSMidY(c) - 23.5 * cos(deg * M_PI / 180)); };
         const NSPoint pt = on(k, 208 - 28 * bit), pl = on(k, -64), po = on(o, 180);
         rgbAt(rep, pt.x, pt.y, red);
         rgbAt(rep, pl.x, pl.y, amber);
         rgbAt(rep, po.x, po.y, yellow);
         CHECK(red[0] > 200 && red[1] < 120 && amber[0] > 200 && amber[1] > 120 && amber[2] < 130 && yellow[0] > 200 && yellow[1] > 180 && yellow[2] < 80,
               "drawn: AMP %d %d %d, AMP's lock %d %d %d, NOTE OFF %d %d %d", red[0], red[1], red[2], amber[0], amber[1], amber[2], yellow[0], yellow[1], yellow[2]);
      }
      /* an LFO's lock too (its piece of the ring pink, apart from the others), and the step slides */
      press(XB_PAGE_SYN + 4);
      X->button(P, XB_TRIG1 + 9, true); X->turn(P, XN_DATA_A + 7, 5); X->button(P, XB_TRIG1 + 9, false);
      press(XB_REC);
      withFn(XB_BANK_D);   /* SLIDE */
      press(XB_TRIG1 + 9);
      press(XB_NO);
      press(XB_REC);
      X->panel(P, 0, &pn);
      CHECK(pn.pad[9].locks == 0x12 && (pn.pad[9].flags & XTF_SLIDE), "step 10: locks %#x, flags %#x", pn.pad[9].locks, pn.pad[9].flags);
      pump();
      {
         NSBitmapImageRep *rep = render(all);
         const NSRect k = capOf(XB_TRIG1 + 9);
         int pink[3];
         rgbAt(rep, NSMidX(k) + 23.5 * sin(34 * M_PI / 180), NSMidY(k) - 23.5 * cos(34 * M_PI / 180), pink);
         CHECK(pink[0] > 200 && pink[1] < 170 && pink[2] > 150, "LFO 1's lock is not pink: %d %d %d", pink[0], pink[1], pink[2]);
      }
      press(XB_PAGE_SYN + 1);
      shot("trigs_grid");
      press(XB_REC);
      /* the step playing */
      CHECK(P->activate(P, 44100, 1, 4096), "activate");
      press(XB_PLAY);
      play(4096 + 11025);
      X->panel(P, 0, &pn);
      int playing = -1;
      for (int i = 0; i < 16; ++i) if (pn.pad[i].flags & XTF_PLAY) { CHECK(playing < 0, "two steps playing"); playing = i; }
      CHECK(playing >= 2 && playing <= 4, "the step playing: %d", playing + 1);
      shot("trigs_play");
      press(XB_STOP);
      play(4096);
      P->deactivate(P);
      X->panel(P, 0, &pn);
      for (int i = 0; i < 16; ++i) CHECK(!(pn.pad[i].flags & XTF_PLAY), "stopped, step %d plays", i + 1);
      /* ARPEGGIATOR: the rhythm track's steps */
      withFn(XB_BANK_A);
      X->panel(P, 0, &pn);
      int len = 0;
      while (len < 16 && !(pn.pad[len].flags & XTF_DIM)) ++len;
      CHECK(pn.pad[0].kind == XT_ARP && !strcmp(pn.pad[0].text, "0") && len >= 1 && len < 16 && (pn.pad[15].flags & XTF_DIM), "ARPEGGIATOR: kind %d, text %s, %d steps", pn.pad[0].kind, pn.pad[0].text, len);
      shot("trigs_arp");
      press(XB_NO);
      /* MUTE: the tracks */
      withFn(XB_BANKGROUP);
      X->panel(P, 0, &pn);
      CHECK(pn.pad[0].kind == XT_TRACK && !strcmp(pn.pad[0].label, "T1") && pn.pad[0].text[0] && !strchr(pn.pad[0].text, ' ') && strcmp(pn.pad[0].text, "MIDI") && !strcmp(pn.pad[13].label, "M6") && !strcmp(pn.pad[8].text, "MIDI") && !pn.pad[6].label[0],
            "MUTE: %s %s, %s %s, TRIG 7 %s", pn.pad[0].label, pn.pad[0].text, pn.pad[13].label, pn.pad[8].text, pn.pad[6].label);
      press(XB_TRIG1 + 1);   /* track 2 muted */
      X->panel(P, 0, &pn);
      CHECK((pn.pad[1].flags & XTF_DIM) && !(pn.pad[0].flags & XTF_DIM), "track 2 muted: flags %d", pn.pad[1].flags);
      shot("trigs_mute");
      press(XB_TRIG1 + 1);
      press(XB_NO);
      /* a BANK key held: its patterns */
      X->button(P, XB_BANK_A, true);
      X->panel(P, 0, &pn);
      CHECK(pn.pad[0].kind == XT_PATTERN && !strcmp(pn.pad[0].label, "A01") && !strcmp(pn.pad[15].label, "A16") && (pn.pad[0].flags & XTF_LIT) && !(pn.pad[0].flags & XTF_DIM) && (pn.pad[5].flags & XTF_DIM),
            "BANK A: %s %s, flags %d %d", pn.pad[0].label, pn.pad[15].label, pn.pad[0].flags, pn.pad[5].flags);
      shot("trigs_bank");
      X->button(P, XB_BANK_A, false);
      /* SCALE SETUP: the lengths */
      withFn(XB_SCALE);
      X->panel(P, 0, &pn);
      CHECK(pn.pad[15].kind == XT_LENGTH && !strcmp(pn.pad[15].label, "16") && (pn.pad[15].flags & XTF_LIT) && !(pn.pad[3].flags & (XTF_LIT | XTF_DIM)), "SCALE SETUP: %s flags %d", pn.pad[15].label, pn.pad[15].flags);
      press(XB_NO);
      X->panel(P, 0, &pn);
      CHECK(pn.pad[0].kind == XT_STEP && !pn.g.main.rec, "back on the main screen: kind %d", pn.pad[0].kind);
      noneHeld("after the TRIG keys");
   }

   /* ---- what is drawn ---- */
   for (int b = 0; b < XB_COUNT; ++b) {
      const NSRect r = capOf(b);
      if (b > XB_PAGE_SYN + 3) { X->button(P, b, true); X->button(P, b, false); pump(); }   /* an LFO's key draws its graph brighter while its page is shown (0.19.0): shown before and after */
      const NSPoint c = mid(capOf(b));
      /* Compare with the pointer in the same place before and after the press.
       * Merely hovering over an LFO key now lights its outline. */
      [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(c.x, c.y) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
      pump();
      const uint64_t up = hashRect(r);
      mouse(NSEventTypeLeftMouseDown, c.x, c.y);
      pump();
      const uint64_t down = hashRect(r);
      mouse(NSEventTypeLeftMouseUp, c.x, c.y);
      pump();
      CHECK(up != down, "cap %d draws the same held", b);
      CHECK(hashRect(r) == up, "cap %d does not return to its drawing", b);
   }
   {
      /* the screen: the LCD is listed as drawn, the main screen as its values, and painted from them */
      static XPanel pn;
      kd(XK_A); ku(XK_A);   /* SYNTHESIS */
      X->panel(P, 0, &pn);
      int lit = 0;
      for (int i = 0; i < XLCD_W * XLCD_H; ++i) lit += pn.lcd[i];
      CHECK(lit > 200, "the LCD shows nothing (%d)", lit);
      CHECK(pn.g.has_main && pn.g.n > 0 && pn.g.op[0].op == XG_MAIN && pn.g.main.bpm == 120 && !strcmp(pn.g.main.kit_name, "NEW KIT"), "the main screen's values: %d ops, %d bpm, %s", pn.g.n, pn.g.main.bpm, pn.g.main.kit_name);
      CHECK(pn.g.cell[7].kind == XGC_DIAL && !strcmp(pn.g.cell[7].name, "TUNE") && !strcmp(pn.g.cell[7].precise, "0 ct") && pn.g.cell[0].kind == XGC_NONE, "the SYN page's knobs: %s %s", pn.g.cell[7].name, pn.g.cell[7].precise);
      NSBitmapImageRep *rep = render(all);
      const NSRect L = lcdRect();
      int bright = 0, dark = 0;
      for (int y = 0; y < 64; ++y) for (int x = 0; x < 128; ++x) { const int v = lumAt(rep, L.origin.x + (x + 0.5) * L.size.width / 128, L.origin.y + (y + 0.5) * L.size.height / 64); bright += v > 450; dark += v < 90; }
      CHECK(bright > 40 && dark > 2000, "the screen is not painted: %d bright, %d dark", bright, dark);
      const uint64_t before = hashRect(L);
      kd(XK_S); ku(XK_S);   /* AMPLIFICATION: other knobs */
      CHECK(hashRect(L) != before, "the screen did not change with the page");
      /* 0.17.0: a window is listed as what it is made of. The KIT menu: six entries, the cursor's one lit, the kit named
       * in its bar; TRIG: five settings, the three LEGATOs switches. Each is painted where the cursor goes. */
      X->panel(P, 0, &pn);
      const BOOL inSong = pn.g.main.song != 0;   /* the caps pressed above left SONG MODE on: out of it for this, and back after */
      if (inSong) { kd(XK_P); ku(XK_P); }
      kd(XK_O); ku(XK_O);
      for (int i = 0; i < 2; ++i) { kd(XK_LEFT); ku(XK_LEFT); }
      kd(XK_UP); ku(XK_UP);
      X->panel(P, 0, &pn);
      int tiles = 0, picked = 0, bar = 0, first = -1;
      for (int i = 0; i < pn.g.n; ++i) {
         const XGOp *o = &pn.g.op[i];
         if (o->op == XG_TILE && first < 0) first = (o->a & XGT_PICKED) != 0;
         tiles += o->op == XG_TILE;
         picked += o->op == XG_TILE && (o->a & XGT_PICKED);
         bar += o->op == XG_WINDOW && o->text < XG_CHARS && !strncmp(pn.g.text + o->text, "KIT\t", 4);
      }
      CHECK(tiles == 6 && picked == 1 && first == 1 && bar == 1, "the KIT menu as listed: %d entries, %d lit (the first %d), %d bars naming the kit", tiles, picked, first, bar);
      const uint64_t menu = hashRect(L);
      CHECK(menu != before, "the KIT menu is not painted");
      kd(XK_RIGHT); ku(XK_RIGHT);
      CHECK(hashRect(L) != menu, "the KIT menu's cursor is not painted");
      kd(XK_RIGHT); ku(XK_RIGHT); kd(XK_DOWN); ku(XK_DOWN); kd(XK_RETURN); ku(XK_RETURN);   /* TRIG */
      X->panel(P, 0, &pn);
      int fields = 0, switches = 0, at = 0;
      for (int i = 0; i < pn.g.n; ++i) {
         const XGOp *o = &pn.g.op[i];
         fields += o->op == XG_FIELD;
         switches += o->op == XG_FIELD && (o->a & XGF_SWITCH);
         at += o->op == XG_FIELD && (o->a & XGF_CURSOR);
      }
      CHECK(fields == 5 && switches == 3 && at == 1, "TRIG as listed: %d settings, %d switches, the cursor on %d", fields, switches, at);
      const uint64_t trig = hashRect(L);
      kd(XK_DOWN); ku(XK_DOWN);
      CHECK(hashRect(L) != trig, "TRIG's cursor is not painted");
      for (int i = 0; i < 2; ++i) { kd(XK_DELETE); ku(XK_DELETE); }
      X->panel(P, 0, &pn);
      int windows = 0;
      for (int i = 0; i < pn.g.n; ++i) windows += pn.g.op[i].op == XG_WINDOW && pn.g.op[i].role == XC_WINDOW;   /* not a message's */
      CHECK(!windows, "the windows did not close (%d listed)", windows);
      if (inSong) { kd(XK_P); ku(XK_P); }
      kd(XK_A); ku(XK_A);
      /* the LEDs: each one's pixel agrees with what the panel says (the front end blinks them, so read what the view drew from) */
      NSBitmapImageRep *lr = render(all);
      const unsigned char *states = [[V valueForKey:@"ledStates"] bytes];
      int nlit = 0, ndark = 0;
      for (int l = 0; l < XL_COUNT; ++l) {
         int c[3];
         const NSPoint m = mid(ledOf(l));
         rgbAt(lr, m.x, m.y, c);
         const int sum = c[0] + c[1] + c[2];
         if (states[l]) { ++nlit; CHECK(sum > 280, "LED %d is %d but looks unnlit (%d)", l, states[l], sum); }
         else { ++ndark; CHECK(sum < 200, "LED %d is unnlit but looks nlit (%d)", l, sum); }
         const BOOL two = l <= XL_TRACK6 || (l >= XL_TRIG1 && l <= XL_TRIG16);
         if (two && states[l] == 1) CHECK(c[1] > c[0] + 50, "LED %d should be green", l);
         if (two && states[l] == 2) CHECK(c[0] > c[1] + 50, "LED %d should be red", l);
      }
      CHECK(nlit && ndark, "the LEDs are all %s", nlit ? "nlit" : "unnlit");
      /* a knob's pointer: the master's, which always shows, moves with the knob */
      const uint64_t k0 = hashRect(dialOf(XN_MASTER));
      drag(mid(dialOf(XN_MASTER)).x, mid(dialOf(XN_MASTER)).y, -60);
      CHECK(hashRect(dialOf(XN_MASTER)) != k0, "the master's pointer did not move");
      /* the focus frame */
      keyed = YES; pump();
      const int framed = lumAt(render(all), 0.5, 250);
      keyed = NO; pump();
      const int plain = lumAt(render(all), 0.5, 250);
      keyed = YES; pump();
      CHECK(framed > plain + 100, "no focus frame: %d vs %d", framed, plain);
   }

   /* ---- sizes ---- */
   if (dir) {
      NSData *png = [render(all) representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
      BOOL wrote = [png writeToFile:[NSString stringWithFormat:@"%s/panel.png", dir] atomically:YES];
      CHECK(wrote, "panel.png");
   }
   const uint32_t sizes[3][2] = {{590, 250}, {1180, 500}, {2360, 1000}};
   for (int i = 0; i < 3; ++i) {
      CHECK(gui->set_size(P, sizes[i][0], sizes[i][1]), "set_size %u", sizes[i][0]);
      pump();
      CHECK(fabs(V.frame.size.width - sizes[i][0]) < 1 && fabs(V.frame.size.height - sizes[i][1]) < 1, "frame %g x %g", V.frame.size.width, V.frame.size.height);
      NSBitmapImageRep *rep = render(all);
      CHECK(rep.pixelsWide >= (NSInteger)sizes[i][0] && lumAt(rep, 590, 250) >= 0, "no drawing at %u", sizes[i][0]);
      const NSPoint c = mid(capOf(XB_PLAY));   /* the natural coordinates still hit */
      mouse(NSEventTypeLeftMouseDown, c.x, c.y);
      CHECK(X->held(P, XB_PLAY), "a click at %u", sizes[i][0]);
      mouse(NSEventTypeLeftMouseUp, c.x, c.y);
      if (dir && i != 1) {
         NSData *png = [rep representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
         [png writeToFile:[NSString stringWithFormat:@"%s/panel_%u.png", dir, sizes[i][0]] atomically:YES];
      }
   }
   {
      const uint32_t tries[4][2] = {{700, 500}, {1000, 300}, {3000, 3000}, {300, 100}};
      for (int i = 0; i < 4; ++i) {
         uint32_t w = tries[i][0], h = tries[i][1];
         CHECK(gui->adjust_size(P, &w, &h), "adjust_size");
         CHECK(fabs((double)w / h - (double)MX_GUI_W / MX_GUI_H) < 0.01, "adjust_size %ux%u -> %ux%u loses the shape", tries[i][0], tries[i][1], w, h);
      }
   }
   gui->set_size(P, MX_GUI_W, MX_GUI_H);
   pump();

   /* ---- the menu: the version and the size sign, the sizes, the default size, a SysEx file, the kit memory ---- */
   {
      const NSRect about = [[V valueForKey:@"aboutRect"] rectValue];
      CHECK(NSContainsRect(all, about) && !NSIntersectsRect(about, lcdRect()), "the version and the size sign are not on the panel");
      for (int b = 0; b < XB_COUNT; ++b) CHECK(!NSIntersectsRect(about, capOf(b)), "the size sign lies on cap %d", b);
      for (int n = 0; n <= XN_COUNT; ++n) CHECK(!NSIntersectsRect(about, dialOf(n)), "the size sign lies on knob %d", n);
      for (int l = 0; l < XL_COUNT; ++l) CHECK(!NSIntersectsRect(about, ledOf(l)), "the size sign lies on LED %d", l);
      for (NSUInteger i = 0; i < legs.count; ++i) CHECK(!NSIntersectsRect(about, [legs[i] rectValue]), "the size sign lies on legend %d", (int)i);
      NSMenuItem *(^item)(NSString *) = ^NSMenuItem *(NSString *t) {
         for (NSMenuItem *i in ((NSMenu *)[V valueForKey:@"sizeMenu"]).itemArray) if ([i.title hasPrefix:t]) return i;
         return nil;
      };
      BOOL (^kit)(const char *, int) = ^BOOL(const char *sel, int n) { return ((BOOL (*)(id, SEL, int))objc_msgSend)(V, sel_registerName(sel), n); };
      NSString *(^sign)(void) = ^NSString *{ return [V valueForKey:@"sizeText"]; };
      NSString *settings = [NSString stringWithFormat:@"%s/Library/Application Support/Mono Extra.settings", home];
      NSMenu *menu = [V valueForKey:@"sizeMenu"];
      int lines = 0;
      for (NSMenuItem *i in menu.itemArray) lines += !i.isSeparatorItem;
      CHECK(lines == 14, "the menu has %d lines", lines);
      {  /* 0.16.0: the places typed for Import SysEx's and Export SysEx's ranges */
         int (*place)(id, SEL, NSString *, int) = (int (*)(id, SEL, NSString *, int))objc_msgSend;
         const SEL sel = NSSelectorFromString(@"place:kind:");
         CHECK(place([V class], sel, @"12", 0) == 11 && place([V class], sel, @" b03 ", 1) == 18 && place([V class], sel, @"17", 1) == 16 && place([V class], sel, @"24", 2) == 23
               && place([V class], sel, @"", 0) == -1 && place([V class], sel, @"129", 0) == -1 && place([V class], sel, @"H17", 1) == -1 && place([V class], sel, @"9", 3) == -1,
               "places as typed: kit 12 is %d, pattern B03 is %d", place([V class], sel, @"12", 0), place([V class], sel, @" b03 ", 1));
      }
      {  /* 0.11.0: Export SysEx, the unit's four selections; a file written and read back */
         NSMenuItem *ex = nil;
         for (NSMenuItem *i in menu.itemArray) if ([i.title isEqual:@"Export SysEx"]) ex = i;
         CHECK(ex.submenu.numberOfItems == 9 && ex.submenu.itemArray[6].tag == 1 && ex.submenu.itemArray[8].tag == 3 && ex.submenu.itemArray[2].tag == 2 && ex.submenu.itemArray[3].target == V && !ex.submenu.itemArray[4].enabled, "Export SysEx's selections, the waveforms' gray with none: %d", (int)ex.submenu.numberOfItems);
         NSURL *to = [NSURL fileURLWithPath:[NSString stringWithFormat:@"%s/mx_export.syx", home]];
         NSString *said = ((NSString *(*)(id, SEL, int, id))objc_msgSend)(V, sel_registerName("exportSysex:to:"), 2, to);
         NSData *file = [NSData dataWithContentsOfURL:to];
         CHECK([said hasPrefix:@"Written: 1 kit, 1 pattern."] && file.length > 100 && ((const uint8_t *)file.bytes)[0] == 0xf0 && ((const uint8_t *)file.bytes)[file.length - 1] == 0xf7, "the pattern and its kit exported: %s, %d bytes", said.UTF8String, (int)file.length);
         NSString *back = ((NSString *(*)(id, SEL, id))objc_msgSend)(V, sel_registerName("importSysexData:"), file);
         CHECK([back hasPrefix:@"Taken into the memory: 1 kit, 1 pattern."], "and imported again: %s", back.UTF8String);
      }
      NSString *name = [NSString stringWithFormat:@"Mono Extra %s (", P->desc->version];
      CHECK([menu.itemArray[0].title hasPrefix:name] && !menu.itemArray[0].enabled, "the menu's first line: %s", menu.itemArray[0].title.UTF8String);
      CHECK([[V valueForKey:@"aboutText"] isEqual:menu.itemArray[0].title], "the version in the menu");
      NSString *corner = [V valueForKey:@"nameText"];   /* 0.18.1: the panel's corner has the name and the version, the commit only in the menu */
      CHECK([menu.itemArray[0].title hasPrefix:corner] && [corner hasSuffix:@(P->desc->version)] && ![corner containsString:@"("], "the panel's corner reads %s", corner.UTF8String);
      CHECK(item(@"100%").state == NSControlStateValueOn && item(@"50%").state == NSControlStateValueOff && item(@"150%").target == V, "the sizes");
      CHECK(item(@"Set 100% as Default Size") && !item(@"Set 100% as Default Size").enabled && [sign() isEqual:@"DEFAULT SIZE"], "at the default size: %s", sign().UTF8String);
      CHECK(item(@"Import SysEx…") && item(@"Load Kit… (playing kit 1)") && item(@"Save Kit As…").tag == 1, "the memory's lines");
      {  /* the sign lights up under the pointer */
         const uint64_t dim = hashRect(about);
         [V mouseEntered:nil];
         const uint64_t lit = hashRect(about);
         [V mouseExited:nil];
         CHECK(lit != dim && hashRect(about) == dim, "the size sign under the pointer");
      }
      /* a size picked: the host is asked, and the editor has it */
      [V performSelector:NSSelectorFromString(@"pickSize:") withObject:item(@"75%")];
      pump();
      CHECK(askedW == 885 && askedH == 375 && gui->get_size(P, &gw, &gh) && gw == 885 && gh == 375, "75%%: asked %u x %u, has %u x %u", askedW, askedH, gw, gh);
      CHECK(NSEqualSizes(V.frame.size, NSMakeSize(885, 375)) && [sign() isEqual:@"SIZE 75%"] && item(@"75%").state == NSControlStateValueOn, "the editor at 75%%: %s", sign().UTF8String);
      /* made the default: a line of the settings file, the others kept; a new instance opens so */
      [@"editor_width 1000\nsomething else" writeToFile:settings atomically:YES encoding:NSUTF8StringEncoding error:nil];
      CHECK(item(@"Set 75% as Default Size").enabled, "75%% can be made the default");
      [V performSelector:NSSelectorFromString(@"setDefaultSize:") withObject:nil];
      NSString *kept = [NSString stringWithContentsOfFile:settings encoding:NSUTF8StringEncoding error:nil];
      CHECK([kept isEqual:@"editor_width 1000\nsomething else\npanel_width 885\n"], "the settings file: %s", kept.UTF8String);
      CHECK([sign() isEqual:@"DEFAULT SIZE"] && !item(@"Set 75% as Default Size").enabled, "75%% is the default now: %s", sign().UTF8String);
      {
         const clap_plugin_t *q = f->create_plugin(f, &host, "works.reconstruction.monoextra");
         const clap_plugin_gui_t *g2 = q && q->init(q) ? q->get_extension(q, CLAP_EXT_GUI) : NULL;
         uint32_t w2 = 0, h2 = 0;
         CHECK(g2 && g2->create(q, CLAP_WINDOW_API_COCOA, false) && g2->get_size(q, &w2, &h2) && w2 == 885 && h2 == 375, "a new instance's editor: %u x %u", w2, h2);
         if (g2) g2->destroy(q);
         if (q) q->destroy(q);
      }
      [V performSelector:NSSelectorFromString(@"pickSize:") withObject:item(@"100%")];
      pump();
      CHECK(gui->get_size(P, &gw, &gh) && gw == MX_GUI_W && [sign() isEqual:@"SIZE 100%"], "back at 100%%: %u, %s", gw, sign().UTF8String);
      [V performSelector:NSSelectorFromString(@"setDefaultSize:") withObject:nil];
      kept = [NSString stringWithContentsOfFile:settings encoding:NSUTF8StringEncoding error:nil];
      CHECK([kept isEqual:@"editor_width 1000\nsomething else\npanel_width 1180\n"] && [sign() isEqual:@"DEFAULT SIZE"], "the default set again: %s", kept.UTF8String);
      /* precise values: shown under the dials until hidden, a line of the file; hidden in every instance, and shown again */
      {
         static XPanel pv;
         X->panel(P, 0, &pv);
         CHECK(!strcmp(pv.g.cell[7].precise, "0 ct") && item(@"Hide Precise Values").state == NSControlStateValueOff, "precise values shown: %s", pv.g.cell[7].precise);
         const uint64_t shown = hashRect(lcdRect());
         const NSRect master = [[V valueForKey:@"_masterGain"] rectValue];
         const uint64_t withGain = hashRect(master);
         [V performSelector:NSSelectorFromString(@"hidePrecise:") withObject:nil];
         pump();
         X->panel(P, 0, &pv);
         kept = [NSString stringWithContentsOfFile:settings encoding:NSUTF8StringEncoding error:nil];
         CHECK(!pv.g.cell[7].precise[0] && strcmp(pv.g.cell[7].number, "0") == 0 && item(@"Hide Precise Values").state == NSControlStateValueOn, "precise values hidden: %s", pv.g.cell[7].precise);
         const uint64_t hidden = hashRect(lcdRect());
         CHECK(withGain != hashRect(master), "MASTER gain stayed visible");
         CHECK([kept hasSuffix:@"panel_width 1180\nhide_precise 1\n"] && hidden != shown, "hidden: the file %s, the screen", kept.UTF8String);
         [V performSelector:NSSelectorFromString(@"hidePrecise:") withObject:nil];
         pump();
         X->panel(P, 0, &pv);
         kept = [NSString stringWithContentsOfFile:settings encoding:NSUTF8StringEncoding error:nil];
         CHECK(withGain == hashRect(master), "MASTER gain did not return");
         CHECK(!strcmp(pv.g.cell[7].precise, "0 ct") && [kept hasSuffix:@"hide_precise 0\n"] && hashRect(lcdRect()) != hidden, "shown again: %s, %s", pv.g.cell[7].precise, kept.UTF8String);
      }
      /* a SysEx file: what was taken, in words; a file's only kit is played */
      static uint8_t image[MX_KIT_SIZE], msg[2 * MX_MESSAGE(MX_KIT_SIZE)], runs[2 * MX_KIT_SIZE];
      static int16_t m[MX_KIT_SIZE];
      X->memory(P, 0x700028, MX_KIT_SIZE, m);
      for (int i = 0; i < MX_KIT_SIZE; ++i) image[i] = (uint8_t)m[i];
      memcpy(image, "FROM FILE", 10);
      image[0x0b] = 41;
      int n = mx_dump(MX_KIT, MX_KIT_VERSION, 5, image, MX_KIT_SIZE, msg, runs);
      memcpy(msg + n, "\xf0\x00\x20\x3c\x03\x00\x70\x00\xf7", 9);   /* a status request: not a dump */
      NSString *said = [V performSelector:NSSelectorFromString(@"importSysexData:") withObject:[NSData dataWithBytes:msg length:(NSUInteger)n + 9]];
      CHECK([said isEqual:@"Taken into the memory: 1 kit.\n1 other message of the unit's is not read."], "the import said: %s", said.UTF8String);
      X->memory(P, 0x700028, MX_KIT_SIZE, m);
      CHECK(m[0] == 'F' && m[0x0b] == 41 && item(@"Load Kit… (playing kit 6)"), "the file's kit is played: %c, level %d", m[0], m[0x0b]);
      msg[n - 4] ^= 1;
      said = [V performSelector:NSSelectorFromString(@"importSysexData:") withObject:[NSData dataWithBytes:msg length:(NSUInteger)n]];
      CHECK([said isEqual:@"No kit, pattern, song, global slot or waveform of a Monomachine was taken from this file.\n1 dump was refused: damaged, or of a version the unit does not take either."], "a damaged file: %s", said.UTF8String);
      said = [V performSelector:NSSelectorFromString(@"importSysexData:") withObject:[NSData data]];
      CHECK([said hasPrefix:@"No kit"] && ![said containsString:@"\n"], "an empty file: %s", said.UTF8String);
      /* the kit memory by number, 1 to 128 */
      CHECK(kit("saveKitNumber:", 9) && item(@"Load Kit… (playing kit 9)"), "Save Kit As 9");
      X->memory(P, 0x70059c + 8 * MX_KIT_SIZE, MX_KIT_SIZE, m);
      CHECK(m[0] == 'F' && m[0x0b] == 41, "kit 9 of the memory: %d, level %d", m[0], m[0x0b]);
      CHECK(kit("loadKitNumber:", 1) && item(@"Load Kit… (playing kit 1)"), "Load Kit 1");
      X->memory(P, 0x700028, MX_KIT_SIZE, m);
      CHECK(m[0] == 0xff && m[0x0b] == 127, "an empty place gives a new kit: %d, level %d", m[0], m[0x0b]);
      CHECK(kit("loadKitNumber:", 6), "Load Kit 6");
      X->memory(P, 0x700028, MX_KIT_SIZE, m);
      CHECK(m[0] == 'F' && m[0x0b] == 41, "kit 6 loaded: %d, level %d", m[0], m[0x0b]);
      CHECK(!kit("loadKitNumber:", 0) && !kit("loadKitNumber:", 129) && !kit("saveKitNumber:", 0) && !kit("saveKitNumber:", 129), "no such kit number");
      pump();
   }

   {   /* EDIT KIT (0.20.4): Shift+Return and Shift+keypad Enter load SYN alone, even on a reselect. */
      X->empty_reset(P);
      pump();
      void (^tap)(int) = ^(int k) { kd(k); ku(k); };
      void (^shiftYes)(int) = ^(int k) {
         kd(XK_SHIFT);
         key(k, YES, NSEventModifierFlagShift, NO);
         key(k, NO, NSEventModifierFlagShift, NO);
         ku(XK_SHIFT);
      };
      int16_t initial[MX_KIT_SIZE], edited[MX_KIT_SIZE], now[MX_KIT_SIZE];
      const int page = XK_PAGES + XK_PER;   /* track 2 */
      tap(XK_F2);
      X->memory(P, 0x700028, MX_KIT_SIZE, initial);
      X->turn(P, XN_LEVEL, -9);
      const int keys[] = {XK_A, XK_S, XK_D, XK_F, XK_G, XK_H, XK_SEMICOLON};
      for (int i = 0; i < 7; ++i) {
         tap(keys[i]);
         X->turn(P, XN_DATA_A + 7, i == 3 ? -9 : 9);
         if (i == 1) { X->turn(P, XN_DATA_A + 2, 9); X->turn(P, XN_DATA_A + 3, -9); }
      }
      X->turn(P, XN_DATA_A + 4, 8);   /* LFO3 MULT, including its raw kit byte */
      X->memory(P, 0x700028, MX_KIT_SIZE, edited);
      for (int i = 0; i < 7; ++i) CHECK(initial[page + 8*i + 7] != edited[page + 8*i + 7], "page %d was not edited", i);
      tap(XK_O); tap(XK_LEFT); tap(XK_LEFT); tap(XK_DOWN); tap(XK_RETURN);
      shiftYes(XK_RETURN);   /* GND SIN again, from SYNTH */
      X->memory(P, 0x700028, MX_KIT_SIZE, now);
      CHECK(now[page + 7] == initial[page + 7] && !memcmp(now + page + 8, edited + page + 8, 48 * sizeof *now), "Shift+Return reselect");
      tap(XK_LEFT); tap(XK_DOWN); tap(XK_RIGHT); tap(XK_DOWN);
      shiftYes(XK_ENTER);   /* SWAVE PULS, from MACHINE */
      X->memory(P, 0x700028, MX_KIT_SIZE, now);
      CHECK(now[XK_MACHINE + 1] == 5 && now[page + 4] == 64 && !memcmp(now + page + 8, edited + page + 8, 48 * sizeof *now), "Shift+Enter to PULS");
      tap(XK_LEFT);
      for (int i = 0; i < 5; ++i) tap(XK_DOWN);
      shiftYes(XK_RETURN);   /* FX THRU keeps DEC and REL too */
      X->memory(P, 0x700028, MX_KIT_SIZE, now);
      CHECK(now[XK_MACHINE + 1] == 12 && !memcmp(now + page + 8, edited + page + 8, 48 * sizeof *now), "Shift+Return to THRU");
      tap(XK_RETURN);
      X->memory(P, 0x700028, MX_KIT_SIZE, now);
      CHECK(now[XK_MACHINE + 1] == 12 && !memcmp(now + page + 8, initial + page + 8, 48 * sizeof *now), "Return reselect");
      CHECK(now[XK_LEVEL + 1] == edited[XK_LEVEL + 1] && now[XK_MACHINE] == initial[XK_MACHINE], "LEVEL or another track changed");
      tap(XK_DELETE); tap(XK_DELETE);
      noneHeld("after EDIT KIT");
   }

   {   /* 0.21.1: held and playing locks on the display. The DATA ENTRY knobs stay at their kit values. */
      static XPanel pn;
      void (^press)(int) = ^(int b) { X->button(P, b, true); X->button(P, b, false); };
      void (^slideFirst)(void) = ^{
         X->button(P, XB_FUNCTION, true); press(XB_BANK_D); X->button(P, XB_FUNCTION, false);
         press(XB_TRIG1); press(XB_NO);
      };
      void (^readPanel)(void) = ^{ pump(); X->panel(P, 0, &pn); };
      X->empty_reset(P);
      press(XB_TRACK1);
      press(XB_PAGE_SYN + 2);   /* FILT */
      readPanel();
      if (!pn.g.main.rec) press(XB_REC);
      const int a = XN_DATA_A;
      const XGCell *cell = pn.g.cell;
      int (^pos)(int) = ^(int k) { return cell[k].locked ? (int)lrint(cell[k].value / 100.0) : -1; };
      const NSRect knobs = NSMakeRect(610, 55, 242, 188);   /* both rows including the letters */
      const uint64_t kitKnobs = hashRect(knobs);
      NSArray *tiles = kv(@"tileRects");
      const NSRect first = [tiles[0] rectValue], third = [tiles[2] rectValue];
      const NSPoint A = mid(first), B = mid([tiles[1] rectValue]), C = mid(third);
      const CGFloat labelY = NSMinY(first) + 11.4;
      X->button(P, XB_TRIG1, true);
      X->turn(P, a, 96);
      X->turn(P, a + 1, -96);
      X->knob_click(P, a + 2);   /* a lock equal to the kit */
      readPanel();
      CHECK(!pn.knob[a] && pn.knob[a + 1] == 127 && cell[0].locked == XGL_HELD && pos(0) == 96 && !strcmp(cell[0].number, "96")
            && pos(1) == 31 && !pos(2) && pos(3) < 0, "FILT held: kit %d %d, locks %d %d %d", pn.knob[a], pn.knob[a + 1], pos(0), pos(1), pos(2));
      NSBitmapImageRep *rep = render(all);
      CHECK(amberAt(rep, A.x - 19, labelY) && amberAt(rep, C.x - 19, labelY) && amberAt(rep, A.x, A.y - 15)
            && lumAt(rep, A.x - 9.75, A.y + 16.6) > 320, "held tile has a filled name, amber dial and kit dot");
      CHECK(hashRect(knobs) == kitKnobs, "a held step changed the DATA ENTRY knobs");
      /* The host can move the kit dot without changing the held lock. */
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      clap_id base = CLAP_INVALID_ID;
      for (uint32_t i = 0; i < pp->count(P); ++i) {
         clap_param_info_t info;
         if (pp->get_info(P, i, &info) && !strcmp(info.name, "1 FILT BASE")) base = info.id;
      }
      CHECK(base != CLAP_INVALID_ID, "no 1 FILT BASE");
      for (int i = 0; i < 2; ++i) {
         const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, base, NULL, -1, -1, -1, -1, i ? 0 : 64};
         const clap_input_events_t in = {NULL, one_size, one_get};
         const clap_output_events_t out = {NULL, ev_push};
         one = &e.header;
         pp->flush(P, &in, &out);
         one = NULL;
         asked = [NSMutableArray new];
         readPanel();
         BOOL refreshed = NO;
         for (NSValue *r in asked) refreshed |= NSContainsRect(r.rectValue, first);
         asked = nil;
         CHECK(refreshed && pn.knob[a] == e.value && pos(0) == 96, "kit dot changed under a held lock: knob %d, lock %d", pn.knob[a], pos(0));
      }
      asked = [NSMutableArray new];
      X->knob_click(P, a + 2);
      readPanel();
      BOOL redrawn = NO;
      for (NSValue *r in asked) redrawn |= NSContainsRect(r.rectValue, third);
      asked = nil;
      CHECK(redrawn && pos(2) < 0 && !amberAt(render(all), C.x - 19, labelY), "clearing an equal lock repaints its display tile");
      X->knob_click(P, a + 2);
      X->turn(P, a + 3, 100);
      X->button(P, XB_TRIG1, false);
      X->button(P, XB_TRIG1 + 4, true); X->turn(P, a + 3, 12); X->button(P, XB_TRIG1 + 4, false);
      slideFirst();
      readPanel();
      CHECK(pos(0) < 0, "released, stopped");
      CHECK(P->activate(P, 44100, 1, 4096), "activate for lock playback");
      press(XB_PLAY);
      play(8500);   /* step 2 is empty, the first step's locks still sound */
      readPanel();
      CHECK(cell[0].locked == XGL_PLAYING && pos(0) == 96 && pos(1) == 31 && !pos(2), "playing: %d %d %d", pos(0), pos(1), pos(2));
      CHECK(pos(3) > 12 && pos(3) < 100 && atoi(cell[3].number) == pos(3), "FILT slide in progress: %d", pos(3));
      rep = render(all);
      const double angle = (120 + 300 * 96 / 127.0) * M_PI / 180;
      CHECK(amberAt(rep, A.x, A.y - 19.8) && amberAt(rep, B.x, B.y - 19.8) && amberAt(rep, C.x - 9.75, C.y + 16.6)
            && amberAt(rep, A.x + 19.5 * cos(angle), A.y - 0.3 + 19.5 * sin(angle)), "LCD arcs in both directions and end dots, including a lock at the kit value");
      CHECK(amberAt(rep, A.x - 19, NSMinY(first) + 4.8) && !amberAt(rep, A.x - 19, labelY), "playing lock outlines the parameter name");
      CHECK(hashRect(knobs) == kitKnobs, "playback changed the DATA ENTRY knobs or labels");
      X->button(P, XB_TRIG1 + 6, true); readPanel();
      CHECK(pos(0) < 0 && !strcmp(cell[0].number, "0"), "a held step takes precedence over playback");
      X->button(P, XB_TRIG1 + 6, false); readPanel();
      CHECK(cell[0].locked == XGL_PLAYING && pos(0) == 96, "back to the playing locks");
      press(XB_KIT); readPanel();
      CHECK(pos(0) < 0, "no lock in the KIT window");
      press(XB_NO); press(XB_PAGE_SYN); readPanel();
      CHECK(pos(0) < 0, "no FILT lock on SYN");
      press(XB_PAGE_SYN + 2); press(XB_TRACK1 + 1); readPanel();
      CHECK(pos(0) < 0, "no FILT lock on another track");
      press(XB_TRACK1); readPanel();
      CHECK(pos(0) == 96, "FILT lock on returning");
      play(20000); readPanel();
      CHECK(pos(0) < 0 && pos(1) < 0 && pos(2) < 0 && pos(3) == 12, "the next trig ends the other locks and takes D to %d", pos(3));
      press(XB_STOP); play(4096); readPanel();
      CHECK(pos(3) < 0, "STOP clears the lock display");
      P->deactivate(P);

      press(XB_PAGE_SYN + 4);   /* LFO 1 */
      X->button(P, XB_TRIG1 + 2, true);
      X->turn(P, a, 8); X->turn(P, a + 1, 8); X->turn(P, a + 2, 12);
      X->turn(P, a + 4, 20); X->turn(P, a + 5, 25); X->turn(P, a + 7, 32);
      readPanel();
      CHECK(!strcmp(cell[0].number, "AMP") && !strcmp(cell[1].number, "PAN") && !strcmp(cell[2].number, "ONE")
            && pos(2) == 95 && !strcmp(cell[4].number, "32X"), "LFO list names and normalized positions: %s %s %s %d %s", cell[0].number, cell[1].number, cell[2].number, pos(2), cell[4].number);
      CHECK(!strcmp(pn.g.cell[1].number, "PAN") && strstr(pn.g.cell[5].precise, "3/64") && !pn.g.cell[7].precise[0],
            "DEST, SPD and DPTH read with locked PAGE and MULT: %s %s %s", pn.g.cell[1].number, pn.g.cell[5].precise, pn.g.cell[7].precise);
      X->button(P, XB_TRIG1 + 2, false);
      X->button(P, XB_REC, true); press(XB_STOP); X->button(P, XB_REC, false);
      X->button(P, XB_TRIG1 + 2, true); readPanel();
      CHECK(cell[1].locked == XGL_HELD && !strcmp(cell[1].number, "PAN"), "STEP RECORDING follows the cursor");
      X->button(P, XB_TRIG1 + 2, false); press(XB_STOP);
      CHECK(P->activate(P, 44100, 1, 4096), "activate for LFO locks");
      press(XB_PLAY); play(14500); readPanel();   /* step 3 */
      CHECK(cell[1].locked == XGL_PLAYING && !strcmp(cell[1].number, "PAN") && strstr(cell[5].precise, "3/64")
            && !cell[7].precise[0], "playing LFO display uses the active PAGE, DEST and MULT");
      press(XB_STOP); play(4096);
      P->deactivate(P);

      press(XB_PAGE_SYN);
      X->button(P, XB_FUNCTION, true); press(XB_TRIGSEL); X->button(P, XB_FUNCTION, false);
      readPanel();
      if (!pn.g.main.rec) press(XB_REC);
      X->button(P, XB_TRIG1, true);
      X->turn(P, a, 127); X->turn(P, a + 2, -12); X->turn(P, a + 4, -127);
      readPanel();
      CHECK(!cell[0].precise[0] && !strcmp(cell[2].precise, "-18.8%") && !strncmp(cell[4].precise, "CC ", 3),
            "MIDI lock readouts: %s %s %s", cell[0].precise, cell[2].precise, cell[4].precise);
      CHECK(cell[0].locked == XGL_HELD && !strcmp(cell[0].number, "INF") && !strcmp(cell[2].number, "-12"), "MIDI LEN and PB: %s %s", cell[0].number, cell[2].number);
      X->button(P, XB_TRIG1, false);
      X->button(P, XB_TRIG1 + 4, true); X->turn(P, a + 4, 127); X->button(P, XB_TRIG1 + 4, false);
      slideFirst();
      CHECK(P->activate(P, 44100, 1, 4096), "activate for MIDI locks");
      press(XB_PLAY); play(8500); readPanel();
      CHECK(cell[0].locked == XGL_PLAYING && pos(0) == 127 && pos(2) == 52 && pos(6) < 0 && pos(7) < 0,
            "MIDI playback: %d %d, no spurious CC locks %d %d", pos(0), pos(2), pos(6), pos(7));
      CHECK(pos(4) > 0 && pos(4) < 127, "CC 1 slide in progress: %d", pos(4));
      play(20000); readPanel();
      CHECK(pos(0) < 0 && pos(2) < 0 && pos(4) == 127, "the next MIDI note returns LEN and PB to the kit");
      press(XB_STOP); play(4096); readPanel();
      CHECK(pos(4) < 0, "STOP clears the MIDI lock display");
      CHECK(!strcmp(cell[0].number, "6") && !strcmp(cell[0].precise, "1/16") && !strcmp(cell[1].precise, "out 101"),
            "MIDI kit length and velocity: %s %s %s", cell[0].number, cell[0].precise, cell[1].precise);
      P->deactivate(P);
   }

   {   /* 0.22.0: the three routes below the LCD, including a shared target. */
      static XPanel pn;
      const MtLfoRoute *r = (const MtLfoRoute *)((const char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_routes")));
      void (^press)(int) = ^(int b) { X->button(P, b, true); X->button(P, b, false); };
      void (^readPanel)(void) = ^{ pump(); X->panel(P, 0, &pn); };
      unsigned (^hover)(CGFloat, CGFloat) = ^unsigned(CGFloat x, CGFloat y) {
         [V mouseMoved:[NSEvent mouseEventWithType:NSEventTypeMouseMoved location:at(x, y) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:0 pressure:0]];
         pump();
         return [[V valueForKey:@"_routeHot"] unsignedIntValue];
      };
      const clap_plugin_params_t *pp = P->get_extension(P, CLAP_EXT_PARAMS);
      void (^set)(int, int) = ^(int id, int value) {
         const clap_event_param_value_t e = {{sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0}, id, NULL, -1, -1, -1, -1, value};
         const clap_input_events_t in = {NULL, one_size, one_get};
         const clap_output_events_t out = {NULL, ev_push};
         one = &e.header;
         pp->flush(P, &in, &out);
         one = NULL;
      };
      /* The colour display follows the machine and the values on the held step. */
      X->empty_reset(P);
      press(XB_TRACK1); press(XB_PAGE_SYN);
      set(1536, 16); set(0, 96); set(1, 64); set(6, 64); readPanel();
      CHECK(!strcmp(pn.g.cell[0].precise, "25.0%") && !strcmp(pn.g.cell[1].precise, "1.35 Hz") && !strcmp(pn.g.cell[6].precise, "523 Hz"),
            "SID readouts: %s %s %s", pn.g.cell[0].precise, pn.g.cell[1].precise, pn.g.cell[6].precise);
      [V performSelector:NSSelectorFromString(@"hidePrecise:") withObject:nil]; readPanel();
      CHECK(!*pn.g.cell[0].precise && !*pn.g.cell[1].precise && !*pn.g.cell[6].precise, "SID readouts stayed visible");
      [V performSelector:NSSelectorFromString(@"hidePrecise:") withObject:nil]; readPanel();
      set(1536, 15); set(4, 19); readPanel();
      CHECK(!strcmp(pn.g.cell[5].precise, "31.2 ms") && !strcmp(pn.g.cell[6].precise, "−5.2 dB"), "VO-6 F: %s %s", pn.g.cell[5].precise, pn.g.cell[6].precise);
      set(4, 0); readPanel();
      CHECK(!strcmp(pn.g.cell[5].precise, "unused") && !strcmp(pn.g.cell[6].precise, "unused"), "VO-6 without a consonant");
      set(1536, 19); set(5, 96); readPanel();
      CHECK(!strcmp(pn.g.cell[5].precise, "−40/+41 ct"), "DDRW WID: %s", pn.g.cell[5].precise);
      if (!pn.g.main.rec) press(XB_REC);
      X->button(P, XB_TRIG1, true); X->turn(P, XN_DATA_A + 1, -127); readPanel();
      CHECK(pn.g.cell[1].locked == XGL_HELD && !strcmp(pn.g.cell[5].precise, "0 ct"), "WID with MIX locked to zero: %s", pn.g.cell[5].precise);
      X->button(P, XB_TRIG1, false); readPanel();
      CHECK(!strcmp(pn.g.cell[5].precise, "−40/+41 ct"), "DDRW WID after release: %s", pn.g.cell[5].precise);
      X->empty_reset(P);
      press(XB_TRACK1); press(XB_PAGE_SYN + 2); readPanel();
      const NSPoint A = mid([kv(@"tileRects")[0] rectValue]);
      const NSRect badges = NSMakeRect(A.x - 19, A.y + 16, 38, 12);
      const NSRect knobs = NSMakeRect(610, 55, 242, 188);
      const uint64_t empty = hashRect(badges), kit = hashRect(knobs);
      CHECK(!strcmp(r[0].name, "PTCH 2OCT") && !r[0].depth, "initial LFO1 %s", r[0].name);
      for (int l = 0; l < 3; ++l) { set(32 + 8 * l, 3); set(33 + 8 * l, 0); set(39 + 8 * l, 36 + l); }
      readPanel();
      CHECK(mt_lfo_sources(r, 3, 0) == 7 && !strcmp(r[1].name, "FILT BASE") && r[2].depth == 38, "three routes to BASE");
      CHECK(hashRect(knobs) == kit, "markers changed the DATA ENTRY knobs");
      NSBitmapImageRep *rep = render(all);
      for (int i = -1; i <= 1; ++i) {
         int rgb[3];
         rgbAt(rep, A.x + 11.5 * i - 3.2, A.y + 24.1, rgb);
         CHECK(rgb[0] > 210 && rgb[1] < 180 && rgb[2] > 150, "source badge %d: %d %d %d", i + 2, rgb[0], rgb[1], rgb[2]);
      }
      CHECK(hover(A.x, A.y) == 7 && hover(638, 84) == 7 && hover(925, 176) == 2, "hover from LCD, knob or LFO key");
      set(39, 0); set(40, 8); set(41, 5); set(48, 5); set(49, 5); readPanel();
      CHECK(!r[0].depth && !strcmp(r[1].name, "MIDI CC 2") && !strcmp(r[2].name, "LFO1 SPD") && hashRect(badges) == empty,
            "zero depth and other pages have no badges");
      press(XB_PAGE_SYN); readPanel();
      const NSRect filterKey = NSMakeRect(882, 76, 98, 22);
      const uint64_t unlit = hashRect(filterKey);
      CHECK(hover(175, 275) == 1 && hashRect(filterKey) != unlit, "off-page destination lights its page key");
      const int before = begins;
      click(175, 275); readPanel();
      CHECK(pn.g.main.page == 2 && begins == before, "zero-depth jump to FILT should only navigate");
      click(455, 275); readPanel();
      CHECK(pn.g.main.page == 4 && mt_lfo_sources(r, 5, 5) == 4, "jump to LFO1 SPD");
      click(320, 275); readPanel();
      CHECK(pn.g.main.midi && pn.g.main.page == 7 && mt_lfo_sources(r, 8, 5) == 2, "jump to MIDI CC 2");
      click(175, 275); readPanel();
      CHECK(!pn.g.main.midi && pn.g.main.page == 2 && pn.g.main.track == 0, "back to the same track");
      set(48, 0); set(49, 4); readPanel();
      click(455, 275); readPanel();
      CHECK(pn.g.main.page == 6 && !strcmp(r[2].name, "PTCH 2OCT"), "pitch opens its own range");
      press(XB_TRACK1 + 1); readPanel();
      CHECK(!mt_lfo_sources(r, 8, 5) && !r[1].depth, "the route followed to another track");
      press(XB_TRACK1); readPanel();
      CHECK(mt_lfo_sources(r, 8, 5) == 2, "the route did not return");
      press(XB_KIT); readPanel();
      CHECK(![[V valueForKey:@"_showRoutes"] boolValue], "a menu has active routes");
      press(XB_NO); press(XB_PAGE_SYN + 1); readPanel();
      if (!pn.g.main.rec) press(XB_REC);
      X->button(P, XB_TRIG1, true);
      CHECK(X->pin_take(P, 0) && X->pin_over(P, 5), "pin over AMP VOL");
      readPanel();
      CHECK(!strcmp(r[0].name, "AMP VOL"), "pin preview on a held step");
      X->pin_end(P, true, true);
      X->turn(P, XN_DATA_H, 52); readPanel();
      CHECK(!strcmp(r[0].name, "AMP VOL") && r[0].depth == 52, "locked route %s %d", r[0].name, r[0].depth);
      click(175, 275); readPanel();
      CHECK(pn.g.main.page == 1 && X->held(P, XB_TRIG1), "jump during a held lock");
      X->button(P, XB_TRIG1, false); readPanel();
      CHECK(!strcmp(r[0].name, "FILT BASE") && !r[0].depth, "kit route restored");
      CHECK(P->activate(P, 44100, 1, 4096), "start for route playback");
      press(XB_PLAY); play(8500); readPanel();
      CHECK(!strcmp(r[0].name, "AMP VOL") && r[0].depth == 52, "playing locked route %s %d", r[0].name, r[0].depth);
      X->button(P, XB_TRIG1 + 6, true); readPanel();
      CHECK(!strcmp(r[0].name, "FILT BASE") && !r[0].depth, "a held step takes precedence over playback");
      X->button(P, XB_TRIG1 + 6, false); press(XB_STOP); play(4096); readPanel();
      CHECK(!r[0].depth, "STOP clears playing route");
      P->deactivate(P);

      /* 0.23.0. Stack a real playing lock, a host offset and three LFOs
       * and follow the pink dot without losing either underlying marker. */
      X->empty_reset(P);
      press(XB_TRACK1); press(XB_PAGE_SYN + 2); readPanel();
      if (!pn.g.main.rec) press(XB_REC);
      set(16, 24);
      for (int l = 0; l < 3; ++l) {
         const int id = 32 + 8 * l;
         set(id, 3); set(id + 1, 0); set(id + 4, 2 + l); set(id + 5, 64); set(id + 7, 24);
      }
      readPanel();
      const uint64_t baseKnobs = hashRect(knobs);
      X->button(P, XB_TRIG1, true); X->turn(P, XN_DATA_A, 34); X->button(P, XB_TRIG1, false);
      CHECK(P->activate(P, 44100, 1, 4096), "start for stacked modulation");
      const MxMotion *motion = (const MxMotion *)((const char *)(__bridge void *)V + ivar_getOffset(class_getInstanceVariable(V.class, "_motion")));
      clap_event_param_mod_t m = {{sizeof m, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_MOD, 0}, 16, NULL, -1, -1, -1, -1, 24};
      press(XB_PLAY);
      one = &m.header;
      play(2048);
      int low = 12700, high = 0;
      for (int i = 0; i < 12; ++i) {
         play(512); readPanel();
         const MtLfoSpan span = motion->lfo[0];
         CHECK(pn.knob[XN_DATA_A] == 24 && pn.g.cell[0].locked == XGL_PLAYING && pn.g.cell[0].value == 5800 && motion->host[0] == 8200,
               "stack changed a layer: kit %d lock %d host %d", pn.knob[XN_DATA_A], pn.g.cell[0].value, motion->host[0]);
         CHECK(span.sources == 7 && span.from == 8200 && span.to <= 12700, "stack %d: %u, %d to %d", i, span.sources, span.from, span.to);
         low = MIN(low, span.to); high = MAX(high, span.to);
         rep = render(all);
         for (int j = 0; j < 3; ++j) {
            const double f = (j == 0 ? 5800 : j == 1 ? 8200 : span.to) / 12700.0;
            const double angle = (120 + 300 * f) * M_PI / 180, radius = 15.6 + j * 3.4;
            int rgb[3];
            rgbAt(rep, A.x + radius * cos(angle), A.y - 2.2 + radius * sin(angle), rgb);
            CHECK(j == 0 ? rgb[0] > 200 && rgb[2] < 110 : j == 1 ? rgb[0] < 210 && rgb[2] > 205 : rgb[0] > 215 && rgb[2] > 155,
                  "stack endpoint %d frame %d: %d %d %d", j, i, rgb[0], rgb[1], rgb[2]);
         }
      }
      CHECK(high - low > 100 && hashRect(knobs) == baseKnobs, "movement %d..%d, physical knobs must stay put", low, high);
      press(XB_PAGE_SYN + 1); readPanel();
      CHECK(!motion->lfo[0].sources && motion->host[0] < 0, "stack leaked onto AMP");
      press(XB_PAGE_SYN + 2); readPanel();
      CHECK(motion->lfo[0].sources == 7, "stack did not return");
      for (int i = 0; i < 2; ++i) {
         m.amount = i ? -127 : 127; one = &m.header;
         play(512); readPanel();
         CHECK(motion->lfo[0].sources == 7 && motion->host[0] == (i ? 0 : 12700) &&
               motion->lfo[0].from == motion->host[0], "host and LFO disagree at the limit");
      }
      m.amount = 24; one = &m.header; play(512);
      for (int l = 0; l < 3; ++l) set(39 + 8 * l, 0);
      readPanel();
      CHECK(!motion->lfo[0].sources && motion->host[0] == 8200 && pn.g.cell[0].locked == XGL_PLAYING, "removing pink lost violet or amber");
      m.amount = 0; one = &m.header;
      press(XB_STOP); play(4096); readPanel();
      CHECK(!motion->lfo[0].sources && motion->host[0] < 0 && !pn.g.cell[0].locked && pn.knob[XN_DATA_A] == 24, "stack failed to clear");
      /* LFO1 moves LFO2's DEST. An offset of 0.75 still selects entry 2. */
      set(32, 6); set(33, 1); set(39, 32); set(41, 2);
      m.param_id = 41; m.amount = .75; one = &m.header;
      press(XB_PAGE_SYN + 5); play(4096); readPanel();
      CHECK(motion->lfo[1].sources == 1 && motion->lfo[1].from == 3629 && motion->host[1] == 3629,
            "list offset: %d / %d", motion->lfo[1].from, motion->host[1]);
      m.amount = 0; one = &m.header; play(512);
      /* Follow the MIDI sender's actual bend with three sources on its slot. */
      for (int l = 0; l < 3; ++l) { set(32 + 8*l, 8); set(33 + 8*l, 2); set(39 + 8*l, 16 + l); }
      readPanel(); click(175, 275);
      lastBend = -1; press(XB_PLAY);
      int bends = 0;
      for (int i = 0; i < 10; ++i) {
         play(2048); readPanel();
         if (lastBend < 0) continue;
         ++bends;
         CHECK(motion->lfo[2].sources == 7 && motion->lfo[2].to == 100 * lastBend,
               "MIDI dot %d, last bend %d", motion->lfo[2].to, lastBend);
      }
      CHECK(bends >= 5, "MIDI LFO test did not send enough bends");
      press(XB_STOP); play(4096);
      P->deactivate(P);

      /* INTL on the actual LFO keys. SQR at 1 Hz with two gates per
       * cycle, a stationary SQR, and the ungated MIDI destination. */
      X->empty_reset(P);
      press(XB_TRACK1); press(XB_PAGE_SYN + 4);
      for (int l = 0; l < 3; ++l) {
         const int id = 32 + 8 * l;
         set(id, l == 2 ? 8 : 3); set(id + 1, l == 2 ? 2 : 0);
         set(id + 2, 1); set(id + 3, 4); set(id + 4, 2);
         set(id + 5, l == 1 ? 0 : 64); set(id + 6, 6); set(id + 7, 36);
      }
      CHECK(P->activate(P, 44100, 1, 4096), "activate INTL");
      clap_event_note_t n = {{sizeof n, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_NOTE_ON, 0}, -1, 0, 0, 60, 1.0};
      one = &n.header; play(3072); readPanel();
      NSArray *graphs = kv(@"lfoRects");
      __block NSBitmapImageRep *image = render(all);
      int (^light)(int, double, double) = ^int(int l, double phase, double y) {
         const NSRect g = [graphs[l] rectValue];
         return lumAt(image, NSMinX(g) + phase * g.size.width, NSMidY(g) - y * (g.size.height / 2 - 1.5));
      };
      CHECK(light(0, .38, 1) < 400 && light(0, .38, 0) > 440 && light(0, .62, -1) > 490 &&
            light(0, .88, -1) < 400 && light(0, .88, 0) > 440, "INTL gaps on the key");
      CHECK(light(0, .07, 1) > 490 && light(0, .07, .78) < 400, "cut wave has no dot");
      CHECK(light(1, .07, 1) > 440 && light(1, .3, 1) < 400, "INTL opens on the trig at SPD 0");
      asked = [NSMutableArray new];
      play(12000); readPanel();
      BOOL refreshed = NO;
      for (NSValue *rect in asked) refreshed |= NSContainsRect(rect.rectValue, [graphs[1] rectValue]);
      asked = nil;
      image = render(all);
      const double phase = pn.lfo[0].pos / 8388608.0;
      CHECK(phase > .3 && phase < .4 && light(0, .07, 0) > 440 && light(0, .28, -1) > 490 && light(0, .76, 1) > 490 &&
            light(0, phase, 0) < 400 && light(0, .62, -1) < 400, "the wave scrolls with INTL, phase %.3f", phase);
      CHECK(refreshed && light(1, .3, 1) > 440 && light(1, .07, 0) > 340, "INTL alone redraws the stationary wave");
      CHECK(light(2, phase, 1) > 660 && light(2, phase, 0) < 400, "MIDI reads the ungated accumulator");
      m.param_id = 38; m.amount = -6; one = &m.header;
      play(256); readPanel(); image = render(all);
      CHECK(light(0, phase, 1) > 660 && light(0, .88, -1) > 490 && light(0, .88, 0) < 400,
            "modulation to INTL 0 restores the wave");
      m.amount = 121; one = &m.header;
      play(256); readPanel(); image = render(all);
      for (int k = 0; k < 5; ++k)
         CHECK(light(0, .05 + .2 * k, 1) > 490 && light(0, .15 + .2 * k, 1) < 400 &&
               light(0, .15 + .2 * k, 0) > 440, "INTL 127 pulse %d", k);
      m.amount = 0; one = &m.header; play(256);
      n.header.type = CLAP_EVENT_NOTE_OFF; one = &n.header; play(512);

      /* HOLD plays the sampled level on each pulse. HALF keeps the
       * final ramp level and ONE stops at the square's zero endpoint. */
      set(34, 2); set(37, 0);
      set(42, 4); set(43, 8); set(45, 64);
      set(48, 3); set(50, 3);
      n.header.type = CLAP_EVENT_NOTE_ON; one = &n.header;
      play(3072); readPanel(); image = render(all);
      CHECK(pn.lfo[0].hold == 0x800000 && light(0, .07, 1) > 490 && light(0, .3, 0) > 440 &&
            light(0, .58, 1) > 490, "HOLD repeats the sample through the gate");
      play(44100); readPanel(); image = render(all);
      CHECK(pn.lfo[1].pos == 0x400000 && light(1, .07, 1) > 440 && light(1, .3, 0) > 340 &&
            light(1, .58, 1) > 440, "HALF pulses at the ramp endpoint");
      CHECK(pn.lfo[2].pos == 0x800000 && light(2, .07, 0) > 340 && light(2, .58, 0) > 340 &&
            light(2, .07, 1) < 400 && light(2, .58, -1) < 400, "ONE stays at zero after the square ends");
      n.header.type = CLAP_EVENT_NOTE_OFF; one = &n.header; play(512);

      /* HALF parks the marker at the tip of the original ramp, even at
       * 16 Hz. The second half of the outline still lies on zero. */
      for (int l = 0; l < 3; ++l) {
         const int id = 32 + 8 * l;
         set(id + 2, 4); set(id + 3, l == 1 ? 9 : 8);
         set(id + 4, l == 2 ? 6 : 2); set(id + 5, 64); set(id + 6, 0);
      }
      n.header.type = CLAP_EVENT_NOTE_ON; one = &n.header;
      for (int i = 0; i < 30; ++i) { play(1536); readPanel(); }
      image = render(all);
      for (int l = 0; l < 3; ++l) {
         const int y = l == 1 ? -1 : 1;
         CHECK(pn.lfo[l].pos == 0x400000 && light(l, .5, y) > 660 && light(l, .5, y * .85) > 660,
               "LFO%d HALF dot stops at the ramp tip", l + 1);
         CHECK(light(l, .25, y * .5) > 440 && light(l, .8, 0) > 440 && light(l, .8, y) < 400,
               "LFO%d HALF keeps the original ramp and zero tail", l + 1);
      }
      set(34, 3); play(25000); readPanel(); image = render(all);
      CHECK(pn.lfo[0].pos == 0x800000 && light(0, .8, 0) > 440 && light(0, .8, 1) < 400,
            "ONE ramp returns to zero after the midpoint");
      n.header.type = CLAP_EVENT_NOTE_OFF; one = &n.header; play(512);
      P->deactivate(P);
   }

   /* ---- closing ---- */
   kd(XK_J); kd(XK_K);
   gui->hide(P);
   CHECK(!heldCount(), "hiding left %d held", heldCount());
   gui->show(P);
   CHECK(W.firstResponder == V, "the keys are back after show");
   kd(XK_J);
   gui->destroy(P);
   CHECK(!heldCount(), "destroying left %d held", heldCount());
   P->destroy(P);
   NSString *log = logText();
   CHECK(!log.length, "the log is not empty: %s", log.UTF8String);

   if (fails) { printf("%d checks failed\n", fails); return 1; }
   printf("PASS\n");
   return 0;
}
