/* panel_test.m - Mono Extra's panel editor, headless, with real AppKit events sent to its view.
 *   xcrun clang -O1 -std=c11 -fobjc-arc -w -I vendor/clap/include tests/panel_test.m -framework Cocoa -o "$TMPDIR/panel_test"
 *   "$TMPDIR/panel_test" "build/Mono Extra.clap" [snapshot directory]
 * Needs the window server (not the command sandbox). SPDX-License-Identifier: GPL-3.0-only */
#import <Cocoa/Cocoa.h>
#include <dlfcn.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
#include "../source/mono_extra_panel.h"
#include "../source/mono_extra_keys.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { ++fails; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static void host_cb(const clap_host_t *h) { (void)h; }
static const void *host_ext(const clap_host_t *h, const char *id) { (void)h; (void)id; return NULL; }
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

static void pump(void) {
   CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0, false);
   [V performSelector:NSSelectorFromString(@"tick:") withObject:nil];
}
static NSPoint at(CGFloat x, CGFloat y) { return [V convertPoint:NSMakePoint(x, y) toView:nil]; }
static void mouse(NSEventType t, CGFloat x, CGFloat y) {
   NSEvent *e = [NSEvent mouseEventWithType:t location:at(x, y) modifierFlags:0 timestamp:0 windowNumber:W.windowNumber context:nil eventNumber:0 clickCount:1 pressure:1];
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
static void scroll(CGFloat x, CGFloat y, int dy, BOOL trackpad) {
   CGEventRef ev = CGEventCreateScrollWheelEvent(NULL, trackpad ? kCGScrollEventUnitPixel : kCGScrollEventUnitLine, 1, natural ? -dy : dy);
   CGEventSetIntegerValueField(ev, 137, natural);   /* isDirectionInvertedFromDevice; it has no public name */
   CGEventSetIntegerValueField(ev, kCGScrollWheelEventIsContinuous, trackpad);
   CGEventSetFlags(ev, 0);
   const NSPoint w = at(x, y);
   CGEventSetLocation(ev, CGPointMake(w.x, NSScreen.screens[0].frame.size.height - w.y));
   [V scrollWheel:[NSEvent eventWithCGEvent:ev]];
   CFRelease(ev);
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
static int heldCount(void) { int n = 0; for (int b = 0; b < XB_COUNT; ++b) n += X->held(P, b); return n; }
static void noneHeld(const char *what) { for (int b = 0; b < XB_COUNT; ++b) CHECK(!X->held(P, b), "%s: button %d is held", what, b); }
static NSString *logText(void) {
   return [NSString stringWithContentsOfFile:[NSString stringWithFormat:@"%s/Library/Logs/Mono Extra.log", getenv("HOME")] encoding:NSUTF8StringEncoding error:nil];
}

int main(int argc, char **argv) {
   if (argc < 2) { printf("usage: panel_test bundle [snapshot dir]\n"); return 2; }
   const char *dir = argc > 2 ? argv[2] : NULL;
   char home[1024], cmd[1100];
   snprintf(home, sizeof home, "%s/mx_panel_test.XXXXXX", getenv("TMPDIR") ? getenv("TMPDIR") : "/tmp");
   if (!mkdtemp(home)) { printf("FAIL mkdtemp\n"); return 1; }
   snprintf(cmd, sizeof cmd, "mkdir -p '%s/Library/Logs'", home);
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
   CHECK([NSStringFromClass(V.class) hasPrefix:@"MonoExtraPanelView_0_1_0"], "class %s", NSStringFromClass(V.class).UTF8String);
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
   CHECK(legs.count > 60, "%d legends", (int)legs.count);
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
      kd(XK_J);
      CHECK(W.downs == d0 + 1, "a bound key is passed on");
      ku(XK_J);
      key(XK_J, YES, NSEventModifierFlagCommand, NO);   /* Cmd + J */
      pump();
      CHECK(!heldCount() && W.downs == d0 + 2, "Cmd+J pressed something or was kept (%d held)", heldCount());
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
   /* K and Space: PLAY until the last is up */
   kd(XK_K); kd(XK_SPACE);
   CHECK(X->held(P, XB_PLAY), "PLAY");
   ku(XK_K);
   CHECK(X->held(P, XB_PLAY), "PLAY let go with Space still down");
   ku(XK_SPACE);
   CHECK(!X->held(P, XB_PLAY), "PLAY stays after both are up");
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
   noneHeld("after the knobs");

   /* ---- what is drawn ---- */
   for (int b = 0; b < XB_COUNT; ++b) {
      const NSRect r = capOf(b);
      const uint64_t up = hashRect(r);
      const NSPoint c = mid(capOf(b));
      mouse(NSEventTypeLeftMouseDown, c.x, c.y);
      pump();
      const uint64_t down = hashRect(r);
      mouse(NSEventTypeLeftMouseUp, c.x, c.y);
      pump();
      CHECK(up != down, "cap %d draws the same held", b);
      CHECK(hashRect(r) == up, "cap %d does not return to its drawing", b);
   }
   {
      XPanel pn;
      X->panel(P, 0, &pn);
      int lit = -1, off = -1;
      for (int i = 0; i < XLCD_W * XLCD_H; ++i) { if (pn.lcd[i] && lit < 0) lit = i; if (!pn.lcd[i] && off < 0 && i > 3000) off = i; }
      CHECK(lit >= 0 && off >= 0, "the LCD shows nothing to compare");
      NSBitmapImageRep *rep = render(all);
      const NSRect L = lcdRect();
      const CGFloat s = L.size.width / XLCD_W;
      const int on = lumAt(rep, L.origin.x + (lit % XLCD_W + 0.5) * s, L.origin.y + (lit / XLCD_W + 0.5) * s);
      const int no = lumAt(rep, L.origin.x + (off % XLCD_W + 0.5) * s, L.origin.y + (off / XLCD_W + 0.5) * s);
      CHECK(on > no + 300, "a lit LCD pixel (%d) is not brighter than an unlit one (%d)", on, no);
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
